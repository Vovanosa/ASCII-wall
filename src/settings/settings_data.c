#define WIN32_LEAN_AND_MEAN
#include "settings_data.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static SettingDefinition definitions[] = {
    {L"fps", L"Plugged-in FPS", L"engine", PAGE_SCREEN, 0, 1, FALLBACK_REFRESH_HZ, 1, DEFAULT_FPS},
    {L"fps_battery", L"Battery FPS", L"engine", PAGE_SCREEN, 0, 1, FALLBACK_REFRESH_HZ, 1, 8},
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

const SettingDefinition *const settings_definitions = definitions;

void settings_set_refresh_rate(int hz) {
    definitions[SETTING_FPS].max = definitions[SETTING_FPS_BATTERY].max = hz;
}

_Static_assert(ARRAYSIZE(definitions) == SETTING_COUNT, "Settings definition count");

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

static BOOL scene_section(const WCHAR *section) {
    return !wcscmp(section, L"scene");
}

static int read_scene_int(const WCHAR *ini, const WCHAR *profile, const WCHAR *key, int fallback) {
    int shared = (int)GetPrivateProfileIntW(L"scene", key, fallback, ini);
    return profile ? (int)GetPrivateProfileIntW(profile, key, shared, ini) : shared;
}

static double read_setting(const WCHAR *ini, const WCHAR *profile, const SettingDefinition *c) {
    WCHAR text[64], *end = NULL;
    if (!profile || !scene_section(c->section) ||
        !GetPrivateProfileStringW(profile, c->key, L"", text, ARRAYSIZE(text), ini))
        GetPrivateProfileStringW(c->section, c->key, L"", text, ARRAYSIZE(text), ini);
    if (!text[0]) return c->def;
    double v = wcstod(text, &end);
    return end && *end == 0 && isfinite(v) ? v : c->def;
}

SettingsChoices settings_read_draft(const WCHAR *ini, SettingsDraft *draft) {
    return settings_read_scene_draft(ini, NULL, draft);
}

SettingsChoices settings_read_scene_draft(const WCHAR *ini, const WCHAR *profile, SettingsDraft *draft) {
    draft->live = live_weather_scene_config(ini, profile, live_weather_read(ini));
    for (int i = 0; i < SETTING_COUNT; i++) {
        const SettingDefinition *definition = &settings_definitions[i];
        SettingValue *value = &draft->values[i];
        value->saved_raw = read_setting(ini, profile, definition);
        value->draft = setting_snap(definition, value->saved_raw);
    }
    SettingValue *weather = &draft->values[SETTING_WEATHER];
    weather->draft = settings_season_weather((int)draft->values[SETTING_SEASON].draft, (int)weather->draft);
    int size = read_scene_int(ini, profile, L"size", 1);
    return (SettingsChoices){
        .size = size >= 1 && size <= 3 ? size : 1,
        .lights = read_scene_int(ini, profile, L"tree_lights", 1) != 0,
        .wallpaper = GetPrivateProfileIntW(L"engine", L"enabled", 1, ini) != 0,
        .automatic_updates = GetPrivateProfileIntW(L"engine", settings_automatic_updates_key, 1, ini) != 0,
        .mouse = GetPrivateProfileIntW(L"engine", L"mouse_interactions", 1, ini) != 0,
        .permanent_trails = read_scene_int(ini, profile, L"ground_trace_permanent", 0) != 0,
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

static BOOL draft_changed(const SettingsDraft *draft, SettingsChoices choices, BOOL scene_only) {
    const SettingsChoices *saved = &draft->saved_choices;
    if (!live_weather_same(&draft->live, &draft->saved_live)) return TRUE;
    if (choices.size != saved->size || choices.permanent_trails != saved->permanent_trails ||
        choices.lights != saved->lights) return TRUE;
    if (!scene_only && (choices.wallpaper != saved->wallpaper || choices.automatic_updates != saved->automatic_updates ||
        choices.mouse != saved->mouse)) return TRUE;
    for (int i = 0; i < SETTING_COUNT; i++) {
        const SettingDefinition *definition = &settings_definitions[i];
        if ((!scene_only || scene_section(definition->section)) && value_changed(definition, &draft->values[i]))
            return TRUE;
    }
    return FALSE;
}

BOOL settings_draft_changed(const SettingsDraft *draft, SettingsChoices choices) {
    return draft_changed(draft, choices, FALSE);
}

BOOL settings_scene_draft_changed(const SettingsDraft *draft, SettingsChoices choices) {
    return draft_changed(draft, choices, TRUE);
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

static BOOL write_settings(const WCHAR *path, const WCHAR *profile,
                           const SettingsDraft *draft, SettingsChoices choices, BOOL seed) {
    const WCHAR *scene = profile ? profile : L"scene";
    for (int i = 0; i < SETTING_COUNT; i++) {
        const SettingDefinition *definition = &settings_definitions[i];
        const SettingValue *value = &draft->values[i];
        BOOL is_scene = scene_section(definition->section);
        if (profile && !is_scene) continue;
        BOOL changed = value_changed(definition, value);
        if (!changed && !seed) continue;
        WCHAR text[48];
        if (changed) setting_format(definition, value->draft, text, ARRAYSIZE(text));
        else swprintf(text, ARRAYSIZE(text), L"%.17g", value->saved_raw);
        if (!WritePrivateProfileStringW(is_scene ? scene : definition->section, definition->key, text, path))
            return FALSE;
    }
    const SettingsChoices *saved = &draft->saved_choices;
    BOOL scene_written = write_ini_choice(path, scene, L"size", choices.size, seed ? -1 : saved->size)
        && write_ini_choice(path, scene, L"tree_lights", choices.lights, seed ? -1 : saved->lights)
        && write_ini_choice(path, scene, L"ground_trace_permanent", choices.permanent_trails,
                            seed ? -1 : saved->permanent_trails);
    if (!scene_written) return FALSE;
    if (profile)
        return write_ini_choice(path, scene, L"live_enabled", draft->live.enabled,
                                seed ? -1 : draft->saved_live.enabled)
            && write_ini_choice(path, scene, L"live_follow", draft->live.follow,
                                seed ? -1 : (int)draft->saved_live.follow);
    return write_ini_choice(path, L"engine", L"enabled", choices.wallpaper, saved->wallpaper)
        && write_ini_choice(path, L"engine", settings_automatic_updates_key,
                            choices.automatic_updates, saved->automatic_updates)
        && write_ini_choice(path, L"engine", L"mouse_interactions", choices.mouse, saved->mouse)
        && (live_weather_same(&draft->live, &draft->saved_live) || live_weather_write(path, &draft->live));
}

static BOOL seed_scene(const WCHAR *path, const WCHAR *section) {
    DWORD capacity = 512;
    WCHAR *values = NULL;
    for (;;) {
        WCHAR *next = realloc(values, capacity * sizeof *next);
        if (!next) { free(values); return FALSE; }
        values = next;
        if (GetPrivateProfileSectionW(L"scene", values, capacity, path) < capacity - 2) break;
        if (capacity >= 1024 * 1024) { free(values); return FALSE; }
        capacity *= 2;
    }
    BOOL written = WritePrivateProfileSectionW(section, values, path);
    free(values);
    return written;
}

static BOOL write_monitor_settings(const WCHAR *path, const MonitorSettingsDraft *monitors, size_t count) {
    MonitorProfiles stored;
    if (!monitor_profiles_read(path, &stored)) return FALSE;
    unsigned next = 1;
    BOOL written = TRUE;
    for (size_t i = 0; written && i < stored.count; i++) {
        if (stored.items[i].number >= next) next = stored.items[i].number + 1;
        if (monitor_profile_is_current(&stored.items[i])) continue;
        WCHAR section[MONITOR_SECTION_LENGTH];
        monitor_profile_section(stored.items[i].number, section, FALSE);
        written = WritePrivateProfileStringW(section, NULL, NULL, path);
        monitor_profile_section(stored.items[i].number, section, TRUE);
        written = written && WritePrivateProfileStringW(section, NULL, NULL, path);
    }
    for (size_t i = 0; written && i < count; i++) {
        const MonitorSettingsDraft *edit = &monitors[i];
        if (!edit->enabled_changed && !edit->symbol_size_changed && !edit->wallpaper_changed && !edit->scene_changed &&
            !edit->weather_view_changed && !edit->reassign) continue;
        const MonitorProfile *existing = monitor_profile_find(&stored, edit->profile.identity);
        MonitorProfile profile = edit->profile;
        if (edit->reassign) {
            for (size_t j = 0; j < stored.count; j++)
                if (stored.items[j].number == edit->reassign) existing = &stored.items[j];
            if (!existing || existing->number != edit->reassign) { written = FALSE; break; }
            const MonitorProfile *destination = monitor_profile_find(&stored, profile.identity);
            if ((destination ? destination->number : 0) != edit->replace_profile) {
                written = FALSE;
                break;
            }
            if (destination && destination->number != existing->number) {
                WCHAR destination_section[MONITOR_SECTION_LENGTH];
                monitor_profile_section(destination->number, destination_section, FALSE);
                written = WritePrivateProfileStringW(destination_section, NULL, NULL, path);
                if (!written) break;
                monitor_profile_section(destination->number, destination_section, TRUE);
                written = WritePrivateProfileStringW(destination_section, NULL, NULL, path);
                if (!written) break;
            }
        }
        if (!existing && next == UINT_MAX) { written = FALSE; break; }
        profile.number = existing ? existing->number : next++;
        if (existing && !edit->enabled_changed) profile.enabled = existing->enabled;
        if (existing && !edit->symbol_size_changed) profile.symbol_size = existing->symbol_size;
        if (existing && !edit->wallpaper_changed) profile.wallpaper_scene = existing->wallpaper_scene;
        written = monitor_profile_write(path, &profile);
        if (written && edit->weather_view_changed) {
            WCHAR section[MONITOR_SECTION_LENGTH];
            monitor_profile_section(profile.number, section, FALSE);
            written = weather_camera_write(path, section, edit->weather_view);
        }
        if (written && edit->scene_changed) {
            WCHAR section[MONITOR_SECTION_LENGTH];
            monitor_profile_section(profile.number, section, TRUE);
            BOOL seed = !GetPrivateProfileIntW(section, L"profile_initialized", 0, path);
            written = (!seed || seed_scene(path, section))
                && write_settings(path, section, &edit->draft, edit->choices, seed)
                && WritePrivateProfileStringW(section, L"profile_initialized", L"1", path);
        }
    }
    monitor_profiles_free(&stored);
    return written;
}

BOOL settings_save_draft(const WCHAR *ini, const SettingsDraft *draft, SettingsChoices choices) {
    return settings_save_monitor_drafts(ini, draft, choices, NULL, 0, -1, -1, NULL, NULL);
}

static WallpaperResult write_wallpaper(const WCHAR *path, const WallpaperChange *change) {
    const DesktopDisplay *target = NULL;
    for (size_t i = 0; i < change->displays->count; i++) {
        const DesktopDisplay *display = &change->displays->items[i];
        if (_wcsicmp(display->identity, change->identity)) continue;
        if (target || !display->identity[0]) return WALLPAPER_STALE;
        target = display;
    }
    if (!target) return WALLPAPER_STALE;
    MonitorProfiles stored;
    if (!monitor_profiles_read(path, &stored)) return WALLPAPER_WRITE_FAILED;
    const MonitorProfile *profile = monitor_profile_find(&stored, target->identity);
    unsigned assigned = stored.shared ? stored.wallpaper_scene : profile ? profile->wallpaper_scene : 0;
    if (stored.shared != change->shared || assigned != change->expected_wallpaper) {
        monitor_profiles_free(&stored);
        return WALLPAPER_STALE;
    }
    BOOL enabled = monitor_display_enabled(&stored, target);
    if (stored.shared)
        for (size_t i = 0; !enabled && i < change->displays->count; i++)
            enabled = monitor_display_enabled(&stored, &change->displays->items[i]);
    monitor_profiles_free(&stored);

    BOOL set = change->action == WALLPAPER_SET;
    BOOL assign = change->action != WALLPAPER_SAVE_TUNING;
    BOOL restore = change->action == WALLPAPER_RESTORE;
    unsigned wallpaper = restore ? 0 : change->wallpaper;
    MonitorSettingsDraft edit = {0};
    wcscpy(edit.profile.identity, target->identity);
    wcscpy(edit.profile.name, target->name);
    edit.enabled_changed = set && !enabled;
    edit.profile.enabled = edit.enabled_changed ? 1 : -1;
    edit.wallpaper_changed = assign && !change->shared && assigned != wallpaper;
    edit.profile.wallpaper_scene = assign ? wallpaper : assigned;
    if (set && !write_ini_choice(path, L"engine", L"enabled", 1,
                                GetPrivateProfileIntW(L"engine", L"enabled", 1, path)))
        return WALLPAPER_WRITE_FAILED;
    if (assign && change->shared &&
        !write_ini_choice(path, L"monitors", L"wallpaper_scene", wallpaper, assigned))
        return WALLPAPER_WRITE_FAILED;

    if (!restore && !wallpaper && change->scene) {
        // Start from the latest globals. Only copy scene fields and the shared city.
        SettingsDraft shared;
        SettingsChoices choices = settings_read_draft(path, &shared);
        settings_remember_draft(&shared, choices);
        const SettingsDraft *scene = change->scene;
        LiveWeatherConfig city = scene->saved_live;
        city.city = scene->live.city;
        if (!live_weather_same(&city, &scene->saved_live)) shared.live.city = city.city;
        if (change->shared) {
            for (int i = 0; i < SETTING_COUNT; i++)
                if (scene_section(settings_definitions[i].section)) shared.values[i] = scene->values[i];
            shared.saved_choices.size = scene->saved_choices.size;
            shared.saved_choices.lights = scene->saved_choices.lights;
            shared.saved_choices.permanent_trails = scene->saved_choices.permanent_trails;
            choices.size = change->choices.size;
            choices.lights = change->choices.lights;
            choices.permanent_trails = change->choices.permanent_trails;
            if (scene->live.enabled != scene->saved_live.enabled) shared.live.enabled = scene->live.enabled;
            if (scene->live.follow != scene->saved_live.follow) shared.live.follow = scene->live.follow;
        } else {
            edit.draft = *scene;
            edit.draft.live.city = edit.draft.saved_live.city;
            edit.choices = change->choices;
            edit.scene_changed = settings_scene_draft_changed(&edit.draft, edit.choices);
        }
        if (!write_settings(path, NULL, &shared, choices, FALSE)) return WALLPAPER_WRITE_FAILED;
    }
    if (wallpaper) {
        size_t entry = discover_wallpaper_entry(wallpaper);
        if (entry == SIZE_MAX) return WALLPAPER_STALE;
        if (change->preferences) {
            DiscoverDrafts drafts = {0};
            drafts.entries[entry] = *change->preferences;
            if (!discover_write_drafts(path, &drafts)) return WALLPAPER_WRITE_FAILED;
        }
        if (wallpaper == ID_DISCOVER_WORLD_WEATHER && change->camera) {
            if (change->shared) {
                if (!weather_camera_write(path, L"monitors", *change->camera)) return WALLPAPER_WRITE_FAILED;
            } else {
                edit.weather_view_changed = TRUE;
                edit.weather_view = *change->camera;
            }
        }
    }
    if ((edit.enabled_changed || edit.wallpaper_changed || edit.scene_changed || edit.weather_view_changed) &&
        !write_monitor_settings(path, &edit, 1)) return WALLPAPER_WRITE_FAILED;
    return WALLPAPER_SAVED;
}

typedef struct {
    const SettingsDraft *shared;
    SettingsChoices choices;
    const MonitorSettingsDraft *monitors;
    size_t count;
    int shared_mode, shared_wallpaper;
    const WeatherCamera *shared_weather_view;
    const DiscoverDrafts *discover;
} SettingsChanges;

static BOOL write_all_changes(const WCHAR *path, const SettingsChanges *all) {
    return write_settings(path, NULL, all->shared, all->choices, FALSE)
        && (all->shared_mode < 0 || WritePrivateProfileStringW(L"monitors", L"shared",
                                                              all->shared_mode ? L"1" : L"0", path))
        && (all->shared_wallpaper < 0 || write_ini_choice(path, L"monitors", L"wallpaper_scene",
                                                          all->shared_wallpaper, -1))
        && (!all->shared_weather_view || weather_camera_write(path, L"monitors", *all->shared_weather_view))
        && (!all->count || write_monitor_settings(path, all->monitors, all->count))
        && discover_write_drafts(path, all->discover);
}

static WallpaperResult save_transaction(const WCHAR *ini, const SettingsChanges *all,
                                        const WallpaperChange *wallpaper) {
    WCHAR directory[MAX_PATH], temporary[MAX_PATH];
    if (!settings_file_directory(ini, directory) || !GetTempFileNameW(directory, L"awi", 0, temporary))
        return WALLPAPER_WRITE_FAILED;

    static const DWORD retry_delays[] = {10, 20, 40, 80};
    for (size_t attempt = 0;; attempt++) {
        // Rebase and recheck the selected assignment on every retry.
        WallpaperResult result = WALLPAPER_WRITE_FAILED;
        if (CopyFileW(ini, temporary, FALSE)) {
            if (wallpaper) result = write_wallpaper(temporary, wallpaper);
            else if (write_all_changes(temporary, all)) result = WALLPAPER_SAVED;
        }
        DWORD error = GetLastError();
        WritePrivateProfileStringW(NULL, NULL, NULL, temporary);
        if (result == WALLPAPER_STALE) {
            DeleteFileW(temporary);
            return result;
        }
        if (result == WALLPAPER_SAVED) {
            if (MoveFileExW(temporary, ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                WritePrivateProfileStringW(NULL, NULL, NULL, ini);
                return WALLPAPER_SAVED;
            }
            error = GetLastError();
        }
        // MoveFileEx can report access denied while another process has the INI open.
        if (attempt == ARRAYSIZE(retry_delays) ||
            (error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION && error != ERROR_ACCESS_DENIED))
            break;
        Sleep(retry_delays[attempt]);
    }
    DeleteFileW(temporary);
    return WALLPAPER_WRITE_FAILED;
}

WallpaperResult settings_save_wallpaper(const WCHAR *ini, const WallpaperChange *change) {
    return save_transaction(ini, NULL, change);
}

BOOL settings_save_monitor_drafts(const WCHAR *ini, const SettingsDraft *shared, SettingsChoices choices,
                                  const MonitorSettingsDraft *monitors, size_t count, int shared_mode,
                                  int shared_wallpaper, const WeatherCamera *shared_weather_view,
                                  const DiscoverDrafts *discover) {
    if (!settings_draft_changed(shared, choices) && !count && shared_mode < 0 &&
        shared_wallpaper < 0 && !shared_weather_view && !discover_drafts_changed(discover)) return TRUE;
    SettingsChanges all = { shared, choices, monitors, count, shared_mode, shared_wallpaper,
                            shared_weather_view, discover };
    return save_transaction(ini, &all, NULL) == WALLPAPER_SAVED;
}
