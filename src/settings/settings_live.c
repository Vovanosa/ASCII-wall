#define WIN32_LEAN_AND_MEAN
#include "settings_live.h"
#include "settings_appearance.h"

enum { SEARCH_POLL_MS = 150, STATUS_REFRESH_MS = 2000 };

BOOL settings_live_build(SettingsLivePage *page, HWND parent, HWND window, LiveWeatherConfig *config,
                         const WCHAR *ini, LiveCreateChild create_child) {
    const DWORD tab = WS_CHILD | WS_TABSTOP;
    const DWORD check = tab | BS_AUTOCHECKBOX;
    page->window = window;
    page->config = config;
    page->ini = ini;
    if (!create_child(parent, &page->master, 0, L"BUTTON", L"Use Live Conditions", check,
            190, 152, 300, 27, ID_LIVE_MASTER) ||
        !create_child(parent, &page->query_label, 0, L"STATIC", L"&City or postal code", WS_CHILD,
            190, 183, 270, 21, -1) ||
        !create_child(parent, &page->query, WS_EX_CLIENTEDGE, L"EDIT", L"", tab | ES_AUTOHSCROLL,
            190, 205, 244, 27, ID_LIVE_QUERY) ||
        !create_child(parent, &page->search, 0, L"BUTTON", L"Search", tab,
            442, 205, 78, 27, ID_LIVE_SEARCH) ||
        !create_child(parent, &page->results, WS_EX_CLIENTEDGE, L"LISTBOX", L"",
            tab | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 190, 240, 330, 88, ID_LIVE_RESULTS))
        return FALSE;
    SendMessageW(page->query, EM_SETLIMITTEXT, 119, 0);
    static const WCHAR *live_labels[] = {
        L"Follow weather", L"Follow season", L"Follow time of day", L"Follow cloud cover", L"Follow wind"
    };
    for (int i = 0; i < ARRAYSIZE(live_labels); i++)
        if (!create_child(parent, &page->follow[i], 0, L"BUTTON", live_labels[i], check,
                540, 181 + 29 * i, 214, 27, ID_LIVE_FOLLOW + i)) return FALSE;
    if (!create_child(parent, &page->status, 0, L"STATIC", L"", WS_CHILD | SS_NOPREFIX,
            190, 336, 564, 22, -1) ||
        !create_child(parent, &page->effects, 0, L"STATIC", L"", WS_CHILD,
            190, 361, 564, 22, -1) ||
        !create_child(parent, &page->credit, 0, L"STATIC", L"Weather by Open-Meteo. City data by GeoNames.", WS_CHILD,
            190, 386, 564, 22, -1)) return FALSE;
    return TRUE;
}

static void update_live_page(SettingsLivePage *page) {
    BOOL enabled = page->config->enabled;
    SendMessageW(page->master, BM_SETCHECK, enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(page->query_label, enabled);
    EnableWindow(page->query, enabled);
    EnableWindow(page->search, enabled && !page->worker);
    EnableWindow(page->results, enabled);
    for (int i = 0; i < ARRAYSIZE(page->follow); i++) {
        SendMessageW(page->follow[i], BM_SETCHECK, page->config->follow & (1U << i) ? BST_CHECKED : BST_UNCHECKED, 0);
        EnableWindow(page->follow[i], enabled);
    }
    WCHAR status[256], effects[192];
    live_conditions_status(page->ini, page->config, status, effects);
    settings_set_text(page->status, status);
    settings_set_text(page->effects, page->search_message ? page->search_message : effects);
}

void settings_live_show(SettingsLivePage *page, BOOL visible) {
    page->visible = visible;
    int cmd = visible ? SW_SHOW : SW_HIDE;
    HWND controls[] = {page->master, page->query_label, page->query, page->search,
                       page->results, page->status, page->effects, page->credit};
    for (int i = 0; i < ARRAYSIZE(controls); i++) ShowWindow(controls[i], cmd);
    for (int i = 0; i < ARRAYSIZE(page->follow); i++) ShowWindow(page->follow[i], cmd);
    if (visible) {
        update_live_page(page);
        SetTimer(page->window, LIVE_PAGE_TIMER, page->worker ? SEARCH_POLL_MS : STATUS_REFRESH_MS, NULL);
    } else if (!page->worker) {
        KillTimer(page->window, LIVE_PAGE_TIMER);
    }
}

void settings_live_search(SettingsLivePage *page) {
    if (!page->config->enabled || page->worker) return;
    WCHAR query[120];
    GetWindowTextW(page->query, query, ARRAYSIZE(query));
    if (wcslen(query) < 2) {
        page->search_message = L"Enter at least two characters.";
    } else {
        page->worker = live_city_search_start(query);
        page->search_message = page->worker ? L"Searching Open-Meteo\u2026" : L"City search unavailable. Try again.";
        if (page->worker) {
            page->count = 0;
            SendMessageW(page->results, LB_RESETCONTENT, 0, 0);
            SetTimer(page->window, LIVE_PAGE_TIMER, SEARCH_POLL_MS, NULL);
        }
    }
    update_live_page(page);
}

void settings_live_poll(SettingsLivePage *page) {
    if (live_city_search_poll(&page->worker, page->cities, &page->count)) {
        for (int i = 0; i < page->count; i++)
            SendMessageW(page->results, LB_ADDSTRING, 0, (LPARAM)page->cities[i].name);
        page->search_message = page->count < 0 ? L"City search unavailable. Try again."
            : page->count == 0 ? L"No cities found." : L"Select a city from the results.";
        if (page->visible)
            SetTimer(page->window, LIVE_PAGE_TIMER, STATUS_REFRESH_MS, NULL);
        else
            KillTimer(page->window, LIVE_PAGE_TIMER);
    }
    if (page->visible) update_live_page(page);
}

LiveCommand settings_live_command(SettingsLivePage *page, int id, int notification) {
    if (id == ID_LIVE_MASTER && notification == BN_CLICKED) {
        page->config->enabled = SendMessageW(page->master, BM_GETCHECK, 0, 0) == BST_CHECKED;
        if (!page->config->enabled) {
            live_city_search_cancel(&page->worker);
            page->search_message = NULL;
            SetTimer(page->window, LIVE_PAGE_TIMER, STATUS_REFRESH_MS, NULL);
        }
        update_live_page(page);
        return LIVE_CHANGED;
    }
    if (id == ID_LIVE_SEARCH && notification == BN_CLICKED) {
        settings_live_search(page);
        return LIVE_HANDLED;
    }
    if (id == ID_LIVE_RESULTS && notification == LBN_SELCHANGE && page->config->enabled) {
        LRESULT row = SendMessageW(page->results, LB_GETCURSEL, 0, 0);
        if (row >= 0 && row < page->count) {
            page->config->city = page->cities[row];
            page->search_message = NULL;
            update_live_page(page);
            return LIVE_CHANGED;
        }
        return LIVE_HANDLED;
    }
    if (id >= ID_LIVE_FOLLOW && id < ID_LIVE_FOLLOW + ARRAYSIZE(page->follow) &&
        notification == BN_CLICKED && page->config->enabled) {
        int index = id - ID_LIVE_FOLLOW;
        unsigned flag = 1U << index;
        if (SendMessageW(page->follow[index], BM_GETCHECK, 0, 0) == BST_CHECKED) page->config->follow |= flag;
        else page->config->follow &= ~flag;
        update_live_page(page);
        return LIVE_CHANGED;
    }
    return LIVE_UNHANDLED;
}

void settings_live_close(SettingsLivePage *page) {
    if (page->window) KillTimer(page->window, LIVE_PAGE_TIMER);
    live_city_search_cancel(&page->worker);
    *page = (SettingsLivePage){0};
}
