#define COBJMACROS
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include "../src/host/monitors.h"
#include "../src/host/legacy_visualizer.h"
#include "../src/discover/discover.h"
#include "../src/discover/weather_data.h"
#include "../src/settings/settings_appearance.h"
#include "../src/host/scene_runtime.h"
#include "ui_resources.h"

static RECT test_work_area;
static size_t test_display_count;
static BOOL swap_displays;
static size_t test_poster_loads, test_alchemy_checks;
static BOOL test_alchemy_available = TRUE;

static HBITMAP fixture_discover_thumbnail(size_t entry) {
    test_poster_loads++;
    return discover_thumbnail(entry);
}

static unsigned preview_hash(HBITMAP bitmap) {
    BITMAP bm;
    assert(bitmap && GetObjectW(bitmap, sizeof bm, &bm) == sizeof bm);
    size_t count = (size_t)bm.bmWidth * bm.bmHeight;
    DWORD *pixels = malloc(count * sizeof *pixels);
    BITMAPINFO info = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = bm.bmWidth,
        .biHeight = -bm.bmHeight, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
    HDC dc = GetDC(NULL);
    assert(dc && pixels);
    assert(GetDIBits(dc, bitmap, 0, bm.bmHeight, pixels, &info, DIB_RGB_COLORS) == bm.bmHeight);
    ReleaseDC(NULL, dc);
    unsigned hash = 2166136261u;
    for (size_t i = 0; i < count; i++) hash = (hash ^ (pixels[i] & 0xffffff)) * 16777619u;
    free(pixels);
    return hash;
}

static BOOL fixture_alchemy_available(void) {
    test_alchemy_checks++;
    return test_alchemy_available;
}

static int fake_alchemy_start, fake_alchemy;
static BOOL test_alchemy_ready, test_alchemy_success;

static LegacyVisualizerStart *fixture_alchemy_start(int width, int height) {
    assert(width > 0 && height > 0);
    return (LegacyVisualizerStart *)&fake_alchemy_start;
}

static void fixture_alchemy_cancel(LegacyVisualizerStart **start) {
    assert(*start == (LegacyVisualizerStart *)&fake_alchemy_start);
    *start = NULL;
}

static BOOL fixture_alchemy_poll(LegacyVisualizerStart **start, LegacyVisualizer **visualizer) {
    if (!*start || !test_alchemy_ready) return FALSE;
    fixture_alchemy_cancel(start);
    *visualizer = test_alchemy_success ? (LegacyVisualizer *)&fake_alchemy : NULL;
    return TRUE;
}

static void fixture_alchemy_destroy(LegacyVisualizer *visualizer) {
    assert(!visualizer || visualizer == (LegacyVisualizer *)&fake_alchemy);
}

static int display_reads;
static BOOL test_displays(DesktopDisplays *displays) {
    ++display_reads;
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
    for (size_t i = 0; i < displays->count; i++)
        displays->items[i] = fixtures[swap_displays && i < 2 ? 1 - i : i];
    return TRUE;
}

static BOOL monitor_info(HMONITOR monitor, LPMONITORINFO info) {
    if (!GetMonitorInfoW(monitor, info)) return FALSE;
    if (!IsRectEmpty(&test_work_area)) info->rcWork = test_work_area;
    return TRUE;
}

static BOOL store_ui, fail_creation, fail_notice_timer;
static int notice_shows;
static HWND WINAPI fixture_create_dialog(HINSTANCE instance, LPCWSTR resource, HWND owner, DLGPROC proc, LPARAM data) {
    assert(store_ui);
    if (fail_creation) return NULL;
    return CreateDialogParamW(instance, resource, owner, proc, data);
}

static BOOL WINAPI fixture_show_window(HWND window, int mode);
static INT_PTR WINAPI test_store_dialog(HINSTANCE instance, LPCWSTR resource, HWND owner, DLGPROC proc, LPARAM data);
static const WCHAR *opened_about_link;
static BOOL test_store_link_unavailable;

static HINSTANCE WINAPI fixture_open_about_link(HWND window, const WCHAR *verb, const WCHAR *url,
                                               const WCHAR *args, const WCHAR *directory, int show) {
    assert(window && !wcscmp(verb, L"open") && !args && !directory && show == SW_SHOWNORMAL);
    opened_about_link = url;
    return (HINSTANCE)(INT_PTR)(test_store_link_unavailable && !wcsncmp(url, L"ms-windows-store:", 17) ? 31 : 33);
}

// Drive live theme notifications without changing the user's desktop.
enum { SYSTEM_THEME, LIGHT_THEME, DARK_THEME, CONTRAST_THEME };
static int test_theme;
static BOOL client_animation = TRUE;
static BOOL fixture_system_parameters(UINT action, UINT size, void *data, UINT flags) {
    if (action == SPI_GETCLIENTAREAANIMATION) {
        *(BOOL *)data = client_animation;
        return TRUE;
    }
    if (action != SPI_GETHIGHCONTRAST || test_theme == SYSTEM_THEME)
        return SystemParametersInfoW(action, size, data, flags);
    assert(size == sizeof(HIGHCONTRASTW));
    ((HIGHCONTRASTW *)data)->dwFlags = test_theme == CONTRAST_THEME ? HCF_HIGHCONTRASTON : 0;
    return TRUE;
}

static ULONGLONG preview_clock;
static UINT_PTR last_timer;
static UINT last_delay;
static DWORD ui_thread;
static LONG preview_renders;
static LONG64 rendered_season;
static HANDLE preview_started, preview_continue;

static UINT_PTR WINAPI fixture_set_timer(HWND window, UINT_PTR id, UINT delay, TIMERPROC callback) {
    if (fail_notice_timer && delay == 1000) return 0;
    if (preview_clock) {
        last_timer = id;
        last_delay = delay;
    }
    return SetTimer(window, id, delay, callback);
}

static BOOL fixture_load_source(SceneRuntime *scene, const char *source, size_t length, RenderTarget target) {
    double season;
    assert(target.preview && scene->read_value(scene->value_context, L"season", &season));
    assert(GetCurrentThreadId() != ui_thread);
    if (preview_started) {
        SetEvent(preview_started);
        assert(WaitForSingleObject(preview_continue, 5000) == WAIT_OBJECT_0);
    }
    InterlockedExchange64(&rendered_season, (LONG64)season);
    InterlockedIncrement(&preview_renders);
    return scene_load_source(scene, source, length, target);
}

static void fixture_present_preview(CellRenderer *renderer, HDC dc) {
    assert(GetCurrentObject(dc, OBJ_FONT) == renderer->font);
    renderer_present(renderer, dc);
}

#define renderer_present fixture_present_preview
#define scene_load_source fixture_load_source
#define SetTimer fixture_set_timer
#define GetTickCount64() (preview_clock ? preview_clock : GetTickCount64())
#define SystemParametersInfoW fixture_system_parameters
#define settings_dark_mode() (test_theme == SYSTEM_THEME ? settings_dark_mode() : test_theme == DARK_THEME)
#define ShellExecuteW fixture_open_about_link
#define DialogBoxParamW test_store_dialog
#define CreateDialogParamW fixture_create_dialog
#define ShowWindow fixture_show_window
#define GetMonitorInfoW monitor_info
#define desktop_displays_read test_displays
#define discover_thumbnail fixture_discover_thumbnail
#define legacy_visualizer_available fixture_alchemy_available
#define legacy_visualizer_start fixture_alchemy_start
#define legacy_visualizer_cancel_start fixture_alchemy_cancel
#define legacy_visualizer_poll_start fixture_alchemy_poll
#define legacy_visualizer_destroy fixture_alchemy_destroy
#define ASCIIWALL_VERSION "1.2.3"
static int fixture_refresh_hz = 60;
#include "../src/settings/settings_actions.h"
static HANDLE writing_started, allow_write;

static void fixture_write(SettingsWrite *write) {
    if (writing_started) {
        assert(GetCurrentThreadId() != ui_thread);
        SetEvent(writing_started);
        assert(WaitForSingleObject(allow_write, 5000) == WAIT_OBJECT_0);
    }
    actions_write(write);
}

#define actions_write fixture_write
#define primary_refresh_hz() fixture_refresh_hz
#include "../src/settings/settings_ui.c"
#undef primary_refresh_hz
#undef actions_write

// Exercise search dispatch and completion offline instead of preloading the list box.
static LiveCity fixture_city;
static int city_starts, city_cancels;
static UINT city_delay;

static LiveCitySearch *fixture_city_start(const WCHAR *query) {
    assert(!wcscmp(query, L"Bu"));
    city_starts++;
    return (LiveCitySearch *)&fixture_city;
}

static BOOL fixture_city_poll(LiveCitySearch **worker, LiveCity *cities, int *count) {
    if (!*worker) return FALSE;
    cities[0] = fixture_city;
    *count = 1;
    *worker = NULL;
    return TRUE;
}

static void fixture_city_cancel(LiveCitySearch **worker) {
    if (*worker) city_cancels++;
    *worker = NULL;
}

static UINT_PTR WINAPI fixture_city_timer(HWND hwnd, UINT_PTR id, UINT delay, TIMERPROC callback) {
    assert(hwnd == s_window && id == LIVE_PAGE_TIMER);
    city_delay = delay;
    return SetTimer(hwnd, id, delay, callback);
}

static BOOL WINAPI fixture_city_stop(HWND hwnd, UINT_PTR id) {
    assert(hwnd == s_window && id == LIVE_PAGE_TIMER);
    city_delay = 0;
    return KillTimer(hwnd, id);
}

#undef SetTimer
#define SetTimer fixture_city_timer
#define KillTimer fixture_city_stop
#define live_city_search_start fixture_city_start
#define live_city_search_poll fixture_city_poll
#define live_city_search_cancel fixture_city_cancel
#include "../src/settings/settings_live.c"
#undef live_city_search_cancel
#undef live_city_search_poll
#undef live_city_search_start
#undef KillTimer
#undef SetTimer
#define SetTimer fixture_set_timer

static WCHAR preset_path[MAX_PATH];
static int preset_answer, preset_prompts;

static BOOL fixture_preset_file(OPENFILENAMEW *dialog, BOOL saving) {
    assert(dialog->Flags & (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST));
    if (saving) {
        // A successful export alone cannot prove the first dialog opened in Presets.
        WCHAR expected[MAX_PATH];
        assert(settings_file_directory(preset_path, expected));
        assert(dialog->lpstrInitialDir && !_wcsicmp(dialog->lpstrInitialDir, expected));
        DWORD attrs = GetFileAttributesW(expected);
        assert(attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY));
    }
    assert(wcslen(preset_path) < dialog->nMaxFile);
    wcscpy(dialog->lpstrFile, preset_path);
    return TRUE;
}

static int fixture_preset_prompt(HWND owner, const WCHAR *message, const WCHAR *title, UINT flags) {
    assert(!wcscmp(title, L"Preview preset") && (flags & MB_DEFBUTTON2));
    assert(wcsstr(message, L"\r\n\u2022 Trees and Lights"));
    preset_prompts++;
    return preset_answer;
}

#define GetSaveFileNameW(dialog) fixture_preset_file(dialog, TRUE)
#define GetOpenFileNameW(dialog) fixture_preset_file(dialog, FALSE)
#define MessageBoxW fixture_preset_prompt
static HANDLE preset_started, resume_preset;
static BOOL fixture_preset_read(const WCHAR *path, PresetDraft *result) {
    if (preset_started) {
        assert(GetCurrentThreadId() != ui_thread);
        SetEvent(preset_started);
        assert(WaitForSingleObject(resume_preset, 5000) == WAIT_OBJECT_0);
    }
    return settings_preset_read(path, result);
}
#define settings_preset_read fixture_preset_read
#include "../src/settings/settings_custom.c"
#undef settings_preset_read
#undef MessageBoxW
#undef GetOpenFileNameW
#undef GetSaveFileNameW
#include "../src/settings/settings_monitors.c"
static int wallpaper_attempts;
#define settings_save_wallpaper(ini, change) (++wallpaper_attempts, settings_save_wallpaper(ini, change))
#include "../src/settings/settings_actions.c"
#undef settings_save_wallpaper
static HANDLE bouquet_started, bouquet_continue;
static LONG bouquet_calls;
static HBITMAP fixture_bouquet(DiscoverPreferences *input) {
    if (bouquet_started) {
        assert(GetCurrentThreadId() != ui_thread);
        InterlockedIncrement(&bouquet_calls);
        SetEvent(bouquet_started);
        assert(WaitForSingleObject(bouquet_continue, 5000) == WAIT_OBJECT_0);
    }
    return discover_bouquet_preview(input);
}
#define discover_bouquet_preview fixture_bouquet
#include "../src/settings/settings_preview.c"
#undef discover_bouquet_preview
// Keep the dialog clock, timer and window calls under the same fixture hooks.
#include "../src/settings/settings_store_dialog.c"
#undef renderer_present
#undef SetTimer
#undef GetTickCount64
#undef scene_load_source
#undef settings_dark_mode
#undef SystemParametersInfoW
#undef ShellExecuteW
#undef legacy_visualizer_destroy
#undef legacy_visualizer_poll_start
#undef legacy_visualizer_cancel_start
#undef legacy_visualizer_start
#undef legacy_visualizer_available
#undef discover_thumbnail
#undef desktop_displays_read
#undef GetMonitorInfoW
#undef DialogBoxParamW
#undef CreateDialogParamW
#undef ShowWindow
#include <oleacc.h>

static int reloads, startup_writes, saver_writes;
static BOOL test_world_creating;
static BOOL fixture_world_creating(const WCHAR *identity) {
    assert(!identity);
    return test_world_creating;
}

static BOOL update_supported = TRUE;
static StoreUpdateState update_start = STORE_UPDATE_CHECKING, update_result;
static int update_checks, manual_checks, update_cancels;
static BOOL allow_store_install;
static int update_installs;
static ULONGLONG notice_shown;
static const WCHAR *expected_update_message;
static int update_dialogs;

// A/M begin (automatic/manual), P poll, C cancel, I install. Validate the owner at dispatch.
static char calls[64];
static size_t call_count;
static BOOL query_active;

static void record_call(HWND owner, char event) {
    assert(owner && owner == s_window && call_count + 1 < sizeof calls);
    calls[call_count++] = event;
    calls[call_count] = 0;
}

static void expect_calls(const char *expected) {
    assert(!strcmp(calls, expected));
    call_count = 0;
    calls[0] = 0;
}

BOOL store_update_supported(void) { return update_supported; }
StoreUpdateState store_update_begin(HWND owner, BOOL manual) {
    record_call(owner, manual ? 'M' : 'A');
    query_active = !manual || update_start == STORE_UPDATE_CHECKING;
    if (manual) {
        manual_checks++;
        return update_start;
    }
    update_checks++;
    return STORE_UPDATE_CHECKING;
}
StoreUpdateState store_update_poll(HWND owner, BOOL can_install) {
    record_call(owner, 'P');
    if (!query_active) return STORE_UPDATE_IDLE;
    query_active = update_result == STORE_UPDATE_CHECKING;
    allow_store_install = can_install;
    return update_result;
}
StoreUpdateState store_update_install(HWND owner) {
    assert(owner == s_window && notice_shown && preview_clock - notice_shown >= STORE_UPDATE_NOTICE_MS);
    record_call(owner, 'I');
    update_installs++;
    assert(PostMessageW(owner, STORE_UPDATE_RESULT, STORE_UPDATE_INSTALLED, 0));
    return STORE_UPDATE_CHECKING;
}
void store_update_cancel(HWND owner) {
    record_call(owner, 'C');
    query_active = FALSE;
    update_cancels++;
}

static void check_update_notice(int previous_installs) {
    HWND notice = s_store_notice;
    WCHAR status[128];
    assert(notice && GetWindow(notice, GW_OWNER) == s_window);
    assert(notice_shows == previous_installs + 1 && IsWindowVisible(notice));
    assert(!IsWindowEnabled(s_window) && !GetDlgItem(notice, IDOK));
    assert(GetDlgItemTextW(notice, IDC_STORE_UPDATE_STATUS, status, ARRAYSIZE(status)) &&
           wcsstr(status, L"5 seconds"));
    assert(last_timer == STORE_UPDATE_TIMER && last_delay == 1000);
    SendMessageW(notice, WM_CLOSE, 0, 0);
    preview_clock += STORE_UPDATE_NOTICE_MS - 1;
    SendMessageW(notice, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(GetDlgItemTextW(notice, IDC_STORE_UPDATE_STATUS, status, ARRAYSIZE(status)) &&
           wcsstr(status, L"1 second."));
    assert(update_installs == previous_installs);
    ++preview_clock;
    SendMessageW(notice, WM_TIMER, STORE_UPDATE_TIMER, 0);
    SendMessageW(notice, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(update_installs == previous_installs + 1);
    preview_clock = 0;
    MSG message;
    assert(PeekMessageW(&message, s_window, STORE_UPDATE_RESULT, STORE_UPDATE_RESULT, PM_REMOVE));
    DispatchMessageW(&message);
    assert(!IsWindow(notice) && IsWindowEnabled(s_window));
}

static BOOL WINAPI fixture_show_window(HWND window, int mode) {
    if (window == s_store_notice && mode == SW_SHOW) notice_shows++;
    return ShowWindow(window, mode);
}

// Exercise the native modal path, dismissing during initialization before it becomes visible.
static INT_PTR CALLBACK check_result_proc(HWND dialog, UINT message, WPARAM w, LPARAM l) {
    INT_PTR handled = store_dialog_proc(dialog, message, w, l);
    if (message != WM_INITDIALOG) return handled;
    WCHAR title[80];
    assert(GetDlgItem(dialog, IDOK) && !GetDlgItem(dialog, IDC_STORE_UPDATE_TIME));
    assert(GetDlgItemTextW(dialog, IDC_STORE_UPDATE_TITLE, title, ARRAYSIZE(title)) &&
           !wcscmp(title, expected_update_message));
    assert(GetWindowTextLengthW(GetDlgItem(dialog, IDC_STORE_UPDATE_STATUS)) > 0);
    SendDlgItemMessageW(dialog, IDOK, BM_CLICK, 0, 0);
    return FALSE;
}

static INT_PTR WINAPI test_store_dialog(HINSTANCE instance, LPCWSTR resource, HWND owner, DLGPROC proc, LPARAM data) {
    assert(owner == s_window && expected_update_message && proc == store_dialog_proc);
    UpdateDialog *view = (UpdateDialog *)data;
    assert(!wcscmp(view->title, expected_update_message) && view->detail && *view->detail);
    INT_PTR result = store_ui ? DialogBoxParamW(instance, resource, owner, check_result_proc, data) : IDOK;
    assert(result == IDOK && IsWindowEnabled(owner));
    update_dialogs++;
    expected_update_message = NULL;
    return result;
}

static void reload(void) { reloads++; }
static void finish_background(UINT_PTR timer) {
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (timer == BOUQUET_TIMER ? s_preview.bouquet != NULL : s_preset_job != NULL) {
        assert(GetTickCount64() < deadline);
        SendMessageW(s_window, WM_TIMER, timer, 0);
        Sleep(1);
    }
}

static void finish_writes(void) {
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (s_writing) {
        assert(GetTickCount64() < deadline);
        MSG result;
        if (PeekMessageW(&result, s_window, WM_SAVE_READY, WM_SAVE_READY, PM_REMOVE)) DispatchMessageW(&result);
        else MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_POSTMESSAGE);
    }
}

static void click_and_finish(HWND button) {
    SendMessageW(button, BM_CLICK, 0, 0);
    finish_writes();
}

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

static void check_weather_center_zoom(HWND map) {
    RECT original;
    GetWindowRect(map, &original);
    UINT flags = SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE;
    // The 126 px legend leaves an odd 439 x 247 plot.
    assert(SetWindowPos(map, NULL, 0, 0, WEATHER_MAP_WIDTH + 1, 247, flags));
    weather_map_command(map, WEATHER_MAP_RESET);
    weather_map_command(map, WEATHER_MAP_ZOOM_IN);
    WeatherCamera camera, panned;
    assert(weather_map_camera(map, &camera) && camera.zoom == 1.5);
    assert(camera.longitude == 0 && camera.latitude == 0);
    SendMessageW(map, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(map, WM_KEYDOWN, VK_UP, 0);
    assert(weather_map_camera(map, &panned) && panned.longitude != 0 && panned.latitude != 0);
    SendMessageW(map, WM_KEYDOWN, VK_ADD, 0);
    assert(weather_map_camera(map, &camera) && camera.zoom == 2.25);
    assert(camera.longitude == panned.longitude && camera.latitude == panned.latitude);
    SendMessageW(map, WM_KEYDOWN, VK_SUBTRACT, 0);
    assert(weather_map_camera(map, &camera) && camera.zoom == 1.5);
    assert(camera.longitude == panned.longitude && camera.latitude == panned.latitude);
    assert(SetWindowPos(map, NULL, 0, 0, original.right - original.left, original.bottom - original.top, flags));
    weather_map_command(map, WEATHER_MAP_RESET);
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

static void check_version_focus_frame(void) {
    RECT bounds;
    assert(GetClientRect(s_store_version, &bounds));
    HDC screen = GetDC(s_window);
    HDC normal = CreateCompatibleDC(screen), focused = CreateCompatibleDC(screen);
    HBITMAP normal_image = CreateCompatibleBitmap(screen, bounds.right, bounds.bottom);
    HBITMAP focused_image = CreateCompatibleBitmap(screen, bounds.right, bounds.bottom);
    assert(screen && normal && focused && normal_image && focused_image);
    HGDIOBJ normal_original = SelectObject(normal, normal_image);
    HGDIOBJ focused_original = SelectObject(focused, focused_image);
    DRAWITEMSTRUCT item = { .CtlType = ODT_BUTTON, .CtlID = ID_STORE_CHECK, .hDC = normal, .rcItem = bounds };
    assert(draw_button(&item));
    item.hDC = focused;
    item.itemState = ODS_FOCUS;
    BOOL previous = s_keyboard_focus;
    s_keyboard_focus = FALSE;
    if (!s_view.high_contrast) {
        assert(draw_button(&item));
        for (int y = 0; y < bounds.bottom; y++)
            for (int x = 0; x < bounds.right; x++)
                assert(GetPixel(normal, x, y) == GetPixel(focused, x, y));
    }
    s_keyboard_focus = TRUE;
    assert(draw_button(&item));
    s_keyboard_focus = previous;

    COLORREF background = GetPixel(normal, 0, 0);
    int text_left = bounds.right, text_right = -1, frame_left = bounds.right, frame_right = -1;
    for (int y = 0; y < bounds.bottom; y++) {
        for (int x = 0; x < bounds.right; x++) {
            COLORREF plain = GetPixel(normal, x, y);
            if (plain != background) {
                text_left = min(text_left, x);
                text_right = max(text_right, x);
            }
            if (plain != GetPixel(focused, x, y)) {
                frame_left = min(frame_left, x);
                frame_right = max(frame_right, x);
            }
        }
    }
    assert(frame_left < text_left && text_left <= text_right && text_right < frame_right);
    assert(abs((text_left - frame_left) - (frame_right - text_right)) <= px(3));
    SelectObject(focused, focused_original);
    SelectObject(normal, normal_original);
    DeleteObject(focused_image);
    DeleteObject(normal_image);
    DeleteDC(focused);
    DeleteDC(normal);
    ReleaseDC(s_window, screen);
}

static void check_visible_in(HWND parent, HWND control) {
    RECT bounds, child;
    assert(GetClientRect(parent, &bounds) && GetWindowRect(control, &child));
    MapWindowPoints(NULL, parent, (POINT *)&child, 2);
    if (!IsWindowVisible(control) || child.left < 0 || child.top < 0 ||
        child.right > bounds.right || child.bottom > bounds.bottom)
        fprintf(stderr, "Layout error: control %d at %ld,%ld..%ld,%ld outside %ldx%ld (page %d, scroll %d, dpi %u)\n",
                GetDlgCtrlID(control), child.left, child.top, child.right, child.bottom,
                bounds.right, bounds.bottom, active_page(), s_view.scroll, s_view.dpi);
    assert(IsWindowVisible(control) && child.left >= 0 && child.top >= 0 &&
           child.right <= bounds.right && child.bottom <= bounds.bottom);
}

static void check_separate(HWND parent, HWND *controls, size_t count) {
    RECT a, b, overlap;
    for (size_t i = 0; i < count; ++i) {
        check_visible_in(parent, controls[i]);
        assert(GetWindowRect(controls[i], &a) && !IsRectEmpty(&a));
        for (size_t j = 0; j < i; ++j) {
            assert(GetWindowRect(controls[j], &b));
            if (IntersectRect(&overlap, &a, &b)) {
                fprintf(stderr, "Overlapping controls %d and %d at %u DPI\n",
                        GetDlgCtrlID(controls[i]), GetDlgCtrlID(controls[j]), s_view.dpi);
                assert(FALSE);
            }
        }
    }
}

static void check_weather_search(void) {
    HWND edit = s_discover.weather_city, map = s_discover.weather_map;
    HWND controls[] = {s_discover.weather_layer, edit, s_discover.weather_find};
    check_separate(s_viewport, controls, ARRAYSIZE(controls));
    WeatherCamera camera;
    // A unique prefix on Enter should use the current layer and open a city-level view.
    SetFocus(edit);
    SetWindowTextW(edit, L"  sUcEaV ");
    MSG enter = {.hwnd = edit, .message = WM_KEYDOWN, .wParam = VK_RETURN};
    assert(settings_ui_translate(&enter));
    assert(weather_map_camera(map, &camera) && camera.longitude == 26.25 && camera.latitude == 47.63 &&
           camera.zoom == 24 && camera.layer == WEATHER_WIND_SPEED);
    // The full unaccented name wins over several longer names starting with São Paulo.
    SetWindowTextW(edit, L"Sao Paulo");
    SendMessageW(s_discover.weather_find, BM_CLICK, 0, 0);
    assert(weather_map_camera(map, &camera) && camera.longitude == -46.64 && camera.latitude == -23.55);
    SetWindowTextW(edit, L"no-such-city-123");
    SendMessageW(s_discover.weather_find, BM_CLICK, 0, 0);
    WCHAR reading[96];
    GetWindowTextW(s_discover.weather_reading, reading, ARRAYSIZE(reading));
    assert(wcsstr(reading, L"No matching city"));
    assert(weather_map_camera(map, &camera) && camera.longitude == -46.64 && camera.latitude == -23.55);
    weather_map_command(map, WEATHER_MAP_RESET);
}

static void check_combo_paint(HWND combo) {
    RECT r;
    assert(GetClientRect(combo, &r));
    HDC screen = GetDC(combo), dc = CreateCompatibleDC(screen);
    HBITMAP image = CreateCompatibleBitmap(screen, r.right, r.bottom);
    HGDIOBJ old = SelectObject(dc, image);
    assert(old);
    SetFocus(combo);
    const UINT messages[] = { WM_KEYDOWN, WM_LBUTTONDOWN };
    for (size_t i = 0; i < ARRAYSIZE(messages); ++i) {
        MSG input = { .hwnd = combo, .message = messages[i], .wParam = VK_SHIFT };
        settings_ui_translate(&input);
        assert(GetFocus() == combo);
        PatBlt(dc, 0, 0, r.right, r.bottom, WHITENESS);
        SendMessageW(combo, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT);
        assert(GetPixel(dc, px(3), px(3)) == s_palette.panel);
        assert(GetPixel(dc, 0, r.bottom/2) == (i ? s_palette.edge : s_palette.accent));
    }
    SelectObject(dc, old);
    DeleteObject(image);
    DeleteDC(dc);
    ReleaseDC(combo, screen);
}

static void check_return_action(HWND action, HWND primary) {
    RECT button, view, other, overlap;
    assert(GetParent(action) == s_window);
    check_visible_in(s_window, action);
    GetWindowRect(action, &button);
    GetWindowRect(s_viewport, &view);
    assert(button.top >= view.bottom && button.left == view.left+px(s_view.layout.pad));
    HWND neighbors[] = { s_status, s_save, primary, s_cancel };
    for (int i = 0; i < ARRAYSIZE(neighbors); i++) {
        GetWindowRect(neighbors[i], &other);
        assert(!IntersectRect(&overlap, &button, &other));
    }
}

// Windows seeds the maximum tracking size from the real desktop even when
// GetMonitorInfoW returns our simulated work area. Keep the app's minimum.
static LRESULT CALLBACK fixture_track_limits(HWND h, UINT message, WPARAM w, LPARAM l,
                                             UINT_PTR id, DWORD_PTR data) {
    LRESULT result = DefSubclassProc(h, message, w, l);
    if (message == WM_GETMINMAXINFO && !IsRectEmpty(&test_work_area)) {
        MINMAXINFO *limits = (MINMAXINFO *)l;
        limits->ptMaxTrackSize.x = test_work_area.right - test_work_area.left;
        limits->ptMaxTrackSize.y = test_work_area.bottom - test_work_area.top;
    }
    return result;
}

static void use_layout_work_area(HWND h) {
    MONITORINFO info = { .cbSize = sizeof info };
    assert(GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &info));
    SetRect(&test_work_area, info.rcWork.left, info.rcWork.top,
            info.rcWork.left + 2560, info.rcWork.top + 1600);
    assert(SetWindowSubclass(h, fixture_track_limits, 1, 0));
}

static void use_wide_layout(HWND h) {
    use_layout_work_area(h);
    assert(SetWindowPos(h, NULL, 0, 0, px(1040), px(700), SWP_NOMOVE | SWP_NOZORDER));
    assert(!s_view.layout.compact);
    SetRectEmpty(&test_work_area);
}

// A correct draft can hide stale text or a stale thumb. Exercise both commit paths
// on the existing private desktop before the layout checks move focus again.
static void check_fps_edits(HWND edit, HWND track) {
    WCHAR text[32];
    SetFocus(edit);
    assert(GetFocus() == edit);
    SetWindowTextW(edit, L"42fps");
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    GetWindowTextW(edit, text, ARRAYSIZE(text));
    assert(draft(L"fps") == 19 && !wcscmp(text, L"19"));

    SetWindowTextW(edit, L"999");
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    GetWindowTextW(edit, text, ARRAYSIZE(text));
    assert(draft(L"fps") == 144 && !wcscmp(text, L"144"));
    assert(SendMessageW(track, TBM_GETPOS, 0, 0) == 143);

    SetWindowTextW(edit, L"-4");
    SetFocus(track);
    GetWindowTextW(edit, text, ARRAYSIZE(text));
    assert(GetFocus() == track && draft(L"fps") == 1 && !wcscmp(text, L"1"));
    assert(SendMessageW(track, TBM_GETPOS, 0, 0) == 0);

    // Restore the clean baseline so the slider must enable Save itself.
    SetFocus(edit);
    SetWindowTextW(edit, L"18.7");
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    GetWindowTextW(edit, text, ARRAYSIZE(text));
    assert(draft(L"fps") == 19 && !wcscmp(text, L"19") && !IsWindowEnabled(s_save));
}

// Crossing the same stretch in both directions must repaint the custom fill,
// including parts outside the system thumb, before the drag ends.
static void check_slider_drag(HWND track, HWND edit) {
    RECT bounds, dirty, thumb;
    GetClientRect(track, &bounds);
    SetFocus(track);
    SendMessageW(track, TBM_GETTHUMBRECT, 0, (LPARAM)&thumb);
    int y = (thumb.top + thumb.bottom) / 2;
    SendMessageW(track, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM((thumb.left+thumb.right)/2, y));
    assert(GetCapture() == track);
    for (int i = 0; i < 4; i++) {
        int x = i % 2 ? 0 : bounds.right;
        SendMessageW(track, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x, y));
        WCHAR text[16];
        GetWindowTextW(edit, text, ARRAYSIZE(text));
        assert(!wcscmp(text, i % 2 ? L"1" : L"60"));
        assert(GetCapture() == track);
    }
    SendMessageW(track, WM_LBUTTONUP, 0, MAKELPARAM(0, y));
    assert(GetCapture() != track && draft(L"fps") == 1);

    // Supply only a thumb-sized update, independent of the installed common controls theme.
    SendMessageW(track, TBM_SETPOS, TRUE, 18);
    ValidateRect(track, NULL);
    InvalidateRect(track, &thumb, FALSE);
    SendMessageW(GetParent(track), WM_HSCROLL, MAKEWPARAM(TB_THUMBTRACK, 18), (LPARAM)track);
    assert(GetUpdateRect(track, &dirty, FALSE) && EqualRect(&dirty, &bounds));
    assert(draft(L"fps") == 19 && !IsWindowEnabled(s_save));
}

// Position and edit checks miss stale pixels when the native control repaints
// only its own thumb. Flush pending paint without forcing a fresh full redraw.
static void check_fps_pixels(HWND track, int previous_x, COLORREF fill) {
    RECT bounds, thumb;
    UpdateWindow(track);
    GetClientRect(track, &bounds);
    SendMessageW(track, TBM_GETTHUMBRECT, 0, (LPARAM)&thumb);
    int x = (thumb.left + thumb.right) / 2, y = bounds.bottom / 2;
    HDC dc = GetDC(track);
    assert(dc && GetPixel(dc, (previous_x+x)/2, y) == fill);
    assert(GetPixel(dc, previous_x, y+px(5)) == s_palette.panel);
    assert(GetPixel(dc, x, y+px(5)) == s_palette.accent);
    ReleaseDC(track, dc);
}

static void check_programmatic_slider_paint(HWND track, HWND edit) {
    SetFocus(edit);
    RedrawWindow(track, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
    RECT old;
    SendMessageW(track, TBM_GETTHUMBRECT, 0, (LPARAM)&old);
    SetWindowTextW(edit, L"55");
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    assert(draft(L"fps") == 55);
    check_fps_pixels(track, (old.left + old.right) / 2, s_palette.accent);

    SendMessageW(track, TBM_GETTHUMBRECT, 0, (LPARAM)&old);
    SendMessageW(s_fps_defaults, BM_CLICK, 0, 0);
    assert(draft(L"fps") == 30);
    check_fps_pixels(track, (old.left + old.right) / 2, s_palette.edge);
}

static LRESULT CALLBACK observe_page_selection(HWND h, UINT m, WPARAM w, LPARAM l,
                                              UINT_PTR id, DWORD_PTR data) {
    if (m == CB_SETCURSEL) {
        *(BOOL *)data = TRUE;
        assert(!IsWindowVisible(h)); // Native selection drawing must stay off screen.
    }
    return DefSubclassProc(h, m, w, l);
}

static void check_first_frame(HWND track, HWND symbol) {
    // Sample the first frame without pumping messages or forcing a corrective paint.
    RECT thumb, bounds;
    SendMessageW(track, TBM_GETTHUMBRECT, 0, (LPARAM)&thumb);
    GetClientRect(track, &bounds);
    HDC dc = GetDC(track);
    assert(GetPixel(dc, (thumb.left+thumb.right)/2, bounds.bottom/2) == s_palette.accent);
    ReleaseDC(track, dc);
    dc = GetDC(symbol);
    assert(GetPixel(dc, px(3), px(3)) == s_palette.panel);
    ReleaseDC(symbol, dc);
}

static LRESULT CALLBACK count_control_paints(HWND h, UINT m, WPARAM w, LPARAM l,
                                            UINT_PTR id, DWORD_PTR data) {
    if (m == WM_PAINT) ++*(int *)data;
    return DefSubclassProc(h, m, w, l);
}

static void check_local_repaints(HWND h, HWND track) {
    // Sample an unrelated slider. Correct final pixels can hide a full page
    // redraw on every hover, move, or release of the title bar.
    int slider = 0, checkbox = 0;
    RedrawWindow(h, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN);
    assert(SetWindowSubclass(track, count_control_paints, 37, (DWORD_PTR)&slider));
    assert(SetWindowSubclass(s_wallpaper_enabled, count_control_paints, 37, (DWORD_PTR)&checkbox));
    RedrawWindow(track, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
    assert(slider > 0);
    slider = checkbox = 0;
    SendMessageW(s_wallpaper_enabled, WM_MOUSEMOVE, 0, MAKELPARAM(10,10));
    InvalidateRect(s_wallpaper_enabled, NULL, FALSE);
    RedrawWindow(h, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN);
    assert(checkbox > 0 && slider == 0);
    SendMessageW(s_wallpaper_enabled, WM_MOUSELEAVE, 0, 0);
    RedrawWindow(h, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN);

    RECT before, after;
    GetWindowRect(h, &before);
    slider = 0;
    SendMessageW(h, WM_ENTERSIZEMOVE, 0, 0);
    assert(SetWindowPos(h, NULL, before.left+1, before.top, before.right-before.left,
                        before.bottom-before.top, SWP_NOZORDER | SWP_NOACTIVATE));
    GetWindowRect(h, &after);
    assert(after.left == before.left+1 && after.right == before.right+1);
    RedrawWindow(h, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN);
    assert(slider == 0);
    SendMessageW(h, WM_EXITSIZEMOVE, 0, 0);
    RedrawWindow(h, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN);
    assert(slider == 0);
    assert(RemoveWindowSubclass(track, count_control_paints, 37));
    assert(RemoveWindowSubclass(s_wallpaper_enabled, count_control_paints, 37));
}

static void finish_display_refresh(HWND h) {
    ULONGLONG deadline = GetTickCount64() + 5000;
    SendMessageW(h, WM_TIMER, MONITOR_REFRESH_TIMER, 0);
    assert(s_display_read);
    while (s_display_read) {
        assert(GetTickCount64() < deadline);
        Sleep(1);
        SendMessageW(h, WM_TIMER, MONITOR_REFRESH_TIMER, 0);
    }
}

static void check_screen_layout(const WCHAR *ini) {
    test_theme = DARK_THEME;
    test_display_count = 1;
    update_supported = TRUE;
    write_bytes(ini, "[engine]\nfps=19\nfps_battery=8\nautomatic_update_checks=0\n");
    int before = reloads;
    HWND h = settings_ui_show(NULL,ini,reload,write_startup,FALSE,write_saver,FALSE,NULL,NULL);
    assert(h && (GetWindowLongW(h, GWL_STYLE) & WS_THICKFRAME));
    int fps = setting_index(L"fps"), battery = setting_index(L"fps_battery");
    assert(!s_controls[fps].track);
    use_wide_layout(h); // Keep both sampled controls inside the viewport.
    BOOL selected = FALSE;
    HWND symbol = s_monitors.single_size;
    assert(SetWindowSubclass(symbol, observe_page_selection, 1, (DWORD_PTR)&selected));
    show_page(PAGE_SCREEN);
    assert(selected && RemoveWindowSubclass(symbol, observe_page_selection, 1));
    HWND track = s_controls[fps].track, edit = s_controls[fps].value_hwnd;
    assert(track && edit && IsWindowVisible(symbol) && IsWindowVisible(s_mouse_interactions));
    check_first_frame(track, symbol);
    check_local_repaints(h, track);
    assert(GetNextDlgTabItem(h, s_wallpaper_enabled, FALSE) == s_mouse_interactions);
    assert(GetNextDlgTabItem(h, s_fps_defaults, FALSE) == track);
    assert(GetNextDlgTabItem(h, s_controls[battery].value_hwnd, FALSE) == symbol);
    check_accessible_name(edit, L"Plugged-in FPS");
    check_accessible_name(symbol, L"Symbol size");
    // A refresh change must update already-created tracks and numeric input together.
    fixture_refresh_hz = 144;
    finish_display_refresh(h);
    assert(SendMessageW(s_controls[battery].track, TBM_GETRANGEMAX, 0, 0) == 143);
    check_fps_edits(edit, track);
    fixture_refresh_hz = 60;
    finish_display_refresh(h);
    assert(SendMessageW(track, TBM_GETRANGEMAX, 0, 0) == 59);

    // Invalidate even unchanged child rectangles after resize. Parent paint clips children.
    ValidateRect(s_cancel, NULL);
    assert(!GetUpdateRect(s_cancel, NULL, FALSE));
    SendMessageW(h, WM_SIZE, SIZE_RESTORED, 0);
    assert(GetUpdateRect(s_cancel, NULL, FALSE));
    check_slider_drag(track, edit);
    check_programmatic_slider_paint(track, edit);
    SendMessageW(track, TBM_SETPOS, TRUE, 26);
    SendMessageW(GetParent(track), WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK,0), (LPARAM)track);
    WCHAR slider_text[32];
    GetWindowTextW(edit, slider_text, ARRAYSIZE(slider_text));
    assert(draft(L"fps") == 27 && !wcscmp(slider_text, L"27") && IsWindowEnabled(s_save));
    SendMessageW(symbol, CB_SETCURSEL, 3, 0);
    SendMessageW(GetParent(symbol), WM_COMMAND, MAKEWPARAM(ID_SINGLE_SYMBOL_SIZE,CBN_SELCHANGE), (LPARAM)symbol);
    int count = s_child_count;
    HMONITOR monitor = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST);
    use_layout_work_area(h);
    MINMAXINFO limits = { .ptMaxTrackSize = {1024, 768} };
    SendMessageW(h, WM_GETMINMAXINFO, 0, (LPARAM)&limits);
    assert(limits.ptMaxTrackSize.x == 2560 && limits.ptMaxTrackSize.y == 1600);
    for (UINT dpi = 96; dpi <= 192; dpi += 24) {
        // Visibility alone misses focus lost when the rail collapses or returns.
        SetFocus(s_navigation.rail[CATEGORY_GENERAL]);
        assert(GetFocus() == s_navigation.rail[CATEGORY_GENERAL]);
        RECT r = { test_work_area.left, test_work_area.top };
        r.right = r.left + MulDiv(750,dpi,96);
        r.bottom = r.top + MulDiv(460,dpi,96);
        SendMessageW(h, WM_DPICHANGED, MAKELONG(dpi,dpi), (LPARAM)&r);
        assert(s_view.dpi == dpi && s_view.layout.compact && s_view.scroll_max > 0);
        assert(GetFocus() == s_navigation.menu);
        assert(IsWindowVisible(s_navigation.menu) && !IsWindowVisible(s_navigation.rail[0]));
        // Inspect the native popup without starting a modal menu loop.
        if (dpi == 96) {
            HMENU menu = navigation_create_menu(&s_navigation);
            assert(menu && GetMenuItemCount(menu) == 3);
            assert(GetMenuState(menu, ID_NAV_BASE + CATEGORY_GENERAL, MF_BYCOMMAND) == MF_CHECKED);
            assert(GetMenuState(menu, ID_NAV_BASE + CATEGORY_MONITORS, MF_BYCOMMAND) == MF_GRAYED);
            DestroyMenu(menu);
        }
        HWND footer_actions[] = { s_save, s_cancel };
        check_separate(h, footer_actions, ARRAYSIZE(footer_actions));
        SetFocus(s_wallpaper_enabled);
        SendMessageW(s_viewport, WM_VSCROLL, SB_TOP, 0);
        RECT footer, after;
        GetWindowRect(s_save, &footer);
        SetFocus(symbol);
        assert(s_view.scroll > 0);
        check_visible_in(s_viewport, symbol);
        GetWindowRect(s_save, &after);
        assert(EqualRect(&footer, &after));
        if (dpi == 96) {
            // A native popup can stay at its old screen coordinates after its anchor moves.
            SendMessageW(symbol, CB_SHOWDROPDOWN, TRUE, 0);
            assert(SendMessageW(symbol, CB_GETDROPPEDSTATE, 0, 0));
            int previous = s_view.scroll;
            SendMessageW(s_viewport, WM_VSCROLL, SB_LINEUP, 0);
            assert(s_view.scroll < previous && !SendMessageW(symbol, CB_GETDROPPEDSTATE, 0, 0));
            SetFocus(track);
            SendMessageW(symbol, CB_SHOWDROPDOWN, TRUE, 0);
            assert(GetFocus() != symbol && SendMessageW(symbol, CB_GETDROPPEDSTATE, 0, 0));
            SendMessageW(h, WM_MOVE, 0, MAKELPARAM(40, 40));
            assert(!SendMessageW(symbol, CB_GETDROPPEDSTATE, 0, 0));
            assert(SendMessageW(symbol, CB_GETCURSEL, 0, 0) == 3);
        }
        SetFocus(track);
        check_visible_in(s_viewport, track);
        MSG wheel = { .hwnd = track, .message = WM_MOUSEWHEEL, .wParam = MAKEWPARAM(0,WHEEL_DELTA) };
        assert(!settings_ui_translate(&wheel));
        SetFocus(s_wallpaper_enabled);
        assert(settings_ui_translate(&wheel) && draft(L"fps") == 27);
        SetFocus(edit);
        check_visible_in(s_viewport, edit);
        SendMessageW(h, WM_THEMECHANGED, 0, 0);
        assert(GetFocus() == edit && s_child_count == count && edit == s_controls[fps].value_hwnd);
        assert(SendMessageW(symbol, CB_GETCURSEL, 0, 0) == 3 && draft(L"fps") == 27);
        // Simulating WM_DPICHANGED doesn't rescale the real nonclient frame.
        RECT outer, client;
        GetWindowRect(h, &outer);
        GetClientRect(h, &client);
        r.right = r.left + px(1040) + outer.right-outer.left-client.right;
        r.bottom = r.top + px(664) + outer.bottom-outer.top-client.bottom;
        SetFocus(s_navigation.menu);
        assert(GetFocus() == s_navigation.menu);
        reflow(h, monitor, dpi, &r);
        assert(GetFocus() == s_navigation.rail[CATEGORY_GENERAL]);
        assert(GetClientRect(h, &client));
        if (client.right != px(1040) || client.bottom != px(664))
            fprintf(stderr, "Settings at %u DPI requested %dx%d client, got %ldx%ld\n",
                    dpi, px(1040), px(664), client.right, client.bottom);
        assert(client.right == px(1040) && client.bottom == px(664));
        assert(!s_view.layout.compact && !s_view.scroll && !s_view.scroll_max);
        check_visible_in(s_viewport, symbol);
        HWND tabs[] = { s_navigation.tabs[0], s_navigation.tabs[1], s_navigation.tabs[2] };
        check_separate(s_viewport, tabs, ARRAYSIZE(tabs));
    }
    s_view.high_contrast = FALSE;
    s_palette = settings_palette(TRUE, FALSE);
    check_combo_paint(symbol);
    HDC edit_dc = GetDC(edit);
    assert(SendMessageW(GetParent(edit), WM_CTLCOLOREDIT, (WPARAM)edit_dc, (LPARAM)edit));
    assert(GetBkColor(edit_dc) == s_palette.panel && GetDCBrushColor(edit_dc) == s_palette.panel);
    assert(GetTextColor(edit_dc) == s_palette.text);
    ReleaseDC(edit, edit_dc);
    COMBOBOXINFO combo = { .cbSize = sizeof combo };
    assert(GetComboBoxInfo(symbol, &combo));
    HDC dc = GetDC(combo.hwndList);
    assert(SendMessageW(symbol, WM_CTLCOLORLISTBOX, (WPARAM)dc, (LPARAM)combo.hwndList));
    assert(GetBkColor(dc) == s_palette.panel && GetTextColor(dc) == s_palette.text);
    ReleaseDC(combo.hwndList, dc);
    SettingsPalette contrast = settings_palette(TRUE, TRUE);
    assert(contrast.canvas == GetSysColor(COLOR_WINDOW) && contrast.text == GetSysColor(COLOR_WINDOWTEXT));
    SendMessageW(h, WM_SYSCOLORCHANGE, 0, 0);
    SendMessageW(s_navigation.tabs[1], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_SCREENSAVER && IsWindowVisible(s_start_screensaver));
    show_page(PAGE_DISCOVER);
    settings_ui_open_screensaver();
    assert(s_navigation.page == PAGE_SCREENSAVER && GetFocus() == s_screensaver_enabled && draft(L"fps") == 27);
    SendMessageW(s_navigation.tabs[2], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_ABOUT && IsWindowVisible(s_about_contact));
    SendMessageW(s_navigation.tabs[0], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_SCREEN && draft(L"fps") == 27);
    show_page(PAGE_DISCOVER);
    // A tall compact window used to center a capped poster above two empty text blocks.
    assert(open_discover_entry(discover_wallpaper_entry(IDR_DISCOVER_DEEP_SEA)));
    test_work_area.right = test_work_area.left + 1280;
    test_work_area.bottom = test_work_area.top + 1600;
    reflow(h, monitor, 192, &test_work_area);
    RECT poster, description, first, body;
    GetClientRect(s_body, &body);
    GetWindowRect(s_discover.image, &poster);
    GetWindowRect(s_discover.description, &description);
    GetWindowRect(s_discover.labels[0], &first);
    int poster_width = poster.right-poster.left;
    assert(s_view.layout.compact && poster_width >= body.right*93/100);
    assert(abs(poster.bottom-poster.top - poster_width*9/16) <= 2);
    assert(description.top >= poster.bottom && description.top-poster.bottom <= px(60));
    assert(first.top >= description.bottom && first.top-description.top <= px(36));
    test_work_area.right = test_work_area.left + 750;
    reflow(h, monitor, 192, &test_work_area);
    RECT wrapped;
    GetWindowRect(s_discover.description, &wrapped);
    GetWindowRect(s_discover.labels[0], &first);
    assert(wrapped.bottom-wrapped.top >= 2*(description.bottom-description.top) && first.top >= wrapped.bottom);
    open_discover_entry(discover_wallpaper_entry(IDR_DISCOVER_HANOI));
    change_discover_option(0, 8);
    check_visible_in(s_content, s_discover.image);
    check_visible_in(s_content, s_save_tuning);
    test_work_area.right = test_work_area.left + 750;
    test_work_area.bottom = test_work_area.top + 460;
    reflow(h, monitor, 192, &test_work_area);
    assert(!(GetWindowLongW(s_viewport,GWL_STYLE) & WS_HSCROLL));
    check_visible_in(s_content,s_discover.sliders[0]);
    SetFocus(s_save_tuning);
    check_visible_in(s_viewport, s_save_tuning);
    show_page(PAGE_SCREEN);
    assert(!(GetWindowLongW(s_viewport,GWL_STYLE) & WS_HSCROLL) && s_view.layout.stacked);
    SetFocus(symbol);
    check_visible_in(s_viewport, symbol);
    check_visible_in(h, s_save);
    assert(reloads == before && GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 19);
    settings_ui_close();
    SetRectEmpty(&test_work_area);
    assert(!s_content && !s_viewport && !s_view.scroll_max && !s_ready);
    test_theme = SYSTEM_THEME;
}

static void check_fresh_library(const WCHAR *ini) {
    int before = reloads;
    size_t loads = test_poster_loads;
    test_display_count = 1;
    assert(GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES);
    HWND h = settings_ui_show(NULL,ini,reload,write_startup,FALSE,write_saver,FALSE,NULL,NULL);
    assert(h && library_open() && !saved_wallpaper() && !IsWindowEnabled(s_save));
    for (int i = 0; i < LIBRARY_SIZE; ++i)
        check_accessible_name(s_discover.cards[i], wallpaper_item(i).title);
    HWND first = s_discover.cards[0], last = s_discover.cards[LIBRARY_SIZE-1];
    SetFocus(first);
    use_layout_work_area(h);
    const UINT scales[] = {96, 144, 192, 168, 120, 96};
    for (size_t i = 0; i < ARRAYSIZE(scales); ++i) {
        UINT dpi = scales[i];
        RECT r = { test_work_area.left, test_work_area.top };
        r.right = r.left + MulDiv(750,dpi,96);
        r.bottom = r.top + MulDiv(460,dpi,96);
        SendMessageW(h, WM_DPICHANGED, MAKELONG(dpi,dpi), (LPARAM)&r);
        assert(s_view.dpi == dpi && GetFocus() == first && s_view.scroll_max > 0);
        assert(!(GetWindowLongW(s_viewport,GWL_STYLE) & WS_HSCROLL));
        MSG end = { .hwnd = first, .message = WM_KEYDOWN, .wParam = VK_END };
        assert(settings_ui_translate(&end) && GetFocus() == last);
        check_visible_in(s_viewport, last);
        MSG home = { .hwnd = last, .message = WM_KEYDOWN, .wParam = VK_HOME };
        assert(settings_ui_translate(&home) && GetFocus() == first);
        check_visible_in(s_viewport, first);
    }
    MSG enter = { .hwnd = first, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    assert(settings_ui_translate(&enter) && campfire_detail());
    SetFocus(s_discover.back);
    const int themes[] = {LIGHT_THEME, DARK_THEME, CONTRAST_THEME, LIGHT_THEME};
    for (size_t i = 0; i < ARRAYSIZE(themes); ++i) {
        test_theme = themes[i];
        SendMessageW(h, WM_SETTINGCHANGE, SPI_SETHIGHCONTRAST, 0);
        SettingsPalette expected = settings_palette(test_theme == DARK_THEME, test_theme == CONTRAST_THEME);
        assert(s_view.high_contrast == (test_theme == CONTRAST_THEME));
        assert(s_palette.canvas == expected.canvas && s_palette.text == expected.text);
        assert(GetFocus() == s_discover.back && campfire_detail() && !IsWindowEnabled(s_save));
    }
    test_theme = SYSTEM_THEME;
    SendMessageW(h, WM_THEMECHANGED, 0, 0);
    MSG escape = { .hwnd = GetFocus(), .message = WM_KEYDOWN, .wParam = VK_ESCAPE };
    assert(settings_ui_translate(&escape) && library_open() && GetFocus() == first);
    assert(test_poster_loads - loads <= discover_count());
    HBITMAP poster = preview_poster(&s_preview, 0);
    size_t cached = test_poster_loads;
    assert(poster && preview_poster(&s_preview, 0) == poster && test_poster_loads == cached);
    settings_ui_close();
    assert(!s_preview.posters && !s_preview.poster_count && !s_preview.campfire);
    SetRectEmpty(&test_work_area);
    assert(reloads == before && GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES);
}

static void check_tab_underline(HWND tab, BOOL selected) {
    HDC screen = GetDC(tab), dc = CreateCompatibleDC(screen);
    DRAWITEMSTRUCT item = { .CtlType = ODT_BUTTON, .CtlID = GetDlgCtrlID(tab), .hwndItem = tab, .hDC = dc };
    assert(GetClientRect(tab, &item.rcItem));
    int w = item.rcItem.right, h = item.rcItem.bottom;
    HBITMAP image = CreateCompatibleBitmap(screen, w, h);
    HGDIOBJ old = SelectObject(dc, image);
    assert(old);
    COLORREF line = s_view.high_contrast ? s_palette.text : s_palette.accent;
    for (int pressed = 0; pressed <= 1; ++pressed) {
        item.itemState = pressed ? ODS_SELECTED : 0;
        assert(draw_button(&item));
        assert(GetPixel(dc, w/2, h-1) == (selected ? line : s_palette.canvas));
    }
    SelectObject(dc, old);
    DeleteObject(image);
    DeleteDC(dc);
    ReleaseDC(tab, screen);
}

static void finish_preview(void) {
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (s_preview.job) {
        assert(GetTickCount64() < deadline);
        SendMessageW(s_window, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
        if (s_preview.job) Sleep(1);
    }
}

static void check_preview_cycles(const WCHAR *ini) {
    int before = reloads;
    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    double total_ms = 0, peak_ms = 0;
    test_display_count = 1;
    UiResources warm = {0};
    for (int cycle = 0; cycle < 6; ++cycle) {
        int renders = preview_renders;
        HWND h = settings_ui_show(NULL,ini,reload,write_startup,FALSE,write_saver,FALSE,NULL,NULL);
        assert(h && library_open());
        assert(!wcscmp(s_subtitle, ASCIIWALL_DEV ? L"v1.2.3 (dev)" : L"v1.2.3"));
        WCHAR current[160];
        GetWindowTextW(s_discover.current, current, ARRAYSIZE(current));
        assert(!wcscmp(current, L"In use \u00B7 Campfire  \u203A"));
        preview_clock = GetTickCount64() + 1;
        QueryPerformanceCounter(&start);
        SendMessageW(s_discover.cards[0], BM_CLICK, 0, 0);
        QueryPerformanceCounter(&end);
        double ms = 1000. * (end.QuadPart-start.QuadPart) / frequency.QuadPart;
        total_ms += ms;
        peak_ms = max(peak_ms, ms);
        finish_preview();
        assert(campfire_detail() && s_preview.snapshot && !s_preview.due);
        WCHAR caption[80];
        GetWindowTextW(s_discover.caption, caption, ARRAYSIZE(caption));
        assert(!wcscmp(caption, L"In use \u00B7 Draft preview"));
        assert(preview_renders == renders + 1 && rendered_season == SEASON_WINTER);
        HBITMAP retained = s_preview.snapshot;
        unsigned winter = preview_hash(retained);
        check_tab_underline(s_discover.customize, TRUE);
        check_tab_underline(s_discover.presets, FALSE);
        SendMessageW(s_discover.presets, BM_CLICK, 0, 0);
        check_tab_underline(s_discover.customize, FALSE);
        check_tab_underline(s_discover.presets, TRUE);
        assert(s_preview.snapshot == retained && !s_preview.due);
        const int edits[] = { PRESET_SPRING_SHOWER, PRESET_CLASSIC, PRESET_SUMMER_DAY };
        for (size_t i = 0; i < ARRAYSIZE(edits); ++i) {
            preview_clock += 100;
            last_timer = 0;
            SendMessageW(s_preset_buttons[edits[i]], BM_CLICK, 0, 0);
            assert(last_timer == CAMPFIRE_PREVIEW_TIMER && last_delay == 500);
            assert(s_preview.due == preview_clock + 500);
        }
        preview_clock += 499;
        SendMessageW(h, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
        assert(last_timer == CAMPFIRE_PREVIEW_TIMER && last_delay == 1);
        assert(preview_renders == renders + 1 && s_preview.snapshot == retained);
        assert(preview_hash(retained) == winter && draft(L"season") == SEASON_SUMMER);
        ++preview_clock;
        SendMessageW(h, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
        SendMessageW(h, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
        finish_preview();
        assert(!s_preview.due && preview_renders == renders + 2);
        assert(rendered_season == SEASON_SUMMER && preview_hash(s_preview.snapshot) != winter);

        SendMessageW(s_preset_buttons[PRESET_CLASSIC], BM_CLICK, 0, 0);
        assert(s_preview.due);
        if (!cycle) {
            // Hold a real render across resize. Its winter image must never replace summer.
            preview_started = CreateEventW(NULL, TRUE, FALSE, NULL);
            preview_continue = CreateEventW(NULL, TRUE, FALSE, NULL);
            assert(preview_started && preview_continue);
            preview_clock += 500;
            SendMessageW(h, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
            assert(WaitForSingleObject(preview_started, 3000) == WAIT_OBJECT_0);
            PreviewJob *old = s_preview.job;
            assert(old);
            InterlockedIncrement(&old->references);
            HBITMAP summer = s_preview.snapshot;
            SendMessageW(h, WM_SIZE, SIZE_RESTORED, 0);
            SetEvent(preview_continue);
            ULONGLONG until = GetTickCount64() + 5000;
            while (!InterlockedCompareExchange(&old->done, 0, 0) && GetTickCount64() < until) Sleep(1);
            assert(old->image && rendered_season == SEASON_WINTER && old->image != summer);
            SendMessageW(h, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
            assert(!s_preview.job && s_preview.snapshot == summer && s_preview.due);
            release_preview(old);
            CloseHandle(preview_started);
            CloseHandle(preview_continue);
            preview_started = preview_continue = NULL;
            ++renders;
        }
        SendMessageW(s_discover.back, BM_CLICK, 0, 0);
        assert(library_open() && !s_preview.due && !s_preview.snapshot);
        size_t entry = discover_wallpaper_entry(IDR_DISCOVER_HANOI);
        // Gallery, Campfire and optionless wallpapers should pay no editor cost.
        assert(!GetDlgItem(s_content, ID_DISCOVER_OPTION));
        if (!cycle) {
            size_t neon = discover_wallpaper_entry(IDR_DISCOVER_NEON_GRID);
            SendMessageW(s_discover.cards[neon+1], BM_CLICK, 0, 0);
            assert(catalog_detail() && s_discover.entry == neon);
            assert(!GetDlgItem(s_content, ID_DISCOVER_OPTION));
            SendMessageW(s_discover.back, BM_CLICK, 0, 0);

            // Exhaust the registry after the first label and combo, then retry.
            int saved = s_child_count;
            s_child_count = ARRAYSIZE(s_children) - 2;
            SetWindowTextW(s_status, L"");
            SendMessageW(s_discover.cards[entry+1], BM_CLICK, 0, 0);
            WCHAR status[64];
            GetWindowTextW(s_status, status, ARRAYSIZE(status));
            assert(!wcscmp(status, L"Could not open wallpaper options."));
            assert(library_open() && s_child_count == ARRAYSIZE(s_children) - 2);
            assert(!GetDlgItem(s_content, ID_DISCOVER_OPTION) && !s_discover.choices[0]);
            s_child_count = saved;
        }
        SendMessageW(s_discover.cards[entry+1], BM_CLICK, 0, 0);
        HWND rings = s_discover.sliders[0];
        assert(IsWindowVisible(rings) && GetNextDlgTabItem(h, s_discover.back, FALSE) == rings);
        assert(s_discover.choices[0] && s_discover.choices[DISCOVER_BOUQUET_BASE]);
        assert(s_discover.sliders[1] && !s_discover.choices[1] && !s_discover.choices[2]);
        if (!cycle) {
            SendMessageW(s_discover.back, BM_CLICK, 0, 0);
            SendMessageW(s_discover.cards[entry+1], BM_CLICK, 0, 0);
            assert(IsWindowVisible(rings) && s_discover.sliders[0] == rings);
        }
        preview_clock += 500;
        SendMessageW(h, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
        assert(catalog_detail() && s_discover.entry == entry);
        assert(!IsWindowVisible(s_discover.caption) && !GetWindowTextLengthW(s_discover.caption));
        assert(preview_cached(&s_preview, entry) && !s_preview.variant && !s_preview.snapshot);
        assert(!s_preview.job && !s_preview.due && preview_renders == renders + 2);
        preview_clock = 0;
        // Check this window's cached poster before another opening can mask a missed release.
        HBITMAP poster = preview_cached(&s_preview, entry);
        BITMAP bitmap;
        assert(GetObjectW(poster, sizeof bitmap, &bitmap) == sizeof bitmap);
        if (cycle % 3 == 0) {
            SendMessageW(h, WM_COMMAND, ID_NAV_BASE + CATEGORY_GENERAL, 0);
            assert(s_navigation.category == CATEGORY_GENERAL);
            SendMessageW(h, WM_COMMAND, ID_CLOSE, 0);
            assert(IsWindow(h) && "Only menu navigation accepts a missing control");
            SendMessageW(h, WM_COMMAND, MAKEWPARAM(ID_CLOSE, BN_CLICKED), (LPARAM)s_save);
            assert(IsWindow(h) && s_window == h);
            SendMessageW(s_cancel, BM_CLICK, 0, 0);
        } else if (cycle % 3 == 1) {
            SendMessageW(h, WM_CLOSE, 0, 0);
        } else {
            settings_ui_close();
        }
        assert(!IsWindow(h));
        assert(!GetObjectW(poster, sizeof bitmap, &bitmap));
        assert(!s_window && !s_preview.posters && reloads == before);
        assert(GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES);
        // This synchronous fixture has no host loop. Let Windows service sent
        // messages after teardown without consuming any queued notifications.
        MSG pending;
        PeekMessageW(&pending, NULL, 0, 0, PM_NOREMOVE);
        if (cycle == 1) warm = ui_resources();
    }
    printf("Campfire open (6 cycles) mean=%.2f ms peak=%.2f ms\n", total_ms/6, peak_ms);
    check_ui_resources("Settings reopen", warm);
}

static void check_library(const WCHAR *ini) {
    test_display_count = 2;
    write_bytes(ini, "[engine]\nfps=19\nenabled=1\n[scene]\nseason=0\n"
                     "[monitors]\nshared=0\n[monitor.1]\nidentity=fixture:laptop\nenabled=1\n"
                     "[monitor.2]\nidentity=fixture:left\nenabled=1\n");
    int before = reloads;
    HWND h = settings_ui_show(NULL,ini,reload,write_startup,FALSE,write_saver,FALSE,NULL,NULL);
    assert(h && library_open() && wallpaper_playing(0));
    use_layout_work_area(h);
    SetWindowPos(h,NULL,0,0,px(1040),px(700),SWP_NOMOVE|SWP_NOZORDER);
    RECT first, third;
    GetWindowRect(s_discover.cards[0], &first);
    GetWindowRect(s_discover.cards[2], &third);
    assert(first.top == third.top && third.left > first.right && !(GetWindowLongW(s_viewport,GWL_STYLE) & WS_HSCROLL));
    MSG down = { .hwnd = s_discover.cards[0], .message = WM_KEYDOWN, .wParam = VK_DOWN };
    assert(settings_ui_translate(&down) && GetFocus() == s_discover.cards[3]);
    // The last row has two cards. Down from the third column must stop at its right edge.
    SetFocus(s_discover.cards[8]);
    down.hwnd = s_discover.cards[8];
    assert(settings_ui_translate(&down) && GetFocus() == s_discover.cards[10]);
    // A mismatched button notification must not open Campfire from another card.
    SendMessageW(h, WM_COMMAND, MAKEWPARAM(ID_DISCOVER_CARD, BN_CLICKED), (LPARAM)down.hwnd);
    assert(library_open() && GetFocus() == s_discover.cards[10]);
    assert(appearance().show_focus);
    MSG pointer = { .hwnd = h, .message = WM_LBUTTONDOWN };
    settings_ui_translate(&pointer);
    assert(appearance().show_focus == s_view.high_contrast);
    if (!s_view.high_contrast) {
        HWND link = s_discover.current;
        SendMessageW(link, BM_SETSTYLE, BS_DEFPUSHBUTTON, FALSE);
        assert((GetWindowLongW(link, GWL_STYLE) & BS_TYPEMASK) == BS_DEFPUSHBUTTON);
        NMCUSTOMDRAW draw = { .hdr = { .hwndFrom = link, .code = NM_CUSTOMDRAW },
                              .dwDrawStage = CDDS_PREPAINT, .hdc = GetDC(link) };
        assert(SendMessageW(GetParent(link), WM_NOTIFY, ID_CURRENT_WALLPAPER, (LPARAM)&draw) == CDRF_SKIPDEFAULT);
        ReleaseDC(link, draw.hdc);
        SendMessageW(link, BM_SETSTYLE, BS_PUSHBUTTON, TRUE);
    }
    show_page(PAGE_SCREEN);
    set_control_value(setting_index(L"fps"), 27);
    update_draft_status(NULL);
    SendMessageW(s_navigation.rail[CATEGORY_DISCOVER], BM_CLICK, 0, 0);
    SendMessageW(s_discover.displays, CB_SETCURSEL, 1, 0);
    SendMessageW(h, WM_COMMAND, MAKEWPARAM(ID_DISPLAY_TARGET,CBN_SELCHANGE), (LPARAM)s_discover.displays);
    assert(s_monitors.selected == 1 && s_monitors.editing == 1);
    SendMessageW(s_discover.current, BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_LOOK && !s_preview.due);
    finish_preview();
    assert(s_preview.snapshot && !IsWindowEnabled(s_set_scene));
    unsigned winter = preview_hash(s_preview.snapshot);
    SettingsDraft precision = s_draft;
    SettingValue *width = &precision.values[setting_index(L"fire_width")];
    width->saved_raw = 1.037;
    width->saved = width->draft = 1.04;
    double preview;
    assert(preview_value(&(PreviewInput){ .draft = &precision },L"fire_width",&preview) && preview == 1.037);
    width->reset_requested = TRUE;
    assert(preview_value(&(PreviewInput){ .draft = &precision },L"fire_width",&preview) && preview == 1.04);
    SendMessageW(s_discover.presets, BM_CLICK, 0, 0);
    assert(GetParent(s_discover.image) == s_viewport && s_view.scroll_max > 0);
    HWND pinned[] = { s_discover.back, s_heading, s_discover.presets, s_discover.customize, s_discover.image, s_hint, s_cancel };
    check_separate(h, pinned, ARRAYSIZE(pinned));
    RECT before_scroll[ARRAYSIZE(pinned)], scrolled, card, moved, body, bar;
    for (int i = 0; i < ARRAYSIZE(pinned); i++) GetWindowRect(pinned[i], &before_scroll[i]);
    GetWindowRect(s_body, &body);
    GetWindowRect(s_scrollbar, &bar);
    assert(IsWindowVisible(s_scrollbar) && bar.top == body.top && bar.left == body.right);
    assert(body.left >= before_scroll[4].right && body.top >= before_scroll[2].bottom);
    GetWindowRect(s_preset_buttons[0], &card);
    if (!s_view.high_contrast) {
        RECT thumb = settings_scroll_thumb(&s_view, s_scrollbar);
        assert(!thumb.top && thumb.bottom < s_view.page_size);
        HDC screen = GetDC(h), dc = CreateCompatibleDC(screen);
        HBITMAP image = CreateCompatibleBitmap(screen, thumb.right, s_view.page_size);
        HGDIOBJ original = SelectObject(dc,image);
        SendMessageW(s_scrollbar,WM_PRINTCLIENT,(WPARAM)dc,PRF_CLIENT);
        assert(GetPixel(dc,0,0) == s_palette.canvas);
        assert(GetPixel(dc,thumb.right/2,thumb.bottom/2) != s_palette.canvas);
        // Reuse the painted surface so an uncleared thumb leaves a visible trace.
        settings_scroll_to(&s_view, s_view.scroll_max);
        RECT end = settings_scroll_thumb(&s_view, s_scrollbar);
        int old_y = min(thumb.bottom, end.top)/2;
        assert(GetPixel(dc,thumb.right/2,old_y) != s_palette.canvas);
        SendMessageW(s_scrollbar,WM_PRINTCLIENT,(WPARAM)dc,PRF_CLIENT);
        assert(GetPixel(dc,thumb.right/2,old_y) == s_palette.canvas);
        assert(GetPixel(dc,thumb.right/2,(end.top+end.bottom)/2) != s_palette.canvas);
        settings_scroll_to(&s_view, 0);
        SelectObject(dc,original);
        DeleteObject(image);
        DeleteDC(dc);
        ReleaseDC(h,screen);
        SendMessageW(s_scrollbar,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(4,2));
        SendMessageW(s_scrollbar,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(4,s_view.page_size));
        SendMessageW(s_scrollbar,WM_LBUTTONUP,0,MAKELPARAM(4,s_view.page_size));
        assert(settings_scroll_thumb(&s_view, s_scrollbar).bottom == s_view.page_size && GetCapture() != s_scrollbar);
    } else settings_scroll_to(&s_view, s_view.scroll_max);
    assert(s_view.scroll == s_view.scroll_max);
    for (int i = 0; i < ARRAYSIZE(pinned); i++) {
        GetWindowRect(pinned[i], &scrolled);
        assert(EqualRect(&before_scroll[i], &scrolled));
    }
    GetWindowRect(s_preset_buttons[0], &moved);
    assert(moved.top == card.top - s_view.scroll);
    settings_scroll_to(&s_view, 0);
    SendMessageW(s_preset_buttons[PRESET_SUMMER_DAY], BM_CLICK, 0, 0);
    assert(s_preview.due && draft(L"season") == SEASON_SUMMER);
    SendMessageW(h, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
    assert(preview_hash(s_preview.snapshot) == winter);
    ULONGLONG deadline = GetTickCount64() + 2000;
    while (s_preview.due && GetTickCount64() < deadline) {
        MSG timer;
        if (PeekMessageW(&timer, h, WM_TIMER, WM_TIMER, PM_REMOVE)) DispatchMessageW(&timer);
        else Sleep(10);
    }
    assert(!s_preview.due);
    finish_preview();
    assert(s_preview.snapshot && IsWindowEnabled(s_set_scene));
    assert(winter != preview_hash(s_preview.snapshot) && reloads == before);
    assert(GetPrivateProfileIntW(L"scene",L"season",-1,ini) == SEASON_WINTER);
    assert(GetPrivateProfileIntW(L"monitor.2.scene",L"season",-1,ini) == (UINT)-1);
    schedule_preview();
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    SendMessageW(h, WM_TIMER, CAMPFIRE_PREVIEW_TIMER, 0);
    assert(library_open() && !s_preview.snapshot && !s_preview.due && GetFocus() == s_discover.cards[0]);
    assert(GetParent(s_hint) == s_viewport && GetParent(s_discover.current) == s_viewport);
    HWND tile = s_discover.cards[discover_wallpaper_entry(IDR_DISCOVER_BOUQUET)+1];
    SetFocus(tile);
    check_visible_in(s_viewport,tile);
    int position = s_view.scroll;
    assert(position > 0);
    MSG enter = { .hwnd = tile, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    assert(settings_ui_translate(&enter) && bouquet_detail_open());
    finish_background(BOUQUET_TIMER);
    assert(s_preview.variant);
    assert(!IsWindowVisible(s_discover.caption));
    SendMessageW(s_discover.new_bouquet, BM_CLICK, 0, 0);
    change_discover_option(0, 21);
    assert(reloads == before && IsWindowVisible(s_save_tuning) && IsWindowVisible(s_save));
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"stems", 0, ini) == 0);
    click_and_finish(s_discover.wallpaper);
    assert(reloads == before+1 && wallpaper_playing(IDR_DISCOVER_BOUQUET));
    WCHAR caption[80];
    GetWindowTextW(s_discover.caption, caption, ARRAYSIZE(caption));
    assert(IsWindowVisible(s_discover.caption) && !wcscmp(caption, L"In use"));
    check_return_action(s_discover.restore, s_discover.wallpaper);
    assert(GetPrivateProfileIntW(L"monitor.2", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_BOUQUET);
    assert(GetPrivateProfileIntW(L"monitor.1", L"wallpaper_scene", 0, ini) == 0);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"stems", 0, ini) == 21);
    assert(draft(L"fps") == 27 && GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 19);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    assert(!s_preview.variant && GetFocus() == tile && s_view.scroll == position);
    SendMessageW(s_discover.current, BM_CLICK, 0, 0);
    assert(bouquet_detail_open() && IsWindowVisible(s_discover.restore));
    SetWindowPos(h,NULL,0,0,px(750),px(460),SWP_NOMOVE|SWP_NOZORDER);
    settings_scroll_to(&s_view, s_view.scroll_max);
    check_return_action(s_discover.restore, s_discover.wallpaper);
    SetWindowPos(h,NULL,0,0,px(1040),px(700),SWP_NOMOVE|SWP_NOZORDER);
    click_and_finish(s_discover.restore);
    assert(wallpaper_playing(0) && reloads == before+2);
    assert(draft(L"season") == SEASON_SUMMER && draft(L"fps") == 27);
    MonitorProfiles restored;
    assert(monitor_profiles_read(ini, &restored));
    const MonitorProfile *left = monitor_profile_find(&restored, L"fixture:left");
    assert(left && !left->wallpaper_scene && !restored.shared);
    monitor_profiles_free(&restored);
    assert(GetPrivateProfileIntW(L"engine",L"fps",0,ini) == 19);
    SetWindowTextW(s_search.edit,L"plankton density");
    SendMessageW(s_search.buttons[0],BM_CLICK,0,0);
    assert(GetFocus() == s_discover.sliders[2] && discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_DEEP_SEA);
    check_visible_in(s_viewport,GetFocus());
    SetWindowTextW(s_search.edit,L"wildflower");
    assert(s_search.match_count >= 1 && s_search.targets[s_search.matches[0]].command_id == discover_wallpaper_entry(IDR_DISCOVER_BOUQUET));
    SetWindowPos(h,NULL,0,0,px(750),px(460),SWP_NOMOVE|SWP_NOZORDER);
    // Keep the first result fully visible beneath the fixed search hint.
    settings_scroll_to(&s_view, px(4));
    check_visible_in(s_body,s_search.buttons[0]);
    int search_scroll = s_view.scroll;
    assert(search_scroll > 0);
    SendMessageW(s_search.buttons[0],BM_CLICK,0,0);
    SetWindowPos(h,NULL,0,0,px(750),px(460),SWP_NOMOVE|SWP_NOZORDER);
    assert(!(GetWindowLongW(s_viewport,GWL_STYLE) & WS_HSCROLL) && s_view.scroll_max > 0);
    check_visible_in(h,s_discover.wallpaper);
    SetFocus(s_discover.checkboxes[DISCOVER_BOUQUET_BASE-1]);
    check_visible_in(s_viewport,GetFocus());
    MSG escape = { .hwnd = GetFocus(), .message = WM_KEYDOWN, .wParam = VK_ESCAPE };
    assert(settings_ui_translate(&escape) && s_navigation.category == CATEGORY_SEARCH);
    assert(GetFocus() == s_search.buttons[0] && s_search.match_count >= 1 && s_view.scroll == search_scroll);
    // A first-row round trip cannot catch lost page offsets or row focus on Back.
    SetWindowTextW(s_search.edit, L"discover");
    SendMessageW(s_search.next, BM_CLICK, 0, 0);
    WCHAR result[256];
    GetWindowTextW(s_search.buttons[6], result, ARRAYSIZE(result));
    assert(wcsstr(result, L"New bouquet") == result);
    SendMessageW(s_search.buttons[6], BM_CLICK, 0, 0);
    assert(bouquet_detail_open() && GetFocus() == s_discover.new_bouquet);
    escape.hwnd = GetFocus();
    assert(settings_ui_translate(&escape) && s_navigation.category == CATEGORY_SEARCH);
    assert(GetFocus() == s_search.buttons[6]);
    GetWindowTextW(s_search.buttons[6], result, ARRAYSIZE(result));
    assert(wcsstr(result, L"New bouquet") == result);
    SendMessageW(s_search.previous, BM_CLICK, 0, 0);
    assert(!IsWindowEnabled(s_search.previous) && IsWindowEnabled(s_search.next));
    SetWindowTextW(s_search.edit,L"wind speed");
    assert(s_search.match_count && s_search.targets[s_search.matches[0]].command_id == ID_DISCOVER_OPTION+1);
    SendMessageW(s_search.buttons[0],BM_CLICK,0,0);
    assert(bouquet_detail_open() && GetFocus() == s_discover.sliders[1]);
    check_visible_in(s_viewport,GetFocus());
    for (int pinned = 0; pinned <= 1; pinned++) {
        SetWindowPos(h,NULL,0,0,px(pinned ? 1040 : 750),px(pinned ? 700 : 460),SWP_NOMOVE|SWP_NOZORDER);
        SetWindowTextW(s_search.edit,L"New bouquet");
        assert(s_search.match_count && s_search.targets[s_search.matches[0]].command_id == ID_DISCOVER_NEW_BOUQUET);
        SendMessageW(s_search.buttons[0],BM_CLICK,0,0);
        assert(GetParent(s_discover.new_bouquet) == (pinned ? s_viewport : s_content));
        assert(GetFocus() == s_discover.new_bouquet);
        check_visible_in(s_viewport,GetFocus());
    }
    SendMessageW(s_cancel,BM_CLICK,0,0);
    assert(!s_window && !s_preview.posters && !s_preview.variant && !s_preview.campfire);
    SetRectEmpty(&test_work_area);
    assert(reloads == before+2 && GetPrivateProfileIntW(L"engine",L"fps",0,ini) == 19);
}

static HANDLE startup_entered, startup_release;

static BOOL delayed_startup(BOOL *enabled) {
    SetEvent(startup_entered);
    assert(WaitForSingleObject(startup_release, 5000) == WAIT_OBJECT_0);
    *enabled = TRUE;
    return TRUE;
}

static void check_delayed_startup(const WCHAR *ini) {
    startup_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    startup_release = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(startup_entered && startup_release);
    HWND h = settings_ui_show(NULL, ini, reload, write_startup, delayed_startup, write_saver, FALSE, NULL, NULL);
    assert(h && IsWindowVisible(h) && WaitForSingleObject(startup_entered, 3000) == WAIT_OBJECT_0);
    // A prior window's reply cannot unlock the control during a newer query.
    assert(PostMessageW(h, WM_STARTUP_RESULT, s_startup_generation - 1, TRUE));
    MSG reply;
    assert(GetMessageW(&reply, h, WM_STARTUP_RESULT, WM_STARTUP_RESULT) > 0);
    DispatchMessageW(&reply);
    assert(!IsWindowEnabled(s_run_at_startup) && !checked(s_run_at_startup));
    SetEvent(startup_release);
    ULONGLONG deadline = GetTickCount64() + 3000;
    while (!PeekMessageW(&reply, h, WM_STARTUP_RESULT, WM_STARTUP_RESULT, PM_REMOVE)) {
        assert(GetTickCount64() < deadline);
        Sleep(1);
    }
    DispatchMessageW(&reply);
    assert(IsWindowEnabled(s_run_at_startup) && checked(s_run_at_startup) && s_registration.startup);
    assert(!pending_edits(FALSE));
    settings_ui_close();
    CloseHandle(startup_entered);
    CloseHandle(startup_release);
}

static BOOL delayed_registration(BOOL enabled) {
    assert(GetCurrentThreadId() != ui_thread);
    if (enabled) {
        SetEvent(startup_entered);
        assert(WaitForSingleObject(startup_release, 5000) == WAIT_OBJECT_0);
    }
    ++startup_writes;
    return TRUE;
}

static BOOL record_saver(BOOL enabled) {
    assert(GetCurrentThreadId() != ui_thread);
    assert(startup_writes == saver_writes + 1 && enabled == (saver_writes == 0));
    ++saver_writes;
    return TRUE;
}

static void check_registration_queue(const WCHAR *ini) {
    startup_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    startup_release = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(startup_entered && startup_release);
    startup_writes = saver_writes = 0;
    HWND h = settings_ui_show(NULL, ini, reload, delayed_registration, NULL, record_saver, FALSE, NULL, NULL);
    assert(h);
    SendMessageW(s_run_at_startup, BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(s_screensaver_enabled, BM_SETCHECK, BST_CHECKED, 0);
    save_settings();
    assert(WaitForSingleObject(startup_entered, 3000) == WAIT_OBJECT_0);
    // Reverse both choices before the first registration completes.
    SendMessageW(s_run_at_startup, BM_SETCHECK, BST_UNCHECKED, 0);
    SendMessageW(s_screensaver_enabled, BM_SETCHECK, BST_UNCHECKED, 0);
    save_settings();
    assert(s_writing && s_writing->next);
    SetEvent(startup_release);
    finish_writes();
    assert(startup_writes == 2 && saver_writes == 2);
    assert(!s_registration.startup && !s_registration.screensaver);
    DestroyWindow(h);
    CloseHandle(startup_entered);
    CloseHandle(startup_release);
}

static void check_pending_writes(const WCHAR *ini) {
    test_display_count = 2;
    write_bytes(ini, "[engine]\nfps=19\n[scene]\nfire_power=1\n[monitors]\nshared=1\nwallpaper_scene=240\n");
    HWND h = settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    assert(h);
    ui_thread = GetCurrentThreadId();
    writing_started = CreateEventW(NULL, TRUE, FALSE, NULL);
    allow_write = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(writing_started && allow_write);
    int before = reloads;
    show_page(PAGE_SCREEN);
    set_control_value(SETTING_FPS, 27);
    update_draft_status(NULL);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(WaitForSingleObject(writing_started, 3000) == WAIT_OBJECT_0);
    // Identical clicks before readback must share one write. Reversal checks alone miss bursts.
    for (int i = 0; i < 32; ++i) SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(s_writing && !s_writing->next);
    SendMessageW(h, WM_DEVICECHANGE, DBT_DEVNODES_CHANGED, 0);
    assert(s_refresh_displays);
    // Dispatch a genuine page change while disk work is held. Later edits must
    // survive completion, including the case where they undo an in-flight edit.
    assert(PostMessageW(h, WM_COMMAND, ID_NAV_BASE + CATEGORY_DISCOVER, 0));
    MSG msg;
    assert(GetMessageW(&msg, h, WM_COMMAND, WM_COMMAND) > 0);
    DispatchMessageW(&msg);
    assert(s_navigation.category == CATEGORY_DISCOVER && s_writing && reloads == before);
    show_page(PAGE_SCREEN);
    set_control_value(SETTING_FPS, 19);
    update_draft_status(NULL);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 19);
    HWND edit = s_controls[SETTING_FPS].value_hwnd;
    SetFocus(edit);
    SetWindowTextW(edit, L"1.");
    SendMessageW(edit, EM_SETSEL, 1, 2);
    SetEvent(allow_write);
    finish_writes();
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 27 && reloads == before + 1);
    finish_display_refresh(h);
    // Neither save completion nor the deferred display read may snap a partial number.
    WCHAR text[32];
    GetWindowTextW(edit, text, ARRAYSIZE(text));
    assert(GetFocus() == edit && !wcscmp(text, L"1."));
    assert(SendMessageW(edit, EM_GETSEL, 0, 0) == MAKELONG(1, 2));
    assert(!s_refresh_displays && draft(L"fps") == 19 && IsWindowEnabled(s_save));
    SetWindowTextW(edit, L"19");
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    // With no other dirty fields, an incomplete edit alone must keep Save available.
    ResetEvent(writing_started);
    ResetEvent(allow_write);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(WaitForSingleObject(writing_started, 3000) == WAIT_OBJECT_0);
    SetFocus(edit);
    SetWindowTextW(edit, L"2e");
    SendMessageW(edit, EM_SETSEL, 2, 2);
    SetEvent(allow_write);
    finish_writes();
    assert(reloads == before + 2 && s_draft.values[SETTING_FPS].saved == 19);
    GetWindowTextW(edit, text, ARRAYSIZE(text));
    assert(GetFocus() == edit && !wcscmp(text, L"2e"));
    assert(SendMessageW(edit, EM_GETSEL, 0, 0) == MAKELONG(2, 2));
    GetWindowTextW(s_status, text, ARRAYSIZE(text));
    assert(IsWindowEnabled(s_save) && !wcscmp(text, L"Unsaved changes"));
    SetWindowTextW(edit, L"27");
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    assert(draft(L"fps") == 27);
    ResetEvent(writing_started);
    ResetEvent(allow_write);
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(WaitForSingleObject(writing_started, 3000) == WAIT_OBJECT_0);
    set_control_value(SETTING_FPS, 19); // Revert to the old disk value while 27 is pending.
    update_draft_status(NULL);
    assert(IsWindowEnabled(s_save));
    SendMessageW(s_save, BM_CLICK, 0, 0);
    assert(s_writing && s_writing->next);
    // Distinct accepted writes must all drain before exit. A ninth must remain an edit.
    for (int fps = 28; fps <= 34; ++fps) {
        set_control_value(SETTING_FPS, fps);
        keep_current_draft();
        assert(queue_save(TRUE, 0, WALLPAPER_SET, NULL) == (fps < 34));
    }
    assert(draft(L"fps") == 34 && settings_ui_defer_exit());
    SendMessageW(h, WM_CLOSE, 0, 0);
    assert(s_window == h && IsWindow(h));
    SetEvent(allow_write);
    finish_writes();
    assert(!s_window && reloads == before + 10 && GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 33);
    CloseHandle(writing_started);
    CloseHandle(allow_write);
    writing_started = allow_write = NULL;

    // Exhaust actual atomic-replacement retries. Failed Apply cannot reload or
    // consume the draft, and retrying after unlocking must publish it once.
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    SendMessageW(s_discover.cards[0], BM_CLICK, 0, 0);
    set_control_value(setting_index(L"fire_power"), 2);
    update_draft_status(NULL);
    HANDLE lock = CreateFileW(ini, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    assert(lock != INVALID_HANDLE_VALUE);
    before = reloads;
    SendMessageW(s_set_scene, BM_CLICK, 0, 0);
    assert(s_writing && !s_writing->write.all);
    finish_writes();
    assert(reloads == before && draft(L"fire_power") == 2 && IsWindowEnabled(s_set_scene));
    assert(GetPrivateProfileIntW(L"scene", L"fire_power", 0, ini) == 1);
    CloseHandle(lock);
    click_and_finish(s_set_scene);
    assert(reloads == before + 1 && GetPrivateProfileIntW(L"scene", L"fire_power", 0, ini) == 2);
    settings_ui_close();
}

static void check_wallpaper_actions(const WCHAR *ini) {
    test_display_count = 2;
    write_bytes(ini, "[engine]\nenabled=0\nfps=19\n[scene]\nseason=0\nfire_width=1.037\n"
                     "[monitors]\nshared=1\nwallpaper_scene=240\n"
                     "[monitor.1]\nidentity=fixture:laptop\nenabled=0\n"
                     "[monitor.2]\nidentity=fixture:left\nenabled=0\nwallpaper_scene=240\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    SendMessageW(s_discover.cards[0], BM_CLICK, 0, 0);
    set_control_value(setting_index(L"fps"), 29);
    set_control_value(setting_index(L"fire_power"), 2);
    update_draft_status(NULL);
    assert(IsWindowVisible(s_save_tuning));
    check_accessible_name(s_set_scene, L"Set wallpaper");
    RECT heading, primary, secondary, overlap;
    GetWindowRect(s_heading, &heading);
    GetWindowRect(s_set_scene, &primary);
    GetWindowRect(s_save_tuning, &secondary);
    assert(!IntersectRect(&overlap, &heading, &primary) && !IntersectRect(&overlap, &primary, &secondary));
    click_and_finish(s_save_tuning);
    assert(GetPrivateProfileIntW(L"scene", L"fire_power", 0, ini) == 2);
    assert(saved_wallpaper() == IDR_DISCOVER_BOUQUET && !IsWindowVisible(s_save_tuning));
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 19 && draft(L"fps") == 29);
    set_control_value(SETTING_SEASON, SEASON_AUTUMN);
    update_draft_status(NULL);
    show_page(PAGE_DISCOVER);
    open_discover_entry(discover_wallpaper_entry(IDR_DISCOVER_HANOI));
    change_discover_option(0, 8);
    assert(IsWindowVisible(s_save_tuning));
    click_and_finish(s_save_tuning);
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"rings", 0, ini) == 8);
    assert(saved_wallpaper() == IDR_DISCOVER_BOUQUET && !IsWindowVisible(s_save_tuning));
    change_discover_option(0, 7);
    click_and_finish(s_discover.restore);
    assert(!saved_wallpaper() && !GetPrivateProfileIntW(L"engine", L"enabled", 1, ini));
    assert(!GetPrivateProfileIntW(L"monitor.1", L"enabled", 1, ini));
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_WINTER);
    assert(draft(L"season") == SEASON_AUTUMN && draft(L"fps") == 29);
    show_page(PAGE_MONITORS);
    SendMessageW(s_monitors.enable[0], BM_CLICK, 0, 0);
    SendMessageW(s_monitors.enable[1], BM_CLICK, 0, 0);
    assert(s_monitors.rows[0].edit.enabled_changed && s_monitors.rows[1].edit.enabled_changed);
    show_page(PAGE_PRESETS);
    assert(IsWindowEnabled(s_set_scene));
    assert(WritePrivateProfileStringW(L"engine", L"fps", L"17", ini));
    int reads_before_apply = display_reads;
    click_and_finish(s_set_scene);
    assert(wallpaper_playing(0) && !IsWindowEnabled(s_set_scene));
    // Validate once and reuse that snapshot for the immediate row refresh.
    assert(display_reads == reads_before_apply + 1);
    assert(s_monitors.rows[0].saved_enabled && !s_monitors.rows[0].edit.enabled_changed);
    assert(!s_monitors.rows[1].saved_enabled && s_monitors.rows[1].edit.enabled_changed);
    check_accessible_name(s_set_scene, L"Save changes");
    assert(GetPrivateProfileIntW(L"engine", L"enabled", 0, ini) == 1);
    assert(GetPrivateProfileIntW(L"monitor.1", L"enabled", 0, ini) == 1);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_AUTUMN);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 17 && draft(L"fps") == 29);
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"rings", 0, ini) == 8 && IsWindowEnabled(s_save));
    WCHAR raw[64];
    GetPrivateProfileStringW(L"scene", L"fire_width", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"1.037"));
    SetWindowTextW(s_search.edit, L"Campfire");
    assert(s_search.match_count && s_search.targets[s_search.matches[0]].command_id == ID_SET_SCENE);
    open_search_row(0);
    assert(s_navigation.page == PAGE_PRESETS && GetFocus() == s_preset_buttons[0]);
    set_control_value(setting_index(L"fire_power"), 1);
    update_draft_status(NULL);
    MSG save_active = { .hwnd = s_set_scene, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    assert(IsWindowEnabled(s_set_scene) && settings_ui_translate(&save_active));
    finish_writes();
    assert(GetPrivateProfileIntW(L"scene", L"fire_power", 0, ini) == 1 && !IsWindowEnabled(s_set_scene));
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 17 && draft(L"fps") == 29);
    SendMessageW(s_cancel, BM_CLICK, 0, 0);

    assert(WritePrivateProfileStringW(L"monitors", L"shared", L"0", ini));
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_MONITORS);
    select_monitor(1);
    set_wallpaper_draft(IDR_DISCOVER_ANTS);
    show_page(PAGE_PRESETS);
    check_accessible_name(s_discover.displays, L"Wallpaper display");
    GetWindowTextW(s_discover.displays, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"Left display"));
    SendMessageW(s_preset_buttons[PRESET_SUMMER_DAY], BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_set_scene) && IsWindowVisible(s_save_tuning));
    // A conflicting assignment must stop before persistence, even if a failed write would skip reload.
    int before = reloads, attempts = wallpaper_attempts;
    click_and_finish(s_set_scene);
    assert(wallpaper_attempts == attempts);
    assert(reloads == before && saved_wallpaper() == IDR_DISCOVER_BOUQUET);
    assert(s_monitors.rows[1].edit.profile.wallpaper_scene == IDR_DISCOVER_ANTS);
    set_wallpaper_draft(IDR_DISCOVER_BOUQUET);
    test_display_count = 1;
    click_and_finish(s_set_scene);
    assert(wallpaper_attempts == attempts + 1); // Removal discovered by the transaction.
    assert(reloads == before && draft(L"season") == SEASON_SUMMER);
    finish_display_refresh(s_window);
    click_and_finish(s_set_scene);
    assert(wallpaper_attempts == attempts + 1 && s_monitors.target_lost);
    assert(reloads == before);
    test_display_count = 2;
    finish_display_refresh(s_window);
    show_page(PAGE_MONITORS);
    select_monitor(1);
    show_page(PAGE_PRESETS);
    assert(draft(L"season") == SEASON_SUMMER);
    click_and_finish(s_set_scene);
    assert(wallpaper_attempts == attempts + 2 && reloads == before + 1);
    assert(wallpaper_playing(0) && !IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"monitor.2", L"enabled", 0, ini) == 1);
    assert(GetPrivateProfileIntW(L"monitor.2", L"wallpaper_scene", 0, ini) == 0);
    assert(GetPrivateProfileIntW(L"monitor.2.scene", L"season", -1, ini) == SEASON_SUMMER);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_AUTUMN);
    settings_ui_close();

    write_bytes(ini, "[engine]\nscene=scenes\\custom.lua\n[monitors]\nwallpaper_scene=240\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    SendMessageW(s_discover.cards[0], BM_CLICK, 0, 0);
    assert(s_monitors.custom_scene && !s_preview.due && !IsWindowVisible(s_discover.image) && IsWindowVisible(s_preset_buttons[0]));
    GetWindowTextW(s_hint, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"scenes\\custom.lua"));
    SendMessageW(s_preset_buttons[PRESET_SUMMER_DAY], BM_CLICK, 0, 0);
    click_and_finish(s_set_scene);
    GetPrivateProfileStringW(L"engine", L"scene", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"scenes\\custom.lua") && !saved_wallpaper());
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == (UINT)-1);
    assert(IsWindowEnabled(s_save));
    settings_ui_close();
}

static void check_embedded_artwork(void) {
    HMODULE module = GetModuleHandleW(NULL);
    static const struct { int id, width, height; } posters[] = {
        { IDB_CAMPFIRE, 320, 180 }, { IDB_DISCOVER_DEEP_SEA, 640, 368 },
        { IDB_DISCOVER_BOUQUET, 320, 184 }, { IDB_DISCOVER_WEATHER, 320, 184 }
    };
    for (size_t i = 0; i < ARRAYSIZE(posters); ++i) {
        HBITMAP image = LoadBitmapW(module, MAKEINTRESOURCEW(posters[i].id));
        BITMAP bm;
        assert(image && GetObjectW(image, sizeof bm, &bm));
        if (bm.bmWidth != posters[i].width || bm.bmHeight != posters[i].height)
            fprintf(stderr, "Poster %d expected %dx%d, actual %ldx%ld\n", posters[i].id,
                    posters[i].width, posters[i].height, bm.bmWidth, bm.bmHeight);
        assert(bm.bmWidth == posters[i].width && bm.bmHeight == posters[i].height);
        DeleteObject(image);
    }

    // LoadImage can scale a nearby frame. Check each group entry before decoding it.
    static const int sizes[] = {16,20,24,32,40,44,48,50,64,96,128,150,256};
    HRSRC group = FindResourceW(module, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(14));
    assert(group && SizeofResource(module, group) >= 6 + 14 * ARRAYSIZE(sizes));
    const BYTE *data = LockResource(LoadResource(module, group));
    assert(data && data[4] + 256 * data[5] == ARRAYSIZE(sizes));
    for (size_t i = 0; i < ARRAYSIZE(sizes); ++i) {
        const BYTE *entry = data + 6 + 14 * i;
        int size = sizes[i];
        assert(entry[0] == (BYTE)size && entry[1] == (BYTE)size);
        int id = entry[12] + 256 * entry[13];
        HRSRC frame = FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(3));
        assert(frame);
        HICON icon = CreateIconFromResourceEx(LockResource(LoadResource(module, frame)),
            SizeofResource(module, frame), TRUE, 0x00030000, size, size, LR_DEFAULTCOLOR);
        assert(icon);
        DestroyIcon(icon);
    }
}

typedef struct {
    HDESK desktop;
    const WCHAR *ini;
} StoreUiFixture;

static void check_manual_progress(void) {
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    check_accessible_name(s_store_version, L"Checking for updates");
    update_result = STORE_UPDATE_CHECKING;
    const WCHAR *frames[] = { L"Checking.", L"Checking..", L"Checking...", L"Checking." };
    for (size_t i = 0; i < ARRAYSIZE(frames); i++) {
        if (i) SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
        assert(!wcscmp(store_version_label(), frames[i]));
    }
}

static DWORD WINAPI run_store_ui(void *data) {
    StoreUiFixture *fixture = data;
    const WCHAR *ini = fixture->ini;
    assert(SetThreadDesktop(fixture->desktop));
    store_ui = TRUE;
    assert(settings_ui_init(GetModuleHandleW(NULL)));
    write_bytes(ini, "[engine]\nfps=23\n");
    settings_ui_show(NULL, ini, reload, NULL, FALSE, NULL, FALSE, NULL, NULL);
    assert(s_window && IsWindowVisible(s_window) && update_checks == 1);
    // Automatic checks stay quiet. Repeated clicks start only one manual check.
    update_result = STORE_UPDATE_CHECKING;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(!wcscmp(store_version_label(), s_subtitle));

    for (int i = 0; i < 2; i++) {
        if (i) check_manual_progress();
        update_result = STORE_UPDATE_READY;
        notice_shown = preview_clock = GetTickCount64();
        SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
        check_update_notice(i);
        assert(!wcscmp(store_version_label(), s_subtitle));
    }
    expect_calls("APPIMPPPPI");

    for (int i = 0; i < 2; i++) {
        fail_creation = i == 0;
        fail_notice_timer = i == 1;
        expected_update_message = L"Update postponed";
        SendMessageW(s_store_version, BM_CLICK, 0, 0);
        SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
        assert(!s_store_notice && IsWindowEnabled(s_window) && update_dialogs == i + 1);
        assert(update_installs == 2 && notice_shows == 2);
        expect_calls("MPC");
    }
    fail_notice_timer = FALSE;
    client_animation = FALSE;
    const struct { StoreUpdateState result; LPCWSTR title; } feedback[] = {
        { STORE_UPDATE_CURRENT, L"AsciiWall is up to date" },
        { STORE_UPDATE_FAILED, L"Couldn't check for updates" },
        { STORE_UPDATE_DRAFT_PENDING, L"Update available" }
    };
    for (size_t i = 0; i < ARRAYSIZE(feedback); i++) {
        expected_update_message = feedback[i].title;
        SendMessageW(s_store_version, BM_CLICK, 0, 0);
        update_result = STORE_UPDATE_CHECKING;
        SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
        assert(!wcscmp(store_version_label(), L"Checking..."));
        update_result = feedback[i].result;
        SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
        assert(!expected_update_message && IsWindowEnabled(s_window));
        check_accessible_name(s_store_version, s_version_action);
        expect_calls("MPP");
    }
    settings_ui_close();
    assert(DeleteFileW(ini));
    return 0;
}

// Windows can retain hidden input windows until thread exit, preventing a desktop switch.
static void check_store_ui(const WCHAR *ini) {
    WCHAR name[64];
    swprintf(name, ARRAYSIZE(name), L"AsciiWall.Update.%lu", GetCurrentProcessId());
    StoreUiFixture fixture = { CreateDesktopW(name, NULL, NULL, 0, GENERIC_ALL, NULL), ini };
    assert(fixture.desktop);
    HANDLE thread = CreateThread(NULL, 0, run_store_ui, &fixture, 0, NULL);
    assert(thread && WaitForSingleObject(thread, 30000) == WAIT_OBJECT_0);
    DWORD result;
    assert(GetExitCodeThread(thread, &result) && result == 0);
    assert(CloseHandle(thread) && CloseDesktop(fixture.desktop));
}

static void check_spring_presets(const WCHAR *ini, const WCHAR *profile, const WCHAR *invalid) {
    WCHAR raw[96];
    PresetDraft imported;
    update_supported = FALSE;
    write_bytes(ini, "[engine]\nfps=23\nscene=scenes\\custom.lua\n[scene]\nsize=2\nlegacy_unknown=12\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    assert(draft(L"season") == SEASON_WINTER && draft(L"weather") == WEATHER_SNOW
           && draft(L"time_of_day") == TIME_NIGHT && !IsWindowEnabled(s_save));
    SendMessageW(s_preset_buttons[PRESET_SPRING_SHOWER], BM_CLICK, 0, 0);
    assert(draft(L"season") == SEASON_SPRING && draft(L"weather") == WEATHER_RAIN
           && draft(L"time_of_day") == TIME_DAY && fabs(draft(L"rain_density") - 1.4) < 0.0001);
    assert(IsWindowEnabled(s_save) && GetPrivateProfileIntW(L"scene", L"season", -1, ini) == (UINT)-1);

    SetWindowTextW(s_search.edit, L"time of day");
    assert(s_search.match_count == 1);
    SendMessageW(s_search.buttons[0], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_LOOK);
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
    SetWindowTextW(s_search.edit, L"tree lights");
    assert(s_search.match_count == 0);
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
    SetWindowTextW(s_search.edit, L"snow amount");
    assert(s_search.match_count == 0);
    SetWindowTextW(s_search.edit, L"rain amount");
    assert(s_search.match_count == 1);
    SendMessageW(s_search.buttons[0], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_WEATHER
           && IsWindowVisible(s_controls[setting_index(L"rain_density")].value_hwnd));
    show_page(PAGE_LOOK);
    select_choice(L"season", SEASON_WINTER);
    show_page(PAGE_WEATHER);
    assert(!IsWindowVisible(s_controls[setting_index(L"rain_density")].value_hwnd)
           && IsWindowVisible(s_controls[setting_index(L"snow_density")].value_hwnd)
           && IsWindowVisible(s_section_preset));
    SendMessageW(s_cancel, BM_CLICK, 0, 0);
    assert(!s_window && GetPrivateProfileIntW(L"scene", L"weather", -1, ini) == (UINT)-1);

    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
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
    click_and_finish(s_save);
    assert(!IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_SPRING);
    assert(GetPrivateProfileIntW(L"scene", L"weather", -1, ini) == WEATHER_RAIN);
    assert(GetPrivateProfileIntW(L"scene", L"time_of_day", -1, ini) == TIME_SUNSET);
    assert(GetPrivateProfileIntW(L"scene", L"legacy_unknown", 0, ini) == 12);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 23);
    GetPrivateProfileStringW(L"engine", L"scene", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"scenes\\custom.lua") && startup_writes == 0 && saver_writes == 0);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    assert(draft(L"season") == SEASON_SPRING && draft(L"weather") == WEATHER_RAIN
           && draft(L"time_of_day") == TIME_SUNSET && !IsWindowEnabled(s_save));
    settings_ui_close();
}

static void check_season_dependencies(const WCHAR *ini, const WCHAR *profile) {
    WCHAR raw[96];
    PresetDraft imported;
    update_supported = FALSE;
    write_bytes(ini, "[scene]\nweather=2\nseason=0\ntime_of_day=2\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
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
    click_and_finish(s_save);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_SUMMER
           && GetPrivateProfileIntW(L"scene", L"weather", -1, ini) == WEATHER_RAIN);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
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
    click_and_finish(s_save);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_AUTUMN
           && GetPrivateProfileIntW(L"scene", L"weather", -1, ini) == WEATHER_CLEAR);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    show_page(PAGE_LOOK);
    assert(draft(L"season") == SEASON_AUTUMN && !IsWindowEnabled(s_save));
    check_weather_options(L"Rain", 1);
    show_page(PAGE_PRESETS);
    static const int expected[][3] = {
        [PRESET_CLASSIC] = {SEASON_WINTER, WEATHER_SNOW, TIME_NIGHT},
        [PRESET_QUIET_NIGHT] = {SEASON_WINTER, WEATHER_SNOW, TIME_NIGHT},
        [PRESET_SNOWSTORM] = {SEASON_WINTER, WEATHER_SNOW, TIME_NIGHT},
        [PRESET_WINTER_SUNSET] = {SEASON_WINTER, WEATHER_CLEAR, TIME_SUNSET},
        [PRESET_SPRING_SHOWER] = {SEASON_SPRING, WEATHER_RAIN, TIME_DAY},
        [PRESET_SPRING_AFTERNOON] = {SEASON_SPRING, WEATHER_CLEAR, TIME_DAY},
        [PRESET_SUMMER_DAY] = {SEASON_SUMMER, WEATHER_CLEAR, TIME_DAY},
        [PRESET_SUMMER_RAIN] = {SEASON_SUMMER, WEATHER_RAIN, TIME_DAY},
        [PRESET_AUTUMN_GLOW] = {SEASON_AUTUMN, WEATHER_CLEAR, TIME_SUNSET},
        [PRESET_AUTUMN_DRIZZLE] = {SEASON_AUTUMN, WEATHER_RAIN, TIME_SUNSET},
    };
    assert(ARRAYSIZE(expected) == PRESET_COUNT);
    for (int i = 0; i < PRESET_COUNT; i++) {
        assert(IsWindowVisible(s_preset_buttons[i]));
        SendMessageW(s_preset_buttons[i], BM_CLICK, 0, 0);
        assert(draft(L"season") == expected[i][0]
               && draft(L"weather") == expected[i][1]
               && draft(L"time_of_day") == expected[i][2]);
        assert(settings_season_weather((int)draft(L"season"), (int)draft(L"weather")) == draft(L"weather"));
        assert(startup_writes == 0 && saver_writes == 0 && selected_scene_size() == 1);
    }

    show_page(PAGE_LOOK);
    select_choice(L"weather", WEATHER_CLEAR);
    show_page(PAGE_WEATHER);
    // Clear weather keeps the whole seasonal row in place, including the disabled slider.
    SettingControl *rain = &s_controls[setting_index(L"rain_density")];
    assert(IsWindowVisible(rain->label_hwnd) && IsWindowVisible(rain->track) && IsWindowVisible(rain->value_hwnd));
    assert(!IsWindowEnabled(rain->label_hwnd) && !IsWindowEnabled(rain->track) && !IsWindowEnabled(rain->value_hwnd));
    GetWindowTextW(s_navigation.list, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"Rain"));
    SendMessageW(s_section_preset, CB_SETCURSEL, 3, 0);
    // Selecting a preset must leave status alone. Applying it must refresh the draft status.
    SetWindowTextW(s_status, L"Before selection");
    assert(!IsWindowEnabled(s_section_apply));
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_SECTION_PRESET, CBN_SELCHANGE), (LPARAM)s_section_preset);
    GetWindowTextW(s_status, raw, ARRAYSIZE(raw));
    assert(IsWindowEnabled(s_section_apply) && !wcscmp(raw, L"Before selection"));
    SendMessageW(s_section_apply, BM_CLICK, 0, 0);
    GetWindowTextW(s_status, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"Unsaved changes"));
    assert(draft(L"weather") == WEATHER_RAIN && fabs(draft(L"rain_density") - 2.4) < 0.0001);
    assert(IsWindowEnabled(rain->label_hwnd) && IsWindowEnabled(rain->track) && IsWindowEnabled(rain->value_hwnd));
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
    // Sunset allows a moon but no shooting stars. Switching it off must only disable its dependents.
    show_page(PAGE_SKY);
    select_choice(L"moon_phase", 1);
    SettingControl *moon_size = &s_controls[setting_index(L"moon_size")];
    assert(IsWindowVisible(moon_size->track) && IsWindowEnabled(moon_size->track));
    assert(!IsWindowVisible(s_controls[setting_index(L"shooting_stars")].value_hwnd));
    select_choice(L"moon_phase", 0);
    assert(IsWindowVisible(moon_size->track) && !IsWindowEnabled(moon_size->track));
    assert(IsWindowEnabled(s_controls[setting_index(L"moon_phase")].value_hwnd));
    show_page(PAGE_INTERACTION);
    SetWindowTextW(s_search.edit, L"leaf shake");
    assert(s_search.match_count == 1 && s_search.targets[s_search.matches[0]].control_index == shake);
    SendMessageW(s_search.buttons[0], BM_CLICK, 0, 0);
    // Remove the focused page itself, not just an unselected Stars row.
    show_page(PAGE_LOOK);
    select_choice(L"time_of_day", TIME_NIGHT);
    show_page(PAGE_STARS);
    HWND stars = s_controls[setting_index(L"stars_density")].track;
    SetFocus(stars);
    assert(s_navigation.page == PAGE_STARS && GetFocus() == stars);
    set_control_value(setting_index(L"time_of_day"), TIME_DAY);
    refresh_scene_page();
    assert(s_navigation.page == PAGE_SKY && GetFocus() == s_navigation.list);
    GetWindowTextW(s_navigation.list, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"Sky"));
    assert(!IsWindowVisible(s_controls[setting_index(L"moon_phase")].value_hwnd)
           && !IsWindowVisible(s_controls[setting_index(L"shooting_stars")].value_hwnd)
           && IsWindowVisible(s_controls[setting_index(L"cloud_coverage")].value_hwnd));
    assert(SendMessageW(s_navigation.list, CB_FINDSTRINGEXACT, -1, (LPARAM)L"Stars") == CB_ERR);
    set_control_value(setting_index(L"fire_speed"), 0);
    show_page(PAGE_GROUND);
    assert(!IsWindowEnabled(s_controls[setting_index(L"glow_power")].value_hwnd));
    set_control_value(setting_index(L"fire_speed"), 1);
    update_effect_dependencies();
    assert(IsWindowEnabled(s_controls[setting_index(L"glow_power")].value_hwnd));
    apply_scene_preset(PRESET_CLASSIC);
    show_page(PAGE_WEATHER);
    GetWindowTextW(s_navigation.list, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"Snow"));
    assert(SendMessageW(s_navigation.list, CB_FINDSTRINGEXACT, -1, (LPARAM)L"Stars") != CB_ERR);
    assert(IsWindowVisible(s_controls[setting_index(L"snow_density")].value_hwnd)
           && !IsWindowVisible(s_controls[setting_index(L"rain_density")].value_hwnd));
    show_page(PAGE_INTERACTION);
    check_accessible_name(s_controls[shake].value_hwnd, L"Tree snow shower");
    show_page(PAGE_LOOK);
    select_choice(L"weather", WEATHER_CLEAR);
    show_page(PAGE_INTERACTION);
    assert(IsWindowVisible(s_controls[shake].value_hwnd) && IsWindowEnabled(s_controls[shake].value_hwnd));
    assert(!IsWindowVisible(s_controls[setting_index(L"mouse_snow_radius")].value_hwnd));
    // Bright fire shares its values with Snowstorm. Only the full scene owns wind.
    show_page(PAGE_FIRE);
    set_control_value(setting_index(L"wind"), -6);
    set_control_value(setting_index(L"fire_width"), 2);
    set_control_value(setting_index(L"fire_power"), 0);
    apply_section_preset(SECTION_FIRE, 2);
    assert(fabs(draft(L"fire_power") - 1.8) < 0.0001);
    assert(draft(L"wind") == -6);
    assert(draft(L"fire_width") == 2);
    set_control_value(setting_index(L"tree_count"), 3);
    apply_scene_preset(PRESET_SNOWSTORM);
    assert(draft(L"wind") == 3.5);
    assert(draft(L"tree_count") == 3 && draft(L"fire_width") == 2);
    set_control_value(setting_index(L"tree_light_count"), 7);
    set_control_value(setting_index(L"tree_count"), 2);
    show_page(PAGE_TREES);
    assert(draft(L"tree_light_count") == 7);
    settings_ui_close();
}

// Exercise the picker and confirmation through real buttons. Parser round trips bypass both.
// Preset cards do not exercise Randomize, full profiles or the narrower reset buttons.
static void check_defaults_and_randomize(const WCHAR *ini) {
    write_bytes(ini, "[engine]\nfps=31\nfps_battery=17\n[scene]\nseason=0\nweather=0\n"
                     "time_of_day=0\nrain_density=4\nsize=3\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    srand(15);
    for (int i = 0; i < 16; i++) {
        // Start outside the generated ranges so skipped writes cannot pass.
        set_control_value(setting_index(L"tree_count"), 0);
        set_control_value(setting_index(L"tree_light_count"), 20);
        set_control_value(setting_index(L"snow_density"), 4);
        set_control_value(setting_index(L"wind"), 18);
        SendMessageW(s_randomize, BM_CLICK, 0, 0);
        double trees = draft(L"tree_count"), lights = draft(L"tree_light_count");
        assert(trees >= 4 && trees <= 14);
        assert(lights >= 0 && lights <= trees && lights <= 10);
        assert(draft(L"snow_density") >= 0.3 && draft(L"snow_density") <= 2);
        assert(fabs(draft(L"wind")) <= 8.0001 && draft(L"rain_density") == 4);
    }
    show_page(PAGE_SIZE);
    set_preset_lights(FALSE);
    SendMessageW(s_ground_trace_permanent, BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(s_legacy_defaults, BM_CLICK, 0, 0);
    assert(draft(L"tree_count") == 6 && draft(L"fire_power") == 2.5);
    assert(fabs(draft(L"wind")) >= 3.9999 && fabs(draft(L"wind")) <= 6.5001);
    assert(checked(s_tree_lights) && !checked(s_ground_trace_permanent));
    assert(draft(L"rain_density") == 4 && draft(L"fps") == 31 && draft(L"fps_battery") == 17);
    double wind = draft(L"wind");
    SendMessageW(s_reset, BM_CLICK, 0, 0);
    assert(selected_scene_size() == 1 && draft(L"tree_count") == 10);
    assert(draft(L"wind") == wind && draft(L"fire_power") == 2.5);
    show_page(PAGE_SCREEN);
    SendMessageW(s_fps_defaults, BM_CLICK, 0, 0);
    assert(draft(L"fps") == 30 && draft(L"fps_battery") == 8 && draft(L"fire_power") == 2.5);

    show_page(PAGE_PRESETS);
    SendMessageW(s_preset_buttons[PRESET_SUMMER_RAIN], BM_CLICK, 0, 0);
    set_control_value(setting_index(L"snow_density"), 4);
    set_control_value(setting_index(L"tree_light_count"), 19);
    set_control_value(setting_index(L"stars_density"), 4);
    set_control_value(setting_index(L"rain_density"), 4);
    SendMessageW(s_randomize, BM_CLICK, 0, 0);
    assert(draft(L"rain_density") >= 0.3 && draft(L"rain_density") <= 2);
    assert(draft(L"snow_density") == 4 && draft(L"tree_light_count") == 19 && draft(L"stars_density") == 4);
    show_page(PAGE_INTERACTION);
    SendMessageW(s_ground_trace_permanent, BM_SETCHECK, BST_CHECKED, 0);
    set_control_value(setting_index(L"mouse_fire_power"), 3);
    set_control_value(setting_index(L"mouse_snow_radius"), 9);
    SendMessageW(s_reset, BM_CLICK, 0, 0);
    assert(!checked(s_ground_trace_permanent) && draft(L"mouse_fire_power") == 1);
    assert(draft(L"mouse_snow_radius") == 9);
    settings_ui_close();
}

static void check_custom_presets(const WCHAR *directory, const WCHAR *ini) {
    WCHAR folder[MAX_PATH], other[MAX_PATH];
    assert(swprintf(folder, ARRAYSIZE(folder), L"%ls\\Presets", directory) > 0);
    assert(swprintf(preset_path, ARRAYSIZE(preset_path), L"%ls\\Alpha.awpreset", folder) > 0);
    assert(swprintf(other, ARRAYSIZE(other), L"%ls\\Zulu.fire.AWPRESET", folder) > 0);
    write_bytes(ini, "[scene]\nseason=0\ntree_count=8\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    finish_background(PRESET_TIMER);
    assert(!IsWindowEnabled(s_custom_presets) && !IsWindowEnabled(s_custom_load));
    assert(GetFileAttributesW(folder) == INVALID_FILE_ATTRIBUTES);
    // Do not wait for the fallback timer on a healthy message queue.
    MSG completed;
    while (PeekMessageW(&completed, s_window, WM_PRESET_READY, WM_PRESET_READY, PM_REMOVE)) {}
    SendMessageW(s_custom_save, BM_CLICK, 0, 0);
    assert(exporting_preset());
    ULONGLONG deadline = GetTickCount64() + 3000;
    while (s_preset_job) {
        assert(GetTickCount64() < deadline);
        if (PeekMessageW(&completed, s_window, WM_PRESET_READY, WM_PRESET_READY, PM_REMOVE))
            DispatchMessageW(&completed);
        else MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_POSTMESSAGE);
    }
    assert(IsWindowEnabled(s_custom_presets) && IsWindowEnabled(s_custom_load));
    assert(SendMessageW(s_custom_presets, CB_FINDSTRINGEXACT, -1, (LPARAM)L"Alpha") == 0);

    write_bytes(other, "AsciiWall preset 1\ntree_count=13\n");
    show_page(PAGE_LOOK);
    show_page(PAGE_PRESETS);
    finish_background(PRESET_TIMER);
    assert(SendMessageW(s_custom_presets, CB_SELECTSTRING, -1, (LPARAM)L"Zulu.fire") == 1);
    preset_prompts = 0;
    preset_answer = IDNO;
    SendMessageW(s_custom_load, BM_CLICK, 0, 0);
    finish_background(PRESET_TIMER);
    assert(preset_prompts == 1 && draft(L"tree_count") == 8);
    preset_answer = IDYES;
    SendMessageW(s_custom_load, BM_CLICK, 0, 0);
    finish_background(PRESET_TIMER);
    assert(preset_prompts == 2 && draft(L"tree_count") == 13);
    assert(GetPrivateProfileIntW(L"scene", L"tree_count", -1, ini) == 8);
    SendMessageW(s_custom_open, BM_CLICK, 0, 0);
    finish_background(PRESET_TIMER);
    assert(preset_prompts == 3 && draft(L"tree_count") == 8);
    // A valid late read must never overwrite edits made after selection.
    preset_started = CreateEventW(NULL, TRUE, FALSE, NULL);
    resume_preset = CreateEventW(NULL, TRUE, FALSE, NULL);
    SendMessageW(s_custom_load, BM_CLICK, 0, 0);
    assert(s_preset_job && s_preset_job->operation == PRESET_READ);
    assert(WaitForSingleObject(preset_started, 3000) == WAIT_OBJECT_0);
    set_control_value(setting_index(L"tree_count"), 11);
    SetEvent(resume_preset);
    finish_background(PRESET_TIMER);
    CloseHandle(preset_started);
    CloseHandle(resume_preset);
    preset_started = resume_preset = NULL;
    assert(preset_prompts == 3 && draft(L"tree_count") == 11);
    SendMessageW(s_custom_save, BM_CLICK, 0, 0);
    set_control_value(setting_index(L"tree_count"), 12);
    settings_ui_close();
    assert(s_window && exporting_preset());
    finish_background(PRESET_TIMER);
    assert(!s_window);
    FILE *exported = _wfopen(preset_path, L"rb");
    char bytes[8192] = {0};
    assert(exported && fread(bytes, 1, sizeof bytes - 1, exported) && strstr(bytes, "tree_count=11\n"));
    fclose(exported);
    assert(DeleteFileW(other) && DeleteFileW(preset_path) && RemoveDirectoryW(folder));
}

int wmain(int argc, WCHAR **argv) {
    int alchemy_worker = legacy_visualizer_worker(argc, argv);
    if (alchemy_worker >= 0) return alchemy_worker;
    ui_thread = GetCurrentThreadId();
    check_embedded_artwork();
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
    if (argc == 2 && !wcscmp(argv[1], L"--store-ui")) {
        check_store_ui(ini);
        assert(RemoveDirectoryW(directory));
        puts("Store notice and feedback checks passed");
        return 0;
    }
    if (argc == 2 && !wcscmp(argv[1], L"--preview")) {
        assert(settings_ui_init(GetModuleHandleW(NULL)));
        check_preview_cycles(ini);
        assert(RemoveDirectoryW(directory));
        puts("Preview checks passed");
        return 0;
    }
    write_bytes(ini, "[engine]\nfps=23\nfps_battery=9\nscene=scenes\\campfire.lua\n"
                     "[scene]\nsize=2\nsnow_density=1.3\ntree_count=8\nlegacy_unknown=12\n"
                     "mouse_fire_power=1.037\n");
    assert(settings_ui_init(GetModuleHandleW(NULL)));
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    assert(s_window && library_open() && !IsWindowEnabled(s_save));
    // The tab order below exercises the wide navigation rail.
    use_wide_layout(s_window);
    SendMessageW(s_navigation.rail[CATEGORY_GENERAL], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_SCREEN);
    SendMessageW(s_navigation.tabs[2], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_ABOUT && IsWindowVisible(s_about_name) && IsWindowVisible(s_about_intro));
    assert(IsWindowVisible(s_about_review) && IsWindowVisible(s_about_github) && IsWindowVisible(s_about_contact));
    assert(!IsWindowEnabled(s_save));
    check_accessible_name(s_about_contact, L"Contact me");
    if (ASCIIWALL_DEV) {
        assert(!IsWindowEnabled(s_about_review));
        SendMessageW(s_window, WM_COMMAND, ID_ABOUT_REVIEW, (LPARAM)s_about_review);
        assert(!opened_about_link);
    } else {
        SendMessageW(s_about_review, BM_CLICK, 0, 0);
        assert(!wcscmp(opened_about_link, L"ms-windows-store://review/?ProductId=9NH80RSL0XN7"));
        test_store_link_unavailable = TRUE;
        SendMessageW(s_about_review, BM_CLICK, 0, 0);
        assert(!wcscmp(opened_about_link, L"https://apps.microsoft.com/detail/9NH80RSL0XN7"));
        test_store_link_unavailable = FALSE;
    }
    SendMessageW(s_about_github, BM_CLICK, 0, 0);
    assert(!wcscmp(opened_about_link, L"https://github.com/Vovanosa/ASCII-wall"));
    SendMessageW(s_about_contact, BM_CLICK, 0, 0);
    assert(!wcscmp(opened_about_link, L"https://github.com/Vovanosa/ASCII-wall/blob/main/ABOUT.md"));
    SetWindowTextW(s_search.edit, L"Volodymyr");
    assert(s_search.match_count == 1 && !IsWindowVisible(s_about_contact));
    SendMessageW(s_search.buttons[0], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_ABOUT && GetFocus() == s_about_contact);
    show_page(PAGE_PRESETS);
    assert(s_navigation.page == PAGE_PRESETS && !IsWindowVisible(s_about_contact));
    assert(GetNextDlgTabItem(s_window, s_search.edit, FALSE) == s_store_version);
    assert(GetNextDlgTabItem(s_window, s_store_version, FALSE) == s_navigation.rail[0]);
    check_accessible_name(s_search.edit, L"Search settings");
    check_accessible_name(s_store_version, ASCIIWALL_DEV ? L"v1.2.3 (dev). Check for updates"
                                                       : L"v1.2.3. Check for updates");
    check_version_focus_frame();
    WCHAR tooltip[80];
    TOOLINFOW tool = { .cbSize = sizeof tool, .hwnd = s_window, .uId = (UINT_PTR)s_store_version, .lpszText = tooltip };
    assert(s_store_tooltip);
    SendMessageW(s_store_tooltip, TTM_GETTEXTW, ARRAYSIZE(tooltip), (LPARAM)&tool);
    assert(!wcscmp(tooltip, s_check_prompt));
    assert(update_checks == 1 && !update_dialogs && checked(s_auto_update));
    expect_calls("A");
    HWND existing = s_window;
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    assert(s_window == existing);
    expect_calls("");
    update_result = STORE_UPDATE_CURRENT;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(!update_dialogs);
    SetFocus(s_store_version);
    MSG check_enter = { .hwnd = s_store_version, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    assert(settings_ui_translate(&check_enter) && manual_checks == 1 && !update_dialogs);
    expected_update_message = L"AsciiWall is up to date";
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(update_dialogs == 1);

    expected_update_message = L"Couldn't check for updates";
    update_start = STORE_UPDATE_FAILED;
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    assert(manual_checks == 2 && update_dialogs == 2);
    update_start = STORE_UPDATE_CHECKING;
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    expected_update_message = L"Couldn't check for updates";
    update_result = STORE_UPDATE_FAILED;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(manual_checks == 3 && update_dialogs == 3);

    RECT version_before, version_after;
    assert(GetWindowRect(s_store_version, &version_before));
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    assert(manual_checks == 4 && update_dialogs == 3);
    update_result = STORE_UPDATE_CHECKING;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    expect_calls("PMPMMPMP");
    assert(allow_store_install && update_dialogs == 3 && !IsWindowEnabled(s_save));
    assert(GetNextDlgTabItem(s_window, s_store_version, FALSE) == s_navigation.rail[0]);
    assert(GetWindowRect(s_store_version, &version_after) && EqualRect(&version_before, &version_after));
    update_result = STORE_UPDATE_IDLE;
    assert(!s_controls[setting_index(L"moon_phase")].value_hwnd);
    assert(draft(L"moon_phase") == 0 && draft(L"fps") == 23 && selected_scene_size() == 2);
    SendMessageW(s_preset_buttons[1], BM_CLICK, 0, 0);
    assert(draft(L"moon_phase") == 1 && draft(L"fps") == 23 && draft(L"tree_count") == 8);
    assert(IsWindowEnabled(s_save) && GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 0);

    SetWindowTextW(s_search.edit, L"  FPS battery  ");
    assert(s_search.match_count == 1 &&
           !wcscmp(s_search.targets[s_search.matches[0]].key, L"fps_battery"));
    SetWindowTextW(s_search.edit, L"battery fps");
    assert(s_search.match_count == 1 &&
           !wcscmp(s_search.targets[s_search.matches[0]].key, L"fps_battery"));
    SetWindowTextW(s_search.edit, L"moon phase");
    assert(s_navigation.category == CATEGORY_SEARCH && s_search.match_count == 1);
    SendMessageW(s_search.buttons[0], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_SKY && IsWindowVisible(s_controls[setting_index(L"moon_phase")].value_hwnd));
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
    click_and_finish(s_save);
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
    assert(GetWindowRect(s_store_version, &version) && GetWindowRect(s_search.edit, &search));
    assert(version.right < search.left && version.bottom <= window.bottom);
    SetRectEmpty(&test_work_area);
    settings_ui_close();
    assert(!s_window && !s_child_count && !s_fonts[FONT_BODY] && !s_store_version && update_cancels == 1);
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    assert(update_checks == 2 && IsWindowVisible(s_store_version) && update_dialogs == 3);
    expect_calls("CA");
    update_result = STORE_UPDATE_FAILED;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    expect_calls("P");
    assert(update_dialogs == 3);
    update_result = STORE_UPDATE_IDLE;
    assert(draft(L"moon_phase") == 2 && !IsWindowEnabled(s_save));
    SendMessageW(s_preset_buttons[0], BM_CLICK, 0, 0);
    assert(draft(L"moon_phase") == 0 && IsWindowEnabled(s_save));
    show_page(PAGE_SCREEN);
    SendMessageW(s_auto_update, BM_CLICK, 0, 0);
    assert(!checked(s_auto_update) && GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 1, ini) == 1);
    SendMessageW(s_cancel, BM_CLICK, 0, 0);
    assert(!s_window && GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 2);

    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    expect_calls("CA");
    assert(update_checks == 3 && update_dialogs == 3);
    SendMessageW(s_preset_buttons[1], BM_CLICK, 0, 0);
    assert(draft(L"moon_phase") == 1 && draft(L"fps") == 23);
    SetWindowTextW(s_search.edit, L"updates");
    assert(s_search.match_count == 1);
    SendMessageW(s_search.buttons[0], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_SCREEN && IsWindowVisible(s_auto_update) && checked(s_auto_update));
    check_accessible_name(s_auto_update, L"Check for and install updates automatically");
    SendMessageW(s_auto_update, BM_CLICK, 0, 0);
    assert(!checked(s_auto_update) && IsWindowEnabled(s_save));
    assert(WritePrivateProfileStringW(L"engine", L"fps", L"31", ini));
    assert(WritePrivateProfileStringW(L"engine", L"mouse_interactions", L"0", ini));
    assert(WritePrivateProfileStringW(L"scene", L"moon_phase", L"3", ini));
    click_and_finish(s_save);
    assert(GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 1, ini) == 0 && update_cancels == 3);
    assert(GetPrivateProfileIntW(L"scene", L"moon_phase", 0, ini) == 1);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 0, ini) == 31 && draft(L"fps") == 31);
    assert(GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, ini) == 0 && !checked(s_mouse_interactions));
    assert(reloads == 2 && !IsWindowEnabled(s_save));
    expect_calls("C");
    assert(!query_active);
    update_result = STORE_UPDATE_READY;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    expect_calls("P");
    assert(!query_active && !update_installs && update_dialogs == 3);
    settings_ui_close();

    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    expect_calls("C");
    assert(update_checks == 3 && !checked(s_auto_update) && !IsWindowEnabled(s_save));
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    assert(manual_checks == 5 && update_dialogs == 3);
    expected_update_message = L"AsciiWall is up to date";
    update_result = STORE_UPDATE_CURRENT;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(update_dialogs == 4);
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    expected_update_message = L"Update postponed";
    SendMessageW(s_window, STORE_UPDATE_RESULT, STORE_UPDATE_DEFERRED, 0);
    assert(update_dialogs == 5);
    show_page(PAGE_SCREEN);
    SendMessageW(s_auto_update, BM_CLICK, 0, 0);
    assert(checked(s_auto_update) && IsWindowEnabled(s_save));
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    expected_update_message = L"Update available";
    update_result = STORE_UPDATE_DRAFT_PENDING;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(!allow_store_install && update_dialogs == 6 && IsWindowEnabled(s_save));
    click_and_finish(s_save);
    assert(GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 0, ini) == 1);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    assert(update_checks == 4 && checked(s_auto_update));
    expect_calls("MPMMPCA");
    show_page(PAGE_SCREEN);
    SendMessageW(s_store_version, BM_CLICK, 0, 0);
    SendMessageW(s_auto_update, BM_CLICK, 0, 0);
    click_and_finish(s_save);
    assert(query_active && !checked(s_auto_update) && !IsWindowEnabled(s_save));
    expect_calls("M");
    expected_update_message = L"AsciiWall is up to date";
    update_result = STORE_UPDATE_CURRENT;
    SendMessageW(s_window, WM_TIMER, STORE_UPDATE_TIMER, 0);
    assert(!expected_update_message && !query_active && !update_installs);
    expect_calls("P");
    settings_ui_close();

    write_bytes(ini, "[engine]\nautomatic_update_checks=1\n[scene]\ncloud_coverage=0.04\nmouse_fire_power=1.037\n");
    update_supported = FALSE;
    settings_ui_show(NULL, ini, reload, NULL, FALSE, NULL, FALSE, NULL, NULL);
    assert(!IsWindowEnabled(s_run_at_startup) && !IsWindowEnabled(s_screensaver_enabled));
    SendMessageW(s_window, STORE_UPDATE_RESULT, STORE_UPDATE_DRAFT_PENDING, 0);
    show_page(PAGE_PRESETS);
    assert(update_checks == 4 && !s_store_version && !s_store_tooltip && !s_auto_update && update_dialogs == 7);
    int previous_manual_checks = manual_checks;
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_STORE_CHECK, BN_CLICKED), 0);
    assert(!s_manual_update && manual_checks == previous_manual_checks);
    assert(draft(L"cloud_coverage") == 0 && !IsWindowEnabled(s_save));
    SendMessageW(s_preset_buttons[0], BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_save));
    click_and_finish(s_save);
    GetPrivateProfileStringW(L"scene", L"cloud_coverage", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"0.0"));
    GetPrivateProfileStringW(L"scene", L"mouse_fire_power", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"1.037") && !IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 0, ini) == 1);
    settings_ui_close();

    check_custom_presets(directory, ini);
    check_spring_presets(ini, profile, invalid);
    check_season_dependencies(ini, profile);
    check_defaults_and_randomize(ini);
    write_bytes(ini, "[scene]\nseason=0\ntree_lights=1\n");
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
    show_page(PAGE_LOOK);
    select_choice(L"season", SEASON_SUMMER);
    click_and_finish(s_save);
    assert(GetPrivateProfileIntW(L"scene", L"season", -1, ini) == SEASON_SUMMER);
    assert(GetPrivateProfileIntW(L"scene", L"tree_lights", 1, ini) == 0);
    show_page(PAGE_LOOK);
    int live_page = (int)SendMessageW(s_navigation.list, CB_FINDSTRINGEXACT, -1, (LPARAM)L"Live Conditions");
    assert(live_page >= 0 && !IsWindowVisible(s_live_page.master));
    SendMessageW(s_navigation.list, CB_SETCURSEL, live_page, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_SUBTAB, CBN_SELCHANGE), (LPARAM)s_navigation.list);
    assert(s_navigation.page == PAGE_LIVE && IsWindowVisible(s_live_page.master) && !s_draft.live.enabled);
    assert(!IsWindowEnabled(s_live_page.query) && !IsWindowEnabled(s_live_page.results)
           && !IsWindowEnabled(s_live_page.search) && !IsWindowEnabled(s_live_page.follow[0]));
    assert(!IsWindowEnabled(s_save));

    LiveWeatherConfig live = { .enabled = TRUE, .follow = LIVE_ALL,
        .city = { 1, 44.43225, 26.10626, L"Bucure\x0219ti, RO", L"Europe/Bucharest" } };
    SendMessageW(s_live_page.master, BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_live_page.query) && IsWindowEnabled(s_live_page.results)
           && IsWindowEnabled(s_live_page.search) && IsWindowEnabled(s_live_page.follow[0]));
    fixture_city = live.city;
    MSG enter_city = { .hwnd = s_live_page.query, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    SetWindowTextW(s_live_page.query, L"B");
    assert(settings_ui_translate(&enter_city));
    GetWindowTextW(s_live_page.effects, raw, ARRAYSIZE(raw));
    assert(!city_starts && !wcscmp(raw, L"Enter at least two characters."));
    SetWindowTextW(s_live_page.query, L"Bu");
    SendMessageW(s_live_page.search, BM_CLICK, 0, 0);
    GetWindowTextW(s_live_page.effects, raw, ARRAYSIZE(raw));
    assert(!wcscmp(raw, L"Searching Open-Meteo\u2026"));
    assert(city_delay == 150 && !IsWindowEnabled(s_live_page.search));
    assert(settings_ui_translate(&enter_city));
    assert(city_starts == 1);
    SendMessageW(s_live_page.master, BM_CLICK, 0, 0);
    assert(city_cancels == 1 && city_delay == 2000);
    SendMessageW(s_live_page.master, BM_CLICK, 0, 0);
    assert(settings_ui_translate(&enter_city));
    assert(city_starts == 2 && city_delay == 150);
    show_page(PAGE_LOOK);
    assert(city_delay == 150);
    SendMessageW(s_window, WM_TIMER, LIVE_PAGE_TIMER, 0);
    assert(city_delay == 0);
    show_page(PAGE_LIVE);
    assert(IsWindowEnabled(s_live_page.search) && city_delay == 2000);
    assert(SendMessageW(s_live_page.results, LB_FINDSTRINGEXACT, -1, (LPARAM)live.city.name) == 0);
    SendMessageW(s_live_page.results, LB_SETCURSEL, 0, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_LIVE_RESULTS, LBN_SELCHANGE), (LPARAM)s_live_page.results);
    for (int i = 0; i < ARRAYSIZE(s_live_page.follow); i++)
        SendMessageW(s_live_page.follow[i], BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_save) && !live_weather_read(ini).follow);
    click_and_finish(s_save);
    LiveWeatherConfig stored = live_weather_read(ini);
    assert(live_weather_same(&stored, &live) && draft(L"season") == SEASON_SUMMER);
    SendMessageW(s_live_page.master, BM_CLICK, 0, 0);
    assert(!IsWindowEnabled(s_live_page.follow[0]) && checked(s_live_page.follow[0]));
    click_and_finish(s_save);
    stored = live_weather_read(ini);
    assert(!stored.enabled && stored.city.id == live.city.id && stored.follow == LIVE_ALL);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_PRESETS);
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
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    use_wide_layout(s_window);
    assert(IsWindowVisible(s_navigation.rail[CATEGORY_MONITORS]) && s_monitors.active_count == 1);
    assert(!IsWindowEnabled(s_navigation.rail[CATEGORY_MONITORS]));
    WCHAR tooltip_text[128];
    TOOLINFOW monitor_tool = { .cbSize = sizeof monitor_tool, .hwnd = s_window,
        .uId = ID_NAV_BASE + CATEGORY_MONITORS, .lpszText = tooltip_text };
    assert(SendMessageW(s_monitors.tooltip, TTM_GETTOOLINFOW, 0, (LPARAM)&monitor_tool));
    assert(wcsstr(tooltip_text, L"multiple active displays"));
    show_page(PAGE_SCREEN);
    assert(IsWindowVisible(s_monitors.single_size) && !IsWindowVisible(s_monitors.symbol_size[0]));
    settings_ui_close();
    test_display_count = 3;
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    use_wide_layout(s_window);
    assert(IsWindowVisible(s_navigation.rail[CATEGORY_MONITORS]) && IsWindowEnabled(s_navigation.rail[CATEGORY_MONITORS]));
    assert(s_monitors.count == 3);
    SendMessageW(s_navigation.rail[CATEGORY_MONITORS], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_MONITORS);
    // Losing the extra display in shared mode hides the page containing focus.
    SetFocus(s_monitors.share_button);
    assert(GetFocus() == s_monitors.share_button);
    test_display_count = 1;
    finish_display_refresh(s_window);
    assert(s_navigation.page == PAGE_SCREEN && GetFocus() == s_navigation.tabs[0]);
    assert(!IsWindowEnabled(s_navigation.rail[CATEGORY_MONITORS]));
    test_display_count = 3;
    finish_display_refresh(s_window);
    SendMessageW(s_navigation.rail[CATEGORY_MONITORS], BM_CLICK, 0, 0);
    check_accessible_name(s_monitors.enable[1], L"Show wallpaper on Left display");
    check_accessible_name(s_monitors.current[1], L"Edit this display, Left display");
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
    GetWindowTextW(s_discover.displays, raw, ARRAYSIZE(raw));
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
    finish_display_refresh(s_window);
    assert(s_monitors.count == 2 && s_monitors.selected == 1 && !s_monitors.rows[1].connected);
    assert(s_monitors.target_lost && draft(L"season") == SEASON_SUMMER);
    // Reconnect at a different index. Clicking a radio would mask stale selection.
    test_display_count = 3;
    swap_displays = TRUE;
    finish_display_refresh(s_window);
    assert(!s_monitors.target_lost && s_monitors.selected == 0 && checked(s_monitors.current[0]));
    assert(!wcscmp(s_monitors.rows[0].display.identity, L"fixture:left"));
    assert(draft(L"season") == SEASON_SUMMER && checked(s_monitors.enable[0]));
    swap_displays = FALSE;
    finish_display_refresh(s_window);
    assert(s_monitors.selected == 1 && checked(s_monitors.current[1]));
    assert(draft(L"season") == SEASON_SUMMER && checked(s_monitors.enable[1]));
    click_and_finish(s_save);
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
    click_and_finish(s_save);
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
    assert(settings_save_monitor_drafts(ini, &shared, choices, &new_display, 1, -1, -1, NULL, NULL));
    assert(monitor_profiles_read(ini, &monitors));
    assert(!monitor_profile_find(&monitors, L"fixture:left"));
    const MonitorProfile *replacement = monitor_profile_find(&monitors, L"fixture:replacement");
    assert(replacement && replacement->enabled == 1 && replacement->symbol_size == 10 &&
           replacement->number == new_display.reassign);
    assert(GetPrivateProfileIntW(section, L"season", -1, ini) == SEASON_SUMMER);
    monitor_profiles_free(&monitors);
    test_display_count = 1;
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    assert(!IsWindowEnabled(s_navigation.rail[CATEGORY_MONITORS]));
    show_page(PAGE_SCREEN);
    int power_fps = setting_index(L"fps");
    int previous_fps = GetPrivateProfileIntW(L"engine", L"fps", 15, ini);
    set_control_value(power_fps, previous_fps == 13 ? 14 : 13);
    update_draft_status(NULL);
    assert(IsWindowEnabled(s_save));
    WCHAR discover_dir[MAX_PATH], hanoi_ini[MAX_PATH], fractals_ini[MAX_PATH];
    assert(swprintf(discover_dir, ARRAYSIZE(discover_dir), L"%ls\\Discover", directory) > 0);
    assert(CreateDirectoryW(discover_dir, NULL));
    assert(swprintf(hanoi_ini, ARRAYSIZE(hanoi_ini), L"%ls\\hanoi.ini", discover_dir) > 0);
    assert(WritePrivateProfileStringW(L"options", L"speed", L"125", hanoi_ini));
    assert(swprintf(fractals_ini, ARRAYSIZE(fractals_ini), L"%ls\\fractals.ini", discover_dir) > 0);
    assert(WritePrivateProfileStringW(L"options", L"speed", L"500", fractals_ini));
    SendMessageW(s_navigation.rail[CATEGORY_DISCOVER], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_DISCOVER && IsWindowVisible(s_discover.cards[0]));
    assert(!IsWindowVisible(s_discover.wallpaper) && s_view.scroll_max > 0);
    check_accessible_name(s_discover.cards[0], L"Campfire");
    // Scroll Hanoi into view before asking Windows to paint its thumbnail.
    SetFocus(s_discover.cards[1]);
    UpdateWindow(s_discover.cards[1]);
    check_accessible_name(s_discover.cards[1], L"Tower of Hanoi");
    BITMAP preview;
    assert(GetObjectW(preview_cached(&s_preview, 0), sizeof preview, &preview) == sizeof preview);
    assert(preview.bmWidth == 2 * DISCOVER_THUMB_WIDTH && preview.bmHeight == 2 * DISCOVER_THUMB_HEIGHT);
    MSG discover_enter = { .hwnd = s_discover.cards[1], .message = WM_KEYDOWN, .wParam = VK_RETURN };
    assert(settings_ui_translate(&discover_enter));
    assert(s_discover.detail && IsWindowVisible(s_discover.wallpaper) && IsWindowVisible(s_discover.back));
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    assert(!s_discover.detail && IsWindowVisible(s_discover.cards[1]) && !IsWindowVisible(s_discover.wallpaper));
    SendMessageW(s_discover.cards[1], BM_CLICK, 0, 0);

    HWND rings = s_discover.sliders[0], speed = s_discover.sliders[1];
    check_accessible_name(rings, L"Rings");
    check_accessible_name(speed, L"Speed");
    assert(IsWindowVisible(speed) && !IsWindowVisible(s_discover.choices[1]));
    assert(SendMessageW(rings, TBM_GETPOS, 0, 0) == 2);
    assert(SendMessageW(rings, TBM_GETRANGEMIN, 0, 0) == 0);
    assert(SendMessageW(rings, TBM_GETRANGEMAX, 0, 0) == 7);
    assert(SendMessageW(speed, TBM_GETPOS, 0, 0) == 3);
    assert(SendMessageW(speed, TBM_GETRANGEMIN, 0, 0) == 0);
    assert(SendMessageW(speed, TBM_GETRANGEMAX, 0, 0) == 18);
    assert(SendMessageW(speed, TBM_GETLINESIZE, 0, 0) == 1);
    assert(SendMessageW(speed, TBM_GETPAGESIZE, 0, 0) == 1);
    WCHAR percent[16];
    GetWindowTextW(s_discover.values[1], percent, ARRAYSIZE(percent));
    assert(!wcscmp(percent, L"125%"));
    int reload_before_speed = reloads;
    SendMessageW(rings, TBM_SETPOS, TRUE, 7);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)rings);
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"rings", 5, ini) == 5);
    SetFocus(speed);
    SendMessageW(speed, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(speed, WM_KEYUP, VK_RIGHT, 0);
    assert(s_discover.drafts.entries[0].edited.values[1] == 150);
    SendMessageW(speed, WM_KEYDOWN, VK_HOME, 0);
    SendMessageW(speed, WM_KEYUP, VK_HOME, 0);
    assert(s_discover.drafts.entries[0].edited.values[1] == 50);
    SendMessageW(speed, TBM_SETPOS, TRUE, 18);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_THUMBTRACK, 0), (LPARAM)speed);
    GetWindowTextW(s_discover.values[1], percent, ARRAYSIZE(percent));
    assert(!wcscmp(percent, L"500%"));
    assert(s_discover.drafts.entries[0].edited.values[1] == 50);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)speed);
    assert(reloads == reload_before_speed && IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"speed", 0, ini) == 0);

    int previous_reloads = reloads;
    click_and_finish(s_discover.wallpaper);
    assert(s_navigation.page == PAGE_DISCOVER && reloads == previous_reloads + 1);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == discover_wallpaper_id(0));
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"speed", 0, ini) == 500);
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"rings", 0, ini) == 10);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 15, ini) == previous_fps && IsWindowEnabled(s_save));
    assert(IsWindowVisible(s_discover.restore) && !FindWindowW(L"AsciiWall.Discover", NULL));
    SendMessageW(s_navigation.rail[CATEGORY_GENERAL], BM_CLICK, 0, 0);
    show_page(PAGE_LOOK);
    assert(s_navigation.page == PAGE_LOOK && reloads == previous_reloads + 1);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_HANOI);
    assert(!IsWindowVisible(s_discover.restore) && !IsWindowVisible(s_discover.cards[1]));
    click_and_finish(s_save);
    assert(reloads == previous_reloads + 2 && !IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_HANOI);
    assert(GetPrivateProfileIntW(L"engine", L"fps", 15, ini) == (previous_fps == 13 ? 14 : 13));
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"speed", 0, ini) == 500);
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"rings", 0, ini) == 10);
    assert(GetPrivateProfileIntW(L"options", L"speed", 0, hanoi_ini) == 125);
    SendMessageW(s_navigation.rail[CATEGORY_DISCOVER], BM_CLICK, 0, 0);
    SendMessageW(s_discover.cards[1], BM_CLICK, 0, 0);
    SendMessageW(rings, TBM_SETPOS, TRUE, 6);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)rings);
    show_page(PAGE_PRESETS);
    SendMessageW(s_preset_buttons[PRESET_SPRING_SHOWER], BM_CLICK, 0, 0);
    assert(reloads == previous_reloads + 2 && IsWindowEnabled(s_save));
    assert(draft(L"season") == SEASON_SPRING && GetPrivateProfileIntW(L"scene", L"season", 0, ini) == SEASON_WINTER);
    SendMessageW(s_cancel, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_HANOI);
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    assert(library_open());
    show_page(PAGE_PRESETS);
    assert(s_navigation.page == PAGE_PRESETS && draft(L"season") == SEASON_WINTER);
    SendMessageW(s_preset_buttons[PRESET_SPRING_SHOWER], BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_HANOI);
    click_and_finish(s_save);
    assert(reloads == previous_reloads + 3 && !IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_HANOI);
    assert(GetPrivateProfileIntW(L"scene", L"season", 0, ini) == SEASON_SPRING);
    show_page(PAGE_DISCOVER);
    SendMessageW(s_discover.cards[1], BM_CLICK, 0, 0);
    assert(SendMessageW(s_discover.sliders[0], TBM_GETPOS, 0, 0) == 7);
    assert(SendMessageW(s_discover.sliders[1], TBM_GETPOS, 0, 0) == 18);
    assert(IsWindowVisible(s_discover.restore));
    show_page(PAGE_PRESETS);
    SendMessageW(s_preset_buttons[PRESET_SPRING_SHOWER], BM_CLICK, 0, 0);
    assert(!settings_scene_draft_changed(&s_monitors.shared, s_monitors.shared_choices));
    assert(!IsWindowEnabled(s_save) && GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_HANOI);
    assert(IsWindowVisible(s_set_scene));
    click_and_finish(s_set_scene);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 1, ini) == 0);

    SetWindowTextW(s_search.edit, L"discover fern");
    assert(s_navigation.category == CATEGORY_SEARCH && s_search.match_count == 1);
    SetWindowTextW(s_search.edit, L"discover hexaflake");
    assert(s_navigation.category == CATEGORY_SEARCH && s_search.match_count == 1);
    SendMessageW(s_search.buttons[0], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_DISCOVER && s_discover.detail && s_discover.entry == 1);
    HWND fractal = s_discover.choices[0];
    HWND fractal_speed = s_discover.sliders[1];
    assert(IsWindowVisible(fractal) && !IsWindowVisible(s_discover.sliders[0]));
    check_accessible_name(fractal, L"Fractal");
    assert(SendMessageW(fractal, CB_GETCOUNT, 0, 0) == 11);
    assert(SendMessageW(fractal, CB_GETCURSEL, 0, 0) == 0);
    // Hanoi's hidden Rings slider shares the active Fractal combo's command ID.
    rings = s_discover.sliders[0];
    SendMessageW(rings, TBM_SETPOS, TRUE, 4);
    assert(SendMessageW(rings, TBM_GETPOS, 0, 0) == 4);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)rings);
    assert(s_discover.drafts.entries[1].edited.values[0] == 0);
    assert(SendMessageW(fractal_speed, TBM_GETPOS, 0, 0) == 99);
    assert(SendMessageW(fractal_speed, TBM_GETRANGEMAX, 0, 0) == 199);
    WCHAR fractal_name[32];
    assert(SendMessageW(fractal, CB_GETLBTEXT, 0, (LPARAM)fractal_name) > 0 && !wcscmp(fractal_name, L"All"));
    assert(SendMessageW(fractal, CB_GETLBTEXT, 2, (LPARAM)fractal_name) > 0 && !wcscmp(fractal_name, L"Barnsley Fern"));
    const WCHAR *additional_patterns[] = {
        L"Koch Snowflake", L"Fractal Tree", L"Vicsek Fractal", L"Hexaflake", L"L\u00e9vy C Curve", L"Cantor Dust",
    };
    for (size_t i = 0; i < ARRAYSIZE(additional_patterns); i++) {
        assert(SendMessageW(fractal, CB_GETLBTEXT, 5 + i, (LPARAM)fractal_name) > 0);
        assert(!wcscmp(fractal_name, additional_patterns[i]));
    }
    SendMessageW(fractal, CB_SETCURSEL, 2, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_DISCOVER_OPTION, CBN_SELCHANGE), (LPARAM)fractal);
    assert(GetPrivateProfileIntW(L"discover.fractals", L"fractal", 0, ini) == 0);
    assert(s_preview.variant && GetObjectW(s_preview.variant, sizeof preview, &preview) == sizeof preview);
    for (int pattern = 1; pattern <= 10; pattern++) {
        DiscoverPreferences preferences = { .entry = 1, .values = {pattern, 100} };
        HBITMAP poster = discover_variant_thumbnail(&preferences);
        assert(poster && GetObjectW(poster, sizeof preview, &preview) == sizeof preview);
        assert(preview.bmWidth == 2 * DISCOVER_THUMB_WIDTH && preview.bmHeight == 2 * DISCOVER_THUMB_HEIGHT);
        DeleteObject(poster);
    }
    SetFocus(fractal_speed);
    SendMessageW(fractal_speed, WM_KEYDOWN, VK_HOME, 0);
    SendMessageW(fractal_speed, WM_KEYUP, VK_HOME, 0);
    assert(s_discover.drafts.entries[1].edited.values[1] == 1);
    SendMessageW(fractal_speed, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(fractal_speed, WM_KEYUP, VK_RIGHT, 0);
    assert(s_discover.drafts.entries[1].edited.values[1] == 2);
    SendMessageW(fractal_speed, WM_KEYDOWN, VK_END, 0);
    SendMessageW(fractal_speed, WM_KEYUP, VK_END, 0);
    assert(s_discover.drafts.entries[1].edited.values[1] == 200);
    SendMessageW(fractal_speed, TBM_SETPOS, TRUE, 124);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)fractal_speed);
    assert(GetPrivateProfileIntW(L"discover.fractals", L"speed", 0, ini) == 0);
    click_and_finish(s_discover.wallpaper);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == discover_wallpaper_id(1));
    assert(GetPrivateProfileIntW(L"discover.fractals", L"fractal", 0, ini) == 2);
    assert(GetPrivateProfileIntW(L"discover.fractals", L"speed", 0, ini) == 125);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    assert(s_navigation.category == CATEGORY_SEARCH);
    SendMessageW(s_navigation.rail[CATEGORY_DISCOVER], BM_CLICK, 0, 0);
    check_accessible_name(s_discover.cards[2], L"Fractal Drawing");
    SendMessageW(s_discover.cards[2], BM_CLICK, 0, 0);
    assert(s_preview.variant && SendMessageW(fractal, CB_GETCURSEL, 0, 0) == 2);
    assert(SendMessageW(fractal_speed, TBM_GETPOS, 0, 0) == 124);
    SendMessageW(fractal, CB_SETCURSEL, 10, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_DISCOVER_OPTION, CBN_SELCHANGE), (LPARAM)fractal);
    assert(s_discover.drafts.entries[1].edited.values[0] == 10 && s_preview.variant);
    SendMessageW(fractal, CB_SETCURSEL, 0, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_DISCOVER_OPTION, CBN_SELCHANGE), (LPARAM)fractal);
    assert(s_discover.drafts.entries[1].edited.values[0] == 0 && !s_preview.variant);
    SetWindowTextW(s_search.edit, L"fire width");
    assert(s_search.match_count == 1);
    // Delayed notifications after navigation must not reach the last detail draft.
    assert(!IsWindowVisible(fractal) && !IsWindowVisible(fractal_speed));
    assert(SendMessageW(fractal, CB_SETCURSEL, 3, 0) == 3);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_DISCOVER_OPTION, CBN_SELCHANGE), (LPARAM)fractal);
    assert(s_discover.drafts.entries[1].edited.values[0] == 0 && !s_preview.variant);
    SendMessageW(fractal_speed, TBM_SETPOS, TRUE, 40);
    assert(SendMessageW(fractal_speed, TBM_GETPOS, 0, 0) == 40);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)fractal_speed);
    assert(s_discover.drafts.entries[1].edited.values[1] == 125);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == discover_wallpaper_id(1));
    SendMessageW(s_search.buttons[0], BM_CLICK, 0, 0);
    assert(s_navigation.page == PAGE_FIRE && GetFocus() == s_controls[setting_index(L"fire_width")].value_hwnd);
    SetWindowTextW(GetFocus(), L"1.5");
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == discover_wallpaper_id(1));
    click_and_finish(s_save);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == discover_wallpaper_id(1));
    GetPrivateProfileStringW(L"scene", L"fire_width", L"", raw, ARRAYSIZE(raw), ini);
    assert(!wcscmp(raw, L"1.50"));
    DiscoverPreferences fractal_preferences;
    discover_read_preferences(&fractal_preferences, 1, ini);
    assert(fractal_preferences.values[0] == 0 && fractal_preferences.values[1] == 125);

    SendMessageW(s_navigation.rail[CATEGORY_DISCOVER], BM_CLICK, 0, 0);
    check_accessible_name(s_discover.cards[3], L"ASCII Aquarium");
    SendMessageW(s_discover.cards[3], BM_CLICK, 0, 0);
    assert(s_discover.detail && s_discover.entry == 2);
    HWND population = s_discover.sliders[0];
    check_accessible_name(population, L"Fish density");
    assert(SendMessageW(population, TBM_GETPOS, 0, 0) == 4);
    SendMessageW(population, TBM_SETPOS, TRUE, 7);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)population);
    assert(GetPrivateProfileIntW(L"discover.aquarium", L"fish", 0, ini) == 0);
    assert(GetObjectW(preview_cached(&s_preview, 2), sizeof preview, &preview) == sizeof preview);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    check_accessible_name(s_discover.cards[4], L"Ant Trails");
    check_accessible_name(s_discover.cards[5], L"Neon Grid");
    check_accessible_name(s_discover.cards[6], L"Windows Alchemy");
    assert(IsWindowVisible(s_discover.cards[6]));
    SendMessageW(s_discover.cards[4], BM_CLICK, 0, 0);
    assert(s_discover.detail && s_discover.entry == 3);
    check_accessible_name(population, L"Colony size");
    assert(SendMessageW(population, TBM_GETPOS, 0, 0) == 2);
    SendMessageW(population, TBM_SETPOS, TRUE, 8);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)population);
    assert(GetPrivateProfileIntW(L"discover.ants", L"colony", 0, ini) == 0);
    click_and_finish(s_save);
    assert(GetPrivateProfileIntW(L"discover.aquarium", L"fish", 0, ini) == 36);
    assert(GetPrivateProfileIntW(L"discover.ants", L"colony", 0, ini) == 88);
    click_and_finish(s_discover.wallpaper);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == discover_wallpaper_id(3));
    click_and_finish(s_discover.restore);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    SendMessageW(s_discover.cards[5], BM_CLICK, 0, 0);
    assert(s_discover.detail && s_discover.entry == 4 && !IsWindowVisible(population));
    assert(GetObjectW(preview_cached(&s_preview, 4), sizeof preview, &preview) == sizeof preview);
    click_and_finish(s_discover.wallpaper);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == discover_wallpaper_id(4));
    click_and_finish(s_discover.restore);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", -1, ini) == 0);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    assert(s_discover.tooltip_target == s_discover.cards[6]);
    TOOLINFOW alchemy_tool = { .cbSize = sizeof alchemy_tool, .hwnd = s_window, .uId = (UINT_PTR)s_discover.cards[6] };
    WCHAR alchemy_warning[160] = L"";
    alchemy_tool.lpszText = alchemy_warning;
    SendMessageW(s_discover.tooltip, TTM_GETTEXTW, ARRAYSIZE(alchemy_warning), (LPARAM)&alchemy_tool);
    assert(wcsstr(alchemy_warning, L"High RAM usage") && wcsstr(alchemy_warning, L"may be unavailable"));
    SendMessageW(s_discover.cards[6], BM_CLICK, 0, 0);
    assert(s_discover.detail && s_discover.entry == 5 && s_discover.tooltip_target == s_discover.title);
    HDC title_dc = CreateCompatibleDC(NULL);
    assert(title_dc);
    SendMessageW(s_window, WM_CTLCOLORSTATIC, (WPARAM)title_dc, (LPARAM)s_discover.title);
    assert(s_view.high_contrast || GetTextColor(title_dc) == s_alchemy_title_color);
    DeleteDC(title_dc);
    assert(IsWindowEnabled(s_discover.wallpaper));
    HBITMAP alchemy_poster = preview_cached(&s_preview, 5);
    assert(GetObjectW(alchemy_poster, sizeof preview, &preview) == sizeof preview);
    click_and_finish(s_discover.wallpaper);
    assert(s_alchemy.start && !IsWindowEnabled(s_discover.wallpaper));
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", -1, ini) == 0);
    test_alchemy_ready = TRUE;
    SendMessageW(s_window, WM_TIMER, ALCHEMY_START_TIMER, 0);
    finish_writes();
    assert(!s_alchemy.start && IsWindowEnabled(s_discover.wallpaper));
    WCHAR alchemy_status[80];
    GetWindowTextW(s_status, alchemy_status, ARRAYSIZE(alchemy_status));
    assert(!wcscmp(alchemy_status, L"Windows Alchemy could not start."));
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", -1, ini) == 0);
    test_alchemy_success = TRUE;
    test_alchemy_ready = FALSE;
    click_and_finish(s_discover.wallpaper);
    assert(s_alchemy.start);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    test_alchemy_ready = TRUE;
    SendMessageW(s_window, WM_TIMER, ALCHEMY_START_TIMER, 0);
    finish_writes();
    assert(!s_alchemy.start && GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", -1, ini) == 0);
    SendMessageW(s_discover.cards[6], BM_CLICK, 0, 0);
    click_and_finish(s_discover.wallpaper);
    SendMessageW(s_window, WM_TIMER, ALCHEMY_START_TIMER, 0);
    finish_writes();
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == ID_DISCOVER_LEGACY_ALCHEMY);
    click_and_finish(s_discover.restore);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", -1, ini) == 0);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    test_alchemy_available = FALSE;
    SendMessageW(s_discover.cards[6], BM_CLICK, 0, 0);
    assert(!IsWindowEnabled(s_discover.wallpaper) && preview_cached(&s_preview, 5) == alchemy_poster);
    test_alchemy_available = TRUE;
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    check_accessible_name(s_discover.cards[7], L"Procedural World");
    check_accessible_name(s_discover.cards[8], L"World Weather");
    check_accessible_name(s_discover.cards[9], L"Deep Sea");
    assert(IsWindowVisible(s_discover.cards[9]));
    SetFocus(s_discover.cards[9]);
    UpdateWindow(GetFocus());
    assert(GetObjectW(preview_cached(&s_preview, 8), sizeof preview, &preview) == sizeof preview);
    assert(preview.bmWidth == 2 * DISCOVER_THUMB_WIDTH && preview.bmHeight == 2 * DISCOVER_THUMB_HEIGHT);
    SendMessageW(s_discover.cards[9], BM_CLICK, 0, 0);
    assert(s_discover.detail && s_discover.entry == 8);
    HWND horizontal = s_discover.sliders[0], vertical = s_discover.sliders[1], density = s_discover.sliders[2];
    check_accessible_name(horizontal, L"Horizontal drift");
    check_accessible_name(vertical, L"Vertical drift");
    check_accessible_name(density, L"Plankton density");
    assert(SendMessageW(horizontal, TBM_GETPOS, 0, 0) == 30);
    assert(SendMessageW(vertical, TBM_GETPOS, 0, 0) == 15);
    assert(SendMessageW(density, TBM_GETPOS, 0, 0) == 3);
    click_and_finish(s_discover.wallpaper);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_DEEP_SEA);
    SendMessageW(horizontal, TBM_SETPOS, TRUE, 10);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)horizontal);
    SendMessageW(vertical, TBM_SETPOS, TRUE, 25);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)vertical);
    SendMessageW(density, TBM_SETPOS, TRUE, 11);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)density);
    assert(IsWindowEnabled(s_save));
    click_and_finish(s_save);
    assert((int)GetPrivateProfileIntW(L"discover.deep_sea", L"horizontal_drift", 0, ini) == -50);
    assert(GetPrivateProfileIntW(L"discover.deep_sea", L"vertical_drift", 0, ini) == 25);
    assert(GetPrivateProfileIntW(L"discover.deep_sea", L"plankton_density", 0, ini) == 300);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_DEEP_SEA);
    click_and_finish(s_discover.restore);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", -1, ini) == 0);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    size_t bouquet = discover_wallpaper_entry(IDR_DISCOVER_BOUQUET);
    assert(s_view.scroll_max > 0);
    assert(IsWindowVisible(s_discover.cards[1]) && IsWindowVisible(s_discover.cards[2]));
    check_accessible_name(s_discover.cards[10], L"Wildflower Bouquet");
    SetFocus(s_discover.cards[10]);
    UpdateWindow(GetFocus());
    assert(GetObjectW(preview_cached(&s_preview, bouquet), sizeof preview, &preview) == sizeof preview);
    assert(preview.bmWidth == DISCOVER_THUMB_WIDTH && preview.bmHeight == DISCOVER_THUMB_HEIGHT);
    SendMessageW(s_discover.cards[10], BM_CLICK, 0, 0);
    check_accessible_name(s_discover.new_bouquet, L"New bouquet");
    check_accessible_name(s_discover.sliders[0], L"Stem count");
    check_accessible_name(s_discover.sliders[1], L"Wind speed");
    check_accessible_name(s_discover.checkboxes[DISCOVER_BOUQUET_FIRST_SPECIES], L"Daisies");
    HWND tulips = s_discover.checkboxes[DISCOVER_BOUQUET_BASE - 2];
    HWND roses = s_discover.checkboxes[DISCOVER_BOUQUET_BASE - 1];
    HWND base = s_discover.choices[DISCOVER_BOUQUET_BASE];
    check_accessible_name(tulips, L"Tulips");
    check_accessible_name(roses, L"Roses");
    check_accessible_name(base, L"Base");
    assert(!checked(tulips) && !checked(roses));
    assert(SendMessageW(base, CB_GETCOUNT, 0, 0) == 3 && SendMessageW(base, CB_GETCURSEL, 0, 0) == 0);
    assert(IsWindowVisible(s_discover.new_bouquet) && !IsWindowVisible(s_discover.new_world));
    assert(!IsWindowVisible(s_discover.sliders[2]) && !IsWindowVisible(s_discover.choices[0]));
    click_and_finish(s_discover.wallpaper);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_BOUQUET);
    int bouquet_reloads = reloads;
    WIN32_FILE_ATTRIBUTE_DATA before_bouquet_edits, after_bouquet_edits;
    assert(GetFileAttributesExW(ini, GetFileExInfoStandard, &before_bouquet_edits));
    finish_background(BOUQUET_TIMER);
    unsigned first_bouquet = preview_hash(s_preview.variant);
    DWORD gdi_before = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DiscoverPreferenceDraft *bouquet_draft = &s_discover.drafts.entries[bouquet];
    int saved_seed = bouquet_draft->saved.values[DISCOVER_BOUQUET_SEED];
    MSG regenerate = { .hwnd = s_discover.new_bouquet, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    ui_thread = GetCurrentThreadId();
    bouquet_started = CreateEventW(NULL, TRUE, FALSE, NULL);
    bouquet_continue = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(bouquet_started && bouquet_continue);
    assert(saved_seed == 2026 && settings_ui_translate(&regenerate));
    assert(WaitForSingleObject(bouquet_started, 3000) == WAIT_OBJECT_0);
    assert(preview_hash(s_preview.variant) == first_bouquet);
    assert(!IsWindowVisible(s_save) && IsWindowEnabled(s_discover.wallpaper));
    for (int i = 0; i < 12; i++) {
        int previous = bouquet_draft->edited.values[DISCOVER_BOUQUET_SEED];
        SendMessageW(s_discover.new_bouquet, BM_CLICK, 0, 0);
        int next = bouquet_draft->edited.values[DISCOVER_BOUQUET_SEED];
        assert(next != previous && next >= 1 && next <= 2147483646);
    }
    // A held seed must not publish after the burst, and only its last successor runs.
    assert(bouquet_calls == 1 && s_preview.bouquet->again);
    SetEvent(bouquet_continue);
    finish_background(BOUQUET_TIMER);
    assert(bouquet_calls == 2 && preview_hash(s_preview.variant) != first_bouquet);
    CloseHandle(bouquet_started);
    CloseHandle(bouquet_continue);
    bouquet_started = bouquet_continue = NULL;
    assert(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == gdi_before);
    int new_seed = bouquet_draft->edited.values[DISCOVER_BOUQUET_SEED];
    HWND daisies = s_discover.checkboxes[DISCOVER_BOUQUET_FIRST_SPECIES];
    assert(checked(daisies));
    SendMessageW(daisies, BM_CLICK, 0, 0);
    assert(!checked(daisies));
    SendMessageW(s_discover.sliders[0], TBM_SETPOS, TRUE, 20);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)s_discover.sliders[0]);
    SendMessageW(s_discover.sliders[1], TBM_SETPOS, TRUE, 0);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)s_discover.sliders[1]);
    SendMessageW(tulips, BM_CLICK, 0, 0);
    SendMessageW(roses, BM_CLICK, 0, 0);
    finish_background(BOUQUET_TIMER);
    unsigned vase_bouquet = preview_hash(s_preview.variant);
    SendMessageW(base, CB_SETCURSEL, 1, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_DISCOVER_OPTION + DISCOVER_BOUQUET_BASE, CBN_SELCHANGE), (LPARAM)base);
    finish_background(BOUQUET_TIMER);
    unsigned edited_bouquet = preview_hash(s_preview.variant);
    assert(vase_bouquet != edited_bouquet && IsWindowEnabled(s_save));
    assert(GetFileAttributesExW(ini, GetFileExInfoStandard, &after_bouquet_edits));
    assert(!CompareFileTime(&before_bouquet_edits.ftLastWriteTime, &after_bouquet_edits.ftLastWriteTime));
    assert(reloads == bouquet_reloads);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_BOUQUET);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"seed", 0, ini) == 0);
    MSG apply_bouquet = { .hwnd = s_discover.wallpaper, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    assert(settings_ui_translate(&apply_bouquet));
    finish_writes();
    assert(reloads == bouquet_reloads + 1 && !IsWindowEnabled(s_save));
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"seed", 0, ini) == new_seed);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"daisies", 1, ini) == 0);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"stems", 0, ini) == 25);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"sway_speed", 35, ini) == 0);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"tulips", 0, ini) == 1);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"roses", 0, ini) == 1);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"base", 0, ini) == 1);
    finish_background(BOUQUET_TIMER);
    assert(preview_hash(s_preview.variant) == edited_bouquet);
    WCHAR applied_status[32];
    GetWindowTextW(s_status, applied_status, ARRAYSIZE(applied_status));
    assert(!wcscmp(applied_status, L"Changes saved") && !IsWindowEnabled(s_discover.wallpaper));
    click_and_finish(s_discover.restore);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", -1, ini) == 0);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    assert(!s_preview.variant);
    SendMessageW(s_discover.cards[7], BM_CLICK, 0, 0);
    assert(s_discover.detail && s_discover.entry == 6);
    HBITMAP old_world = preview_cached(&s_preview, 6);
    HBITMAP expected_world = LoadBitmapW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDB_DISCOVER_WORLD));
    assert(expected_world && preview_hash(old_world) == preview_hash(expected_world));
    DeleteObject(expected_world);
    assert(old_world && GetObjectW(old_world, sizeof preview, &preview) == sizeof preview);
    assert(preview.bmWidth == DISCOVER_THUMB_WIDTH && preview.bmHeight == DISCOVER_THUMB_HEIGHT);
    HDC preview_dc = CreateCompatibleDC(NULL);
    HDC screen_dc = GetDC(NULL);
    HBITMAP stretched = CreateCompatibleBitmap(screen_dc, 640, 368);
    ReleaseDC(NULL, screen_dc);
    assert(preview_dc && stretched);
    HGDIOBJ original = SelectObject(preview_dc, stretched);
    assert(original && PatBlt(preview_dc, 0, 0, 640, 368, BLACKNESS));
    discover_paint_thumbnail(preview_dc, &(RECT){0, 0, 640, 368}, old_world);
    COLORREF corner = GetPixel(preview_dc, 635, 363);
    assert(corner != RGB(0, 0, 0) && corner != CLR_INVALID);
    SelectObject(preview_dc, original);
    DeleteObject(stretched);
    DeleteDC(preview_dc);
    assert(!IsWindowVisible(s_discover.choices[0]) && !IsWindowVisible(s_discover.sliders[0]));
    assert(IsWindowVisible(s_discover.new_world));
    check_accessible_name(s_discover.new_world, L"New world");
    MSG recreate = { .hwnd = s_discover.new_world, .message = WM_KEYDOWN, .wParam = VK_RETURN };
    ULONGLONG before_generation = discover_world_generation();
    assert(settings_ui_translate(&recreate));
    double generation;
    DiscoverPreferences world_preferences = { .entry = s_discover.entry };
    assert(discover_read_value(&world_preferences, L"world_generation", &generation) &&
           generation == before_generation && s_discover.new_world_pending);
    assert(preview_cached(&s_preview, 6) == old_world);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == 0);
    s_discover_actions.world_creating = fixture_world_creating;
    assert(!IsWindowVisible(s_discover.world_status));
    test_world_creating = TRUE;
    click_and_finish(s_discover.wallpaper);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == IDR_DISCOVER_WORLD);
    assert(discover_world_generation() > before_generation && !s_discover.new_world_pending);
    assert(IsWindowVisible(s_discover.world_status));
    check_accessible_name(s_discover.world_status, L"Creating new world\x2026");
    test_world_creating = FALSE;
    SendMessageW(s_window, WM_TIMER, DISCOVER_WORLD_TIMER, 0);
    assert(!IsWindowVisible(s_discover.world_status));
    test_world_creating = TRUE;
    before_generation = discover_world_generation();
    SendMessageW(s_discover.new_world, BM_CLICK, 0, 0);
    assert(discover_world_generation() == before_generation && IsWindowEnabled(s_discover.wallpaper));
    click_and_finish(s_discover.wallpaper);
    assert(discover_world_generation() > before_generation);
    assert(IsWindowVisible(s_discover.world_status) && preview_cached(&s_preview, 6) == old_world);
    test_world_creating = FALSE;
    click_and_finish(s_discover.restore);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", -1, ini) == 0);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    assert(!IsWindowVisible(s_discover.new_world) && !IsWindowVisible(s_discover.world_status));
    s_discover_actions.world_creating = NULL;
    /* A fresh cached model cycle exercises the Settings map offline. */
    static WeatherGrid weather_grid;
    uint64_t weather_ticks = weather_now();
    weather_grid.valid_time = weather_grid_target_time(weather_ticks);
    for (int row = 0; row < WEATHER_LATITUDES; row++)
        for (int column = 0; column < WEATHER_LONGITUDES; column++)
            weather_grid.values[row][column] = 1234;
    weather_grid_save(&weather_grid, directory, WEATHER_TEMPERATURE);
    for (int row = 0; row < WEATHER_LATITUDES; row++)
        for (int column = 0; column < WEATHER_LONGITUDES; column++)
            weather_grid.values[row][column] = 1870;
    weather_grid_save(&weather_grid, directory, WEATHER_WIND_SPEED);
    static WeatherDirections directions;
    directions.valid_time = weather_grid.valid_time;
    memset(directions.bearing, 32, sizeof directions.bearing);
    weather_directions_save(&directions, directory);
    static WeatherObservations observations;
    observations.checked_time = weather_ticks;
    observations.count = 1;
    observations.stations[0] = (WeatherStation){
        (uint32_t)(weather_ticks / 600000000ULL), 4769, 2635, 200, 1852, INT16_MIN, 220
    };
    weather_observations_save(&observations, directory);
    double observed;
    assert(weather_station_temperature(&observations, weather_ticks, 26.25, 47.63, &observed) && observed == 2);
    assert(!weather_station_temperature(&observations, weather_ticks + 2 * 36000000000ULL, 26.25, 47.63, &observed));
    assert(!weather_station_temperature(&observations, weather_ticks, 26.25, 47.13, &observed));
    int bearing;
    assert(weather_station_value(&observations, weather_ticks, WEATHER_WIND_SPEED,
                                 26.25, 47.63, &observed, &bearing) && observed == 18.52 && bearing == 40);
    SendMessageW(s_discover.cards[8], BM_CLICK, 0, 0);
    assert(IsWindowVisible(s_discover.weather_map) && !IsWindowVisible(s_discover.wallpaper));
    assert(SendMessageW(s_discover.weather_layer, CB_GETCOUNT, 0, 0) == 3);
    WCHAR mixed_label[32];
    assert(SendMessageW(s_discover.weather_layer, CB_GETLBTEXTLEN, WEATHER_TEMPERATURE_WIND, 0) <
           ARRAYSIZE(mixed_label));
    SendMessageW(s_discover.weather_layer, CB_GETLBTEXT, WEATHER_TEMPERATURE_WIND, (LPARAM)mixed_label);
    assert(!wcscmp(mixed_label, L"Temperature + wind"));
    assert(IsWindowVisible(s_discover.weather_set) && IsWindowEnabled(s_discover.weather_set));
    assert(!IsWindowVisible(s_discover.image) && preview_cached(&s_preview, 7));
    int weather_reload_count = reloads;
    check_weather_center_zoom(s_discover.weather_map);
    SendMessageW(s_discover.weather_buttons[WEATHER_MAP_RESET], BM_CLICK, 0, 0);
    WCHAR original_reading[96], reading[96];
    GetWindowTextW(s_discover.weather_reading, original_reading, ARRAYSIZE(original_reading));
    assert(wcsstr(original_reading, L"12.3"));
    SendMessageW(s_discover.weather_layer, CB_SETCURSEL, WEATHER_WIND_SPEED, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_WEATHER_LAYER, CBN_SELCHANGE), (LPARAM)s_discover.weather_layer);
    GetWindowTextW(s_discover.weather_reading, reading, ARRAYSIZE(reading));
    assert(wcsstr(reading, L"18.7 km/h"));
    check_weather_search();
    SendMessageW(s_discover.weather_layer, CB_SETCURSEL, WEATHER_TEMPERATURE_WIND, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_WEATHER_LAYER, CBN_SELCHANGE), (LPARAM)s_discover.weather_layer);
    GetWindowTextW(s_discover.weather_reading, reading, ARRAYSIZE(reading));
    assert(!wcscmp(reading, original_reading));
    SendMessageW(s_discover.weather_layer, CB_SETCURSEL, WEATHER_TEMPERATURE, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_WEATHER_LAYER, CBN_SELCHANGE), (LPARAM)s_discover.weather_layer);
    SendMessageW(s_discover.weather_buttons[WEATHER_MAP_ZOOM_IN], BM_CLICK, 0, 0);
    SendMessageW(s_discover.weather_map, WM_KEYDOWN, VK_RIGHT, 0);
    GetWindowTextW(s_discover.weather_reading, reading, ARRAYSIZE(reading));
    assert(wcscmp(reading, original_reading));
    WCHAR east_reading[96];
    wcscpy(east_reading, reading);
    SendMessageW(s_discover.weather_map, WM_KEYDOWN, VK_UP, 0);
    GetWindowTextW(s_discover.weather_reading, reading, ARRAYSIZE(reading));
    assert(wcscmp(reading, east_reading));
    SendMessageW(s_discover.weather_buttons[WEATHER_MAP_RESET], BM_CLICK, 0, 0);
    GetWindowTextW(s_discover.weather_reading, reading, ARRAYSIZE(reading));
    assert(!wcscmp(reading, original_reading));
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    assert(!IsWindowVisible(s_discover.weather_map) && reloads == weather_reload_count);
    SetWindowTextW(s_search.edit, L"global NOAA temperature");
    assert(s_search.match_count > 0);
    open_search_row(0);
    assert(IsWindowVisible(s_discover.weather_map) && s_discover.entry == 7);
    SendMessageW(s_discover.weather_buttons[WEATHER_MAP_ZOOM_IN], BM_CLICK, 0, 0);
    SendMessageW(s_discover.weather_map, WM_KEYDOWN, VK_RIGHT, 0);
    weather_map_set_layer(s_discover.weather_map, WEATHER_TEMPERATURE_WIND);
    WeatherCamera picked;
    assert(weather_map_camera(s_discover.weather_map, &picked));
    click_and_finish(s_discover.weather_set);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 0, ini) == ID_DISCOVER_WORLD_WEATHER);
    assert(IsWindowVisible(s_discover.weather_restore) && reloads == weather_reload_count + 1);
    check_return_action(s_discover.weather_restore, s_discover.weather_set);
    WeatherCamera shared_weather = weather_camera_read(ini, L"monitors");
    assert(fabs(shared_weather.zoom - picked.zoom) < 0.001 &&
           fabs(shared_weather.longitude - picked.longitude) < 0.001 && shared_weather.longitude != 0 &&
           shared_weather.layer == WEATHER_TEMPERATURE_WIND);
    SendMessageW(s_discover.weather_map, WM_KEYDOWN, VK_LEFT, 0);
    click_and_finish(s_discover.weather_set);
    assert(fabs(weather_camera_read(ini, L"monitors").longitude) < 0.001);
    click_and_finish(s_discover.weather_restore);
    assert(GetPrivateProfileIntW(L"monitors", L"wallpaper_scene", 1, ini) == 0);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    WCHAR map_cache[MAX_PATH];
    assert(swprintf(map_cache, ARRAYSIZE(map_cache), L"%ls\\world-temperature.cache", directory) > 0);

    assert(s_navigation.category == CATEGORY_SEARCH);
    SendMessageW(s_navigation.rail[CATEGORY_DISCOVER], BM_CLICK, 0, 0);
    size_t visited_posters = test_poster_loads, alchemy_checks = test_alchemy_checks;
    int wall_reloads = reloads;
    for (int i = 0; i < 10; i++) {
        settings_scroll_to(&s_view, s_view.scroll_max);
        settings_scroll_to(&s_view, 0);
        assert(preview_cached(&s_preview, 6) == old_world);
    }
    assert(test_poster_loads == visited_posters && test_alchemy_checks == alchemy_checks && reloads == wall_reloads);
    assert(s_discover.tooltip_target == s_discover.cards[6]);

    test_display_count = 3;
    finish_display_refresh(s_window);
    assert(IsWindowEnabled(s_navigation.rail[CATEGORY_MONITORS]));
    show_page(PAGE_MONITORS);
    assert(!s_discover.tooltip_target);
    SendMessageW(s_monitors.share_button, BM_CLICK, 0, 0);
    click_and_finish(s_save);
    SendMessageW(s_monitors.current[2], BM_CLICK, 0, 0);
    SendMessageW(s_navigation.rail[CATEGORY_DISCOVER], BM_CLICK, 0, 0);
    SendMessageW(s_discover.cards[1], BM_CLICK, 0, 0);
    click_and_finish(s_discover.wallpaper);
    SendMessageW(s_navigation.rail[CATEGORY_MONITORS], BM_CLICK, 0, 0);
    SendMessageW(s_monitors.current[1], BM_CLICK, 0, 0);
    show_page(PAGE_DISCOVER);
    open_discover_entry(7);
    assert(monitor_profiles_read(ini, &monitors) && !monitor_profile_find(&monitors, L"fixture:left"));
    monitor_profiles_free(&monitors);
    SendMessageW(s_discover.weather_buttons[WEATHER_MAP_ZOOM_IN], BM_CLICK, 0, 0);
    click_and_finish(s_discover.weather_set);
    assert(monitor_profiles_read(ini, &monitors) && !monitors.shared && !monitors.wallpaper_scene);
    left = monitor_profile_find(&monitors, L"fixture:left");
    assert(left && left->wallpaper_scene == ID_DISCOVER_WORLD_WEATHER);
    WCHAR left_section[MONITOR_SECTION_LENGTH];
    monitor_profile_section(left->number, left_section, FALSE);
    assert(weather_camera_read(ini, left_section).zoom == 1.5);
    select_monitor(0);
    assert(weather_map_camera(s_discover.weather_map, &picked) && picked.zoom == 1);
    SendMessageW(s_discover.weather_buttons[WEATHER_MAP_ZOOM_IN], BM_CLICK, 0, 0);
    SendMessageW(s_discover.weather_buttons[WEATHER_MAP_ZOOM_IN], BM_CLICK, 0, 0);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    show_page(PAGE_SCREEN);
    SendMessageW(s_mouse_interactions, BM_CLICK, 0, 0);
    assert(IsWindowEnabled(s_save));
    click_and_finish(s_save);
    assert(!IsWindowEnabled(s_save));
    show_page(PAGE_DISCOVER);
    open_discover_entry(7);
    assert(weather_map_camera(s_discover.weather_map, &picked) && picked.zoom == 2.25);
    select_monitor(1);
    assert(weather_map_camera(s_discover.weather_map, &picked) && picked.zoom == 1.5);
    monitor_profiles_free(&monitors);
    SendMessageW(s_discover.weather_buttons[WEATHER_MAP_ZOOM_IN], BM_CLICK, 0, 0);
    SendMessageW(s_discover.weather_map, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(s_discover.weather_layer, CB_SETCURSEL, WEATHER_TEMPERATURE_WIND, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_WEATHER_LAYER, CBN_SELCHANGE), (LPARAM)s_discover.weather_layer);
    assert(weather_map_camera(s_discover.weather_map, &picked));
    click_and_finish(s_discover.weather_set);
    WeatherCamera updated_weather = weather_camera_read(ini, left_section);
    assert(updated_weather.zoom == 2.25 && updated_weather.layer == WEATHER_TEMPERATURE_WIND &&
           updated_weather.longitude != 0 && fabs(updated_weather.longitude - picked.longitude) < 0.001);
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    open_discover_entry(7);
    assert(weather_map_camera(s_discover.weather_map, &picked));
    assert(picked.zoom == updated_weather.zoom && picked.longitude == updated_weather.longitude &&
           picked.latitude == updated_weather.latitude && picked.layer == updated_weather.layer);
    show_page(PAGE_INTERACTION);
    assert(s_navigation.page == PAGE_INTERACTION && !IsWindowVisible(s_discover.weather_map));
    SendMessageW(s_ground_trace_permanent, BM_CLICK, 0, 0);
    assert(GetPrivateProfileIntW(left_section, L"wallpaper_scene", 0, ini) == ID_DISCOVER_WORLD_WEATHER);
    SendMessageW(s_navigation.rail[CATEGORY_MONITORS], BM_CLICK, 0, 0);
    SendMessageW(s_monitors.current[2], BM_CLICK, 0, 0);
    click_and_finish(s_save);
    assert(monitor_profiles_read(ini, &monitors) && !monitors.shared);
    left = monitor_profile_find(&monitors, L"fixture:left");
    const MonitorProfile *portrait = monitor_profile_find(&monitors, L"fixture:portrait");
    assert(left && left->wallpaper_scene == ID_DISCOVER_WORLD_WEATHER &&
           portrait && portrait->wallpaper_scene == IDR_DISCOVER_HANOI);
    monitor_profiles_free(&monitors);
    SendMessageW(s_monitors.current[1], BM_CLICK, 0, 0);
    assert(DeleteFileW(map_cache));
    const WCHAR *wind_caches[] = { L"world-wind.cache", L"world-wind-direction.cache" };
    for (size_t i = 0; i < ARRAYSIZE(wind_caches); i++) {
        assert(swprintf(map_cache, ARRAYSIZE(map_cache), L"%ls\\%ls", directory, wind_caches[i]) > 0);
        assert(DeleteFileW(map_cache));
    }
    assert(swprintf(map_cache, ARRAYSIZE(map_cache), L"%ls\\world-stations.cache", directory) > 0);
    assert(DeleteFileW(map_cache));
    show_page(PAGE_DISCOVER);
    show_discover_controls(TRUE);
    SendMessageW(s_discover.cards[1], BM_CLICK, 0, 0);
    click_and_finish(s_discover.wallpaper);
    assert(monitor_profiles_read(ini, &monitors) && !monitors.shared && !monitors.wallpaper_scene);
    left = monitor_profile_find(&monitors, L"fixture:left");
    laptop = monitor_profile_find(&monitors, L"fixture:laptop");
    assert(left && left->wallpaper_scene == discover_wallpaper_id(0) && left->enabled == 1);
    assert(laptop && !laptop->wallpaper_scene);
    monitor_profiles_free(&monitors);
    show_page(PAGE_MONITORS);
    set_control_value(setting_index(L"fire_width"), 2);
    set_wallpaper_draft(ID_DISCOVER_LEGACY_ALCHEMY);
    test_alchemy_success = FALSE;
    click_and_finish(s_save);
    assert(s_alchemy.start && s_alchemy.save_draft && !IsWindowEnabled(s_save));
    SendMessageW(s_window, WM_TIMER, ALCHEMY_START_TIMER, 0);
    finish_writes();
    assert(!s_alchemy.start && IsWindowEnabled(s_save));
    assert(monitor_profiles_read(ini, &monitors));
    left = monitor_profile_find(&monitors, L"fixture:left");
    assert(left && left->wallpaper_scene == IDR_DISCOVER_HANOI);
    monitor_profiles_free(&monitors);
    test_alchemy_success = TRUE;
    click_and_finish(s_save);
    SendMessageW(s_window, WM_TIMER, ALCHEMY_START_TIMER, 0);
    finish_writes();
    assert(monitor_profiles_read(ini, &monitors));
    left = monitor_profile_find(&monitors, L"fixture:left");
    assert(left && left->wallpaper_scene == ID_DISCOVER_LEGACY_ALCHEMY);
    monitor_profiles_free(&monitors);
    settings_ui_close();
    settings_ui_show(NULL, ini, reload, write_startup, FALSE, write_saver, FALSE, NULL, NULL);
    show_page(PAGE_DISCOVER);
    check_accessible_name(s_discover.cards[4], L"Ant Trails");
    assert(IsWindowVisible(s_discover.cards[9]));
    check_accessible_name(s_discover.cards[9], L"Deep Sea");
    SendMessageW(s_discover.cards[9], BM_CLICK, 0, 0);
    assert(s_discover.detail && s_discover.entry == 8 && !IsWindowVisible(s_discover.cards[9]));
    SendMessageW(s_discover.back, BM_CLICK, 0, 0);
    assert(!s_discover.detail && IsWindowVisible(s_discover.cards[9]));
    SendMessageW(s_discover.cards[10], BM_CLICK, 0, 0);
    finish_background(BOUQUET_TIMER);
    assert(preview_hash(s_preview.variant) == edited_bouquet);
    unsigned stored_rings = GetPrivateProfileIntW(L"discover.hanoi", L"rings", 0, ini);
    open_discover_entry(0);
    int pending_rings = stored_rings == 3 ? 4 : 3;
    SendMessageW(s_discover.sliders[0], TBM_SETPOS, TRUE, pending_rings - 3);
    SendMessageW(s_window, WM_HSCROLL, MAKEWPARAM(TB_ENDTRACK, 0), (LPARAM)s_discover.sliders[0]);
    open_discover_entry(bouquet);
    assert(s_monitors.selected < s_monitors.active_count);
    WCHAR bouquet_display[ARRAYSIZE(s_monitors.rows[0].display.identity)];
    wcscpy(bouquet_display, s_monitors.rows[s_monitors.selected].display.identity);
    base = s_discover.choices[DISCOVER_BOUQUET_BASE];
    SendMessageW(base, CB_SETCURSEL, 2, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_DISCOVER_OPTION + DISCOVER_BOUQUET_BASE, CBN_SELCHANGE), (LPARAM)base);
    click_and_finish(s_discover.wallpaper);
    assert(monitor_profiles_read(ini, &monitors) && !monitors.shared);
    const MonitorProfile *bouquet_profile = monitor_profile_find(&monitors, bouquet_display);
    assert(bouquet_profile && bouquet_profile->wallpaper_scene == IDR_DISCOVER_BOUQUET);
    monitor_profiles_free(&monitors);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"base", 0, ini) == 2);
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"rings", 0, ini) == stored_rings);
    assert(s_discover.drafts.entries[0].edited.values[0] == pending_rings && IsWindowEnabled(s_save));
    SendMessageW(s_discover.new_bouquet, BM_CLICK, 0, 0);
    assert(SendMessageW(base, CB_GETCURSEL, 0, 0) == 2);
    SendMessageW(base, CB_SETCURSEL, 1, 0);
    SendMessageW(s_window, WM_COMMAND, MAKEWPARAM(ID_DISCOVER_OPTION + DISCOVER_BOUQUET_BASE, CBN_SELCHANGE), (LPARAM)base);
    click_and_finish(s_discover.restore);
    assert(monitor_profiles_read(ini, &monitors) && !monitors.shared);
    bouquet_profile = monitor_profile_find(&monitors, bouquet_display);
    assert(!bouquet_profile || !bouquet_profile->wallpaper_scene);
    monitor_profiles_free(&monitors);
    SendMessageW(s_cancel, BM_CLICK, 0, 0);
    assert(!s_window && GetPrivateProfileIntW(L"discover.bouquet", L"seed", 0, ini) == new_seed);
    assert(GetPrivateProfileIntW(L"discover.bouquet", L"base", 0, ini) == 2);
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"rings", 0, ini) == stored_rings);
    WCHAR fresh[MAX_PATH];
    assert(swprintf(fresh, ARRAYSIZE(fresh), L"%ls\\fresh.ini", directory) > 0);
    check_fresh_library(fresh);
    check_preview_cycles(fresh);
    check_library(ini);
    check_delayed_startup(ini);
    check_pending_writes(ini);
    check_registration_queue(ini);
    check_wallpaper_actions(ini);
    check_screen_layout(ini);
    test_display_count = 0;
    assert(DeleteFileW(hanoi_ini) && DeleteFileW(fractals_ini) && RemoveDirectoryW(discover_dir));
    WCHAR weather_cache[MAX_PATH];
    assert(swprintf(weather_cache, ARRAYSIZE(weather_cache), L"%ls\\weather.cache", directory) > 0);
    assert(DeleteFileW(weather_cache));
    assert(DeleteFileW(ini));
    assert(DeleteFileW(profile));
    assert(DeleteFileW(invalid));
    assert(RemoveDirectoryW(directory));
    puts("Native settings, monitor selection, presets, wallpaper library, scoped actions, search, save, and cancel passed");
    return 0;
}
