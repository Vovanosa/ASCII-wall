#define WIN32_LEAN_AND_MEAN
#include "scene_runtime.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define RGBX(v) RGB(((v) >> 16) & 255, ((v) >> 8) & 255, (v) & 255)   /* 0xRRGGBB -> COLORREF */

static unsigned utf8_next(const unsigned char **ps, const unsigned char *e) {
    const unsigned char *p = *ps; unsigned c = *p++;
    if (c >= 0xC0 && c < 0xE0 && p < e)          c = ((c & 0x1F) << 6) | (*p++ & 0x3F);
    else if (c >= 0xE0 && c < 0xF0 && p + 1 < e) { c = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; }
    else if (c >= 0xF0) { while (p < e && (*p & 0xC0) == 0x80) p++; c = '?'; }  /* поза BMP */
    *ps = p; return c;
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

void scene_set_error(SceneRuntime *scene, const char *message) {
    lstrcpynA(scene->error, message ? message : "unknown error", sizeof scene->error);
}

static void draw_error(SceneRuntime *scene) {          /* помилка сцени — червоний рядок над панеллю задач */
    CellRenderer *renderer = scene->renderer;
    if (!scene->error[0] || !renderer->back) return;
    if (renderer->tiles) {
        renderer_end_tiles(renderer);
        renderer_clear(renderer, renderer->style.background);
    }
    const unsigned char *s = (const unsigned char *)scene->error, *e = s + strlen(scene->error);
    for (int x = 0; x < renderer->cols; x++) {
        WCHAR ch = s < e ? (WCHAR)utf8_next(&s, e) : L' ';
        renderer_put(renderer, x, renderer->visible_rows - 1, ch < 32 ? L' ' : ch, RGB(255, 110, 110), RGB(60, 0, 0));
    }
}

static SceneRuntime *scene_for_lua(lua_State *L) {
    return *(SceneRuntime **)lua_getextraspace(L);
}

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
    CellRenderer *renderer = scene_for_lua(L)->renderer;
    renderer_put(renderer, argi(L, 1), argi(L, 2), arg_char(L, 3), opt_color(L, 4, RGB(255, 255, 255)), opt_color(L, 5, renderer->style.background));
    return 0;
}
/* text(x, y, str [, fg [, bg]]) — пробіли прозорі, зручно для спрайтів */
static int l_text(lua_State *L) {
    CellRenderer *renderer = scene_for_lua(L)->renderer;
    int x = argi(L, 1), y = argi(L, 2);
    size_t n; const unsigned char *s = (const unsigned char *)luaL_checklstring(L, 3, &n), *e = s + n;
    COLORREF fg = opt_color(L, 4, RGB(255, 255, 255)), bg = opt_color(L, 5, renderer->style.background);
    for (; s < e; x++) { WCHAR ch = (WCHAR)utf8_next(&s, e); if (ch != L' ') renderer_put(renderer, x, y, ch, fg, bg); }
    return 0;
}

/* overlay_text(x, y, str [, fg]) draws over the current cell without clearing it. */
static int l_overlay_text(lua_State *L) {
    CellRenderer *renderer = scene_for_lua(L)->renderer;
    int x = argi(L, 1), y = argi(L, 2);
    size_t n; const unsigned char *s = (const unsigned char *)luaL_checklstring(L, 3, &n), *e = s + n;
    COLORREF fg = opt_color(L, 4, RGB(255, 255, 255));
    for (; s < e; x++) {
        WCHAR ch = (WCHAR)utf8_next(&s, e);
        if (ch != L' ' && !renderer_overlay(renderer, x, y, ch, fg))
            return luaL_error(L, "not enough memory for the scene overlay");
    }
    return 0;
}
/* fill(x, y, w, h, ch [, fg [, bg]]) */
static int l_fill(lua_State *L) {
    CellRenderer *renderer = scene_for_lua(L)->renderer;
    int x0 = argi(L, 1), y0 = argi(L, 2), w = argi(L, 3), h = argi(L, 4);
    WCHAR ch = arg_char(L, 5);
    COLORREF fg = opt_color(L, 6, RGB(255, 255, 255)), bg = opt_color(L, 7, renderer->style.background);
    for (int y = max(y0, 0); y < min(y0 + h, renderer->rows); y++)
        for (int x = max(x0, 0); x < min(x0 + w, renderer->cols); x++) renderer_put(renderer, x, y, ch, fg, bg);
    return 0;
}
/* clear([bg]) */
static int l_clear(lua_State *L) {
    CellRenderer *renderer = scene_for_lua(L)->renderer;
    COLORREF bg = opt_color(L, 1, renderer->style.background);
    renderer_clear(renderer, bg);
    return 0;
}

static int l_begin_tile_grid(lua_State *L) {
    lua_Integer span = luaL_checkinteger(L, 1);
    DWORD groove = (DWORD)luaL_checkinteger(L, 2) & 0x00ffffff;
    lua_pushboolean(L, span >= 1 && span <= 8 && renderer_begin_tiles(scene_for_lua(L)->renderer, (int)span, groove));
    return 1;
}

static int l_tile_colors(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_Integer count = luaL_checkinteger(L, 2);
    luaL_argcheck(L, count >= 0 && count <= INT_MAX, 2, "invalid tile count");
    CellRenderer *renderer = scene_for_lua(L)->renderer;
    if (!renderer->tiles) {
        lua_pushboolean(L, FALSE);
        return 1;
    }
    for (lua_Integer i = 1; i <= count; ++i) {
        if (lua_rawgeti(L, 1, i) == LUA_TNUMBER && lua_isinteger(L, -1)) {
            lua_Unsigned tile = (lua_Unsigned)lua_tointeger(L, -1);
            if ((tile >> 24) <= INT_MAX)
                renderer_put_tile(renderer, (int)(tile >> 24), (DWORD)tile & 0x00ffffff);
        }
        lua_pop(L, 1);
    }
    lua_pushboolean(L, TRUE);
    return 1;
}
typedef struct SceneSetting {
    WCHAR key[64];
    double value;
} SceneSetting;

static BOOL profile_metadata(const WCHAR *key) {
    return !_wcsicmp(key, L"profile_initialized") || !_wcsicmp(key, L"live_enabled") ||
           !_wcsicmp(key, L"live_follow");
}

static BOOL read_scene_setting(const SceneRuntime *scene, const WCHAR *key, double *result) {
    if (scene->read_value && scene->read_value(scene->value_context, key, result)) return TRUE;
    if (!scene->ini) return FALSE;
    WCHAR value[64], *end;
    if (!scene->profile_section || !*scene->profile_section ||
        !GetPrivateProfileStringW(scene->profile_section, key, L"", value, ARRAYSIZE(value), scene->ini))
        GetPrivateProfileStringW(L"scene", key, L"", value, ARRAYSIZE(value), scene->ini);
    if (!value[0]) return FALSE;
    *result = wcstod(value, &end);
    return !*end;
}

static BOOL collect_scene_settings(const SceneRuntime *scene, const WCHAR *section,
                                   BOOL ignore_metadata, SceneSetting **settings, size_t *count) {
    DWORD capacity = 512;
    WCHAR *keys = NULL;
    for (;;) {
        WCHAR *next = realloc(keys, capacity * sizeof *next);
        if (!next) { free(keys); return FALSE; }
        keys = next;
        if (GetPrivateProfileStringW(section, NULL, L"", keys, capacity, scene->ini) < capacity - 2)
            break;
        if (capacity >= 1024 * 1024) { free(keys); return FALSE; }
        capacity *= 2;
    }

    size_t available = 0;
    for (const WCHAR *key = keys; *key; key += wcslen(key) + 1) available++;
    if (!available) { free(keys); return TRUE; }
    SceneSetting *next = realloc(*settings, (*count + available) * sizeof *next);
    if (!next) { free(keys); return FALSE; }
    *settings = next;
    for (const WCHAR *key = keys; *key; key += wcslen(key) + 1) {
        double value;
        if (wcslen(key) >= ARRAYSIZE(next->key) || (ignore_metadata && profile_metadata(key)) ||
            !read_scene_setting(scene, key, &value)) continue;
        wcscpy(next[*count].key, key);
        next[(*count)++].value = value;
    }
    free(keys);
    return TRUE;
}

static int compare_scene_keys(const void *left, const void *right) {
    const SceneSetting *a = left, *b = right;
    return _wcsicmp(a->key, b->key);
}

BOOL scene_settings_changed(SceneRuntime *scene, BOOL ignore_profile_metadata) {
    SceneSetting *settings = NULL;
    size_t count = 0;
    // Resolve shared keys through the same overrides used by Lua, including custom scene keys.
    if (!collect_scene_settings(scene, L"scene", ignore_profile_metadata, &settings, &count) ||
        (scene->profile_section && *scene->profile_section &&
         !collect_scene_settings(scene, scene->profile_section, ignore_profile_metadata, &settings, &count))) {
        free(settings);
        return FALSE;
    }
    if (count) qsort(settings, count, sizeof *settings, compare_scene_keys);
    size_t unique = 0;
    for (size_t i = 0; i < count; i++) {
        if (unique && !compare_scene_keys(&settings[unique - 1], &settings[i])) continue;
        if (unique != i) settings[unique] = settings[i];
        unique++;
    }
    BOOL changed = unique != scene->setting_count;
    for (size_t i = 0; !changed && i < unique; i++) {
        const SceneSetting *old = &scene->settings[i];
        changed = compare_scene_keys(old, &settings[i]) ||
            memcmp(&old->value, &settings[i].value, sizeof old->value) != 0;
    }
    if (changed) {
        free(scene->settings);
        scene->settings = settings;
        scene->setting_count = unique;
    } else {
        free(settings);
    }
    return changed;
}

/* scene_value(name [, default]) */
static int l_scene_value(lua_State *L) {
    size_t n;
    const char *name = luaL_checklstring(L, 1, &n);
    double def = lua_isnoneornil(L, 2) ? 0.0 : luaL_checknumber(L, 2);
    const LiveSceneValues *live = &scene_for_lua(L)->live;
    struct {
        const char *name;
        unsigned follow;
        double value;
    } overrides[] = {
        { "season", LIVE_SEASON, live->season },
        { "weather", LIVE_WEATHER, live->weather },
        { "time_of_day", LIVE_TIME, live->time_of_day },
        { "cloud_coverage", LIVE_CLOUDS, live->cloud_coverage },
        { "wind", LIVE_WIND, live->wind },
        { "rain_density", LIVE_WEATHER, live->density },
        { "snow_density", LIVE_WEATHER, live->density }
    };
    for (int i = 0; i < ARRAYSIZE(overrides); i++) {
        if ((live->follow & overrides[i].follow) && !strcmp(name, overrides[i].name)) {
            lua_pushnumber(L, overrides[i].value);
            return 1;
        }
    }

    char a[64];
    if (n >= sizeof a) { lua_pushnumber(L, def); return 1; }
    memcpy(a, name, n);
    a[n] = 0;

    WCHAR key[64];
    double value;
    BOOL found = MultiByteToWideChar(CP_UTF8, 0, a, -1, key, ARRAYSIZE(key)) &&
        read_scene_setting(scene_for_lua(L), key, &value);
    lua_pushnumber(L, found ? value : def);
    return 1;
}

static void set_grid(SceneRuntime *scene, lua_State *L) {
    const CellRenderer *renderer = scene->renderer;
    lua_pushinteger(L, renderer->cols);     lua_setglobal(L, "COLS");
    lua_pushinteger(L, renderer->rows);     lua_setglobal(L, "ROWS");
    lua_pushinteger(L, renderer->visible_rows); lua_setglobal(L, "VIS_ROWS");
    lua_pushinteger(L, renderer->cell_width);   lua_setglobal(L, "CELL_WIDTH");
    lua_pushinteger(L, renderer->cell_height);  lua_setglobal(L, "CELL_HEIGHT");
}

void scene_refresh_grid(SceneRuntime *scene) {
    if (scene->lua) set_grid(scene, scene->lua);
}

static BOOL call_init(SceneRuntime *scene, lua_State *L) {
    set_grid(scene, L);
    if (lua_getglobal(L, "init") != LUA_TFUNCTION) { lua_pop(L, 1); return TRUE; }
    if (lua_pcall(L, 0, 0, 0) == LUA_OK) return TRUE;
    scene_set_error(scene, lua_tostring(L, -1)); lua_pop(L, 1);
    return FALSE;
}

BOOL scene_resize_renderer(SceneRuntime *scene, RenderTarget target) {
    const char *error = renderer_resize(scene->renderer, target);
    if (!error) return TRUE;
    scene_set_error(scene, error);
    return FALSE;
}

// Set up a new Lua state before replacing the current scene.
BOOL scene_load(SceneRuntime *scene, const WCHAR *path, RenderTarget target) {
    size_t len;
    char *src = read_file(path, &len);
    if (!src) {
        scene_set_error(scene, "cannot read scene file (check asciiwall.ini)");
        return FALSE;
    }
    BOOL loaded = scene_load_source(scene, src, len, target);
    free(src);
    return loaded;
}

BOOL scene_load_source(SceneRuntime *scene, const char *code, size_t len, RenderTarget target) {
    CellRenderer *renderer = scene->renderer;
    lua_State *L = luaL_newstate();
    if (!L) {
        scene_set_error(scene, "could not allocate the Lua scene");
        return FALSE;
    }
    *(SceneRuntime **)lua_getextraspace(L) = scene;
    luaL_openlibs(L);
    lua_gc(L, LUA_GCGEN);
    // During a major cycle, start collecting before transient frame data can double the heap.
    lua_gc(L, LUA_GCPARAM, LUA_GCPPAUSE, 130);
    static const luaL_Reg api[] = {
        {"put", l_put}, {"text", l_text}, {"overlay_text", l_overlay_text}, {"fill", l_fill},
        {"clear", l_clear}, {"scene_value", l_scene_value},
        {"begin_tile_grid", l_begin_tile_grid}, {"tile_colors", l_tile_colors}, {NULL, NULL}
    };
    lua_pushglobaltable(L);
    luaL_setfuncs(L, api, 0);
    lua_pop(L, 1);

    if (len >= 3 && !memcmp(code, "\xEF\xBB\xBF", 3)) { code += 3; len -= 3; }  /* UTF-8 BOM */
    int rc = luaL_loadbufferx(L, code, len, "=scene", "t");
    if (rc == LUA_OK) rc = lua_pcall(L, 0, 0, 0);
    if (rc != LUA_OK) { scene_set_error(scene, lua_tostring(L, -1)); lua_close(L); return FALSE; }

    /* Налаштування сцени: font = { name, size }, background = 0xRRGGBB */
    RendererStyle previous_style = renderer->style;
    wcscpy(renderer->style.font_name, L"Consolas");
    renderer->style.font_size = 16;
    renderer->style.background = RGB(0, 0, 0);
    if (lua_getglobal(L, "font") == LUA_TTABLE) {
        if (lua_getfield(L, -1, "name") == LUA_TSTRING)
            MultiByteToWideChar(CP_UTF8, 0, lua_tostring(L, -1), -1, renderer->style.font_name,
                                ARRAYSIZE(renderer->style.font_name));
        if (lua_getfield(L, -2, "size") == LUA_TNUMBER) renderer->style.font_size = (int)lua_tonumber(L, -1);
        lua_pop(L, 2);
    }
    lua_pop(L, 1);
    if (lua_getglobal(L, "background") == LUA_TNUMBER) renderer->style.background = RGBX((unsigned)lua_tointeger(L, -1));
    lua_pop(L, 1);

    if (!scene_resize_renderer(scene, target)) {
        renderer->style = previous_style;
        lua_close(L);
        return FALSE;
    }
    renderer_end_tiles(renderer);
    renderer_end_overlays(renderer);
    if (!call_init(scene, L)) {
        char error[sizeof scene->error];
        memcpy(error, scene->error, sizeof error);
        lua_close(L);
        renderer_end_overlays(renderer);
        renderer->style = previous_style;
        if (!scene_resize_renderer(scene, target) || (scene->lua && !call_init(scene, scene->lua))) {
            scene->running = FALSE;
            return FALSE;
        }
        scene->running = scene->lua != NULL;
        renderer->full_redraw = TRUE;
        scene_set_error(scene, error);
        return FALSE;
    }

    if (scene->lua) lua_close(scene->lua);
    scene->lua = L;
    scene->running = TRUE;
    scene->error[0] = 0;
    renderer->full_redraw = TRUE;
    return TRUE;
}

void scene_reinitialize(SceneRuntime *scene) {
    if (scene->lua && scene->running) scene->running = call_init(scene, scene->lua);
}

BOOL scene_update_conditions(SceneRuntime *scene) {
    lua_State *L = scene->lua;
    if (!L || !scene->running) return FALSE;
    lua_getglobal(L, "update_conditions");
    if (!lua_isfunction(L, -1)) { lua_pop(L, 1); return FALSE; }
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) { lua_pop(L, 1); return FALSE; }
    if (lua_getglobal(L, "background") == LUA_TNUMBER)
        scene->renderer->style.background = RGBX((unsigned)lua_tointeger(L, -1));
    lua_pop(L, 1);
    return TRUE;
}

static void push_mouse_input(lua_State *L, const SceneInput *input, BOOL enabled) {
    lua_createtable(L, 0, 16);
    lua_pushboolean(L, enabled && input->inside);
    lua_setfield(L, -2, "inside");
    lua_pushboolean(L, enabled && input->left_down);
    lua_setfield(L, -2, "down");
    lua_pushboolean(L, enabled && input->pressed);
    lua_setfield(L, -2, "pressed");
    lua_pushboolean(L, enabled && input->moved);
    lua_setfield(L, -2, "moved");
    lua_pushnumber(L, input->x);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, input->y);
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, input->dx);
    lua_setfield(L, -2, "dx");
    lua_pushnumber(L, input->dy);
    lua_setfield(L, -2, "dy");
    lua_pushnumber(L, input->vx);
    lua_setfield(L, -2, "vx");
    lua_pushnumber(L, input->vy);
    lua_setfield(L, -2, "vy");
    lua_pushnumber(L, input->press_x);
    lua_setfield(L, -2, "press_x");
    lua_pushnumber(L, input->press_y);
    lua_setfield(L, -2, "press_y");
    lua_pushnumber(L, input->drag_x);
    lua_setfield(L, -2, "drag_x");
    lua_pushnumber(L, input->drag_y);
    lua_setfield(L, -2, "drag_y");
    lua_pushnumber(L, enabled ? input->wheel : 0);
    lua_setfield(L, -2, "wheel");
    lua_pushboolean(L, enabled && input->released);
    lua_setfield(L, -2, "released");
}

void scene_frame(SceneRuntime *scene, double t, double dt, const SceneInput *input, BOOL mouse_enabled) {
    lua_State *L = scene->lua;
    if (L && scene->running) {
        lua_getglobal(L, "update");
        lua_pushnumber(L, t);
        lua_pushnumber(L, dt);
        push_mouse_input(L, input, mouse_enabled);
        if (lua_pcall(L, 3, 0, 0) != LUA_OK) {
            scene_set_error(scene, lua_tostring(L, -1));
            lua_pop(L, 1);
            scene->running = FALSE;
        }
    }
    draw_error(scene);
}

void scene_close(SceneRuntime *scene) {
    if (scene->lua) lua_close(scene->lua);
    free(scene->settings);
    scene->settings = NULL;
    scene->setting_count = 0;
    scene->lua = NULL;
    scene->running = FALSE;
}
