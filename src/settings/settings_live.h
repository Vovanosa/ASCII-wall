#ifndef ASCIIWALL_SETTINGS_LIVE_H
#define ASCIIWALL_SETTINGS_LIVE_H

#include "live_weather_page.h"

#define ID_LIVE_MASTER 130
#define ID_LIVE_QUERY 131
#define ID_LIVE_SEARCH 132
#define ID_LIVE_RESULTS 133
#define ID_LIVE_FOLLOW 134
#define LIVE_PAGE_TIMER 2

typedef struct {
    HWND window;
    LiveWeatherConfig *config;
    const WCHAR *ini;
    BOOL visible;
    HWND master, query_label, query, search, results, status, effects, credit, follow[5];
    LiveCitySearch *worker;
    LiveCity cities[LIVE_CITY_LIMIT];
    int count;
    const WCHAR *search_message;
} SettingsLivePage;

typedef BOOL (*LiveCreateChild)(HWND, HWND *, DWORD, const WCHAR *, const WCHAR *, DWORD,
                                int, int, int, int, int);
typedef enum { LIVE_UNHANDLED, LIVE_HANDLED, LIVE_CHANGED } LiveCommand;

BOOL settings_live_build(SettingsLivePage *page, HWND parent, HWND window, LiveWeatherConfig *config,
                         const WCHAR *ini, LiveCreateChild create_child);
void settings_live_show(SettingsLivePage *page, BOOL visible);
void settings_live_search(SettingsLivePage *page);
void settings_live_poll(SettingsLivePage *page);
LiveCommand settings_live_command(SettingsLivePage *page, int id, int notification);
void settings_live_close(SettingsLivePage *page);

#endif
