#ifndef ASCIIWALL_SETTINGS_SEARCH_UI_H
#define ASCIIWALL_SETTINGS_SEARCH_UI_H

#include "settings_search.h"
#include "settings_preset.h"

#define ID_SEARCH_EDIT 114
#define ID_SEARCH_PREVIOUS 115
#define ID_SEARCH_NEXT 117
#define ID_SEARCH_PAGE_LABEL 118
#define ID_SEARCH_RESULT_BASE 120
#define ID_SET_SCENE 184
#define SEARCH_PAGE_SIZE 7

enum { SEARCH_CAPACITY = SETTING_COUNT + 24 + PRESET_COUNT + DISCOVER_CATALOG_SIZE * (1 + DISCOVER_MAX_OPTIONS) };

typedef struct {
    HWND edit, previous, next, page_label, buttons[SEARCH_PAGE_SIZE], hint;
    BOOL clearing;
    SearchTarget targets[SEARCH_CAPACITY];
    int matches[SEARCH_CAPACITY];
    int target_count, match_count, page;
    const WCHAR *(*category)(int page);

    // Saved separately because restoring the edit synchronously rebuilds the results.
    WCHAR saved_query[128];
    int saved_scroll, saved_page, saved_row;
} SettingsSearchUI;

void search_ui_hide(SettingsSearchUI *search);
void search_ui_clear(SettingsSearchUI *search);
void search_ui_update(SettingsSearchUI *search, BOOL (*available_setting)(int));
void search_ui_turn_page(SettingsSearchUI *search, int delta);
const SearchTarget *search_ui_select(SettingsSearchUI *search, int row, int scroll);
void search_ui_restore(SettingsSearchUI *search, void (*scroll_to)(int));

#endif
