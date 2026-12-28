#include "settings_values.h"
#include <commctrl.h>
#include <math.h>
#include <wctype.h>

static int control_steps(const SettingDefinition *definition) {
    return (int)floor((definition->max - definition->min) / definition->step + 0.5);
}

void settings_value_sync(SettingsValues *values, int index) {
    SettingControl *c = &values->controls[index];
    const SettingDefinition *definition = &settings_definitions[index];
    double value = values->draft->values[index].draft;
    if (!c->value_hwnd) return;
    if (c->track && definition->page == PAGE_SCREEN) {
        int steps = control_steps(definition);
        if (SendMessageW(c->track, TBM_GETRANGEMAX, 0, 0) != steps) {
            SendMessageW(c->track, TBM_SETRANGEMAX, TRUE, steps);
            SendMessageW(c->track, TBM_SETPAGESIZE, 0, max(1, steps / 10));
        }
    }
    if (index == SETTING_WEATHER) {
        int wet = settings_season_weather((int)values->draft->values[SETTING_SEASON].draft, WEATHER_SNOW);
        if (SendMessageW(c->value_hwnd, CB_GETITEMDATA, 0, 0) != wet) {
            SendMessageW(c->value_hwnd, CB_RESETCONTENT, 0, 0);
            SendMessageW(c->value_hwnd, CB_ADDSTRING, 0, (LPARAM)(wet == WEATHER_SNOW ? L"Snow" : L"Rain"));
            SendMessageW(c->value_hwnd, CB_SETITEMDATA, 0, wet);
            SendMessageW(c->value_hwnd, CB_ADDSTRING, 0, (LPARAM)L"Clear");
            SendMessageW(c->value_hwnd, CB_SETITEMDATA, 1, WEATHER_CLEAR);
        }
        SendMessageW(c->value_hwnd, CB_SETCURSEL, value == WEATHER_CLEAR ? 1 : 0, 0);
        return;
    }
    int pos = (int)floor((value - definition->min) / definition->step + 0.5);
    if (!c->track) {
        SendMessageW(c->value_hwnd, CB_SETCURSEL, pos, 0);
        return;
    }
    // A native drag has already moved the thumb. Do not reposition it inside WM_HSCROLL.
    if (SendMessageW(c->track, TBM_GETPOS, 0, 0) != pos)
        SendMessageW(c->track, TBM_SETPOS, TRUE, pos);
    // A baseline refresh can move the slider without replacing the user's
    // uncommitted text, selection, caret or undo history.
    if (values->editing == c->value_hwnd) return;
    WCHAR text[32];
    setting_format(definition, value, text, ARRAYSIZE(text));
    values->syncing = TRUE;
    SetWindowTextW(c->value_hwnd, text);
    values->syncing = FALSE;
}

void settings_value_set(SettingsValues *values, int index, double value) {
    if (values->editing == values->controls[index].value_hwnd) values->editing = NULL;
    values->draft->values[index].draft = setting_snap(&settings_definitions[index], value);
    if (index == SETTING_SEASON || index == SETTING_WEATHER) {
        SettingValue *weather = &values->draft->values[SETTING_WEATHER];
        weather->draft = settings_season_weather((int)values->draft->values[SETTING_SEASON].draft, (int)weather->draft);
        if (index == SETTING_SEASON) settings_value_sync(values, SETTING_WEATHER);
    }
    settings_value_sync(values, index);
}

void settings_values_normalize_trees(SettingsValues *values) {
    int maximum = setting_index(L"tree_max_scale");
    double minimum = values->draft->values[setting_index(L"tree_min_scale")].draft;
    if (values->draft->values[maximum].draft < minimum) settings_value_set(values, maximum, minimum);
}

static BOOL read_value_edit(HWND edit, double *value) {
    WCHAR text[64], *end = NULL;
    GetWindowTextW(edit, text, ARRAYSIZE(text));
    *value = wcstod(text, &end);
    BOOL parsed = end && end != text;
    while (end && iswspace(*end)) end++;
    return parsed && !*end && isfinite(*value);
}

static void apply_number(SettingsValues *values, int index, double value) {
    settings_value_set(values, index, value);
    if (settings_definitions[index].page == PAGE_TREES) settings_values_normalize_trees(values);
}

BOOL settings_value_commit(SettingsValues *values, int index) {
    double value;
    if (!read_value_edit(values->controls[index].value_hwnd, &value)) {
        if (values->editing == values->controls[index].value_hwnd) values->editing = NULL;
        settings_value_sync(values, index);
        return FALSE;
    }
    apply_number(values, index, value);
    return TRUE;
}

int settings_value_scroll(SettingsValues *values, HWND track) {
    if (!track) return -1;
    int index = GetDlgCtrlID(track) - ID_TRACK_BASE;
    if (index < 0 || index >= SETTING_COUNT || values->controls[index].track != track) return -1;
    int position = (int)SendMessageW(track, TBM_GETPOS, 0, 0);
    const SettingDefinition *definition = &settings_definitions[index];
    apply_number(values, index, definition->min + position * definition->step);
    return index;
}

void settings_values_preview(const SettingsValues *values, HWND focus, SettingsDraft *draft) {
    *draft = *values->draft;
    if (!focus) return;
    int index = GetDlgCtrlID(focus) - ID_VALUE_BASE;
    if (index < 0 || index >= SETTING_COUNT) return;
    const SettingControl *control = &values->controls[index];
    double value;
    if (control->track && focus == control->value_hwnd && read_value_edit(focus, &value))
        draft->values[index].draft = setting_snap(&settings_definitions[index], value);
}

static LRESULT CALLBACK value_edit_proc(HWND edit, UINT message, WPARAM w, LPARAM l,
                                        UINT_PTR subclass_id, DWORD_PTR ref_data) {
    if (message == WM_KEYDOWN && w == VK_RETURN) {
        SettingsValues *values = (SettingsValues *)ref_data;
        values->commit((int)subclass_id);
        return 0;
    }
    if (message == WM_GETDLGCODE && l && ((MSG *)l)->wParam == VK_RETURN)
        return DefSubclassProc(edit, message, w, l) | DLGC_WANTMESSAGE;
    return DefSubclassProc(edit, message, w, l);
}

BOOL settings_value_create(SettingsValues *values, HWND parent, int i, const WCHAR *label,
                           HWND previous, ValueCreateChild create_child) {
    static const struct {
        const WCHAR *key, *labels[4];
    } choices[] = {
        {L"moon_phase", {L"Off", L"Crescent", L"Half", L"Full"}},
        {L"cloud_size", {L"Mixed", L"Small", L"Medium", L"Large"}},
        {L"season", {[SEASON_WINTER] = L"Winter", [SEASON_SPRING] = L"Spring",
                     [SEASON_SUMMER] = L"Summer", [SEASON_AUTUMN] = L"Autumn"}},
        {L"time_of_day", {[TIME_NIGHT] = L"Night", [TIME_DAY] = L"Day", [TIME_SUNSET] = L"Sunset"}}
    };
    SettingControl *c = &values->controls[i];
    const SettingDefinition *definition = &settings_definitions[i];
    const int y = 158;
    HWND value_label = NULL;
    if (!create_child(parent, &c->label_hwnd, 0, L"STATIC", label,
                      WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 190, y, 242, 25, 0))
        return FALSE;
    const WCHAR *const *labels = NULL;
    for (int j = 0; j < ARRAYSIZE(choices); j++)
        if (!wcscmp(definition->key, choices[j].key)) labels = choices[j].labels;
    if (labels || i == SETTING_WEATHER) {
        if (!create_child(parent, &c->value_hwnd, 0, WC_COMBOBOXW, L"",
                WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST, 433, y, 321, 120, ID_VALUE_BASE + i))
            return FALSE;
        for (int j = 0; labels && j <= control_steps(definition); j++)
            if (SendMessageW(c->value_hwnd, CB_ADDSTRING, 0, (LPARAM)labels[j]) < 0) return FALSE;
    } else {
        if (!create_child(parent, &c->track, 0, TRACKBAR_CLASSW, label,
                WS_CHILD | WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, 433, y, 229, 25, ID_TRACK_BASE + i) ||
            !create_child(parent, &value_label, 0, L"STATIC", label, WS_CHILD | SS_LEFT, 0, 0, 0, 0, -1) ||
            !create_child(parent, &c->value_hwnd, 0, L"EDIT", L"",
                WS_CHILD | WS_TABSTOP | WS_BORDER | ES_CENTER | ES_AUTOHSCROLL,
                680, y, 74, 24, ID_VALUE_BASE + i) ||
            !SetWindowSubclass(c->value_hwnd, value_edit_proc, i, (DWORD_PTR)values))
            return FALSE;
        int steps = control_steps(definition);
        SendMessageW(c->track, TBM_SETRANGE, TRUE, MAKELONG(0, steps));
        SendMessageW(c->track, TBM_SETPAGESIZE, 0, max(1, steps / 10));
        SendMessageW(c->value_hwnd, EM_SETLIMITTEXT, 31, 0);
    }
    c->input_label = value_label;
    settings_value_sync(values, i);
    SetWindowPos(c->label_hwnd, previous, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (c->track)
        SetWindowPos(c->track, c->label_hwnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (value_label)
        SetWindowPos(value_label, c->track, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(c->value_hwnd, value_label ? value_label : c->label_hwnd, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return TRUE;
}
