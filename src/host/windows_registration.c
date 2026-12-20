#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "windows_registration.h"
#include "environment.h"
#include "store_startup.h"
#include "windows_paths.h"
#include <appmodel.h>
#include <sddl.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SAVER_STATE_KEY L"Software\\AsciiWall\\ScreenSaver"
#define OWNED_SAVER_KEY SAVER_STATE_KEY L"\\OwnedBackups"
#define DESKTOP_KEY L"Control Panel\\Desktop"
#define AUTOSTART_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"

typedef struct {
    DWORD type, size;
    BYTE *data;
    BOOL present;
} RegistryValue;

static BOOL registry_read_value(HKEY key, const WCHAR *name, RegistryValue *value) {
    memset(value, 0, sizeof(*value));
    DWORD size = 0, type = 0;
    LSTATUS result = RegQueryValueExW(key, name, NULL, &type, NULL, &size);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;

    BYTE *data = malloc(size ? size : 1);
    if (!data) return FALSE;
    result = RegQueryValueExW(key, name, NULL, &type, data, &size);
    if (result != ERROR_SUCCESS) {
        free(data);
        return FALSE;
    }
    value->type = type;
    value->size = size;
    value->data = data;
    value->present = TRUE;
    return TRUE;
}

static void registry_value_free(RegistryValue *value) {
    free(value->data);
    memset(value, 0, sizeof(*value));
}

static BOOL registry_is_string(const RegistryValue *value) {
    return (value->type == REG_SZ || value->type == REG_EXPAND_SZ) && value->size &&
        value->size % sizeof(WCHAR) == 0 &&
        wmemchr((const WCHAR *)value->data, L'\0', value->size / sizeof(WCHAR));
}

static BOOL write_registry_selection(HKEY key, const WCHAR *name, const RegistryValue *value) {
    if (value && value->present)
        return RegSetValueExW(key, name, 0, value->type, value->data, value->size) == ERROR_SUCCESS;
    LSTATUS result = RegDeleteValueW(key, name);
    return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND;
}

static BOOL normalize_absolute_path(const WCHAR *input, WCHAR out[MAX_PATH]) {
    if (!input[0] || !((input[0] == L'\\' && input[1] == L'\\') ||
        (input[1] == L':' && (input[2] == L'\\' || input[2] == L'/')))) return FALSE;
    WCHAR full[MAX_PATH];
    DWORD length = GetFullPathNameW(input, ARRAYSIZE(full), full, NULL);
    if (!length || length >= ARRAYSIZE(full)) return FALSE;
    length = GetLongPathNameW(full, out, MAX_PATH);
    if (!length || length >= MAX_PATH) wcscpy(out, full);
    return TRUE;
}

static BOOL path_equal(const WCHAR *left, const WCHAR *right) {
    if (CompareStringOrdinal(left, -1, right, -1, TRUE) == CSTR_EQUAL) return TRUE;
    WCHAR normalized_left[MAX_PATH], normalized_right[MAX_PATH];
    return normalize_absolute_path(left, normalized_left) && normalize_absolute_path(right, normalized_right) &&
        CompareStringOrdinal(normalized_left, -1, normalized_right, -1, TRUE) == CSTR_EQUAL;
}

/* HKCU survives switching sessions. Serialize updates by account SID across AsciiWall copies. */
static HANDLE lock_windows_settings(void) {
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return NULL;
    union { TOKEN_USER user; BYTE bytes[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]; } user;
    DWORD length;
    BOOL read = GetTokenInformation(token, TokenUser, user.bytes, sizeof user.bytes, &length);
    CloseHandle(token);
    WCHAR *sid;
    if (!read || !ConvertSidToStringSidW(user.user.User.Sid, &sid)) return NULL;
    WCHAR name[256];
    int formatted = swprintf(name, ARRAYSIZE(name), L"Global\\AsciiWall.WindowsSettings.%ls", sid);
    LocalFree(sid);
    if (formatted < 0) return NULL;
    HANDLE mutex = CreateMutexW(NULL, FALSE, name);
    if (!mutex) return NULL;
    DWORD result = WaitForSingleObject(mutex, 5000);
    if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) return mutex;
    CloseHandle(mutex);
    return NULL;
}

static BOOL startup_executable(WCHAR exe[MAX_PATH], BOOL enabling) {
    DWORD length = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (!length || length >= MAX_PATH) return FALSE;
    if (length >= 4 && !_wcsicmp(exe + length - 4, L".scr")) {
        static const WCHAR wallpaper_exe[] = L"asciiwall.exe";
        WCHAR *separator = wcsrchr(exe, L'\\');
        if (!separator || (size_t)(separator + 1 - exe) + ARRAYSIZE(wallpaper_exe) > MAX_PATH) return FALSE;
        wcscpy(separator + 1, wallpaper_exe);
        if (enabling) {
            DWORD attributes = GetFileAttributesW(exe);
            if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) return FALSE;
        }
    }
    return TRUE;
}

/* The install root and filename stay the same between versions. Verify the
 * previous directory's package family before taking over a registration. */
static BOOL previous_package_path(const WCHAR *path, const WCHAR *target, const WCHAR *family) {
    WCHAR previous[MAX_PATH], current[MAX_PATH], previous_family[MAX_PATH];
    if (!family || !normalize_absolute_path(path, previous) || !normalize_absolute_path(target, current) ||
        path_equal(previous, current)) return FALSE;
    WCHAR *previous_file = wcsrchr(previous, L'\\'), *current_file = wcsrchr(current, L'\\');
    if (!previous_file || !current_file || _wcsicmp(previous_file, current_file)) return FALSE;
    *previous_file = *current_file = 0;
    WCHAR *previous_dir = wcsrchr(previous, L'\\'), *current_dir = wcsrchr(current, L'\\');
    if (!previous_dir || !current_dir) return FALSE;
    *previous_dir++ = 0;
    *current_dir = 0;
    UINT32 length = ARRAYSIZE(previous_family);
    return !_wcsicmp(previous, current) &&
        PackageFamilyNameFromFullName(previous_dir, &length, previous_family) == ERROR_SUCCESS &&
        !_wcsicmp(family, previous_family);
}

static BOOL read_startup_owner(HKEY key, const WCHAR *exe, const WCHAR *previous_family, BOOL *owned) {
    *owned = FALSE;
    RegistryValue entry;
    if (!registry_read_value(key, L"AsciiWall", &entry)) return FALSE;
    if (entry.present && registry_is_string(&entry)) {
        const WCHAR *command = (const WCHAR *)entry.data;
        WCHAR expanded[MAX_PATH * 2];
        if (entry.type == REG_EXPAND_SZ) {
            DWORD length = ExpandEnvironmentStringsW(command, expanded, ARRAYSIZE(expanded));
            command = length && length <= ARRAYSIZE(expanded) ? expanded : L"";
        }
        if (path_equal(command, exe) || previous_package_path(command, exe, previous_family)) {
            *owned = TRUE;
        } else if (*command) {
            int argc;
            WCHAR **argv = CommandLineToArgvW(command, &argc);
            if (argv) {
                *owned = argc > 0 && (path_equal(argv[0], exe) ||
                    previous_package_path(argv[0], exe, previous_family));
                LocalFree(argv);
            }
        }
    }
    registry_value_free(&entry);
    return TRUE;
}

static BOOL update_startup(const WCHAR *exe, BOOL on) {
    HKEY key;
    if (on) {
        if (RegCreateKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL)
            != ERROR_SUCCESS) return FALSE;
        WCHAR command[MAX_PATH + 3];
        swprintf(command, ARRAYSIZE(command), L"\"%ls\"", exe);
        const RegistryValue entry = { REG_SZ, (DWORD)((wcslen(command) + 1) * sizeof(WCHAR)), (BYTE *)command, TRUE };
        BOOL ok = write_registry_selection(key, L"AsciiWall", &entry);
        RegCloseKey(key);
        return ok;
    }
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    BOOL owned;
    BOOL ok = read_startup_owner(key, exe, NULL, &owned);
    RegCloseKey(key);
    if (!ok || !owned) return ok;
    result = RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    ok = read_startup_owner(key, exe, NULL, &owned) && (!owned || write_registry_selection(key, L"AsciiWall", NULL));
    RegCloseKey(key);
    return ok;
}

static BOOL task_enabled(StartupState state) {
    return state == TASK_ON || state == TASK_POLICY_ENABLED;
}

/* Only retire this package's legacy command. A ZIP or installer copy may
 * own the same value name. Never write Explorer's approval data. */
static BOOL legacy_startup_allowed(void) {
    DWORD data[3], size = sizeof data;
    LSTATUS result = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
        L"AsciiWall", RRF_RT_REG_BINARY, NULL, data, &size);
    return result == ERROR_FILE_NOT_FOUND ||
        (result == ERROR_SUCCESS && size == sizeof data && data[0] == 2);
}

static BOOL package_startup(const WCHAR *exe, const WCHAR *family, StartupAction action) {
    HKEY run;
    BOOL legacy = FALSE;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, KEY_QUERY_VALUE, &run);
    if (result == ERROR_SUCCESS) {
        BOOL ok = read_startup_owner(run, exe, family, &legacy);
        RegCloseKey(run);
        if (!ok) return FALSE;
    } else if (result != ERROR_FILE_NOT_FOUND) return FALSE;

    /* On upgrade, migrate an existing opt-in once. Preserve it for retry
     * if WinRT is temporarily unavailable. */
    if (action == STARTUP_QUERY) {
        if (!legacy) return TRUE;
        if (legacy_startup_allowed()) action = STARTUP_ENABLE;
    }
    StartupState state = store_startup(action);
    if (state == TASK_ERROR || (action == STARTUP_ENABLE && state == TASK_OFF)) return FALSE;
    if (legacy) {
        if (RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &run)
            != ERROR_SUCCESS) return FALSE;
        BOOL ok = read_startup_owner(run, exe, family, &legacy);
        if (ok && legacy) ok = write_registry_selection(run, L"AsciiWall", NULL);
        RegCloseKey(run);
        if (!ok) return FALSE;
    }
    return action == STARTUP_QUERY || task_enabled(state) == (action == STARTUP_ENABLE);
}

BOOL autostart_set(BOOL on) {
    if (ASCIIWALL_DEV) return FALSE;
    WCHAR exe[MAX_PATH];
    if (!startup_executable(exe, on)) return FALSE;
    WCHAR family[MAX_PATH];
    UINT32 length = ARRAYSIZE(family);
    LONG identity = GetCurrentPackageFamilyName(&length, family);
    if (identity != ERROR_SUCCESS && identity != APPMODEL_ERROR_NO_PACKAGE) return FALSE;
    HANDLE mutex = lock_windows_settings();
    if (!mutex) return FALSE;
    BOOL ok = identity == ERROR_SUCCESS ?
        package_startup(exe, family, on ? STARTUP_ENABLE : STARTUP_DISABLE) : update_startup(exe, on);
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return ok;
}

BOOL autostart_get(BOOL *on) {
    *on = FALSE;
    if (ASCIIWALL_DEV) return FALSE;
    WCHAR family[MAX_PATH];
    UINT32 length = ARRAYSIZE(family);
    LONG identity = GetCurrentPackageFamilyName(&length, family);
    if (identity == ERROR_SUCCESS) {
        StartupState state = store_startup(STARTUP_QUERY);
        *on = task_enabled(state);
        return state != TASK_ERROR;
    }
    if (identity != APPMODEL_ERROR_NO_PACKAGE) return FALSE;
    WCHAR exe[MAX_PATH];
    if (!startup_executable(exe, FALSE)) return FALSE;
    HKEY key;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    BOOL ok = read_startup_owner(key, exe, NULL, on);
    RegCloseKey(key);
    return ok;
}

static BOOL screensaver_path(WCHAR *path, size_t capacity) {
    WCHAR module[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, module, ARRAYSIZE(module));
    if (!length || length >= ARRAYSIZE(module)) return FALSE;
    WCHAR *slash = wcsrchr(module, L'\\');
    if (!slash) return FALSE;
    *slash = 0;
    WCHAR joined[MAX_PATH], normalized[MAX_PATH];
    if (!join_path(joined, ARRAYSIZE(joined), module, L"asciiwall.scr") ||
        !normalize_absolute_path(joined, normalized) || wcslen(normalized) >= capacity) return FALSE;
    wcscpy(path, normalized);
    return TRUE;
}

static BOOL open_desktop_key(DWORD access, HKEY *key) {
    return RegOpenKeyExW(HKEY_CURRENT_USER, DESKTOP_KEY, 0, access, key) == ERROR_SUCCESS;
}

static BOOL read_screensaver_selection(HKEY desktop, WCHAR *path, size_t capacity,
                                       RegistryValue *raw_value) {
    if (!registry_read_value(desktop, L"SCRNSAVE.EXE", raw_value)) return FALSE;
    path[0] = 0;
    if (!raw_value->present) return TRUE;
    if (!registry_is_string(raw_value)) return FALSE;
    const WCHAR *value = (const WCHAR *)raw_value->data;
    WCHAR expanded[MAX_PATH];
    if (raw_value->type == REG_EXPAND_SZ) {
        DWORD length = ExpandEnvironmentStringsW(value, expanded, ARRAYSIZE(expanded));
        if (!length || length > ARRAYSIZE(expanded)) return TRUE;
        value = expanded;
    }
    WCHAR unquoted[MAX_PATH], normalized[MAX_PATH];
    size_t length = wcslen(value);
    if (length >= 2 && value[0] == L'\"' && value[length - 1] == L'\"') {
        if (length - 1 > ARRAYSIZE(unquoted)) return TRUE;
        wmemcpy(unquoted, value + 1, length - 2);
        unquoted[length - 2] = 0;
        value = unquoted;
    }
    if (normalize_absolute_path(value, normalized) && wcslen(normalized) < capacity)
        wcscpy(path, normalized);
    return TRUE;
}

static void notify_screensaver_change(void) {
    DWORD_PTR result;
    /* A hung notification recipient does not invalidate the registry selection. */
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                        (LPARAM)DESKTOP_KEY, SMTO_ABORTIFHUNG, 1000, &result);
}

static BOOL read_legacy_saver_backup(BOOL *valid, RegistryValue *original) {
    *valid = FALSE;
    memset(original, 0, sizeof(*original));
    HKEY key;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, SAVER_STATE_KEY, 0,
                                   KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;

    RegistryValue marker = { 0 };
    BOOL ok = registry_read_value(key, L"BackupValid", &marker);
    if (!ok) { RegCloseKey(key); return FALSE; }
    if (!marker.present) {
        registry_value_free(&marker);
        RegCloseKey(key);
        return TRUE;
    }
    if (marker.type != REG_DWORD || marker.size != sizeof(DWORD)) {
        registry_value_free(&marker);
        RegCloseKey(key);
        return FALSE;
    }
    DWORD is_valid = *(DWORD *)marker.data;
    registry_value_free(&marker);
    if (is_valid == 0) {
        RegCloseKey(key);
        return TRUE;
    }
    if (is_valid != 1) {
        RegCloseKey(key);
        return FALSE;
    }

    RegistryValue present = { 0 }, type = { 0 };
    ok = registry_read_value(key, L"OriginalPresent", &present);
    if (!ok || !present.present || present.type != REG_DWORD ||
        present.size != sizeof(DWORD)) {
        registry_value_free(&present);
        RegCloseKey(key);
        return FALSE;
    }
    DWORD has_original = *(DWORD *)present.data;
    registry_value_free(&present);
    if (has_original > 1) {
        RegCloseKey(key);
        return FALSE;
    }
    if (has_original) {
        ok = registry_read_value(key, L"OriginalType", &type);
        if (!ok || !type.present || type.type != REG_DWORD ||
            type.size != sizeof(DWORD)) {
            registry_value_free(&type);
            RegCloseKey(key);
            return FALSE;
        }
        DWORD original_type = *(DWORD *)type.data;
        registry_value_free(&type);
        if (original_type != REG_SZ && original_type != REG_EXPAND_SZ) {
            RegCloseKey(key);
            return FALSE;
        }
        RegistryValue data = { 0 };
        ok = registry_read_value(key, L"OriginalData", &data);
        if (!ok || !data.present || data.type != REG_BINARY ||
            !data.size || data.size % sizeof(WCHAR) ||
            !wmemchr((const WCHAR *)data.data, L'\0', data.size / sizeof(WCHAR))) {
            registry_value_free(&data);
            registry_value_free(original);
            RegCloseKey(key);
            return FALSE;
        }
        data.type = original_type;
        *original = data;
    }
    *valid = TRUE;
    RegCloseKey(key);
    return TRUE;
}

static BOOL clear_legacy_saver_backup(void) {
    HKEY key;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, SAVER_STATE_KEY, 0,
                                   KEY_SET_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    BOOL ok = write_registry_selection(key, L"BackupValid", NULL);
    if (ok) {
        RegDeleteValueW(key, L"OriginalPresent");
        RegDeleteValueW(key, L"OriginalType");
        RegDeleteValueW(key, L"OriginalData");
    }
    RegCloseKey(key);
    return ok;
}

/* Each normalized saver path names an atomic backup. REG_NONE represents a previous absent selection. */
static BOOL read_owned_saver_backup(const WCHAR *owner, RegistryValue *value) {
    *value = (RegistryValue){0};
    if (!*owner) return TRUE;
    HKEY key;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, OWNED_SAVER_KEY, 0, KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    BOOL ok = registry_read_value(key, owner, value);
    RegCloseKey(key);
    return ok && (!value->present || (value->type == REG_NONE && !value->size) || registry_is_string(value));
}

static BOOL write_owned_saver_backup(const WCHAR *owner, const RegistryValue *original) {
    HKEY key;
    LSTATUS result = original
        ? RegCreateKeyExW(HKEY_CURRENT_USER, OWNED_SAVER_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL)
        : RegOpenKeyExW(HKEY_CURRENT_USER, OWNED_SAVER_KEY, 0, KEY_SET_VALUE, &key);
    if (!original && result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    const RegistryValue absent = { .type = REG_NONE, .present = TRUE };
    BOOL ok = write_registry_selection(key, owner, original && !original->present ? &absent : original);
    RegCloseKey(key);
    return ok;
}

static BOOL can_adopt_legacy_backup(const WCHAR *current, BOOL selected) {
    if (selected) return TRUE;
    const WCHAR *leaf = wcsrchr(current, L'\\');
    if (!leaf || _wcsicmp(leaf + 1, L"asciiwall.scr")) return FALSE;
    WCHAR sibling[MAX_PATH];
    wmemcpy(sibling, current, leaf + 1 - current);
    wcscpy(sibling + (leaf + 1 - current), L"asciiwall.exe");
    DWORD attributes = GetFileAttributesW(sibling);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL saver_selection_unchanged(HKEY desktop, const RegistryValue *expected) {
    RegistryValue current;
    if (!registry_read_value(desktop, L"SCRNSAVE.EXE", &current)) return FALSE;
    BOOL same = current.present == expected->present && (!current.present ||
        (current.type == expected->type && current.size == expected->size &&
         !memcmp(current.data, expected->data, current.size)));
    registry_value_free(&current);
    return same;
}

BOOL screensaver_get(BOOL *on) {
    if (ASCIIWALL_DEV) { *on = FALSE; return FALSE; }
    WCHAR current[MAX_PATH], target[MAX_PATH];
    RegistryValue raw = { 0 };
    HKEY desktop;
    *on = FALSE;
    if (!open_desktop_key(KEY_QUERY_VALUE, &desktop)) return FALSE;
    BOOL ok = read_screensaver_selection(desktop, current, ARRAYSIZE(current), &raw);
    RegCloseKey(desktop);
    registry_value_free(&raw);
    if (!ok || !screensaver_path(target, ARRAYSIZE(target))) return FALSE;
    *on = current[0] && path_equal(current, target);
    return TRUE;
}

static BOOL update_screensaver(const WCHAR *target, BOOL on, const WCHAR *previous_family, BOOL *selection_changed) {
    WCHAR current[MAX_PATH];
    RegistryValue raw = {0}, active_backup = {0}, target_backup = {0};
    HKEY desktop, writer = NULL;
    if (!open_desktop_key(KEY_QUERY_VALUE, &desktop)) return FALSE;
    BOOL ok = FALSE;
    if (!read_screensaver_selection(desktop, current, ARRAYSIZE(current), &raw)) goto done;
    if (previous_family && !previous_package_path(current, target, previous_family)) {
        ok = TRUE;
        goto done;
    }
    BOOL selected = current[0] && path_equal(current, target);
    if (!on && !selected) {
        ok = read_owned_saver_backup(target, &target_backup) &&
            (!target_backup.present || write_owned_saver_backup(target, NULL));
        goto done;
    }
    if (!read_owned_saver_backup(current, &active_backup)) goto done;
    BOOL has_owned = active_backup.present, has_legacy = FALSE;
    if (!has_owned && can_adopt_legacy_backup(current, selected) &&
        !read_legacy_saver_backup(&has_legacy, &active_backup)) goto done;

    if (!on) {
        const RegistryValue *restore = active_backup.present && active_backup.type != REG_NONE ? &active_backup : NULL;
        if (!open_desktop_key(KEY_SET_VALUE, &writer) || !saver_selection_unchanged(desktop, &raw) ||
            !write_registry_selection(writer, L"SCRNSAVE.EXE", restore)) goto done;
        *selection_changed = TRUE;
        ok = has_legacy ? clear_legacy_saver_backup() : write_owned_saver_backup(target, NULL);
        goto done;
    }

    if (selected) {
        ok = !has_legacy || (write_owned_saver_backup(target, &active_backup) && clear_legacy_saver_backup());
        goto done;
    }
    if (!open_desktop_key(KEY_SET_VALUE, &writer) || !read_owned_saver_backup(target, &target_backup) ||
        !write_owned_saver_backup(target, has_owned || has_legacy ? &active_backup : &raw)) goto done;
    const RegistryValue selection = { REG_SZ, (DWORD)((wcslen(target) + 1) * sizeof(WCHAR)), (BYTE *)target, TRUE };
    if (!saver_selection_unchanged(desktop, &raw) || !write_registry_selection(writer, L"SCRNSAVE.EXE", &selection)) {
        write_owned_saver_backup(target, target_backup.present ? &target_backup : NULL);
        goto done;
    }
    *selection_changed = TRUE;
    if (has_owned) ok = write_owned_saver_backup(current, NULL);
    else if (has_legacy) ok = clear_legacy_saver_backup();
    else ok = TRUE;

done:
    registry_value_free(&target_backup);
    registry_value_free(&active_backup);
    registry_value_free(&raw);
    if (writer) RegCloseKey(writer);
    RegCloseKey(desktop);
    return ok;
}

BOOL screensaver_set(BOOL on) {
    if (ASCIIWALL_DEV) return FALSE;
    WCHAR target[MAX_PATH];
    if (!screensaver_path(target, ARRAYSIZE(target))) return FALSE;
    HANDLE mutex = lock_windows_settings();
    if (!mutex) return FALSE;
    BOOL changed = FALSE;
    BOOL ok = update_screensaver(target, on, NULL, &changed);
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    if (changed) notify_screensaver_change();
    return ok;
}

static void refresh_package_registrations(const WCHAR *family) {
    WCHAR exe[MAX_PATH], saver[MAX_PATH];
    if (!startup_executable(exe, FALSE) || !screensaver_path(saver, ARRAYSIZE(saver))) return;
    HANDLE mutex = lock_windows_settings();
    if (!mutex) return;
    package_startup(exe, family, STARTUP_QUERY);
    BOOL changed = FALSE;
    update_screensaver(saver, TRUE, family, &changed);
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    if (changed) notify_screensaver_change();
}

void refresh_windows_package_registrations(void) {
    if (ASCIIWALL_DEV) return;
    WCHAR family[MAX_PATH];
    UINT32 length = ARRAYSIZE(family);
    if (GetCurrentPackageFamilyName(&length, family) == ERROR_SUCCESS) refresh_package_registrations(family);
}

BOOL screensaver_start_now(void) {
    WCHAR path[MAX_PATH], directory[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, directory, ARRAYSIZE(directory));
    if (!length || length >= ARRAYSIZE(directory)) return FALSE;
    WCHAR *slash = wcsrchr(directory, L'\\');
    if (!slash) return FALSE;
    *slash = 0;
    if (!join_path(path, ARRAYSIZE(path), directory, ASCIIWALL_SAVER))
        return FALSE;
    DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
        return FALSE;
    return (INT_PTR)ShellExecuteW(NULL, L"open", path, L"/s", directory, SW_SHOWNORMAL) > 32;
}
