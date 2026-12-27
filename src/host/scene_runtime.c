#define WIN32_LEAN_AND_MEAN
#include "scene_runtime.h"
#include "../discover/bouquet_render.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>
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
    if (renderer->tiles || renderer->raster || renderer->glow) {
        renderer_end_raster(renderer);
        renderer_end_tiles(renderer);
        renderer_end_glow(renderer);
        renderer_end_cell_paint(renderer);
        renderer_clear(renderer, renderer->style.background);
    }
    const unsigned char *s = (const unsigned char *)scene->error, *e = s + strlen(scene->error);
    for (int x = 0; x < renderer->cols; x++) {
        WCHAR ch = s < e ? (WCHAR)utf8_next(&s, e) : L' ';
        renderer_put(renderer, x, renderer->visible_rows - 1, ch < 32 ? L' ' : ch, RGB(255, 110, 110), RGB(60, 0, 0));
    }
}

// Lua copies the main thread's extra space into coroutines. Keep one stable
// binding so a prepared state and its closures can move to the host together.
typedef struct SceneBinding {
    SceneRuntime *scene;
    CellRenderer *renderer;
} SceneBinding;

void scene_rebind(SceneRuntime *scene, CellRenderer *renderer) {
    scene->renderer = renderer;
    if (scene->binding) *scene->binding = (SceneBinding){ scene, renderer };
}

static SceneRuntime *scene_for_lua(lua_State *L) {
    return (*(SceneBinding **)lua_getextraspace(L))->scene;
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

static int l_begin_glow(lua_State *L) {
    lua_pushboolean(L, renderer_begin_glow(scene_for_lua(L)->renderer));
    return 1;
}

/* Each light fades to the scene background outside its elliptical footprint. */
static int l_glow_light(lua_State *L) {
    renderer_glow_light(scene_for_lua(L)->renderer, luaL_checknumber(L, 1), luaL_checknumber(L, 2),
        luaL_checknumber(L, 3), luaL_checknumber(L, 4), opt_color(L, 5, RGB(255, 255, 255)),
        luaL_checknumber(L, 6), luaL_optnumber(L, 7, 0), luaL_optnumber(L, 8, 0));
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

/* raster(width, height, pixels) expects top-down BGRX pixels. */
static int l_raster(lua_State *L) {
    lua_Integer width = luaL_checkinteger(L, 1), height = luaL_checkinteger(L, 2);
    luaL_argcheck(L, width > 0 && width <= 1024, 1, "invalid raster width");
    luaL_argcheck(L, height > 0 && height <= 1024, 2, "invalid raster height");
    size_t length;
    const char *pixels = luaL_checklstring(L, 3, &length);
    luaL_argcheck(L, length == (size_t)width * height * 4, 3, "invalid raster data size");
    if (!renderer_set_raster(scene_for_lua(L)->renderer, (int)width, (int)height, pixels))
        return luaL_error(L, "could not allocate scene raster");
    return 0;
}

typedef struct {
    int width, height, left, origin_z, columns, rows;
    const char *mesh;
    uint32_t data[];
} TerrainRaster;

static int l_terrain_clock(lua_State *L) {
    LARGE_INTEGER ticks, frequency;
    QueryPerformanceCounter(&ticks);
    QueryPerformanceFrequency(&frequency);
    lua_pushnumber(L, (double)ticks.QuadPart / frequency.QuadPart);
    return 1;
}

static int l_terrain_world_ready(lua_State *L) {
    scene_for_lua(L)->terrain_generation = luaL_checknumber(L, 1);
    return 0;
}

/* A top-down mesh stores pairs of float height and BGRX color at 1 x 2 world-unit spacing. */
static int l_terrain_raster(lua_State *L) {
    lua_Integer width = luaL_checkinteger(L, 1), height = luaL_checkinteger(L, 2);
    lua_Integer left = luaL_checkinteger(L, 3), origin_z = luaL_checkinteger(L, 4);
    lua_Integer columns = luaL_checkinteger(L, 5), rows = luaL_checkinteger(L, 6);
    luaL_argcheck(L, width > 0 && width <= 1024 && height > 0 && height <= 1024, 1, "invalid terrain raster size");
    luaL_argcheck(L, left >= INT_MIN && left <= INT_MAX && origin_z >= INT_MIN && origin_z <= INT_MAX, 3, "invalid terrain origin");
    luaL_argcheck(L, columns >= 2 && columns <= 4096 && rows >= 2 && rows <= 1024, 5, "invalid terrain dimensions");
    size_t length;
    const char *mesh = luaL_checklstring(L, 7, &length);
    size_t cells = (size_t)columns * rows;
    luaL_argcheck(L, length == cells * 8, 7, "invalid terrain mesh size");
    for (size_t i = 0; i < cells; ++i) {
        float sample;
        memcpy(&sample, mesh + i * 8, sizeof sample);
        if (!isfinite(sample) || sample < -512 || sample > 130)
            return luaL_argerror(L, 7, "terrain height out of range");
    }
    TerrainRaster *terrain = lua_newuserdatauv(L, sizeof *terrain + ((size_t)width * height + cells) * sizeof(uint32_t), 1);
    *terrain = (TerrainRaster){.width = (int)width, .height = (int)height, .left = (int)left,
        .origin_z = (int)origin_z, .columns = (int)columns, .rows = (int)rows, .mesh = mesh};
    luaL_setmetatable(L, "AsciiWall.terrain");
    lua_pushvalue(L, 7);
    lua_setiuservalue(L, -2, 1);
    return 1;
}

static float terrain_height(const char *mesh, size_t i) {
    float height;
    memcpy(&height, mesh + i * 8, sizeof height);
    return height;
}

static uint32_t terrain_color(const char *mesh, size_t i, const uint32_t *water) {
    if (water[i]) return water[i];
    uint32_t color;
    memcpy(&color, mesh + i * 8 + 4, sizeof color);
    return color & 0x00ffffff;
}

static uint32_t blend_terrain_color(uint32_t a, uint32_t b, double fraction) {
    // Keep shorelines, sediment edges, and adjoining water materials distinct.
    if ((a ^ b) & 0xff000000) return fraction < 0.5 ? a : b;
    unsigned weight = (unsigned)(fraction * fraction * (3 - 2 * fraction) * 256);
    unsigned rb = (((a & 0xff00ff) * (256 - weight) + (b & 0xff00ff) * weight) >> 8) & 0xff00ff;
    unsigned g = (((a & 0x00ff00) * (256 - weight) + (b & 0x00ff00) * weight) >> 8) & 0x00ff00;
    return (a & 0xff000000) | rb | g;
}

static int l_terrain_draw(lua_State *L) {
    TerrainRaster *field = luaL_checkudata(L, 1, "AsciiWall.terrain");
    double camera_x = luaL_checknumber(L, 2), camera_z = luaL_checknumber(L, 3);
    luaL_argcheck(L, isfinite(camera_x) && isfinite(camera_z) && fabs(camera_x) < INT_MAX && fabs(camera_z) < INT_MAX,
        2, "invalid terrain camera");
    luaL_checktype(L, 4, LUA_TTABLE);
    size_t palette_length;
    const char *palette = luaL_checklstring(L, 5, &palette_length);
    lua_getiuservalue(L, 1, 1);
    const char *mesh = lua_tolstring(L, -1, NULL);
    luaL_argcheck(L, mesh == field->mesh, 1, "terrain mesh was replaced");
    int columns = field->columns, rows = field->rows, w = field->width, h = field->height;
    uint32_t *pixels = field->data, *water = pixels + (size_t)w * h;
    memset(water, 0, (size_t)columns * rows * sizeof *water);
    lua_pushnil(L);
    while (lua_next(L, 4)) {
        lua_Unsigned id = (lua_Unsigned)lua_tointeger(L, -2);
        lua_Integer color = lua_tointeger(L, -1);
        int64_t x = (int32_t)(id >> 32) - (int64_t)field->left;
        int64_t z = (int32_t)id - (int64_t)field->origin_z;
        if (x >= 0 && x < columns && z >= 0 && z / 2 < rows && !(z & 1) &&
            color > 0 && (lua_Unsigned)color <= palette_length / 4) {
            uint32_t pixel;
            memcpy(&pixel, palette + (size_t)(color - 1) * 4, 4);
            water[(size_t)(z / 2) * columns + (size_t)x] = (pixel & 0x00ffffff) | ((uint32_t)min(color, 255) << 24);
        }
        lua_pop(L, 1);
    }

    // A fixed 61-degree downward pitch. Near terrain hides samples behind it.
    const double forward = 0.4848096202, down = 0.8746197071, altitude = 147, focal = h * 0.96;
    double local_x = camera_x - field->left, local_z = camera_z - field->origin_z;
    luaL_argcheck(L, local_x >= 0 && local_x < columns && local_z >= 0 && local_z < rows * 2,
        2, "camera is outside the prepared terrain");
    int first = max(0, min(rows - 1, (int)((local_z - 35) / 2)));
    for (int col = 0; col < w; ++col) {
        double ray = (col - (w - 1) * 0.5) / focal;
        int bottom = h - 1;
        double previous_y = h;
        uint32_t previous_color = 0;
        for (int row = first; row < rows && bottom >= 0; ++row) {
            size_t base = (size_t)row * columns;
            double reach = row * 2 - local_z;
            double depth = reach * forward + (altitude - 18) * down, drop = altitude;
            double x = local_x + ray * depth;
            for (int pass = 0; pass < 2; ++pass) {
                double sample = max(0, min((double)columns - 1.001, x));
                int left = (int)sample;
                double a = terrain_height(mesh, base + left), b = terrain_height(mesh, base + left + 1);
                drop = altitude - (a + (b - a) * (sample - left));
                depth = reach * forward + drop * down;
                x = local_x + ray * depth;
            }
            double y = (h - 1) * 0.5 - focal * ((reach * down - drop * forward) / depth);
            double sample = max(0, min((double)columns - 1.001, x));
            int left = (int)sample;
            uint32_t color = blend_terrain_color(terrain_color(mesh, base + left, water),
                terrain_color(mesh, base + left + 1, water), sample - left);
            if (y <= bottom) {
                int top = y <= 0 ? 0 : (int)ceil(y);
                for (int line = top; line <= bottom; ++line) {
                    double fraction = previous_color && previous_y > y ? min(1.0, (line - y) / (previous_y - y)) : 0;
                    pixels[(size_t)line * w + col] = blend_terrain_color(color, previous_color, fraction) & 0x00ffffff;
                }
                bottom = top - 1;
            }
            previous_y = y;
            previous_color = color;
        }
        for (int line = 0; line <= bottom; ++line) pixels[(size_t)line * w + col] = previous_color & 0x00ffffff;
    }
    if (!renderer_set_raster(scene_for_lua(L)->renderer, w, h, (const char *)pixels))
        return luaL_error(L, "could not allocate terrain raster");
    return 0;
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
    lua_pushinteger(L, renderer->target_width);  lua_setglobal(L, "VIEW_WIDTH");
    lua_pushinteger(L, renderer->target_height); lua_setglobal(L, "VIEW_HEIGHT");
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
    if (!scene->binding) scene->binding = malloc(sizeof *scene->binding);
    if (!scene->binding) {
        lua_close(L);
        scene_set_error(scene, "could not allocate the Lua scene binding");
        return FALSE;
    }
    scene_rebind(scene, renderer);
    *(SceneBinding **)lua_getextraspace(L) = scene->binding;
    luaL_openlibs(L);
    lua_gc(L, LUA_GCGEN);
    // During a major cycle, start collecting before transient frame data can double the heap.
    lua_gc(L, LUA_GCPARAM, LUA_GCPPAUSE, 130);
    static const luaL_Reg api[] = {
        {"put", l_put}, {"text", l_text}, {"overlay_text", l_overlay_text}, {"fill", l_fill},
        {"clear", l_clear}, {"scene_value", l_scene_value},
        {"begin_tile_grid", l_begin_tile_grid}, {"tile_colors", l_tile_colors},
        {"begin_glow", l_begin_glow}, {"glow_light", l_glow_light},
        {"raster", l_raster}, {"terrain_clock", l_terrain_clock},
        {"terrain_raster", l_terrain_raster}, {"terrain_draw", l_terrain_draw},
        {"terrain_world_ready", l_terrain_world_ready}, {NULL, NULL}
    };
    luaL_newmetatable(L, "AsciiWall.terrain");
    lua_pop(L, 1);
    lua_pushglobaltable(L);
    luaL_setfuncs(L, api, 0);
    lua_pop(L, 1);
    bouquet_register(L, &scene->binding->renderer);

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
    renderer_end_raster(renderer);
    renderer_end_glow(renderer);
    renderer_end_cell_paint(renderer);
    renderer_end_overlays(renderer);
    if (!call_init(scene, L)) {
        char error[sizeof scene->error];
        memcpy(error, scene->error, sizeof error);
        lua_close(L);
        renderer_end_overlays(renderer);
        renderer_end_glow(renderer);
        renderer_end_cell_paint(renderer);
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
    scene->terrain_generation = 0;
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
    if (scene->renderer) renderer_end_cell_paint(scene->renderer);
    free(scene->settings);
    scene->settings = NULL;
    free(scene->binding);
    scene->binding = NULL;
    scene->setting_count = 0;
    scene->lua = NULL;
    scene->terrain_generation = 0;
    scene->running = FALSE;
}
