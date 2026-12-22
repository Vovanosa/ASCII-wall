#ifndef ASCIIWALL_SETTINGS_RULES_H
#define ASCIIWALL_SETTINGS_RULES_H

#include "settings_data.h"

BOOL campfire_fire_active(const SettingsDraft *draft);
BOOL campfire_stars_available(const SettingsDraft *draft);
BOOL campfire_tree_lights_available(const SettingsDraft *draft);
BOOL campfire_tree_lights_enabled(const SettingsDraft *draft);

// Available settings participate in layout, search and presets even when disabled.
BOOL campfire_setting_available(const SettingsDraft *draft, int index);
BOOL campfire_setting_enabled(const SettingsDraft *draft, SettingsChoices choices, int index);

#endif
