#ifndef ASCIIWALL_DISCOVER_H
#define ASCIIWALL_DISCOVER_H

#include "../host/scene_runtime.h"
#include "resources.h"

enum { DISCOVER_THUMB_WIDTH = 320, DISCOVER_THUMB_HEIGHT = 184, DISCOVER_MAX_OPTIONS = 11 };
enum { DISCOVER_BOUQUET_FIRST_SPECIES = 2, DISCOVER_BOUQUET_BASE = 9, DISCOVER_BOUQUET_SEED = 10 };

typedef struct {
    size_t entry;
    int values[DISCOVER_MAX_OPTIONS];
} DiscoverPreferences;

typedef struct {
    DiscoverPreferences saved, edited;
    BOOL loaded;
} DiscoverPreferenceDraft;

typedef struct {
    DiscoverPreferenceDraft entries[DISCOVER_CATALOG_SIZE];
} DiscoverDrafts;

typedef struct {
    const WCHAR *key, *label;
    int min, max, step, default_value;
    BOOL percent, slider;
    const WCHAR *const *choices;
    BOOL checkbox;
} DiscoverOption;

size_t discover_count(void);
BOOL discover_is_weather_map(size_t entry);
const WCHAR *discover_name(size_t entry);
const WCHAR *discover_description(size_t entry);
const WCHAR *discover_search_terms(size_t entry);
unsigned discover_wallpaper_id(size_t entry);
size_t discover_wallpaper_entry(unsigned id);
const DiscoverOption *discover_options(size_t entry, size_t *count);
void discover_read_preferences(DiscoverPreferences *preferences, size_t entry, const WCHAR *settings_ini);
BOOL discover_drafts_changed(const DiscoverDrafts *drafts);
BOOL discover_write_drafts(const WCHAR *ini, const DiscoverDrafts *drafts);
BOOL discover_read_value(void *context, const WCHAR *key, double *value);
BOOL discover_load(SceneRuntime *scene, size_t entry, RenderTarget target);
HBITMAP discover_thumbnail(size_t entry);
HBITMAP discover_variant_thumbnail(const DiscoverPreferences *preferences);
HBITMAP discover_bouquet_preview(DiscoverPreferences *preferences);
int discover_new_bouquet_seed(int previous);
void discover_paint_thumbnail(HDC dc, const RECT *bounds, HBITMAP thumbnail);
void discover_new_world(void);
ULONGLONG discover_world_generation(void);
BOOL discover_world_creating(const SceneRuntime *scene);

#endif
