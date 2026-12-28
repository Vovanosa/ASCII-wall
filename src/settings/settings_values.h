#ifndef ASCIIWALL_SETTINGS_VALUES_H
#define ASCIIWALL_SETTINGS_VALUES_H

#include "settings_data.h"

#define ID_TRACK_BASE 200
#define ID_VALUE_BASE 300

typedef struct {
    HWND label_hwnd, input_label, track, value_hwnd;
} SettingControl;

typedef struct {
    SettingsDraft *draft;
    SettingControl *controls;
    void (*commit)(int index);
    BOOL syncing;
    HWND editing;
} SettingsValues;

typedef BOOL (*ValueCreateChild)(HWND, HWND *, DWORD, const WCHAR *, const WCHAR *, DWORD,
                                 int, int, int, int, int);

BOOL settings_value_create(SettingsValues *values, HWND parent, int i, const WCHAR *label,
                           HWND previous, ValueCreateChild create_child);
void settings_value_sync(SettingsValues *values, int index);
void settings_value_set(SettingsValues *values, int index, double value);
void settings_values_normalize_trees(SettingsValues *values);
BOOL settings_value_commit(SettingsValues *values, int index);
int settings_value_scroll(SettingsValues *values, HWND track);
void settings_values_preview(const SettingsValues *values, HWND focus, SettingsDraft *draft);

#endif
