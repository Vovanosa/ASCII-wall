#include "settings_rules.h"
#include <wchar.h>

static int season(const SettingsDraft *draft) {
    return (int)draft->values[SETTING_SEASON].draft;
}

static double value(const SettingsDraft *draft, const WCHAR *key) {
    return draft->values[setting_index(key)].draft;
}

BOOL campfire_fire_active(const SettingsDraft *draft) {
    return value(draft, L"fire_power") > 0 && value(draft, L"fire_speed") > 0;
}

BOOL campfire_stars_available(const SettingsDraft *draft) {
    return value(draft, L"time_of_day") == TIME_NIGHT;
}

BOOL campfire_tree_lights_available(const SettingsDraft *draft) {
    return season(draft) == SEASON_WINTER;
}

BOOL campfire_tree_lights_enabled(const SettingsDraft *draft) {
    return campfire_tree_lights_available(draft) && value(draft, L"tree_count") > 0;
}

BOOL campfire_setting_available(const SettingsDraft *draft, int index) {
    const SettingDefinition *definition = &settings_definitions[index];
    const WCHAR *key = definition->key;
    if (definition->page == PAGE_WEATHER)
        return (!wcscmp(key, L"rain_density")) == (season(draft) != SEASON_WINTER);
    if (!wcscmp(key, L"tree_snow")) return season(draft) == SEASON_WINTER;
    if (!wcsncmp(key, L"tree_light_", 11))
        return campfire_tree_lights_available(draft);
    if (definition->page == PAGE_INTERACTION && !wcsncmp(key, L"mouse_snow_", 11))
        return draft->values[SETTING_WEATHER].draft == WEATHER_SNOW;
    if (!wcscmp(key, L"tree_shake_power"))
        return season(draft) == SEASON_AUTUMN || season(draft) == SEASON_WINTER;
    if (definition->page == PAGE_STARS || !wcscmp(key, L"shooting_stars"))
        return campfire_stars_available(draft);
    if (!wcsncmp(key, L"moon_", 5)) return value(draft, L"time_of_day") != TIME_DAY;
    return TRUE;
}

BOOL campfire_setting_enabled(const SettingsDraft *draft, SettingsChoices choices, int index) {
    const SettingDefinition *definition = &settings_definitions[index];
    const WCHAR *key = definition->key;
    if (!campfire_setting_available(draft, index)) return FALSE;
    if (definition->page == PAGE_WEATHER)
        return draft->values[SETTING_WEATHER].draft != WEATHER_CLEAR;
    if (definition->page == PAGE_INTERACTION && !choices.mouse) return FALSE;
    if (!wcscmp(key, L"ground_trace_seconds"))
        return !choices.permanent_trails;
    if (!wcscmp(key, L"tree_light_count") || !wcscmp(key, L"tree_light_interval"))
        return choices.lights && campfire_tree_lights_enabled(draft);
    if (!wcscmp(key, L"tree_shake_power"))
        return value(draft, L"tree_count") > 0 && (season(draft) == SEASON_AUTUMN || value(draft, L"tree_snow") > 0);
    if (!wcsncmp(key, L"moon_", 5) && wcscmp(key, L"moon_phase"))
        return value(draft, L"moon_phase") > 0;
    if (!wcscmp(key, L"cloud_size") || !wcscmp(key, L"cloud_speed"))
        return value(draft, L"cloud_coverage") > 0;
    if (!wcscmp(key, L"stars_speed") || !wcscmp(key, L"stars_variety"))
        return value(draft, L"stars_density") > 0;
    if (definition->page == PAGE_GROUND || !wcscmp(key, L"fire_width") || !wcscmp(key, L"mouse_fire_power"))
        return campfire_fire_active(draft);
    return TRUE;
}
