#include "settings_monitors.h"
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

BOOL monitor_individual_changed(const MonitorRow *row) {
    if (!row->initialized) return FALSE;
    SettingsDraft draft = row->edit.draft;
    draft.live.city = draft.saved_live.city;
    return settings_scene_draft_changed(&draft, row->edit.choices);
}

void monitors_keep(SettingsMonitors *m, const SettingsDraft *draft, SettingsChoices choices) {
    if (m->editing >= m->count) {
        m->shared = *draft;
        m->shared_choices = choices;
        return;
    }
    MonitorRow *row = &m->rows[m->editing];
    row->edit.draft = *draft;
    row->edit.choices = choices;
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (settings_definitions[i].page != PAGE_SCREEN) continue;
        m->shared.values[i] = draft->values[i];
        row->edit.draft.values[i].draft = row->edit.draft.values[i].saved;
        row->edit.draft.values[i].reset_requested = FALSE;
    }
    m->shared.live.city = draft->live.city;
    m->shared_choices.wallpaper = choices.wallpaper;
    m->shared_choices.automatic_updates = choices.automatic_updates;
    m->shared_choices.mouse = choices.mouse;
    row->edit.choices.wallpaper = row->edit.draft.saved_choices.wallpaper;
    row->edit.choices.automatic_updates = row->edit.draft.saved_choices.automatic_updates;
    row->edit.choices.mouse = row->edit.draft.saved_choices.mouse;
}

SettingsChoices monitors_activate(SettingsMonitors *m, const WCHAR *ini, SettingsDraft *draft) {
    m->editing = m->share ? SIZE_MAX : m->selected;
    SettingsChoices choices = m->shared_choices;
    *draft = m->shared;
    if (m->editing < m->count) {
        MonitorRow *row = &m->rows[m->editing];
        if (!row->initialized) {
            WCHAR section[MONITOR_SECTION_LENGTH];
            monitor_profile_section(row->edit.profile.number, section, TRUE);
            if (row->edit.profile.number && GetPrivateProfileIntW(section, L"profile_initialized", 0, ini)) {
                row->edit.choices = settings_read_scene_draft(ini, section, &row->edit.draft);
            } else {
                row->edit.draft = *draft;
                row->edit.choices = choices;
                // Seed a new individual scene from the current shared draft.
                for (int i = 0; i < SETTING_COUNT; i++) {
                    SettingValue *value = &row->edit.draft.values[i];
                    if (value->draft != value->saved || value->reset_requested)
                        value->saved_raw = value->draft;
                }
            }
            settings_remember_draft(&row->edit.draft, row->edit.choices);
            row->initialized = TRUE;
        }
        *draft = row->edit.draft;
        draft->live.city = m->shared.live.city;
        draft->saved_live.city = m->shared.saved_live.city;
        for (int i = 0; i < SETTING_COUNT; i++)
            if (settings_definitions[i].page == PAGE_SCREEN)
                draft->values[i] = m->shared.values[i];
        choices.size = row->edit.choices.size;
        choices.lights = row->edit.choices.lights;
        choices.permanent_trails = row->edit.choices.permanent_trails;
    }
    return choices;
}

static size_t monitor_row_index(const MonitorRow *rows, size_t count, const WCHAR *identity,
                                const WCHAR *device) {
    for (size_t i = 0; i < count; i++) {
        if (*identity && !_wcsicmp(rows[i].edit.profile.identity, identity)) return i;
        if (!*identity && *device && !_wcsicmp(rows[i].display.device, device)) return i;
    }
    return SIZE_MAX;
}

BOOL monitors_refresh(SettingsMonitors *m, const WCHAR *ini, BOOL preserve,
                      const SettingsDraft *draft, SettingsChoices choices) {
    DesktopDisplays displays;
    MonitorProfiles profiles;
    if (!desktop_displays_read(&displays)) return FALSE;
    if (!monitor_profiles_read(ini, &profiles)) {
        desktop_displays_free(&displays);
        return FALSE;
    }
    MonitorRow *rows = calloc(displays.count + profiles.count + m->count, sizeof *rows);
    if (!rows) {
        desktop_displays_free(&displays);
        monitor_profiles_free(&profiles);
        return FALSE;
    }
    if (preserve) monitors_keep(m, draft, choices);
    size_t count = 0, selected = SIZE_MAX;
    for (size_t i = 0; i < displays.count; i++) {
        DesktopDisplay *display = &displays.items[i];
        const MonitorProfile *profile = monitor_profile_find(&profiles, display->identity);
        size_t previous = monitor_row_index(m->rows, m->count, display->identity, display->device);
        MonitorRow *row = &rows[count++];
        if (preserve && previous < m->count) *row = m->rows[previous];
        else {
            if (profile) row->edit.profile = *profile;
            else row->edit.profile.enabled = -1;
            // Save all resets settings drafts, but map navigation stays local to the display.
            if (previous < m->count) row->map_view = m->rows[previous].map_view;
            wcscpy(row->edit.profile.identity, display->identity);
        }
        if (!row->edit.reassign) {
            row->saved_enabled = monitor_display_enabled(&profiles, display);
            if (row->edit.enabled_changed && row->edit.profile.enabled == row->saved_enabled)
                row->edit.enabled_changed = FALSE;
        }
        if (!row->edit.symbol_size_changed && !row->edit.reassign)
            row->saved_symbol_size = row->edit.profile.symbol_size = profile ? profile->symbol_size : 0;
        if (!row->edit.wallpaper_changed && !row->edit.reassign)
            row->saved_wallpaper = row->edit.profile.wallpaper_scene = profile ? profile->wallpaper_scene : 0;
        if (!row->edit.reassign) row->edit.profile.number = profile ? profile->number : 0;
        row->display = *display;
        row->connected = TRUE;
        wcscpy(row->edit.profile.name, display->name);
        if (previous < m->count && previous == m->selected) selected = i;
    }
    for (size_t i = 0; i < profiles.count; i++) {
        MonitorProfile *profile = &profiles.items[i];
        if (!monitor_profile_is_current(profile)) continue;
        if (monitor_row_index(rows, count, profile->identity, L"") < count) continue;
        size_t previous = monitor_row_index(m->rows, m->count, profile->identity, L"");
        MonitorRow *row = &rows[count++];
        if (preserve && previous < m->count) *row = m->rows[previous];
        else {
            row->edit.profile = *profile;
            if (previous < m->count) row->map_view = m->rows[previous].map_view;
        }
        wcscpy(row->display.name, profile->name[0] ? profile->name : L"Remembered display");
        row->connected = FALSE;
        if (!row->edit.enabled_changed) row->saved_enabled = profile->enabled == 1;
        if (!row->edit.symbol_size_changed)
            row->saved_symbol_size = row->edit.profile.symbol_size = profile->symbol_size;
        if (!row->edit.wallpaper_changed)
            row->saved_wallpaper = row->edit.profile.wallpaper_scene = profile->wallpaper_scene;
    }
    if (preserve) {
        for (size_t i = 0; i < m->count; i++) {
            MonitorRow *row = &m->rows[i];
            if (!row->edit.profile.identity[0] ||
                (i != m->selected && !row->edit.enabled_changed && !row->edit.symbol_size_changed && !row->edit.wallpaper_changed &&
                 !row->edit.reassign && !monitor_individual_changed(row))) continue;
            if (monitor_row_index(rows, count, row->edit.profile.identity, L"") < count) continue;
            rows[count] = *row;
            rows[count++].connected = FALSE;
        }
    }
    // Keep an unplugged target and its draft separate from the first connected screen.
    if (preserve && !m->share && selected == SIZE_MAX && m->selected < m->count) {
        const MonitorRow *previous = &m->rows[m->selected];
        selected = monitor_row_index(rows, count, previous->edit.profile.identity, previous->display.device);
    }
    free(m->rows);
    m->rows = rows;
    m->count = count;
    m->active_count = displays.count;
    m->target_lost = preserve && !m->share && selected >= displays.count;
    m->selected = selected == SIZE_MAX ? 0 : selected;
    m->page = min(m->page, (count - 1) / MONITOR_ROWS);
    m->available = displays.count > 1 || m->target_lost;
    if (!preserve) m->share = m->saved_share = profiles.shared;
    if (!preserve || m->shared_wallpaper == m->saved_shared_wallpaper)
        m->shared_wallpaper = m->saved_shared_wallpaper = profiles.wallpaper_scene;
    desktop_displays_free(&displays);
    monitor_profiles_free(&profiles);
    return TRUE;
}

BOOL monitor_drafts_changed(const SettingsMonitors *m, BOOL exclude_campfire) {
    SettingsDraft shared = m->shared;
    SettingsChoices choices = m->shared_choices;
    if (exclude_campfire) {
        // A per-display save also commits the shared city, but leaves all
        // other shared Campfire edits alone.
        shared.live.city = shared.saved_live.city;
        if (m->share) {
            shared.live = shared.saved_live;
            choices.size = shared.saved_choices.size;
            choices.lights = shared.saved_choices.lights;
            choices.permanent_trails = shared.saved_choices.permanent_trails;
            for (int i = 0; i < SETTING_COUNT; i++)
                if (settings_definitions[i].page != PAGE_SCREEN) shared.values[i] = (SettingValue){0};
        }
    }
    if (m->share != m->saved_share ||
        m->shared_wallpaper != m->saved_shared_wallpaper ||
        settings_draft_changed(&shared, choices)) return TRUE;
    for (size_t i = 0; i < m->count; i++) {
        const MonitorRow *row = &m->rows[i];
        if (row->edit.enabled_changed || row->edit.symbol_size_changed || row->edit.wallpaper_changed ||
            row->edit.reassign || ((!exclude_campfire || i != m->editing) && monitor_individual_changed(row)))
            return TRUE;
    }
    return FALSE;
}

static BOOL monitor_row_enabled(const MonitorRow *row) {
    return row->edit.enabled_changed ? row->edit.profile.enabled : row->saved_enabled;
}

static const GUID monitor_accessible_name =
    {0x608d3df8, 0x8128, 0x4aa7, {0xa4, 0x28, 0xf5, 0x5e, 0x49, 0x26, 0x72, 0x91}};

static void label_monitor_controls(SettingsMonitors *m, size_t row, const WCHAR *name) {
    if (!m->accessibility) {
        static const GUID service =
            {0xb5f8350b, 0x0548, 0x48b1, {0xa6, 0xee, 0x88, 0xbd, 0x00, 0xb4, 0xa5, 0xe7}};
        static const GUID interface_id =
            {0x6e26e776, 0x04f0, 0x495d, {0x80, 0xe4, 0x33, 0x30, 0x35, 0x2e, 0x31, 0x69}};
        HRESULT initialized = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(initialized)) m->initialized_com = TRUE;
        if (FAILED(CoCreateInstance(&service, NULL, CLSCTX_INPROC_SERVER, &interface_id,
                                    (void **)&m->accessibility))) {
            if (m->initialized_com) CoUninitialize();
            m->initialized_com = FALSE;
            return;
        }
    }
    IAccPropServices *accessibility = m->accessibility;
    WCHAR label[180];
    swprintf(label, ARRAYSIZE(label), L"Show wallpaper on %ls", name);
    accessibility->lpVtbl->SetHwndPropStr(accessibility, m->enable[row], OBJID_CLIENT,
                                         CHILDID_SELF, monitor_accessible_name, label);
    swprintf(label, ARRAYSIZE(label), L"Edit this display, %ls", name);
    accessibility->lpVtbl->SetHwndPropStr(accessibility, m->current[row], OBJID_CLIENT,
                                         CHILDID_SELF, monitor_accessible_name, label);
    swprintf(label, ARRAYSIZE(label), L"Symbol size for %ls", name);
    accessibility->lpVtbl->SetHwndPropStr(accessibility, m->symbol_size[row], OBJID_CLIENT,
                                         CHILDID_SELF, monitor_accessible_name, label);
}

void monitors_release_accessibility(SettingsMonitors *m) {
    IAccPropServices *accessibility = m->accessibility;
    if (!accessibility) return;
    for (size_t i = 0; i < MONITOR_ROWS; i++) {
        accessibility->lpVtbl->ClearHwndProps(accessibility, m->enable[i], OBJID_CLIENT,
                                              CHILDID_SELF, &monitor_accessible_name, 1);
        accessibility->lpVtbl->ClearHwndProps(accessibility, m->current[i], OBJID_CLIENT,
                                              CHILDID_SELF, &monitor_accessible_name, 1);
        accessibility->lpVtbl->ClearHwndProps(accessibility, m->symbol_size[i], OBJID_CLIENT,
                                              CHILDID_SELF, &monitor_accessible_name, 1);
    }
    accessibility->lpVtbl->Release(accessibility);
    m->accessibility = NULL;
    if (m->initialized_com) CoUninitialize();
    m->initialized_com = FALSE;
}

void monitors_hide_identifiers(SettingsMonitors *m, HWND window) {
    KillTimer(window, MONITOR_IDENTIFY_TIMER);
    for (size_t i = 0; i < m->identifier_count; i++)
        if (m->identifiers[i]) DestroyWindow(m->identifiers[i]);
    free(m->identifiers);
    m->identifiers = NULL;
    m->identifier_count = 0;
}

void monitors_identify(SettingsMonitors *m, HWND window, HINSTANCE instance, UINT dpi, HFONT font) {
    monitors_hide_identifiers(m, window);
    m->identifiers = calloc(m->count, sizeof *m->identifiers);
    if (!m->identifiers) return;
    m->identifier_count = m->count;
    for (size_t i = 0; i < m->count; i++) {
        const MonitorRow *row = &m->rows[i];
        if (!row->connected) continue;
        RECT area = row->display.work;
        WCHAR label[48];
        swprintf(label, ARRAYSIZE(label), L"AsciiWall display %zu", i + 1);
        int width = min(MulDiv(240, dpi, 96), area.right - area.left);
        int height = min(MulDiv(65, dpi, 96), area.bottom - area.top);
        HWND overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"STATIC", label, WS_POPUP | WS_BORDER | SS_CENTER | SS_CENTERIMAGE,
            area.left + (area.right - area.left - width) / 2,
            area.top + (area.bottom - area.top - height) / 2, width, height, window, NULL, instance, NULL);
        if (!overlay) continue;
        m->identifiers[i] = overlay;
        SetLayeredWindowAttributes(overlay, 0, 240, LWA_ALPHA);
        SendMessageW(overlay, WM_SETFONT, (WPARAM)font, FALSE);
        ShowWindow(overlay, SW_SHOWNOACTIVATE);
    }
    if (!SetTimer(window, MONITOR_IDENTIFY_TIMER, 2200, NULL)) monitors_hide_identifiers(m, window);
}

void monitors_show(SettingsMonitors *m, BOOL visible, const WCHAR *regular_title) {
    if (!m->share_button) return;
    int show = visible ? SW_SHOW : SW_HIDE;
    size_t pages = (m->count + MONITOR_ROWS - 1) / MONITOR_ROWS;
    int pagination = visible && pages > 1 ? SW_SHOW : SW_HIDE;
    ShowWindow(m->share_button, show);
    ShowWindow(m->previous, pagination);
    ShowWindow(m->next, pagination);
    ShowWindow(m->page_label, pagination);
    ShowWindow(m->reassign, show);
    ShowWindow(m->identify, show);
    ShowWindow(m->wallpaper_label, show);
    ShowWindow(m->wallpaper, show);
    BOOL has_target = m->selected < m->count &&
                      m->rows[m->selected].connected &&
                      m->rows[m->selected].display.identity[0];
    EnableWindow(m->wallpaper, m->share || has_target);
    unsigned wallpaper = m->share ? m->shared_wallpaper :
        has_target ? m->rows[m->selected].edit.profile.wallpaper_scene : 0;
    LRESULT choices = SendMessageW(m->wallpaper, CB_GETCOUNT, 0, 0);
    LRESULT selected = 0;
    for (LRESULT i = 0; i < choices; i++)
        if ((unsigned)SendMessageW(m->wallpaper, CB_GETITEMDATA, i, 0) == wallpaper) {
            selected = i;
            break;
        }
    SendMessageW(m->wallpaper, CB_SETCURSEL, selected, 0);
    SendMessageW(m->share_button, BM_SETCHECK, m->share ? BST_CHECKED : BST_UNCHECKED, 0);
    size_t start = m->page * MONITOR_ROWS;
    EnableWindow(m->previous, m->page > 0);
    EnableWindow(m->next, m->page + 1 < pages);
    WCHAR page_label[56];
    swprintf(page_label, ARRAYSIZE(page_label), L"Page %zu of %zu", m->page + 1, max(pages, 1));
    SetWindowTextW(m->page_label, pages > 1 ? page_label : L"");
    BOOL can_reassign = FALSE;
    for (size_t i = 0; i < m->count; i++)
        if (!m->rows[i].connected && m->rows[i].edit.profile.number)
            can_reassign = TRUE;
    ShowWindow(m->reassign, visible && can_reassign ? SW_SHOW : SW_HIDE);
    EnableWindow(m->reassign, can_reassign);
    for (size_t i = 0; i < MONITOR_ROWS; i++) {
        size_t index = start + i;
        int row_show = visible && index < m->count ? SW_SHOW : SW_HIDE;
        ShowWindow(m->label[i], row_show);
        ShowWindow(m->enable[i], row_show);
        ShowWindow(m->current[i], row_show);
        ShowWindow(m->symbol_label[i], row_show);
        ShowWindow(m->symbol_size[i], row_show);
        if (index >= m->count) continue;
        const MonitorRow *row = &m->rows[index];
        const DesktopDisplay *display = &row->display;
        WCHAR label[228];
        if (row->connected) {
            size_t entry = discover_wallpaper_entry(m->saved_share ? m->saved_shared_wallpaper : row->saved_wallpaper);
            swprintf(label, ARRAYSIZE(label), L"%zu. %ls%ls  %ld × %ld  ·  %ls", index + 1, display->name,
                display->primary ? L" · Primary" : L"", display->bounds.right - display->bounds.left,
                display->bounds.bottom - display->bounds.top,
                entry == SIZE_MAX ? regular_title : discover_name(entry));
        } else
            swprintf(label, ARRAYSIZE(label), L"%ls · Disconnected", display->name);
        SetWindowTextW(m->label[i], label);
        if (visible) label_monitor_controls(m, i, display->name);
        BOOL available = row->connected && display->identity[0];
        EnableWindow(m->enable[i], available);
        EnableWindow(m->symbol_size[i], available);
        int size = row->edit.profile.symbol_size;
        SendMessageW(m->symbol_size[i], CB_SETCURSEL, size ? size - MIN_SYMBOL_SIZE + 1 : 0, 0);
        EnableWindow(m->current[i], row->connected && !m->share);
        SendMessageW(m->enable[i], BM_SETCHECK,
                     monitor_row_enabled(row) ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(m->current[i], BM_SETCHECK,
                     !m->share && index == m->selected ? BST_CHECKED : BST_UNCHECKED, 0);
    }
}

BOOL monitors_set_wallpaper(SettingsMonitors *m, unsigned wallpaper) {
    if (m->share) {
        m->shared_wallpaper = wallpaper;
    } else if (m->selected < m->count) {
        MonitorRow *row = &m->rows[m->selected];
        if (!row->connected || !row->display.identity[0]) return FALSE;
        row->edit.profile.wallpaper_scene = wallpaper;
        row->edit.wallpaper_changed = wallpaper != row->saved_wallpaper;
    }
    return TRUE;
}

BOOL monitors_set_symbol_size(SettingsMonitors *m, size_t index, HWND control) {
    if (index >= m->active_count) return FALSE;
    LRESULT selection = SendMessageW(control, CB_GETCURSEL, 0, 0);
    if (selection < 0 || selection > MAX_SYMBOL_SIZE - MIN_SYMBOL_SIZE + 1) return FALSE;
    MonitorRow *row = &m->rows[index];
    row->edit.profile.symbol_size = selection ? (int)selection + MIN_SYMBOL_SIZE - 1 : 0;
    row->edit.symbol_size_changed = row->edit.profile.symbol_size != row->saved_symbol_size;
    return TRUE;
}

static BOOL already_reassigned(const SettingsMonitors *m, unsigned number) {
    for (size_t i = 0; i < m->count; i++)
        if (m->rows[i].edit.reassign == number) return TRUE;
    return FALSE;
}

static size_t choose_assignment_display(const SettingsMonitors *m, HWND window, BOOL source) {
    if (m->count > INT_MAX - 1000) return SIZE_MAX;
    TASKDIALOG_BUTTON *buttons = calloc(m->count, sizeof *buttons);
    WCHAR (*labels)[192] = calloc(m->count, sizeof *labels);
    if (!buttons || !labels) {
        free(buttons);
        free(labels);
        return SIZE_MAX;
    }
    UINT count = 0;
    for (size_t i = 0; i < m->count; i++) {
        MonitorRow *row = &m->rows[i];
        if (source) {
            if (row->connected || !row->edit.profile.number ||
                already_reassigned(m, row->edit.profile.number)) continue;
        } else if (!row->connected || !row->edit.profile.identity[0] || row->edit.reassign) {
            continue;
        }
        swprintf(labels[count], ARRAYSIZE(labels[count]), L"%zu. %ls%ls", i + 1, row->display.name,
                 row->display.primary && row->connected ? L" · Primary" : L"");
        buttons[count] = (TASKDIALOG_BUTTON){ .nButtonID = 1000 + (int)i, .pszButtonText = labels[count] };
        count++;
    }
    TASKDIALOGCONFIG dialog = { .cbSize = sizeof dialog, .hwndParent = window,
        .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_NO_DEFAULT_RADIO_BUTTON,
        .dwCommonButtons = TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON,
        .pszWindowTitle = L"Reassign monitor settings",
        .pszMainInstruction = source ? L"Choose a disconnected display" : L"Choose a connected display",
        .cRadioButtons = count, .pRadioButtons = buttons };
    int button = IDCANCEL, radio = 0;
    if (count) TaskDialogIndirect(&dialog, &button, &radio, NULL);
    free(buttons);
    free(labels);
    return button == IDOK && radio >= 1000 && (size_t)(radio - 1000) < m->count
        ? (size_t)(radio - 1000) : SIZE_MAX;
}

BOOL monitors_reassign(SettingsMonitors *m, HWND window) {
    BOOL changed = FALSE;
    m->choosing_assignment = TRUE;
    size_t source = choose_assignment_display(m, window, TRUE);
    size_t destination = source < m->count ? choose_assignment_display(m, window, FALSE) : SIZE_MAX;
    if (destination < m->count) {
        MonitorRow *from = &m->rows[source], *to = &m->rows[destination];
        BOOL replacing = to->edit.profile.number || to->edit.enabled_changed ||
            to->edit.symbol_size_changed || to->edit.wallpaper_changed || monitor_individual_changed(to);
        if (!replacing ||
            MessageBoxW(window, L"Replace the destination display's wallpaper settings when you save?",
                        L"Reassign monitor settings", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
            MonitorProfile identity = to->edit.profile;
            to->edit = from->edit;
            to->edit.reassign = from->edit.profile.number;
            to->edit.replace_profile = identity.number;
            wcscpy(to->edit.profile.identity, identity.identity);
            wcscpy(to->edit.profile.name, identity.name);
            to->initialized = from->initialized;
            to->saved_enabled = monitor_profile_enabled(&to->edit.profile, &to->display);
            to->saved_symbol_size = from->saved_symbol_size;
            to->saved_wallpaper = from->saved_wallpaper;
            from->initialized = FALSE;
            from->edit.enabled_changed = FALSE;
            from->edit.symbol_size_changed = FALSE;
            from->edit.profile.symbol_size = from->saved_symbol_size;
            from->edit.wallpaper_changed = FALSE;
            from->edit.profile.wallpaper_scene = from->saved_wallpaper;
            // The replacement draft already holds any edits from both relevant controls.
            m->editing = SIZE_MAX;
            m->selected = destination;
            m->page = destination / MONITOR_ROWS;
            changed = TRUE;
        }
    }
    m->choosing_assignment = FALSE;
    return changed;
}

BOOL monitors_add_symbol_sizes(HWND choice) {
    if (SendMessageW(choice, CB_ADDSTRING, 0, (LPARAM)L"Scene default") < 0) return FALSE;
    for (int size = MIN_SYMBOL_SIZE; size <= MAX_SYMBOL_SIZE; size++) {
        WCHAR text[16];
        swprintf(text, ARRAYSIZE(text), L"%d px", size);
        if (SendMessageW(choice, CB_ADDSTRING, 0, (LPARAM)text) < 0) return FALSE;
    }
    return TRUE;
}
