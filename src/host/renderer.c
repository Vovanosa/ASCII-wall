#define WIN32_LEAN_AND_MEAN
#include "renderer.h"
#include <limits.h>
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
        new_surface->dc = CreateCompatibleDC(NULL);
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
    surface->dc = CreateCompatibleDC(NULL);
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
    if (renderer->font) DeleteObject(renderer->font);
    free(renderer->back);
    free(renderer->front);
    free(renderer->run);
    free(renderer->dx);
    *renderer = (CellRenderer){0};
}
