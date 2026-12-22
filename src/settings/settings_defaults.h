#ifndef ASCIIWALL_SETTINGS_DEFAULTS_H
#define ASCIIWALL_SETTINGS_DEFAULTS_H

#include "settings_builtin.h"

void defaults_size_profile(const BuiltinControls *controls, int size, int season);
void defaults_reset_section(const BuiltinControls *controls, int page, int season);
void defaults_randomize(const BuiltinControls *controls, const SettingsDraft *draft);

#endif
