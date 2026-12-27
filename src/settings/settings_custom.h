#ifndef ASCIIWALL_SETTINGS_CUSTOM_H
#define ASCIIWALL_SETTINGS_CUSTOM_H

#include "settings_preset.h"

typedef struct {
    HWND owner, list, load;
    const WCHAR *ini;
    const SettingsDraft *draft;
    const WCHAR *const *pages;
} SettingsCustomPresets;

#define WM_PRESET_READY (WM_APP + 16)

typedef enum { PRESET_LIST, PRESET_READ, PRESET_WRITE } PresetOperation;
typedef struct PresetJob {
    LONG references, done;
    HWND notify;
    PresetOperation operation;
    WCHAR path[MAX_PATH];
    WCHAR (*names)[MAX_PATH];
    size_t count;
    SettingsDraft draft;
    SettingsChoices choices;
    PresetDraft result;
    BOOL success;
} PresetJob;

BOOL settings_custom_choose(SettingsCustomPresets ui, BOOL save, BOOL browse, WCHAR *path);
BOOL settings_custom_confirm(SettingsCustomPresets ui, PresetDraft draft);
void settings_custom_list(SettingsCustomPresets ui, const PresetJob *job);
DWORD WINAPI settings_custom_worker(void *context);
void settings_custom_release(PresetJob *job);

#endif
