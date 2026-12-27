#ifndef ASCIIWALL_SETTINGS_PREVIEW_H
#define ASCIIWALL_SETTINGS_PREVIEW_H

#include "settings_data.h"

#define CAMPFIRE_PREVIEW_TIMER 7

// Zero-initialize per Settings window. All returned bitmaps are borrowed.
typedef struct {
    struct DiscoverPoster *posters;
    size_t poster_count;
    HBITMAP campfire, snapshot, variant;
    struct BouquetJob *bouquet;
    BOOL bouquet_visible;
    struct PreviewJob *job;
    ULONGLONG due;
} SettingsPreview;

HBITMAP preview_poster(SettingsPreview *preview, size_t entry);
HBITMAP preview_cached(const SettingsPreview *preview, size_t entry);
HBITMAP preview_campfire_poster(SettingsPreview *preview, HINSTANCE instance, BOOL custom);
#define BOUQUET_TIMER 19
#define WM_BOUQUET_READY (WM_APP + 15)
BOOL preview_bouquet_ready(SettingsPreview *preview, HWND window);
void preview_variant(SettingsPreview *preview, HWND window, size_t entry, DiscoverPreferences *edited);
void preview_clear_variant(SettingsPreview *preview);

void preview_schedule(SettingsPreview *preview, HWND window);
BOOL preview_timer_ready(SettingsPreview *preview, HWND window);
BOOL preview_render(SettingsPreview *preview, HWND window, HINSTANCE instance, const SettingsDraft *draft, SettingsChoices choices);
BOOL preview_publish(SettingsPreview *preview, HWND window);
void preview_discard(SettingsPreview *preview, HWND window);
void preview_close(SettingsPreview *preview, HWND window);

#endif
