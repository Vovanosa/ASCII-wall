#define WIN32_LEAN_AND_MEAN
#include "renderer.h"
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct RenderCell { WCHAR ch; COLORREF fg, bg; } Cell;

void renderer_put(CellRenderer *renderer, int x, int y, WCHAR ch, COLORREF fg, COLORREF bg) {
    if (x < 0 || y < 0 || x >= renderer->cols || y >= renderer->rows) return;
    Cell *c = &renderer->back[y * renderer->cols + x];
    c->ch = ch; c->fg = fg; c->bg = bg;
}

static BOOL same(const Cell *a, const Cell *b) { return a->ch == b->ch && a->fg == b->fg && a->bg == b->bg; }

/* Малює лише змінені клітинки, групуючи їх у «пробіги» з однаковими кольорами */
void renderer_present(CellRenderer *renderer, HDC dc) {
    if (!renderer->back) return;
    for (int y = 0; y < renderer->rows; y++) {
        Cell *b = renderer->back + y * renderer->cols, *f = renderer->front + y * renderer->cols;
        int x = 0;
        while (x < renderer->cols) {
            if (!renderer->full_redraw && same(&b[x], &f[x])) { x++; continue; }
            int x0 = x, last = x;
            COLORREF fg = b[x].fg, bg = b[x].bg;
            for (; x < renderer->cols && b[x].fg == fg && b[x].bg == bg; x++) {
                if (renderer->full_redraw || !same(&b[x], &f[x])) last = x;
                else if (x - last > 3) break;              /* не тягнемо довгі незмінні хвости */
            }
            int n = last - x0 + 1;
            for (int i = 0; i < n; i++) { renderer->run[i] = b[x0 + i].ch; f[x0 + i] = b[x0 + i]; }
            RECT rc = { x0 * renderer->cell_width, y * renderer->cell_height, (x0 + n) * renderer->cell_width, (y + 1) * renderer->cell_height };
            SetTextColor(dc, fg); SetBkColor(dc, bg);
            ExtTextOutW(dc, rc.left, rc.top, ETO_OPAQUE | ETO_CLIPPED, &rc, renderer->run, n, renderer->dx);
            x = last + 1;
        }
    }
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
        for (size_t i = 0; i < cell_count; i++)
            back[i] = (Cell){ L' ', renderer->style.background, renderer->style.background };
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

    if (renderer->font) DeleteObject(renderer->font);
    renderer->font = f;
    if (resize) {
        free(renderer->back); free(renderer->front); free(renderer->run); free(renderer->dx);
        renderer->back = back; renderer->front = front; renderer->run = run; renderer->dx = dx;
        renderer->cols = cols; renderer->rows = rows;
    } else {
        for (int i = 0; i < renderer->cols; i++) renderer->dx[i] = cw;
    }
    renderer->cell_width = cw; renderer->cell_height = chh;
    renderer->visible_rows = max(0, min(renderer->rows,
        (target.work_area.bottom - target.bounds.top) / renderer->cell_height));
    if (target.preview) renderer->visible_rows = max(1, renderer->visible_rows);
    renderer->full_redraw = TRUE;
    return NULL;
}

void renderer_clear(CellRenderer *renderer, COLORREF bg) {
    for (int i = 0, n = renderer->cols * renderer->rows; i < n; i++)
        renderer->back[i] = (Cell){ L' ', bg, bg };
}

void renderer_destroy(CellRenderer *renderer) {
    if (renderer->font) DeleteObject(renderer->font);
    free(renderer->back);
    free(renderer->front);
    free(renderer->run);
    free(renderer->dx);
    *renderer = (CellRenderer){0};
}
