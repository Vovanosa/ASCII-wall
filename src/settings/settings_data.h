#ifndef ASCIIWALL_SETTINGS_DATA_H
#define ASCIIWALL_SETTINGS_DATA_H

#include <windows.h>
#include "../host/live_weather.h"
#include "../host/monitors.h"
#include "../discover/weather_map.h"
#include "../discover/discover.h"

enum {
    PAGE_PRESETS, PAGE_SCREEN, PAGE_SCREENSAVER, PAGE_LOOK, PAGE_LIVE, PAGE_SIZE, PAGE_SKY, PAGE_STARS, PAGE_WEATHER, PAGE_FIRE,
    PAGE_TREES, PAGE_GROUND, PAGE_INTERACTION, PAGE_MONITORS, PAGE_DISCOVER, PAGE_ABOUT, PAGE_COUNT
};

enum { SETTING_COUNT = 39 };
enum { SETTING_FPS, SETTING_FPS_BATTERY, SETTING_SEASON, SETTING_WEATHER };
enum { SEASON_WINTER, SEASON_SPRING, SEASON_SUMMER, SEASON_AUTUMN };
enum { WEATHER_SNOW, WEATHER_CLEAR, WEATHER_RAIN };
enum { TIME_NIGHT, TIME_DAY, TIME_SUNSET };

typedef struct {
    const WCHAR *key, *label, *section;
    int page, decimals;
    double min, max, step, def;
} SettingDefinition;

extern const SettingDefinition *const settings_definitions;
void settings_set_refresh_rate(int hz);
extern const WCHAR settings_automatic_updates_key[];

typedef struct {
    double draft, saved, saved_raw;
    BOOL reset_requested;
} SettingValue;

typedef struct {
    int size;
    BOOL lights, wallpaper, automatic_updates, mouse, permanent_trails;
} SettingsChoices;

typedef struct {
    SettingValue values[SETTING_COUNT];
    SettingsChoices saved_choices;
    LiveWeatherConfig live, saved_live;
} SettingsDraft;

typedef struct {
    MonitorProfile profile;
    SettingsDraft draft;
    SettingsChoices choices;
    BOOL enabled_changed, symbol_size_changed, wallpaper_changed, scene_changed;
    BOOL weather_view_changed;
    WeatherCamera weather_view;
    unsigned reassign, replace_profile;
} MonitorSettingsDraft;

typedef enum { WALLPAPER_SET, WALLPAPER_SAVE_TUNING, WALLPAPER_RESTORE } WallpaperAction;

// Assignment zero is the configured Lua path. Restore never includes its draft.
typedef struct {
    WallpaperAction action;
    unsigned wallpaper, expected_wallpaper;
    BOOL shared;
    const WCHAR *identity;
    const DesktopDisplays *displays;
    const SettingsDraft *scene;
    SettingsChoices choices;
    const DiscoverPreferenceDraft *preferences;
    const WeatherCamera *camera;
} WallpaperChange;

typedef enum { WALLPAPER_SAVED, WALLPAPER_STALE, WALLPAPER_WRITE_FAILED } WallpaperResult;
WallpaperResult settings_save_wallpaper(const WCHAR *ini, const WallpaperChange *change);

int setting_index(const WCHAR *key);
int settings_season_weather(int season, int weather);
double setting_snap(const SettingDefinition *definition, double value);
void setting_format(const SettingDefinition *definition, double value, WCHAR *out, size_t count);
SettingsChoices settings_read_draft(const WCHAR *ini, SettingsDraft *draft);
SettingsChoices settings_read_scene_draft(const WCHAR *ini, const WCHAR *profile, SettingsDraft *draft);
void settings_remember_draft(SettingsDraft *draft, SettingsChoices choices);
BOOL settings_draft_changed(const SettingsDraft *draft, SettingsChoices choices);
BOOL settings_scene_draft_changed(const SettingsDraft *draft, SettingsChoices choices);
BOOL settings_save_draft(const WCHAR *ini, const SettingsDraft *draft, SettingsChoices choices);
BOOL settings_save_monitor_drafts(const WCHAR *ini, const SettingsDraft *shared, SettingsChoices choices,
                                  const MonitorSettingsDraft *monitors, size_t count, int shared_mode,
                                  int shared_wallpaper, const WeatherCamera *shared_weather_view,
                                  const DiscoverDrafts *discover);
BOOL settings_file_directory(const WCHAR *file, WCHAR *directory);

#endif
