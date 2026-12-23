#ifndef ASCIIWALL_MONITORS_H
#define ASCIIWALL_MONITORS_H

#include <windows.h>

enum { DISPLAY_ID_LENGTH = 1024, MONITOR_SECTION_LENGTH = 32 };
enum { DEFAULT_FPS = 30, FALLBACK_REFRESH_HZ = 60 };
int primary_refresh_hz(void);

enum { MIN_SYMBOL_SIZE = 8, MAX_SYMBOL_SIZE = 32 };

typedef struct {
    HMONITOR handle;
    RECT bounds, work;
    BOOL primary;
    UINT outputs;
    WCHAR device[CCHDEVICENAME];
    WCHAR name[128];
    WCHAR identity[DISPLAY_ID_LENGTH];
    WCHAR preferred_target[128];
} DesktopDisplay;

typedef struct {
    DesktopDisplay *items;
    size_t count;
} DesktopDisplays;

typedef struct {
    unsigned number;
    int enabled; /* -1 inherits the primary display default. */
    int symbol_size; /* 0 uses the scene font size. */
    unsigned wallpaper_scene; /* 0 uses the regular scene. */
    WCHAR name[128];
    WCHAR identity[DISPLAY_ID_LENGTH];
} MonitorProfile;

typedef struct {
    MonitorProfile *items;
    size_t count;
    BOOL shared;
    unsigned wallpaper_scene;
} MonitorProfiles;

BOOL desktop_displays_read(DesktopDisplays *displays);
void desktop_displays_free(DesktopDisplays *displays);
BOOL monitor_profiles_read(const WCHAR *ini, MonitorProfiles *profiles);
void monitor_profiles_free(MonitorProfiles *profiles);
const MonitorProfile *monitor_profile_find(const MonitorProfiles *profiles, const WCHAR *identity);
BOOL monitor_profile_enabled(const MonitorProfile *profile, const DesktopDisplay *display);
BOOL monitor_display_enabled(const MonitorProfiles *profiles, const DesktopDisplay *display);
BOOL monitor_profile_is_current(const MonitorProfile *profile);
void monitor_profile_section(unsigned number, WCHAR section[MONITOR_SECTION_LENGTH], BOOL scene);
BOOL monitor_profile_write(const WCHAR *ini, const MonitorProfile *profile);

#endif
