#ifndef ASCIIWALL_SETTINGS_NAVIGATION_H
#define ASCIIWALL_SETTINGS_NAVIGATION_H

#include "settings_data.h"

#define ID_NAV_BASE 160
#define ID_SUBTAB 113
#define ID_MENU 186
#define ID_GENERAL_TAB 187

enum { CATEGORY_DISCOVER, CATEGORY_MONITORS, CATEGORY_GENERAL, NAV_COUNT,
       CATEGORY_PRESETS = NAV_COUNT, CATEGORY_SCENE, CATEGORY_COUNT, CATEGORY_SEARCH = CATEGORY_COUNT };

typedef struct {
    HWND rail[NAV_COUNT], menu, tabs[3], list;
    int page, category;
} SettingsNavigation;

typedef BOOL (*NavigationCreateChild)(HWND, HWND *, DWORD, const WCHAR *, const WCHAR *, DWORD,
                                      int, int, int, int, int);
extern const WCHAR *navigation_pages[PAGE_COUNT];
extern const WCHAR *navigation_categories[CATEGORY_COUNT];
extern const int navigation_tabs[3];

BOOL navigation_create_rail(SettingsNavigation *nav, HWND h, NavigationCreateChild create_child);
BOOL navigation_create_tabs(SettingsNavigation *nav, HWND h, NavigationCreateChild create_child);
int navigation_category(int page);
int navigation_active(const SettingsNavigation *nav);
int navigation_destination(int page, BOOL displays, const SettingsDraft *draft);
void navigation_select(SettingsNavigation *nav, int page, const SettingsDraft *draft,
                       const WCHAR *(*label)(int), BOOL refresh);
HMENU navigation_create_menu(const SettingsNavigation *nav);
BOOL navigation_command(SettingsNavigation *nav, HWND window, int id, int notification,
                        int *destination);

#endif
