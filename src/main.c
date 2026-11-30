/* asciiwall — мінімальний рушій живих ASCII-шпалер (MVP, один файл) */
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
#include <sddl.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <limits.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "settings_ui.h"

#ifndef EVENT_OBJECT_CLOAKED
#define EVENT_OBJECT_CLOAKED   0x8017
#define EVENT_OBJECT_UNCLOAKED 0x8018
#endif

#define CLS_CTL  L"AsciiWall.Ctl"
#define CLS_SAVER_CTL L"AsciiWall.SaverCtl"
#define CLS_WALL L"AsciiWall.View"
enum { TM_RELOAD = 1, TM_OCCLUDE, TM_REATTACH };
#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_SETTINGS (WM_APP + 2)
#define ID_TRAY_SETTINGS 4001
#define ID_TRAY_EXIT 4002
#define ID_TRAY_ICON 1
#define IDI_APP_ICON 1
#define SAVER_STATE_KEY L"Software\\AsciiWall\\ScreenSaver"
#define OWNED_SAVER_KEY SAVER_STATE_KEY L"\\OwnedBackups"
#define DESKTOP_KEY L"Control Panel\\Desktop"
#define AUTOSTART_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define RGBX(v) RGB(((v) >> 16) & 255, ((v) >> 8) & 255, (v) & 255)   /* 0xRRGGBB -> COLORREF */

typedef struct { WCHAR ch; COLORREF fg, bg; } Cell;
typedef struct {
    double x, y, dx, dy, vx, vy;
    BOOL inside, left_down, pressed, moved, has_last_move;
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
    HFONT font; WCHAR font_name[64]; int font_size;
    int cw, chh, cols, rows, vis_rows;
    Cell *back, *front; WCHAR *run; INT *dx;
    BOOL full_redraw;
    COLORREF bg;
    lua_State *L; BOOL scene_ok; char err[300];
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

typedef struct {
    DWORD type, size;
    BYTE *data;
    BOOL present;
} RegistryValue;

/* ───────────── утиліти ───────────── */

static unsigned utf8_next(const unsigned char **ps, const unsigned char *e) {
    const unsigned char *p = *ps; unsigned c = *p++;
    if (c >= 0xC0 && c < 0xE0 && p < e)          c = ((c & 0x1F) << 6) | (*p++ & 0x3F);
    else if (c >= 0xE0 && c < 0xF0 && p + 1 < e) { c = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; }
    else if (c >= 0xF0) { while (p < e && (*p & 0xC0) == 0x80) p++; c = '?'; }  /* поза BMP */
    *ps = p; return c;
}

static FILETIME file_time(const WCHAR *path) {
    WIN32_FILE_ATTRIBUTE_DATA a; FILETIME z = { 0, 0 };
    return GetFileAttributesExW(path, GetFileExInfoStandard, &a) ? a.ftLastWriteTime : z;
}

static BOOL join_path(WCHAR *out, size_t capacity, const WCHAR *directory, const WCHAR *name) {
    size_t dir_len = wcslen(directory), name_len = wcslen(name);
    if (dir_len + 1 + name_len + 1 > capacity) return FALSE;
    wcscpy(out, directory);
    wcscat(out, L"\\");
    wcscat(out, name);
    return TRUE;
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

/* Читаємо файл через W-API: шляхи з кирилицею працюють */
static char *read_file(const WCHAR *path, size_t *len) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    DWORD sz = GetFileSize(f, NULL), rd = 0;
    char *buf = malloc(sz + 1);
    if (buf && ReadFile(f, buf, sz, &rd, NULL)) { buf[rd] = 0; *len = rd; }
    else { free(buf); buf = NULL; }
    CloseHandle(f);
    return buf;
}

static void set_err(const char *m) { lstrcpynA(g.err, m ? m : "unknown error", sizeof g.err); }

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

/* ───────────── сітка і рендер ───────────── */

static void set_cell(int x, int y, WCHAR ch, COLORREF fg, COLORREF bg) {
    if (x < 0 || y < 0 || x >= g.cols || y >= g.rows) return;
    Cell *c = &g.back[y * g.cols + x];
    c->ch = ch; c->fg = fg; c->bg = bg;
}

static BOOL same(const Cell *a, const Cell *b) { return a->ch == b->ch && a->fg == b->fg && a->bg == b->bg; }

/* Малює лише змінені клітинки, групуючи їх у «пробіги» з однаковими кольорами */
static void present(HDC dc) {
    if (!g.back) return;
    for (int y = 0; y < g.rows; y++) {
        Cell *b = g.back + y * g.cols, *f = g.front + y * g.cols;
        int x = 0;
        while (x < g.cols) {
            if (!g.full_redraw && same(&b[x], &f[x])) { x++; continue; }
            int x0 = x, last = x;
            COLORREF fg = b[x].fg, bg = b[x].bg;
            for (; x < g.cols && b[x].fg == fg && b[x].bg == bg; x++) {
                if (g.full_redraw || !same(&b[x], &f[x])) last = x;
                else if (x - last > 3) break;              /* не тягнемо довгі незмінні хвости */
            }
            int n = last - x0 + 1;
            for (int i = 0; i < n; i++) { g.run[i] = b[x0 + i].ch; f[x0 + i] = b[x0 + i]; }
            RECT rc = { x0 * g.cw, y * g.chh, (x0 + n) * g.cw, (y + 1) * g.chh };
            SetTextColor(dc, fg); SetBkColor(dc, bg);
            ExtTextOutW(dc, rc.left, rc.top, ETO_OPAQUE | ETO_CLIPPED, &rc, g.run, n, g.dx);
            x = last + 1;
        }
    }
    g.full_redraw = FALSE;
}

static void draw_err(void) {          /* помилка сцени — червоний рядок над панеллю задач */
    if (!g.err[0] || !g.back) return;
    const unsigned char *s = (const unsigned char *)g.err, *e = s + strlen(g.err);
    for (int x = 0; x < g.cols; x++) {
        WCHAR ch = s < e ? (WCHAR)utf8_next(&s, e) : L' ';
        set_cell(x, g.vis_rows - 1, ch < 32 ? L' ' : ch, RGB(255, 110, 110), RGB(60, 0, 0));
    }
}

static void update_monitor(void) {
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromPoint((POINT){ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &mi);
    g.mon = mi.rcMonitor; g.work = mi.rcWork;
}

/* Створює шрифт і (пере)розподіляє сітку під розмір монітора */
static BOOL apply_font(void) {
    int height = MulDiv(g.font_size, GetDpiForSystem(), 96);
    if (g.preview_parent)
        height = max(3, min(height, min(g.mon.right / 36, g.mon.bottom / 18)));
    HFONT f = CreateFontW(-height, 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, g.font_name);
    if (!f) {
        set_err("could not create scene font");
        return FALSE;
    }
    HDC mdc = CreateCompatibleDC(NULL);
    if (!mdc) {
        DeleteObject(f);
        set_err("could not measure scene font");
        return FALSE;
    }
    HGDIOBJ old = SelectObject(mdc, f);
    if (!old || old == HGDI_ERROR) {
        DeleteDC(mdc);
        DeleteObject(f);
        set_err("could not select scene font for measurement");
        return FALSE;
    }
    TEXTMETRICW tm = { 0 };
    BOOL measured = GetTextMetricsW(mdc, &tm);
    SelectObject(mdc, old);
    DeleteDC(mdc);
    if (!measured) {
        DeleteObject(f);
        set_err("could not measure scene font");
        return FALSE;
    }

    int cw = max(1, tm.tmAveCharWidth), chh = max(1, tm.tmHeight);
    int cols = (g.mon.right - g.mon.left + cw - 1) / cw;
    int rows = (g.mon.bottom - g.mon.top + chh - 1) / chh;
    if (cols <= 0 || rows <= 0 || cols > INT_MAX / rows) {
        DeleteObject(f);
        set_err("scene grid dimensions are invalid");
        return FALSE;
    }

    BOOL resize = cols != g.cols || rows != g.rows;
    Cell *back = NULL, *front = NULL;
    WCHAR *run = NULL;
    INT *dx = NULL;
    if (resize) {
        size_t cell_count = (size_t)cols * (size_t)rows;
        if (cell_count > SIZE_MAX / sizeof(Cell)) {
            DeleteObject(f);
            set_err("scene grid is too large");
            return FALSE;
        }
        back = malloc(sizeof(Cell) * cell_count);
        front = calloc(cell_count, sizeof(Cell));
        run = malloc(sizeof(WCHAR) * (size_t)cols);
        dx = malloc(sizeof(INT) * (size_t)cols);
        if (!back || !front || !run || !dx) {
            free(back); free(front); free(run); free(dx);
            DeleteObject(f);
            set_err("not enough memory for the scene grid");
            return FALSE;
        }
        for (size_t i = 0; i < cell_count; i++)
            back[i] = (Cell){ L' ', g.bg, g.bg };
        for (int i = 0; i < cols; i++) dx[i] = cw;
    }

    HDC wall_dc = g.wall ? GetDC(g.wall) : NULL;
    HGDIOBJ previous_wall_font = wall_dc ? SelectObject(wall_dc, f) : NULL;
    if (g.wall && (!wall_dc || !previous_wall_font || previous_wall_font == HGDI_ERROR)) {
        if (wall_dc) ReleaseDC(g.wall, wall_dc);
        free(back); free(front); free(run); free(dx);
        DeleteObject(f);
        set_err("could not select scene font");
        return FALSE;
    }
    if (wall_dc) ReleaseDC(g.wall, wall_dc);

    if (g.font) DeleteObject(g.font);
    g.font = f;
    if (resize) {
        free(g.back); free(g.front); free(g.run); free(g.dx);
        g.back = back; g.front = front; g.run = run; g.dx = dx;
        g.cols = cols; g.rows = rows;
    } else {
        for (int i = 0; i < g.cols; i++) g.dx[i] = cw;
    }
    g.cw = cw; g.chh = chh;
    g.vis_rows = min(g.rows, (g.work.bottom - g.mon.top) / g.chh);
    if (g.preview_parent) g.vis_rows = max(1, g.vis_rows);
    g.full_redraw = TRUE;
    return TRUE;
}

/* ───────────── Lua API ───────────── */

static int argi(lua_State *L, int i) { return (int)floor(luaL_checknumber(L, i)); }
static COLORREF opt_color(lua_State *L, int i, COLORREF def) {
    return lua_isnoneornil(L, i) ? def : RGBX((unsigned)luaL_checkinteger(L, i));
}
static WCHAR arg_char(lua_State *L, int i) {             /* "█" або 9608 */
    if (lua_type(L, i) == LUA_TNUMBER) return (WCHAR)lua_tointeger(L, i);
    size_t n; const unsigned char *s = (const unsigned char *)luaL_checklstring(L, i, &n);
    return n ? (WCHAR)utf8_next(&s, s + n) : L' ';
}

/* put(x, y, ch [, fg [, bg]]) */
static int l_put(lua_State *L) {
    set_cell(argi(L, 1), argi(L, 2), arg_char(L, 3), opt_color(L, 4, RGB(255, 255, 255)), opt_color(L, 5, g.bg));
    return 0;
}
/* text(x, y, str [, fg [, bg]]) — пробіли прозорі, зручно для спрайтів */
static int l_text(lua_State *L) {
    int x = argi(L, 1), y = argi(L, 2);
    size_t n; const unsigned char *s = (const unsigned char *)luaL_checklstring(L, 3, &n), *e = s + n;
    COLORREF fg = opt_color(L, 4, RGB(255, 255, 255)), bg = opt_color(L, 5, g.bg);
    for (; s < e; x++) { WCHAR ch = (WCHAR)utf8_next(&s, e); if (ch != L' ') set_cell(x, y, ch, fg, bg); }
    return 0;
}
/* fill(x, y, w, h, ch [, fg [, bg]]) */
static int l_fill(lua_State *L) {
    int x0 = argi(L, 1), y0 = argi(L, 2), w = argi(L, 3), h = argi(L, 4);
    WCHAR ch = arg_char(L, 5);
    COLORREF fg = opt_color(L, 6, RGB(255, 255, 255)), bg = opt_color(L, 7, g.bg);
    for (int y = max(y0, 0); y < min(y0 + h, g.rows); y++)
        for (int x = max(x0, 0); x < min(x0 + w, g.cols); x++) set_cell(x, y, ch, fg, bg);
    return 0;
}
/* clear([bg]) */
static int l_clear(lua_State *L) {
    COLORREF bg = opt_color(L, 1, g.bg);
    for (int i = 0, n = g.cols * g.rows; i < n; i++) g.back[i] = (Cell){ L' ', bg, bg };
    return 0;
}
/* scene_value(name [, default]) — read a numeric value from the [scene] section */
static int l_scene_value(lua_State *L) {
    size_t n;
    const char *name = luaL_checklstring(L, 1, &n);
    double def = lua_isnoneornil(L, 2) ? 0.0 : luaL_checknumber(L, 2);

    char a[64];
    if (n >= sizeof a) { lua_pushnumber(L, def); return 1; }
    memcpy(a, name, n);
    a[n] = 0;

    WCHAR key[64];
    WCHAR value[64];
    MultiByteToWideChar(CP_UTF8, 0, a, -1, key, 64);
    if (!GetPrivateProfileStringW(L"scene", key, L"", value, 64, g.ini))
        value[0] = 0;

    WCHAR *end = NULL;
    double v = value[0] ? wcstod(value, &end) : def;
    if (!end || *end) v = def;
    lua_pushnumber(L, v);
    return 1;
}

static BOOL call_init(lua_State *L) {
    lua_pushinteger(L, g.cols);     lua_setglobal(L, "COLS");
    lua_pushinteger(L, g.rows);     lua_setglobal(L, "ROWS");
    lua_pushinteger(L, g.vis_rows); lua_setglobal(L, "VIS_ROWS");
    if (lua_getglobal(L, "init") != LUA_TFUNCTION) { lua_pop(L, 1); return TRUE; }
    if (lua_pcall(L, 0, 0, 0) == LUA_OK) return TRUE;
    set_err(lua_tostring(L, -1)); lua_pop(L, 1);
    return FALSE;
}

/* Завантаження сцени в НОВИЙ lua_State; стара сцена замінюється лише при успіху */
static void load_scene(void) {
    g.scene_time = file_time(g.scene);
    size_t len; char *src = read_file(g.scene, &len);
    if (!src) { set_err("cannot read scene file (check asciiwall.ini)"); return; }

    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    (void)luaL_dostring(L, "collectgarbage('generational')");   /* коротші паузи GC */
    static const luaL_Reg api[] = {
        {"put", l_put}, {"text", l_text}, {"fill", l_fill},
        {"clear", l_clear}, {"scene_value", l_scene_value}, {NULL, NULL}
    };
    lua_pushglobaltable(L); luaL_setfuncs(L, api, 0); lua_pop(L, 1);

    const char *code = src;
    if (len >= 3 && !memcmp(code, "\xEF\xBB\xBF", 3)) { code += 3; len -= 3; }  /* UTF-8 BOM */
    int rc = luaL_loadbufferx(L, code, len, "=scene", "t");
    if (rc == LUA_OK) rc = lua_pcall(L, 0, 0, 0);
    free(src);
    if (rc != LUA_OK) { set_err(lua_tostring(L, -1)); lua_close(L); return; }

    /* Налаштування сцени: font = { name, size }, background = 0xRRGGBB */
    WCHAR previous_font_name[ARRAYSIZE(g.font_name)];
    memcpy(previous_font_name, g.font_name, sizeof previous_font_name);
    int previous_font_size = g.font_size;
    COLORREF previous_bg = g.bg;
    wcscpy(g.font_name, L"Consolas"); g.font_size = 16; g.bg = RGB(0, 0, 0);
    if (lua_getglobal(L, "font") == LUA_TTABLE) {
        if (lua_getfield(L, -1, "name") == LUA_TSTRING)
            MultiByteToWideChar(CP_UTF8, 0, lua_tostring(L, -1), -1, g.font_name, 64);
        if (lua_getfield(L, -2, "size") == LUA_TNUMBER) g.font_size = (int)lua_tonumber(L, -1);
        lua_pop(L, 2);
    }
    lua_pop(L, 1);
    if (lua_getglobal(L, "background") == LUA_TNUMBER) g.bg = RGBX((unsigned)lua_tointeger(L, -1));
    lua_pop(L, 1);

    if (!apply_font()) {
        char error[sizeof g.err];
        memcpy(error, g.err, sizeof error);
        memcpy(g.font_name, previous_font_name, sizeof g.font_name);
        g.font_size = previous_font_size;
        g.bg = previous_bg;
        set_err(error);
        lua_close(L);
        return;
    }
    if (!call_init(L)) {
        char error[sizeof g.err];
        memcpy(error, g.err, sizeof error);
        lua_close(L);
        memcpy(g.font_name, previous_font_name, sizeof g.font_name);
        g.font_size = previous_font_size;
        g.bg = previous_bg;
        if (!apply_font()) {
            g.scene_ok = FALSE;
            return;
        }
        if (g.L && !call_init(g.L)) {
            g.scene_ok = FALSE;
            return;
        }
        g.scene_ok = g.L != NULL;
        g.full_redraw = TRUE;
        set_err(error);
        return;
    }
    if (g.L) lua_close(g.L);
    g.L = L; g.scene_ok = TRUE; g.err[0] = 0; g.full_redraw = TRUE;
    if (!g.screen_saver && g.mouse_interactions && !g.mouse_hook)
        set_err("could not enable mouse interactions");
}

static void read_ini(void) {
    WCHAR rel[MAX_PATH];
    GetPrivateProfileStringW(L"engine", L"scene", L"scenes\\campfire.lua", rel, MAX_PATH, g.ini);
    if (rel[0] && rel[1] == L':') wcscpy(g.scene, rel);
    else { wcscpy(g.scene, g.dir); wcscat(g.scene, L"\\"); wcscat(g.scene, rel); }
    g.fps         = GetPrivateProfileIntW(L"engine", L"fps", 15, g.ini);
    g.fps_battery = GetPrivateProfileIntW(L"engine", L"fps_battery", 8, g.ini);
    g.enabled     = GetPrivateProfileIntW(L"engine", L"enabled", 1, g.ini) != 0;
    g.mouse_interactions =
        GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, g.ini) != 0;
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
    if (ini_changed || CompareFileTime(&ts, &g.scene_time) != 0) load_scene();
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
    if (g.font) { HDC dc = GetDC(w); SelectObject(dc, g.font); ReleaseDC(w, dc); }
    g.full_redraw = TRUE;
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
    double x = (double)px / max(1, g.cw);
    double y = (double)py / max(1, g.chh);
    BOOL inside = over_desktop && px >= 0 && py >= 0
        && x < g.cols && y < g.vis_rows;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);

    if (inside && g.mouse.inside) {
        double dx = x - g.mouse.x, dy = y - g.mouse.y;
        if (dx != 0 || dy != 0) {
            double elapsed = g.mouse.has_last_move
                ? (double)(now.QuadPart - g.mouse.last_move.QuadPart) / g.qpf.QuadPart
                : 0;
            g.mouse.dx += dx;
            g.mouse.dy += dy;
            g.mouse.moved = TRUE;
            if (elapsed > 0.001) {
                double vx = dx / elapsed, vy = dy / elapsed;
                if (vx * vx + vy * vy > g.mouse.vx * g.mouse.vx + g.mouse.vy * g.mouse.vy) {
                    g.mouse.vx = vx;
                    g.mouse.vy = vy;
                }
            }
        }
    }
    if (inside) {
        g.mouse.x = x;
        g.mouse.y = y;
    }
    g.mouse.inside = inside;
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
            g.mouse.left_down = over_desktop;
            if (over_desktop) g.mouse.pressed = TRUE;
        } else if (message == WM_LBUTTONUP) {
            g.mouse.left_down = FALSE;
        }
    }
    return CallNextHookEx(g.mouse_hook, code, message, data);
}

static void update_mouse_hook(void) {
    BOOL needed = g.mouse_interactions && !g.screen_saver;
    if (needed && !g.mouse_hook) {
        g.mouse_hook = SetWindowsHookExW(WH_MOUSE_LL, mouse_hook_proc,
                                         GetModuleHandleW(NULL), 0);
        if (!g.mouse_hook) set_err("could not enable mouse interactions");
    } else if (!needed && g.mouse_hook) {
        if (UnhookWindowsHookEx(g.mouse_hook)) g.mouse_hook = NULL;
        else set_err("could not disable mouse interactions");
    }
    if (!needed) reset_mouse_input();
}

static void push_mouse_input(lua_State *L) {
    lua_createtable(L, 0, 10);
    lua_pushboolean(L, g.mouse_interactions && g.mouse.inside);
    lua_setfield(L, -2, "inside");
    lua_pushboolean(L, g.mouse_interactions && g.mouse.left_down);
    lua_setfield(L, -2, "down");
    lua_pushboolean(L, g.mouse_interactions && g.mouse.pressed);
    lua_setfield(L, -2, "pressed");
    lua_pushboolean(L, g.mouse_interactions && g.mouse.moved);
    lua_setfield(L, -2, "moved");
    lua_pushnumber(L, g.mouse.x);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, g.mouse.y);
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, g.mouse.dx);
    lua_setfield(L, -2, "dx");
    lua_pushnumber(L, g.mouse.dy);
    lua_setfield(L, -2, "dy");
    lua_pushnumber(L, g.mouse.vx);
    lua_setfield(L, -2, "vx");
    lua_pushnumber(L, g.mouse.vy);
    lua_setfield(L, -2, "vy");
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
        if (apply_font() && g.L && g.scene_ok) g.scene_ok = call_init(g.L);
    }
    return TRUE;
}

static void tick(void) {
    if (!g.wall || (g.preview_parent && !update_preview_bounds()) || !g.back) return;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    double t  = (double)(now.QuadPart - g.t0.QuadPart) / g.qpf.QuadPart;
    double dt = (double)(now.QuadPart - g.tprev.QuadPart) / g.qpf.QuadPart;
    g.tprev = now;
    double max_dt = max(0.1, 2.0 / target_fps());
    if (dt > max_dt) dt = max_dt;                             /* bound catch-up without slowing low-FPS scenes */
    if (g.L && g.scene_ok) {
        lua_getglobal(g.L, "update");
        lua_pushnumber(g.L, t); lua_pushnumber(g.L, dt);
        push_mouse_input(g.L);
        if (lua_pcall(g.L, 3, 0, 0) != LUA_OK) {
            set_err(lua_tostring(g.L, -1)); lua_pop(g.L, 1);
            g.scene_ok = FALSE;                              /* чекаємо на виправлення файлу */
        }
    }
    g.mouse.dx = g.mouse.dy = g.mouse.vx = g.mouse.vy = 0;
    g.mouse.pressed = g.mouse.moved = FALSE;
    draw_err();
    HDC dc = GetDC(g.wall); present(dc); ReleaseDC(g.wall, dc);
}

static void relayout(void) {          /* зміна роздільності / панелі задач */
    if (g.preview_parent) return;    /* preview bounds follow the host window */
    update_monitor();
    if (g.screen_saver) g.work = g.mon;
    BOOL font_ok = apply_font();
    if (g.wall) {
        if (g.screen_saver)
            SetWindowPos(g.wall, HWND_TOPMOST, g.mon.left, g.mon.top,
                         g.mon.right - g.mon.left, g.mon.bottom - g.mon.top,
                         SWP_NOACTIVATE);
        else
            place_wall(NULL, SWP_NOZORDER);
    }
    if (font_ok && g.L && g.scene_ok) g.scene_ok = call_init(g.L);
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
        g.full_redraw = TRUE; present(dc);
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

static BOOL autostart_set(BOOL on);
static BOOL autostart_get(BOOL *on);
static BOOL screensaver_set(BOOL on);
static BOOL screensaver_get(BOOL *on);
static BOOL screensaver_start_now(void);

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

/* ───────────── автозапуск і точка входу ───────────── */

static BOOL registry_read_value(HKEY key, const WCHAR *name, RegistryValue *value) {
    memset(value, 0, sizeof(*value));
    DWORD size = 0, type = 0;
    LSTATUS result = RegQueryValueExW(key, name, NULL, &type, NULL, &size);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;

    BYTE *data = malloc(size ? size : 1);
    if (!data) return FALSE;
    result = RegQueryValueExW(key, name, NULL, &type, data, &size);
    if (result != ERROR_SUCCESS) {
        free(data);
        return FALSE;
    }
    value->type = type;
    value->size = size;
    value->data = data;
    value->present = TRUE;
    return TRUE;
}

static void registry_value_free(RegistryValue *value) {
    free(value->data);
    memset(value, 0, sizeof(*value));
}

static BOOL registry_is_string(const RegistryValue *value) {
    return (value->type == REG_SZ || value->type == REG_EXPAND_SZ) && value->size &&
        value->size % sizeof(WCHAR) == 0 &&
        wmemchr((const WCHAR *)value->data, L'\0', value->size / sizeof(WCHAR));
}

static BOOL write_registry_selection(HKEY key, const WCHAR *name, const RegistryValue *value) {
    if (value && value->present)
        return RegSetValueExW(key, name, 0, value->type, value->data, value->size) == ERROR_SUCCESS;
    LSTATUS result = RegDeleteValueW(key, name);
    return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND;
}

static BOOL normalize_absolute_path(const WCHAR *input, WCHAR out[MAX_PATH]) {
    if (!input[0] || !((input[0] == L'\\' && input[1] == L'\\') ||
        (input[1] == L':' && (input[2] == L'\\' || input[2] == L'/')))) return FALSE;
    WCHAR full[MAX_PATH];
    DWORD length = GetFullPathNameW(input, ARRAYSIZE(full), full, NULL);
    if (!length || length >= ARRAYSIZE(full)) return FALSE;
    length = GetLongPathNameW(full, out, MAX_PATH);
    if (!length || length >= MAX_PATH) wcscpy(out, full);
    return TRUE;
}

static BOOL path_equal(const WCHAR *left, const WCHAR *right) {
    if (CompareStringOrdinal(left, -1, right, -1, TRUE) == CSTR_EQUAL) return TRUE;
    WCHAR normalized_left[MAX_PATH], normalized_right[MAX_PATH];
    return normalize_absolute_path(left, normalized_left) && normalize_absolute_path(right, normalized_right) &&
        CompareStringOrdinal(normalized_left, -1, normalized_right, -1, TRUE) == CSTR_EQUAL;
}

/* HKCU survives switching sessions. Serialize updates by account SID across AsciiWall copies. */
static HANDLE lock_windows_settings(void) {
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return NULL;
    union { TOKEN_USER user; BYTE bytes[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]; } user;
    DWORD length;
    BOOL read = GetTokenInformation(token, TokenUser, user.bytes, sizeof user.bytes, &length);
    CloseHandle(token);
    WCHAR *sid;
    if (!read || !ConvertSidToStringSidW(user.user.User.Sid, &sid)) return NULL;
    WCHAR name[256];
    int formatted = swprintf(name, ARRAYSIZE(name), L"Global\\AsciiWall.WindowsSettings.%ls", sid);
    LocalFree(sid);
    if (formatted < 0) return NULL;
    HANDLE mutex = CreateMutexW(NULL, FALSE, name);
    if (!mutex) return NULL;
    DWORD result = WaitForSingleObject(mutex, 5000);
    if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) return mutex;
    CloseHandle(mutex);
    return NULL;
}

static BOOL startup_executable(WCHAR exe[MAX_PATH], BOOL enabling) {
    DWORD length = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (!length || length >= MAX_PATH) return FALSE;
    if (length >= 4 && !_wcsicmp(exe + length - 4, L".scr")) {
        static const WCHAR wallpaper_exe[] = L"asciiwall.exe";
        WCHAR *separator = wcsrchr(exe, L'\\');
        if (!separator || (size_t)(separator + 1 - exe) + ARRAYSIZE(wallpaper_exe) > MAX_PATH) return FALSE;
        wcscpy(separator + 1, wallpaper_exe);
        if (enabling) {
            DWORD attributes = GetFileAttributesW(exe);
            if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) return FALSE;
        }
    }
    return TRUE;
}

static BOOL read_startup_owner(HKEY key, const WCHAR *exe, BOOL *owned) {
    *owned = FALSE;
    RegistryValue entry;
    if (!registry_read_value(key, L"AsciiWall", &entry)) return FALSE;
    if (entry.present && registry_is_string(&entry)) {
        const WCHAR *command = (const WCHAR *)entry.data;
        WCHAR expanded[MAX_PATH * 2];
        if (entry.type == REG_EXPAND_SZ) {
            DWORD length = ExpandEnvironmentStringsW(command, expanded, ARRAYSIZE(expanded));
            command = length && length <= ARRAYSIZE(expanded) ? expanded : L"";
        }
        if (path_equal(command, exe)) {
            *owned = TRUE;
        } else if (*command) {
            int argc;
            WCHAR **argv = CommandLineToArgvW(command, &argc);
            if (argv) {
                *owned = argc > 0 && path_equal(argv[0], exe);
                LocalFree(argv);
            }
        }
    }
    registry_value_free(&entry);
    return TRUE;
}

static BOOL update_startup(const WCHAR *exe, BOOL on) {
    HKEY key;
    if (on) {
        if (RegCreateKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL)
            != ERROR_SUCCESS) return FALSE;
        WCHAR command[MAX_PATH + 3];
        swprintf(command, ARRAYSIZE(command), L"\"%ls\"", exe);
        const RegistryValue entry = { REG_SZ, (DWORD)((wcslen(command) + 1) * sizeof(WCHAR)), (BYTE *)command, TRUE };
        BOOL ok = write_registry_selection(key, L"AsciiWall", &entry);
        RegCloseKey(key);
        return ok;
    }
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    BOOL owned;
    BOOL ok = read_startup_owner(key, exe, &owned);
    RegCloseKey(key);
    if (!ok || !owned) return ok;
    result = RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    ok = read_startup_owner(key, exe, &owned) && (!owned || write_registry_selection(key, L"AsciiWall", NULL));
    RegCloseKey(key);
    return ok;
}

static BOOL autostart_set(BOOL on) {
    WCHAR exe[MAX_PATH];
    if (!startup_executable(exe, on)) return FALSE;
    HANDLE mutex = lock_windows_settings();
    if (!mutex) return FALSE;
    BOOL ok = update_startup(exe, on);
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return ok;
}

static BOOL autostart_get(BOOL *on) {
    *on = FALSE;
    WCHAR exe[MAX_PATH];
    if (!startup_executable(exe, FALSE)) return FALSE;
    HKEY key;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_KEY, 0, KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    BOOL ok = read_startup_owner(key, exe, on);
    RegCloseKey(key);
    return ok;
}

static BOOL screensaver_path(WCHAR *path, size_t capacity) {
    WCHAR module[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, module, ARRAYSIZE(module));
    if (!length || length >= ARRAYSIZE(module)) return FALSE;
    WCHAR *slash = wcsrchr(module, L'\\');
    if (!slash) return FALSE;
    *slash = 0;
    WCHAR joined[MAX_PATH], normalized[MAX_PATH];
    if (!join_path(joined, ARRAYSIZE(joined), module, L"asciiwall.scr") ||
        !normalize_absolute_path(joined, normalized) || wcslen(normalized) >= capacity) return FALSE;
    wcscpy(path, normalized);
    return TRUE;
}

static BOOL open_desktop_key(DWORD access, HKEY *key) {
    return RegOpenKeyExW(HKEY_CURRENT_USER, DESKTOP_KEY, 0, access, key) == ERROR_SUCCESS;
}

static BOOL read_screensaver_selection(HKEY desktop, WCHAR *path, size_t capacity,
                                       RegistryValue *raw_value) {
    if (!registry_read_value(desktop, L"SCRNSAVE.EXE", raw_value)) return FALSE;
    path[0] = 0;
    if (!raw_value->present) return TRUE;
    if (!registry_is_string(raw_value)) return FALSE;
    const WCHAR *value = (const WCHAR *)raw_value->data;
    WCHAR expanded[MAX_PATH];
    if (raw_value->type == REG_EXPAND_SZ) {
        DWORD length = ExpandEnvironmentStringsW(value, expanded, ARRAYSIZE(expanded));
        if (!length || length > ARRAYSIZE(expanded)) return TRUE;
        value = expanded;
    }
    WCHAR unquoted[MAX_PATH], normalized[MAX_PATH];
    size_t length = wcslen(value);
    if (length >= 2 && value[0] == L'\"' && value[length - 1] == L'\"') {
        if (length - 1 > ARRAYSIZE(unquoted)) return TRUE;
        wmemcpy(unquoted, value + 1, length - 2);
        unquoted[length - 2] = 0;
        value = unquoted;
    }
    if (normalize_absolute_path(value, normalized) && wcslen(normalized) < capacity)
        wcscpy(path, normalized);
    return TRUE;
}

static void notify_screensaver_change(void) {
    DWORD_PTR result;
    /* A hung notification recipient does not invalidate the registry selection. */
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                        (LPARAM)DESKTOP_KEY, SMTO_ABORTIFHUNG, 1000, &result);
}

static BOOL read_legacy_saver_backup(BOOL *valid, RegistryValue *original) {
    *valid = FALSE;
    memset(original, 0, sizeof(*original));
    HKEY key;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, SAVER_STATE_KEY, 0,
                                   KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;

    RegistryValue marker = { 0 };
    BOOL ok = registry_read_value(key, L"BackupValid", &marker);
    if (!ok) { RegCloseKey(key); return FALSE; }
    if (!marker.present) {
        registry_value_free(&marker);
        RegCloseKey(key);
        return TRUE;
    }
    if (marker.type != REG_DWORD || marker.size != sizeof(DWORD)) {
        registry_value_free(&marker);
        RegCloseKey(key);
        return FALSE;
    }
    DWORD is_valid = *(DWORD *)marker.data;
    registry_value_free(&marker);
    if (is_valid == 0) {
        RegCloseKey(key);
        return TRUE;
    }
    if (is_valid != 1) {
        RegCloseKey(key);
        return FALSE;
    }

    RegistryValue present = { 0 }, type = { 0 };
    ok = registry_read_value(key, L"OriginalPresent", &present);
    if (!ok || !present.present || present.type != REG_DWORD ||
        present.size != sizeof(DWORD)) {
        registry_value_free(&present);
        RegCloseKey(key);
        return FALSE;
    }
    DWORD has_original = *(DWORD *)present.data;
    registry_value_free(&present);
    if (has_original > 1) {
        RegCloseKey(key);
        return FALSE;
    }
    if (has_original) {
        ok = registry_read_value(key, L"OriginalType", &type);
        if (!ok || !type.present || type.type != REG_DWORD ||
            type.size != sizeof(DWORD)) {
            registry_value_free(&type);
            RegCloseKey(key);
            return FALSE;
        }
        DWORD original_type = *(DWORD *)type.data;
        registry_value_free(&type);
        if (original_type != REG_SZ && original_type != REG_EXPAND_SZ) {
            RegCloseKey(key);
            return FALSE;
        }
        RegistryValue data = { 0 };
        ok = registry_read_value(key, L"OriginalData", &data);
        if (!ok || !data.present || data.type != REG_BINARY ||
            !data.size || data.size % sizeof(WCHAR) ||
            !wmemchr((const WCHAR *)data.data, L'\0', data.size / sizeof(WCHAR))) {
            registry_value_free(&data);
            registry_value_free(original);
            RegCloseKey(key);
            return FALSE;
        }
        data.type = original_type;
        *original = data;
    }
    *valid = TRUE;
    RegCloseKey(key);
    return TRUE;
}

static BOOL clear_legacy_saver_backup(void) {
    HKEY key;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, SAVER_STATE_KEY, 0,
                                   KEY_SET_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    BOOL ok = write_registry_selection(key, L"BackupValid", NULL);
    if (ok) {
        RegDeleteValueW(key, L"OriginalPresent");
        RegDeleteValueW(key, L"OriginalType");
        RegDeleteValueW(key, L"OriginalData");
    }
    RegCloseKey(key);
    return ok;
}

/* Each normalized saver path names an atomic backup. REG_NONE represents a previous absent selection. */
static BOOL read_owned_saver_backup(const WCHAR *owner, RegistryValue *value) {
    *value = (RegistryValue){0};
    if (!*owner) return TRUE;
    HKEY key;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, OWNED_SAVER_KEY, 0, KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    BOOL ok = registry_read_value(key, owner, value);
    RegCloseKey(key);
    return ok && (!value->present || (value->type == REG_NONE && !value->size) || registry_is_string(value));
}

static BOOL write_owned_saver_backup(const WCHAR *owner, const RegistryValue *original) {
    HKEY key;
    LSTATUS result = original
        ? RegCreateKeyExW(HKEY_CURRENT_USER, OWNED_SAVER_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL)
        : RegOpenKeyExW(HKEY_CURRENT_USER, OWNED_SAVER_KEY, 0, KEY_SET_VALUE, &key);
    if (!original && result == ERROR_FILE_NOT_FOUND) return TRUE;
    if (result != ERROR_SUCCESS) return FALSE;
    const RegistryValue absent = { .type = REG_NONE, .present = TRUE };
    BOOL ok = write_registry_selection(key, owner, original && !original->present ? &absent : original);
    RegCloseKey(key);
    return ok;
}

static BOOL can_adopt_legacy_backup(const WCHAR *current, BOOL selected) {
    if (selected) return TRUE;
    const WCHAR *leaf = wcsrchr(current, L'\\');
    if (!leaf || _wcsicmp(leaf + 1, L"asciiwall.scr")) return FALSE;
    WCHAR sibling[MAX_PATH];
    wmemcpy(sibling, current, leaf + 1 - current);
    wcscpy(sibling + (leaf + 1 - current), L"asciiwall.exe");
    DWORD attributes = GetFileAttributesW(sibling);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL saver_selection_unchanged(HKEY desktop, const RegistryValue *expected) {
    RegistryValue current;
    if (!registry_read_value(desktop, L"SCRNSAVE.EXE", &current)) return FALSE;
    BOOL same = current.present == expected->present && (!current.present ||
        (current.type == expected->type && current.size == expected->size &&
         !memcmp(current.data, expected->data, current.size)));
    registry_value_free(&current);
    return same;
}

static BOOL screensaver_get(BOOL *on) {
    WCHAR current[MAX_PATH], target[MAX_PATH];
    RegistryValue raw = { 0 };
    HKEY desktop;
    *on = FALSE;
    if (!open_desktop_key(KEY_QUERY_VALUE, &desktop)) return FALSE;
    BOOL ok = read_screensaver_selection(desktop, current, ARRAYSIZE(current), &raw);
    RegCloseKey(desktop);
    registry_value_free(&raw);
    if (!ok || !screensaver_path(target, ARRAYSIZE(target))) return FALSE;
    *on = current[0] && path_equal(current, target);
    return TRUE;
}

static BOOL update_screensaver(const WCHAR *target, BOOL on, BOOL *selection_changed) {
    WCHAR current[MAX_PATH];
    RegistryValue raw = {0}, active_backup = {0}, target_backup = {0};
    HKEY desktop, writer = NULL;
    if (!open_desktop_key(KEY_QUERY_VALUE, &desktop)) return FALSE;
    BOOL ok = FALSE;
    if (!read_screensaver_selection(desktop, current, ARRAYSIZE(current), &raw)) goto done;
    BOOL selected = current[0] && path_equal(current, target);
    if (!on && !selected) {
        ok = read_owned_saver_backup(target, &target_backup) &&
            (!target_backup.present || write_owned_saver_backup(target, NULL));
        goto done;
    }
    if (!read_owned_saver_backup(current, &active_backup)) goto done;
    BOOL has_owned = active_backup.present, has_legacy = FALSE;
    if (!has_owned && can_adopt_legacy_backup(current, selected) &&
        !read_legacy_saver_backup(&has_legacy, &active_backup)) goto done;

    if (!on) {
        const RegistryValue *restore = active_backup.present && active_backup.type != REG_NONE ? &active_backup : NULL;
        if (!open_desktop_key(KEY_SET_VALUE, &writer) || !saver_selection_unchanged(desktop, &raw) ||
            !write_registry_selection(writer, L"SCRNSAVE.EXE", restore)) goto done;
        *selection_changed = TRUE;
        ok = has_legacy ? clear_legacy_saver_backup() : write_owned_saver_backup(target, NULL);
        goto done;
    }

    if (selected) {
        ok = !has_legacy || (write_owned_saver_backup(target, &active_backup) && clear_legacy_saver_backup());
        goto done;
    }
    if (!open_desktop_key(KEY_SET_VALUE, &writer) || !read_owned_saver_backup(target, &target_backup) ||
        !write_owned_saver_backup(target, has_owned || has_legacy ? &active_backup : &raw)) goto done;
    const RegistryValue selection = { REG_SZ, (DWORD)((wcslen(target) + 1) * sizeof(WCHAR)), (BYTE *)target, TRUE };
    if (!saver_selection_unchanged(desktop, &raw) || !write_registry_selection(writer, L"SCRNSAVE.EXE", &selection)) {
        write_owned_saver_backup(target, target_backup.present ? &target_backup : NULL);
        goto done;
    }
    *selection_changed = TRUE;
    if (has_owned) ok = write_owned_saver_backup(current, NULL);
    else if (has_legacy) ok = clear_legacy_saver_backup();
    else ok = TRUE;

done:
    registry_value_free(&target_backup);
    registry_value_free(&active_backup);
    registry_value_free(&raw);
    if (writer) RegCloseKey(writer);
    RegCloseKey(desktop);
    return ok;
}

static BOOL screensaver_set(BOOL on) {
    WCHAR target[MAX_PATH];
    if (!screensaver_path(target, ARRAYSIZE(target))) return FALSE;
    HANDLE mutex = lock_windows_settings();
    if (!mutex) return FALSE;
    BOOL changed = FALSE;
    BOOL ok = update_screensaver(target, on, &changed);
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    if (changed) notify_screensaver_change();
    return ok;
}
static BOOL screensaver_start_now(void) {
    WCHAR path[MAX_PATH], directory[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, directory, ARRAYSIZE(directory));
    if (!length || length >= ARRAYSIZE(directory)) return FALSE;
    WCHAR *slash = wcsrchr(directory, L'\\');
    if (!slash) return FALSE;
    *slash = 0;
    if (!join_path(path, ARRAYSIZE(path), directory, L"asciiwall.scr"))
        return FALSE;
    DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
        return FALSE;
    return (INT_PTR)ShellExecuteW(NULL, L"open", path, L"/s", directory, SW_SHOWNORMAL) > 32;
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
    if (g.L) lua_close(g.L);
    return 0;
}
