#ifndef ASCIIWALL_SETTINGS_SEARCH_H
#define ASCIIWALL_SETTINGS_SEARCH_H

#include <windows.h>

typedef struct {
    const WCHAR *key, *label, *page_label, *category_label;
    int page, control_index, command_id;
    size_t entry; // Catalog owner of a wallpaper option.
} SearchTarget;

// The output array has one slot per target. Results are ordered by label.
int settings_search(const SearchTarget targets[], int count, const WCHAR *query, int matches[]);

#endif
