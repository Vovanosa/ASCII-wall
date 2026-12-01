#define WIN32_LEAN_AND_MEAN
#include "settings_data.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

const SettingDefinition settings_definitions[] = {
    {L"fps", L"Plugged-in FPS", L"engine", PAGE_SCREEN, 0, 1, 60, 1, 15},
    {L"fps_battery", L"Battery FPS", L"engine", PAGE_SCREEN, 0, 1, 60, 1, 8},
    [SETTING_SEASON] = {L"season", L"Season", L"scene", PAGE_LOOK, 0, SEASON_WINTER, SEASON_AUTUMN, 1, SEASON_WINTER},
    [SETTING_WEATHER] = {L"weather", L"Weather", L"scene", PAGE_LOOK, 0, WEATHER_SNOW, WEATHER_RAIN, 1, WEATHER_SNOW},
    {L"time_of_day", L"Time of day", L"scene", PAGE_LOOK, 0, TIME_NIGHT, TIME_SUNSET, 1, TIME_NIGHT},
    {L"moon_phase", L"Moon phase", L"scene", PAGE_SKY, 0, 0, 3, 1, 0},
    {L"moon_size", L"Moon size", L"scene", PAGE_SKY, 0, 2, 9, 1, 4},
    {L"moon_x", L"Moon horizontal position (%)", L"scene", PAGE_SKY, 0, 0, 100, 1, 75},
    {L"moon_y", L"Moon vertical position (%)", L"scene", PAGE_SKY, 0, 0, 100, 1, 25},
    {L"cloud_coverage", L"Cloud coverage", L"scene", PAGE_SKY, 1, 0, 1, 0.1, 0},
    {L"cloud_size", L"Cloud size", L"scene", PAGE_SKY, 0, 0, 3, 1, 0},
    {L"cloud_speed", L"Cloud drift (cells per second)", L"scene", PAGE_SKY, 1, 0, 12, 0.1, 1.5},
    {L"shooting_stars", L"Shooting stars per minute", L"scene", PAGE_SKY, 1, 0, 6, 0.1, 0},
    {L"stars_density", L"Star amount", L"scene", PAGE_STARS, 1, 0, 5, 0.1, 1},
    {L"stars_speed", L"Star twinkle speed", L"scene", PAGE_STARS, 1, 0, 10, 0.1, 1},
    {L"stars_variety", L"Star color variety", L"scene", PAGE_STARS, 2, 0, 1, 0.01, 1},
    {L"snow_density", L"Snow amount", L"scene", PAGE_WEATHER, 1, 0, 5, 0.1, 1},
    {L"snow_speed", L"Snow fall speed", L"scene", PAGE_WEATHER, 1, 0, 10, 0.1, 1},
    {L"snow_drift", L"Snow sway", L"scene", PAGE_WEATHER, 1, 0, 5, 0.1, 1},
    {L"rain_density", L"Rain amount", L"scene", PAGE_WEATHER, 1, 0, 5, 0.1, 1},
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
    {L"glow_power", L"Campfire ground glow", L"scene", PAGE_GROUND, 1, 0, 3, 0.1, 1},
    {L"ground_trace_seconds", L"Ground trail duration (seconds)", L"scene", PAGE_INTERACTION, 0, 1, 60, 1, 10},
    {L"mouse_fire_power", L"Fire gust power", L"scene", PAGE_INTERACTION, 1, 0, 3, 0.1, 1},
    {L"mouse_snow_radius", L"Snow attraction range (cells)", L"scene", PAGE_INTERACTION, 0, 1, 12, 1, 7},
    {L"mouse_snow_pull", L"Snow pull strength", L"scene", PAGE_INTERACTION, 1, 0.1, 3, 0.1, 1},
    {L"mouse_snow_limit", L"Maximum held snowflakes", L"scene", PAGE_INTERACTION, 0, 1, 72, 1, 36},
    {L"tree_shake_power", L"Tree snow shower", L"scene", PAGE_INTERACTION, 1, 0, 3, 0.1, 1}
};

_Static_assert(ARRAYSIZE(settings_definitions) == SETTING_COUNT, "Settings definition count");

const WCHAR settings_automatic_updates_key[] = L"automatic_update_checks";

int setting_index(const WCHAR *key) {
    for (int i = 0; i < SETTING_COUNT; i++)
        if (!wcscmp(settings_definitions[i].key, key)) return i;
    return -1;
}

int settings_season_weather(int season, int weather) {
    if (weather == WEATHER_CLEAR) return WEATHER_CLEAR;
    return season == SEASON_WINTER ? WEATHER_SNOW : WEATHER_RAIN;
}

static double clamp_value(double v, double lo, double hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

double setting_snap(const SettingDefinition *c, double v) {
    double n = floor((clamp_value(v, c->min, c->max) - c->min) / c->step + 0.5);
    return c->min + n * c->step;
}

void setting_format(const SettingDefinition *c, double value, WCHAR *out, size_t count) {
    swprintf(out, count, c->decimals == 0 ? L"%.0f" :
             (c->decimals == 1 ? L"%.1f" : L"%.2f"), value);
}

static double read_setting(const WCHAR *ini, const SettingDefinition *c) {
    WCHAR text[64], *end = NULL;
    GetPrivateProfileStringW(c->section, c->key, L"", text, ARRAYSIZE(text), ini);
    if (!text[0]) return c->def;
    double v = wcstod(text, &end);
    return end && *end == 0 && isfinite(v) ? v : c->def;
}

SettingsChoices settings_read_draft(const WCHAR *ini, SettingsDraft *draft) {
    draft->live = live_weather_read(ini);
    for (int i = 0; i < SETTING_COUNT; i++) {
        const SettingDefinition *definition = &settings_definitions[i];
        SettingValue *value = &draft->values[i];
        value->saved_raw = read_setting(ini, definition);
        value->draft = setting_snap(definition, value->saved_raw);
    }
    SettingValue *weather = &draft->values[SETTING_WEATHER];
    weather->draft = settings_season_weather((int)draft->values[SETTING_SEASON].draft, (int)weather->draft);
    int size = GetPrivateProfileIntW(L"scene", L"size", 1, ini);
    return (SettingsChoices){
        .size = size >= 1 && size <= 3 ? size : 1,
        .lights = GetPrivateProfileIntW(L"scene", L"tree_lights", 1, ini) != 0,
        .wallpaper = GetPrivateProfileIntW(L"engine", L"enabled", 1, ini) != 0,
        .automatic_updates = GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 1, ini) != 0,
        .mouse = GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, ini) != 0,
        .permanent_trails = GetPrivateProfileIntW(L"scene", L"ground_trace_permanent", 0, ini) != 0,
    };
}

void settings_remember_draft(SettingsDraft *draft, SettingsChoices choices) {
    for (int i = 0; i < SETTING_COUNT; i++) {
        draft->values[i].saved = draft->values[i].draft;
        draft->values[i].reset_requested = FALSE;
    }
    draft->saved_choices = choices;
    draft->saved_live = draft->live;
}

static BOOL value_changed(const SettingDefinition *definition, const SettingValue *value) {
    if (value->draft != value->saved) return TRUE;
    if (!value->reset_requested) return FALSE;
    WCHAR text[32];
    setting_format(definition, value->draft, text, ARRAYSIZE(text));
    return wcstod(text, NULL) != value->saved_raw;
}

BOOL settings_draft_changed(const SettingsDraft *draft, SettingsChoices choices) {
    const SettingsChoices *saved = &draft->saved_choices;
    if (!live_weather_same(&draft->live, &draft->saved_live)) return TRUE;
    if (choices.size != saved->size || choices.wallpaper != saved->wallpaper || choices.mouse != saved->mouse
        || choices.permanent_trails != saved->permanent_trails || choices.lights != saved->lights
        || choices.automatic_updates != saved->automatic_updates) return TRUE;
    for (int i = 0; i < SETTING_COUNT; i++)
        if (value_changed(&settings_definitions[i], &draft->values[i])) return TRUE;
    return FALSE;
}

BOOL settings_file_directory(const WCHAR *file, WCHAR *directory) {
    if (wcslen(file) >= MAX_PATH) return FALSE;
    wcscpy(directory, file);
    WCHAR *separator = wcsrchr(directory, L'\\');
    if (!separator) return FALSE;
    // Keep the slash for a file stored at the root of a drive.
    if (separator == directory + 2 && directory[1] == L':') separator++;
    *separator = 0;
    return TRUE;
}

static BOOL write_ini_choice(const WCHAR *path, const WCHAR *section, const WCHAR *key, int value, int previous) {
    if (value == previous) return TRUE;
    WCHAR text[12];
    swprintf(text, ARRAYSIZE(text), L"%d", value);
    return WritePrivateProfileStringW(section, key, text, path);
}

BOOL settings_save_draft(const WCHAR *ini, const SettingsDraft *draft, SettingsChoices choices) {
    if (!settings_draft_changed(draft, choices)) return TRUE;
    WCHAR directory[MAX_PATH], temporary[MAX_PATH];
    if (!settings_file_directory(ini, directory) || !GetTempFileNameW(directory, L"awi", 0, temporary))
        return FALSE;

    // Start from the latest file so edits to untouched settings survive Save.
    BOOL written = CopyFileW(ini, temporary, FALSE);
    for (int i = 0; i < SETTING_COUNT && written; i++) {
        const SettingDefinition *definition = &settings_definitions[i];
        const SettingValue *value = &draft->values[i];
        if (!value_changed(definition, value)) continue;
        WCHAR text[32];
        setting_format(definition, value->draft, text, ARRAYSIZE(text));
        written = WritePrivateProfileStringW(definition->section, definition->key, text, temporary);
    }
    const SettingsChoices *saved = &draft->saved_choices;
    if (written)
        written = write_ini_choice(temporary, L"scene", L"size", choices.size, saved->size)
            && write_ini_choice(temporary, L"scene", L"tree_lights", choices.lights, saved->lights)
            && write_ini_choice(temporary, L"engine", L"enabled", choices.wallpaper, saved->wallpaper)
            && write_ini_choice(temporary, L"engine", settings_automatic_updates_key,
                                choices.automatic_updates, saved->automatic_updates)
            && write_ini_choice(temporary, L"engine", L"mouse_interactions", choices.mouse, saved->mouse)
            && write_ini_choice(temporary, L"scene", L"ground_trace_permanent",
                                choices.permanent_trails, saved->permanent_trails);
    if (written && !live_weather_same(&draft->live, &draft->saved_live))
        written = live_weather_write(temporary, &draft->live);
    WritePrivateProfileStringW(NULL, NULL, NULL, temporary);
    if (written) written = MoveFileExW(temporary, ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!written) DeleteFileW(temporary);
    else WritePrivateProfileStringW(NULL, NULL, NULL, ini);
    return written;
}
