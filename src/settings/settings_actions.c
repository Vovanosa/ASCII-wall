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

static void commit_new_world(SettingsLibrary *library) {
    if (library->new_world_pending) {
        discover_new_world();
        library->new_world_pending = FALSE;
    }
}

SettingsSaveResult actions_save_all(const WCHAR *ini, SettingsMonitors *m, SettingsLibrary *library,
                                    SettingsRegistration *registration, BOOL startup, BOOL screensaver) {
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
        settings_save_monitor_drafts(ini, &m->shared, m->shared_choices, edits, count,
            m->share == m->saved_share ? -1 : m->share,
            shared_wallpaper == m->saved_shared_wallpaper ? -1 : (int)shared_wallpaper,
            NULL, &library->drafts);
    free(edits);
    if (!saved) return (SettingsSaveResult){0};

    SettingsSaveResult result = { TRUE, TRUE, TRUE };
    if (startup != registration->startup) {
        result.startup_saved = registration->set_startup && registration->set_startup(startup);
        if (result.startup_saved) registration->startup = startup;
    }
    if (screensaver != registration->screensaver) {
        result.screensaver_saved = registration->set_screensaver && registration->set_screensaver(screensaver);
        if (result.screensaver_saved) registration->screensaver = screensaver;
    }
    commit_new_world(library);
    return result;
}

SettingsChoices actions_merge_scene(const WCHAR *ini, SettingsMonitors *m, SettingsDraft *scene,
                                     SettingsChoices pending) {
    // Refresh only the scene. The draft's engine fields may still have unsaved edits.
    SettingsDraft saved;
    WCHAR section[MONITOR_SECTION_LENGTH];
    const WCHAR *profile = NULL;
    if (!m->share && m->selected < m->active_count) {
        unsigned number = m->rows[m->selected].edit.profile.number;
        if (number) {
            monitor_profile_section(number, section, TRUE);
            profile = section;
        }
    }
    SettingsChoices choices = settings_read_scene_draft(ini, profile, &saved);
    settings_remember_draft(&saved, choices);
    for (int i = 0; i < SETTING_COUNT; i++)
        if (settings_definitions[i].page != PAGE_SCREEN) scene->values[i] = saved.values[i];
    scene->live = scene->saved_live = saved.live;
    m->shared.live.city = m->shared.saved_live.city = saved.live.city;
    scene->saved_choices.size = choices.size;
    scene->saved_choices.lights = choices.lights;
    scene->saved_choices.permanent_trails = choices.permanent_trails;
    pending.size = choices.size;
    pending.lights = choices.lights;
    pending.permanent_trails = choices.permanent_trails;
    return pending;
}

SettingsApplyResult actions_apply(const WCHAR *ini, SettingsMonitors *m, SettingsLibrary *library,
                                  SettingsDraft *scene, SettingsChoices choices, unsigned wallpaper,
                                  WallpaperAction action, BOOL mode_changed) {
    if (m->target_lost || m->selected >= m->active_count) {
        return (SettingsApplyResult){ .error = L"Display disconnected. Choose another display or reopen Settings." };
    }
    MonitorRow *row = &m->rows[m->selected];
    BOOL shared = m->saved_share;
    unsigned assigned = shared ? m->saved_shared_wallpaper : row->saved_wallpaper;
    unsigned pending = shared ? m->shared_wallpaper : row->edit.profile.wallpaper_scene;
    if (shared != m->share || row->edit.reassign ||
        (action != WALLPAPER_SAVE_TUNING && pending != assigned && pending != wallpaper)) {
        return (SettingsApplyResult){ .error = L"Save or undo the conflicting changes in Displays before switching wallpapers." };
    }
    if (mode_changed) {
        return (SettingsApplyResult){ .error = L"Display mode changed. Check Displays and try again." };
    }
    BOOL save_scene = !wallpaper && action != WALLPAPER_RESTORE && !m->custom_scene;
    size_t entry = discover_wallpaper_entry(wallpaper);
    DiscoverPreferenceDraft *draft = entry < discover_count() ? &library->drafts.entries[entry] : NULL;
    WeatherCamera camera;
    if (wallpaper == ID_DISCOVER_WORLD_WEATHER && !weather_map_camera(library->weather_map, &camera)) {
        return (SettingsApplyResult){ .error = L"Wait for the map to open before setting the wallpaper." };
    }
    DesktopDisplays displays;
    if (!desktop_displays_read(&displays)) {
        return (SettingsApplyResult){ .error = L"Could not check connected displays. Try again." };
    }
    WallpaperChange change = {
        .action = action, .wallpaper = wallpaper, .expected_wallpaper = assigned,
        .shared = shared, .identity = row->display.identity, .displays = &displays,
        .scene = save_scene ? scene : NULL, .choices = choices, .preferences = draft,
        .camera = wallpaper == ID_DISCOVER_WORLD_WEATHER ? &camera : NULL
    };
    WallpaperResult result = settings_save_wallpaper(ini, &change);
    desktop_displays_free(&displays);
    if (result != WALLPAPER_SAVED) {
        return (SettingsApplyResult){ .error = result == WALLPAPER_STALE
            ? L"The display or wallpaper changed. Check Displays or reopen Settings before trying again."
            : L"Could not save settings.ini. Your edits are still open. Try again." };
    }

    SettingsApplyResult applied = { .merge_scene = save_scene };
    if (draft && draft->loaded) {
        discover_read_preferences(&draft->saved, entry, ini);
        if (memcmp(draft->saved.values, draft->edited.values, sizeof draft->edited.values)) {
            draft->edited = draft->saved;
            applied.refresh_options = library->entry == entry;
        }
    }
    if (wallpaper == IDR_DISCOVER_WORLD) commit_new_world(library);
    if (action != WALLPAPER_SAVE_TUNING) {
        if (shared) m->shared_wallpaper = m->saved_shared_wallpaper = wallpaper;
        else row->edit.wallpaper_changed = FALSE;
    }
    if (action == WALLPAPER_SET) {
        applied.enable_wallpaper = !m->shared.saved_choices.wallpaper;
        m->shared.saved_choices.wallpaper = scene->saved_choices.wallpaper = TRUE;
    }
    return applied;
}
