#ifndef ASCIIWALL_SETTINGS_MONITORS_H
#define ASCIIWALL_SETTINGS_MONITORS_H

#include "settings_data.h"
#include <oleacc.h>

#define MONITOR_ROWS 4
#define MONITOR_REFRESH_TIMER 3
#define MONITOR_IDENTIFY_TIMER 4

typedef struct {
    DesktopDisplay display;
    MonitorSettingsDraft edit;
    BOOL connected, initialized, saved_enabled;
    WeatherCamera map_view;
    int saved_symbol_size;
    unsigned saved_wallpaper;
} MonitorRow;

typedef struct {
    MonitorRow *rows;
    size_t count, active_count, selected, editing, page;
    SettingsDraft shared;
    SettingsChoices shared_choices;
    BOOL share, saved_share, available, choosing_assignment, target_lost, custom_scene;
    HWND share_button, previous, next, page_label, reassign, identify;
    HWND wallpaper_label, wallpaper;
    HWND tooltip, single_size_label, single_size;
    unsigned shared_wallpaper, saved_shared_wallpaper;
    HWND *identifiers;
    size_t identifier_count;
    HWND label[MONITOR_ROWS], enable[MONITOR_ROWS], current[MONITOR_ROWS];
    HWND symbol_label[MONITOR_ROWS], symbol_size[MONITOR_ROWS];
    IAccPropServices *accessibility;
    BOOL initialized_com;
} SettingsMonitors;

// Keep the active editor before switching targets. Refresh does this itself
// after successfully reading the displays and allocating replacement rows.
BOOL monitor_individual_changed(const MonitorRow *row);
void monitors_keep(SettingsMonitors *m, const SettingsDraft *draft, SettingsChoices choices);
SettingsChoices monitors_activate(SettingsMonitors *m, const WCHAR *ini, SettingsDraft *draft);
// Consumes both lists from the same refresh.
BOOL monitors_refresh(SettingsMonitors *m, MonitorProfiles profiles, DesktopDisplays displays, BOOL preserve,
                      const SettingsDraft *draft, SettingsChoices choices);
BOOL monitor_drafts_changed(const SettingsMonitors *m, BOOL exclude_campfire);
void monitors_release_accessibility(SettingsMonitors *m);
void monitors_hide_identifiers(SettingsMonitors *m, HWND window);
void monitors_identify(SettingsMonitors *m, HWND window, HINSTANCE instance, UINT dpi, HFONT font);
void monitors_show(SettingsMonitors *m, BOOL visible, const WCHAR *regular_title);
BOOL monitors_set_wallpaper(SettingsMonitors *m, unsigned wallpaper);
BOOL monitors_set_symbol_size(SettingsMonitors *m, size_t index, HWND control);
BOOL monitors_reassign(SettingsMonitors *m, HWND window);
BOOL monitors_add_symbol_sizes(HWND choice);

#endif
