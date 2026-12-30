#include <assert.h>
#include "../src/discover/weather_data.h"
#include <stdio.h>
#include <windows.h>
#include <imm.h>
#include "../src/host/monitors.h"
#include "../src/settings/settings_data.h"
#include "../src/host/scene_runtime.h"
#include "../src/discover/discover.h"

static HANDLE loading, allow_load;
static LONG load_attempts;
static DWORD host_thread;
static HANDLE plot_started, allow_plot, reading_displays, allow_displays;
static LONG plots, wall_overlays;
static LONG fail_next_pack, pack_attempts;
static int wind_bands;

BOOL fail_wall_pack(void) {
    InterlockedIncrement(&pack_attempts);
    return InterlockedExchange(&fail_next_pack, FALSE);
}

void observe_wind_band(void) {
    wind_bands++;
}

static int wall_frames;
static WeatherCamera wall_camera;

void observe_plot(void) {
    assert(GetCurrentThreadId() != host_thread);
    InterlockedIncrement(&plots);
    if (plot_started) {
        SetEvent(plot_started);
        assert(WaitForSingleObject(allow_plot, 5000) == WAIT_OBJECT_0);
    }
}

void observe_wall_overlays(void) {
    InterlockedIncrement(&wall_overlays);
}

void observe_wall_frame(WeatherCamera camera) {
    wall_frames++;
    wall_camera = camera;
}

static void await_wall_frame(HWND window, int previous) {
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (wall_frames == previous) {
        assert(GetTickCount64() < deadline);
        MSG message;
        if (PeekMessageW(&message, window, WM_APP, 0xBFFF, PM_REMOVE)) {
            DispatchMessageW(&message);
            UpdateWindow(window);
        }
        Sleep(1);
    }
}

static BOOL fixture_scene_load(SceneRuntime *runtime, const WCHAR *path, RenderTarget target) {
    if (loading) {
        assert(GetCurrentThreadId() != host_thread);
        InterlockedIncrement(&load_attempts);
        SetEvent(loading);
        assert(WaitForSingleObject(allow_load, 5000) == WAIT_OBJECT_0);
    }
    return scene_load(runtime, path, target);
}
#include "ui_resources.h"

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
static SENDASYNCPROC shell_callback;
static ULONG_PTR shell_token;
static int shell_requests;
static BOOL defer_shell;

static BOOL fixture_shell_request(HWND h, UINT m, WPARAM w, LPARAM l, SENDASYNCPROC callback, ULONG_PTR token) {
    assert(h == shell_manager && m == 0x052C && w == 0xD && l == 1);
    ++shell_requests;
    shell_callback = callback;
    shell_token = token;
    if (!defer_shell) callback(h, m, token, 0);
    return TRUE;
}

#define SendMessageCallbackW fixture_shell_request
#define FindWindowW fixture_find_window
#define GetDpiForWindow fixture_dpi
static HANDLE worker_started, resume_worker;
static void hold_worker(void) {
    if (!worker_started) return;
    assert(GetCurrentThreadId() != host_thread);
    SetEvent(worker_started);
    assert(WaitForSingleObject(resume_worker, 5000) == WAIT_OBJECT_0);
}

static BOOL fixture_discover_load(SceneRuntime *scene, size_t entry, RenderTarget target) {
    hold_worker();
    return discover_load(scene, entry, target);
}

static BOOL fixture_cache(const WCHAR *ini, const LiveWeatherSnapshot *snapshot, volatile LONG *revision, LONG expected) {
    hold_worker();
    return live_weather_publish_cache(ini, snapshot, revision, expected);
}

#define live_weather_publish_cache fixture_cache
#define discover_load fixture_discover_load
#define scene_load fixture_scene_load
#define wWinMain asciiwall_entry
#include "../src/host/main.c"
#undef desktop_displays_read
#undef FindWindowW
#undef GetDpiForWindow
#undef wWinMain
#undef scene_load
#undef discover_load
#undef live_weather_publish_cache

#include "lua.h"
#include <math.h>

static double hanoi_move_elapsed(lua_State *lua) {
    int top = lua_gettop(lua);
    lua_getglobal(lua, "update");
    for (int i = 1; ; ++i) {
        const char *name = lua_getupvalue(lua, -1, i);
        assert(name);
        if (!strcmp(name, "puzzle")) break;
        lua_pop(lua, 1);
    }
    lua_getfield(lua, -1, "phase");
    assert(lua_isstring(lua, -1) && !strcmp(lua_tostring(lua, -1), "move"));
    lua_getfield(lua, -2, "elapsed");
    assert(lua_isnumber(lua, -1));
    double elapsed = lua_tonumber(lua, -1);
    lua_settop(lua, top);
    return elapsed;
}

static BOOL fixture_displays(DesktopDisplays *displays) {
    if (reading_displays) {
        assert(GetCurrentThreadId() != host_thread);
        SetEvent(reading_displays);
        assert(WaitForSingleObject(allow_displays, 5000) == WAIT_OBJECT_0);
    }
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

static UINT portrait_dpi = 144;
static UINT fixture_dpi(HWND window) {
    RECT bounds;
    assert(GetWindowRect(window, &bounds));
    WCHAR name[64];
    if (GetClassNameW(window, name, ARRAYSIZE(name)) && !wcscmp(name, CLS_WALL) &&
        (GetWindowLongPtrW(window, GWL_STYLE) & WS_POPUP)) {
        assert(bounds.right - bounds.left == 1 && bounds.bottom - bounds.top == 1);
    }
    return bounds.left < 0 ? portrait_dpi : 96;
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

static int mark_bouquet_closed(lua_State *lua) {
    BOOL *closed = lua_touserdata(lua, lua_upvalueindex(1));
    *closed = TRUE;
    return 0;
}

static void watch_bouquet_close(SceneRuntime *scene, BOOL *closed) {
    lua_State *lua = scene->lua;
    lua_newuserdatauv(lua, 1, 0);
    lua_newtable(lua);
    lua_pushlightuserdata(lua, closed);
    lua_pushcclosure(lua, mark_bouquet_closed, 1);
    lua_setfield(lua, -2, "__gc");
    lua_setmetatable(lua, -2);
    lua_setfield(lua, LUA_REGISTRYINDEX, "fixture_bouquet_lifetime");
}

static void finish_reads(void) {
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (g.reload) {
        MSG msg;
        assert(GetTickCount64() < deadline);
        if (PeekMessageW(&msg, g.ctl, WM_RELOAD_READY, WM_RELOAD_READY, PM_REMOVE))
            ctl_proc(g.ctl, msg.message, msg.wParam, msg.lParam);
        else MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_POSTMESSAGE);
    }
}

static void finish_scenes(void) {
    finish_reads();
    ULONGLONG deadline = GetTickCount64() + 5000;
    for (;;) {
        WallpaperView *pending = g.views;
        while (pending && !pending->preparing) pending = pending->next;
        if (!pending) return;
        MSG message;
        assert(GetTickCount64() < deadline);
        if (PeekMessageW(&message, g.ctl, WM_SCENE_READY, WM_SCENE_READY, PM_REMOVE))
            ctl_proc(g.ctl, message.message, message.wParam, message.lParam);
        else MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_POSTMESSAGE);
    }
}

static void reload_saved_ini(void) {
    g.ini_revision = (BY_HANDLE_FILE_INFORMATION){0};
    check_reload();
    finish_scenes();
}

static void check_offline_edits(WallpaperView *view, const WCHAR *config) {
    // Use the fixture's Lua marker at the bundled path to exercise Live Conditions.
    WCHAR original[MAX_PATH], scenes[MAX_PATH], bundled[MAX_PATH];
    wcscpy(original, g.scene);
    wcscpy(g.dir, config);
    assert(join_path(scenes, MAX_PATH, config, L"scenes") && CreateDirectoryW(scenes, NULL));
    assert(join_path(bundled, MAX_PATH, scenes, L"campfire.lua") && CopyFileW(original, bundled, TRUE));
    assert(WritePrivateProfileStringW(L"engine", L"scene", bundled, g.ini));
    reload_saved_ini();
    LiveWeatherConfig live = {.enabled = TRUE, .follow = LIVE_CLOUDS, .city = {.id = 17, .name = L"Test"}};
    assert(live_weather_write(g.ini, &live));
    reload_saved_ini();
    assert(view->pending_weather && scene_marker(view) == 17);
    for (unsigned attempt = 1; attempt <= 2; ++attempt) {
        // A signalled handle simulates a completed failed request without network access.
        g.weather_request.city = live.city;
        g.weather_request.success = FALSE;
        g.weather_request.worker = CreateEventW(NULL, TRUE, TRUE, NULL);
        assert(g.weather_request.worker);
        weather_tick();
        assert(!g.weather_request.worker && g.weather_retry == attempt);
        if (attempt == 1) {
            assert(WritePrivateProfileStringW(L"scene", L"marker", L"42", g.ini));
            reload_saved_ini();
        }
        assert(scene_marker(view) == 42 && !view->runtime.live.follow);
    }
    time_t now = time(NULL);
    g.weather_snapshot = (LiveWeatherSnapshot){.city_id = 99, .fetched = now, .cloud_cover = 70};
    update_live_scene(view, now);
    assert(!view->runtime.live.follow && !view->preparing);
    g.weather_snapshot.city_id = live.city.id;
    update_live_scene(view, now);
    finish_scenes();
    assert(view->runtime.live.cloud_coverage == 0.7 && scene_marker(view) == 42);
    assert(WritePrivateProfileStringW(L"live_conditions", NULL, NULL, g.ini));
    assert(WritePrivateProfileStringW(L"engine", L"scene", original, g.ini));
    reload_saved_ini();
    g.dir[0] = 0;
    g.weather_snapshot = (LiveWeatherSnapshot){0};
    assert(DeleteFileW(bundled) && RemoveDirectoryW(scenes));
}

static void check_same_time_replacement(WallpaperView *view, const WCHAR *config) {
    // Replace before the read starts. The in-flight revision tests cannot catch this.
    WCHAR replacement[MAX_PATH];
    BY_HANDLE_FILE_INFORMATION before, after;
    assert(read_settings_revision(&before) && scene_marker(view) == 42);
    assert(join_path(replacement, MAX_PATH, config, L"replacement.ini"));
    assert(CopyFileW(g.ini, replacement, TRUE));
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"17", replacement));
    HANDLE file = CreateFileW(replacement, FILE_WRITE_ATTRIBUTES, 0, NULL, OPEN_EXISTING, 0, NULL);
    assert(file != INVALID_HANDLE_VALUE && SetFileTime(file, NULL, NULL, &before.ftLastWriteTime));
    CloseHandle(file);
    assert(MoveFileExW(replacement, g.ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH));
    assert(read_settings_revision(&after) && !CompareFileTime(&before.ftLastWriteTime, &after.ftLastWriteTime));
    assert(before.nFileSizeLow == after.nFileSizeLow &&
           (before.nFileIndexLow != after.nFileIndexLow || before.nFileIndexHigh != after.nFileIndexHigh));
    check_reload();
    finish_scenes();
    assert(scene_marker(view) == 17);
    lua_State *unchanged = view->runtime.lua;
    check_reload();
    finish_scenes();
    assert(view->runtime.lua == unchanged);
}

static void check_weather_to_lua_resize(WallpaperView *primary, WallpaperView *portrait) {
    // Hold publication until both original frames are ready, then change each
    // display independently while Weather still owns the windows.
    g.ini_revision = (BY_HANDLE_FILE_INFORMATION){0};
    check_reload();
    finish_reads();
    ULONGLONG deadline = GetTickCount64() + 5000;
    for (WallpaperView *view = g.views; view; view = view->next) {
        ScenePreparation *job = view->preparing;
        assert(view->weather_map_active && job && !job->scene && !job->resizing);
        while (!InterlockedCompareExchange(&job->done, 0, 0)) {
            assert(GetTickCount64() < deadline);
            Sleep(1);
        }
        assert(job->loaded);
    }
    DesktopDisplay smaller = primary->display;
    smaller.bounds.right = smaller.work.right = 720;
    smaller.bounds.bottom = 540;
    smaller.work.bottom = 500;
    resize_wallpaper(primary, smaller, primary->symbol_size);
    portrait_dpi = 192;
    resize_wallpaper(portrait, portrait->display, portrait->symbol_size);
    poll_scenes();
    assert(primary->weather_map_active && primary->preparing);
    assert(portrait->weather_map_active && portrait->preparing);
    finish_scenes();
    assert(primary->renderer.target_width == 720 && primary->renderer.target_height == 540);
    assert(primary->renderer.visible_rows == 500 / primary->renderer.cell_height);
    LOGFONTW font;
    assert(GetObjectW(portrait->renderer.font, sizeof font, &font));
    int size = portrait->symbol_size ? portrait->symbol_size : portrait->renderer.style.font_size;
    assert(font.lfHeight == -2 * size);
    portrait_dpi = 144;
    resize_wallpaper(primary, fixture[0], primary->symbol_size);
    resize_wallpaper(portrait, fixture[1], portrait->symbol_size);
    finish_scenes();
}

static void finish_host_alchemy(void) {
    assert(g.alchemy_start && !g.alchemy);
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (g.alchemy_start) {
        MSG msg;
        assert(GetTickCount64() < deadline);
        if (PeekMessageW(&msg, g.ctl, WM_TIMER, WM_TIMER, PM_REMOVE) && msg.wParam == TM_ALCHEMY)
            ctl_proc(g.ctl, msg.message, msg.wParam, msg.lParam);
        else MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_POSTMESSAGE);
    }
}

static void check_resize_recovery(WallpaperView *view, BOOL reject_font) {
    lua_State *lua = view->runtime.lua;
    RECT bounds = view->display.bounds;
    // Fail either before Lua sees the new grid or after the first frame is built.
    view->display.bounds.right = bounds.left + (reject_font ? 320 : 0);
    prepare_view(view, TRUE);
    view->display.bounds = bounds;
    ScenePreparation *job = view->preparing;
    assert(job && job->resizing && !view->runtime.lua);
    if (reject_font) {
        ULONGLONG deadline = GetTickCount64() + 5000;
        while (!InterlockedCompareExchange(&job->done, 0, 0)) {
            assert(GetTickCount64() < deadline);
            Sleep(1);
        }
        assert(job->loaded && job->renderer.cols != view->renderer.cols);
        assert(DeleteObject(job->renderer.font));
        job->renderer.font = NULL;
    }
    finish_scenes();
    assert(strstr(view->runtime.error, reject_font ? "select scene font" : "grid dimensions"));
    assert(view->runtime.lua == lua && view->runtime.running);
    lua_getglobal(lua, "COLS");
    assert(lua_tointeger(lua, -1) == view->renderer.cols);
    lua_pop(lua, 1);
    view->runtime.error[0] = 0;
    lua_pushboolean(lua, FALSE);
    lua_setglobal(lua, "update_ran");
    tick();
    lua_getglobal(lua, "update_ran");
    assert(lua_toboolean(lua, -1) && view->runtime.running);
    lua_pop(lua, 1);
}

static void check_deferred_reload(WallpaperView *primary) {
    // Saving must return to the message pump before replacing the current scene.
    lua_State *original = primary->runtime.lua;
    g.ini_revision = (BY_HANDLE_FILE_INFORMATION){0};
    schedule_file_reload();
    loading = CreateEventW(NULL, TRUE, FALSE, NULL);
    allow_load = CreateEventW(NULL, TRUE, FALSE, NULL);
    host_thread = GetCurrentThreadId();
    assert(loading && allow_load);
    check_reload();
    schedule_file_reload();
    // A queued notification for the same replacement cannot restart Apply.
    ctl_proc(g.ctl, WM_TIMER, TM_RELOAD, 0);
    assert(g.reload && !g.reload_again && !primary->preparing && scene_marker(primary) == 17);
    finish_reads();
    assert(primary->preparing && WaitForSingleObject(loading, 3000) == WAIT_OBJECT_0);
    // A weather poll during a blocked load must not cause a second Lua initialization.
    LONG attempts = load_attempts;
    update_live_scene(primary, 1000);
    // Exercise the real host handler while the replacement cannot finish.
    assert(PostMessageW(g.ctl, WM_SETTINGS_MOVING, TRUE, 0));
    MSG msg;
    assert(GetMessageW(&msg, g.ctl, WM_SETTINGS_MOVING, WM_SETTINGS_MOVING) > 0);
    ctl_proc(g.ctl, msg.message, msg.wParam, msg.lParam);
    assert(g.settings_moving && scene_marker(primary) == 17);
    ctl_proc(g.ctl, WM_SETTINGS_MOVING, FALSE, 0);
    SetEvent(allow_load);
    finish_scenes();
    assert(load_attempts == attempts);
    assert(scene_marker(primary) == 18 && primary->runtime.lua != original);
    // A real change during preparation still replaces the stale first frame.
    ResetEvent(loading);
    ResetEvent(allow_load);
    request_scene(primary);
    assert(WaitForSingleObject(loading, 3000) == WAIT_OBJECT_0);
    primary->weather = (LiveWeatherConfig){ .enabled = TRUE, .follow = LIVE_CLOUDS, .city.id = 17 };
    g.weather_snapshot = (LiveWeatherSnapshot){ .city_id = 17, .fetched = 999, .cloud_cover = 70 };
    update_live_scene(primary, 1000);
    SetEvent(allow_load);
    finish_scenes();
    assert(load_attempts == attempts + 2 && primary->runtime.live.cloud_coverage == 0.7);
    primary->weather = (LiveWeatherConfig){0};
    g.weather_snapshot = (LiveWeatherSnapshot){0};
    primary->runtime.live = (LiveSceneValues){0};
    CloseHandle(allow_load);
    CloseHandle(loading);
    loading = allow_load = NULL;
}

static void check_mouse_registration(BOOL enabled) {
    g.mouse_interactions = enabled;
    update_mouse_registration();
    // Verify Windows actually delivers background input to the controller.
    RAWINPUTDEVICE devices[8];
    UINT count = ARRAYSIZE(devices);
    UINT found = GetRegisteredRawInputDevices(devices, &count, sizeof devices[0]);
    assert(found != (UINT)-1);
    BOOL registered = FALSE;
    for (UINT i = 0; i < found; i++)
        if (devices[i].usUsagePage == 1 && devices[i].usUsage == 2) {
            assert(devices[i].hwndTarget == g.ctl && devices[i].dwFlags == RIDEV_INPUTSINK);
            registered = TRUE;
        }
    assert(registered == enabled);
}

static DWORD WINAPI release_settings_reader(void *reader) {
    Sleep(45);
    return CloseHandle(reader) ? 0 : 1;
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

static void check_bouquet_pixels(void) {
    size_t entry = discover_wallpaper_entry(IDR_DISCOVER_BOUQUET), count;
    const DiscoverOption *options = discover_options(entry, &count);
    DiscoverPreferences preferences = { .entry = entry };
    for (size_t i = 0; i < count; i++) {
        const WCHAR *key = options[i].key;
        if (!wcscmp(key, L"stems") || !wcscmp(key, L"sway_speed") ||
            !wcscmp(key, L"tulips") || !wcscmp(key, L"roses"))
            preferences.values[i] = options[i].max;
        else preferences.values[i] = options[i].default_value;
    }

    // Load the same geometry and camera with the portable Lua rasterizer as the reference.
    HMODULE module = GetModuleHandleW(NULL);
    HRSRC info = FindResourceW(module, MAKEINTRESOURCEW(IDR_DISCOVER_BOUQUET), RT_RCDATA);
    const char *code = info ? LockResource(LoadResource(module, info)) : NULL;
    size_t length = info ? SizeofResource(module, info) : 0;
    const char prefix[] = "bouquet_mesh, bouquet_frame, bouquet_project, bouquet_draw = nil, nil, nil, nil\n";
    size_t reference_length = length + sizeof prefix - 1;
    char *reference = malloc(reference_length);
    assert(code && length && reference);
    memcpy(reference, prefix, sizeof prefix - 1);
    memcpy(reference + sizeof prefix - 1, code, length);

    enum { WIDTH = 371, HEIGHT = 487 };
    RECT bounds = {0, 0, WIDTH, HEIGHT}, work = {0, 0, WIDTH, HEIGHT - 12};
    RenderTarget target = { .bounds = bounds, .work_area = work, .dpi = 96, .symbol_size = 8 };
    CellRenderer renderers[2] = {0};
    SceneRuntime scenes[2] = {
        {.renderer = &renderers[0], .read_value = discover_read_value, .value_context = &preferences},
        {.renderer = &renderers[1], .read_value = discover_read_value, .value_context = &preferences}
    };
    assert(scene_load_source(&scenes[0], reference, reference_length, target));
    free(reference);
    assert(discover_load(&scenes[1], entry, target));
    BITMAPINFO dib = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = WIDTH,
        .biHeight = -HEIGHT, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB }};
    HDC dcs[2];
    HBITMAP bitmaps[2];
    void *pixels[2];
    for (size_t i = 0; i < ARRAYSIZE(scenes); i++) {
        dcs[i] = CreateCompatibleDC(NULL);
        bitmaps[i] = CreateDIBSection(NULL, &dib, DIB_RGB_COLORS, &pixels[i], NULL, 0);
        assert(dcs[i] && bitmaps[i] && SelectObject(dcs[i], bitmaps[i]) && SelectObject(dcs[i], renderers[i].font));
    }
    for (int frame = 0; frame < 56; frame++) {
        preferences.values[DISCOVER_BOUQUET_BASE] = min(frame / 16, 2);
        SceneInput input = { .inside = TRUE, .left_down = frame < 32, .pressed = frame == 0,
            .released = frame == 32, .press_x = 15, .press_y = 20,
            .drag_x = 15 + frame, .drag_y = 20 - frame * 0.9,
            .wheel = frame == 9 ? 4 : frame == 31 ? -7 : 0 };
        for (size_t i = 0; i < ARRAYSIZE(scenes); i++) {
            if (frame == 48 || frame == 52) {
                target.dpi = frame == 48 ? 192 : 96;
                target.symbol_size = frame == 48 ? 32 : 8;
                assert(SelectObject(dcs[i], GetStockObject(SYSTEM_FONT)));
                assert(scene_resize_renderer(&scenes[i], target) && SelectObject(dcs[i], renderers[i].font));
                scene_refresh_grid(&scenes[i]);
            }
            scene_frame(&scenes[i], frame / 60.0, 1.0 / 60, &input, TRUE);
            assert(scenes[i].running);
            if (frame == 26) renderers[i].full_redraw = TRUE;
            renderer_present(&renderers[i], dcs[i]);
        }
        assert(GdiFlush());
        const DWORD *expected = pixels[0], *actual = pixels[1];
        for (size_t i = 0; i < WIDTH * HEIGHT; i++)
            assert((expected[i] & 0xffffff) == (actual[i] & 0xffffff));
        if (frame >= 48 && frame < 52) assert(!renderers[1].cell_paint);
    }
    assert(!renderers[0].cell_paint);
    if (GetDeviceCaps(dcs[1], BITSPIXEL) == 32) assert(renderers[1].cell_paint);
    for (size_t i = 0; i < ARRAYSIZE(scenes); i++) {
        scene_close(&scenes[i]);
        assert(!renderers[i].cell_paint);
        DeleteDC(dcs[i]);
        DeleteObject(bitmaps[i]);
        renderer_destroy(&renderers[i]);
    }
}

static void check_settings_move(WallpaperView *primary) {
    // Simulate the native move loop, which only dispatches messages, never the frame handle.
    WNDPROC old_proc = (WNDPROC)SetWindowLongPtrW(g.ctl, GWLP_WNDPROC, (LONG_PTR)ctl_proc);
    assert(old_proc && settings_ui_init(GetModuleHandleW(NULL)));
    HWND settings = settings_ui_show(g.ctl, g.ini, NULL, NULL, FALSE, NULL, FALSE, NULL, NULL);
    assert(settings);
    SendMessageW(settings, WM_ENTERSIZEMOVE, 0, 0);
    LARGE_INTEGER before_move = primary->previous_frame;
    ULONGLONG deadline = GetTickCount64() + 1000;
    while (primary->previous_frame.QuadPart == before_move.QuadPart && GetTickCount64() < deadline) {
        MSG timer;
        if (PeekMessageW(&timer, g.ctl, WM_TIMER, WM_TIMER, PM_REMOVE)) {
            if (timer.wParam == TM_MOVING) DispatchMessageW(&timer);
        } else Sleep(5);
    }
    assert(primary->previous_frame.QuadPart > before_move.QuadPart);
    SendMessageW(settings, WM_EXITSIZEMOVE, 0, 0);
    assert(!g.settings_moving && WaitForSingleObject(g.frame_timer, 1000) == WAIT_OBJECT_0);
    // A single wakeup on release can hide a stalled one-shot timer.
    tick();
    assert(WaitForSingleObject(g.frame_timer, 1000) == WAIT_OBJECT_0);
    settings_ui_close();
    SetWindowLongPtrW(g.ctl, GWLP_WNDPROC, (LONG_PTR)old_proc);
    set_running(TRUE);
}

static void await_map_preview(HWND map) {
    MSG message;
    ULONGLONG deadline = GetTickCount64() + 3000;
    while (!PeekMessageW(&message, map, WM_APP, 0xBFFF, PM_REMOVE)) {
        assert(GetTickCount64() < deadline);
        Sleep(1);
    }
    DispatchMessageW(&message);
    UpdateWindow(map);
}

static LONG suceava_labels;

void observe_map_city(const char *name, unsigned length, int x, int y) {
    if (length == 7 && !memcmp(name, "Suceava", 7))
        InterlockedExchange(&suceava_labels, x == 219 && y == 125 ? 1 : -1);
}

static int city_menu_count;

unsigned fixture_choose_city(HMENU menu) {
    city_menu_count = GetMenuItemCount(menu);
    return GetMenuItemID(menu, city_menu_count - 1);
}

static void check_city_menu(HWND map) {
    HWND edit = CreateWindowW(L"EDIT", L"Santa Cr", WS_CHILD, 0, 0, 100, 24, map, NULL, NULL, NULL);
    assert(edit);
    city_menu_count = 0;
    weather_map_search(map, edit);
    assert(city_menu_count == 12);
    // The full name must expose even the least prominent Santa Cruz in the bundled list.
    SetWindowTextW(edit, L"Santa Cruz");
    city_menu_count = 0;
    weather_map_search(map, edit);
    assert(city_menu_count == 15);
    WeatherCamera camera;
    assert(weather_map_camera(map, &camera) && camera.latitude == -6.53 && camera.longitude == -38.06);
    DestroyWindow(edit);
}

static void check_centered_city(void) {
    HWND map = CreateWindowW(L"STATIC", L"", WS_POPUP | WS_VISIBLE, 0, 0,
                             WEATHER_MAP_WIDTH, 250, NULL, NULL, NULL, NULL);
    WeatherCamera start = {26.25, 47.63, 16.2, WEATHER_TEMPERATURE}, camera;
    InterlockedExchange(&suceava_labels, 0);
    assert(map && weather_map_open(map, NULL, NULL, g.ini, start));
    await_map_preview(map);
    assert(suceava_labels == 1);
    // Wheel away from the center, then cross the region and population cutoffs.
    POINT cursor = {340, 80};
    assert(ClientToScreen(map, &cursor));
    for (int step = 0; step < 4; step++) {
        InterlockedExchange(&suceava_labels, 0);
        if (!step)
            SendMessageW(map, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), MAKELPARAM(cursor.x, cursor.y));
        else weather_map_command(map, WEATHER_MAP_ZOOM_OUT);
        await_map_preview(map);
        assert(weather_map_camera(map, &camera) && camera.zoom < start.zoom);
        assert(camera.longitude == start.longitude && camera.latitude == start.latitude);
        assert(suceava_labels == 1);
    }
    // At 2.37x the north pole enters the plot. Release the label even though
    // Suceava is still only a few pixels from the newly clamped center.
    InterlockedExchange(&suceava_labels, 0);
    weather_map_command(map, WEATHER_MAP_ZOOM_OUT);
    await_map_preview(map);
    assert(weather_map_camera(map, &camera) && camera.latitude < start.latitude);
    assert(suceava_labels == 0);
    check_city_menu(map);
    DestroyWindow(map);
}

static void check_map_drag(void) {
    HWND map = CreateWindowW(L"STATIC", L"", WS_POPUP | WS_VISIBLE, 0, 0,
                             WEATHER_MAP_WIDTH, 250, NULL, NULL, NULL, NULL);
    plot_started = CreateEventW(NULL, FALSE, FALSE, NULL);
    allow_plot = CreateEventW(NULL, FALSE, FALSE, NULL);
    assert(map && plot_started && allow_plot);
    assert(weather_map_open(map, NULL, NULL, g.ini, (WeatherCamera){90, 0, 3, WEATHER_TEMPERATURE}));
    assert(WaitForSingleObject(plot_started, 3000) == WAIT_OBJECT_0);
    SetEvent(allow_plot);
    await_map_preview(map);
    HDC dc = GetDC(map);
    COLORREF anchor = GetPixel(dc, 100, 100);
    assert(anchor != CLR_INVALID && anchor != GetPixel(dc, 220, 100));
    SendMessageW(map, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(100, 100));
    SendMessageW(map, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(110, 100));
    assert(WaitForSingleObject(plot_started, 3000) == WAIT_OBJECT_0);
    // Outrun the 73 px margin while the renderer is still drawing the first move.
    SendMessageW(map, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(220, 100));
    UpdateWindow(map);
    assert(GetCapture() == map && GetPixel(dc, 220, 100) == anchor);
    SetEvent(allow_plot);
    assert(WaitForSingleObject(plot_started, 3000) == WAIT_OBJECT_0);
    // The intermediate frame must arrive before release, even with another queued.
    MSG message;
    assert(PeekMessageW(&message, map, WM_APP, 0xBFFF, PM_REMOVE));
    DispatchMessageW(&message);
    UpdateWindow(map);
    assert(GetPixel(dc, 220, 100) == anchor);
    SendMessageW(map, WM_LBUTTONUP, 0, MAKELPARAM(220, 100));
    // A taller plot shifts the center down 75 px without changing the map scale.
    assert(SetWindowPos(map, NULL, 0, 0, WEATHER_MAP_WIDTH, 400, SWP_NOMOVE | SWP_NOZORDER));
    UpdateWindow(map);
    assert(GetPixel(dc, 220, 175) == anchor);
    // Zooming twice exceeds the former 1.6x cutoff. The center must stay fixed.
    COLORREF center = GetPixel(dc, 219, 200);
    assert(center != CLR_INVALID && center != GetPixel(dc, 109, 200));
    weather_map_command(map, WEATHER_MAP_ZOOM_IN);
    weather_map_command(map, WEATHER_MAP_ZOOM_IN);
    UpdateWindow(map);
    assert(GetPixel(dc, 219, 200) == center);
    ReleaseDC(map, dc);
    SetEvent(allow_plot);
    await_map_preview(map);
    assert(WaitForSingleObject(plot_started, 3000) == WAIT_OBJECT_0);
    SetEvent(allow_plot);
    await_map_preview(map);
    DestroyWindow(map);
    CloseHandle(allow_plot);
    CloseHandle(plot_started);
    allow_plot = plot_started = NULL;
    plots = 0;
}

int wmain(int argc, WCHAR **argv) {
    int alchemy_worker = legacy_visualizer_worker(argc, argv);
    if (alchemy_worker >= 0) return alchemy_worker;
    WCHAR name[64], temporary[MAX_PATH], config[MAX_PATH];
    swprintf(name, ARRAYSIZE(name), L"AsciiWallMonitorCheck-%lu", GetCurrentProcessId());
    HDESK original = GetThreadDesktop(GetCurrentThreadId());
    HDESK desktop = CreateDesktopW(name, NULL, NULL, 0, GENERIC_ALL, NULL);
    assert(desktop && SetThreadDesktop(desktop));
    // This synchronous fixture has no host message loop. Don't let Windows
    // create ghost windows for the mock shell during long runs.
    DisableProcessWindowsGhosting();
    // This fixture has no text input. Keep asynchronous IME windows and
    // their GDI allocations out of the process-wide scene switch counts.
    assert(ImmDisableIME((DWORD)-1));
    check_overlay_rendering();
    check_tile_rendering();
    check_bouquet_pixels();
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
    /* A pre-existing PROD profile must never seed a DEV profile. */
    WCHAR original_ini[MAX_PATH], prod[MAX_PATH], prod_ini[MAX_PATH];
    wcscpy(original_ini, g.ini);
    wcscpy(g.dir, config);
    assert(join_path(prod, ARRAYSIZE(prod), config, L"AsciiWall") && CreateDirectoryW(prod, NULL));
    assert(join_path(prod_ini, ARRAYSIZE(prod_ini), prod, L"settings.ini"));
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"42", prod_ini));
    assert(initialize_profile(config));
    assert(GetPrivateProfileIntW(L"scene", L"marker", 0, g.ini) == (ASCIIWALL_DEV ? 17 : 42));
    assert(!wcscmp(CLS_CTL, ASCIIWALL_DEV ? L"AsciiWall.Dev.Ctl" : L"AsciiWall.Ctl"));
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"23", g.ini));
    assert(initialize_profile(config) && GetPrivateProfileIntW(L"scene", L"marker", 0, g.ini) == 23);
    if (ASCIIWALL_DEV) {
        assert(GetPrivateProfileIntW(L"scene", L"marker", 0, prod_ini) == 42);
        assert(DeleteFileW(g.ini) && RemoveDirectoryW(g.config_dir));
    }
    assert(DeleteFileW(prod_ini) && RemoveDirectoryW(prod));
    wcscpy(g.ini, original_ini);
    g.dir[0] = g.config_dir[0] = 0;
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
    assert(read_ini(FALSE).fps == 30);
    g.refresh_hz = 144;
    g.fps = 240;
    assert(target_fps() == 144);
    g.refresh_hz = 60;
    g.fps = g.fps_battery = 15;
    g.frame_timer = create_frame_timer();
    assert(g.frame_timer && QueryPerformanceFrequency(&g.qpf));
    QueryPerformanceCounter(&g.t0);

    HWND cover = make_window(L"AsciiWallFixture", NULL, fixture[0].work);
    // A delayed Explorer reply must defer attachment and repeated requests.
    defer_shell = TRUE;
    sync_wallpaper();
    sync_wallpaper();
    assert(shell_requests == 1 && g.views && !g.views->window);
    shell_callback(shell_manager, 0x052C, shell_token, 0);
    defer_shell = FALSE;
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

    check_settings_move(primary);
    check_offline_edits(primary, config);
    check_same_time_replacement(primary, config);
    check_resize_recovery(primary, FALSE);
    check_resize_recovery(primary, TRUE);

    lua_State *primary_lua = primary->runtime.lua;
    MonitorProfile profile = { .number = 1, .enabled = 1, .identity = L"fixture:portrait" };
    assert(monitor_profile_write(g.ini, &profile));
    assert(WritePrivateProfileStringW(L"monitors", L"shared", L"0", g.ini));
    assert(WritePrivateProfileStringW(L"monitor.1.scene", L"marker", L"29", g.ini));
    reload_saved_ini();
    WallpaperView *portrait = primary->next;
    assert_placement(portrait, shell_manager, fixture[1].bounds);
    assert(shell_requests == 1); // The second display reused the validated parent.
    assert(portrait->runtime.lua != primary->runtime.lua);
    assert(primary->runtime.lua == primary_lua);
    assert(scene_marker(primary) == 17 && scene_marker(portrait) == 29);
    tick();
    assert(primary->renderer.back && portrait->renderer.back);
    assert(portrait->renderer.cell_height > primary->renderer.cell_height);
    check_mouse_registration(TRUE);
    route_raw_mouse(&(RAWMOUSE){ .usButtonFlags = RI_MOUSE_LEFT_BUTTON_DOWN }, (POINT){-630, -190}, TRUE);
    assert(portrait->mouse.frame.inside && portrait->mouse.frame.left_down);
    assert(!primary->mouse.frame.inside);
    route_raw_mouse(&(RAWMOUSE){ .usButtonFlags = RI_MOUSE_LEFT_BUTTON_UP }, (POINT){-600, -160}, TRUE);
    assert(portrait->mouse.frame.released && !portrait->mouse.frame.left_down);
    assert(portrait->mouse.frame.drag_x > portrait->mouse.frame.press_x);
    route_raw_mouse(&(RAWMOUSE){ .lLastX = 10 }, (POINT){-590, -150}, TRUE);
    assert(portrait->mouse.frame.drag_x < portrait->mouse.frame.x);
    route_mouse_input((POINT){-590, -150}, TRUE, WM_MOUSEWHEEL, WHEEL_DELTA / 2);
    route_mouse_input((POINT){-590, -150}, TRUE, WM_MOUSEWHEEL, WHEEL_DELTA);
    route_mouse_input((POINT){-590, -150}, FALSE, WM_MOUSEWHEEL, WHEEL_DELTA);
    route_mouse_input((POINT){0, 0}, TRUE, WM_MOUSEMOVE, 0);
    assert(!portrait->mouse.frame.inside && !portrait->mouse.frame.left_down);
    assert(primary->mouse.frame.inside && !primary->mouse.frame.left_down && !primary->mouse.frame.moved);
    assert(portrait->mouse.frame.wheel == 1.5 && primary->mouse.frame.wheel == 0);
    route_raw_mouse(&(RAWMOUSE){ .usButtonFlags = RI_MOUSE_WHEEL, .usButtonData = (USHORT)-WHEEL_DELTA },
                    (POINT){0, 0}, TRUE);
    assert(primary->mouse.frame.wheel == -1 && portrait->mouse.frame.wheel == 1.5);
    tick();
    assert(primary->mouse.frame.wheel == 0 && portrait->mouse.frame.wheel == 0);
    check_mouse_registration(FALSE);
    cover = make_window(L"AsciiWallFixture", NULL, fixture[0].work);
    update_coverage();
    assert(primary->covered && !primary->running && !portrait->covered && portrait->running);
    DestroyWindow(cover);
    update_coverage();
    assert(primary->running && portrait->running);

    HWND primary_window = primary->window;
    lua_State *portrait_lua = portrait->runtime.lua;
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"18", g.ini));
    check_deferred_reload(primary);
    assert(scene_marker(portrait) == 29 && portrait->runtime.lua == portrait_lua);
    primary_lua = primary->runtime.lua;
    assert(WritePrivateProfileStringW(L"monitor.1.scene", L"marker", L"30", g.ini));
    reload_saved_ini();
    assert(scene_marker(portrait) == 30 && portrait->runtime.lua != portrait_lua);
    assert(primary->runtime.lua == primary_lua && primary->window == primary_window);
    portrait_lua = portrait->runtime.lua;
    // Supersede an in-flight load before it can publish its Lua state.
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"77", g.ini));
    g.ini_revision = (BY_HANDLE_FILE_INFORMATION){0};
    check_reload();
    finish_reads();
    assert(primary->preparing && scene_marker(primary) == 18);
    // Let marker 77 finish reading before replacing the file. Hold its queued
    // notification until after the second request, so stale publication is visible.
    MSG completed;
    assert(GetMessageW(&completed, g.ctl, WM_SCENE_READY, WM_SCENE_READY) > 0);
    assert(WritePrivateProfileStringW(L"scene", L"marker", L"18", g.ini));
    g.ini_revision = (BY_HANDLE_FILE_INFORMATION){0};
    check_reload();
    finish_reads();
    ctl_proc(g.ctl, completed.message, completed.wParam, completed.lParam);
    finish_scenes();
    assert(scene_marker(primary) == 18 && portrait->runtime.lua == portrait_lua);
    primary_lua = primary->runtime.lua;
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
    finish_scenes();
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
    // After 650 ms of rest, sample the same 50 ms interval at 1x and 5x.
    double start_move = hanoi_move_elapsed(portrait_lua);
    scene_frame(&portrait->runtime, 0.95, 0.05, &input, FALSE);
    double normal_move = hanoi_move_elapsed(portrait_lua);
    assert(fabs(normal_move - start_move - 0.05) < 1e-8);
    WCHAR discover_dir[MAX_PATH], hanoi_ini[MAX_PATH];
    assert(join_path(discover_dir, ARRAYSIZE(discover_dir), config, L"Discover"));
    assert(CreateDirectoryW(discover_dir, NULL));
    assert(join_path(hanoi_ini, ARRAYSIZE(hanoi_ini), discover_dir, L"hanoi.ini"));
    assert(WritePrivateProfileStringW(L"options", L"speed", L"500", hanoi_ini));
    check_reload();
    finish_scenes();
    double speed;
    assert(discover_read_value(&portrait->discover_preferences, L"speed", &speed) && speed == 500);
    assert(portrait->runtime.lua == portrait_lua && portrait->window == portrait_window);
    assert(primary->runtime.lua == primary_lua);

    scene_frame(&portrait->runtime, 1, 0.05, &input, FALSE);
    assert(fabs(hanoi_move_elapsed(portrait_lua) - normal_move - 0.25) < 1e-8);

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
    finish_scenes();
    scene_frame(&portrait->runtime, 2, 1, &input, FALSE);
    assert(discover_read_value(&portrait->discover_preferences, L"speed", &speed) && speed == 200);
    assert(portrait->runtime.running && portrait->runtime.lua == portrait_lua && portrait->window == portrait_window);
    assert(primary->runtime.lua == primary_lua);

    UiResources switched = {0};
    for (int step = 0; step < 12; ++step) {
        size_t entry = 2 + step % 2;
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
        // Finish pending paints before comparing resources. Leave timers and
        // input to the fixture, which drives those messages explicitly.
        MSG paint;
        while (PeekMessageW(&paint, NULL, WM_PAINT, WM_PAINT, PM_REMOVE))
            DispatchMessageW(&paint);
        if (step == 3) switched = ui_resources();
    }
    check_ui_resources("Portrait scene switches", switched);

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

    profile.wallpaper_scene = IDR_DISCOVER_BOUQUET;
    assert(monitor_profile_write(g.ini, &profile));
    assert(WritePrivateProfileStringW(L"discover.bouquet", L"stems", L"26", g.ini));
    assert(WritePrivateProfileStringW(L"discover.bouquet", L"seed", L"0", g.ini));
    reload_saved_ini();
    assert(portrait->wallpaper_scene == IDR_DISCOVER_BOUQUET && portrait->runtime.running);
    assert(portrait->window == portrait_window && primary->runtime.lua == primary_lua);
    double bouquet_value;
    assert(discover_read_value(&portrait->discover_preferences, L"stems", &bouquet_value) && bouquet_value == 15);
    assert(discover_read_value(&portrait->discover_preferences, L"seed", &bouquet_value) && bouquet_value == 2026);
    BOOL bouquet_closed = FALSE;
    watch_bouquet_close(&portrait->runtime, &bouquet_closed);
    portrait_lua = portrait->runtime.lua;

    // Saving an inactive scene must leave both running renderers alone.
    DesktopDisplays targets = { .items = fixture, .count = display_count };
    WallpaperChange change = { .action = WALLPAPER_SAVE_TUNING, .wallpaper = IDR_DISCOVER_HANOI,
        .expected_wallpaper = IDR_DISCOVER_BOUQUET, .identity = fixture[1].identity, .displays = &targets };
    DiscoverPreferenceDraft inactive = { .loaded = TRUE };
    discover_read_preferences(&inactive.saved, discover_wallpaper_entry(change.wallpaper), g.ini);
    inactive.edited = inactive.saved;
    inactive.edited.values[0] = inactive.saved.values[0] == 6 ? 7 : 6;
    change.preferences = &inactive;
    change.shared = TRUE;
    assert(settings_save_wallpaper(g.ini, &change) == WALLPAPER_STALE);
    change.shared = FALSE;
    targets.count = 1;
    assert(settings_save_wallpaper(g.ini, &change) == WALLPAPER_STALE);
    targets.count = display_count;
    assert(settings_save_wallpaper(g.ini, &change) == WALLPAPER_SAVED);
    assert(GetPrivateProfileIntW(L"discover.hanoi", L"rings", 0, g.ini) == inactive.edited.values[0]);
    check_reload();
    finish_scenes();
    assert(!bouquet_closed && portrait->wallpaper_scene == IDR_DISCOVER_BOUQUET);
    assert(primary->runtime.lua == primary_lua && portrait->runtime.lua == portrait_lua);

    // An editor can briefly remove the original name while replacing settings.ini.
    // Reload and display notifications must keep the active scene during that gap.
    WCHAR held_ini[MAX_PATH];
    assert(join_path(held_ini, ARRAYSIZE(held_ini), config, L"settings-held.ini"));
    FILETIME bouquet_ini_time = g.ini_revision.ftLastWriteTime;
    assert(MoveFileW(g.ini, held_ini));
    assert(settings_save_wallpaper(g.ini, &change) == WALLPAPER_WRITE_FAILED);
    check_reload();
    finish_scenes();
    relayout();
    finish_scenes();
    assert(MoveFileW(held_ini, g.ini));
    assert(!bouquet_closed && portrait->wallpaper_scene == IDR_DISCOVER_BOUQUET);
    assert(portrait->runtime.lua == portrait_lua && primary->runtime.lua == primary_lua);
    assert(CompareFileTime(&g.ini_revision.ftLastWriteTime, &bouquet_ini_time) == 0);

    HANDLE locked_ini = CreateFileW(g.ini, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    assert(locked_ini != INVALID_HANDLE_VALUE);
    assert(settings_save_wallpaper(g.ini, &change) == WALLPAPER_WRITE_FAILED);
    check_reload();
    finish_scenes();
    relayout();
    finish_scenes();
    CloseHandle(locked_ini);
    // An unchanged INI cannot mask a new topology or force a fresh Lua state.
    reading_displays = CreateEventW(NULL, TRUE, FALSE, NULL);
    allow_displays = CreateEventW(NULL, TRUE, FALSE, NULL);
    // The timer must be disarmed while enumeration is blocked, before a genuine change arrives.
    assert(SetTimer(g.ctl, TM_REATTACH, 1, NULL));
    ctl_proc(g.ctl, WM_TIMER, TM_REATTACH, 0);
    assert(g.reload && WaitForSingleObject(reading_displays, 3000) == WAIT_OBJECT_0);
    assert(!KillTimer(g.ctl, TM_REATTACH));
    ctl_proc(g.ctl, WM_DISPLAYCHANGE, 32, 0);
    assert(g.reload_again);
    fixture[1].work.bottom -= 20;
    SetEvent(allow_displays);
    finish_scenes();
    assert(portrait->display.work.bottom == 580);
    CloseHandle(reading_displays);
    CloseHandle(allow_displays);
    reading_displays = allow_displays = NULL;
    fixture[1].work.bottom += 20;
    relayout();
    finish_scenes();
    assert(!bouquet_closed && portrait->runtime.lua == portrait_lua && portrait->runtime.running);

    BY_HANDLE_FILE_INFORMATION old_revision;
    assert(read_settings_revision(&old_revision));
    discover_drafts = (DiscoverDrafts){0};
    DiscoverPreferenceDraft *bouquet = &discover_drafts.entries[portrait->discover_preferences.entry];
    bouquet->loaded = TRUE;
    bouquet->saved = bouquet->edited = portrait->discover_preferences;
    bouquet->edited.values[0] = 16;
    choices = settings_read_draft(g.ini, &settings);
    settings_remember_draft(&settings, choices);
    HANDLE reader = CreateFileW(g.ini, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    assert(reader != INVALID_HANDLE_VALUE);
    HANDLE release = CreateThread(NULL, 0, release_settings_reader, reader, 0, NULL);
    assert(release);
    change.wallpaper = IDR_DISCOVER_BOUQUET;
    change.preferences = bouquet;
    assert(settings_save_wallpaper(g.ini, &change) == WALLPAPER_SAVED);
    assert(WaitForSingleObject(release, 1000) == WAIT_OBJECT_0);
    DWORD released;
    assert(GetExitCodeThread(release, &released) && !released);
    CloseHandle(release);
    assert(!settings_read_current(&old_revision));
    EngineSettings unpublished = read_ini(TRUE);
    unpublished.enabled = FALSE;
    assert(!sync_wallpaper_settings(&unpublished, &old_revision) && g.enabled);
    check_reload();
    finish_scenes();
    assert(!bouquet_closed && portrait->runtime.lua == portrait_lua);
    assert(discover_read_value(&portrait->discover_preferences, L"stems", &bouquet_value) && bouquet_value == 16);

    assert(WritePrivateProfileStringW(L"discover.bouquet", L"seed", L"2147483646", g.ini));
    assert(WritePrivateProfileStringW(L"discover.bouquet", L"stems", L"25", g.ini));
    assert(WritePrivateProfileStringW(L"discover.bouquet", L"sway_speed", L"0", g.ini));
    assert(WritePrivateProfileStringW(L"discover.bouquet", L"base", L"1", g.ini));
    assert(WritePrivateProfileStringW(L"discover.bouquet", L"tulips", L"1", g.ini));
    assert(WritePrivateProfileStringW(L"discover.bouquet", L"roses", L"1", g.ini));
    reload_saved_ini();
    assert(!bouquet_closed && portrait->runtime.lua == portrait_lua);
    assert(discover_read_value(&portrait->discover_preferences, L"seed", &bouquet_value) && bouquet_value == 2147483646);
    assert(discover_read_value(&portrait->discover_preferences, L"base", &bouquet_value) && bouquet_value == 1);
    assert(discover_read_value(&portrait->discover_preferences, L"tulips", &bouquet_value) && bouquet_value == 1);
    assert(discover_read_value(&portrait->discover_preferences, L"roses", &bouquet_value) && bouquet_value == 1);
    POINT inspect = {portrait->display.work.left + 90, portrait->display.work.top + 180};
    route_mouse_input(inspect, TRUE, WM_LBUTTONDOWN, 0);
    inspect.x += 130;
    inspect.y += 52;
    route_mouse_input(inspect, TRUE, WM_LBUTTONUP, 0);
    route_mouse_input(inspect, TRUE, WM_MOUSEWHEEL, WHEEL_DELTA);
    scene_frame(&portrait->runtime, 2.2, 1.0 / 15, &portrait->mouse.frame, TRUE);
    assert(portrait->runtime.running && !portrait->runtime.error[0] && portrait->renderer.back);
    assert(!portrait->renderer.glow && !portrait->renderer.raster && !portrait->renderer.overlays);

    // Round-trip the second display through its configured script. Neither
    // scoped action should recreate the primary scene or change playback FPS.
    int saved_fps = g.fps;
    WallpaperChange restore = { .action = WALLPAPER_RESTORE, .expected_wallpaper = IDR_DISCOVER_BOUQUET,
        .identity = fixture[1].identity, .displays = &targets };
    assert(settings_save_wallpaper(g.ini, &restore) == WALLPAPER_SAVED);
    reload_saved_ini();
    assert(bouquet_closed && !portrait->wallpaper_scene && scene_marker(portrait) == 30);
    assert(g.fps == saved_fps && primary->runtime.lua == primary_lua && portrait->window == portrait_window);
    WallpaperChange set = { .action = WALLPAPER_SET, .wallpaper = IDR_DISCOVER_BOUQUET,
        .identity = fixture[1].identity, .displays = &targets };
    assert(settings_save_wallpaper(g.ini, &set) == WALLPAPER_SAVED);
    reload_saved_ini();
    assert(portrait->wallpaper_scene == IDR_DISCOVER_BOUQUET && portrait->runtime.running);
    assert(g.fps == saved_fps && primary->runtime.lua == primary_lua && portrait->window == portrait_window);
    assert(discover_read_value(&portrait->discover_preferences, L"stems", &bouquet_value) && bouquet_value == 25);
    bouquet_closed = FALSE;
    watch_bouquet_close(&portrait->runtime, &bouquet_closed);

    profile.wallpaper_scene = IDR_DISCOVER_WORLD;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(bouquet_closed);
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
    worker_started = CreateEventW(NULL, TRUE, FALSE, NULL);
    resume_worker = CreateEventW(NULL, TRUE, FALSE, NULL);
    tick();
    assert(WaitForSingleObject(worker_started, 3000) == WAIT_OBJECT_0);
    // Before publication, repeated ticks must reuse the same retry, even if a newer generation arrives.
    ScenePreparation *retry = portrait->preparing;
    assert(retry && retry->generation == discover_world_generation());
    discover_new_world();
    tick();
    assert(portrait->preparing == retry && world_creating(NULL));
    relayout();
    finish_reads();
    SetEvent(resume_worker);
    finish_scenes();
    CloseHandle(worker_started);
    CloseHandle(resume_worker);
    worker_started = resume_worker = NULL;
    assert(portrait->world_attempt == discover_world_generation());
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
    // Direct reload must return with the old scene intact. A replacement assignment
    // must cancel the pending result before a prepared Settings activation arrives.
    lua_State *previous_scene = portrait->runtime.lua;
    reload_saved_ini();
    assert(g.alchemy_start && !portrait->legacy && previous_scene && portrait->runtime.lua == previous_scene);
    profile.wallpaper_scene = 0;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(!g.alchemy_start && !portrait->legacy && scene_marker(portrait) == 30);
    profile.wallpaper_scene = ID_DISCOVER_LEGACY_ALCHEMY;
    assert(monitor_profile_write(g.ini, &profile));
    if (prepared) {
        apply_prepared_alchemy(prepared);
        finish_scenes();
    }
    else {
        reload_saved_ini();
        finish_host_alchemy();
    }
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
        puts("SKIP Alchemy attachment, audio and sharing (no working instance)");
        assert(!g.audio && scene_marker(portrait) == 30);
    }
    assert(primary->runtime.lua == primary_lua);

    profile.wallpaper_scene = 0;
    assert(monitor_profile_write(g.ini, &profile));
    reload_saved_ini();
    assert(!portrait->wallpaper_scene && !portrait->legacy && !g.audio && scene_marker(portrait) == 30);
    assert(primary->runtime.lua == primary_lua);
    assert(DeleteFileW(hanoi_ini) && RemoveDirectoryW(discover_dir));

    // A superseded cache revision must leave the previous known file intact.
    LiveWeatherSnapshot city = { .city_id = 17, .fetched = 123 }, cached;
    assert(live_weather_write_cache(g.ini, &city));
    city.city_id = 42;
    city.fetched = 456;
    LONG revision = 2;
    assert(!live_weather_publish_cache(g.ini, &city, &revision, 1));
    assert(live_weather_read_cache(g.ini, 17, &cached) && cached.fetched == 123);
    worker_started = CreateEventW(NULL, TRUE, FALSE, NULL);
    resume_worker = CreateEventW(NULL, TRUE, FALSE, NULL);
    queue_weather_cache(&city);
    assert(WaitForSingleObject(worker_started, 3000) == WAIT_OBJECT_0);
    city.city_id = 43;
    city.fetched = 789;
    queue_weather_cache(&city);
    assert(live_weather_read_cache(g.ini, 17, &cached) && cached.fetched == 123);
    SetEvent(resume_worker);
    for (ULONGLONG until = GetTickCount64() + 3000;;) {
        AcquireSRWLockShared(&cache_writer.lock);
        BOOL busy = cache_writer.running;
        ReleaseSRWLockShared(&cache_writer.lock);
        if (!busy) break;
        assert(GetTickCount64() < until);
        Sleep(1);
    }
    CloseHandle(worker_started);
    CloseHandle(resume_worker);
    worker_started = resume_worker = NULL;
    assert(live_weather_read_cache(g.ini, 43, &cached) && cached.fetched == 789);
    WCHAR cache_file[MAX_PATH];
    assert(join_path(cache_file, ARRAYSIZE(cache_file), config, L"weather.cache") && DeleteFileW(cache_file));

    static WeatherGrid weather_grid;
    uint64_t ticks = weather_now();
    weather_grid.valid_time = weather_grid_target_time(ticks);
    for (int y = 0; y < WEATHER_LATITUDES; y++)
        for (int x = 0; x < WEATHER_LONGITUDES; x++)
            weather_grid.values[y][x] = (x - 90) * 40;
    weather_grid_save(&weather_grid, config, WEATHER_TEMPERATURE);
    for (int y = 0; y < WEATHER_LATITUDES; y++)
        for (int x = 0; x < WEATHER_LONGITUDES; x++)
            weather_grid.values[y][x] = 1000;
    weather_grid_save(&weather_grid, config, WEATHER_WIND_SPEED);
    static WeatherDirections directions;
    directions.valid_time = weather_grid.valid_time;
    weather_directions_save(&directions, config);
    static WeatherObservations observations;
    observations.checked_time = ticks;
    observations.count = 1;
    observations.stations[0] = (WeatherStation){ (uint32_t)(ticks / 600000000ULL), 4769, 2635, 200 };
    weather_observations_save(&observations, config);
    check_centered_city();
    check_map_drag();
    WeatherCamera camera = { 26.251, 47.636, 28.5, WEATHER_WIND_SPEED }, displayed;
    plot_started = CreateEventW(NULL, TRUE, FALSE, NULL);
    allow_plot = CreateEventW(NULL, TRUE, FALSE, NULL);
    profile.wallpaper_scene = ID_DISCOVER_WORLD_WEATHER;
    assert(monitor_profile_write(g.ini, &profile) && weather_camera_write(g.ini, L"monitor.1", camera));
    reload_saved_ini();
    assert(portrait->weather_map_active && weather_map_camera(portrait->window, &displayed));
    assert(displayed.zoom == camera.zoom && displayed.latitude == camera.latitude &&
           displayed.longitude == camera.longitude && displayed.layer == WEATHER_WIND_SPEED);
    // Expose the map while its worker is blocked. Camera getters alone cannot prove presentation.
    assert(WaitForSingleObject(plot_started, 3000) == WAIT_OBJECT_0);
    InvalidateRect(portrait->window, NULL, FALSE);
    UpdateWindow(portrait->window);
    assert(!wall_frames && plots == 1);
    // Repainting a pending map used to allocate another fallback bitmap per exposure.
    DWORD fallback_objects = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int i = 0; i < 6; ++i) {
        InvalidateRect(portrait->window, NULL, FALSE);
        assert(UpdateWindow(portrait->window));
    }
    assert(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) <= fallback_objects);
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
    SetEvent(allow_plot);
    await_wall_frame(map_window, 0);
    assert(wall_camera.layer == WEATHER_TEMPERATURE && wall_camera.longitude == camera.longitude);
    // The superseded plot must stop before overlays, even if its output would be discarded.
    assert(plots >= 2 && wall_overlays == 1);
    // Temperature has no wind ticks. Check the real release timer, then simulate
    // its expiry without sleeping five seconds and require a fresh frame on resume.
    enum { release_timer = 2 };
    int before_pause = wall_frames;
    weather_wallpaper_set_fps(map_window, 0);
    assert(KillTimer(map_window, release_timer));
    SendMessageW(map_window, WM_TIMER, release_timer, 0);
    weather_wallpaper_set_fps(map_window, target_fps());
    await_wall_frame(map_window, before_pause);
    assert(wall_camera.layer == WEATHER_TEMPERATURE);
    // A warm map needs no repaint until the replacement arrives.
    int previous_frames = wall_frames;
    ResetEvent(plot_started);
    ResetEvent(allow_plot);
    camera.longitude += 1;
    assert(!GetUpdateRect(map_window, NULL, FALSE));
    assert(weather_wallpaper_open(map_window, g.ini, camera, portrait->dpi));
    assert(WaitForSingleObject(plot_started, 3000) == WAIT_OBJECT_0);
    assert(!GetUpdateRect(map_window, NULL, FALSE) && wall_frames == previous_frames);
    SetEvent(allow_plot);
    await_wall_frame(map_window, previous_frames);
    assert(wall_camera.longitude == camera.longitude);
    CloseHandle(allow_plot);
    CloseHandle(plot_started);
    allow_plot = plot_started = NULL;
    // A transient tile allocation failure must recover on the same plot,
    // without another camera change, feed update or repaint request.
    previous_frames = wall_frames;
    LONG packs_before = pack_attempts, plots_before = plots;
    InterlockedExchange(&fail_next_pack, TRUE);
    camera.layer = WEATHER_TEMPERATURE_WIND;
    camera.longitude += 1;
    assert(weather_wallpaper_open(map_window, g.ini, camera, portrait->dpi));
    await_wall_frame(map_window, previous_frames);
    assert(pack_attempts == packs_before + 2 && plots == plots_before + 1);
    assert(wall_camera.longitude == camera.longitude && wall_camera.layer == WEATHER_TEMPERATURE_WIND);
    int bands_before = wind_bands;
    SendMessageW(map_window, WM_TIMER, 1, 0);
    assert(wind_bands > bands_before);
    WCHAR weather_id[12];
    swprintf(weather_id, ARRAYSIZE(weather_id), L"%u", ID_DISCOVER_WORLD_WEATHER);
    assert(WritePrivateProfileStringW(L"monitors", L"shared", L"1", g.ini));
    assert(WritePrivateProfileStringW(L"monitors", L"wallpaper_scene", weather_id, g.ini));
    assert(weather_camera_write(g.ini, L"monitors", camera));
    reload_saved_ini();
    assert(primary->weather_map_active && portrait->weather_map_active && !g.running);
    assert(weather_map_camera(primary->window, &displayed) && displayed.longitude == camera.longitude &&
           displayed.layer == WEATHER_TEMPERATURE_WIND);
    assert(weather_map_camera(portrait->window, &displayed) && displayed.longitude == camera.longitude &&
           displayed.layer == WEATHER_TEMPERATURE_WIND);
    assert(WritePrivateProfileStringW(L"monitors", L"wallpaper_scene", L"0", g.ini));
    check_weather_to_lua_resize(primary, portrait);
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
        finish_host_alchemy();
        assert(g.alchemy && g.alchemy_views == 2 && primary->legacy == g.alchemy && portrait->legacy == g.alchemy);
        tick();
    }

    g.enabled = FALSE;
    sync_wallpaper();
    assert(!g.views && !g.running && !g.alchemy && !g.alchemy_views);
    CloseHandle(g.frame_timer);
    DestroyWindow(g.ctl);

    // The screensaver can also load the scene through the existing Lua file path.
    // Use the isolated desktop and verify keyboard dismissal and the host's cleanup.
    WCHAR original_scene[MAX_PATH];
    wcscpy(original_scene, g.scene);
    DWORD length = GetFullPathNameW(L"src\\discover\\bouquet.lua", ARRAYSIZE(g.scene), g.scene, NULL);
    assert(length && length < ARRAYSIZE(g.scene));
    g.screen_saver = TRUE;
    g.ctl = make_window(L"AsciiWallFixture", NULL, (RECT){0, 0, 1, 1});
    initialize_view(&g.saver);
    assert(create_screensaver_window());
    load_scene(&g.saver);
    assert(g.saver.runtime.running && !g.saver.runtime.error[0]);
    bouquet_closed = FALSE;
    watch_bouquet_close(&g.saver.runtime, &bouquet_closed);
    scene_frame(&g.saver.runtime, 1, 1.0 / 8, &input, FALSE);
    assert(g.saver.runtime.running);
    SendMessageW(g.saver.window, WM_KEYDOWN, VK_ESCAPE, 1);
    MSG dismissal;
    assert(PeekMessageW(&dismissal, g.ctl, WM_CLOSE, WM_CLOSE, PM_REMOVE));
    close_wall(&g.saver);
    scene_close(&g.saver.runtime);
    renderer_destroy(&g.saver.renderer);
    assert(bouquet_closed && !g.saver.window && !g.saver.renderer.back && !g.saver.renderer.font);
    DestroyWindow(g.ctl);
    wcscpy(g.scene, original_scene);
    DestroyWindow(shell_manager);
    DestroyWindow(icon_host);
    DestroyWindow(worker);
    assert(DeleteFileW(g.ini) && DeleteFileW(g.scene) && RemoveDirectoryW(config));
    assert(SetThreadDesktop(original) && CloseDesktop(desktop));
    puts("Wallpaper checks passed for selective reloads, Discover playback and live speed, display coverage, and reconnect");
    return 0;
}
