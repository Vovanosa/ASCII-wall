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
#include <commctrl.h>
#include <commdlg.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include "settings_ui.h"
#include "settings_appearance.h"
#include "settings_preset.h"
#include "settings_search.h"
#include "store_update.h"
#include "live_weather_page.h"

#ifndef ASCIIWALL_VERSION
#define ASCIIWALL_VERSION "dev"
#endif

#define WIDEN_LITERAL_INNER(value) L##value
#define WIDEN_LITERAL(value) WIDEN_LITERAL_INNER(value)

#define CLS_SETTINGS L"AsciiWall.Settings"
#define IDI_APP_ICON 1
#define ID_NAV_BASE 160
#define ID_PRESET_BASE 400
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
#define LIVE_PAGE_TIMER 2
#define ID_TRACK_BASE 200
#define ID_VALUE_BASE 300
#define SETTINGS_WIDTH 780
#define SETTINGS_HEIGHT 462
#define SEARCH_PAGE_SIZE 7

enum { CATEGORY_PRESETS, CATEGORY_SCENE, CATEGORY_INTERACTION, CATEGORY_GENERAL,
       CATEGORY_COUNT, CATEGORY_SEARCH = CATEGORY_COUNT };

typedef struct {
    HWND label_hwnd, input_label, track, value_hwnd;
    int first_child, child_count;
} SettingControl;

static SettingControl s_controls[SETTING_COUNT];
static SettingsDraft s_draft;

static const WCHAR *s_pages[PAGE_COUNT] = {
    L"Presets", L"Screen", L"Screensaver", L"Season and Weather", L"Live Conditions", L"Size", L"Sky", L"Stars", L"Precipitation", L"Fire",
    L"Trees and Lights", L"Ground and Effects", L"Interaction"
};
static const WCHAR *s_categories[CATEGORY_COUNT] = {
    L"Presets", L"Scene", L"Interaction", L"System"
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
    L"Hold left mouse to gather snow; click snowy trees to shake them. Tune effects below."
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
static HWND s_custom_presets, s_custom_load, s_custom_open, s_custom_save;
static HWND s_nav[CATEGORY_COUNT], s_preset_buttons[PRESET_COUNT];
static HWND s_heading, s_save, s_cancel, s_randomize, s_reset, s_status;
static HWND s_wallpaper_enabled, s_run_at_startup, s_screensaver_enabled;
static HWND s_start_screensaver, s_screensaver_hint, s_hint;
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
static const WCHAR s_subtitle[] = L"v" WIDEN_LITERAL(ASCIIWALL_VERSION);
static const WCHAR s_check_prompt[] = L"Click to check for updates";
static const WCHAR s_auto_update_label[] = L"Automatically check for updates";
enum { SEARCH_EXTRA_COUNT = 9 };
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
    if (page == PAGE_SCREEN || page == PAGE_SCREENSAVER) return CATEGORY_GENERAL;
    if (page >= PAGE_LOOK && page <= PAGE_GROUND) return CATEGORY_SCENE;
    return CATEGORY_INTERACTION;
}

static BOOL page_available(int page) {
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
    ShowWindow(s_screensaver_enabled, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_start_screensaver, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_screensaver_hint, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_mouse_interactions, page == PAGE_INTERACTION ? SW_SHOW : SW_HIDE);
    ShowWindow(s_ground_trace_permanent, page == PAGE_INTERACTION ? SW_SHOW : SW_HIDE);
    ShowWindow(s_size_label, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    show_live_page(page == PAGE_LIVE);
    ShowWindow(s_size_combo, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    ShowWindow(s_legacy_defaults, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    for (int i = 0; i < ARRAYSIZE(s_preset_buttons); i++)
        ShowWindow(s_preset_buttons[i], page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_presets, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_load, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_open, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_save, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_randomize, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    BOOL can_reset = page > PAGE_SCREENSAVER && page != PAGE_LIVE;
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
    if (!page_available(page)) page = PAGE_SKY;
    if (!create_value_controls(s_window, page)) {
        show_page_hint(L"Could not open this settings page.");
        return;
    }
    int category = category_for_page(page);
    s_current_page = page;
    if (s_current_category != category) configure_page_list(category, page);
    else SendMessageW(s_subtab, CB_SETCURSEL, category_index_for_page(page), 0);
    s_current_category = category;
    ShowWindow(s_subtab, category == CATEGORY_GENERAL || category == CATEGORY_SCENE ? SW_SHOW : SW_HIDE);
    s_clear_search = TRUE;
    SetWindowTextW(s_search_edit, L"");
    s_clear_search = FALSE;
    SetWindowTextW(s_heading, page_label(page));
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
    SetWindowTextW(s_heading, page_label(s_current_page));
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
        {L"size", L"Scene size preset (Small, Medium, Large)", PAGE_SIZE, ID_SIZE_COMBO}
    };
    s_search_target_count = 0;
    for (int i = 0; i < SETTING_COUNT; i++)
        add_search_target(settings_definitions[i].key, setting_label(&settings_definitions[i]),
                          settings_definitions[i].page, i, 0);
    for (int i = 0; i < ARRAYSIZE(extra); i++)
        if (extra[i].command_id != ID_TREE_LIGHTS || draft_season() == SEASON_WINTER)
            add_search_target(extra[i].key, extra[i].label, extra[i].page, -1,
                              extra[i].command_id);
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

static void read_settings_draft(void) {
    SettingsChoices choices = settings_read_draft(s_ini, &s_draft);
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

static void update_draft_status(const WCHAR *message) {
    if (!s_status) return;
    BOOL dirty = settings_draft_changed(&s_draft, draft_choices()) || checked(s_run_at_startup) != s_startup_enabled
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

static void save_settings(void) {
    HWND focus = GetFocus();
    int focused_index = focus ? GetDlgCtrlID(focus) - ID_VALUE_BASE : -1;
    if (focused_index >= 0 && focused_index < SETTING_COUNT && s_controls[focused_index].track
        && focus == s_controls[focused_index].value_hwnd)
        commit_value_edit(focused_index);
    update_effect_dependencies();
    if (!settings_save_draft(s_ini, &s_draft, draft_choices())) {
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
    if (s_reload) s_reload();
    BOOL was_auto_update = s_draft.saved_choices.automatic_updates;
    read_settings_draft();
    settings_remember_draft(&s_draft, draft_choices());
    if (s_current_category == CATEGORY_SEARCH) update_search_results();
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

static ChildLayout s_children[4 * SETTING_COUNT + 84];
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

static void show_store_update(HWND window, StoreUpdateState result) {
    if (window != s_window || result == STORE_UPDATE_IDLE || result == STORE_UPDATE_CHECKING) return;
    BOOL manual = s_manual_update;
    s_manual_update = FALSE;
    if (!manual && (!s_draft.saved_choices.automatic_updates || result != STORE_UPDATE_AVAILABLE)) return;

    const TASKDIALOG_BUTTON open_store = { IDYES, L"Open Microsoft Store" };
    TASKDIALOGCONFIG dialog = {
        .cbSize = sizeof dialog,
        .hwndParent = GetLastActivePopup(window),
        .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION,
        .dwCommonButtons = TDCBF_OK_BUTTON,
        .pszWindowTitle = L"AsciiWall Updates",
        .pszMainIcon = TD_INFORMATION_ICON,
    };
    switch (result) {
    case STORE_UPDATE_AVAILABLE:
        dialog.pszMainInstruction = L"An AsciiWall update is available.";
        dialog.dwCommonButtons = TDCBF_CLOSE_BUTTON;
        dialog.cButtons = 1;
        dialog.pButtons = &open_store;
        dialog.nDefaultButton = IDCLOSE;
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

    int choice = 0;
    if (SUCCEEDED(TaskDialogIndirect(&dialog, &choice, NULL, NULL)) && choice == IDYES &&
        window == s_window && !store_update_open_listing(window))
        MessageBoxW(window, L"AsciiWall couldn't open Microsoft Store. Search for AsciiWall in the Store app to update.",
                    L"AsciiWall", MB_OK | MB_ICONERROR);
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

    if (!create_child(h, &s_heading, 0, L"STATIC", L"Presets",
            visible | SS_LEFT | SS_CENTERIMAGE, 190, 77, 345, 32, 0))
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
    initialize_search_targets();
    settings_remember_draft(&s_draft, draft_choices());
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
        reflow(h, MonitorFromRect((RECT *)l, MONITOR_DEFAULTTONEAREST), HIWORD(w), (RECT *)l);
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
        update_contrast();
        if (m == WM_DISPLAYCHANGE || (m == WM_SETTINGCHANGE && w == SPI_SETWORKAREA)) {
            RECT current;
            if (GetWindowRect(h, &current)) {
                reflow(h, MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), GetDpiForWindow(h), &current);
                return 0;
            }
        }
        RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
        return 0;
    case WM_DRAWITEM:
        return draw_button((DRAWITEMSTRUCT *)l);
    case WM_SETCURSOR:
        if (s_store_version && (HWND)w == s_store_version) {
            SetCursor(LoadCursorW(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_TIMER: {
        if (w == LIVE_PAGE_TIMER) { poll_live_page(); return 0; }
        if (w != STORE_UPDATE_TIMER) break;
        show_store_update(h, store_update_poll(h));
        return 0;
    }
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
        SetTextColor((HDC)w, IsWindowEnabled((HWND)l) ? settings_foreground(s_high_contrast) : GetSysColor(COLOR_GRAYTEXT));
        return (LRESULT)background_brush();
    case WM_CTLCOLOREDIT:
        SetBkMode((HDC)w, OPAQUE);
        SetBkColor((HDC)w, GetSysColor(COLOR_WINDOW));
        SetTextColor((HDC)w, GetSysColor(COLOR_WINDOWTEXT));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_CTLCOLORBTN:
        SetBkMode((HDC)w, TRANSPARENT);
        return (LRESULT)background_brush();
    case WM_HSCROLL:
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
    case WM_COMMAND: {
        int id = LOWORD(w), notification = HIWORD(w);
        if (!s_window) return 0;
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
        if (id == ID_STORE_CHECK && notification == BN_CLICKED && (HWND)l == s_store_version) {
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
                EnableWindow(s_save, TRUE);
                SetWindowTextW(s_status, L"Unsaved changes");
            }
            return 0;
        }
        if (notification != BN_CLICKED) return 0;
        switch (id) {
        case ID_SAVE: save_settings(); return 0;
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
    case WM_DESTROY:
        KillTimer(h, LIVE_PAGE_TIMER);
        live_city_search_cancel(&s_live_page.worker);
        store_update_cancel(h);
        if (s_store_tooltip) DestroyWindow(s_store_tooltip);
        s_window = NULL;
        return 0;
    case WM_NCDESTROY:
        s_window = NULL;
        s_status = NULL;
        s_store_version = s_store_tooltip = s_auto_update = NULL;
        s_manual_update = FALSE;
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
                      SettingsScreensaverStartFn start_screensaver) {
    if (s_window) {
        ShowWindow(s_window, SW_RESTORE);
        SetForegroundWindow(s_window);
        return s_window;
    }
    s_ini = ini;
    s_reload = reload;
    s_set_startup = set_startup;
    s_set_screensaver = set_screensaver;
    s_start_screensaver_now = start_screensaver;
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
    if (s_draft.saved_choices.automatic_updates) store_update_begin(h, FALSE);
    return h;
}

void settings_ui_close(void) {
    if (s_window) DestroyWindow(s_window);
}

BOOL settings_ui_translate(MSG *message) {
    if (!s_window || (message->hwnd != s_window && !IsChild(s_window, message->hwnd)))
        return FALSE;
    if (message->message == WM_KEYDOWN) {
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
