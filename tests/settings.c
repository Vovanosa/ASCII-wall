#define COBJMACROS
#include <assert.h>
#include <windows.h>

static RECT test_work_area;

static BOOL monitor_info(HMONITOR monitor, LPMONITORINFO info) {
    if (!GetMonitorInfoW(monitor, info)) return FALSE;
    if (!IsRectEmpty(&test_work_area)) info->rcWork = test_work_area;
    return TRUE;
}

#define GetMonitorInfoW monitor_info
#include "../src/settings_ui.c"
#undef GetMonitorInfoW
#include <oleacc.h>

static int reloads, startup_writes, saver_writes;
static void reload(void) { reloads++; }
static BOOL write_startup(BOOL enabled) { startup_writes++; return enabled; }
static BOOL write_saver(BOOL enabled) { saver_writes++; return enabled; }

static double draft(const WCHAR *key) {
    int i = find_control(key);
    assert(i >= 0);
    return s_controls[i].draft;
}

static void write_bytes(const WCHAR *path, const char *bytes) {
    FILE *out = _wfopen(path, L"wb");
    assert(out && fputs(bytes, out) >= 0 && fclose(out) == 0);
}

static void check_accessible_name(HWND control, const WCHAR *expected) {
    IAccessible *accessible = NULL;
    assert(SUCCEEDED(AccessibleObjectFromWindow(control, OBJID_CLIENT, &IID_IAccessible, (void **)&accessible)));
    VARIANT self = { .vt = VT_I4, .lVal = CHILDID_SELF };
    BSTR name = NULL;
    assert(SUCCEEDED(IAccessible_get_accName(accessible, self, &name)) && name);
    assert(!wcscmp(name, expected));
    SysFreeString(name);
    IAccessible_Release(accessible);
}

int wmain(void) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WCHAR directory[MAX_PATH], ini[MAX_PATH], profile[MAX_PATH], invalid[MAX_PATH];
    WCHAR name[48];
    swprintf(name, ARRAYSIZE(name), L"build\\settings-test-%lu-%llu",
             GetCurrentProcessId(), (unsigned long long)GetTickCount64());
    DWORD length = GetFullPathNameW(name, ARRAYSIZE(directory), directory, NULL);
    assert(length && length < ARRAYSIZE(directory));
    assert(CreateDirectoryW(directory, NULL));
    assert(swprintf(ini, ARRAYSIZE(ini), L"%ls\\settings.ini", directory) > 0);
    assert(swprintf(profile, ARRAYSIZE(profile), L"%ls\\saved.awpreset", directory) > 0);
    assert(swprintf(invalid, ARRAYSIZE(invalid), L"%ls\\invalid.awpreset", directory) > 0);
    write_bytes(ini, "[engine]\nfps=23\nfps_battery=9\nscene=scenes\\campfire.lua\n"
                     "[scene]\nsize=2\nsnow_density=1.3\ntree_count=8\nlegacy_unknown=12\n"
                     "mouse_fire_power=1.037\n");
    assert(settings_ui_init(GetModuleHandleW(NULL)));
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(s_window && s_current_page == PAGE_PRESETS && !IsWindowEnabled(s_save));
    assert(GetNextDlgTabItem(s_window, s_search_edit, FALSE) == s_nav[0]);
    check_accessible_name(s_search_edit, L"Search settings");
    assert(!s_controls[find_control(L"moon_phase")].value_hwnd);
    assert(draft(L"moon_phase") == 0 && draft(L"fps") == 23 && selected_scene_size() == 2);
    SendMessageW(s_preset_buttons[1], BM_CLICK, 0, 0);
    assert(draft(L"moon_phase") == 1 && draft(L"fps") == 23 && draft(L"tree_count") == 8);
    assert(IsWindowEnabled(s_save) && GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 0);

    SetWindowTextW(s_search_edit, L"  FPS battery  ");
    assert(s_search_match_count == 1 &&
           !wcscmp(s_search_targets[s_search_matches[0]].key, L"fps_battery"));
    SetWindowTextW(s_search_edit, L"battery fps");
    assert(s_search_match_count == 1 &&
           !wcscmp(s_search_targets[s_search_matches[0]].key, L"fps_battery"));
    SetWindowTextW(s_search_edit, L"moon phase");
    assert(s_current_category == CATEGORY_SEARCH && s_search_match_count == 1);
    SendMessageW(s_search_result_buttons[0], BM_CLICK, 0, 0);
    assert(s_current_page == PAGE_SKY && IsWindowVisible(s_controls[find_control(L"moon_phase")].value_hwnd));
    check_accessible_name(s_controls[find_control(L"moon_size")].value_hwnd, L"Moon size");
    int moon = find_control(L"moon_phase");
    HWND moon_choice = s_controls[moon].value_hwnd;
    SendMessageW(moon_choice, CB_SETCURSEL, 2, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_VALUE_BASE + moon, CBN_SELCHANGE), (LPARAM)moon_choice);
    assert(draft(L"moon_phase") == 2);
    show_page(PAGE_WEATHER);
    SendMessageW(s_section_preset, CB_SETCURSEL, 3, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_SECTION_PRESET, CBN_SELCHANGE), (LPARAM)s_section_preset);
    double stars = draft(L"stars_density");
    SendMessageW(s_section_apply, BM_CLICK, 0, 0);
    assert(fabs(draft(L"snow_density") - 2.6) < 0.0001 && draft(L"moon_phase") == 2
           && draft(L"stars_density") == stars);
    PresetDraft imported;
    write_bytes(invalid, "AsciiWall preset 1\nsize=3\n");
    assert(parse_preset(invalid, &imported));
    assert(imported.pages == ((1U << PAGE_SIZE) | (1U << PAGE_FIRE) | (1U << PAGE_TREES)));
    apply_preset_draft(&imported);
    assert(selected_scene_size() == 3 && draft(L"tree_count") == 6 && fabs(draft(L"fire_width") - 1.55) < 0.0001);
    write_bytes(invalid, "AsciiWall preset 1\nsize=3\ntree_count=9\n");
    assert(parse_preset(invalid, &imported));
    apply_preset_draft(&imported);
    assert(draft(L"tree_count") == 9 && fabs(draft(L"fire_width") - 1.55) < 0.0001);
    show_page(PAGE_SIZE);
    SendMessageW(s_size_combo, CB_SETCURSEL, 2, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_SIZE_COMBO, CBN_SELCHANGE), (LPARAM)s_size_combo);
    assert(draft(L"tree_count") == 6 && fabs(draft(L"snow_density") - 2.6) < 0.0001);

    assert(write_preset_file(profile));
    assert(parse_preset(profile, &imported));
    assert(imported.size == 3 && !imported.has_value[find_control(L"fps")]);
    assert(imported.values[find_control(L"moon_phase")] == 2);
    const char *bad[] = {
        "AsciiWall preset 1\nfps=60\n", "AsciiWall preset 1\nscene=foo.lua\n",
        "AsciiWall preset 1\nmoon_phase=9\n", "AsciiWall preset 1\nmoon_phase=1.5\n",
        "AsciiWall preset 1\nmoon_phase=2\nmoon_phase=1\n", "AsciiWall preset 2\nmoon_phase=2\n",
    };
    for (int i = 0; i < ARRAYSIZE(bad); i++) {
        write_bytes(invalid, bad[i]);
        assert(!parse_preset(invalid, &imported));
    }
    assert(parse_preset(profile, &imported));
    apply_scene_preset(0);
    apply_preset_draft(&imported);
    assert(draft(L"moon_phase") == 2 && draft(L"fps") == 23);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 2);
    assert(GetPrivateProfileIntW(L"scene", L"legacy_unknown", 0, ini) == 12);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 23);
    WCHAR raw[32];
    GetPrivateProfileStringW(L"scene", L"mouse_fire_power", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"1.037"));
    assert(reloads == 1 && startup_writes == 0 && saver_writes == 0 && !IsWindowEnabled(s_save));
    HMONITOR monitor = MonitorFromWindow(s_window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info = { .cbSize = sizeof info };
    assert(GetMonitorInfoW(monitor, &info));
    RECT scaled = fit_settings(monitor, max(192, GetDpiForWindow(s_window)));
    RECT work = info.rcWork;
    assert(scaled.left >= work.left && scaled.top >= work.top
           && scaled.right <= work.right && scaled.bottom <= work.bottom);
    test_work_area = (RECT){ work.left, work.top, work.left + 750, work.top + 460 };
    SendMessageW(s_window, WM_DISPLAYCHANGE, 32, MAKELPARAM(800, 480));
    RECT window, save;
    assert(GetWindowRect(s_window, &window) && GetWindowRect(s_save, &save));
    assert(window.left >= test_work_area.left && window.top >= test_work_area.top
           && window.right <= test_work_area.right && window.bottom <= test_work_area.bottom);
    assert(save.left >= window.left && save.top >= window.top
           && save.right <= window.right && save.bottom <= window.bottom);
    test_work_area.bottom -= 50;
    SendMessageW(s_window, WM_SETTINGCHANGE, SPI_SETWORKAREA, 0);
    assert(GetWindowRect(s_window, &window) && window.bottom <= test_work_area.bottom);
    SetRectEmpty(&test_work_area);
    settings_ui_close();
    assert(!s_window && !s_child_count && !s_fonts[FONT_BODY]);
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(draft(L"moon_phase") == 2 && !IsWindowEnabled(s_save));
    SendMessageW(s_preset_buttons[0], BM_CLICK, 0, 0);
    assert(draft(L"moon_phase") == 0 && IsWindowEnabled(s_save));
    SendMessageW(s_cancel, BM_CLICK, 0, 0);
    assert(!s_window && GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 2);

    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    SendMessageW(s_preset_buttons[1], BM_CLICK, 0, 0);
    assert(draft(L"moon_phase") == 1 && draft(L"fps") == 23);
    assert(WritePrivateProfileStringW(L"engine", L"fps", L"31", ini));
    assert(WritePrivateProfileStringW(L"engine", L"mouse_interactions", L"0", ini));
    assert(WritePrivateProfileStringW(L"scene", L"moon_phase", L"3", ini));
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 1);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 31 && draft(L"fps") == 31);
    assert(GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, ini) == 0 && !checked(s_mouse_interactions));
    assert(reloads == 2 && !IsWindowEnabled(s_save));
    settings_ui_close();

    write_bytes(ini, "[scene]\ncloud_coverage=0.04\nmouse_fire_power=1.037\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(draft(L"cloud_coverage") == 0 && !IsWindowEnabled(s_save));
    SendMessageW(s_preset_buttons[0], BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_save));
    SendMessageW(s_save, BM_CLICK, 0, 0);
    GetPrivateProfileStringW(L"scene", L"cloud_coverage", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"0.0"));
    GetPrivateProfileStringW(L"scene", L"mouse_fire_power", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"1.037") && !IsWindowEnabled(s_save));
    settings_ui_close();
    assert(DeleteFileW(ini));
    assert(DeleteFileW(profile));
    assert(DeleteFileW(invalid));
    assert(RemoveDirectoryW(directory));
    puts("Native settings, presets, search, scoped changes, atomic save, and cancel passed");
    return 0;
}
