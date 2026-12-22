#include "settings_builtin.h"

typedef struct { const WCHAR *key; double value; } PresetValue;

static void apply_values(const BuiltinControls *controls, const PresetValue *values) {
    if (!values) return;
    for (; values->key; values++) {
        int index = setting_index(values->key);
        if (index >= 0) controls->set(index, values->value);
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

static const struct {
    int page;
    const WCHAR *names[SECTION_PRESET_COUNT];
    const PresetValue *values[SECTION_PRESET_COUNT];
} s_section_presets[] = {
    [SECTION_SKY] = {PAGE_SKY, {L"Open sky", L"Light clouds", L"Cloud banks"}, {s_open_sky, s_light_clouds, s_overcast}},
    [SECTION_STARS] = {PAGE_STARS, {L"Classic stars", L"Slow twinkle", L"Sparse stars"}, {NULL, s_slow_stars, s_sparse_stars}},
    [SECTION_SNOW] = {PAGE_WEATHER, {L"Classic snow", L"Light snow", L"Heavy snow"}, {NULL, s_light_snow, s_heavy_snow}},
    [SECTION_RAIN] = {PAGE_WEATHER, {L"Steady rain", L"Light rain", L"Heavy rain"}, {NULL, s_light_rain, s_heavy_rain}},
    [SECTION_FIRE] = {PAGE_FIRE, {L"Classic fire", L"Low fire", L"Bright fire"}, {NULL, s_small_fire, s_bright_fire}},
    [SECTION_TREES] = {PAGE_TREES, {L"Classic lights", L"Unlit trees", L"Snowy lanterns"}, {NULL, NULL, s_snowy_trees}},
};

int builtin_section(int page, int season) {
    if (page == PAGE_WEATHER) return season == SEASON_WINTER ? SECTION_SNOW : SECTION_RAIN;
    if (page == PAGE_TREES && season != SEASON_WINTER) return -1;
    for (int i = 0; i < ARRAYSIZE(s_section_presets); i++)
        if (s_section_presets[i].page == page) return i;
    return -1;
}

const WCHAR *builtin_section_name(int section, int choice) {
    return s_section_presets[section].names[choice];
}

void builtin_composition(const BuiltinControls *controls, int size) {
    static const PresetValue sizes[][6] = {
        { {L"fire_width", 1.00}, {L"tree_count", 10}, {L"tree_min_scale", 0.60}, {L"tree_max_scale", 1.50}, {0} },
        { {L"fire_width", 1.25}, {L"tree_count", 8}, {L"tree_min_scale", 0.90}, {L"tree_max_scale", 2.10}, {0} },
        { {L"fire_width", 1.55}, {L"tree_count", 6}, {L"tree_min_scale", 2.50}, {L"tree_max_scale", 3.80}, {0} },
    };
    apply_values(controls, sizes[size - 1]);
}

static BOOL composition_value(const SettingDefinition *control) {
    return !wcscmp(control->key, L"fire_width") || !wcscmp(control->key, L"tree_count")
        || !wcscmp(control->key, L"tree_min_scale") || !wcscmp(control->key, L"tree_max_scale");
}

void builtin_reset_page(const BuiltinControls *controls, int page, BOOL preserve_composition) {
    for (int i = 0; i < SETTING_COUNT; i++) {
        const SettingDefinition *definition = &settings_definitions[i];
        if (definition->page == page && controls->available(i)
            && !(preserve_composition && (composition_value(definition) || !wcscmp(definition->key, L"wind"))))
            controls->reset(i);
    }
}

void builtin_apply_section(const BuiltinControls *controls, int section, int preset) {
    int page = s_section_presets[section].page;
    if (page == PAGE_SKY) {
        apply_values(controls, s_section_presets[section].values[preset]);
    } else {
        if (page == PAGE_TREES) {
            if (preset == 0) {
                controls->reset(setting_index(L"tree_light_count"));
                controls->reset(setting_index(L"tree_light_interval"));
            }
            controls->lights(preset != 1);
        } else {
            builtin_reset_page(controls, page, TRUE);
        }
        const PresetValue *values = s_section_presets[section].values[preset];
        for (; values && values->key; values++) {
            int index = setting_index(values->key);
            if (index >= 0 && controls->available(index) && wcscmp(values->key, L"wind"))
                controls->set(index, values->value);
        }
        if (page == PAGE_WEATHER)
            controls->set(SETTING_WEATHER, section == SECTION_SNOW ? WEATHER_SNOW : WEATHER_RAIN);
    }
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

BuiltinCard builtin_card(int preset) {
    return (BuiltinCard){s_scene_presets[preset].name, s_scene_presets[preset].description,
                         s_scene_presets[preset].style};
}

void builtin_apply_scene(const BuiltinControls *controls, int preset) {
    controls->set(SETTING_SEASON, s_scene_presets[preset].season);
    controls->set(SETTING_WEATHER, s_scene_presets[preset].weather);
    controls->set(setting_index(L"time_of_day"), s_scene_presets[preset].time);
    const int pages[] = {PAGE_SKY, PAGE_STARS, PAGE_WEATHER, PAGE_FIRE, PAGE_TREES, PAGE_GROUND};
    for (int i = 0; i < ARRAYSIZE(pages); i++) {
        if (pages[i] == PAGE_WEATHER && s_scene_presets[preset].weather == WEATHER_CLEAR) continue;
        builtin_reset_page(controls, pages[i], TRUE);
    }
    controls->reset(setting_index(L"wind"));
    for (int i = 0; i < ARRAYSIZE(s_scene_presets[preset].values); i++)
        apply_values(controls, s_scene_presets[preset].values[i]);
    controls->lights(s_scene_presets[preset].lights);
}
