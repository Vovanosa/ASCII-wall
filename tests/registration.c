#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>

static LRESULT WINAPI no_broadcast(HWND hwnd, UINT message, WPARAM wp, LPARAM lp,
    UINT flags, UINT timeout, PDWORD_PTR result) {
    if (result) *result = 0;
    return TRUE;
}

static const WCHAR *module_override;
static BOOL wallpaper_exe_present, fail_saver_write;
static const WCHAR saver_module[] = L"C:\\AsciiWall test\\asciiwall.scr";
static const WCHAR wallpaper_module[] = L"C:\\AsciiWall test\\asciiwall.exe";
static const WCHAR second_wallpaper[] = L"C:\\Other AsciiWall copy\\asciiwall.exe";
static const WCHAR second_saver[] = L"C:\\Other AsciiWall copy\\asciiwall.scr";

static DWORD WINAPI test_module_filename(HMODULE module, LPWSTR path, DWORD capacity) {
    if (!module_override) return GetModuleFileNameW(module, path, capacity);
    size_t length = wcslen(module_override);
    if (length >= capacity) return 0;
    wcscpy(path, module_override);
    return (DWORD)length;
}

static DWORD WINAPI test_file_attributes(LPCWSTR path) {
    if (!lstrcmpW(path, wallpaper_module) || !lstrcmpW(path, second_wallpaper))
        return wallpaper_exe_present ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
    return GetFileAttributesW(path);
}

static LSTATUS WINAPI test_set_value(HKEY key, LPCWSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size) {
    if (fail_saver_write && !lstrcmpW(name, L"SCRNSAVE.EXE")) return ERROR_ACCESS_DENIED;
    return RegSetValueExW(key, name, reserved, type, data, size);
}

#define SendMessageTimeoutW no_broadcast
#define GetModuleFileNameW test_module_filename
#define GetFileAttributesW test_file_attributes
#define RegSetValueExW test_set_value
#include "../src/host/windows_registration.c"
#undef SendMessageTimeoutW
#undef GetModuleFileNameW
#undef GetFileAttributesW
#undef RegSetValueExW

static const WCHAR old_saver[] = L"%SystemRoot%\\System32\\old.scr";
static const WCHAR new_saver[] = L"C:\\NewSaver.scr";
static const WCHAR ambiguous_saver[] = L"C:\\Unidentified saver\\asciiwall.scr";

static BOOL has_value(HKEY key, const WCHAR *expected, DWORD type) {
    RegistryValue value = { 0 };
    BOOL valid = registry_read_value(key, L"SCRNSAVE.EXE", &value);
    if (valid && expected)
        valid = value.present && value.type == type &&
            value.size == (wcslen(expected) + 1) * sizeof(WCHAR) &&
            !memcmp(value.data, expected, value.size);
    else if (valid)
        valid = !value.present;
    registry_value_free(&value);
    return valid;
}

static BOOL select_saver(HKEY key, const WCHAR *saver, DWORD type) {
    return RegSetValueExW(key, L"SCRNSAVE.EXE", 0, type, (const BYTE *)saver,
                          (DWORD)((wcslen(saver) + 1) * sizeof(WCHAR))) == ERROR_SUCCESS;
}

static BOOL make_legacy_backup(void) {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, SAVER_STATE_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL)
        != ERROR_SUCCESS) return FALSE;
    DWORD present = 1, type = REG_EXPAND_SZ;
    BOOL ok = RegSetValueExW(key, L"OriginalPresent", 0, REG_DWORD, (BYTE *)&present, sizeof(present)) == ERROR_SUCCESS &&
        RegSetValueExW(key, L"OriginalType", 0, REG_DWORD, (BYTE *)&type, sizeof(type)) == ERROR_SUCCESS &&
        RegSetValueExW(key, L"OriginalData", 0, REG_BINARY, (const BYTE *)old_saver, sizeof(old_saver)) == ERROR_SUCCESS &&
        RegSetValueExW(key, L"BackupValid", 0, REG_DWORD, (BYTE *)&present, sizeof(present)) == ERROR_SUCCESS;
    RegCloseKey(key);
    return ok;
}

static BOOL has_legacy_backup(BOOL expected) {
    RegistryValue value;
    BOOL valid;
    BOOL ok = read_legacy_saver_backup(&valid, &value) && valid == expected;
    registry_value_free(&value);
    return ok;
}

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Registry check failed at line %d: expected %s, actual false\n", __LINE__, #condition); \
        goto done; \
    } \
} while (0)

int wmain(void) {
    int status = 1;
    HKEY root = NULL, desktop = NULL, run = NULL;
    BOOL overridden = FALSE, created = FALSE, enabled = FALSE;
    WCHAR sandbox[96], target[MAX_PATH];
    DWORD disposition = 0;
    swprintf(sandbox, ARRAYSIZE(sandbox), L"Software\\AsciiWall-RegistryFixture-%lu-%llu",
             GetCurrentProcessId(), (unsigned long long)GetTickCount64());
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, sandbox, 0, NULL, REG_OPTION_NON_VOLATILE,
                         KEY_ALL_ACCESS, NULL, &root, &disposition) == ERROR_SUCCESS);
    CHECK(disposition == REG_CREATED_NEW_KEY);
    created = TRUE;
    CHECK(RegOverridePredefKey(HKEY_CURRENT_USER, root) == ERROR_SUCCESS);
    overridden = TRUE;
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, DESKTOP_KEY, 0, NULL, REG_OPTION_VOLATILE, KEY_ALL_ACCESS,
                         NULL, &desktop, NULL) == ERROR_SUCCESS);
    CHECK(screensaver_path(target, ARRAYSIZE(target)));

    CHECK(autostart_get(&enabled) && !enabled);
    CHECK(autostart_set(TRUE) && autostart_get(&enabled) && enabled);
    CHECK(autostart_set(FALSE) && autostart_get(&enabled) && !enabled);
    CHECK(autostart_set(FALSE));
    module_override = saver_module;
    CHECK(!autostart_set(TRUE) && autostart_get(&enabled) && !enabled);
    wallpaper_exe_present = TRUE;
    CHECK(autostart_set(TRUE));
    CHECK(RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                        0, KEY_QUERY_VALUE, &run) == ERROR_SUCCESS);
    WCHAR command[MAX_PATH], expected[MAX_PATH];
    DWORD size = sizeof command;
    swprintf(expected, ARRAYSIZE(expected), L"\"%ls\"", wallpaper_module);
    CHECK(RegQueryValueExW(run, L"AsciiWall", NULL, NULL, (BYTE *)command, &size) == ERROR_SUCCESS);
    CHECK(!wcscmp(command, expected) && autostart_set(FALSE));
    module_override = NULL;

    CHECK(screensaver_get(&enabled) && !enabled && has_value(desktop, NULL, 0));
    CHECK(screensaver_set(TRUE) && screensaver_get(&enabled) && enabled);
    CHECK(has_value(desktop, target, REG_SZ) && screensaver_set(FALSE) && has_value(desktop, NULL, 0));
    CHECK(RegSetValueExW(desktop, L"SCRNSAVE.EXE", 0, REG_EXPAND_SZ,
                        (const BYTE *)old_saver, sizeof old_saver) == ERROR_SUCCESS);
    CHECK(screensaver_set(TRUE) && screensaver_set(TRUE) && has_value(desktop, target, REG_SZ));
    CHECK(screensaver_set(FALSE) && has_value(desktop, old_saver, REG_EXPAND_SZ));
    CHECK(screensaver_set(TRUE));
    CHECK(RegSetValueExW(desktop, L"SCRNSAVE.EXE", 0, REG_SZ,
                        (const BYTE *)new_saver, sizeof new_saver) == ERROR_SUCCESS);
    CHECK(screensaver_set(FALSE) && has_value(desktop, new_saver, REG_SZ));

    module_override = wallpaper_module;
    CHECK(autostart_set(TRUE));
    module_override = second_wallpaper;
    CHECK(autostart_get(&enabled) && !enabled && autostart_set(FALSE));
    module_override = wallpaper_module;
    CHECK(autostart_get(&enabled) && enabled);
    module_override = second_wallpaper;
    CHECK(autostart_set(TRUE) && autostart_get(&enabled) && enabled);
    module_override = wallpaper_module;
    CHECK(autostart_set(FALSE) && autostart_get(&enabled) && !enabled);
    module_override = second_wallpaper;
    CHECK(autostart_get(&enabled) && enabled && autostart_set(FALSE));

    CHECK(select_saver(desktop, old_saver, REG_EXPAND_SZ));
    module_override = wallpaper_module;
    CHECK(screensaver_set(TRUE) && has_value(desktop, saver_module, REG_SZ));
    module_override = second_wallpaper;
    CHECK(screensaver_set(FALSE) && has_value(desktop, saver_module, REG_SZ));
    module_override = wallpaper_module;
    CHECK(screensaver_set(FALSE) && has_value(desktop, old_saver, REG_EXPAND_SZ));

    for (int remove_inactive_first = 0; remove_inactive_first <= 1; remove_inactive_first++) {
        module_override = wallpaper_module;
        CHECK(screensaver_set(TRUE));
        module_override = second_wallpaper;
        CHECK(screensaver_set(TRUE) && has_value(desktop, second_saver, REG_SZ));
        if (remove_inactive_first) {
            module_override = wallpaper_module;
            CHECK(screensaver_set(FALSE) && has_value(desktop, second_saver, REG_SZ));
        }
        module_override = second_wallpaper;
        CHECK(screensaver_set(FALSE) && has_value(desktop, old_saver, REG_EXPAND_SZ));
        module_override = wallpaper_module;
        CHECK(screensaver_set(FALSE) && has_value(desktop, old_saver, REG_EXPAND_SZ));
    }

    CHECK(write_registry_selection(desktop, L"SCRNSAVE.EXE", NULL) && screensaver_set(TRUE));
    module_override = second_wallpaper;
    CHECK(screensaver_set(TRUE) && has_value(desktop, second_saver, REG_SZ));
    CHECK(screensaver_set(FALSE) && has_value(desktop, NULL, 0));
    CHECK(select_saver(desktop, old_saver, REG_EXPAND_SZ));
    module_override = wallpaper_module;

    CHECK(screensaver_set(TRUE));
    module_override = second_wallpaper;
    fail_saver_write = TRUE;
    CHECK(!screensaver_set(TRUE) && has_value(desktop, saver_module, REG_SZ));
    fail_saver_write = FALSE;
    CHECK(screensaver_set(FALSE) && has_value(desktop, saver_module, REG_SZ));
    module_override = wallpaper_module;
    CHECK(screensaver_set(FALSE) && has_value(desktop, old_saver, REG_EXPAND_SZ));

    CHECK(screensaver_set(TRUE) && select_saver(desktop, new_saver, REG_SZ));
    module_override = second_wallpaper;
    CHECK(screensaver_set(TRUE));
    module_override = wallpaper_module;
    CHECK(screensaver_set(FALSE) && has_value(desktop, second_saver, REG_SZ));
    module_override = second_wallpaper;
    CHECK(screensaver_set(FALSE) && has_value(desktop, new_saver, REG_SZ));

    CHECK(make_legacy_backup() && select_saver(desktop, saver_module, REG_SZ));
    CHECK(screensaver_set(FALSE) && has_legacy_backup(TRUE));
    CHECK(screensaver_set(TRUE) && has_value(desktop, second_saver, REG_SZ) && has_legacy_backup(FALSE));
    CHECK(screensaver_set(FALSE) && has_value(desktop, old_saver, REG_EXPAND_SZ));

    CHECK(make_legacy_backup() && select_saver(desktop, ambiguous_saver, REG_SZ));
    CHECK(screensaver_set(TRUE) && has_value(desktop, second_saver, REG_SZ) && has_legacy_backup(TRUE));
    CHECK(screensaver_set(FALSE) && has_value(desktop, ambiguous_saver, REG_SZ) && has_legacy_backup(TRUE));

    static const WCHAR older_package[] =
        L"C:\\Program Files\\WindowsApps\\VovaMykhailiuk.AsciiWall_0.2.5.0_x64__z4mew4smezehg\\asciiwall.exe";
    static const WCHAR current_package[] =
        L"C:\\Program Files\\WindowsApps\\VovaMykhailiuk.AsciiWall_0.2.6.0_x64__z4mew4smezehg\\asciiwall.exe";
    static const WCHAR family[] = L"VovaMykhailiuk.AsciiWall_z4mew4smezehg";
    CHECK(select_saver(desktop, old_saver, REG_EXPAND_SZ));
    module_override = older_package;
    CHECK(autostart_set(TRUE) && screensaver_set(TRUE));
    module_override = current_package;
    refresh_package_registrations(L"OtherApp_z4mew4smezehg");
    CHECK(autostart_get(&enabled) && !enabled && screensaver_get(&enabled) && !enabled);
    refresh_package_registrations(family);
    refresh_package_registrations(family);
    CHECK(autostart_get(&enabled) && enabled && screensaver_get(&enabled) && enabled);
    CHECK(screensaver_set(FALSE) && has_value(desktop, old_saver, REG_EXPAND_SZ));
    CHECK(autostart_set(FALSE));
    refresh_package_registrations(family);
    CHECK(autostart_get(&enabled) && !enabled && has_value(desktop, old_saver, REG_EXPAND_SZ));

    status = 0;
done:
    if (run) RegCloseKey(run);
    if (desktop) RegCloseKey(desktop);
    if (overridden && RegOverridePredefKey(HKEY_CURRENT_USER, NULL) != ERROR_SUCCESS) return 1;
    if (root) RegCloseKey(root);
    if (created && RegDeleteTreeW(HKEY_CURRENT_USER, sandbox) != ERROR_SUCCESS) return 1;
    if (!status) puts("Isolated startup and screensaver ownership, transfers, rollback, and legacy backup checks passed");
    return status;
}
