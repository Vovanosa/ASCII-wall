#define COBJMACROS
#include <assert.h>
#include <windows.h>
#include <commctrl.h>
#include "../src/host/monitors.h"

static RECT test_work_area;
static size_t test_display_count;

static BOOL test_displays(DesktopDisplays *displays) {
    if (!test_display_count) return desktop_displays_read(displays);
    static const DesktopDisplay fixtures[] = {
        { .bounds = {0, 0, 1920, 1080}, .work = {0, 0, 1920, 1040},
          .primary = TRUE, .name = L"Laptop display", .identity = L"fixture:laptop" },
        { .bounds = {-1280, -180, 0, 844}, .work = {-1280, -180, 0, 804},
          .name = L"Left display", .identity = L"fixture:left" },
        { .bounds = {240, -1000, 1060, 0}, .work = {240, -1000, 1060, 0},
          .name = L"Portrait display", .identity = L"fixture:portrait" }
    };
    assert(test_display_count <= ARRAYSIZE(fixtures));
    displays->count = test_display_count;
    displays->items = malloc(displays->count * sizeof *displays->items);
    assert(displays->items);
    memcpy(displays->items, fixtures, displays->count * sizeof *displays->items);
    return TRUE;
}

static BOOL monitor_info(HMONITOR monitor, LPMONITORINFO info) {
    if (!GetMonitorInfoW(monitor, info)) return FALSE;
    if (!IsRectEmpty(&test_work_area)) info->rcWork = test_work_area;
    return TRUE;
}

static HRESULT WINAPI test_store_dialog(const TASKDIALOGCONFIG *dialog, int *choice, int *radio, BOOL *verified);
#define TaskDialogIndirect test_store_dialog
#define GetMonitorInfoW monitor_info
#define desktop_displays_read test_displays
#include "../src/settings/settings_ui.c"
#undef desktop_displays_read
#undef GetMonitorInfoW
#undef TaskDialogIndirect
#include <oleacc.h>

static int reloads, startup_writes, saver_writes;
static BOOL update_supported = TRUE;
static StoreUpdateState update_start = STORE_UPDATE_CHECKING, update_result;
static int update_checks, manual_checks, update_cancels, store_opens;
static const WCHAR *expected_update_message;
static int expected_update_button, update_dialogs;

BOOL store_update_supported(void) { return update_supported; }
StoreUpdateState store_update_begin(HWND owner, BOOL manual) {
    assert(owner == s_window);
    if (manual) {
        manual_checks++;
        return update_start;
    }
    update_checks++;
    return STORE_UPDATE_CHECKING;
}
StoreUpdateState store_update_poll(HWND owner) { assert(owner == s_window); return update_result; }
void store_update_cancel(HWND owner) { assert(owner == s_window); update_cancels++; }
BOOL store_update_open_listing(HWND owner) { assert(owner == s_window); store_opens++; return TRUE; }

static HRESULT CALLBACK select_update_button(HWND dialog, UINT notification, WPARAM w, LPARAM l, LONG_PTR choice) {
    if (notification == TDN_CREATED) {
        assert(dialog != s_window && GetWindow(dialog, GW_OWNER) == s_window);
        assert(PostMessageW(dialog, TDM_CLICK_BUTTON, choice, 0));
    }
    return S_OK;
}

static HRESULT WINAPI test_store_dialog(const TASKDIALOGCONFIG *dialog, int *choice, int *radio, BOOL *verified) {
    assert(!wcscmp(dialog->pszWindowTitle, L"AsciiWall Updates"));
    assert(expected_update_message && !wcscmp(dialog->pszMainInstruction, expected_update_message));
    if (expected_update_button != IDOK) {
        assert(dialog->cButtons == 1 && dialog->pButtons[0].nButtonID == IDYES);
        assert(!wcscmp(dialog->pButtons[0].pszButtonText, L"Open Microsoft Store"));
    }
    TASKDIALOGCONFIG interactive = *dialog;
    interactive.pfCallback = select_update_button;
    interactive.lpCallbackData = expected_update_button;
    HRESULT hr = TaskDialogIndirect(&interactive, choice, radio, verified);
    assert(SUCCEEDED(hr) && *choice == expected_update_button);
    update_dialogs++;
    expected_update_message = NULL;
    return hr;
}

static void reload(void) { reloads++; }
static BOOL write_startup(BOOL enabled) { startup_writes++; return enabled; }
static BOOL write_saver(BOOL enabled) { saver_writes++; return enabled; }

static double draft(const WCHAR *key) {
    int i = setting_index(key);
    assert(i >= 0);
    return s_draft.values[i].draft;
}

static void select_choice(const WCHAR *key, int selection) {
    int index = setting_index(key);
    assert(index >= 0);
    HWND choice = s_controls[index].value_hwnd;
    assert(IsWindowVisible(choice) && SendMessageW(choice, CB_SETCURSEL, selection, 0) == selection);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_VALUE_BASE + index, CBN_SELCHANGE), (LPARAM)choice);
}

static void check_weather_options(const WCHAR *precipitation, int selected) {
    HWND weather = s_controls[SETTING_WEATHER].value_hwnd;
    WCHAR name[16];
    assert(IsWindowVisible(weather) && SendMessageW(weather, CB_GETCOUNT, 0, 0) == 2);
    assert(SendMessageW(weather, CB_GETLBTEXT, 0, (LPARAM)name) > 0 && !wcscmp(name, precipitation));
    assert(SendMessageW(weather, CB_GETLBTEXT, 1, (LPARAM)name) > 0 && !wcscmp(name, L"Clear"));
    assert(SendMessageW(weather, CB_GETCURSEL, 0, 0) == selected);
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
    assert(GetNextDlgTabItem(s_window, s_search_edit, FALSE) == s_store_version);
    assert(GetNextDlgTabItem(s_window, s_store_version, FALSE) == s_nav[0]);
    check_accessible_name(s_search_edit, L"Search settings");
    check_accessible_name(s_store_version, L"vdev. Check for updates");
    WCHAR tooltip[80];
    TOOLINFOW tool = { .cbSize = sizeof tool, .hwnd = s_window, .uId = (UINT_PTR)s_store_version, .lpszText = tooltip };
    assert(s_store_tooltip);
    SendMessageW(s_store_tooltip, TTM_GETTEXTW, ARRAYSIZE(tooltip), (LPARAM)&tool);
    assert(!wcscmp(tooltip, s_check_prompt));
    assert(update_checks == 1 && !update_dialogs && checked(s_auto_update));
    update_result = STORE_UPDATE_CURRENT;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(!update_dialogs);
    SetFocus(s_store_version);
    MSG check_enter = { .hwnd = s_store_version, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    assert(settings_ui_translate(&check_enter) && manual_checks == 1 && !update_dialogs);
    expected_update_message = L"AsciiWall is up to date.";
    expected_update_button = IDOK;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(update_dialogs == 1);

    expected_update_message = L"AsciiWall couldn't check for updates.";
    update_start = STORE_UPDATE_FAILED;
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    assert(manual_checks == 2 && update_dialogs == 2);
    update_start = STORE_UPDATE_CHECKING;
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    expected_update_message = L"AsciiWall couldn't check for updates.";
    update_result = STORE_UPDATE_FAILED;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(manual_checks == 3 && update_dialogs == 3);

    RECT version_before, version_after;
    assert(GetWindowRect(s_store_version, &version_before));
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    assert(manual_checks == 4 && update_dialogs == 3);
    expected_update_message = L"An AsciiWall update is available.";
    expected_update_button = IDYES;
    update_result = STORE_UPDATE_AVAILABLE;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(update_dialogs == 4 && store_opens == 1 && !IsWindowEnabled(s_save));
    assert(GetNextDlgTabItem(s_window, s_store_version, FALSE) == s_nav[0]);
    assert(GetWindowRect(s_store_version, &version_after) && EqualRect(&version_before, &version_after));
    update_result = STORE_UPDATE_IDLE;
    assert(!s_controls[setting_index(L"moon_phase")].value_hwnd);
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
    assert(s_current_page == PAGE_SKY && IsWindowVisible(s_controls[setting_index(L"moon_phase")].value_hwnd));
    check_accessible_name(s_controls[setting_index(L"moon_size")].value_hwnd, L"Moon size");
    int moon = setting_index(L"moon_phase");
    HWND moon_choice = s_controls[moon].value_hwnd;
    SendMessageW(moon_choice, CB_SETCURSEL, 2, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_VALUE_BASE + moon, CBN_SELCHANGE), (LPARAM)moon_choice);
    assert(draft(L"moon_phase") == 2);
    int cloud_size = setting_index(L"cloud_size");
    HWND cloud_choice = s_controls[cloud_size].value_hwnd;
    check_accessible_name(cloud_choice, L"Cloud size");
    assert(draft(L"cloud_size") == 0 && SendMessageW(cloud_choice, CB_GETCOUNT, 0, 0) == 4);
    apply_section_preset(SECTION_SKY, 1);
    assert(IsWindowEnabled(cloud_choice) && draft(L"cloud_size") == 1 && draft(L"moon_phase") == 2);
    apply_section_preset(SECTION_SKY, 2);
    assert(draft(L"cloud_size") == 3);
    apply_section_preset(SECTION_SKY, 0);
    assert(!IsWindowEnabled(cloud_choice) && draft(L"cloud_size") == 3);
    apply_section_preset(SECTION_SKY, 1);
    select_choice(L"cloud_size", 2);
    assert(draft(L"cloud_size") == 2);
    show_page(PAGE_WEATHER);
    SendMessageW(s_section_preset, CB_SETCURSEL, 3, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_SECTION_PRESET, CBN_SELCHANGE), (LPARAM)s_section_preset);
    double stars = draft(L"stars_density");
    SendMessageW(s_section_apply, BM_CLICK, 0, 0);
    assert(fabs(draft(L"snow_density") - 2.6) < 0.0001 && draft(L"moon_phase") == 2
           && draft(L"stars_density") == stars);
    PresetDraft imported;
    write_bytes(invalid, "AsciiWall preset 1\nsize=3\n");
    assert(settings_preset_read(invalid, &imported));
    assert(imported.pages == ((1U << PAGE_SIZE) | (1U << PAGE_FIRE) | (1U << PAGE_TREES)));
    apply_preset_draft(&imported);
    assert(selected_scene_size() == 3 && draft(L"tree_count") == 6 && fabs(draft(L"fire_width") - 1.55) < 0.0001);
    write_bytes(invalid, "AsciiWall preset 1\nsize=3\ntree_count=9\n");
    assert(settings_preset_read(invalid, &imported));
    apply_preset_draft(&imported);
    assert(draft(L"tree_count") == 9 && fabs(draft(L"fire_width") - 1.55) < 0.0001);
    show_page(PAGE_SIZE);
    SendMessageW(s_size_combo, CB_SETCURSEL, 2, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_SIZE_COMBO, CBN_SELCHANGE), (LPARAM)s_size_combo);
    assert(draft(L"tree_count") == 6 && fabs(draft(L"snow_density") - 2.6) < 0.0001);

    assert(settings_preset_write(profile, &s_draft, draft_choices()));
    assert(settings_preset_read(profile, &imported));
    assert(imported.size == 3 && !imported.has_value[setting_index(L"fps")]);
    assert(imported.values[setting_index(L"moon_phase")] == 2);
    assert(imported.has_value[cloud_size] && imported.values[cloud_size] == 2);
    const char *bad[] = {
        "AsciiWall preset 1\nfps=60\n", "AsciiWall preset 1\nscene=foo.lua\n",
        "AsciiWall preset 1\nmoon_phase=9\n", "AsciiWall preset 1\nmoon_phase=1.5\n",
        "AsciiWall preset 1\nmoon_phase=2\nmoon_phase=1\n", "AsciiWall preset 3\nmoon_phase=2\n",
        "AsciiWall preset 1\nweather=2\n", "AsciiWall preset 2\nseason=4\n",
        "AsciiWall preset 2\nweather=1.5\n", "AsciiWall preset 2\ntime_of_day=-1\n",
        "AsciiWall preset 2\nrain_density=6\n", "AsciiWall preset 2\ncloud_size=4\n",
    };
    for (int i = 0; i < ARRAYSIZE(bad); i++) {
        write_bytes(invalid, bad[i]);
        assert(!settings_preset_read(invalid, &imported));
    }
    assert(settings_preset_read(profile, &imported));
    apply_scene_preset(0);
    apply_preset_draft(&imported);
    assert(draft(L"moon_phase") == 2 && draft(L"fps") == 23);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 2);
    assert(GetPrivateProfileIntW(L"scene", L"cloud_size", 0, ini) == 2);
    assert(GetPrivateProfileIntW(L"scene", L"legacy_unknown", 0, ini) == 12);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 23);
    WCHAR raw[96];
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
    RECT version, search;
    assert(GetWindowRect(s_store_version, &version) && GetWindowRect(s_search_edit, &search));
    assert(version.right < search.left && version.bottom <= window.bottom);
    SetRectEmpty(&test_work_area);
    settings_ui_close();
    assert(!s_window && !s_child_count && !s_fonts[FONT_BODY] && !s_store_version && update_cancels == 1);
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(update_checks == 2 && IsWindowVisible(s_store_version) && update_dialogs == 4);
    expected_update_message = L"An AsciiWall update is available.";
    expected_update_button = IDCLOSE;
    update_result = STORE_UPDATE_AVAILABLE;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(update_dialogs == 5 && store_opens == 1);
    update_result = STORE_UPDATE_IDLE;
    assert(draft(L"moon_phase") == 2 && !IsWindowEnabled(s_save));
    SendMessageW(s_preset_buttons[0], BM_CLICK, 0, 0);
    assert(draft(L"moon_phase") == 0 && IsWindowEnabled(s_save));
    show_page(PAGE_SCREEN);
    SendMessageW(s_auto_update, BM_CLICK, 0, 0);
    assert(!checked(s_auto_update) && GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 1, ini) == 1);
    SendMessageW(s_cancel, BM_CLICK, 0, 0);
    assert(!s_window && GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 2);

    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(update_checks == 3 && update_dialogs == 5);
    SendMessageW(s_preset_buttons[1], BM_CLICK, 0, 0);
    assert(draft(L"moon_phase") == 1 && draft(L"fps") == 23);
    SetWindowTextW(s_search_edit, L"updates");
    assert(s_search_match_count == 1);
    SendMessageW(s_search_result_buttons[0], BM_CLICK, 0, 0);
    assert(s_current_page == PAGE_SCREEN && IsWindowVisible(s_auto_update) && checked(s_auto_update));
    check_accessible_name(s_auto_update, L"Automatically check for updates");
    SendMessageW(s_auto_update, BM_CLICK, 0, 0);
    assert(!checked(s_auto_update) && IsWindowEnabled(s_save));
    assert(WritePrivateProfileStringW(L"engine", L"fps", L"31", ini));
    assert(WritePrivateProfileStringW(L"engine", L"mouse_interactions", L"0", ini));
    assert(WritePrivateProfileStringW(L"scene", L"moon_phase", L"3", ini));
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 1, ini) == 0 && update_cancels == 3);
    assert(GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 1);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 31 && draft(L"fps") == 31);
    assert(GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, ini) == 0 && !checked(s_mouse_interactions));
    assert(reloads == 2 && !IsWindowEnabled(s_save));
    update_result = STORE_UPDATE_AVAILABLE;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(update_dialogs == 5);
    settings_ui_close();

    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(update_checks == 3 && !checked(s_auto_update) && !IsWindowEnabled(s_save));
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    assert(manual_checks == 5 && update_dialogs == 5);
    expected_update_message = L"AsciiWall is up to date.";
    expected_update_button = IDOK;
    update_result = STORE_UPDATE_CURRENT;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(update_dialogs == 6);
    show_page(PAGE_SCREEN);
    SendMessageW(s_auto_update, BM_CLICK, 0, 0);
    assert(checked(s_auto_update) && IsWindowEnabled(s_save));
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 0, ini) == 1);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(update_checks == 4 && checked(s_auto_update));
    settings_ui_close();

    write_bytes(ini, "[engine]\nautomatic_update_checks=0\n[scene]\ncloud_coverage=0.04\nmouse_fire_power=1.037\n");
    update_supported = FALSE;
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(update_checks == 4 && !s_store_version && !s_store_tooltip && !s_auto_update && update_dialogs == 6);
    assert(draft(L"cloud_coverage") == 0 && !IsWindowEnabled(s_save));
    SendMessageW(s_preset_buttons[0], BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_save));
    SendMessageW(s_save, BM_CLICK, 0, 0);
    GetPrivateProfileStringW(L"scene", L"cloud_coverage", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"0.0"));
    GetPrivateProfileStringW(L"scene", L"mouse_fire_power", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"1.037") && !IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 1, ini) == 0);
    settings_ui_close();

    write_bytes(ini, "[engine]\nfps=23\nscene=scenes\\custom.lua\n[scene]\nsize=2\nlegacy_unknown=12\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(draft(L"season") == SEASON_WINTER && draft(L"weather") == WEATHER_SNOW
           && draft(L"time_of_day") == TIME_NIGHT && !IsWindowEnabled(s_save));
    SendMessageW(s_preset_buttons[PRESET_SPRING_SHOWER], BM_CLICK, 0, 0);
    assert(draft(L"season") == SEASON_SPRING && draft(L"weather") == WEATHER_RAIN
           && draft(L"time_of_day") == TIME_DAY && fabs(draft(L"rain_density") - 1.4) < 0.0001);
    assert(IsWindowEnabled(s_save) && GetPrivateProfileIntW(L"scene", L"season", -1, ini) == (UINT)-1);

    SetWindowTextW(s_search_edit, L"time of day");
    assert(s_search_match_count == 1);
    SendMessageW(s_search_result_buttons[0], BM_CLICK, 0, 0);
    assert(s_current_page == PAGE_LOOK);
    check_accessible_name(s_controls[setting_index(L"season")].value_hwnd, L"Season");
    check_accessible_name(s_controls[setting_index(L"weather")].value_hwnd, L"Weather");
    HWND time_choice = s_controls[setting_index(L"time_of_day")].value_hwnd;
    check_accessible_name(time_choice, L"Time of day");
    WCHAR sunset[16];
    assert(SendMessageW(time_choice, CB_GETLBTEXT, TIME_SUNSET, (LPARAM)sunset) > 0
           && !wcscmp(sunset, L"Sunset"));
    check_weather_options(L"Rain", 0);
    show_page(PAGE_TREES);
    assert(!IsWindowVisible(s_tree_lights) && !IsWindowEnabled(s_tree_lights)
           && !IsWindowVisible(s_controls[setting_index(L"tree_light_count")].value_hwnd)
           && !IsWindowVisible(s_controls[setting_index(L"tree_light_interval")].value_hwnd)
           && !IsWindowVisible(s_section_preset));
    SetWindowTextW(s_search_edit, L"tree lights");
    assert(s_search_match_count == 0);
    show_page(PAGE_LOOK);
    select_choice(L"time_of_day", TIME_NIGHT);
    assert(draft(L"season") == SEASON_SPRING && draft(L"weather") == WEATHER_RAIN);
    select_choice(L"season", SEASON_WINTER);
    assert(!checked(s_tree_lights) && GetPrivateProfileIntW(L"scene", L"tree_lights", 1, ini) == 1);
    assert(draft(L"time_of_day") == TIME_NIGHT && draft(L"weather") == WEATHER_SNOW);
    check_weather_options(L"Snow", 0);
    show_page(PAGE_TREES);
    assert(IsWindowVisible(s_tree_lights) && IsWindowEnabled(s_tree_lights) && IsWindowVisible(s_section_preset));
    SendMessageW(s_tree_lights, BM_CLICK, 0, 0);
    show_page(PAGE_LOOK);
    select_choice(L"season", SEASON_WINTER);
    assert(checked(s_tree_lights));
    select_choice(L"weather", WEATHER_CLEAR);
    assert(draft(L"time_of_day") == TIME_NIGHT && draft(L"season") == SEASON_WINTER);
    select_choice(L"season", SEASON_SPRING);
    assert(draft(L"weather") == WEATHER_CLEAR && !checked(s_tree_lights));
    check_weather_options(L"Rain", 1);
    select_choice(L"weather", 0);
    show_page(PAGE_WEATHER);
    assert(IsWindowVisible(s_controls[setting_index(L"rain_density")].value_hwnd)
           && !IsWindowVisible(s_controls[setting_index(L"snow_density")].value_hwnd)
           && IsWindowVisible(s_section_preset));
    SetWindowTextW(s_search_edit, L"snow amount");
    assert(s_search_match_count == 0);
    SetWindowTextW(s_search_edit, L"rain amount");
    assert(s_search_match_count == 1);
    SendMessageW(s_search_result_buttons[0], BM_CLICK, 0, 0);
    assert(s_current_page == PAGE_WEATHER
           && IsWindowVisible(s_controls[setting_index(L"rain_density")].value_hwnd));
    show_page(PAGE_LOOK);
    select_choice(L"season", SEASON_WINTER);
    show_page(PAGE_WEATHER);
    assert(!IsWindowVisible(s_controls[setting_index(L"rain_density")].value_hwnd)
           && IsWindowVisible(s_controls[setting_index(L"snow_density")].value_hwnd)
           && IsWindowVisible(s_section_preset));
    SendMessageW(s_cancel, BM_CLICK, 0, 0);
    assert(!s_window && GetPrivateProfileIntW(L"scene", L"weather", -1, ini) == (UINT)-1);

    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    SendMessageW(s_preset_buttons[PRESET_SPRING_SHOWER], BM_CLICK, 0, 0);
    show_page(PAGE_LOOK);
    select_choice(L"time_of_day", TIME_SUNSET);
    assert(settings_preset_write(profile, &s_draft, draft_choices()));
    assert(settings_preset_read(profile, &imported) && imported.version == 2);
    assert(imported.values[setting_index(L"time_of_day")] == TIME_SUNSET);
    SendMessageW(s_preset_buttons[PRESET_CLASSIC], BM_CLICK, 0, 0);
    assert(draft(L"season") == SEASON_WINTER && draft(L"weather") == WEATHER_SNOW && draft(L"time_of_day") == TIME_NIGHT);
    assert(checked(s_tree_lights));
    apply_preset_draft(&imported);
    write_bytes(invalid, "AsciiWall preset 2\nweather=0\ntree_lights=1\n");
    assert(settings_preset_read(invalid, &imported));
    apply_preset_draft(&imported);
    assert(draft(L"season") == SEASON_SPRING && draft(L"weather") == WEATHER_RAIN && !checked(s_tree_lights));
    write_bytes(invalid, "AsciiWall preset 2\nweather=2\nseason=0\n");
    assert(settings_preset_read(invalid, &imported));
    apply_preset_draft(&imported);
    assert(draft(L"season") == SEASON_WINTER && draft(L"weather") == WEATHER_SNOW);
    assert(settings_preset_read(profile, &imported));
    apply_preset_draft(&imported);
    write_bytes(invalid, "AsciiWall preset 1\nmoon_phase=2\nsnow_density=1.8\n");
    assert(settings_preset_read(invalid, &imported) && imported.version == 1);
    apply_preset_draft(&imported);
    assert(draft(L"season") == SEASON_SPRING && draft(L"weather") == WEATHER_RAIN
           && draft(L"time_of_day") == TIME_SUNSET && fabs(draft(L"rain_density") - 1.4) < 0.0001
           && draft(L"moon_phase") == 2);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(!IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_SPRING);
    assert(GetPrivateProfileIntW(L"scene", L"weather", -1, ini) == WEATHER_RAIN);
    assert(GetPrivateProfileIntW(L"scene", L"time_of_day", -1, ini) == TIME_SUNSET);
    assert(GetPrivateProfileIntW(L"scene", L"legacy_unknown", 0, ini) == 12);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 23);
    GetPrivateProfileStringW(L"engine", L"scene", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"scenes\\custom.lua") && startup_writes == 0 && saver_writes == 0);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(draft(L"season") == SEASON_SPRING && draft(L"weather") == WEATHER_RAIN
           && draft(L"time_of_day") == TIME_SUNSET && !IsWindowEnabled(s_save));
    settings_ui_close();
    write_bytes(ini, "[scene]\nweather=2\nseason=0\ntime_of_day=2\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    show_page(PAGE_LOOK);
    check_weather_options(L"Snow", 0);
    assert(draft(L"weather") == WEATHER_SNOW && draft(L"time_of_day") == TIME_SUNSET
           && !IsWindowEnabled(s_save));
    WCHAR season_name[16];
    HWND season_choice = s_controls[SETTING_SEASON].value_hwnd;
    assert(SendMessageW(season_choice, CB_GETLBTEXT, SEASON_SUMMER, (LPARAM)season_name) > 0
           && !wcscmp(season_name, L"Summer"));
    select_choice(L"season", SEASON_SUMMER);
    assert(draft(L"weather") == WEATHER_RAIN && draft(L"time_of_day") == TIME_SUNSET);
    check_weather_options(L"Rain", 0);
    assert(settings_preset_write(profile, &s_draft, draft_choices()));
    assert(settings_preset_read(profile, &imported) && imported.values[SETTING_SEASON] == SEASON_SUMMER);
    select_choice(L"season", SEASON_WINTER);
    apply_preset_draft(&imported);
    assert(draft(L"season") == SEASON_SUMMER && draft(L"weather") == WEATHER_RAIN);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_SUMMER
           && GetPrivateProfileIntW(L"scene", L"weather", -1, ini) == WEATHER_RAIN);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    show_page(PAGE_LOOK);
    assert(draft(L"season") == SEASON_SUMMER && !IsWindowEnabled(s_save));
    check_weather_options(L"Rain", 0);
    season_choice = s_controls[SETTING_SEASON].value_hwnd;
    assert(SendMessageW(season_choice, CB_GETLBTEXT, SEASON_AUTUMN, (LPARAM)season_name) > 0
           && !wcscmp(season_name, L"Autumn"));
    select_choice(L"season", SEASON_AUTUMN);
    assert(draft(L"weather") == WEATHER_RAIN && draft(L"time_of_day") == TIME_SUNSET);
    check_weather_options(L"Rain", 0);
    select_choice(L"weather", WEATHER_CLEAR);
    assert(settings_preset_write(profile, &s_draft, draft_choices()));
    assert(settings_preset_read(profile, &imported) && imported.values[SETTING_SEASON] == SEASON_AUTUMN
           && imported.values[SETTING_WEATHER] == WEATHER_CLEAR);
    select_choice(L"season", SEASON_WINTER);
    assert(draft(L"weather") == WEATHER_CLEAR);
    apply_preset_draft(&imported);
    assert(draft(L"season") == SEASON_AUTUMN && draft(L"weather") == WEATHER_CLEAR);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_AUTUMN
           && GetPrivateProfileIntW(L"scene", L"weather", -1, ini) == WEATHER_CLEAR);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    show_page(PAGE_LOOK);
    assert(draft(L"season") == SEASON_AUTUMN && !IsWindowEnabled(s_save));
    check_weather_options(L"Rain", 1);
    show_page(PAGE_PRESETS);
    for (int i = 0; i < PRESET_COUNT; i++) {
        assert(IsWindowVisible(s_preset_buttons[i]));
        SendMessageW(s_preset_buttons[i], BM_CLICK, 0, 0);
        assert(draft(L"season") == s_scene_presets[i].season
               && draft(L"weather") == s_scene_presets[i].weather
               && draft(L"time_of_day") == s_scene_presets[i].time);
        assert(settings_season_weather((int)draft(L"season"), (int)draft(L"weather")) == draft(L"weather"));
        assert(startup_writes == 0 && saver_writes == 0 && selected_scene_size() == 1);
    }

    show_page(PAGE_LOOK);
    select_choice(L"weather", WEATHER_CLEAR);
    show_page(PAGE_WEATHER);
    assert(!IsWindowEnabled(s_controls[setting_index(L"rain_density")].value_hwnd));
    GetWindowTextW(s_heading, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"Rain"));
    SendMessageW(s_section_preset, CB_SETCURSEL, 3, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_SECTION_PRESET, CBN_SELCHANGE), (LPARAM)s_section_preset);
    SendMessageW(s_section_apply, BM_CLICK, 0, 0);
    assert(draft(L"weather") == WEATHER_RAIN && fabs(draft(L"rain_density") - 2.4) < 0.0001);
    assert(IsWindowEnabled(s_controls[setting_index(L"rain_density")].value_hwnd));
    apply_defaults();
    assert(draft(L"season") == SEASON_AUTUMN && draft(L"weather") == WEATHER_RAIN
           && draft(L"time_of_day") == TIME_SUNSET);

    show_page(PAGE_TREES);
    assert(!IsWindowVisible(s_controls[setting_index(L"tree_snow")].value_hwnd));
    show_page(PAGE_INTERACTION);
    assert(!IsWindowVisible(s_controls[setting_index(L"mouse_snow_radius")].value_hwnd));
    int shake = setting_index(L"tree_shake_power");
    assert(IsWindowVisible(s_controls[shake].value_hwnd) && IsWindowEnabled(s_controls[shake].value_hwnd));
    check_accessible_name(s_controls[shake].value_hwnd, L"Leaf shake amount");
    SetWindowTextW(s_search_edit, L"leaf shake");
    assert(s_search_match_count == 1 && s_search_targets[s_search_matches[0]].control_index == shake);
    SendMessageW(s_search_result_buttons[0], BM_CLICK, 0, 0);
    show_page(PAGE_LOOK);
    select_choice(L"time_of_day", TIME_DAY);
    show_page(PAGE_SKY);
    assert(!IsWindowVisible(s_controls[setting_index(L"moon_phase")].value_hwnd)
           && !IsWindowVisible(s_controls[setting_index(L"shooting_stars")].value_hwnd)
           && IsWindowVisible(s_controls[setting_index(L"cloud_coverage")].value_hwnd));
    assert(SendMessageW(s_subtab, CB_FINDSTRINGEXACT, -1, (LPARAM)L"Stars") == CB_ERR);
    set_control_value(setting_index(L"fire_speed"), 0);
    show_page(PAGE_GROUND);
    assert(!IsWindowEnabled(s_controls[setting_index(L"glow_power")].value_hwnd));
    set_control_value(setting_index(L"fire_speed"), 1);
    update_effect_dependencies();
    assert(IsWindowEnabled(s_controls[setting_index(L"glow_power")].value_hwnd));
    apply_scene_preset(PRESET_CLASSIC);
    show_page(PAGE_WEATHER);
    GetWindowTextW(s_subtab, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"Snow"));
    assert(SendMessageW(s_subtab, CB_FINDSTRINGEXACT, -1, (LPARAM)L"Stars") != CB_ERR);
    assert(IsWindowVisible(s_controls[setting_index(L"snow_density")].value_hwnd)
           && !IsWindowVisible(s_controls[setting_index(L"rain_density")].value_hwnd));
    show_page(PAGE_INTERACTION);
    check_accessible_name(s_controls[shake].value_hwnd, L"Tree snow shower");
    show_page(PAGE_LOOK);
    select_choice(L"weather", WEATHER_CLEAR);
    show_page(PAGE_INTERACTION);
    assert(IsWindowVisible(s_controls[shake].value_hwnd) && IsWindowEnabled(s_controls[shake].value_hwnd));
    assert(!IsWindowVisible(s_controls[setting_index(L"mouse_snow_radius")].value_hwnd));
    double wind = draft(L"wind");
    show_page(PAGE_FIRE);
    apply_section_preset(SECTION_FIRE, 2);
    assert(draft(L"wind") == wind);
    set_control_value(setting_index(L"tree_light_count"), 7);
    set_control_value(setting_index(L"tree_count"), 2);
    show_page(PAGE_TREES);
    assert(draft(L"tree_light_count") == 7);
    settings_ui_close();
    write_bytes(ini, "[scene]\nseason=0\ntree_lights=1\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    show_page(PAGE_LOOK);
    select_choice(L"season", SEASON_SUMMER);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_SUMMER);
    assert(GetPrivateProfileIntW(L"scene", L"tree_lights", 1, ini) == 0);
    show_page(PAGE_LOOK);
    int live_page = (int)SendMessageW(s_subtab, CB_FINDSTRINGEXACT, -1, (LPARAM)L"Live Conditions");
    assert(live_page >= 0 && !IsWindowVisible(s_live_page.master));
    SendMessageW(s_subtab, CB_SETCURSEL, live_page, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_SUBTAB, CBN_SELCHANGE), (LPARAM)s_subtab);
    assert(s_current_page == PAGE_LIVE && IsWindowVisible(s_live_page.master) && !s_draft.live.enabled);
    assert(!IsWindowEnabled(s_live_page.query) && !IsWindowEnabled(s_live_page.results)
           && !IsWindowEnabled(s_live_page.search) && !IsWindowEnabled(s_live_page.follow[0]));
    assert(!IsWindowEnabled(s_save));

    LiveWeatherConfig live = { .enabled = TRUE, .follow = LIVE_ALL,
        .city = { 1, 44.43225, 26.10626, L"Bucure\x0219ti, RO", L"Europe/Bucharest" } };
    SendMessageW(s_live_page.master, BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_live_page.query) && IsWindowEnabled(s_live_page.results)
           && IsWindowEnabled(s_live_page.search) && IsWindowEnabled(s_live_page.follow[0]));
    s_live_page.cities[0] = live.city;
    s_live_page.count = 1;
    SendMessageW(s_live_page.results, LB_ADDSTRING, 0, (LPARAM)live.city.name);
    SendMessageW(s_live_page.results, LB_SETCURSEL, 0, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_LIVE_RESULTS, LBN_SELCHANGE), (LPARAM)s_live_page.results);
    for (int i = 0; i < ARRAYSIZE(s_live_page.follow); i++)
        SendMessageW(s_live_page.follow[i], BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_save) && !live_weather_read(ini).follow);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    LiveWeatherConfig stored = live_weather_read(ini);
    assert(live_weather_same(&stored, &live) && draft(L"season") == SEASON_SUMMER);
    SendMessageW(s_live_page.master, BM_CLICK, 0, 0);
    assert(!IsWindowEnabled(s_live_page.follow[0]) && checked(s_live_page.follow[0]));
    SendMessageW(s_save, BM_CLICK, 0, 0);
    stored = live_weather_read(ini);
    assert(!stored.enabled && stored.city.id == live.city.id && stored.follow == LIVE_ALL);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    show_page(PAGE_LIVE);
    GetWindowTextW(s_live_page.status, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, live.city.name) && !checked(s_live_page.master));
    SendMessageW(s_live_page.master, BM_CLICK, 0, 0);
    assert(s_draft.live.city.id == live.city.id && checked(s_live_page.follow[0]));

    const int64_t noon = 1796126400;
    LiveWeatherSnapshot snapshot = { .city_id = 1, .utc_offset = 7200, .fetched = noon - 1200,
        .sunrise = {noon - 21600}, .sunset = {noon + 3600}, .code = 61, .is_day = 1,
        .precipitation = 0.4, .cloud_cover = 73, .wind_speed = 15, .wind_direction = 270 };
    assert(live_weather_write_cache(ini, &snapshot));
    assert(!live_weather_read_cache(ini, 2, &snapshot));
    assert(live_weather_read_cache(ini, 1, &snapshot));
    LiveSceneValues effective = live_weather_resolve(&live, &snapshot, noon);
    assert(effective.follow == LIVE_ALL && effective.season == SEASON_WINTER
           && effective.weather == WEATHER_RAIN && effective.time_of_day == TIME_DAY
           && effective.cloud_coverage == 0.7 && effective.wind > 0);
    assert(!live_weather_resolve(&stored, &snapshot, noon).follow);
    effective = live_weather_resolve(&live, &snapshot, noon + 3600);
    assert(effective.time_of_day == TIME_SUNSET);
    live.city.latitude = -33.9;
    live.follow = LIVE_SEASON | LIVE_CLOUDS;
    effective = live_weather_resolve(&live, &snapshot, noon);
    assert(effective.follow == (LIVE_SEASON | LIVE_CLOUDS) && effective.season == SEASON_SUMMER);
    assert(!live_weather_resolve(&live, &snapshot, noon + 21600).follow);
    live.follow = LIVE_TIME;
    snapshot.sunrise[0] = snapshot.sunset[0] = 0;
    assert(live_weather_resolve(&live, &snapshot, noon).time_of_day == TIME_DAY);
    snapshot.is_day = 0;
    assert(live_weather_resolve(&live, &snapshot, noon).time_of_day == TIME_NIGHT);
    live.follow = LIVE_SEASON;
    live.city.latitude = 44.43225;
    const int64_t before_utc_month_change = 1796079600;
    snapshot.fetched = before_utc_month_change;
    assert(live_weather_resolve(&live, &snapshot, before_utc_month_change).season == SEASON_WINTER);
    snapshot.utc_offset = 0;
    assert(live_weather_resolve(&live, &snapshot, before_utc_month_change).season == SEASON_AUTUMN);
    settings_ui_close();
    test_display_count = 1;
    write_bytes(ini, "[scene]\nseason=0\nfire_power=1.037\ncustom_scene_value=42\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(IsWindowVisible(s_nav[CATEGORY_MONITORS]) && s_monitors.count == 1);
    SendMessageW(s_nav[CATEGORY_MONITORS], BM_CLICK, 0, 0);
    assert(IsWindowVisible(s_monitors.symbol_size[0]) && IsWindowEnabled(s_monitors.symbol_size[0]));
    settings_ui_close();
    test_display_count = 3;
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL);
    assert(IsWindowVisible(s_nav[CATEGORY_MONITORS]) && s_monitors.count == 3);
    SendMessageW(s_nav[CATEGORY_MONITORS], BM_CLICK, 0, 0);
    assert(s_current_page == PAGE_MONITORS);
    check_accessible_name(s_monitors.enable[1], L"Show wallpaper on Left display");
    check_accessible_name(s_monitors.current[1], L"Current scene for Left display");
    check_accessible_name(s_monitors.symbol_size[1], L"Symbol size for Left display");
    assert(checked(s_monitors.enable[0]) && !checked(s_monitors.enable[1]));
    assert(checked(s_monitors.share_button) && !IsWindowEnabled(s_monitors.current[1]));
    assert(IsWindowEnabled(s_monitors.symbol_size[1]));
    HWND symbol_size = s_monitors.symbol_size[1];
    assert(SendMessageW(symbol_size, CB_GETCURSEL, 0, 0) == 0);
    SendMessageW(symbol_size, CB_SETCURSEL, 10 - MIN_SYMBOL_SIZE + 1, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_MONITOR_SYMBOL_SIZE + 1, CBN_SELCHANGE),
                 (LPARAM)symbol_size);
    assert(IsWindowEnabled(s_save));
    SendMessageW(s_monitors.share_button, BM_CLICK, 0, 0);
    assert(checked(s_monitors.current[0]) && IsWindowEnabled(s_monitors.current[1]));
    SendMessageW(s_monitors.current[1], BM_CLICK, 0, 0);
    assert(checked(s_monitors.current[1]) && !checked(s_monitors.enable[1]));
    SendMessageW(s_monitors.enable[1], BM_CLICK, 0, 0);
    assert(checked(s_monitors.current[1]) && checked(s_monitors.enable[1]));
    show_page(PAGE_LOOK);
    GetWindowTextW(s_heading, raw, ARRAYSIZE(raw));
    assert(wcsstr(raw, L"Left display"));
    show_page(PAGE_PRESETS);
    SendMessageW(s_preset_buttons[PRESET_SUMMER_RAIN], BM_CLICK, 0, 0);
    assert(draft(L"season") == SEASON_SUMMER && draft(L"weather") == WEATHER_RAIN);
    show_page(PAGE_MONITORS);
    SendMessageW(s_monitors.current[0], BM_CLICK, 0, 0);
    assert(draft(L"season") == SEASON_WINTER);
    show_page(PAGE_LOOK);
    select_choice(L"season", SEASON_SPRING);
    show_page(PAGE_MONITORS);
    SendMessageW(s_monitors.share_button, BM_CLICK, 0, 0);
    assert(!IsWindowEnabled(s_monitors.current[1]) && draft(L"season") == SEASON_WINTER);
    SendMessageW(s_monitors.share_button, BM_CLICK, 0, 0);
    assert(draft(L"season") == SEASON_SPRING);
    SendMessageW(s_monitors.current[1], BM_CLICK, 0, 0);
    assert(draft(L"season") == SEASON_SUMMER);
    test_display_count = 1;
    SendMessageW(s_window, WM_TIMER, MONITOR_REFRESH_TIMER, 0);
    assert(s_monitors.count == 2 && s_monitors.selected == 0 && !s_monitors.rows[1].connected);
    test_display_count = 3;
    SendMessageW(s_window, WM_TIMER, MONITOR_REFRESH_TIMER, 0);
    SendMessageW(s_monitors.current[1], BM_CLICK, 0, 0);
    assert(draft(L"season") == SEASON_SUMMER && checked(s_monitors.enable[1]));
    SendMessageW(s_save, BM_CLICK, 0, 0);
    MonitorProfiles monitors;
    assert(monitor_profiles_read(ini, &monitors) && !monitors.shared && monitors.count == 2);
    const MonitorProfile *left = monitor_profile_find(&monitors, L"fixture:left");
    assert(left && left->enabled == 1 && left->symbol_size == 10);
    WCHAR section[MONITOR_SECTION_LENGTH];
    monitor_profile_section(left->number, section, TRUE);
    assert(GetPrivateProfileIntW(section, L"season", -1, ini) == SEASON_SUMMER);
    assert(GetPrivateProfileIntW(section, L"custom_scene_value", -1, ini) == 42);
    const MonitorProfile *laptop = monitor_profile_find(&monitors, L"fixture:laptop");
    assert(laptop && laptop->symbol_size == 0);
    WCHAR primary_section[MONITOR_SECTION_LENGTH];
    monitor_profile_section(laptop->number, primary_section, TRUE);
    assert(GetPrivateProfileIntW(primary_section, L"season", -1, ini) == SEASON_SPRING);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_WINTER);
    monitor_profiles_free(&monitors);
    show_page(PAGE_MONITORS);
    SendMessageW(s_monitors.share_button, BM_CLICK, 0, 0);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"monitors", L"shared", 0, ini) == 1);
    assert(GetPrivateProfileIntW(section, L"season", -1, ini) == SEASON_SUMMER);
    SendMessageW(s_monitors.enable[1], BM_CLICK, 0, 0);
    SendMessageW(symbol_size, CB_SETCURSEL, 0, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_MONITOR_SYMBOL_SIZE + 1, CBN_SELCHANGE),
                 (LPARAM)symbol_size);
    SendMessageW(s_cancel, BM_CLICK, 0, 0);
    assert(monitor_profiles_read(ini, &monitors));
    left = monitor_profile_find(&monitors, L"fixture:left");
    assert(left && left->enabled == 1 && left->symbol_size == 10);
    MonitorSettingsDraft new_display = { .profile = *left, .reassign = left->number };
    wcscpy(new_display.profile.identity, L"fixture:replacement");
    monitor_profiles_free(&monitors);
    SettingsDraft shared;
    SettingsChoices choices = settings_read_draft(ini, &shared);
    settings_remember_draft(&shared, choices);
    assert(settings_save_monitor_drafts(ini, &shared, choices, &new_display, 1, -1));
    assert(monitor_profiles_read(ini, &monitors));
    assert(!monitor_profile_find(&monitors, L"fixture:left"));
    const MonitorProfile *replacement = monitor_profile_find(&monitors, L"fixture:replacement");
    assert(replacement && replacement->enabled == 1 && replacement->symbol_size == 10 &&
           replacement->number == new_display.reassign);
    assert(GetPrivateProfileIntW(section, L"season", -1, ini) == SEASON_SUMMER);
    monitor_profiles_free(&monitors);
    test_display_count = 0;
    WCHAR weather_cache[MAX_PATH];
    assert(swprintf(weather_cache, ARRAYSIZE(weather_cache), L"%ls\\weather.cache", directory) > 0);
    assert(DeleteFileW(weather_cache));
    assert(DeleteFileW(ini));
    assert(DeleteFileW(profile));
    assert(DeleteFileW(invalid));
    assert(RemoveDirectoryW(directory));
    puts("Native settings, monitor selection and reconnect, presets, search, atomic save, and cancel passed");
    return 0;
}
