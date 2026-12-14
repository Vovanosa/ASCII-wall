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
    struct RenderCell *overlays;
    struct TileSurface *tiles;
    struct RasterSurface *raster;
    struct GlowSurface *glow;
    struct CellPaintCache *cell_paint;
    int target_width, target_height;
    WCHAR *run;
    INT *dx;
    BOOL full_redraw;
    BOOL cache_cell_paint;
} CellRenderer;

// Returns a message on failure. The previous font and buffers stay usable.
const char *renderer_resize(CellRenderer *renderer, RenderTarget target);
void renderer_put(CellRenderer *renderer, int x, int y, WCHAR ch, COLORREF fg, COLORREF bg);
BOOL renderer_overlay(CellRenderer *renderer, int x, int y, WCHAR ch, COLORREF fg);
void renderer_end_overlays(CellRenderer *renderer);
void renderer_clear(CellRenderer *renderer, COLORREF bg);
BOOL renderer_begin_tiles(CellRenderer *renderer, int span, DWORD groove);
void renderer_put_tile(CellRenderer *renderer, int index, DWORD color);
void renderer_end_tiles(CellRenderer *renderer);
BOOL renderer_set_raster(CellRenderer *renderer, int width, int height, const char *pixels);
void renderer_end_raster(CellRenderer *renderer);
BOOL renderer_begin_glow(CellRenderer *renderer);
void renderer_glow_light(CellRenderer *renderer, double x, double y, double rx, double ry,
                         COLORREF color, double strength, double core_radius, double core_strength);
void renderer_end_glow(CellRenderer *renderer);
void renderer_end_cell_paint(CellRenderer *renderer);
void renderer_present(CellRenderer *renderer, HDC dc);
void renderer_destroy(CellRenderer *renderer);

#endif
