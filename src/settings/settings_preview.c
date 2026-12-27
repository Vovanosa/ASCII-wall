#include "settings_preview.h"
#include "settings_resources.h"
#include <stdlib.h>
#include <wchar.h>

typedef struct DiscoverPoster {
    HBITMAP image;
    BOOL loaded;
} DiscoverPoster;

typedef struct BouquetJob {
    LONG references, done;
    DiscoverPreferences input, pending;
    BOOL again;
    HBITMAP image;
    HWND timer_owner;
} BouquetJob;

static void release_bouquet(BouquetJob *job) {
    if (InterlockedDecrement(&job->references)) return;
    if (job->image) DeleteObject(job->image);
    free(job);
}

static DWORD WINAPI render_bouquet(void *context) {
    BouquetJob *job = context;
    job->image = discover_bouquet_preview(&job->input);
    GdiFlush();
    InterlockedExchange(&job->done, TRUE);
    PostMessageW(job->timer_owner, WM_BOUQUET_READY, 0, 0);
    release_bouquet(job);
    return 0;
}

void preview_clear_variant(SettingsPreview *preview) {
    if (preview->bouquet) {
        KillTimer(preview->bouquet->timer_owner, BOUQUET_TIMER);
        release_bouquet(preview->bouquet);
        preview->bouquet = NULL;
    }
    preview->bouquet_visible = FALSE;
    if (preview->variant) DeleteObject(preview->variant);
    preview->variant = NULL;
}

static void request_bouquet(SettingsPreview *preview, HWND window, DiscoverPreferences input) {
    BouquetJob *job = preview->bouquet;
    if (job) {
        job->pending = input;
        job->again = TRUE;
        return;
    }
    job = calloc(1, sizeof *job);
    if (!job) return;
    job->input = input;
    job->references = 2;
    job->timer_owner = window;
    if (!SetTimer(window, BOUQUET_TIMER, 100, NULL) ||
        !QueueUserWorkItem(render_bouquet, job, WT_EXECUTEDEFAULT)) {
        KillTimer(window, BOUQUET_TIMER);
        free(job);
        return;
    }
    preview->bouquet = job;
}

BOOL preview_bouquet_ready(SettingsPreview *preview, HWND window) {
    BouquetJob *job = preview->bouquet;
    if (!job || !InterlockedCompareExchange(&job->done, 0, 0)) return FALSE;
    KillTimer(window, BOUQUET_TIMER);
    preview->bouquet = NULL;
    BOOL publish = !job->again && job->image;
    if (publish) {
        if (preview->variant) DeleteObject(preview->variant);
        preview->variant = job->image;
        job->image = NULL;
    } else if (job->again) request_bouquet(preview, window, job->pending);
    release_bouquet(job);
    return publish;
}

void preview_variant(SettingsPreview *preview, HWND window, size_t entry, DiscoverPreferences *edited) {
    BOOL bouquet = discover_wallpaper_id(entry) == IDR_DISCOVER_BOUQUET;
    if (!bouquet || !preview->bouquet_visible) preview_clear_variant(preview);
    preview->bouquet_visible = bouquet;
    if (bouquet) request_bouquet(preview, window, *edited);
    else preview->variant = discover_variant_thumbnail(edited);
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

typedef struct PreviewJob {
    LONG references, done;
    SettingsDraft draft;
    SettingsChoices choices;
    HINSTANCE instance;
    HBITMAP image;
} PreviewJob;

static void release_preview(PreviewJob *job) {
    if (InterlockedDecrement(&job->references)) return;
    if (job->image) DeleteObject(job->image);
    free(job);
}

static void cancel_preview(SettingsPreview *preview) {
    if (preview->job) release_preview(preview->job);
    preview->job = NULL;
}

void preview_schedule(SettingsPreview *preview, HWND window) {
    cancel_preview(preview);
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

static DWORD WINAPI render_preview_job(void *context) {
    PreviewJob *job = context;
    PreviewInput input = { &job->draft, job->choices };
    job->image = campfire_preview(job->instance, &input);
    GdiFlush();
    InterlockedExchange(&job->done, TRUE);
    release_preview(job);
    return 0;
}

BOOL preview_render(SettingsPreview *preview, HWND window, HINSTANCE instance, const SettingsDraft *draft, SettingsChoices choices) {
    PreviewJob *job = calloc(1, sizeof *job);
    if (!job) return FALSE;
    job->references = 2;
    job->draft = *draft;
    job->choices = choices;
    job->instance = instance;
    if (!SetTimer(window, CAMPFIRE_PREVIEW_TIMER, 16, NULL) ||
        !QueueUserWorkItem(render_preview_job, job, WT_EXECUTEDEFAULT)) {
        KillTimer(window, CAMPFIRE_PREVIEW_TIMER);
        free(job);
        return FALSE;
    }
    preview->job = job;
    return TRUE;
}

// Only the current window's latest job can publish. Workers never touch controls.
BOOL preview_publish(SettingsPreview *preview, HWND window) {
    PreviewJob *job = preview->job;
    if (!job || !InterlockedCompareExchange(&job->done, 0, 0)) return FALSE;
    KillTimer(window, CAMPFIRE_PREVIEW_TIMER);
    HBITMAP next = job->image;
    job->image = NULL;
    cancel_preview(preview);
    if (!next) return FALSE;
    if (preview->snapshot) DeleteObject(preview->snapshot);
    preview->snapshot = next;
    return TRUE;
}

void preview_discard(SettingsPreview *preview, HWND window) {
    if (window && (preview->due || preview->job)) KillTimer(window, CAMPFIRE_PREVIEW_TIMER);
    cancel_preview(preview);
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
