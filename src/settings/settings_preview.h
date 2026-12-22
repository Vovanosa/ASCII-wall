#ifndef ASCIIWALL_SETTINGS_PREVIEW_H
#define ASCIIWALL_SETTINGS_PREVIEW_H

#include "settings_data.h"

#define CAMPFIRE_PREVIEW_TIMER 7

// Zero-initialize per Settings window. All returned bitmaps are borrowed.
typedef struct {
    struct DiscoverPoster *posters;
    size_t poster_count;
    HBITMAP campfire, snapshot, variant;
    ULONGLONG due;
} SettingsPreview;

HBITMAP preview_poster(SettingsPreview *preview, size_t entry);
HBITMAP preview_cached(const SettingsPreview *preview, size_t entry);
HBITMAP preview_campfire_poster(SettingsPreview *preview, HINSTANCE instance, BOOL custom);
void preview_variant(SettingsPreview *preview, size_t entry, DiscoverPreferences *edited);
void preview_clear_variant(SettingsPreview *preview);

void preview_schedule(SettingsPreview *preview, HWND window);
BOOL preview_timer_ready(SettingsPreview *preview, HWND window);
BOOL preview_render(SettingsPreview *preview, HINSTANCE instance, const SettingsDraft *draft, SettingsChoices choices);
void preview_discard(SettingsPreview *preview, HWND window);
void preview_close(SettingsPreview *preview, HWND window);

#endif
