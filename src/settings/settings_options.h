#ifndef ASCIIWALL_SETTINGS_OPTIONS_H
#define ASCIIWALL_SETTINGS_OPTIONS_H

#include "settings_layout.h"

#define ID_DISCOVER_OPTION 582

typedef BOOL (*OptionCreateChild)(HWND, HWND *, DWORD, const WCHAR *, const WCHAR *, DWORD,
                                  int, int, int, int, int);
typedef void (*OptionChange)(size_t index, int value);

BOOL settings_options_build(SettingsLibrary *library, HWND h, OptionCreateChild create_child);
void settings_options_configure(SettingsLibrary *library, const WCHAR *ini);
void settings_options_show(const SettingsLibrary *library, BOOL detail);
HWND settings_option_control(const SettingsLibrary *library, size_t index);
BOOL settings_option_set(SettingsLibrary *library, size_t index, int value, BOOL *refresh);
BOOL settings_option_command(const SettingsLibrary *library, int id, int notification, HWND source, OptionChange change);
BOOL settings_option_scroll(const SettingsLibrary *library, HWND source, int code, OptionChange change);

#endif
