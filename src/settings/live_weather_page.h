#ifndef ASCIIWALL_LIVE_WEATHER_PAGE_H
#define ASCIIWALL_LIVE_WEATHER_PAGE_H

#include "../host/live_weather.h"

typedef struct LiveCitySearch LiveCitySearch;

LiveCitySearch *live_city_search_start(const WCHAR *query);
BOOL live_city_search_poll(LiveCitySearch **search, LiveCity results[LIVE_CITY_LIMIT], int *count);
void live_city_search_cancel(LiveCitySearch **search);
void live_conditions_status(const WCHAR *ini, const LiveWeatherConfig *config,
                            WCHAR status[256], WCHAR effects[192]);

#endif
