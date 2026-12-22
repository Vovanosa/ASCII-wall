#include "settings_defaults.h"
#include <stdlib.h>

static int random_int(int lo, int hi) {
    return lo + rand() % (hi - lo + 1);
}

void defaults_size_profile(const BuiltinControls *controls, int size, int season) {
    for (int i = 0; i < SETTING_COUNT; i++)
        if (settings_definitions[i].page != PAGE_SCREEN && settings_definitions[i].page != PAGE_LOOK
            && controls->available(i))
            controls->reset(i);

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
        if (index >= 0 && controls->available(index)) controls->set(index, values[i]);
    }
    if (season != SEASON_WINTER)
        controls->set(setting_index(L"rain_density"), presets[preset_index].snow_density);
    int wind_sign = rand() % 2 ? 1 : -1;
    double wind = wind_sign * random_int(presets[preset_index].wind_min_tenths,
                                          presets[preset_index].wind_max_tenths) / 10.0;
    int wind_index = setting_index(L"wind");
    if (wind_index >= 0) controls->set(wind_index, wind);

    controls->lights(season == SEASON_WINTER);
    controls->clear_trails();
    builtin_composition(controls, size);
}

void defaults_reset_section(const BuiltinControls *controls, int page, int season) {
    if (page == PAGE_SIZE) {
        builtin_composition(controls, 1);
        return;
    }
    builtin_reset_page(controls, page, FALSE);
    if (page == PAGE_TREES) controls->lights(season == SEASON_WINTER);
    if (page == PAGE_INTERACTION) controls->clear_trails();
}

void defaults_randomize(const BuiltinControls *controls, const SettingsDraft *draft) {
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
        if (!controls->available(index)) continue;
        double v = ranges[i].lo + (double)rand() / RAND_MAX * (ranges[i].hi - ranges[i].lo);
        controls->set(index, v);
    }
    if (draft->values[SETTING_SEASON].draft == SEASON_WINTER) {
        int tree_count = (int)draft->values[setting_index(L"tree_count")].draft;
        controls->set(setting_index(L"tree_light_count"), random_int(0, min(tree_count, 10)));
        controls->lights(rand() % 5 != 0);
    }
}
