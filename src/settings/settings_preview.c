#include "settings_preview.h"
#include "settings_resources.h"
#include <stdlib.h>
#include <wchar.h>

typedef struct DiscoverPoster {
    HBITMAP image;
    BOOL loaded;
} DiscoverPoster;

void preview_clear_variant(SettingsPreview *preview) {
    if (preview->variant) DeleteObject(preview->variant);
    preview->variant = NULL;
}

void preview_variant(SettingsPreview *preview, size_t entry, DiscoverPreferences *edited) {
    preview_clear_variant(preview);
    if (discover_wallpaper_id(entry) == IDR_DISCOVER_BOUQUET)
        preview->variant = discover_bouquet_preview(edited);
    else
        preview->variant = discover_variant_thumbnail(edited);
}

HBITMAP preview_cached(const SettingsPreview *preview, size_t entry) {
    return entry < preview->poster_count ? preview->posters[entry].image : NULL;
}

HBITMAP preview_poster(SettingsPreview *preview, size_t entry) {
    if (!preview->posters) {
        size_t count = discover_count();
        preview->posters = calloc(count, sizeof *preview->posters);
        if (!preview->posters) return NULL;
        preview->poster_count = count;
    }
    if (entry >= preview->poster_count) return NULL;
    DiscoverPoster *poster = &preview->posters[entry];
    if (!poster->loaded) {
        poster->image = discover_thumbnail(entry);
        poster->loaded = TRUE;
    }
    return preview_cached(preview, entry);
}

HBITMAP preview_campfire_poster(SettingsPreview *preview, HINSTANCE instance, BOOL custom) {
    if (!preview->campfire && !custom)
        preview->campfire = LoadBitmapW(instance, MAKEINTRESOURCEW(IDB_CAMPFIRE));
    return preview->campfire;
}

void preview_schedule(SettingsPreview *preview, HWND window) {
    preview->due = GetTickCount64() + 500;
    if (!SetTimer(window, CAMPFIRE_PREVIEW_TIMER, 500, NULL))
        preview->due = 0;
}

BOOL preview_timer_ready(SettingsPreview *preview, HWND window) {
    // A previous WM_TIMER can still be queued when the debounce restarts.
    if (!preview->due) return FALSE;
    ULONGLONG now = GetTickCount64();
    if (now < preview->due) {
        SetTimer(window, CAMPFIRE_PREVIEW_TIMER, (UINT)(preview->due - now), NULL);
        return FALSE;
    }
    KillTimer(window, CAMPFIRE_PREVIEW_TIMER);
    preview->due = 0;
    return TRUE;
}

typedef struct {
    const SettingsDraft *draft;
    SettingsChoices choices;
} PreviewInput;

static BOOL preview_value(void *context, const WCHAR *key, double *value) {
    const PreviewInput *input = context;
    if (!wcscmp(key, L"tree_lights")) *value = input->choices.lights;
    else if (!wcscmp(key, L"ground_trace_permanent")) *value = input->choices.permanent_trails;
    else {
        for (int i = 0; i < SETTING_COUNT; i++) {
            if (wcscmp(key, settings_definitions[i].key)) continue;
            const SettingValue *field = &input->draft->values[i];
            // A clean slider may represent a more precise value on disk.
            *value = !field->reset_requested && field->draft == field->saved
                ? field->saved_raw : field->draft;
            return TRUE;
        }
        return FALSE;
    }
    return TRUE;
}

// Render one still using only the bundled script. No host state or INI writes.
static HBITMAP campfire_preview(HINSTANCE instance, PreviewInput *input_values) {
    HRSRC res = FindResourceW(instance, MAKEINTRESOURCEW(IDR_CAMPFIRE_PREVIEW), RT_RCDATA);
    if (!res) return NULL;
    const char *code = LockResource(LoadResource(instance, res));
    if (!code) return NULL;
    CellRenderer renderer = {0};
    SceneRuntime scene = { .renderer = &renderer, .read_value = preview_value, .value_context = input_values };
    RECT area = {0, 0, 640, 360};
    RenderTarget target = { .bounds = area, .work_area = area, .preview = TRUE, .dpi = 96, .symbol_size = 9 };
    HBITMAP result = NULL;
    if (scene_load_source(&scene, code, SizeofResource(instance, res), target)) {
        SceneInput input = {0};
        for (int frame = 0; frame < 4 && scene.running; frame++)
            scene_frame(&scene, 1 + frame / 15., 1 / 15., &input, FALSE);
        HDC screen = GetDC(NULL);
        HDC dc = CreateCompatibleDC(screen);
        if (screen && dc && scene.running) {
            result = CreateCompatibleBitmap(screen, area.right, area.bottom);
            HGDIOBJ old = result ? SelectObject(dc, result) : NULL;
            HGDIOBJ font = old ? SelectObject(dc, renderer.font) : NULL;
            if (font) {
                renderer_present(&renderer, dc);
                SelectObject(dc, font);
            }
            if (old) SelectObject(dc, old);
            if (!font && result) {
                DeleteObject(result);
                result = NULL;
            }
        }
        if (dc) DeleteDC(dc);
        if (screen) ReleaseDC(NULL, screen);
    }
    scene_close(&scene);
    renderer_destroy(&renderer);
    return result;
}

BOOL preview_render(SettingsPreview *preview, HINSTANCE instance, const SettingsDraft *draft, SettingsChoices choices) {
    PreviewInput input = { draft, choices };
    HBITMAP next = campfire_preview(instance, &input);
    if (!next) return FALSE;
    if (preview->snapshot) DeleteObject(preview->snapshot);
    preview->snapshot = next;
    return TRUE;
}

void preview_discard(SettingsPreview *preview, HWND window) {
    if (window && preview->due) KillTimer(window, CAMPFIRE_PREVIEW_TIMER);
    preview->due = 0;
    if (!preview->snapshot) return;
    DeleteObject(preview->snapshot);
    preview->snapshot = NULL;
}

void preview_close(SettingsPreview *preview, HWND window) {
    preview_discard(preview, window);
    preview_clear_variant(preview);
    if (preview->campfire) DeleteObject(preview->campfire);
    for (size_t i = 0; i < preview->poster_count; i++)
        if (preview->posters[i].image) DeleteObject(preview->posters[i].image);
    free(preview->posters);
    *preview = (SettingsPreview){0};
}
