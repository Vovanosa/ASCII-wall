#define WIN32_LEAN_AND_MEAN
#include "live_weather_page.h"
#include "settings_data.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

struct LiveCitySearch {
    volatile LONG references;
    HANDLE worker;
    WCHAR query[120];
    LiveCity cities[LIVE_CITY_LIMIT];
    int count;
};

static void release_search(LiveCitySearch *search) {
    if (InterlockedDecrement(&search->references) == 0) free(search);
}

static DWORD WINAPI search_worker(void *arg) {
    LiveCitySearch *search = arg;
    search->count = live_city_search(search->query, search->cities);
    release_search(search);
    return 0;
}

LiveCitySearch *live_city_search_start(const WCHAR *query) {
    if (wcslen(query) < 2 || wcslen(query) >= 120) return NULL;
    LiveCitySearch *search = calloc(1, sizeof *search);
    if (!search) return NULL;
    wcscpy(search->query, query);
    search->references = 2;
    search->worker = CreateThread(NULL, 0, search_worker, search, 0, NULL);
    if (!search->worker) { free(search); return NULL; }
    return search;
}

void live_city_search_cancel(LiveCitySearch **search) {
    if (!*search) return;
    CloseHandle((*search)->worker);
    release_search(*search);
    *search = NULL;
}

BOOL live_city_search_poll(LiveCitySearch **search, LiveCity results[LIVE_CITY_LIMIT], int *count) {
    if (!*search || WaitForSingleObject((*search)->worker, 0) != WAIT_OBJECT_0) return FALSE;
    *count = (*search)->count;
    memcpy(results, (*search)->cities, sizeof (*search)->cities);
    live_city_search_cancel(search);
    return TRUE;
}

void live_conditions_status(const WCHAR *ini, const LiveWeatherConfig *config,
                            WCHAR status[256], WCHAR effects[192]) {
    LiveWeatherSnapshot snapshot = {0};
    int64_t now = time(NULL);
    if (config->city.id) {
        int64_t age = live_weather_active(config) &&
            live_weather_read_cache(ini, config->city.id, &snapshot) ? now - snapshot.fetched : -1;
        if (age >= 0 && age < 21600)
            swprintf(status, 256, age < 1200 ? L"%ls · Updated %d min ago" : L"%ls · Cached %d min ago",
                     config->city.name, (int)(age / 60));
        else
            wcscpy(status, config->city.name);
    } else {
        wcscpy(status, L"No city selected.");
    }

    LiveSceneValues live = live_weather_resolve(config, &snapshot, now);
    if (!live.follow) {
        wcscpy(effects, live_weather_active(config) ? L"Waiting for weather data." : L"");
        return;
    }
    static const WCHAR *seasons[] = {L"Winter", L"Spring", L"Summer", L"Autumn"};
    static const WCHAR *lighting[] = {L"Night", L"Day", L"Sunset"};
    WCHAR clouds[28] = L"", wind[30] = L"";
    if (live.follow & LIVE_CLOUDS)
        swprintf(clouds, ARRAYSIZE(clouds), L"   Clouds %d%%", (int)(live.cloud_coverage * 100 + 0.5));
    if (live.follow & LIVE_WIND)
        swprintf(wind, ARRAYSIZE(wind), L"   Wind %+.0f", live.wind);
    swprintf(effects, 192, L"Live data: %ls  %ls  %ls%ls%ls",
             live.follow & LIVE_SEASON ? seasons[live.season] : L"",
             live.follow & LIVE_TIME ? lighting[live.time_of_day] : L"",
             live.follow & LIVE_WEATHER ? (live.weather == WEATHER_CLEAR ? L"Dry" : L"Precipitation") : L"", clouds, wind);
}
