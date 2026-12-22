#include "settings_navigation.h"
#include "settings_rules.h"

const WCHAR *navigation_pages[PAGE_COUNT] = {
    L"Presets", L"Screen", L"Screensaver", L"Season and Weather", L"Live Conditions", L"Size", L"Sky", L"Stars", L"Precipitation", L"Fire",
    L"Trees and Lights", L"Ground and Effects", L"Interaction", L"Displays", L"Wallpapers", L"About"
};
const WCHAR *navigation_categories[CATEGORY_COUNT] = {
    L"Wallpapers", L"Displays", L"Settings", L"Campfire", L"Campfire"
};
const int navigation_tabs[] = { PAGE_SCREEN, PAGE_SCREENSAVER, PAGE_ABOUT };

int navigation_category(int page) {
    if (page == PAGE_PRESETS) return CATEGORY_PRESETS;
    if (page == PAGE_MONITORS) return CATEGORY_MONITORS;
    if (page == PAGE_DISCOVER) return CATEGORY_DISCOVER;
    if (page == PAGE_SCREEN || page == PAGE_SCREENSAVER || page == PAGE_ABOUT) return CATEGORY_GENERAL;
    return CATEGORY_SCENE;
}

int navigation_active(const SettingsNavigation *nav) {
    return nav->category == CATEGORY_PRESETS || nav->category == CATEGORY_SCENE
        ? CATEGORY_DISCOVER : nav->category;
}

BOOL navigation_create_rail(SettingsNavigation *nav, HWND h, NavigationCreateChild create_child) {
    const DWORD visible = WS_CHILD | WS_VISIBLE;
    const DWORD tab = WS_CHILD | WS_TABSTOP;
    for (int i = 0; i < NAV_COUNT; i++)
        if (!create_child(h, &nav->rail[i], 0, L"BUTTON", navigation_categories[i],
                visible | WS_TABSTOP | BS_OWNERDRAW, 12, 80 + i * 44, 142, 38, ID_NAV_BASE + i))
            return FALSE;

    if (!create_child(h, &nav->menu, 0, L"BUTTON", L"Menu", tab, 0,0,0,0, ID_MENU)) return FALSE;
    return TRUE;
}

BOOL navigation_create_tabs(SettingsNavigation *nav, HWND h, NavigationCreateChild create_child) {
    const DWORD tab = WS_CHILD | WS_TABSTOP;
    for (int i = 0; i < ARRAYSIZE(nav->tabs); i++)
        if (!create_child(h, &nav->tabs[i], 0, L"BUTTON", navigation_pages[navigation_tabs[i]],
                          tab | BS_OWNERDRAW, 0,0,0,0, ID_GENERAL_TAB+i)) return FALSE;
    return TRUE;
}

int navigation_destination(int page, BOOL displays, const SettingsDraft *draft) {
    if (page == PAGE_MONITORS && !displays) return PAGE_SCREEN;
    if (page == PAGE_STARS && !campfire_stars_available(draft)) return PAGE_SKY;
    return page;
}

void navigation_select(SettingsNavigation *nav, int page, const SettingsDraft *draft,
                       const WCHAR *(*label)(int), BOOL refresh) {
    int category = page < 0 ? CATEGORY_SEARCH : navigation_category(page);
    if (page >= 0) {
        // Store page IDs with the labels so conditional rows cannot shift a destination.
        if (refresh || nav->category != category) {
            SendMessageW(nav->list, CB_RESETCONTENT, 0, 0);
            for (int i = 0; i < PAGE_COUNT; i++) {
                if (navigation_category(i) != category || navigation_destination(i, TRUE, draft) != i) continue;
                LRESULT row = SendMessageW(nav->list, CB_ADDSTRING, 0, (LPARAM)label(i));
                if (row >= 0) SendMessageW(nav->list, CB_SETITEMDATA, row, i);
            }
        }
        int count = (int)SendMessageW(nav->list, CB_GETCOUNT, 0, 0);
        for (int i = 0; i < count; i++) {
            if (SendMessageW(nav->list, CB_GETITEMDATA, i, 0) == page) {
                SendMessageW(nav->list, CB_SETCURSEL, i, 0);
                break;
            }
        }
        nav->page = page;
    }
    nav->category = category;
    ShowWindow(nav->list, category == CATEGORY_SCENE ? SW_SHOW : SW_HIDE);
    for (int i = 0; i < ARRAYSIZE(nav->tabs); i++)
        ShowWindow(nav->tabs[i], category == CATEGORY_GENERAL ? SW_SHOW : SW_HIDE);
    for (int i = 0; i < NAV_COUNT; i++) InvalidateRect(nav->rail[i], NULL, TRUE);
}

HMENU navigation_create_menu(const SettingsNavigation *nav) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return NULL;
    for (int i = 0; i < NAV_COUNT; i++) {
        UINT flags = (i == navigation_active(nav) ? MF_CHECKED : 0) | (IsWindowEnabled(nav->rail[i]) ? 0 : MF_GRAYED);
        AppendMenuW(menu, flags, ID_NAV_BASE+i, navigation_categories[i]);
    }
    return menu;
}

static int menu_command(const SettingsNavigation *nav, HWND window) {
    HMENU menu = navigation_create_menu(nav);
    if (!menu) return 0;
    RECT r;
    GetWindowRect(nav->menu, &r);
    int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                 r.left, r.bottom, 0, window, NULL);
    DestroyMenu(menu);
    return command;
}

BOOL navigation_command(SettingsNavigation *nav, HWND window, int id, int notification,
                        int *destination) {
    *destination = -1;
    if (id == ID_SUBTAB && notification == CBN_SELCHANGE) {
        LRESULT row = SendMessageW(nav->list, CB_GETCURSEL, 0, 0);
        if (row != CB_ERR) {
            int page = (int)SendMessageW(nav->list, CB_GETITEMDATA, row, 0);
            if (page != nav->page) *destination = page;
        }
        return TRUE;
    }
    if (notification != BN_CLICKED) return FALSE;
    if (id == ID_MENU) {
        int command = menu_command(nav, window);
        if (command) SendMessageW(window, WM_COMMAND, command, 0);
        return TRUE;
    }
    if (id >= ID_GENERAL_TAB && id < ID_GENERAL_TAB + ARRAYSIZE(nav->tabs)) {
        *destination = navigation_tabs[id - ID_GENERAL_TAB];
        return TRUE;
    }
    if (id < ID_NAV_BASE || id >= ID_NAV_BASE + NAV_COUNT) return FALSE;
    int category = id - ID_NAV_BASE;
    if (IsWindowEnabled(nav->rail[category]) && (category != nav->category || category == CATEGORY_DISCOVER)) {
        static const int first[NAV_COUNT] = { PAGE_DISCOVER, PAGE_MONITORS, PAGE_SCREEN };
        *destination = first[category];
    }
    return TRUE;
}
