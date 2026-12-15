#define WIN32_LEAN_AND_MEAN
#include "discover.h"
#include "resources.h"
#include "../host/scene_runtime.h"
#include "../host/windows_paths.h"
#include "../settings/settings_data.h"
#include <limits.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    const WCHAR *name, *description, *settings_key;
    const WCHAR *search_terms;
    int resource, poster, first_variant;
    BOOL wallpaper;
    const DiscoverOption *options;
    size_t option_count;
} DiscoverEntry;

static const DiscoverOption hanoi_options[] = {
    { L"rings", L"Rings", 3, 10, 1, 5, FALSE, TRUE },
    { L"speed", L"Speed", 50, 500, 25, 100, TRUE, TRUE },
};

/* Persisted values match the pattern order in fractals.lua. Append new choices. */
static const WCHAR *const fractal_choices[] = {
    L"All",
    L"Sierpi\u0144ski Triangle",
    L"Barnsley Fern",
    L"Sierpi\u0144ski Carpet",
    L"Heighway Dragon",
    L"Koch Snowflake",
    L"Fractal Tree",
    L"Vicsek Fractal",
    L"Hexaflake",
    L"L\u00e9vy C Curve",
    L"Cantor Dust",
};

static const DiscoverOption fractal_options[] = {
    { L"fractal", L"Fractal", 0, ARRAYSIZE(fractal_choices) - 1, 1, 0, FALSE, FALSE, fractal_choices },
    { L"speed", L"Speed", 1, 200, 1, 100, TRUE, TRUE },
};

static const DiscoverOption aquarium_options[] = {
    { L"fish", L"Fish density", 8, 48, 4, 24, FALSE, TRUE },
};

static const DiscoverOption ant_options[] = {
    { L"colony", L"Colony size", 24, 128, 8, 40, FALSE, TRUE },
};

static const DiscoverOption deep_sea_options[] = {
    { L"horizontal_drift", L"Horizontal drift", -100, 100, 5, 50, TRUE, TRUE },
    { L"vertical_drift", L"Vertical drift", -100, 100, 5, -25, TRUE, TRUE },
    { L"plankton_density", L"Plankton density", 25, 300, 25, 100, TRUE, TRUE },
};

static const WCHAR *const bouquet_bases[] = { L"Vase", L"Paper wrap", L"Tied stems" };

static const DiscoverOption bouquet_options[] = {
    { L"stems", L"Stem count", 5, 25, 1, 15, FALSE, TRUE },
    { L"sway_speed", L"Wind speed", 0, 100, 5, 35, TRUE, TRUE },
    { .key = L"daisies", .label = L"Daisies", .max = 1, .step = 1, .default_value = 1, .checkbox = TRUE },
    { .key = L"poppies", .label = L"Poppies", .max = 1, .step = 1, .default_value = 1, .checkbox = TRUE },
    { .key = L"cornflowers", .label = L"Cornflowers", .max = 1, .step = 1, .default_value = 1, .checkbox = TRUE },
    { .key = L"sunflowers", .label = L"Sunflowers", .max = 1, .step = 1, .default_value = 1, .checkbox = TRUE },
    { .key = L"lavender", .label = L"Lavender", .max = 1, .step = 1, .default_value = 1, .checkbox = TRUE },
    { .key = L"tulips", .label = L"Tulips", .max = 1, .step = 1, .checkbox = TRUE },
    { .key = L"roses", .label = L"Roses", .max = 1, .step = 1, .checkbox = TRUE },
    [DISCOVER_BOUQUET_BASE] = { L"base", L"Base", 0, ARRAYSIZE(bouquet_bases) - 1, 1, 0, FALSE, FALSE, bouquet_bases },
    [DISCOVER_BOUQUET_SEED] = { .key = L"seed", .min = 1, .max = 2147483646, .step = 1, .default_value = 2026 },
};

_Static_assert(ARRAYSIZE(bouquet_options) <= DISCOVER_MAX_OPTIONS, "Bouquet tuning exceeds draft capacity");

static const DiscoverEntry entries[] = {
    {
        .name = L"Tower of Hanoi",
        .description = L"Left-drag anywhere on the desktop to orbit and tilt. Scroll to turn sideways.",
        .settings_key = L"hanoi",
        .resource = IDR_DISCOVER_HANOI,
        .wallpaper = TRUE,
        .poster = IDB_DISCOVER_HANOI,
        .options = hanoi_options,
        .option_count = ARRAYSIZE(hanoi_options),
    },
    {
        .name = L"Fractal Drawing",
        .description = L"Watch ten fractals appear dot by dot. Pick a pattern or cycle through them all.",
        .search_terms = L"triangle fern carpet dragon snowflake tree Vicsek Hexaflake L\u00e9vy Levy C Curve Cantor Dust",
        .settings_key = L"fractals",
        .resource = IDR_DISCOVER_FRACTALS,
        .wallpaper = TRUE,
        .poster = IDB_DISCOVER_FRACTALS,
        .first_variant = IDB_FRACTAL_FIRST,
        .options = fractal_options,
        .option_count = ARRAYSIZE(fractal_options),
    },
    {
        .name = L"ASCII Aquarium",
        .description = L"Watch fish drift through a planted tank. Click or drag on the desktop to feed them.",
        .search_terms = L"fish freshwater feeding food density planted tank",
        .settings_key = L"aquarium",
        .resource = IDR_DISCOVER_AQUARIUM,
        .wallpaper = TRUE,
        .poster = IDB_DISCOVER_AQUARIUM,
        .options = aquarium_options,
        .option_count = ARRAYSIZE(aquarium_options),
    },
    {
        .name = L"Ant Trails",
        .description = L"Two rival colonies steal crumbs and carry leaves in pairs. Left-click or drag to add food.",
        .search_terms = L"ants colony food crumbs pheromone forest",
        .settings_key = L"ants",
        .resource = IDR_DISCOVER_ANTS,
        .wallpaper = TRUE,
        .poster = IDB_DISCOVER_ANTS,
        .options = ant_options,
        .option_count = ARRAYSIZE(ant_options),
    },
    {
        .name = L"Neon Grid",
        .description = L"A throwback to early Android live wallpapers. Click or drag to launch pulses.",
        .search_terms = L"neon grid android nexus retro glow trails lights",
        .resource = IDR_DISCOVER_NEON_GRID,
        .wallpaper = TRUE,
        .poster = IDB_DISCOVER_NEON_GRID,
    },
    {
        .name = L"Windows Alchemy",
        .description = L"The original Alchemy effect from Windows Media Player Legacy, driven by your Windows audio output.",
        .search_terms = L"windows media player legacy alchemy visualization music sound",
        .resource = ID_DISCOVER_LEGACY_ALCHEMY,
        .poster = IDB_DISCOVER_ALCHEMY,
        .wallpaper = TRUE,
    },
    {
        .name = L"Procedural World",
        .description = L"Fly slowly along a changing river. About a year passes each second as bends migrate and old channels become lakes or dry out.",
        .search_terms = L"terrain temperature hydrology rivers lakes landscape simulation",
        .resource = IDR_DISCOVER_WORLD,
        .poster = IDB_DISCOVER_WORLD,
        .wallpaper = TRUE,
    },
    {
        .name = L"World Weather",
        .description = L"Explore near-surface temperatures and winds around the globe.",
        .search_terms = L"world weather temperature wind forecast global globe map heat NOAA GFS",
        .resource = ID_DISCOVER_WORLD_WEATHER,
        .wallpaper = TRUE,
        .poster = IDB_DISCOVER_WEATHER,
    },
    {
        .name = L"Deep Sea",
        .description = L"Negative drift moves left or up. Click to light up plankton or drag to stir the water.",
        .search_terms = L"jellyfish ocean underwater marine bioluminescence glow plankton density current drift direction",
        .settings_key = L"deep_sea",
        .resource = IDR_DISCOVER_DEEP_SEA,
        .wallpaper = TRUE,
        .poster = IDB_DISCOVER_DEEP_SEA,
        .options = deep_sea_options,
        .option_count = ARRAYSIZE(deep_sea_options),
    },
    {
        .name = L"Wildflower Bouquet",
        .description = L"On the desktop, drag to rotate and tilt the bouquet. Scroll to zoom.",
        .search_terms = L"3D flowers vase paper wrap daisy daisies poppy poppies cornflowers sunflowers lavender tulip tulips rose roses foliage stems wind sway seed",
        .settings_key = L"bouquet",
        .resource = IDR_DISCOVER_BOUQUET,
        .wallpaper = TRUE,
        .poster = IDB_DISCOVER_BOUQUET,
        .options = bouquet_options,
        .option_count = ARRAYSIZE(bouquet_options),
    },
};

_Static_assert(ARRAYSIZE(entries) == DISCOVER_CATALOG_SIZE, "Discover search capacity must match the catalog");

static ULONGLONG world_generation;

void discover_new_world(void) {
    FILETIME now;
    GetSystemTimePreciseAsFileTime(&now);
    ULONGLONG ticks = ((ULONGLONG)now.dwHighDateTime << 32) | now.dwLowDateTime;
    ULONGLONG micros = (ticks - min(ticks, 116444736000000000ULL)) / 10;
    world_generation = max(world_generation + 1, micros);
}

ULONGLONG discover_world_generation(void) { return world_generation; }

BOOL discover_world_creating(const SceneRuntime *scene) {
    const DiscoverPreferences *preferences = scene->value_context;
    if (scene->read_value != discover_read_value || !preferences ||
        discover_wallpaper_id(preferences->entry) != IDR_DISCOVER_WORLD) return FALSE;
    return scene->running && !scene->error[0] &&
        (!scene->renderer->raster || scene->terrain_generation != (double)world_generation);
}

size_t discover_count(void) { return ARRAYSIZE(entries); }
BOOL discover_is_weather_map(size_t entry) {
    return discover_wallpaper_id(entry) == ID_DISCOVER_WORLD_WEATHER;
}
const WCHAR *discover_name(size_t entry) { return entries[entry].name; }
const WCHAR *discover_description(size_t entry) { return entries[entry].description; }
const WCHAR *discover_search_terms(size_t entry) {
    return entries[entry].search_terms ? entries[entry].search_terms : entries[entry].description;
}

unsigned discover_wallpaper_id(size_t entry) {
    return entry < discover_count() && entries[entry].wallpaper ? (unsigned)entries[entry].resource : 0;
}

size_t discover_wallpaper_entry(unsigned id) {
    for (size_t i = 0; id && i < discover_count(); i++)
        if (discover_wallpaper_id(i) == id) return i;
    return SIZE_MAX;
}

const DiscoverOption *discover_options(size_t entry, size_t *count) {
    *count = entry < discover_count() ? entries[entry].option_count : 0;
    return *count ? entries[entry].options : NULL;
}

BOOL discover_load(SceneRuntime *scene, size_t entry, RenderTarget target) {
    if (entry >= discover_count()) return FALSE;
    HMODULE module = GetModuleHandleW(NULL);
    HRSRC info = FindResourceW(module, MAKEINTRESOURCEW(entries[entry].resource), RT_RCDATA);
    HGLOBAL data = info ? LoadResource(module, info) : NULL;
    const char *source = data ? LockResource(data) : NULL;
    return source && scene_load_source(scene, source, SizeofResource(module, info), target);
}

HBITMAP discover_thumbnail(size_t entry) {
    if (entry >= discover_count() || !entries[entry].poster) return NULL;
    return LoadBitmapW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(entries[entry].poster));
}

void discover_paint_thumbnail(HDC dc, const RECT *bounds, HBITMAP thumbnail) {
    BITMAP bitmap;
    if (!thumbnail || !GetObjectW(thumbnail, sizeof bitmap, &bitmap)) {
        FillRect(dc, bounds, GetSysColorBrush(COLOR_WINDOW));
        return;
    }
    HDC image = CreateCompatibleDC(dc);
    if (!image) return;
    HGDIOBJ original = SelectObject(image, thumbnail);
    if (original && original != HGDI_ERROR) {
        int saved = SaveDC(dc);
        if (saved) {
            SetStretchBltMode(dc, HALFTONE);
            SetBrushOrgEx(dc, 0, 0, NULL);
        }
        StretchBlt(dc, bounds->left, bounds->top, bounds->right - bounds->left,
                   bounds->bottom - bounds->top, image, 0, 0, bitmap.bmWidth, bitmap.bmHeight, SRCCOPY);
        if (saved) RestoreDC(dc, saved);
        SelectObject(image, original);
    }
    DeleteDC(image);
}

HBITMAP discover_variant_thumbnail(const DiscoverPreferences *preferences) {
    if (preferences->entry >= discover_count()) return NULL;
    const DiscoverEntry *entry = &entries[preferences->entry];
    int pattern = preferences->values[0];
    if (!entry->first_variant || pattern < 1 || pattern > entry->options[0].max) return NULL;
    return LoadBitmapW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(entry->first_variant + pattern - 1));
}

int discover_new_bouquet_seed(int previous) {
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    uint64_t bits = (uint64_t)counter.QuadPart + (uint64_t)previous * UINT64_C(0x9e3779b97f4a7c15);
    bits = (bits ^ (bits >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    bits = (bits ^ (bits >> 27)) * UINT64_C(0x94d049bb133111eb);
    bits ^= bits >> 31;
    const uint64_t range = bouquet_options[DISCOVER_BOUQUET_SEED].max;
    return (int)(((uint64_t)previous + bits % (range - 1)) % range + 1);
}

HBITMAP discover_bouquet_preview(DiscoverPreferences *preferences) {
    RECT bounds = {0, 0, DISCOVER_THUMB_WIDTH, DISCOVER_THUMB_HEIGHT};
    RenderTarget target = { .bounds = bounds, .work_area = bounds, .dpi = 96, .symbol_size = 6 };
    CellRenderer renderer = {0};
    SceneRuntime scene = { .renderer = &renderer, .read_value = discover_read_value, .value_context = preferences };
    const SceneInput input = {0};
    HBITMAP image = NULL;
    if (discover_load(&scene, preferences->entry, target)) {
        scene_frame(&scene, 0, 0, &input, FALSE);
        HDC screen = scene.running ? GetDC(NULL) : NULL;
        if (screen) {
            HDC dc = CreateCompatibleDC(screen);
            HBITMAP bitmap = dc ? CreateCompatibleBitmap(screen, bounds.right, bounds.bottom) : NULL;
            HGDIOBJ original = bitmap ? SelectObject(dc, bitmap) : NULL;
            if (original && original != HGDI_ERROR) {
                HGDIOBJ font = SelectObject(dc, renderer.font);
                if (font && font != HGDI_ERROR) {
                    SetBkColor(dc, renderer.style.background);
                    ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &bounds, NULL, 0, NULL);
                    renderer_present(&renderer, dc);
                    image = bitmap;
                    SelectObject(dc, font);
                }
                SelectObject(dc, original);
            }
            if (bitmap && !image) DeleteObject(bitmap);
            if (dc) DeleteDC(dc);
            ReleaseDC(NULL, screen);
        }
    }
    scene_close(&scene);
    renderer_destroy(&renderer);
    return image;
}

BOOL discover_read_value(void *context, const WCHAR *key, double *value) {
    const DiscoverPreferences *preferences = context;
    if (preferences->entry >= discover_count()) return FALSE;
    const DiscoverEntry *entry = &entries[preferences->entry];
    if (entry->resource == IDR_DISCOVER_WORLD && !wcscmp(key, L"world_generation")) {
        *value = (double)world_generation;
        return TRUE;
    }
    for (size_t i = 0; i < entry->option_count && i < ARRAYSIZE(preferences->values); i++) {
        if (wcscmp(entry->options[i].key, key)) continue;
        *value = preferences->values[i];
        return TRUE;
    }
    return FALSE;
}

static BOOL legacy_preferences_path(const WCHAR *settings_ini, const DiscoverEntry *entry, WCHAR ini[MAX_PATH]) {
    WCHAR config[MAX_PATH], directory[MAX_PATH], file[48];
    swprintf(file, ARRAYSIZE(file), L"%ls.ini", entry->settings_key);
    return settings_file_directory(settings_ini, config) &&
        join_path(directory, MAX_PATH, config, L"Discover") &&
        join_path(ini, MAX_PATH, directory, file);
}

static BOOL valid_option_value(const DiscoverOption *option, int value) {
    return value >= option->min && value <= option->max && (value - option->min) % option->step == 0;
}

void discover_read_preferences(DiscoverPreferences *preferences, size_t index, const WCHAR *settings_ini) {
    *preferences = (DiscoverPreferences){ .entry = index };
    if (index >= discover_count()) return;
    const DiscoverEntry *entry = &entries[index];
    if (!entry->option_count) return;
    WCHAR section[48], legacy_ini[MAX_PATH];
    swprintf(section, ARRAYSIZE(section), L"discover.%ls", entry->settings_key);
    BOOL has_legacy_path = legacy_preferences_path(settings_ini, entry, legacy_ini);
    for (size_t i = 0; i < entry->option_count && i < ARRAYSIZE(preferences->values); i++) {
        const DiscoverOption *option = &entry->options[i];
        int value = (int)GetPrivateProfileIntW(section, option->key, INT_MIN, settings_ini);
        if (value == INT_MIN && entry->resource == IDR_DISCOVER_DEEP_SEA &&
            !wcscmp(option->key, L"vertical_drift") &&
            GetPrivateProfileIntW(section, L"drift_direction", 0, settings_ini) == 1) value = 25;
        if (value == INT_MIN && has_legacy_path)
            value = (int)GetPrivateProfileIntW(L"options", option->key, option->default_value, legacy_ini);
        preferences->values[i] = valid_option_value(option, value) ? value : option->default_value;
    }
}

static BOOL preferences_changed(const DiscoverPreferenceDraft *draft) {
    return draft->loaded && memcmp(draft->edited.values, draft->saved.values, sizeof draft->edited.values) != 0;
}

BOOL discover_drafts_changed(const DiscoverDrafts *drafts) {
    if (!drafts) return FALSE;
    for (size_t entry = 0; entry < discover_count(); entry++)
        if (preferences_changed(&drafts->entries[entry])) return TRUE;
    return FALSE;
}

BOOL discover_write_drafts(const WCHAR *ini, const DiscoverDrafts *drafts) {
    if (!drafts) return TRUE;
    for (size_t entry = 0; entry < discover_count(); entry++) {
        const DiscoverPreferenceDraft *draft = &drafts->entries[entry];
        if (!preferences_changed(draft) || !entries[entry].option_count) continue;
        WCHAR section[48];
        swprintf(section, ARRAYSIZE(section), L"discover.%ls", entries[entry].settings_key);
        for (size_t i = 0; i < entries[entry].option_count; i++) {
            int value = draft->edited.values[i];
            if (value == draft->saved.values[i]) continue;
            const DiscoverOption *option = &entries[entry].options[i];
            if (!valid_option_value(option, value)) return FALSE;
            WCHAR text[16];
            swprintf(text, ARRAYSIZE(text), L"%d", value);
            if (!WritePrivateProfileStringW(section, option->key, text, ini)) return FALSE;
        }
    }
    return TRUE;
}
