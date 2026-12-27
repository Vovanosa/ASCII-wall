#include "settings_actions.h"
#include "../discover/resources.h"
#include <stdlib.h>
#include <string.h>

unsigned actions_saved_wallpaper(const SettingsMonitors *m) {
    if (m->saved_share) return m->saved_shared_wallpaper;
    return m->selected < m->active_count
        ? m->rows[m->selected].saved_wallpaper : 0;
}

BOOL actions_playing(const SettingsMonitors *m, unsigned wallpaper) {
    if (wallpaper != actions_saved_wallpaper(m) || !m->shared.saved_choices.wallpaper) return FALSE;
    for (size_t i = 0; i < m->active_count; i++)
        if ((m->saved_share || i == m->selected) && m->rows[i].saved_enabled)
            return TRUE;
    return FALSE;
}

BOOL actions_pending(const SettingsMonitors *m, const SettingsLibrary *library,
                     BOOL exclude_campfire, BOOL exclude_catalog, BOOL registration_changed) {
    if (registration_changed || monitor_drafts_changed(m, exclude_campfire)) return TRUE;
    if (library->new_world_pending &&
        !(exclude_catalog && discover_wallpaper_id(library->entry) == IDR_DISCOVER_WORLD)) return TRUE;
    if (!exclude_catalog) return discover_drafts_changed(&library->drafts);
    DiscoverDrafts others = library->drafts;
    others.entries[library->entry].loaded = FALSE;
    return discover_drafts_changed(&others);
}

BOOL actions_need_alchemy(const SettingsMonitors *m) {
    unsigned shared_wallpaper = m->shared_wallpaper;
    BOOL enabling_wallpaper = m->shared_choices.wallpaper && !m->shared.saved_choices.wallpaper;
    BOOL changed_sharing = m->share != m->saved_share;
    if (m->share && shared_wallpaper != ID_DISCOVER_LEGACY_ALCHEMY) return FALSE;
    if (m->share && (enabling_wallpaper || changed_sharing ||
        shared_wallpaper != m->saved_shared_wallpaper)) return TRUE;
    for (size_t i = 0; i < m->count; i++) {
        const MonitorRow *row = &m->rows[i];
        if (!m->share && row->edit.profile.wallpaper_scene != ID_DISCOVER_LEGACY_ALCHEMY)
            continue;
        if (row->edit.enabled_changed && row->edit.profile.enabled == 1) return TRUE;
        if (!m->share && (enabling_wallpaper || changed_sharing || row->edit.wallpaper_changed ||
            row->edit.reassign)) return TRUE;
    }
    return FALSE;
}

BOOL actions_snapshot(SettingsWrite *write, const WCHAR *ini, const SettingsMonitors *m,
                      const SettingsLibrary *library) {
    if (wcslen(ini) >= ARRAYSIZE(write->ini)) return FALSE;
    wcscpy(write->ini, ini);
    // Leave controls, identifier windows and COM interfaces on the UI thread.
    write->monitors = (SettingsMonitors){
        .count = m->count, .active_count = m->active_count, .selected = m->selected,
        .shared = m->shared, .shared_choices = m->shared_choices,
        .share = m->share, .saved_share = m->saved_share,
        .shared_wallpaper = m->shared_wallpaper, .saved_shared_wallpaper = m->saved_shared_wallpaper,
        .target_lost = m->target_lost, .custom_scene = m->custom_scene
    };
    if (m->count) {
        write->monitors.rows = malloc(m->count * sizeof *m->rows);
        if (!write->monitors.rows) return FALSE;
        memcpy(write->monitors.rows, m->rows, m->count * sizeof *m->rows);
    }
    write->drafts = library->drafts;
    write->new_world = library->new_world_pending;
    return TRUE;
}

static BOOL save_all(SettingsWrite *write) {
    SettingsMonitors *m = &write->monitors;
    unsigned shared_wallpaper = m->shared_wallpaper;
    MonitorSettingsDraft *edits = m->count ? calloc(m->count, sizeof *edits) : NULL;
    size_t count = 0;
    for (size_t i = 0; edits && i < m->count; i++) {
        MonitorRow *row = &m->rows[i];
        BOOL changed = monitor_individual_changed(row);
        if (!row->edit.enabled_changed && !row->edit.symbol_size_changed && !row->edit.wallpaper_changed &&
            !row->edit.reassign && !changed)
            continue;
        MonitorSettingsDraft *edit = &edits[count++];
        *edit = row->edit;
        edit->scene_changed = changed;
    }
    BOOL saved = (!m->count || edits) &&
        settings_save_monitor_drafts(write->ini, &m->shared, m->shared_choices, edits, count,
            m->share == m->saved_share ? -1 : m->share,
            shared_wallpaper == m->saved_shared_wallpaper ? -1 : (int)shared_wallpaper,
            NULL, &write->drafts);
    free(edits);
    return saved;
}

static const WCHAR *save_wallpaper(SettingsWrite *write) {
    SettingsMonitors *m = &write->monitors;
    unsigned wallpaper = write->wallpaper;
    WallpaperAction action = write->action;
    if (m->target_lost || m->selected >= m->active_count) {
        return L"Display disconnected. Choose another display or reopen Settings.";
    }
    MonitorRow *row = &m->rows[m->selected];
    BOOL shared = m->saved_share;
    unsigned assigned = shared ? m->saved_shared_wallpaper : row->saved_wallpaper;
    unsigned pending = shared ? m->shared_wallpaper : row->edit.profile.wallpaper_scene;
    if (shared != m->share || row->edit.reassign ||
        (action != WALLPAPER_SAVE_TUNING && pending != assigned && pending != wallpaper)) {
        return L"Save or undo the conflicting changes in Displays before switching wallpapers.";
    }
    BOOL save_scene = !wallpaper && action != WALLPAPER_RESTORE && !m->custom_scene;
    size_t entry = discover_wallpaper_entry(wallpaper);
    if (!desktop_displays_read(&write->displays)) return L"Could not check connected displays. Try again.";
    WallpaperChange change = {
        .action = action, .wallpaper = wallpaper, .expected_wallpaper = assigned,
        .shared = shared, .identity = row->display.identity, .displays = &write->displays,
        .scene = save_scene ? (shared ? &m->shared : &row->edit.draft) : NULL,
        .choices = shared ? m->shared_choices : row->edit.choices,
        .preferences = entry < discover_count() ? &write->drafts.entries[entry] : NULL,
        .camera = wallpaper == ID_DISCOVER_WORLD_WEATHER ? &write->camera : NULL
    };
    SettingsDraft individual;
    if (save_scene && !shared) {
        individual = row->edit.draft;
        individual.live.city = m->shared.live.city;
        individual.saved_live.city = m->shared.saved_live.city;
        change.scene = &individual;
    }
    WallpaperResult result = settings_save_wallpaper(write->ini, &change);
    if (result == WALLPAPER_SAVED) return NULL;
    return result == WALLPAPER_STALE
        ? L"The display or wallpaper changed. Check Displays or reopen Settings before trying again."
        : L"Could not save settings.ini. Your edits are still open. Try again.";
}

// Keep the submitted values for comparison, but read back the actual saved
// values, including unrelated changes made by another editor.
static void read_back(const WCHAR *ini, const WCHAR *profile, SettingsDraft *sent) {
    SettingsDraft disk = {0};
    sent->saved_choices = settings_read_scene_draft(ini, profile, &disk);
    sent->saved_live = disk.live;
    for (int i = 0; i < SETTING_COUNT; i++) {
        sent->values[i].saved = disk.values[i].draft;
        sent->values[i].saved_raw = disk.values[i].saved_raw;
    }
}

static BOOL writes_scene(const SettingsWrite *write) {
    return !write->wallpaper && write->action != WALLPAPER_RESTORE && !write->monitors.custom_scene;
}

void actions_write(SettingsWrite *write) {
    write->error = write->all ? (save_all(write) ? NULL :
        L"Could not save settings.ini. Your latest changes are still open in Settings.") : save_wallpaper(write);
    if (write->error) return;
    SettingsMonitors *m = &write->monitors;
    if (write->all || writes_scene(write)) {
        read_back(write->ini, NULL, &m->shared);
        for (size_t i = 0; i < m->count; i++) {
            MonitorRow *row = &m->rows[i];
            if (!row->initialized || (!write->all && (m->share || i != m->selected))) continue;
            WCHAR section[MONITOR_SECTION_LENGTH];
            monitor_profile_section(row->edit.profile.number, section, TRUE);
            if (row->edit.profile.number && GetPrivateProfileIntW(section, L"profile_initialized", 0, write->ini))
                read_back(write->ini, section, &row->edit.draft);
            else settings_remember_draft(&row->edit.draft, row->edit.choices);
        }
    }
    for (size_t i = 0; i < discover_count(); i++) {
        DiscoverPreferenceDraft *draft = &write->drafts.entries[i];
        if (draft->loaded && (write->all || i == discover_wallpaper_entry(write->wallpaper)))
            discover_read_preferences(&draft->saved, i, write->ini);
    }
}

// Move the saved baseline, never a later edit. This also rebases queued saves
// so reverting a field while the first write is pending still writes it back.
static void accept_draft(SettingsDraft *current, SettingsChoices *choices,
                         const SettingsDraft *sent, SettingsChoices submitted, BOOL scene_only) {
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (scene_only && settings_definitions[i].page == PAGE_SCREEN) continue;
        SettingValue *field = &current->values[i];
        const SettingValue *value = &sent->values[i];
        if (field->draft == value->draft && field->reset_requested == value->reset_requested) {
            field->draft = value->saved;
            field->reset_requested = FALSE;
        }
        field->saved = value->saved;
        field->saved_raw = value->saved_raw;
    }
    if (live_weather_same(&current->live, &sent->live)) current->live = sent->saved_live;
    current->saved_live = sent->saved_live;
    SettingsChoices disk = sent->saved_choices;
    if (choices->lights == submitted.lights) choices->lights = disk.lights;
    if (choices->size == submitted.size) choices->size = disk.size;
    if (choices->permanent_trails == submitted.permanent_trails) choices->permanent_trails = disk.permanent_trails;
    if (scene_only) {
        current->saved_choices.lights = disk.lights;
        current->saved_choices.size = disk.size;
        current->saved_choices.permanent_trails = disk.permanent_trails;
    } else {
        if (choices->wallpaper == submitted.wallpaper) choices->wallpaper = disk.wallpaper;
        if (choices->mouse == submitted.mouse) choices->mouse = disk.mouse;
        if (choices->automatic_updates == submitted.automatic_updates) choices->automatic_updates = disk.automatic_updates;
        current->saved_choices = disk;
    }
}

void actions_accept(const SettingsWrite *write, SettingsMonitors *m, DiscoverDrafts *drafts) {
    const SettingsMonitors *sent = &write->monitors;
    BOOL assign = !write->all && write->action != WALLPAPER_SAVE_TUNING;
    BOOL scene = writes_scene(write);
    if (write->all || (scene && sent->share))
        accept_draft(&m->shared, &m->shared_choices, &sent->shared, sent->shared_choices, !write->all);
    else if (scene) m->shared.saved_live.city = sent->shared.live.city;
    if (write->all) {
        m->saved_share = sent->share;
        m->saved_shared_wallpaper = sent->shared_wallpaper;
    } else {
        if (assign && sent->share) {
            if (m->shared_wallpaper == sent->shared_wallpaper) m->shared_wallpaper = write->wallpaper;
            m->saved_shared_wallpaper = write->wallpaper;
        }
        if (write->action == WALLPAPER_SET) {
            if (m->shared_choices.wallpaper == sent->shared_choices.wallpaper && !m->shared.saved_choices.wallpaper)
                m->shared_choices.wallpaper = TRUE;
            m->shared.saved_choices.wallpaper = TRUE;
        }
    }
    for (size_t i = 0; i < m->count; i++) {
        MonitorRow *row = &m->rows[i];
        for (size_t j = 0; j < sent->count; j++) {
            const MonitorRow *before = &sent->rows[j];
            if (!write->all && (sent->share || j != sent->selected)) continue;
            if (_wcsicmp(row->edit.profile.identity, before->edit.profile.identity)) continue;
            if (before->initialized && row->initialized && (write->all || scene))
                accept_draft(&row->edit.draft, &row->edit.choices,
                             &before->edit.draft, before->edit.choices, TRUE);
            if (write->all) {
                if (before->edit.enabled_changed) {
                    row->saved_enabled = before->edit.profile.enabled;
                    row->edit.enabled_changed = row->edit.profile.enabled != row->saved_enabled;
                }
                row->saved_symbol_size = before->edit.profile.symbol_size;
                row->edit.symbol_size_changed = row->edit.profile.symbol_size != row->saved_symbol_size;
                if (row->edit.reassign == before->edit.reassign) row->edit.reassign = 0;
            }
            if (write->all || assign) {
                if (assign && row->edit.profile.wallpaper_scene == before->edit.profile.wallpaper_scene)
                    row->edit.profile.wallpaper_scene = write->wallpaper;
                row->saved_wallpaper = assign ? write->wallpaper : before->edit.profile.wallpaper_scene;
                row->edit.wallpaper_changed = row->edit.profile.wallpaper_scene != row->saved_wallpaper;
            }
            break;
        }
    }
    for (size_t i = 0; i < discover_count(); i++) {
        const DiscoverPreferenceDraft *before = &write->drafts.entries[i];
        if (!before->loaded || (!write->all && i != discover_wallpaper_entry(write->wallpaper))) continue;
        DiscoverPreferenceDraft *current = &drafts->entries[i];
        current->saved = before->saved;
        for (size_t k = 0; k < ARRAYSIZE(current->edited.values); k++)
            if (current->edited.values[k] == before->edited.values[k])
                current->edited.values[k] = current->saved.values[k];
    }
}
