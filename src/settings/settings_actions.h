#ifndef ASCIIWALL_SETTINGS_ACTIONS_H
#define ASCIIWALL_SETTINGS_ACTIONS_H

#include "settings_layout.h"
#include "settings_ui.h"

typedef struct {
    SettingsStartupFn set_startup;
    SettingsScreensaverFn set_screensaver;
    BOOL startup, screensaver;
} SettingsRegistration;

typedef struct {
    BOOL saved, startup_saved, screensaver_saved;
} SettingsSaveResult;

typedef struct {
    const WCHAR *error;
    BOOL refresh_options, enable_wallpaper, merge_scene;
} SettingsApplyResult;

unsigned actions_saved_wallpaper(const SettingsMonitors *m);
BOOL actions_playing(const SettingsMonitors *m, unsigned wallpaper);
// Exclude the current editor only when deciding whether to show Save all.
BOOL actions_pending(const SettingsMonitors *m, const SettingsLibrary *library,
                     BOOL exclude_campfire, BOOL exclude_catalog, BOOL registration_changed);
BOOL actions_need_alchemy(const SettingsMonitors *m);
SettingsSaveResult actions_save_all(const WCHAR *ini, SettingsMonitors *m, SettingsLibrary *library,
                                    SettingsRegistration *registration, BOOL startup, BOOL screensaver);
SettingsApplyResult actions_apply(const WCHAR *ini, SettingsMonitors *m, SettingsLibrary *library,
                                  SettingsDraft *scene, SettingsChoices choices, unsigned wallpaper,
                                  WallpaperAction action, BOOL mode_changed);
// Read back the selected profile after monitor rows have been refreshed.
SettingsChoices actions_merge_scene(const WCHAR *ini, SettingsMonitors *m, SettingsDraft *scene,
                                     SettingsChoices pending);

#endif
