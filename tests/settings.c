#define COBJMACROS
#include <assert.h>
#include <windows.h>
#include <commctrl.h>

static RECT test_work_area;

static BOOL monitor_info(HMONITOR monitor, LPMONITORINFO info) {
    if (!GetMonitorInfoW(monitor, info)) return FALSE;
    if (!IsRectEmpty(&test_work_area)) info->rcWork = test_work_area;
    return TRUE;
}

static HRESULT WINAPI test_store_dialog(const TASKDIALOGCONFIG *dialog, int *choice, int *radio, BOOL *verified);
#define TaskDialogIndirect test_store_dialog
#define GetMonitorInfoW monitor_info
#include "../src/settings/settings_ui.c"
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
    const char *bad[] = {
        "AsciiWall preset 1\nfps=60\n", "AsciiWall preset 1\nscene=foo.lua\n",
        "AsciiWall preset 1\nmoon_phase=9\n", "AsciiWall preset 1\nmoon_phase=1.5\n",
        "AsciiWall preset 1\nmoon_phase=2\nmoon_phase=1\n", "AsciiWall preset 2\nmoon_phase=2\n",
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
    assert(DeleteFileW(ini));
    assert(DeleteFileW(profile));
    assert(DeleteFileW(invalid));
    assert(RemoveDirectoryW(directory));
    puts("Native settings, Store dialogs, presets, search, scoped changes, atomic save, and cancel passed");
    return 0;
}
