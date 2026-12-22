#ifndef ASCIIWALL_SETTINGS_PRESET_H
#define ASCIIWALL_SETTINGS_PRESET_H

#include "settings_data.h"

enum { PRESET_CLASSIC, PRESET_QUIET_NIGHT, PRESET_SNOWSTORM, PRESET_WINTER_SUNSET,
       PRESET_SPRING_SHOWER, PRESET_SPRING_AFTERNOON, PRESET_SUMMER_DAY, PRESET_SUMMER_RAIN,
       PRESET_AUTUMN_GLOW, PRESET_AUTUMN_DRIZZLE, PRESET_COUNT };
typedef struct {
    double values[SETTING_COUNT];
    BOOL has_value[SETTING_COUNT];
    int version, size, lights, permanent;
    unsigned pages;
} PresetDraft;

BOOL settings_preset_read(const WCHAR *path, PresetDraft *draft);
BOOL settings_preset_write(const WCHAR *path, const SettingsDraft *draft, SettingsChoices choices);

#endif
