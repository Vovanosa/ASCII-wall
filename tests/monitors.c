#include <assert.h>
#include <stdio.h>
#include <windows.h>
#include "../src/host/monitors.h"

static HWND shell_manager;
static size_t display_count = 2;
static DesktopDisplay fixture[] = {
    { .bounds = {0, 0, 800, 600}, .work = {0, 0, 800, 560},
      .primary = TRUE, .name = L"Primary", .identity = L"fixture:primary" },
    { .bounds = {-640, -200, 0, 600}, .work = {-640, -200, 0, 600},
      .name = L"Portrait", .identity = L"fixture:portrait" }
};

static BOOL fixture_displays(DesktopDisplays *displays);
static HWND fixture_find_window(const WCHAR *name, const WCHAR *title);
static UINT fixture_dpi(HWND window);
#define desktop_displays_read fixture_displays
#define FindWindowW fixture_find_window
#define GetDpiForWindow fixture_dpi
#define wWinMain asciiwall_entry
#include "../src/host/main.c"
#undef desktop_displays_read
#undef FindWindowW
#undef GetDpiForWindow
#undef wWinMain

#include "lua.h"

static BOOL fixture_displays(DesktopDisplays *displays) {
    displays->count = display_count;
    displays->items = malloc(display_count * sizeof *displays->items);
    if (!displays->items) return FALSE;
    memcpy(displays->items, fixture, display_count * sizeof *displays->items);
    return TRUE;
}

static HWND fixture_find_window(const WCHAR *name, const WCHAR *title) {
    assert(!wcscmp(name, L"Progman") && !title);
    return shell_manager;
}

static UINT fixture_dpi(HWND window) {
    RECT bounds;
    assert(GetWindowRect(window, &bounds));
    WCHAR name[64];
    if (GetClassNameW(window, name, ARRAYSIZE(name)) && !wcscmp(name, CLS_WALL) &&
        (GetWindowLongPtrW(window, GWL_STYLE) & WS_POPUP)) {
        assert(bounds.right - bounds.left == 1 && bounds.bottom - bounds.top == 1);
    }
    return bounds.left < 0 ? 144 : 96;
}

static void register_class(const WCHAR *name, WNDPROC proc, UINT style) {
    WNDCLASSW definition = { .lpfnWndProc = proc, .lpszClassName = name,
        .hInstance = GetModuleHandleW(NULL), .style = style };
    assert(RegisterClassW(&definition));
}

static HWND make_window(const WCHAR *name, HWND parent, RECT bounds) {
    HWND window = CreateWindowExW(0, name, L"", WS_VISIBLE | (parent ? WS_CHILD : WS_POPUP),
        bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
        parent, NULL, GetModuleHandleW(NULL), NULL);
    assert(window);
    return window;
}

static void assert_placement(WallpaperView *view, HWND parent, RECT expected) {
    RECT bounds;
    assert(view && view->window && IsWindowVisible(view->window));
    assert(GetParent(view->window) == parent && GetWindowRect(view->window, &bounds));
    assert(EqualRect(&bounds, &expected));
}

static double scene_marker(WallpaperView *view) {
    lua_getglobal(view->runtime.lua, "marker");
    double marker = lua_tonumber(view->runtime.lua, -1);
    lua_pop(view->runtime.lua, 1);
    return marker;
}

static void reload_saved_ini(void) {
    g.ini_time = (FILETIME){0};
    check_reload();
}

int wmain(void) {
    WCHAR name[64], temporary[MAX_PATH], config[MAX_PATH];
    swprintf(name, ARRAYSIZE(name), L"AsciiWallMonitorCheck-%lu", GetCurrentProcessId());
    HDESK original = GetThreadDesktop(GetCurrentThreadId());
    HDESK desktop = CreateDesktopW(name, NULL, NULL, 0, GENERIC_ALL, NULL);
    assert(desktop && SetThreadDesktop(desktop));
    assert(GetTempPathW(ARRAYSIZE(temporary), temporary));
    assert(GetTempFileNameW(temporary, L"awt", 0, config));
    assert(DeleteFileW(config) && CreateDirectoryW(config, NULL));
    assert(join_path(g.ini, ARRAYSIZE(g.ini), config, L"settings.ini"));
    assert(GetTempFileNameW(config, L"awl", 0, g.scene));
    FILE *source = _wfopen(g.scene, L"wb");
    assert(source);
    fputs("function init() marker = scene_value('marker', 0) end\n"
          "function update(t, dt, input) update_ran = true; put(0, 0, 'X', 0xffffff) end\n", source);
    assert(!fclose(source));
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"17", g.ini));
    assert(WritePrivateProfileStringW(L"engine", L"scene", g.scene, g.ini));
    assert(WritePrivateProfileStringW(L"engine", L"mouse_interactions", L"0", g.ini));
    g.scene_time = file_time(g.scene);

    register_class(L"Progman", DefWindowProcW, 0);
    register_class(L"SHELLDLL_DefView", DefWindowProcW, 0);
    register_class(L"WorkerW", DefWindowProcW, 0);
    register_class(L"AsciiWallFixture", DefWindowProcW, 0);
    register_class(CLS_WALL, wall_proc, CS_OWNDC);
    RECT desktop_bounds = {-640, -200, 900, 650};
    shell_manager = make_window(L"Progman", NULL, desktop_bounds);
    HWND icons = make_window(L"SHELLDLL_DefView", shell_manager, (RECT){0, 0, 1, 1});
    g.ctl = make_window(L"AsciiWallFixture", NULL, (RECT){5, 5, 6, 6});
    ShowWindow(g.ctl, SW_HIDE);
    g.enabled = TRUE;
    g.fps = g.fps_battery = 15;
    g.frame_timer = CreateWaitableTimerW(NULL, FALSE, NULL);
    assert(g.frame_timer && QueryPerformanceFrequency(&g.qpf));
    QueryPerformanceCounter(&g.t0);

    HWND cover = make_window(L"AsciiWallFixture", NULL, fixture[0].work);
    sync_wallpaper();
    configure_live_conditions(FALSE, TRUE);
    WallpaperView *primary = g.views;
    assert_placement(primary, shell_manager, fixture[0].bounds);
    assert(!primary->next && primary->covered && !g.running && scene_marker(primary) == 17);
    lua_getglobal(primary->runtime.lua, "update_ran");
    assert(lua_toboolean(primary->runtime.lua, -1));
    lua_pop(primary->runtime.lua, 1);
    DestroyWindow(cover);
    update_coverage();
    assert(primary->running && primary->renderer.full_redraw);
    assert(IsWindow(icons) && GetWindow(primary->window, GW_HWNDPREV) == icons);

    lua_State *primary_lua = primary->runtime.lua;
    MonitorProfile profile = { .number = 1, .enabled = 1, .identity = L"fixture:portrait" };
    assert(monitor_profile_write(g.ini, &profile));
    assert(WritePrivateProfileStringW(L"monitors", L"shared", L"0", g.ini));
    assert(WritePrivateProfileStringW(L"monitor.1.scene", L"marker", L"29", g.ini));
    reload_saved_ini();
    WallpaperView *portrait = primary->next;
    assert_placement(portrait, shell_manager, fixture[1].bounds);
    assert(portrait->runtime.lua != primary->runtime.lua);
    assert(primary->runtime.lua == primary_lua);
    assert(scene_marker(primary) == 17 && scene_marker(portrait) == 29);
    tick();
    assert(primary->renderer.back && portrait->renderer.back);
    assert(portrait->renderer.cell_height > primary->renderer.cell_height);
    route_mouse_input((POINT){-630, -190}, TRUE, WM_LBUTTONDOWN, 0);
    assert(portrait->mouse.frame.inside && portrait->mouse.frame.left_down);
    assert(!primary->mouse.frame.inside);
    route_mouse_input((POINT){-600, -160}, TRUE, WM_LBUTTONUP, 0);
    assert(portrait->mouse.frame.released && !portrait->mouse.frame.left_down);
    assert(portrait->mouse.frame.drag_x > portrait->mouse.frame.press_x);
    route_mouse_input((POINT){-590, -150}, TRUE, WM_MOUSEMOVE, 0);
    assert(portrait->mouse.frame.drag_x < portrait->mouse.frame.x);
    route_mouse_input((POINT){-590, -150}, TRUE, WM_MOUSEWHEEL, WHEEL_DELTA / 2);
    route_mouse_input((POINT){-590, -150}, TRUE, WM_MOUSEWHEEL, WHEEL_DELTA);
    route_mouse_input((POINT){-590, -150}, FALSE, WM_MOUSEWHEEL, WHEEL_DELTA);
    route_mouse_input((POINT){0, 0}, TRUE, WM_MOUSEMOVE, 0);
    assert(!portrait->mouse.frame.inside && !portrait->mouse.frame.left_down);
    assert(primary->mouse.frame.inside && !primary->mouse.frame.left_down && !primary->mouse.frame.moved);
    assert(portrait->mouse.frame.wheel == 1.5 && primary->mouse.frame.wheel == 0);
    route_mouse_input((POINT){0, 0}, TRUE, WM_MOUSEWHEEL, -WHEEL_DELTA);
    assert(primary->mouse.frame.wheel == -1 && portrait->mouse.frame.wheel == 1.5);
    tick();
    assert(primary->mouse.frame.wheel == 0 && portrait->mouse.frame.wheel == 0);
    cover = make_window(L"AsciiWallFixture", NULL, fixture[0].work);
    update_coverage();
    assert(primary->covered && !primary->running && !portrait->covered && portrait->running);
    DestroyWindow(cover);
    update_coverage();
    assert(primary->running && portrait->running);

    HWND primary_window = primary->window;
    lua_State *portrait_lua = portrait->runtime.lua;
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"18", g.ini));
    reload_saved_ini();
    assert(scene_marker(primary) == 18 && primary->runtime.lua != primary_lua);
    assert(scene_marker(portrait) == 29 && portrait->runtime.lua == portrait_lua);
    primary_lua = primary->runtime.lua;
    assert(WritePrivateProfileStringW(L"monitor.1.scene", L"marker", L"30", g.ini));
    reload_saved_ini();
    assert(scene_marker(portrait) == 30 && portrait->runtime.lua != portrait_lua);
    assert(primary->runtime.lua == primary_lua && primary->window == primary_window);
    portrait_lua = portrait->runtime.lua;
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"18.0", g.ini));
    assert(WritePrivateProfileStringW(L"engine", L"fps", L"12", g.ini));
    reload_saved_ini();
    assert(primary->runtime.lua == primary_lua && portrait->runtime.lua == portrait_lua);

    profile.enabled = 0;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(!primary->next && primary->runtime.lua == primary_lua && primary->window == primary_window);
    profile.enabled = 1;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    portrait = primary->next;
    assert(portrait && scene_marker(portrait) == 30 && primary->runtime.lua == primary_lua);

    int default_height = portrait->renderer.cell_height, default_columns = portrait->renderer.cols;
    int primary_height = primary->renderer.cell_height;
    profile.symbol_size = 8;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(portrait->renderer.cell_height < default_height && portrait->renderer.cols > default_columns);
    assert(primary->runtime.lua == primary_lua && primary->renderer.cell_height == primary_height);

    assert(WritePrivateProfileStringW(L"monitors", L"shared", L"1", g.ini));
    reload_saved_ini();
    assert(primary->runtime.lua == primary_lua);
    assert(scene_marker(primary) == 18 && scene_marker(portrait) == 18);
    assert(portrait->renderer.cell_height < default_height);
    primary_lua = primary->runtime.lua;
    profile.symbol_size = 0;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(portrait->renderer.cell_height == default_height && portrait->renderer.cols == default_columns);
    assert(primary->runtime.lua == primary_lua);
    portrait_lua = portrait->runtime.lua;
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"19", g.ini));
    reload_saved_ini();
    assert(primary->runtime.lua != primary_lua && portrait->runtime.lua != portrait_lua);
    assert(scene_marker(primary) == 19 && scene_marker(portrait) == 19);
    assert(WritePrivateProfileStringW(L"monitors", L"shared", L"0", g.ini));
    display_count = 1;
    HWND old_portrait = portrait->window;
    sync_wallpaper();
    assert(!primary->next && !IsWindow(old_portrait));
    display_count = 2;

    // Replace the layered shell fixture with a classic WorkerW behind the icon host.
    DestroyWindow(icons);
    HWND worker = make_window(L"WorkerW", NULL, desktop_bounds);
    HWND icon_host = make_window(L"WorkerW", NULL, desktop_bounds);
    make_window(L"SHELLDLL_DefView", icon_host, (RECT){0, 0, 1, 1});
    close_wall(primary);
    sync_wallpaper();
    configure_live_conditions(TRUE, FALSE);
    assert_placement(primary, worker, fixture[0].bounds);
    assert_placement(primary->next, worker, fixture[1].bounds);
    assert(scene_marker(primary->next) == 30);

    primary_lua = primary->runtime.lua;
    portrait_lua = primary->next->runtime.lua;
    g.scene_time = (FILETIME){0};
    check_reload();
    assert(primary->runtime.lua != primary_lua && primary->next->runtime.lua != portrait_lua);

    portrait = primary->next;
    primary_lua = primary->runtime.lua;
    HWND portrait_window = portrait->window;
    profile.wallpaper_scene = discover_wallpaper_id(0);
    assert(profile.wallpaper_scene && monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(portrait->wallpaper_scene == profile.wallpaper_scene && portrait->runtime.running && portrait->running);
    assert(portrait->window == portrait_window && primary->runtime.lua == primary_lua);
    POINT edge = {portrait->display.work.left, portrait->display.work.bottom - 1};
    route_mouse_input(edge, TRUE, WM_LBUTTONDOWN, 0);
    assert(portrait->mouse.frame.inside && portrait->mouse.frame.pressed);
    edge.x += 8;
    route_mouse_input(edge, TRUE, WM_LBUTTONUP, 0);
    assert(portrait->mouse.frame.released && portrait->mouse.frame.drag_x > portrait->mouse.frame.press_x);
    assert(!primary->mouse.frame.pressed);
    const SceneInput input = {0};
    scene_frame(&portrait->runtime, 0.9, 0.9, &input, FALSE);
    portrait_lua = portrait->runtime.lua;
    WCHAR discover_dir[MAX_PATH], hanoi_ini[MAX_PATH];
    assert(join_path(discover_dir, ARRAYSIZE(discover_dir), config, L"Discover"));
    assert(CreateDirectoryW(discover_dir, NULL));
    assert(join_path(hanoi_ini, ARRAYSIZE(hanoi_ini), discover_dir, L"hanoi.ini"));
    assert(WritePrivateProfileStringW(L"options", L"speed", L"500", hanoi_ini));
    check_reload();
    double speed;
    assert(discover_read_value(&portrait->discover_preferences, L"speed", &speed) && speed == 500);
    assert(portrait->runtime.lua == portrait_lua && portrait->window == portrait_window);
    assert(primary->runtime.lua == primary_lua);

    profile.wallpaper_scene = discover_wallpaper_id(1);
    assert(profile.wallpaper_scene && monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(portrait->wallpaper_scene == profile.wallpaper_scene && portrait->runtime.running);
    assert(portrait->window == portrait_window && primary->runtime.lua == primary_lua);
    portrait_lua = portrait->runtime.lua;
    scene_frame(&portrait->runtime, 1, 1, &input, FALSE);
    assert(discover_save_option(g.ini, 1, 1, 200));
    check_reload();
    scene_frame(&portrait->runtime, 2, 1, &input, FALSE);
    assert(discover_read_value(&portrait->discover_preferences, L"speed", &speed) && speed == 200);
    assert(portrait->runtime.running && portrait->runtime.lua == portrait_lua && portrait->window == portrait_window);
    assert(primary->runtime.lua == primary_lua);
    WCHAR fractals_ini[MAX_PATH];
    assert(join_path(fractals_ini, ARRAYSIZE(fractals_ini), discover_dir, L"fractals.ini"));

    profile.wallpaper_scene = 0;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(!portrait->wallpaper_scene && scene_marker(portrait) == 30);
    assert(primary->runtime.lua == primary_lua);
    assert(DeleteFileW(hanoi_ini) && DeleteFileW(fractals_ini) && RemoveDirectoryW(discover_dir));

    g.enabled = FALSE;
    sync_wallpaper();
    assert(!g.views && !g.running);
    CloseHandle(g.frame_timer);
    DestroyWindow(g.ctl);
    DestroyWindow(shell_manager);
    DestroyWindow(icon_host);
    DestroyWindow(worker);
    assert(DeleteFileW(g.ini) && DeleteFileW(g.scene) && RemoveDirectoryW(config));
    assert(SetThreadDesktop(original) && CloseDesktop(desktop));
    puts("Wallpaper checks passed for selective reloads, Discover playback and live speed, display coverage, and reconnect");
    return 0;
}
