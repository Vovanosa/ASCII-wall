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
#include "settings_appearance.h"
#include "settings_preset.h"
#include "settings_resources.h"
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

#define CLS_SETTINGS L"AsciiWall.Settings"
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
#define ID_DISCOVER_PREVIOUS 555
#define ID_DISCOVER_NEXT 556
#define ID_DISCOVER_NEW_WORLD 557
#define ID_DISCOVER_NEW_BOUQUET 558
#define ID_DISCOVER_OPTION 582
#define ID_DISCOVER_CARD 570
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
#define ID_SECTION_PRESET 176
#define ID_SECTION_APPLY 177
#define ID_LEGACY_DEFAULTS 178
#define ID_CUSTOM_PRESETS 180
#define ID_CUSTOM_LOAD 181
#define ID_CUSTOM_OPEN 182
#define ID_CUSTOM_SAVE 183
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
#define SETTINGS_WIDTH 780
#define SETTINGS_HEIGHT 462
#define SEARCH_PAGE_SIZE 7
#define DISCOVER_PAGE_SIZE 3

enum { CATEGORY_PRESETS, CATEGORY_SCENE, CATEGORY_INTERACTION, CATEGORY_GENERAL, CATEGORY_MONITORS, CATEGORY_DISCOVER,
       CATEGORY_COUNT, CATEGORY_SEARCH = CATEGORY_COUNT };

typedef struct {
    HWND label_hwnd, input_label, track, value_hwnd;
    int first_child, child_count;
} SettingControl;

static SettingControl s_controls[SETTING_COUNT];
static SettingsDraft s_draft;

static const WCHAR *s_pages[PAGE_COUNT] = {
    L"Presets", L"Screen", L"Screensaver", L"Season and Weather", L"Live Conditions", L"Size", L"Sky", L"Stars", L"Precipitation", L"Fire",
    L"Trees and Lights", L"Ground and Effects", L"Interaction", L"Monitors", L"Discover", L"About"
};
static const WCHAR *s_categories[CATEGORY_COUNT] = {
    L"Presets", L"Scene", L"Interaction", L"System", L"Monitors", L"Discover"
};
static const WCHAR *s_page_hints[PAGE_COUNT] = {
    L"Choose a look, then save to change your wallpaper.",
    L"Set the frame rate for plugged-in and battery operation.",
    L"Choose AsciiWall for this Windows account or start the screensaver now.",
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
    L"Choose a scene and symbol size for each display. Smaller symbols fit more detail.",
    L"Explore animated puzzles, experiments, and the world weather map.",
    L""
};
enum { PRESET_CLASSIC, PRESET_QUIET_NIGHT, PRESET_SNOWSTORM, PRESET_WINTER_SUNSET,
       PRESET_SPRING_SHOWER, PRESET_SPRING_AFTERNOON, PRESET_SUMMER_DAY, PRESET_SUMMER_RAIN,
       PRESET_AUTUMN_GLOW, PRESET_AUTUMN_DRIZZLE, PRESET_COUNT };
static HWND s_window, s_subtab, s_tree_lights, s_fps_defaults, s_size_combo;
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
    int saved_symbol_size;
    unsigned saved_wallpaper;
} MonitorRow;

static struct {
    MonitorRow *rows;
    size_t count, active_count, selected, editing, page;
    SettingsDraft shared;
    SettingsChoices shared_choices;
    BOOL share, saved_share, available, choosing_assignment;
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
    HWND cards[DISCOVER_PAGE_SIZE], previous, next, page_number;
    HWND image, title, description, back, wallpaper, restore, target, new_world, world_status, new_bouquet;
    HWND checkboxes[DISCOVER_MAX_OPTIONS];
    HWND weather_map, weather_status, weather_reading, weather_buttons[4], weather_set, weather_restore, weather_layer;
    HWND tooltip, tooltip_target;
    HWND labels[DISCOVER_MAX_OPTIONS], sliders[DISCOVER_MAX_OPTIONS];
    HWND choices[DISCOVER_MAX_OPTIONS], values[DISCOVER_MAX_OPTIONS];
    DiscoverPoster *posters;
    HBITMAP variant;
    size_t entry, page, poster_count;
    DiscoverDrafts drafts;
    BOOL detail;
} s_discover;

static struct {
    LegacyVisualizerStart *start;
    WCHAR display_identity[ARRAYSIZE(((DesktopDisplay *)0)->identity)];
    BOOL save_draft, shared;
} s_alchemy;

static HWND s_custom_presets, s_custom_load, s_custom_open, s_custom_save;
static HWND s_nav[CATEGORY_COUNT], s_preset_buttons[PRESET_COUNT];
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
static BOOL s_manual_update;
static HFONT s_fonts[FONT_COUNT];
static HBRUSH s_background_brush;
static HICON s_app_icon;
static const COLORREF s_background_color = RGB(247, 249, 252);
static const COLORREF s_alchemy_title_color = RGB(132, 93, 0);
static const WCHAR s_alchemy_warning[] =
    L"High RAM usage. Requires Windows Media Player Legacy libraries, which may be unavailable on this PC.";
static const WCHAR s_subtitle[] = L"v" WIDEN_LITERAL(ASCIIWALL_VERSION);
static const WCHAR s_check_prompt[] = L"Click to check for updates";
static const WCHAR s_auto_update_label[] = L"Check for and install updates automatically";
static const WCHAR s_store_deferred[] = L"Microsoft Store couldn't install the update automatically right now.";
static HWND s_store_notice;
// Eight built-in actions, up to three monitor controls, and automatic updates.
enum { SEARCH_EXTRA_COUNT = 13 + DISCOVER_CATALOG_SIZE };
static SearchTarget s_search_targets[SETTING_COUNT + SEARCH_EXTRA_COUNT];
static int s_search_target_count;
static int s_search_matches[SETTING_COUNT + SEARCH_EXTRA_COUNT];
static int s_search_match_count, s_search_page;

static int px(int v) { return MulDiv(v, s_layout_dpi, 96); }
static void update_draft_status(const WCHAR *message);
static void clear_preset_selection(void);
static BOOL create_value_controls(HWND parent, int page);
static void layout_page_controls(int page);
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

static const WCHAR *page_hint(int page) {
    int weather = (int)s_draft.values[SETTING_WEATHER].draft;
    switch (page) {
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

static void commit_value_edit(int index) {
    SettingControl *c = &s_controls[index];
    WCHAR text[64], *end = NULL;
    GetWindowTextW(c->value_hwnd, text, ARRAYSIZE(text));
    double value = wcstod(text, &end);
    BOOL parsed = end && end != text;
    while (end && iswspace(*end)) end++;
    if (!parsed || *end != 0 || !isfinite(value)) {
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
    if (page >= PAGE_LOOK && page <= PAGE_GROUND) return CATEGORY_SCENE;
    return CATEGORY_INTERACTION;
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

static size_t discover_page_count(void) {
    return (discover_count() + DISCOVER_PAGE_SIZE - 1) / DISCOVER_PAGE_SIZE;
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

static void cache_discover_page(void) {
    if (!s_discover.posters) {
        size_t count = discover_count();
        s_discover.posters = calloc(count, sizeof *s_discover.posters);
        if (!s_discover.posters) return;
        s_discover.poster_count = count;
    }
    size_t first = s_discover.page * DISCOVER_PAGE_SIZE;
    size_t end = min(first + DISCOVER_PAGE_SIZE, s_discover.poster_count);
    for (size_t entry = first; entry < end; entry++) {
        DiscoverPoster *poster = &s_discover.posters[entry];
        if (poster->loaded) continue;
        poster->image = discover_thumbnail(entry);
        poster->loaded = TRUE;
    }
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

static void show_discover_controls(BOOL visible) {
    BOOL gallery = visible && !s_discover.detail;
    BOOL detail = visible && s_discover.detail;
    BOOL bouquet_detail = detail && discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET;
    if (!detail) release_discover_variant();
    BOOL alchemy_detail = detail && discover_wallpaper_id(s_discover.entry) == ID_DISCOVER_LEGACY_ALCHEMY;
    if (!alchemy_detail && !s_alchemy.save_draft) cancel_alchemy_start();
    HWND warning_target = alchemy_detail ? s_discover.title : NULL;
    if (visible) cache_discover_page();
    size_t first = s_discover.page * DISCOVER_PAGE_SIZE;
    for (size_t i = 0; i < DISCOVER_PAGE_SIZE; i++) {
        HWND card = s_discover.cards[i];
        size_t entry = first + i;
        BOOL present = gallery && entry < discover_count();
        if (present) {
            SetWindowTextW(card, discover_name(entry));
            InvalidateRect(card, NULL, FALSE);
            if (discover_wallpaper_id(entry) == ID_DISCOVER_LEGACY_ALCHEMY) warning_target = card;
        }
        ShowWindow(card, present ? SW_SHOW : SW_HIDE);
    }
    set_discover_tooltip(warning_target);
    size_t pages = discover_page_count();
    int pagination = gallery && pages > 1 ? SW_SHOW : SW_HIDE;
    ShowWindow(s_discover.previous, pagination);
    ShowWindow(s_discover.next, pagination);
    ShowWindow(s_discover.page_number, pagination);
    EnableWindow(s_discover.previous, s_discover.page > 0);
    EnableWindow(s_discover.next, s_discover.page + 1 < pages);
    if (pagination == SW_SHOW) {
        WCHAR label[56];
        swprintf(label, ARRAYSIZE(label), L"Page %zu of %zu", s_discover.page + 1, pages);
        SetWindowTextW(s_discover.page_number, label);
    }
    int show = detail ? SW_SHOW : SW_HIDE;
    BOOL weather = detail && discover_is_weather_map(s_discover.entry);
    int preview = detail && !weather ? SW_SHOW : SW_HIDE;
    ShowWindow(s_discover.image, preview);
    ShowWindow(s_discover.title, preview);
    ShowWindow(s_discover.description, bouquet_detail ? SW_HIDE : preview);
    ShowWindow(s_discover.new_bouquet, bouquet_detail ? SW_SHOW : SW_HIDE);
    ShowWindow(s_discover.back, show);
    if (weather) {
        WeatherCamera camera;
        if (!weather_map_camera(s_discover.weather_map, &camera)) camera = saved_weather_camera();
        if (!weather_map_open(s_discover.weather_map, s_discover.weather_status, s_discover.weather_reading, s_ini, camera))
            SetWindowTextW(s_discover.weather_status, L"Could not open the weather map.");
        SendMessageW(s_discover.weather_layer, CB_SETCURSEL, camera.layer, 0);
    } else weather_map_close(s_discover.weather_map);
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
    if (detail && !available)
        SetWindowTextW(s_discover.description, L"Enable Windows Media Player Legacy in Windows Optional Features to use Alchemy.");
    BOOL starting = alchemy_detail && s_alchemy.start && !s_alchemy.save_draft;
    EnableWindow(s_discover.wallpaper, available && !starting);
    SetWindowTextW(s_discover.wallpaper, starting ? L"Starting Alchemy\x2026" : L"Set wallpaper");
    ShowWindow(s_discover.wallpaper, can_set && !weather ? SW_SHOW : SW_HIDE);
    ShowWindow(s_discover.target, can_set && !weather ? SW_SHOW : SW_HIDE);
    ShowWindow(s_discover.weather_set, weather_show);
    WeatherCamera camera;
    EnableWindow(s_discover.weather_set, weather && can_set && weather_map_camera(s_discover.weather_map, &camera));
    BOOL assigned = FALSE;
    if (can_set) {
        const MonitorRow *row = &s_monitors.rows[s_monitors.selected];
        WCHAR label[180];
        if (s_monitors.saved_share && s_monitors.active_count > 1)
            wcscpy(label, L"Wallpaper on all enabled displays");
        else swprintf(label, ARRAYSIZE(label), L"Wallpaper on %ls", row->display.name);
        SetWindowTextW(s_discover.target, label);
        unsigned assigned_wallpaper = s_monitors.saved_share ? s_monitors.saved_shared_wallpaper : row->saved_wallpaper;
        assigned = discover_wallpaper_entry(assigned_wallpaper) != SIZE_MAX;
    }
    ShowWindow(s_discover.restore, assigned && !weather ? SW_SHOW : SW_HIDE);
    ShowWindow(s_discover.weather_restore, assigned && weather ? SW_SHOW : SW_HIDE);
}

static void open_discover_entry(size_t entry) {
    if (entry >= discover_count()) return;
    s_discover.entry = entry;
    s_discover.page = entry / DISCOVER_PAGE_SIZE;
    s_discover.detail = TRUE;
    SetWindowTextW(s_discover.title, discover_name(entry));
    SetWindowTextW(s_discover.description, discover_description(entry));
    if (discover_is_weather_map(entry)) {
        SetWindowTextW(s_heading, discover_name(entry));
        show_page_hint(discover_description(entry));
    } else if (discover_wallpaper_id(entry) == IDR_DISCOVER_BOUQUET) {
        show_page_hint(discover_description(entry));
    }
    configure_discover_options();
    show_discover_controls(TRUE);
    refresh_discover_variant();
    SetFocus(s_discover.back);
}

static void back_to_discover_gallery(void) {
    s_discover.detail = FALSE;
    set_page_heading(PAGE_DISCOVER);
    show_page_hint(page_hint(PAGE_DISCOVER));
    show_discover_controls(TRUE);
    SetFocus(s_discover.cards[s_discover.entry % DISCOVER_PAGE_SIZE]);
}

static void show_page_controls(int page) {
    if (page >= 0) layout_page_controls(page);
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
    ShowWindow(s_mouse_interactions, page == PAGE_INTERACTION ? SW_SHOW : SW_HIDE);
    ShowWindow(s_ground_trace_permanent, page == PAGE_INTERACTION ? SW_SHOW : SW_HIDE);
    ShowWindow(s_size_label, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    show_live_page(page == PAGE_LIVE);
    show_monitor_controls(page == PAGE_MONITORS);
    show_discover_controls(page == PAGE_DISCOVER);
    ShowWindow(s_size_combo, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    ShowWindow(s_legacy_defaults, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    for (int i = 0; i < ARRAYSIZE(s_preset_buttons); i++)
        ShowWindow(s_preset_buttons[i], page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_presets, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_load, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_open, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_save, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_randomize, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    BOOL can_reset = page > PAGE_SCREENSAVER && page <= PAGE_INTERACTION && page != PAGE_LIVE;
    if (page == PAGE_WEATHER && s_draft.values[SETTING_WEATHER].draft == WEATHER_CLEAR) can_reset = FALSE;
    ShowWindow(s_reset, can_reset ? SW_SHOW : SW_HIDE);
    configure_section_presets(page);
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
    if (!create_value_controls(s_window, page)) {
        show_page_hint(L"Could not open this settings page.");
        return;
    }
    if (page == PAGE_DISCOVER) s_discover.detail = FALSE;
    int category = category_for_page(page);
    s_current_page = page;
    if (s_current_category != category) configure_page_list(category, page);
    else SendMessageW(s_subtab, CB_SETCURSEL, category_index_for_page(page), 0);
    s_current_category = category;
    ShowWindow(s_subtab, category == CATEGORY_GENERAL || category == CATEGORY_SCENE ? SW_SHOW : SW_HIDE);
    s_clear_search = TRUE;
    SetWindowTextW(s_search_edit, L"");
    s_clear_search = FALSE;
    set_page_heading(page);
    show_page_controls(page);
    if (page == PAGE_PRESETS) reload_custom_presets();
    hide_search_controls();
    SetWindowTextW(s_hint, page_hint(page));
    update_effect_dependencies();
    for (int i = 0; i < CATEGORY_COUNT; i++) InvalidateRect(s_nav[i], NULL, TRUE);
}

static void refresh_scene_page(void) {
    if (s_current_category != CATEGORY_SCENE && s_current_category != CATEGORY_INTERACTION) return;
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
        .category_label = s_categories[category_for_page(page)],
        .page = page, .control_index = control_index, .command_id = command_id,
    };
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
        add_search_target(L"monitors current scene", L"Monitors and shared scenes", PAGE_MONITORS, -1, ID_MONITOR_SHARED);
        add_search_target(L"symbol_size font size", L"Symbol size", PAGE_MONITORS, -1, ID_MONITOR_SYMBOL_SIZE);
    }
    if (s_monitors.active_count == 1)
        add_search_target(L"symbol_size font size", L"Symbol size", PAGE_SCREEN, -1, ID_SINGLE_SYMBOL_SIZE);
    for (size_t i = 0; i < discover_count(); i++)
        add_search_target(discover_search_terms(i), discover_name(i), PAGE_DISCOVER, -1, (int)i);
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
        swprintf(display, ARRAYSIZE(display), L"%ls  -  %ls > %ls",
                 target->label, target->category_label, target->page_label);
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
    for (int i = 0; i < CATEGORY_COUNT; i++) InvalidateRect(s_nav[i], NULL, TRUE);
}

static void open_search_target(int target_index) {
    if (target_index < 0 || target_index >= s_search_target_count) return;
    SearchTarget *target = &s_search_targets[target_index];
    show_page(target->page);
    if (target->page == PAGE_DISCOVER) {
        open_discover_entry((size_t)target->command_id);
        if (IsWindowVisible(s_discover.weather_set) && IsWindowEnabled(s_discover.weather_set))
            SetFocus(s_discover.weather_set);
        else if (IsWindowVisible(s_discover.wallpaper) && IsWindowEnabled(s_discover.wallpaper))
            SetFocus(s_discover.wallpaper);
        return;
    }
    HWND focus = target->control_index >= 0
        ? s_controls[target->control_index].value_hwnd
        : GetDlgItem(s_window, target->command_id);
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
    const WCHAR *name = page_label(page);
    if (s_monitors.editing < s_monitors.count &&
        (page == PAGE_PRESETS || (page >= PAGE_LOOK && page <= PAGE_INTERACTION))) {
        WCHAR title[220];
        swprintf(title, ARRAYSIZE(title), L"%ls · %ls", name,
                 s_monitors.rows[s_monitors.editing].display.name);
        SetWindowTextW(s_heading, title);
    } else {
        SetWindowTextW(s_heading, name);
    }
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
    size_t count = 0, selected = 0;
    for (size_t i = 0; i < displays.count; i++) {
        DesktopDisplay *display = &displays.items[i];
        const MonitorProfile *profile = monitor_profile_find(&profiles, display->identity);
        size_t previous = monitor_row_index(s_monitors.rows, s_monitors.count, display->identity, display->device);
        MonitorRow *row = &rows[count++];
        if (preserve && previous < s_monitors.count) *row = s_monitors.rows[previous];
        else {
            if (profile) row->edit.profile = *profile;
            else row->edit.profile.enabled = -1;
            row->saved_enabled = monitor_display_enabled(&profiles, display);
            wcscpy(row->edit.profile.identity, display->identity);
        }
        if (!row->edit.enabled_changed && !row->edit.reassign)
            row->saved_enabled = monitor_display_enabled(&profiles, display);
        if (!row->edit.symbol_size_changed && !row->edit.reassign)
            row->saved_symbol_size = row->edit.profile.symbol_size = profile ? profile->symbol_size : 0;
        if (!row->edit.wallpaper_changed && !row->edit.reassign)
            row->saved_wallpaper = row->edit.profile.wallpaper_scene = profile ? profile->wallpaper_scene : 0;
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
        else row->edit.profile = *profile;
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
                (!row->edit.enabled_changed && !row->edit.symbol_size_changed && !row->edit.wallpaper_changed &&
                 !row->edit.reassign && !individual_changed(row))) continue;
            if (monitor_row_index(rows, count, row->edit.profile.identity, L"") < count) continue;
            rows[count] = *row;
            rows[count++].connected = FALSE;
        }
    }
    free(s_monitors.rows);
    s_monitors.rows = rows;
    s_monitors.count = count;
    s_monitors.active_count = displays.count;
    s_monitors.selected = selected;
    s_monitors.page = min(s_monitors.page, (count - 1) / MONITOR_ROWS);
    s_monitors.available = displays.count > 1;
    if (!preserve) s_monitors.share = s_monitors.saved_share = profiles.shared;
    if (!preserve || s_monitors.shared_wallpaper == s_monitors.saved_shared_wallpaper)
        s_monitors.shared_wallpaper = s_monitors.saved_shared_wallpaper = profiles.wallpaper_scene;
    desktop_displays_free(&displays);
    monitor_profiles_free(&profiles);
    EnableWindow(s_nav[CATEGORY_MONITORS], s_monitors.available);
    if (s_monitors.tooltip) SendMessageW(s_monitors.tooltip, TTM_ACTIVATE, !s_monitors.available, 0);
    activate_scene_draft();
}

static BOOL monitor_drafts_changed(void) {
    if (s_monitors.share != s_monitors.saved_share ||
        s_monitors.shared_wallpaper != s_monitors.saved_shared_wallpaper ||
        settings_draft_changed(&s_monitors.shared, s_monitors.shared_choices)) return TRUE;
    for (size_t i = 0; i < s_monitors.count; i++) {
        const MonitorRow *row = &s_monitors.rows[i];
        if (row->edit.enabled_changed || row->edit.symbol_size_changed || row->edit.wallpaper_changed ||
            row->edit.reassign || individual_changed(row)) return TRUE;
    }
    return FALSE;
}

static void update_draft_status(const WCHAR *message) {
    if (!s_status) return;
    if (s_alchemy.save_draft) cancel_alchemy_start();
    keep_current_draft();
    BOOL dirty = monitor_drafts_changed() || discover_drafts_changed(&s_discover.drafts) ||
        checked(s_run_at_startup) != s_startup_enabled
        || checked(s_screensaver_enabled) != s_screensaver_initial;
    SetWindowTextW(s_status, message ? message : dirty ? L"Unsaved changes" : L"");
    EnableWindow(s_save, dirty);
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

static unsigned individual_wallpaper_for_save(const MonitorRow *row, BOOL scene_changed) {
    unsigned wallpaper = row->edit.profile.wallpaper_scene;
    if (!s_monitors.share && !row->edit.wallpaper_changed && scene_changed &&
        discover_wallpaper_entry(wallpaper) != SIZE_MAX) return 0;
    return wallpaper;
}

static BOOL saving_alchemy(unsigned shared_wallpaper) {
    BOOL enabling_wallpaper = s_monitors.shared_choices.wallpaper && !s_monitors.shared.saved_choices.wallpaper;
    BOOL changed_sharing = s_monitors.share != s_monitors.saved_share;
    if (s_monitors.share && shared_wallpaper != ID_DISCOVER_LEGACY_ALCHEMY) return FALSE;
    if (s_monitors.share && (enabling_wallpaper || changed_sharing ||
        shared_wallpaper != s_monitors.saved_shared_wallpaper)) return TRUE;
    for (size_t i = 0; i < s_monitors.count; i++) {
        const MonitorRow *row = &s_monitors.rows[i];
        if (!s_monitors.share && individual_wallpaper_for_save(row, individual_changed(row)) != ID_DISCOVER_LEGACY_ALCHEMY)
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
    if (s_monitors.share && shared_wallpaper == s_monitors.saved_shared_wallpaper &&
        discover_wallpaper_entry(shared_wallpaper) != SIZE_MAX &&
        settings_scene_draft_changed(&s_monitors.shared, s_monitors.shared_choices))
        shared_wallpaper = 0;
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
        edit->profile.wallpaper_scene = individual_wallpaper_for_save(row, changed);
        edit->wallpaper_changed |= edit->profile.wallpaper_scene != row->edit.profile.wallpaper_scene;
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
    }
    BOOL screensaver_enabled =
        SendMessageW(s_screensaver_enabled, BM_GETCHECK, 0, 0) == BST_CHECKED;
    BOOL screensaver_saved = TRUE;
    if (screensaver_enabled != s_screensaver_initial) {
        screensaver_saved = s_set_screensaver && s_set_screensaver(screensaver_enabled);
        if (screensaver_saved) s_screensaver_initial = screensaver_enabled;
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
    else refresh_scene_page();
    if (was_auto_update && !s_draft.saved_choices.automatic_updates && !s_manual_update) store_update_cancel(s_window);
    update_draft_status(startup_saved && screensaver_saved ? L"Saved" : NULL);
    if (!startup_saved || !screensaver_saved) {
        const WCHAR *message = !startup_saved && !screensaver_saved
            ? L"Settings were saved, but the Windows startup and screensaver options could not both be updated."
            : (!startup_saved
                ? L"Settings were saved, but the Windows startup option could not be updated."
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

static void stage_regular_preset_wallpaper(void) {
    if (s_monitors.share) {
        if (s_monitors.shared_wallpaper == s_monitors.saved_shared_wallpaper &&
            discover_wallpaper_entry(s_monitors.shared_wallpaper) != SIZE_MAX)
            s_monitors.shared_wallpaper = 0;
    } else if (s_monitors.editing < s_monitors.count) {
        MonitorRow *row = &s_monitors.rows[s_monitors.editing];
        if (!row->edit.wallpaper_changed && discover_wallpaper_entry(row->edit.profile.wallpaper_scene) != SIZE_MAX) {
            row->edit.profile.wallpaper_scene = 0;
            row->edit.wallpaper_changed = TRUE;
        }
    }
}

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
    stage_regular_preset_wallpaper();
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
    stage_regular_preset_wallpaper();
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
                             4 * DISCOVER_MAX_OPTIONS + DISCOVER_PAGE_SIZE + 14];
static int s_child_count;

static BOOL create_child(HWND parent, HWND *out, DWORD exstyle, const WCHAR *klass,
                         const WCHAR *text, DWORD style, int x, int y, int w, int h, int id) {
    if (s_child_count >= ARRAYSIZE(s_children)) return FALSE;
    *out = CreateWindowExW(exstyle, klass, text, style, px(x), px(y), px(w), px(h),
                           parent, (HMENU)(INT_PTR)id, s_instance, NULL);
    if (!*out) return FALSE;
    s_children[s_child_count++] = (ChildLayout){ *out, x, y, w, h, FONT_BODY };
    SendMessageW(*out, WM_SETFONT, (WPARAM)s_fonts[FONT_BODY], FALSE);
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
    HWND previous = s_ground_trace_permanent;
    for (int i = 0; i < SETTING_COUNT; i++) {
        SettingControl *c = &s_controls[i];
        const SettingDefinition *definition = &settings_definitions[i];
        if (definition->page != page || c->value_hwnd) continue;
        const int y = 158;
        c->first_child = s_child_count;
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
        c->child_count = s_child_count - c->first_child;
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
    return TRUE;
failed:
    for (int i = first_child; i < s_child_count; i++) DestroyWindow(s_children[i].window);
    s_child_count = first_child;
    for (int i = 0; i < SETTING_COUNT; i++)
        if (settings_definitions[i].page == page)
            s_controls[i].label_hwnd = s_controls[i].track = s_controls[i].value_hwnd = NULL;
    return FALSE;
}

static void layout_page_controls(int page) {
    int y = page == PAGE_TREES && draft_season() == SEASON_WINTER ? 208 : page == PAGE_INTERACTION ? 198
        : section_preset_index(page) >= 0 ? 188 : 158;
    for (int i = 0; i < SETTING_COUNT; i++) {
        SettingControl *control = &s_controls[i];
        if (settings_definitions[i].page != page || !control->value_hwnd || !setting_available(i)) continue;
        if (!wcscmp(settings_definitions[i].key, L"tree_shake_power")) {
            const WCHAR *label = setting_label(&settings_definitions[i]);
            SetWindowTextW(control->label_hwnd, label);
            SetWindowTextW(control->track, label);
            SetWindowTextW(control->input_label, label);
        }
        for (int j = 0; j < control->child_count; j++) {
            ChildLayout *child = &s_children[control->first_child + j];
            if (!child->width || child->y == y) continue;
            child->y = y;
            SetWindowPos(child->window, NULL, px(child->x), px(y), 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        y += 27;
    }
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

static INT_PTR CALLBACK store_notice_proc(HWND dialog, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_TIMER && w == STORE_UPDATE_TIMER) {
        KillTimer(dialog, STORE_UPDATE_TIMER);
        HWND owner = GetWindow(dialog, GW_OWNER);
        SetDlgItemTextW(dialog, IDC_STORE_UPDATE_STATUS,
            L"Microsoft Store is preparing the update. Settings will reopen after AsciiWall restarts.");
        StoreUpdateState result = store_update_install(owner);
        if (result != STORE_UPDATE_CHECKING)
            PostMessageW(owner, STORE_UPDATE_RESULT, result == STORE_UPDATE_INSTALLED ? result : STORE_UPDATE_DEFERRED, 0);
        return TRUE;
    }
    return message == WM_CLOSE;
}

static BOOL show_store_notice(HWND window) {
    HWND notice = CreateDialogParamW(s_instance, MAKEINTRESOURCEW(IDD_STORE_UPDATE), window, store_notice_proc, 0);
    if (!notice) return FALSE;
    if (!SetTimer(notice, STORE_UPDATE_TIMER, STORE_UPDATE_NOTICE_MS, NULL)) {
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

    TASKDIALOGCONFIG dialog = {
        .cbSize = sizeof dialog,
        .hwndParent = GetLastActivePopup(window),
        .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION,
        .dwCommonButtons = TDCBF_OK_BUTTON,
        .pszWindowTitle = L"AsciiWall Updates",
        .pszMainIcon = TD_INFORMATION_ICON,
    };
    switch (result) {
    case STORE_UPDATE_DEFERRED:
        dialog.pszMainInstruction = s_store_deferred;
        break;
    case STORE_UPDATE_DRAFT_PENDING:
        dialog.pszMainInstruction = L"An AsciiWall update is available.";
        dialog.pszContent = L"Save or discard your Settings changes before checking again.";
        break;
    case STORE_UPDATE_CURRENT:
        dialog.pszMainInstruction = L"AsciiWall is up to date.";
        break;
    case STORE_UPDATE_FAILED:
        dialog.pszMainInstruction = L"AsciiWall couldn't check for updates.";
        dialog.pszMainIcon = TD_WARNING_ICON;
        break;
    default:
        return;
    }

    TaskDialogIndirect(&dialog, NULL, NULL, NULL);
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
    swprintf(label, ARRAYSIZE(label), L"Current scene for %ls", name);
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
            swprintf(label, ARRAYSIZE(label), L"%zu. %ls%ls  %ld × %ld", index + 1, display->name,
                display->primary ? L" · Primary" : L"", display->bounds.right - display->bounds.left,
                display->bounds.bottom - display->bounds.top);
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
    s_monitors.selected = index;
    s_monitors.page = index / MONITOR_ROWS;
    activate_scene_draft();
    show_monitor_controls(TRUE);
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

static BOOL apply_discover_wallpaper(unsigned wallpaper, LegacyVisualizer *prepared) {
    if (s_monitors.selected >= s_monitors.active_count) return FALSE;
    MonitorProfiles stored;
    if (!monitor_profiles_read(s_ini, &stored)) return FALSE;
    if (prepared && stored.shared != s_alchemy.shared) {
        monitor_profiles_free(&stored);
        return FALSE;
    }
    MonitorRow *row = &s_monitors.rows[s_monitors.selected];
    const MonitorProfile *profile = monitor_profile_find(&stored, row->display.identity);
    BOOL any_enabled = FALSE;
    for (size_t i = 0; i < s_monitors.active_count; i++)
        any_enabled |= monitor_display_enabled(&stored, &s_monitors.rows[i].display);
    MonitorSettingsDraft edit = {0};
    edit.profile.enabled = -1;
    edit.profile.wallpaper_scene = wallpaper;
    edit.enabled_changed = wallpaper && (stored.shared ? !any_enabled :
        !monitor_display_enabled(&stored, &row->display));
    if (edit.enabled_changed) edit.profile.enabled = 1;
    edit.wallpaper_changed = !stored.shared && wallpaper != (profile ? profile->wallpaper_scene : 0);
    WeatherCamera camera;
    BOOL save_camera = wallpaper == ID_DISCOVER_WORLD_WEATHER &&
        weather_map_camera(s_discover.weather_map, &camera);
    edit.weather_view_changed = save_camera && !stored.shared;
    if (edit.weather_view_changed) edit.weather_view = camera;
    BOOL update_display = edit.enabled_changed || edit.wallpaper_changed || edit.weather_view_changed;
    if (update_display) {
        wcscpy(edit.profile.identity, row->display.identity);
        wcscpy(edit.profile.name, row->display.name);
    }

    SettingsDraft persisted;
    SettingsChoices choices = settings_read_draft(s_ini, &persisted);
    settings_remember_draft(&persisted, choices);
    BOOL was_enabled = choices.wallpaper;
    if (wallpaper) choices.wallpaper = TRUE;
    BOOL shared_mode = stored.shared;
    int shared = shared_mode && wallpaper != stored.wallpaper_scene ? (int)wallpaper : -1;
    size_t entry = discover_wallpaper_entry(wallpaper);
    DiscoverDrafts applied = {0};
    DiscoverPreferenceDraft *draft = entry < discover_count() ? &s_discover.drafts.entries[entry] : NULL;
    if (draft) applied.entries[entry] = *draft;
    BOOL saved = settings_save_monitor_drafts(s_ini, &persisted, choices, &edit,
        update_display ? 1 : 0, -1, shared, save_camera && shared_mode ? &camera : NULL, &applied);
    monitor_profiles_free(&stored);
    if (!saved) {
        MessageBoxW(s_window, L"Could not set the wallpaper.", L"AsciiWall", MB_OK | MB_ICONERROR);
        return FALSE;
    }

    // Merge the applied scene and assignment into the saved baseline. Other drafts can still be saved or cancelled.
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
    if (shared_mode) s_monitors.shared_wallpaper = s_monitors.saved_shared_wallpaper = wallpaper;
    if (!shared_mode && !row->edit.reassign) row->edit.wallpaper_changed = FALSE;
    if (edit.enabled_changed && !row->edit.reassign) row->edit.enabled_changed = FALSE;
    if (was_enabled != choices.wallpaper) {
        if (checked(s_wallpaper_enabled) == s_monitors.shared.saved_choices.wallpaper)
            SendMessageW(s_wallpaper_enabled, BM_SETCHECK, BST_CHECKED, 0);
        s_monitors.shared.saved_choices.wallpaper = choices.wallpaper;
        s_draft.saved_choices.wallpaper = choices.wallpaper;
    }
    reload_with_alchemy(prepared);
    refresh_monitor_rows(TRUE);
    show_discover_controls(TRUE);
    update_draft_status(NULL);
    if (wallpaper && !IsWindowEnabled(s_save)) SetWindowTextW(s_status, L"Wallpaper applied");
    return TRUE;
}

static void set_discover_wallpaper(unsigned wallpaper) {
    if (s_alchemy.save_draft && s_alchemy.start) return;
    if (wallpaper != ID_DISCOVER_LEGACY_ALCHEMY) {
        if (s_alchemy.start) {
            cancel_alchemy_start();
            show_discover_controls(TRUE);
        }
        apply_discover_wallpaper(wallpaper, NULL);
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
        wcscmp(s_alchemy.display_identity, s_monitors.rows[s_monitors.selected].display.identity) ||
        !apply_discover_wallpaper(ID_DISCOVER_LEGACY_ALCHEMY, prepared)) {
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
    if (!create_child(h, &s_monitors.share_button, 0, L"BUTTON", L"Use the same scene on enabled monitors",
            tab | BS_AUTOCHECKBOX, 190, 149, 268, 25, ID_MONITOR_SHARED) ||
        !create_child(h, &s_monitors.wallpaper_label, 0, L"STATIC", L"Wallpaper scene",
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
    LRESULT regular = SendMessageW(s_monitors.wallpaper, CB_ADDSTRING, 0, (LPARAM)L"Regular scene");
    if (regular < 0 || SendMessageW(s_monitors.wallpaper, CB_SETITEMDATA, regular, 0) == CB_ERR) return FALSE;
    for (size_t i = 0; i < discover_count(); i++) {
        unsigned wallpaper = discover_wallpaper_id(i);
        if (!wallpaper) continue;
        LRESULT item = SendMessageW(s_monitors.wallpaper, CB_ADDSTRING, 0, (LPARAM)discover_name(i));
        if (item < 0 || SendMessageW(s_monitors.wallpaper, CB_SETITEMDATA, item, wallpaper) == CB_ERR) return FALSE;
    }
    for (int i = 0; i < MONITOR_ROWS; i++) {
        int y = 178 + i * 50;
        if (!create_child(h, &s_monitors.label[i], 0, L"STATIC", L"",
                WS_CHILD | SS_CENTERIMAGE | SS_ENDELLIPSIS, 190, y, 564, 22, -1) ||
            !create_child(h, &s_monitors.enable[i], 0, L"BUTTON", L"Show wallpaper",
                tab | BS_AUTOCHECKBOX | WS_GROUP, 198, y + 22, 185, 24, ID_MONITOR_ENABLE + i) ||
            !create_child(h, &s_monitors.current[i], 0, L"BUTTON", L"Current scene",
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
    TOOLINFOW tool = { .cbSize = sizeof tool, .uFlags = TTF_SUBCLASS, .hwnd = h,
        .uId = ID_NAV_BASE + CATEGORY_MONITORS, .lpszText = L"Monitors settings require multiple active displays." };
    if (!SendMessageW(s_monitors.tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool)) return FALSE;
    update_monitor_tooltip();
    return TRUE;
}

static BOOL build_discover_controls(HWND h) {
    const DWORD tab = WS_CHILD | WS_TABSTOP;
    const DWORD combo = tab | WS_VSCROLL | CBS_DROPDOWNLIST;
    for (int i = 0; i < DISCOVER_PAGE_SIZE; i++) {
        if (!create_child(h, &s_discover.cards[i], 0, L"BUTTON", L"", tab | BS_OWNERDRAW,
                190, 151 + i * 76, 564, 69, ID_DISCOVER_CARD + i)) return FALSE;
    }
    if (!create_child(h, &s_discover.previous, 0, L"BUTTON", L"Previous",
            tab, 190, 383, 93, 26, ID_DISCOVER_PREVIOUS) ||
        !create_child(h, &s_discover.next, 0, L"BUTTON", L"Next",
            tab, 661, 383, 93, 26, ID_DISCOVER_NEXT) ||
        !create_child(h, &s_discover.page_number, 0, L"STATIC", L"",
            WS_CHILD | SS_CENTER | SS_CENTERIMAGE, 311, 383, 322, 26, -1) ||
        !create_child(h, &s_discover.back, 0, L"BUTTON", L"Back",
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
        !create_child(h, &s_discover.weather_set, 0, L"BUTTON", L"Set wallpaper",
            tab, 647, 347, 107, 28, ID_WEATHER_SET) ||
        !create_child(h, &s_discover.weather_restore, 0, L"BUTTON", L"Restore regular wallpaper",
            tab, 548, 393, 206, 24, ID_WEATHER_RESTORE)) return FALSE;
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Temperature");
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Wind speed");
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Temperature + wind");
    s_discover.tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        h, NULL, GetModuleHandleW(NULL), NULL);
    if (!s_discover.tooltip) return FALSE;
    SendMessageW(s_discover.tooltip, TTM_SETMAXTIPWIDTH, 0, px(280));

    size_t max_options = 0;
    for (size_t i = 0; i < discover_count(); i++) {
        size_t count;
        const DiscoverOption *options = discover_options(i, &count);
        for (size_t j = 0; j < count; j++)
            if (options[j].label && !options[j].checkbox &&
                !(discover_wallpaper_id(i) == IDR_DISCOVER_BOUQUET && j == DISCOVER_BOUQUET_BASE))
                max_options = max(max_options, j + 1);
    }
    if (max_options > DISCOVER_MAX_OPTIONS) return FALSE;
    for (size_t i = 0; i < max_options; i++) {
        int y = 257 + (int)i * 36;
        int id = ID_DISCOVER_OPTION + (int)i;
        if (!create_child(h, &s_discover.labels[i], 0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE,
                532, y, 81, 26, -1) ||
            !create_child(h, &s_discover.choices[i], 0, WC_COMBOBOXW, L"",
                combo, 615, y, 139, 154, id) ||
            !create_child(h, &s_discover.sliders[i], 0, TRACKBAR_CLASSW, L"",
                tab | TBS_AUTOTICKS, 615, y, 98, 26, id) ||
            !create_child(h, &s_discover.values[i], 0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE,
                718, y, 36, 26, -1)) return FALSE;
    }
    for (size_t i = DISCOVER_BOUQUET_FIRST_SPECIES; i < DISCOVER_BOUQUET_BASE; i++) {
        int j = (int)i - DISCOVER_BOUQUET_FIRST_SPECIES;
        if (!create_child(h, &s_discover.checkboxes[i], 0, L"BUTTON", L"",
                tab | BS_AUTOCHECKBOX, 532 + (j % 2) * 112, 191 + (j / 2) * 16, 112, 17,
                ID_DISCOVER_OPTION + (int)i)) return FALSE;
    }
    return create_child(h, &s_discover.labels[DISCOVER_BOUQUET_BASE], 0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE,
            326, 347, 38, 28, -1) &&
        create_child(h, &s_discover.choices[DISCOVER_BOUQUET_BASE], 0, WC_COMBOBOXW, L"",
            combo, 367, 347, 143, 120, ID_DISCOVER_OPTION + DISCOVER_BOUQUET_BASE) &&
        create_child(h, &s_discover.new_bouquet, 0, L"BUTTON", L"New bouquet",
            tab, 413, 380, 97, 28, ID_DISCOVER_NEW_BOUQUET) &&
        create_child(h, &s_discover.new_world, 0, L"BUTTON", L"New world",
            tab, 532, 264, 156, 30, ID_DISCOVER_NEW_WORLD) &&
        create_child(h, &s_discover.world_status, 0, L"STATIC", L"Creating new world\x2026",
            WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 532, 302, 222, 26, -1) &&
        create_child(h, &s_discover.wallpaper, 0, L"BUTTON", L"Set wallpaper",
            tab, 532, 336, 156, 30, ID_DISCOVER_WALLPAPER) &&
        create_child(h, &s_discover.restore, 0, L"BUTTON", L"Restore regular wallpaper",
            tab, 190, 380, 216, 28, ID_DISCOVER_RESTORE) &&
        create_child(h, &s_discover.target, 0, L"STATIC", L"", WS_CHILD | SS_LEFT,
            532, 377, 222, 38, -1);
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
    SendMessageW(s_search_edit, EM_SETCUEBANNER, TRUE, (LPARAM)L"Search settings (Ctrl+F)");
    SendMessageW(s_search_edit, EM_SETLIMITTEXT, 127, 0);
    build_store_version(h);

    for (int i = 0; i < CATEGORY_COUNT; i++)
        if (!create_child(h, &s_nav[i], 0, L"BUTTON", s_categories[i],
                visible | WS_TABSTOP | BS_OWNERDRAW, 12, 80 + i * 44, 142, 38, ID_NAV_BASE + i))
            return FALSE;

    if (!build_monitor_controls(h)) return FALSE;
    if (!build_discover_controls(h)) return FALSE;

    if (!create_child(h, &s_heading, 0, L"STATIC", L"Presets",
            visible | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, 190, 77, 345, 32, 0))
        return FALSE;
    s_children[s_child_count - 1].font = FONT_HEADING;
    SendMessageW(s_heading, WM_SETFONT, (WPARAM)s_fonts[FONT_HEADING], FALSE);

    if (!create_accessible_label(h, &name, L"Settings page") ||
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
    if (!create_accessible_label(h, &name, L"Saved presets") ||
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
        !create_child(h, &s_fps_defaults, 0, L"BUTTON", L"Restore default FPS", tab,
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
    SendMessageW(s_screensaver_enabled, BM_SETCHECK, s_screensaver_initial ? BST_CHECKED : BST_UNCHECKED, 0);

    if (!create_child(h, &s_randomize, 0, L"BUTTON", L"Randomize",
            tab, 190, 425, 112, 29, ID_RANDOMIZE) ||
        !create_child(h, &s_reset, 0, L"BUTTON", L"Reset section",
            tab, 190, 425, 123, 29, ID_DEFAULTS) ||
        !create_child(h, &s_status, 0, L"STATIC", L"",
            visible | SS_LEFT | SS_CENTERIMAGE, 328, 425, 217, 29, 0) ||
        !create_child(h, &s_save, 0, L"BUTTON", L"Save",
            visible | WS_TABSTOP | BS_OWNERDRAW, 559, 425, 92, 29, ID_SAVE) ||
        !create_child(h, &s_cancel, 0, L"BUTTON", L"Cancel",
            visible | WS_TABSTOP, 662, 425, 92, 29, ID_CLOSE))
        return FALSE;

    read_settings_draft();
    settings_remember_draft(&s_draft, draft_choices());
    s_monitors.share = s_monitors.saved_share = TRUE;
    s_monitors.editing = SIZE_MAX;
    s_monitors.shared = s_draft;
    s_monitors.shared_choices = draft_choices();
    EnableWindow(s_nav[CATEGORY_MONITORS], FALSE);
    refresh_monitor_rows(FALSE);
    initialize_search_targets();
    show_page(PAGE_PRESETS);
    update_draft_status(NULL);
    return TRUE;
}

static const DWORD s_window_style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

static void update_contrast(void) {
    HIGHCONTRASTW contrast = { .cbSize = sizeof contrast };
    s_high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON);
}

static HBRUSH background_brush(void) {
    return s_high_contrast ? GetSysColorBrush(COLOR_WINDOW) : s_background_brush;
}

static SettingsAppearance appearance(void) {
    return (SettingsAppearance){ s_fonts, s_layout_dpi, s_high_contrast };
}

static BOOL draw_button(const DRAWITEMSTRUCT *item) {
    if (item->CtlType != ODT_BUTTON) return FALSE;
    int id = item->CtlID;
    SettingsButton button;
    if (id >= ID_NAV_BASE && id < ID_NAV_BASE + CATEGORY_COUNT) {
        int category = id - ID_NAV_BASE;
        button = (SettingsButton){ .kind = SETTINGS_NAVIGATION, .label = s_categories[category],
            .active = category == s_current_category };
    } else if (id >= ID_PRESET_BASE && id < ID_PRESET_BASE + ARRAYSIZE(s_preset_buttons)) {
        int preset = id - ID_PRESET_BASE;
        button = (SettingsButton){ .kind = SETTINGS_PRESET_CARD, .label = s_scene_presets[preset].name,
            .description = s_scene_presets[preset].description, .preset = s_scene_presets[preset].style,
            .active = preset == s_selected_preset };
    } else if (id == ID_STORE_CHECK) {
        button = (SettingsButton){ .kind = SETTINGS_VERSION_LINK, .label = s_subtitle };
    } else if (id == ID_SAVE) {
        button = (SettingsButton){ .kind = SETTINGS_SAVE_BUTTON };
    } else {
        return FALSE;
    }
    return settings_draw_button(appearance(), item, button);
}

static void draw_discover_card(const DRAWITEMSTRUCT *item, size_t slot) {
    size_t entry = s_discover.page * DISCOVER_PAGE_SIZE + slot;
    if (entry >= discover_count()) return;
    HDC dc = item->hDC;
    int saved = SaveDC(dc);
    if (!saved) return;
    RECT bounds = item->rcItem;
    BOOL pressed = (item->itemState & ODS_SELECTED) != 0;
    COLORREF background = s_high_contrast ? GetSysColor(pressed ? COLOR_HIGHLIGHT : COLOR_WINDOW) :
        pressed ? RGB(255, 247, 235) : RGB(255, 255, 255);
    COLORREF foreground = s_high_contrast && pressed ? GetSysColor(COLOR_HIGHLIGHTTEXT) :
        settings_foreground(s_high_contrast);
    HBRUSH panel = CreateSolidBrush(background);
    HBRUSH border = CreateSolidBrush(s_high_contrast ? foreground : RGB(211, 221, 234));
    if (panel) {
        FillRect(dc, &bounds, panel);
        DeleteObject(panel);
    }
    if (border) {
        FrameRect(dc, &bounds, border);
        DeleteObject(border);
    }
    RECT thumbnail = { bounds.left + px(8), bounds.top + px(6),
        bounds.left + px(107), bounds.bottom - px(6) };
    discover_paint_thumbnail(dc, &thumbnail, cached_discover_thumbnail(entry));
    RECT title = bounds;
    title.left = thumbnail.right + px(17);
    title.right -= px(12);
    SelectObject(dc, s_fonts[FONT_BODY]);
    SetBkMode(dc, TRANSPARENT);
    if (!s_high_contrast && discover_wallpaper_id(entry) == ID_DISCOVER_LEGACY_ALCHEMY)
        foreground = s_alchemy_title_color;
    SetTextColor(dc, foreground);
    DrawTextW(dc, discover_name(entry), -1, &title, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (item->itemState & ODS_FOCUS) {
        InflateRect(&bounds, -px(3), -px(3));
        DrawFocusRect(dc, &bounds);
    }
    RestoreDC(dc, saved);
}

static BOOL replace_fonts(void) {
    HFONT fonts[FONT_COUNT];
    if (!settings_create_fonts(s_layout_dpi, fonts)) return FALSE;
    for (int i = 0; i < s_child_count; i++)
        SendMessageW(s_children[i].window, WM_SETFONT, (WPARAM)fonts[s_children[i].font], FALSE);
    for (int i = 0; i < FONT_COUNT; i++) {
        if (s_fonts[i]) DeleteObject(s_fonts[i]);
        s_fonts[i] = fonts[i];
    }
    return TRUE;
}

static RECT fit_settings(HMONITOR monitor, UINT dpi) {
    MONITORINFO info = { .cbSize = sizeof info };
    GetMonitorInfoW(monitor, &info);
    RECT work = info.rcWork;
    RECT chrome = {0};
    AdjustWindowRectExForDpi(&chrome, s_window_style, FALSE, WS_EX_APPWINDOW, dpi);
    int border_width = chrome.right - chrome.left, border_height = chrome.bottom - chrome.top;
    int available_width = work.right - work.left, available_height = work.bottom - work.top;
    int fit_width = 96 * max(available_width - border_width - 12, 1) / SETTINGS_WIDTH;
    int fit_height = 96 * max(available_height - border_height - 12, 1) / SETTINGS_HEIGHT;
    s_layout_dpi = max(36, min((int)dpi, min(fit_width, fit_height)));
    int width = px(SETTINGS_WIDTH) + border_width, height = px(SETTINGS_HEIGHT) + border_height;
    int x = work.left + max(0, (available_width - width) / 2);
    int y = work.top + max(0, (available_height - height) / 2);
    return (RECT){ x, y, x + width, y + height };
}

static void reflow(HWND window, HMONITOR monitor, UINT dpi, const RECT *suggested) {
    RECT bounds = fit_settings(monitor, dpi);
    int width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
    MONITORINFO info = { .cbSize = sizeof info };
    if (GetMonitorInfoW(monitor, &info)) {
        int left = max(info.rcWork.left, min(suggested->left, info.rcWork.right - width));
        int top = max(info.rcWork.top, min(suggested->top, info.rcWork.bottom - height));
        OffsetRect(&bounds, left - bounds.left, top - bounds.top);
    }
    replace_fonts();
    for (int i = 0; i < s_child_count; i++) {
        ChildLayout *child = &s_children[i];
        MoveWindow(child->window, px(child->x), px(child->y), px(child->width), px(child->height), TRUE);
    }
    update_monitor_tooltip();
    SetWindowPos(window, NULL, bounds.left, bounds.top, bounds.right - bounds.left,
                 bounds.bottom - bounds.top, SWP_NOZORDER | SWP_NOACTIVATE);
    RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static LRESULT CALLBACK settings_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        s_window = h;
        update_contrast();
        fit_settings(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), GetDpiForWindow(h));
        s_background_brush = CreateSolidBrush(s_background_color);
        if (!s_background_brush || !replace_fonts() || !build_controls(h)) return -1;
        return 0;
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
            HBITMAP image = s_discover.variant ? s_discover.variant
                : cached_discover_thumbnail(s_discover.entry);
            discover_paint_thumbnail(item->hDC, &item->rcItem, image);
            return TRUE;
        }
        if (w >= ID_DISCOVER_CARD && w < ID_DISCOVER_CARD + DISCOVER_PAGE_SIZE) {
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
        if (IsWindowEnabled(h)) show_store_update(h, store_update_poll(h, !IsWindowEnabled(s_save)));
        return 0;
    }
    case STORE_UPDATE_RESULT:
        show_store_update(h, (StoreUpdateState)w);
        return 0;
    case WM_ERASEBKGND: {
        RECT client;
        GetClientRect(h, &client);
        FillRect((HDC)w, &client, background_brush());
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT client;
        GetClientRect(h, &client);
        settings_draw_chrome(appearance(), dc, client, s_app_icon, s_store_version ? NULL : s_subtitle);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)w, OPAQUE);
        SetBkColor((HDC)w, s_high_contrast ? GetSysColor(COLOR_WINDOW) : s_background_color);
        if (!s_high_contrast && (HWND)l == s_discover.title &&
            discover_wallpaper_id(s_discover.entry) == ID_DISCOVER_LEGACY_ALCHEMY)
            SetTextColor((HDC)w, s_alchemy_title_color);
        else SetTextColor((HDC)w, IsWindowEnabled((HWND)l) ? settings_foreground(s_high_contrast) : GetSysColor(COLOR_GRAYTEXT));
        return (LRESULT)background_brush();
    case WM_CTLCOLOREDIT:
        SetBkMode((HDC)w, OPAQUE);
        SetBkColor((HDC)w, GetSysColor(COLOR_WINDOW));
        SetTextColor((HDC)w, GetSysColor(COLOR_WINDOWTEXT));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_CTLCOLORBTN:
        SetBkMode((HDC)w, TRANSPARENT);
        return (LRESULT)background_brush();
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
        if (s_current_category == CATEGORY_DISCOVER && notification == BN_CLICKED &&
            id >= ID_DISCOVER_CARD && id < ID_DISCOVER_CARD + DISCOVER_PAGE_SIZE) {
            open_discover_entry(s_discover.page * DISCOVER_PAGE_SIZE + id - ID_DISCOVER_CARD);
            return 0;
        }
        if (s_current_category == CATEGORY_DISCOVER && notification == BN_CLICKED && id == ID_DISCOVER_BACK) {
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
        if (s_current_category == CATEGORY_DISCOVER && notification == BN_CLICKED &&
            (id == ID_DISCOVER_PREVIOUS || id == ID_DISCOVER_NEXT)) {
            if (id == ID_DISCOVER_PREVIOUS && s_discover.page) s_discover.page--;
            else if (id == ID_DISCOVER_NEXT && s_discover.page + 1 < discover_page_count()) s_discover.page++;
            show_discover_controls(TRUE);
            SetFocus(s_discover.cards[0]);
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
            discover_new_world();
            show_world_status(TRUE);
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
        if (id == ID_SUBTAB && notification == CBN_SELCHANGE) {
            int selected = (int)SendMessageW(s_subtab, CB_GETCURSEL, 0, 0);
            int page = page_for_category_index(s_current_category, selected);
            if (page >= 0 && page != s_current_page) show_page(page);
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
        if (id >= ID_NAV_BASE && id < ID_NAV_BASE + CATEGORY_COUNT && notification == BN_CLICKED) {
            int category = id - ID_NAV_BASE;
            if (category != s_current_category) show_page(page_for_category_index(category, 0));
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
                SetWindowTextW(s_status, L"Unsaved changes");
            }
            return 0;
        }
        if (notification != BN_CLICKED) return 0;
        switch (id) {
        case ID_SAVE: save_settings(); return 0;
        case ID_ABOUT_REVIEW:
        case ID_ABOUT_GITHUB:
        case ID_ABOUT_CONTACT: {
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
                MessageBoxW(s_window, L"Could not start the AsciiWall screensaver. Make sure asciiwall.scr is beside asciiwall.exe.",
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
        if (s_store_notice) DestroyWindow(s_store_notice);
        s_store_notice = NULL;
        close_display_identifiers();
        release_monitor_accessibility();
        KillTimer(h, LIVE_PAGE_TIMER);
        KillTimer(h, MONITOR_REFRESH_TIMER);
        KillTimer(h, DISCOVER_WORLD_TIMER);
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
        if (s_background_brush) DeleteObject(s_background_brush);
        s_background_brush = NULL;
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

    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = settings_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = s_app_icon;
    wc.lpszClassName = CLS_SETTINGS;
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return FALSE;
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
    HWND h = CreateWindowExW(WS_EX_APPWINDOW, CLS_SETTINGS, L"AsciiWall Settings", s_window_style,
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

void settings_ui_close(void) {
    if (s_window) DestroyWindow(s_window);
}

BOOL settings_ui_translate(MSG *message) {
    if (!s_window || (message->hwnd != s_window && !IsChild(s_window, message->hwnd)))
        return FALSE;
    if (message->message == WM_KEYDOWN) {
        if (message->wParam == VK_RETURN && s_current_category == CATEGORY_DISCOVER) {
            int id = GetDlgCtrlID(message->hwnd);
            if (id == ID_DISCOVER_BACK || id == ID_DISCOVER_PREVIOUS || id == ID_DISCOVER_NEXT || id == ID_DISCOVER_WALLPAPER ||
                id == ID_DISCOVER_NEW_WORLD || id == ID_DISCOVER_NEW_BOUQUET ||
                (id >= ID_DISCOVER_CARD && id < ID_DISCOVER_CARD + DISCOVER_PAGE_SIZE) ||
                (id >= ID_WEATHER_ZOOM_IN && id <= ID_WEATHER_RESTORE)) {
                SendMessageW(message->hwnd, BM_CLICK, 0, 0);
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
            if (s_current_category == CATEGORY_DISCOVER && s_discover.detail) {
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
