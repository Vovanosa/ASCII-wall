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
#include <wtsapi32.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <time.h>
#include "scene_runtime.h"
#include "../settings/settings_ui.h"
#include "windows_paths.h"
#include "windows_registration.h"

#ifndef EVENT_OBJECT_CLOAKED
#define EVENT_OBJECT_CLOAKED   0x8017
#define EVENT_OBJECT_UNCLOAKED 0x8018
#endif

#define CLS_CTL  L"AsciiWall.Ctl"
#define CLS_SAVER_CTL L"AsciiWall.SaverCtl"
#define CLS_WALL L"AsciiWall.View"
enum { TM_RELOAD = 1, TM_OCCLUDE, TM_REATTACH, TM_WEATHER };
#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_SETTINGS (WM_APP + 2)
#define ID_TRAY_SETTINGS 4001
#define ID_TRAY_EXIT 4002
#define ID_TRAY_ICON 1
#define IDI_APP_ICON 1

typedef struct {
    SceneInput frame;
    BOOL has_last_move;
    LARGE_INTEGER last_move;
} MouseInput;

static const GUID kDisplayState = {0x6fe69556,0x704a,0x47a0,{0x8f,0x24,0xc2,0x8d,0x93,0x6f,0xda,0x47}};
static const GUID kAcDc         = {0x5d3e9a59,0xe9d5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}};

static struct {
    HWND ctl, wall;                      /* приховане керуюче вікно; вікно шпалер */
    HWND preview_parent;
    UINT msg_taskbar;
    NOTIFYICONDATAW tray;
    BOOL tray_added;
    HANDLE frame_timer, dir_watch, ini_watch;
    RECT mon, work;                     /* основний монітор, екранні координати */
    CellRenderer renderer;
    SceneRuntime runtime;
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
    BOOL weather_scene_pending;
    WCHAR dir[MAX_PATH], config_dir[MAX_PATH], ini[MAX_PATH], scene[MAX_PATH];
    FILETIME ini_time, scene_time;
    int fps, fps_battery;
    BOOL enabled, locked, display_off, covered, on_battery, running;
    BOOL screen_saver, mouse_interactions;
    HHOOK mouse_hook;
    MouseInput mouse;
    POINT input_origin;
    LARGE_INTEGER qpf, t0, tprev;
} g;

static void reset_mouse_input(void) {
    memset(&g.mouse, 0, sizeof g.mouse);
}
static void update_mouse_hook(void);

/* ───────────── утиліти ───────────── */

static FILETIME file_time(const WCHAR *path) {
    WIN32_FILE_ATTRIBUTE_DATA a; FILETIME z = { 0, 0 };
    return GetFileAttributesExW(path, GetFileExInfoStandard, &a) ? a.ftLastWriteTime : z;
}

static BOOL initialize_settings_path(void) {
    WCHAR appdata[MAX_PATH], source[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_APPDATA | CSIDL_FLAG_CREATE,
                                NULL, SHGFP_TYPE_CURRENT, appdata)))
        return FALSE;
    if (!join_path(g.config_dir, ARRAYSIZE(g.config_dir), appdata, L"AsciiWall"))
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

static int target_fps(void) {
    int fps = g.on_battery ? g.fps_battery : g.fps;
    return fps < 1 ? 1 : (fps > 60 ? 60 : fps);
}

/* Запуск/пауза. Пауза = таймер скасовано, потік спить у MsgWait без пробуджень. */
static void set_running(BOOL force) {
    BOOL visible = g.wall && (g.screen_saver || g.enabled);
    if (g.wall && IsWindowVisible(g.wall) != visible) {
        HWND parent = visible ? NULL : GetParent(g.wall);
        ShowWindow(g.wall, visible ? SW_SHOWNA : SW_HIDE);
        if (parent)
            RedrawWindow(parent, NULL, NULL,
                         RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    BOOL run = visible && !g.locked && !g.display_off && !g.covered;
    if (run == g.running && !force) return;
    g.running = run;
    if (!run) {
        CancelWaitableTimer(g.frame_timer);
        reset_mouse_input();
        return;
    }
    int fps = target_fps();
    LARGE_INTEGER due = { .QuadPart = -10000 };             /* перший кадр через 1 мс */
    SetWaitableTimerEx(g.frame_timer, &due, 1000 / fps, NULL, NULL, NULL, 10); /* 10 мс допуску: Windows може об'єднувати пробудження */
    QueryPerformanceCounter(&g.tprev);
}

static void update_monitor(void) {
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromPoint((POINT){ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &mi);
    g.mon = mi.rcMonitor; g.work = mi.rcWork;
}

static RenderTarget render_target(void) {
    return (RenderTarget){ g.wall, g.mon, g.work, g.preview_parent != NULL };
}

static void load_scene(void) {
    g.scene_time = file_time(g.scene);
    if (scene_load(&g.runtime, g.scene, render_target()) &&
        !g.screen_saver && g.mouse_interactions && !g.mouse_hook)
        scene_set_error(&g.runtime, "could not enable mouse interactions");
}

static void update_live_scene(void) {
    LiveSceneValues before = g.runtime.live;
    LiveSceneValues after = live_weather_resolve(&g.weather_config, &g.weather_snapshot, time(NULL));
    g.runtime.live = after;
    unsigned changed = before.follow ^ after.follow;
    if (before.season != after.season) changed |= LIVE_SEASON;
    if (before.time_of_day != after.time_of_day) changed |= LIVE_TIME;
    if (before.weather != after.weather || before.density != after.density) changed |= LIVE_WEATHER;
    if (before.cloud_coverage != after.cloud_coverage) changed |= LIVE_CLOUDS;
    if (before.wind != after.wind) changed |= LIVE_WIND;
    if (changed && ((changed & LIVE_SEASON) || !scene_update_conditions(&g.runtime)))
        load_scene();
}

static DWORD WINAPI fetch_weather(void *unused) {
    (void)unused;
    g.weather_request.success = live_weather_fetch(&g.weather_request.city, &g.weather_request.snapshot);
    return 0;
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
                g.weather_snapshot = g.weather_request.snapshot;
                live_weather_write_cache(g.ini, &g.weather_snapshot);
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
    if (g.weather_scene_pending) {
        LiveSceneValues ready = live_weather_resolve(&g.weather_config, &g.weather_snapshot, time(NULL));
        if (ready.follow) {
            g.weather_scene_pending = FALSE;
            g.runtime.live = ready;
            load_scene();
        }
    } else {
        update_live_scene();
    }
    if (live_weather_active(&g.weather_config) || g.weather_request.worker)
        SetTimer(g.ctl, TM_WEATHER, g.weather_request.worker ? 500 : 15000, NULL);
}

static void read_live_conditions(BOOL same_scene) {
    WCHAR bundled[MAX_PATH];
    LiveWeatherConfig config = {0};
    if (join_path(bundled, ARRAYSIZE(bundled), g.dir, L"scenes\\campfire.lua") && !_wcsicmp(g.scene, bundled))
        config = live_weather_read(g.ini);
    BOOL active = live_weather_active(&config);
    BOOL new_source = !live_weather_active(&g.weather_config)
        || g.weather_config.city.id != config.city.id
        || g.weather_config.city.latitude != config.city.latitude
        || g.weather_config.city.longitude != config.city.longitude;
    if (active && new_source) {
        g.weather_snapshot = (LiveWeatherSnapshot){0};
        g.weather_retry = 0;
        g.weather_due = 0;
        if (live_weather_read_cache(g.ini, config.city.id, &g.weather_snapshot)) {
            int64_t age = time(NULL) - g.weather_snapshot.fetched;
            if (age >= 0 && age < 900) g.weather_due = GetTickCount64() + (900 - age) * 1000;
            else if (same_scene && g.runtime.running && !g.screen_saver)
                g.weather_snapshot = (LiveWeatherSnapshot){0};
        }
    }
    // Keep the entire running scene until the new source can be applied in one load.
    LiveSceneValues ready = live_weather_resolve(&config, &g.weather_snapshot, time(NULL));
    g.weather_scene_pending = active && !ready.follow && same_scene && g.runtime.running
        && (new_source || g.weather_scene_pending);
    g.weather_config = config;
    if (!g.weather_scene_pending) g.runtime.live = ready;
    KillTimer(g.ctl, TM_WEATHER);
    if (active || g.weather_request.worker) SetTimer(g.ctl, TM_WEATHER, 100, NULL);
}

static void read_ini(void) {
    WCHAR rel[MAX_PATH], previous_scene[MAX_PATH];
    wcscpy(previous_scene, g.scene);
    GetPrivateProfileStringW(L"engine", L"scene", L"scenes\\campfire.lua", rel, MAX_PATH, g.ini);
    if (rel[0] && rel[1] == L':') wcscpy(g.scene, rel);
    else { wcscpy(g.scene, g.dir); wcscat(g.scene, L"\\"); wcscat(g.scene, rel); }
    g.fps         = GetPrivateProfileIntW(L"engine", L"fps", 15, g.ini);
    g.fps_battery = GetPrivateProfileIntW(L"engine", L"fps_battery", 8, g.ini);
    g.enabled     = GetPrivateProfileIntW(L"engine", L"enabled", 1, g.ini) != 0;
    g.mouse_interactions =
        GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, g.ini) != 0;
    read_live_conditions(!_wcsicmp(previous_scene, g.scene));
    reset_mouse_input();
    g.ini_time = file_time(g.ini);
}

static void check_reload(void) {
    FILETIME ti = file_time(g.ini), ts;
    BOOL ini_changed = CompareFileTime(&ti, &g.ini_time) != 0;
    if (ini_changed) {
        read_ini();
        update_mouse_hook();
        set_running(TRUE);
    }
    ts = file_time(g.scene);
    if (!g.weather_scene_pending && (ini_changed || CompareFileTime(&ts, &g.scene_time) != 0)) load_scene();
}

/* ───────────── вбудовування в робочий стіл ───────────── */

static BOOL CALLBACK find_classic(HWND top, LPARAM out) {
    if (FindWindowExW(top, NULL, L"SHELLDLL_DefView", NULL)) {
        *(HWND *)out = FindWindowExW(NULL, top, L"WorkerW", NULL);  /* наступний WorkerW за іконками */
        return FALSE;
    }
    return TRUE;
}

static void place_wall(HWND after, UINT flags) {
    POINT o = { g.mon.left, g.mon.top };
    MapWindowPoints(NULL, GetParent(g.wall), &o, 1);    /* екранні → координати батька */
    SetWindowPos(g.wall, after, o.x, o.y, g.mon.right - g.mon.left, g.mon.bottom - g.mon.top,
                 flags | SWP_NOACTIVATE);
}

static BOOL attach(void) {
    HWND progman = FindWindowW(L"Progman", NULL);
    if (!progman) return FALSE;
    DWORD_PTR res;
    SendMessageTimeoutW(progman, 0x052C, 0xD, 1, SMTO_NORMAL, 1000, &res);  /* створити шар WorkerW */

    HWND defview = FindWindowExW(progman, NULL, L"SHELLDLL_DefView", NULL);
    HWND parent = NULL;
    if (defview) parent = progman;                       /* Windows 11 24H2+: «піднятий» робочий стіл */
    else EnumWindows(find_classic, (LPARAM)&parent);     /* класична схема */
    if (!parent) return FALSE;

    HWND w = CreateWindowExW(WS_EX_NOPARENTNOTIFY | (defview ? WS_EX_LAYERED : 0),
                             CLS_WALL, L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!w) return FALSE;
    if (defview) SetLayeredWindowAttributes(w, 0, 255, LWA_ALPHA);   /* ДО SetParent */
    SetWindowLongPtrW(w, GWL_STYLE, WS_CHILD | WS_CLIPSIBLINGS);
    SetParent(w, parent);
    g.wall = w;
    place_wall(defview ? defview : HWND_TOP,
               (g.enabled ? SWP_SHOWWINDOW : SWP_HIDEWINDOW) | SWP_FRAMECHANGED);
    if (g.renderer.font) { HDC dc = GetDC(w); SelectObject(dc, g.renderer.font); ReleaseDC(w, dc); }
    g.renderer.full_redraw = TRUE;
    return TRUE;
}

static BOOL create_screensaver_window(void) {
    HINSTANCE instance = GetModuleHandleW(NULL);
    if (g.preview_parent) {
        if (!GetClientRect(g.preview_parent, &g.mon) || IsRectEmpty(&g.mon)) return FALSE;
        g.work = g.mon;
        g.wall = CreateWindowExW(0, CLS_WALL, L"AsciiWall", WS_CHILD,
            0, 0, g.mon.right, g.mon.bottom, g.preview_parent, NULL, instance, NULL);
        return g.wall != NULL;
    }
    update_monitor();
    g.work = g.mon;
    GetCursorPos(&g.input_origin);
    g.wall = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, CLS_WALL, L"AsciiWall",
        WS_POPUP, g.mon.left, g.mon.top, g.mon.right - g.mon.left,
        g.mon.bottom - g.mon.top, NULL, NULL, instance, NULL);
    return g.wall != NULL;
}

/* Чи перекриває якесь вікно всю робочу область основного монітора? */
static BOOL desktop_covered(void) {
    for (HWND h = GetTopWindow(NULL); h; h = GetWindow(h, GW_HWNDNEXT)) {
        if (!IsWindowVisible(h) || IsIconic(h)) continue;
        DWORD cloaked = 0;
        DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
        if (cloaked) continue;                                        /* інші віртуальні столи тощо */
        if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TRANSPARENT) continue;  /* оверлеї */
        WCHAR cls[32]; GetClassNameW(h, cls, 32);
        if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW")) break;   /* дійшли до робочого столу */
        if (!wcscmp(cls, L"Shell_TrayWnd")) continue;
        RECT r;
        if (GetWindowRect(h, &r) && r.left <= g.work.left && r.top <= g.work.top &&
            r.right >= g.work.right && r.bottom >= g.work.bottom) return TRUE;
    }
    return FALSE;
}

static void CALLBACK on_win_event(HWINEVENTHOOK hk, DWORD ev, HWND h, LONG obj, LONG child, DWORD tid, DWORD ms) {
    if (obj != OBJID_WINDOW || !h || GetAncestor(h, GA_ROOT) != h) return;  /* лише вікна верхнього рівня */
    SetTimer(g.ctl, TM_OCCLUDE, 150, NULL);                                 /* дебаунс */
}

/* ───────────── кадр і розкладка ───────────── */

static void update_mouse_input(POINT screen, BOOL over_desktop) {
    int px = screen.x - g.mon.left, py = screen.y - g.mon.top;
    double x = (double)px / max(1, g.renderer.cell_width);
    double y = (double)py / max(1, g.renderer.cell_height);
    BOOL inside = over_desktop && px >= 0 && py >= 0
        && x < g.renderer.cols && y < g.renderer.visible_rows;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);

    if (inside && g.mouse.frame.inside) {
        double dx = x - g.mouse.frame.x, dy = y - g.mouse.frame.y;
        if (dx != 0 || dy != 0) {
            double elapsed = g.mouse.has_last_move
                ? (double)(now.QuadPart - g.mouse.last_move.QuadPart) / g.qpf.QuadPart
                : 0;
            g.mouse.frame.dx += dx;
            g.mouse.frame.dy += dy;
            g.mouse.frame.moved = TRUE;
            if (elapsed > 0.001) {
                double vx = dx / elapsed, vy = dy / elapsed;
                if (vx * vx + vy * vy > g.mouse.frame.vx * g.mouse.frame.vx + g.mouse.frame.vy * g.mouse.frame.vy) {
                    g.mouse.frame.vx = vx;
                    g.mouse.frame.vy = vy;
                }
            }
        }
    }
    if (inside) {
        g.mouse.frame.x = x;
        g.mouse.frame.y = y;
    }
    g.mouse.frame.inside = inside;
    g.mouse.last_move = now;
    g.mouse.has_last_move = TRUE;
}

static BOOL cursor_over_desktop(POINT p) {
    HWND window = WindowFromPoint(p);
    HWND root = window ? GetAncestor(window, GA_ROOT) : NULL;
    WCHAR class_name[32];
    if (!root || !GetClassNameW(root, class_name, ARRAYSIZE(class_name))) return FALSE;
    return !wcscmp(class_name, L"Progman") || !wcscmp(class_name, L"WorkerW");
}

static LRESULT CALLBACK mouse_hook_proc(int code, WPARAM message, LPARAM data) {
    if (code >= 0 && g.mouse_interactions && !g.screen_saver &&
        (message == WM_MOUSEMOVE || message == WM_LBUTTONDOWN || message == WM_LBUTTONUP)) {
        const MSLLHOOKSTRUCT *event = (const MSLLHOOKSTRUCT *)data;
        BOOL over_desktop = cursor_over_desktop(event->pt);
        update_mouse_input(event->pt, over_desktop);
        if (message == WM_LBUTTONDOWN) {
            g.mouse.frame.left_down = over_desktop;
            if (over_desktop) g.mouse.frame.pressed = TRUE;
        } else if (message == WM_LBUTTONUP) {
            g.mouse.frame.left_down = FALSE;
        }
    }
    return CallNextHookEx(g.mouse_hook, code, message, data);
}

static void update_mouse_hook(void) {
    BOOL needed = g.mouse_interactions && !g.screen_saver;
    if (needed && !g.mouse_hook) {
        g.mouse_hook = SetWindowsHookExW(WH_MOUSE_LL, mouse_hook_proc,
                                         GetModuleHandleW(NULL), 0);
        if (!g.mouse_hook) scene_set_error(&g.runtime, "could not enable mouse interactions");
    } else if (!needed && g.mouse_hook) {
        if (UnhookWindowsHookEx(g.mouse_hook)) g.mouse_hook = NULL;
        else scene_set_error(&g.runtime, "could not disable mouse interactions");
    }
    if (!needed) reset_mouse_input();
}

static BOOL update_preview_bounds(void) {
    RECT bounds;
    if (!GetClientRect(g.preview_parent, &bounds) || GetParent(g.wall) != g.preview_parent) {
        PostMessageW(g.ctl, WM_CLOSE, 0, 0);
        return FALSE;
    }
    if (IsRectEmpty(&bounds)) return FALSE;
    if (!EqualRect(&g.mon, &bounds)) {
        g.work = g.mon = bounds;
        SetWindowPos(g.wall, NULL, 0, 0, bounds.right, bounds.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
        if (scene_resize_renderer(&g.runtime, render_target())) scene_reinitialize(&g.runtime);
    }
    return TRUE;
}

static void tick(void) {
    if (!g.wall || (g.preview_parent && !update_preview_bounds()) || !g.renderer.back) return;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    double t  = (double)(now.QuadPart - g.t0.QuadPart) / g.qpf.QuadPart;
    double dt = (double)(now.QuadPart - g.tprev.QuadPart) / g.qpf.QuadPart;
    g.tprev = now;
    double max_dt = max(0.1, 2.0 / target_fps());
    if (dt > max_dt) dt = max_dt;                             /* bound catch-up without slowing low-FPS scenes */
    scene_frame(&g.runtime, t, dt, &g.mouse.frame, g.mouse_interactions);
    g.mouse.frame.dx = g.mouse.frame.dy = g.mouse.frame.vx = g.mouse.frame.vy = 0;
    g.mouse.frame.pressed = g.mouse.frame.moved = FALSE;
    HDC dc = GetDC(g.wall); renderer_present(&g.renderer, dc); ReleaseDC(g.wall, dc);
}

static void relayout(void) {          /* зміна роздільності / панелі задач */
    if (g.preview_parent) return;    /* preview bounds follow the host window */
    update_monitor();
    if (g.screen_saver) g.work = g.mon;
    BOOL font_ok = scene_resize_renderer(&g.runtime, render_target());
    if (g.wall) {
        if (g.screen_saver)
            SetWindowPos(g.wall, HWND_TOPMOST, g.mon.left, g.mon.top,
                         g.mon.right - g.mon.left, g.mon.bottom - g.mon.top,
                         SWP_NOACTIVATE);
        else
            place_wall(NULL, SWP_NOZORDER);
    }
    if (font_ok) scene_reinitialize(&g.runtime);
}

/* ───────────── віконні процедури ───────────── */

static LRESULT CALLBACK wall_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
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
        g.renderer.full_redraw = TRUE; renderer_present(&g.renderer, dc);
        EndPaint(h, &ps); return 0;
    }
    case WM_DESTROY:                                   /* напр., Explorer упав */
        if (h == g.wall) {
            g.wall = NULL;
            set_running(FALSE);
            if (g.screen_saver && g.ctl && IsWindow(g.ctl))
                PostMessageW(g.ctl, WM_CLOSE, 0, 0);
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static HWND show_settings(SettingsReloadFn reload) {
    BOOL startup_enabled = FALSE, screensaver_enabled = FALSE;
    if (!autostart_get(&startup_enabled) || !screensaver_get(&screensaver_enabled)) {
        MessageBoxW(g.ctl, L"Could not read a Windows startup or screensaver setting.",
                    L"AsciiWall", MB_OK | MB_ICONERROR);
        return NULL;
    }
    return settings_ui_show(g.ctl, g.ini, reload, autostart_set, startup_enabled,
                            screensaver_set, screensaver_enabled, screensaver_start_now);
}

static BOOL add_tray_icon(void) {
    memset(&g.tray, 0, sizeof g.tray);
    g.tray.cbSize = sizeof g.tray;
    g.tray.hWnd = g.ctl;
    g.tray.uID = ID_TRAY_ICON;
    g.tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g.tray.uCallbackMessage = WM_APP_TRAY;
    g.tray.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!g.tray.hIcon) g.tray.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wcscpy(g.tray.szTip, L"AsciiWall - animated ASCII wallpaper");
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
    if (m == WM_APP_SETTINGS) { show_settings(check_reload); return 0; }
    switch (m) {
    case WM_TIMER:
        KillTimer(h, w);
        if (w == TM_OCCLUDE)  { g.covered = desktop_covered(); set_running(FALSE); }
        if (w == TM_RELOAD)   check_reload();
        if (w == TM_WEATHER)  weather_tick();
        if (w == TM_REATTACH) { if (attach()) set_running(FALSE); else SetTimer(h, TM_REATTACH, 2000, NULL); }
        return 0;
    case WM_WTSSESSION_CHANGE:
        if (w == WTS_SESSION_LOCK)   g.locked = TRUE;
        if (w == WTS_SESSION_UNLOCK) g.locked = FALSE;
        set_running(FALSE);
        return 0;
    case WM_POWERBROADCAST:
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
    case WM_DISPLAYCHANGE: relayout(); return 0;
    case WM_SETTINGCHANGE: if (w == SPI_SETWORKAREA) relayout(); return 0;
    case WM_CLOSE:   DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (g.tray_added) Shell_NotifyIconW(NIM_DELETE, &g.tray);
        g.tray_added = FALSE;
        settings_ui_close();
        PostQuitMessage(0);
        return 0;
    }
    if (!g.screen_saver && g.msg_taskbar && m == g.msg_taskbar) { /* Explorer перезапустився */
        if (g.wall && IsWindow(g.wall)) DestroyWindow(g.wall);
        g.wall = NULL; set_running(FALSE);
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

static int run_screensaver_settings(void) {
    HWND settings = show_settings(NULL);
    if (!settings) return 1;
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
    g.runtime.renderer = &g.renderer;
    g.runtime.ini = g.ini;
    int count = 0;
    LPWSTR *arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments) return 1;
    BOOL preview_valid = find_preview_parent(count, arguments, &g.preview_parent);
    BOOL open_settings = command_has_argument(count, arguments, L"--settings");
    BOOL screen_saver = g.preview_parent || command_has_argument(count, arguments, L"/s") ||
        command_has_argument(count, arguments, L"--screensaver");
    BOOL configure_saver = !screen_saver && has_screensaver_config_argument(count, arguments);
    BOOL quit = command_has_argument(count, arguments, L"--quit");
    BOOL remove_saver = command_has_argument(count, arguments, L"--screensaver-uninstall");
    BOOL install = command_has_argument(count, arguments, L"--install");
    BOOL uninstall = command_has_argument(count, arguments, L"--uninstall");
    LocalFree(arguments);
    if (!preview_valid) return 1;
    if (quit) {
        HWND h = FindWindowW(CLS_CTL, NULL);
        return h && !PostMessageW(h, WM_CLOSE, 0, 0) ? 1 : 0;
    }
    if (remove_saver) return screensaver_set(FALSE) ? 0 : 1;
    if (install) return autostart_set(TRUE) ? 0 : 1;
    if (uninstall) return autostart_set(FALSE) ? 0 : 1;
    if (open_settings || configure_saver) {
        HWND existing = FindWindowW(CLS_CTL, NULL);
        if (existing && PostMessageW(existing, WM_APP_SETTINGS, 0, 0)) return 0;
    }

    if (g.preview_parent) {
        if (!SetThreadDpiAwarenessContext(GetWindowDpiAwarenessContext(g.preview_parent))) return 1;
    } else {
        const WCHAR *mutex_name = configure_saver ? L"Local\\AsciiWall.ScreenSaverSettings" :
            screen_saver ? L"Local\\AsciiWall.ScreenSaver" : L"Local\\AsciiWall";
        CreateMutexW(NULL, FALSE, mutex_name);
        if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;        /* один екземпляр */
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
                    L"Could not initialize %APPDATA%\\AsciiWall\\settings.ini. "
                    L"Make sure the app's settings.ini is beside the executable and that your user profile is writable.",
                    L"AsciiWall", MB_OK | MB_ICONERROR);
        return 1;
    }

    if (!screen_saver && !settings_ui_init(hi)) {
        MessageBoxW(NULL, L"Could not initialize the settings controls.", L"AsciiWall",
                    MB_OK | MB_ICONERROR);
        return 1;
    }
    if (configure_saver) return run_screensaver_settings();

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

    QueryPerformanceFrequency(&g.qpf); QueryPerformanceCounter(&g.t0); g.tprev = g.t0;
    g.frame_timer = CreateWaitableTimerW(NULL, FALSE, NULL);

    update_monitor();
    read_ini();
    SYSTEM_POWER_STATUS power;
    if (GetSystemPowerStatus(&power)) g.on_battery = power.ACLineStatus == 0;
    if (screen_saver) {
        g.screen_saver = TRUE;
        g.enabled = TRUE;
        g.covered = FALSE;
        if (!create_screensaver_window()) {
            if (!g.preview_parent)
                MessageBoxW(NULL, L"Could not create the AsciiWall screensaver window.",
                            L"AsciiWall", MB_OK | MB_ICONERROR);
            DestroyWindow(g.ctl);
            return 1;
        }
    } else if (!attach()) SetTimer(g.ctl, TM_REATTACH, 2000, NULL);
    update_mouse_hook();
    load_scene();
    if (screen_saver) {
        ShowWindow(g.wall, g.preview_parent ? SW_SHOWNOACTIVATE : SW_SHOW);
        UpdateWindow(g.wall);
        if (!g.preview_parent) {
            SetForegroundWindow(g.wall);
            SetFocus(g.wall);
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
    g.ini_watch = FindFirstChangeNotificationW(g.config_dir, FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME);
    if (!screen_saver) g.covered = desktop_covered();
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
            SetTimer(g.ctl, TM_RELOAD, 300, NULL);          /* редактори пишуть файл кількома кроками */
        }
        else if (ini_watch_index != MAXDWORD && r == WAIT_OBJECT_0 + ini_watch_index) {
            FindNextChangeNotification(g.ini_watch);
            SetTimer(g.ctl, TM_RELOAD, 300, NULL);
        }
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            if (settings_ui_translate(&msg)) continue;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
    }
done:
    CancelWaitableTimer(g.frame_timer);
    if (g.mouse_hook) UnhookWindowsHookEx(g.mouse_hook);
    if (g.dir_watch != INVALID_HANDLE_VALUE) FindCloseChangeNotification(g.dir_watch);
    if (g.ini_watch != INVALID_HANDLE_VALUE) FindCloseChangeNotification(g.ini_watch);
    if (g.wall) {                                          /* повернути звичайні шпалери */
        HWND p = GetParent(g.wall);
        BOOL was_screensaver = g.screen_saver;
        if (was_screensaver && !g.preview_parent) SetCursor(LoadCursorW(NULL, IDC_ARROW));
        g.screen_saver = FALSE;
        DestroyWindow(g.wall);
        if (!was_screensaver)
            RedrawWindow(p, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }
    scene_close(&g.runtime);
    renderer_destroy(&g.renderer);
    return 0;
}
