#ifndef ASCIIWALL_WEATHER_MAP_H
#define ASCIIWALL_WEATHER_MAP_H

#include <windows.h>
#include "weather_data.h"

enum { WEATHER_MAP_ZOOM_IN, WEATHER_MAP_ZOOM_OUT, WEATHER_MAP_RESET, WEATHER_MAP_REFRESH };
enum { WEATHER_MAP_WIDTH = 564 };
typedef struct {
    double longitude, latitude, zoom;
    WeatherLayer layer;
} WeatherCamera;

BOOL weather_map_open(HWND map, HWND status, HWND reading, const WCHAR *settings_ini, WeatherCamera camera);
BOOL weather_wallpaper_open(HWND map, const WCHAR *settings_ini, WeatherCamera camera, UINT dpi);
void weather_wallpaper_set_fps(HWND map, unsigned fps);
BOOL weather_map_camera(HWND map, WeatherCamera *camera);
WeatherCamera weather_camera_read(const WCHAR *ini, const WCHAR *section);
BOOL weather_camera_write(const WCHAR *ini, const WCHAR *section, WeatherCamera camera);
void weather_map_close(HWND map);
void weather_map_command(HWND map, int command);
void weather_map_search(HWND map, HWND edit);
void weather_map_set_layer(HWND map, WeatherLayer layer);

#endif
