/* Win32 wallpaper and screensaver host. */
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WINVER       0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <hidusage.h>
#include <dbt.h>
#include <wtsapi32.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <time.h>
#include "scene_runtime.h"
#include "environment.h"
#include "legacy_visualizer.h"
#include "../discover/discover.h"
#include "../discover/resources.h"
#include "../discover/weather_map.h"
#include "monitors.h"
#include "../settings/settings_ui.h"
#include "../settings/store_update.h"
#include "windows_paths.h"
#include "windows_registration.h"

#ifndef EVENT_OBJECT_CLOAKED
#define EVENT_OBJECT_CLOAKED   0x8017
#define EVENT_OBJECT_UNCLOAKED 0x8018
#endif

#define CLS_CTL  ASCIIWALL_PROFILE L".Ctl"
#define CLS_SAVER_CTL ASCIIWALL_PROFILE L".SaverCtl"
#define CLS_WALL L"AsciiWall.View"
enum { TM_RELOAD = 1, TM_OCCLUDE, TM_REATTACH, TM_WEATHER, TM_MOVING, TM_APPLY, TM_ALCHEMY, TM_SCENE };
#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_SETTINGS (WM_APP + 2)
#define WM_RELOAD_READY (WM_APP + 12)
#define WM_SCENE_READY (WM_APP + 13)
#define ID_TRAY_SETTINGS 4001
#define ID_TRAY_EXIT 4002
#define ID_TRAY_ICON 1
#define IDI_APP_ICON 1

typedef struct {
    SceneInput frame;
    BOOL has_last_move;
    LARGE_INTEGER last_move;
} MouseInput;

typedef struct WallpaperView {
    struct WallpaperView *next;
    DesktopDisplay display;
    HWND window;
    UINT dpi;
    int symbol_size;
    unsigned wallpaper_scene;
    WeatherCamera weather_camera;
    DiscoverPreferences discover_preferences;
    CellRenderer renderer;
    LegacyVisualizer *legacy;
    SceneRuntime runtime;
    struct ScenePreparation *preparing;
    WCHAR profile[MONITOR_SECTION_LENGTH];
    LiveWeatherConfig weather;
    BOOL pending_weather, weather_changed, loaded, covered, running, legacy_failed, weather_map_active;
    ULONGLONG world_attempt;
    MouseInput mouse;
    LARGE_INTEGER previous_frame;
} WallpaperView;

static const GUID kDisplayState = {0x6fe69556,0x704a,0x47a0,{0x8f,0x24,0xc2,0x8d,0x93,0x6f,0xda,0x47}};
static const GUID kAcDc         = {0x5d3e9a59,0xe9d5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}};

static struct {
    HWND ctl;
    WallpaperView *views;
    WallpaperView saver;
    WallpaperView *pointer_view;
    HWND preview_parent;
    UINT msg_taskbar;
    NOTIFYICONDATAW tray;
    BOOL tray_added;
    HANDLE frame_timer, dir_watch, ini_watch;
    WallpaperAudio *audio;
    LegacyVisualizer *alchemy;
    LegacyVisualizerStart *alchemy_start;
    unsigned alchemy_views;
    BOOL alchemy_applying;
    BOOL legacy_audio;
    LiveWeatherConfig weather_config;
    LiveWeatherSnapshot weather_snapshot;
    struct {
        LiveCity city;
        LiveWeatherSnapshot snapshot;
        HANDLE worker;
        BOOL success;
    } weather_request;
    ULONGLONG weather_due;
    unsigned weather_retry;
    WCHAR dir[MAX_PATH], config_dir[MAX_PATH], ini[MAX_PATH], scene[MAX_PATH];
    BY_HANDLE_FILE_INFORMATION ini_revision;
    FILETIME scene_time;
    int fps, fps_battery, refresh_hz;
    BOOL settings_moving, reload_again, topology, scene_ready;
    struct Reload *reload;
    BOOL enabled, locked, display_off, on_battery, running, coverage_pending;
    BOOL screen_saver, mouse_interactions;
    BOOL mouse_registered;
    POINT input_origin;
    LARGE_INTEGER qpf, t0;
} g;

static void reset_mouse_input(WallpaperView *view) {
    if (g.pointer_view == view) g.pointer_view = NULL;
    view->mouse = (MouseInput){0};
}
static void update_mouse_registration(void);

/* ───────────── утиліти ───────────── */

static FILETIME file_time(const WCHAR *path) {
    WIN32_FILE_ATTRIBUTE_DATA a; FILETIME z = { 0, 0 };
    return GetFileAttributesExW(path, GetFileExInfoStandard, &a) ? a.ftLastWriteTime : z;
}

static BOOL read_settings_revision(BY_HANDLE_FILE_INFORMATION *revision) {
    HANDLE settings = CreateFileW(g.ini, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (settings == INVALID_HANDLE_VALUE) return FALSE;
    BOOL ready = GetFileInformationByHandle(settings, revision);
    CloseHandle(settings);
    return ready;
}

// The profile APIs read by path. Verify that the name still refers to the same
// revision before applying those reads, while letting another process save.
static BOOL same_revision(const BY_HANDLE_FILE_INFORMATION *a, const BY_HANDLE_FILE_INFORMATION *b) {
    return a->dwVolumeSerialNumber == b->dwVolumeSerialNumber &&
        a->nFileIndexHigh == b->nFileIndexHigh && a->nFileIndexLow == b->nFileIndexLow &&
        a->nFileSizeHigh == b->nFileSizeHigh && a->nFileSizeLow == b->nFileSizeLow &&
        CompareFileTime(&a->ftLastWriteTime, &b->ftLastWriteTime) == 0;
}

static BOOL settings_read_current(const BY_HANDLE_FILE_INFORMATION *before) {
    BY_HANDLE_FILE_INFORMATION after;
    return read_settings_revision(&after) && same_revision(before, &after);
}

static BOOL initialize_profile(const WCHAR *appdata) {
    WCHAR source[MAX_PATH];
    if (!join_path(g.config_dir, ARRAYSIZE(g.config_dir), appdata, ASCIIWALL_PROFILE))
        return FALSE;
    if (!CreateDirectoryW(g.config_dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return FALSE;
    DWORD attributes = GetFileAttributesW(g.config_dir);
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        return FALSE;
    if (!join_path(g.ini, ARRAYSIZE(g.ini), g.config_dir, L"settings.ini") ||
        !join_path(source, ARRAYSIZE(source), g.dir, L"settings.ini"))
        return FALSE;

    attributes = GetFileAttributesW(g.ini);
    if (attributes != INVALID_FILE_ATTRIBUTES) return TRUE;
    DWORD error = GetLastError();
    if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) return FALSE;
    if (CopyFileW(source, g.ini, TRUE)) return TRUE;
    return GetLastError() == ERROR_FILE_EXISTS;
}

static BOOL initialize_settings_path(void) {
    WCHAR appdata[MAX_PATH];
    return SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA | CSIDL_FLAG_CREATE,
                                     NULL, SHGFP_TYPE_CURRENT, appdata)) && initialize_profile(appdata);
}

static int target_fps(void) {
    int fps = g.on_battery ? g.fps_battery : g.fps;
    int limit = g.refresh_hz ? g.refresh_hz : FALLBACK_REFRESH_HZ;
    return max(1, min(fps, limit));
}

static HANDLE create_frame_timer(void) {
    HANDLE timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                         TIMER_MODIFY_STATE | SYNCHRONIZE);
    return timer ? timer : CreateWaitableTimerW(NULL, FALSE, NULL);
}

static void arm_frame_timer(void) {
    int fps = target_fps();
    // A whole-millisecond period would turn 144 Hz into 166 FPS.
    LARGE_INTEGER due = { .QuadPart = -10000000LL / fps };
    SetWaitableTimerEx(g.frame_timer, &due, 0, NULL, NULL, NULL, 0);
}

static void set_running(BOOL force) {
    BOOL run = FALSE, legacy_audio = FALSE;
    for (WallpaperView *view = g.views; view; view = view->next) {
        BOOL visible = view->window && !g.locked && !g.display_off && !view->covered;
        if (view->weather_map_active) weather_wallpaper_set_fps(view->window, visible ? target_fps() : 0);
        BOOL active = visible && !view->weather_map_active;
        if (active && !view->running) {
            QueryPerformanceCounter(&view->previous_frame);
            view->renderer.full_redraw = TRUE;
        }
        if (!active && view->running) reset_mouse_input(view);
        view->running = active;
        run |= active;
        legacy_audio |= active && view->wallpaper_scene == ID_DISCOVER_LEGACY_ALCHEMY && view->legacy;
    }
    if (g.audio && !legacy_audio) {
        wallpaper_audio_stop(g.audio);
        g.audio = NULL;
    }
    if (!g.audio && legacy_audio) g.audio = wallpaper_audio_start();
    g.legacy_audio = legacy_audio;
    if (run == g.running && !force) return;
    g.running = run;
    if (g.settings_moving) {
        if (run) SetTimer(g.ctl, TM_MOVING, 1000 / target_fps(), NULL);
        else KillTimer(g.ctl, TM_MOVING);
    }
    if (!run || g.settings_moving) CancelWaitableTimer(g.frame_timer);
    else arm_frame_timer();
}

static RenderTarget render_target(const WallpaperView *view) {
    return (RenderTarget){ view->window, view->display.bounds, view->display.work,
        g.preview_parent != NULL, view->dpi, view->symbol_size };
}

static void initialize_view(WallpaperView *view) {
    view->runtime.renderer = &view->renderer;
    view->runtime.ini = g.ini;
    view->runtime.profile_section = view->profile;
}

static void prepare_first_frame(WallpaperView *view) {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double t = (double)(now.QuadPart - g.t0.QuadPart) / g.qpf.QuadPart;
    const SceneInput input = {0};
    scene_frame(&view->runtime, t, view->wallpaper_scene ? 0 : 1.0 / target_fps(), &input, FALSE);
    InvalidateRect(view->window, NULL, FALSE);
}

static void release_alchemy(WallpaperView *view) {
    if (!view->legacy) return;
    view->legacy = NULL;
    if (--g.alchemy_views || g.alchemy_applying) return;
    legacy_visualizer_destroy(g.alchemy);
    g.alchemy = NULL;
}

static BOOL needs_alchemy(const WallpaperView *view) {
    return view->window && view->wallpaper_scene == ID_DISCOVER_LEGACY_ALCHEMY &&
        !view->legacy && !view->legacy_failed;
}

static void cancel_host_alchemy(void) {
    if (!g.alchemy_start) return;
    KillTimer(g.ctl, TM_ALCHEMY);
    legacy_visualizer_cancel_start(&g.alchemy_start);
}

static BOOL begin_host_alchemy(RECT bounds) {
    if (g.alchemy_start) return TRUE;
    g.alchemy_start = legacy_visualizer_start(bounds.right - bounds.left, bounds.bottom - bounds.top);
    if (!g.alchemy_start) return FALSE;
    if (SetTimer(g.ctl, TM_ALCHEMY, 16, NULL)) return TRUE;
    cancel_host_alchemy();
    return FALSE;
}

static void release_cell_scene(WallpaperView *view) {
    scene_close(&view->runtime);
    if (view->renderer.font) {
        HDC dc = GetDC(view->window);
        if (dc) {
            SelectObject(dc, GetStockObject(SYSTEM_FONT));
            ReleaseDC(view->window, dc);
        }
    }
    renderer_destroy(&view->renderer);
}

typedef struct ScenePreparation {
    LONG references, done;
    HWND controller;
    BOOL loaded, superseded, resizing, resize_again;
    unsigned scene;
    WCHAR path[MAX_PATH], ini[MAX_PATH], profile[MONITOR_SECTION_LENGTH];
    RenderTarget target;
    double time, dt;
    ULONGLONG generation;
    DiscoverPreferences preferences;
    CellRenderer renderer;
    SceneRuntime runtime;
} ScenePreparation;

static void release_preparation(ScenePreparation *job) {
    if (InterlockedDecrement(&job->references)) return;
    scene_close(&job->runtime);
    renderer_destroy(&job->renderer);
    free(job);
}

static void cancel_preparation(WallpaperView *view) {
    ScenePreparation *job = view->preparing;
    if (!job) return;
    view->preparing = NULL;
    release_preparation(job);
}

static BOOL prepared_value(void *context, const WCHAR *key, double *value) {
    ScenePreparation *job = context;
    if (job->scene == IDR_DISCOVER_WORLD && !wcscmp(key, L"world_generation")) {
        *value = (double)job->generation;
        return TRUE;
    }
    return discover_read_value(&job->preferences, key, value);
}

static DWORD WINAPI prepare_scene(void *context) {
    ScenePreparation *job = context;
    if (job->resizing) {
        job->loaded = scene_resize_renderer(&job->runtime, job->target);
        if (job->loaded) {
            if (job->scene) scene_refresh_grid(&job->runtime);
            else scene_reinitialize(&job->runtime);
        }
    } else job->loaded = job->scene
        ? discover_load(&job->runtime, job->preferences.entry, job->target)
        : scene_load(&job->runtime, job->path, job->target);
    if (job->loaded) {
        const SceneInput input = {0};
        scene_frame(&job->runtime, job->time, job->dt, &input, FALSE);
        GdiFlush();
    }
    InterlockedExchange(&job->done, TRUE);
    PostMessageW(job->controller, WM_SCENE_READY, 0, 0);
    release_preparation(job);
    return 0;
}

static void load_scene(WallpaperView *view) {
    cancel_preparation(view);
    if (!view->window) return;
    view->loaded = TRUE;
    unsigned scene = view->wallpaper_scene;
    BOOL leaving_weather = view->weather_map_active && scene != ID_DISCOVER_WORLD_WEATHER;
    if (leaving_weather) {
        weather_map_close(view->window);
        view->weather_map_active = FALSE;
    }
    if (scene == ID_DISCOVER_WORLD_WEATHER) {
        release_alchemy(view);
        if (weather_wallpaper_open(view->window, g.ini, view->weather_camera, view->dpi)) {
            view->weather_map_active = TRUE;
            release_cell_scene(view);
            if (!IsWindowVisible(view->window)) ShowWindow(view->window, SW_SHOWNA);
            set_running(FALSE);
            return;
        }
        scene = 0;
    }
    if (scene == IDR_DISCOVER_WORLD) view->world_attempt = discover_world_generation();
    if (scene == ID_DISCOVER_LEGACY_ALCHEMY) {
        // Keep the last rendered cells until the shared worker has a first frame.
        if (!view->legacy_failed && !g.alchemy && begin_host_alchemy(view->display.bounds)) return;
        if (!view->legacy_failed && g.alchemy) {
            if (!view->legacy) {
                view->legacy = g.alchemy;
                ++g.alchemy_views;
            }
            release_cell_scene(view);
            if (!IsWindowVisible(view->window)) ShowWindow(view->window, SW_SHOWNA);
            InvalidateRect(view->window, NULL, FALSE);
            set_running(FALSE);
            return;
        }
        view->legacy_failed = TRUE;
        scene = 0;
        set_running(FALSE);
    } else {
        release_alchemy(view);
    }
    view->runtime.ini = scene ? NULL : g.ini;
    view->runtime.read_value = scene ? discover_read_value : NULL;
    view->runtime.value_context = &view->discover_preferences;
    BOOL loaded = scene
        ? discover_load(&view->runtime, view->discover_preferences.entry, render_target(view))
        : scene_load(&view->runtime, g.scene, render_target(view));
    if (loaded) {
        if (!view->wallpaper_scene && !g.screen_saver && g.mouse_interactions && !g.mouse_registered)
            scene_set_error(&view->runtime, "could not enable mouse interactions");
        prepare_first_frame(view);
    } else if (scene == IDR_DISCOVER_WORLD) {
        if (!view->runtime.error[0]) scene_set_error(&view->runtime, "could not load Procedural World");
        scene_close(&view->runtime);
    }
    if (!g.screen_saver && view->renderer.back && !IsWindowVisible(view->window))
        ShowWindow(view->window, SW_SHOWNA);
    if (leaving_weather) set_running(FALSE);
}

static void reclaim_interpreter(WallpaperView *view, ScenePreparation *job) {
    view->runtime.lua = job->runtime.lua;
    view->runtime.binding = job->runtime.binding;
    job->runtime.lua = NULL;
    job->runtime.binding = NULL;
    scene_rebind(&view->runtime, &view->renderer);
}

// One outstanding job per view. Further requests replace its intended result,
// never the currently displayed buffers. Workers own no window or view pointer.
static void prepare_view(WallpaperView *view, BOOL resize) {
    unsigned id = view->wallpaper_scene;
    if (!view->window || g.screen_saver || id == ID_DISCOVER_WORLD_WEATHER ||
        id == ID_DISCOVER_LEGACY_ALCHEMY) {
        load_scene(view);
        return;
    }
    if (view->preparing) {
        if (resize && view->preparing->resizing) view->preparing->resize_again = TRUE;
        else view->preparing->superseded = TRUE;
        return;
    }
    ScenePreparation *job = calloc(1, sizeof *job);
    if (!job || !SetTimer(g.ctl, TM_SCENE, 100, NULL)) {
        free(job);
        view->world_attempt = discover_world_generation();
        scene_set_error(&view->runtime, "could not schedule scene");
        return;
    }
    job->controller = g.ctl;
    job->references = 2;
    job->scene = id;
    job->target = render_target(view);
    job->target.window = NULL;
    job->preferences = view->discover_preferences;
    job->generation = discover_world_generation();
    wcscpy(job->path, g.scene);
    wcscpy(job->ini, g.ini);
    wcscpy(job->profile, view->profile);
    job->runtime = (SceneRuntime){ .renderer = &job->renderer, .ini = id ? NULL : job->ini,
        .profile_section = job->profile, .read_value = id ? prepared_value : NULL,
        .value_context = job, .live = view->runtime.live };
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    job->time = (double)(now.QuadPart - g.t0.QuadPart) / g.qpf.QuadPart;
    job->dt = id ? 0 : 1.0 / target_fps();
    // Transfer the interpreter exclusively. The old renderer remains available for paint.
    if (resize && view->runtime.lua) {
        job->resizing = TRUE;
        job->renderer.style = view->renderer.style;
        job->runtime.lua = view->runtime.lua;
        job->runtime.binding = view->runtime.binding;
        job->runtime.running = view->runtime.running;
        job->runtime.terrain_generation = view->runtime.terrain_generation;
        view->runtime.lua = NULL;
        view->runtime.binding = NULL;
        scene_rebind(&job->runtime, &job->renderer);
    }
    if (!QueueUserWorkItem(prepare_scene, job, WT_EXECUTEDEFAULT)) {
        if (job->resizing) reclaim_interpreter(view, job);
        view->world_attempt = job->generation;
        free(job);
        scene_set_error(&view->runtime, "could not start scene worker");
        return;
    }
    view->loaded = TRUE;
    view->preparing = job;
}

static void request_scene(WallpaperView *view) {
    prepare_view(view, FALSE);
}

static void finish_scene(WallpaperView *view, ScenePreparation *job) {
    if (!job->loaded) {
        if (job->resizing) reclaim_interpreter(view, job);
        scene_set_error(&view->runtime, job->runtime.error[0] ? job->runtime.error : "could not load scene");
        view->world_attempt = job->generation;
        return;
    }
    HDC dc = GetDC(view->window);
    HGDIOBJ old = dc ? SelectObject(dc, job->renderer.font) : NULL;
    if (dc) ReleaseDC(view->window, dc);
    if (!old || old == HGDI_ERROR) {
        if (job->resizing) {
            reclaim_interpreter(view, job);
            // The worker already initialized Lua for the rejected grid.
            if (job->scene) scene_refresh_grid(&view->runtime);
            else scene_reinitialize(&view->runtime);
        }
        view->world_attempt = job->generation;
        scene_set_error(&view->runtime, "could not select scene font");
        return;
    }
    if (view->weather_map_active) {
        weather_map_close(view->window);
        view->weather_map_active = FALSE;
    }
    release_alchemy(view);
    // Keep the host's effective settings snapshot for selective reloads.
    job->runtime.settings = view->runtime.settings;
    job->runtime.setting_count = view->runtime.setting_count;
    view->runtime.settings = NULL;
    scene_close(&view->runtime);
    renderer_destroy(&view->renderer);
    view->runtime = job->runtime;
    view->renderer = job->renderer;
    job->runtime = (SceneRuntime){0};
    job->renderer = (CellRenderer){0};
    scene_rebind(&view->runtime, &view->renderer);
    view->runtime.ini = job->scene ? NULL : g.ini;
    view->runtime.profile_section = view->profile;
    view->runtime.read_value = job->scene ? discover_read_value : NULL;
    view->runtime.value_context = &view->discover_preferences;
    view->world_attempt = job->generation;
    if (!job->scene && g.mouse_interactions && !g.mouse_registered)
        scene_set_error(&view->runtime, "could not enable mouse interactions");
    QueryPerformanceCounter(&view->previous_frame);
    if (!IsWindowVisible(view->window)) ShowWindow(view->window, SW_SHOWNA);
    InvalidateRect(view->window, NULL, FALSE);
    set_running(FALSE);
}

static BOOL target_changed(RenderTarget old, RenderTarget current) {
    return old.bounds.right - old.bounds.left != current.bounds.right - current.bounds.left ||
        old.bounds.bottom - old.bounds.top != current.bounds.bottom - current.bounds.top ||
        old.work_area.bottom - old.bounds.top != current.work_area.bottom - current.bounds.top ||
        old.dpi != current.dpi || old.symbol_size != current.symbol_size || old.preview != current.preview;
}

static void poll_scenes(void) {
    if (g.reload || g.topology) {
        g.scene_ready = TRUE;
        return;
    }
    g.scene_ready = FALSE;
    BOOL pending = FALSE;
    for (WallpaperView *view = g.views; view; view = view->next) {
        ScenePreparation *job = view->preparing;
        if (!job) continue;
        if (InterlockedCompareExchange(&job->done, 0, 0)) {
            // Weather and Alchemy handle resizes themselves while a new Lua scene loads.
            BOOL retry = job->superseded || job->scene != view->wallpaper_scene ||
                (!job->resizing && target_changed(job->target, render_target(view))) ||
                (job->scene == IDR_DISCOVER_WORLD && job->generation != discover_world_generation());
            BOOL resize = !retry && job->resize_again && job->loaded;
            if (resize) reclaim_interpreter(view, job);
            else if (!retry && view->window) finish_scene(view, job);
            cancel_preparation(view);
            if ((retry || resize) && view->window) prepare_view(view, resize);
        }
        pending |= view->preparing != NULL;
    }
    if (!pending) KillTimer(g.ctl, TM_SCENE);
}

static void update_live_scene(WallpaperView *view, time_t now) {
    LiveSceneValues before = view->runtime.live;
    LiveSceneValues after = live_weather_resolve(&view->weather, &g.weather_snapshot, now);
    if (view->pending_weather && !after.follow) return;
    view->runtime.live = after;
    unsigned changed = before.follow ^ after.follow;
    if (before.season != after.season) changed |= LIVE_SEASON;
    if (before.time_of_day != after.time_of_day) changed |= LIVE_TIME;
    if (before.weather != after.weather || before.density != after.density) changed |= LIVE_WEATHER;
    if (before.cloud_coverage != after.cloud_coverage) changed |= LIVE_CLOUDS;
    if (before.wind != after.wind) changed |= LIVE_WIND;
    if (!changed && !view->pending_weather) return;
    if (view->pending_weather || view->preparing || (changed & LIVE_SEASON) ||
        !scene_update_conditions(&view->runtime)) {
        view->pending_weather = FALSE;
        request_scene(view);
    }
}

static DWORD WINAPI fetch_weather(void *unused) {
    (void)unused;
    g.weather_request.success = live_weather_fetch(&g.weather_request.city, &g.weather_request.snapshot);
    return 0;
}

// Process lifetime mailbox. Never hold its lock across disk operations.
static struct {
    SRWLOCK lock;
    BOOL running, pending;
    volatile LONG revision;
    WCHAR ini[MAX_PATH];
    LiveWeatherSnapshot snapshot;
} cache_writer;

static DWORD WINAPI persist_weather(void *unused) {
    (void)unused;
    for (;;) {
        WCHAR ini[MAX_PATH];
        AcquireSRWLockExclusive(&cache_writer.lock);
        if (!cache_writer.pending) {
            cache_writer.running = FALSE;
            ReleaseSRWLockExclusive(&cache_writer.lock);
            return 0;
        }
        cache_writer.pending = FALSE;
        LONG revision = cache_writer.revision;
        LiveWeatherSnapshot snapshot = cache_writer.snapshot;
        wcscpy(ini, cache_writer.ini);
        ReleaseSRWLockExclusive(&cache_writer.lock);
        if (!live_weather_publish_cache(ini, &snapshot, &cache_writer.revision, revision) &&
            InterlockedCompareExchange(&cache_writer.revision, 0, 0) == revision) {
            Sleep(250);
            if (InterlockedCompareExchange(&cache_writer.revision, 0, 0) == revision)
                live_weather_publish_cache(ini, &snapshot, &cache_writer.revision, revision);
        }
    }
}

static void queue_weather_cache(const LiveWeatherSnapshot *snapshot) {
    AcquireSRWLockExclusive(&cache_writer.lock);
    InterlockedIncrement(&cache_writer.revision);
    cache_writer.pending = snapshot != NULL;
    if (snapshot) {
        cache_writer.snapshot = *snapshot;
        wcscpy(cache_writer.ini, g.ini);
        if (!cache_writer.running) {
            cache_writer.running = QueueUserWorkItem(persist_weather, NULL, WT_EXECUTEDEFAULT);
            if (!cache_writer.running) cache_writer.pending = FALSE;
        }
    }
    ReleaseSRWLockExclusive(&cache_writer.lock);
}

static void weather_tick(void) {
    ULONGLONG now = GetTickCount64();
    if (g.weather_request.worker && WaitForSingleObject(g.weather_request.worker, 0) == WAIT_OBJECT_0) {
        CloseHandle(g.weather_request.worker);
        g.weather_request.worker = NULL;
        if (live_weather_active(&g.weather_config) && g.weather_request.city.id == g.weather_config.city.id &&
            g.weather_request.city.latitude == g.weather_config.city.latitude &&
            g.weather_request.city.longitude == g.weather_config.city.longitude) {
            if (g.weather_request.success) {
                if (g.weather_request.snapshot.city_id == g.weather_config.city.id &&
                    g.weather_request.snapshot.fetched >= g.weather_snapshot.fetched) {
                    g.weather_snapshot = g.weather_request.snapshot;
                    queue_weather_cache(&g.weather_snapshot);
                }
                g.weather_retry = 0;
                g.weather_due = now + 900000;
            } else {
                g.weather_retry = min(g.weather_retry + 1, 4);
                g.weather_due = now + (120000ULL << (g.weather_retry - 1));
            }
        }
    }
    if (live_weather_active(&g.weather_config)) {
        if (g.screen_saver) {
            LiveWeatherSnapshot snapshot;
            if (live_weather_read_cache(g.ini, g.weather_config.city.id, &snapshot))
                g.weather_snapshot = snapshot;
        } else if (!g.weather_request.worker && now >= g.weather_due) {
            g.weather_request.city = g.weather_config.city;
            g.weather_request.worker = CreateThread(NULL, 0, fetch_weather, NULL, 0, NULL);
            if (!g.weather_request.worker) g.weather_due = now + 120000;
        }
    }
    time_t timestamp = time(NULL);
    for (WallpaperView *view = g.views; view; view = view->next)
        if (!view->wallpaper_scene) update_live_scene(view, timestamp);
    if (live_weather_active(&g.weather_config) || g.weather_request.worker)
        SetTimer(g.ctl, TM_WEATHER, g.weather_request.worker ? 500 : 15000, NULL);
}

static BOOL using_bundled_scene(void) {
    WCHAR bundled[MAX_PATH];
    return join_path(bundled, ARRAYSIZE(bundled), g.dir, L"scenes\\campfire.lua") &&
        !_wcsicmp(g.scene, bundled);
}

static BOOL same_weather_source(const LiveWeatherConfig *a, const LiveWeatherConfig *b) {
    return a->city.id == b->city.id && a->city.latitude == b->city.latitude &&
        a->city.longitude == b->city.longitude;
}

static void configure_scenes(BOOL same_scene, BOOL scene_file_changed, BOOL background) {
    BOOL bundled = using_bundled_scene();
    LiveWeatherConfig shared = bundled ? live_weather_read(g.ini) : (LiveWeatherConfig){0};
    LiveWeatherConfig aggregate = { .city = shared.city };
    for (WallpaperView *view = g.views; view; view = view->next) {
        if (view->wallpaper_scene) {
            view->weather = (LiveWeatherConfig){0};
            continue;
        }
        LiveWeatherConfig next = live_weather_scene_config(g.ini, view->profile, shared);
        BOOL active = live_weather_active(&next);
        BOOL was_active = live_weather_active(&view->weather);
        view->weather_changed = active != was_active || (active &&
            (next.follow != view->weather.follow || !same_weather_source(&next, &view->weather)));
        view->weather = next;
        if (active) {
            aggregate.enabled = TRUE;
            aggregate.follow |= next.follow;
        }
    }
    BOOL active = live_weather_active(&aggregate);
    BOOL new_source = !live_weather_active(&g.weather_config) ||
        !same_weather_source(&g.weather_config, &aggregate);
    time_t now = time(NULL);
    if (new_source || !active) queue_weather_cache(NULL);
    if (active && new_source) {
        g.weather_snapshot = (LiveWeatherSnapshot){0};
        g.weather_retry = 0;
        g.weather_due = 0;
        if (live_weather_read_cache(g.ini, aggregate.city.id, &g.weather_snapshot)) {
            int64_t age = now - g.weather_snapshot.fetched;
            if (age >= 0 && age < 900) g.weather_due = GetTickCount64() + (900 - age) * 1000;
            else if (same_scene && !g.screen_saver) g.weather_snapshot = (LiveWeatherSnapshot){0};
        }
    }
    g.weather_config = aggregate;
    for (WallpaperView *view = g.views; view; view = view->next) {
        if (view->wallpaper_scene) {
            discover_read_preferences(&view->discover_preferences, discover_wallpaper_entry(view->wallpaper_scene), g.ini);
            view->pending_weather = FALSE;
            view->runtime.live = (LiveSceneValues){0};
            if (!view->loaded) {
                if (background) request_scene(view);
                else load_scene(view);
            } else if (view->preparing && memcmp(&view->discover_preferences, &view->preparing->preferences,
                                                sizeof view->discover_preferences)) {
                view->preparing->superseded = TRUE;
            } else if (view->weather_map_active)
                weather_wallpaper_open(view->window, g.ini, view->weather_camera, view->dpi);
            continue;
        }
        view->runtime.ini = g.ini;
        view->runtime.read_value = NULL;
        BOOL settings_changed = scene_settings_changed(&view->runtime, bundled);
        BOOL was_pending = view->pending_weather;
        LiveSceneValues ready = live_weather_resolve(&view->weather, &g.weather_snapshot, now);
        // Only a weather-only transition can wait. Apply saved edits even while offline.
        view->pending_weather = !settings_changed && !scene_file_changed &&
            live_weather_active(&view->weather) && !ready.follow &&
            same_scene && view->loaded && view->runtime.running && (new_source || was_pending);
        if (view->pending_weather) continue;
        if (scene_file_changed || settings_changed || was_pending || !view->loaded) {
            view->runtime.live = ready;
            if (background) request_scene(view);
            else load_scene(view);
        } else if (view->weather_changed) {
            update_live_scene(view, now);
        }
    }
    if (!active && !g.weather_request.worker) KillTimer(g.ctl, TM_WEATHER);
    else if (active && new_source) SetTimer(g.ctl, TM_WEATHER, 100, NULL);
}

typedef struct {
    WCHAR scene[MAX_PATH];
    int fps, fps_battery;
    BOOL enabled, mouse_interactions;
} EngineSettings;

static void configure_live_conditions(BOOL same_scene, BOOL scene_file_changed) {
    configure_scenes(same_scene, scene_file_changed, FALSE);
}

static EngineSettings read_ini(BOOL available) {
    EngineSettings engine = { .fps = DEFAULT_FPS, .fps_battery = 8, .enabled = TRUE, .mouse_interactions = TRUE };
    WCHAR rel[MAX_PATH] = L"scenes\\campfire.lua";
    if (available) {
        GetPrivateProfileStringW(L"engine", L"scene", L"scenes\\campfire.lua", rel, MAX_PATH, g.ini);
        engine.fps = GetPrivateProfileIntW(L"engine", L"fps", engine.fps, g.ini);
        engine.fps_battery = GetPrivateProfileIntW(L"engine", L"fps_battery", engine.fps_battery, g.ini);
        engine.enabled = GetPrivateProfileIntW(L"engine", L"enabled", 1, g.ini) != 0;
        engine.mouse_interactions = GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, g.ini) != 0;
    }
    if (rel[0] && rel[1] == L':') wcscpy(engine.scene, rel);
    else if (!join_path(engine.scene, ARRAYSIZE(engine.scene), g.dir, rel))
        join_path(engine.scene, ARRAYSIZE(engine.scene), g.dir, L"scenes\\campfire.lua");
    return engine;
}

static void apply_engine(const EngineSettings *engine) {
    wcscpy(g.scene, engine->scene);
    g.fps = engine->fps;
    g.fps_battery = engine->fps_battery;
    g.enabled = engine->enabled;
    g.mouse_interactions = engine->mouse_interactions;
}

static BOOL sync_wallpaper(void);
static BOOL sync_displays(const EngineSettings *engine, DesktopDisplays displays, MonitorProfiles profiles);
static void finish_alchemy_apply(void);

typedef struct Reload {
    LONG references, done;
    HWND controller;
    BY_HANDLE_FILE_INFORMATION previous, revision;
    EngineSettings engine;
    MonitorProfiles profiles;
    DesktopDisplays displays;
    BOOL saver, changed, ready, topology;
    int refresh_hz;
} Reload;

static void release_reload(Reload *reload) {
    if (InterlockedDecrement(&reload->references)) return;
    desktop_displays_free(&reload->displays);
    monitor_profiles_free(&reload->profiles);
    free(reload);
}

static DWORD WINAPI read_reload(void *context) {
    Reload *reload = context;
    // The configuration paths are immutable for the process lifetime.
    reload->ready = read_settings_revision(&reload->revision);
    if (reload->ready && (reload->topology || !same_revision(&reload->revision, &reload->previous))) {
        if (reload->topology) reload->refresh_hz = primary_refresh_hz();
        reload->changed = TRUE;
        reload->engine = read_ini(TRUE);
        if (!reload->saver && reload->engine.enabled)
            reload->ready = monitor_profiles_read(g.ini, &reload->profiles) && desktop_displays_read(&reload->displays);
    }
    InterlockedExchange(&reload->done, TRUE);
    PostMessageW(reload->controller, WM_RELOAD_READY, 0, 0);
    release_reload(reload);
    return 0;
}

static void schedule_file_reload(void) {
    // An in-flight read verifies the revision and checks scripts and preferences at publication.
    if (!g.reload) SetTimer(g.ctl, TM_RELOAD, 300, NULL);
}

static void check_reload(void) {
    KillTimer(g.ctl, TM_RELOAD);
    if (g.reload) {
        g.reload_again = TRUE;
        return;
    }
    Reload *reload = calloc(1, sizeof *reload);
    if (!reload) {
        schedule_file_reload();
        return;
    }
    reload->references = 2;
    reload->controller = g.ctl;
    reload->previous = g.ini_revision;
    reload->saver = g.screen_saver;
    reload->topology = g.topology;
    g.topology = FALSE;
    g.reload = reload;
    // The timer is a fallback if the window queue is full.
    if (!SetTimer(g.ctl, TM_APPLY, 100, NULL) ||
        !QueueUserWorkItem(read_reload, reload, WT_EXECUTEDEFAULT)) {
        KillTimer(g.ctl, TM_APPLY);
        g.reload = NULL;
        g.topology |= reload->topology;
        free(reload);
        schedule_file_reload();
    }
}

static void apply_reload(Reload *reload) {
    BOOL ini_changed = reload->changed;
    BOOL same_scene = TRUE;
    if (ini_changed) {
        int previous_fps = target_fps();
        if (reload->topology) g.refresh_hz = reload->refresh_hz;
        EngineSettings *engine = &reload->engine;
        same_scene = !_wcsicmp(engine->scene, g.scene);
        if (g.screen_saver) apply_engine(engine);
        else {
            sync_displays(engine, reload->displays, reload->profiles);
            reload->displays = (DesktopDisplays){0};
            reload->profiles = (MonitorProfiles){0};
        }
        update_mouse_registration();
        if (target_fps() != previous_fps) set_running(TRUE);
        g.ini_revision = reload->revision;
    }
    FILETIME ts = file_time(g.scene);
    BOOL scene_file_changed = !same_scene || CompareFileTime(&ts, &g.scene_time) != 0;
    if (ini_changed || scene_file_changed) {
        g.scene_time = ts;
        configure_scenes(same_scene, scene_file_changed, TRUE);
    } else {
        for (WallpaperView *view = g.views; view; view = view->next)
            if (view->wallpaper_scene) {
                discover_read_preferences(&view->discover_preferences,
                    discover_wallpaper_entry(view->wallpaper_scene), g.ini);
                if (view->preparing && memcmp(&view->discover_preferences, &view->preparing->preferences,
                                              sizeof view->discover_preferences))
                    view->preparing->superseded = TRUE;
            }
    }
}

/* ───────────── вбудовування в робочий стіл ───────────── */

static BOOL CALLBACK find_classic(HWND top, LPARAM out) {
    if (FindWindowExW(top, NULL, L"SHELLDLL_DefView", NULL)) {
        *(HWND *)out = FindWindowExW(NULL, top, L"WorkerW", NULL);  /* наступний WorkerW за іконками */
        return FALSE;
    }
    return TRUE;
}

static BOOL place_wall(WallpaperView *view, HWND after, UINT flags) {
    RECT bounds = view->display.bounds;
    POINT origin = { bounds.left, bounds.top };
    MapWindowPoints(NULL, GetParent(view->window), &origin, 1);
    return SetWindowPos(view->window, after, origin.x, origin.y,
        bounds.right - bounds.left, bounds.bottom - bounds.top, flags | SWP_NOACTIVATE);
}

static BOOL parent_covers_display(HWND parent, RECT bounds) {
    RECT client;
    if (!GetClientRect(parent, &client)) return FALSE;
    MapWindowPoints(parent, NULL, (POINT *)&client, 2);
    return client.left <= bounds.left && client.top <= bounds.top &&
        client.right >= bounds.right && client.bottom >= bounds.bottom;
}

// SendMessageCallback delivers on the requesting thread as it pumps messages.
static HWND preparing_desktop;
static ULONG_PTR desktop_request;
static ULONGLONG desktop_deadline;
static BOOL desktop_ready;

static void CALLBACK desktop_prepared(HWND window, UINT message, ULONG_PTR request, LRESULT result) {
    if (window != preparing_desktop || request != desktop_request) return;
    desktop_ready = TRUE;
    SetTimer(g.ctl, TM_REATTACH, 1, NULL);
}

static HWND desktop_parent(HWND *icons, HWND existing_parent) {
    HWND progman = FindWindowW(L"Progman", NULL);
    if (!progman) return NULL;
    if (existing_parent == progman) {
        *icons = FindWindowExW(progman, NULL, L"SHELLDLL_DefView", NULL);
        if (*icons) return progman;
    } else if (existing_parent) {
        HWND classic = NULL;
        EnumWindows(find_classic, (LPARAM)&classic);
        if (classic == existing_parent) return classic;
    }
    if (preparing_desktop != progman) {
        preparing_desktop = progman;
        desktop_ready = FALSE;
        desktop_deadline = GetTickCount64() + 1000;
        if (!SendMessageCallbackW(progman, 0x052C, 0xD, 1, desktop_prepared, ++desktop_request))
            desktop_ready = TRUE;
    }
    if (!desktop_ready && GetTickCount64() < desktop_deadline) return NULL;
    preparing_desktop = NULL;
    *icons = FindWindowExW(progman, NULL, L"SHELLDLL_DefView", NULL);
    if (*icons) return progman;
    HWND parent = NULL;
    EnumWindows(find_classic, (LPARAM)&parent);
    return parent;
}

static void close_wall(WallpaperView *view) {
    cancel_preparation(view);
    HWND window = view->window;
    if (!window) return;
    HWND parent = GetParent(window);
    RECT bounds;
    BOOL redraw = parent && IsWindowVisible(window) && GetWindowRect(window, &bounds);
    if (redraw) MapWindowPoints(NULL, parent, (POINT *)&bounds, 2);
    view->window = NULL;
    view->weather_map_active = FALSE;
    DestroyWindow(window);
    if (redraw) RedrawWindow(parent, &bounds, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static BOOL attach(WallpaperView *view, HWND parent, HWND icons) {
    RECT bounds = view->display.bounds;
    // Explorer's layered desktop can leave a full-size, reparented window black.
    // Create it on the target display, then size it after parenting.
    HWND window = CreateWindowExW(WS_EX_NOPARENTNOTIFY | (icons ? WS_EX_LAYERED : 0),
        CLS_WALL, L"", WS_POPUP, bounds.left, bounds.top, 1, 1,
        NULL, NULL, GetModuleHandleW(NULL), view);
    if (!window) return FALSE;
    view->dpi = GetDpiForWindow(window);
    if (icons) SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
    SetWindowLongPtrW(window, GWL_STYLE, WS_CHILD | WS_CLIPSIBLINGS);
    SetParent(window, parent);
    view->window = window;
    if (GetParent(window) != parent || !parent_covers_display(parent, bounds) ||
        !place_wall(view, icons ? icons : HWND_TOP, SWP_FRAMECHANGED)) {
        close_wall(view);
        return FALSE;
    }
    if (view->renderer.font) {
        HDC dc = GetDC(window);
        if (dc) {
            SelectObject(dc, view->renderer.font);
            ReleaseDC(window, dc);
        }
    }
    view->renderer.full_redraw = TRUE;
    return TRUE;
}

static void update_screensaver_monitor(void) {
    MONITORINFO info = { .cbSize = sizeof info };
    if (GetMonitorInfoW(MonitorFromPoint((POINT){0, 0}, MONITOR_DEFAULTTOPRIMARY), &info))
        g.saver.display.work = g.saver.display.bounds = info.rcMonitor;
}

static BOOL create_screensaver_window(void) {
    WallpaperView *view = &g.saver;
    HINSTANCE instance = GetModuleHandleW(NULL);
    if (g.preview_parent) {
        RECT bounds;
        if (!GetClientRect(g.preview_parent, &bounds) || IsRectEmpty(&bounds)) return FALSE;
        view->display.work = view->display.bounds = bounds;
        view->window = CreateWindowExW(0, CLS_WALL, L"AsciiWall", WS_CHILD,
            0, 0, bounds.right, bounds.bottom, g.preview_parent, NULL, instance, view);
        return view->window != NULL;
    }
    update_screensaver_monitor();
    RECT bounds = view->display.bounds;
    GetCursorPos(&g.input_origin);
    view->window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, CLS_WALL, L"AsciiWall",
        WS_POPUP, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
        NULL, NULL, instance, view);
    return view->window != NULL;
}

static BOOL desktop_covered(const RECT *work) {
    for (HWND h = GetTopWindow(NULL); h; h = GetWindow(h, GW_HWNDNEXT)) {
        if (!IsWindowVisible(h) || IsIconic(h)) continue;
        DWORD cloaked = 0;
        DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
        if (cloaked) continue;                                        /* інші віртуальні столи тощо */
        if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TRANSPARENT) continue;  /* оверлеї */
        WCHAR cls[32]; GetClassNameW(h, cls, 32);
        if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW")) break;   /* дійшли до робочого столу */
        if (!wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd")) continue;
        RECT r;
        if (GetWindowRect(h, &r) && r.left <= work->left && r.top <= work->top &&
            r.right >= work->right && r.bottom >= work->bottom) return TRUE;
    }
    return FALSE;
}

static void update_coverage(void) {
    for (WallpaperView *view = g.views; view; view = view->next)
        view->covered = view->window && desktop_covered(&view->display.work);
    set_running(FALSE);
}

static void destroy_view(WallpaperView *view) {
    reset_mouse_input(view);
    close_wall(view);
    scene_close(&view->runtime);
    renderer_destroy(&view->renderer);
    release_alchemy(view);
    free(view);
}

static BOOL same_display(const DesktopDisplay *a, const DesktopDisplay *b) {
    if (a->identity[0] && b->identity[0]) return !_wcsicmp(a->identity, b->identity);
    return a->handle == b->handle && !_wcsicmp(a->device, b->device);
}

static UINT wallpaper_dpi(HWND window, RECT bounds) {
    if (GetAwarenessFromDpiAwarenessContext(GetWindowDpiAwarenessContext(window)) ==
        DPI_AWARENESS_PER_MONITOR_AWARE) return GetDpiForWindow(window);
    DPI_AWARENESS_CONTEXT previous = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!previous) return 0;
    HWND probe = CreateWindowExW(0, L"STATIC", NULL, WS_POPUP, bounds.left, bounds.top, 1, 1,
                                 NULL, NULL, GetModuleHandleW(NULL), NULL);
    UINT dpi = probe ? GetDpiForWindow(probe) : 0;
    if (probe) DestroyWindow(probe);
    SetThreadDpiAwarenessContext(previous);
    return dpi;
}

static void resize_wallpaper(WallpaperView *view, DesktopDisplay display, int symbol_size) {
    RECT old = view->display.bounds, work = view->display.work;
    int scene_size = view->renderer.style.font_size;
    int old_size = view->symbol_size ? view->symbol_size : scene_size;
    int new_size = symbol_size ? symbol_size : scene_size;
    view->symbol_size = symbol_size;
    view->display = display;
    if (!view->window) return;
    RECT bounds = display.bounds;
    if (!parent_covers_display(GetParent(view->window), bounds) ||
        (!EqualRect(&old, &bounds) && !place_wall(view, NULL, SWP_NOZORDER))) {
        close_wall(view);
        return;
    }
    UINT dpi = wallpaper_dpi(view->window, bounds);
    BOOL resize = old_size != new_size || bounds.right - bounds.left != old.right - old.left ||
        bounds.bottom - bounds.top != old.bottom - old.top ||
        display.work.bottom - bounds.top != work.bottom - old.top ||
        (dpi && dpi != view->dpi);
    if (!resize) return;
    if (dpi) view->dpi = dpi;
    reset_mouse_input(view);
    if (view->weather_map_active) {
        weather_wallpaper_open(view->window, g.ini, view->weather_camera, view->dpi);
        return;
    }
    if (view->legacy) {
        if (g.alchemy_views == 1)
            legacy_visualizer_resize(view->legacy, bounds.right - bounds.left, bounds.bottom - bounds.top);
        InvalidateRect(view->window, NULL, FALSE);
        return;
    }
    if (view->loaded) prepare_view(view, TRUE);
}

static BOOL sync_wallpaper_settings(const EngineSettings *engine, const BY_HANDLE_FILE_INFORMATION *revision) {
    DesktopDisplays displays = {0};
    MonitorProfiles profiles = {0};
    if (engine ? engine->enabled : g.enabled) {
        BY_HANDLE_FILE_INFORMATION current;
        if (!revision && read_settings_revision(&current)) revision = &current;
        BOOL ready = revision && monitor_profiles_read(g.ini, &profiles) &&
            desktop_displays_read(&displays) && settings_read_current(revision);
        if (!ready) {
            desktop_displays_free(&displays);
            monitor_profiles_free(&profiles);
            SetTimer(g.ctl, TM_REATTACH, 2000, NULL);
            return FALSE;
        }
    } else if (revision && !settings_read_current(revision)) {
        return FALSE;
    }
    return sync_displays(engine, displays, profiles);
}

static BOOL sync_displays(const EngineSettings *engine, DesktopDisplays displays, MonitorProfiles profiles) {
    if (engine) apply_engine(engine);
    WallpaperView *remaining = g.views;
    HWND existing_parent = NULL;
    for (WallpaperView *view = remaining; view && !existing_parent; view = view->next)
        if (view->window) existing_parent = GetParent(view->window);
    g.views = NULL;
    WallpaperView **tail = &g.views;
    HWND parent = NULL, icons = NULL;
    BOOL attachment_attempted = FALSE, retry = FALSE;
    for (size_t i = 0; i < displays.count; i++) {
        DesktopDisplay *display = &displays.items[i];
        const MonitorProfile *profile = monitor_profile_find(&profiles, display->identity);
        if (!monitor_display_enabled(&profiles, display)) continue;
        int symbol_size = profile ? profile->symbol_size : 0;
        WallpaperView **match = &remaining;
        while (*match && !same_display(&(*match)->display, display)) match = &(*match)->next;
        WallpaperView *view = *match;
        if (view) {
            *match = view->next;
            resize_wallpaper(view, *display, symbol_size);
        } else {
            view = calloc(1, sizeof *view);
            if (!view) { retry = TRUE; continue; }
            view->display = *display;
            view->symbol_size = symbol_size;
            initialize_view(view);
        }
        view->next = NULL;
        *tail = view;
        tail = &view->next;
        WCHAR section[MONITOR_SECTION_LENGTH] = L"";
        if (!profiles.shared && profile) monitor_profile_section(profile->number, section, TRUE);
        wcscpy(view->profile, section);
        unsigned wallpaper = profiles.shared ? profiles.wallpaper_scene : profile ? profile->wallpaper_scene : 0;
        if (discover_wallpaper_entry(wallpaper) == SIZE_MAX) wallpaper = 0;
        if (wallpaper == ID_DISCOVER_WORLD_WEATHER) {
            WCHAR weather_section[MONITOR_SECTION_LENGTH] = L"monitors";
            if (!profiles.shared && profile) monitor_profile_section(profile->number, weather_section, FALSE);
            view->weather_camera = weather_camera_read(g.ini, weather_section);
        }
        if (wallpaper != view->wallpaper_scene) {
            view->wallpaper_scene = wallpaper;
            view->loaded = FALSE;
            view->legacy_failed = FALSE;
            reset_mouse_input(view);
        }
        if (!view->window) {
            if (!attachment_attempted) {
                parent = desktop_parent(&icons, parent_covers_display(existing_parent, display->bounds)
                    ? existing_parent : NULL);
                attachment_attempted = TRUE;
            }
            if (!parent || !attach(view, parent, icons)) retry = TRUE;
            else view->loaded = FALSE;
        }
    }
    while (remaining) {
        WallpaperView *next = remaining->next;
        destroy_view(remaining);
        remaining = next;
    }
    desktop_displays_free(&displays);
    monitor_profiles_free(&profiles);
    if (g.alchemy_start) {
        WallpaperView *waiting = g.views;
        while (waiting && !needs_alchemy(waiting)) waiting = waiting->next;
        if (!waiting) cancel_host_alchemy();
    }
    if (retry) SetTimer(g.ctl, TM_REATTACH, preparing_desktop ? 1000 : 2000, NULL);
    else {
        preparing_desktop = NULL;
        // Placement can synchronously queue a further DPI change.
        if (!g.topology) KillTimer(g.ctl, TM_REATTACH);
    }
    update_coverage();
    return TRUE;
}

static BOOL sync_wallpaper(void) {
    return sync_wallpaper_settings(NULL, NULL);
}

static void CALLBACK on_win_event(HWINEVENTHOOK hk, DWORD ev, HWND h, LONG obj, LONG child, DWORD tid, DWORD ms) {
    if (obj != OBJID_WINDOW || !h || GetAncestor(h, GA_ROOT) != h) return;  /* лише вікна верхнього рівня */
    if (!g.coverage_pending) g.coverage_pending = SetTimer(g.ctl, TM_OCCLUDE, 150, NULL) != 0;
}

/* ───────────── кадр і розкладка ───────────── */

static void update_mouse_input(WallpaperView *view, POINT screen) {
    int px = screen.x - view->display.bounds.left, py = screen.y - view->display.bounds.top;
    double x = (double)px / max(1, view->renderer.cell_width);
    double y = (double)py / max(1, view->renderer.cell_height);
    int rows = view->wallpaper_scene ? view->renderer.rows : view->renderer.visible_rows;
    BOOL inside = px >= 0 && py >= 0
        && x < view->renderer.cols && y < rows;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);

    if (inside && view->mouse.frame.inside) {
        double dx = x - view->mouse.frame.x, dy = y - view->mouse.frame.y;
        if (dx != 0 || dy != 0) {
            double elapsed = view->mouse.has_last_move
                ? (double)(now.QuadPart - view->mouse.last_move.QuadPart) / g.qpf.QuadPart
                : 0;
            view->mouse.frame.dx += dx;
            view->mouse.frame.dy += dy;
            view->mouse.frame.moved = TRUE;
            if (elapsed > 0.001) {
                double vx = dx / elapsed, vy = dy / elapsed;
                if (vx * vx + vy * vy > view->mouse.frame.vx * view->mouse.frame.vx + view->mouse.frame.vy * view->mouse.frame.vy) {
                    view->mouse.frame.vx = vx;
                    view->mouse.frame.vy = vy;
                }
            }
        }
    }
    if (inside) {
        view->mouse.frame.x = x;
        view->mouse.frame.y = y;
        if (view->mouse.frame.left_down) {
            view->mouse.frame.drag_x = x;
            view->mouse.frame.drag_y = y;
        }
    }
    view->mouse.frame.inside = inside;
    view->mouse.last_move = now;
    view->mouse.has_last_move = TRUE;
}

static BOOL cursor_over_desktop(POINT p) {
    HWND window = WindowFromPoint(p);
    HWND root = window ? GetAncestor(window, GA_ROOT) : NULL;
    WCHAR class_name[32];
    if (!root || !GetClassNameW(root, class_name, ARRAYSIZE(class_name))) return FALSE;
    return !wcscmp(class_name, L"Progman") || !wcscmp(class_name, L"WorkerW");
}

static void route_mouse_input(POINT point, BOOL over_desktop, WPARAM message, int wheel_delta) {
    WallpaperView *view = NULL;
    if (over_desktop) {
        for (WallpaperView *candidate = g.views; candidate; candidate = candidate->next) {
            if (candidate->running && PtInRect(&candidate->display.work, point)) {
                view = candidate;
                break;
            }
        }
    }
    if (message == WM_MOUSEWHEEL) {
        if (view) view->mouse.frame.wheel += (double)wheel_delta / WHEEL_DELTA;
        return;
    }
    if (g.pointer_view && g.pointer_view != view) {
        WallpaperView *previous = g.pointer_view;
        double wheel = previous->mouse.frame.wheel;
        reset_mouse_input(previous);
        previous->mouse.frame.wheel = wheel;
    }
    g.pointer_view = view;
    if (!view) return;
    update_mouse_input(view, point);
    SceneInput *input = &view->mouse.frame;
    if (message == WM_LBUTTONDOWN && input->inside) {
        input->left_down = input->pressed = TRUE;
        input->released = FALSE;
        input->press_x = input->drag_x = input->x;
        input->press_y = input->drag_y = input->y;
    } else if (message == WM_LBUTTONUP && input->left_down) {
        input->left_down = FALSE;
        input->released = input->inside;
    }
}

// Raw input lets Windows move the pointer without waiting for Settings or scene loads.
static void route_raw_mouse(const RAWMOUSE *mouse, POINT point, BOOL desktop) {
    USHORT flags = mouse->usButtonFlags;
    if (flags & RI_MOUSE_LEFT_BUTTON_DOWN) route_mouse_input(point, desktop, WM_LBUTTONDOWN, 0);
    if (flags & RI_MOUSE_LEFT_BUTTON_UP) route_mouse_input(point, desktop, WM_LBUTTONUP, 0);
    if (!(flags & (RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_LEFT_BUTTON_UP)) &&
        (mouse->lLastX || mouse->lLastY || (mouse->usFlags & MOUSE_MOVE_ABSOLUTE)))
        route_mouse_input(point, desktop, WM_MOUSEMOVE, 0);
    if (flags & RI_MOUSE_WHEEL)
        route_mouse_input(point, desktop, WM_MOUSEWHEEL, (SHORT)mouse->usButtonData);
}

static void read_mouse_input(HRAWINPUT handle) {
    RAWINPUT input;
    UINT size = sizeof input;
    if (!g.running || !g.mouse_registered || !g.mouse_interactions || g.screen_saver ||
        GetRawInputData(handle, RID_INPUT, &input, &size, sizeof input.header) == (UINT)-1 ||
        input.header.dwType != RIM_TYPEMOUSE) return;
    // Use the event's screen position, including negative monitor coordinates.
    DWORD pos = GetMessagePos();
    POINT point = { GET_X_LPARAM(pos), GET_Y_LPARAM(pos) };
    route_raw_mouse(&input.data.mouse, point, cursor_over_desktop(point));
}

static void update_mouse_registration(void) {
    BOOL needed = g.enabled && g.mouse_interactions && !g.screen_saver;
    if (needed != g.mouse_registered) {
        RAWINPUTDEVICE mouse = { HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_MOUSE,
                                 needed ? RIDEV_INPUTSINK : RIDEV_REMOVE, needed ? g.ctl : NULL };
        if (RegisterRawInputDevices(&mouse, 1, sizeof mouse)) g.mouse_registered = needed;
    }
    if (!needed) {
        for (WallpaperView *view = g.views; view; view = view->next) reset_mouse_input(view);
        g.pointer_view = NULL;
    }
}

static BOOL update_preview_bounds(WallpaperView *view) {
    RECT bounds;
    if (!GetClientRect(g.preview_parent, &bounds) || GetParent(view->window) != g.preview_parent) {
        PostMessageW(g.ctl, WM_CLOSE, 0, 0);
        return FALSE;
    }
    if (IsRectEmpty(&bounds)) return FALSE;
    if (!EqualRect(&view->display.bounds, &bounds)) {
        view->display.work = view->display.bounds = bounds;
        SetWindowPos(view->window, NULL, 0, 0, bounds.right, bounds.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
        if (scene_resize_renderer(&view->runtime, render_target(view))) scene_reinitialize(&view->runtime);
    }
    return TRUE;
}

static BOOL world_awaiting_first_frame(const WallpaperView *view) {
    return view->wallpaper_scene == IDR_DISCOVER_WORLD && !view->renderer.raster &&
        discover_world_creating(&view->runtime);
}

static BOOL world_retry_requested(const WallpaperView *view) {
    return view->wallpaper_scene == IDR_DISCOVER_WORLD && !view->runtime.lua &&
        view->loaded && view->world_attempt != discover_world_generation();
}

static void tick(void) {
    if (!g.running) return;
    if (!g.settings_moving) arm_frame_timer();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double t = (double)(now.QuadPart - g.t0.QuadPart) / g.qpf.QuadPart;
    double max_dt = max(0.1, 2.0 / target_fps());
    LegacyAudio legacy_audio;
    if (g.audio) wallpaper_audio_read(g.audio, &legacy_audio);
    if (g.legacy_audio && g.alchemy && !legacy_visualizer_frame(g.alchemy, g.audio ? &legacy_audio : NULL, t)) {
        for (WallpaperView *view = g.views; view; view = view->next) {
            if (!view->legacy) continue;
            release_alchemy(view);
            view->legacy_failed = TRUE;
            load_scene(view);
        }
    }
    for (WallpaperView *view = g.views; view; view = view->next) {
        if (!view->running || !view->window || (g.preview_parent && !update_preview_bounds(view))) continue;
        if (view->preparing || needs_alchemy(view)) continue;
        if (world_retry_requested(view)) {
            request_scene(view);
            continue;
        }
        if (view->legacy) {
            RECT bounds = view->display.bounds;
            HDC dc = GetDC(view->window);
            if (dc) {
                legacy_visualizer_present(view->legacy, dc, bounds.right - bounds.left, bounds.bottom - bounds.top);
                ReleaseDC(view->window, dc);
            }
            continue;
        }
        if (!view->renderer.back) continue;
        double dt = (double)(now.QuadPart - view->previous_frame.QuadPart) / g.qpf.QuadPart;
        view->previous_frame = now;
        SceneInput *input = &view->mouse.frame;
        scene_frame(&view->runtime, t, min(dt, max_dt), input, g.mouse_interactions && !g.screen_saver);
        if (view->wallpaper_scene == IDR_DISCOVER_WORLD && view->runtime.lua && !view->runtime.running) {
            view->world_attempt = discover_world_generation();
            scene_close(&view->runtime);
        }
        input->dx = input->dy = input->vx = input->vy = 0;
        input->wheel = 0;
        input->pressed = input->released = input->moved = FALSE;
        if (world_awaiting_first_frame(view)) continue;
        HDC dc = GetDC(view->window);
        if (dc) {
            renderer_present(&view->renderer, dc);
            ReleaseDC(view->window, dc);
        }
    }
}

static void schedule_topology(HWND controller) {
    g.topology = TRUE;
    if (g.reload) g.reload_again = TRUE;
    if (!SetTimer(controller, TM_REATTACH, 200, NULL)) check_reload();
}

static void relayout(void) {
    if (!g.screen_saver && !g.preview_parent) {
        g.topology = TRUE;
        check_reload();
        return;
    }
    int previous = target_fps();
    g.refresh_hz = primary_refresh_hz();
    if (target_fps() != previous) set_running(TRUE);
    if (g.preview_parent) return;
    update_screensaver_monitor();
    WallpaperView *view = &g.saver;
    RECT bounds = view->display.bounds;
    if (view->window)
        SetWindowPos(view->window, HWND_TOPMOST, bounds.left, bounds.top, bounds.right - bounds.left,
                     bounds.bottom - bounds.top, SWP_NOACTIVATE);
    if (scene_resize_renderer(&view->runtime, render_target(view))) scene_reinitialize(&view->runtime);
}

/* ───────────── віконні процедури ───────────── */

static LRESULT CALLBACK wall_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        const CREATESTRUCTW *create = (const CREATESTRUCTW *)l;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)create->lpCreateParams);
    }
    WallpaperView *view = (WallpaperView *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!view) return DefWindowProcW(h, m, w, l);
    BOOL full_screen = g.screen_saver && !g.preview_parent;
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST:
        return full_screen ? HTCLIENT : HTTRANSPARENT;
    case WM_SETCURSOR:
        if (full_screen) {
            SetCursor(NULL);
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE:
        if (full_screen) {
            POINT p;
            if (GetCursorPos(&p) &&
                (abs(p.x - g.input_origin.x) >= 4 || abs(p.y - g.input_origin.y) >= 4))
                PostMessageW(g.ctl, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN:
    case WM_MOUSEWHEEL:
        if (full_screen) {
            PostMessageW(g.ctl, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
    case WM_LBUTTONDOWN:
        if (full_screen) {
            PostMessageW(g.ctl, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
    case WM_LBUTTONUP:
        if (full_screen) {
            PostMessageW(g.ctl, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        if (view->legacy) {
            RECT bounds = view->display.bounds;
            legacy_visualizer_present(view->legacy, dc, bounds.right - bounds.left, bounds.bottom - bounds.top);
        } else if (!view->preparing && world_awaiting_first_frame(view)) {
            RECT bounds;
            GetClientRect(h, &bounds);
            HBITMAP preview = discover_thumbnail(discover_wallpaper_entry(IDR_DISCOVER_WORLD));
            discover_paint_thumbnail(dc, &bounds, preview);
            if (preview) DeleteObject(preview);
        } else {
            view->renderer.full_redraw = TRUE;
            renderer_present(&view->renderer, dc);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DPICHANGED:
    case WM_DPICHANGED_AFTERPARENT:
        if (!g.screen_saver) schedule_topology(g.ctl);
        return 0;
    case WM_DESTROY:
        if (h == view->window) {
            view->weather_map_active = FALSE;
            view->window = NULL;
            reset_mouse_input(view);
            set_running(FALSE);
            if (g.screen_saver) PostMessageW(g.ctl, WM_CLOSE, 0, 0);
            else SetTimer(g.ctl, TM_REATTACH, 1000, NULL);
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static BOOL world_creating(const WCHAR *display_identity) {
    for (WallpaperView *view = g.views; view; view = view->next) {
        if (view->window &&
            (!display_identity || !wcscmp(display_identity, view->display.identity)) &&
            (view->preparing ? view->wallpaper_scene == IDR_DISCOVER_WORLD :
             discover_world_creating(&view->runtime) || world_retry_requested(view))) return TRUE;
    }
    return FALSE;
}

static void poll_host_alchemy(void) {
    LegacyVisualizer *ready = NULL;
    if (!legacy_visualizer_poll_start(&g.alchemy_start, &ready)) return;
    KillTimer(g.ctl, TM_ALCHEMY);
    // Recheck the current assignments. No worker holds a view or HWND.
    for (WallpaperView *view = g.views; view; view = view->next) {
        if (!needs_alchemy(view)) continue;
        if (ready && !g.alchemy) {
            RECT bounds = view->display.bounds;
            legacy_visualizer_resize(ready, bounds.right - bounds.left, bounds.bottom - bounds.top);
            g.alchemy = ready;
            ready = NULL;
        }
        view->legacy_failed = !g.alchemy;
        load_scene(view);
    }
    legacy_visualizer_destroy(ready);
}

static void apply_prepared_alchemy(LegacyVisualizer *visualizer) {
    cancel_host_alchemy();
    if (legacy_visualizer_ready(g.alchemy)) {
        legacy_visualizer_destroy(visualizer);
    } else {
        LegacyVisualizer *previous = g.alchemy;
        g.alchemy = visualizer;
        for (WallpaperView *view = g.views; view; view = view->next)
            if (view->legacy) view->legacy = visualizer;
        legacy_visualizer_destroy(previous);
    }
    g.alchemy_applying = TRUE;
    check_reload();
}

static void finish_alchemy_apply(void) {
    // A previous activation failure is retryable even if the saved ID is unchanged.
    for (WallpaperView *view = g.views; view; view = view->next)
        if (view->window && view->wallpaper_scene == ID_DISCOVER_LEGACY_ALCHEMY && !view->legacy) {
            view->legacy_failed = FALSE;
            load_scene(view);
        }
    g.alchemy_applying = FALSE;
    if (!g.alchemy_views) {
        legacy_visualizer_destroy(g.alchemy);
        g.alchemy = NULL;
    }
}

static void finish_reload(void) {
    Reload *reload = g.reload;
    if (!reload || !InterlockedCompareExchange(&reload->done, 0, 0)) return;
    KillTimer(g.ctl, TM_APPLY);
    g.reload = NULL;
    if (g.reload_again || (reload->ready && !settings_read_current(&reload->revision))) {
        g.topology |= reload->topology;
        g.reload_again = FALSE;
        check_reload();
    } else if (!reload->ready) {
        if (reload->topology) SetTimer(g.ctl, TM_REATTACH, 2000, NULL);
        if (g.alchemy_applying) finish_alchemy_apply();
        schedule_file_reload();
    } else {
        apply_reload(reload);
        if (g.alchemy_applying) finish_alchemy_apply();
    }
    release_reload(reload);
    if (g.scene_ready && !g.reload) PostMessageW(g.ctl, WM_SCENE_READY, 0, 0);
}

static HWND show_settings(SettingsReloadFn reload) {
    BOOL screensaver_enabled = FALSE;
    if (!ASCIIWALL_DEV && !screensaver_get(&screensaver_enabled)) {
        MessageBoxW(g.ctl, L"Could not read the Windows screensaver setting.",
                    L"AsciiWall", MB_OK | MB_ICONERROR);
        return NULL;
    }
    const SettingsDiscoverActions discover = { world_creating, reload ? apply_prepared_alchemy : NULL };
    return settings_ui_show(g.ctl, g.ini, reload, ASCIIWALL_DEV ? NULL : autostart_set,
                            ASCIIWALL_DEV ? NULL : autostart_get,
                            ASCIIWALL_DEV ? NULL : screensaver_set, screensaver_enabled, screensaver_start_now, &discover);
}

static BOOL add_tray_icon(void) {
    memset(&g.tray, 0, sizeof g.tray);
    g.tray.cbSize = sizeof g.tray;
    g.tray.hWnd = g.ctl;
    g.tray.uID = ID_TRAY_ICON;
    g.tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g.tray.uCallbackMessage = WM_APP_TRAY;
    g.tray.hIcon = LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                              GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    if (!g.tray.hIcon) g.tray.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wcscpy(g.tray.szTip, ASCIIWALL_LABEL L" - animated ASCII wallpaper");
    g.tray_added = Shell_NotifyIconW(NIM_ADD, &g.tray);
    return g.tray_added;
}

static void show_tray_menu(void) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, ID_TRAY_SETTINGS, L"Settings");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Exit AsciiWall");
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(g.ctl);
    UINT cmd = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD,
                              p.x, p.y, 0, g.ctl, NULL);
    DestroyMenu(menu);
    PostMessageW(g.ctl, WM_NULL, 0, 0);
    if (cmd == ID_TRAY_SETTINGS) show_settings(check_reload);
    if (cmd == ID_TRAY_EXIT) PostMessageW(g.ctl, WM_CLOSE, 0, 0);
}

static LRESULT CALLBACK ctl_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_APP_TRAY) {
        if (l == WM_LBUTTONDBLCLK) show_settings(check_reload);
        else if (l == WM_RBUTTONUP || l == WM_CONTEXTMENU) show_tray_menu();
        return 0;
    }
    if (m == WM_SCENE_READY) {
        poll_scenes();
        return 0;
    }
    if (m == WM_RELOAD_READY) {
        finish_reload();
        return 0;
    }
    if (m == WM_APP_SETTINGS) {
        if (show_settings(check_reload) && w) settings_ui_open_screensaver();
        return 0;
    }
    if (m == WM_SETTINGS_MOVING) {
        if (g.settings_moving == (w != 0)) return 0;
        // The native move loop dispatches window timers but cannot wait on frame_timer.
        if (!w) KillTimer(h, TM_MOVING);
        g.settings_moving = w != 0;
        set_running(TRUE);
        return 0;
    }
    switch (m) {
    case WM_TIMER:
        if (w == TM_APPLY) {
            finish_reload();
            return 0;
        }
        if (w == TM_SCENE) {
            poll_scenes();
            return 0;
        }
        if (w == TM_ALCHEMY) {
            poll_host_alchemy();
            return 0;
        }
        if (w == TM_MOVING) {
            if (g.settings_moving) tick();
            return 0;
        }
        KillTimer(h, w);
        if (w == TM_OCCLUDE) {
            g.coverage_pending = FALSE;
            update_coverage();
        }
        if (w == TM_RELOAD && !g.reload) check_reload();
        if (w == TM_WEATHER)  weather_tick();
        if (w == TM_REATTACH) relayout();
        return 0;
    case WM_INPUT:
        read_mouse_input((HRAWINPUT)l);
        return DefWindowProcW(h, m, w, l);
    case WM_WTSSESSION_CHANGE:
        if (w == WTS_SESSION_LOCK)   g.locked = TRUE;
        if (w == WTS_SESSION_UNLOCK) g.locked = FALSE;
        set_running(FALSE);
        return 0;
    case WM_POWERBROADCAST:
        if (!g.screen_saver && w == PBT_APMRESUMEAUTOMATIC) SetTimer(h, TM_REATTACH, 300, NULL);
        if (w == PBT_POWERSETTINGCHANGE && l) {
            const POWERBROADCAST_SETTING *s = (const POWERBROADCAST_SETTING *)l;
            DWORD v;
            if (s->DataLength != sizeof v) return TRUE;
            memcpy(&v, s->Data, sizeof v);
            if (!memcmp(&s->PowerSetting, &kDisplayState, sizeof(GUID))) g.display_off = (v == 0);
            if (!memcmp(&s->PowerSetting, &kAcDc, sizeof(GUID)))         g.on_battery  = (v != 0);
            set_running(TRUE);
        }
        return TRUE;
    case WM_DISPLAYCHANGE:
        if (g.screen_saver) relayout();
        else schedule_topology(h);
        return 0;
    case WM_DEVICECHANGE:
        if (!g.screen_saver && w == DBT_DEVNODES_CHANGED) schedule_topology(h);
        return TRUE;
    case WM_SETTINGCHANGE:
        if (w == SPI_SETWORKAREA) {
            if (g.screen_saver) relayout();
            else schedule_topology(h);
        }
        return 0;
    case WM_ENDSESSION:
        if (w && (l & ENDSESSION_CLOSEAPP)) DestroyWindow(h);
        return 0;
    case WM_CLOSE:
        if (!settings_ui_defer_exit()) DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        preparing_desktop = NULL;
        if (g.tray_added) Shell_NotifyIconW(NIM_DELETE, &g.tray);
        g.tray_added = FALSE;
        settings_ui_close();
        PostQuitMessage(0);
        return 0;
    }
    if (!g.screen_saver && g.msg_taskbar && m == g.msg_taskbar) { /* Explorer перезапустився */
        preparing_desktop = NULL;
        for (WallpaperView *view = g.views; view; view = view->next) close_wall(view);
        set_running(FALSE);
        if (!add_tray_icon())
            MessageBoxW(NULL, L"Could not restore the AsciiWall tray icon.", L"AsciiWall",
                        MB_OK | MB_ICONERROR);
        SetTimer(h, TM_REATTACH, 1000, NULL);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static BOOL command_has_argument(int count, LPWSTR *arguments, const WCHAR *expected) {
    for (int i = 1; i < count; i++) {
        if (lstrcmpiW(arguments[i], expected) == 0) return TRUE;
    }
    return FALSE;
}

static BOOL find_preview_parent(int count, LPWSTR *arguments, HWND *parent) {
    for (int i = 1; i < count; i++) {
        const WCHAR *value;
        if (!_wcsicmp(arguments[i], L"/p"))
            value = i + 1 < count ? arguments[i + 1] : L"";
        else if (!_wcsnicmp(arguments[i], L"/p:", 3))
            value = arguments[i] + 3;
        else
            continue;
        if (*value < L'0' || *value > L'9') return FALSE;
        WCHAR *end;
        unsigned long long handle = wcstoull(value, &end, 10);
        if (*end || handle > UINTPTR_MAX) return FALSE;
        *parent = (HWND)(UINT_PTR)handle;
        return IsWindow(*parent);
    }
    return TRUE;
}

static BOOL has_screensaver_config_argument(int count, LPWSTR *arguments) {
    for (int i = 1; i < count; i++)
        if (!_wcsicmp(arguments[i], L"/c") || !_wcsnicmp(arguments[i], L"/c:", 3)) return TRUE;
    return FALSE;
}

static int run_standalone_settings(BOOL saver_page) {
    HWND settings = show_settings(NULL);
    if (!settings) return 1;
    if (saver_page) settings_ui_open_screensaver();
    MSG message;
    while (IsWindow(settings)) {
        BOOL received = GetMessageW(&message, NULL, 0, 0);
        if (received <= 0) return received < 0;
        if (!settings_ui_translate(&message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, PWSTR cmd, int show) {
    int count = 0;
    LPWSTR *arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments) return 1;
    if (count == 2 && command_has_argument(count, arguments, L"--environment")) {
        LocalFree(arguments);
        puts(ASCIIWALL_ENVIRONMENT);
        return 0;
    }
    if (!ASCIIWALL_DEV) store_update_init();
    int alchemy_worker = legacy_visualizer_worker(count, arguments);
    if (alchemy_worker >= 0) {
        LocalFree(arguments);
        return alchemy_worker;
    }
    BOOL preview_valid = find_preview_parent(count, arguments, &g.preview_parent);
    BOOL open_settings = command_has_argument(count, arguments, L"--settings");
    BOOL screen_saver = g.preview_parent || command_has_argument(count, arguments, L"/s") ||
        command_has_argument(count, arguments, L"--screensaver");
    BOOL configure_saver = !screen_saver && has_screensaver_config_argument(count, arguments);
    BOOL quit = command_has_argument(count, arguments, L"--quit");
    BOOL remove_saver = command_has_argument(count, arguments, L"--screensaver-uninstall");
    BOOL install = command_has_argument(count, arguments, L"--install");
    BOOL uninstall = command_has_argument(count, arguments, L"--uninstall");
    BOOL startup_status = command_has_argument(count, arguments, L"--startup-status");
    LocalFree(arguments);
    if (!preview_valid) return 1;
    if (startup_status) {
        BOOL enabled;
        return !autostart_get(&enabled) ? 2 : enabled ? 0 : 1;
    }
    if (quit) {
        HWND h = FindWindowW(CLS_CTL, NULL);
        return h && !PostMessageW(h, WM_CLOSE, 0, 0) ? 1 : 0;
    }
    if (remove_saver) return screensaver_set(FALSE) ? 0 : 1;
    if (install) return autostart_set(TRUE) ? 0 : 1;
    if (uninstall) return autostart_set(FALSE) ? 0 : 1;
    if (open_settings || configure_saver) {
        HWND existing = FindWindowW(CLS_CTL, NULL);
        if (existing && PostMessageW(existing, WM_APP_SETTINGS, configure_saver, 0)) return 0;
    }

    BOOL standalone_settings = configure_saver;
    if (g.preview_parent) {
        if (!SetThreadDpiAwarenessContext(GetWindowDpiAwarenessContext(g.preview_parent))) return 1;
    } else {
        /* Only one wallpaper or full-screen saver may own the desktop at a time.
         * A Settings request can still edit its own profile in the other mode. */
        if (!configure_saver) {
            HANDLE lock = CreateMutexW(NULL, FALSE,
                screen_saver ? L"Local\\AsciiWall.ScreenSaver" : L"Local\\AsciiWall");
            if (!lock) return 1;
            if (GetLastError() == ERROR_ALREADY_EXISTS) {
                CloseHandle(lock);
                if (screen_saver || !open_settings) return 0;
                standalone_settings = TRUE;
            }
        }
        if (standalone_settings) {
            if (!CreateMutexW(NULL, FALSE, L"Local\\" ASCIIWALL_PROFILE L".ScreenSaverSettings")) return 1;
            if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
        }
    }

    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
#ifdef PROCESS_POWER_THROTTLING_CURRENT_VERSION                       /* EcoQoS / «режим ефективності» */
    PROCESS_POWER_THROTTLING_STATE pt = { PROCESS_POWER_THROTTLING_CURRENT_VERSION,
        PROCESS_POWER_THROTTLING_EXECUTION_SPEED, PROCESS_POWER_THROTTLING_EXECUTION_SPEED };
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &pt, sizeof pt);
#endif

    GetModuleFileNameW(NULL, g.dir, MAX_PATH);
    *wcsrchr(g.dir, L'\\') = 0;
    if (!initialize_settings_path()) {
        MessageBoxW(NULL,
                    L"Could not initialize %APPDATA%\\" ASCIIWALL_PROFILE L"\\settings.ini. "
                    L"Make sure the app's settings.ini is beside the executable and that your user profile is writable.",
                    L"AsciiWall", MB_OK | MB_ICONERROR);
        return 1;
    }

    if (!screen_saver && !settings_ui_init(hi)) {
        MessageBoxW(NULL, L"Could not initialize the settings controls.", L"AsciiWall",
                    MB_OK | MB_ICONERROR);
        return 1;
    }
    if (standalone_settings) return run_standalone_settings(configure_saver);
    if (!screen_saver) refresh_windows_package_registrations();

    WNDCLASSW wc = { 0 };
    wc.hInstance = hi;
    wc.lpfnWndProc = ctl_proc;  wc.lpszClassName = CLS_CTL;  RegisterClassW(&wc);
    if (screen_saver) {
        wc.lpszClassName = CLS_SAVER_CTL;
        RegisterClassW(&wc);
    }
    wc.lpfnWndProc = wall_proc; wc.lpszClassName = CLS_WALL; wc.style = CS_OWNDC; RegisterClassW(&wc);
    /* Приховане керуюче вікно: ніколи не показується, тож у панелі задач нічого немає */
    g.ctl = CreateWindowExW(WS_EX_TOOLWINDOW, screen_saver ? CLS_SAVER_CTL : CLS_CTL,
                            L"AsciiWall", WS_POPUP, 0, 0, 0, 0, NULL, NULL, hi, NULL);
    if (!screen_saver) g.msg_taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    if (!screen_saver && !add_tray_icon())
        MessageBoxW(NULL, L"Could not create the AsciiWall tray icon. You can still open settings with --settings.",
                    L"AsciiWall", MB_OK | MB_ICONERROR);

    QueryPerformanceFrequency(&g.qpf); QueryPerformanceCounter(&g.t0);
    g.frame_timer = create_frame_timer();

    g.refresh_hz = primary_refresh_hz();
    g.screen_saver = screen_saver;
    BY_HANDLE_FILE_INFORMATION revision;
    BOOL ready = read_settings_revision(&revision);
    EngineSettings engine = read_ini(ready);
    if (ready && settings_read_current(&revision)) g.ini_revision = revision;
    else {
        engine = read_ini(FALSE);
        SetTimer(g.ctl, TM_RELOAD, 300, NULL);
    }
    apply_engine(&engine);
    SYSTEM_POWER_STATUS power;
    if (GetSystemPowerStatus(&power)) g.on_battery = power.ACLineStatus == 0;
    if (screen_saver) {
        initialize_view(&g.saver);
        g.views = &g.saver;
        if (!create_screensaver_window()) {
            if (!g.preview_parent)
                MessageBoxW(NULL, L"Could not create the AsciiWall screensaver window.",
                            L"AsciiWall", MB_OK | MB_ICONERROR);
            DestroyWindow(g.ctl);
            return 1;
        }
    } else {
        sync_wallpaper();
    }
    update_mouse_registration();
    configure_live_conditions(FALSE, TRUE);
    g.scene_time = file_time(g.scene);
    if (screen_saver) {
        HWND window = g.saver.window;
        ShowWindow(window, g.preview_parent ? SW_SHOWNOACTIVATE : SW_SHOW);
        UpdateWindow(window);
        if (!g.preview_parent) {
            SetForegroundWindow(window);
            SetFocus(window);
            SetCursor(NULL);
        }
    }

    RegisterPowerSettingNotification(g.ctl, &kAcDc, DEVICE_NOTIFY_WINDOW_HANDLE);
    if (!screen_saver) {
        WTSRegisterSessionNotification(g.ctl, NOTIFY_FOR_THIS_SESSION);
        RegisterPowerSettingNotification(g.ctl, &kDisplayState, DEVICE_NOTIFY_WINDOW_HANDLE);
        static const DWORD ev[][2] = {
            { EVENT_SYSTEM_FOREGROUND,     EVENT_SYSTEM_FOREGROUND },
            { EVENT_SYSTEM_MOVESIZEEND,    EVENT_SYSTEM_MOVESIZEEND },
            { EVENT_SYSTEM_MINIMIZESTART,  EVENT_SYSTEM_MINIMIZEEND },
            { EVENT_OBJECT_SHOW,           EVENT_OBJECT_HIDE },
            { EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE },
            { EVENT_OBJECT_CLOAKED,        EVENT_OBJECT_UNCLOAKED },
        };
        for (int i = 0; i < 6; i++)
            SetWinEventHook(ev[i][0], ev[i][1], NULL, on_win_event, 0, 0,
                            WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    }
    g.dir_watch = FindFirstChangeNotificationW(g.dir, TRUE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME);
    g.ini_watch = FindFirstChangeNotificationW(g.config_dir, TRUE,
        FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME);
    set_running(TRUE);
    if (open_settings && !screen_saver) PostMessageW(g.ctl, WM_APP_SETTINGS, 0, 0);

    /* Головний цикл: без опитування. У паузі таймер скасовано — потік спить. */
    MSG msg;
    for (;;) {
        HANDLE hs[3];
        DWORD n = 0, dir_watch_index = MAXDWORD, ini_watch_index = MAXDWORD;
        hs[n++] = g.frame_timer;
        if (g.dir_watch != INVALID_HANDLE_VALUE) {
            dir_watch_index = n;
            hs[n++] = g.dir_watch;
        }
        if (g.ini_watch != INVALID_HANDLE_VALUE) {
            ini_watch_index = n;
            hs[n++] = g.ini_watch;
        }
        DWORD r = MsgWaitForMultipleObjectsEx(n, hs, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (r == WAIT_FAILED) break;
        if (r == WAIT_OBJECT_0) tick();
        else if (dir_watch_index != MAXDWORD && r == WAIT_OBJECT_0 + dir_watch_index) {
            FindNextChangeNotification(g.dir_watch);
            schedule_file_reload();          /* редактори пишуть файл кількома кроками */
        }
        else if (ini_watch_index != MAXDWORD && r == WAIT_OBJECT_0 + ini_watch_index) {
            FindNextChangeNotification(g.ini_watch);
            schedule_file_reload();
        }
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            if (settings_ui_translate(&msg)) continue;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
    }
done:
    if (g.reload) release_reload(g.reload);
    cancel_host_alchemy();
    CancelWaitableTimer(g.frame_timer);
    wallpaper_audio_stop(g.audio);
    g.audio = NULL;
    g.mouse_interactions = FALSE;
    update_mouse_registration();
    if (g.dir_watch != INVALID_HANDLE_VALUE) FindCloseChangeNotification(g.dir_watch);
    if (g.ini_watch != INVALID_HANDLE_VALUE) FindCloseChangeNotification(g.ini_watch);
    if (g.screen_saver) {
        if (!g.preview_parent) SetCursor(LoadCursorW(NULL, IDC_ARROW));
        close_wall(&g.saver);
        scene_close(&g.saver.runtime);
        renderer_destroy(&g.saver.renderer);
    } else {
        while (g.views) {
            WallpaperView *view = g.views;
            g.views = view->next;
            destroy_view(view);
        }
    }
    return 0;
}
