#define WIN32_LEAN_AND_MEAN
#include "renderer.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// COLORREF uses 24 bits for RGB. Keep the UTF-16 glyph in the two spare bytes.
typedef struct RenderCell {
    DWORD ink, paper;
} Cell;

enum { RGB_MASK = 0x00ffffff };

static Cell make_cell(WCHAR ch, COLORREF fg, COLORREF bg) {
    return (Cell){(fg & RGB_MASK) | ((DWORD)(ch & 0xff) << 24),
                  (bg & RGB_MASK) | ((DWORD)(ch & 0xff00) << 16)};
}

static WCHAR cell_char(const Cell *cell) {
    return (WCHAR)((cell->ink >> 24) | ((cell->paper >> 16) & 0xff00));
}

typedef struct TileSurface {
    HDC dc;
    HBITMAP image;
    DWORD *pixels;
    int stride, columns, tile_pixels, screen_tile_width, screen_tile_height;
    DWORD groove;
    RECT dirty;
} TileSurface;

enum { MAX_TILE_PIXELS = 5, TILE_CACHE_BYTES = 1600000 };

typedef struct RasterSurface {
    HDC dc;
    HBITMAP image;
    char *pixels;
    int width, height;
    RECT dirty;
} RasterSurface;

typedef struct GlowSurface {
    HDC samples_dc, strip_dc;
    HBITMAP samples_image, strip_image;
    DWORD *samples, *previous, *strip;
    unsigned char *damage;
    unsigned char *glyphs;
    BOOL ascii_only;
    int step, width, height;
} GlowSurface;

enum { GLOW_MAX_SAMPLES = 448, GLOW_RAMP_STEPS = 256, GLOW_STRIP_ROWS = 3 };

enum { CELL_PAINT_MIN_SLOTS = 48, CELL_PAINT_SLOTS = 128, CELL_PAINT_BYTES = 384 * 1024, CELL_PAINT_VARIANTS = 4 };

typedef struct CellPaintCache {
    HDC glyph_dc, row_dc;
    HBITMAP glyph_image, row_image;
    DWORD *glyph, *row, *tiles;
    size_t slots;
    Cell keys[CELL_PAINT_SLOTS];
    BOOL occupied[CELL_PAINT_SLOTS];
} CellPaintCache;

static void free_cell_paint(CellRenderer *renderer) {
    CellPaintCache *cache = renderer->cell_paint;
    if (!cache) return;
    if (cache->glyph_dc) DeleteDC(cache->glyph_dc);
    if (cache->row_dc) DeleteDC(cache->row_dc);
    if (cache->glyph_image) DeleteObject(cache->glyph_image);
    if (cache->row_image) DeleteObject(cache->row_image);
    free(cache->tiles);
    free(cache);
    renderer->cell_paint = NULL;
}

void renderer_end_cell_paint(CellRenderer *renderer) {
    free_cell_paint(renderer);
    renderer->cache_cell_paint = FALSE;
}

static void free_glow(GlowSurface *surface) {
    if (!surface) return;
    if (surface->samples_dc) DeleteDC(surface->samples_dc);
    if (surface->strip_dc) DeleteDC(surface->strip_dc);
    if (surface->samples_image) DeleteObject(surface->samples_image);
    if (surface->strip_image) DeleteObject(surface->strip_image);
    free(surface->previous);
    free(surface->damage);
    free(surface->glyphs);
    free(surface);
}

void renderer_end_glow(CellRenderer *renderer) {
    if (!renderer->glow) return;
    free_glow(renderer->glow);
    renderer->glow = NULL;
    renderer->full_redraw = TRUE;
}

// A DC created with NULL becomes invalid when the creating thread exits.
// Persistent scene surfaces may outlive the worker preparing their first frame.
static HDC surface_dc(void) {
    HDC screen = GetDC(NULL);
    if (!screen) return NULL;
    HDC dc = CreateCompatibleDC(screen);
    ReleaseDC(NULL, screen);
    return dc;
}

static HBITMAP select_dib(HDC dc, int width, int height, void **pixels) {
    BITMAPINFO info = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER),
        .biWidth = width, .biHeight = -height, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB }};
    HBITMAP image = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, pixels, NULL, 0);
    if (image && !SelectObject(dc, image)) {
        DeleteObject(image);
        return NULL;
    }
    return image;
}

static unsigned char *make_glow_glyphs(CellRenderer *renderer) {
    int cw = renderer->cell_width, ch = renderer->cell_height;
    size_t area = (size_t)cw * ch;
    unsigned char *glyphs = area <= SIZE_MAX / 128 ? malloc(128 * area) : NULL;
    if (!glyphs) return NULL;
    HDC dc = CreateCompatibleDC(NULL);
    void *bits = NULL;
    HBITMAP image = dc ? select_dib(dc, cw, ch, &bits) : NULL;
    BOOL ready = image && bits && SelectObject(dc, renderer->font);
    if (ready) {
        SetBkColor(dc, RGB(0, 0, 0));
        SetTextColor(dc, RGB(255, 255, 255));
        RECT cell = {0, 0, cw, ch};
        const DWORD *pixels = bits;
        for (WCHAR glyph = 33; glyph <= 126; glyph++) {
            if (!ExtTextOutW(dc, 0, 0, ETO_OPAQUE | ETO_CLIPPED, &cell, &glyph, 1, renderer->dx) ||
                !GdiFlush()) {
                ready = FALSE;
                break;
            }
            for (size_t i = 0; i < area; i++)
                glyphs[glyph * area + i] = (unsigned char)((pixels[i] >> 8) & 255);
        }
    }
    if (dc) DeleteDC(dc);
    if (image) DeleteObject(image);
    if (!ready) {
        free(glyphs);
        return NULL;
    }
    return glyphs;
}

BOOL renderer_begin_glow(CellRenderer *renderer) {
    GlowSurface *surface = renderer->glow;
    if (!renderer->back || renderer->raster || renderer->tiles || renderer->overlays) return FALSE;
    if (!surface) {
        surface = calloc(1, sizeof *surface);
        if (!surface) return FALSE;
        int width = renderer->target_width, height = renderer->target_height;
        surface->step = max(5, (max(width, height) - 1) / GLOW_MAX_SAMPLES + 1);
        surface->width = (width - 1) / surface->step + 1;
        surface->height = (height - 1) / surface->step + 1;
        surface->previous = calloc((size_t)surface->width * surface->height, sizeof(DWORD));
        surface->damage = malloc((size_t)renderer->cols * renderer->rows);
        surface->samples_dc = surface_dc();
        surface->strip_dc = surface_dc();
        void *samples = NULL, *strip = NULL;
        if (surface->samples_dc)
            surface->samples_image = select_dib(surface->samples_dc, surface->width, surface->height, &samples);
        if (surface->strip_dc)
            surface->strip_image = select_dib(surface->strip_dc, width, renderer->cell_height * GLOW_STRIP_ROWS, &strip);
        if (!surface->previous || !surface->damage || !surface->samples_image || !samples ||
            !surface->strip_image || !strip) {
            free_glow(surface);
            return FALSE;
        }
        surface->samples = samples;
        surface->strip = strip;
        surface->glyphs = make_glow_glyphs(renderer);
        SetStretchBltMode(surface->strip_dc, COLORONCOLOR);
        SetBkMode(surface->strip_dc, TRANSPARENT);
        renderer->glow = surface;
        renderer->full_redraw = TRUE;
    }
    surface->ascii_only = surface->glyphs != NULL;
    COLORREF color = renderer->style.background;
    DWORD pixel = (DWORD)GetRValue(color) << 16 | (DWORD)GetGValue(color) << 8 | GetBValue(color);
    for (int i = 0; i < surface->width * surface->height; i++) surface->samples[i] = pixel;
    return TRUE;
}

static DWORD add_light(DWORD rgb, DWORD light) {
    DWORD rb = (rgb & 0x00ff00ff) + (light & 0x00ff00ff);
    DWORD g = (rgb & 0x0000ff00) + (light & 0x0000ff00);
    // The unused bits above each channel catch its carry before saturation.
    DWORD rb_carry = rb & 0x01000100, g_carry = g & 0x00010000;
    rb |= rb_carry - (rb_carry >> 8);
    g |= g_carry - (g_carry >> 8);
    return (rb & 0x00ff00ff) | (g & 0x0000ff00);
}

void renderer_glow_light(CellRenderer *renderer, double x, double y, double rx, double ry,
                         COLORREF color, double strength, double core_radius, double core_strength) {
    GlowSurface *surface = renderer->glow;
    if (!surface || !isfinite(x) || !isfinite(y) || !isfinite(rx) || !isfinite(ry) ||
        !isfinite(strength) || rx <= 0 || ry <= 0 || strength <= 0) return;
    double sx = (double)renderer->cell_width / surface->step;
    double sy = (double)renderer->cell_height / surface->step;
    x *= sx; y *= sy; rx *= sx; ry *= sy;
    if (!isfinite(x) || !isfinite(y) || !isfinite(rx) || !isfinite(ry) || rx <= 0 || ry <= 0) return;
    int left = (int)max(0, min(surface->width, x - rx));
    int right = (int)max(0, min(surface->width, x + rx + 1));
    int top = (int)max(0, min(surface->height, y - ry));
    int bottom = (int)max(0, min(surface->height, y + ry + 1));
    if (left >= right || top >= bottom) return;

    // Map distance to RGB once per light, including its optional brighter core.
    DWORD ramp[GLOW_RAMP_STEPS];
    strength = min(1.0, strength);
    double core_ratio = isfinite(core_radius) ? max(0.01, min(1.0, core_radius)) : 0.01;
    double core_scale = 1 / (core_ratio * core_ratio);
    core_strength = isfinite(core_strength) ? max(0, min(1.0, core_strength)) : 0;
    for (int i = 0; i < GLOW_RAMP_STEPS; i++) {
        double edge = i / (double)(GLOW_RAMP_STEPS - 1);
        double core = max(0, 1 - (1 - edge) * core_scale);
        double light = min(1.0, strength * edge * edge * edge + core_strength * core * core * core);
        ramp[i] = (DWORD)(GetRValue(color) * light) << 16 |
                  (DWORD)(GetGValue(color) * light) << 8 | (DWORD)(GetBValue(color) * light);
    }

    double dx2[GLOW_MAX_SAMPLES];
    for (int col = left; col < right; col++) {
        double dx = (col + 0.5 - x) / rx;
        dx2[col] = dx * dx;
    }
    for (int row = top; row < bottom; row++) {
        double dy = (row + 0.5 - y) / ry;
        double falloff_y = 1 - dy * dy;
        if (falloff_y <= 0) continue;
        DWORD *pixels = surface->samples + row * surface->width;
        double half = rx * sqrt(falloff_y);
        int first = (int)max(left, min(right, ceil(x - half - 0.5)));
        int end = (int)max(first, min(right, floor(x + half + 0.5)));
        for (int col = first; col < end; col++) {
            double falloff = max(0, falloff_y - dx2[col]);
            int index = (int)(falloff * (GLOW_RAMP_STEPS - 1) + 0.5);
            pixels[col] = add_light(pixels[col], ramp[index]);
        }
    }
}

static void free_raster(RasterSurface *surface) {
    if (!surface) return;
    if (surface->dc) DeleteDC(surface->dc);
    if (surface->image) DeleteObject(surface->image);
    free(surface);
}

void renderer_end_raster(CellRenderer *renderer) {
    if (!renderer->raster) return;
    free_raster(renderer->raster);
    renderer->raster = NULL;
    renderer->full_redraw = TRUE;
}

BOOL renderer_set_raster(CellRenderer *renderer, int width, int height, const char *pixels) {
    RasterSurface *surface = renderer->raster;
    size_t bytes = (size_t)width * height * 4;
    if (!surface || surface->width != width || surface->height != height) {
        RasterSurface *new_surface = calloc(1, sizeof *surface);
        if (!new_surface) return FALSE;
        BITMAPINFO info = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = width,
            .biHeight = -height, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
        void *destination = NULL;
        new_surface->dc = surface_dc();
        new_surface->image = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &destination, NULL, 0);
        if (!new_surface->dc || !new_surface->image || !destination ||
            !SelectObject(new_surface->dc, new_surface->image)) {
            free_raster(new_surface);
            return FALSE;
        }
        new_surface->pixels = destination;
        new_surface->width = width;
        new_surface->height = height;
        free_raster(surface);
        renderer->raster = surface = new_surface;
        renderer_end_tiles(renderer);
        renderer_end_glow(renderer);
        memcpy(surface->pixels, pixels, bytes);
        renderer->full_redraw = TRUE;
        return TRUE;
    }
    RECT dirty = {width, height, 0, 0};
    size_t stride = (size_t)width * 4;
    for (int y = 0; y < height; y++) {
        const char *source = pixels + y * stride;
        char *destination = surface->pixels + y * stride;
        if (!memcmp(source, destination, stride)) continue;
        int left = 0, right = width;
        while (!memcmp(source + left * 4, destination + left * 4, 4)) left++;
        while (!memcmp(source + (right - 1) * 4, destination + (right - 1) * 4, 4)) right--;
        dirty.left = min(dirty.left, left);
        dirty.right = max(dirty.right, right);
        dirty.top = min(dirty.top, y);
        dirty.bottom = y + 1;
        memcpy(destination + left * 4, source + left * 4, (size_t)(right - left) * 4);
    }
    if (!IsRectEmpty(&dirty)) UnionRect(&surface->dirty, &surface->dirty, &dirty);
    return TRUE;
}

void renderer_end_tiles(CellRenderer *renderer) {
    TileSurface *surface = renderer->tiles;
    if (!surface) return;
    if (surface->dc) DeleteDC(surface->dc);
    if (surface->image) DeleteObject(surface->image);
    free(surface);
    renderer->tiles = NULL;
    renderer->full_redraw = TRUE;
}

BOOL renderer_begin_tiles(CellRenderer *renderer, int span, DWORD groove) {
    if (span < 1 || span > 8 || renderer->cols <= 0 || renderer->rows <= 0 ||
        renderer->cell_width <= 0 || renderer->cell_height <= 0 ||
        renderer->cols > INT_MAX / renderer->cell_width ||
        renderer->rows > INT_MAX / renderer->cell_height ||
        span > INT_MAX / renderer->cell_width) return FALSE;
    renderer_end_tiles(renderer);
    renderer_end_raster(renderer);
    renderer_end_glow(renderer);
    TileSurface *surface = calloc(1, sizeof *surface);
    if (!surface) return FALSE;
    renderer->tiles = surface;
    surface->columns = (renderer->cols - 1) / span + 1;
    surface->screen_tile_width = span * renderer->cell_width;
    surface->screen_tile_height = renderer->cell_height;
    size_t pixels_per_tile = TILE_CACHE_BYTES / sizeof(DWORD) / surface->columns / renderer->rows;
    if (!pixels_per_tile || surface->columns > INT_MAX / surface->screen_tile_width) {
        renderer_end_tiles(renderer);
        return FALSE;
    }
    // Use the finest tile raster that fits the per-display bitmap budget.
    int tile_pixels = MAX_TILE_PIXELS;
    while ((size_t)(tile_pixels * tile_pixels) > pixels_per_tile) --tile_pixels;
    surface->tile_pixels = tile_pixels;
    int width = surface->columns * tile_pixels;
    int height = renderer->rows * tile_pixels;
    surface->stride = width;
    surface->groove = groove;
    BITMAPINFO info = { .bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = width, .biHeight = -height,
        .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB} };
    void *pixels = NULL;
    surface->dc = surface_dc();
    surface->image = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    if (!surface->dc || !surface->image || !pixels || !SelectObject(surface->dc, surface->image)) {
        renderer_end_tiles(renderer);
        return FALSE;
    }
    surface->pixels = pixels;
    for (size_t i = 0, count = (size_t)surface->stride * height; i < count; ++i)
        surface->pixels[i] = groove;
    renderer->full_redraw = TRUE;
    return TRUE;
}

void renderer_put_tile(CellRenderer *renderer, int index, DWORD color) {
    TileSurface *surface = renderer->tiles;
    if (!surface || index < 0 || index >= surface->columns * renderer->rows) return;
    int col = index % surface->columns;
    int row_index = index / surface->columns;
    int pixels = surface->tile_pixels;
    int left = col * pixels;
    int top = row_index * pixels;
    // Soften the single-pixel gutter when the compact raster is scaled up.
    DWORD edge = ((color & 0x00fcfcfc) >> 2) + 3 * ((surface->groove & 0x00fcfcfc) >> 2);
    DWORD *base = surface->pixels + (size_t)top * surface->stride + left;
    if (pixels == 1) {
        *base = color;
    } else {
        int body = pixels - 1;
        for (int y = 0; y < body; ++y) {
            DWORD *row = base + (size_t)y * surface->stride;
            for (int x = 0; x < body; ++x) row[x] = color;
            row[body] = edge;
        }
        DWORD *bottom = base + (size_t)body * surface->stride;
        for (int x = 0; x < body; ++x) bottom[x] = edge;
        bottom[body] = surface->groove;
    }
    if (surface->dirty.right == 0) {
        surface->dirty = (RECT){col, row_index, col + 1, row_index + 1};
    } else {
        surface->dirty.left = min(surface->dirty.left, col);
        surface->dirty.top = min(surface->dirty.top, row_index);
        surface->dirty.right = max(surface->dirty.right, col + 1);
        surface->dirty.bottom = max(surface->dirty.bottom, row_index + 1);
    }
}

static void present_tiles(CellRenderer *renderer, HDC dc) {
    TileSurface *surface = renderer->tiles;
    RECT dirty = renderer->full_redraw ? (RECT){0, 0, surface->columns, renderer->rows} : surface->dirty;
    if (IsRectEmpty(&dirty)) return;
    int width = dirty.right - dirty.left, height = dirty.bottom - dirty.top;
    int sx = surface->screen_tile_width, sy = surface->screen_tile_height;
    int pixels = surface->tile_pixels;
    int stretch_mode = SetStretchBltMode(dc, COLORONCOLOR);
    BOOL painted = StretchBlt(dc, dirty.left * sx, dirty.top * sy, width * sx, height * sy,
        surface->dc, dirty.left * pixels, dirty.top * pixels,
        width * pixels, height * pixels, SRCCOPY);
    if (stretch_mode) SetStretchBltMode(dc, stretch_mode);
    if (painted) {
        // Finish reading the DIB before Lua writes the next frame into it.
        GdiFlush();
        SetRectEmpty(&surface->dirty);
        renderer->full_redraw = FALSE;
    }
}

void renderer_put(CellRenderer *renderer, int x, int y, WCHAR ch, COLORREF fg, COLORREF bg) {
    if (x < 0 || y < 0 || x >= renderer->cols || y >= renderer->rows) return;
    int index = y * renderer->cols + x;
    renderer->back[index] = make_cell(ch, fg, bg);
    if (renderer->glow && ch != L' ' && (ch < 33 || ch > 126)) renderer->glow->ascii_only = FALSE;
    if (renderer->overlays) renderer->overlays[index] = (Cell){0};
}

BOOL renderer_overlay(CellRenderer *renderer, int x, int y, WCHAR ch, COLORREF fg) {
    if (x < 0 || y < 0 || x >= renderer->cols || y >= renderer->rows) return TRUE;
    if (!renderer->overlays) {
        size_t count = (size_t)renderer->cols * renderer->rows;
        if (count > SIZE_MAX / sizeof(Cell) / 2) return FALSE;
        renderer->overlays = calloc(count * 2, sizeof(Cell));
        if (!renderer->overlays) return FALSE;
    }
    renderer->overlays[y * renderer->cols + x] = ch ? make_cell(ch, fg, 0) : (Cell){0};
    return TRUE;
}

void renderer_end_overlays(CellRenderer *renderer) {
    if (!renderer->overlays) return;
    free(renderer->overlays);
    renderer->overlays = NULL;
    renderer->full_redraw = TRUE;
}

static BOOL same(const Cell *a, const Cell *b) {
    return a->ink == b->ink && a->paper == b->paper;
}

static BOOL changed_at(const Cell *back, const Cell *front,
                       const Cell *overlays, const Cell *previous, int x) {
    return !same(&back[x], &front[x]) || (overlays && !same(&overlays[x], &previous[x]));
}

static const Cell *run_ink(const Cell *cell, const Cell *overlays, int x) {
    return overlays && cell_char(&cell[x]) == L' ' && cell_char(&overlays[x])
        ? &overlays[x] : &cell[x];
}

static int source_alignment(int source, int destination) {
    int a = source, b = destination;
    while (b) {
        int remainder = a % b;
        a = b;
        b = remainder;
    }
    return source / a;
}

static void present_raster(CellRenderer *renderer, HDC dc) {
    RasterSurface *surface = renderer->raster;
    if (!renderer->full_redraw && IsRectEmpty(&surface->dirty)) return;
    int width = surface->width, height = surface->height;
    int target_width = renderer->target_width, target_height = renderer->target_height;
    RECT source = {0, 0, width, height};
    if (!renderer->full_redraw) {
        // Keep the original scaling ratio and sample alignment in the changed rectangle.
        int x_alignment = source_alignment(width, target_width);
        int y_alignment = source_alignment(height, target_height);
        RECT d = surface->dirty;
        source = (RECT){d.left / x_alignment * x_alignment, d.top / y_alignment * y_alignment,
            (d.right + x_alignment - 1) / x_alignment * x_alignment,
            (d.bottom + y_alignment - 1) / y_alignment * y_alignment};
    }
    int x = (int)((int64_t)source.left * target_width / width);
    int y = (int)((int64_t)source.top * target_height / height);
    int region_width = source.right - source.left, region_height = source.bottom - source.top;
    int previous = SetStretchBltMode(dc, COLORONCOLOR);
    BOOL painted = StretchBlt(dc, x, y, (int)((int64_t)region_width * target_width / width),
        (int)((int64_t)region_height * target_height / height), surface->dc, source.left, source.top,
        region_width, region_height, SRCCOPY);
    if (previous) SetStretchBltMode(dc, previous);
    if (painted) {
        GdiFlush();
        renderer->full_redraw = FALSE;
        SetRectEmpty(&surface->dirty);
    }
}

/* Малює лише змінені клітинки, групуючи їх у «пробіги» з однаковими кольорами */
static void mark_glow_damage(CellRenderer *renderer, GlowSurface *surface) {
    int step = surface->step, cw = renderer->cell_width, ch = renderer->cell_height;
    int cols = renderer->cols;
    memset(surface->damage, 0, (size_t)cols * renderer->rows);
    for (int y = 0; y < surface->height; y++) {
        int offset = y * surface->width;
        DWORD *previous = surface->previous + offset;
        const DWORD *current = surface->samples + offset;
        int first_row = y * step / ch;
        int last_row = min(renderer->rows - 1, ((y + 1) * step - 1) / ch);
        for (int x = 0; x < surface->width;) {
            if (previous[x] == current[x]) { x++; continue; }
            int first = x;
            do { x++; } while (x < surface->width && previous[x] != current[x]);
            int left = first * step / cw;
            int right = min(cols - 1, (x * step - 1) / cw);
            for (int row = first_row; row <= last_row; row++)
                memset(surface->damage + row * cols + left, 1, (size_t)(right - left + 1));
        }
    }
}

static DWORD dib_color(COLORREF color) {
    return (DWORD)GetRValue(color) << 16 | (DWORD)GetGValue(color) << 8 | GetBValue(color);
}

static void compose_ascii_glow(const CellRenderer *renderer, GlowSurface *surface,
                               int y, int rows, int first, int end) {
    int cw = renderer->cell_width, ch = renderer->cell_height, step = surface->step;
    int width = renderer->target_width, left = first * cw, right = min(end * cw, width);
    int top = y * ch, height = min(rows * ch, renderer->target_height - top);
    for (int line = 0; line < height; line++) {
        int sy = (top + line) / step;
        DWORD *destination = surface->strip + (size_t)line * width;
        if (line && sy == (top + line - 1) / step) {
            memcpy(destination + left, destination + left - width, (size_t)(right - left) * sizeof(DWORD));
            continue;
        }
        const DWORD *source = surface->samples + sy * surface->width;
        for (int x = left; x < right;) {
            int sx = x / step, next = min(right, (sx + 1) * step);
            DWORD pixel = source[sx];
            do { destination[x++] = pixel; } while (x < next);
        }
    }

    size_t area = (size_t)cw * ch;
    for (int r = 0; r < rows; r++) {
        const Cell *row = renderer->back + (y + r) * renderer->cols;
        int lines = min(ch, height - r * ch);
        for (int x = first; x < end; x++) {
            WCHAR glyph = cell_char(&row[x]);
            COLORREF paper = row[x].paper & RGB_MASK;
            BOOL opaque = paper != renderer->style.background;
            if (glyph == L' ' && !opaque) continue;
            const unsigned char *mask = glyph >= 33 && glyph <= 126 ? surface->glyphs + glyph * area : NULL;
            DWORD ink = dib_color(row[x].ink), bg = dib_color(paper);
            int columns = min(cw, right - x * cw);
            for (int iy = 0; iy < lines; iy++) {
                DWORD *pixels = surface->strip + (size_t)(r * ch + iy) * width + x * cw;
                for (int ix = 0; ix < columns; ix++) {
                    if (opaque) pixels[ix] = bg;
                    if (!mask) continue;
                    unsigned alpha = mask[iy * cw + ix];
                    if (!alpha) continue;
                    alpha++;
                    DWORD below = pixels[ix];
                    DWORD rb = ((ink & 0x00ff00ff) * alpha + (below & 0x00ff00ff) * (256 - alpha)) >> 8;
                    DWORD g = ((ink & 0x0000ff00) * alpha + (below & 0x0000ff00) * (256 - alpha)) >> 8;
                    pixels[ix] = (rb & 0x00ff00ff) | (g & 0x0000ff00);
                }
            }
        }
    }
}

static BOOL compose_glow_strip(CellRenderer *renderer, GlowSurface *surface,
                               int y, int rows, int first, int end) {
    if (surface->ascii_only) {
        compose_ascii_glow(renderer, surface, y, rows, first, end);
        return TRUE;
    }
    HDC strip = surface->strip_dc;
    int cw = renderer->cell_width, ch = renderer->cell_height, step = surface->step;
    int left = first * cw, right = min(end * cw, renderer->target_width);
    int top = y * ch, bottom = min(top + rows * ch, renderer->target_height);
    int sx = left / step, sy = top / step;
    int sw = (right - 1) / step + 1 - sx, sh = (bottom - 1) / step + 1 - sy;
    if (!StretchBlt(strip, sx * step, sy * step - top, sw * step, sh * step,
                   surface->samples_dc, sx, sy, sw, sh, SRCCOPY)) return FALSE;
    COLORREF background = renderer->style.background;
    for (int r = 0; r < rows; r++) {
        const Cell *row = renderer->back + (y + r) * renderer->cols;
        int line_y = r * ch;
        for (int x = first; x < end;) {
            WCHAR glyph = cell_char(&row[x]);
            COLORREF paper = row[x].paper & RGB_MASK;
            if (glyph == L' ' && paper == background) { x++; continue; }
            COLORREF ink = row[x].ink & RGB_MASK;
            int start = x;
            do {
                renderer->run[x - start] = cell_char(&row[x]);
                x++;
            } while (x < end && (row[x].paper & RGB_MASK) == paper &&
                     ((row[x].ink & RGB_MASK) == ink || cell_char(&row[x]) == L' '));
            RECT clip = {start * cw, line_y, x * cw, line_y + ch};
            SetTextColor(strip, ink);
            if (paper != background) SetBkColor(strip, paper);
            if (!ExtTextOutW(strip, clip.left, line_y, ETO_CLIPPED | (paper != background ? ETO_OPAQUE : 0),
                             &clip, renderer->run, x - start, renderer->dx)) return FALSE;
        }
    }
    return TRUE;
}

static int glow_span_end(const unsigned char *damage, int cols, int first) {
    int last = first;
    for (int x = first + 1; x < cols && x - last <= 3; x++) {
        if (damage[x]) last = x;
    }
    return last + 1;
}

static void present_glow(CellRenderer *renderer, HDC dc) {
    GlowSurface *surface = renderer->glow;
    HGDIOBJ font = surface->ascii_only ? NULL : SelectObject(surface->strip_dc, renderer->font);
    if (!surface->ascii_only && !font) return;
    BOOL full = renderer->full_redraw, complete = TRUE;
    BOOL strip_pending = FALSE;
    if (!full) mark_glow_damage(renderer, surface);
    for (int y = 0; y < renderer->rows; y += GLOW_STRIP_ROWS) {
        int offset = y * renderer->cols;
        int rows = min(GLOW_STRIP_ROWS, renderer->rows - y);
        unsigned char *damage = surface->damage + offset;
        if (full) {
            memset(damage, 1, (size_t)renderer->cols);
        } else {
            for (int r = 0; r < rows; r++) {
                int line = offset + r * renderer->cols;
                for (int x = 0; x < renderer->cols; x++)
                    damage[x] |= surface->damage[line + x] ||
                        !same(&renderer->back[line + x], &renderer->front[line + x]);
            }
        }
        for (int x = 0; x < renderer->cols;) {
            if (!damage[x]) { x++; continue; }
            if (surface->ascii_only && strip_pending) {
                GdiFlush();
                strip_pending = FALSE;
            }
            int first = x;
            x = glow_span_end(damage, renderer->cols, first);
            if (!compose_glow_strip(renderer, surface, y, rows, first, x)) {
                complete = FALSE;
                memset(damage + first, 0, (size_t)(x - first));
            }
        }
        // Only completed spans are copied to the wallpaper.
        for (int x = 0; x < renderer->cols;) {
            if (!damage[x]) { x++; continue; }
            int first = x;
            x = glow_span_end(damage, renderer->cols, first);
            int left = first * renderer->cell_width, top = y * renderer->cell_height;
            int right = min(x * renderer->cell_width, renderer->target_width);
            int bottom = min((y + rows) * renderer->cell_height, renderer->target_height);
            BOOL painted = BitBlt(dc, left, top, right - left, bottom - top, surface->strip_dc, left, 0, SRCCOPY);
            if (painted) {
                for (int r = 0; r < rows; r++) {
                    int line = offset + r * renderer->cols + first;
                    memcpy(renderer->front + line, renderer->back + line, (size_t)(x - first) * sizeof(Cell));
                }
            }
            strip_pending |= painted;
            complete &= painted;
        }
    }
    GdiFlush();
    if (font) SelectObject(surface->strip_dc, font);
    if (complete) memcpy(surface->previous, surface->samples,
                         (size_t)surface->width * surface->height * sizeof(DWORD));
    renderer->full_redraw = !complete;
}

static size_t cell_paint_capacity(const CellRenderer *renderer) {
    size_t area = (size_t)renderer->cell_width * renderer->cell_height;
    return area ? min(CELL_PAINT_SLOTS, CELL_PAINT_BYTES / (CELL_PAINT_VARIANTS * sizeof(DWORD)) / area) : 0;
}

static BOOL create_cell_paint(CellRenderer *renderer, HDC target, size_t slots) {
    if (GetDeviceCaps(target, BITSPIXEL) != 32) return FALSE;
    size_t area = (size_t)renderer->cell_width * renderer->cell_height;
    CellPaintCache *cache = calloc(1, sizeof *cache);
    if (!cache) return FALSE;
    renderer->cell_paint = cache;
    cache->slots = slots;
    cache->tiles = malloc(cache->slots * area * CELL_PAINT_VARIANTS * sizeof(DWORD));
    cache->glyph_dc = CreateCompatibleDC(target);
    cache->row_dc = CreateCompatibleDC(target);
    void *glyph = NULL, *row = NULL;
    if (cache->glyph_dc)
        cache->glyph_image = select_dib(cache->glyph_dc, 3 * renderer->cell_width, renderer->cell_height, &glyph);
    if (cache->row_dc)
        cache->row_image = select_dib(cache->row_dc, renderer->cols * renderer->cell_width, renderer->cell_height, &row);
    if (!cache->tiles || !glyph || !row || !SelectObject(cache->glyph_dc, renderer->font) ||
        !SelectObject(cache->row_dc, renderer->font)) return FALSE;
    cache->glyph = glyph;
    cache->row = row;
    SetBkMode(cache->glyph_dc, TRANSPARENT);
    SetBkMode(cache->row_dc, TRANSPARENT);
    return TRUE;
}

static const DWORD *cell_tile(CellPaintCache *cache, const Cell *cell, int width, int height) {
    size_t area = (size_t)width * height;
    DWORD hash = cell->ink * 0x9e3779b9u ^ cell->paper * 0x85ebca6bu;
    size_t start = (hash ^ (hash >> 16)) % cache->slots;
    size_t slot = start;
    do {
        if (!cache->occupied[slot]) break;
        if (same(&cache->keys[slot], cell)) return cache->tiles + slot * area * CELL_PAINT_VARIANTS;
        if (++slot == cache->slots) slot = 0;
    } while (slot != start);

    WCHAR glyph = cell_char(cell);
    DWORD *tile = cache->tiles + slot * area * CELL_PAINT_VARIANTS;
    SetTextColor(cache->glyph_dc, cell->ink & RGB_MASK);
    SetBkColor(cache->glyph_dc, cell->paper & RGB_MASK);
    RECT bounds = {0, 0, width, height};
    if (!ExtTextOutW(cache->glyph_dc, 0, 0, ETO_OPAQUE | ETO_CLIPPED, &bounds, &glyph, 1, &width) ||
        !GdiFlush()) return NULL;
    for (int y = 0; y < height; y++)
        memcpy(tile + (size_t)y * width, cache->glyph + (size_t)y * 3 * width, (size_t)width * sizeof *tile);
    // ClearType can spread ink across a cell boundary in a GDI text run.
    // Keep the isolated glyph and its first, middle and last forms.
    WCHAR glyphs[] = { glyph, glyph, glyph };
    int advances[] = { width, width, width };
    bounds.right = 3 * width;
    if (!ExtTextOutW(cache->glyph_dc, 0, 0, ETO_OPAQUE | ETO_CLIPPED, &bounds, glyphs, 3, advances) ||
        !GdiFlush()) return NULL;
    for (int form = 0; form < 3; form++)
        for (int y = 0; y < height; y++)
            memcpy(tile + (form + 1) * area + (size_t)y * width,
                   cache->glyph + ((size_t)y * 3 + form) * width, (size_t)width * sizeof *tile);
    cache->keys[slot] = *cell;
    cache->occupied[slot] = TRUE;
    return tile;
}

static BOOL present_cell_paint(CellRenderer *renderer, HDC dc, size_t slots) {
    if (!renderer->cell_paint && !create_cell_paint(renderer, dc, slots)) return FALSE;
    CellPaintCache *cache = renderer->cell_paint;
    int cols = renderer->cols, cw = renderer->cell_width, ch = renderer->cell_height;
    int stride = cols * cw;
    for (int y = 0; y < renderer->rows; y++) {
        const Cell *back = renderer->back + (size_t)y * cols;
        Cell *front = renderer->front + (size_t)y * cols;
        int left = -1;
        for (int x = 0; x <= cols;) {
            if (x == cols || (!renderer->full_redraw && same(&back[x], &front[x]))) {
                if (left >= 0) {
                    int width = min(x * cw, renderer->target_width) - left * cw;
                    int height = min(ch, renderer->target_height - y * ch);
                    if (!BitBlt(dc, left * cw, y * ch, width, height, cache->row_dc, left * cw, 0, SRCCOPY) ||
                        !GdiFlush()) return FALSE;
                    left = -1;
                }
                x++;
                continue;
            }
            if (left < 0) left = x;
            int last = x, end = x;
            COLORREF ink = back[x].ink & RGB_MASK, paper = back[x].paper & RGB_MASK;
            for (; end < cols && (back[end].ink & RGB_MASK) == ink && (back[end].paper & RGB_MASK) == paper; end++) {
                if (renderer->full_redraw || !same(&back[end], &front[end])) last = end;
                else if (end - last > 3) break;
            }
            WCHAR glyph = cell_char(&back[x]);
            BOOL repeated = TRUE;
            for (int i = x; i <= last; i++) {
                renderer->run[i - x] = cell_char(&back[i]);
                repeated &= renderer->run[i - x] == glyph;
            }
            if (repeated) {
                const DWORD *tile = cell_tile(cache, &back[x], cw, ch);
                if (!tile) return FALSE;
                size_t area = (size_t)cw * ch;
                for (int i = x; i <= last; i++) {
                    size_t form = x == last ? 0 : i == x ? 1 : i == last ? 3 : 2;
                    for (int py = 0; py < ch; py++)
                        memcpy(cache->row + (size_t)py * stride + i * cw,
                               tile + form * area + (size_t)py * cw, (size_t)cw * sizeof *tile);
                }
            } else {
                RECT bounds = { x * cw, 0, (last + 1) * cw, ch };
                SetTextColor(cache->row_dc, ink);
                SetBkColor(cache->row_dc, paper);
                if (!ExtTextOutW(cache->row_dc, bounds.left, 0, ETO_OPAQUE | ETO_CLIPPED,
                                 &bounds, renderer->run, last - x + 1, renderer->dx) || !GdiFlush()) return FALSE;
            }
            memcpy(front + x, back + x, (size_t)(last - x + 1) * sizeof *front);
            x = last + 1;
        }
    }
    renderer->full_redraw = FALSE;
    return TRUE;
}

void renderer_present(CellRenderer *renderer, HDC dc) {
    if (renderer->raster) {
        present_raster(renderer, dc);
        return;
    }
    if (renderer->tiles) {
        present_tiles(renderer, dc);
        return;
    }
    if (!renderer->back) return;
    if (renderer->glow && !renderer->overlays) {
        present_glow(renderer, dc);
        return;
    }
    renderer_end_glow(renderer);
    if (renderer->cache_cell_paint && !renderer->overlays) {
        size_t slots = renderer->cell_paint ? renderer->cell_paint->slots : cell_paint_capacity(renderer);
        // A smaller atlas repeatedly rasterizes the same colors during orbit.
        if (slots >= CELL_PAINT_MIN_SLOTS) {
            if (present_cell_paint(renderer, dc, slots)) return;
            renderer_end_cell_paint(renderer);
            renderer->full_redraw = TRUE;
        }
    }
    // The run still paints its full background. Overprints add ink only.
    int previous_mode = SetBkMode(dc, TRANSPARENT);
    size_t count = (size_t)renderer->cols * renderer->rows;
    for (int y = 0; y < renderer->rows; y++) {
        int offset = y * renderer->cols;
        Cell *b = renderer->back + offset, *f = renderer->front + offset;
        Cell *overlays = renderer->overlays ? renderer->overlays + offset : NULL;
        Cell *previous = overlays ? overlays + count : NULL;
        int x = 0;
        while (x < renderer->cols) {
            if (!renderer->full_redraw && !changed_at(b, f, overlays, previous, x)) { x++; continue; }
            int x0 = x, last = x;
            COLORREF fg = run_ink(b, overlays, x)->ink & RGB_MASK;
            COLORREF bg = b[x].paper & RGB_MASK;
            for (; x < renderer->cols && (run_ink(b, overlays, x)->ink & RGB_MASK) == fg
                   && (b[x].paper & RGB_MASK) == bg; x++) {
                if (renderer->full_redraw || changed_at(b, f, overlays, previous, x)) last = x;
                else if (x - last > 3) break;              /* не тягнемо довгі незмінні хвости */
            }
            int n = last - x0 + 1;
            for (int i = x0; i <= last; i++) {
                renderer->run[i - x0] = cell_char(run_ink(b, overlays, i));
                f[i] = b[i];
            }
            RECT rc = { x0 * renderer->cell_width, y * renderer->cell_height, (x0 + n) * renderer->cell_width, (y + 1) * renderer->cell_height };
            SetTextColor(dc, fg); SetBkColor(dc, bg);
            ExtTextOutW(dc, rc.left, rc.top, ETO_OPAQUE | ETO_CLIPPED, &rc, renderer->run, n, renderer->dx);
            for (int i = x0; overlays && i <= last; i++) {
                previous[i] = overlays[i];
                WCHAR overprint = cell_char(&overlays[i]);
                if (!overprint || cell_char(&b[i]) == L' ') continue;
                int left = i * renderer->cell_width;
                RECT clip = {left, rc.top, left + renderer->cell_width, rc.bottom};
                SetTextColor(dc, overlays[i].ink & RGB_MASK);
                ExtTextOutW(dc, left, rc.top, ETO_CLIPPED, &clip, &overprint, 1, renderer->dx);
            }
            x = last + 1;
        }
    }
    if (previous_mode) SetBkMode(dc, previous_mode);
    renderer->full_redraw = FALSE;
}

/* Створює шрифт і (пере)розподіляє сітку під розмір монітора */
const char *renderer_resize(CellRenderer *renderer, RenderTarget target) {
    int symbol_size = target.symbol_size ? target.symbol_size : renderer->style.font_size;
    int height = MulDiv(symbol_size, target.dpi ? target.dpi : GetDpiForSystem(), 96);
    if (target.preview)
        height = max(3, min(height, min(target.bounds.right / 36, target.bounds.bottom / 18)));
    HFONT f = CreateFontW(-height, 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, renderer->style.font_name);
    if (!f) {
        return "could not create scene font";
    }
    HDC mdc = CreateCompatibleDC(NULL);
    if (!mdc) {
        DeleteObject(f);
        return "could not measure scene font";
    }
    HGDIOBJ old = SelectObject(mdc, f);
    if (!old || old == HGDI_ERROR) {
        DeleteDC(mdc);
        DeleteObject(f);
        return "could not select scene font for measurement";
    }
    TEXTMETRICW tm = { 0 };
    BOOL measured = GetTextMetricsW(mdc, &tm);
    SelectObject(mdc, old);
    DeleteDC(mdc);
    if (!measured) {
        DeleteObject(f);
        return "could not measure scene font";
    }

    int cw = max(1, tm.tmAveCharWidth), chh = max(1, tm.tmHeight);
    int cols = (target.bounds.right - target.bounds.left + cw - 1) / cw;
    int rows = (target.bounds.bottom - target.bounds.top + chh - 1) / chh;
    if (cols <= 0 || rows <= 0 || cols > INT_MAX / rows) {
        DeleteObject(f);
        return "scene grid dimensions are invalid";
    }

    BOOL resize = cols != renderer->cols || rows != renderer->rows;
    Cell *back = NULL, *front = NULL;
    WCHAR *run = NULL;
    INT *dx = NULL;
    if (resize) {
        size_t cell_count = (size_t)cols * (size_t)rows;
        if (cell_count > SIZE_MAX / sizeof(Cell)) {
            DeleteObject(f);
            return "scene grid is too large";
        }
        back = malloc(sizeof(Cell) * cell_count);
        front = calloc(cell_count, sizeof(Cell));
        run = malloc(sizeof(WCHAR) * (size_t)cols);
        dx = malloc(sizeof(INT) * (size_t)cols);
        if (!back || !front || !run || !dx) {
            free(back); free(front); free(run); free(dx);
            DeleteObject(f);
            return "not enough memory for the scene grid";
        }
        Cell empty = make_cell(L' ', renderer->style.background, renderer->style.background);
        for (size_t i = 0; i < cell_count; i++) back[i] = empty;
        for (int i = 0; i < cols; i++) dx[i] = cw;
    }

    HDC wall_dc = target.window ? GetDC(target.window) : NULL;
    HGDIOBJ previous_wall_font = wall_dc ? SelectObject(wall_dc, f) : NULL;
    if (target.window && (!wall_dc || !previous_wall_font || previous_wall_font == HGDI_ERROR)) {
        if (wall_dc) ReleaseDC(target.window, wall_dc);
        free(back); free(front); free(run); free(dx);
        DeleteObject(f);
        return "could not select scene font";
    }
    if (wall_dc) ReleaseDC(target.window, wall_dc);

    if (resize || cw != renderer->cell_width || chh != renderer->cell_height) renderer_end_tiles(renderer);
    free_cell_paint(renderer);
    if (renderer->font) DeleteObject(renderer->font);
    renderer->font = f;
    if (resize) {
        renderer_end_overlays(renderer);
        free(renderer->back); free(renderer->front); free(renderer->run); free(renderer->dx);
        renderer->back = back; renderer->front = front; renderer->run = run; renderer->dx = dx;
        renderer->cols = cols; renderer->rows = rows;
    } else {
        for (int i = 0; i < renderer->cols; i++) renderer->dx[i] = cw;
    }
    if (resize || cw != renderer->cell_width || chh != renderer->cell_height ||
        renderer->target_width != target.bounds.right - target.bounds.left ||
        renderer->target_height != target.bounds.bottom - target.bounds.top)
        renderer_end_glow(renderer);
    renderer->cell_width = cw; renderer->cell_height = chh;
    renderer->target_width = target.bounds.right - target.bounds.left;
    renderer->target_height = target.bounds.bottom - target.bounds.top;
    renderer->visible_rows = max(0, min(renderer->rows,
        (target.work_area.bottom - target.bounds.top) / renderer->cell_height));
    if (target.preview) renderer->visible_rows = max(1, renderer->visible_rows);
    renderer->full_redraw = TRUE;
    return NULL;
}

void renderer_clear(CellRenderer *renderer, COLORREF bg) {
    int count = renderer->cols * renderer->rows;
    Cell empty = make_cell(L' ', bg, bg);
    for (int i = 0; i < count; i++) renderer->back[i] = empty;
    if (renderer->overlays) memset(renderer->overlays, 0, (size_t)count * sizeof(Cell));
}

void renderer_destroy(CellRenderer *renderer) {
    renderer_end_raster(renderer);
    renderer_end_tiles(renderer);
    renderer_end_overlays(renderer);
    renderer_end_glow(renderer);
    renderer_end_cell_paint(renderer);
    if (renderer->font) DeleteObject(renderer->font);
    free(renderer->back);
    free(renderer->front);
    free(renderer->run);
    free(renderer->dx);
    *renderer = (CellRenderer){0};
}
