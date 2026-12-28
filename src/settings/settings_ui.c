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
#include <shellapi.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include "settings_ui.h"
#include "settings_actions.h"
#include "settings_layout.h"
#include "../host/environment.h"
#include "settings_options.h"
#include "settings_gallery.h"
#include "settings_rules.h"
#include "settings_values.h"
#include "settings_appearance.h"
#include "settings_builtin.h"
#include "settings_defaults.h"
#include "settings_custom.h"
#include "settings_resources.h"
#include "settings_monitors.h"
#include "settings_preview.h"
#include "settings_search_ui.h"
#include "settings_store_dialog.h"
#include "store_update.h"
#include "settings_live.h"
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
#define ID_WEATHER_CITY 559
#define ID_WEATHER_FIND 560
#define ID_WEATHER_MAP 574
#define ID_WEATHER_ZOOM_IN 575
#define ID_WEATHER_ZOOM_OUT 576
#define ID_WEATHER_RESET 577
#define ID_WEATHER_REFRESH 578
#define ID_WEATHER_SET 579
#define ID_WEATHER_RESTORE 580
#define ID_WEATHER_LAYER 581
#define DISCOVER_WORLD_TIMER 5
#define ALCHEMY_START_TIMER 6
#define SAVE_TIMER 8
#define WM_SAVE_READY (WM_APP + 14)
#define ID_SECTION_PRESET 176
#define ID_SECTION_APPLY 177
#define ID_LEGACY_DEFAULTS 178
#define ID_CUSTOM_PRESETS 180
#define ID_CUSTOM_LOAD 181
#define ID_CUSTOM_OPEN 182
#define ID_CUSTOM_SAVE 183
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
#define ID_SIZE_COMBO 116
#define ID_STORE_CHECK 128
#define ID_AUTO_UPDATE 129
#define ID_ABOUT_REVIEW 145
#define ID_ABOUT_GITHUB 146
#define ID_ABOUT_CONTACT 147

#define CLS_PAGE L"AsciiWall.Settings.Page"
static SettingControl s_controls[SETTING_COUNT];
static SettingsDraft s_draft;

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
static HWND s_window, s_subtab_label, s_tree_lights, s_fps_defaults, s_size_combo;
static HWND s_size_label, s_legacy_defaults, s_section_preset, s_section_apply;
static SettingsLivePage s_live_page;
static SettingsMonitors s_monitors;

static SettingsPreview s_preview;

static SettingsLibrary s_discover;

static struct {
    LegacyVisualizerStart *start;
    WCHAR display_identity[ARRAYSIZE(((DesktopDisplay *)0)->identity)];
    BOOL save_draft, shared;
} s_alchemy;

static HWND s_custom_presets, s_custom_load, s_custom_open, s_custom_save;
static HWND s_preset_buttons[PRESET_COUNT];
static HWND s_set_scene, s_save_tuning;
static HWND s_heading, s_save, s_cancel, s_randomize, s_reset, s_status;
static HWND s_wallpaper_enabled, s_run_at_startup, s_screensaver_enabled;
static HWND s_start_screensaver, s_screensaver_hint, s_hint;
static HWND s_about_name, s_about_intro, s_about_support, s_about_feedback;
static HWND s_about_review, s_about_github, s_about_contact;
static HWND s_mouse_interactions, s_ground_trace_permanent;
static SettingsSearchUI s_search;
static HWND s_store_version, s_store_tooltip, s_auto_update;
static HINSTANCE s_instance;
static const WCHAR *s_ini;
static SettingsReloadFn s_reload;
static SettingsRegistration s_registration;

typedef struct {
    WCHAR ini[MAX_PATH];
    DesktopDisplays displays;
    MonitorProfiles profiles;
    LONG references, done;
    int hz;
    BOOL ready, obsolete;
} DisplayRead;

static DisplayRead *s_display_read;
static BOOL s_list_available, s_list_loaded;

typedef struct PendingSave {
    struct PendingSave *next;
    SettingsWrite write;
    SettingsWrite *original;
    DisplayRead refresh;
    LegacyVisualizer *prepared;
    HWND window;
    LONG references, done;
    unsigned world_request;
    SettingsStartupFn set_startup;
    SettingsScreensaverFn set_saver;
    BOOL startup_saved, screensaver_saved;
} PendingSave;

static PendingSave *s_writing;
static BOOL s_close_after_save, s_exit_after_save, s_refresh_displays;
static unsigned s_world_request;

#define WM_STARTUP_RESULT (WM_APP + 11)
static UINT_PTR s_startup_generation;
static SettingsStartupFn s_pending_startup;

typedef struct {
    HWND window;
    UINT_PTR generation;
    SettingsStartupQuery query;
} StartupQuery;

static DWORD WINAPI read_startup(void *context) {
    StartupQuery *request = context;
    BOOL enabled = FALSE;
    BOOL available = request->query(&enabled);
    // Only scalar data crosses the window boundary. Closing never waits on Windows.
    PostMessageW(request->window, WM_STARTUP_RESULT, request->generation, available ? !!enabled : -1);
    free(request);
    return 0;
}

static void finish_startup_query(LPARAM result) {
    s_registration.set_startup = result < 0 ? NULL : s_pending_startup;
    s_pending_startup = NULL;
    s_registration.startup = result > 0;
    SendMessageW(s_run_at_startup, BM_SETCHECK, result > 0 ? BST_CHECKED : BST_UNCHECKED, 0);
    SetWindowTextW(s_run_at_startup, result < 0 ? L"Run at Windows startup (unavailable)" :
                                                L"Run at Windows startup");
    EnableWindow(s_run_at_startup, result >= 0);
}
static SettingsScreensaverStartFn s_start_screensaver_now;
static SettingsDiscoverActions s_discover_actions;
static SettingsNavigation s_navigation = { .category = -1 };
static int s_selected_preset = -1;
static void commit_value_edit(int index);
static SettingsValues s_values = { .draft = &s_draft, .controls = s_controls, .commit = commit_value_edit };
static BOOL s_keyboard_focus;
static BOOL s_manual_update;
static unsigned s_check_dots;
static HFONT s_fonts[FONT_COUNT];
static SettingsPalette s_palette;
static SettingsViewport s_view = { .layout_page = -2, .dpi = 96 };
static HWND s_viewport, s_body, s_content, s_scrollbar, s_desktop_title, s_playback_title;
static LRESULT CALLBACK scrollbar_proc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
static BOOL s_ready;
static SettingsAppearance appearance(void);
static void arrange_window(int page);
static void scroll_to(int y) { settings_scroll_to(&s_view, y); }
static void show_page(int page);
static void update_global_save(void);
static void update_monitor_tooltip(void);
static LRESULT CALLBACK page_proc(HWND h, UINT m, WPARAM w, LPARAM l);
enum { CONTROL_OTHER, CONTROL_COMBO, CONTROL_SLIDER };
static LRESULT CALLBACK content_control_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR kind);

static HICON s_app_icon;

static COLORREF s_alchemy_title_color = RGB(132, 93, 0);
static const WCHAR s_alchemy_warning[] =
    L"High RAM usage. Requires Windows Media Player Legacy libraries, which may be unavailable on this PC.";
#if ASCIIWALL_DEV
#define SETTINGS_VERSION_LABEL L"v" WIDEN_LITERAL(ASCIIWALL_VERSION) L" (dev)"
#else
#define SETTINGS_VERSION_LABEL L"v" WIDEN_LITERAL(ASCIIWALL_VERSION)
#endif
static const WCHAR s_subtitle[] = SETTINGS_VERSION_LABEL;
static const WCHAR s_version_action[] = SETTINGS_VERSION_LABEL L". Check for updates";
static const WCHAR s_check_prompt[] = L"Click to check for updates";
static const WCHAR s_auto_update_label[] = L"Check for and install updates automatically";
static HWND s_store_notice;
// Built-in actions, display controls, the configured Lua slot, Store checks and the catalog.

static int px(int v) { return MulDiv(v, s_view.dpi, 96); }
static void update_draft_status(const WCHAR *message);
static void clear_preset_selection(void);
static BOOL create_value_controls(HWND parent, int page);
static BOOL ensure_option_controls(size_t entry);
static void update_interaction_label(void);
static void configure_section_presets(int page);
static void apply_composition(void);
static void show_monitor_controls(BOOL visible);
static void refresh_monitor_rows(BOOL preserve, DisplayRead *read, BOOL editor_kept);
static void set_page_heading(int page);

static void update_effect_dependencies(void);

static int draft_season(void) {
    return (int)s_draft.values[SETTING_SEASON].draft;
}

static double draft_value(const WCHAR *key) {
    return s_draft.values[setting_index(key)].draft;
}

static const WCHAR *setting_label(const SettingDefinition *definition) {
    if (draft_season() == SEASON_AUTUMN && !wcscmp(definition->key, L"tree_shake_power"))
        return L"Leaf shake amount";
    return definition->label;
}

static const WCHAR *page_label(int page) {
    if (page == PAGE_WEATHER) return draft_season() == SEASON_WINTER ? L"Snow" : L"Rain";
    if (page == PAGE_TREES && draft_season() != SEASON_WINTER) return L"Trees";
    return navigation_pages[page];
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
        if (!campfire_fire_active(&s_draft)) return L"Set fire power and speed above zero to show the campfire.";
        if (draft_season() == SEASON_WINTER) return L"Set flame power and speed. Wind also moves snow.";
        if (draft_season() == SEASON_AUTUMN) return L"Set the campfire. Wind also moves rain and falling leaves.";
        return L"Set flame power and speed. Wind also moves rain.";
    case PAGE_GROUND:
        return campfire_fire_active(&s_draft) ? s_page_hints[page] : L"Enable the campfire to adjust embers and ground glow.";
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
    return campfire_setting_available(&s_draft, index);
}

static void set_control_value(int index, double value) {
    settings_value_set(&s_values, index, value);
}

static void reset_control_value(int index) {
    set_control_value(index, settings_definitions[index].def);
    s_draft.values[index].reset_requested = TRUE;
}

static void show_page_hint(const WCHAR *text) {
    if (s_hint) settings_set_text(s_hint, text);
}

static void commit_value_edit(int index) {
    double previous = s_draft.values[index].draft;
    if (!settings_value_commit(&s_values, index)) {
        update_draft_status(NULL);
        show_page_hint(L"Enter a valid number; the previous value was kept.");
        return;
    }
    const SettingDefinition *definition = &settings_definitions[index];
    if (s_draft.values[index].draft != previous && definition->page != PAGE_SCREEN) clear_preset_selection();
    update_effect_dependencies();
    show_page_hint(page_hint(s_navigation.page));
    update_draft_status(NULL);
}

static BOOL checked(HWND control) {
    return SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

static void update_effect_dependencies(void) {
    SettingsChoices choices = {
        .mouse = checked(s_mouse_interactions),
        .permanent_trails = checked(s_ground_trace_permanent),
        .lights = checked(s_tree_lights),
    };
    EnableWindow(s_ground_trace_permanent, choices.mouse);
    EnableWindow(s_tree_lights, campfire_tree_lights_enabled(&s_draft));
    for (int i = 0; i < SETTING_COUNT; i++) {
        SettingControl *control = &s_controls[i];
        if (!control->value_hwnd) continue;
        BOOL enabled = campfire_setting_enabled(&s_draft, choices, i);
        if (control->track) EnableWindow(control->track, enabled);
        EnableWindow(control->label_hwnd, enabled);
        EnableWindow(control->value_hwnd, enabled);
    }
}

static void refresh_discover_variant(void) {
    preview_variant(&s_preview, s_window, s_discover.entry, &s_discover.drafts.entries[s_discover.entry].edited);
    InvalidateRect(s_discover.image, NULL, FALSE);
}

static BOOL render_snapshot(void) {
    // Preview a number still being typed without committing or rewriting the edit.
    SettingsDraft draft;
    settings_values_preview(&s_values, GetFocus(), &draft);
    SettingsChoices choices = {
        .lights = SendMessageW(s_tree_lights, BM_GETCHECK, 0, 0) == BST_CHECKED,
        .permanent_trails = SendMessageW(s_ground_trace_permanent, BM_GETCHECK, 0, 0) == BST_CHECKED,
    };
    return preview_render(&s_preview, s_window, s_instance, &draft, choices);
}

static void discard_snapshot(void) {
    BOOL redraw = s_preview.snapshot != NULL;
    preview_discard(&s_preview, s_window);
    if (redraw) InvalidateRect(s_discover.image, NULL, FALSE);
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

static WallpaperItem wallpaper_item(size_t slot) {
    return gallery_item(slot, s_monitors.custom_scene);
}

static unsigned saved_wallpaper(void) {
    return actions_saved_wallpaper(&s_monitors);
}

static BOOL wallpaper_playing(unsigned wallpaper) {
    return actions_playing(&s_monitors, wallpaper);
}

static BOOL campfire_detail(void) {
    return s_navigation.category == CATEGORY_PRESETS || s_navigation.category == CATEGORY_SCENE;
}

static BOOL bouquet_detail_open(void) {
    return s_navigation.category == CATEGORY_DISCOVER && s_discover.detail &&
           discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET;
}

static BOOL library_open(void) {
    return s_navigation.category == CATEGORY_DISCOVER && !s_discover.detail;
}

static BOOL catalog_detail(void) {
    return s_navigation.category == CATEGORY_DISCOVER && s_discover.detail;
}

static BOOL map_detail(void) {
    return catalog_detail() && discover_is_weather_map(s_discover.entry);
}

static BOOL library_layout(void) {
    return s_navigation.category == CATEGORY_DISCOVER || campfire_detail();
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
    settings_set_text(s_discover.wallpaper, active ? L"Save changes" : L"Set wallpaper");
    EnableWindow(s_discover.wallpaper, !active || changed ||
                 (wallpaper == IDR_DISCOVER_WORLD && s_discover.new_world_pending));
}

static void update_scene_action(void) {
    BOOL active = wallpaper_playing(0);
    BOOL changed = !s_monitors.custom_scene &&
        (s_values.editing || settings_scene_draft_changed(&s_draft, draft_choices()));
    settings_set_text(s_set_scene, active ? L"Save changes" :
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
        text = s_preview.snapshot ? (active ? L"In use \u00B7 Draft preview" : L"Draft preview")
                                   : (active ? L"In use \u00B7 Static preview" : L"Static preview");
    } else if (catalog_detail() && !map_detail() && wallpaper_playing(discover_wallpaper_id(s_discover.entry))) {
        text = L"In use";
    }
    settings_set_text(s_discover.caption, text);
    ShowWindow(s_discover.caption, *text ? SW_SHOWNA : SW_HIDE);
}

static void schedule_preview(void) {
    if (!s_window || !campfire_detail() || s_monitors.custom_scene) return;
    preview_schedule(&s_preview, s_window);
}

static void refresh_preview(void) {
    if (!campfire_detail() || s_monitors.custom_scene) return;
    if (s_preview.job) {
        if (preview_publish(&s_preview, s_window)) {
            update_caption();
            InvalidateRect(s_discover.image, NULL, FALSE);
        } else if (!s_preview.job) settings_set_text(s_discover.caption, L"Could not update preview");
    } else if (preview_timer_ready(&s_preview, s_window) && !render_snapshot()) {
        settings_set_text(s_discover.caption, L"Could not update preview");
    }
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
    else if (!s_preview.snapshot && !s_preview.due && !s_preview.job) {
        // Show the poster while the first draft is being prepared.
        render_snapshot();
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
    if (custom) settings_set_text(s_discover.description,
        L"These controls edit Campfire settings. Your Lua script may ignore them.");
    if (camp) ShowWindow(s_discover.description, custom ? SW_SHOWNA : SW_HIDE);
    update_global_save();
    if (gallery) {
        WCHAR label[160];
        WallpaperItem current = wallpaper_item(current_slot());
        swprintf(label, ARRAYSIZE(label), L"%ls \u00B7 %ls  \u203A",
                 wallpaper_playing(current.id) ? L"In use" : L"Assigned", current.title);
        settings_set_text(s_discover.current, target ? label : L"Choose a display");
        EnableWindow(s_discover.current, target);
        settings_set_text(s_heading, L"Wallpapers");
        for (size_t i = 0; i < LIBRARY_SIZE; i++) InvalidateRect(s_discover.cards[i], NULL, FALSE);
    }
    InvalidateRect(s_save, NULL, FALSE);
    if (!editor) return;
    ShowWindow(s_discover.back, SW_SHOWNA);
    ShowWindow(s_discover.image, custom || map_detail() ? SW_HIDE : SW_SHOWNA);
    settings_set_text(s_heading, camp ? wallpaper_item(0).title : discover_name(s_discover.entry));
    if (camp) update_scene_action();
}

static void show_discover_controls(BOOL visible) {
    BOOL gallery = visible && !s_discover.detail;
    BOOL detail = visible && s_discover.detail;
    BOOL bouquet_detail = detail && discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET;
    if (!detail) preview_clear_variant(&s_preview);
    BOOL alchemy_detail = detail && discover_wallpaper_id(s_discover.entry) == ID_DISCOVER_LEGACY_ALCHEMY;
    if (!alchemy_detail && !s_alchemy.save_draft) cancel_alchemy_start();
    if (detail && !discover_is_weather_map(s_discover.entry)) preview_poster(&s_preview, s_discover.entry);
    HWND warning_target = gallery_show(&s_discover, gallery, s_monitors.custom_scene);
    set_discover_tooltip(alchemy_detail ? s_discover.title : warning_target);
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
    ShowWindow(s_discover.weather_city, weather_show);
    ShowWindow(s_discover.weather_find, weather_show);
    for (size_t i = 0; i < ARRAYSIZE(s_discover.weather_buttons); i++)
        ShowWindow(s_discover.weather_buttons[i], weather_show);
    BOOL world_detail = detail && discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_WORLD;
    ShowWindow(s_discover.new_world, world_detail ? SW_SHOW : SW_HIDE);
    show_world_status(world_detail);
    if (world_detail) SetTimer(s_window, DISCOVER_WORLD_TIMER, 200, NULL);
    else KillTimer(s_window, DISCOVER_WORLD_TIMER);
    settings_options_show(&s_discover, detail);
    BOOL has_target = s_monitors.selected < s_monitors.active_count;
    BOOL can_set = detail && has_target && discover_wallpaper_id(s_discover.entry);
    BOOL available = !detail || discover_selection_available();
    if (alchemy_detail && available) settings_set_text(s_discover.description, discover_description(s_discover.entry));
    if (detail && !available)
        SetWindowTextW(s_discover.description, L"Enable Windows Media Player Legacy in Windows Optional Features to use Alchemy.");
    BOOL starting = alchemy_detail && s_alchemy.start && !s_alchemy.save_draft;
    EnableWindow(s_discover.wallpaper, available && !starting);
    SetWindowTextW(s_discover.wallpaper, starting ? L"Starting Alchemy\x2026" : L"Set wallpaper");
    ShowWindow(s_discover.wallpaper, can_set && !weather ? SW_SHOW : SW_HIDE);
    settings_set_text(s_discover.weather_set, wallpaper_playing(ID_DISCOVER_WORLD_WEATHER) ? L"Save view" : L"Set wallpaper");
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
    if (assigned) settings_set_text(weather ? s_discover.weather_restore : s_discover.restore,
                                s_monitors.custom_scene ? L"Return to custom Lua" : L"Return to Campfire");
    ShowWindow(s_discover.restore, assigned && !weather ? SW_SHOW : SW_HIDE);
    ShowWindow(s_discover.weather_restore, assigned && weather ? SW_SHOW : SW_HIDE);
}

#define PRESET_TIMER 20
static PresetJob *s_preset_job;
static unsigned s_editor_revision, s_import_revision;

static BOOL exporting_preset(void) {
    return s_preset_job && s_preset_job->operation == PRESET_WRITE;
}

// Keep the old page on screen until the new children have their final bounds.
static void begin_page_change(void) {
    ++s_editor_revision;
    SendMessageW(s_viewport, WM_SETREDRAW, FALSE, 0);
}

static void end_page_change(void) {
    // Composite only the first frame. Leaving this on makes a child repaint
    // draw the entire viewport, including the other sliders and previews.
    LONG_PTR style = GetWindowLongPtrW(s_viewport, GWL_EXSTYLE);
    SetWindowLongPtrW(s_viewport, GWL_EXSTYLE, style | WS_EX_COMPOSITED);
    SendMessageW(s_viewport, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(s_viewport, NULL, NULL,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
    SetWindowLongPtrW(s_viewport, GWL_EXSTYLE, style);
}

static BOOL open_discover_entry(size_t entry) {
    if (entry >= discover_count()) return FALSE;
    if (!ensure_option_controls(entry)) {
        update_draft_status(L"Could not open wallpaper options.");
        return FALSE;
    }
    begin_page_change();
    s_discover.entry = entry;
    s_discover.focus_slot = entry + 1;
    s_discover.library_scroll = s_view.scroll;
    s_view.layout_page = -2;
    s_discover.detail = TRUE;
    SetWindowTextW(s_discover.title, L"Windows audio");
    SetWindowTextW(s_discover.description, discover_description(entry));
    if (discover_is_weather_map(entry)) {
        SetWindowTextW(s_heading, discover_name(entry));
        show_page_hint(discover_description(entry));
    }
    settings_options_configure(&s_discover, s_ini);
    show_discover_controls(TRUE);
    refresh_discover_variant();
    update_library_header();
    arrange_window(PAGE_DISCOVER);
    end_page_change();
    SetFocus(s_discover.back);
    return TRUE;
}

static void open_library_slot(size_t slot) {
    if (slot >= LIBRARY_SIZE) return;
    s_search.saved_query[0] = 0;
    s_discover.library_scroll = s_view.scroll;
    s_discover.focus_slot = slot;
    if (slot) open_discover_entry(slot - 1);
    else {
        show_page(s_monitors.custom_scene ? PAGE_PRESETS : PAGE_LOOK);
        SetFocus(s_discover.back);
    }
}

static void back_to_discover_gallery(void) {
    if (s_search.saved_query[0]) {
        search_ui_restore(&s_search, scroll_to);
        return;
    }
    s_view.layout_page = -2;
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
    ShowWindow(s_tree_lights, page == PAGE_TREES && campfire_tree_lights_available(&s_draft) ? SW_SHOW : SW_HIDE);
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
    settings_live_show(&s_live_page, page == PAGE_LIVE);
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
    ShowWindow(s_desktop_title, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    ShowWindow(s_playback_title, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    arrange_window(page);
}

static SettingsCustomPresets custom_presets(void) {
    return (SettingsCustomPresets){ s_window, s_custom_presets, s_custom_load, s_ini, &s_draft, navigation_pages };
}

static void start_preset(PresetOperation operation, BOOL browse) {
    if (s_preset_job && (s_preset_job->operation != PRESET_LIST || operation == PRESET_LIST)) return;
    if (operation == PRESET_LIST) s_list_loaded = FALSE;
    WCHAR path[MAX_PATH] = L"";
    if (operation == PRESET_LIST) wcscpy(path, s_ini);
    else if (!settings_custom_choose(custom_presets(), operation == PRESET_WRITE, browse, path)) return;
    PresetJob *job = calloc(1, sizeof *job);
    if (!job) {
        show_page_hint(L"Could not start preset operation.");
        return;
    }
    job->notify = s_window;
    job->operation = operation;
    wcscpy(job->path, path);
    job->draft = s_draft;
    job->choices = draft_choices();
    job->references = 2;
    if (!SetTimer(s_window, PRESET_TIMER, 150, NULL) ||
        !QueueUserWorkItem(settings_custom_worker, job, WT_EXECUTEDEFAULT)) {
        if (!s_preset_job) KillTimer(s_window, PRESET_TIMER);
        free(job);
        show_page_hint(L"Could not start preset operation.");
        return;
    }
    settings_custom_release(s_preset_job);
    s_preset_job = job;
    s_import_revision = s_editor_revision;
    EnableWindow(s_custom_presets, FALSE);
    EnableWindow(s_custom_load, FALSE);
    EnableWindow(s_custom_open, operation == PRESET_LIST);
    EnableWindow(s_custom_save, operation == PRESET_LIST);
}

static void show_page(int page) {
    if (page < 0 || page >= PAGE_COUNT) return;
    int requested = page;
    BOOL replacing = page == s_navigation.page && s_navigation.category != CATEGORY_SEARCH;
    page = navigation_destination(page, s_monitors.available, &s_draft);
    if (!create_value_controls(s_content, page)) {
        show_page_hint(L"Could not open this settings page.");
        return;
    }
    begin_page_change();
    if (page == PAGE_DISCOVER) {
        if (s_discover.detail) s_view.layout_page = -2;
        s_discover.detail = FALSE;
    }
    if (page == PAGE_PRESETS || (page >= PAGE_LOOK && page <= PAGE_INTERACTION)) s_discover.focus_slot = 0;
    navigation_select(&s_navigation, page, &s_draft, page_label, requested != page);
    search_ui_clear(&s_search);
    set_page_heading(page);
    show_page_controls(page);
    if (page == PAGE_PRESETS) start_preset(PRESET_LIST, FALSE);
    search_ui_hide(&s_search);
    if (!catalog_detail()) SetWindowTextW(s_hint, page_hint(page));
    update_effect_dependencies();
    end_page_change();
    if (replacing && requested != page)
        SetFocus(page == PAGE_SKY ? s_navigation.list : s_navigation.tabs[0]);
}

static void refresh_scene_page(void) {
    if (s_navigation.category != CATEGORY_SCENE) return;
    if (navigation_destination(s_navigation.page, s_monitors.available, &s_draft) != s_navigation.page) {
        show_page(s_navigation.page);
        return;
    }
    navigation_select(&s_navigation, s_navigation.page, &s_draft, page_label, TRUE);
    set_page_heading(s_navigation.page);
    show_page_hint(page_hint(s_navigation.page));
    show_page_controls(s_navigation.page);
}

static void add_search_target(const WCHAR *key, const WCHAR *label, int page,
                              int control_index, int command_id) {
    if (s_search.target_count >= ARRAYSIZE(s_search.targets)) return;
    s_search.targets[s_search.target_count++] = (SearchTarget){
        .key = key, .label = label, .page_label = page_label(page),
        .category_label = page == PAGE_DISCOVER ? L"Wallpapers \u00B7 Discover" :
                          navigation_category(page) == CATEGORY_GENERAL ? L"Settings \u00B7 System" :
                          navigation_category(page) == CATEGORY_SCENE ? L"Campfire \u00B7 Scene" :
                          navigation_categories[navigation_category(page)],
        .page = page, .control_index = control_index, .command_id = command_id,
    };
}


static void add_catalog_control(size_t entry, const WCHAR *key, const WCHAR *label, int command) {
    int index = s_search.target_count;
    add_search_target(key, label, PAGE_DISCOVER, -1, command);
    if (index == s_search.target_count) return;
    s_search.targets[index].entry = entry;
    s_search.targets[index].page_label = discover_name(entry);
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
    s_search.target_count = 0;
    for (int i = 0; i < SETTING_COUNT; i++)
        add_search_target(settings_definitions[i].key, setting_label(&settings_definitions[i]),
                          settings_definitions[i].page, i, 0);
    for (int i = 0; i < ARRAYSIZE(extra); i++)
        if (extra[i].command_id != ID_TREE_LIGHTS || campfire_tree_lights_available(&s_draft))
            add_search_target(extra[i].key, extra[i].label, extra[i].page, -1,
                              extra[i].command_id);
    if (s_monitors.available) {
        add_search_target(L"monitors current scene", L"Displays and shared wallpapers", PAGE_MONITORS, -1, ID_MONITOR_SHARED);
        add_search_target(L"symbol_size font size", L"Symbol size", PAGE_MONITORS, -1, ID_MONITOR_SYMBOL_SIZE);
    }
    if (s_monitors.active_count == 1)
        add_search_target(L"symbol_size font size", L"Symbol size", PAGE_SCREEN, -1, ID_SINGLE_SYMBOL_SIZE);
    for (int i = 0; i < PRESET_COUNT; i++)
        add_search_target(L"scene preset", builtin_card(i).name, PAGE_PRESETS, -1, ID_PRESET_BASE+i);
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

static const WCHAR *search_category(int page) {
    return navigation_categories[navigation_category(page)];
}

static void update_search_results(void) {
    if (!s_search.edit) return;
    initialize_search_targets();
    s_search.hint = s_hint;
    s_search.category = search_category;
    search_ui_update(&s_search, setting_available);
}

static void show_search(void) {
    begin_page_change();
    navigation_select(&s_navigation, -1, &s_draft, page_label, FALSE);
    SetWindowTextW(s_heading, L"Search results");
    show_page_controls(-1);
    update_search_results();
    end_page_change();
}

static void open_search_row(int row) {
    const SearchTarget *target = search_ui_select(&s_search, row, s_view.scroll);
    if (!target) return;
    show_page(target->page);
    if (target->page == PAGE_DISCOVER) {
        if (target->command_id >= DISCOVER_CATALOG_SIZE) {
            if (!open_discover_entry(target->entry)) return;
            int i = target->command_id-ID_DISCOVER_OPTION;
            HWND focus = NULL;
            if (target->command_id == ID_DISCOVER_NEW_BOUQUET) focus = s_discover.new_bouquet;
            else if (i < 0) focus = GetDlgItem(s_content, target->command_id);
            else focus = settings_option_control(&s_discover, (size_t)i);
            if (focus && IsWindowEnabled(focus)) SetFocus(focus);
            return;
        }
        if (!open_discover_entry((size_t)target->command_id)) return;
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
    settings_values_normalize_trees(&s_values);
    for (int i = 0; i < SETTING_COUNT; i++) settings_value_sync(&s_values, i);
    SendMessageW(s_size_combo, CB_SETCURSEL, choices.size - 1, 0);
    SendMessageW(s_tree_lights, BM_SETCHECK, choices.lights ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_wallpaper_enabled, BM_SETCHECK, choices.wallpaper ? BST_CHECKED : BST_UNCHECKED, 0);
    if (s_auto_update)
        SendMessageW(s_auto_update, BM_SETCHECK, choices.automatic_updates ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_mouse_interactions, BM_SETCHECK, choices.mouse ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_ground_trace_permanent, BM_SETCHECK, choices.permanent_trails ? BST_CHECKED : BST_UNCHECKED, 0);
    update_effect_dependencies();
}

static void keep_current_draft(void) {
    monitors_keep(&s_monitors, &s_draft, draft_choices());
}

static void activate_scene_draft(void) {
    ++s_editor_revision;
    sync_scene_controls(monitors_activate(&s_monitors, s_ini, &s_draft));
    clear_preset_selection();
    initialize_search_targets();
}

static void set_page_heading(int page) {
    const WCHAR *name = navigation_category(page) == CATEGORY_GENERAL ? L"Settings" : page_label(page);
    SetWindowTextW(s_heading, campfire_detail() ? wallpaper_item(0).title : name);
}

static void refresh_monitor_rows(BOOL preserve, DisplayRead *read, BOOL editor_kept) {
    if (!read->ready) {
        if (editor_kept) activate_scene_draft();
        return;
    }
    int hz = read->hz;
    if (hz != settings_definitions[SETTING_FPS].max) {
        settings_set_refresh_rate(hz);
        for (int i = SETTING_FPS; i <= SETTING_FPS_BATTERY; i++) {
            SettingValue *field = &s_draft.values[i];
            const SettingDefinition *def = &settings_definitions[i];
            BOOL clean = field->draft == field->saved && !field->reset_requested;
            field->saved = setting_snap(def, field->saved_raw);
            field->draft = clean ? field->saved : setting_snap(def, field->draft);
            settings_value_sync(&s_values, i);
        }
    }
    BOOL updated = monitors_refresh(&s_monitors, read->profiles, read->displays, preserve,
                                    editor_kept ? NULL : &s_draft, draft_choices());
    read->profiles = (MonitorProfiles){0};
    read->displays = (DesktopDisplays){0};
    if (!updated) {
        if (editor_kept) activate_scene_draft();
        return;
    }
    EnableWindow(s_navigation.rail[CATEGORY_MONITORS], s_monitors.available);
    if (s_monitors.tooltip) SendMessageW(s_monitors.tooltip, TTM_ACTIVATE, !s_monitors.available, 0);
    activate_scene_draft();
}

static BOOL pending_edits(BOOL outside_editor) {
    if (s_values.editing && (!outside_editor || !campfire_detail())) return TRUE;
    return actions_pending(&s_monitors, &s_discover,
        outside_editor && campfire_detail() && !s_monitors.custom_scene,
        outside_editor && catalog_detail(),
        checked(s_run_at_startup) != s_registration.startup ||
        checked(s_screensaver_enabled) != s_registration.screensaver);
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
    // An edit back to the old baseline can still need saving while that
    // baseline is about to be replaced by an in-flight Save all.
    BOOL dirty = pending_edits(FALSE) || (s_writing && s_writing->write.all &&
        InterlockedCompareExchange(&s_writing->done, 0, 0) != 2);
    settings_set_text(s_status, message ? message : s_monitors.target_lost ? L"Choose a connected display" :
                   dirty ? L"Unsaved changes" : L"");
    EnableWindow(s_save, dirty);
    update_global_save();
    if (campfire_detail()) {
        schedule_preview();
        update_caption();
        update_scene_action();
    }
    if (s_navigation.category == CATEGORY_DISCOVER) {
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

static void read_display_data(DisplayRead *read) {
    read->hz = primary_refresh_hz();
    read->ready = (read->displays.items || desktop_displays_read(&read->displays)) &&
        monitor_profiles_read(read->ini, &read->profiles);
}

static void clear_display_data(DisplayRead *read) {
    desktop_displays_free(&read->displays);
    monitor_profiles_free(&read->profiles);
}

static void release_display_read(DisplayRead *read) {
    if (!read || InterlockedDecrement(&read->references)) return;
    clear_display_data(read);
    free(read);
}

static DWORD WINAPI enumerate_displays(void *context) {
    DisplayRead *read = context;
    read_display_data(read);
    InterlockedExchange(&read->done, TRUE);
    release_display_read(read);
    return 0;
}

static void release_save(PendingSave *save) {
    if (InterlockedDecrement(&save->references)) return;
    legacy_visualizer_destroy(save->prepared);
    desktop_displays_free(&save->write.displays);
    clear_display_data(&save->refresh);
    if (save->original) free(save->original->monitors.rows);
    free(save->original);
    free(save->write.monitors.rows);
    free(save);
}

static DWORD WINAPI persist_settings(void *context) {
    PendingSave *save = context;
    SettingsWrite *write = &save->write;
    actions_write(write);
    if (!write->error) {
        wcscpy(save->refresh.ini, write->ini);
        save->refresh.displays = write->displays;
        write->displays = (DesktopDisplays){0};
        read_display_data(&save->refresh);
    }
    if (!write->error && write->all) {
        save->startup_saved = !save->set_startup || save->set_startup(write->startup);
        save->screensaver_saved = !save->set_saver || save->set_saver(write->screensaver);
    }
    InterlockedExchange(&save->done, TRUE);
    PostMessageW(save->window, WM_SAVE_READY, 0, 0);
    release_save(save);
    return 0;
}

static void start_write(PendingSave *save) {
    InterlockedIncrement(&save->references);
    save->window = s_window;
    // Compare against the last completed write, including queued reversals.
    if (save->write.startup == s_registration.startup) save->set_startup = NULL;
    if (save->write.screensaver == s_registration.screensaver) save->set_saver = NULL;
    if (!QueueUserWorkItem(persist_settings, save, WT_EXECUTEDEFAULT)) {
        release_save(save);
        save->write.error = L"Could not start saving settings. Your edits are still open.";
        InterlockedExchange(&save->done, TRUE);
        PostMessageW(save->window, WM_SAVE_READY, 0, 0);
    }
}

// Compare only the newest intent. A, B, A is an ordered reversal.
enum { SAVE_QUEUE_LIMIT = 8 };
static BOOL duplicate_save(const PendingSave *last, const PendingSave *save) {
    if (!last || !last->original || last->prepared || save->prepared ||
        last->world_request != save->world_request) return FALSE;
    const SettingsWrite *a = last->original, *b = &save->write;
    SettingsMonitors m = a->monitors;
    m.rows = b->monitors.rows;
    return a->all == b->all && a->action == b->action && a->wallpaper == b->wallpaper &&
        a->startup == b->startup && a->screensaver == b->screensaver && a->new_world == b->new_world &&
        !memcmp(&a->camera, &b->camera, sizeof a->camera) && !memcmp(&a->drafts, &b->drafts, sizeof a->drafts) &&
        !memcmp(&m, &b->monitors, sizeof m) && (!m.count ||
        !memcmp(a->monitors.rows, m.rows, m.count * sizeof *m.rows));
}

static BOOL queue_save(BOOL all, unsigned wallpaper, WallpaperAction action, LegacyVisualizer *prepared) {
    PendingSave *save = calloc(1, sizeof *save);
    if (!save || !actions_snapshot(&save->write, s_ini, &s_monitors, &s_discover) ||
        (!s_writing && !SetTimer(s_window, SAVE_TIMER, 100, NULL))) {
        if (save) free(save->write.monitors.rows);
        free(save);
        update_draft_status(L"Could not start saving settings. Your edits are still open.");
        return FALSE;
    }
    save->references = 1;
    SettingsWrite *write = &save->write;
    write->all = all;
    write->wallpaper = wallpaper;
    write->action = action;
    if (!all && wallpaper == ID_DISCOVER_WORLD_WEATHER &&
        !weather_map_camera(s_discover.weather_map, &write->camera)) {
        if (!s_writing) KillTimer(s_window, SAVE_TIMER);
        release_save(save);
        show_page_hint(L"Wait for the map to open before setting the wallpaper.");
        return FALSE;
    }
    write->startup = checked(s_run_at_startup);
    write->screensaver = checked(s_screensaver_enabled);
    save->set_startup = s_registration.set_startup;
    save->set_saver = s_registration.set_screensaver;
    save->world_request = s_world_request;
    save->prepared = prepared;
    PendingSave *last = NULL;
    unsigned depth = 0;
    for (PendingSave *p = s_writing; p; p = p->next) {
        last = p;
        depth++;
    }
    if (duplicate_save(last, save)) {
        release_save(save);
        return TRUE;
    }
    if (depth >= SAVE_QUEUE_LIMIT) {
        save->prepared = NULL;
        release_save(save);
        SetWindowTextW(s_status, L"Save queue full. Wait for a save to finish and try again.");
        show_page_hint(L"Save queue full. Try again after a save finishes.");
        return FALSE;
    }
    // Readback mutates the writer's copy. Retain one independent comparison key.
    save->original = malloc(sizeof *write);
    if (save->original) {
        *save->original = *write;
        if (!actions_snapshot(save->original, s_ini, &s_monitors, &s_discover)) {
            free(save->original);
            save->original = NULL;
        }
    }
    if (last) {
        if (last->original) free(last->original->monitors.rows);
        free(last->original);
        last->original = NULL;
        last->next = save;
    } else s_writing = save;
    if (save == s_writing) {
        if (s_display_read) s_display_read->obsolete = TRUE;
        start_write(save);
    }
    SetWindowTextW(s_status, L"Saving...");
    return TRUE;
}

static void save_settings_with_alchemy(LegacyVisualizer *prepared) {
    HWND focus = GetFocus();
    int focused_index = focus ? GetDlgCtrlID(focus) - ID_VALUE_BASE : -1;
    if (focused_index >= 0 && focused_index < SETTING_COUNT && s_controls[focused_index].track
        && focus == s_controls[focused_index].value_hwnd)
        commit_value_edit(focused_index);
    update_effect_dependencies();
    keep_current_draft();
    if (!prepared && actions_need_alchemy(&s_monitors)) {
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
    if (!queue_save(TRUE, 0, WALLPAPER_SET, prepared)) legacy_visualizer_destroy(prepared);
}

static void finish_save_all(PendingSave *save, BOOL was_auto_update) {
    SettingsWrite *write = &save->write;
    BOOL startup_saved = save->startup_saved, screensaver_saved = save->screensaver_saved;
    if (save->set_startup) {
        if (startup_saved) s_registration.startup = write->startup;
        else if (checked(s_run_at_startup) == write->startup)
            SendMessageW(s_run_at_startup, BM_SETCHECK, s_registration.startup ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    if (save->set_saver && screensaver_saved) s_registration.screensaver = write->screensaver;
    show_monitor_controls(s_navigation.page == PAGE_MONITORS && s_navigation.category != CATEGORY_SEARCH);
    if (s_navigation.category == CATEGORY_SEARCH) update_search_results();
    else if (s_navigation.category == CATEGORY_DISCOVER) {
        if (s_discover.detail) {
            settings_options_configure(&s_discover, s_ini);
            refresh_discover_variant();
        }
        show_discover_controls(TRUE);
    }
    else if (s_navigation.category == CATEGORY_PRESETS) {
        set_page_heading(PAGE_PRESETS);
        show_page_hint(page_hint(PAGE_PRESETS));
    } else refresh_scene_page();
    if (was_auto_update && !s_draft.saved_choices.automatic_updates && !s_manual_update) store_update_cancel(s_window);
    update_library_header();
    if (catalog_detail()) arrange_window(PAGE_DISCOVER);
    update_draft_status(startup_saved && screensaver_saved && !pending_edits(FALSE) ? L"Saved" : NULL);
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
        show_discover_controls(s_navigation.page == PAGE_DISCOVER);
    }
    save_settings_with_alchemy(NULL);
}

static void clear_permanent_trails(void) {
    SendMessageW(s_ground_trace_permanent, BM_SETCHECK, BST_UNCHECKED, 0);
}

static void set_preset_lights(BOOL enabled) {
    SendMessageW(s_tree_lights, BM_SETCHECK, enabled ? BST_CHECKED : BST_UNCHECKED, 0);
}

static const BuiltinControls s_builtin = {
    .set = set_control_value, .reset = reset_control_value,
    .available = setting_available, .lights = set_preset_lights, .clear_trails = clear_permanent_trails
};

static int section_preset_index(int page) {
    return builtin_section(page, draft_season());
}

static void configure_section_presets(int page) {
    int index = section_preset_index(page);
    int visible = index >= 0 ? SW_SHOW : SW_HIDE;
    ShowWindow(s_section_preset, visible);
    ShowWindow(s_section_apply, visible);
    if (index < 0) return;
    SendMessageW(s_section_preset, CB_RESETCONTENT, 0, 0);
    SendMessageW(s_section_preset, CB_ADDSTRING, 0, (LPARAM)L"Choose a preset\u2026");
    for (int i = 0; i < SECTION_PRESET_COUNT; i++)
        SendMessageW(s_section_preset, CB_ADDSTRING, 0, (LPARAM)builtin_section_name(index, i));
    SendMessageW(s_section_preset, CB_SETCURSEL, 0, 0);
    EnableWindow(s_section_apply, FALSE);
}

static void apply_composition(void) {
    builtin_composition(&s_builtin, selected_scene_size());
}

static void apply_defaults(void) {
    defaults_size_profile(&s_builtin, selected_scene_size(), draft_season());
    update_effect_dependencies();
}

static void apply_section_preset(int section, int preset) {
    builtin_apply_section(&s_builtin, section, preset);
    refresh_scene_page();
    update_effect_dependencies();
}

static void apply_scene_preset(int preset) {
    builtin_apply_scene(&s_builtin, preset);
    refresh_scene_page();
    update_effect_dependencies();
    clear_preset_selection();
    s_selected_preset = preset;
    InvalidateRect(s_preset_buttons[preset], NULL, TRUE);
    update_draft_status(NULL);
}

static void apply_preset_draft(const PresetDraft *draft) {
    if (draft->size) {
        SendMessageW(s_size_combo, CB_SETCURSEL, draft->size - 1, 0);
        apply_composition();
    }
    for (int i = 0; i < SETTING_COUNT; i++)
        if (draft->has_value[i]) set_control_value(i, draft->values[i]);
    settings_values_normalize_trees(&s_values);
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
        !SetWindowSubclass(*out, content_control_proc, 2,
            !wcscmp(klass, WC_COMBOBOXW) ? CONTROL_COMBO :
            !wcscmp(klass, TRACKBAR_CLASSW) ? CONTROL_SLIDER : CONTROL_OTHER)) {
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

static void discard_children_since(int first) {
    while (s_child_count > first) DestroyWindow(s_children[--s_child_count].window);
}

static BOOL ensure_option_controls(size_t entry) {
    size_t count;
    if (s_discover.options_ready || !discover_options(entry, &count)) return TRUE;
    int first = s_child_count;
    if (!settings_options_build(&s_discover, s_content, create_child)) {
        discard_children_since(first);
        for (size_t i = 0; i < DISCOVER_MAX_OPTIONS; i++) {
            s_discover.labels[i] = s_discover.sliders[i] = s_discover.values[i] = NULL;
            s_discover.choices[i] = s_discover.checkboxes[i] = NULL;
        }
        return FALSE;
    }
    // Keep the original tab order even when other pages were opened first.
    HWND previous = s_discover.weather_buttons[WEATHER_MAP_REFRESH];
    for (int i = first; i < s_child_count; i++) {
        HWND child = s_children[i].window;
        SetWindowPos(child, previous, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        previous = child;
    }
    s_discover.options_ready = TRUE;
    return TRUE;
}

static BOOL create_value_controls(HWND parent, int page) {
    int first_child = s_child_count;
    HWND previous = page == PAGE_SCREEN ? s_fps_defaults : s_ground_trace_permanent;
    for (int i = 0; i < SETTING_COUNT; i++) {
        SettingControl *c = &s_controls[i];
        const SettingDefinition *definition = &settings_definitions[i];
        if (definition->page != page || c->value_hwnd) continue;
        if (!settings_value_create(&s_values, parent, i, setting_label(definition), previous, create_child))
            goto failed;
        previous = c->value_hwnd;
    }
    if (page == PAGE_SCREEN && previous != s_fps_defaults) {
        UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
        SetWindowPos(s_monitors.single_size_label, previous, 0,0,0,0,flags);
        SetWindowPos(s_monitors.single_size, s_monitors.single_size_label, 0,0,0,0,flags);
    }
    return TRUE;
failed:
    discard_children_since(first_child);
    for (int i = 0; i < SETTING_COUNT; i++)
        if (settings_definitions[i].page == page)
            s_controls[i] = (SettingControl){0};
    return FALSE;
}

static void update_interaction_label(void) {
    int index = setting_index(L"tree_shake_power");
    SettingControl *c = &s_controls[index];
    if (!c->value_hwnd) return;
    const WCHAR *label = setting_label(&settings_definitions[index]);
    settings_set_text(c->label_hwnd, label);
    settings_set_text(c->track, label);
    settings_set_text(c->input_label, label);
}

static void build_store_version(HWND h) {
    if (!store_update_supported() ||
        !create_child(h, &s_store_version, 0, L"BUTTON",
                      s_version_action,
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

static const WCHAR *store_version_label(void) {
    static const WCHAR *const frames[] = { L"Checking...", L"Checking.", L"Checking..", L"Checking..." };
    return s_manual_update ? frames[s_check_dots] : s_subtitle;
}

static void show_store_update(HWND window, StoreUpdateState result) {
    if (window != s_window || result == STORE_UPDATE_IDLE) return;
    if (result == STORE_UPDATE_CHECKING) {
        // The Store poll drives the animation. Zero keeps all three dots still.
        if (s_manual_update && s_check_dots) {
            s_check_dots = s_check_dots % 3 + 1;
            InvalidateRect(s_store_version, NULL, FALSE);
        }
        return;
    }
    BOOL manual = s_manual_update;
    if (manual) {
        s_manual_update = FALSE;
        SetWindowTextW(s_store_version, s_version_action);
        SendMessageW(s_store_tooltip, TTM_ACTIVATE, TRUE, 0);
        InvalidateRect(s_store_version, NULL, FALSE);
    }
    if (s_store_notice) {
        EnableWindow(window, TRUE);
        DestroyWindow(s_store_notice);
        s_store_notice = NULL;
        if (result == STORE_UPDATE_INSTALLED) return;
    }
    if (result == STORE_UPDATE_READY) {
        if (settings_store_notice(s_instance, window, &s_store_notice)) return;
        store_update_cancel(window);
        result = STORE_UPDATE_DEFERRED;
    }
    if (!manual && result != STORE_UPDATE_DEFERRED && result != STORE_UPDATE_DRAFT_PENDING) return;

    settings_store_feedback(s_instance, window, result);
}

static void begin_manual_update(HWND h) {
    StoreUpdateState result = store_update_begin(h, TRUE);
    if (result == STORE_UPDATE_IDLE) return;
    s_manual_update = TRUE;
    if (result == STORE_UPDATE_CHECKING) {
        BOOL animate = FALSE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
        s_check_dots = animate ? 1 : 0;
        SendMessageW(s_store_tooltip, TTM_ACTIVATE, FALSE, 0);
        SetWindowTextW(s_store_version, L"Checking for updates");
        InvalidateRect(s_store_version, NULL, FALSE);
    } else {
        show_store_update(h, result);
    }
}

static void show_monitor_controls(BOOL visible) {
    monitors_show(&s_monitors, visible, wallpaper_item(0).title);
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
    if (s_navigation.page == PAGE_MONITORS) show_monitor_controls(TRUE);
    else {
        discard_snapshot();
        if (s_navigation.category == CATEGORY_SCENE) refresh_scene_page();
        else {
            show_page_hint(page_hint(s_navigation.page));
            show_page_controls(s_navigation.page);
        }
    }
    update_draft_status(NULL);
}

static void set_wallpaper_draft(unsigned wallpaper) {
    if (monitors_set_wallpaper(&s_monitors, wallpaper)) update_draft_status(NULL);
}

static BOOL apply_wallpaper(unsigned wallpaper, WallpaperAction action, LegacyVisualizer *prepared) {
    if (!s_monitors.target_lost && s_monitors.selected < s_monitors.active_count) keep_current_draft();
    if (prepared && s_monitors.saved_share != s_alchemy.shared) {
        show_page_hint(L"Display mode changed. Check Displays and try again.");
        return FALSE;
    }
    return queue_save(FALSE, wallpaper, action, prepared);
}

static void finish_apply(WallpaperAction action) {
    if (catalog_detail()) {
        settings_options_configure(&s_discover, s_ini);
        refresh_discover_variant();
    }
    if (s_navigation.category == CATEGORY_DISCOVER) show_discover_controls(TRUE);
    else show_page_hint(page_hint(s_navigation.page));
    update_draft_status(NULL);
    update_library_header();
    if (catalog_detail()) arrange_window(PAGE_DISCOVER);
    if (!IsWindowEnabled(s_save))
        SetWindowTextW(s_status, action == WALLPAPER_SAVE_TUNING ? L"Changes saved" : L"Wallpaper applied");
}

static void accept_write(PendingSave *save) {
    SettingsWrite *write = &save->write;
    BOOL was_auto_update = s_draft.saved_choices.automatic_updates;
    keep_current_draft();
    actions_accept(write, &s_monitors, &s_discover.drafts);
    if (!s_auto_update) s_monitors.shared.saved_choices.automatic_updates = FALSE;
    BOOL world = write->new_world && (write->all || write->wallpaper == IDR_DISCOVER_WORLD);
    if (world) {
        discover_new_world();
        if (s_world_request == save->world_request) s_discover.new_world_pending = FALSE;
    }
    for (PendingSave *next = save->next; next; next = next->next) {
        actions_accept(write, &next->write.monitors, &next->write.drafts);
        if (world && next->world_request == save->world_request) next->write.new_world = FALSE;
    }
    reload_with_alchemy(save->prepared);
    save->prepared = NULL;
    // The rebased monitor drafts already include any edits made during the write.
    if (s_refresh_displays || !save->refresh.ready) {
        activate_scene_draft();
        SetTimer(s_window, MONITOR_REFRESH_TIMER, 40, NULL);
    } else {
        KillTimer(s_window, MONITOR_REFRESH_TIMER);
        release_display_read(s_display_read);
        s_display_read = NULL;
        refresh_monitor_rows(TRUE, &save->refresh, TRUE);
    }
    if (write->all) finish_save_all(save, was_auto_update);
    else finish_apply(write->action);
}

static void poll_write(HWND h) {
    PendingSave *save = s_writing;
    // Claim the completion once, even if a failure dialog pumps messages.
    if (!save || InterlockedCompareExchange(&save->done, 2, 1) != 1) return;
    InterlockedIncrement(&save->references);
    if (save->write.error) {
        s_close_after_save = s_exit_after_save = FALSE;
        update_draft_status(NULL);
        if (save->write.all) MessageBoxW(h, save->write.error, L"AsciiWall settings", MB_OK | MB_ICONERROR);
        else {
            show_page_hint(save->write.error);
            if (catalog_detail()) arrange_window(PAGE_DISCOVER);
        }
    } else accept_write(save);
    BOOL closed = s_writing != save;
    release_save(save);
    if (closed) return;
    s_writing = save->next;
    release_save(save);
    if (s_writing) start_write(s_writing);
    else KillTimer(h, SAVE_TIMER);
    if (!s_writing && !exporting_preset() && s_close_after_save) {
        HWND owner = s_exit_after_save ? GetWindow(h, GW_OWNER) : NULL;
        DestroyWindow(h);
        if (owner) PostMessageW(owner, WM_CLOSE, 0, 0);
    }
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

    show_discover_controls(s_navigation.page == PAGE_DISCOVER);
    if (!prepared) {
        update_draft_status(L"Windows Alchemy could not start.");
        return;
    }
    if (s_monitors.selected >= s_monitors.active_count ||
        wcscmp(s_alchemy.display_identity, s_monitors.rows[s_monitors.selected].display.identity)) {
        show_page_hint(L"Display changed. Choose a connected display and try again.");
        if (catalog_detail()) arrange_window(PAGE_DISCOVER);
        legacy_visualizer_destroy(prepared);
    } else if (!apply_wallpaper(ID_DISCOVER_LEGACY_ALCHEMY, WALLPAPER_SET, prepared)) {
        legacy_visualizer_destroy(prepared);
    }
}

static void change_discover_option(size_t index, int value) {
    BOOL refresh;
    if (!settings_option_set(&s_discover, index, value, &refresh)) return;
    if (refresh) refresh_discover_variant();
    update_draft_status(NULL);
}

static void set_symbol_size_draft(size_t index, HWND control) {
    if (monitors_set_symbol_size(&s_monitors, index, control)) update_draft_status(NULL);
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

static void update_monitor_tooltip(void) {
    if (!s_monitors.tooltip) return;
    TOOLINFOW tool = { .cbSize = sizeof tool, .hwnd = s_window, .uId = ID_NAV_BASE + CATEGORY_MONITORS };
    GetWindowRect(s_navigation.rail[CATEGORY_MONITORS], &tool.rect);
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
        !create_child(h, &s_monitors.reassign, 0, L"BUTTON", L"Reassign settings\u2026",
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
        if (!monitors_add_symbol_sizes(s_monitors.symbol_size[i])) return FALSE;
    }
    if (!create_child(h, &s_monitors.single_size_label, 0, L"STATIC", L"Symbol size",
            WS_CHILD | SS_CENTERIMAGE, 431, 300, 103, 26, -1) ||
        !create_child(h, &s_monitors.single_size, 0, WC_COMBOBOXW, L"",
            tab | WS_VSCROLL | CBS_DROPDOWNLIST, 545, 300, 209, 157, ID_SINGLE_SYMBOL_SIZE) ||
        !monitors_add_symbol_sizes(s_monitors.single_size)) return FALSE;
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
    HWND weather_layer_label, city_label;
    if (!create_accessible_label(h, &weather_layer_label, L"Weather layer") ||
        !create_child(h, &s_discover.weather_layer, 0, WC_COMBOBOXW, L"",
            combo, 557, 82, 197, 138, ID_WEATHER_LAYER) ||
        !create_accessible_label(h, &city_label, L"Search cities") ||
        !create_child(h, &s_discover.weather_city, 0, L"EDIT", L"",
            tab | WS_BORDER | ES_AUTOHSCROLL, 0, 0, 200, 26, ID_WEATHER_CITY) ||
        !create_child(h, &s_discover.weather_find, 0, L"BUTTON", L"Find city",
            tab, 0, 0, 88, 26, ID_WEATHER_FIND) ||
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
    SendMessageW(s_discover.weather_city, EM_SETCUEBANNER, TRUE, (LPARAM)L"Search cities");
    SendMessageW(s_discover.weather_city, EM_SETLIMITTEXT, 255, 0);
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Temperature");
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Wind speed");
    SendMessageW(s_discover.weather_layer, CB_ADDSTRING, 0, (LPARAM)L"Temperature + wind");
    s_discover.tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        h, NULL, GetModuleHandleW(NULL), NULL);
    if (!s_discover.tooltip) return FALSE;
    SendMessageW(s_discover.tooltip, TTM_SETMAXTIPWIDTH, 0, px(280));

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
        !create_child(h, &s_search.edit, 0, L"EDIT", L"",
        visible | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 500, 18, 254, 26, ID_SEARCH_EDIT))
        return FALSE;
    SendMessageW(s_search.edit, EM_SETCUEBANNER, FALSE, (LPARAM)L"Search  (Ctrl+F)");
    SendMessageW(s_search.edit, EM_SETLIMITTEXT, 127, 0);
    build_store_version(h);

    if (!navigation_create_rail(&s_navigation, h, create_child)) return FALSE;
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
    if (!navigation_create_tabs(&s_navigation, h, create_child)) return FALSE;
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
        !create_child(h, &s_navigation.list, 0, WC_COMBOBOXW, L"",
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
        if (!create_child(h, &s_preset_buttons[i], 0, L"BUTTON", builtin_card(i).name,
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
        !create_child(h, &s_custom_open, 0, L"BUTTON", L"Open file\u2026",
            tab, 540, 382, 101, 26, ID_CUSTOM_OPEN) ||
        !create_child(h, &s_custom_save, 0, L"BUTTON", L"Save preset\u2026",
            tab, 651, 382, 103, 26, ID_CUSTOM_SAVE))
        return FALSE;
    SendMessageW(s_custom_presets, CB_SETCUEBANNER, 0, (LPARAM)L"Saved presets");

    for (int i = 0; i < SEARCH_PAGE_SIZE; i++)
        if (!create_child(h, &s_search.buttons[i], 0, L"BUTTON", L"",
                tab | BS_LEFT, 190, 153 + i * 29, 564, 26, ID_SEARCH_RESULT_BASE + i))
            return FALSE;
    if (!create_child(h, &s_search.previous, 0, L"BUTTON", L"Previous", tab, 190, 367, 94, 27, ID_SEARCH_PREVIOUS) ||
        !create_child(h, &s_search.page_label, 0, L"STATIC", L"",
            WS_CHILD | SS_CENTER | SS_CENTERIMAGE, 350, 367, 235, 27, ID_SEARCH_PAGE_LABEL) ||
        !create_child(h, &s_search.next, 0, L"BUTTON", L"Next", tab, 660, 367, 94, 27, ID_SEARCH_NEXT))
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
    if (!settings_live_build(&s_live_page, h, s_window, &s_draft.live, s_ini, create_child) ||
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

    SendMessageW(s_run_at_startup, BM_SETCHECK, s_registration.startup ? BST_CHECKED : BST_UNCHECKED, 0);
    if (!s_registration.set_startup) {
        SetWindowTextW(s_run_at_startup, s_pending_startup ? L"Run at Windows startup (checking...)" :
                       ASCIIWALL_DEV ? L"Run at Windows startup (disabled in DEV)" :
                       L"Run at Windows startup (unavailable)");
        EnableWindow(s_run_at_startup, FALSE);
    }
    SendMessageW(s_screensaver_enabled, BM_SETCHECK, s_registration.screensaver ? BST_CHECKED : BST_UNCHECKED, 0);
    if (!s_registration.set_screensaver) {
        EnableWindow(s_screensaver_enabled, FALSE);
        SetWindowTextW(s_screensaver_hint, L"You can preview the screensaver in DEV. Your Windows selection stays unchanged.");
    }
    if (ASCIIWALL_DEV) EnableWindow(s_about_review, FALSE);

    // Tab through Desktop and Playback in visual order. The FPS controls
    // are inserted after Restore FPS defaults on the first visit to Screen.
    HWND order[] = { s_wallpaper_enabled, s_mouse_interactions, s_run_at_startup, s_auto_update, s_fps_defaults };
    HWND previous = s_navigation.tabs[ARRAYSIZE(s_navigation.tabs)-1];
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
    EnableWindow(s_navigation.rail[CATEGORY_MONITORS], FALSE);
    DisplayRead initial = {0};
    wcscpy(initial.ini, s_ini);
    read_display_data(&initial);
    refresh_monitor_rows(FALSE, &initial, FALSE);
    clear_display_data(&initial);
    initialize_search_targets();
    s_ready = TRUE;
    show_page(PAGE_DISCOVER);
    update_draft_status(NULL);
    return TRUE;
}

static const DWORD s_window_style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;

static void update_contrast(void) {
    HIGHCONTRASTW contrast = { .cbSize = sizeof contrast };
    s_view.high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON);
    BOOL dark = !s_view.high_contrast && settings_dark_mode();
    s_palette = settings_palette(dark, s_view.high_contrast);
    s_alchemy_title_color = dark ? RGB(255,195,102) : RGB(132,93,0);
    DwmSetWindowAttribute(s_window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
}

static SettingsAppearance appearance(void) {
    return (SettingsAppearance){ s_fonts, s_view.dpi, s_view.high_contrast, &s_palette,
                                 s_view.high_contrast || s_keyboard_focus };
}

static COLORREF control_surface(HWND control) {
    if (GetParent(control) == s_window) return s_palette.rail;
    if (s_navigation.category == CATEGORY_GENERAL && s_navigation.page == PAGE_SCREEN) {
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
            .active = (id == ID_PRESETS) == (s_navigation.page == PAGE_PRESETS) };
    } else if (id >= ID_GENERAL_TAB && id < ID_GENERAL_TAB + ARRAYSIZE(s_navigation.tabs)) {
        int page = navigation_tabs[id-ID_GENERAL_TAB];
        button = (SettingsButton){ .kind = SETTINGS_TAB, .label = navigation_pages[page], .active = page == s_navigation.page };
    } else if (id >= ID_NAV_BASE && id < ID_NAV_BASE + NAV_COUNT) {
        int category = id - ID_NAV_BASE;
        button = (SettingsButton){ .kind = SETTINGS_NAVIGATION, .label = navigation_categories[category],
            .active = category == navigation_active(&s_navigation) };
    } else if (id >= ID_PRESET_BASE && id < ID_PRESET_BASE + ARRAYSIZE(s_preset_buttons)) {
        int preset = id - ID_PRESET_BASE;
        BuiltinCard card = builtin_card(preset);
        button = (SettingsButton){ .kind = SETTINGS_PRESET_CARD, .label = card.name,
            .description = card.description, .preset = card.style,
            .active = preset == s_selected_preset };
    } else if (id == ID_STORE_CHECK) {
        button = (SettingsButton){ .kind = SETTINGS_VERSION_LINK, .label = store_version_label() };
    } else {
        return FALSE;
    }
    return settings_draw_button(appearance(), item, button);
}

static HBITMAP campfire_poster(void) {
    return preview_campfire_poster(&s_preview, s_instance, s_monitors.custom_scene);
}

static void draw_discover_card(const DRAWITEMSTRUCT *item, size_t slot) {
    WallpaperItem tile = wallpaper_item(slot);
    BOOL active = !s_monitors.target_lost && s_monitors.active_count && tile.id == saved_wallpaper();
    HBITMAP poster = slot ? preview_poster(&s_preview, tile.entry) : campfire_poster();
    gallery_draw(appearance(), item, tile.title, poster, item->hwndItem == s_discover.hot,
                 active, active && wallpaper_playing(tile.id));
}

static BOOL replace_fonts(void) {
    HFONT fonts[FONT_COUNT];
    if (!settings_create_fonts(s_view.dpi, fonts)) return FALSE;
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

static void arrange_window(int page) {
    if (!s_ready) return;
    const SettingsLayoutInput ui = {
        .about_contact = s_about_contact, .about_feedback = s_about_feedback,
        .about_github = s_about_github, .about_intro = s_about_intro, .about_name = s_about_name,
        .about_review = s_about_review, .about_support = s_about_support, .auto_update = s_auto_update,
        .body = s_body, .cancel = s_cancel, .content = s_content, .custom_load = s_custom_load,
        .custom_open = s_custom_open, .custom_presets = s_custom_presets, .custom_save = s_custom_save,
        .desktop_title = s_desktop_title, .fps_defaults = s_fps_defaults,
        .ground_trace_permanent = s_ground_trace_permanent, .heading = s_heading, .hint = s_hint,
        .legacy_defaults = s_legacy_defaults, .menu = s_navigation.menu, .mouse_interactions = s_mouse_interactions,
        .playback_title = s_playback_title, .randomize = s_randomize, .reset = s_reset,
        .run_at_startup = s_run_at_startup, .save = s_save, .save_tuning = s_save_tuning,
        .screensaver_enabled = s_screensaver_enabled, .screensaver_hint = s_screensaver_hint,
        .scrollbar = s_scrollbar, .section_apply = s_section_apply, .section_preset = s_section_preset,
        .set_scene = s_set_scene, .size_combo = s_size_combo, .size_label = s_size_label,
        .start_screensaver = s_start_screensaver, .status = s_status, .store_version = s_store_version,
        .subtab = s_navigation.list, .subtab_label = s_subtab_label, .tree_lights = s_tree_lights,
        .viewport = s_viewport, .wallpaper_enabled = s_wallpaper_enabled, .window = s_window,
        .nav = s_navigation.rail, .preset_buttons = s_preset_buttons, .tabs = { s_navigation.tabs[0], s_navigation.tabs[1], s_navigation.tabs[2] },
        .controls = s_controls, .discover = &s_discover, .live_page = &s_live_page,
        .monitors = &s_monitors, .search = &s_search, .font = s_fonts[FONT_BODY], .dpi = s_view.dpi,
        .current_page = s_navigation.page, .current_category = s_navigation.category,
        .winter = campfire_tree_lights_available(&s_draft),
        .has_section_preset = section_preset_index(s_navigation.page) >= 0,
        .setting_available = setting_available, .library_layout = library_layout(),
        .library_open = library_open(), .catalog_detail = catalog_detail(),
        .campfire_detail = campfire_detail(), .map_detail = map_detail(),
        .bouquet_detail_open = bouquet_detail_open(),
    };
    settings_arrange(&s_view, &ui, page);
    update_monitor_tooltip();
}

static int active_page(void) {
    return s_navigation.category == CATEGORY_SEARCH ? -1 : s_navigation.page;
}

static LRESULT CALLBACK content_control_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR kind) {
    // Native invalidation covers the system thumb, not our centered circle
    // and colored channel. Expand the clip before the trackbar calls BeginPaint.
    if (kind == CONTROL_SLIDER && m == WM_PAINT && !s_view.high_contrast)
        InvalidateRect(h, NULL, FALSE);
    if (m == WM_SETFOCUS) settings_reveal_control(&s_view, h);
    if ((m == WM_MOUSEMOVE || m == WM_MOUSELEAVE) && library_open()) gallery_hover(&s_discover, h, m);
    if (h == s_search.edit && !s_view.high_contrast && GetFocus() != h &&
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
    if (h == s_search.edit && (m == WM_SETFOCUS || m == WM_KILLFOCUS)) InvalidateRect(h, NULL, TRUE);
    if (kind == CONTROL_COMBO && !s_view.high_contrast) {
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
static LRESULT CALLBACK scrollbar_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    static int grab;
    static BOOL hot;
    if (s_view.high_contrast) return DefSubclassProc(h,m,w,l);
    switch (m) {
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: case WM_PRINTCLIENT: {
        PAINTSTRUCT ps;
        HDC dc = m == WM_PAINT ? BeginPaint(h,&ps) : (HDC)w;
        RECT track, thumb = settings_scroll_thumb(&s_view, h);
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
        RECT thumb = settings_scroll_thumb(&s_view, h);
        int y = (short)HIWORD(l);
        if (y < thumb.top || y >= thumb.bottom)
            scroll_to(s_view.scroll+(y < thumb.top ? -s_view.page_size : s_view.page_size));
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
            RECT thumb = settings_scroll_thumb(&s_view, h);
            int travel = s_view.page_size-(thumb.bottom-thumb.top);
            if (travel > 0) scroll_to(MulDiv((short)HIWORD(l)-grab,s_view.scroll_max,travel));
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
        if (settings_scroll_wheel(&s_view, w)) return 0;
        break;
    case WM_HSCROLL:
        if (l && s_window) return SendMessageW(s_window, m, w, l);
        break;
    case WM_VSCROLL:
        if (h == s_viewport && (!l || (HWND)l == s_scrollbar)) {
            SCROLLINFO info = { .cbSize = sizeof info, .fMask = SIF_PAGE | SIF_TRACKPOS };
            GetScrollInfo(s_scrollbar, SB_CTL, &info);
            int position = s_view.scroll;
            switch (LOWORD(w)) {
            case SB_TOP: position = 0; break;
            case SB_BOTTOM: position = s_view.scroll_max; break;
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
            settings_draw_screen(appearance(), dc, &s_view.layout);
        if (m == WM_PAINT) EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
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
    if (dpi != s_view.dpi) {
        UINT previous = s_view.dpi;
        s_view.dpi = dpi;
        if (!replace_fonts()) s_view.dpi = previous;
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

// Return TRUE for a consumed notification, even when the selection was invalid.
static BOOL handle_library_click(int id, HWND source) {
    int slot = gallery_slot(&s_discover, id, source);
    if (library_open() && slot >= 0) {
        open_library_slot(slot);
        return TRUE;
    }
    if (id == ID_DISCOVER_BACK) {
        back_to_discover_gallery();
        return TRUE;
    }
    return FALSE;
}

static BOOL handle_weather_command(int id, int notification, HWND source) {
    if (map_detail() && id == ID_WEATHER_FIND && notification == BN_CLICKED && source == s_discover.weather_find) {
        weather_map_search(s_discover.weather_map, s_discover.weather_city);
        return TRUE;
    }
    if (s_navigation.page == PAGE_DISCOVER && s_discover.detail && notification == CBN_SELCHANGE &&
        id == ID_WEATHER_LAYER && source == s_discover.weather_layer) {
        LRESULT layer = SendMessageW(s_discover.weather_layer, CB_GETCURSEL, 0, 0);
        if (layer >= 0 && layer < WEATHER_LAYER_COUNT)
            weather_map_set_layer(s_discover.weather_map, (WeatherLayer)layer);
        return TRUE;
    }
    if (s_navigation.page == PAGE_DISCOVER && s_discover.detail && notification == BN_CLICKED &&
        id >= ID_WEATHER_ZOOM_IN && id <= ID_WEATHER_REFRESH) {
        weather_map_command(s_discover.weather_map, id - ID_WEATHER_ZOOM_IN);
        return TRUE;
    }
    if (s_navigation.page == PAGE_DISCOVER && s_discover.detail && notification == BN_CLICKED &&
        (id == ID_WEATHER_SET || id == ID_WEATHER_RESTORE) && discover_is_weather_map(s_discover.entry)) {
        set_discover_wallpaper(id == ID_WEATHER_SET ? ID_DISCOVER_WORLD_WEATHER : 0);
        return TRUE;
    }
    return FALSE;
}

static BOOL handle_wallpaper_command(int id, int notification, HWND source) {
    if (id == ID_DISPLAY_TARGET && notification == CBN_SELCHANGE) {
        select_monitor((size_t)SendMessageW(s_discover.displays, CB_GETCURSEL, 0, 0));
        return TRUE;
    }
    if (id == ID_CURRENT_WALLPAPER && notification == BN_CLICKED) {
        open_library_slot(current_slot());
        return TRUE;
    }
    if ((id == ID_CUSTOMIZE || id == ID_PRESETS) && notification == BN_CLICKED) {
        show_page(id == ID_CUSTOMIZE ? PAGE_LOOK : PAGE_PRESETS);
        SetFocus(source);
        return TRUE;
    }
    if (notification == BN_CLICKED && (id == ID_DISCOVER_WALLPAPER || id == ID_DISCOVER_RESTORE)) {
        unsigned wallpaper = discover_wallpaper_id(s_discover.entry);
        if ((wallpaper && discover_selection_available()) || id == ID_DISCOVER_RESTORE)
            set_discover_wallpaper(id == ID_DISCOVER_RESTORE ? 0 : wallpaper);
        return TRUE;
    }
    return FALSE;
}

static BOOL handle_discover_option_command(int id, int notification, HWND source) {
    if (s_navigation.page == PAGE_DISCOVER && notification == BN_CLICKED && id == ID_DISCOVER_NEW_WORLD &&
        s_discover.detail && discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_WORLD) {
        ++s_world_request;
        s_discover.new_world_pending = TRUE;
        update_draft_status(L"New world pending");
        return TRUE;
    }
    if (!catalog_detail()) return FALSE;
    if (notification == BN_CLICKED && id == ID_DISCOVER_NEW_BOUQUET &&
        discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_BOUQUET) {
        const DiscoverPreferences *edited = &s_discover.drafts.entries[s_discover.entry].edited;
        change_discover_option(DISCOVER_BOUQUET_SEED,
            discover_new_bouquet_seed(edited->values[DISCOVER_BOUQUET_SEED]));
        return TRUE;
    }
    return settings_option_command(&s_discover, id, notification, source, change_discover_option);
}

static BOOL handle_monitor_command(int id, int notification, HWND source) {
    if (id == ID_MONITOR_WALLPAPER && notification == CBN_SELCHANGE) {
        LRESULT selected = SendMessageW(s_monitors.wallpaper, CB_GETCURSEL, 0, 0);
        LRESULT wallpaper = SendMessageW(s_monitors.wallpaper, CB_GETITEMDATA, selected, 0);
        if (selected >= 0 && wallpaper >= 0) set_wallpaper_draft((unsigned)wallpaper);
        return TRUE;
    }
    if (notification == BN_CLICKED && id == ID_MONITOR_SHARED) {
        keep_current_draft();
        s_monitors.share = checked(s_monitors.share_button);
        activate_scene_draft();
        show_monitor_controls(TRUE);
        update_draft_status(NULL);
        return TRUE;
    }
    if (notification == BN_CLICKED && (id == ID_MONITOR_PREVIOUS || id == ID_MONITOR_NEXT)) {
        if (id == ID_MONITOR_PREVIOUS && s_monitors.page) s_monitors.page--;
        else if (id == ID_MONITOR_NEXT && (s_monitors.page + 1) * MONITOR_ROWS < s_monitors.count)
            s_monitors.page++;
        show_monitor_controls(TRUE);
        return TRUE;
    }
    if (notification == BN_CLICKED && id == ID_MONITOR_REASSIGN) {
        keep_current_draft();
        if (monitors_reassign(&s_monitors, s_window)) {
            activate_scene_draft();
            show_monitor_controls(TRUE);
            update_draft_status(NULL);
        }
        return TRUE;
    }
    if (notification == BN_CLICKED && id == ID_MONITOR_IDENTIFY) {
        monitors_identify(&s_monitors, s_window, s_instance, s_view.dpi, s_fonts[FONT_HEADING]);
        return TRUE;
    }
    if (notification == BN_CLICKED && id >= ID_MONITOR_ENABLE && id < ID_MONITOR_ENABLE + MONITOR_ROWS) {
        size_t index = s_monitors.page * MONITOR_ROWS + id - ID_MONITOR_ENABLE;
        if (index < s_monitors.count && s_monitors.rows[index].display.identity[0]) {
            MonitorRow *row = &s_monitors.rows[index];
            row->edit.profile.enabled = checked(source);
            row->edit.enabled_changed = row->edit.profile.enabled != row->saved_enabled;
            update_draft_status(NULL);
        }
        return TRUE;
    }
    if (notification == BN_CLICKED && id >= ID_MONITOR_CURRENT && id < ID_MONITOR_CURRENT + MONITOR_ROWS) {
        select_monitor(s_monitors.page * MONITOR_ROWS + id - ID_MONITOR_CURRENT);
        return TRUE;
    }
    if (notification == CBN_SELCHANGE && id == ID_SINGLE_SYMBOL_SIZE && s_monitors.active_count == 1) {
        set_symbol_size_draft(0, source);
        return TRUE;
    }
    if (notification == CBN_SELCHANGE && id >= ID_MONITOR_SYMBOL_SIZE && id < ID_MONITOR_SYMBOL_SIZE + MONITOR_ROWS) {
        size_t index = s_monitors.page * MONITOR_ROWS + id - ID_MONITOR_SYMBOL_SIZE;
        set_symbol_size_draft(index, source);
        return TRUE;
    }
    return FALSE;
}

static BOOL handle_navigation_command(int id, int notification) {
    if (id == ID_SEARCH_EDIT && notification == EN_CHANGE) {
        if (s_search.clearing) return TRUE;
        if (GetWindowTextLengthW(s_search.edit)) show_search();
        else if (s_navigation.category == CATEGORY_SEARCH) {
            show_page(s_navigation.page);
            SetFocus(s_search.edit);
        }
        return TRUE;
    }
    int page;
    if (!navigation_command(&s_navigation, s_window, id, notification, &page)) return FALSE;
    if (id >= ID_NAV_BASE && id < ID_NAV_BASE + NAV_COUNT) s_search.saved_query[0] = 0;
    if (page >= 0) {
        show_page(page);
        if (id == ID_SUBTAB) settings_reveal_control(&s_view, s_navigation.list);
    }
    return TRUE;
}

static BOOL handle_preset_selection_command(int id, int notification) {
    if (id == ID_SIZE_COMBO && notification == CBN_SELCHANGE) {
        apply_composition();
        update_effect_dependencies();
        clear_preset_selection();
        update_draft_status(NULL);
        return TRUE;
    }
    if (id == ID_SECTION_PRESET && notification == CBN_SELCHANGE) {
        EnableWindow(s_section_apply, SendMessageW(s_section_preset, CB_GETCURSEL, 0, 0) > 0);
        return TRUE;
    }
    return FALSE;
}

static BOOL handle_search_result_click(int id) {
    if (id == ID_SEARCH_PREVIOUS || id == ID_SEARCH_NEXT)
        search_ui_turn_page(&s_search, id == ID_SEARCH_PREVIOUS ? -1 : 1);
    else if (id >= ID_SEARCH_RESULT_BASE && id < ID_SEARCH_RESULT_BASE + SEARCH_PAGE_SIZE)
        open_search_row(id - ID_SEARCH_RESULT_BASE);
    else return FALSE;
    return TRUE;
}

static BOOL handle_value_command(int id, int notification, HWND source) {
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
        if (control->track && notification == EN_CHANGE && !s_values.syncing && GetFocus() == source) {
            s_values.editing = source;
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
        return TRUE;
    }
    return FALSE;
}

static void handle_button_click(HWND h, int id, HWND source) {
    if (handle_library_click(id, source) || handle_search_result_click(id)) return;
    if (id >= ID_PRESET_BASE && id < ID_PRESET_BASE + ARRAYSIZE(s_preset_buttons)) {
        apply_scene_preset(id - ID_PRESET_BASE);
        return;
    }
    switch (id) {
    case ID_SAVE: save_settings(); return;
    case ID_SET_SCENE:
        apply_wallpaper(0, wallpaper_playing(0) ? WALLPAPER_SAVE_TUNING : WALLPAPER_SET, NULL);
        return;
    case ID_SAVE_TUNING:
        apply_wallpaper(campfire_detail() ? 0 : discover_wallpaper_id(s_discover.entry),
                        WALLPAPER_SAVE_TUNING, NULL);
        return;
    case ID_ABOUT_REVIEW:
    case ID_ABOUT_GITHUB:
    case ID_ABOUT_CONTACT: {
        if (ASCIIWALL_DEV && id == ID_ABOUT_REVIEW) return;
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
        return;
    }
    case ID_CUSTOM_SAVE:
        start_preset(PRESET_WRITE, TRUE);
        return;
    case ID_CUSTOM_OPEN:
    case ID_CUSTOM_LOAD:
        start_preset(PRESET_READ, id == ID_CUSTOM_OPEN);
        return;
    case ID_RANDOMIZE:
        defaults_randomize(&s_builtin, &s_draft);
        update_effect_dependencies();
        break;
    case ID_DEFAULTS:
        if (s_navigation.page == PAGE_SIZE) SendMessageW(s_size_combo, CB_SETCURSEL, 0, 0);
        defaults_reset_section(&s_builtin, s_navigation.page, draft_season());
        if (s_navigation.page != PAGE_SIZE) refresh_scene_page();
        update_effect_dependencies();
        break;
    case ID_LEGACY_DEFAULTS:
        apply_defaults();
        refresh_scene_page();
        break;
    case ID_SECTION_APPLY: {
        int section = section_preset_index(s_navigation.page);
        int choice = (int)SendMessageW(s_section_preset, CB_GETCURSEL, 0, 0) - 1;
        if (section >= 0 && choice >= 0 && choice < SECTION_PRESET_COUNT)
            apply_section_preset(section, choice);
        break;
    }
    case ID_FPS_DEFAULTS:
        defaults_reset_section(&s_builtin, PAGE_SCREEN, draft_season());
        break;
    case ID_START_SCREENSAVER:
        if (!s_start_screensaver_now || !s_start_screensaver_now())
            MessageBoxW(s_window, L"Could not start the AsciiWall screensaver. Make sure " ASCIIWALL_SAVER L" is beside the app.",
                        L"AsciiWall", MB_OK | MB_ICONERROR);
        return;
    case ID_STORE_CHECK:
        if (source == s_store_version && !s_manual_update) begin_manual_update(h);
        return;
    case ID_CLOSE: settings_ui_close(); return;
    case ID_TREE_LIGHTS:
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
        return;
    }
    if (s_navigation.page != PAGE_SCREEN && s_navigation.page != PAGE_SCREENSAVER)
        clear_preset_selection();
    if (s_navigation.category != CATEGORY_SEARCH) show_page_hint(page_hint(s_navigation.page));
    update_draft_status(NULL);
}

static void handle_settings_command(HWND h, WPARAM w, LPARAM l) {
    int id = LOWORD(w), notification = HIWORD(w);
    HWND source = (HWND)l;
    if (h != s_window) return;
    // The compact menu forwards navigation IDs without a control handle.
    if (!source) {
        if (notification == 0 && id >= ID_NAV_BASE && id < ID_NAV_BASE + NAV_COUNT)
            handle_navigation_command(id, notification);
        return;
    }
    if (GetDlgCtrlID(source) != id || !IsChild(h, source)) return;
    // A popup can open without keyboard focus, including via accessibility tools.
    if (notification == CBN_DROPDOWN) {
        WCHAR name[32];
        if (GetClassNameW(source, name, ARRAYSIZE(name)) && !wcscmp(name, WC_COMBOBOXW))
            s_view.dropdown = source;
    } else if (notification == CBN_CLOSEUP && s_view.dropdown == source) {
        s_view.dropdown = NULL;
    }

    if (handle_navigation_command(id, notification) ||
        handle_value_command(id, notification, source) ||
        handle_monitor_command(id, notification, source) ||
        handle_weather_command(id, notification, source) ||
        handle_wallpaper_command(id, notification, source) ||
        handle_discover_option_command(id, notification, source) ||
        handle_preset_selection_command(id, notification)) return;

    LiveCommand live = settings_live_command(&s_live_page, id, notification);
    if (live == LIVE_CHANGED) update_draft_status(NULL);
    if (live == LIVE_UNHANDLED && notification == BN_CLICKED) handle_button_click(h, id, source);
}

// Stop callbacks while child windows and their handles are still available.
static void stop_window_services(HWND h) {
    release_display_read(s_display_read);
    s_display_read = NULL;
    s_list_loaded = s_list_available = FALSE;
    KillTimer(h, PRESET_TIMER);
    settings_custom_release(s_preset_job);
    s_preset_job = NULL;
    KillTimer(h, SAVE_TIMER);
    preview_clear_variant(&s_preview);
    while (s_writing) {
        PendingSave *save = s_writing;
        s_writing = save->next;
        release_save(save);
    }
    s_close_after_save = s_exit_after_save = s_refresh_displays = FALSE;
    s_ready = FALSE;
    if (s_store_notice) DestroyWindow(s_store_notice);
    s_store_notice = NULL;
    monitors_hide_identifiers(&s_monitors, s_window);
    monitors_release_accessibility(&s_monitors);
    settings_live_close(&s_live_page);
    KillTimer(h, MONITOR_REFRESH_TIMER);
    KillTimer(h, DISCOVER_WORLD_TIMER);
    KillTimer(h, CAMPFIRE_PREVIEW_TIMER);
    weather_map_close(s_discover.weather_map);
    cancel_alchemy_start();
    store_update_cancel(h);
    if (s_store_tooltip) DestroyWindow(s_store_tooltip);
    if (s_monitors.tooltip) DestroyWindow(s_monitors.tooltip);
    if (s_discover.tooltip) DestroyWindow(s_discover.tooltip);
    s_window = NULL;
}

// Children no longer borrow fonts or preview images at WM_NCDESTROY.
static void release_window_resources(void) {
    s_values.editing = NULL;
    s_window = NULL;
    s_status = NULL;
    s_store_version = s_store_tooltip = s_auto_update = NULL;
    s_manual_update = FALSE;
    free(s_monitors.rows);
    memset(&s_monitors, 0, sizeof s_monitors);
    preview_close(&s_preview, NULL);
    memset(&s_discover, 0, sizeof s_discover);
    memset(&s_search, 0, sizeof s_search);
    memset(&s_alchemy, 0, sizeof s_alchemy);
    s_child_count = 0;
    s_navigation = (SettingsNavigation){ .category = -1 };
    s_selected_preset = -1;
    memset(s_controls, 0, sizeof s_controls);
    for (int i = 0; i < FONT_COUNT; i++) {
        if (s_fonts[i]) DeleteObject(s_fonts[i]);
        s_fonts[i] = NULL;
    }
    s_view = (SettingsViewport){ .layout_page = -2, .dpi = 96 };
    s_content = s_body = s_scrollbar = s_viewport = NULL;
}

static BOOL draw_window_item(UINT_PTR w, const DRAWITEMSTRUCT *item) {
    if (w == ID_DISCOVER_IMAGE) {
        HBITMAP image = campfire_detail() ? (s_preview.snapshot ? s_preview.snapshot : campfire_poster())
            : s_preview.variant ? s_preview.variant
            : preview_cached(&s_preview, s_discover.entry);
        if (image) discover_paint_thumbnail(item->hDC, &item->rcItem, image);
        else {
            SetDCBrushColor(item->hDC, s_palette.panel);
            FillRect(item->hDC, &item->rcItem, GetStockObject(DC_BRUSH));
        }
        return TRUE;
    }
    if (w >= ID_DISCOVER_CARD && w < ID_DISCOVER_CARD + LIBRARY_SIZE) {
        draw_discover_card(item, w - ID_DISCOVER_CARD);
        return TRUE;
    }
    return draw_button(item);
}

static BOOL import_current(const PresetJob *job) {
    SettingsChoices choices = draft_choices();
    return s_navigation.page == PAGE_PRESETS && s_import_revision == s_editor_revision &&
        !memcmp(&job->draft, &s_draft, sizeof s_draft) &&
        !memcmp(&choices, &job->choices, sizeof choices);
}

static void finish_preset(HWND h) {
    PresetJob *job = s_preset_job;
    if (!job || !InterlockedCompareExchange(&job->done, 0, 0)) return;
    KillTimer(h, PRESET_TIMER);
    s_preset_job = NULL;
    EnableWindow(s_custom_open, TRUE);
    EnableWindow(s_custom_save, TRUE);
    if (job->operation == PRESET_LIST) {
        settings_custom_list(custom_presets(), job);
        s_list_available = job->count != 0;
        s_list_loaded = TRUE;
    } else if (job->operation == PRESET_WRITE) {
        if (!job->success) {
            s_close_after_save = s_exit_after_save = FALSE;
            MessageBoxW(h, L"Could not save the preset.", L"Save preset", MB_OK | MB_ICONERROR);
        } else if (s_navigation.page == PAGE_PRESETS) show_page_hint(L"Preset saved.");
    } else if (import_current(job)) {
        if (!job->success)
            MessageBoxW(h, L"This file is not a valid AsciiWall preset.", L"Open preset", MB_OK | MB_ICONWARNING);
        else if (settings_custom_confirm(custom_presets(), job->result) && h == s_window && import_current(job))
            apply_preset_draft(&job->result);
    }
    if (h == s_window && s_close_after_save && !s_writing) {
        HWND owner = s_exit_after_save ? GetWindow(h, GW_OWNER) : NULL;
        DestroyWindow(h);
        if (owner) PostMessageW(owner, WM_CLOSE, 0, 0);
    } else if (h == s_window && job->operation == PRESET_READ && s_list_loaded) {
        EnableWindow(s_custom_presets, s_list_available);
        EnableWindow(s_custom_load, s_list_available);
    } else if (h == s_window && job->operation != PRESET_LIST) start_preset(PRESET_LIST, FALSE);
    settings_custom_release(job);
}

static BOOL handle_window_timer(HWND h, UINT_PTR timer) {
    if (timer == PRESET_TIMER) { finish_preset(h); return TRUE; }
    if (timer == BOUQUET_TIMER) {
        if (preview_bouquet_ready(&s_preview, h)) InvalidateRect(s_discover.image, NULL, FALSE);
        return TRUE;
    }
    if (timer == SAVE_TIMER) { poll_write(h); return TRUE; }
    if (timer == CAMPFIRE_PREVIEW_TIMER) { refresh_preview(); return TRUE; }
    if (timer == ALCHEMY_START_TIMER) { poll_alchemy_start(); return TRUE; }
    if (timer == DISCOVER_WORLD_TIMER) {
        show_world_status(s_navigation.page == PAGE_DISCOVER && s_discover.detail &&
            discover_wallpaper_id(s_discover.entry) == IDR_DISCOVER_WORLD);
        return TRUE;
    }
    if (timer == MONITOR_IDENTIFY_TIMER) { monitors_hide_identifiers(&s_monitors, s_window); return TRUE; }
    if (timer == MONITOR_REFRESH_TIMER) {
        if (s_writing) { s_refresh_displays = TRUE; return TRUE; }
        if (s_monitors.choosing_assignment) return TRUE;
        if (s_display_read && !InterlockedCompareExchange(&s_display_read->done, 0, 0)) return TRUE;
        if (s_display_read && s_display_read->obsolete) {
            release_display_read(s_display_read);
            s_display_read = NULL;
        }
        if (!s_display_read) {
            DisplayRead *read = calloc(1, sizeof *read);
            if (read) {
                wcscpy(read->ini, s_ini);
                read->references = 2;
                if (SetTimer(h, MONITOR_REFRESH_TIMER, 40, NULL) &&
                    QueueUserWorkItem(enumerate_displays, read, WT_EXECUTEDEFAULT)) {
                    s_display_read = read;
                    return TRUE;
                }
                free(read);
            }
            KillTimer(h, MONITOR_REFRESH_TIMER);
            return TRUE;
        }
        KillTimer(h, MONITOR_REFRESH_TIMER);
        DisplayRead *read = s_display_read;
        s_display_read = NULL;
        s_refresh_displays = FALSE;
        refresh_monitor_rows(TRUE, read, FALSE);
        release_display_read(read);
        if (bouquet_detail_open()) refresh_discover_variant();
        if (s_navigation.category == CATEGORY_SEARCH) update_search_results();
        else if (s_navigation.page == PAGE_MONITORS && !s_monitors.available)
            show_page(s_navigation.page);
        else { set_page_heading(s_navigation.page); show_page_controls(s_navigation.page); }
        update_draft_status(NULL);
        return TRUE;
    }
    if (timer == LIVE_PAGE_TIMER) { settings_live_poll(&s_live_page); return TRUE; }
    if (timer != STORE_UPDATE_TIMER) return FALSE;
    if (s_store_version && IsWindowEnabled(h)) show_store_update(h, store_update_poll(h, !IsWindowEnabled(s_save)));
    return TRUE;
}

static void handle_slider(HWND source, int action) {
    if (!catalog_detail() || !settings_option_scroll(&s_discover, source, action, change_discover_option)) {
        int index = settings_value_scroll(&s_values, source);
        if (index < 0) return;
        update_effect_dependencies();
        show_page_hint(page_hint(s_navigation.page));
        if (settings_definitions[index].page != PAGE_SCREEN) clear_preset_selection();
        update_draft_status(NULL);
    }
    // The custom thumb and filled channel extend beyond the native thumb's dirty rect.
    if (!s_view.high_contrast) InvalidateRect(source, NULL, FALSE);
}

static LRESULT CALLBACK settings_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PRESET_READY:
        if (h == s_window) finish_preset(h);
        return 0;
    case WM_BOUQUET_READY:
        if (h == s_window) handle_window_timer(h, BOUQUET_TIMER);
        return 0;
    case WM_SAVE_READY:
        if (h == s_window) poll_write(h);
        return 0;
    case WM_STARTUP_RESULT:
        if (h == s_window && w == s_startup_generation && s_pending_startup) finish_startup_query(l);
        return 0;
    case WM_CREATE:
        s_window = h;
        s_keyboard_focus = FALSE;
        s_view.dpi = GetDpiForWindow(h);
        update_contrast();
        if (!replace_fonts() || !build_controls(h)) return -1;
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *limits = (MINMAXINFO *)l;
        MONITORINFO info = { .cbSize = sizeof info };
        if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &info)) {
            UINT dpi = s_ready ? s_view.dpi : GetDpiForWindow(h);
            limits->ptMinTrackSize.x = min(MulDiv(652,dpi,96), info.rcWork.right-info.rcWork.left);
            limits->ptMinTrackSize.y = min(MulDiv(340,dpi,96), info.rcWork.bottom-info.rcWork.top);
        }
        return 0;
    }
    case WM_WINDOWPOSCHANGING: {
        WINDOWPOS *pos = (WINDOWPOS *)l;
        // A move can include the current size without setting SWP_NOSIZE.
        RECT current;
        if (!(pos->flags & SWP_NOSIZE) && GetWindowRect(h, &current) &&
            (pos->cx != current.right-current.left || pos->cy != current.bottom-current.top))
            pos->flags |= SWP_NOCOPYBITS;
        break;
    }
    case WM_ENTERSIZEMOVE:
    case WM_EXITSIZEMOVE: {
        HWND owner = GetWindow(h, GW_OWNER);
        if (owner) SendMessageW(owner, WM_SETTINGS_MOVING, m == WM_ENTERSIZEMOVE, 0);
        return 0;
    }
    case WM_MOVE:
        settings_close_dropdown(&s_view);
        break;
    case WM_SIZE:
        if (w != SIZE_MINIMIZED && s_ready) {
            if (s_preview.job) schedule_preview();
            arrange_window(active_page());
            // Moved children can inherit pixels from their former neighbours.
            RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
        }
        return 0;
    case WM_MOUSEWHEEL:
        if (settings_scroll_wheel(&s_view, w)) return 0;
        break;
    case WM_DPICHANGED:
        monitors_hide_identifiers(&s_monitors, s_window);
        reflow(h, MonitorFromRect((RECT *)l, MONITOR_DEFAULTTONEAREST), HIWORD(w), (RECT *)l);
        return 0;
    case WM_DEVICECHANGE:
        if (w == DBT_DEVNODES_CHANGED) {
            if (s_display_read) s_display_read->obsolete = TRUE;
            if (s_writing) s_refresh_displays = TRUE;
            SetTimer(h, MONITOR_REFRESH_TIMER, 200, NULL);
        }
        return TRUE;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        update_contrast();
        if (m == WM_DISPLAYCHANGE || (m == WM_SETTINGCHANGE && w == SPI_SETWORKAREA)) {
            monitors_hide_identifiers(&s_monitors, s_window);
            if (s_display_read) s_display_read->obsolete = TRUE;
            if (s_writing) s_refresh_displays = TRUE;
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
        return draw_window_item(w, (const DRAWITEMSTRUCT *)l);
    case WM_SETCURSOR:
        if (s_store_version && (HWND)w == s_store_version) {
            SetCursor(LoadCursorW(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_TIMER:
        if (handle_window_timer(h, w)) return 0;
        break;
    case STORE_UPDATE_RESULT:
        if (s_store_version) show_store_update(h, (StoreUpdateState)w);
        return 0;
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: case WM_PRINTCLIENT: {
        PAINTSTRUCT ps;
        HDC dc = m == WM_PAINT ? BeginPaint(h, &ps) : (HDC)w;
        settings_draw_chrome(appearance(), dc, &s_view.layout, s_store_version ? NULL : s_subtitle);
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
        if (!IsWindowEnabled(child)) fg = s_view.high_contrast ? GetSysColor(COLOR_GRAYTEXT) : s_palette.muted;
        if (!s_view.high_contrast && child == s_discover.title &&
            discover_wallpaper_id(s_discover.entry) == ID_DISCOVER_LEGACY_ALCHEMY)
            fg = s_alchemy_title_color;
        SetBkMode(dc, OPAQUE);
        SetBkColor(dc, bg);
        SetTextColor(dc, fg);
        SetDCBrushColor(dc, bg);
        return (LRESULT)GetStockObject(DC_BRUSH);
    }
    case WM_HSCROLL:
        handle_slider((HWND)l, LOWORD(w));
        return 0;
    case WM_COMMAND:
        handle_settings_command(h, w, l);
        return 0;
    case WM_CLOSE:
        settings_ui_close();
        return 0;
    case WM_ENDSESSION:
        if (w && (l & ENDSESSION_CLOSEAPP) && !GetWindow(h, GW_OWNER)) DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (GetWindow(h, GW_OWNER)) SendMessageW(GetWindow(h, GW_OWNER), WM_SETTINGS_MOVING, FALSE, 0);
        stop_window_services(h);
        return 0;
    case WM_NCDESTROY:
        release_window_resources();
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
                      SettingsStartupFn set_startup, SettingsStartupQuery query_startup,
                      SettingsScreensaverFn set_screensaver, BOOL screensaver_enabled,
                      SettingsScreensaverStartFn start_screensaver, const SettingsDiscoverActions *discover) {
    if (s_window) {
        HWND active = s_store_notice ? s_store_notice : s_window;
        ShowWindow(active, SW_RESTORE);
        SetForegroundWindow(active);
        return s_window;
    }
    settings_set_refresh_rate(primary_refresh_hz());
    s_ini = ini;
    s_reload = reload;
    ++s_startup_generation;
    s_pending_startup = query_startup ? set_startup : NULL;
    s_registration.set_startup = query_startup ? NULL : set_startup;
    s_registration.set_screensaver = set_screensaver;
    s_start_screensaver_now = start_screensaver;
    s_discover_actions = discover ? *discover : (SettingsDiscoverActions){0};
    s_registration.startup = FALSE;
    s_registration.screensaver = screensaver_enabled;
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
    if (s_pending_startup) {
        StartupQuery *request = malloc(sizeof *request);
        if (request) *request = (StartupQuery){ h, s_startup_generation, query_startup };
        if (!request || !QueueUserWorkItem(read_startup, request, WT_EXECUTEDEFAULT)) {
            free(request);
            finish_startup_query(-1);
        }
    }
    if (s_auto_update && s_draft.saved_choices.automatic_updates) store_update_begin(h, FALSE);
    return h;
}

void settings_ui_open_screensaver(void) {
    if (!s_window || !IsWindowEnabled(s_window)) return;
    show_page(PAGE_SCREENSAVER);
    SetFocus(s_registration.set_screensaver ? s_screensaver_enabled : s_start_screensaver);
}

BOOL settings_ui_defer_exit(void) {
    if (!s_writing && !exporting_preset()) return FALSE;
    s_exit_after_save = s_close_after_save = TRUE;
    return TRUE;
}

void settings_ui_close(void) {
    if (s_writing || exporting_preset()) s_close_after_save = TRUE;
    else if (s_window) DestroyWindow(s_window);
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
    if (message->message == WM_MOUSEWHEEL && s_view.scroll_max && message->hwnd != s_discover.weather_map) {
        WCHAR klass[40];
        GetClassNameW(message->hwnd, klass, ARRAYSIZE(klass));
        if (!wcscmp(klass, WC_LISTBOXW) ||
            (!wcscmp(klass, WC_COMBOBOXW) && SendMessageW(message->hwnd, CB_GETDROPPEDSTATE, 0, 0)) ||
            (!wcscmp(klass, TRACKBAR_CLASSW) && GetFocus() == message->hwnd)) return FALSE;
        return settings_scroll_wheel(&s_view, message->wParam);
    }
    if (message->message == WM_KEYDOWN) {
        if (message->wParam == VK_RETURN && IsWindowEnabled(message->hwnd)) {
            if (message->hwnd == s_discover.weather_city && map_detail()) {
                SendMessageW(s_discover.weather_find, BM_CLICK, 0, 0);
                return TRUE;
            }
            WCHAR type[24];
            if (GetClassNameW(message->hwnd,type,ARRAYSIZE(type)) && !wcscmp(type,L"Button")) {
                SendMessageW(message->hwnd,BM_CLICK,0,0);
                return TRUE;
            }
        }
        if (library_open() && gallery_key(&s_discover, message->hwnd, message->wParam,
                                          s_view.layout.right - s_view.layout.left)) return TRUE;
        if (message->wParam == VK_RETURN && message->hwnd == s_live_page.query) {
            settings_live_search(&s_live_page);
            return TRUE;
        }
        if (message->wParam == VK_RETURN && s_store_version && message->hwnd == s_store_version) {
            SendMessageW(message->hwnd, BM_CLICK, 0, 0);
            return TRUE;
        }
        if (message->wParam == VK_RETURN && GetFocus() == s_search.edit &&
            s_navigation.category == CATEGORY_SEARCH && s_search.match_count) {
            open_search_row(0);
            return TRUE;
        }
        if (message->wParam == VK_ESCAPE) {
            HWND focus = GetFocus();
            WCHAR name[20];
            if (focus && GetClassNameW(focus, name, ARRAYSIZE(name)) && !wcscmp(name, WC_COMBOBOXW)
                && SendMessageW(focus, CB_GETDROPPEDSTATE, 0, 0))
                return FALSE;
            if (campfire_detail() || (s_navigation.category == CATEGORY_DISCOVER && s_discover.detail)) {
                back_to_discover_gallery();
                return TRUE;
            }
            settings_ui_close();
            return TRUE;
        }
        if (GetKeyState(VK_CONTROL) < 0) {
            if (message->wParam == 'F') {
                SetFocus(s_search.edit);
                SendMessageW(s_search.edit, EM_SETSEL, 0, -1);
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
