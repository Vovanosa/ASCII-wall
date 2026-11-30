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

#ifndef ASCIIWALL_VERSION
#define ASCIIWALL_VERSION "dev"
#endif

#define WIDEN_LITERAL_INNER(value) L##value
#define WIDEN_LITERAL(value) WIDEN_LITERAL_INNER(value)

#define CLS_SETTINGS L"AsciiWall.Settings"
#define IDI_APP_ICON 1
#define ID_NAV_BASE 160
#define ID_PRESET_BASE 170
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
#define ID_TRACK_BASE 200
#define ID_VALUE_BASE 300
#define SETTINGS_WIDTH 780
#define SETTINGS_HEIGHT 462
#define SEARCH_PAGE_SIZE 7
#define SIDEBAR_WIDTH 166
#define FOOTER_TOP 415

enum {
    PAGE_PRESETS, PAGE_SCREEN, PAGE_SCREENSAVER, PAGE_SIZE, PAGE_SKY, PAGE_STARS, PAGE_WEATHER, PAGE_FIRE,
    PAGE_TREES, PAGE_GROUND, PAGE_INTERACTION, PAGE_COUNT
};

enum { CATEGORY_PRESETS, CATEGORY_SCENE, CATEGORY_INTERACTION, CATEGORY_GENERAL,
       CATEGORY_COUNT, CATEGORY_SEARCH = CATEGORY_COUNT };
enum { FONT_BODY, FONT_HEADER, FONT_HEADING, FONT_COUNT };

typedef struct {
    const WCHAR *key, *label, *section;
    int page, decimals;
    double min, max, step, def;
    HWND label_hwnd, track, value_hwnd;
    double draft, saved, saved_raw;
    BOOL reset_requested;
} SettingControl;

typedef struct {
    const WCHAR *key, *label;
    int page, control_index, command_id;
} SearchTarget;

static SettingControl s_controls[] = {
    {L"fps", L"Plugged-in FPS", L"engine", PAGE_SCREEN, 0, 1, 60, 1, 15},
    {L"fps_battery", L"Battery FPS", L"engine", PAGE_SCREEN, 0, 1, 60, 1, 8},
    {L"moon_phase", L"Moon phase", L"scene", PAGE_SKY, 0, 0, 3, 1, 0},
    {L"moon_size", L"Moon size", L"scene", PAGE_SKY, 0, 2, 9, 1, 4},
    {L"moon_x", L"Moon horizontal position (%)", L"scene", PAGE_SKY, 0, 0, 100, 1, 75},
    {L"moon_y", L"Moon vertical position (%)", L"scene", PAGE_SKY, 0, 0, 100, 1, 25},
    {L"cloud_coverage", L"Cloud coverage", L"scene", PAGE_SKY, 1, 0, 1, 0.1, 0},
    {L"cloud_speed", L"Cloud drift (cells per second)", L"scene", PAGE_SKY, 1, 0, 12, 0.1, 1.5},
    {L"shooting_stars", L"Shooting stars per minute", L"scene", PAGE_SKY, 1, 0, 6, 0.1, 0},
    {L"stars_density", L"Star amount", L"scene", PAGE_STARS, 1, 0, 5, 0.1, 1},
    {L"stars_speed", L"Star twinkle speed", L"scene", PAGE_STARS, 1, 0, 10, 0.1, 1},
    {L"stars_variety", L"Star color variety", L"scene", PAGE_STARS, 2, 0, 1, 0.01, 1},
    {L"snow_density", L"Snow amount", L"scene", PAGE_WEATHER, 1, 0, 5, 0.1, 1},
    {L"snow_speed", L"Snow fall speed", L"scene", PAGE_WEATHER, 1, 0, 10, 0.1, 1},
    {L"snow_drift", L"Snow sway", L"scene", PAGE_WEATHER, 1, 0, 5, 0.1, 1},
    {L"wind", L"Wind (left - / right +)", L"scene", PAGE_FIRE, 1, -20, 20, 0.1, 0},
    {L"fire_power", L"Fire power", L"scene", PAGE_FIRE, 1, 0, 3, 0.1, 1},
    {L"fire_speed", L"Fire speed", L"scene", PAGE_FIRE, 1, 0, 5, 0.1, 1},
    {L"fire_width", L"Fire width", L"scene", PAGE_FIRE, 2, 0.25, 3, 0.05, 1},
    {L"tree_count", L"Number of trees", L"scene", PAGE_TREES, 0, 0, 20, 1, 10},
    {L"tree_jitter", L"Tree position variation", L"scene", PAGE_TREES, 2, 0, 0.45, 0.01, 0.25},
    {L"tree_min_scale", L"Smallest tree size", L"scene", PAGE_TREES, 2, 0.35, 3, 0.05, 0.75},
    {L"tree_max_scale", L"Largest tree size", L"scene", PAGE_TREES, 2, 0.35, 4, 0.05, 1.9},
    {L"tree_snow", L"Tree-top snow coverage", L"scene", PAGE_TREES, 2, 0, 1, 0.01, 0.15},
    {L"tree_light_count", L"Trees with lights", L"scene", PAGE_TREES, 0, 0, 20, 1, 4},
    {L"tree_light_interval", L"Light blink interval (seconds)", L"scene", PAGE_TREES, 2, 0.25, 30, 0.25, 1.5},
    {L"coal_rate", L"Coal emission chance", L"scene", PAGE_GROUND, 2, 0, 1, 0.01, 0.35},
    {L"glow_power", L"Snow glow", L"scene", PAGE_GROUND, 1, 0, 3, 0.1, 1},
    {L"ground_trace_seconds", L"Ground trail duration (seconds)", L"scene", PAGE_INTERACTION, 0, 1, 60, 1, 10},
    {L"mouse_fire_power", L"Fire gust power", L"scene", PAGE_INTERACTION, 1, 0, 3, 0.1, 1},
    {L"mouse_snow_radius", L"Snow attraction range (cells)", L"scene", PAGE_INTERACTION, 0, 1, 12, 1, 7},
    {L"mouse_snow_pull", L"Snow pull strength", L"scene", PAGE_INTERACTION, 1, 0.1, 3, 0.1, 1},
    {L"mouse_snow_limit", L"Maximum held snowflakes", L"scene", PAGE_INTERACTION, 0, 1, 72, 1, 36},
    {L"tree_shake_power", L"Tree snow shower", L"scene", PAGE_INTERACTION, 1, 0, 3, 0.1, 1}
};

static const WCHAR *s_pages[PAGE_COUNT] = {
    L"Presets", L"Screen", L"Screensaver", L"Size", L"Sky", L"Stars", L"Weather", L"Fire",
    L"Trees and Lights", L"Ground and Effects", L"Interaction"
};
static const WCHAR *s_categories[CATEGORY_COUNT] = {
    L"Presets", L"Scene", L"Interaction", L"System"
};
static const WCHAR *s_page_hints[PAGE_COUNT] = {
    L"Choose a look, then save to change your wallpaper.",
    L"Set the frame rate for plugged-in and battery operation.",
    L"Choose AsciiWall for this Windows account or start the screensaver now.",
    L"Choose the composition. Apply the full size profile to include its weather and effects.",
    L"Set the moon, drifting clouds, and occasional shooting stars.",
    L"Adjust the number, color, and twinkle speed of the background stars.",
    L"Adjust the amount, falling speed, and sway of the snow.",
    L"Adjust flame and wind. Fire power or speed 0 hides the whole campfire.",
    L"Set tree spacing, size, and snow coverage. Turn on lights to edit their settings.",
    L"Control embers and snow glow. Type values or drag sliders; values are clamped.",
    L"Hold left mouse to gather snow; click snowy trees to shake them. Tune effects below."
};
static const WCHAR *s_preset_names[] = { L"Classic Campfire", L"Quiet Night", L"Snowstorm" };
static const WCHAR *s_preset_descriptions[] = {
    L"Soft snowfall, warm firelight, and colorful trees.",
    L"A crescent moon, fewer flakes, and a low fire.",
    L"Heavy snow, fast clouds, and a bright campfire."
};
static HWND s_window, s_subtab, s_tree_lights, s_fps_defaults, s_size_combo;
static HWND s_size_label, s_legacy_defaults, s_section_preset, s_section_apply;
static HWND s_custom_presets, s_custom_load, s_custom_open, s_custom_save;
static HWND s_nav[CATEGORY_COUNT], s_preset_buttons[ARRAYSIZE(s_preset_names)];
static HWND s_heading, s_save, s_cancel, s_randomize, s_reset, s_status;
static HWND s_wallpaper_enabled, s_run_at_startup, s_screensaver_enabled;
static HWND s_start_screensaver, s_screensaver_hint, s_hint;
static HWND s_mouse_interactions, s_ground_trace_permanent;
static HWND s_search_edit, s_search_previous, s_search_next, s_search_page_label;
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
static int s_saved_size;
static BOOL s_saved_wallpaper, s_saved_mouse, s_saved_lights, s_saved_trace;
static BOOL s_clear_search, s_high_contrast, s_sync_value_text;
static HFONT s_fonts[FONT_COUNT];
static HBRUSH s_background_brush;
static HICON s_app_icon;
static const COLORREF s_background_color = RGB(247, 249, 252);
static const WCHAR s_subtitle[] = L"v" WIDEN_LITERAL(ASCIIWALL_VERSION);
enum { SEARCH_EXTRA_COUNT = 7 };
static SearchTarget s_search_targets[ARRAYSIZE(s_controls) + SEARCH_EXTRA_COUNT];
static int s_search_target_count;
static int s_search_matches[ARRAYSIZE(s_controls) + SEARCH_EXTRA_COUNT];
static int s_search_match_count, s_search_page;

static int px(int v) { return MulDiv(v, s_layout_dpi, 96); }
static void update_draft_status(const WCHAR *message);
static void clear_preset_selection(void);
static BOOL create_value_controls(HWND parent, int page);
static void configure_section_presets(int page);
static void reload_custom_presets(void);
static BOOL path_directory(const WCHAR *file, WCHAR *directory);
static void apply_composition(void);

static double clamp_value(double v, double lo, double hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static int control_steps(const SettingControl *c) {
    return (int)floor((c->max - c->min) / c->step + 0.5);
}

static double snap_value(const SettingControl *c, double v) {
    double n = floor((clamp_value(v, c->min, c->max) - c->min) / c->step + 0.5);
    return c->min + n * c->step;
}

static void format_value(const SettingControl *c, double value, WCHAR *out, size_t count) {
    swprintf(out, count, c->decimals == 0 ? L"%.0f" :
             (c->decimals == 1 ? L"%.1f" : L"%.2f"), value);
}

static double read_setting(const SettingControl *c) {
    WCHAR text[64], *end = NULL;
    GetPrivateProfileStringW(c->section, c->key, L"", text, ARRAYSIZE(text), s_ini);
    if (!text[0]) return c->def;
    double v = wcstod(text, &end);
    return end && *end == 0 && isfinite(v) ? v : c->def;
}

static double control_value(const SettingControl *c) {
    return c->draft;
}

static void update_tree_dependencies(void);

static void set_control_value(SettingControl *c, double value) {
    value = snap_value(c, value);
    c->draft = value;
    if (!c->value_hwnd) return;
    int pos = (int)floor((value - c->min) / c->step + 0.5);
    if (!c->track) {
        SendMessageW(c->value_hwnd, CB_SETCURSEL, pos, 0);
        return;
    }
    SendMessageW(c->track, TBM_SETPOS, TRUE, pos);
    WCHAR text[32];
    format_value(c, value, text, ARRAYSIZE(text));
    s_sync_value_text = TRUE;
    SetWindowTextW(c->value_hwnd, text);
    s_sync_value_text = FALSE;
}

static void reset_control_value(SettingControl *c) {
    set_control_value(c, c->def);
    c->reset_requested = TRUE;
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
        set_control_value(c, control_value(c));
        show_page_hint(L"Enter a valid number; the previous value was kept.");
        return;
    }

    double previous = c->draft;
    set_control_value(c, value);
    if (c->draft != previous && c->page != PAGE_SCREEN) clear_preset_selection();
    if (!wcscmp(c->key, L"tree_count") || !wcscmp(c->key, L"tree_light_count"))
        update_tree_dependencies();
    show_page_hint(s_page_hints[s_current_page]);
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

static int find_control(const WCHAR *key) {
    for (int i = 0; i < ARRAYSIZE(s_controls); i++)
        if (!wcscmp(s_controls[i].key, key)) return i;
    return -1;
}

static int category_for_page(int page) {
    if (page == PAGE_PRESETS) return CATEGORY_PRESETS;
    if (page == PAGE_SCREEN || page == PAGE_SCREENSAVER) return CATEGORY_GENERAL;
    if (page == PAGE_SIZE) return CATEGORY_SCENE;
    if (page >= PAGE_SKY && page <= PAGE_GROUND) return CATEGORY_SCENE;
    return CATEGORY_INTERACTION;
}

static int page_for_category_index(int category, int index) {
    for (int page = 0, found = 0; page < PAGE_COUNT; page++) {
        if (category_for_page(page) == category && found++ == index) return page;
    }
    return -1;
}

static int category_index_for_page(int page) {
    int category = category_for_page(page), index = 0;
    for (int candidate = 0; candidate < page; candidate++)
        if (category_for_page(candidate) == category) index++;
    return index;
}

static BOOL contains_text_ci(const WCHAR *text, const WCHAR *word, size_t length) {
    for (const WCHAR *start = text; *start; start++) {
        size_t i = 0;
        while (i < length && start[i] && towlower(start[i]) == towlower(word[i])) i++;
        if (i == length) return TRUE;
    }
    return FALSE;
}

static void update_tree_dependencies(void) {
    int count_index = find_control(L"tree_count");
    int lights_index = find_control(L"tree_light_count");
    double count = control_value(&s_controls[count_index]);
    double lights = control_value(&s_controls[lights_index]);
    if (lights > count) set_control_value(&s_controls[lights_index], count);
    BOOL enabled = SendMessageW(s_tree_lights, BM_GETCHECK, 0, 0) == BST_CHECKED && count > 0;
    for (int i = 0; i < ARRAYSIZE(s_controls); i++) {
        if (!wcscmp(s_controls[i].key, L"tree_light_count") ||
            !wcscmp(s_controls[i].key, L"tree_light_interval")) {
            EnableWindow(s_controls[i].track, enabled);
            EnableWindow(s_controls[i].label_hwnd, enabled);
            EnableWindow(s_controls[i].value_hwnd, enabled);
        }
    }
}

static void update_interaction_dependencies(void) {
    int trace_index = find_control(L"ground_trace_seconds");
    BOOL enabled = SendMessageW(s_mouse_interactions, BM_GETCHECK, 0, 0) == BST_CHECKED;
    BOOL timed = SendMessageW(s_ground_trace_permanent, BM_GETCHECK, 0, 0) != BST_CHECKED;
    EnableWindow(s_ground_trace_permanent, enabled);
    for (int i = 0; i < ARRAYSIZE(s_controls); i++) {
        if (s_controls[i].page != PAGE_INTERACTION) continue;
        BOOL control_enabled = enabled && (i != trace_index || timed);
        EnableWindow(s_controls[i].track, control_enabled);
        EnableWindow(s_controls[i].label_hwnd, control_enabled);
        EnableWindow(s_controls[i].value_hwnd, control_enabled);
    }
}

static void hide_search_controls(void) {
    ShowWindow(s_search_previous, SW_HIDE);
    ShowWindow(s_search_next, SW_HIDE);
    ShowWindow(s_search_page_label, SW_HIDE);
    for (int i = 0; i < SEARCH_PAGE_SIZE; i++)
        ShowWindow(s_search_result_buttons[i], SW_HIDE);
}

static void show_page_controls(int page) {
    for (int i = 0; i < ARRAYSIZE(s_controls); i++) {
        if (!s_controls[i].value_hwnd) continue;
        int cmd = s_controls[i].page == page ? SW_SHOW : SW_HIDE;
        ShowWindow(s_controls[i].label_hwnd, cmd);
        if (s_controls[i].track) ShowWindow(s_controls[i].track, cmd);
        ShowWindow(s_controls[i].value_hwnd, cmd);
    }
    ShowWindow(s_tree_lights, page == PAGE_TREES ? SW_SHOW : SW_HIDE);
    ShowWindow(s_fps_defaults, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    ShowWindow(s_wallpaper_enabled, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    ShowWindow(s_run_at_startup, page == PAGE_SCREEN ? SW_SHOW : SW_HIDE);
    ShowWindow(s_screensaver_enabled, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_start_screensaver, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_screensaver_hint, page == PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    ShowWindow(s_mouse_interactions, page == PAGE_INTERACTION ? SW_SHOW : SW_HIDE);
    ShowWindow(s_ground_trace_permanent, page == PAGE_INTERACTION ? SW_SHOW : SW_HIDE);
    ShowWindow(s_size_label, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    ShowWindow(s_size_combo, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    ShowWindow(s_legacy_defaults, page == PAGE_SIZE ? SW_SHOW : SW_HIDE);
    for (int i = 0; i < ARRAYSIZE(s_preset_buttons); i++)
        ShowWindow(s_preset_buttons[i], page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_presets, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_load, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_open, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_custom_save, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_randomize, page == PAGE_PRESETS ? SW_SHOW : SW_HIDE);
    ShowWindow(s_reset, page > PAGE_SCREENSAVER ? SW_SHOW : SW_HIDE);
    configure_section_presets(page);
}

static void show_page(int page) {
    if (!create_value_controls(s_window, page)) {
        show_page_hint(L"Could not open this settings page.");
        return;
    }
    int category = category_for_page(page);
    s_current_page = page;
    if (s_current_category != category) {
        SendMessageW(s_subtab, CB_RESETCONTENT, 0, 0);
        for (int candidate = 0; candidate < PAGE_COUNT; candidate++)
            if (category_for_page(candidate) == category)
                SendMessageW(s_subtab, CB_ADDSTRING, 0, (LPARAM)s_pages[candidate]);
        s_current_category = category;
    }
    SendMessageW(s_subtab, CB_SETCURSEL, category_index_for_page(page), 0);
    ShowWindow(s_subtab, category == CATEGORY_GENERAL || category == CATEGORY_SCENE ? SW_SHOW : SW_HIDE);
    s_clear_search = TRUE;
    SetWindowTextW(s_search_edit, L"");
    s_clear_search = FALSE;
    SetWindowTextW(s_heading, s_pages[page]);
    show_page_controls(page);
    if (page == PAGE_PRESETS) reload_custom_presets();
    hide_search_controls();
    SetWindowTextW(s_hint, s_page_hints[page]);
    update_tree_dependencies();
    update_interaction_dependencies();
    for (int i = 0; i < CATEGORY_COUNT; i++) InvalidateRect(s_nav[i], NULL, TRUE);
}

static void add_search_target(const WCHAR *key, const WCHAR *label, int page,
                              int control_index, int command_id) {
    if (s_search_target_count >= ARRAYSIZE(s_search_targets)) return;
    s_search_targets[s_search_target_count++] =
        (SearchTarget){ key, label, page, control_index, command_id };
}

static void initialize_search_targets(void) {
    static const struct {
        const WCHAR *key, *label;
        int page, command_id;
    } extra[] = {
        {L"tree_lights", L"Enable tree lights", PAGE_TREES, ID_TREE_LIGHTS},
        {L"enabled", L"Enable animated wallpaper", PAGE_SCREEN, ID_WALLPAPER_ENABLED},
        {L"run_at_startup", L"Run at Windows startup", PAGE_SCREEN, ID_RUN_AT_STARTUP},
        {L"screensaver", L"Use AsciiWall as this account's screensaver", PAGE_SCREENSAVER, ID_SCREENSAVER_ENABLED},
        {L"mouse_interactions", L"Enable mouse interactions", PAGE_INTERACTION, ID_MOUSE_INTERACTIONS},
        {L"ground_trace_permanent", L"Keep ground trails until the scene reloads", PAGE_INTERACTION, ID_GROUND_TRACE_PERMANENT},
        {L"size", L"Scene size preset (Small, Medium, Large)", PAGE_SIZE, ID_SIZE_COMBO}
    };
    s_search_target_count = 0;
    for (int i = 0; i < ARRAYSIZE(s_controls); i++)
        add_search_target(s_controls[i].key, s_controls[i].label,
                          s_controls[i].page, i, 0);
    for (int i = 0; i < ARRAYSIZE(extra); i++)
        add_search_target(extra[i].key, extra[i].label, extra[i].page, -1,
                          extra[i].command_id);
}

static void render_search_page(void) {
    int page_count = (s_search_match_count + SEARCH_PAGE_SIZE - 1) / SEARCH_PAGE_SIZE;
    for (int row = 0; row < SEARCH_PAGE_SIZE; row++) {
        int match = s_search_page * SEARCH_PAGE_SIZE + row;
        if (match >= s_search_match_count) {
            ShowWindow(s_search_result_buttons[row], SW_HIDE);
            continue;
        }

        SearchTarget *target = &s_search_targets[s_search_matches[match]];
        int category = category_for_page(target->page);
        WCHAR display[256];
        swprintf(display, ARRAYSIZE(display), L"%ls  -  %ls > %ls",
                 target->label, s_categories[category], s_pages[target->page]);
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

static BOOL matches_search(const SearchTarget *target, const WCHAR *query) {
    int category = category_for_page(target->page);
    BOOL matched_word = FALSE;
    while (*query) {
        while (iswspace(*query)) query++;
        if (!*query) break;
        const WCHAR *word = query;
        while (*query && !iswspace(*query)) query++;
        size_t length = (size_t)(query - word);
        if (!contains_text_ci(target->label, word, length) &&
            !contains_text_ci(target->key, word, length) &&
            !contains_text_ci(s_pages[target->page], word, length) &&
            !contains_text_ci(s_categories[category], word, length)) return FALSE;
        matched_word = TRUE;
    }
    return matched_word;
}

static void update_search_results(void) {
    if (!s_search_edit) return;
    WCHAR query[128];
    GetWindowTextW(s_search_edit, query, ARRAYSIZE(query));
    s_search_match_count = 0;
    s_search_page = 0;

    if (query[0]) {
        for (int i = 0; i < s_search_target_count; i++) {
            SearchTarget *target = &s_search_targets[i];
            if (!matches_search(target, query)) continue;

            int insert = s_search_match_count;
            while (insert > 0 &&
                   lstrcmpiW(s_search_targets[s_search_matches[insert - 1]].label,
                             target->label) > 0) {
                s_search_matches[insert] = s_search_matches[insert - 1];
                insert--;
            }
            s_search_matches[insert] = i;
            s_search_match_count++;
        }
    }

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
    if (focus) {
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

static void read_settings_draft(void) {
    for (int i = 0; i < ARRAYSIZE(s_controls); i++) {
        SettingControl *c = &s_controls[i];
        c->saved_raw = read_setting(c);
        set_control_value(c, c->saved_raw);
    }
    int size = GetPrivateProfileIntW(L"scene", L"size", 1, s_ini);
    SendMessageW(s_size_combo, CB_SETCURSEL, size < 1 || size > 3 ? 0 : size - 1, 0);
    SendMessageW(s_tree_lights, BM_SETCHECK,
        GetPrivateProfileIntW(L"scene", L"tree_lights", 1, s_ini) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_wallpaper_enabled, BM_SETCHECK,
        GetPrivateProfileIntW(L"engine", L"enabled", 1, s_ini) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_mouse_interactions, BM_SETCHECK,
        GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, s_ini) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(s_ground_trace_permanent, BM_SETCHECK,
        GetPrivateProfileIntW(L"scene", L"ground_trace_permanent", 0, s_ini) ? BST_CHECKED : BST_UNCHECKED, 0);
    update_tree_dependencies();
    update_interaction_dependencies();
}

static void remember_scene(void) {
    for (int i = 0; i < ARRAYSIZE(s_controls); i++) {
        s_controls[i].saved = s_controls[i].draft;
        s_controls[i].reset_requested = FALSE;
    }
    s_saved_size = selected_scene_size();
    s_saved_wallpaper = checked(s_wallpaper_enabled);
    s_saved_mouse = checked(s_mouse_interactions);
    s_saved_trace = checked(s_ground_trace_permanent);
    s_saved_lights = checked(s_tree_lights);
}

static BOOL control_changed(const SettingControl *c) {
    if (c->draft != c->saved) return TRUE;
    if (!c->reset_requested) return FALSE;
    WCHAR text[32];
    format_value(c, c->draft, text, ARRAYSIZE(text));
    return wcstod(text, NULL) != c->saved_raw;
}

static BOOL ini_changed(void) {
    if (selected_scene_size() != s_saved_size || checked(s_wallpaper_enabled) != s_saved_wallpaper
        || checked(s_mouse_interactions) != s_saved_mouse || checked(s_ground_trace_permanent) != s_saved_trace
        || checked(s_tree_lights) != s_saved_lights) return TRUE;
    for (int i = 0; i < ARRAYSIZE(s_controls); i++)
        if (control_changed(&s_controls[i])) return TRUE;
    return FALSE;
}

static void update_draft_status(const WCHAR *message) {
    if (!s_status) return;
    BOOL dirty = ini_changed() || checked(s_run_at_startup) != s_startup_enabled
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

static BOOL write_ini_choice(const WCHAR *path, const WCHAR *section, const WCHAR *key, int value, int previous) {
    if (value == previous) return TRUE;
    WCHAR text[12];
    swprintf(text, ARRAYSIZE(text), L"%d", value);
    return WritePrivateProfileStringW(section, key, text, path);
}

static BOOL save_ini(void) {
    if (!ini_changed()) return TRUE;
    WCHAR directory[MAX_PATH], temporary[MAX_PATH];
    if (!path_directory(s_ini, directory) || !GetTempFileNameW(directory, L"awi", 0, temporary))
        return FALSE;
    BOOL saved = CopyFileW(s_ini, temporary, FALSE);
    for (int i = 0; i < ARRAYSIZE(s_controls) && saved; i++) {
        SettingControl *c = &s_controls[i];
        if (!control_changed(c)) continue;
        WCHAR value[32];
        format_value(c, c->draft, value, ARRAYSIZE(value));
        saved = WritePrivateProfileStringW(c->section, c->key, value, temporary);
    }
    if (saved)
        saved = write_ini_choice(temporary, L"scene", L"size", selected_scene_size(), s_saved_size)
            && write_ini_choice(temporary, L"scene", L"tree_lights", checked(s_tree_lights), s_saved_lights)
            && write_ini_choice(temporary, L"engine", L"enabled", checked(s_wallpaper_enabled), s_saved_wallpaper)
            && write_ini_choice(temporary, L"engine", L"mouse_interactions", checked(s_mouse_interactions), s_saved_mouse)
            && write_ini_choice(temporary, L"scene", L"ground_trace_permanent",
                                checked(s_ground_trace_permanent), s_saved_trace);
    WritePrivateProfileStringW(NULL, NULL, NULL, temporary);
    if (saved) saved = MoveFileExW(temporary, s_ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!saved) DeleteFileW(temporary);
    else WritePrivateProfileStringW(NULL, NULL, NULL, s_ini);
    return saved;
}

static void save_settings(void) {
    HWND focus = GetFocus();
    int focused_index = focus ? GetDlgCtrlID(focus) - ID_VALUE_BASE : -1;
    if (focused_index >= 0 && focused_index < ARRAYSIZE(s_controls) && s_controls[focused_index].track
        && focus == s_controls[focused_index].value_hwnd)
        commit_value_edit(focused_index);
    update_tree_dependencies();
    if (!save_ini()) {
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
    read_settings_draft();
    remember_scene();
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
    for (int i = 0; i < ARRAYSIZE(s_controls); i++)
        if (s_controls[i].page != PAGE_SCREEN)
            reset_control_value(&s_controls[i]);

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
        int index = find_control(keys[i]);
        if (index >= 0) set_control_value(&s_controls[index], values[i]);
    }
    int wind_sign = rand() % 2 ? 1 : -1;
    double wind = wind_sign * random_int(presets[preset_index].wind_min_tenths,
                                          presets[preset_index].wind_max_tenths) / 10.0;
    int wind_index = find_control(L"wind");
    if (wind_index >= 0) set_control_value(&s_controls[wind_index], wind);

    SendMessageW(s_tree_lights, BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(s_ground_trace_permanent, BM_SETCHECK, BST_UNCHECKED, 0);
    apply_composition();
    update_tree_dependencies();
    update_interaction_dependencies();
}

static void apply_fps_defaults(void) {
    for (int i = 0; i < ARRAYSIZE(s_controls); i++)
        if (s_controls[i].page == PAGE_SCREEN)
            reset_control_value(&s_controls[i]);
}

typedef struct { const WCHAR *key; double value; } PresetValue;

static void apply_values(const PresetValue *values) {
    if (!values) return;
    for (; values->key; values++) {
        int index = find_control(values->key);
        if (index >= 0) set_control_value(&s_controls[index], values->value);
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

static const struct {
    int page;
    const WCHAR *names[3];
    const PresetValue *values[3];
} s_section_presets[] = {
    {PAGE_SKY, {L"Classic sky", L"Crescent moon", L"Cloud banks"}, {NULL, s_crescent, s_cloudbanks}},
    {PAGE_STARS, {L"Classic stars", L"Slow twinkle", L"Sparse stars"}, {NULL, s_slow_stars, s_sparse_stars}},
    {PAGE_WEATHER, {L"Classic snow", L"Light snow", L"Heavy snow"}, {NULL, s_light_snow, s_heavy_snow}},
    {PAGE_FIRE, {L"Classic fire", L"Low fire", L"Bright fire"}, {NULL, s_small_fire, s_bright_fire}},
    {PAGE_TREES, {L"Classic lights", L"Unlit trees", L"Snowy lanterns"}, {NULL, s_unlit_trees, s_snowy_trees}},
};

static int section_preset_index(int page) {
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

static BOOL composition_value(const SettingControl *control) {
    return !wcscmp(control->key, L"fire_width") || !wcscmp(control->key, L"tree_count")
        || !wcscmp(control->key, L"tree_min_scale") || !wcscmp(control->key, L"tree_max_scale");
}

static void reset_page_values(int page, BOOL preserve_composition) {
    for (int i = 0; i < ARRAYSIZE(s_controls); i++) {
        SettingControl *control = &s_controls[i];
        if (control->page == page && !(preserve_composition && composition_value(control)))
            reset_control_value(control);
    }
    if (page == PAGE_TREES) SendMessageW(s_tree_lights, BM_SETCHECK, BST_CHECKED, 0);
    if (page == PAGE_INTERACTION) SendMessageW(s_ground_trace_permanent, BM_SETCHECK, BST_UNCHECKED, 0);
}

static void apply_section_preset(int section, int preset) {
    int page = s_section_presets[section].page;
    reset_page_values(page, TRUE);
    apply_values(s_section_presets[section].values[preset]);
    if (page == PAGE_TREES && preset == 1)
        SendMessageW(s_tree_lights, BM_SETCHECK, BST_UNCHECKED, 0);
    update_tree_dependencies();
}

static void apply_scene_preset(int preset) {
    for (int i = 0; i < ARRAYSIZE(s_section_presets); i++) apply_section_preset(i, preset);
    reset_page_values(PAGE_GROUND, TRUE);
    if (preset == 1) {
        static const PresetValue quiet_ground[] = {{L"glow_power", 0.65}, {L"coal_rate", 0.18}, {0}};
        apply_values(quiet_ground);
    }
    clear_preset_selection();
    s_selected_preset = preset;
    InvalidateRect(s_preset_buttons[preset], NULL, TRUE);
    update_draft_status(NULL);
}

static const WCHAR s_preset_extension[] = L".awpreset";
static const WCHAR s_preset_header[] = L"AsciiWall preset 1";

typedef struct {
    double values[ARRAYSIZE(s_controls)];
    BOOL has_value[ARRAYSIZE(s_controls)];
    int size, lights, permanent;
    unsigned pages;
} PresetDraft;

static BOOL path_directory(const WCHAR *file, WCHAR *directory) {
    if (wcslen(file) >= MAX_PATH) return FALSE;
    wcscpy(directory, file);
    WCHAR *separator = wcsrchr(directory, L'\\');
    if (!separator) return FALSE;
    // Keep the slash for a file stored at the root of a drive.
    if (separator == directory + 2 && directory[1] == L':') separator++;
    *separator = 0;
    return TRUE;
}

static BOOL preset_directory(WCHAR *path) {
    static const WCHAR folder[] = L"\\Presets";
    if (!path_directory(s_ini, path) || wcslen(path) + ARRAYSIZE(folder) > MAX_PATH)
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

static BOOL parse_preset(const WCHAR *path, PresetDraft *draft) {
    char bytes[8192];
    WCHAR contents[ARRAYSIZE(bytes)];
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER size;
    DWORD length = 0;
    BOOL read = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart < sizeof bytes
        && ReadFile(file, bytes, (DWORD)size.QuadPart, &length, NULL) && length == size.QuadPart;
    CloseHandle(file);
    if (!read || memchr(bytes, 0, length)) return FALSE;
    int wide = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, length, contents, ARRAYSIZE(contents) - 1);
    if (!wide) return FALSE;
    contents[wide] = 0;
    *draft = (PresetDraft){ .lights = -1, .permanent = -1 };
    BOOL header = FALSE;
    for (WCHAR *line = contents; line; ) {
        WCHAR *next = wcschr(line, L'\n');
        if (next) *next++ = 0;
        WCHAR *end = line + wcslen(line);
        if (end > line && end[-1] == L'\r') end[-1] = 0;
        if (!header) {
            if (*line == 0xfeff) line++;
            if (wcscmp(line, s_preset_header)) return FALSE;
            header = TRUE;
        } else if (*line) {
            WCHAR *value = wcschr(line, L'=');
            if (!value) return FALSE;
            *value++ = 0;
            int index = find_control(line);
            if (index >= 0) {
                SettingControl *c = &s_controls[index];
                WCHAR *tail;
                double number = wcstod(value, &tail);
                if (draft->has_value[index] || wcscmp(c->section, L"scene")
                    || value == tail || *tail || !isfinite(number) || number < c->min || number > c->max
                    || (c->decimals == 0 && number != floor(number)))
                    return FALSE;
                draft->has_value[index] = TRUE;
                draft->values[index] = number;
                draft->pages |= 1U << c->page;
            } else if (!wcscmp(line, L"size")) {
                if (draft->size || value[0] < L'1' || value[0] > L'3' || value[1]) return FALSE;
                draft->size = value[0] - L'0';
                draft->pages |= (1U << PAGE_SIZE) | (1U << PAGE_FIRE) | (1U << PAGE_TREES);
            } else {
                int *flag;
                int page;
                if (!wcscmp(line, L"tree_lights")) { flag = &draft->lights; page = PAGE_TREES; }
                else if (!wcscmp(line, L"ground_trace_permanent")) { flag = &draft->permanent; page = PAGE_INTERACTION; }
                else return FALSE;
                if (*flag >= 0 || (value[0] != L'0' && value[0] != L'1') || value[1]) return FALSE;
                *flag = value[0] - L'0';
                draft->pages |= 1U << page;
            }
        }
        line = next;
    }
    return header && draft->pages;
}

static void apply_preset_draft(const PresetDraft *draft) {
    if (draft->size) {
        SendMessageW(s_size_combo, CB_SETCURSEL, draft->size - 1, 0);
        apply_composition();
    }
    for (int i = 0; i < ARRAYSIZE(s_controls); i++)
        if (draft->has_value[i]) set_control_value(&s_controls[i], draft->values[i]);
    if (draft->lights >= 0)
        SendMessageW(s_tree_lights, BM_SETCHECK, draft->lights ? BST_CHECKED : BST_UNCHECKED, 0);
    if (draft->permanent >= 0)
        SendMessageW(s_ground_trace_permanent, BM_SETCHECK, draft->permanent ? BST_CHECKED : BST_UNCHECKED, 0);
    update_tree_dependencies();
    update_interaction_dependencies();
    clear_preset_selection();
    update_draft_status(NULL);
}

static void load_preset_file(const WCHAR *path) {
    PresetDraft draft;
    if (!parse_preset(path, &draft)) {
        MessageBoxW(s_window, L"This file is not a valid AsciiWall preset.", L"Open preset", MB_OK | MB_ICONWARNING);
        return;
    }
    WCHAR message[512] = L"This preset will edit the following sections:\r\n";
    for (int page = 0; page < PAGE_COUNT; page++) {
        if (!(draft.pages & (1U << page))) continue;
        wcscat(message, L"\r\n• ");
        wcscat(message, s_pages[page]);
    }
    wcscat(message, L"\r\n\r\nUse these values in your draft?");
    if (MessageBoxW(s_window, message, L"Preview preset", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES)
        apply_preset_draft(&draft);
}

static BOOL write_preset_file(const WCHAR *path) {
    WCHAR directory[MAX_PATH], temporary[MAX_PATH];
    if (!path_directory(path, directory) || !GetTempFileNameW(directory, L"awp", 0, temporary))
        return FALSE;
    FILE *file = _wfopen(temporary, L"wb");
    BOOL written = FALSE;
    if (file) {
        fprintf(file, "%ls\nsize=%d\ntree_lights=%d\nground_trace_permanent=%d\n",
                s_preset_header, selected_scene_size(), checked(s_tree_lights), checked(s_ground_trace_permanent));
        for (int i = 0; i < ARRAYSIZE(s_controls); i++) {
            SettingControl *c = &s_controls[i];
            if (wcscmp(c->section, L"scene")) continue;
            WCHAR value[32];
            format_value(c, c->draft, value, ARRAYSIZE(value));
            fprintf(file, "%ls=%ls\n", c->key, value);
        }
        written = !ferror(file);
        written = fclose(file) == 0 && written;
    }
    if (written && MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return TRUE;
    DeleteFileW(temporary);
    return FALSE;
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
        if (!write_preset_file(path)) {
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
        int index = find_control(ranges[i].key);
        double v = ranges[i].lo + (double)rand() / RAND_MAX * (ranges[i].hi - ranges[i].lo);
        set_control_value(&s_controls[index], v);
    }
    int tree_count_index = find_control(L"tree_count");
    int lights_index = find_control(L"tree_light_count");
    int tree_count = (int)control_value(&s_controls[tree_count_index]);
    set_control_value(&s_controls[lights_index], random_int(0, min(tree_count, 10)));
    SendMessageW(s_tree_lights, BM_SETCHECK, rand() % 5 == 0 ? BST_UNCHECKED : BST_CHECKED, 0);
    update_tree_dependencies();
}

typedef struct {
    HWND window;
    int x, y, width, height, font;
} ChildLayout;

static ChildLayout s_children[4 * ARRAYSIZE(s_controls) + 72];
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
    int first_child = s_child_count;
    HWND previous = s_ground_trace_permanent;
    for (int i = 0, row = 0; i < ARRAYSIZE(s_controls); i++) {
        SettingControl *c = &s_controls[i];
        if (c->page != page || c->value_hwnd) continue;
        int start = page == PAGE_TREES ? 208 : page == PAGE_INTERACTION ? 198
            : section_preset_index(page) >= 0 ? 188 : 158;
        int y = start + row++ * 27;
        HWND value_label = NULL;
        if (!create_child(parent, &c->label_hwnd, 0, L"STATIC", c->label,
                          WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 190, y, 242, 25, 0))
            goto failed;
        if (!wcscmp(c->key, L"moon_phase")) {
            if (!create_child(parent, &c->value_hwnd, 0, WC_COMBOBOXW, L"",
                    WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST, 433, y, 321, 120, ID_VALUE_BASE + i))
                goto failed;
            static const WCHAR *phases[] = { L"Off", L"Crescent", L"Half", L"Full" };
            for (int j = 0; j < ARRAYSIZE(phases); j++)
                if (SendMessageW(c->value_hwnd, CB_ADDSTRING, 0, (LPARAM)phases[j]) < 0) goto failed;
        } else {
            if (!create_child(parent, &c->track, 0, TRACKBAR_CLASSW, c->label,
                    WS_CHILD | WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, 433, y, 229, 25, ID_TRACK_BASE + i) ||
                !create_accessible_label(parent, &value_label, c->label) ||
                !create_child(parent, &c->value_hwnd, 0, L"EDIT", L"",
                    WS_CHILD | WS_TABSTOP | WS_BORDER | ES_CENTER | ES_AUTOHSCROLL,
                    680, y, 74, 24, ID_VALUE_BASE + i) ||
                !SetWindowSubclass(c->value_hwnd, value_edit_proc, 1, (DWORD_PTR)i))
                goto failed;
            int steps = control_steps(c);
            SendMessageW(c->track, TBM_SETRANGE, TRUE, MAKELONG(0, steps));
            SendMessageW(c->track, TBM_SETPAGESIZE, 0, max(1, steps / 10));
            SendMessageW(c->value_hwnd, EM_SETLIMITTEXT, 31, 0);
        }
        set_control_value(c, c->draft);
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
    for (int i = 0; i < ARRAYSIZE(s_controls); i++)
        if (s_controls[i].page == page)
            s_controls[i].label_hwnd = s_controls[i].track = s_controls[i].value_hwnd = NULL;
    return FALSE;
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
        if (!create_child(h, &s_preset_buttons[i], 0, L"BUTTON", s_preset_names[i],
                tab | BS_OWNERDRAW, 190, 155 + i * 78, 564, 66, ID_PRESET_BASE + i))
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
    if (!create_child(h, &s_tree_lights, 0, L"BUTTON", L"Enable tree lights", check,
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
    remember_scene();
    show_page(PAGE_PRESETS);
    update_draft_status(NULL);
    return TRUE;
}

static const DWORD s_window_style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

static void fill_color(HDC dc, const RECT *bounds, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, bounds, GetStockObject(DC_BRUSH));
}

static void update_contrast(void) {
    HIGHCONTRASTW contrast = { .cbSize = sizeof contrast };
    s_high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON);
}

static HBRUSH background_brush(void) {
    return s_high_contrast ? GetSysColorBrush(COLOR_WINDOW) : s_background_brush;
}

static COLORREF foreground(void) {
    return s_high_contrast ? GetSysColor(COLOR_WINDOWTEXT) : RGB(27, 41, 57);
}

static void draw_label(HDC dc, HFONT font, RECT bounds, const WCHAR *label,
                       COLORREF color, UINT flags) {
    SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, label, -1, &bounds, flags | DT_NOPREFIX);
}

static BOOL draw_button(const DRAWITEMSTRUCT *item) {
    if (item->CtlType != ODT_BUTTON) return FALSE;
    RECT bounds = item->rcItem;
    HDC dc = item->hDC;
    int saved = SaveDC(dc);
    int id = item->CtlID;
    BOOL pressed = (item->itemState & ODS_SELECTED) != 0;
    BOOL disabled = (item->itemState & ODS_DISABLED) != 0;
    if (id >= ID_NAV_BASE && id < ID_NAV_BASE + CATEGORY_COUNT) {
        int category = id - ID_NAV_BASE;
        BOOL active = category == s_current_category || pressed;
        COLORREF bg = active ? RGB(46, 63, 83) : RGB(24, 36, 52);
        COLORREF fg = active ? RGB(255, 248, 238) : RGB(226, 234, 246);
        if (s_high_contrast) {
            bg = GetSysColor(active ? COLOR_HIGHLIGHT : COLOR_WINDOW);
            fg = GetSysColor(active ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
        }
        fill_color(dc, &bounds, bg);
        if (active) {
            RECT marker = { bounds.left, bounds.top + px(8), bounds.left + px(3), bounds.bottom - px(8) };
            fill_color(dc, &marker, s_high_contrast ? fg : RGB(246, 174, 101));
        }
        RECT label = bounds;
        label.left += px(15);
        draw_label(dc, s_fonts[FONT_BODY], label, s_categories[category], fg,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else if (id >= ID_PRESET_BASE && id < ID_PRESET_BASE + ARRAYSIZE(s_preset_buttons)) {
        int choice = id - ID_PRESET_BASE;
        BOOL active = choice == s_selected_preset || pressed;
        COLORREF frame = RGB(218, 227, 238), panel = RGB(255, 255, 255);
        COLORREF name = foreground(), detail = RGB(72, 91, 111);
        if (active) { frame = RGB(188, 103, 40); panel = RGB(255, 247, 236); }
        if (s_high_contrast) {
            frame = GetSysColor(COLOR_WINDOWTEXT);
            panel = GetSysColor(active ? COLOR_HIGHLIGHT : COLOR_WINDOW);
            name = detail = GetSysColor(active ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
        }
        fill_color(dc, &bounds, frame);
        RECT inside = bounds;
        InflateRect(&inside, -px(active ? 2 : 1), -px(active ? 2 : 1));
        fill_color(dc, &inside, panel);
        if (!s_high_contrast) {
            static const COLORREF swatches[] = { RGB(61, 43, 54), RGB(30, 49, 77), RGB(41, 64, 84) };
            static const COLORREF ink[] = { RGB(255, 185, 108), RGB(191, 215, 251), RGB(231, 242, 255) };
            static const WCHAR *glyphs[] = { L".:*", L"  )", L"* · *" };
            RECT swatch = { px(14), px(12), px(66), px(54) };
            fill_color(dc, &swatch, swatches[choice]);
            draw_label(dc, s_fonts[FONT_HEADER], swatch, glyphs[choice], ink[choice],
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        RECT title = { px(80), px(9), bounds.right - px(16), px(35) };
        RECT description = { px(80), px(33), bounds.right - px(16), px(58) };
        draw_label(dc, s_fonts[FONT_HEADER], title, s_preset_names[choice], name, DT_LEFT | DT_SINGLELINE);
        draw_label(dc, s_fonts[FONT_BODY], description, s_preset_descriptions[choice], detail,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (id == ID_SAVE) {
        COLORREF bg = disabled ? RGB(227, 232, 239) : pressed ? RGB(112, 52, 24) : RGB(143, 64, 26);
        COLORREF fg = disabled ? RGB(76, 91, 109) : RGB(255, 255, 255);
        if (s_high_contrast) {
            bg = GetSysColor(disabled ? COLOR_BTNFACE : COLOR_HIGHLIGHT);
            fg = GetSysColor(disabled ? COLOR_GRAYTEXT : COLOR_HIGHLIGHTTEXT);
        }
        fill_color(dc, &bounds, bg);
        draw_label(dc, s_fonts[FONT_BODY], bounds, L"Save", fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        RestoreDC(dc, saved);
        return FALSE;
    }
    if (item->itemState & ODS_FOCUS) {
        InflateRect(&bounds, -px(4), -px(4));
        DrawFocusRect(dc, &bounds);
    }
    RestoreDC(dc, saved);
    return TRUE;
}

static BOOL replace_fonts(void) {
    static const int heights[] = { 14, 17, 23 };
    HFONT fonts[FONT_COUNT] = {0};
    for (int i = 0; i < FONT_COUNT; i++) {
        fonts[i] = CreateFontW(-px(heights[i]), 0, 0, 0, i == FONT_BODY ? FW_NORMAL : FW_SEMIBOLD,
            FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        if (!fonts[i]) {
            for (int j = 0; j < i; j++) DeleteObject(fonts[j]);
            return FALSE;
        }
    }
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
        RECT sidebar = { 0, px(62), px(SIDEBAR_WIDTH), client.bottom };
        RECT header = { 0, 0, client.right, px(62) };
        RECT footer = { px(SIDEBAR_WIDTH), px(FOOTER_TOP), client.right, px(FOOTER_TOP + 1) };
        fill_color(dc, &sidebar, s_high_contrast ? GetSysColor(COLOR_WINDOW) : RGB(24, 36, 52));
        fill_color(dc, &header, s_high_contrast ? GetSysColor(COLOR_WINDOW) : RGB(20, 30, 44));
        fill_color(dc, &footer, s_high_contrast ? GetSysColor(COLOR_WINDOWTEXT) : RGB(220, 228, 238));
        if (s_app_icon)
            DrawIconEx(dc, px(23), px(15), s_app_icon, px(31), px(31), 0, NULL, DI_NORMAL);
        int saved = SaveDC(dc);
        RECT title = { px(65), px(14), px(166), px(48) };
        RECT version = { px(167), px(15), px(270), px(49) };
        draw_label(dc, s_fonts[FONT_HEADING], title, L"AsciiWall",
                   s_high_contrast ? foreground() : RGB(250, 244, 235), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_label(dc, s_fonts[FONT_BODY], version, s_subtitle,
                   s_high_contrast ? foreground() : RGB(205, 216, 228), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RestoreDC(dc, saved);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)w, OPAQUE);
        SetBkColor((HDC)w, s_high_contrast ? GetSysColor(COLOR_WINDOW) : s_background_color);
        SetTextColor((HDC)w, IsWindowEnabled((HWND)l) ? foreground() : GetSysColor(COLOR_GRAYTEXT));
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
        for (int i = 0; i < ARRAYSIZE(s_controls); i++) {
            SettingControl *control = &s_controls[i];
            if (l && (HWND)l == control->track) {
                int position = (int)SendMessageW(control->track, TBM_GETPOS, 0, 0);
                set_control_value(control, control->min + position * control->step);
                if (control->page == PAGE_TREES) update_tree_dependencies();
                if (control->page != PAGE_SCREEN) clear_preset_selection();
                update_draft_status(NULL);
                break;
            }
        }
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(w), notification = HIWORD(w);
        if (!s_window) return 0;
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
            update_tree_dependencies();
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
        if (id >= ID_VALUE_BASE && id < ID_VALUE_BASE + ARRAYSIZE(s_controls)) {
            SettingControl *control = &s_controls[id - ID_VALUE_BASE];
            if (!control->track && notification == CBN_SELCHANGE) {
                int selected = (int)SendMessageW(control->value_hwnd, CB_GETCURSEL, 0, 0);
                if (selected >= 0) set_control_value(control, control->min + selected * control->step);
                clear_preset_selection();
                update_draft_status(NULL);
            }
            if (control->track && notification == EN_KILLFOCUS) commit_value_edit(id - ID_VALUE_BASE);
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
                update_tree_dependencies();
            } else {
                reset_page_values(s_current_page, FALSE);
                update_tree_dependencies();
                update_interaction_dependencies();
            }
            break;
        case ID_LEGACY_DEFAULTS:
            apply_defaults();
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
            update_tree_dependencies();
            break;
        case ID_MOUSE_INTERACTIONS:
        case ID_GROUND_TRACE_PERMANENT:
            update_interaction_dependencies();
            break;
        case ID_WALLPAPER_ENABLED:
        case ID_RUN_AT_STARTUP:
        case ID_SCREENSAVER_ENABLED:
            break;
        default:
            return 0;
        }
        if (s_current_page != PAGE_SCREEN && s_current_page != PAGE_SCREENSAVER)
            clear_preset_selection();
        update_draft_status(NULL);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        s_window = NULL;
        return 0;
    case WM_NCDESTROY:
        s_window = NULL;
        s_status = NULL;
        s_child_count = 0;
        s_current_category = -1;
        s_selected_preset = -1;
        for (int i = 0; i < ARRAYSIZE(s_controls); i++)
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
    return h;
}

void settings_ui_close(void) {
    if (s_window) DestroyWindow(s_window);
}

BOOL settings_ui_translate(MSG *message) {
    if (!s_window || (message->hwnd != s_window && !IsChild(s_window, message->hwnd)))
        return FALSE;
    if (message->message == WM_KEYDOWN) {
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
