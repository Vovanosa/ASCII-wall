#ifndef ASCIIWALL_LIVE_WEATHER_H
#define ASCIIWALL_LIVE_WEATHER_H

#include <windows.h>
#include <stdint.h>

enum {
    LIVE_WEATHER = 1, LIVE_SEASON = 2, LIVE_TIME = 4,
    LIVE_CLOUDS = 8, LIVE_WIND = 16, LIVE_ALL = 31,
    LIVE_CITY_LIMIT = 8
};

typedef struct {
    int id;
    double latitude, longitude;
    WCHAR name[160];
    WCHAR timezone[64];
} LiveCity;

typedef struct {
    BOOL enabled;
    unsigned follow;
    LiveCity city;
} LiveWeatherConfig;

static inline BOOL live_weather_active(const LiveWeatherConfig *config) {
    return config->enabled && config->follow && config->city.id > 0;
}

typedef struct {
    int city_id, utc_offset;
    int64_t fetched, sunrise[2], sunset[2];
    int code, is_day;
    double precipitation, cloud_cover, wind_speed, wind_direction;
} LiveWeatherSnapshot;

typedef struct {
    unsigned follow;
    int season, weather, time_of_day;
    double density, cloud_coverage, wind;
} LiveSceneValues;

int live_city_search(const WCHAR *query, LiveCity results[LIVE_CITY_LIMIT]);
BOOL live_weather_fetch(const LiveCity *city, LiveWeatherSnapshot *snapshot);
LiveWeatherConfig live_weather_read(const WCHAR *ini);
LiveWeatherConfig live_weather_scene_config(const WCHAR *ini, const WCHAR *profile,
                                           LiveWeatherConfig shared);
BOOL live_weather_write(const WCHAR *ini, const LiveWeatherConfig *config);
BOOL live_weather_same(const LiveWeatherConfig *a, const LiveWeatherConfig *b);
BOOL live_weather_read_cache(const WCHAR *ini, int city_id, LiveWeatherSnapshot *snapshot);
BOOL live_weather_publish_cache(const WCHAR *ini, const LiveWeatherSnapshot *snapshot,
                                volatile LONG *revision, LONG expected);
BOOL live_weather_write_cache(const WCHAR *ini, const LiveWeatherSnapshot *snapshot);
LiveSceneValues live_weather_resolve(const LiveWeatherConfig *config,
                                     const LiveWeatherSnapshot *snapshot, int64_t now);

#endif
