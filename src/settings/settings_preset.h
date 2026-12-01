#ifndef ASCIIWALL_SETTINGS_PRESET_H
#define ASCIIWALL_SETTINGS_PRESET_H

#include "settings_data.h"

typedef struct {
    double values[SETTING_COUNT];
    BOOL has_value[SETTING_COUNT];
    int version, size, lights, permanent;
    unsigned pages;
} PresetDraft;

BOOL settings_preset_read(const WCHAR *path, PresetDraft *draft);
BOOL settings_preset_write(const WCHAR *path, const SettingsDraft *draft, SettingsChoices choices);

#endif
