#ifndef ASCIIWALL_SETTINGS_CUSTOM_H
#define ASCIIWALL_SETTINGS_CUSTOM_H

#include "settings_preset.h"

typedef struct {
    HWND owner, list, load;
    const WCHAR *ini;
    const SettingsDraft *draft;
    const WCHAR *const *pages;
} SettingsCustomPresets;

void settings_custom_reload(SettingsCustomPresets ui);
BOOL settings_custom_save(SettingsCustomPresets ui, SettingsChoices choices);
BOOL settings_custom_open(SettingsCustomPresets ui, BOOL browse, PresetDraft *result);

#endif
