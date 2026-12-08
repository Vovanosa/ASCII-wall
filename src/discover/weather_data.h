#ifndef ASCIIWALL_WEATHER_DATA_H
#define ASCIIWALL_WEATHER_DATA_H

#include <windows.h>
#include <stdint.h>

enum { WEATHER_LONGITUDES = 360, WEATHER_LATITUDES = 181 };
enum { WEATHER_STATION_LIMIT = 8192, WEATHER_STATION_REFRESH_MINUTES = 30 };

typedef enum {
    /* Preserve saved map layers. Temperature + wind replaces the former gust layer. */
    WEATHER_TEMPERATURE, WEATHER_WIND_SPEED, WEATHER_TEMPERATURE_WIND, WEATHER_LAYER_COUNT
} WeatherLayer;

enum { WEATHER_GRID_COUNT = WEATHER_WIND_SPEED + 1 };

typedef struct {
    uint64_t valid_time;
    /* Hundredths of a degree Celsius or km/h, from 90 N to 90 S and 0 E to 359 E. */
    int16_t values[WEATHER_LATITUDES][WEATHER_LONGITUDES];
} WeatherGrid;

typedef struct {
    uint64_t valid_time;
    /* Direction toward which the wind blows, clockwise from north. 255 denotes calm. */
    uint8_t bearing[WEATHER_LATITUDES][WEATHER_LONGITUDES];
} WeatherDirections;

typedef struct {
    uint32_t observed_minute;
    int16_t latitude, longitude, temperature, wind_speed, reserved, wind_from; /* Keep the METAR cache layout. */
} WeatherStation;

typedef struct {
    uint64_t checked_time;
    unsigned count;
    WeatherStation stations[WEATHER_STATION_LIMIT];
} WeatherObservations;

uint64_t weather_now(void);
uint64_t weather_grid_target_time(uint64_t now);
void weather_layers_refresh(WeatherGrid *layers[WEATHER_GRID_COUNT], WeatherDirections *directions);
BOOL weather_grid_read(WeatherGrid *grid, const WCHAR *directory, WeatherLayer layer);
void weather_grid_save(const WeatherGrid *grid, const WCHAR *directory, WeatherLayer layer);
BOOL weather_directions_read(WeatherDirections *directions, const WCHAR *directory);
void weather_directions_save(const WeatherDirections *directions, const WCHAR *directory);
BOOL weather_observations_refresh(WeatherObservations *observations);
BOOL weather_observations_read(WeatherObservations *observations, const WCHAR *directory);
void weather_observations_save(const WeatherObservations *observations, const WCHAR *directory);
BOOL weather_station_temperature(const WeatherObservations *observations, uint64_t now,
                                 double longitude, double latitude, double *temperature);
BOOL weather_station_value(const WeatherObservations *observations, uint64_t now, WeatherLayer layer,
                           double longitude, double latitude, double *value, int *bearing);

#endif
