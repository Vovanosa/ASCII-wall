#ifndef ASCIIWALL_SETTINGS_UI_H
#define ASCIIWALL_SETTINGS_UI_H

#include <windows.h>

// Sent to the wallpaper host while Windows owns the move/resize message loop.
#define WM_SETTINGS_MOVING (WM_APP + 10)

typedef void (*SettingsReloadFn)(void);
typedef BOOL (*SettingsStartupQuery)(BOOL *enabled);
typedef BOOL (*SettingsStartupFn)(BOOL enabled);
typedef BOOL (*SettingsScreensaverFn)(BOOL enabled);
typedef BOOL (*SettingsScreensaverStartFn)(void);
struct LegacyVisualizer;
typedef struct {
    BOOL (*world_creating)(const WCHAR *display_identity);
    void (*apply_alchemy)(struct LegacyVisualizer *visualizer);
} SettingsDiscoverActions;

BOOL settings_ui_init(HINSTANCE instance);
HWND settings_ui_show(HWND owner, const WCHAR *ini, SettingsReloadFn reload,
                      SettingsStartupFn set_startup, SettingsStartupQuery query_startup,
                      SettingsScreensaverFn set_screensaver, BOOL screensaver_enabled,
                      SettingsScreensaverStartFn start_screensaver, const SettingsDiscoverActions *discover);
void settings_ui_open_screensaver(void);
BOOL settings_ui_defer_exit(void);
void settings_ui_close(void);
BOOL settings_ui_translate(MSG *message);

#endif
