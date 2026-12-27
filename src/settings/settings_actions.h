#ifndef ASCIIWALL_SETTINGS_ACTIONS_H
#define ASCIIWALL_SETTINGS_ACTIONS_H

#include "settings_layout.h"
#include "settings_ui.h"

typedef struct {
    SettingsStartupFn set_startup;
    SettingsScreensaverFn set_screensaver;
    BOOL startup, screensaver;
} SettingsRegistration;

// No controls or live drafts are borrowed by the writer. Each snapshot owns its
// monitor rows and the validated display list until the UI accepts the result.
typedef struct {
    WCHAR ini[MAX_PATH];
    SettingsMonitors monitors;
    DiscoverDrafts drafts;
    WeatherCamera camera;
    BOOL all, startup, screensaver, new_world;
    unsigned wallpaper;
    WallpaperAction action;
    DesktopDisplays displays;
    const WCHAR *error;
} SettingsWrite;
unsigned actions_saved_wallpaper(const SettingsMonitors *m);
BOOL actions_playing(const SettingsMonitors *m, unsigned wallpaper);
// Exclude the current editor only when deciding whether to show Save all.
BOOL actions_pending(const SettingsMonitors *m, const SettingsLibrary *library,
                     BOOL exclude_campfire, BOOL exclude_catalog, BOOL registration_changed);
BOOL actions_need_alchemy(const SettingsMonitors *m);
BOOL actions_snapshot(SettingsWrite *write, const WCHAR *ini, const SettingsMonitors *m,
                      const SettingsLibrary *library);
void actions_write(SettingsWrite *write);
void actions_accept(const SettingsWrite *write, SettingsMonitors *m, DiscoverDrafts *drafts);
#endif
