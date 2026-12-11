#include <assert.h>
#include "../src/discover/weather_data.h"
#include <stdio.h>
#include <windows.h>
#include "../src/host/monitors.h"
#include "../src/settings/settings_data.h"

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

static int fail_world_generation(lua_State *lua) {
    lua_pushliteral(lua, "fixture terrain generation failed");
    return lua_error(lua);
}

static void reload_saved_ini(void) {
    g.ini_time = (FILETIME){0};
    check_reload();
}

static void check_overlay_rendering(void) {
    CellRenderer renderer = { .style = { .font_name = L"Consolas", .font_size = 20 } };
    RECT bounds = {0, 0, 40, 40};
    assert(!renderer_resize(&renderer, (RenderTarget){ .bounds = bounds, .work_area = bounds, .dpi = 96 }));
    int width = renderer.cell_width, height = renderer.cell_height;
    COLORREF base_pixels[1024];
    assert(width * height <= ARRAYSIZE(base_pixels));

    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP image = CreateCompatibleBitmap(screen, width, height);
    assert(screen && dc && image);
    HGDIOBJ old_bitmap = SelectObject(dc, image);
    HGDIOBJ old_font = SelectObject(dc, renderer.font);
    assert(old_bitmap && old_font);
    COLORREF leaf = RGB(60, 170, 80), water = RGB(30, 60, 80);
    renderer_clear(&renderer, water);
    renderer_put(&renderer, 0, 0, L'\u2592', leaf, water);
    renderer_present(&renderer, dc);
    assert(!renderer.overlays);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) base_pixels[y * width + x] = GetPixel(dc, x, y);

    assert(renderer_overlay(&renderer, 0, 0, L'X', RGB(240, 200, 30)));
    renderer_present(&renderer, dc);
    BOOL base_visible = FALSE, overlay_visible = FALSE;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            COLORREF base = base_pixels[y * width + x], current = GetPixel(dc, x, y);
            if (base != water && base == current) base_visible = TRUE;
            if (base != current) overlay_visible = TRUE;
        }
    }
    assert(base_visible && overlay_visible);

    // An ordinary write clears the overlay even if the base glyph and colors match.
    renderer_put(&renderer, 0, 0, L'\u2592', leaf, water);
    renderer_present(&renderer, dc);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) assert(GetPixel(dc, x, y) == base_pixels[y * width + x]);

    SelectObject(dc, old_font);
    SelectObject(dc, old_bitmap);
    DeleteObject(image);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    renderer_destroy(&renderer);
}

static void check_tile_rendering(void) {
    CellRenderer renderer = {0};
    SceneRuntime scene = {.renderer = &renderer};
    RECT bounds = {0, 0, 96, 48};
    RenderTarget target = {.bounds = bounds, .work_area = bounds, .dpi = 96};
    const char tile_scene[] =
        "function init() assert(begin_tile_grid(2, 0)); "
        "assert(tile_colors({0xff0000, (1 << 24) | 0x00ff00}, 2)) end "
        "function update() assert(tile_colors({(1 << 24) | 0x0000ff}, 1)) end";
    assert(scene_load_source(&scene, tile_scene, sizeof tile_scene - 1, target));
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP image = CreateCompatibleBitmap(screen, bounds.right, bounds.bottom);
    assert(screen && dc && image);
    HGDIOBJ old_bitmap = SelectObject(dc, image);
    assert(old_bitmap);

    int tile_width = 2 * renderer.cell_width;
    renderer_present(&renderer, dc);
    assert(GetPixel(dc, 0, 0) == RGB(255, 0, 0));
    assert(GetPixel(dc, tile_width - 1, 0) == RGB(63, 0, 0));
    assert(GetPixel(dc, 0, renderer.cell_height - 1) == RGB(63, 0, 0));
    assert(GetPixel(dc, tile_width - 1, renderer.cell_height - 1) == RGB(0, 0, 0));
    assert(GetPixel(dc, tile_width, 0) == RGB(0, 255, 0));
    const SceneInput input = {0};
    scene_frame(&scene, 0.1, 0.1, &input, FALSE);
    renderer_present(&renderer, dc);
    assert(GetPixel(dc, tile_width, 0) == RGB(0, 0, 255));
    assert(GetPixel(dc, 0, 0) == RGB(255, 0, 0));

    const char text_scene[] = "background=0x203040; function init() clear() end; function update() end";
    assert(renderer_overlay(&renderer, 0, 0, L'X', RGB(255, 255, 255)));
    assert(scene_load_source(&scene, text_scene, sizeof text_scene - 1, target));
    assert(!renderer.tiles && !renderer.overlays && SelectObject(dc, renderer.font));
    renderer_present(&renderer, dc);
    assert(GetPixel(dc, 0, 0) == RGB(0x20, 0x30, 0x40));

    const char terrain_scene[] =
        "local mesh = string.rep(string.pack('<fI4', 5, 0x206030), 128 * 144); "
        "local terrain = terrain_raster(96, 48, -64, -40, 128, 144, mesh); "
        "local wet = {}; for z = -40, 246, 2 do for x = -64, -1 do "
        "wet[(x << 32) | (z & 0xffffffff)] = 1 end end; "
        "function update() terrain_draw(terrain, 0.3, 0, wet, string.pack('<I4', 0x2868a0)) end";
    assert(scene_load_source(&scene, terrain_scene, sizeof terrain_scene - 1, target));
    scene_frame(&scene, 0, 0, &input, FALSE);
    assert(scene.running && renderer.raster);
    renderer_present(&renderer, dc);
    int wet_pixels = 0, land_pixels = 0;
    for (int y = 0; y < bounds.bottom; ++y) {
        for (int x = 0; x < bounds.right; ++x) {
            COLORREF color = GetPixel(dc, x, y);
            if (color == RGB(0x28, 0x68, 0xa0)) ++wet_pixels;
            else if (color == RGB(0x20, 0x60, 0x30)) ++land_pixels;
            else assert(0 && "terrain blended land and water at the shoreline");
        }
    }
    assert(wet_pixels && land_pixels);

    scene_close(&scene);
    SelectObject(dc, old_bitmap);
    DeleteDC(dc);
    DeleteObject(image);
    ReleaseDC(NULL, screen);
    renderer_destroy(&renderer);
}

int wmain(int argc, WCHAR **argv) {
    int alchemy_worker = legacy_visualizer_worker(argc, argv);
    if (alchemy_worker >= 0) return alchemy_worker;
    WCHAR name[64], temporary[MAX_PATH], config[MAX_PATH];
    swprintf(name, ARRAYSIZE(name), L"AsciiWallMonitorCheck-%lu", GetCurrentProcessId());
    HDESK original = GetThreadDesktop(GetCurrentThreadId());
    HDESK desktop = CreateDesktopW(name, NULL, NULL, 0, GENERIC_ALL, NULL);
    assert(desktop && SetThreadDesktop(desktop));
    check_overlay_rendering();
    check_tile_rendering();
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
    DiscoverDrafts discover_drafts = {0};
    DiscoverPreferenceDraft *fractal_draft = &discover_drafts.entries[1];
    fractal_draft->loaded = TRUE;
    fractal_draft->saved = fractal_draft->edited = portrait->discover_preferences;
    fractal_draft->edited.values[1] = 200;
    SettingsDraft settings;
    SettingsChoices choices = settings_read_draft(g.ini, &settings);
    settings_remember_draft(&settings, choices);
    assert(settings_save_monitor_drafts(g.ini, &settings, choices, NULL, 0, -1, -1, NULL, &discover_drafts));
    check_reload();
    scene_frame(&portrait->runtime, 2, 1, &input, FALSE);
    assert(discover_read_value(&portrait->discover_preferences, L"speed", &speed) && speed == 200);
    assert(portrait->runtime.running && portrait->runtime.lua == portrait_lua && portrait->window == portrait_window);
    assert(primary->runtime.lua == primary_lua);

    for (size_t entry = 2; entry <= 3; entry++) {
        profile.wallpaper_scene = discover_wallpaper_id(entry);
        assert(profile.wallpaper_scene && monitor_profile_write(g.ini, &profile));
        reload_saved_ini();
        assert(portrait->wallpaper_scene == profile.wallpaper_scene && portrait->runtime.running);
        assert(portrait->window == portrait_window && primary->runtime.lua == primary_lua);
        POINT feed = {portrait->display.work.left + 60, portrait->display.work.top + 60};
        route_mouse_input(feed, TRUE, WM_LBUTTONDOWN, 0);
        scene_frame(&portrait->runtime, 0.125, 0.125, &portrait->mouse.frame, TRUE);
        portrait->mouse.frame.pressed = FALSE;
        feed.x += 120;
        route_mouse_input(feed, TRUE, WM_MOUSEMOVE, 0);
        scene_frame(&portrait->runtime, 0.25, 0.125, &portrait->mouse.frame, TRUE);
        route_mouse_input(feed, TRUE, WM_LBUTTONUP, 0);
        scene_frame(&portrait->runtime, 0.375, 0.125, &portrait->mouse.frame, TRUE);
        assert(portrait->runtime.running && !portrait->runtime.error[0]);
    }

    profile.wallpaper_scene = IDR_DISCOVER_DEEP_SEA;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(portrait->wallpaper_scene == IDR_DISCOVER_DEEP_SEA && portrait->runtime.running);
    assert(portrait->window == portrait_window && primary->runtime.lua == primary_lua);
    scene_frame(&portrait->runtime, 0, 0, &input, FALSE);
    scene_frame(&portrait->runtime, 1, 1.0 / 15, &input, FALSE);
    assert(portrait->runtime.running && !portrait->runtime.error[0]);
    assert(portrait->renderer.glow && !primary->renderer.glow);
    assert(!portrait->renderer.raster && !portrait->renderer.tiles && !portrait->renderer.overlays);
    {
        HDC screen = GetDC(NULL);
        HDC dc = CreateCompatibleDC(screen);
        HBITMAP image = CreateCompatibleBitmap(screen, portrait->renderer.target_width,
                                              portrait->renderer.target_height);
        assert(screen && dc && image && SelectObject(dc, image) && SelectObject(dc, portrait->renderer.font));
        renderer_present(&portrait->renderer, dc);
        assert(!portrait->renderer.full_redraw);
        const COLORREF marker = RGB(255, 0, 127);
        COLORREF corner = GetPixel(dc, 2, 2);
        assert(SetPixelV(dc, 2, 2, marker));
        scene_frame(&portrait->runtime, 1.0 + 1.0 / 15, 1.0 / 15, &input, FALSE);
        renderer_present(&portrait->renderer, dc);
        assert(GetPixel(dc, 2, 2) == marker);
        assert(SetPixelV(dc, 2, 2, corner));

        HDC reference = CreateCompatibleDC(screen);
        HBITMAP full = CreateCompatibleBitmap(screen, portrait->renderer.target_width,
                                             portrait->renderer.target_height);
        assert(reference && full && SelectObject(reference, full));
        portrait->renderer.full_redraw = TRUE;
        renderer_present(&portrait->renderer, reference);
        for (int y = 0; y < portrait->renderer.target_height; y += 7) {
            for (int x = 0; x < portrait->renderer.target_width; x += 7)
                assert(GetPixel(dc, x, y) == GetPixel(reference, x, y));
        }
        DeleteDC(reference);
        DeleteObject(full);
        DeleteDC(dc);
        DeleteObject(image);
        ReleaseDC(NULL, screen);
    }

    portrait_lua = portrait->runtime.lua;
    assert(WritePrivateProfileStringW(L"discover.deep_sea", L"drift_direction", L"1", g.ini));
    reload_saved_ini();
    double drift, density;
    assert(discover_read_value(&portrait->discover_preferences, L"vertical_drift", &drift) && drift == 25);
    assert(WritePrivateProfileStringW(L"discover.deep_sea", L"vertical_drift", L"-50", g.ini));
    assert(WritePrivateProfileStringW(L"discover.deep_sea", L"horizontal_drift", L"-25", g.ini));
    assert(WritePrivateProfileStringW(L"discover.deep_sea", L"plankton_density", L"300", g.ini));
    reload_saved_ini();
    assert(portrait->runtime.lua == portrait_lua && portrait->window == portrait_window);
    assert(discover_read_value(&portrait->discover_preferences, L"horizontal_drift", &drift) && drift == -25);
    assert(discover_read_value(&portrait->discover_preferences, L"vertical_drift", &drift) && drift == -50);
    assert(discover_read_value(&portrait->discover_preferences, L"plankton_density", &density) && density == 300);
    scene_frame(&portrait->runtime, 2, 1.0 / 15, &input, FALSE);
    assert(portrait->runtime.running && !portrait->runtime.error[0]);

    profile.wallpaper_scene = IDR_DISCOVER_WORLD;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(portrait->wallpaper_scene == IDR_DISCOVER_WORLD && world_awaiting_first_frame(portrait));
    assert(!portrait->renderer.glow);
    assert(portrait->window == portrait_window && primary->runtime.lua == primary_lua && !primary->renderer.raster);
    portrait_lua = portrait->runtime.lua;
    assert(world_creating(portrait->display.identity) && !world_creating(primary->display.identity));
    for (int i = 0; i < 600 && world_creating(NULL); i++)
        scene_frame(&portrait->runtime, (i + 1) / 15.0, 1.0 / 15, &input, FALSE);
    assert(portrait->runtime.lua == portrait_lua && portrait->runtime.running && portrait->renderer.raster);
    assert(!world_creating(NULL));
    double generation;
    assert(discover_read_value(&portrait->discover_preferences, L"world_generation", &generation) && generation == 0);
    discover_new_world();
    assert(world_creating(NULL));
    scene_frame(&portrait->runtime, 0.1, 0.03, &input, FALSE);
    assert(discover_read_value(&portrait->discover_preferences, L"world_generation", &generation) && generation > 0);
    assert(portrait->runtime.lua == portrait_lua && portrait->runtime.running && portrait->renderer.raster);
    assert(primary->runtime.lua == primary_lua && portrait->window == portrait_window);

    lua_pushcfunction(portrait_lua, fail_world_generation);
    lua_setglobal(portrait_lua, "terrain_clock");
    lua_pushboolean(primary_lua, FALSE);
    lua_setglobal(primary_lua, "update_ran");
    tick();
    assert(!portrait->runtime.lua && !portrait->runtime.running &&
           strstr(portrait->runtime.error, "fixture terrain generation failed"));
    assert(!world_creating(NULL) && primary->runtime.running && primary->runtime.lua == primary_lua);
    lua_getglobal(primary_lua, "update_ran");
    assert(lua_toboolean(primary_lua, -1) && !primary->runtime.error[0]);
    lua_pop(primary_lua, 1);
    tick();
    assert(!portrait->runtime.lua);
    discover_new_world();
    assert(world_creating(portrait->display.identity));
    tick();
    assert(portrait->runtime.lua && portrait->runtime.running && !portrait->runtime.error[0]);
    for (int i = 0; i < 600 && world_creating(NULL); i++)
        scene_frame(&portrait->runtime, (i + 1) / 15.0, 1.0 / 15, &input, FALSE);
    assert(portrait->renderer.raster && !world_creating(NULL) && primary->runtime.lua == primary_lua);
    generation = (double)discover_world_generation();

    profile.wallpaper_scene = 206; /* ID saved by the removed visualizer. */
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(!portrait->wallpaper_scene && !portrait->renderer.raster && !g.audio && scene_marker(portrait) == 30);
    assert(primary->runtime.lua == primary_lua);
    assert(!world_creating(NULL));

    profile.wallpaper_scene = IDR_DISCOVER_WORLD;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(world_awaiting_first_frame(portrait) && world_creating(NULL));
    for (int i = 0; i < 600 && world_creating(NULL); i++)
        scene_frame(&portrait->runtime, (i + 1) / 15.0, 1.0 / 15, &input, FALSE);
    assert(portrait->runtime.running && portrait->renderer.raster && !world_creating(NULL));
    assert(portrait->runtime.terrain_generation == generation && primary->runtime.lua == primary_lua);

    profile.wallpaper_scene = ID_DISCOVER_LEGACY_ALCHEMY;
    assert(monitor_profile_write(g.ini, &profile));
    LegacyVisualizer *prepared = NULL;
    LegacyVisualizerStart *start = legacy_visualizer_start(640, 800);
    assert(start);
    ULONGLONG deadline = GetTickCount64() + 4000;
    while (!legacy_visualizer_poll_start(&start, &prepared) && GetTickCount64() < deadline) Sleep(10);
    assert(!start);
    if (prepared) apply_prepared_alchemy(prepared);
    else reload_saved_ini();
    assert(portrait->wallpaper_scene == ID_DISCOVER_LEGACY_ALCHEMY);
    BOOL alchemy_available = portrait->legacy != NULL;
    if (alchemy_available) {
        assert(!prepared || portrait->legacy == prepared);
        assert(!portrait->renderer.back && !portrait->runtime.lua);
        assert(g.audio && g.legacy_audio);
        tick();
        portrait->covered = TRUE;
        set_running(FALSE);
        assert(!g.audio && primary->running);
        portrait->covered = FALSE;
        set_running(FALSE);
        assert(g.audio && g.legacy_audio && portrait->running);
    } else {
        assert(!g.audio && scene_marker(portrait) == 30);
    }
    assert(primary->runtime.lua == primary_lua);

    profile.wallpaper_scene = 0;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(!portrait->wallpaper_scene && !portrait->legacy && !g.audio && scene_marker(portrait) == 30);
    assert(primary->runtime.lua == primary_lua);
    assert(DeleteFileW(hanoi_ini) && RemoveDirectoryW(discover_dir));

    static WeatherGrid weather_grid;
    uint64_t ticks = weather_now();
    weather_grid.valid_time = weather_grid_target_time(ticks);
    weather_grid_save(&weather_grid, config, WEATHER_TEMPERATURE);
    weather_grid_save(&weather_grid, config, WEATHER_WIND_SPEED);
    static WeatherDirections directions;
    directions.valid_time = weather_grid.valid_time;
    weather_directions_save(&directions, config);
    static WeatherObservations observations;
    observations.checked_time = ticks;
    observations.count = 1;
    observations.stations[0] = (WeatherStation){ (uint32_t)(ticks / 600000000ULL), 4769, 2635, 200 };
    weather_observations_save(&observations, config);
    WeatherCamera camera = { 26.251, 47.636, 28.5, WEATHER_WIND_SPEED }, displayed;
    profile.wallpaper_scene = ID_DISCOVER_WORLD_WEATHER;
    assert(monitor_profile_write(g.ini, &profile) && weather_camera_write(g.ini, L"monitor.1", camera));
    reload_saved_ini();
    assert(portrait->weather_map_active && weather_map_camera(portrait->window, &displayed));
    assert(displayed.zoom == camera.zoom && displayed.latitude == camera.latitude &&
           displayed.longitude == camera.longitude && displayed.layer == WEATHER_WIND_SPEED);
    /* Older settings used the third slot for gusts. Keep the saved framing. */
    assert(WritePrivateProfileStringW(L"monitor.1", L"weather_view", L"26251 47636 28500 2", g.ini));
    reload_saved_ini();
    assert(weather_map_camera(portrait->window, &displayed) && displayed.zoom == camera.zoom &&
           displayed.latitude == camera.latitude && displayed.longitude == camera.longitude &&
           displayed.layer == WEATHER_TEMPERATURE_WIND);
    assert(!portrait->running && !portrait->runtime.lua && !portrait->renderer.back &&
           primary->running && primary->runtime.lua == primary_lua);
    HWND map_window = portrait->window;
    camera.longitude += 1;
    camera.layer = WEATHER_TEMPERATURE;
    assert(weather_camera_write(g.ini, L"monitor.1", camera));
    reload_saved_ini();
    assert(portrait->window == map_window && weather_map_camera(map_window, &displayed) &&
           displayed.longitude == camera.longitude && displayed.layer == WEATHER_TEMPERATURE);
    WCHAR weather_id[12];
    swprintf(weather_id, ARRAYSIZE(weather_id), L"%u", ID_DISCOVER_WORLD_WEATHER);
    assert(WritePrivateProfileStringW(L"monitors", L"shared", L"1", g.ini));
    assert(WritePrivateProfileStringW(L"monitors", L"wallpaper_scene", weather_id, g.ini));
    camera.layer = WEATHER_TEMPERATURE_WIND;
    assert(weather_camera_write(g.ini, L"monitors", camera));
    reload_saved_ini();
    assert(primary->weather_map_active && portrait->weather_map_active && !g.running);
    assert(weather_map_camera(primary->window, &displayed) && displayed.longitude == camera.longitude &&
           displayed.layer == WEATHER_TEMPERATURE_WIND);
    assert(weather_map_camera(portrait->window, &displayed) && displayed.longitude == camera.longitude &&
           displayed.layer == WEATHER_TEMPERATURE_WIND);
    assert(WritePrivateProfileStringW(L"monitors", L"wallpaper_scene", L"0", g.ini));
    reload_saved_ini();
    assert(!primary->weather_map_active && !portrait->weather_map_active &&
           primary->runtime.lua && portrait->runtime.lua && g.running);
    WCHAR map_cache[MAX_PATH];
    assert(join_path(map_cache, ARRAYSIZE(map_cache), config, L"world-temperature.cache") && DeleteFileW(map_cache));
    assert(join_path(map_cache, ARRAYSIZE(map_cache), config, L"world-wind.cache") && DeleteFileW(map_cache));
    assert(join_path(map_cache, ARRAYSIZE(map_cache), config, L"world-wind-direction.cache") && DeleteFileW(map_cache));
    assert(join_path(map_cache, ARRAYSIZE(map_cache), config, L"world-stations.cache") && DeleteFileW(map_cache));

    if (alchemy_available) {
        WCHAR wallpaper_id[12];
        swprintf(wallpaper_id, ARRAYSIZE(wallpaper_id), L"%u", ID_DISCOVER_LEGACY_ALCHEMY);
        assert(WritePrivateProfileStringW(L"monitors", L"shared", L"1", g.ini));
        assert(WritePrivateProfileStringW(L"monitors", L"wallpaper_scene", wallpaper_id, g.ini));
        reload_saved_ini();
        assert(g.alchemy && g.alchemy_views == 2 && primary->legacy == g.alchemy && portrait->legacy == g.alchemy);
        tick();
    }

    g.enabled = FALSE;
    sync_wallpaper();
    assert(!g.views && !g.running && !g.alchemy && !g.alchemy_views);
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
