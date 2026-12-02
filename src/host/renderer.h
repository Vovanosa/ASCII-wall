#ifndef ASCIIWALL_RENDERER_H
#define ASCIIWALL_RENDERER_H

#include <windows.h>

typedef struct {
    WCHAR font_name[64];
    int font_size;
    COLORREF background;
} RendererStyle;

typedef struct {
    HWND window;
    RECT bounds, work_area;
    BOOL preview;
    UINT dpi;
    int symbol_size;
} RenderTarget;

typedef struct {
    RendererStyle style;
    HFONT font;
    int cell_width, cell_height, cols, rows, visible_rows;
    struct RenderCell *back, *front;
    WCHAR *run;
    INT *dx;
    BOOL full_redraw;
} CellRenderer;

// Returns a message on failure. The previous font and buffers stay usable.
const char *renderer_resize(CellRenderer *renderer, RenderTarget target);
void renderer_put(CellRenderer *renderer, int x, int y, WCHAR ch, COLORREF fg, COLORREF bg);
void renderer_clear(CellRenderer *renderer, COLORREF bg);
void renderer_present(CellRenderer *renderer, HDC dc);
void renderer_destroy(CellRenderer *renderer);

#endif
