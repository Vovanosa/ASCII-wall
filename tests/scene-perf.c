// Exercise the real host loop with private windows and offscreen presentation.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "../src/host/renderer.h"
#include "perf_counters.h"

static void present_offscreen(CellRenderer *renderer, HDC window_dc);
#define renderer_present present_offscreen
#include "../src/host/main.c"
#undef renderer_present

static const struct { const char *name; unsigned id; } scenes[] = {
    {"hanoi", IDR_DISCOVER_HANOI}, {"fractals", IDR_DISCOVER_FRACTALS},
    {"aquarium", IDR_DISCOVER_AQUARIUM}, {"ants", IDR_DISCOVER_ANTS},
    {"neon-grid", IDR_DISCOVER_NEON_GRID}, {"world", IDR_DISCOVER_WORLD},
    {"deep-sea", IDR_DISCOVER_DEEP_SEA}, {"bouquet", IDR_DISCOVER_BOUQUET}
};

typedef struct {
    WallpaperView view;
    HDC dc;
    HBITMAP bitmap;
    unsigned presents;
} Display;

static Display displays[4];
static int count, seconds, interact;
static double *samples;

static void require(BOOL ok, const char *message) {
    if (!ok) {
        fprintf(stderr, "perf: %s\n", message);
        exit(1);
    }
}

static int option(const char *name, int fallback, int low, int high) {
    const char *value = getenv(name);
    if (!value || !*value) return fallback;
    char *end;
    long n = strtol(value, &end, 10);
    if (*end || n < low || n > high) {
        fprintf(stderr, "%s must be %d..%d\n", name, low, high);
        exit(2);
    }
    return (int)n;
}

static double now_ms(void) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (t.QuadPart - g.t0.QuadPart) * 1000.0 / g.qpf.QuadPart;
}

static void present_offscreen(CellRenderer *renderer, HDC window_dc) {
    for (int i = 0; i < count; ++i) {
        Display *d = &displays[i];
        if (&d->view.renderer != renderer) continue;
        HGDIOBJ old = SelectObject(d->dc, renderer->font);
        require(old != NULL, "font selection failed");
        renderer_present(renderer, d->dc);
        SelectObject(d->dc, old);
        ++d->presents;
        return;
    }
    require(FALSE, "unexpected render target");
}

static void check_scene(WallpaperView *v) {
    require(v->runtime.running && v->runtime.lua && !v->runtime.error[0],
            v->runtime.error[0] ? v->runtime.error : "scene stopped");
}

static double switch_to(unsigned id) {
    double start = now_ms();
    for (WallpaperView *v = g.views; v; v = v->next) {
        v->wallpaper_scene = id;
        if (id) {
            size_t entry = discover_wallpaper_entry(id), n;
            const DiscoverOption *opts = discover_options(entry, &n);
            v->discover_preferences = (DiscoverPreferences){ .entry = entry };
            require(n <= DISCOVER_MAX_OPTIONS, "invalid option count");
            for (size_t j = 0; j < n; ++j) v->discover_preferences.values[j] = opts[j].default_value;
        }
        load_scene(v);
        check_scene(v);
        QueryPerformanceCounter(&v->previous_frame);
    }
    // World builds its first raster incrementally. Charge that work to startup.
    for (;;) {
        BOOL ready = TRUE;
        for (WallpaperView *v = g.views; v; v = v->next) {
            check_scene(v);
            if (world_awaiting_first_frame(v)) ready = FALSE;
        }
        if (ready) break;
        require(now_ms() - start < 120000, "world startup timed out");
        require(WaitForSingleObject(g.frame_timer, 2000) == WAIT_OBJECT_0, "startup timer stalled");
        tick();
    }
    for (WallpaperView *v = g.views; v; v = v->next)
        present_offscreen(&v->renderer, NULL);
    GdiFlush();
    return now_ms() - start;
}

static unsigned long long counters(MemoryCountersEx2 *m) {
    unsigned long long cpu;
    require(process_sample(GetCurrentProcess(), m, &cpu), "process counters unavailable");
    return cpu;
}

static int compare_ms(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void pointer(WallpaperView *v, double t) {
    SceneInput *p = &v->mouse.frame;
    double x = v->renderer.cols * (0.5 + 0.4 * sin(t * 2));
    double y = v->renderer.visible_rows * (0.5 + 0.4 * cos(t * 3));
    BOOL down = fmod(t, 2) < 1;
    p->dx = p->inside ? x - p->x : 0;
    p->dy = p->inside ? y - p->y : 0;
    p->vx = p->dx * g.fps;
    p->vy = p->dy * g.fps;
    p->pressed = down && !p->left_down;
    p->released = !down && p->left_down;
    if (p->pressed) { p->press_x = x; p->press_y = y; }
    if (down) { p->drag_x = x; p->drag_y = y; }
    p->inside = p->moved = TRUE;
    p->left_down = down;
    p->x = x;
    p->y = y;
}

static void playback(const char *name, double startup) {
    int n = 0, missed = 0;
    MemoryCountersEx2 m;
    for (int i = 0; i < count; ++i) displays[i].presents = 0;
    g.mouse_interactions = interact;
    set_running(TRUE);
    unsigned long long cpu = counters(&m);
    SIZE_T initial = m.base.PrivateUsage, peak = initial;
    double start = now_ms(), elapsed = 0;
    do {
        require(WaitForSingleObject(g.frame_timer, 2000) == WAIT_OBJECT_0, "frame timer stalled");
        if (interact) pointer(g.views, elapsed / 1000);
        double begin = now_ms();
        tick();
        GdiFlush();
        double cost = now_ms() - begin;
        require(n < seconds * 100, "unexpected timer frequency");
        samples[n++] = cost;
        missed += cost > 1000.0 / g.fps;
        for (WallpaperView *v = g.views; v; v = v->next) check_scene(v);
        if (n % g.fps == 0) {
            counters(&m);
            peak = max(peak, m.base.PrivateUsage);
        }
        elapsed = now_ms() - start;
    } while (elapsed < seconds * 1000);
    cpu = counters(&m) - cpu;
    for (int i = 0; i < count; ++i)
        require(displays[i].presents == n, "missing frame presentation");
    qsort(samples, n, sizeof *samples, compare_ms);
    printf("%s startup_ms=%.2f frames=%d wall_s=%.2f cpu_s=%.3f private_MiB(start/peak/end)=%.1f/%.1f/%.1f "
           "private_ws_MiB=%.1f frame_ms(p50/p95/p99)=%.2f/%.2f/%.2f over_budget=%d/%d\n",
           name, startup, n, elapsed / 1000, cpu / 1e7, initial / 1048576.,
           max(peak, m.base.PrivateUsage) / 1048576., m.base.PrivateUsage / 1048576.,
           m.private_working_set / 1048576., samples[(n-1)/2], samples[(95*n-1)/100],
           samples[(99*n-1)/100], missed, n);
    fflush(stdout);
    g.mouse_interactions = FALSE;
    for (WallpaperView *v = g.views; v; v = v->next) v->covered = TRUE;
    set_running(FALSE);
    require(!g.running, "covered views still running");
    // Cancellation can leave a previously signalled auto-reset timer ready.
    WaitForSingleObject(g.frame_timer, 0);
    cpu = counters(&m);
    tick();
    int idle_ms = max(500, 1000 / g.fps + 100);
    require(WaitForSingleObject(g.frame_timer, idle_ms) == WAIT_TIMEOUT, "covered timer fired");
    cpu = counters(&m) - cpu;
    for (int i = 0; i < count; ++i) {
        require(displays[i].presents == n, "covered view rendered");
        displays[i].view.covered = FALSE;
    }
    printf("%s covered_ms=%d cpu_ms=%.2f frames=0\n", name, idle_ms, cpu / 1e4);
    set_running(FALSE);
}

int wmain(void) {
    const char *name = getenv("PERF_SCENE");
    if (!name || !*name) name = "neon-grid";
    unsigned id = 0;
    for (size_t i = 0; i < ARRAYSIZE(scenes); ++i)
        if (!strcmp(name, scenes[i].name)) id = scenes[i].id;
    require(id != 0, "unknown PERF_SCENE (use a bundled Discover Lua filename without .lua)");
    int width = option("PERF_WIDTH", 1920, 320, 7680);
    int height = option("PERF_HEIGHT", 1080, 240, 4320);
    int symbol = option("PERF_SYMBOL", 12, 8, 32);
    seconds = option("PERF_SECONDS", 10, 1, 600);
    count = option("PERF_DISPLAYS", 1, 1, ARRAYSIZE(displays));
    interact = option("PERF_INPUT", 0, 0, 1);
    g.fps = option("PERF_FPS", 15, 1, 60);
    printf("offscreen %dx%d dpi=96 symbol=%d fps=%d seconds=%d displays=%d input=%d\n",
           width, height, symbol, g.fps, seconds, count, interact);
    samples = calloc(seconds * 100, sizeof *samples);
    QueryPerformanceFrequency(&g.qpf);
    QueryPerformanceCounter(&g.t0);
    wcscpy(g.scene, L"dist\\scenes\\campfire.lua");
    require(GetFullPathNameW(L"dist\\settings.ini", MAX_PATH, g.ini, NULL) < MAX_PATH && *g.ini &&
            GetFileAttributesW(g.ini) != INVALID_FILE_ATTRIBUTES, "missing dist/settings.ini");
    g.frame_timer = CreateWaitableTimerW(NULL, FALSE, NULL);
    HWND parent = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
    HDC screen = GetDC(NULL);
    require(samples && parent && screen && g.frame_timer, "fixture initialization failed");
    for (int i = 0; i < count; ++i) {
        Display *d = &displays[i];
        WallpaperView *v = &d->view;
        v->next = g.views;
        g.views = v;
        v->dpi = 96;
        v->symbol_size = symbol;
        v->display.bounds = v->display.work = (RECT){0, 0, width, height};
        v->window = CreateWindowW(L"STATIC", L"", WS_CHILD, 0, 0, width, height, parent, NULL, NULL, NULL);
        d->dc = CreateCompatibleDC(screen);
        d->bitmap = CreateCompatibleBitmap(screen, width, height);
        require(v->window && d->dc && d->bitmap && SelectObject(d->dc, d->bitmap), "display allocation failed");
        initialize_view(v);
    }
    ReleaseDC(NULL, screen);
    set_running(FALSE);
    playback("campfire", switch_to(0));
    HANDLE process = GetCurrentProcess();
    DWORD gdi = GetGuiResources(process, GR_GDIOBJECTS), user = GetGuiResources(process, GR_USEROBJECTS);
    MemoryCountersEx2 before, after;
    counters(&before);
    playback(name, switch_to(id));
    double back = switch_to(0);
    counters(&after);
    DWORD final_gdi = GetGuiResources(process, GR_GDIOBJECTS), final_user = GetGuiResources(process, GR_USEROBJECTS);
    printf("return_campfire_ms=%.2f GDI=%lu->%lu USER=%lu->%lu private_MiB=%.1f->%.1f\n",
           back, gdi, final_gdi, user, final_user, before.base.PrivateUsage/1048576., after.base.PrivateUsage/1048576.);
    require(final_gdi <= gdi && final_user <= user, "GUI resources grew after switch");
    for (int i = 0; i < count; ++i) {
        Display *d = &displays[i];
        CellRenderer *r = &d->view.renderer;
        require(!r->tiles && !r->raster && !r->glow && !r->cell_paint && !r->overlays,
                "Discover surface retained");
        release_cell_scene(&d->view);
        DeleteDC(d->dc);
        DeleteObject(d->bitmap);
    }
    DestroyWindow(parent);
    CloseHandle(g.frame_timer);
    free(samples);
    return 0;
}
