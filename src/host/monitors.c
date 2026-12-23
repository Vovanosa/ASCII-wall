#include "monitors.h"
#include <stdlib.h>
#include <wchar.h>

// Playback uses one clock for all displays. Windows reports 0 or 1 for an unknown rate.
int primary_refresh_hz(void) {
    DEVMODEW mode = { .dmSize = sizeof mode };
    if (EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &mode) &&
        mode.dmDisplayFrequency > 1 && mode.dmDisplayFrequency <= 32767)
        return (int)mode.dmDisplayFrequency;
    return FALLBACK_REFRESH_HZ;
}

static WCHAR session_prefix[64];

static void initialize_session_prefix(void) {
    if (!session_prefix[0])
        swprintf(session_prefix, ARRAYSIZE(session_prefix), L"session:%lu:%llu:",
                 GetCurrentProcessId(), (unsigned long long)GetTickCount64());
}

static BOOL CALLBACK add_display(HMONITOR handle, HDC dc, LPRECT bounds, LPARAM data) {
    DesktopDisplays *displays = (DesktopDisplays *)data;
    MONITORINFOEXW info = { .cbSize = sizeof info };
    if (!GetMonitorInfoW(handle, (MONITORINFO *)&info) || IsRectEmpty(&info.rcMonitor)) return TRUE;
    DISPLAY_DEVICEW device = { .cb = sizeof device };
    if (EnumDisplayDevicesW(info.szDevice, 0, &device, 0) &&
        (device.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER)) return TRUE;
    DesktopDisplay *items = realloc(displays->items, (displays->count + 1) * sizeof *items);
    if (!items) return FALSE;
    displays->items = items;
    DesktopDisplay *item = &items[displays->count++];
    *item = (DesktopDisplay){ .handle = handle, .bounds = info.rcMonitor, .work = info.rcWork,
        .primary = !!(info.dwFlags & MONITORINFOF_PRIMARY) };
    wcscpy(item->device, info.szDevice);
    return TRUE;
}

static int compare_paths(const void *left, const void *right) {
    const DISPLAYCONFIG_TARGET_DEVICE_NAME *a = left, *b = right;
    return _wcsicmp(a->monitorDevicePath, b->monitorDevicePath);
}

static void identify_display(DesktopDisplay *display, const DISPLAYCONFIG_PATH_INFO *paths,
                             UINT32 count, DISPLAYCONFIG_TARGET_DEVICE_NAME *targets) {
    BOOL complete = TRUE;
    for (UINT32 i = 0; i < count; i++) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source = { .header = {
            .type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, .size = sizeof source,
            .adapterId = paths[i].sourceInfo.adapterId, .id = paths[i].sourceInfo.id } };
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS ||
            _wcsicmp(source.viewGdiDeviceName, display->device)) continue;
        DISPLAYCONFIG_TARGET_DEVICE_NAME *target = &targets[display->outputs++];
        *target = (DISPLAYCONFIG_TARGET_DEVICE_NAME){ .header = {
            .type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, .size = sizeof *target,
            .adapterId = paths[i].targetInfo.adapterId, .id = paths[i].targetInfo.id } };
        if (DisplayConfigGetDeviceInfo(&target->header) != ERROR_SUCCESS ||
            !target->monitorDevicePath[0]) complete = FALSE;
    }
    if (!display->outputs) return;
    if (display->outputs > 1)
        swprintf(display->name, ARRAYSIZE(display->name), L"Mirrored displays (%u)", display->outputs);
    else if (targets[0].monitorFriendlyDeviceName[0])
        wcscpy(display->name, targets[0].monitorFriendlyDeviceName);
    if (!complete) return;
    if (display->outputs > 1)
        wcscpy(display->preferred_target, targets[0].monitorDevicePath);
    qsort(targets, display->outputs, sizeof *targets, compare_paths);
    for (UINT i = 0; i < display->outputs; i++) {
        size_t used = wcslen(display->identity);
        const WCHAR *path = targets[i].monitorDevicePath;
        if (used + wcslen(path) + 2 > ARRAYSIZE(display->identity)) {
            display->identity[0] = 0;
            return;
        }
        if (used) wcscat(display->identity, L"|");
        wcscat(display->identity, path);
    }
}

static int compare_displays(const void *left, const void *right) {
    const DesktopDisplay *a = left, *b = right;
    if (a->primary != b->primary) return a->primary ? -1 : 1;
    if (a->bounds.left != b->bounds.left) return a->bounds.left < b->bounds.left ? -1 : 1;
    if (a->bounds.top != b->bounds.top) return a->bounds.top < b->bounds.top ? -1 : 1;
    return _wcsicmp(a->device, b->device);
}

BOOL desktop_displays_read(DesktopDisplays *displays) {
    *displays = (DesktopDisplays){0};
    if (!EnumDisplayMonitors(NULL, NULL, add_display, (LPARAM)displays) || !displays->count) {
        desktop_displays_free(displays);
        return FALSE;
    }
    const UINT32 flags = QDC_ONLY_ACTIVE_PATHS | QDC_VIRTUAL_MODE_AWARE;
    for (int attempt = 0; attempt < 3; attempt++) {
        UINT32 count, mode_count;
        if (GetDisplayConfigBufferSizes(flags, &count, &mode_count) != ERROR_SUCCESS || !count) break;
        DISPLAYCONFIG_PATH_INFO *paths = calloc(count, sizeof *paths);
        DISPLAYCONFIG_MODE_INFO *modes = calloc(mode_count, sizeof *modes);
        DISPLAYCONFIG_TARGET_DEVICE_NAME *targets = calloc(count, sizeof *targets);
        LONG result = paths && modes && targets
            ? QueryDisplayConfig(flags, &count, paths, &mode_count, modes, NULL) : ERROR_OUTOFMEMORY;
        if (result == ERROR_SUCCESS)
            for (size_t i = 0; i < displays->count; i++)
                identify_display(&displays->items[i], paths, count, targets);
        free(targets);
        free(modes);
        free(paths);
        if (result != ERROR_INSUFFICIENT_BUFFER) break;
    }
    qsort(displays->items, displays->count, sizeof *displays->items, compare_displays);
    for (size_t i = 0; i < displays->count; i++) {
        DesktopDisplay *item = &displays->items[i];
        if (item->identity[0] || item->outputs > 1) continue;
        DISPLAY_DEVICEW target = { .cb = sizeof target };
        DISPLAY_DEVICEW second = { .cb = sizeof second };
        if (EnumDisplayDevicesW(item->device, 0, &target, EDD_GET_DEVICE_INTERFACE_NAME) &&
            (target.StateFlags & DISPLAY_DEVICE_ACTIVE) &&
            !EnumDisplayDevicesW(item->device, 1, &second, EDD_GET_DEVICE_INTERFACE_NAME))
            wcscpy(item->identity, target.DeviceID);
    }
    for (size_t i = 0; i < displays->count; i++) {
        DesktopDisplay *item = &displays->items[i];
        if (!item->name[0]) swprintf(item->name, ARRAYSIZE(item->name), L"Display %zu", i + 1);
        if (!item->identity[0]) continue;
        BOOL duplicate = FALSE;
        for (size_t j = i + 1; j < displays->count; j++) {
            if (_wcsicmp(item->identity, displays->items[j].identity)) continue;
            displays->items[j].identity[0] = 0;
            duplicate = TRUE;
        }
        if (duplicate) item->identity[0] = 0;
    }
    initialize_session_prefix();
    for (size_t i = 0; i < displays->count; i++) {
        DesktopDisplay *item = &displays->items[i];
        if (!item->identity[0])
            swprintf(item->identity, ARRAYSIZE(item->identity), L"%ls%ls:%p",
                     session_prefix, item->device, (void *)item->handle);
    }
    return TRUE;
}

void desktop_displays_free(DesktopDisplays *displays) {
    free(displays->items);
    *displays = (DesktopDisplays){0};
}

void monitor_profile_section(unsigned number, WCHAR section[MONITOR_SECTION_LENGTH], BOOL scene) {
    swprintf(section, MONITOR_SECTION_LENGTH, scene ? L"monitor.%u.scene" : L"monitor.%u", number);
}

BOOL monitor_profiles_read(const WCHAR *ini, MonitorProfiles *profiles) {
    *profiles = (MonitorProfiles){ .shared = GetPrivateProfileIntW(L"monitors", L"shared", 1, ini) != 0,
        .wallpaper_scene = GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) };
    DWORD capacity = 512;
    WCHAR *sections = NULL;
    for (;;) {
        WCHAR *next = realloc(sections, capacity * sizeof *next);
        if (!next) { free(sections); return FALSE; }
        sections = next;
        if (GetPrivateProfileSectionNamesW(sections, capacity, ini) < capacity - 2) break;
        if (capacity >= 1024 * 1024) { free(sections); return FALSE; }
        capacity *= 2;
    }
    for (const WCHAR *section = sections; *section; section += wcslen(section) + 1) {
        if (_wcsnicmp(section, L"monitor.", 8) || section[8] < L'1' || section[8] > L'9') continue;
        WCHAR *end;
        unsigned long number = wcstoul(section + 8, &end, 10);
        if (*end || number >= UINT_MAX) continue;
        MonitorProfile item = { .number = (unsigned)number };
        if (!GetPrivateProfileStringW(section, L"identity", L"", item.identity,
                                      ARRAYSIZE(item.identity), ini)) continue;
        item.enabled = (int)GetPrivateProfileIntW(section, L"enabled", -1, ini);
        item.wallpaper_scene = GetPrivateProfileIntW(section, L"wallpaper_scene", 0, ini);
        UINT size = GetPrivateProfileIntW(section, L"symbol_size", 0, ini);
        if (size >= MIN_SYMBOL_SIZE && size <= MAX_SYMBOL_SIZE) item.symbol_size = (int)size;
        GetPrivateProfileStringW(section, L"name", L"", item.name, ARRAYSIZE(item.name), ini);
        MonitorProfile *next = realloc(profiles->items, (profiles->count + 1) * sizeof *next);
        if (!next) { free(sections); monitor_profiles_free(profiles); return FALSE; }
        profiles->items = next;
        profiles->items[profiles->count++] = item;
    }
    free(sections);
    return TRUE;
}

void monitor_profiles_free(MonitorProfiles *profiles) {
    free(profiles->items);
    *profiles = (MonitorProfiles){0};
}

const MonitorProfile *monitor_profile_find(const MonitorProfiles *profiles, const WCHAR *identity) {
    if (!*identity) return NULL;
    const MonitorProfile *found = NULL;
    for (size_t i = 0; i < profiles->count; i++) {
        if (_wcsicmp(identity, profiles->items[i].identity)) continue;
        if (found) return NULL;
        found = &profiles->items[i];
    }
    return found;
}

BOOL monitor_profile_enabled(const MonitorProfile *profile, const DesktopDisplay *display) {
    return profile && (profile->enabled == 0 || profile->enabled == 1)
        ? profile->enabled : display->primary;
}

BOOL monitor_profile_is_current(const MonitorProfile *profile) {
    initialize_session_prefix();
    return wcsncmp(profile->identity, L"session:", 8) ||
        !wcsncmp(profile->identity, session_prefix, wcslen(session_prefix));
}

BOOL monitor_display_enabled(const MonitorProfiles *profiles, const DesktopDisplay *display) {
    const MonitorProfile *profile = monitor_profile_find(profiles, display->identity);
    if ((profile && (profile->enabled == 0 || profile->enabled == 1)) || display->outputs < 2)
        return monitor_profile_enabled(profile, display);
    if (display->primary && *display->preferred_target)
        return monitor_profile_enabled(monitor_profile_find(profiles, display->preferred_target), display);
    if (display->primary) return TRUE;
    const WCHAR *target = display->identity;
    while (*target) {
        const WCHAR *separator = wcschr(target, L'|');
        size_t length = separator ? (size_t)(separator - target) : wcslen(target);
        for (size_t i = 0; i < profiles->count; i++)
            if (profiles->items[i].enabled == 1 && wcslen(profiles->items[i].identity) == length &&
                !_wcsnicmp(profiles->items[i].identity, target, length)) return TRUE;
        if (!separator) break;
        target = separator + 1;
    }
    return FALSE;
}

BOOL monitor_profile_write(const WCHAR *ini, const MonitorProfile *profile) {
    WCHAR section[MONITOR_SECTION_LENGTH], enabled[8], symbol_size[8], scene[16];
    monitor_profile_section(profile->number, section, FALSE);
    swprintf(enabled, ARRAYSIZE(enabled), L"%d", profile->enabled);
    BOOL custom_size = profile->symbol_size >= MIN_SYMBOL_SIZE && profile->symbol_size <= MAX_SYMBOL_SIZE;
    if (custom_size) swprintf(symbol_size, ARRAYSIZE(symbol_size), L"%d", profile->symbol_size);
    if (profile->wallpaper_scene) swprintf(scene, ARRAYSIZE(scene), L"%u", profile->wallpaper_scene);
    return WritePrivateProfileStringW(section, L"identity", profile->identity, ini)
        && WritePrivateProfileStringW(section, L"name", profile->name, ini)
        && WritePrivateProfileStringW(section, L"enabled", enabled, ini)
        && WritePrivateProfileStringW(section, L"symbol_size", custom_size ? symbol_size : NULL, ini)
        && WritePrivateProfileStringW(section, L"wallpaper_scene", profile->wallpaper_scene ? scene : NULL, ini);
}
