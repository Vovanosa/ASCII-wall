#define WIN32_LEAN_AND_MEAN
#include "discover.h"
#include "resources.h"
#include "../host/scene_runtime.h"
#include "../host/legacy_visualizer.h"
#include "../host/windows_paths.h"
#include "../settings/settings_data.h"
#include <stdint.h>

typedef struct {
    const WCHAR *name, *description, *preferences;
    const WCHAR *search_terms;
    int resource;
    BOOL wallpaper;
    double thumbnail_time;
    int thumbnail_symbol_size;
    RECT thumbnail_crop; /* Percent of the desktop-sized render. Empty uses the whole frame. */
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

static const DiscoverEntry entries[] = {
    {
        .name = L"Tower of Hanoi",
        .description = L"Left-drag anywhere on the desktop to orbit and tilt. Scroll to turn sideways.",
        .preferences = L"hanoi.ini",
        .resource = IDR_DISCOVER_HANOI,
        .wallpaper = TRUE,
        .thumbnail_time = 0.9,
        .thumbnail_crop = {7, 11, 93, 97},
        .options = hanoi_options,
        .option_count = ARRAYSIZE(hanoi_options),
    },
    {
        .name = L"Fractal Drawing",
        .description = L"Watch ten fractals appear dot by dot. Pick a pattern or cycle through them all.",
        .search_terms = L"triangle fern carpet dragon snowflake tree Vicsek Hexaflake L\u00e9vy Levy C Curve Cantor Dust",
        .preferences = L"fractals.ini",
        .resource = IDR_DISCOVER_FRACTALS,
        .wallpaper = TRUE,
        .thumbnail_time = 60,
        .thumbnail_symbol_size = 24,
        .options = fractal_options,
        .option_count = ARRAYSIZE(fractal_options),
    },
    {
        .name = L"ASCII Aquarium",
        .description = L"Watch fish drift through a planted tank. Click or drag on the desktop to feed them.",
        .search_terms = L"fish freshwater feeding food density planted tank",
        .preferences = L"aquarium.ini",
        .resource = IDR_DISCOVER_AQUARIUM,
        .wallpaper = TRUE,
        .thumbnail_time = 4,
        .thumbnail_symbol_size = 48,
        .options = aquarium_options,
        .option_count = ARRAYSIZE(aquarium_options),
    },
    {
        .name = L"Ant Trails",
        .description = L"Two rival colonies steal crumbs and carry leaves in pairs. Left-click or drag to add food.",
        .search_terms = L"ants colony food crumbs pheromone forest",
        .preferences = L"ants.ini",
        .resource = IDR_DISCOVER_ANTS,
        .wallpaper = TRUE,
        .thumbnail_time = 14,
        .thumbnail_symbol_size = 42,
        .options = ant_options,
        .option_count = ARRAYSIZE(ant_options),
    },
    {
        .name = L"Neon Grid",
        .description = L"A throwback to early Android live wallpapers. Click or drag to launch pulses.",
        .preferences = L"neon-grid.ini",
        .search_terms = L"neon grid android nexus retro glow trails lights",
        .resource = IDR_DISCOVER_NEON_GRID,
        .wallpaper = TRUE,
        .thumbnail_time = 3.2,
        .thumbnail_symbol_size = 24,
    },
    {
        .name = L"Windows Alchemy",
        .description = L"The original Alchemy effect from Windows Media Player Legacy, driven by your Windows audio output.",
        .search_terms = L"windows media player legacy alchemy visualization music sound",
        .resource = ID_DISCOVER_LEGACY_ALCHEMY,
        .wallpaper = TRUE,
    },
};

_Static_assert(ARRAYSIZE(entries) == DISCOVER_CATALOG_SIZE, "Discover search capacity must match the catalog");

size_t discover_count(void) { return ARRAYSIZE(entries); }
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

static HBITMAP render_thumbnail(size_t entry, DiscoverPreferences *preferences) {
    if (entry >= discover_count()) return NULL;
    const DiscoverEntry *experience = &entries[entry];
    if (experience->resource == ID_DISCOVER_LEGACY_ALCHEMY)
        return legacy_visualizer_thumbnail(DISCOVER_BITMAP_WIDTH, DISCOVER_BITMAP_HEIGHT);
    // Sample the scene at a desktop-sized grid before sizing the cached thumbnail.
    RECT bounds = {0, 0, 2 * DISCOVER_BITMAP_WIDTH, 2 * DISCOVER_BITMAP_HEIGHT};
    CellRenderer renderer = {0};
    SceneRuntime scene = { .renderer = &renderer, .value_context = preferences,
        .read_value = preferences ? discover_read_value : NULL };
    HDC screen = NULL, source_dc = NULL, image_dc = NULL;
    HBITMAP source = NULL, image = NULL;
    BOOL painted = FALSE;
    if (!discover_load(&scene, entry, (RenderTarget){ .bounds = bounds, .work_area = bounds, .dpi = 96,
            .symbol_size = experience->thumbnail_symbol_size }))
        goto done;
    screen = GetDC(NULL);
    if (!screen) goto done;
    source_dc = CreateCompatibleDC(screen);
    image_dc = CreateCompatibleDC(screen);
    if (!source_dc || !image_dc) goto done;
    source = CreateCompatibleBitmap(screen, bounds.right, bounds.bottom);
    image = CreateCompatibleBitmap(screen, DISCOVER_BITMAP_WIDTH, DISCOVER_BITMAP_HEIGHT);
    if (!source || !image || !SelectObject(source_dc, source) || !SelectObject(image_dc, image) ||
        !SelectObject(source_dc, renderer.font)) goto done;
    const SceneInput input = {0};
    double time = experience->thumbnail_time;
    scene_frame(&scene, time, time, &input, FALSE);
    renderer_present(&renderer, source_dc);
    RECT crop = experience->thumbnail_crop;
    if (IsRectEmpty(&crop)) crop = (RECT){0, 0, 100, 100};
    int left = MulDiv(bounds.right, crop.left, 100), top = MulDiv(bounds.bottom, crop.top, 100);
    int right = MulDiv(bounds.right, crop.right, 100), bottom = MulDiv(bounds.bottom, crop.bottom, 100);
    SetStretchBltMode(image_dc, HALFTONE);
    SetBrushOrgEx(image_dc, 0, 0, NULL);
    painted = StretchBlt(image_dc, 0, 0, DISCOVER_BITMAP_WIDTH, DISCOVER_BITMAP_HEIGHT, source_dc,
                         left, top, right - left, bottom - top, SRCCOPY);

done:
    if (source_dc) DeleteDC(source_dc);
    if (image_dc) DeleteDC(image_dc);
    if (source) DeleteObject(source);
    if (!painted && image) {
        DeleteObject(image);
        image = NULL;
    }
    if (screen) ReleaseDC(NULL, screen);
    scene_close(&scene);
    renderer_destroy(&renderer);
    return image;
}

HBITMAP discover_thumbnail(size_t entry) {
    return render_thumbnail(entry, NULL);
}

HBITMAP discover_variant_thumbnail(const DiscoverPreferences *preferences) {
    size_t entry = preferences->entry;
    DiscoverPreferences preview = { .entry = entry };
    size_t count;
    const DiscoverOption *options = discover_options(entry, &count);
    for (size_t i = 0; i < count && i < ARRAYSIZE(preview.values); i++)
        preview.values[i] = options[i].choices ? preferences->values[i] : options[i].default_value;
    return render_thumbnail(entry, &preview);
}

BOOL discover_read_value(void *context, const WCHAR *key, double *value) {
    const DiscoverPreferences *preferences = context;
    if (preferences->entry >= discover_count()) return FALSE;
    const DiscoverEntry *entry = &entries[preferences->entry];
    for (size_t i = 0; i < entry->option_count && i < ARRAYSIZE(preferences->values); i++) {
        if (wcscmp(entry->options[i].key, key)) continue;
        *value = preferences->values[i];
        return TRUE;
    }
    return FALSE;
}

static BOOL preferences_path(const WCHAR *settings_ini, const DiscoverEntry *entry,
                             WCHAR directory[MAX_PATH], WCHAR ini[MAX_PATH]) {
    WCHAR config[MAX_PATH];
    return settings_file_directory(settings_ini, config) &&
        join_path(directory, MAX_PATH, config, L"Discover") &&
        join_path(ini, MAX_PATH, directory, entry->preferences);
}

void discover_read_preferences(DiscoverPreferences *preferences, size_t index, const WCHAR *settings_ini) {
    *preferences = (DiscoverPreferences){ .entry = index };
    if (index >= discover_count()) return;
    const DiscoverEntry *entry = &entries[index];
    if (!entry->option_count) return;
    WCHAR directory[MAX_PATH], ini[MAX_PATH];
    BOOL readable = preferences_path(settings_ini, entry, directory, ini);
    for (size_t i = 0; i < entry->option_count && i < ARRAYSIZE(preferences->values); i++) {
        const DiscoverOption *option = &entry->options[i];
        int value = readable ? (int)GetPrivateProfileIntW(L"options", option->key, option->default_value, ini)
            : option->default_value;
        preferences->values[i] = value >= option->min && value <= option->max &&
            (value - option->min) % option->step == 0 ? value : option->default_value;
    }
}

BOOL discover_save_option(const WCHAR *settings_ini, size_t index, size_t option_index, int value) {
    size_t count;
    const DiscoverOption *options = discover_options(index, &count);
    if (!options || option_index >= count) return FALSE;
    const DiscoverOption *option = &options[option_index];
    if (value < option->min || value > option->max || (value - option->min) % option->step) return FALSE;
    WCHAR directory[MAX_PATH], ini[MAX_PATH], text[16];
    if (!preferences_path(settings_ini, &entries[index], directory, ini) ||
        (!CreateDirectoryW(directory, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)) return FALSE;
    swprintf(text, ARRAYSIZE(text), L"%d", value);
    return WritePrivateProfileStringW(L"options", option->key, text, ini);
}
