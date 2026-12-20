#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <dbt.h>
#include <dwmapi.h>
#include <oleacc.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include "settings_ui.h"
#include "../host/environment.h"
#include "settings_appearance.h"
#include "settings_preset.h"
#include "settings_resources.h"
#include "../host/scene_runtime.h"
#include "settings_search.h"
#include "store_update.h"
#include "live_weather_page.h"
#include "../discover/discover.h"
#include "../discover/resources.h"
#include "../discover/weather_map.h"
#include "../host/legacy_visualizer.h"

#ifndef ASCIIWALL_VERSION
#define ASCIIWALL_VERSION "dev"
#endif

#define WIDEN_LITERAL_INNER(value) L##value
#define WIDEN_LITERAL(value) WIDEN_LITERAL_INNER(value)

#define CLS_SETTINGS ASCIIWALL_PROFILE L".Settings"
#define IDI_APP_ICON 1
#define ID_NAV_BASE 160
#define ID_PRESET_BASE 400
#define ID_MONITOR_SHARED 500
#define ID_MONITOR_PREVIOUS 501
#define ID_MONITOR_NEXT 502
#define ID_MONITOR_REASSIGN 503
#define ID_MONITOR_IDENTIFY 504
#define ID_MONITOR_ENABLE 510
#define ID_MONITOR_CURRENT 520
#define ID_MONITOR_SYMBOL_SIZE 530
#define ID_MONITOR_WALLPAPER 540
#define ID_SINGLE_SYMBOL_SIZE 541
#define ID_DISCOVER_IMAGE 551
#define ID_DISCOVER_BACK 552
#define ID_DISCOVER_WALLPAPER 553
#define ID_DISCOVER_RESTORE 554
#define ID_DISPLAY_TARGET 555
#define ID_CURRENT_WALLPAPER 556
#define ID_CUSTOMIZE 611
#define ID_PRESETS 612
#define ID_DISCOVER_NEW_WORLD 557
#define ID_DISCOVER_NEW_BOUQUET 558
#define ID_DISCOVER_OPTION 582
#define ID_DISCOVER_CARD 620
#define ID_WEATHER_MAP 574
#define ID_WEATHER_ZOOM_IN 575
#define ID_WEATHER_ZOOM_OUT 576
#define ID_WEATHER_RESET 577
#define ID_WEATHER_REFRESH 578
#define ID_WEATHER_SET 579
#define ID_WEATHER_RESTORE 580
#define ID_WEATHER_LAYER 581
#define MONITOR_ROWS 4
#define MONITOR_REFRESH_TIMER 3
#define MONITOR_IDENTIFY_TIMER 4
#define DISCOVER_WORLD_TIMER 5
#define ALCHEMY_START_TIMER 6
#define CAMPFIRE_PREVIEW_TIMER 7
#define ID_SECTION_PRESET 176
#define ID_SECTION_APPLY 177
#define ID_LEGACY_DEFAULTS 178
#define ID_CUSTOM_PRESETS 180
#define ID_CUSTOM_LOAD 181
#define ID_CUSTOM_OPEN 182
#define ID_CUSTOM_SAVE 183
#define ID_SET_SCENE 184
#define ID_SAVE_TUNING 185
#define ID_SAVE 101
#define ID_RANDOMIZE 102
#define ID_DEFAULTS 103
#define ID_CLOSE 104
#define ID_TREE_LIGHTS 105
#define ID_FPS_DEFAULTS 106
#define ID_WALLPAPER_ENABLED 107
#define ID_RUN_AT_STARTUP 108
#define ID_SCREENSAVER_ENABLED 109
#define ID_START_SCREENSAVER 110
#define ID_MOUSE_INTERACTIONS 111
#define ID_GROUND_TRACE_PERMANENT 112
#define ID_SUBTAB 113
#define ID_SEARCH_EDIT 114
#define ID_SEARCH_PREVIOUS 115
#define ID_SIZE_COMBO 116
#define ID_SEARCH_NEXT 117
#define ID_SEARCH_PAGE_LABEL 118
#define ID_SEARCH_RESULT_BASE 120
#define ID_STORE_CHECK 128
#define ID_AUTO_UPDATE 129
#define ID_LIVE_MASTER 130
#define ID_LIVE_QUERY 131
#define ID_LIVE_SEARCH 132
#define ID_LIVE_RESULTS 133
#define ID_LIVE_FOLLOW 134
#define ID_ABOUT_REVIEW 145
#define ID_ABOUT_GITHUB 146
#define ID_ABOUT_CONTACT 147
#define LIVE_PAGE_TIMER 2
#define ID_TRACK_BASE 200
#define ID_VALUE_BASE 300
#define ID_MENU 186
#define ID_GENERAL_TAB 187
#define CLS_PAGE L"AsciiWall.Settings.Page"
#define SEARCH_PAGE_SIZE 7
#define LIBRARY_SIZE (DISCOVER_CATALOG_SIZE + 1)

enum { CATEGORY_DISCOVER, CATEGORY_MONITORS, CATEGORY_GENERAL, NAV_COUNT,
       CATEGORY_PRESETS = NAV_COUNT, CATEGORY_SCENE, CATEGORY_COUNT, CATEGORY_SEARCH = CATEGORY_COUNT };

typedef struct {
    HWND label_hwnd, input_label, track, value_hwnd;
} SettingControl;

static SettingControl s_controls[SETTING_COUNT];
static SettingsDraft s_draft;

static const WCHAR *s_pages[PAGE_COUNT] = {
    L"Presets", L"Screen", L"Screensaver", L"Season and Weather", L"Live Conditions", L"Size", L"Sky", L"Stars", L"Precipitation", L"Fire",
    L"Trees and Lights", L"Ground and Effects", L"Interaction", L"Displays", L"Wallpapers", L"About"
};
static const WCHAR *s_categories[CATEGORY_COUNT] = {
    L"Wallpapers", L"Displays", L"Settings", L"Campfire", L"Campfire"
};
static const WCHAR *s_page_hints[PAGE_COUNT] = {
    L"Choose a look to preview or customize.",
    L"Lower frame rates use less power. Animation speed stays the same.",
    L"The screensaver uses the shared Campfire or configured Lua script on your primary display.",
    L"Clear is always available. Winter offers Snow, and other seasons offer Rain.",
    L"Choose a city and which parts of the scene to follow.",
    L"Choose the composition. The full size profile also tunes the current scene.",
    L"Set the moon, drifting clouds, and occasional shooting stars.",
    L"Adjust the number, color, and twinkle speed of the background stars.",
    L"Adjust precipitation for the selected season. Wind is shared with the campfire under Fire.",
    L"Adjust flame and wind. Fire power or speed 0 hides the whole campfire.",
    L"Set tree spacing, size, and snow coverage. Turn on lights to edit their settings.",
    L"Control embers and ground glow. Type values or drag sliders; values are clamped.",
    L"Hold left mouse to gather snow; click snowy trees to shake them. Tune effects below.",
    L"Select a display to change its wallpaper. Save all applies pending display changes.",
    L"",
    L""
};
enum { PRESET_CLASSIC, PRESET_QUIET_NIGHT, PRESET_SNOWSTORM, PRESET_WINTER_SUNSET,
       PRESET_SPRING_SHOWER, PRESET_SPRING_AFTERNOON, PRESET_SUMMER_DAY, PRESET_SUMMER_RAIN,
       PRESET_AUTUMN_GLOW, PRESET_AUTUMN_DRIZZLE, PRESET_COUNT };
static HWND s_window, s_subtab, s_subtab_label, s_tree_lights, s_fps_defaults, s_size_combo;
static HWND s_size_label, s_legacy_defaults, s_section_preset, s_section_apply;
static struct {
    HWND master, query_label, query, search, results, status, effects, credit, follow[5];
    LiveCitySearch *worker;
    LiveCity cities[LIVE_CITY_LIMIT];
    int count;
    const WCHAR *search_message;
} s_live_page;
typedef struct {
    DesktopDisplay display;
    MonitorSettingsDraft edit;
    BOOL connected, initialized, saved_enabled;
    WeatherCamera map_view;
    int saved_symbol_size;
    unsigned saved_wallpaper;
} MonitorRow;

static struct {
    MonitorRow *rows;
    size_t count, active_count, selected, editing, page;
    SettingsDraft shared;
    SettingsChoices shared_choices;
    BOOL share, saved_share, available, choosing_assignment, target_lost, custom_scene;
    HWND share_button, previous, next, page_label, reassign, identify;
    HWND wallpaper_label, wallpaper;
    HWND tooltip, single_size_label, single_size;
    unsigned shared_wallpaper, saved_shared_wallpaper;
    HWND *identifiers;
    size_t identifier_count;
    HWND label[MONITOR_ROWS], enable[MONITOR_ROWS], current[MONITOR_ROWS];
    HWND symbol_label[MONITOR_ROWS], symbol_size[MONITOR_ROWS];
    IAccPropServices *accessibility;
    BOOL initialized_com;
} s_monitors;

typedef struct {
    HBITMAP image;
    BOOL loaded;
} DiscoverPoster;

static struct {
    HWND cards[LIBRARY_SIZE], current, displays, display_label, caption, customize, presets, flowers, arrangement;
    HWND hot;
    WCHAR query[128], script[MAX_PATH];
    int library_scroll, search_scroll, search_page, search_row;
    size_t focus_slot;
    HBITMAP campfire, snapshot;
    ULONGLONG preview_due;
    HWND image, title, description, back, wallpaper, restore, new_world, world_status, new_bouquet;
    HWND checkboxes[DISCOVER_MAX_OPTIONS];
    HWND weather_map, weather_status, weather_reading, weather_buttons[4], weather_set, weather_restore, weather_layer;
    HWND tooltip, tooltip_target;
    HWND labels[DISCOVER_MAX_OPTIONS], sliders[DISCOVER_MAX_OPTIONS];
    HWND choices[DISCOVER_MAX_OPTIONS], values[DISCOVER_MAX_OPTIONS];
    DiscoverPoster *posters;
    HBITMAP variant;
    size_t entry, poster_count;
    DiscoverDrafts drafts;
    BOOL detail, new_world_pending;
    WeatherCamera shared_map_view;
} s_discover;

static struct {
    LegacyVisualizerStart *start;
    WCHAR display_identity[ARRAYSIZE(((DesktopDisplay *)0)->identity)];
    BOOL save_draft, shared;
} s_alchemy;

static HWND s_custom_presets, s_custom_load, s_custom_open, s_custom_save;
static HWND s_nav[NAV_COUNT], s_preset_buttons[PRESET_COUNT];
static HWND s_set_scene, s_save_tuning;
static HWND s_heading, s_save, s_cancel, s_randomize, s_reset, s_status;
static HWND s_wallpaper_enabled, s_run_at_startup, s_screensaver_enabled;
static HWND s_start_screensaver, s_screensaver_hint, s_hint;
static HWND s_about_name, s_about_intro, s_about_support, s_about_feedback;
static HWND s_about_review, s_about_github, s_about_contact;
static HWND s_mouse_interactions, s_ground_trace_permanent;
static HWND s_search_edit, s_search_previous, s_search_next, s_search_page_label;
static HWND s_store_version, s_store_tooltip, s_auto_update;
static HWND s_search_result_buttons[SEARCH_PAGE_SIZE];
static HINSTANCE s_instance;
static const WCHAR *s_ini;
static SettingsReloadFn s_reload;
static SettingsStartupFn s_set_startup;
static SettingsScreensaverFn s_set_screensaver;
static SettingsScreensaverStartFn s_start_screensaver_now;
static SettingsDiscoverActions s_discover_actions;
static BOOL s_startup_enabled, s_screensaver_initial;
static UINT s_layout_dpi = 96;
static int s_current_page, s_current_category = -1;
static int s_selected_preset = -1;
static BOOL s_clear_search, s_high_contrast, s_sync_value_text;
static BOOL s_keyboard_focus;
static BOOL s_manual_update;
static HFONT s_fonts[FONT_COUNT];
static SettingsPalette s_palette;
static SettingsLayout s_layout;
static HWND s_viewport, s_body, s_content, s_scrollbar, s_menu, s_tabs[3], s_desktop_title, s_playback_title;
static int s_body_top, s_body_left, s_page_size;
static LRESULT CALLBACK scrollbar_proc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
static const int s_general_pages[] = { PAGE_SCREEN, PAGE_SCREENSAVER, PAGE_ABOUT };
static int s_scroll, s_scroll_max, s_wheel, s_layout_page = -2;
static BOOL s_ready;
static SettingsAppearance appearance(void);
static void arrange_window(int page);
static void show_page(int page);
static void scroll_to(int y);
static void restore_search(void);
static void update_global_save(void);
static void reveal_control(HWND child);
static void update_monitor_tooltip(void);
static LRESULT CALLBACK page_proc(HWND h, UINT m, WPARAM w, LPARAM l);
static LRESULT CALLBACK content_control_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR combo);

static HICON s_app_icon;

static COLORREF s_alchemy_title_color = RGB(132, 93, 0);
static const WCHAR s_alchemy_warning[] =
    L"High RAM usage. Requires Windows Media Player Legacy libraries, which may be unavailable on this PC.";
static const WCHAR s_subtitle[] = L"v" WIDEN_LITERAL(ASCIIWALL_VERSION);
static const WCHAR s_check_prompt[] = L"Click to check for updates";
static const WCHAR s_auto_update_label[] = L"Check for and install updates automatically";
static HWND s_store_notice;
// Built-in actions, display controls, the configured Lua slot, Store checks and the catalog.
enum { SEARCH_EXTRA_COUNT = 24 + PRESET_COUNT + DISCOVER_CATALOG_SIZE * (1 + DISCOVER_MAX_OPTIONS) };
static SearchTarget s_search_targets[SETTING_COUNT + SEARCH_EXTRA_COUNT];
static int s_search_target_count;
static int s_search_matches[SETTING_COUNT + SEARCH_EXTRA_COUNT];
static int s_search_match_count, s_search_page;

static int px(int v) { return MulDiv(v, s_layout_dpi, 96); }
static void update_draft_status(const WCHAR *message);
static void clear_preset_selection(void);
static BOOL create_value_controls(HWND parent, int page);
static void update_interaction_label(void);
static void configure_section_presets(int page);
static void reload_custom_presets(void);
static void apply_composition(void);
static void show_monitor_controls(BOOL visible);
static void refresh_monitor_rows(BOOL preserve);
static void set_page_heading(int page);

static int control_steps(const SettingDefinition *definition) {
    return (int)floor((definition->max - definition->min) / definition->step + 0.5);
}

static void update_effect_dependencies(void);

static int draft_season(void) {
    return (int)s_draft.values[SETTING_SEASON].draft;
}

static double draft_value(const WCHAR *key) {
    return s_draft.values[setting_index(key)].draft;
}

static BOOL snow_interaction(const WCHAR *key) {
    return !wcsncmp(key, L"mouse_snow_", 11);
}

static const WCHAR *setting_label(const SettingDefinition *definition) {
    if (draft_season() == SEASON_AUTUMN && !wcscmp(definition->key, L"tree_shake_power"))
        return L"Leaf shake amount";
    return definition->label;
}

static BOOL fire_active(void) {
    return draft_value(L"fire_power") > 0 && draft_value(L"fire_speed") > 0;
}

static const WCHAR *page_label(int page) {
    if (page == PAGE_WEATHER) return draft_season() == SEASON_WINTER ? L"Snow" : L"Rain";
    if (page == PAGE_TREES && draft_season() != SEASON_WINTER) return L"Trees";
    return s_pages[page];
}

static BOOL wallpaper_playing(unsigned wallpaper);

static const WCHAR *page_hint(int page) {
    int weather = (int)s_draft.values[SETTING_WEATHER].draft;
    switch (page) {
    case PAGE_PRESETS:
        if (s_monitors.custom_scene) return s_discover.script;
        if (wallpaper_playing(0)) return L"Use Save changes for Campfire only or Save all for every pending edit.";
        return s_page_hints[page];
    case PAGE_LOOK:
        if (live_weather_active(&s_draft.live)) return L"Set the manual values for effects that are independent of live conditions.";
        return draft_season() == SEASON_WINTER ? L"Winter offers Snow or Clear."
                                             : L"This season offers Rain or Clear.";
    case PAGE_SKY:
        return draft_value(L"time_of_day") == TIME_DAY ? L"Adjust cloud cover and drift for daylight."
             : draft_value(L"time_of_day") == TIME_SUNSET ? L"Adjust the moon and clouds at sunset."
             : L"Adjust the moon, clouds, and shooting stars at night.";
    case PAGE_WEATHER:
        if (draft_season() == SEASON_WINTER)
            return weather == WEATHER_CLEAR ? L"Choose Snow or apply a snow preset to enable snowfall."
                                            : L"Adjust snowfall. Set shared wind under Fire.";
        return weather == WEATHER_CLEAR ? L"Choose Rain or apply a rain preset to enable rainfall."
                                        : L"Adjust rainfall. Set shared wind under Fire.";
    case PAGE_TREES:
        if (draft_season() != SEASON_WINTER) return L"Set tree size and spacing.";
        if (draft_value(L"tree_light_count") > draft_value(L"tree_count") &&
            SendMessageW(s_tree_lights, BM_GETCHECK, 0, 0) == BST_CHECKED)
            return L"Light count is capped by the number of trees.";
        return L"Set tree size, spacing, snow cover, and lights.";
    case PAGE_FIRE:
        if (!fire_active()) return L"Set fire power and speed above zero to show the campfire.";
        if (draft_season() == SEASON_WINTER) return L"Set flame power and speed. Wind also moves snow.";
        if (draft_season() == SEASON_AUTUMN) return L"Set the campfire. Wind also moves rain and falling leaves.";
        return L"Set flame power and speed. Wind also moves rain.";
    case PAGE_GROUND:
        return fire_active() ? s_page_hints[page] : L"Enable the campfire to adjust embers and ground glow.";
    case PAGE_INTERACTION:
        if (SendMessageW(s_mouse_interactions, BM_GETCHECK, 0, 0) != BST_CHECKED)
            return L"Turn on mouse interactions to customize pointer effects.";
        if (draft_season() == SEASON_AUTUMN)
            return L"Click an autumn tree to shake loose leaves. Set shared wind under Fire.";
        if (draft_season() == SEASON_WINTER && weather == WEATHER_CLEAR)
            return L"Click a snowy tree to shake it. Snow stays off the tree until the scene reloads.";
        return weather == WEATHER_SNOW ? L"Hold left click to gather snow. Click a snowy tree to shake it."
                                       : L"Move the pointer near the fire or across the ground.";
    default:
        return s_page_hints[page];
    }
}

static BOOL setting_available(int index) {
    const SettingDefinition *definition = &settings_definitions[index];
    const WCHAR *key = definition->key;
    if (definition->page == PAGE_WEATHER)
        return (!wcscmp(key, L"rain_density")) == (draft_season() != SEASON_WINTER);
    if (!wcscmp(key, L"tree_snow") || !wcsncmp(key, L"tree_light_", 11))
        return draft_season() == SEASON_WINTER;
    if (definition->page == PAGE_INTERACTION && snow_interaction(key))
        return s_draft.values[SETTING_WEATHER].draft == WEATHER_SNOW;
    if (!wcscmp(key, L"tree_shake_power"))
        return draft_season() == SEASON_AUTUMN || draft_season() == SEASON_WINTER;
    if (definition->page == PAGE_STARS || !wcscmp(key, L"shooting_stars"))
        return draft_value(L"time_of_day") == TIME_NIGHT;
    if (!wcsncmp(key, L"moon_", 5)) return draft_value(L"time_of_day") != TIME_DAY;
    return TRUE;
}

static BOOL setting_enabled(int index) {
    const SettingDefinition *definition = &settings_definitions[index];
    const WCHAR *key = definition->key;
    if (!setting_available(index)) return FALSE;
    if (definition->page == PAGE_WEATHER)
        return s_draft.values[SETTING_WEATHER].draft != WEATHER_CLEAR;
    if (definition->page == PAGE_INTERACTION &&
        SendMessageW(s_mouse_interactions, BM_GETCHECK, 0, 0) != BST_CHECKED) return FALSE;
    if (!wcscmp(key, L"ground_trace_seconds"))
        return SendMessageW(s_ground_trace_permanent, BM_GETCHECK, 0, 0) != BST_CHECKED;
    if (!wcscmp(key, L"tree_light_count") || !wcscmp(key, L"tree_light_interval"))
        return SendMessageW(s_tree_lights, BM_GETCHECK, 0, 0) == BST_CHECKED && draft_value(L"tree_count") > 0;
    if (!wcscmp(key, L"tree_shake_power"))
        return draft_value(L"tree_count") > 0 && (draft_season() == SEASON_AUTUMN || draft_value(L"tree_snow") > 0);
    if (!wcsncmp(key, L"moon_", 5) && wcscmp(key, L"moon_phase"))
        return draft_value(L"moon_phase") > 0;
    if (!wcscmp(key, L"cloud_size") || !wcscmp(key, L"cloud_speed"))
        return draft_value(L"cloud_coverage") > 0;
    if (!wcscmp(key, L"stars_speed") || !wcscmp(key, L"stars_variety"))
        return draft_value(L"stars_density") > 0;
    if (definition->page == PAGE_GROUND || !wcscmp(key, L"fire_width") || !wcscmp(key, L"mouse_fire_power"))
        return fire_active();
    return TRUE;
}

static void sync_control_value(int index) {
    SettingControl *c = &s_controls[index];
    const SettingDefinition *definition = &settings_definitions[index];
    double value = s_draft.values[index].draft;
    if (!c->value_hwnd) return;
    if (index == SETTING_WEATHER) {
        int wet = settings_season_weather(draft_season(), WEATHER_SNOW);
        if (SendMessageW(c->value_hwnd, CB_GETITEMDATA, 0, 0) != wet) {
            SendMessageW(c->value_hwnd, CB_RESETCONTENT, 0, 0);
            SendMessageW(c->value_hwnd, CB_ADDSTRING, 0, (LPARAM)(wet == WEATHER_SNOW ? L"Snow" : L"Rain"));
            SendMessageW(c->value_hwnd, CB_SETITEMDATA, 0, wet);
            SendMessageW(c->value_hwnd, CB_ADDSTRING, 0, (LPARAM)L"Clear");
            SendMessageW(c->value_hwnd, CB_SETITEMDATA, 1, WEATHER_CLEAR);
        }
        SendMessageW(c->value_hwnd, CB_SETCURSEL, value == WEATHER_CLEAR ? 1 : 0, 0);
        return;
    }
    int pos = (int)floor((value - definition->min) / definition->step + 0.5);
    if (!c->track) {
        SendMessageW(c->value_hwnd, CB_SETCURSEL, pos, 0);
        return;
    }
    SendMessageW(c->track, TBM_SETPOS, TRUE, pos);
    WCHAR text[32];
    setting_format(definition, value, text, ARRAYSIZE(text));
    s_sync_value_text = TRUE;
    SetWindowTextW(c->value_hwnd, text);
    s_sync_value_text = FALSE;
}

static void set_control_value(int index, double value) {
    s_draft.values[index].draft = setting_snap(&settings_definitions[index], value);
    if (index == SETTING_SEASON || index == SETTING_WEATHER) {
        SettingValue *weather = &s_draft.values[SETTING_WEATHER];
        weather->draft = settings_season_weather(draft_season(), (int)weather->draft);
        if (index == SETTING_SEASON) sync_control_value(SETTING_WEATHER);
    }
    sync_control_value(index);
}

static void reset_control_value(int index) {
    set_control_value(index, settings_definitions[index].def);
    s_draft.values[index].reset_requested = TRUE;
}

static void normalize_tree_range(void) {
    int maximum = setting_index(L"tree_max_scale");
    double minimum = draft_value(L"tree_min_scale");
    if (s_draft.values[maximum].draft < minimum) set_control_value(maximum, minimum);
}

static void show_page_hint(const WCHAR *text) {
    if (s_hint) SetWindowTextW(s_hint, text);
}

static BOOL read_value_edit(HWND edit, double *value) {
    WCHAR text[64], *end = NULL;
    GetWindowTextW(edit, text, ARRAYSIZE(text));
    *value = wcstod(text, &end);
    BOOL parsed = end && end != text;
    while (end && iswspace(*end)) end++;
    return parsed && !*end && isfinite(*value);
}

static void commit_value_edit(int index) {
    double value;
    if (!read_value_edit(s_controls[index].value_hwnd, &value)) {
        sync_control_value(index);
        show_page_hint(L"Enter a valid number; the previous value was kept.");
        return;
    }

    double previous = s_draft.values[index].draft;
    set_control_value(index, value);
    const SettingDefinition *definition = &settings_definitions[index];
    if (definition->page == PAGE_TREES) normalize_tree_range();
    if (s_draft.values[index].draft != previous && definition->page != PAGE_SCREEN) clear_preset_selection();
    update_effect_dependencies();
    show_page_hint(page_hint(s_current_page));
    update_draft_status(NULL);
}

static LRESULT CALLBACK value_edit_proc(HWND edit, UINT message, WPARAM w, LPARAM l,
                                        UINT_PTR subclass_id, DWORD_PTR ref_data) {
    if (message == WM_KEYDOWN && w == VK_RETURN) {
        commit_value_edit((int)ref_data);
        return 0;
    }
    if (message == WM_GETDLGCODE && l && ((MSG *)l)->wParam == VK_RETURN)
        return DefSubclassProc(edit, message, w, l) | DLGC_WANTMESSAGE;
    return DefSubclassProc(edit, message, w, l);
}

static int category_for_page(int page) {
    if (page == PAGE_PRESETS) return CATEGORY_PRESETS;
    if (page == PAGE_MONITORS) return CATEGORY_MONITORS;
    if (page == PAGE_DISCOVER) return CATEGORY_DISCOVER;
    if (page == PAGE_SCREEN || page == PAGE_SCREENSAVER || page == PAGE_ABOUT) return CATEGORY_GENERAL;
    return CATEGORY_SCENE;
}

static BOOL page_available(int page) {
    if (page == PAGE_MONITORS) return s_monitors.available;
    return page != PAGE_STARS || draft_value(L"time_of_day") == TIME_NIGHT;
}

static int page_for_category_index(int category, int index) {
    for (int page = 0, found = 0; page < PAGE_COUNT; page++) {
        if (category_for_page(page) == category && page_available(page) && found++ == index) return page;
    }
    return -1;
}

static int category_index_for_page(int page) {
    int category = category_for_page(page), index = 0;
    for (int candidate = 0; candidate < page; candidate++)
        if (category_for_page(candidate) == category && page_available(candidate)) index++;
    return index;
}

static void update_effect_dependencies(void) {
    EnableWindow(s_ground_trace_permanent, SendMessageW(s_mouse_interactions, BM_GETCHECK, 0, 0) == BST_CHECKED);
    EnableWindow(s_tree_lights, draft_season() == SEASON_WINTER && draft_value(L"tree_count") > 0);
    for (int i = 0; i < SETTING_COUNT; i++) {
        SettingControl *control = &s_controls[i];
        if (!control->value_hwnd) continue;
        BOOL enabled = setting_enabled(i);
        if (control->track) EnableWindow(control->track, enabled);
        EnableWindow(control->label_hwnd, enabled);
        EnableWindow(control->value_hwnd, enabled);
    }
}

static void hide_search_controls(void) {
    ShowWindow(s_search_previous, SW_HIDE);
    ShowWindow(s_search_next, SW_HIDE);
    ShowWindow(s_search_page_label, SW_HIDE);
    for (int i = 0; i < SEARCH_PAGE_SIZE; i++)
        ShowWindow(s_search_result_buttons[i], SW_HIDE);
}

static void set_live_text(HWND control, const WCHAR *text) {
    WCHAR previous[256];
    GetWindowTextW(control, previous, ARRAYSIZE(previous));
    if (wcscmp(previous, text)) SetWindowTextW(control, text);
}

static void update_live_page(void) {
    BOOL enabled = s_draft.live.enabled;
    SendMessageW(s_live_page.master, BM_SETCHECK, enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(s_live_page.query_label, enabled);
    EnableWindow(s_live_page.query, enabled);
    EnableWindow(s_live_page.search, enabled && !s_live_page.worker);
    EnableWindow(s_live_page.results, enabled);
    for (int i = 0; i < ARRAYSIZE(s_live_page.follow); i++) {
        SendMessageW(s_live_page.follow[i], BM_SETCHECK, s_draft.live.follow & (1U << i) ? BST_CHECKED : BST_UNCHECKED, 0);
        EnableWindow(s_live_page.follow[i], enabled);
    }
    WCHAR status[256], effects[192];
    live_conditions_status(s_ini, &s_draft.live, status, effects);
    set_live_text(s_live_page.status, status);
    set_live_text(s_live_page.effects, s_live_page.search_message ? s_live_page.search_message : effects);
}

static void show_live_page(BOOL visible) {
    int cmd = visible ? SW_SHOW : SW_HIDE;
    HWND controls[] = {s_live_page.master, s_live_page.query_label, s_live_page.query, s_live_page.search,
                       s_live_page.results, s_live_page.status, s_live_page.effects, s_live_page.credit};
    for (int i = 0; i < ARRAYSIZE(controls); i++) ShowWindow(controls[i], cmd);
    for (int i = 0; i < ARRAYSIZE(s_live_page.follow); i++) ShowWindow(s_live_page.follow[i], cmd);
    if (visible) {
        update_live_page();
        SetTimer(s_window, LIVE_PAGE_TIMER, s_live_page.worker ? 150 : 2000, NULL);
    } else if (!s_live_page.worker) {
        KillTimer(s_window, LIVE_PAGE_TIMER);
    }
}

static void start_live_search(void) {
    if (!s_draft.live.enabled || s_live_page.worker) return;
    WCHAR query[120];
    GetWindowTextW(s_live_page.query, query, ARRAYSIZE(query));
    if (wcslen(query) < 2) {
        s_live_page.search_message = L"Enter at least two characters.";
    } else {
        s_live_page.worker = live_city_search_start(query);
        s_live_page.search_message = s_live_page.worker ? L"Searching Open-Meteo…" : L"City search unavailable. Try again.";
        if (s_live_page.worker) {
            s_live_page.count = 0;
            SendMessageW(s_live_page.results, LB_RESETCONTENT, 0, 0);
            SetTimer(s_window, LIVE_PAGE_TIMER, 150, NULL);
        }
    }
    update_live_page();
}

static void poll_live_page(void) {
    if (live_city_search_poll(&s_live_page.worker, s_live_page.cities, &s_live_page.count)) {
        for (int i = 0; i < s_live_page.count; i++)
            SendMessageW(s_live_page.results, LB_ADDSTRING, 0, (LPARAM)s_live_page.cities[i].name);
        s_live_page.search_message = s_live_page.count < 0 ? L"City search unavailable. Try again."
            : s_live_page.count == 0 ? L"No cities found." : L"Select a city from the results.";
        if (s_current_page == PAGE_LIVE && s_current_category != CATEGORY_SEARCH)
            SetTimer(s_window, LIVE_PAGE_TIMER, 2000, NULL);
        else
            KillTimer(s_window, LIVE_PAGE_TIMER);
    }
    if (s_current_page == PAGE_LIVE && s_current_category != CATEGORY_SEARCH) update_live_page();
}

static void show_discover_slider_value(size_t index, const DiscoverOption *option, int value) {
    WCHAR text[16];
    swprintf(text, ARRAYSIZE(text), option->percent ? L"%d%%" : L"%d", value);
    SetWindowTextW(s_discover.values[index], text);
}

static void show_discover_option_value(size_t index, const DiscoverOption *option, int value) {
    if (!option->label) return;
    int position = (value - option->min) / option->step;
    if (option->checkbox) {
        SendMessageW(s_discover.checkboxes[index], BM_SETCHECK, value ? BST_CHECKED : BST_UNCHECKED, 0);
    } else if (option->slider) {
        SendMessageW(s_discover.sliders[index], TBM_SETPOS, TRUE, position);
        show_discover_slider_value(index, option, value);
    } else {
        SendMessageW(s_discover.choices[index], CB_SETCURSEL, position, 0);
    }
}

static void configure_discover_options(void) {
    size_t count;
    const DiscoverOption *options = discover_options(s_discover.entry, &count);
    if (!count) return;
    DiscoverPreferenceDraft *draft = &s_discover.drafts.entries[s_discover.entry];
    if (!draft->loaded) {
        discover_read_preferences(&draft->saved, s_discover.entry, s_ini);
        draft->edited = draft->saved;
        draft->loaded = TRUE;
    }
    for (size_t i = 0; i < count; i++) {
        const DiscoverOption *option = &options[i];
        if (!option->label) continue;
        if (option->checkbox) {
            SetWindowTextW(s_discover.checkboxes[i], option->label);
            show_discover_option_value(i, option, draft->edited.values[i]);
            continue;
        }
        SetWindowTextW(s_discover.labels[i], option->label);
        if (option->slider) {
            HWND slider = s_discover.sliders[i];
            SetWindowTextW(slider, option->label);
            int steps = (option->max - option->min) / option->step;
            SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELONG(0, steps));
            SendMessageW(slider, TBM_SETTICFREQ, max(1, steps / 10), 0);
            SendMessageW(slider, TBM_SETLINESIZE, 0, 1);
            SendMessageW(slider, TBM_SETPAGESIZE, 0, 1);
        } else {
            HWND choice = s_discover.choices[i];
            SetWindowTextW(choice, option->label);
            SendMessageW(choice, CB_RESETCONTENT, 0, 0);
            for (int value = option->min; value <= option->max; value += option->step) {
                if (option->choices) {
                    size_t position = (value - option->min) / option->step;
                    SendMessageW(choice, CB_ADDSTRING, 0, (LPARAM)option->choices[position]);
                    continue;
                }
                WCHAR text[16];
                swprintf(text, ARRAYSIZE(text), option->percent ? L"%d%%" : L"%d", value);
                SendMessageW(choice, CB_ADDSTRING, 0, (LPARAM)text);
            }
        }
        show_discover_option_value(i, option, draft->edited.values[i]);
    }
}

static void release_discover_variant(void) {
    if (s_discover.variant) DeleteObject(s_discover.variant);
    s_discover.variant = NULL;
}

static void refresh_discover_variant(void) {
    release_discover_variant();
    DiscoverPreferences *edited = &s_discover.drafts.entries[s_discover.entry].edited;
    if (discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET)
        s_discover.variant = discover_bouquet_preview(edited);
    else
        s_discover.variant = discover_variant_thumbnail(edited);
    InvalidateRect(s_discover.image, NULL, FALSE);
}

static void release_discover_thumbnails(void) {
    for (size_t i = 0; i < s_discover.poster_count; i++)
        if (s_discover.posters[i].image) DeleteObject(s_discover.posters[i].image);
    free(s_discover.posters);
    s_discover.posters = NULL;
    s_discover.poster_count = 0;
}

static HBITMAP cached_discover_thumbnail(size_t entry) {
    return entry < s_discover.poster_count ? s_discover.posters[entry].image : NULL;
}

static HBITMAP load_poster(size_t entry) {
    if (!s_discover.posters) {
        size_t count = discover_count();
        s_discover.posters = calloc(count, sizeof *s_discover.posters);
        if (!s_discover.posters) return NULL;
        s_discover.poster_count = count;
    }
    if (entry >= s_discover.poster_count) return NULL;
    DiscoverPoster *poster = &s_discover.posters[entry];
    if (!poster->loaded) {
        poster->image = discover_thumbnail(entry);
        poster->loaded = TRUE;
    }
    return cached_discover_thumbnail(entry);
}

// Render one still using only the bundled script. No host state or INI writes.
static BOOL preview_value(void *context, const WCHAR *key, double *value) {
    const SettingsDraft *draft = context;
    if (!wcscmp(key, L"tree_lights")) *value = SendMessageW(s_tree_lights, BM_GETCHECK, 0, 0) == BST_CHECKED;
    else if (!wcscmp(key, L"ground_trace_permanent"))
        *value = SendMessageW(s_ground_trace_permanent, BM_GETCHECK, 0, 0) == BST_CHECKED;
    else {
        for (int i = 0; i < SETTING_COUNT; i++) {
            if (wcscmp(key, settings_definitions[i].key)) continue;
            const SettingValue *field = &draft->values[i];
            // A clean slider may represent a more precise value on disk.
            *value = !field->reset_requested && field->draft == field->saved
                ? field->saved_raw : field->draft;
            return TRUE;
        }
        return FALSE;
    }
    return TRUE;
}

static HBITMAP campfire_preview(void) {
    HRSRC res = FindResourceW(s_instance, MAKEINTRESOURCEW(IDR_CAMPFIRE_PREVIEW), RT_RCDATA);
    if (!res) return NULL;
    const char *code = LockResource(LoadResource(s_instance, res));
    if (!code) return NULL;
    CellRenderer renderer = {0};
    // Preview a number still being typed without committing or rewriting the edit.
    SettingsDraft draft = s_draft;
    HWND focus = GetFocus();
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (!s_controls[i].track || focus != s_controls[i].value_hwnd) continue;
        double value;
        if (read_value_edit(focus, &value))
            draft.values[i].draft = setting_snap(&settings_definitions[i], value);
        break;
    }
    SceneRuntime scene = { .renderer = &renderer, .read_value = preview_value, .value_context = &draft };
    RECT area = {0, 0, 640, 360};
    RenderTarget target = { .bounds = area, .work_area = area, .preview = TRUE, .dpi = 96, .symbol_size = 9 };
    HBITMAP result = NULL;
    if (scene_load_source(&scene, code, SizeofResource(s_instance, res), target)) {
        SceneInput input = {0};
        for (int frame = 0; frame < 4 && scene.running; frame++)
            scene_frame(&scene, 1 + frame / 15., 1 / 15., &input, FALSE);
        HDC screen = GetDC(NULL);
        HDC dc = CreateCompatibleDC(screen);
        if (screen && dc && scene.running) {
            result = CreateCompatibleBitmap(screen, area.right, area.bottom);
            HGDIOBJ old = result ? SelectObject(dc, result) : NULL;
            HGDIOBJ font = old ? SelectObject(dc, renderer.font) : NULL;
            if (font) {
                renderer_present(&renderer, dc);
                SelectObject(dc, font);
            }
            if (old) SelectObject(dc, old);
            if (!font && result) {
                DeleteObject(result);
                result = NULL;
            }
        }
        if (dc) DeleteDC(dc);
        if (screen) ReleaseDC(NULL, screen);
    }
    scene_close(&scene);
    renderer_destroy(&renderer);
    return result;
}

static void discard_snapshot(void) {
    if (s_window && s_discover.preview_due) KillTimer(s_window, CAMPFIRE_PREVIEW_TIMER);
    s_discover.preview_due = 0;
    if (!s_discover.snapshot) return;
    DeleteObject(s_discover.snapshot);
    s_discover.snapshot = NULL;
    InvalidateRect(s_discover.image, NULL, FALSE);
}

static BOOL discover_selection_available(void) {
    return discover_wallpaper_id(s_discover.entry) != ID_DISCOVER_LEGACY_ALCHEMY ||
        legacy_visualizer_available();
}

static void set_discover_tooltip(HWND target) {
    if (!s_discover.tooltip || target == s_discover.tooltip_target) return;
    TOOLINFOW tool = { .cbSize = sizeof tool, .uFlags = TTF_IDISHWND | TTF_SUBCLASS,
        .hwnd = s_window, .uId = (UINT_PTR)s_discover.tooltip_target, .lpszText = (WCHAR *)s_alchemy_warning };
    if (s_discover.tooltip_target)
        SendMessageW(s_discover.tooltip, TTM_DELTOOLW, 0, (LPARAM)&tool);
    s_discover.tooltip_target = NULL;
    tool.uId = (UINT_PTR)target;
    if (target && SendMessageW(s_discover.tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool))
        s_discover.tooltip_target = target;
}

static void show_world_status(BOOL world_detail) {
    BOOL creating = FALSE;
    if (world_detail && s_discover_actions.world_creating && s_monitors.selected < s_monitors.active_count) {
        const WCHAR *identity = s_monitors.saved_share ? NULL : s_monitors.rows[s_monitors.selected].display.identity;
        creating = s_discover_actions.world_creating(identity);
    }
    if (creating != ((GetWindowLongW(s_discover.world_status, GWL_STYLE) & WS_VISIBLE) != 0))
        ShowWindow(s_discover.world_status, creating ? SW_SHOW : SW_HIDE);
}

static void cancel_alchemy_start(void) {
    if (!s_alchemy.start) return;
    KillTimer(s_window, ALCHEMY_START_TIMER);
    legacy_visualizer_cancel_start(&s_alchemy.start);
    s_alchemy.save_draft = FALSE;
}

// Keep only the camera when leaving a map. The worker and tiles belong to the view.
static WeatherCamera *draft_camera(void) {
    if (s_monitors.saved_share) return &s_discover.shared_map_view;
    if (s_monitors.selected >= s_monitors.count) return NULL;
    return &s_monitors.rows[s_monitors.selected].map_view;
}

static void leave_weather(void) {
    WeatherCamera *camera = draft_camera();
    if (camera && weather_map_camera(s_discover.weather_map, camera)) {
        // Use the same precision as weather_camera_write so revisiting a
        // saved view does not resurrect sub-pixel differences.
        camera->longitude = lround(camera->longitude*1000)/1000.;
        camera->latitude = lround(camera->latitude*1000)/1000.;
        camera->zoom = lround(camera->zoom*1000)/1000.;
    }
    weather_map_close(s_discover.weather_map);
}

static WeatherCamera saved_weather_camera(void) {
    WeatherCamera camera = { .zoom = 1 };
    MonitorProfiles stored;
    if (!monitor_profiles_read(s_ini, &stored)) return camera;
    if (stored.shared) {
        camera = weather_camera_read(s_ini, L"monitors");
    } else if (s_monitors.selected < s_monitors.active_count) {
        const WCHAR *identity = s_monitors.rows[s_monitors.selected].display.identity;
        const MonitorProfile *profile = monitor_profile_find(&stored, identity);
        if (profile) {
            WCHAR section[MONITOR_SECTION_LENGTH];
            monitor_profile_section(profile->number, section, FALSE);
            camera = weather_camera_read(s_ini, section);
        }
    }
    monitor_profiles_free(&stored);
    return camera;
}

static SettingsChoices draft_choices(void);

typedef struct {
    unsigned id;
    const WCHAR *title;
    size_t entry; // Lazy poster and option lookup. SIZE_MAX is the configured Lua script.
    BOOL tunable;
} WallpaperItem;

static WallpaperItem wallpaper_item(size_t slot) {
    if (!slot) return (WallpaperItem){ 0, s_monitors.custom_scene ? L"Custom Lua" : L"Campfire",
                                       SIZE_MAX, !s_monitors.custom_scene };
    size_t entry = slot - 1, count;
    discover_options(entry, &count);
    return (WallpaperItem){ discover_wallpaper_id(entry), discover_name(entry), entry, count != 0 };
}

static unsigned saved_wallpaper(void) {
    if (s_monitors.saved_share) return s_monitors.saved_shared_wallpaper;
    return s_monitors.selected < s_monitors.active_count
        ? s_monitors.rows[s_monitors.selected].saved_wallpaper : 0;
}

static BOOL wallpaper_playing(unsigned wallpaper) {
    if (wallpaper != saved_wallpaper() || !s_monitors.shared.saved_choices.wallpaper) return FALSE;
    for (size_t i = 0; i < s_monitors.active_count; i++)
        if ((s_monitors.saved_share || i == s_monitors.selected) && s_monitors.rows[i].saved_enabled)
            return TRUE;
    return FALSE;
}

static BOOL campfire_detail(void) {
    return s_current_category == CATEGORY_PRESETS || s_current_category == CATEGORY_SCENE;
}

static BOOL bouquet_detail_open(void) {
    return s_current_category == CATEGORY_DISCOVER && s_discover.detail &&
           discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET;
}

static BOOL library_open(void) {
    return s_current_category == CATEGORY_DISCOVER && !s_discover.detail;
}

static BOOL catalog_detail(void) {
    return s_current_category == CATEGORY_DISCOVER && s_discover.detail;
}

static BOOL map_detail(void) {
    return catalog_detail() && discover_is_weather_map(s_discover.entry);
}

static BOOL library_layout(void) {
    return s_current_category == CATEGORY_DISCOVER || campfire_detail();
}

static void update_wallpaper_actions(BOOL detail) {
    if (!detail || discover_is_weather_map(s_discover.entry)) {
        ShowWindow(s_save_tuning, SW_HIDE);
        return;
    }
    WallpaperItem item = wallpaper_item(s_discover.entry + 1);
    unsigned wallpaper = item.id;
    const DiscoverPreferenceDraft *draft = &s_discover.drafts.entries[s_discover.entry];
    BOOL changed = draft->loaded && memcmp(draft->saved.values, draft->edited.values, sizeof draft->edited.values);
    BOOL active = wallpaper_playing(wallpaper);
    ShowWindow(s_save_tuning, item.tunable && changed && !active ? SW_SHOW : SW_HIDE);
    if (wallpaper == ID_DISCOVER_LEGACY_ALCHEMY) return;
    set_live_text(s_discover.wallpaper, active ? L"Save changes" : L"Set wallpaper");
    EnableWindow(s_discover.wallpaper, !active || changed ||
                 (wallpaper == IDR_DISCOVER_WORLD && s_discover.new_world_pending));
}

static void update_scene_action(void) {
    BOOL active = wallpaper_playing(0);
    BOOL changed = !s_monitors.custom_scene && settings_scene_draft_changed(&s_draft, draft_choices());
    set_live_text(s_set_scene, active ? L"Save changes" :
                   s_monitors.custom_scene ? L"Set custom Lua" : L"Set wallpaper");
    EnableWindow(s_set_scene, !active || changed);
    ShowWindow(s_save_tuning, !active && changed ? SW_SHOW : SW_HIDE);
}

static size_t current_slot(void) {
    size_t entry = discover_wallpaper_entry(saved_wallpaper());
    return entry == SIZE_MAX ? 0 : entry + 1;
}

static void update_caption(void) {
    const WCHAR *text = L"";
    if (campfire_detail() && !s_monitors.custom_scene) {
        BOOL active = wallpaper_playing(0);
        text = s_discover.snapshot ? (active ? L"In use · Draft preview" : L"Draft preview")
                                   : (active ? L"In use · Static preview" : L"Static preview");
    } else if (catalog_detail() && !map_detail() && wallpaper_playing(discover_wallpaper_id(s_discover.entry))) {
        text = L"In use";
    }
    set_live_text(s_discover.caption, text);
    ShowWindow(s_discover.caption, *text ? SW_SHOWNA : SW_HIDE);
}

static void schedule_preview(void) {
    if (!s_window || !campfire_detail() || s_monitors.custom_scene) return;
    s_discover.preview_due = GetTickCount64() + 500;
    if (!SetTimer(s_window, CAMPFIRE_PREVIEW_TIMER, 500, NULL))
        s_discover.preview_due = 0;
}

static void refresh_preview(void) {
    // A previous WM_TIMER can still be queued when the debounce restarts.
    if (!s_discover.preview_due) return;
    ULONGLONG now = GetTickCount64();
    if (now < s_discover.preview_due) {
        SetTimer(s_window, CAMPFIRE_PREVIEW_TIMER, (UINT)(s_discover.preview_due - now), NULL);
        return;
    }
    KillTimer(s_window, CAMPFIRE_PREVIEW_TIMER);
    s_discover.preview_due = 0;
    if (!campfire_detail() || s_monitors.custom_scene) return;
    HBITMAP next = campfire_preview();
    if (!next) {
        set_live_text(s_discover.caption, L"Could not update preview");
        return;
    }
    if (s_discover.snapshot) DeleteObject(s_discover.snapshot);
    s_discover.snapshot = next;
    update_caption();
    InvalidateRect(s_discover.image, NULL, FALSE);
}

static void update_library_header(void) {
    BOOL gallery = library_open(), camp = campfire_detail(), bouquet = bouquet_detail_open();
    BOOL custom = camp && s_monitors.custom_scene;
    BOOL editor = camp || catalog_detail();
    BOOL shared = s_monitors.share;
    BOOL target = s_monitors.selected < s_monitors.active_count && !s_monitors.target_lost;
    BOOL show_target = library_layout() && (s_monitors.active_count > 1 || !target);
    HWND displays = s_discover.displays;
    ShowWindow(displays, show_target ? SW_SHOWNA : SW_HIDE);
    if (show_target) {
        SendMessageW(displays, CB_RESETCONTENT, 0, 0);
        if (shared) SendMessageW(displays, CB_ADDSTRING, 0, (LPARAM)L"All enabled displays");
        else for (size_t i = 0; i < s_monitors.active_count; i++)
            SendMessageW(displays, CB_ADDSTRING, 0, (LPARAM)s_monitors.rows[i].display.name);
        SendMessageW(displays, CB_SETCUEBANNER, 0, (LPARAM)L"Choose display");
        SendMessageW(displays, CB_SETCURSEL, !target ? -1 : shared ? 0 : (int)s_monitors.selected, 0);
        EnableWindow(displays, !shared);
    }
    ShowWindow(s_discover.current, gallery ? SW_SHOWNA : SW_HIDE);
    ShowWindow(s_discover.arrangement, bouquet ? SW_SHOWNA : SW_HIDE);
    ShowWindow(s_discover.flowers, bouquet ? SW_SHOWNA : SW_HIDE);
    if (!camp || custom) discard_snapshot();
    else if (!s_discover.snapshot && !s_discover.preview_due) {
        // Draw before showing the image. Only subsequent edits need debouncing.
        s_discover.snapshot = campfire_preview();
        InvalidateRect(s_discover.image, NULL, FALSE);
    }
    update_caption();
    ShowWindow(s_discover.presets, camp ? SW_SHOWNA : SW_HIDE);
    ShowWindow(s_discover.customize, camp ? SW_SHOWNA : SW_HIDE);
    if (camp) {
        InvalidateRect(s_discover.customize, NULL, FALSE);
        InvalidateRect(s_discover.presets, NULL, FALSE);
    }
    ShowWindow(s_set_scene, camp ? SW_SHOWNA : SW_HIDE);
    if (custom) set_live_text(s_discover.description,
        L"These controls edit Campfire settings. Your Lua script may ignore them.");
    if (camp) ShowWindow(s_discover.description, custom ? SW_SHOWNA : SW_HIDE);
    update_global_save();
    if (gallery) {
        WCHAR label[160];
        WallpaperItem current = wallpaper_item(current_slot());
        swprintf(label, ARRAYSIZE(label), L"%ls · %ls  ›",
                 wallpaper_playing(current.id) ? L"In use" : L"Assigned", current.title);
        set_live_text(s_discover.current, target ? label : L"Choose a display");
        EnableWindow(s_discover.current, target);
        set_live_text(s_heading, L"Wallpapers");
        for (size_t i = 0; i < LIBRARY_SIZE; i++) InvalidateRect(s_discover.cards[i], NULL, FALSE);
    }
    InvalidateRect(s_save, NULL, FALSE);
    if (!editor) return;
    ShowWindow(s_discover.back, SW_SHOWNA);
    ShowWindow(s_discover.image, custom || map_detail() ? SW_HIDE : SW_SHOWNA);
    set_live_text(s_heading, camp ? wallpaper_item(0).title : discover_name(s_discover.entry));
    if (camp) update_scene_action();
}

static void show_discover_controls(BOOL visible) {
    BOOL gallery = visible && !s_discover.detail;
    BOOL detail = visible && s_discover.detail;
    BOOL bouquet_detail = detail && discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET;
    if (!detail) release_discover_variant();
    BOOL alchemy_detail = detail && discover_wallpaper_id(s_discover.entry) == ID_DISCOVER_LEGACY_ALCHEMY;
    if (!alchemy_detail && !s_alchemy.save_draft) cancel_alchemy_start();
    HWND warning_target = alchemy_detail ? s_discover.title : NULL;
    if (detail && !discover_is_weather_map(s_discover.entry)) load_poster(s_discover.entry);
    for (size_t slot = 0; slot < LIBRARY_SIZE; slot++) {
        HWND card = s_discover.cards[slot];
        if (gallery) {
            WallpaperItem item = wallpaper_item(slot);
            set_live_text(card, item.title);
            if (item.id == ID_DISCOVER_LEGACY_ALCHEMY) warning_target = card;
        }
        ShowWindow(card, gallery ? SW_SHOWNA : SW_HIDE);
    }
    set_discover_tooltip(warning_target);
    int show = detail ? SW_SHOW : SW_HIDE;
    BOOL weather = detail && discover_is_weather_map(s_discover.entry);
    int preview = detail && !weather ? SW_SHOW : SW_HIDE;
    ShowWindow(s_discover.image, preview);
    ShowWindow(s_discover.title, alchemy_detail ? SW_SHOWNA : SW_HIDE);
    ShowWindow(s_discover.description, bouquet_detail ? SW_HIDE : preview);
    ShowWindow(s_discover.new_bouquet, bouquet_detail ? SW_SHOW : SW_HIDE);
    ShowWindow(s_discover.back, show);
    if (weather) {
        WeatherCamera camera;
        WeatherCamera *draft = draft_camera();
        if (!weather_map_camera(s_discover.weather_map, &camera))
            camera = draft && draft->zoom ? *draft : saved_weather_camera();
        if (!weather_map_open(s_discover.weather_map, s_discover.weather_status, s_discover.weather_reading, s_ini, camera))
            SetWindowTextW(s_discover.weather_status, L"Could not open the weather map.");
        SendMessageW(s_discover.weather_layer, CB_SETCURSEL, camera.layer, 0);
    } else leave_weather();
    int weather_show = weather ? SW_SHOW : SW_HIDE;
    ShowWindow(s_discover.weather_map, weather_show);
    ShowWindow(s_discover.weather_status, weather_show);
    ShowWindow(s_discover.weather_reading, weather_show);
    ShowWindow(s_discover.weather_layer, weather_show);
    for (size_t i = 0; i < ARRAYSIZE(s_discover.weather_buttons); i++)
        ShowWindow(s_discover.weather_buttons[i], weather_show);
    BOOL world_detail = detail && discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_WORLD;
    ShowWindow(s_discover.new_world, world_detail ? SW_SHOW : SW_HIDE);
    show_world_status(world_detail);
    if (world_detail) SetTimer(s_window, DISCOVER_WORLD_TIMER, 200, NULL);
    else KillTimer(s_window, DISCOVER_WORLD_TIMER);
    size_t count;
    const DiscoverOption *options = discover_options(s_discover.entry, &count);
    for (size_t i = 0; i < DISCOVER_MAX_OPTIONS; i++) {
        BOOL option_visible = detail && i < count && options[i].label;
        BOOL checkbox = option_visible && options[i].checkbox;
        BOOL slider = option_visible && options[i].slider;
        ShowWindow(s_discover.checkboxes[i], checkbox ? SW_SHOW : SW_HIDE);
        ShowWindow(s_discover.labels[i], option_visible && !checkbox ? SW_SHOW : SW_HIDE);
        ShowWindow(s_discover.sliders[i], slider ? SW_SHOW : SW_HIDE);
        ShowWindow(s_discover.values[i], slider ? SW_SHOW : SW_HIDE);
        ShowWindow(s_discover.choices[i], option_visible && !slider && !checkbox ? SW_SHOW : SW_HIDE);
    }
    BOOL has_target = s_monitors.selected < s_monitors.active_count;
    BOOL can_set = detail && has_target && discover_wallpaper_id(s_discover.entry);
    BOOL available = !detail || discover_selection_available();
    if (alchemy_detail && available) set_live_text(s_discover.description, discover_description(s_discover.entry));
    if (detail && !available)
        SetWindowTextW(s_discover.description, L"Enable Windows Media Player Legacy in Windows Optional Features to use Alchemy.");
    BOOL starting = alchemy_detail && s_alchemy.start && !s_alchemy.save_draft;
    EnableWindow(s_discover.wallpaper, available && !starting);
    SetWindowTextW(s_discover.wallpaper, starting ? L"Starting Alchemy\x2026" : L"Set wallpaper");
    ShowWindow(s_discover.wallpaper, can_set && !weather ? SW_SHOW : SW_HIDE);
    set_live_text(s_discover.weather_set, wallpaper_playing(ID_DISCOVER_WORLD_WEATHER) ? L"Save view" : L"Set wallpaper");
    ShowWindow(s_discover.weather_set, weather_show);
    WeatherCamera camera;
    EnableWindow(s_discover.weather_set, weather && can_set && weather_map_camera(s_discover.weather_map, &camera));
    BOOL assigned = FALSE;
    if (detail) show_page_hint(bouquet_detail || weather ? discover_description(s_discover.entry) : L"");
    if (can_set) {
        const MonitorRow *row = &s_monitors.rows[s_monitors.selected];
        assigned = discover_wallpaper_entry(saved_wallpaper()) != SIZE_MAX;
        WallpaperItem item = wallpaper_item(s_discover.entry + 1);
        if (item.tunable && !s_monitors.saved_share) {
            const WCHAR *first = NULL;
            size_t count = 0;
            for (size_t i = 0; i < s_monitors.active_count; i++) {
                const MonitorRow *other = &s_monitors.rows[i];
                if (other == row || other->saved_wallpaper != item.id || !other->saved_enabled) continue;
                if (!count++) first = other->display.name;
            }
            if (count) {
                WCHAR hint[256];
                if (count == 1) swprintf(hint, ARRAYSIZE(hint), L"Saving also updates %ls.", first);
                else swprintf(hint, ARRAYSIZE(hint), L"Saving also updates %zu other displays using %ls.", count, item.title);
                show_page_hint(hint);
            }
        }
    }
    update_wallpaper_actions(detail);
    if (assigned) set_live_text(weather ? s_discover.weather_restore : s_discover.restore,
                                s_monitors.custom_scene ? L"Return to custom Lua" : L"Return to Campfire");
    ShowWindow(s_discover.restore, assigned && !weather ? SW_SHOW : SW_HIDE);
    ShowWindow(s_discover.weather_restore, assigned && weather ? SW_SHOW : SW_HIDE);
}

static void open_discover_entry(size_t entry) {
    if (entry >= discover_count()) return;
    s_discover.entry = entry;
    s_discover.focus_slot = entry + 1;
    s_discover.library_scroll = s_scroll;
    s_layout_page = -2;
    s_discover.detail = TRUE;
    SetWindowTextW(s_discover.title, L"Windows audio");
    SetWindowTextW(s_discover.description, discover_description(entry));
    if (discover_is_weather_map(entry)) {
        SetWindowTextW(s_heading, discover_name(entry));
        show_page_hint(discover_description(entry));
    }
    configure_discover_options();
    show_discover_controls(TRUE);
    refresh_discover_variant();
    update_library_header();
    arrange_window(PAGE_DISCOVER);
    SetFocus(s_discover.back);
}

static void open_library_slot(size_t slot) {
    if (slot >= LIBRARY_SIZE) return;
    s_discover.query[0] = 0;
    s_discover.library_scroll = s_scroll;
    s_discover.focus_slot = slot;
    if (slot) open_discover_entry(slot - 1);
    else {
        show_page(s_monitors.custom_scene ? PAGE_PRESETS : PAGE_LOOK);
        SetFocus(s_discover.back);
    }
}

static void back_to_discover_gallery(void) {
    if (s_discover.query[0]) {
        restore_search();
        return;
    }
    s_layout_page = -2;
    show_page(PAGE_DISCOVER);
    scroll_to(s_discover.library_scroll);
    SetFocus(s_discover.cards[s_discover.focus_slot]);
}

static void show_page_controls(int page) {
    if (page == PAGE_INTERACTION) update_interaction_label();
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (!s_controls[i].value_hwnd) continue;
        int cmd = settings_definitions[i].page == page && setting_available(i) ? SW_SHOW : SW_HIDE;
        ShowWindow(s_controls[i].label_hwnd, cmd);
        if (s_controls[i].track) ShowWindow(s_controls[i].track, cmd);
        ShowWindow(s_controls[i].value_hwnd, cmd);
    }
    ShowWindow(s_tree_lights, page == PAGE_TREES && draft_season() == SEASON_WINTER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_fps_defaults, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    ShowWindow(s_wallpaper_enabled, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    ShowWindow(s_run_at_startup, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    if (s_auto_update) ShowWindow(s_auto_update, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    int single = page == PAGE_SCREEN && s_monitors.active_count == 1 ? SW_SHOW : SW_HIDE;
    ShowWindow(s_monitors.single_size_label, single);
    ShowWindow(s_monitors.single_size, single);
    if (single == SW_SHOW) {
        int size = s_monitors.rows[0].edit.profile.symbol_size;
        SendMessageW(s_monitors.single_size, CB_SETCURSEL, size ? size - MIN_SYMBOL_SIZE + 1 : 0, 0);
    }
    ShowWindow(s_screensaver_enabled, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_start_screensaver, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_screensaver_hint, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    int about = page == PAGE_ABOUT ? SW_SHOW : SW_HIDE;
    ShowWindow(s_about_name, about);
    ShowWindow(s_about_intro, about);
    ShowWindow(s_about_support, about);
    ShowWindow(s_about_review, about);
    ShowWindow(s_about_github, about);
    ShowWindow(s_about_feedback, about);
    ShowWindow(s_about_contact, about);
    ShowWindow(s_mouse_interactions, page == PAGE_INTERACTION || page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    ShowWindow(s_ground_trace_permanent, page == PAGE_INTERACTION ? SW_SHOW : SW_HIDE);
    ShowWindow(s_size_label, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    show_live_page(page == PAGE_LIVE);
    show_monitor_controls(page == PAGE_MONITORS);
    show_discover_controls(page == PAGE_DISCOVER);
    ShowWindow(s_size_combo, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    ShowWindow(s_legacy_defaults, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    int presets = page == PAGE_PRESETS ? SW_SHOWNA : SW_HIDE;
    for (int i = 0; i < ARRAYSIZE(s_preset_buttons); i++)
        ShowWindow(s_preset_buttons[i], presets);
    update_library_header();
    ShowWindow(s_custom_presets, presets);
    ShowWindow(s_custom_load, presets);
    ShowWindow(s_custom_open, presets);
    ShowWindow(s_custom_save, presets);
    ShowWindow(s_randomize, presets);
    BOOL can_reset = page > PAGE_SCREENSAVER && page <= PAGE_INTERACTION && page != PAGE_LIVE;
    if (page == PAGE_WEATHER && s_draft.values[SETTING_WEATHER].draft == WEATHER_CLEAR) can_reset = FALSE;
    ShowWindow(s_reset, can_reset ? SW_SHOW : SW_HIDE);
    configure_section_presets(page);
    for (int i = 0; i < ARRAYSIZE(s_tabs); i++)
        ShowWindow(s_tabs[i], s_current_category == CATEGORY_GENERAL ? SW_SHOW : SW_HIDE);
    ShowWindow(s_desktop_title, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    ShowWindow(s_playback_title, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    arrange_window(page);
}

static void configure_page_list(int category, int page) {
    SendMessageW(s_subtab, CB_RESETCONTENT, 0, 0);
    for (int candidate = 0; candidate < PAGE_COUNT; candidate++)
        if (category_for_page(candidate) == category && page_available(candidate))
            SendMessageW(s_subtab, CB_ADDSTRING, 0, (LPARAM)page_label(candidate));
    SendMessageW(s_subtab, CB_SETCURSEL, category_index_for_page(page), 0);
}

static void show_page(int page) {
    if (page < 0 || page >= PAGE_COUNT) return;
    if (!page_available(page)) page = page == PAGE_MONITORS ? PAGE_SCREEN : PAGE_SKY;
    if (!create_value_controls(s_content, page)) {
        show_page_hint(L"Could not open this settings page.");
        return;
    }
    if (page == PAGE_DISCOVER) {
        if (s_discover.detail) s_layout_page = -2;
        s_discover.detail = FALSE;
    }
    if (page == PAGE_PRESETS || (page >= PAGE_LOOK && page <= PAGE_INTERACTION)) s_discover.focus_slot = 0;
    int category = category_for_page(page);
    s_current_page = page;
    if (s_current_category != category) configure_page_list(category, page);
    else SendMessageW(s_subtab, CB_SETCURSEL, category_index_for_page(page), 0);
    s_current_category = category;
    ShowWindow(s_subtab, category == CATEGORY_SCENE ? SW_SHOW : SW_HIDE);
    s_clear_search = TRUE;
    SetWindowTextW(s_search_edit, L"");
    s_clear_search = FALSE;
    set_page_heading(page);
    show_page_controls(page);
    if (page == PAGE_PRESETS) reload_custom_presets();
    hide_search_controls();
    if (!catalog_detail()) SetWindowTextW(s_hint, page_hint(page));
    update_effect_dependencies();
    for (int i = 0; i < NAV_COUNT; i++) InvalidateRect(s_nav[i], NULL, TRUE);
}

static void refresh_scene_page(void) {
    if (s_current_category != CATEGORY_SCENE) return;
    if (!page_available(s_current_page)) {
        s_current_category = -1;
        show_page(PAGE_SKY);
        return;
    }
    configure_page_list(s_current_category, s_current_page);
    set_page_heading(s_current_page);
    show_page_hint(page_hint(s_current_page));
    show_page_controls(s_current_page);
}

static void add_search_target(const WCHAR *key, const WCHAR *label, int page,
                              int control_index, int command_id) {
    if (s_search_target_count >= ARRAYSIZE(s_search_targets)) return;
    s_search_targets[s_search_target_count++] = (SearchTarget){
        .key = key, .label = label, .page_label = page_label(page),
        .category_label = page == PAGE_DISCOVER ? L"Wallpapers · Discover" :
                          category_for_page(page) == CATEGORY_GENERAL ? L"Settings · System" :
                          category_for_page(page) == CATEGORY_SCENE ? L"Campfire · Scene" :
                          s_categories[category_for_page(page)],
        .page = page, .control_index = control_index, .command_id = command_id,
    };
}

static const WCHAR *preset_name(int index);

static void add_catalog_control(size_t entry, const WCHAR *key, const WCHAR *label, int command) {
    int index = s_search_target_count;
    add_search_target(key, label, PAGE_DISCOVER, -1, command);
    if (index == s_search_target_count) return;
    s_search_targets[index].entry = entry;
    s_search_targets[index].page_label = discover_name(entry);
}

static void initialize_search_targets(void) {
    static const struct {
        const WCHAR *key, *label;
        int page, command_id;
    } extra[] = {
        {L"tree_lights", L"Enable tree lights", PAGE_TREES, ID_TREE_LIGHTS},
        {L"live_conditions", L"Use Live Conditions and choose a city", PAGE_LIVE, ID_LIVE_MASTER},
        {L"enabled", L"Enable animated wallpaper", PAGE_SCREEN, ID_WALLPAPER_ENABLED},
        {L"run_at_startup", L"Run at Windows startup", PAGE_SCREEN, ID_RUN_AT_STARTUP},
        {L"screensaver", L"Use AsciiWall as this account's screensaver", PAGE_SCREENSAVER, ID_SCREENSAVER_ENABLED},
        {L"mouse_interactions", L"Enable mouse interactions", PAGE_INTERACTION, ID_MOUSE_INTERACTIONS},
        {L"ground_trace_permanent", L"Keep ground trails until the scene reloads", PAGE_INTERACTION, ID_GROUND_TRACE_PERMANENT},
        {L"size", L"Scene size preset (Small, Medium, Large)", PAGE_SIZE, ID_SIZE_COMBO},
        {L"about author creator contact Volodymyr Mykhailiuk", L"About the author", PAGE_ABOUT, ID_ABOUT_CONTACT}
    };
    s_search_target_count = 0;
    for (int i = 0; i < SETTING_COUNT; i++)
        add_search_target(settings_definitions[i].key, setting_label(&settings_definitions[i]),
                          settings_definitions[i].page, i, 0);
    for (int i = 0; i < ARRAYSIZE(extra); i++)
        if (extra[i].command_id != ID_TREE_LIGHTS || draft_season() == SEASON_WINTER)
            add_search_target(extra[i].key, extra[i].label, extra[i].page, -1,
                              extra[i].command_id);
    if (s_monitors.available) {
        add_search_target(L"monitors current scene", L"Displays and shared wallpapers", PAGE_MONITORS, -1, ID_MONITOR_SHARED);
        add_search_target(L"symbol_size font size", L"Symbol size", PAGE_MONITORS, -1, ID_MONITOR_SYMBOL_SIZE);
    }
    if (s_monitors.active_count == 1)
        add_search_target(L"symbol_size font size", L"Symbol size", PAGE_SCREEN, -1, ID_SINGLE_SYMBOL_SIZE);
    for (int i = 0; i < PRESET_COUNT; i++)
        add_search_target(L"scene preset", preset_name(i), PAGE_PRESETS, -1, ID_PRESET_BASE+i);
    for (size_t slot = 0; slot <= discover_count(); slot++) {
        WallpaperItem item = wallpaper_item(slot);
        if (!item.id) add_search_target(L"regular wallpaper", item.title, PAGE_PRESETS, -1, ID_SET_SCENE);
        else {
            add_search_target(discover_search_terms(item.entry), item.title, PAGE_DISCOVER, -1, (int)item.entry);
            size_t count;
            const DiscoverOption *options = discover_options(item.entry, &count);
            for (int i = 0; i < (int)count; i++)
                if (options[i].label)
                    add_catalog_control(item.entry, options[i].key, options[i].label, ID_DISCOVER_OPTION+i);
            if (item.id == IDR_DISCOVER_BOUQUET)
                add_catalog_control(item.entry,L"seed",L"New bouquet",ID_DISCOVER_NEW_BOUQUET);
            if (item.id == IDR_DISCOVER_WORLD)
                add_catalog_control(item.entry,L"terrain",L"New world",ID_DISCOVER_NEW_WORLD);
            if (discover_is_weather_map(item.entry)) {
                add_catalog_control(item.entry,L"temperature wind",L"Weather layer",ID_WEATHER_LAYER);
                add_catalog_control(item.entry,L"forecast",L"Refresh weather",ID_WEATHER_REFRESH);
                add_catalog_control(item.entry,L"zoom reset",L"World view",ID_WEATHER_RESET);
            }
        }
    }
    if (s_auto_update) add_search_target(settings_automatic_updates_key, s_auto_update_label, PAGE_SCREEN, -1, ID_AUTO_UPDATE);
}

static void render_search_page(void) {
    int page_count = (s_search_match_count + SEARCH_PAGE_SIZE - 1) / SEARCH_PAGE_SIZE;
    for (int row = 0; row < SEARCH_PAGE_SIZE; row++) {
        int match = s_search_page * SEARCH_PAGE_SIZE + row;
        if (match >= s_search_match_count) {
            ShowWindow(s_search_result_buttons[row], SW_HIDE);
            continue;
        }

        const SearchTarget *target = &s_search_targets[s_search_matches[match]];
        WCHAR display[256];
        if ((target->page == PAGE_DISCOVER && target->command_id < DISCOVER_CATALOG_SIZE) ||
            target->command_id == ID_SET_SCENE)
            swprintf(display, ARRAYSIZE(display), L"%ls  ·  Wallpapers", target->label);
        else swprintf(display, ARRAYSIZE(display), L"%ls  ·  %ls > %ls",
                      target->label, s_categories[category_for_page(target->page)], target->page_label);
        SetWindowTextW(s_search_result_buttons[row], display);
        ShowWindow(s_search_result_buttons[row], SW_SHOW);
    }

    BOOL has_results = s_search_match_count > 0;
    ShowWindow(s_search_previous, has_results ? SW_SHOW : SW_HIDE);
    ShowWindow(s_search_next, has_results ? SW_SHOW : SW_HIDE);
    ShowWindow(s_search_page_label, has_results ? SW_SHOW : SW_HIDE);
    if (has_results) {
        WCHAR page_text[32];
        swprintf(page_text, ARRAYSIZE(page_text), L"Page %d of %d",
                 s_search_page + 1, page_count);
        SetWindowTextW(s_search_page_label, page_text);
        EnableWindow(s_search_previous, s_search_page > 0);
        EnableWindow(s_search_next, s_search_page + 1 < page_count);
        SetWindowTextW(s_hint, L"Select a result to open its setting.");
    }
}

static void update_search_results(void) {
    if (!s_search_edit) return;
    initialize_search_targets();
    WCHAR query[128];
    GetWindowTextW(s_search_edit, query, ARRAYSIZE(query));
    s_search_match_count = settings_search(s_search_targets, s_search_target_count, query, s_search_matches);
    int available = 0;
    for (int i = 0; i < s_search_match_count; i++) {
        int match = s_search_matches[i];
        int index = s_search_targets[match].control_index;
        if (index < 0 || setting_available(index)) s_search_matches[available++] = match;
    }
    // A title query opens the editor before listing its matching controls.
    for (int i = 1; i < available; i++) {
        int match = s_search_matches[i];
        const SearchTarget *result = &s_search_targets[match];
        if (result->page != PAGE_DISCOVER || result->command_id >= DISCOVER_CATALOG_SIZE) continue;
        if (_wcsnicmp(result->label,query,wcslen(query))) continue;
        memmove(s_search_matches+1, s_search_matches, i*sizeof *s_search_matches);
        s_search_matches[0] = match;
        break;
    }
    // Put an exact title ahead of settings that also match the category.
    for (int i = 1; i < available; i++) {
        int match = s_search_matches[i];
        if (_wcsicmp(query, s_search_targets[match].label)) continue;
        memmove(s_search_matches+1, s_search_matches, i*sizeof *s_search_matches);
        s_search_matches[0] = match;
        break;
    }
    s_search_match_count = available;
    s_search_page = 0;

    render_search_page();
    if (!query[0])
        SetWindowTextW(s_hint, L"Type a setting name or keyword to see matching settings.");
    else if (s_search_match_count == 0)
        SetWindowTextW(s_hint, L"No settings match. Try another word.");
}

static void show_search(void) {
    s_current_category = CATEGORY_SEARCH;
    ShowWindow(s_subtab, SW_HIDE);
    SetWindowTextW(s_heading, L"Search results");
    show_page_controls(-1);
    update_search_results();
    for (int i = 0; i < NAV_COUNT; i++) InvalidateRect(s_nav[i], NULL, TRUE);
}

static void restore_search(void) {
    SetWindowTextW(s_search_edit, s_discover.query);
    if (s_search_match_count) {
        s_search_page = min(s_discover.search_page, (s_search_match_count-1)/SEARCH_PAGE_SIZE);
        render_search_page();
        scroll_to(s_discover.search_scroll);
        int last = s_search_match_count-1-s_search_page*SEARCH_PAGE_SIZE;
        SetFocus(s_search_result_buttons[min(last, s_discover.search_row)]);
    } else SetFocus(s_search_edit);
}

static void open_search_target(int target_index) {
    if (target_index < 0 || target_index >= s_search_target_count) return;
    SearchTarget *target = &s_search_targets[target_index];
    GetWindowTextW(s_search_edit, s_discover.query, ARRAYSIZE(s_discover.query));
    s_discover.search_scroll = s_scroll;
    s_discover.search_page = s_search_page;
    s_discover.search_row = 0;
    for (int i = 0; i < SEARCH_PAGE_SIZE && s_search_page*SEARCH_PAGE_SIZE+i < s_search_match_count; i++)
        if (s_search_matches[s_search_page*SEARCH_PAGE_SIZE+i] == target_index) {
            s_discover.search_row = i;
            break;
        }
    show_page(target->page);
    if (target->page == PAGE_DISCOVER) {
        if (target->command_id >= DISCOVER_CATALOG_SIZE) {
            open_discover_entry(target->entry);
            int i = target->command_id-ID_DISCOVER_OPTION;
            HWND focus = NULL;
            if (target->command_id == ID_DISCOVER_NEW_BOUQUET) focus = s_discover.new_bouquet;
            else if (i < 0) focus = GetDlgItem(s_content, target->command_id);
            else {
                size_t count;
                const DiscoverOption *options = discover_options(target->entry, &count);
                if ((size_t)i < count)
                    focus = options[i].checkbox ? s_discover.checkboxes[i] :
                            options[i].slider ? s_discover.sliders[i] : s_discover.choices[i];
            }
            if (focus && IsWindowEnabled(focus)) SetFocus(focus);
            return;
        }
        open_discover_entry((size_t)target->command_id);
        if (IsWindowVisible(s_discover.weather_set) && IsWindowEnabled(s_discover.weather_set))
            SetFocus(s_discover.weather_set);
        else if (IsWindowVisible(s_discover.wallpaper) && IsWindowEnabled(s_discover.wallpaper))
            SetFocus(s_discover.wallpaper);
        return;
    }
    HWND focus = target->control_index >= 0
        ? s_controls[target->control_index].value_hwnd
        : target->command_id == ID_SET_SCENE ? s_set_scene : GetDlgItem(s_content, target->command_id);
    if (focus == s_set_scene && !IsWindowEnabled(focus)) focus = s_monitors.custom_scene ? s_discover.back : s_preset_buttons[0];
    if (focus && IsWindowEnabled(focus)) {
        SetFocus(focus);
        if (target->control_index >= 0 && s_controls[target->control_index].track)
            SendMessageW(focus, EM_SETSEL, 0, -1);
    }
}

static int selected_scene_size(void) {
    int selection = (int)SendMessageW(s_size_combo, CB_GETCURSEL, 0, 0);
    return selection >= 0 && selection < 3 ? selection + 1 : 1;
}

static BOOL checked(HWND control) {
    return SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

static SettingsChoices draft_choices(void) {
    return (SettingsChoices){
        .size = selected_scene_size(),
        .lights = checked(s_tree_lights),
        .wallpaper = checked(s_wallpaper_enabled),
        .automatic_updates = s_auto_update && checked(s_auto_update),
        .mouse = checked(s_mouse_interactions),
        .permanent_trails = checked(s_ground_trace_permanent),
    };
}

static void sync_scene_controls(SettingsChoices choices);

static void read_settings_draft(void) {
    SettingsChoices choices = settings_read_draft(s_ini, &s_draft);
    sync_scene_controls(choices);
}

static void sync_scene_controls(SettingsChoices choices) {
    normalize_tree_range();
    for (int i = 0; i < SETTING_COUNT; i++) sync_control_value(i);
    SendMessageW(s_size_combo, CB_SETCURSEL, choices.size - 1, 0);
    SendMessageW(s_tree_lights, BM_SETCHECK, choices.lights ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_wallpaper_enabled, BM_SETCHECK, choices.wallpaper ? BST_CHECKED : BST_UNCHECKED, 0);
    if (s_auto_update)
        SendMessageW(s_auto_update, BM_SETCHECK, choices.automatic_updates ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_mouse_interactions, BM_SETCHECK, choices.mouse ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_ground_trace_permanent, BM_SETCHECK, choices.permanent_trails ? BST_CHECKED : BST_UNCHECKED, 0);
    update_effect_dependencies();
}

static BOOL individual_changed(const MonitorRow *row) {
    if (!row->initialized) return FALSE;
    SettingsDraft draft = row->edit.draft;
    draft.live.city = draft.saved_live.city;
    return settings_scene_draft_changed(&draft, row->edit.choices);
}

static void keep_current_draft(void) {
    SettingsChoices choices = draft_choices();
    if (s_monitors.editing >= s_monitors.count) {
        s_monitors.shared = s_draft;
        s_monitors.shared_choices = choices;
        return;
    }
    MonitorRow *row = &s_monitors.rows[s_monitors.editing];
    row->edit.draft = s_draft;
    row->edit.choices = choices;
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (settings_definitions[i].page != PAGE_SCREEN) continue;
        s_monitors.shared.values[i] = s_draft.values[i];
        row->edit.draft.values[i].draft = row->edit.draft.values[i].saved;
        row->edit.draft.values[i].reset_requested = FALSE;
    }
    s_monitors.shared.live.city = s_draft.live.city;
    s_monitors.shared_choices.wallpaper = choices.wallpaper;
    s_monitors.shared_choices.automatic_updates = choices.automatic_updates;
    s_monitors.shared_choices.mouse = choices.mouse;
    row->edit.choices.wallpaper = row->edit.draft.saved_choices.wallpaper;
    row->edit.choices.automatic_updates = row->edit.draft.saved_choices.automatic_updates;
    row->edit.choices.mouse = row->edit.draft.saved_choices.mouse;
}

static void activate_scene_draft(void) {
    s_monitors.editing = s_monitors.share ? SIZE_MAX : s_monitors.selected;
    SettingsChoices choices = s_monitors.shared_choices;
    s_draft = s_monitors.shared;
    if (s_monitors.editing < s_monitors.count) {
        MonitorRow *row = &s_monitors.rows[s_monitors.editing];
        if (!row->initialized) {
            WCHAR section[MONITOR_SECTION_LENGTH];
            monitor_profile_section(row->edit.profile.number, section, TRUE);
            if (row->edit.profile.number && GetPrivateProfileIntW(section, L"profile_initialized", 0, s_ini)) {
                row->edit.choices = settings_read_scene_draft(s_ini, section, &row->edit.draft);
            } else {
                row->edit.draft = s_draft;
                row->edit.choices = choices;
                // Seed a new individual scene from the current shared draft.
                for (int i = 0; i < SETTING_COUNT; i++) {
                    SettingValue *value = &row->edit.draft.values[i];
                    if (value->draft != value->saved || value->reset_requested)
                        value->saved_raw = value->draft;
                }
            }
            settings_remember_draft(&row->edit.draft, row->edit.choices);
            row->initialized = TRUE;
        }
        s_draft = row->edit.draft;
        s_draft.live.city = s_monitors.shared.live.city;
        s_draft.saved_live.city = s_monitors.shared.saved_live.city;
        for (int i = 0; i < SETTING_COUNT; i++)
            if (settings_definitions[i].page == PAGE_SCREEN)
                s_draft.values[i] = s_monitors.shared.values[i];
        choices.size = row->edit.choices.size;
        choices.lights = row->edit.choices.lights;
        choices.permanent_trails = row->edit.choices.permanent_trails;
    }
    sync_scene_controls(choices);
    clear_preset_selection();
    initialize_search_targets();
}

static void set_page_heading(int page) {
    const WCHAR *name = category_for_page(page) == CATEGORY_GENERAL ? L"Settings" : page_label(page);
    SetWindowTextW(s_heading, campfire_detail() ? wallpaper_item(0).title : name);
}

static size_t monitor_row_index(const MonitorRow *rows, size_t count, const WCHAR *identity,
                                const WCHAR *device) {
    for (size_t i = 0; i < count; i++) {
        if (*identity && !_wcsicmp(rows[i].edit.profile.identity, identity)) return i;
        if (!*identity && *device && !_wcsicmp(rows[i].display.device, device)) return i;
    }
    return SIZE_MAX;
}

static void refresh_monitor_rows(BOOL preserve) {
    DesktopDisplays displays;
    MonitorProfiles profiles;
    if (!desktop_displays_read(&displays)) return;
    if (!monitor_profiles_read(s_ini, &profiles)) {
        desktop_displays_free(&displays);
        return;
    }
    MonitorRow *rows = calloc(displays.count + profiles.count + s_monitors.count, sizeof *rows);
    if (!rows) {
        desktop_displays_free(&displays);
        monitor_profiles_free(&profiles);
        return;
    }
    if (preserve) keep_current_draft();
    size_t count = 0, selected = SIZE_MAX;
    for (size_t i = 0; i < displays.count; i++) {
        DesktopDisplay *display = &displays.items[i];
        const MonitorProfile *profile = monitor_profile_find(&profiles, display->identity);
        size_t previous = monitor_row_index(s_monitors.rows, s_monitors.count, display->identity, display->device);
        MonitorRow *row = &rows[count++];
        if (preserve && previous < s_monitors.count) *row = s_monitors.rows[previous];
        else {
            if (profile) row->edit.profile = *profile;
            else row->edit.profile.enabled = -1;
            // Save all resets settings drafts, but map navigation stays local to the display.
            if (previous < s_monitors.count) row->map_view = s_monitors.rows[previous].map_view;
            wcscpy(row->edit.profile.identity, display->identity);
        }
        if (!row->edit.reassign) {
            row->saved_enabled = monitor_display_enabled(&profiles, display);
            if (row->edit.enabled_changed && row->edit.profile.enabled == row->saved_enabled)
                row->edit.enabled_changed = FALSE;
        }
        if (!row->edit.symbol_size_changed && !row->edit.reassign)
            row->saved_symbol_size = row->edit.profile.symbol_size = profile ? profile->symbol_size : 0;
        if (!row->edit.wallpaper_changed && !row->edit.reassign)
            row->saved_wallpaper = row->edit.profile.wallpaper_scene = profile ? profile->wallpaper_scene : 0;
        if (!row->edit.reassign) row->edit.profile.number = profile ? profile->number : 0;
        row->display = *display;
        row->connected = TRUE;
        wcscpy(row->edit.profile.name, display->name);
        if (previous < s_monitors.count && previous == s_monitors.selected) selected = i;
    }
    for (size_t i = 0; i < profiles.count; i++) {
        MonitorProfile *profile = &profiles.items[i];
        if (!monitor_profile_is_current(profile)) continue;
        if (monitor_row_index(rows, count, profile->identity, L"") < count) continue;
        size_t previous = monitor_row_index(s_monitors.rows, s_monitors.count, profile->identity, L"");
        MonitorRow *row = &rows[count++];
        if (preserve && previous < s_monitors.count) *row = s_monitors.rows[previous];
        else {
            row->edit.profile = *profile;
            if (previous < s_monitors.count) row->map_view = s_monitors.rows[previous].map_view;
        }
        wcscpy(row->display.name, profile->name[0] ? profile->name : L"Remembered display");
        row->connected = FALSE;
        if (!row->edit.enabled_changed) row->saved_enabled = profile->enabled == 1;
        if (!row->edit.symbol_size_changed)
            row->saved_symbol_size = row->edit.profile.symbol_size = profile->symbol_size;
        if (!row->edit.wallpaper_changed)
            row->saved_wallpaper = row->edit.profile.wallpaper_scene = profile->wallpaper_scene;
    }
    if (preserve) {
        for (size_t i = 0; i < s_monitors.count; i++) {
            MonitorRow *row = &s_monitors.rows[i];
            if (!row->edit.profile.identity[0] ||
                (i != s_monitors.selected && !row->edit.enabled_changed && !row->edit.symbol_size_changed && !row->edit.wallpaper_changed &&
                 !row->edit.reassign && !individual_changed(row))) continue;
            if (monitor_row_index(rows, count, row->edit.profile.identity, L"") < count) continue;
            rows[count] = *row;
            rows[count++].connected = FALSE;
        }
    }
    // Keep an unplugged target and its draft separate from the first connected screen.
    if (preserve && !s_monitors.share && selected == SIZE_MAX && s_monitors.selected < s_monitors.count) {
        const MonitorRow *previous = &s_monitors.rows[s_monitors.selected];
        selected = monitor_row_index(rows, count, previous->edit.profile.identity, previous->display.device);
    }
    free(s_monitors.rows);
    s_monitors.rows = rows;
    s_monitors.count = count;
    s_monitors.active_count = displays.count;
    s_monitors.target_lost = preserve && !s_monitors.share && selected >= displays.count;
    s_monitors.selected = selected == SIZE_MAX ? 0 : selected;
    s_monitors.page = min(s_monitors.page, (count - 1) / MONITOR_ROWS);
    s_monitors.available = displays.count > 1 || s_monitors.target_lost;
    if (!preserve) s_monitors.share = s_monitors.saved_share = profiles.shared;
    if (!preserve || s_monitors.shared_wallpaper == s_monitors.saved_shared_wallpaper)
        s_monitors.shared_wallpaper = s_monitors.saved_shared_wallpaper = profiles.wallpaper_scene;
    desktop_displays_free(&displays);
    monitor_profiles_free(&profiles);
    EnableWindow(s_nav[CATEGORY_MONITORS], s_monitors.available);
    if (s_monitors.tooltip) SendMessageW(s_monitors.tooltip, TTM_ACTIVATE, !s_monitors.available, 0);
    activate_scene_draft();
}

static BOOL monitor_drafts_changed(BOOL exclude_campfire) {
    SettingsDraft shared = s_monitors.shared;
    SettingsChoices choices = s_monitors.shared_choices;
    if (exclude_campfire) {
        // A per-display save also commits the shared city, but leaves all
        // other shared Campfire edits alone.
        shared.live.city = shared.saved_live.city;
        if (s_monitors.share) {
            shared.live = shared.saved_live;
            choices.size = shared.saved_choices.size;
            choices.lights = shared.saved_choices.lights;
            choices.permanent_trails = shared.saved_choices.permanent_trails;
            for (int i = 0; i < SETTING_COUNT; i++)
                if (settings_definitions[i].page != PAGE_SCREEN) shared.values[i] = (SettingValue){0};
        }
    }
    if (s_monitors.share != s_monitors.saved_share ||
        s_monitors.shared_wallpaper != s_monitors.saved_shared_wallpaper ||
        settings_draft_changed(&shared, choices)) return TRUE;
    for (size_t i = 0; i < s_monitors.count; i++) {
        const MonitorRow *row = &s_monitors.rows[i];
        if (row->edit.enabled_changed || row->edit.symbol_size_changed || row->edit.wallpaper_changed ||
            row->edit.reassign || ((!exclude_campfire || i != s_monitors.editing) && individual_changed(row)))
            return TRUE;
    }
    return FALSE;
}

static BOOL pending_edits(BOOL outside_editor) {
    BOOL camp = outside_editor && campfire_detail() && !s_monitors.custom_scene;
    if ((s_discover.new_world_pending && !(outside_editor && catalog_detail() &&
          discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_WORLD)) || monitor_drafts_changed(camp) ||
        checked(s_run_at_startup) != s_startup_enabled ||
        checked(s_screensaver_enabled) != s_screensaver_initial) return TRUE;
    if (!outside_editor || !catalog_detail()) return discover_drafts_changed(&s_discover.drafts);
    DiscoverDrafts others = s_discover.drafts;
    others.entries[s_discover.entry].loaded = FALSE;
    return discover_drafts_changed(&others);
}

static void update_global_save(void) {
    BOOL scoped = campfire_detail() || catalog_detail();
    BOOL visible = !scoped || (IsWindowEnabled(s_save) && pending_edits(TRUE));
    ShowWindow(s_save, visible ? SW_SHOWNA : SW_HIDE);
}

static void update_draft_status(const WCHAR *message) {
    if (!s_status) return;
    if (s_alchemy.save_draft) cancel_alchemy_start();
    keep_current_draft();
    BOOL dirty = pending_edits(FALSE);
    SetWindowTextW(s_status, message ? message : s_monitors.target_lost ? L"Choose a connected display" :
                   dirty ? L"Unsaved changes" : L"");
    EnableWindow(s_save, dirty);
    update_global_save();
    if (campfire_detail()) {
        schedule_preview();
        update_caption();
        update_scene_action();
    }
    if (s_current_category == CATEGORY_DISCOVER) {
        update_wallpaper_actions(s_discover.detail);
        if (catalog_detail()) update_caption();
    }
}

static void clear_preset_selection(void) {
    if (s_selected_preset < 0) return;
    HWND selected = s_preset_buttons[s_selected_preset];
    s_selected_preset = -1;
    InvalidateRect(selected, NULL, TRUE);
}

static int random_int(int lo, int hi);

static BOOL start_alchemy(const DesktopDisplay *display, BOOL save_draft) {
    if (s_alchemy.start) return TRUE;
    RECT bounds = display ? display->bounds : (RECT){0, 0, 640, 360};
    s_alchemy.start = legacy_visualizer_start(bounds.right - bounds.left, bounds.bottom - bounds.top);
    if (!s_alchemy.start || !SetTimer(s_window, ALCHEMY_START_TIMER, 50, NULL)) {
        cancel_alchemy_start();
        return FALSE;
    }
    s_alchemy.save_draft = save_draft;
    s_alchemy.shared = s_monitors.saved_share;
    if (display) wcscpy(s_alchemy.display_identity, display->identity);
    return TRUE;
}

static void reload_with_alchemy(LegacyVisualizer *visualizer) {
    if (visualizer && s_discover_actions.apply_alchemy) {
        s_discover_actions.apply_alchemy(visualizer);
    } else {
        legacy_visualizer_destroy(visualizer);
        if (s_reload) s_reload();
    }
}

static BOOL saving_alchemy(unsigned shared_wallpaper) {
    BOOL enabling_wallpaper = s_monitors.shared_choices.wallpaper && !s_monitors.shared.saved_choices.wallpaper;
    BOOL changed_sharing = s_monitors.share != s_monitors.saved_share;
    if (s_monitors.share && shared_wallpaper != ID_DISCOVER_LEGACY_ALCHEMY) return FALSE;
    if (s_monitors.share && (enabling_wallpaper || changed_sharing ||
        shared_wallpaper != s_monitors.saved_shared_wallpaper)) return TRUE;
    for (size_t i = 0; i < s_monitors.count; i++) {
        const MonitorRow *row = &s_monitors.rows[i];
        if (!s_monitors.share && row->edit.profile.wallpaper_scene != ID_DISCOVER_LEGACY_ALCHEMY)
            continue;
        if (row->edit.enabled_changed && row->edit.profile.enabled == 1) return TRUE;
        if (!s_monitors.share && (enabling_wallpaper || changed_sharing || row->edit.wallpaper_changed ||
            row->edit.reassign)) return TRUE;
    }
    return FALSE;
}

static void save_settings_with_alchemy(LegacyVisualizer *prepared) {
    HWND focus = GetFocus();
    int focused_index = focus ? GetDlgCtrlID(focus) - ID_VALUE_BASE : -1;
    if (focused_index >= 0 && focused_index < SETTING_COUNT && s_controls[focused_index].track
        && focus == s_controls[focused_index].value_hwnd)
        commit_value_edit(focused_index);
    update_effect_dependencies();
    keep_current_draft();
    unsigned shared_wallpaper = s_monitors.shared_wallpaper;
    if (!prepared && saving_alchemy(shared_wallpaper)) {
        const DesktopDisplay *display = s_monitors.selected < s_monitors.active_count
            ? &s_monitors.rows[s_monitors.selected].display : NULL;
        if (start_alchemy(display, TRUE)) {
            EnableWindow(s_save, FALSE);
            SetWindowTextW(s_status, L"Starting Windows Alchemy\x2026");
        } else {
            update_draft_status(L"Windows Alchemy could not start.");
        }
        return;
    }
    MonitorSettingsDraft *edits = s_monitors.count ? calloc(s_monitors.count, sizeof *edits) : NULL;
    size_t count = 0;
    for (size_t i = 0; edits && i < s_monitors.count; i++) {
        MonitorRow *row = &s_monitors.rows[i];
        BOOL changed = individual_changed(row);
        if (!row->edit.enabled_changed && !row->edit.symbol_size_changed && !row->edit.wallpaper_changed &&
            !row->edit.reassign && !changed)
            continue;
        MonitorSettingsDraft *edit = &edits[count++];
        *edit = row->edit;
        edit->scene_changed = changed;
    }
    BOOL saved = (!s_monitors.count || edits) &&
        settings_save_monitor_drafts(s_ini, &s_monitors.shared, s_monitors.shared_choices, edits, count,
            s_monitors.share == s_monitors.saved_share ? -1 : s_monitors.share,
            shared_wallpaper == s_monitors.saved_shared_wallpaper ? -1 : (int)shared_wallpaper,
            NULL, &s_discover.drafts);
    free(edits);
    if (!saved) {
        legacy_visualizer_destroy(prepared);
        MessageBoxW(s_window, L"Could not save settings.ini. Your latest changes are still open in Settings.",
                    L"AsciiWall settings", MB_OK | MB_ICONERROR);
        return;
    }
    BOOL startup_saved = TRUE;
    BOOL startup_enabled = checked(s_run_at_startup);
    if (startup_enabled != s_startup_enabled) {
        startup_saved = s_set_startup && s_set_startup(startup_enabled);
        if (startup_saved) s_startup_enabled = startup_enabled;
        else SendMessageW(s_run_at_startup, BM_SETCHECK, s_startup_enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    BOOL screensaver_enabled =
        SendMessageW(s_screensaver_enabled, BM_GETCHECK, 0, 0) == BST_CHECKED;
    BOOL screensaver_saved = TRUE;
    if (screensaver_enabled != s_screensaver_initial) {
        screensaver_saved = s_set_screensaver && s_set_screensaver(screensaver_enabled);
        if (screensaver_saved) s_screensaver_initial = screensaver_enabled;
    }
    if (s_discover.new_world_pending) {
        discover_new_world();
        s_discover.new_world_pending = FALSE;
    }
    reload_with_alchemy(prepared);
    BOOL was_auto_update = s_draft.saved_choices.automatic_updates;
    read_settings_draft();
    settings_remember_draft(&s_draft, draft_choices());
    s_monitors.shared = s_draft;
    s_monitors.shared_choices = draft_choices();
    refresh_monitor_rows(FALSE);
    s_discover.drafts = (DiscoverDrafts){0};
    show_monitor_controls(s_current_page == PAGE_MONITORS && s_current_category != CATEGORY_SEARCH);
    if (s_current_category == CATEGORY_SEARCH) update_search_results();
    else if (s_current_category == CATEGORY_DISCOVER) {
        if (s_discover.detail) {
            configure_discover_options();
            refresh_discover_variant();
        }
        show_discover_controls(TRUE);
    }
    else if (s_current_category == CATEGORY_PRESETS) {
        set_page_heading(PAGE_PRESETS);
        show_page_hint(page_hint(PAGE_PRESETS));
    } else refresh_scene_page();
    if (was_auto_update && !s_draft.saved_choices.automatic_updates && !s_manual_update) store_update_cancel(s_window);
    update_library_header();
    if (catalog_detail()) arrange_window(PAGE_DISCOVER);
    update_draft_status(startup_saved && screensaver_saved ? L"Saved" : NULL);
    if (!startup_saved || !screensaver_saved) {
        const WCHAR *message = !startup_saved && !screensaver_saved
            ? L"Settings were saved, but the Windows startup and screensaver options could not both be updated."
            : (!startup_saved
                ? L"Settings were saved, but Windows startup could not be changed. "
                  L"Check AsciiWall in Windows Settings > Apps > Startup. Your organization may manage this option."
                : L"Settings were saved, but the Windows screensaver option could not be updated.");
        MessageBoxW(s_window, message, L"AsciiWall settings", MB_OK | MB_ICONERROR);
    }
}

static void save_settings(void) {
    if (s_alchemy.start) {
        if (s_alchemy.save_draft) return;
        cancel_alchemy_start();
        show_discover_controls(s_current_page == PAGE_DISCOVER);
    }
    save_settings_with_alchemy(NULL);
}

static void apply_defaults(void) {
    for (int i = 0; i < SETTING_COUNT; i++)
        if (settings_definitions[i].page != PAGE_SCREEN && settings_definitions[i].page != PAGE_LOOK
            && setting_available(i))
            reset_control_value(i);

    static const struct {
        double snow_density, snow_speed, fire_power, tree_light_count;
        double mouse_fire_power, mouse_snow_radius, mouse_snow_pull;
        double mouse_snow_limit, tree_shake_power;
        int wind_min_tenths, wind_max_tenths;
    } presets[] = {
        {0.8, 0.9, 1.0, 4, 1.0, 7, 1.0, 36, 1.0, 10, 25},
        {1.1, 1.1, 1.35, 3, 1.4, 8, 1.3, 45, 1.4, 25, 45},
        {1.4, 1.3, 2.5, 2, 1.8, 9, 1.6, 54, 1.8, 40, 65}
    };
    const int size = selected_scene_size();
    const int preset_index = size - 1;
    const double values[] = {
        presets[preset_index].snow_density,
        presets[preset_index].snow_speed,
        presets[preset_index].fire_power,
        presets[preset_index].tree_light_count,
        presets[preset_index].mouse_fire_power,
        presets[preset_index].mouse_snow_radius,
        presets[preset_index].mouse_snow_pull,
        presets[preset_index].mouse_snow_limit,
        presets[preset_index].tree_shake_power
    };
    static const WCHAR *keys[] = {
        L"snow_density", L"snow_speed", L"fire_power", L"tree_light_count",
        L"mouse_fire_power", L"mouse_snow_radius", L"mouse_snow_pull",
        L"mouse_snow_limit", L"tree_shake_power"
    };
    for (int i = 0; i < ARRAYSIZE(keys); i++) {
        int index = setting_index(keys[i]);
        if (index >= 0 && setting_available(index)) set_control_value(index, values[i]);
    }
    if (draft_season() != SEASON_WINTER)
        set_control_value(setting_index(L"rain_density"), presets[preset_index].snow_density);
    int wind_sign = rand() % 2 ? 1 : -1;
    double wind = wind_sign * random_int(presets[preset_index].wind_min_tenths,
                                          presets[preset_index].wind_max_tenths) / 10.0;
    int wind_index = setting_index(L"wind");
    if (wind_index >= 0) set_control_value(wind_index, wind);

    SendMessageW(s_tree_lights, BM_SETCHECK, draft_season() == SEASON_WINTER ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_ground_trace_permanent, BM_SETCHECK, BST_UNCHECKED, 0);
    apply_composition();
    update_effect_dependencies();
}

static void apply_fps_defaults(void) {
    for (int i = 0; i < SETTING_COUNT; i++)
        if (settings_definitions[i].page == PAGE_SCREEN)
            reset_control_value(i);
}

typedef struct { const WCHAR *key; double value; } PresetValue;

static void apply_values(const PresetValue *values) {
    if (!values) return;
    for (; values->key; values++) {
        int index = setting_index(values->key);
        if (index >= 0) set_control_value(index, values->value);
    }
}

static const PresetValue s_crescent[] = {
    {L"moon_phase", 1}, {L"moon_size", 5}, {L"cloud_coverage", 0.2}, {L"cloud_speed", 1}, {L"shooting_stars", 1}, {0}
};
static const PresetValue s_cloudbanks[] = {
    {L"moon_phase", 3}, {L"cloud_coverage", 0.8}, {L"cloud_speed", 5}, {0}
};
static const PresetValue s_slow_stars[] = {
    {L"stars_density", 1.45}, {L"stars_speed", 0.5}, {0}
};
static const PresetValue s_sparse_stars[] = {
    {L"stars_density", 0.55}, {0}
};
static const PresetValue s_light_snow[] = {
    {L"snow_density", 0.35}, {L"snow_speed", 0.55}, {L"snow_drift", 0.45}, {0}
};
static const PresetValue s_heavy_snow[] = {
    {L"snow_density", 2.6}, {L"snow_speed", 1.7}, {L"snow_drift", 1.8}, {0}
};
static const PresetValue s_small_fire[] = {
    {L"fire_power", 0.65}, {L"fire_speed", 0.75}, {0}
};
static const PresetValue s_bright_fire[] = {
    {L"fire_power", 1.75}, {L"fire_speed", 1.65}, {L"wind", 3.5}, {0}
};
static const PresetValue s_unlit_trees[] = {
    {L"tree_snow", 0.23}, {0}
};
static const PresetValue s_snowy_trees[] = {
    {L"tree_snow", 0.48}, {L"tree_light_count", 6}, {L"tree_light_interval", 1.0}, {0}
};
static const PresetValue s_open_sky[] = {{L"cloud_coverage", 0}, {0}};
static const PresetValue s_light_clouds[] = {{L"cloud_coverage", 0.3}, {L"cloud_size", 1}, {L"cloud_speed", 1}, {0}};
static const PresetValue s_overcast[] = {{L"cloud_coverage", 0.8}, {L"cloud_size", 3}, {L"cloud_speed", 3}, {0}};
static const PresetValue s_light_rain[] = {{L"rain_density", 0.4}, {0}};
static const PresetValue s_heavy_rain[] = {{L"rain_density", 2.4}, {0}};

enum { SECTION_SKY, SECTION_STARS, SECTION_SNOW, SECTION_RAIN, SECTION_FIRE, SECTION_TREES };
static const struct {
    int page;
    const WCHAR *names[3];
    const PresetValue *values[3];
} s_section_presets[] = {
    [SECTION_SKY] = {PAGE_SKY, {L"Open sky", L"Light clouds", L"Cloud banks"}, {s_open_sky, s_light_clouds, s_overcast}},
    [SECTION_STARS] = {PAGE_STARS, {L"Classic stars", L"Slow twinkle", L"Sparse stars"}, {NULL, s_slow_stars, s_sparse_stars}},
    [SECTION_SNOW] = {PAGE_WEATHER, {L"Classic snow", L"Light snow", L"Heavy snow"}, {NULL, s_light_snow, s_heavy_snow}},
    [SECTION_RAIN] = {PAGE_WEATHER, {L"Steady rain", L"Light rain", L"Heavy rain"}, {NULL, s_light_rain, s_heavy_rain}},
    [SECTION_FIRE] = {PAGE_FIRE, {L"Classic fire", L"Low fire", L"Bright fire"}, {NULL, s_small_fire, s_bright_fire}},
    [SECTION_TREES] = {PAGE_TREES, {L"Classic lights", L"Unlit trees", L"Snowy lanterns"}, {NULL, NULL, s_snowy_trees}},
};

static int section_preset_index(int page) {
    if (page == PAGE_WEATHER) return draft_season() == SEASON_WINTER ? SECTION_SNOW : SECTION_RAIN;
    if (page == PAGE_TREES && draft_season() != SEASON_WINTER) return -1;
    for (int i = 0; i < ARRAYSIZE(s_section_presets); i++)
        if (s_section_presets[i].page == page) return i;
    return -1;
}

static void configure_section_presets(int page) {
    int index = section_preset_index(page);
    int visible = index >= 0 ? SW_SHOW : SW_HIDE;
    ShowWindow(s_section_preset, visible);
    ShowWindow(s_section_apply, visible);
    if (index < 0) return;
    SendMessageW(s_section_preset, CB_RESETCONTENT, 0, 0);
    SendMessageW(s_section_preset, CB_ADDSTRING, 0, (LPARAM)L"Choose a preset…");
    for (int i = 0; i < ARRAYSIZE(s_section_presets[index].names); i++)
        SendMessageW(s_section_preset, CB_ADDSTRING, 0, (LPARAM)s_section_presets[index].names[i]);
    SendMessageW(s_section_preset, CB_SETCURSEL, 0, 0);
    EnableWindow(s_section_apply, FALSE);
}

static void apply_composition(void) {
    static const PresetValue sizes[][6] = {
        { {L"fire_width", 1.00}, {L"tree_count", 10}, {L"tree_min_scale", 0.60}, {L"tree_max_scale", 1.50}, {0} },
        { {L"fire_width", 1.25}, {L"tree_count", 8}, {L"tree_min_scale", 0.90}, {L"tree_max_scale", 2.10}, {0} },
        { {L"fire_width", 1.55}, {L"tree_count", 6}, {L"tree_min_scale", 2.50}, {L"tree_max_scale", 3.80}, {0} },
    };
    apply_values(sizes[selected_scene_size() - 1]);
}

static BOOL composition_value(const SettingDefinition *control) {
    return !wcscmp(control->key, L"fire_width") || !wcscmp(control->key, L"tree_count")
        || !wcscmp(control->key, L"tree_min_scale") || !wcscmp(control->key, L"tree_max_scale");
}

static void reset_page_values(int page, BOOL preserve_composition) {
    for (int i = 0; i < SETTING_COUNT; i++) {
        const SettingDefinition *definition = &settings_definitions[i];
        if (definition->page == page && setting_available(i)
            && !(preserve_composition && (composition_value(definition) || !wcscmp(definition->key, L"wind"))))
            reset_control_value(i);
    }
    if (page == PAGE_TREES)
        SendMessageW(s_tree_lights, BM_SETCHECK, draft_season() == SEASON_WINTER ? BST_CHECKED : BST_UNCHECKED, 0);
    if (page == PAGE_INTERACTION) SendMessageW(s_ground_trace_permanent, BM_SETCHECK, BST_UNCHECKED, 0);
}

static void apply_section_preset(int section, int preset) {
    int page = s_section_presets[section].page;
    if (page == PAGE_SKY) {
        apply_values(s_section_presets[section].values[preset]);
    } else {
        if (page == PAGE_TREES) {
            if (preset == 0) {
                reset_control_value(setting_index(L"tree_light_count"));
                reset_control_value(setting_index(L"tree_light_interval"));
            }
            SendMessageW(s_tree_lights, BM_SETCHECK, preset == 1 ? BST_UNCHECKED : BST_CHECKED, 0);
        } else {
            reset_page_values(page, TRUE);
        }
        const PresetValue *values = s_section_presets[section].values[preset];
        for (; values && values->key; values++) {
            int index = setting_index(values->key);
            if (index >= 0 && setting_available(index) && wcscmp(values->key, L"wind"))
                set_control_value(index, values->value);
        }
        if (page == PAGE_WEATHER)
            set_control_value(SETTING_WEATHER, section == SECTION_SNOW ? WEATHER_SNOW : WEATHER_RAIN);
    }
    refresh_scene_page();
    update_effect_dependencies();
}

static const PresetValue s_quiet_ground[] = {{L"glow_power", 0.65}, {L"coal_rate", 0.18}, {0}};
static const PresetValue s_winter_sunset[] = {{L"cloud_coverage", 0.3}, {L"tree_snow", 0.28}, {0}};
static const PresetValue s_spring_shower[] = {
    {L"rain_density", 1.4}, {L"wind", 4}, {L"cloud_coverage", 0.8},
    {L"fire_power", 1.2}, {L"fire_speed", 1.5}, {0}
};
static const PresetValue s_spring_afternoon[] = {{L"cloud_coverage", 0.2}, {L"fire_power", 0.7}, {0}};
static const PresetValue s_summer_day[] = {{L"cloud_coverage", 0.1}, {L"fire_power", 0.8}, {0}};
static const PresetValue s_summer_rain[] = {
    {L"rain_density", 1.8}, {L"cloud_coverage", 0.8}, {L"wind", 3.5}, {L"fire_power", 1.3}, {0}
};
static const PresetValue s_autumn_glow[] = {
    {L"cloud_coverage", 0.2}, {L"wind", 1.5}, {L"fire_power", 1.2}, {0}
};
static const PresetValue s_autumn_drizzle[] = {
    {L"rain_density", 0.4}, {L"cloud_coverage", 0.7}, {L"wind", 2}, {0}
};

static const struct {
    const WCHAR *name, *description;
    int season, weather, time, style;
    BOOL lights;
    const PresetValue *values[6];
} s_scene_presets[PRESET_COUNT] = {
    [PRESET_CLASSIC] = {L"Classic Campfire", L"Soft snow at night", SEASON_WINTER, WEATHER_SNOW, TIME_NIGHT, 0, TRUE},
    [PRESET_QUIET_NIGHT] = {L"Quiet Night", L"Crescent moon and light snow", SEASON_WINTER, WEATHER_SNOW, TIME_NIGHT, 1, FALSE,
        {s_crescent, s_slow_stars, s_light_snow, s_small_fire, s_unlit_trees, s_quiet_ground}},
    [PRESET_SNOWSTORM] = {L"Snowstorm", L"Heavy snow and a bright fire", SEASON_WINTER, WEATHER_SNOW, TIME_NIGHT, 2, TRUE,
        {s_cloudbanks, s_sparse_stars, s_heavy_snow, s_bright_fire, s_snowy_trees}},
    [PRESET_WINTER_SUNSET] = {L"Winter Sunset", L"Clear sky and snowy evergreens", SEASON_WINTER, WEATHER_CLEAR, TIME_SUNSET, 2, FALSE, {s_winter_sunset}},
    [PRESET_SPRING_SHOWER] = {L"Spring Shower", L"Daylight rain and wildflowers", SEASON_SPRING, WEATHER_RAIN, TIME_DAY, 3, FALSE, {s_spring_shower}},
    [PRESET_SPRING_AFTERNOON] = {L"Spring Afternoon", L"Clear day among wildflowers", SEASON_SPRING, WEATHER_CLEAR, TIME_DAY, 3, FALSE, {s_spring_afternoon}},
    [PRESET_SUMMER_DAY] = {L"Summer Day", L"Sunlight and dense green leaves", SEASON_SUMMER, WEATHER_CLEAR, TIME_DAY, 4, FALSE, {s_summer_day}},
    [PRESET_SUMMER_RAIN] = {L"Summer Rain", L"Warm forest in a steady shower", SEASON_SUMMER, WEATHER_RAIN, TIME_DAY, 4, FALSE, {s_summer_rain}},
    [PRESET_AUTUMN_GLOW] = {L"Autumn Glow", L"Clear sunset and drifting leaves", SEASON_AUTUMN, WEATHER_CLEAR, TIME_SUNSET, 5, FALSE, {s_autumn_glow}},
    [PRESET_AUTUMN_DRIZZLE] = {L"Autumn Drizzle", L"Light rain at sunset", SEASON_AUTUMN, WEATHER_RAIN, TIME_SUNSET, 5, FALSE, {s_autumn_drizzle}},
};

static const WCHAR *preset_name(int index) { return s_scene_presets[index].name; }

static void apply_scene_preset(int preset) {
    set_control_value(SETTING_SEASON, s_scene_presets[preset].season);
    set_control_value(SETTING_WEATHER, s_scene_presets[preset].weather);
    set_control_value(setting_index(L"time_of_day"), s_scene_presets[preset].time);
    const int pages[] = {PAGE_SKY, PAGE_STARS, PAGE_WEATHER, PAGE_FIRE, PAGE_TREES, PAGE_GROUND};
    for (int i = 0; i < ARRAYSIZE(pages); i++) {
        if (pages[i] == PAGE_WEATHER && s_scene_presets[preset].weather == WEATHER_CLEAR) continue;
        reset_page_values(pages[i], TRUE);
    }
    reset_control_value(setting_index(L"wind"));
    for (int i = 0; i < ARRAYSIZE(s_scene_presets[preset].values); i++)
        apply_values(s_scene_presets[preset].values[i]);
    SendMessageW(s_tree_lights, BM_SETCHECK, s_scene_presets[preset].lights ? BST_CHECKED : BST_UNCHECKED, 0);
    refresh_scene_page();
    update_effect_dependencies();
    clear_preset_selection();
    s_selected_preset = preset;
    InvalidateRect(s_preset_buttons[preset], NULL, TRUE);
    update_draft_status(NULL);
}

static const WCHAR s_preset_extension[] = L".awpreset";
static BOOL preset_directory(WCHAR *path) {
    static const WCHAR folder[] = L"\\Presets";
    if (!settings_file_directory(s_ini, path) || wcslen(path) + ARRAYSIZE(folder) > MAX_PATH)
        return FALSE;
    wcscat(path, folder);
    return TRUE;
}

static void reload_custom_presets(void) {
    SendMessageW(s_custom_presets, CB_RESETCONTENT, 0, 0);
    WCHAR path[MAX_PATH], pattern[MAX_PATH];
    if (preset_directory(path) &&
        swprintf(pattern, ARRAYSIZE(pattern), L"%ls\\*%ls", path, s_preset_extension) > 0) {
        WIN32_FIND_DATAW item;
        HANDLE files = FindFirstFileW(pattern, &item);
        if (files != INVALID_HANDLE_VALUE) {
            do {
                size_t length = wcslen(item.cFileName);
                size_t extension = ARRAYSIZE(s_preset_extension) - 1;
                if (!(item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && length > extension
                    && !_wcsicmp(item.cFileName + length - extension, s_preset_extension)) {
                    item.cFileName[length - extension] = 0;
                    SendMessageW(s_custom_presets, CB_ADDSTRING, 0, (LPARAM)item.cFileName);
                }
            } while (FindNextFileW(files, &item));
            FindClose(files);
        }
    }
    BOOL any = SendMessageW(s_custom_presets, CB_GETCOUNT, 0, 0) > 0;
    if (!any) SendMessageW(s_custom_presets, CB_ADDSTRING, 0, (LPARAM)L"No saved presets");
    SendMessageW(s_custom_presets, CB_SETCURSEL, 0, 0);
    EnableWindow(s_custom_presets, any);
    EnableWindow(s_custom_load, any);
}

static void apply_preset_draft(const PresetDraft *draft) {
    if (draft->size) {
        SendMessageW(s_size_combo, CB_SETCURSEL, draft->size - 1, 0);
        apply_composition();
    }
    for (int i = 0; i < SETTING_COUNT; i++)
        if (draft->has_value[i]) set_control_value(i, draft->values[i]);
    normalize_tree_range();
    if (draft_season() != SEASON_WINTER)
        SendMessageW(s_tree_lights, BM_SETCHECK, BST_UNCHECKED, 0);
    else if (draft->lights >= 0)
        SendMessageW(s_tree_lights, BM_SETCHECK, draft->lights ? BST_CHECKED : BST_UNCHECKED, 0);
    if (draft->permanent >= 0)
        SendMessageW(s_ground_trace_permanent, BM_SETCHECK, draft->permanent ? BST_CHECKED : BST_UNCHECKED, 0);
    refresh_scene_page();
    update_effect_dependencies();
    clear_preset_selection();
    update_draft_status(NULL);
}

static void load_preset_file(const WCHAR *path) {
    PresetDraft draft;
    if (!settings_preset_read(path, &draft)) {
        MessageBoxW(s_window, L"This file is not a valid AsciiWall preset.", L"Open preset", MB_OK | MB_ICONWARNING);
        return;
    }
    int season = draft.has_value[SETTING_SEASON] ? (int)draft.values[SETTING_SEASON] : draft_season();
    int weather = draft.has_value[SETTING_WEATHER]
        ? (int)draft.values[SETTING_WEATHER] : (int)s_draft.values[SETTING_WEATHER].draft;
    int adjusted = settings_season_weather(season, weather);
    int time_index = setting_index(L"time_of_day");
    double time = draft.has_value[time_index] ? draft.values[time_index] : draft_value(L"time_of_day");
    WCHAR message[512] = L"This preset updates your draft.";
    for (int page = 0; page < PAGE_COUNT; page++) {
        if (!(draft.pages & (1U << page))) continue;
        if (page == PAGE_STARS && time != TIME_NIGHT) continue;
        if (page == PAGE_WEATHER) {
            BOOL snow = draft.has_value[setting_index(L"snow_density")] ||
                draft.has_value[setting_index(L"snow_speed")] || draft.has_value[setting_index(L"snow_drift")];
            BOOL rain = draft.has_value[setting_index(L"rain_density")];
            if (season == SEASON_WINTER && snow) wcscat(message, L"\r\n• Snow");
            if (season != SEASON_WINTER && rain) wcscat(message, L"\r\n• Rain");
            continue;
        }
        wcscat(message, L"\r\n• ");
        wcscat(message, page == PAGE_TREES && season != SEASON_WINTER ? L"Trees" : s_pages[page]);
    }
    if (draft.version == 1)
        wcscat(message, L"\r\n\r\nYour season, weather, and time of day will stay as selected.");
    else if (adjusted != weather)
        wcscat(message, adjusted == WEATHER_SNOW ? L"\r\n\r\nWinter uses Snow for precipitation."
                                                : L"\r\n\r\nThis season uses Rain for precipitation.");
    wcscat(message, L"\r\n\r\nSaved tuning takes effect when its scene effects are active.");
    wcscat(message, L"\r\n\r\nUse these values in your draft?");
    if (MessageBoxW(s_window, message, L"Preview preset", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES)
        apply_preset_draft(&draft);
}

static void browse_preset_file(BOOL saving) {
    WCHAR path[MAX_PATH] = L"", directory[MAX_PATH] = L"";
    BOOL has_directory = preset_directory(directory);
    if (has_directory && saving) CreateDirectoryW(directory, NULL);
    DWORD attrs = has_directory ? GetFileAttributesW(directory) : INVALID_FILE_ATTRIBUTES;
    OPENFILENAMEW dialog = {
        .lStructSize = sizeof dialog,
        .hwndOwner = s_window,
        .lpstrFilter = L"AsciiWall presets (*.awpreset)\0*.awpreset\0",
        .lpstrFile = path,
        .nMaxFile = ARRAYSIZE(path),
        .lpstrInitialDir = attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) ? directory : NULL,
        .lpstrTitle = saving ? L"Save a copy of this preset" : L"Open an AsciiWall preset",
        .Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                 (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST),
        .lpstrDefExt = s_preset_extension + 1,
    };
    if (saving) {
        if (!GetSaveFileNameW(&dialog)) return;
        if (!settings_preset_write(path, &s_draft, draft_choices())) {
            MessageBoxW(s_window, L"Could not save the preset.", L"Save preset", MB_OK | MB_ICONERROR);
            return;
        }
        reload_custom_presets();
        show_page_hint(L"Preset saved. Use Open file to load a shared preset.");
    } else if (GetOpenFileNameW(&dialog)) {
        load_preset_file(path);
    }
}

static void use_custom_preset(void) {
    int selection = (int)SendMessageW(s_custom_presets, CB_GETCURSEL, 0, 0);
    if (selection < 0 || !IsWindowEnabled(s_custom_presets)) return;
    WCHAR name[MAX_PATH], directory[MAX_PATH], path[MAX_PATH];
    if (SendMessageW(s_custom_presets, CB_GETLBTEXTLEN, selection, 0) >= ARRAYSIZE(name) ||
        SendMessageW(s_custom_presets, CB_GETLBTEXT, selection, (LPARAM)name) < 0 ||
        !preset_directory(directory) ||
        swprintf(path, ARRAYSIZE(path), L"%ls\\%ls%ls", directory, name, s_preset_extension) < 0)
        return;
    load_preset_file(path);
}

static int random_int(int lo, int hi) {
    return lo + rand() % (hi - lo + 1);
}

static void randomize_settings(void) {
    static const struct { const WCHAR *key; double lo, hi; } ranges[] = {
        {L"stars_density", 0.3, 2.2}, {L"stars_speed", 0.5, 2.5},
        {L"stars_variety", 0.35, 1}, {L"snow_density", 0.3, 2.0},
        {L"snow_speed", 0.5, 2.5}, {L"snow_drift", 0.4, 1.8},
        {L"rain_density", 0.3, 2.0},
        {L"wind", -8, 8}, {L"fire_power", 0.6, 2.4},
        {L"fire_speed", 0.5, 3.0}, {L"fire_width", 0.6, 2.2},
        {L"tree_count", 4, 14}, {L"tree_jitter", 0.08, 0.4},
        {L"tree_min_scale", 0.5, 1.1}, {L"tree_max_scale", 1.3, 2.8},
        {L"tree_snow", 0, 0.4},
        {L"ground_trace_seconds", 5, 20},
        {L"mouse_fire_power", 0.4, 2.2},
        {L"mouse_snow_radius", 3, 10}, {L"mouse_snow_pull", 0.5, 2},
        {L"mouse_snow_limit", 12, 48}, {L"tree_shake_power", 0.4, 2.2},
        {L"tree_light_interval", 0.75, 4},
        {L"coal_rate", 0.1, 0.8}, {L"glow_power", 0.4, 1.8}
    };
    for (int i = 0; i < ARRAYSIZE(ranges); i++) {
        int index = setting_index(ranges[i].key);
        if (!setting_available(index)) continue;
        double v = ranges[i].lo + (double)rand() / RAND_MAX * (ranges[i].hi - ranges[i].lo);
        set_control_value(index, v);
    }
    if (draft_season() == SEASON_WINTER) {
        int tree_count = (int)draft_value(L"tree_count");
        set_control_value(setting_index(L"tree_light_count"), random_int(0, min(tree_count, 10)));
        SendMessageW(s_tree_lights, BM_SETCHECK, rand() % 5 == 0 ? BST_UNCHECKED : BST_CHECKED, 0);
    }
    update_effect_dependencies();
}

typedef struct {
    HWND window;
    int x, y, width, height, font;
} ChildLayout;

static ChildLayout s_children[4 * SETTING_COUNT + 133 + 2 * MONITOR_ROWS +
                             4 * DISCOVER_MAX_OPTIONS + LIBRARY_SIZE + 32];
static int s_child_count;

static BOOL create_child(HWND parent, HWND *out, DWORD exstyle, const WCHAR *klass,
                         const WCHAR *text, DWORD style, int x, int y, int w, int h, int id) {
    if (s_child_count >= ARRAYSIZE(s_children)) return FALSE;
    // Initial coordinates are relative to the scrolling page. Reflow positions visible controls.
    if (parent == s_content && w) {
        x -= 166;
        y -= 57;
    }
    *out = CreateWindowExW(exstyle, klass, text, style, px(x), px(y), px(w), px(h),
                           parent, (HMENU)(INT_PTR)id, s_instance, NULL);
    if (!*out) return FALSE;
    if ((parent == s_content || id == ID_SEARCH_EDIT) && (style & WS_TABSTOP) &&
        !SetWindowSubclass(*out, content_control_proc, 2, !wcscmp(klass, WC_COMBOBOXW))) {
        DestroyWindow(*out);
        return FALSE;
    }
    s_children[s_child_count++] = (ChildLayout){ *out, x, y, w, h, FONT_BODY };
    SendMessageW(*out, WM_SETFONT, (WPARAM)s_fonts[FONT_BODY], FALSE);
    if (!wcscmp(klass, L"EDIT")) SendMessageW(*out, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(px(4), px(4)));
    return TRUE;
}

static BOOL create_accessible_label(HWND parent, HWND *label, const WCHAR *name) {
    return create_child(parent, label, 0, L"STATIC", name, WS_CHILD | SS_LEFT, 0, 0, 0, 0, -1);
}

static BOOL create_value_controls(HWND parent, int page) {
    static const struct {
        const WCHAR *key, *labels[4];
    } choices[] = {
        {L"moon_phase", {L"Off", L"Crescent", L"Half", L"Full"}},
        {L"cloud_size", {L"Mixed", L"Small", L"Medium", L"Large"}},
        {L"season", {[SEASON_WINTER] = L"Winter", [SEASON_SPRING] = L"Spring",
                     [SEASON_SUMMER] = L"Summer", [SEASON_AUTUMN] = L"Autumn"}},
        {L"time_of_day", {[TIME_NIGHT] = L"Night", [TIME_DAY] = L"Day", [TIME_SUNSET] = L"Sunset"}}
    };
    int first_child = s_child_count;
    HWND previous = page == PAGE_SCREEN ? s_fps_defaults : s_ground_trace_permanent;
    for (int i = 0; i < SETTING_COUNT; i++) {
        SettingControl *c = &s_controls[i];
        const SettingDefinition *definition = &settings_definitions[i];
        if (definition->page != page || c->value_hwnd) continue;
        const int y = 158;
        HWND value_label = NULL;
        const WCHAR *label = setting_label(definition);
        if (!create_child(parent, &c->label_hwnd, 0, L"STATIC", label,
                          WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 190, y, 242, 25, 0))
            goto failed;
        const WCHAR *const *labels = NULL;
        for (int j = 0; j < ARRAYSIZE(choices); j++)
            if (!wcscmp(definition->key, choices[j].key)) labels = choices[j].labels;
        if (labels || i == SETTING_WEATHER) {
            if (!create_child(parent, &c->value_hwnd, 0, WC_COMBOBOXW, L"",
                    WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST, 433, y, 321, 120, ID_VALUE_BASE + i))
                goto failed;
            for (int j = 0; labels && j <= control_steps(definition); j++)
                if (SendMessageW(c->value_hwnd, CB_ADDSTRING, 0, (LPARAM)labels[j]) < 0) goto failed;
        } else {
            if (!create_child(parent, &c->track, 0, TRACKBAR_CLASSW, label,
                    WS_CHILD | WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, 433, y, 229, 25, ID_TRACK_BASE + i) ||
                !create_accessible_label(parent, &value_label, label) ||
                !create_child(parent, &c->value_hwnd, 0, L"EDIT", L"",
                    WS_CHILD | WS_TABSTOP | WS_BORDER | ES_CENTER | ES_AUTOHSCROLL,
                    680, y, 74, 24, ID_VALUE_BASE + i) ||
                !SetWindowSubclass(c->value_hwnd, value_edit_proc, 1, (DWORD_PTR)i))
                goto failed;
            int steps = control_steps(definition);
            SendMessageW(c->track, TBM_SETRANGE, TRUE, MAKELONG(0, steps));
            SendMessageW(c->track, TBM_SETPAGESIZE, 0, max(1, steps / 10));
            SendMessageW(c->value_hwnd, EM_SETLIMITTEXT, 31, 0);
        }
        c->input_label = value_label;
        sync_control_value(i);
        SetWindowPos(c->label_hwnd, previous, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        if (c->track)
            SetWindowPos(c->track, c->label_hwnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        if (value_label)
            SetWindowPos(value_label, c->track, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetWindowPos(c->value_hwnd, value_label ? value_label : c->label_hwnd, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        previous = c->value_hwnd;
    }
    if (page == PAGE_SCREEN && previous != s_fps_defaults) {
        UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
        SetWindowPos(s_monitors.single_size_label, previous, 0,0,0,0,flags);
        SetWindowPos(s_monitors.single_size, s_monitors.single_size_label, 0,0,0,0,flags);
    }
    return TRUE;
failed:
    for (int i = first_child; i < s_child_count; i++) DestroyWindow(s_children[i].window);
    s_child_count = first_child;
    for (int i = 0; i < SETTING_COUNT; i++)
        if (settings_definitions[i].page == page)
            s_controls[i].label_hwnd = s_controls[i].track = s_controls[i].value_hwnd = NULL;
    return FALSE;
}

static void update_interaction_label(void) {
    int index = setting_index(L"tree_shake_power");
    SettingControl *c = &s_controls[index];
    if (!c->value_hwnd) return;
    const WCHAR *label = setting_label(&settings_definitions[index]);
    set_live_text(c->label_hwnd, label);
    set_live_text(c->track, label);
    set_live_text(c->input_label, label);
}

static void build_store_version(HWND h) {
    if (!store_update_supported() ||
        !create_child(h, &s_store_version, 0, L"BUTTON",
                      L"v" WIDEN_LITERAL(ASCIIWALL_VERSION) L". Check for updates",
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 167, 15, 103, 34, ID_STORE_CHECK)) return;

    s_store_tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
                                    WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                                    CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                                    h, NULL, s_instance, NULL);
    if (s_store_tooltip) {
        TOOLINFOW tool = { .cbSize = sizeof tool, .uFlags = TTF_IDISHWND | TTF_SUBCLASS,
                          .hwnd = h, .uId = (UINT_PTR)s_store_version, .lpszText = (WCHAR *)s_check_prompt };
        SendMessageW(s_store_tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool);
    }
}

typedef struct {
    const WCHAR *title, *detail;
    HFONT fonts[FONT_COUNT];
    SettingsPalette palette;
    BOOL contrast;
    ULONGLONG deadline;
    UINT remaining;
} UpdateDialog;

static void update_dialog_theme(HWND dialog, UpdateDialog *view) {
    HIGHCONTRASTW contrast = { .cbSize = sizeof contrast };
    view->contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON);
    BOOL dark = !view->contrast && settings_dark_mode();
    view->palette = settings_palette(dark, view->contrast);
    DwmSetWindowAttribute(dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    RedrawWindow(dialog, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static void update_dialog_fonts(HWND dialog, UpdateDialog *view) {
    HFONT fonts[FONT_COUNT];
    if (!settings_create_fonts(GetDpiForWindow(dialog), fonts)) return;
    SendDlgItemMessageW(dialog, IDC_STORE_UPDATE_TITLE, WM_SETFONT, (WPARAM)fonts[FONT_HEADING], TRUE);
    SendDlgItemMessageW(dialog, IDC_STORE_UPDATE_STATUS, WM_SETFONT, (WPARAM)fonts[FONT_BODY], TRUE);
    for (int i = 0; i < FONT_COUNT; i++) {
        if (view->fonts[i]) DeleteObject(view->fonts[i]);
        view->fonts[i] = fonts[i];
    }
}

static void update_countdown(HWND dialog, UpdateDialog *view, UINT remaining) {
    view->remaining = remaining;
    UINT seconds = (remaining + 999) / 1000;
    WCHAR text[128];
    swprintf(text, ARRAYSIZE(text),
        L"Microsoft Store will start the update in %u second%ls. Settings will reopen after AsciiWall restarts.",
        seconds, seconds == 1 ? L"" : L"s");
    SetDlgItemTextW(dialog, IDC_STORE_UPDATE_STATUS, text);
    InvalidateRect(GetDlgItem(dialog, IDC_STORE_UPDATE_TIME), NULL, FALSE);
}

static INT_PTR CALLBACK store_dialog_proc(HWND dialog, UINT message, WPARAM w, LPARAM l) {
    UpdateDialog *view = (UpdateDialog *)GetWindowLongPtrW(dialog, DWLP_USER);
    if (message == WM_INITDIALOG) {
        view = (UpdateDialog *)l;
        SetWindowLongPtrW(dialog, DWLP_USER, l);
        SetDlgItemTextW(dialog, IDC_STORE_UPDATE_TITLE, view->title);
        if (view->detail) {
            DestroyWindow(GetDlgItem(dialog, IDC_STORE_UPDATE_TIME));
            SetDlgItemTextW(dialog, IDC_STORE_UPDATE_STATUS, view->detail);
        } else {
            DestroyWindow(GetDlgItem(dialog, IDOK));
            SetWindowLongPtrW(dialog, GWL_STYLE, GetWindowLongPtrW(dialog, GWL_STYLE) & ~WS_SYSMENU);
            update_countdown(dialog, view, STORE_UPDATE_NOTICE_MS);
        }
        update_dialog_theme(dialog, view);
        update_dialog_fonts(dialog, view);
        return TRUE;
    }
    if (!view) return FALSE;
    SettingsPalette *p = &view->palette;
    switch (message) {
    case WM_THEMECHANGED:
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
        update_dialog_theme(dialog, view);
        break;
    case WM_DPICHANGED:
        // Let the dialog manager scale the controls before restoring the Settings fonts.
        PostMessageW(dialog, WM_APP, 0, 0);
        break;
    case WM_APP:
        update_dialog_fonts(dialog, view);
        return TRUE;
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)w, GetDlgCtrlID((HWND)l) == IDC_STORE_UPDATE_TITLE ? p->text : p->muted);
        SetBkColor((HDC)w, p->rail);
        SetDCBrushColor((HDC)w, p->rail);
        return (INT_PTR)GetStockObject(DC_BRUSH);
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *item = (DRAWITEMSTRUCT *)l;
        if (w == IDC_STORE_UPDATE_TIME) {
            RECT bar = item->rcItem;
            SetDCBrushColor(item->hDC, p->line);
            FillRect(item->hDC, &bar, GetStockObject(DC_BRUSH));
            bar.right = MulDiv(bar.right, view->remaining, STORE_UPDATE_NOTICE_MS);
            SetDCBrushColor(item->hDC, p->accent);
            FillRect(item->hDC, &bar, GetStockObject(DC_BRUSH));
            return TRUE;
        }
        if (w == IDOK) {
            SettingsAppearance theme = { view->fonts, GetDpiForWindow(dialog), view->contrast, p, TRUE };
            return settings_draw_button(theme, item,
                (SettingsButton){ .kind = SETTINGS_SAVE_BUTTON, .label = L"OK", .active = TRUE });
        }
        break;
    }
    case WM_COMMAND:
        if (LOWORD(w) != IDOK && LOWORD(w) != IDCANCEL) break;
        if (view->detail) EndDialog(dialog, LOWORD(w));
        return TRUE;
    case WM_CLOSE:
        if (view->detail) EndDialog(dialog, IDCANCEL);
        return TRUE;
    case WM_TIMER: {
        if (w != STORE_UPDATE_TIMER || !view->deadline) break;
        ULONGLONG now = GetTickCount64();
        if (now < view->deadline) {
            UINT remaining = (UINT)(view->deadline - now);
            update_countdown(dialog, view, remaining);
            if (remaining < 1000) SetTimer(dialog, STORE_UPDATE_TIMER, remaining, NULL);
            return TRUE;
        }
        KillTimer(dialog, STORE_UPDATE_TIMER);
        view->deadline = 0;
        ShowWindow(GetDlgItem(dialog, IDC_STORE_UPDATE_TIME), SW_HIDE);
        SetDlgItemTextW(dialog, IDC_STORE_UPDATE_TITLE, L"Update in progress");
        SetDlgItemTextW(dialog, IDC_STORE_UPDATE_STATUS,
            L"Microsoft Store is preparing the update. Settings will reopen after AsciiWall restarts.");
        HWND owner = GetWindow(dialog, GW_OWNER);
        StoreUpdateState result = store_update_install(owner);
        if (result != STORE_UPDATE_CHECKING)
            PostMessageW(owner, STORE_UPDATE_RESULT, result == STORE_UPDATE_INSTALLED ? result : STORE_UPDATE_DEFERRED, 0);
        return TRUE;
    }
    case WM_NCDESTROY:
        for (int i = 0; i < FONT_COUNT; i++)
            if (view->fonts[i]) DeleteObject(view->fonts[i]);
        SetWindowLongPtrW(dialog, DWLP_USER, 0);
        break;
    }
    return FALSE;
}

static BOOL show_store_notice(HWND window) {
    static UpdateDialog notice_view;
    notice_view = (UpdateDialog){ .title = L"Update available" };
    HWND notice = CreateDialogParamW(s_instance, MAKEINTRESOURCEW(IDD_STORE_UPDATE), window,
                                     store_dialog_proc, (LPARAM)&notice_view);
    if (!notice) return FALSE;
    notice_view.deadline = GetTickCount64() + STORE_UPDATE_NOTICE_MS;
    if (!SetTimer(notice, STORE_UPDATE_TIMER, 1000, NULL)) {
        DestroyWindow(notice);
        return FALSE;
    }
    s_store_notice = notice;
    EnableWindow(window, FALSE);
    ShowWindow(notice, SW_SHOW);
    return TRUE;
}

static void show_store_update(HWND window, StoreUpdateState result) {
    if (window != s_window || result == STORE_UPDATE_IDLE || result == STORE_UPDATE_CHECKING) return;
    if (s_store_notice) {
        EnableWindow(window, TRUE);
        DestroyWindow(s_store_notice);
        s_store_notice = NULL;
        if (result == STORE_UPDATE_INSTALLED) return;
    }
    if (result == STORE_UPDATE_READY) {
        s_manual_update = FALSE;
        if (show_store_notice(window)) return;
        store_update_cancel(window);
        result = STORE_UPDATE_DEFERRED;
    }
    BOOL manual = s_manual_update;
    s_manual_update = FALSE;
    if (!manual && result != STORE_UPDATE_DEFERRED && result != STORE_UPDATE_DRAFT_PENDING) return;

    UpdateDialog view = {0};
    switch (result) {
    case STORE_UPDATE_DEFERRED:
        view.title = L"Update postponed";
        view.detail = L"Microsoft Store couldn't install the update automatically. Try again later in the Store.";
        break;
    case STORE_UPDATE_DRAFT_PENDING:
        view.title = L"Update available";
        view.detail = L"Save or discard your Settings changes, then check for updates again.";
        break;
    case STORE_UPDATE_CURRENT:
        view.title = L"AsciiWall is up to date";
        view.detail = L"Microsoft Store has no newer version available for this device.";
        break;
    case STORE_UPDATE_FAILED:
        view.title = L"Couldn't check for updates";
        view.detail = L"Check your connection and try again later.";
        break;
    default:
        return;
    }
    DialogBoxParamW(s_instance, MAKEINTRESOURCEW(IDD_STORE_UPDATE), GetLastActivePopup(window),
                    store_dialog_proc, (LPARAM)&view);
}

static BOOL monitor_row_enabled(const MonitorRow *row) {
    return row->edit.enabled_changed ? row->edit.profile.enabled : row->saved_enabled;
}

static const GUID monitor_accessible_name =
    {0x608d3df8, 0x8128, 0x4aa7, {0xa4, 0x28, 0xf5, 0x5e, 0x49, 0x26, 0x72, 0x91}};

static void label_monitor_controls(size_t row, const WCHAR *name) {
    if (!s_monitors.accessibility) {
        static const GUID service =
            {0xb5f8350b, 0x0548, 0x48b1, {0xa6, 0xee, 0x88, 0xbd, 0x00, 0xb4, 0xa5, 0xe7}};
        static const GUID interface_id =
            {0x6e26e776, 0x04f0, 0x495d, {0x80, 0xe4, 0x33, 0x30, 0x35, 0x2e, 0x31, 0x69}};
        HRESULT initialized = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(initialized)) s_monitors.initialized_com = TRUE;
        if (FAILED(CoCreateInstance(&service, NULL, CLSCTX_INPROC_SERVER, &interface_id,
                                    (void **)&s_monitors.accessibility))) {
            if (s_monitors.initialized_com) CoUninitialize();
            s_monitors.initialized_com = FALSE;
            return;
        }
    }
    IAccPropServices *accessibility = s_monitors.accessibility;
    WCHAR label[180];
    swprintf(label, ARRAYSIZE(label), L"Show wallpaper on %ls", name);
    accessibility->lpVtbl->SetHwndPropStr(accessibility, s_monitors.enable[row], OBJID_CLIENT,
                                         CHILDID_SELF, monitor_accessible_name, label);
    swprintf(label, ARRAYSIZE(label), L"Edit this display, %ls", name);
    accessibility->lpVtbl->SetHwndPropStr(accessibility, s_monitors.current[row], OBJID_CLIENT,
                                         CHILDID_SELF, monitor_accessible_name, label);
    swprintf(label, ARRAYSIZE(label), L"Symbol size for %ls", name);
    accessibility->lpVtbl->SetHwndPropStr(accessibility, s_monitors.symbol_size[row], OBJID_CLIENT,
                                         CHILDID_SELF, monitor_accessible_name, label);
}

static void release_monitor_accessibility(void) {
    IAccPropServices *accessibility = s_monitors.accessibility;
    if (!accessibility) return;
    for (size_t i = 0; i < MONITOR_ROWS; i++) {
        accessibility->lpVtbl->ClearHwndProps(accessibility, s_monitors.enable[i], OBJID_CLIENT,
                                              CHILDID_SELF, &monitor_accessible_name, 1);
        accessibility->lpVtbl->ClearHwndProps(accessibility, s_monitors.current[i], OBJID_CLIENT,
                                              CHILDID_SELF, &monitor_accessible_name, 1);
        accessibility->lpVtbl->ClearHwndProps(accessibility, s_monitors.symbol_size[i], OBJID_CLIENT,
                                              CHILDID_SELF, &monitor_accessible_name, 1);
    }
    accessibility->lpVtbl->Release(accessibility);
    s_monitors.accessibility = NULL;
    if (s_monitors.initialized_com) CoUninitialize();
    s_monitors.initialized_com = FALSE;
}

static void close_display_identifiers(void) {
    KillTimer(s_window, MONITOR_IDENTIFY_TIMER);
    for (size_t i = 0; i < s_monitors.identifier_count; i++)
        if (s_monitors.identifiers[i]) DestroyWindow(s_monitors.identifiers[i]);
    free(s_monitors.identifiers);
    s_monitors.identifiers = NULL;
    s_monitors.identifier_count = 0;
}

static void identify_displays(void) {
    close_display_identifiers();
    s_monitors.identifiers = calloc(s_monitors.count, sizeof *s_monitors.identifiers);
    if (!s_monitors.identifiers) return;
    s_monitors.identifier_count = s_monitors.count;
    for (size_t i = 0; i < s_monitors.count; i++) {
        const MonitorRow *row = &s_monitors.rows[i];
        if (!row->connected) continue;
        RECT area = row->display.work;
        WCHAR label[48];
        swprintf(label, ARRAYSIZE(label), L"AsciiWall display %zu", i + 1);
        int width = min(px(240), area.right - area.left);
        int height = min(px(65), area.bottom - area.top);
        HWND overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"STATIC", label, WS_POPUP | WS_BORDER | SS_CENTER | SS_CENTERIMAGE,
            area.left + (area.right - area.left - width) / 2,
            area.top + (area.bottom - area.top - height) / 2, width, height, s_window, NULL, s_instance, NULL);
        if (!overlay) continue;
        s_monitors.identifiers[i] = overlay;
        SetLayeredWindowAttributes(overlay, 0, 240, LWA_ALPHA);
        SendMessageW(overlay, WM_SETFONT, (WPARAM)s_fonts[FONT_HEADING], FALSE);
        ShowWindow(overlay, SW_SHOWNOACTIVATE);
    }
    if (!SetTimer(s_window, MONITOR_IDENTIFY_TIMER, 2200, NULL)) close_display_identifiers();
}

static void show_monitor_controls(BOOL visible) {
    if (!s_monitors.share_button) return;
    int show = visible ? SW_SHOW : SW_HIDE;
    size_t pages = (s_monitors.count + MONITOR_ROWS - 1) / MONITOR_ROWS;
    int pagination = visible && pages > 1 ? SW_SHOW : SW_HIDE;
    ShowWindow(s_monitors.share_button, show);
    ShowWindow(s_monitors.previous, pagination);
    ShowWindow(s_monitors.next, pagination);
    ShowWindow(s_monitors.page_label, pagination);
    ShowWindow(s_monitors.reassign, show);
    ShowWindow(s_monitors.identify, show);
    ShowWindow(s_monitors.wallpaper_label, show);
    ShowWindow(s_monitors.wallpaper, show);
    BOOL has_target = s_monitors.selected < s_monitors.count &&
                      s_monitors.rows[s_monitors.selected].connected &&
                      s_monitors.rows[s_monitors.selected].display.identity[0];
    EnableWindow(s_monitors.wallpaper, s_monitors.share || has_target);
    unsigned wallpaper = s_monitors.share ? s_monitors.shared_wallpaper :
        has_target ? s_monitors.rows[s_monitors.selected].edit.profile.wallpaper_scene : 0;
    LRESULT choices = SendMessageW(s_monitors.wallpaper, CB_GETCOUNT, 0, 0);
    LRESULT selected = 0;
    for (LRESULT i = 0; i < choices; i++)
        if ((unsigned)SendMessageW(s_monitors.wallpaper, CB_GETITEMDATA, i, 0) == wallpaper) {
            selected = i;
            break;
        }
    SendMessageW(s_monitors.wallpaper, CB_SETCURSEL, selected, 0);
    SendMessageW(s_monitors.share_button, BM_SETCHECK, s_monitors.share ? BST_CHECKED : BST_UNCHECKED, 0);
    size_t start = s_monitors.page * MONITOR_ROWS;
    EnableWindow(s_monitors.previous, s_monitors.page > 0);
    EnableWindow(s_monitors.next, s_monitors.page + 1 < pages);
    WCHAR page_label[56];
    swprintf(page_label, ARRAYSIZE(page_label), L"Page %zu of %zu", s_monitors.page + 1, max(pages, 1));
    SetWindowTextW(s_monitors.page_label, pages > 1 ? page_label : L"");
    BOOL can_reassign = FALSE;
    for (size_t i = 0; i < s_monitors.count; i++)
        if (!s_monitors.rows[i].connected && s_monitors.rows[i].edit.profile.number)
            can_reassign = TRUE;
    ShowWindow(s_monitors.reassign, visible && can_reassign ? SW_SHOW : SW_HIDE);
    EnableWindow(s_monitors.reassign, can_reassign);
    for (size_t i = 0; i < MONITOR_ROWS; i++) {
        size_t index = start + i;
        int row_show = visible && index < s_monitors.count ? SW_SHOW : SW_HIDE;
        ShowWindow(s_monitors.label[i], row_show);
        ShowWindow(s_monitors.enable[i], row_show);
        ShowWindow(s_monitors.current[i], row_show);
        ShowWindow(s_monitors.symbol_label[i], row_show);
        ShowWindow(s_monitors.symbol_size[i], row_show);
        if (index >= s_monitors.count) continue;
        const MonitorRow *row = &s_monitors.rows[index];
        const DesktopDisplay *display = &row->display;
        WCHAR label[228];
        if (row->connected)
            swprintf(label, ARRAYSIZE(label), L"%zu. %ls%ls  %ld × %ld  ·  %ls", index + 1, display->name,
                display->primary ? L" · Primary" : L"", display->bounds.right - display->bounds.left,
                display->bounds.bottom - display->bounds.top,
                wallpaper_item(discover_wallpaper_entry(s_monitors.saved_share ?
                    s_monitors.saved_shared_wallpaper : row->saved_wallpaper)+1).title);
        else
            swprintf(label, ARRAYSIZE(label), L"%ls · Disconnected", display->name);
        SetWindowTextW(s_monitors.label[i], label);
        if (visible) label_monitor_controls(i, display->name);
        BOOL available = row->connected && display->identity[0];
        EnableWindow(s_monitors.enable[i], available);
        EnableWindow(s_monitors.symbol_size[i], available);
        int size = row->edit.profile.symbol_size;
        SendMessageW(s_monitors.symbol_size[i], CB_SETCURSEL, size ? size - MIN_SYMBOL_SIZE + 1 : 0, 0);
        EnableWindow(s_monitors.current[i], row->connected && !s_monitors.share);
        SendMessageW(s_monitors.enable[i], BM_SETCHECK,
                     monitor_row_enabled(row) ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(s_monitors.current[i], BM_SETCHECK,
                     !s_monitors.share && index == s_monitors.selected ? BST_CHECKED : BST_UNCHECKED, 0);
    }
}

static void select_monitor(size_t index) {
    if (index >= s_monitors.count || !s_monitors.rows[index].connected) return;
    keep_current_draft();
    if (index != s_monitors.selected) {
        if (map_detail()) leave_weather();
        if (!s_alchemy.save_draft) cancel_alchemy_start();
    }
    s_monitors.target_lost = FALSE;
    s_monitors.selected = index;
    s_monitors.page = index / MONITOR_ROWS;
    activate_scene_draft();
    if (s_current_page == PAGE_MONITORS) show_monitor_controls(TRUE);
    else {
        discard_snapshot();
        if (s_current_category == CATEGORY_SCENE) refresh_scene_page();
        else {
            show_page_hint(page_hint(s_current_page));
            show_page_controls(s_current_page);
        }
    }
    update_draft_status(NULL);
}

static void set_wallpaper_draft(unsigned wallpaper) {
    if (s_monitors.share) {
        s_monitors.shared_wallpaper = wallpaper;
    } else if (s_monitors.selected < s_monitors.count) {
        MonitorRow *row = &s_monitors.rows[s_monitors.selected];
        if (!row->connected || !row->display.identity[0]) return;
        row->edit.profile.wallpaper_scene = wallpaper;
        row->edit.wallpaper_changed = wallpaper != row->saved_wallpaper;
    }
    update_draft_status(NULL);
}

static void merge_saved_scene(void) {
    // Refresh only the scene. The draft's engine fields may still have unsaved edits.
    SettingsDraft saved;
    WCHAR section[MONITOR_SECTION_LENGTH];
    const WCHAR *profile = NULL;
    if (!s_monitors.share && s_monitors.selected < s_monitors.active_count) {
        unsigned number = s_monitors.rows[s_monitors.selected].edit.profile.number;
        if (number) {
            monitor_profile_section(number, section, TRUE);
            profile = section;
        }
    }
    SettingsChoices choices = settings_read_scene_draft(s_ini, profile, &saved);
    settings_remember_draft(&saved, choices);
    for (int i = 0; i < SETTING_COUNT; i++)
        if (settings_definitions[i].page != PAGE_SCREEN) s_draft.values[i] = saved.values[i];
    s_draft.live = s_draft.saved_live = saved.live;
    s_monitors.shared.live.city = s_monitors.shared.saved_live.city = saved.live.city;
    s_draft.saved_choices.size = choices.size;
    s_draft.saved_choices.lights = choices.lights;
    s_draft.saved_choices.permanent_trails = choices.permanent_trails;
    SettingsChoices pending = draft_choices();
    pending.size = choices.size;
    pending.lights = choices.lights;
    pending.permanent_trails = choices.permanent_trails;
    sync_scene_controls(pending);
}

static BOOL apply_wallpaper(unsigned wallpaper, WallpaperAction action, LegacyVisualizer *prepared) {
    if (s_monitors.target_lost || s_monitors.selected >= s_monitors.active_count) {
        show_page_hint(L"Display disconnected. Choose another display or reopen Settings.");
        return FALSE;
    }
    keep_current_draft();
    MonitorRow *row = &s_monitors.rows[s_monitors.selected];
    BOOL shared = s_monitors.saved_share;
    unsigned assigned = shared ? s_monitors.saved_shared_wallpaper : row->saved_wallpaper;
    unsigned pending = shared ? s_monitors.shared_wallpaper : row->edit.profile.wallpaper_scene;
    if (shared != s_monitors.share || row->edit.reassign ||
        (action != WALLPAPER_SAVE_TUNING && pending != assigned && pending != wallpaper)) {
        show_page_hint(L"Save or undo the conflicting changes in Displays before switching wallpapers.");
        return FALSE;
    }
    if (prepared && shared != s_alchemy.shared) {
        show_page_hint(L"Display mode changed. Check Displays and try again.");
        return FALSE;
    }
    BOOL save_scene = !wallpaper && action != WALLPAPER_RESTORE && !s_monitors.custom_scene;
    size_t entry = discover_wallpaper_entry(wallpaper);
    DiscoverPreferenceDraft *draft = entry < discover_count() ? &s_discover.drafts.entries[entry] : NULL;
    WeatherCamera camera;
    if (wallpaper == ID_DISCOVER_WORLD_WEATHER && !weather_map_camera(s_discover.weather_map, &camera)) {
        show_page_hint(L"Wait for the map to open before setting the wallpaper.");
        return FALSE;
    }
    DesktopDisplays displays;
    if (!desktop_displays_read(&displays)) {
        show_page_hint(L"Could not check connected displays. Try again.");
        return FALSE;
    }
    WallpaperChange change = {
        .action = action, .wallpaper = wallpaper, .expected_wallpaper = assigned,
        .shared = shared, .identity = row->display.identity, .displays = &displays,
        .scene = save_scene ? &s_draft : NULL, .choices = draft_choices(), .preferences = draft,
        .camera = wallpaper == ID_DISCOVER_WORLD_WEATHER ? &camera : NULL
    };
    WallpaperResult result = settings_save_wallpaper(s_ini, &change);
    desktop_displays_free(&displays);
    if (result != WALLPAPER_SAVED) {
        show_page_hint(result == WALLPAPER_STALE
            ? L"The display or wallpaper changed. Check Displays or reopen Settings before trying again."
            : L"Could not save settings.ini. Your edits are still open. Try again.");
        return FALSE;
    }

    if (draft && draft->loaded) {
        discover_read_preferences(&draft->saved, entry, s_ini);
        if (memcmp(draft->saved.values, draft->edited.values, sizeof draft->edited.values)) {
            draft->edited = draft->saved;
            if (s_discover.entry == entry) {
                configure_discover_options();
                refresh_discover_variant();
            }
        }
    }
    if (wallpaper == IDR_DISCOVER_WORLD && s_discover.new_world_pending) {
        discover_new_world();
        s_discover.new_world_pending = FALSE;
    }
    if (action != WALLPAPER_SAVE_TUNING) {
        if (shared) s_monitors.shared_wallpaper = s_monitors.saved_shared_wallpaper = wallpaper;
        else row->edit.wallpaper_changed = FALSE;
    }
    if (action == WALLPAPER_SET) {
        if (!s_monitors.shared.saved_choices.wallpaper)
            SendMessageW(s_wallpaper_enabled, BM_SETCHECK, BST_CHECKED, 0);
        s_monitors.shared.saved_choices.wallpaper = s_draft.saved_choices.wallpaper = TRUE;
    }
    reload_with_alchemy(prepared);
    refresh_monitor_rows(TRUE);
    if (save_scene) merge_saved_scene();
    if (s_current_category == CATEGORY_DISCOVER) show_discover_controls(TRUE);
    else show_page_hint(page_hint(s_current_page));
    update_draft_status(NULL);
    update_library_header();
    if (catalog_detail()) arrange_window(PAGE_DISCOVER);
    if (!IsWindowEnabled(s_save))
        SetWindowTextW(s_status, action == WALLPAPER_SAVE_TUNING ? L"Changes saved" : L"Wallpaper applied");
    return TRUE;
}

static void set_discover_wallpaper(unsigned wallpaper) {
    if (s_alchemy.save_draft && s_alchemy.start) return;
    if (wallpaper != ID_DISCOVER_LEGACY_ALCHEMY) {
        if (s_alchemy.start) {
            cancel_alchemy_start();
            show_discover_controls(TRUE);
        }
        WallpaperAction action = !wallpaper ? WALLPAPER_RESTORE :
            wallpaper_playing(wallpaper) ? WALLPAPER_SAVE_TUNING : WALLPAPER_SET;
        apply_wallpaper(wallpaper, action, NULL);
        return;
    }
    if (s_monitors.selected >= s_monitors.active_count) return;
    if (!start_alchemy(&s_monitors.rows[s_monitors.selected].display, FALSE)) {
        update_draft_status(L"Windows Alchemy could not start.");
        return;
    }
    show_discover_controls(TRUE);
}

static void poll_alchemy_start(void) {
    LegacyVisualizer *prepared;
    if (!legacy_visualizer_poll_start(&s_alchemy.start, &prepared)) return;
    KillTimer(s_window, ALCHEMY_START_TIMER);
    if (s_alchemy.save_draft) {
        s_alchemy.save_draft = FALSE;
        if (prepared) save_settings_with_alchemy(prepared);
        else update_draft_status(L"Windows Alchemy could not start.");
        return;
    }

    show_discover_controls(s_current_page == PAGE_DISCOVER);
    if (!prepared) {
        update_draft_status(L"Windows Alchemy could not start.");
        return;
    }
    if (s_monitors.selected >= s_monitors.active_count ||
        wcscmp(s_alchemy.display_identity, s_monitors.rows[s_monitors.selected].display.identity)) {
        show_page_hint(L"Display changed. Choose a connected display and try again.");
        legacy_visualizer_destroy(prepared);
    } else if (!apply_wallpaper(ID_DISCOVER_LEGACY_ALCHEMY, WALLPAPER_SET, prepared)) {
        legacy_visualizer_destroy(prepared);
    }
}

static void change_discover_option(size_t index, int value) {
    size_t count;
    const DiscoverOption *options = discover_options(s_discover.entry, &count);
    if (index >= count) return;
    DiscoverPreferences *edited = &s_discover.drafts.entries[s_discover.entry].edited;
    if (value == edited->values[index]) return;
    edited->values[index] = value;
    if (options[index].choices || discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET)
        refresh_discover_variant();
    show_discover_option_value(index, &options[index], value);
    update_draft_status(NULL);
}

static void set_symbol_size_draft(size_t index, HWND control) {
    if (index >= s_monitors.active_count) return;
    LRESULT selection = SendMessageW(control, CB_GETCURSEL, 0, 0);
    if (selection < 0 || selection > MAX_SYMBOL_SIZE - MIN_SYMBOL_SIZE + 1) return;
    MonitorRow *row = &s_monitors.rows[index];
    row->edit.profile.symbol_size = selection ? (int)selection + MIN_SYMBOL_SIZE - 1 : 0;
    row->edit.symbol_size_changed = row->edit.profile.symbol_size != row->saved_symbol_size;
    update_draft_status(NULL);
}

static BOOL already_reassigned(unsigned number) {
    for (size_t i = 0; i < s_monitors.count; i++)
        if (s_monitors.rows[i].edit.reassign == number) return TRUE;
    return FALSE;
}

static size_t choose_assignment_display(BOOL source) {
    if (s_monitors.count > INT_MAX - 1000) return SIZE_MAX;
    TASKDIALOG_BUTTON *buttons = calloc(s_monitors.count, sizeof *buttons);
    WCHAR (*labels)[192] = calloc(s_monitors.count, sizeof *labels);
    if (!buttons || !labels) {
        free(buttons);
        free(labels);
        return SIZE_MAX;
    }
    UINT count = 0;
    for (size_t i = 0; i < s_monitors.count; i++) {
        MonitorRow *row = &s_monitors.rows[i];
        if (source) {
            if (row->connected || !row->edit.profile.number ||
                already_reassigned(row->edit.profile.number)) continue;
        } else if (!row->connected || !row->edit.profile.identity[0] || row->edit.reassign) {
            continue;
        }
        swprintf(labels[count], ARRAYSIZE(labels[count]), L"%zu. %ls%ls", i + 1, row->display.name,
                 row->display.primary && row->connected ? L" · Primary" : L"");
        buttons[count] = (TASKDIALOG_BUTTON){ .nButtonID = 1000 + (int)i, .pszButtonText = labels[count] };
        count++;
    }
    TASKDIALOGCONFIG dialog = { .cbSize = sizeof dialog, .hwndParent = s_window,
        .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_NO_DEFAULT_RADIO_BUTTON,
        .dwCommonButtons = TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON,
        .pszWindowTitle = L"Reassign monitor settings",
        .pszMainInstruction = source ? L"Choose a disconnected display" : L"Choose a connected display",
        .cRadioButtons = count, .pRadioButtons = buttons };
    int button = IDCANCEL, radio = 0;
    if (count) TaskDialogIndirect(&dialog, &button, &radio, NULL);
    free(buttons);
    free(labels);
    return button == IDOK && radio >= 1000 && (size_t)(radio - 1000) < s_monitors.count
        ? (size_t)(radio - 1000) : SIZE_MAX;
}

static void reassign_monitor(void) {
    s_monitors.choosing_assignment = TRUE;
    keep_current_draft();
    size_t source = choose_assignment_display(TRUE);
    size_t destination = source < s_monitors.count ? choose_assignment_display(FALSE) : SIZE_MAX;
    if (destination < s_monitors.count) {
        MonitorRow *from = &s_monitors.rows[source], *to = &s_monitors.rows[destination];
        BOOL replacing = to->edit.profile.number || to->edit.enabled_changed ||
            to->edit.symbol_size_changed || to->edit.wallpaper_changed || individual_changed(to);
        if (!replacing ||
            MessageBoxW(s_window, L"Replace the destination display's wallpaper settings when you save?",
                        L"Reassign monitor settings", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
            MonitorProfile identity = to->edit.profile;
            to->edit = from->edit;
            to->edit.reassign = from->edit.profile.number;
            to->edit.replace_profile = identity.number;
            wcscpy(to->edit.profile.identity, identity.identity);
            wcscpy(to->edit.profile.name, identity.name);
            to->initialized = from->initialized;
            to->saved_enabled = monitor_profile_enabled(&to->edit.profile, &to->display);
            to->saved_symbol_size = from->saved_symbol_size;
            to->saved_wallpaper = from->saved_wallpaper;
            from->initialized = FALSE;
            from->edit.enabled_changed = FALSE;
            from->edit.symbol_size_changed = FALSE;
            from->edit.profile.symbol_size = from->saved_symbol_size;
            from->edit.wallpaper_changed = FALSE;
            from->edit.profile.wallpaper_scene = from->saved_wallpaper;
            // The replacement draft already holds any edits from both relevant controls.
            s_monitors.editing = SIZE_MAX;
            s_monitors.selected = destination;
            s_monitors.page = destination / MONITOR_ROWS;
            activate_scene_draft();
            show_monitor_controls(TRUE);
            update_draft_status(NULL);
        }
    }
    s_monitors.choosing_assignment = FALSE;
}

static LRESULT CALLBACK monitor_radio_proc(HWND h, UINT m, WPARAM w, LPARAM l,
                                           UINT_PTR id, DWORD_PTR data) {
    if (m == WM_GETDLGCODE && l) {
        WPARAM key = ((const MSG *)l)->wParam;
        if (key == VK_UP || key == VK_DOWN || key == VK_LEFT || key == VK_RIGHT)
            return DefSubclassProc(h, m, w, l) | DLGC_WANTARROWS;
    }
    if (m == WM_KEYDOWN && (w == VK_UP || w == VK_DOWN || w == VK_LEFT || w == VK_RIGHT)) {
        size_t count = s_monitors.count;
        if (!count) return 0;
        size_t index = s_monitors.page * MONITOR_ROWS + (size_t)data;
        size_t step = (w == VK_DOWN || w == VK_RIGHT) ? 1 : count - 1;
        for (size_t i = 0; i < count; i++) {
            index = (index + step) % count;
            if (!s_monitors.rows[index].connected) continue;
            select_monitor(index);
            SetFocus(s_monitors.current[index % MONITOR_ROWS]);
            break;
        }
        return 0;
    }
    return DefSubclassProc(h, m, w, l);
}

static BOOL add_symbol_sizes(HWND choice) {
    if (SendMessageW(choice, CB_ADDSTRING, 0, (LPARAM)L"Scene default") < 0) return FALSE;
    for (int size = MIN_SYMBOL_SIZE; size <= MAX_SYMBOL_SIZE; size++) {
        WCHAR text[16];
        swprintf(text, ARRAYSIZE(text), L"%d px", size);
        if (SendMessageW(choice, CB_ADDSTRING, 0, (LPARAM)text) < 0) return FALSE;
    }
    return TRUE;
}

static void update_monitor_tooltip(void) {
    if (!s_monitors.tooltip) return;
    TOOLINFOW tool = { .cbSize = sizeof tool, .hwnd = s_window, .uId = ID_NAV_BASE + CATEGORY_MONITORS };
    GetWindowRect(s_nav[CATEGORY_MONITORS], &tool.rect);
    MapWindowPoints(NULL, s_window, (POINT *)&tool.rect, 2);
    SendMessageW(s_monitors.tooltip, TTM_NEWTOOLRECTW, 0, (LPARAM)&tool);
}

static BOOL build_monitor_controls(HWND h) {
    const DWORD tab = WS_CHILD | WS_TABSTOP;
    if (!create_child(h, &s_monitors.share_button, 0, L"BUTTON", L"Use the same wallpaper on all enabled displays",
            tab | BS_AUTOCHECKBOX, 190, 149, 268, 25, ID_MONITOR_SHARED) ||
        !create_child(h, &s_monitors.wallpaper_label, 0, L"STATIC", L"Wallpaper",
            WS_CHILD | SS_CENTERIMAGE, 467, 149, 102, 25, -1) ||
        !create_child(h, &s_monitors.wallpaper, 0, WC_COMBOBOXW, L"",
            tab | WS_VSCROLL | CBS_DROPDOWNLIST, 574, 149, 180, 130, ID_MONITOR_WALLPAPER) ||
        !create_child(h, &s_monitors.identify, 0, L"BUTTON", L"Identify",
            tab, 660, 383, 94, 25, ID_MONITOR_IDENTIFY) ||
        !create_child(h, &s_monitors.previous, 0, L"BUTTON", L"Previous",
            tab, 190, 383, 80, 26, ID_MONITOR_PREVIOUS) ||
        !create_child(h, &s_monitors.next, 0, L"BUTTON", L"Next",
            tab, 277, 383, 75, 26, ID_MONITOR_NEXT) ||
        !create_child(h, &s_monitors.page_label, 0, L"STATIC", L"",
            WS_CHILD | SS_CENTERIMAGE, 362, 383, 114, 26, -1) ||
        !create_child(h, &s_monitors.reassign, 0, L"BUTTON", L"Reassign settings…",
            tab, 477, 383, 174, 26, ID_MONITOR_REASSIGN)) return FALSE;
    WCHAR *path = s_discover.script;
    GetPrivateProfileStringW(L"engine", L"scene", L"scenes\\campfire.lua", path, MAX_PATH, s_ini);
    s_monitors.custom_scene = _wcsicmp(path, L"scenes\\campfire.lua") && _wcsicmp(path, L"scenes/campfire.lua");
    for (size_t slot = 0; slot <= discover_count(); slot++) {
        WallpaperItem item = wallpaper_item(slot);
        LRESULT index = SendMessageW(s_monitors.wallpaper, CB_ADDSTRING, 0, (LPARAM)item.title);
        if (index < 0 || SendMessageW(s_monitors.wallpaper, CB_SETITEMDATA, index, item.id) == CB_ERR) return FALSE;
    }
    for (int i = 0; i < MONITOR_ROWS; i++) {
        int y = 178 + i * 50;
        if (!create_child(h, &s_monitors.label[i], 0, L"STATIC", L"",
                WS_CHILD | SS_CENTERIMAGE | SS_ENDELLIPSIS, 190, y, 564, 22, -1) ||
            !create_child(h, &s_monitors.enable[i], 0, L"BUTTON", L"Show wallpaper",
                tab | BS_AUTOCHECKBOX | WS_GROUP, 198, y + 22, 185, 24, ID_MONITOR_ENABLE + i) ||
            !create_child(h, &s_monitors.current[i], 0, L"BUTTON", L"Edit this display",
                tab | BS_RADIOBUTTON | WS_GROUP, 380, y + 22, 140, 24, ID_MONITOR_CURRENT + i) ||
            !create_child(h, &s_monitors.symbol_label[i], 0, L"STATIC", L"Symbol size",
                WS_CHILD | SS_CENTERIMAGE, 528, y + 22, 86, 24, -1) ||
            !create_child(h, &s_monitors.symbol_size[i], 0, WC_COMBOBOXW, L"",
                tab | WS_VSCROLL | CBS_DROPDOWNLIST | WS_GROUP, 619, y + 22, 135, 192, ID_MONITOR_SYMBOL_SIZE + i) ||
            !SetWindowSubclass(s_monitors.current[i], monitor_radio_proc, 1, (DWORD_PTR)i)) return FALSE;
        if (!add_symbol_sizes(s_monitors.symbol_size[i])) return FALSE;
    }
    if (!create_child(h, &s_monitors.single_size_label, 0, L"STATIC", L"Symbol size",
            WS_CHILD | SS_CENTERIMAGE, 431, 300, 103, 26, -1) ||
        !create_child(h, &s_monitors.single_size, 0, WC_COMBOBOXW, L"",
            tab | WS_VSCROLL | CBS_DROPDOWNLIST, 545, 300, 209, 157, ID_SINGLE_SYMBOL_SIZE) ||
        !add_symbol_sizes(s_monitors.single_size)) return FALSE;
    s_monitors.tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT,
        CW_USEDEFAULT, CW_USEDEFAULT, h, NULL, s_instance, NULL);
    if (!s_monitors.tooltip) return FALSE;
    TOOLINFOW tool = { .cbSize = sizeof tool, .uFlags = TTF_SUBCLASS, .hwnd = s_window,
        .uId = ID_NAV_BASE + CATEGORY_MONITORS, .lpszText = L"Displays requires multiple active displays." };
    if (!SendMessageW(s_monitors.tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool)) return FALSE;
    update_monitor_tooltip();
    return TRUE;
}

static BOOL build_discover_controls(HWND h) {
    const DWORD tab = WS_CHILD | WS_TABSTOP;
    const DWORD combo = tab | WS_VSCROLL | CBS_DROPDOWNLIST;
    if (!create_accessible_label(h, &s_discover.display_label, L"Wallpaper display") ||
        !create_child(h, &s_discover.displays, 0, WC_COMBOBOXW, L"", combo, 0,0,0,0, ID_DISPLAY_TARGET) ||
        !create_child(h, &s_discover.current, 0, L"BUTTON", L"", tab, 0,0,0,0, ID_CURRENT_WALLPAPER))
        return FALSE;
    for (int i = 0; i < LIBRARY_SIZE; i++)
        if (!create_child(h, &s_discover.cards[i], 0, L"BUTTON", L"", tab | BS_OWNERDRAW,
                          0,0,0,0, ID_DISCOVER_CARD+i)) return FALSE;
    if (!create_child(h, &s_discover.caption, 0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE, 0,0,0,0, -1) ||
        !create_child(h, &s_discover.customize, 0, L"BUTTON", L"Customize", tab | BS_OWNERDRAW, 0,0,0,0, ID_CUSTOMIZE) ||
        !create_child(h, &s_discover.presets, 0, L"BUTTON", L"Presets", tab | BS_OWNERDRAW, 0,0,0,0, ID_PRESETS) ||
        !create_child(h, &s_discover.arrangement, 0, L"STATIC", L"Arrangement", WS_CHILD, 0,0,0,0,-1)) return FALSE;
    s_children[s_child_count-1].font = FONT_HEADING;
    if (!create_child(h, &s_discover.flowers, 0, L"STATIC", L"Flowers", WS_CHILD, 0,0,0,0,-1)) return FALSE;
    s_children[s_child_count-1].font = FONT_HEADING;
    if (!create_child(h, &s_discover.back, 0, L"BUTTON", L"Back",
            tab, 190, 347, 116, 28, ID_DISCOVER_BACK) ||
        !create_child(h, &s_discover.image, 0, L"STATIC", L"",
            WS_CHILD | SS_OWNERDRAW, 190, 151, DISCOVER_THUMB_WIDTH, DISCOVER_THUMB_HEIGHT, ID_DISCOVER_IMAGE) ||
        !create_child(h, &s_discover.description, 0, L"STATIC", L"", WS_CHILD | SS_LEFT,
            532, 196, 220, 57, -1) ||
        !create_child(h, &s_discover.title, 0, L"STATIC", L"", WS_CHILD | SS_LEFT | SS_CENTERIMAGE | SS_NOTIFY,
            532, 151, 221, 39, -1)) return FALSE;
    s_children[s_child_count - 1].font = FONT_HEADING;
    SendMessageW(s_discover.title, WM_SETFONT, (WPARAM)s_fonts[FONT_HEADING], FALSE);
    HWND weather_layer_label;
    if (!create_accessible_label(h, &weather_layer_label, L"Weather layer") ||
        !create_child(h, &s_discover.weather_layer, 0, WC_COMBOBOXW, L"",
            combo, 557, 82, 197, 138, ID_WEATHER_LAYER) ||
        !create_child(h, &s_discover.weather_map, 0, L"STATIC", L"World Weather map",
            tab | SS_NOTIFY, 190, 149, WEATHER_MAP_WIDTH, 191, ID_WEATHER_MAP) ||
        !create_child(h, &s_discover.weather_status, 0, L"STATIC", L"", WS_CHILD | SS_NOPREFIX,
            190, 379, 564, 19, -1) ||
        !create_child(h, &s_discover.weather_reading, 0, L"STATIC", L"", WS_CHILD | SS_NOPREFIX,
            190, 397, 345, 19, -1) ||
        !create_child(h, &s_discover.weather_buttons[WEATHER_MAP_ZOOM_IN], 0, L"BUTTON", L"Zoom in",
            tab, 316, 347, 69, 28, ID_WEATHER_ZOOM_IN) ||
        !create_child(h, &s_discover.weather_buttons[WEATHER_MAP_ZOOM_OUT], 0, L"BUTTON", L"Zoom out",
            tab, 392, 347, 78, 28, ID_WEATHER_ZOOM_OUT) ||
        !create_child(h, &s_discover.weather_buttons[WEATHER_MAP_RESET], 0, L"BUTTON", L"World view",
            tab, 477, 347, 87, 28, ID_WEATHER_RESET) ||
        !create_child(h, &s_discover.weather_buttons[WEATHER_MAP_REFRESH], 0, L"BUTTON", L"Refresh",
            tab, 571, 347, 69, 28, ID_WEATHER_REFRESH) ||
        !create_child(s_window, &s_discover.weather_set, 0, L"BUTTON", L"Set wallpaper",
            tab | BS_OWNERDRAW, 647, 347, 107, 28, ID_WEATHER_SET) ||
        !create_child(s_window, &s_discover.weather_restore, 0, L"BUTTON", L"Return to Campfire",
            tab, 548, 393, 206, 24, ID_WEATHER_RESTORE)) return FALSE;
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Temperature");
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Wind speed");
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Temperature + wind");
    s_discover.tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        h, NULL, GetModuleHandleW(NULL), NULL);
    if (!s_discover.tooltip) return FALSE;
    SendMessageW(s_discover.tooltip, TTM_SETMAXTIPWIDTH, 0, px(280));

    // Editors share slots. Only create the control types used at each index.
    BOOL sliders[DISCOVER_MAX_OPTIONS] = {0}, choices[DISCOVER_MAX_OPTIONS] = {0};
    for (size_t i = 0; i < discover_count(); i++) {
        size_t count;
        const DiscoverOption *options = discover_options(i, &count);
        if (count > DISCOVER_MAX_OPTIONS) return FALSE;
        for (size_t j = 0; j < count; j++) {
            if (!options[j].label || options[j].checkbox) continue;
            if (options[j].slider) sliders[j] = TRUE;
            else choices[j] = TRUE;
        }
    }
    for (size_t i = 0; i < DISCOVER_MAX_OPTIONS; i++) {
        if (!sliders[i] && !choices[i]) continue;
        int y = 257 + (int)i * 36;
        int id = ID_DISCOVER_OPTION + (int)i;
        if (!create_child(h, &s_discover.labels[i], 0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE,
                532, y, 81, 26, -1)) return FALSE;
        if (choices[i] && !create_child(h, &s_discover.choices[i], 0, WC_COMBOBOXW, L"",
                combo, 615, y, 139, 154, id)) return FALSE;
        if (sliders[i] && (!create_child(h, &s_discover.sliders[i], 0, TRACKBAR_CLASSW, L"",
                tab | TBS_AUTOTICKS, 615, y, 98, 26, id) ||
            !create_child(h, &s_discover.values[i], 0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE,
                718, y, 36, 26, -1))) return FALSE;
    }
    for (size_t i = DISCOVER_BOUQUET_FIRST_SPECIES; i < DISCOVER_BOUQUET_BASE; i++) {
        int j = (int)i - DISCOVER_BOUQUET_FIRST_SPECIES;
        if (!create_child(h, &s_discover.checkboxes[i], 0, L"BUTTON", L"",
                tab | BS_AUTOCHECKBOX, 532 + (j % 2) * 112, 191 + (j / 2) * 16, 112, 17,
                ID_DISCOVER_OPTION + (int)i)) return FALSE;
    }
    return create_child(h, &s_discover.new_bouquet, 0, L"BUTTON", L"New bouquet",
            tab, 413, 380, 97, 28, ID_DISCOVER_NEW_BOUQUET) &&
        create_child(h, &s_discover.new_world, 0, L"BUTTON", L"New world",
            tab, 532, 264, 156, 30, ID_DISCOVER_NEW_WORLD) &&
        create_child(h, &s_discover.world_status, 0, L"STATIC", L"Creating new world\x2026",
            WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 532, 302, 222, 26, -1) &&
        create_child(s_window, &s_discover.wallpaper, 0, L"BUTTON", L"Set wallpaper",
            tab | BS_OWNERDRAW, 532, 336, 156, 30, ID_DISCOVER_WALLPAPER) &&
        create_child(s_window, &s_discover.restore, 0, L"BUTTON", L"Return to Campfire",
            tab, 190, 380, 216, 28, ID_DISCOVER_RESTORE);
}

static BOOL build_controls(HWND h) {
    const DWORD visible = WS_CHILD | WS_VISIBLE;
    const DWORD tab = WS_CHILD | WS_TABSTOP;
    const DWORD combo = tab | WS_VSCROLL | CBS_DROPDOWNLIST;
    const DWORD check = tab | BS_AUTOCHECKBOX;
    HWND name;
    if (!create_accessible_label(h, &name, L"Search settings") ||
        !create_child(h, &s_search_edit, 0, L"EDIT", L"",
        visible | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 500, 18, 254, 26, ID_SEARCH_EDIT))
        return FALSE;
    SendMessageW(s_search_edit, EM_SETCUEBANNER, FALSE, (LPARAM)L"Search  (Ctrl+F)");
    SendMessageW(s_search_edit, EM_SETLIMITTEXT, 127, 0);
    build_store_version(h);

    for (int i = 0; i < NAV_COUNT; i++)
        if (!create_child(h, &s_nav[i], 0, L"BUTTON", s_categories[i],
                visible | WS_TABSTOP | BS_OWNERDRAW, 12, 80 + i * 44, 142, 38, ID_NAV_BASE + i))
            return FALSE;

    if (!create_child(h, &s_menu, 0, L"BUTTON", L"Menu", tab, 0,0,0,0, ID_MENU)) return FALSE;
    s_viewport = CreateWindowExW(WS_EX_CONTROLPARENT, CLS_PAGE, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                                 0,0,0,0,h,NULL,s_instance,NULL);
    if (!s_viewport) return FALSE;
    s_scrollbar = CreateWindowExW(0, L"SCROLLBAR", NULL, WS_CHILD | SBS_VERT,
                                  0,0,0,0,s_viewport,NULL,s_instance,NULL);
    if (!s_scrollbar || !SetWindowSubclass(s_scrollbar, scrollbar_proc, 1, 0)) return FALSE;
    DWORD panel = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    s_body = CreateWindowExW(WS_EX_CONTROLPARENT, CLS_PAGE, NULL, panel, 0,0,0,0,s_viewport,NULL,s_instance,NULL);
    if (!s_body) return FALSE;
    s_content = CreateWindowExW(WS_EX_CONTROLPARENT, CLS_PAGE, NULL, panel, 0,0,0,0,s_body,NULL,s_instance,NULL);
    if (!s_content) return FALSE;
    h = s_content;
    for (int i = 0; i < ARRAYSIZE(s_tabs); i++)
        if (!create_child(h, &s_tabs[i], 0, L"BUTTON", s_pages[s_general_pages[i]],
                          tab | BS_OWNERDRAW, 0,0,0,0, ID_GENERAL_TAB+i)) return FALSE;
    if (!create_child(h, &s_desktop_title, 0, L"STATIC", L"Desktop", WS_CHILD | SS_CENTERIMAGE,
                      0,0,0,0, -1)) return FALSE;
    s_children[s_child_count-1].font = FONT_HEADER;
    if (!create_child(h, &s_playback_title, 0, L"STATIC", L"Playback", WS_CHILD | SS_CENTERIMAGE,
                      0,0,0,0, -1)) return FALSE;
    s_children[s_child_count-1].font = FONT_HEADER;
    if (!build_monitor_controls(h)) return FALSE;
    if (!build_discover_controls(h)) return FALSE;

    if (!create_child(h, &s_heading, 0, L"STATIC", L"Presets",
            visible | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, 190, 77, 345, 32, 0))
        return FALSE;
    s_children[s_child_count - 1].font = FONT_TITLE;

    if (!create_accessible_label(h, &s_subtab_label, L"Settings page") ||
        !create_child(h, &s_subtab, 0, WC_COMBOBOXW, L"",
            combo, 557, 82, 197, 236, ID_SUBTAB) ||
        !create_child(h, &s_hint, 0, L"STATIC", L"",
            visible | SS_LEFT, 191, 117, 553, 31, 0) ||
        !create_accessible_label(h, &name, L"Section preset") ||
        !create_child(h, &s_section_preset, 0, WC_COMBOBOXW, L"",
            combo, 190, 150, 220, 150, ID_SECTION_PRESET) ||
        !create_child(h, &s_section_apply, 0, L"BUTTON", L"Use this preset",
            tab, 422, 149, 133, 27, ID_SECTION_APPLY))
        return FALSE;

    for (int i = 0; i < ARRAYSIZE(s_preset_buttons); i++)
        if (!create_child(h, &s_preset_buttons[i], 0, L"BUTTON", s_scene_presets[i].name,
                tab | BS_OWNERDRAW, 190 + (i % 2) * 288, 149 + (i / 2) * 46, 276, 42, ID_PRESET_BASE + i))
            return FALSE;
    if (!create_child(s_window, &s_set_scene, 0, L"BUTTON", L"Set wallpaper",
            tab | BS_OWNERDRAW, 406, 82, 143, 28, ID_SET_SCENE) ||
        !create_child(h, &s_save_tuning, 0, L"BUTTON", L"Save without applying",
            tab, 557, 82, 197, 28, ID_SAVE_TUNING) ||
        !create_accessible_label(h, &name, L"Saved presets") ||
        !create_child(h, &s_custom_presets, 0, WC_COMBOBOXW, L"",
            combo | CBS_SORT, 190, 383, 241, 146, ID_CUSTOM_PRESETS) ||
        !create_child(h, &s_custom_load, 0, L"BUTTON", L"Load",
            tab, 441, 382, 66, 26, ID_CUSTOM_LOAD) ||
        !create_child(h, &s_custom_open, 0, L"BUTTON", L"Open file…",
            tab, 540, 382, 101, 26, ID_CUSTOM_OPEN) ||
        !create_child(h, &s_custom_save, 0, L"BUTTON", L"Save preset…",
            tab, 651, 382, 103, 26, ID_CUSTOM_SAVE))
        return FALSE;
    SendMessageW(s_custom_presets, CB_SETCUEBANNER, 0, (LPARAM)L"Saved presets");

    for (int i = 0; i < SEARCH_PAGE_SIZE; i++)
        if (!create_child(h, &s_search_result_buttons[i], 0, L"BUTTON", L"",
                tab | BS_LEFT, 190, 153 + i * 29, 564, 26, ID_SEARCH_RESULT_BASE + i))
            return FALSE;
    if (!create_child(h, &s_search_previous, 0, L"BUTTON", L"Previous", tab, 190, 367, 94, 27, ID_SEARCH_PREVIOUS) ||
        !create_child(h, &s_search_page_label, 0, L"STATIC", L"",
            WS_CHILD | SS_CENTER | SS_CENTERIMAGE, 350, 367, 235, 27, ID_SEARCH_PAGE_LABEL) ||
        !create_child(h, &s_search_next, 0, L"BUTTON", L"Next", tab, 660, 367, 94, 27, ID_SEARCH_NEXT))
        return FALSE;

    if (!create_child(h, &s_size_label, 0, L"STATIC", L"Scene size",
            WS_CHILD | SS_CENTERIMAGE, 190, 155, 218, 28, 0) ||
        !create_child(h, &s_size_combo, 0, WC_COMBOBOXW, L"",
            combo, 430, 155, 234, 136, ID_SIZE_COMBO) ||
        !create_child(h, &s_legacy_defaults, 0, L"BUTTON", L"Apply full size profile",
            tab, 190, 205, 210, 30, ID_LEGACY_DEFAULTS))
        return FALSE;
    static const WCHAR *size_names[] = {L"Small", L"Medium", L"Large"};
    for (int i = 0; i < ARRAYSIZE(size_names); i++)
        if (SendMessageW(s_size_combo, CB_ADDSTRING, 0, (LPARAM)size_names[i]) < 0)
            return FALSE;
    if (!create_child(h, &s_live_page.master, 0, L"BUTTON", L"Use Live Conditions", check,
            190, 152, 300, 27, ID_LIVE_MASTER) ||
        !create_child(h, &s_live_page.query_label, 0, L"STATIC", L"&City or postal code", WS_CHILD,
            190, 183, 270, 21, -1) ||
        !create_child(h, &s_live_page.query, WS_EX_CLIENTEDGE, L"EDIT", L"", tab | ES_AUTOHSCROLL,
            190, 205, 244, 27, ID_LIVE_QUERY) ||
        !create_child(h, &s_live_page.search, 0, L"BUTTON", L"Search", tab,
            442, 205, 78, 27, ID_LIVE_SEARCH) ||
        !create_child(h, &s_live_page.results, WS_EX_CLIENTEDGE, L"LISTBOX", L"",
            tab | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 190, 240, 330, 88, ID_LIVE_RESULTS))
        return FALSE;
    SendMessageW(s_live_page.query, EM_SETLIMITTEXT, 119, 0);
    static const WCHAR *live_labels[] = {
        L"Follow weather", L"Follow season", L"Follow time of day", L"Follow cloud cover", L"Follow wind"
    };
    for (int i = 0; i < ARRAYSIZE(live_labels); i++)
        if (!create_child(h, &s_live_page.follow[i], 0, L"BUTTON", live_labels[i], check,
                540, 181 + 29 * i, 214, 27, ID_LIVE_FOLLOW + i)) return FALSE;
    if (!create_child(h, &s_live_page.status, 0, L"STATIC", L"", WS_CHILD | SS_NOPREFIX,
            190, 336, 564, 22, -1) ||
        !create_child(h, &s_live_page.effects, 0, L"STATIC", L"", WS_CHILD,
            190, 361, 564, 22, -1) ||
        !create_child(h, &s_live_page.credit, 0, L"STATIC", L"Weather by Open-Meteo. City data by GeoNames.", WS_CHILD,
            190, 386, 564, 22, -1) ||
        !create_child(h, &s_tree_lights, 0, L"BUTTON", L"Enable tree lights", check,
            190, 178, 360, 28, ID_TREE_LIGHTS) ||
        !create_child(h, &s_fps_defaults, 0, L"BUTTON", L"Restore FPS defaults", tab,
            190, 300, 177, 30, ID_FPS_DEFAULTS) ||
        !create_child(h, &s_wallpaper_enabled, 0, L"BUTTON", L"Enable animated wallpaper", check,
            190, 222, 400, 30, ID_WALLPAPER_ENABLED) ||
        !create_child(h, &s_run_at_startup, 0, L"BUTTON", L"Run at Windows startup", check,
            190, 257, 400, 30, ID_RUN_AT_STARTUP) ||
        !create_child(h, &s_screensaver_enabled, 0, L"BUTTON", L"Use AsciiWall as this account's screensaver",
            check, 190, 152, 535, 30, ID_SCREENSAVER_ENABLED) ||
        !create_child(h, &s_start_screensaver, 0, L"BUTTON", L"Start screensaver now", tab,
            190, 201, 195, 30, ID_START_SCREENSAVER) ||
        !create_child(h, &s_screensaver_hint, 0, L"STATIC",
            L"Use Windows Settings to change the idle timeout and sign-in options.",
            WS_CHILD | SS_LEFT, 190, 252, 564, 37, 0) ||
        !create_child(h, &s_mouse_interactions, 0, L"BUTTON", L"Enable mouse interactions",
            check, 190, 153, 564, 30, ID_MOUSE_INTERACTIONS) ||
        !create_child(h, &s_ground_trace_permanent, 0, L"BUTTON",
            L"Keep ground trails until the scene reloads", check, 190, 370, 564, 30, ID_GROUND_TRACE_PERMANENT))
        return FALSE;

    if (s_store_version && !create_child(h, &s_auto_update, 0, L"BUTTON", s_auto_update_label,
            check, 190, 342, 400, 30, ID_AUTO_UPDATE)) return FALSE;

    if (!create_child(h, &s_about_name, 0, L"STATIC", L"Hi, I\u2019m Volodymyr Mykhailiuk", WS_CHILD | SS_LEFT,
            190, 139, 564, 29, 0)) return FALSE;
    s_children[s_child_count - 1].font = FONT_HEADING;
    if (!create_child(h, &s_about_intro, 0, L"STATIC",
            L"I built AsciiWall for fun. It started with a little campfire behind my desktop icons and grew into a collection of scenes you can watch, play with, and make your own. Thanks for giving it a home on your desktop!",
            WS_CHILD | SS_LEFT, 190, 178, 548, 62, 0) ||
        !create_child(h, &s_about_support, 0, L"STATIC",
            L"If you\u2019ve enjoyed AsciiWall, a Store review or a GitHub star helps others find it.",
            WS_CHILD | SS_LEFT, 190, 248, 548, 34, 0) ||
        !create_child(h, &s_about_review, 0, L"BUTTON", L"Review on Microsoft Store", tab,
            190, 284, 218, 32, ID_ABOUT_REVIEW) ||
        !create_child(h, &s_about_github, 0, L"BUTTON", L"Star on GitHub", tab,
            420, 284, 160, 32, ID_ABOUT_GITHUB) ||
        !create_child(h, &s_about_feedback, 0, L"STATIC",
            L"Found a bug or have an idea for a new scene? I\u2019d love to hear from you.",
            WS_CHILD | SS_LEFT, 190, 333, 548, 30, 0) ||
        !create_child(h, &s_about_contact, 0, L"BUTTON", L"Contact me", tab,
            190, 366, 160, 32, ID_ABOUT_CONTACT)) return FALSE;

    SendMessageW(s_run_at_startup, BM_SETCHECK, s_startup_enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    if (!s_set_startup) {
        SetWindowTextW(s_run_at_startup, ASCIIWALL_DEV ? L"Run at Windows startup (disabled in DEV)" :
                       L"Run at Windows startup (unavailable)");
        EnableWindow(s_run_at_startup, FALSE);
    }
    SendMessageW(s_screensaver_enabled, BM_SETCHECK, s_screensaver_initial ? BST_CHECKED : BST_UNCHECKED, 0);
    if (!s_set_screensaver) {
        EnableWindow(s_screensaver_enabled, FALSE);
        SetWindowTextW(s_screensaver_hint, L"You can preview the screensaver in DEV. Your Windows selection stays unchanged.");
    }
    if (ASCIIWALL_DEV) EnableWindow(s_about_review, FALSE);

    // Tab through Desktop and Playback in visual order. The FPS controls
    // are inserted after Restore FPS defaults on the first visit to Screen.
    HWND order[] = { s_wallpaper_enabled, s_mouse_interactions, s_run_at_startup, s_auto_update, s_fps_defaults };
    HWND previous = s_tabs[ARRAYSIZE(s_tabs)-1];
    for (int i = 0; i < ARRAYSIZE(order); i++) {
        if (!order[i]) continue;
        SetWindowPos(order[i], previous, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        previous = order[i];
    }
    h = s_window;
    if (!create_child(h, &s_randomize, 0, L"BUTTON", L"Randomize",
            tab, 190, 425, 112, 29, ID_RANDOMIZE) ||
        !create_child(h, &s_reset, 0, L"BUTTON", L"Reset section",
            tab, 190, 425, 123, 29, ID_DEFAULTS) ||
        !create_child(h, &s_status, 0, L"STATIC", L"",
            visible | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, 328, 425, 217, 29, 0) ||
        !create_child(h, &s_save, 0, L"BUTTON", L"Save all",
            visible | WS_TABSTOP | BS_OWNERDRAW, 559, 425, 92, 29, ID_SAVE) ||
        !create_child(h, &s_cancel, 0, L"BUTTON", L"Cancel",
            visible | WS_TABSTOP, 662, 425, 92, 29, ID_CLOSE))
        return FALSE;

    for (int i = 0; i < s_child_count; i++)
        if (s_children[i].font != FONT_BODY)
            SendMessageW(s_children[i].window, WM_SETFONT, (WPARAM)s_fonts[s_children[i].font], FALSE);
    read_settings_draft();
    settings_remember_draft(&s_draft, draft_choices());
    s_monitors.share = s_monitors.saved_share = TRUE;
    s_monitors.editing = SIZE_MAX;
    s_monitors.shared = s_draft;
    s_monitors.shared_choices = draft_choices();
    EnableWindow(s_nav[CATEGORY_MONITORS], FALSE);
    refresh_monitor_rows(FALSE);
    initialize_search_targets();
    s_ready = TRUE;
    show_page(PAGE_DISCOVER);
    update_draft_status(NULL);
    return TRUE;
}

static const DWORD s_window_style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;

static void update_contrast(void) {
    HIGHCONTRASTW contrast = { .cbSize = sizeof contrast };
    s_high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON);
    BOOL dark = !s_high_contrast && settings_dark_mode();
    s_palette = settings_palette(dark, s_high_contrast);
    s_alchemy_title_color = dark ? RGB(255,195,102) : RGB(132,93,0);
    DwmSetWindowAttribute(s_window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
}

static SettingsAppearance appearance(void) {
    return (SettingsAppearance){ s_fonts, s_layout_dpi, s_high_contrast, &s_palette,
                                 s_high_contrast || s_keyboard_focus };
}

static COLORREF control_surface(HWND control) {
    if (GetParent(control) == s_window) return s_palette.rail;
    if (s_current_category == CATEGORY_GENERAL && s_current_page == PAGE_SCREEN) {
        if (control == s_wallpaper_enabled || control == s_mouse_interactions || control == s_run_at_startup ||
            control == s_auto_update || control == s_monitors.single_size_label) return s_palette.panel;
        for (int i = 0; i < SETTING_COUNT; i++)
            if (settings_definitions[i].page == PAGE_SCREEN &&
                (control == s_controls[i].label_hwnd || control == s_controls[i].track)) return s_palette.panel;
    }
    return s_palette.canvas;
}

static BOOL draw_button(const DRAWITEMSTRUCT *item) {
    if (item->CtlType != ODT_BUTTON) return FALSE;
    int id = item->CtlID;
    SettingsButton button;
    WCHAR label[64];
    if (id == ID_SET_SCENE || id == ID_DISCOVER_WALLPAPER || id == ID_WEATHER_SET || id == ID_SAVE) {
        GetWindowTextW(item->hwndItem,label,ARRAYSIZE(label));
        button = (SettingsButton){ .kind = SETTINGS_SAVE_BUTTON, .label = label,
            .active = id != ID_SAVE || !(campfire_detail() || catalog_detail()) };
    } else if (id == ID_CUSTOMIZE || id == ID_PRESETS) {
        button = (SettingsButton){ .kind = SETTINGS_TAB, .label = id == ID_CUSTOMIZE ? L"Customize" : L"Presets",
            .active = (id == ID_PRESETS) == (s_current_page == PAGE_PRESETS) };
    } else if (id >= ID_GENERAL_TAB && id < ID_GENERAL_TAB + ARRAYSIZE(s_tabs)) {
        int page = s_general_pages[id-ID_GENERAL_TAB];
        button = (SettingsButton){ .kind = SETTINGS_TAB, .label = s_pages[page], .active = page == s_current_page };
    } else if (id >= ID_NAV_BASE && id < ID_NAV_BASE + NAV_COUNT) {
        int category = id - ID_NAV_BASE;
        button = (SettingsButton){ .kind = SETTINGS_NAVIGATION, .label = s_categories[category],
            .active = category == (campfire_detail() ? CATEGORY_DISCOVER : s_current_category) };
    } else if (id >= ID_PRESET_BASE && id < ID_PRESET_BASE + ARRAYSIZE(s_preset_buttons)) {
        int preset = id - ID_PRESET_BASE;
        button = (SettingsButton){ .kind = SETTINGS_PRESET_CARD, .label = s_scene_presets[preset].name,
            .description = s_scene_presets[preset].description, .preset = s_scene_presets[preset].style,
            .active = preset == s_selected_preset };
    } else if (id == ID_STORE_CHECK) {
        button = (SettingsButton){ .kind = SETTINGS_VERSION_LINK, .label = s_subtitle };
    } else {
        return FALSE;
    }
    return settings_draw_button(appearance(), item, button);
}

static HBITMAP campfire_poster(void) {
    if (!s_discover.campfire && !s_monitors.custom_scene)
        s_discover.campfire = LoadBitmapW(s_instance, MAKEINTRESOURCEW(IDB_CAMPFIRE));
    return s_discover.campfire;
}

static void draw_discover_card(const DRAWITEMSTRUCT *item, size_t slot) {
    WallpaperItem tile = wallpaper_item(slot);
    HDC dc = item->hDC;
    int saved = SaveDC(dc);
    if (!saved) return;
    RECT bounds = item->rcItem, photo = bounds;
    BOOL active = !s_monitors.target_lost && s_monitors.active_count && tile.id == saved_wallpaper();
    BOOL hot = item->hwndItem == s_discover.hot || (item->itemState & ODS_SELECTED);
    BOOL focused = appearance().show_focus && (item->itemState & ODS_FOCUS);
    SetBkMode(dc, TRANSPARENT);
    SetDCBrushColor(dc, hot ? s_palette.selection : s_palette.canvas);
    FillRect(dc, &bounds, GetStockObject(DC_BRUSH));
    photo.bottom -= px(38);
    HBITMAP poster = slot ? load_poster(tile.entry) : campfire_poster();
    if (poster) discover_paint_thumbnail(dc, &photo, poster);
    else {
        SetDCBrushColor(dc, s_palette.panel);
        FillRect(dc, &photo, GetStockObject(DC_BRUSH));
        SelectObject(dc, s_fonts[FONT_BODY]);
        SetTextColor(dc, s_palette.muted);
        DrawTextW(dc, L"No preview available", -1, &photo, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    RECT name = bounds;
    name.top = photo.bottom;
    name.left += px(5);
    name.right -= px(5);
    if (active) {
        SelectObject(dc, s_fonts[FONT_SMALL]);
        SetTextColor(dc, hot ? s_palette.selected_text : s_palette.accent);
        DrawTextW(dc, wallpaper_playing(tile.id) ? L"\x2713 In use" : L"Assigned", -1, &name,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        name.right -= px(64);
    }
    SelectObject(dc, s_fonts[FONT_BODY]);
    SetTextColor(dc, hot ? s_palette.selected_text : s_palette.text);
    DrawTextW(dc, tile.title, -1, &name, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (active || hot || focused) {
        SetDCBrushColor(dc, focused ? s_palette.text : s_palette.accent);
        for (int i = 0; i < px(focused ? 3 : 2); i++) {
            FrameRect(dc, &bounds, GetStockObject(DC_BRUSH));
            InflateRect(&bounds, -1, -1);
        }
        if (focused) DrawFocusRect(dc, &bounds);
    }
    RestoreDC(dc, saved);
}

static BOOL replace_fonts(void) {
    HFONT fonts[FONT_COUNT];
    if (!settings_create_fonts(s_layout_dpi, fonts)) return FALSE;
    for (int i = 0; i < s_child_count; i++) {
        ChildLayout *c = &s_children[i];
        SendMessageW(c->window, WM_SETFONT, (WPARAM)fonts[c->font], FALSE);
        WCHAR klass[32];
        GetClassNameW(c->window, klass, ARRAYSIZE(klass));
        if (!wcscmp(klass, L"Edit"))
            SendMessageW(c->window, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(px(4),px(4)));
        if (c->width && GetParent(c->window) == s_content)
            SetWindowPos(c->window, NULL, px(c->x), px(c->y), px(c->width), px(c->height),
                         SWP_NOZORDER | SWP_NOACTIVATE);
    }
    for (int i = 0; i < FONT_COUNT; i++) {
        if (s_fonts[i]) DeleteObject(s_fonts[i]);
        s_fonts[i] = fonts[i];
    }
    return TRUE;
}

static void place(HWND child, int x, int y, int width, int height) {
    if (!child) return;
    SetWindowPos(child, NULL, px(x), px(y), max(1, px(x+width)-px(x)), max(1, px(y+height)-px(y)),
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

static int measured_width(HWND control, int minimum) {
    WCHAR label[160];
    int length = GetWindowTextW(control, label, ARRAYSIZE(label));
    HDC dc = GetDC(control);
    SIZE size = {0};
    HFONT previous = SelectObject(dc, s_fonts[FONT_BODY]);
    GetTextExtentPoint32W(dc, label, length, &size);
    SelectObject(dc, previous);
    ReleaseDC(control, dc);
    return max(minimum, MulDiv(size.cx, 96, s_layout_dpi) + 16);
}

static void arrange_screen(const SettingsLayout *l) {
    int left = l->left, right = l->right, width = right-left;
    int restore = measured_width(s_fps_defaults, 144);
    place(s_desktop_title, left, l->desktop-40, width, 32);
    place(s_playback_title, left, l->playback-44, width-restore, 32);
    place(s_fps_defaults, right-restore, l->playback-44, restore, 32);
    HWND checks[] = { s_wallpaper_enabled, s_mouse_interactions, s_run_at_startup, s_auto_update };
    for (int i = 0; i < l->desktop_rows; i++)
        place(checks[i], left+12, l->desktop+i*SETTINGS_ROW+6, width-24, 36);

    int y = l->playback;
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (settings_definitions[i].page != PAGE_SCREEN) continue;
        SettingControl *c = &s_controls[i];
        int start = l->stacked ? left+16 : left+max(164, width*42/100);
        int row = y + (l->stacked ? 32 : 0);
        place(c->label_hwnd, left+16, y+(l->stacked ? 4 : 8), max(140, start-left-24), 32);
        place(c->track, start, row+8, right-start-80, 32);
        place(c->value_hwnd, right-64, row+12, 48, 24);
        y = row + SETTINGS_ROW;
    }
    if (s_monitors.active_count == 1) {
        int combo = min(216, width-144);
        place(s_monitors.single_size_label, left+16, y+8, width-combo-40, 32);
        place(s_monitors.single_size, right-combo-16, y+9, combo, 240);
        y += SETTINGS_ROW;
    }
    place(s_hint, left, y+12, width, 36);
}

static int arrange_campfire(int page, int x, int y, int width) {
    if (page == PAGE_PRESETS) {
        int columns = width >= 480 ? 2 : 1;
        int cell = (width+8)/columns;
        for (int i = 0; i < PRESET_COUNT; i++)
            place(s_preset_buttons[i], x+(i%columns)*cell,y+(i/columns)*56,cell-8,48);
        y += ((PRESET_COUNT+columns-1)/columns)*56+8;
        place(s_custom_presets, x,y+4,width-88,172);
        place(s_custom_load, x+width-80,y,80,34);
        place(s_custom_open, x,y+44,(width-8)/2,34);
        place(s_custom_save, x+(width+8)/2,y+44,(width-8)/2,34);
        return y+78;
    }
    if (page == PAGE_LIVE) {
        place(s_live_page.master, x,y,width,32);
        place(s_live_page.query_label, x,y+40,width,22);
        place(s_live_page.query, x,y+68,width-100,30);
        place(s_live_page.search, x+width-92,y+66,92,34);
        place(s_live_page.results, x,y+108,width,96);
        y += 216;
        for (int i = 0; i < ARRAYSIZE(s_live_page.follow); i++, y+=36)
            place(s_live_page.follow[i], x,y,width,32);
        place(s_live_page.status, x,y,width,52);
        place(s_live_page.effects, x,y+56,width,84);
        place(s_live_page.credit, x,y+144,width,44);
        return y+188;
    }
    if (page == PAGE_SIZE) {
        place(s_size_label, x,y,112,32);
        place(s_size_combo, x+120,y+4,width-120,136);
        place(s_legacy_defaults, x,y+48,width,34);
        y += 96;
    }
    if (section_preset_index(page) >= 0) {
        place(s_section_preset, x,y+4,width-148,180);
        place(s_section_apply, x+width-140,y,140,34);
        y += 48;
    }
    if (page == PAGE_TREES && draft_season() == SEASON_WINTER) {
        place(s_tree_lights, x,y,width,32);
        y += 40;
    }
    if (page == PAGE_INTERACTION) {
        place(s_mouse_interactions, x,y,width,32);
        place(s_ground_trace_permanent, x,y+36,width,32);
        y += 80;
    }
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (settings_definitions[i].page != page || !setting_available(i)) continue;
        SettingControl *c = &s_controls[i];
        if (c->track) {
            place(c->label_hwnd, x,y,width,24);
            place(c->track, x,y+28,width-84,30);
            place(c->value_hwnd, x+width-72,y+29,72,28);
            y += 72;
        } else {
            place(c->label_hwnd, x,y,width/2,36);
            place(c->value_hwnd, x+width/2,y+5,width/2,160);
            y += 44;
        }
    }
    return y;
}

static int arrange_bouquet(int x, int y, int width) {
    place(s_discover.arrangement, x,y,width,32);
    y += 44;
    int base = DISCOVER_BOUQUET_BASE;
    place(s_discover.labels[base], x,y,108,32);
    place(s_discover.choices[base], x+116,y+4,width-116,142);
    y += 48;
    for (int i = 0; i < DISCOVER_BOUQUET_FIRST_SPECIES; i++, y+=56) {
        place(s_discover.labels[i], x,y,104,34);
        place(s_discover.sliders[i], x+108,y+2,width-164,32);
        place(s_discover.values[i], x+width-48,y,48,34);
    }
    place(s_discover.flowers, x,y,width,32);
    y += 40;
    for (int i = DISCOVER_BOUQUET_FIRST_SPECIES; i < base; i++) {
        int j = i-DISCOVER_BOUQUET_FIRST_SPECIES;
        place(s_discover.checkboxes[i], x+(j%2)*(width/2),y+(j/2)*40,width/2,32);
    }
    return y+160;
}

// A pinned column belongs to the stationary viewport. Never move its children
// against the scrolling page on wheel events. Short layouts scroll as a unit.
static void set_preview_parent(HWND parent) {
    HWND controls[] = { s_discover.image, s_discover.caption, s_discover.new_bouquet,
                        s_hint, s_save_tuning };
    for (size_t i = 0; i < ARRAYSIZE(controls); i++) {
        if (GetParent(controls[i]) == parent) continue;
        SetParent(controls[i], parent);
        SetWindowPos(controls[i], HWND_BOTTOM, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

static int position_preview(int left, int y, int width, BOOL side) {
    int w = side ? (width-24)/2 : min(width, 408);
    int h = w*9/16;
    int x = left + (side ? 0 : (width-w)/2);
    BOOL bouquet = bouquet_detail_open();
    BOOL caption_row = bouquet || (GetWindowLongW(s_discover.caption, GWL_STYLE) & WS_VISIBLE);
    int caption = y+h+8, hint = caption+(caption_row ? 48 : 0);
    int bottom = hint+112;
    set_preview_parent(side && bottom <= s_layout.footer-s_layout.top ? s_viewport : s_content);
    place(s_discover.image, x,y,w,h);
    place(s_discover.caption, x,caption,bouquet ? w-138 : w,34);
    if (bouquet) place(s_discover.new_bouquet, x+w-132,caption,132,34);
    place(s_save_tuning, x,hint+68,196,34);
    place(s_hint, x,hint,w,64);
    return bottom;
}

static int library_columns(int width) {
    return min(3,max(1,(width+16)/240));
}

static int arrange_catalog(int x, int y, int width) {
    if (bouquet_detail_open()) return arrange_bouquet(x,y,width);
    unsigned id = discover_wallpaper_id(s_discover.entry);
    if (id == ID_DISCOVER_LEGACY_ALCHEMY) {
        place(s_discover.title,x,y,width,32);
        y += 40;
    }
    place(s_discover.description,x,y,width,84);
    y += 96;
    if (id == IDR_DISCOVER_WORLD) {
        place(s_discover.new_world,x,y,156,34);
        place(s_discover.world_status,x,y+44,width,34);
        y += 88;
    }
    size_t count;
    const DiscoverOption *options = discover_options(s_discover.entry, &count);
    for (size_t i = 0; i < count; i++) {
        if (!options[i].label) continue;
        place(s_discover.labels[i],x,y,width,28);
        if (options[i].slider) {
            place(s_discover.sliders[i],x,y+30,width-72,32);
            place(s_discover.values[i],x+width-60,y+30,60,32);
        } else place(s_discover.choices[i],x,y+32,width,284);
        y += 76;
    }
    return y;
}

static int arrange_weather(int x, int y, int width) {
    place(s_discover.weather_layer,x,y,min(width,248),156);
    y += 40;
    int height = max(192,width*7/16);
    place(s_discover.weather_map,x,y,width,height);
    y += height+12;
    int cols = width < 424 ? 2 : 4;
    int cell = min(136,(width+8)/cols);
    for (int i = 0; i < 4; i++)
        place(s_discover.weather_buttons[i],x+i%cols*cell,y+i/cols*42,cell-8,34);
    y += 4/cols*42;
    place(s_discover.weather_reading,x,y,width,40);
    place(s_discover.weather_status,x,y+40,width,44);
    place(s_hint,x,y+88,width,52);
    return y+140;
}

static void arrange_directory(SettingsLayout *l, int bar, BOOL search) {
    int w = min(960,l->width-l->rail-2*l->pad-bar);
    int x = (l->width-l->rail-bar-w)/2, y = l->pad;
    place(s_heading,x,y,w,36);
    place(s_hint,x,y+44,w,44);
    y += 96;
    if (search) {
        for (int i = 0; i < SEARCH_PAGE_SIZE; i++)
            place(s_search_result_buttons[i],x,y+48*i,w,40);
        y += SEARCH_PAGE_SIZE*48;
        place(s_search_previous,x,y,96,34);
        place(s_search_page_label,x+100,y,w-200,34);
        place(s_search_next,x+w-96,y,96,34);
    } else {
        BOOL small = w < 544;
        place(s_monitors.share_button,x,y,w,32);
        place(s_monitors.wallpaper_label,x,y+42,140,32);
        place(s_monitors.wallpaper,x+(small?0:148),y+(small?76:45),small?w:w-148,300);
        y += small ? 124 : 96;
        for (int i = 0; i < MONITOR_ROWS; i++) {
            if (s_monitors.page*MONITOR_ROWS+i >= s_monitors.count) break;
            place(s_monitors.label[i],x,y,w,32);
            place(s_monitors.enable[i],x,y+36,148,32);
            place(s_monitors.current[i],x+154,y+36,140,32);
            int right = small ? x : x+w-236, row = y+(small ? 74 : 36);
            place(s_monitors.symbol_label[i],right,row,100,32);
            place(s_monitors.symbol_size[i],right+104,row+4,132,260);
            y += small ? 124 : 88;
        }
        place(s_monitors.identify,x,y,100,34);
        place(s_monitors.reassign,x+108,y,184,34);
        y += 44;
        place(s_monitors.previous,x,y,96,34);
        place(s_monitors.page_label,x+100,y,w-200,34);
        place(s_monitors.next,x+w-96,y,96,34);
    }
    l->content_height = y+36+l->pad;
}

// Keep layout coordinates relative to the whole page. Only the body clips
// and translates its contents, so fixed controls never move during scrolling.
static void page_parent(HWND control, HWND parent) {
    if (GetParent(control) == parent) return;
    SetParent(control, parent);
    // Windows reads the preceding static label as the combo's accessible name.
    HWND label = control == s_discover.displays ? s_discover.display_label :
                 control == s_subtab ? s_subtab_label : NULL;
    if (label) {
        SetParent(label, parent);
        SetWindowPos(control, label, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

static void arrange_library(SettingsLayout *l, int scrollbar) {
    int width = min(1120, l->width-l->rail-2*l->pad-scrollbar);
    int x = (l->width-l->rail-scrollbar-width)/2, y = l->pad;
    l->left = x;
    l->right = x+width;
    BOOL gallery = library_open();
    BOOL target = GetWindowLongW(s_discover.displays,GWL_STYLE) & WS_VISIBLE;
    BOOL narrow = width < 548 && target;
    int header = width - (target && !narrow ? 228 : 0);
    if (!gallery) place(s_discover.back, x,y,68,34);
    place(s_heading, x+(gallery ? 0 : 80),y,header-(gallery ? 0 : 80),36);
    if (target) place(s_discover.displays, narrow ? x : x+width-216,y+(narrow ? 46 : 4),narrow ? width : 216,224);
    y += narrow ? 92 : 56;
    int available = l->footer-l->top;
    s_body_top = y-8;
    BOOL side = !l->compact && width >= 700 && !(campfire_detail() && s_monitors.custom_scene);
    if (side && campfire_detail() && y+(width-24)/2*9/16+168 > available)
        side = FALSE;
    int shift = side ? (width-24)/2+24 : 0;
    int controls = y;
    if (campfire_detail()) {
        int tab_x = x+shift;
        BOOL pin = available >= y+56+64;
        HWND parent = pin ? s_viewport : s_content;
        page_parent(s_discover.customize, parent);
        page_parent(s_discover.presets, parent);
        place(s_discover.customize, tab_x,y,116,40);
        place(s_discover.presets, tab_x+124,y,94,40);
        controls += 56;
        if (pin) s_body_top = controls-8;
        if (s_current_page != PAGE_PRESETS) {
            BOOL pin_section = pin && available >= controls+44+88;
            page_parent(s_subtab, pin_section ? s_viewport : s_content);
            place(s_subtab, tab_x,controls,width-shift,340);
            controls += 44;
            if (pin_section) s_body_top = controls-8;
        }
        if (!side) y = controls;
    }
    if (gallery) {
        int cols = library_columns(width);
        int cell = (width+16)/cols;
        int height = (cell-16)*9/16+38;
        BOOL pin = available >= y+48+height+8;
        page_parent(s_discover.current, pin ? s_viewport : s_content);
        page_parent(s_hint, pin ? s_viewport : s_content);
        int link = measured_width(s_discover.current, 126);
        place(s_discover.current, x,y-8,min(link,width),34);
        place(s_hint, x+308,y-8,max(1,width-308),34);
        y += 48;
        if (pin) s_body_top = y-8;
        for (int i = 0; i < LIBRARY_SIZE; i++)
            place(s_discover.cards[i], x+(i%cols)*cell,y+(i/cols)*(height+16),cell-16,height);
        y += ((LIBRARY_SIZE+cols-1)/cols)*(height+16);
    } else if (map_detail()) {
        y = arrange_weather(x,y,width);
    } else if (campfire_detail() && s_monitors.custom_scene) {
        place(s_discover.description, x,y,width,42);
        place(s_hint, x,y+48,width,60);
        y = arrange_campfire(s_current_page,x,y+116,width);
    } else {
        int preview_bottom = position_preview(x,y,width,side);
        if (side && GetParent(s_discover.image) == s_viewport)
            s_body_left = x+shift-12;
        y = side ? controls : preview_bottom+16;
        y = campfire_detail() ? arrange_campfire(s_current_page,x+shift,y,width-shift)
                              : arrange_catalog(x+shift,y,width-shift);
        if (!s_body_left) y = max(y,preview_bottom);
    }
    l->content_height = y+l->pad;
}

static void arrange_content(int page) {
    const SettingsLayout *l = &s_layout;
    if (library_layout()) return;
    if (s_current_category != CATEGORY_GENERAL) return;
    int width = l->right-l->left;
    place(s_heading, l->left, l->pad, width, 34);
    int x = l->left;
    for (int i = 0; i < ARRAYSIZE(s_tabs); i++) {
        int tab = measured_width(s_tabs[i], 56);
        place(s_tabs[i], x, l->tab_line-40, tab, 40);
        x += tab + SETTINGS_GAP;
        InvalidateRect(s_tabs[i], NULL, TRUE);
    }
    if (page == PAGE_SCREEN) {
        arrange_screen(l);
        return;
    }
    int y = l->tab_line+24;
    place(s_hint, l->left, y, width, 36);
    if (page == PAGE_SCREENSAVER) {
        place(s_screensaver_enabled, l->left, y+48, width, 32);
        place(s_start_screensaver, l->left, y+96, 196, SETTINGS_BUTTON);
        place(s_screensaver_hint, l->left, y+152, width, 40);
    } else {
        place(s_about_name, l->left, y+36, width, 32);
        place(s_about_intro, l->left, y+76, width, l->stacked ? 112 : 64);
        if (l->stacked) y += 48;
        place(s_about_support, l->left, y+148, width, 36);
        place(s_about_review, l->left, y+188, 220, SETTINGS_BUTTON);
        if (l->stacked) y += 44;
        place(s_about_github, l->left+(l->stacked ? 0 : 232), y+188, 156, SETTINGS_BUTTON);
        place(s_about_feedback, l->left, y+244, width, 36);
        place(s_about_contact, l->left, y+284, 156, SETTINGS_BUTTON);
    }
}

static void scroll_to(int y) {
    int position = max(0, min(y, s_scroll_max));
    if (position == s_scroll) return;
    s_scroll = position;
    SetScrollPos(s_scrollbar, SB_CTL, s_scroll, s_high_contrast);
    InvalidateRect(s_scrollbar, NULL, FALSE);
    SetWindowPos(s_content, NULL, -px(s_body_left), -px(s_body_top)-s_scroll, 0, 0,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
}

static void reveal_control(HWND child) {
    if (!s_scroll_max || !child || GetParent(child) != s_content || !IsWindowVisible(child)) return;
    RECT r;
    GetWindowRect(child, &r);
    MapWindowPoints(NULL, s_content, (POINT *)&r, 2);
    int top = px(s_body_top);
    int margin = min(px(8), max(0, (s_page_size-(r.bottom-r.top))/2));
    if (r.top < top+s_scroll) scroll_to(r.top-top-margin);
    else if (r.bottom > top+s_scroll+s_page_size) scroll_to(r.bottom-top-s_page_size+margin);
}

static int active_page(void) {
    return s_current_category == CATEGORY_SEARCH ? -1 : s_current_page;
}

static void arrange_window(int page) {
    if (!s_ready) return;
    RECT client;
    GetClientRect(s_window, &client);
    if (!client.right || !client.bottom) return;
    int w = MulDiv(client.right, 96, s_layout_dpi), h = MulDiv(client.bottom, 96, s_layout_dpi);
    int bar = GetSystemMetricsForDpi(SM_CXVSCROLL, s_layout_dpi);
    BOOL changed = s_layout_page != page;
    s_layout_page = page;
    s_layout = settings_layout(w, h, MulDiv(bar, 96, s_layout_dpi), page == PAGE_SCREEN,
                                 s_monitors.active_count == 1, s_auto_update != NULL);
    SettingsLayout *l = &s_layout;
    if (page == PAGE_ABOUT) l->content_height = l->tab_line + (l->stacked ? 456 : 364);
    if (page == PAGE_SCREENSAVER) l->content_height = l->tab_line + 240;
    BOOL secondary = page == PAGE_PRESETS || (GetWindowLongW(s_reset,GWL_STYLE) & WS_VISIBLE);
    // Reserve the left action slot even before applying a wallpaper. The
    // return action can appear after Apply without moving the editor.
    const int return_width = 176, editor_actions = 88+148+80+2*SETTINGS_GAP;
    int footer_space = w-l->rail-2*l->pad;
    BOOL stack_return = catalog_detail() && footer_space < return_width+12+editor_actions;
    BOOL two_lines = (secondary && (l->stacked || (campfire_detail() && w-l->rail < 680))) ||
                     (catalog_detail() && !stack_return && footer_space < return_width+editor_actions+180);
    if (two_lines) l->footer -= 22;
    if (stack_return) l->footer -= SETTINGS_BUTTON+SETTINGS_GAP;
    HWND focused = GetFocus();
    ShowWindow(s_menu, l->compact ? SW_SHOWNA : SW_HIDE);
    if (l->compact) {
        place(s_menu, 12, 8, 80, 32);
        place(s_store_version, 100, 8, 84, 32);
        place(s_search_edit, 192, 10, w-204, 28);
    } else {
        place(s_search_edit, 12, 18, l->rail-24, 30);
        place(s_store_version, 16, h-46, 148, 32);
    }
    for (int i = 0; i < NAV_COUNT; i++) {
        if (!l->compact) place(s_nav[i], 12, 72+i*SETTINGS_NAV_STEP, l->rail-24, 40);
        ShowWindow(s_nav[i], l->compact ? SW_HIDE : SW_SHOWNA);
        if (focused == s_nav[i] && l->compact) SetFocus(s_menu);
    }
    if (!l->compact && focused == s_menu)
        SetFocus(s_current_category < NAV_COUNT ? s_nav[s_current_category] : campfire_detail() ? s_nav[0] : s_search_edit);
    update_monitor_tooltip();

    int y = h - (l->compact ? 52 : 60)/2 - SETTINGS_BUTTON/2;
    int left = l->rail + l->pad, right = w - l->pad;
    int save_width = w < 480 ? 84 : 124;
    BOOL editor = campfire_detail() || catalog_detail();
    int save_x = right - 80 - SETTINGS_GAP - save_width;
    if (editor) {
        int primary_x = right-88-148;
        place(campfire_detail() ? s_set_scene : map_detail() ? s_discover.weather_set : s_discover.wallpaper, primary_x,y,148,SETTINGS_BUTTON);
        save_width = 88;
        save_x = primary_x-SETTINGS_GAP-save_width;
    }
    place(s_cancel, right-80, y, 80, SETTINGS_BUTTON);
    place(s_save, save_x, y, save_width, SETTINGS_BUTTON);
    place(s_randomize, left, y, 124, SETTINGS_BUTTON);
    place(s_reset, left, y, 124, SETTINGS_BUTTON);
    int status_x = left + (secondary ? 140 : 0);
    if (catalog_detail()) {
        HWND restore = map_detail() ? s_discover.weather_restore : s_discover.restore;
        int row = stack_return ? y-SETTINGS_BUTTON-SETTINGS_GAP : y;
        place(restore, left, row, return_width, SETTINGS_BUTTON);
        status_x = left+return_width+16;
    }
    if (stack_return) place(s_status, status_x, y-SETTINGS_BUTTON-SETTINGS_GAP, right-status_x, SETTINGS_BUTTON);
    else if (two_lines) place(s_status, left, l->footer+4, right-left, 22);
    else place(s_status, status_x, y, save_x-status_x-12, SETTINGS_BUTTON);

    place(s_viewport, l->rail, l->top, w-l->rail, l->footer-l->top);
    s_body_left = 0;
    s_body_top = l->pad+40;
    page_parent(s_heading, s_viewport);
    page_parent(s_discover.back, s_viewport);
    page_parent(s_discover.displays, s_viewport);
    if (!library_layout() || library_open() || map_detail() || (campfire_detail() && s_monitors.custom_scene)) {
        set_preview_parent(s_content);
        if (!library_open()) page_parent(s_hint, s_content);
    }
    int scrollbar = MulDiv(bar,96,s_layout_dpi);
    if (library_layout()) arrange_library(l, scrollbar);
    else if (s_current_category != CATEGORY_GENERAL) {
        arrange_directory(l, scrollbar, s_current_category == CATEGORY_SEARCH);
        if (l->footer-l->top >= l->pad+164) {
            page_parent(s_hint, s_viewport);
            s_body_top = l->pad+92;
        }
    } else {
        BOOL pin = l->footer-l->top >= l->tab_line+72;
        for (int i = 0; i < ARRAYSIZE(s_tabs); i++)
            page_parent(s_tabs[i], pin ? s_viewport : s_content);
        if (pin) s_body_top = l->tab_line;
    }
    if (l->footer-l->top < s_body_top+44) {
        s_body_top = 0;
        page_parent(s_heading, s_content);
        page_parent(s_discover.back, s_content);
        page_parent(s_discover.displays, s_content);
    }
    RECT view;
    GetClientRect(s_viewport, &view);
    int height = max(view.bottom, px(l->content_height));
    s_scroll_max = height - view.bottom;
    if (changed) s_wheel = 0;
    s_scroll = changed ? 0 : min(s_scroll, s_scroll_max);
    int top = px(s_body_top), inset = px(s_body_left);
    s_page_size = max(1, view.bottom-top);
    int edge = view.right-(s_scroll_max ? bar : 0);
    SetWindowPos(s_body, HWND_BOTTOM, inset, top, edge-inset, s_page_size, SWP_NOACTIVATE);
    SetWindowPos(s_content, NULL, -inset, -top-s_scroll, edge, height, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(s_scrollbar, NULL, edge, top, bar, s_page_size, SWP_NOZORDER | SWP_NOACTIVATE |
                 (s_scroll_max ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    SCROLLINFO info = { .cbSize = sizeof info, .fMask = SIF_RANGE | SIF_PAGE | SIF_POS,
        .nMax = height-top-1, .nPage = s_page_size, .nPos = s_scroll };
    SetScrollInfo(s_scrollbar, SB_CTL, &info, s_high_contrast);
    InvalidateRect(s_scrollbar, NULL, FALSE);
    arrange_content(page);
    if (!changed) reveal_control(focused);
    InvalidateRect(s_content, NULL, TRUE);
    InvalidateRect(s_window, NULL, TRUE);
}

static BOOL scroll_wheel(WPARAM w) {
    if (!s_scroll_max) return FALSE;
    UINT lines = 3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    int step = lines == WHEEL_PAGESCROLL ? s_page_size : px(16) * min(lines, 100);
    s_wheel += GET_WHEEL_DELTA_WPARAM(w);
    scroll_to(s_scroll - s_wheel / WHEEL_DELTA * step);
    s_wheel %= WHEEL_DELTA;
    return TRUE;
}

static LRESULT CALLBACK content_control_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR combo) {
    if (m == WM_SETFOCUS) reveal_control(h);
    if (m == WM_MOUSELEAVE && s_discover.hot == h) {
        s_discover.hot = NULL;
        InvalidateRect(h, NULL, FALSE);
    }
    if (m == WM_MOUSEMOVE && library_open() && s_discover.hot != h &&
        GetDlgCtrlID(h) >= ID_DISCOVER_CARD && GetDlgCtrlID(h) < ID_DISCOVER_CARD+LIBRARY_SIZE) {
        TRACKMOUSEEVENT track = { sizeof track, TME_LEAVE, h };
        TrackMouseEvent(&track);
        if (s_discover.hot) InvalidateRect(s_discover.hot, NULL, FALSE);
        s_discover.hot = h;
        InvalidateRect(h, NULL, FALSE);
    }
    if (h == s_search_edit && !s_high_contrast && GetFocus() != h &&
        (m == WM_PAINT || m == WM_PRINTCLIENT) && !GetWindowTextLengthW(h)) {
        PAINTSTRUCT ps;
        HDC dc = m == WM_PAINT ? BeginPaint(h, &ps) : (HDC)w;
        RECT r;
        GetClientRect(h, &r);
        SetDCBrushColor(dc, s_palette.panel);
        FillRect(dc, &r, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, s_palette.edge);
        FrameRect(dc, &r, GetStockObject(DC_BRUSH));
        r.left += px(8);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, s_palette.muted);
        HFONT old = SelectObject(dc, s_fonts[FONT_BODY]);
        DrawTextW(dc, L"Search   Ctrl+F", -1, &r, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, old);
        if (m == WM_PAINT) EndPaint(h, &ps);
        return 0;
    }
    if (h == s_search_edit && (m == WM_SETFOCUS || m == WM_KILLFOCUS)) InvalidateRect(h, NULL, TRUE);
    if (combo && !s_high_contrast) {
        if (m == WM_PAINT || m == WM_PRINTCLIENT) {
            PAINTSTRUCT ps;
            HDC dc = m == WM_PAINT ? BeginPaint(h, &ps) : (HDC)w;
            settings_draw_combo(appearance(), h, dc);
            if (m == WM_PAINT) EndPaint(h, &ps);
            return 0;
        }
        if (m == WM_ERASEBKGND) return TRUE;
        if (m == WM_KILLFOCUS || m == WM_SETFOCUS || m == CB_SETCURSEL || m == WM_ENABLE ||
            m == WM_KEYDOWN || m == WM_LBUTTONUP || m == WM_MOUSEWHEEL || m == WM_COMMAND) {
            LRESULT result = DefSubclassProc(h, m, w, l);
            InvalidateRect(h, NULL, FALSE);
            return result;
        }
        if (m == WM_CTLCOLORLISTBOX) return SendMessageW(s_window, m, w, l);
    }
    return DefSubclassProc(h, m, w, l);
}

// Keep the native scroll range and high contrast behavior. The themed
// thumb uses the full track without arrow buttons and a wider hit target.
static RECT scroll_thumb(HWND bar) {
    RECT r;
    GetClientRect(bar, &r);
    int total = s_page_size+s_scroll_max;
    int length = min(r.bottom, max(px(24), MulDiv(r.bottom, s_page_size, max(1,total))));
    r.top = MulDiv(r.bottom-length, s_scroll, max(1,s_scroll_max));
    r.bottom = r.top+length;
    return r;
}

static LRESULT CALLBACK scrollbar_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    static int grab;
    static BOOL hot;
    if (s_high_contrast) return DefSubclassProc(h,m,w,l);
    switch (m) {
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: case WM_PRINTCLIENT: {
        PAINTSTRUCT ps;
        HDC dc = m == WM_PAINT ? BeginPaint(h,&ps) : (HDC)w;
        RECT track, thumb = scroll_thumb(h);
        GetClientRect(h,&track);
        SetDCBrushColor(dc, s_palette.canvas);
        FillRect(dc, &track, GetStockObject(DC_BRUSH));
        int width = px(hot || GetCapture() == h ? 9 : 6);
        thumb.left = (track.right-width)/2;
        thumb.right = thumb.left+width;
        HGDIOBJ pen = SelectObject(dc, GetStockObject(NULL_PEN));
        HGDIOBJ brush = SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, GetCapture() == h ? s_palette.accent : hot ? s_palette.muted : s_palette.edge);
        RoundRect(dc,thumb.left,thumb.top,thumb.right,thumb.bottom,width,width);
        SelectObject(dc,brush);
        SelectObject(dc,pen);
        if (m == WM_PAINT) EndPaint(h,&ps);
        return 0;
    }
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        RECT thumb = scroll_thumb(h);
        int y = (short)HIWORD(l);
        if (y < thumb.top || y >= thumb.bottom)
            scroll_to(s_scroll+(y < thumb.top ? -s_page_size : s_page_size));
        else {
            grab = y-thumb.top;
            SetCapture(h);
            InvalidateRect(h,NULL,FALSE);
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (!hot) {
            TRACKMOUSEEVENT track = { sizeof track, TME_LEAVE, h };
            hot = TrackMouseEvent(&track);
            InvalidateRect(h,NULL,FALSE);
        }
        if (GetCapture() == h) {
            RECT thumb = scroll_thumb(h);
            int travel = s_page_size-(thumb.bottom-thumb.top);
            if (travel > 0) scroll_to(MulDiv((short)HIWORD(l)-grab,s_scroll_max,travel));
        }
        return 0;
    case WM_LBUTTONUP: case WM_CANCELMODE:
        if (GetCapture() == h) ReleaseCapture();
        return 0;
    case WM_MOUSELEAVE: case WM_NCDESTROY:
        hot = FALSE;
        InvalidateRect(h,NULL,FALSE);
        break;
    case WM_CAPTURECHANGED:
        InvalidateRect(h,NULL,FALSE);
        return 0;
    case WM_MOUSEWHEEL:
        return SendMessageW(s_viewport,m,w,l);
    }
    return DefSubclassProc(h,m,w,l);
}

static LRESULT CALLBACK page_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEWHEEL:
        if (scroll_wheel(w)) return 0;
        break;
    case WM_HSCROLL:
        if (l && s_window) return SendMessageW(s_window, m, w, l);
        break;
    case WM_VSCROLL:
        if (h == s_viewport && (!l || (HWND)l == s_scrollbar)) {
            SCROLLINFO info = { .cbSize = sizeof info, .fMask = SIF_PAGE | SIF_TRACKPOS };
            GetScrollInfo(s_scrollbar, SB_CTL, &info);
            int position = s_scroll;
            switch (LOWORD(w)) {
            case SB_TOP: position = 0; break;
            case SB_BOTTOM: position = s_scroll_max; break;
            case SB_LINEUP: position -= px(24); break;
            case SB_LINEDOWN: position += px(24); break;
            case SB_PAGEUP: position -= (int)info.nPage; break;
            case SB_PAGEDOWN: position += (int)info.nPage; break;
            case SB_THUMBTRACK: case SB_THUMBPOSITION: position = info.nTrackPos; break;
            }
            scroll_to(position);
            return 0;
        }
        break;
    case WM_COMMAND: case WM_NOTIFY: case WM_DRAWITEM:
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX:
        if (s_window) return SendMessageW(s_window, m, w, l);
        break;
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: case WM_PRINTCLIENT: {
        PAINTSTRUCT ps;
        HDC dc = m == WM_PAINT ? BeginPaint(h, &ps) : (HDC)w;
        RECT client;
        GetClientRect(h, &client);
        SetDCBrushColor(dc, s_palette.canvas);
        FillRect(dc, &client, GetStockObject(DC_BRUSH));
        if (h == s_content && active_page() == PAGE_SCREEN)
            settings_draw_screen(appearance(), dc, &s_layout);
        if (m == WM_PAINT) EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

static void show_navigation_menu(void) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    for (int i = 0; i < NAV_COUNT; i++) {
        UINT flags = (i == (campfire_detail() ? CATEGORY_DISCOVER : s_current_category) ? MF_CHECKED : 0) | (IsWindowEnabled(s_nav[i]) ? 0 : MF_GRAYED);
        AppendMenuW(menu, flags, ID_NAV_BASE+i, s_categories[i]);
    }
    RECT r;
    GetWindowRect(s_menu, &r);
    int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                 r.left, r.bottom, 0, s_window, NULL);
    DestroyMenu(menu);
    if (command) SendMessageW(s_window, WM_COMMAND, command, 0);
}

static RECT fit_settings(HMONITOR monitor, UINT dpi) {
    MONITORINFO info = { .cbSize = sizeof info };
    GetMonitorInfoW(monitor, &info);
    RECT work = info.rcWork;
    RECT chrome = {0};
    AdjustWindowRectExForDpi(&chrome, s_window_style, FALSE, WS_EX_APPWINDOW, dpi);
    int width = min(work.right-work.left, MulDiv(1040, dpi, 96) + chrome.right-chrome.left);
    int height = min(work.bottom-work.top, MulDiv(664, dpi, 96) + chrome.bottom-chrome.top);
    int x = work.left + (work.right-work.left-width)/2, y = work.top + (work.bottom-work.top-height)/2;
    return (RECT){ x, y, x + width, y + height };
}

static void reflow(HWND window, HMONITOR monitor, UINT dpi, const RECT *suggested) {
    MONITORINFO info = { .cbSize = sizeof info };
    if (!GetMonitorInfoW(monitor, &info)) return;
    if (dpi != s_layout_dpi) {
        UINT previous = s_layout_dpi;
        s_layout_dpi = dpi;
        if (!replace_fonts()) s_layout_dpi = previous;
        SendMessageW(s_discover.tooltip, TTM_SETMAXTIPWIDTH, 0, px(280));
    }
    RECT work = info.rcWork;
    int width = min(work.right-work.left, suggested->right-suggested->left);
    int height = min(work.bottom-work.top, suggested->bottom-suggested->top);
    int x = max(work.left, min(suggested->left, work.right-width));
    int y = max(work.top, min(suggested->top, work.bottom-height));
    if (!IsIconic(window) && !IsZoomed(window))
        SetWindowPos(window, NULL, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    arrange_window(active_page());
    RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static LRESULT CALLBACK settings_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        s_window = h;
        s_keyboard_focus = FALSE;
        s_layout_dpi = GetDpiForWindow(h);
        update_contrast();
        if (!replace_fonts() || !build_controls(h)) return -1;
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *limits = (MINMAXINFO *)l;
        MONITORINFO info = { .cbSize = sizeof info };
        if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &info)) {
            UINT dpi = s_ready ? s_layout_dpi : GetDpiForWindow(h);
            limits->ptMinTrackSize.x = min(MulDiv(652,dpi,96), info.rcWork.right-info.rcWork.left);
            limits->ptMinTrackSize.y = min(MulDiv(340,dpi,96), info.rcWork.bottom-info.rcWork.top);
        }
        return 0;
    }
    case WM_SIZE:
        if (w != SIZE_MINIMIZED) arrange_window(active_page());
        return 0;
    case WM_MOUSEWHEEL:
        if (scroll_wheel(w)) return 0;
        break;
    case WM_DPICHANGED:
        close_display_identifiers();
        reflow(h, MonitorFromRect((RECT *)l, MONITOR_DEFAULTTONEAREST), HIWORD(w), (RECT *)l);
        return 0;
    case WM_DEVICECHANGE:
        if (w == DBT_DEVNODES_CHANGED) SetTimer(h, MONITOR_REFRESH_TIMER, 200, NULL);
        return TRUE;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        update_contrast();
        if (m == WM_DISPLAYCHANGE || (m == WM_SETTINGCHANGE && w == SPI_SETWORKAREA)) {
            close_display_identifiers();
            SetTimer(h, MONITOR_REFRESH_TIMER, 200, NULL);
            RECT current;
            if (GetWindowRect(h, &current)) {
                reflow(h, MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), GetDpiForWindow(h), &current);
                return 0;
            }
        }
        RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
        return 0;
    case WM_DRAWITEM:
        if (w == ID_DISCOVER_IMAGE) {
            const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *)l;
            HBITMAP image = campfire_detail() ? (s_discover.snapshot ? s_discover.snapshot : campfire_poster())
                : s_discover.variant ? s_discover.variant
                : cached_discover_thumbnail(s_discover.entry);
            if (image) discover_paint_thumbnail(item->hDC, &item->rcItem, image);
            else {
                SetDCBrushColor(item->hDC, s_palette.panel);
                FillRect(item->hDC, &item->rcItem, GetStockObject(DC_BRUSH));
            }
            return TRUE;
        }
        if (w >= ID_DISCOVER_CARD && w < ID_DISCOVER_CARD + LIBRARY_SIZE) {
            draw_discover_card((const DRAWITEMSTRUCT *)l, w - ID_DISCOVER_CARD);
            return TRUE;
        }
        return draw_button((DRAWITEMSTRUCT *)l);
    case WM_SETCURSOR:
        if (s_store_version && (HWND)w == s_store_version) {
            SetCursor(LoadCursorW(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_TIMER: {
        if (w == CAMPFIRE_PREVIEW_TIMER) { refresh_preview(); return 0; }
        if (w == ALCHEMY_START_TIMER) { poll_alchemy_start(); return 0; }
        if (w == DISCOVER_WORLD_TIMER) {
            show_world_status(s_current_page == PAGE_DISCOVER && s_discover.detail &&
                discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_WORLD);
            return 0;
        }
        if (w == MONITOR_IDENTIFY_TIMER) { close_display_identifiers(); return 0; }
        if (w == MONITOR_REFRESH_TIMER) {
            if (s_monitors.choosing_assignment) return 0;
            KillTimer(h, MONITOR_REFRESH_TIMER);
            refresh_monitor_rows(TRUE);
            if (s_current_category == CATEGORY_SEARCH) update_search_results();
            else if (s_current_page == PAGE_MONITORS && !s_monitors.available) show_page(PAGE_SCREEN);
            else { set_page_heading(s_current_page); show_page_controls(s_current_page); }
            update_draft_status(NULL);
            return 0;
        }
        if (w == LIVE_PAGE_TIMER) { poll_live_page(); return 0; }
        if (w != STORE_UPDATE_TIMER) break;
        if (s_store_version && IsWindowEnabled(h)) show_store_update(h, store_update_poll(h, !IsWindowEnabled(s_save)));
        return 0;
    }
    case STORE_UPDATE_RESULT:
        if (s_store_version) show_store_update(h, (StoreUpdateState)w);
        return 0;
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: case WM_PRINTCLIENT: {
        PAINTSTRUCT ps;
        HDC dc = m == WM_PAINT ? BeginPaint(h, &ps) : (HDC)w;
        settings_draw_chrome(appearance(), dc, &s_layout, s_store_version ? NULL : s_subtitle);
        if (m == WM_PAINT) EndPaint(h, &ps);
        return 0;
    }
    case WM_NOTIFY: {
        const NMCUSTOMDRAW *draw = (const NMCUSTOMDRAW *)l;
        if (draw && draw->hdr.code == NM_CUSTOMDRAW && draw->dwDrawStage == CDDS_PREPAINT &&
            settings_draw_control(appearance(), draw, control_surface(draw->hdr.hwndFrom),
                                  draw->hdr.hwndFrom == s_fps_defaults || draw->hdr.hwndFrom == s_discover.current))
            return CDRF_SKIPDEFAULT;
        break;
    }
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HWND child = (HWND)l;
        HDC dc = (HDC)w;
        COLORREF bg = m == WM_CTLCOLOREDIT || m == WM_CTLCOLORLISTBOX ? s_palette.panel : control_surface(child);
        COLORREF fg = child == s_hint || child == s_status ? s_palette.muted : s_palette.text;
        if (!IsWindowEnabled(child)) fg = s_high_contrast ? GetSysColor(COLOR_GRAYTEXT) : s_palette.muted;
        if (!s_high_contrast && child == s_discover.title &&
            discover_wallpaper_id(s_discover.entry) == ID_DISCOVER_LEGACY_ALCHEMY)
            fg = s_alchemy_title_color;
        SetBkMode(dc, OPAQUE);
        SetBkColor(dc, bg);
        SetTextColor(dc, fg);
        SetDCBrushColor(dc, bg);
        return (LRESULT)GetStockObject(DC_BRUSH);
    }
    case WM_HSCROLL: {
        size_t count;
        const DiscoverOption *options = discover_options(s_discover.entry, &count);
        for (size_t i = 0; l && i < count; i++) {
            if ((HWND)l != s_discover.sliders[i] || !options[i].slider) continue;
            int position = (int)SendMessageW((HWND)l, TBM_GETPOS, 0, 0);
            int value = options[i].min + position * options[i].step;
            show_discover_slider_value(i, &options[i], value);
            if (LOWORD(w) != TB_THUMBTRACK) change_discover_option(i, value);
            return 0;
        }
        for (int i = 0; i < SETTING_COUNT; i++) {
            SettingControl *control = &s_controls[i];
            if (l && (HWND)l == control->track) {
                int position = (int)SendMessageW(control->track, TBM_GETPOS, 0, 0);
                const SettingDefinition *definition = &settings_definitions[i];
                set_control_value(i, definition->min + position * definition->step);
                if (definition->page == PAGE_TREES) normalize_tree_range();
                update_effect_dependencies();
                show_page_hint(page_hint(s_current_page));
                if (definition->page != PAGE_SCREEN) clear_preset_selection();
                update_draft_status(NULL);
                break;
            }
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(w), notification = HIWORD(w);
        if (!s_window) return 0;
        if (library_open() && notification == BN_CLICKED &&
            id >= ID_DISCOVER_CARD && id < ID_DISCOVER_CARD + LIBRARY_SIZE) {
            open_library_slot(id - ID_DISCOVER_CARD);
            return 0;
        }
        if (notification == BN_CLICKED && id == ID_DISCOVER_BACK) {
            back_to_discover_gallery();
            return 0;
        }
        if (s_current_page == PAGE_DISCOVER && s_discover.detail && notification == CBN_SELCHANGE &&
            id == ID_WEATHER_LAYER && (HWND)l == s_discover.weather_layer) {
            LRESULT layer = SendMessageW(s_discover.weather_layer, CB_GETCURSEL, 0, 0);
            if (layer >= 0 && layer < WEATHER_LAYER_COUNT)
                weather_map_set_layer(s_discover.weather_map, (WeatherLayer)layer);
            return 0;
        }
        if (s_current_page == PAGE_DISCOVER && s_discover.detail && notification == BN_CLICKED &&
            id >= ID_WEATHER_ZOOM_IN && id <= ID_WEATHER_REFRESH) {
            weather_map_command(s_discover.weather_map, id - ID_WEATHER_ZOOM_IN);
            return 0;
        }
        if (s_current_page == PAGE_DISCOVER && s_discover.detail && notification == BN_CLICKED &&
            (id == ID_WEATHER_SET || id == ID_WEATHER_RESTORE) && discover_is_weather_map(s_discover.entry)) {
            set_discover_wallpaper(id == ID_WEATHER_SET ? ID_DISCOVER_WORLD_WEATHER : 0);
            return 0;
        }
        if (id == ID_DISPLAY_TARGET && notification == CBN_SELCHANGE) {
            select_monitor((size_t)SendMessageW(s_discover.displays, CB_GETCURSEL, 0, 0));
            return 0;
        }
        if (id == ID_CURRENT_WALLPAPER && notification == BN_CLICKED) {
            open_library_slot(current_slot());
            return 0;
        }
        if ((id == ID_CUSTOMIZE || id == ID_PRESETS) && notification == BN_CLICKED) {
            show_page(id == ID_CUSTOMIZE ? PAGE_LOOK : PAGE_PRESETS);
            SetFocus((HWND)l);
            return 0;
        }
        if (notification == BN_CLICKED && (id == ID_DISCOVER_WALLPAPER || id == ID_DISCOVER_RESTORE)) {
            unsigned wallpaper = discover_wallpaper_id(s_discover.entry);
            if ((wallpaper && discover_selection_available()) || id == ID_DISCOVER_RESTORE)
                set_discover_wallpaper(id == ID_DISCOVER_RESTORE ? 0 : wallpaper);
            return 0;
        }
        if (s_current_page == PAGE_DISCOVER && notification == BN_CLICKED && id == ID_DISCOVER_NEW_WORLD &&
            s_discover.detail && discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_WORLD) {
            s_discover.new_world_pending = TRUE;
            update_draft_status(L"New world pending");
            return 0;
        }
        if (s_current_category == CATEGORY_DISCOVER && s_discover.detail &&
            discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET && notification == BN_CLICKED) {
            if (id == ID_DISCOVER_NEW_BOUQUET) {
                const DiscoverPreferences *edited = &s_discover.drafts.entries[s_discover.entry].edited;
                change_discover_option(DISCOVER_BOUQUET_SEED,
                    discover_new_bouquet_seed(edited->values[DISCOVER_BOUQUET_SEED]));
                return 0;
            }
            if (id >= ID_DISCOVER_OPTION + DISCOVER_BOUQUET_FIRST_SPECIES &&
                id < ID_DISCOVER_OPTION + DISCOVER_BOUQUET_BASE) {
                size_t index = id - ID_DISCOVER_OPTION;
                if ((HWND)l == s_discover.checkboxes[index]) {
                    change_discover_option(index, checked((HWND)l));
                    return 0;
                }
            }
        }
        if (l && notification == CBN_SELCHANGE && id >= ID_DISCOVER_OPTION &&
            id < ID_DISCOVER_OPTION + DISCOVER_MAX_OPTIONS) {
            size_t index = id - ID_DISCOVER_OPTION, count;
            const DiscoverOption *options = discover_options(s_discover.entry, &count);
            LRESULT selection = SendMessageW((HWND)l, CB_GETCURSEL, 0, 0);
            if (index < count && (HWND)l == s_discover.choices[index] && !options[index].slider && selection >= 0)
                change_discover_option(index, options[index].min + (int)selection * options[index].step);
            return 0;
        }
        if (id == ID_MONITOR_WALLPAPER && notification == CBN_SELCHANGE) {
            LRESULT selected = SendMessageW(s_monitors.wallpaper, CB_GETCURSEL, 0, 0);
            LRESULT wallpaper = SendMessageW(s_monitors.wallpaper, CB_GETITEMDATA, selected, 0);
            if (selected >= 0 && wallpaper >= 0) set_wallpaper_draft((unsigned)wallpaper);
            return 0;
        }
        if (notification == BN_CLICKED && id == ID_MONITOR_SHARED) {
            keep_current_draft();
            s_monitors.share = checked(s_monitors.share_button);
            activate_scene_draft();
            show_monitor_controls(TRUE);
            update_draft_status(NULL);
            return 0;
        }
        if (notification == BN_CLICKED && (id == ID_MONITOR_PREVIOUS || id == ID_MONITOR_NEXT)) {
            if (id == ID_MONITOR_PREVIOUS && s_monitors.page) s_monitors.page--;
            else if (id == ID_MONITOR_NEXT && (s_monitors.page + 1) * MONITOR_ROWS < s_monitors.count)
                s_monitors.page++;
            show_monitor_controls(TRUE);
            return 0;
        }
        if (notification == BN_CLICKED && id == ID_MONITOR_REASSIGN) {
            reassign_monitor();
            return 0;
        }
        if (notification == BN_CLICKED && id == ID_MONITOR_IDENTIFY) {
            identify_displays();
            return 0;
        }
        if (notification == BN_CLICKED && id >= ID_MONITOR_ENABLE && id < ID_MONITOR_ENABLE + MONITOR_ROWS) {
            size_t index = s_monitors.page * MONITOR_ROWS + id - ID_MONITOR_ENABLE;
            if (index < s_monitors.count && s_monitors.rows[index].display.identity[0]) {
                MonitorRow *row = &s_monitors.rows[index];
                row->edit.profile.enabled = checked((HWND)l);
                row->edit.enabled_changed = row->edit.profile.enabled != row->saved_enabled;
                update_draft_status(NULL);
            }
            return 0;
        }
        if (notification == BN_CLICKED && id >= ID_MONITOR_CURRENT && id < ID_MONITOR_CURRENT + MONITOR_ROWS) {
            select_monitor(s_monitors.page * MONITOR_ROWS + id - ID_MONITOR_CURRENT);
            return 0;
        }
        if (notification == CBN_SELCHANGE && id == ID_SINGLE_SYMBOL_SIZE && s_monitors.active_count == 1) {
            set_symbol_size_draft(0, (HWND)l);
            return 0;
        }
        if (notification == CBN_SELCHANGE && id >= ID_MONITOR_SYMBOL_SIZE && id < ID_MONITOR_SYMBOL_SIZE + MONITOR_ROWS) {
            size_t index = s_monitors.page * MONITOR_ROWS + id - ID_MONITOR_SYMBOL_SIZE;
            set_symbol_size_draft(index, (HWND)l);
            return 0;
        }
        if (id == ID_LIVE_MASTER && notification == BN_CLICKED) {
            s_draft.live.enabled = checked(s_live_page.master);
            if (!s_draft.live.enabled) {
                live_city_search_cancel(&s_live_page.worker);
                s_live_page.search_message = NULL;
                SetTimer(s_window, LIVE_PAGE_TIMER, 2000, NULL);
            }
            update_live_page();
            update_draft_status(NULL);
            return 0;
        }
        if (id == ID_LIVE_SEARCH && notification == BN_CLICKED) {
            start_live_search();
            return 0;
        }
        if (id == ID_LIVE_RESULTS && notification == LBN_SELCHANGE && s_draft.live.enabled) {
            LRESULT row = SendMessageW(s_live_page.results, LB_GETCURSEL, 0, 0);
            if (row >= 0 && row < s_live_page.count) {
                s_draft.live.city = s_live_page.cities[row];
                s_live_page.search_message = NULL;
                update_live_page();
                update_draft_status(NULL);
            }
            return 0;
        }
        if (id >= ID_LIVE_FOLLOW && id < ID_LIVE_FOLLOW + ARRAYSIZE(s_live_page.follow) &&
            notification == BN_CLICKED && s_draft.live.enabled) {
            int index = id - ID_LIVE_FOLLOW;
            unsigned flag = 1U << index;
            if (checked(s_live_page.follow[index])) s_draft.live.follow |= flag;
            else s_draft.live.follow &= ~flag;
            update_live_page();
            update_draft_status(NULL);
            return 0;
        }
        if (id == ID_STORE_CHECK && notification == BN_CLICKED && s_store_version && (HWND)l == s_store_version) {
            s_manual_update = TRUE;
            show_store_update(h, store_update_begin(h, TRUE));
            return 0;
        }
        if (id == ID_SEARCH_EDIT && notification == EN_CHANGE) {
            if (s_clear_search) return 0;
            if (GetWindowTextLengthW(s_search_edit)) show_search();
            else if (s_current_category == CATEGORY_SEARCH) {
                show_page(s_current_page);
                SetFocus(s_search_edit);
            }
            return 0;
        }
        if (id == ID_MENU && notification == BN_CLICKED) {
            show_navigation_menu();
            return 0;
        }
        if (id >= ID_GENERAL_TAB && id < ID_GENERAL_TAB + ARRAYSIZE(s_tabs) && notification == BN_CLICKED) {
            show_page(s_general_pages[id-ID_GENERAL_TAB]);
            return 0;
        }
        if (id == ID_SUBTAB && notification == CBN_SELCHANGE) {
            int selected = (int)SendMessageW(s_subtab, CB_GETCURSEL, 0, 0);
            int page = page_for_category_index(s_current_category, selected);
            if (page >= 0 && page != s_current_page) {
                show_page(page);
                reveal_control(s_subtab);
            }
            return 0;
        }
        if (id == ID_SIZE_COMBO && notification == CBN_SELCHANGE) {
            apply_composition();
            update_effect_dependencies();
            clear_preset_selection();
            update_draft_status(NULL);
            return 0;
        }
        if (id == ID_SECTION_PRESET && notification == CBN_SELCHANGE) {
            EnableWindow(s_section_apply, SendMessageW(s_section_preset, CB_GETCURSEL, 0, 0) > 0);
            return 0;
        }
        if (id >= ID_NAV_BASE && id < ID_NAV_BASE + NAV_COUNT && notification == BN_CLICKED) {
            int category = id - ID_NAV_BASE;
            s_discover.query[0] = 0;
            if (category != s_current_category || category == CATEGORY_DISCOVER)
                show_page(page_for_category_index(category, 0));
            return 0;
        }
        if (id >= ID_PRESET_BASE && id < ID_PRESET_BASE + ARRAYSIZE(s_preset_buttons) && notification == BN_CLICKED) {
            apply_scene_preset(id - ID_PRESET_BASE);
            return 0;
        }
        if (HIWORD(w) == BN_CLICKED && LOWORD(w) == ID_SEARCH_PREVIOUS) {
            if (s_search_page > 0) {
                s_search_page--;
                render_search_page();
            }
            return 0;
        }
        if (HIWORD(w) == BN_CLICKED && LOWORD(w) == ID_SEARCH_NEXT) {
            int page_count = (s_search_match_count + SEARCH_PAGE_SIZE - 1) / SEARCH_PAGE_SIZE;
            if (s_search_page + 1 < page_count) {
                s_search_page++;
                render_search_page();
            }
            return 0;
        }
        if (HIWORD(w) == BN_CLICKED &&
            LOWORD(w) >= ID_SEARCH_RESULT_BASE &&
            LOWORD(w) < ID_SEARCH_RESULT_BASE + SEARCH_PAGE_SIZE) {
            int row = LOWORD(w) - ID_SEARCH_RESULT_BASE;
            int match = s_search_page * SEARCH_PAGE_SIZE + row;
            if (match < s_search_match_count)
                open_search_target(s_search_matches[match]);
            return 0;
        }
        unsigned value_index = (unsigned)id - ID_VALUE_BASE;
        if (value_index < SETTING_COUNT) {
            int index = (int)value_index;
            SettingControl *control = &s_controls[index];
            const SettingDefinition *definition = &settings_definitions[index];
            if (!control->track && notification == CBN_SELCHANGE) {
                int selected = (int)SendMessageW(control->value_hwnd, CB_GETCURSEL, 0, 0);
                if (selected >= 0) {
                    if (index == SETTING_SEASON && selected != draft_season())
                        SendMessageW(s_tree_lights, BM_SETCHECK, BST_UNCHECKED, 0);
                    if (index == SETTING_WEATHER)
                        set_control_value(index, SendMessageW(control->value_hwnd, CB_GETITEMDATA, selected, 0));
                    else
                        set_control_value(index, definition->min + selected * definition->step);
                    if (index == SETTING_SEASON || index == SETTING_WEATHER ||
                        !wcscmp(definition->key, L"time_of_day")) refresh_scene_page();
                    update_effect_dependencies();
                }
                clear_preset_selection();
                update_draft_status(NULL);
            }
            if (control->track && notification == EN_KILLFOCUS) commit_value_edit(index);
            if (control->track && notification == EN_CHANGE && !s_sync_value_text && GetFocus() == (HWND)l) {
                if (s_alchemy.save_draft) cancel_alchemy_start();
                EnableWindow(s_save, TRUE);
                if (campfire_detail()) {
                    schedule_preview();
                    update_caption();
                    EnableWindow(s_set_scene, TRUE);
                    if (!wallpaper_playing(0)) ShowWindow(s_save_tuning, SW_SHOWNA);
                }
                SetWindowTextW(s_status, L"Unsaved changes");
            }
            return 0;
        }
        if (notification != BN_CLICKED) return 0;
        switch (id) {
        case ID_SAVE: save_settings(); return 0;
        case ID_SET_SCENE:
            apply_wallpaper(0, wallpaper_playing(0) ? WALLPAPER_SAVE_TUNING : WALLPAPER_SET, NULL);
            return 0;
        case ID_SAVE_TUNING:
            apply_wallpaper(campfire_detail() ? 0 : discover_wallpaper_id(s_discover.entry),
                            WALLPAPER_SAVE_TUNING, NULL);
            return 0;
        case ID_ABOUT_REVIEW:
        case ID_ABOUT_GITHUB:
        case ID_ABOUT_CONTACT: {
            if (ASCIIWALL_DEV && id == ID_ABOUT_REVIEW) return 0;
            static const WCHAR *const links[] = {
                L"ms-windows-store://review/?ProductId=9NH80RSL0XN7",
                L"https://github.com/Vovanosa/ASCII-wall",
                L"https://github.com/Vovanosa/ASCII-wall/blob/main/ABOUT.md"
            };
            INT_PTR result = (INT_PTR)ShellExecuteW(h, L"open", links[id - ID_ABOUT_REVIEW],
                                                   NULL, NULL, SW_SHOWNORMAL);
            if (result <= 32 && id == ID_ABOUT_REVIEW)
                result = (INT_PTR)ShellExecuteW(h, L"open", L"https://apps.microsoft.com/detail/9NH80RSL0XN7",
                                               NULL, NULL, SW_SHOWNORMAL);
            if (result <= 32) show_page_hint(L"Could not open the link.");
            return 0;
        }
        case ID_CUSTOM_SAVE: browse_preset_file(TRUE); return 0;
        case ID_CUSTOM_OPEN: browse_preset_file(FALSE); return 0;
        case ID_CUSTOM_LOAD: use_custom_preset(); return 0;
        case ID_RANDOMIZE:
            randomize_settings();
            break;
        case ID_DEFAULTS:
            if (s_current_page == PAGE_SIZE) {
                SendMessageW(s_size_combo, CB_SETCURSEL, 0, 0);
                apply_composition();
                update_effect_dependencies();
            } else {
                reset_page_values(s_current_page, FALSE);
                refresh_scene_page();
                update_effect_dependencies();
            }
            break;
        case ID_LEGACY_DEFAULTS:
            apply_defaults();
            refresh_scene_page();
            break;
        case ID_SECTION_APPLY: {
            int section = section_preset_index(s_current_page);
            int choice = (int)SendMessageW(s_section_preset, CB_GETCURSEL, 0, 0) - 1;
            if (section >= 0 && choice >= 0 && choice < ARRAYSIZE(s_section_presets[section].names))
                apply_section_preset(section, choice);
            break;
        }
        case ID_FPS_DEFAULTS:
            apply_fps_defaults();
            break;
        case ID_START_SCREENSAVER:
            if (!s_start_screensaver_now || !s_start_screensaver_now())
                MessageBoxW(s_window, L"Could not start the AsciiWall screensaver. Make sure " ASCIIWALL_SAVER L" is beside the app.",
                            L"AsciiWall", MB_OK | MB_ICONERROR);
            return 0;
        case ID_CLOSE: DestroyWindow(h); return 0;
        case ID_TREE_LIGHTS:
            update_effect_dependencies();
            break;
        case ID_MOUSE_INTERACTIONS:
        case ID_GROUND_TRACE_PERMANENT:
            update_effect_dependencies();
            break;
        case ID_WALLPAPER_ENABLED:
        case ID_AUTO_UPDATE:
        case ID_RUN_AT_STARTUP:
        case ID_SCREENSAVER_ENABLED:
            break;
        default:
            return 0;
        }
        if (s_current_page != PAGE_SCREEN && s_current_page != PAGE_SCREENSAVER)
            clear_preset_selection();
        if (s_current_category != CATEGORY_SEARCH) show_page_hint(page_hint(s_current_page));
        update_draft_status(NULL);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_ENDSESSION:
        if (w && (l & ENDSESSION_CLOSEAPP) && !GetWindow(h, GW_OWNER)) DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        s_ready = FALSE;
        if (s_store_notice) DestroyWindow(s_store_notice);
        s_store_notice = NULL;
        close_display_identifiers();
        release_monitor_accessibility();
        KillTimer(h, LIVE_PAGE_TIMER);
        KillTimer(h, MONITOR_REFRESH_TIMER);
        KillTimer(h, DISCOVER_WORLD_TIMER);
        KillTimer(h, CAMPFIRE_PREVIEW_TIMER);
        weather_map_close(s_discover.weather_map);
        cancel_alchemy_start();
        live_city_search_cancel(&s_live_page.worker);
        store_update_cancel(h);
        if (s_store_tooltip) DestroyWindow(s_store_tooltip);
        if (s_monitors.tooltip) DestroyWindow(s_monitors.tooltip);
        if (s_discover.tooltip) DestroyWindow(s_discover.tooltip);
        s_window = NULL;
        return 0;
    case WM_NCDESTROY:
        s_window = NULL;
        s_status = NULL;
        s_store_version = s_store_tooltip = s_auto_update = NULL;
        s_manual_update = FALSE;
        free(s_monitors.rows);
        memset(&s_monitors, 0, sizeof s_monitors);
        release_discover_variant();
        discard_snapshot();
        if (s_discover.campfire) DeleteObject(s_discover.campfire);
        release_discover_thumbnails();
        memset(&s_discover, 0, sizeof s_discover);
        memset(&s_alchemy, 0, sizeof s_alchemy);
        memset(&s_live_page, 0, sizeof s_live_page);
        s_child_count = 0;
        s_current_category = -1;
        s_selected_preset = -1;
        for (int i = 0; i < SETTING_COUNT; i++)
            s_controls[i].label_hwnd = s_controls[i].track = s_controls[i].value_hwnd = NULL;
        for (int i = 0; i < FONT_COUNT; i++) {
            if (s_fonts[i]) DeleteObject(s_fonts[i]);
            s_fonts[i] = NULL;
        }
        s_layout_page = -2;
        s_layout = (SettingsLayout){0};
        s_scroll = s_scroll_max = s_wheel = 0;
        s_content = s_body = s_scrollbar = s_viewport = NULL;
        break;
    }
    return DefWindowProcW(h, m, w, l);
}

BOOL settings_ui_init(HINSTANCE instance) {
    s_instance = instance;
    INITCOMMONCONTROLSEX controls = { sizeof controls, ICC_BAR_CLASSES };
    if (!InitCommonControlsEx(&controls)) return FALSE;
    s_app_icon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!s_app_icon) s_app_icon = LoadIconW(NULL, IDI_APPLICATION);

    WNDCLASSEXW wc = { .cbSize = sizeof wc };
    wc.lpfnWndProc = page_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = CLS_PAGE;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return FALSE;
    wc.lpfnWndProc = settings_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = s_app_icon;
    wc.hIconSm = LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                           GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    wc.lpszClassName = CLS_SETTINGS;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return FALSE;
    return TRUE;
}

HWND settings_ui_show(HWND owner, const WCHAR *ini, SettingsReloadFn reload,
                      SettingsStartupFn set_startup, BOOL startup_enabled,
                      SettingsScreensaverFn set_screensaver, BOOL screensaver_enabled,
                      SettingsScreensaverStartFn start_screensaver, const SettingsDiscoverActions *discover) {
    if (s_window) {
        HWND active = s_store_notice ? s_store_notice : s_window;
        ShowWindow(active, SW_RESTORE);
        SetForegroundWindow(active);
        return s_window;
    }
    s_ini = ini;
    s_reload = reload;
    s_set_startup = set_startup;
    s_set_screensaver = set_screensaver;
    s_start_screensaver_now = start_screensaver;
    s_discover_actions = discover ? *discover : (SettingsDiscoverActions){0};
    s_startup_enabled = startup_enabled;
    s_screensaver_initial = screensaver_enabled;
    srand(GetTickCount() ^ GetCurrentProcessId());
    POINT cursor = {0};
    GetCursorPos(&cursor);
    HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    RECT r = fit_settings(monitor, GetDpiForSystem());
    HWND h = CreateWindowExW(WS_EX_APPWINDOW, CLS_SETTINGS, ASCIIWALL_LABEL L" Settings", s_window_style,
        r.left, r.top, r.right - r.left, r.bottom - r.top,
        owner, NULL, s_instance, NULL);
    if (!h) {
        MessageBoxW(owner, L"Could not create the settings window.", L"AsciiWall",
                    MB_OK | MB_ICONERROR);
        return NULL;
    }
    r = fit_settings(monitor, GetDpiForWindow(h));
    SetWindowPos(h, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(h, SW_SHOWNORMAL);
    UpdateWindow(h);
    if (s_auto_update && s_draft.saved_choices.automatic_updates) store_update_begin(h, FALSE);
    return h;
}

void settings_ui_open_screensaver(void) {
    if (!s_window || !IsWindowEnabled(s_window)) return;
    show_page(PAGE_SCREENSAVER);
    SetFocus(s_set_screensaver ? s_screensaver_enabled : s_start_screensaver);
}

void settings_ui_close(void) {
    if (s_window) DestroyWindow(s_window);
}

BOOL settings_ui_translate(MSG *message) {
    if (!s_window || (message->hwnd != s_window && !IsChild(s_window, message->hwnd)))
        return FALSE;
    BOOL keyboard = message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN;
    BOOL pointer = message->message == WM_LBUTTONDOWN || message->message == WM_LBUTTONDBLCLK ||
                   message->message == WM_RBUTTONDOWN || message->message == WM_MOUSEWHEEL;
    if ((keyboard || pointer) && s_keyboard_focus != keyboard) {
        s_keyboard_focus = keyboard;
        HWND focused = GetFocus();
        if (focused && IsChild(s_window, focused)) InvalidateRect(focused, NULL, FALSE);
    }
    if (message->message == WM_MOUSEWHEEL && s_scroll_max && message->hwnd != s_discover.weather_map) {
        WCHAR klass[40];
        GetClassNameW(message->hwnd, klass, ARRAYSIZE(klass));
        if (!wcscmp(klass, WC_LISTBOXW) ||
            (!wcscmp(klass, WC_COMBOBOXW) && SendMessageW(message->hwnd, CB_GETDROPPEDSTATE, 0, 0)) ||
            (!wcscmp(klass, TRACKBAR_CLASSW) && GetFocus() == message->hwnd)) return FALSE;
        return scroll_wheel(message->wParam);
    }
    if (message->message == WM_KEYDOWN) {
        int command = GetDlgCtrlID(message->hwnd);
        if (message->wParam == VK_RETURN && IsWindowEnabled(message->hwnd)) {
            WCHAR type[24];
            if (GetClassNameW(message->hwnd,type,ARRAYSIZE(type)) && !wcscmp(type,L"Button")) {
                SendMessageW(message->hwnd,BM_CLICK,0,0);
                return TRUE;
            }
        }
        if (library_open() && command >= ID_DISCOVER_CARD && command < ID_DISCOVER_CARD+LIBRARY_SIZE) {
            int slot = command-ID_DISCOVER_CARD;
            int cols = library_columns(s_layout.right-s_layout.left);
            int next = message->wParam == VK_LEFT ? slot-1 : message->wParam == VK_RIGHT ? slot+1 :
                       message->wParam == VK_UP ? slot-cols : message->wParam == VK_DOWN ? slot+cols :
                       message->wParam == VK_HOME ? 0 : message->wParam == VK_END ? LIBRARY_SIZE-1 : slot;
            if (next != slot) {
                SetFocus(s_discover.cards[max(0,min(next,LIBRARY_SIZE-1))]);
                return TRUE;
            }
        }
        if (message->wParam == VK_RETURN && message->hwnd == s_live_page.query) {
            start_live_search();
            return TRUE;
        }
        if (message->wParam == VK_RETURN && s_store_version && message->hwnd == s_store_version) {
            SendMessageW(message->hwnd, BM_CLICK, 0, 0);
            return TRUE;
        }
        if (message->wParam == VK_RETURN && GetFocus() == s_search_edit &&
            s_current_category == CATEGORY_SEARCH && s_search_match_count) {
            open_search_target(s_search_matches[s_search_page * SEARCH_PAGE_SIZE]);
            return TRUE;
        }
        if (message->wParam == VK_ESCAPE) {
            HWND focus = GetFocus();
            WCHAR name[20];
            if (focus && GetClassNameW(focus, name, ARRAYSIZE(name)) && !wcscmp(name, WC_COMBOBOXW)
                && SendMessageW(focus, CB_GETDROPPEDSTATE, 0, 0))
                return FALSE;
            if (campfire_detail() || (s_current_category == CATEGORY_DISCOVER && s_discover.detail)) {
                back_to_discover_gallery();
                return TRUE;
            }
            DestroyWindow(s_window);
            return TRUE;
        }
        if (GetKeyState(VK_CONTROL) < 0) {
            if (message->wParam == 'F') {
                SetFocus(s_search_edit);
                SendMessageW(s_search_edit, EM_SETSEL, 0, -1);
                return TRUE;
            }
            if (message->wParam == 'S' && IsWindowEnabled(s_save)) {
                save_settings();
                return TRUE;
            }
        }
    }
    return IsDialogMessageW(s_window, message);
}
