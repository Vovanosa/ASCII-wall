#include "settings_options.h"
#include "../discover/resources.h"
#include <wchar.h>

BOOL settings_options_build(SettingsLibrary *library, HWND h, OptionCreateChild create_child) {
    const DWORD tab = WS_CHILD | WS_TABSTOP;
    const DWORD combo = tab | WS_VSCROLL | CBS_DROPDOWNLIST;
    // Editors share slots. Only create the control types used at each index.
    BOOL sliders[DISCOVER_MAX_OPTIONS] = {0}, choices[DISCOVER_MAX_OPTIONS] = {0};
    for (size_t i = 0; i < discover_count(); i++) {
        size_t count;
        const DiscoverOption *options = discover_options(i, &count);
        if (count > DISCOVER_MAX_OPTIONS) return FALSE;
        for (size_t j = 0; j < count; j++) {
            if (!options[j].label || options[j].checkbox) continue;
            if (options[j].slider) sliders[j] = TRUE;
            else choices[j] = TRUE;
        }
    }
    for (size_t i = 0; i < DISCOVER_MAX_OPTIONS; i++) {
        if (!sliders[i] && !choices[i]) continue;
        int y = 257 + (int)i * 36;
        int id = ID_DISCOVER_OPTION + (int)i;
        if (!create_child(h, &library->labels[i], 0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE,
                532, y, 81, 26, -1)) return FALSE;
        if (choices[i] && !create_child(h, &library->choices[i], 0, WC_COMBOBOXW, L"",
                combo, 615, y, 139, 154, id)) return FALSE;
        if (sliders[i] && (!create_child(h, &library->sliders[i], 0, TRACKBAR_CLASSW, L"",
                tab | TBS_AUTOTICKS, 615, y, 98, 26, id) ||
            !create_child(h, &library->values[i], 0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE,
                718, y, 36, 26, -1))) return FALSE;
    }
    for (size_t i = DISCOVER_BOUQUET_FIRST_SPECIES; i < DISCOVER_BOUQUET_BASE; i++) {
        int j = (int)i - DISCOVER_BOUQUET_FIRST_SPECIES;
        if (!create_child(h, &library->checkboxes[i], 0, L"BUTTON", L"",
                tab | BS_AUTOCHECKBOX, 532 + (j % 2) * 112, 191 + (j / 2) * 16, 112, 17,
                ID_DISCOVER_OPTION + (int)i)) return FALSE;
    }
    return TRUE;
}

static void show_slider_value(const SettingsLibrary *library, size_t index, const DiscoverOption *option, int value) {
    WCHAR text[16];
    swprintf(text, ARRAYSIZE(text), option->percent ? L"%d%%" : L"%d", value);
    SetWindowTextW(library->values[index], text);
}

static void show_option_value(const SettingsLibrary *library, size_t index, const DiscoverOption *option, int value) {
    if (!option->label) return;
    int position = (value - option->min) / option->step;
    if (option->checkbox) {
        SendMessageW(library->checkboxes[index], BM_SETCHECK, value ? BST_CHECKED : BST_UNCHECKED, 0);
    } else if (option->slider) {
        if (SendMessageW(library->sliders[index], TBM_GETPOS, 0, 0) != position)
            SendMessageW(library->sliders[index], TBM_SETPOS, TRUE, position);
        show_slider_value(library, index, option, value);
    } else {
        SendMessageW(library->choices[index], CB_SETCURSEL, position, 0);
    }
}

void settings_options_configure(SettingsLibrary *library, const WCHAR *ini) {
    size_t count;
    const DiscoverOption *options = discover_options(library->entry, &count);
    if (!count) return;
    DiscoverPreferenceDraft *draft = &library->drafts.entries[library->entry];
    if (!draft->loaded) {
        discover_read_preferences(&draft->saved, library->entry, ini);
        draft->edited = draft->saved;
        draft->loaded = TRUE;
    }
    for (size_t i = 0; i < count; i++) {
        const DiscoverOption *option = &options[i];
        if (!option->label) continue;
        if (option->checkbox) {
            SetWindowTextW(library->checkboxes[i], option->label);
            show_option_value(library, i, option, draft->edited.values[i]);
            continue;
        }
        SetWindowTextW(library->labels[i], option->label);
        if (option->slider) {
            HWND slider = library->sliders[i];
            SetWindowTextW(slider, option->label);
            int steps = (option->max - option->min) / option->step;
            SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELONG(0, steps));
            SendMessageW(slider, TBM_SETTICFREQ, max(1, steps / 10), 0);
            SendMessageW(slider, TBM_SETLINESIZE, 0, 1);
            SendMessageW(slider, TBM_SETPAGESIZE, 0, 1);
        } else {
            HWND choice = library->choices[i];
            SetWindowTextW(choice, option->label);
            SendMessageW(choice, CB_RESETCONTENT, 0, 0);
            for (int value = option->min; value <= option->max; value += option->step) {
                if (option->choices) {
                    size_t position = (value - option->min) / option->step;
                    SendMessageW(choice, CB_ADDSTRING, 0, (LPARAM)option->choices[position]);
                    continue;
                }
                WCHAR text[16];
                swprintf(text, ARRAYSIZE(text), option->percent ? L"%d%%" : L"%d", value);
                SendMessageW(choice, CB_ADDSTRING, 0, (LPARAM)text);
            }
        }
        show_option_value(library, i, option, draft->edited.values[i]);
    }
}

void settings_options_show(const SettingsLibrary *library, BOOL detail) {
    if (!library->options_ready) return;
    size_t count;
    const DiscoverOption *options = discover_options(library->entry, &count);
    for (size_t i = 0; i < DISCOVER_MAX_OPTIONS; i++) {
        BOOL option_visible = detail && i < count && options[i].label;
        BOOL checkbox = option_visible && options[i].checkbox;
        BOOL slider = option_visible && options[i].slider;
        ShowWindow(library->checkboxes[i], checkbox ? SW_SHOW : SW_HIDE);
        ShowWindow(library->labels[i], option_visible && !checkbox ? SW_SHOW : SW_HIDE);
        ShowWindow(library->sliders[i], slider ? SW_SHOW : SW_HIDE);
        ShowWindow(library->values[i], slider ? SW_SHOW : SW_HIDE);
        ShowWindow(library->choices[i], option_visible && !slider && !checkbox ? SW_SHOW : SW_HIDE);
    }
}

HWND settings_option_control(const SettingsLibrary *library, size_t index) {
    size_t count;
    const DiscoverOption *options = discover_options(library->entry, &count);
    if (index >= count || !options[index].label) return NULL;
    return options[index].checkbox ? library->checkboxes[index] :
           options[index].slider ? library->sliders[index] : library->choices[index];
}

BOOL settings_option_set(SettingsLibrary *library, size_t index, int value, BOOL *refresh) {
    size_t count;
    const DiscoverOption *options = discover_options(library->entry, &count);
    if (index >= count) return FALSE;
    DiscoverPreferences *edited = &library->drafts.entries[library->entry].edited;
    if (value == edited->values[index]) return FALSE;
    edited->values[index] = value;
    *refresh = options[index].choices || discover_wallpaper_id(library->entry) == IDR_DISCOVER_BOUQUET;
    show_option_value(library, index, &options[index], value);
    return TRUE;
}

BOOL settings_option_command(const SettingsLibrary *library, int id, int notification, HWND source, OptionChange change) {
    if (!source || id < ID_DISCOVER_OPTION || id >= ID_DISCOVER_OPTION + DISCOVER_MAX_OPTIONS) return FALSE;
    size_t index = id - ID_DISCOVER_OPTION;
    if (source != settings_option_control(library, index)) return FALSE;
    if (notification == BN_CLICKED && source == library->checkboxes[index]) {
        change(index, SendMessageW(source, BM_GETCHECK, 0, 0) == BST_CHECKED);
        return TRUE;
    }
    if (notification == CBN_SELCHANGE && source == library->choices[index]) {
        size_t count;
        const DiscoverOption *options = discover_options(library->entry, &count);
        LRESULT selection = SendMessageW(source, CB_GETCURSEL, 0, 0);
        if (selection != CB_ERR) change(index, options[index].min + (int)selection * options[index].step);
        return TRUE;
    }
    return FALSE;
}

BOOL settings_option_scroll(const SettingsLibrary *library, HWND source, int code, OptionChange change) {
    if (!source) return FALSE;
    size_t count;
    const DiscoverOption *options = discover_options(library->entry, &count);
    for (size_t i = 0; i < count; i++) {
        if (source != library->sliders[i] || !options[i].slider) continue;
        int position = (int)SendMessageW(source, TBM_GETPOS, 0, 0);
        int value = options[i].min + position * options[i].step;
        // A drag can return to the original value without changing the draft.
        show_slider_value(library, i, &options[i], value);
        if (code != TB_THUMBTRACK) change(i, value);
        return TRUE;
    }
    return FALSE;
}
