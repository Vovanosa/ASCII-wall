#define WIN32_LEAN_AND_MEAN
#include "settings_search_ui.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

void search_ui_hide(SettingsSearchUI *search) {
    ShowWindow(search->previous, SW_HIDE);
    ShowWindow(search->next, SW_HIDE);
    ShowWindow(search->page_label, SW_HIDE);
    for (int i = 0; i < SEARCH_PAGE_SIZE; i++)
        ShowWindow(search->buttons[i], SW_HIDE);
}

void search_ui_clear(SettingsSearchUI *search) {
    search->clearing = TRUE;
    SetWindowTextW(search->edit, L"");
    search->clearing = FALSE;
}

static void render_search_page(SettingsSearchUI *search) {
    int page_count = (search->match_count + SEARCH_PAGE_SIZE - 1) / SEARCH_PAGE_SIZE;
    for (int row = 0; row < SEARCH_PAGE_SIZE; row++) {
        int match = search->page * SEARCH_PAGE_SIZE + row;
        if (match >= search->match_count) {
            ShowWindow(search->buttons[row], SW_HIDE);
            continue;
        }

        const SearchTarget *target = &search->targets[search->matches[match]];
        WCHAR display[256];
        if ((target->page == PAGE_DISCOVER && target->command_id < DISCOVER_CATALOG_SIZE) ||
            target->command_id == ID_SET_SCENE)
            swprintf(display, ARRAYSIZE(display), L"%ls  ·  Wallpapers", target->label);
        else swprintf(display, ARRAYSIZE(display), L"%ls  ·  %ls > %ls",
                      target->label, search->category(target->page), target->page_label);
        SetWindowTextW(search->buttons[row], display);
        ShowWindow(search->buttons[row], SW_SHOW);
    }

    BOOL has_results = search->match_count > 0;
    ShowWindow(search->previous, has_results ? SW_SHOW : SW_HIDE);
    ShowWindow(search->next, has_results ? SW_SHOW : SW_HIDE);
    ShowWindow(search->page_label, has_results ? SW_SHOW : SW_HIDE);
    if (has_results) {
        WCHAR page_text[32];
        swprintf(page_text, ARRAYSIZE(page_text), L"Page %d of %d",
                 search->page + 1, page_count);
        SetWindowTextW(search->page_label, page_text);
        EnableWindow(search->previous, search->page > 0);
        EnableWindow(search->next, search->page + 1 < page_count);
        SetWindowTextW(search->hint, L"Select a result to open its setting.");
    }
}

void search_ui_update(SettingsSearchUI *search, BOOL (*available_setting)(int)) {
    if (!search->edit) return;
    WCHAR query[128];
    GetWindowTextW(search->edit, query, ARRAYSIZE(query));
    search->match_count = settings_search(search->targets, search->target_count, query, search->matches);
    int available = 0;
    for (int i = 0; i < search->match_count; i++) {
        int match = search->matches[i];
        int index = search->targets[match].control_index;
        if (index < 0 || available_setting(index)) search->matches[available++] = match;
    }
    // A title query opens the editor before listing its matching controls.
    for (int i = 1; i < available; i++) {
        int match = search->matches[i];
        const SearchTarget *result = &search->targets[match];
        if (result->page != PAGE_DISCOVER || result->command_id >= DISCOVER_CATALOG_SIZE) continue;
        if (_wcsnicmp(result->label,query,wcslen(query))) continue;
        memmove(search->matches+1, search->matches, i*sizeof *search->matches);
        search->matches[0] = match;
        break;
    }
    // Put an exact title ahead of settings that also match the category.
    for (int i = 1; i < available; i++) {
        int match = search->matches[i];
        if (_wcsicmp(query, search->targets[match].label)) continue;
        memmove(search->matches+1, search->matches, i*sizeof *search->matches);
        search->matches[0] = match;
        break;
    }
    search->match_count = available;
    search->page = 0;

    render_search_page(search);
    if (!query[0])
        SetWindowTextW(search->hint, L"Type a setting name or keyword to see matching settings.");
    else if (search->match_count == 0)
        SetWindowTextW(search->hint, L"No settings match. Try another word.");
}

void search_ui_turn_page(SettingsSearchUI *search, int delta) {
    int page = search->page + delta;
    if (page < 0 || page * SEARCH_PAGE_SIZE >= search->match_count) return;
    search->page = page;
    render_search_page(search);
}

const SearchTarget *search_ui_select(SettingsSearchUI *search, int row, int scroll) {
    if (row < 0 || row >= SEARCH_PAGE_SIZE) return NULL;
    int match = search->page * SEARCH_PAGE_SIZE + row;
    if (match >= search->match_count) return NULL;
    GetWindowTextW(search->edit, search->saved_query, ARRAYSIZE(search->saved_query));
    search->saved_scroll = scroll;
    search->saved_page = search->page;
    search->saved_row = row;
    return &search->targets[search->matches[match]];
}

void search_ui_restore(SettingsSearchUI *search, void (*scroll_to)(int)) {
    SetWindowTextW(search->edit, search->saved_query);
    if (search->match_count) {
        search->page = min(search->saved_page, (search->match_count-1)/SEARCH_PAGE_SIZE);
        render_search_page(search);
        scroll_to(search->saved_scroll);
        int last = search->match_count-1-search->page*SEARCH_PAGE_SIZE;
        SetFocus(search->buttons[min(last, search->saved_row)]);
    } else SetFocus(search->edit);
}
