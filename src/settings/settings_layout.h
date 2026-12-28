#ifndef ASCIIWALL_SETTINGS_LAYOUT_H
#define ASCIIWALL_SETTINGS_LAYOUT_H

#include "settings_appearance.h"
#include "settings_monitors.h"
#include "settings_search_ui.h"
#include "settings_live.h"
#include "settings_values.h"
#include "settings_navigation.h"

#define LIBRARY_SIZE (DISCOVER_CATALOG_SIZE + 1)

typedef struct {
    HWND cards[LIBRARY_SIZE], current, displays, display_label, caption, customize, presets, flowers, arrangement;
    HWND hot;
    WCHAR script[MAX_PATH];
    int library_scroll;
    size_t focus_slot;
    HWND image, title, description, back, wallpaper, restore, new_world, world_status, new_bouquet;
    HWND checkboxes[DISCOVER_MAX_OPTIONS];
    HWND weather_map, weather_status, weather_reading, weather_buttons[4], weather_set, weather_restore, weather_layer;
    HWND weather_city, weather_find;
    HWND tooltip, tooltip_target;
    HWND labels[DISCOVER_MAX_OPTIONS], sliders[DISCOVER_MAX_OPTIONS];
    HWND choices[DISCOVER_MAX_OPTIONS], values[DISCOVER_MAX_OPTIONS];
    size_t entry;
    DiscoverDrafts drafts;
    BOOL detail, new_world_pending, options_ready;
    WeatherCamera shared_map_view;
} SettingsLibrary;

// The window owns the controls. Refresh the borrowed handles and page choices
// before arranging, including after lazy page creation.
typedef struct {
    HWND about_contact, about_feedback, about_github, about_intro, about_name, about_review,
         about_support, auto_update, body, cancel, content, custom_load, custom_open, custom_presets,
         custom_save, desktop_title, fps_defaults, ground_trace_permanent, heading, hint,
         legacy_defaults, menu, mouse_interactions, playback_title, randomize, reset, run_at_startup,
         save, save_tuning, screensaver_enabled, screensaver_hint, scrollbar, section_apply,
         section_preset, set_scene, size_combo, size_label, start_screensaver, status, store_version,
         subtab, subtab_label, tree_lights, viewport, wallpaper_enabled, window;
    const HWND *nav, *preset_buttons;
    HWND tabs[3];
    const SettingControl *controls;
    const SettingsLivePage *live_page;
    const SettingsLibrary *discover;
    const SettingsMonitors *monitors;
    const SettingsSearchUI *search;
    HFONT font;
    UINT dpi;
    int current_page, current_category;
    BOOL winter, has_section_preset;
    BOOL library_layout, library_open, catalog_detail, campfire_detail, map_detail, bouquet_detail_open;
    BOOL (*setting_available)(int index);
} SettingsLayoutInput;

typedef struct {
    SettingsLayout layout;
    int layout_page;
    int body_left, body_top;  // Logical insets for pinned controls.
    int scroll, scroll_max, page_size, wheel;  // Pixel distances and partial wheel delta.
    HWND scrollbar, content, dropdown;
    UINT dpi;
    BOOL high_contrast;
} SettingsViewport;

void settings_arrange(SettingsViewport *state, const SettingsLayoutInput *ui, int page);
void settings_close_dropdown(SettingsViewport *state);
void settings_scroll_to(SettingsViewport *state, int y);
void settings_reveal_control(SettingsViewport *state, HWND child);
BOOL settings_scroll_wheel(SettingsViewport *state, WPARAM w);
RECT settings_scroll_thumb(const SettingsViewport *state, HWND bar);
int settings_library_columns(int width);

#endif
