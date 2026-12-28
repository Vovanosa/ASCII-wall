#define WIN32_LEAN_AND_MEAN
#include "weather_map.h"
#include "weather_data.h"
#include "resources.h"
#include "../settings/settings_data.h"
#include <commctrl.h>
#include <propidl.h>
#include <gdiplus/gdiplus.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <windowsx.h>

enum { MAP_SUBCLASS = 1, LEGEND_WIDTH = 126, MAX_ZOOM = 64,
       REFRESH_INTERVAL = 15 * 60 * 1000, PREVIEW_FRAME_MS = 16, REGION_SPAN_DEGREES = 32,
       WIND_TIMER = 1, WIND_RELEASE_TIMER = 2, WIND_RELEASE_MS = 5000,
       PREVIEW_CITY_LIMIT = 7, WALLPAPER_CITY_LIMIT = 18, WM_MAP_FRAME = WM_APP + 67 };

typedef struct {
    BOOL fetch_stations, stations_success;
    unsigned requested;
    WeatherGrid *layers[WEATHER_GRID_COUNT];
    WeatherDirections *directions;
    WeatherObservations observations;
} WeatherDownload;

typedef struct {
    const unsigned char *data;
    size_t size;
} MapLines;

typedef struct {
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ original_bitmap;
    uint32_t *pixels;
    int width, height;
    struct HeatColumn *columns;
} MapSurface;

typedef struct {
    MapLines coast, borders, regions, overview_coast, overview_borders, cities;
    ULONG_PTR graphics_token;
    int label_dpi;
    HFONT label_font;
} MapDrawing;

typedef struct {
    WeatherCamera camera;
    RECT plot;
    double scale;
    int dpi;
} MapFrame;

typedef struct {
    RECT bounds[WALLPAPER_CITY_LIMIT + 1];
    unsigned count;
    const unsigned char *centered_city;
} MapBadges;

typedef struct {
    SRWLOCK lock;
    HANDLE wake;
    HWND window;
    volatile LONG references;
    BOOL notification_pending, wallpaper;
    struct WindBackdrop *packed;
    uint64_t completed;
    MapFrame requested, presented;
    uint64_t requested_time, requested_stations_time, requested_revision, request_id;
    WeatherGrid grid;
    WeatherDirections directions;
    WeatherObservations observations;
    MapDrawing drawing;
    MapSurface front;
    MapBadges badges;
} MapPreview;

typedef struct WindFlow WindFlow;
typedef struct WindBackdrop WindBackdrop;

typedef struct WeatherMap {
    struct WeatherMap *next;
    HWND window;
    HWND status, reading;
    WCHAR current_reading[96];
    MapSurface wind_image;
    RECT packed_plot;
    HBITMAP fallback;
    MapBadges wind_badges;
    WindFlow *wind;
    WindBackdrop *wind_backdrop;
    MapDrawing drawing;
    MapPreview *preview;
    BOOL dirty, dragging, wallpaper, wind_timer;
    POINT last;
    ULONGLONG last_reading;
    WeatherCamera camera;
    UINT dpi, wind_interval;
} WeatherMap;

/* Settings and all wallpaper windows live on the same thread and share one model run. */
static struct {
    WeatherMap *views;
    WCHAR directory[MAX_PATH];
    WeatherGrid *layers[WEATHER_GRID_COUNT];
    WeatherDirections *directions;
    WeatherObservations *observations;
    WeatherDownload *download;
    HANDLE worker;
    UINT_PTR poll_timer, refresh_timer;
    ULONGLONG last_attempt[WEATHER_GRID_COUNT], last_station_attempt;
    uint64_t revision;
    unsigned loaded_layers, failed_layers;
} feed;

/* The bitmap uses 0x00RRGGBB. Stops cover -50 to +50 degrees Celsius. */
static const uint32_t stops[] = {
    0x51408b, 0x564fbb, 0x3964ce, 0x297fc2, 0x2b9cbb, 0x54b8a2,
    0x8bc46e, 0xd4c74e, 0xeda147, 0xe87543, 0xc8444f,
};
static const uint32_t wind_stops[] = {
    0x242b50, 0x395584, 0x4288a4, 0x4ca993, 0x9aca83, 0xe8c975,
    0xe59364, 0xc95762, 0x8e406b,
};

static DWORD WINAPI download_weather(LPVOID context) {
    WeatherDownload *download = context;
    if (download->requested)
        weather_layers_refresh(download->layers, download->directions);
    if (download->fetch_stations)
        download->stations_success = weather_observations_refresh(&download->observations);
    return 0;
}

static const WCHAR *const layer_names[] = { L"Temperature", L"Wind speed", L"Temp + wind" };

static WeatherLayer base_layer(WeatherLayer layer) {
    return layer == WEATHER_TEMPERATURE_WIND ? WEATHER_TEMPERATURE : layer;
}

static BOOL shows_wind(WeatherLayer layer) {
    return layer != WEATHER_TEMPERATURE;
}

static BOOL wind_available(void) {
    const WeatherGrid *grid = feed.layers[WEATHER_WIND_SPEED];
    return grid && feed.directions && grid->valid_time == feed.directions->valid_time;
}

static void model_status(WCHAR text[160], WeatherLayer layer, BOOL desktop) {
    WeatherLayer base = base_layer(layer);
    const WeatherGrid *grid = feed.layers[base];
    BOOL failed = feed.failed_layers & (1u << base);
    if (grid) {
        uint64_t time = grid->valid_time, target = weather_grid_target_time(weather_now());
        const WCHAR *status = (failed || time != target) ? L"  \x2022  Cached" : L"";
        if (layer == WEATHER_TEMPERATURE_WIND) {
            if (!wind_available()) status = feed.failed_layers & (1u << WEATHER_WIND_SPEED) ?
                L"  \x2022  Wind unavailable" : L"  \x2022  Loading wind";
            else if (feed.layers[WEATHER_WIND_SPEED]->valid_time != target) status = L"  \x2022  Cached";
        }
        if (feed.worker && !desktop) status = L"  \x2022  Refreshing";
        FILETIME stamp = { (DWORD)time, (DWORD)(time >> 32) };
        SYSTEMTIME utc = {0};
        FileTimeToSystemTime(&stamp, &utc);
        swprintf(text, 160, L"NOAA GFS %ls  \x2022  %04u-%02u-%02u %02u:00 UTC%ls  \x2022  ~ estimate",
                 layer_names[layer], utc.wYear, utc.wMonth, utc.wDay, utc.wHour, status);
    } else {
        swprintf(text, 160, L"NOAA GFS %ls  \x2022  %ls", layer_names[layer],
                 failed ? L"Model data unavailable" : L"Loading model data\x2026");
    }
}

static void show_status(WeatherMap *view) {
    if (!view->status) return;
    WCHAR text[160];
    model_status(text, view->camera.layer, FALSE);
    SetWindowTextW(view->status, text);
}

static RECT plot_bounds(const WeatherMap *view) {
    RECT rect;
    GetClientRect(view->window, &rect);
    if (!view->wallpaper) rect.right -= MulDiv(rect.right, LEGEND_WIDTH, WEATHER_MAP_WIDTH);
    return rect;
}

static double map_scale(WeatherCamera camera, RECT plot) {
    return min(plot.right / 360.0, plot.bottom / 180.0) * camera.zoom;
}

static double wrap_longitude(double longitude) {
    return longitude - 360.0 * floor((longitude + 180.0) / 360.0);
}

static void keep_in_bounds(WeatherMap *view, RECT plot, double scale) {
    double limit = max(0.0, 90.0 - plot.bottom / (2 * scale));
    view->camera.latitude = min(limit, max(-limit, view->camera.latitude));
    view->camera.longitude = plot.right < 360 * scale ? wrap_longitude(view->camera.longitude) : 0;
}

static double grid_value(const WeatherGrid *grid, double lon, double lat) {
    if (lon < 0) lon += 360;
    double row = 90 - lat;
    int x = (int)lon % WEATHER_LONGITUDES, y = (int)row;
    int next_x = (x + 1) % WEATHER_LONGITUDES, next_y = min(y + 1, WEATHER_LATITUDES - 1);
    double fx = lon - floor(lon), fy = row - y;
    double upper = grid->values[y][x] * (1 - fx) + grid->values[y][next_x] * fx;
    double lower = grid->values[next_y][x] * (1 - fx) + grid->values[next_y][next_x] * fx;
    return (upper * (1 - fy) + lower * fy) / 100;
}

static void show_reading(WeatherMap *view, POINT point) {
    RECT plot = plot_bounds(view);
    double scale = map_scale(view->camera, plot);
    double lon = scale ? view->camera.longitude + (point.x - plot.right / 2.0) / scale : 0;
    double lat = scale ? view->camera.latitude - (point.y - plot.bottom / 2.0) / scale : 0;
    WCHAR text[96];
    if (!PtInRect(&plot, point) || fabs(lat) > 90 || (plot.right > 360 * scale && fabs(lon) > 180)) {
        wcscpy(text, L"Drag or use arrow keys to pan. Scroll to zoom.");
    } else {
        lon = wrap_longitude(lon);
        const WeatherGrid *grid = feed.layers[base_layer(view->camera.layer)];
        if (grid)
            swprintf(text, ARRAYSIZE(text), L"%.1f\x00b0%lc, %.1f\x00b0%lc  \x2022  ~%.1f %ls",
                     fabs(lat), lat < 0 ? L'S' : L'N', fabs(lon), lon < 0 ? L'W' : L'E',
                     grid_value(grid, lon, lat), base_layer(view->camera.layer) == WEATHER_TEMPERATURE ? L"\u00b0C" : L"km/h");
        else swprintf(text, ARRAYSIZE(text), L"%.1f\x00b0%lc, %.1f\x00b0%lc",
                      fabs(lat), lat < 0 ? L'S' : L'N', fabs(lon), lon < 0 ? L'W' : L'E');
    }
    if (wcscmp(view->current_reading, text)) {
        wcscpy(view->current_reading, text);
        SetWindowTextW(view->reading, text);
    }
}

static void queue_preview(WeatherMap *view, RECT plot);
static void update_wind_timer(WeatherMap *view);

static BOOL wall_frame_visible(const WeatherMap *view, RECT plot) {
    return view->wallpaper && view->wind_backdrop && EqualRect(&view->packed_plot, &plot);
}

static void invalidate_map(HWND map, WeatherMap *view) {
    if (view->wallpaper && !view->wind_interval) {
        view->dirty = TRUE;
        return;
    }
    if (view->preview) {
        RECT plot = plot_bounds(view);
        queue_preview(view, plot);
        /* WM_MAP_FRAME will invalidate the plot when the replacement is ready. */
        if (wall_frame_visible(view, plot)) return;
        InvalidateRect(map, &plot, FALSE);
        return;
    }
    view->dirty = TRUE;
    InvalidateRect(map, NULL, FALSE);
}

static void sync_layers(void) {
    unsigned active = 0;
    for (WeatherMap *view = feed.views; view; view = view->next) {
        active |= 1u << base_layer(view->camera.layer);
        if (shows_wind(view->camera.layer)) active |= 1u << WEATHER_WIND_SPEED;
    }
    for (WeatherLayer layer = WEATHER_TEMPERATURE; layer <= WEATHER_WIND_SPEED; layer++) {
        unsigned bit = 1u << layer;
        if (!(active & bit)) {
            free(feed.layers[layer]);
            feed.layers[layer] = NULL;
        } else if (!(feed.loaded_layers & bit) && !feed.layers[layer]) {
            WeatherGrid *grid = malloc(sizeof *grid);
            if (grid && weather_grid_read(grid, feed.directory, layer)) feed.layers[layer] = grid;
            else free(grid);
        }
    }
    unsigned wind = 1u << WEATHER_WIND_SPEED;
    if (!(active & wind)) {
        free(feed.directions);
        feed.directions = NULL;
    } else if (!(feed.loaded_layers & wind) && !feed.directions && feed.layers[WEATHER_WIND_SPEED]) {
        WeatherDirections *directions = malloc(sizeof *directions);
        if (directions && weather_directions_read(directions, feed.directory) &&
            directions->valid_time == feed.layers[WEATHER_WIND_SPEED]->valid_time)
            feed.directions = directions;
        else free(directions);
    }
    feed.loaded_layers = active;
    if (!active && !feed.worker) {
        free(feed.observations);
        feed.observations = NULL;
    }
}

static void start_download(BOOL manual);

static void release_download(WeatherDownload *download) {
    if (!download) return;
    for (WeatherLayer layer = WEATHER_TEMPERATURE; layer <= WEATHER_WIND_SPEED; layer++)
        free(download->layers[layer]);
    free(download->directions);
    free(download);
}

static void CALLBACK finish_download(HWND unused, UINT message, UINT_PTR timer, DWORD time) {
    if (timer != feed.poll_timer || WaitForSingleObject(feed.worker, 0) != WAIT_OBJECT_0) return;
    KillTimer(NULL, timer);
    feed.poll_timer = 0;
    CloseHandle(feed.worker);
    feed.worker = NULL;
    WeatherDownload *download = feed.download;
    feed.download = NULL;
    for (WeatherLayer layer = WEATHER_TEMPERATURE; layer <= WEATHER_WIND_SPEED; layer++) {
        WeatherGrid *grid = download->layers[layer];
        unsigned bit = 1u << layer;
        if (!(download->requested & bit)) continue;
        if (grid && grid->valid_time) {
            weather_grid_save(grid, feed.directory, layer);
            free(feed.layers[layer]);
            feed.layers[layer] = grid;
            download->layers[layer] = NULL;
            feed.failed_layers &= ~bit;
            if (layer == WEATHER_WIND_SPEED && download->directions) {
                weather_directions_save(download->directions, feed.directory);
                free(feed.directions);
                feed.directions = download->directions;
                download->directions = NULL;
            }
        } else {
            feed.failed_layers |= bit;
        }
    }
    if (download->stations_success) {
        if (!feed.observations) feed.observations = malloc(sizeof *feed.observations);
        if (feed.observations) {
            *feed.observations = download->observations;
            weather_observations_save(feed.observations, feed.directory);
        }
    }
    feed.revision++;
    release_download(download);
    sync_layers();
    for (WeatherMap *view = feed.views; view; view = view->next) {
        show_status(view);
        update_wind_timer(view);
        invalidate_map(view->window, view);
        if (view->reading) {
            POINT pointer;
            if (GetCursorPos(&pointer) && ScreenToClient(view->window, &pointer))
                show_reading(view, pointer);
        }
    }
    if (feed.views) start_download(FALSE);
}

static void start_download(BOOL manual) {
    if (feed.worker) return;
    uint64_t utc = weather_now();
    ULONGLONG now = GetTickCount64();
    unsigned due = 0;
    for (WeatherLayer layer = WEATHER_TEMPERATURE; layer <= WEATHER_WIND_SPEED; layer++) {
        unsigned bit = 1u << layer;
        const WeatherGrid *grid = feed.layers[layer];
        if ((feed.loaded_layers & bit) && (!grid || grid->valid_time != weather_grid_target_time(utc) ||
            (layer == WEATHER_WIND_SPEED && !feed.directions)) &&
            (!feed.last_attempt[layer] || now - feed.last_attempt[layer] >= (manual ? 60000 : REFRESH_INTERVAL)))
            due |= bit;
    }
    BOOL stations_due = (!feed.observations || manual ||
        utc - min(utc, feed.observations->checked_time) >= WEATHER_STATION_REFRESH_MINUTES * 600000000ULL) &&
        (!feed.last_station_attempt || now - feed.last_station_attempt >=
            (manual ? 60000 : WEATHER_STATION_REFRESH_MINUTES * 60000ULL));
    if (!due && !stations_due) return;
    if (stations_due) feed.last_station_attempt = now;
    feed.download = calloc(1, sizeof *feed.download);
    if (feed.download) {
        for (WeatherLayer layer = WEATHER_TEMPERATURE; layer <= WEATHER_WIND_SPEED; layer++) {
            if (!(due & (1u << layer))) continue;
            feed.last_attempt[layer] = now;
            feed.download->layers[layer] = calloc(1, sizeof(WeatherGrid));
        }
        if (due & (1u << WEATHER_WIND_SPEED))
            feed.download->directions = malloc(sizeof(WeatherDirections));
        feed.poll_timer = SetTimer(NULL, 0, 100, finish_download);
        if (feed.poll_timer) {
            feed.download->requested = due;
            feed.download->fetch_stations = stations_due;
            feed.worker = CreateThread(NULL, 0, download_weather, feed.download, 0, NULL);
        }
    }
    if (!feed.worker) {
        if (feed.poll_timer) KillTimer(NULL, feed.poll_timer);
        feed.poll_timer = 0;
        release_download(feed.download);
        feed.download = NULL;
        feed.failed_layers |= due;
    }
    for (WeatherMap *view = feed.views; view; view = view->next) show_status(view);
}

static void CALLBACK refresh_weather(HWND unused, UINT message, UINT_PTR timer, DWORD time) {
    if (timer == feed.refresh_timer) start_download(FALSE);
}

static uint32_t layer_color(WeatherLayer layer, double value) {
    BOOL temp = layer == WEATHER_TEMPERATURE;
    const uint32_t *palette = temp ? stops : wind_stops;
    unsigned count = temp ? ARRAYSIZE(stops) : ARRAYSIZE(wind_stops);
    double index = temp ? (value + 50) / 10 : value / 15;
    if (index <= 0) return palette[0];
    if (index >= count - 1) return palette[count - 1];
    unsigned first = (unsigned)index, color = 0;
    double fraction = index - first;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        unsigned a = palette[first] >> shift & 255, b = palette[first + 1] >> shift & 255;
        color |= (unsigned)(a * (1 - fraction) + b * fraction + 0.5) << shift;
    }
    return color;
}

typedef struct HeatColumn {
    int left, right, fraction;
} HeatColumn;

static void release_bitmap(MapSurface *surface) {
    if (surface->bitmap) {
        SelectObject(surface->dc, surface->original_bitmap);
        DeleteObject(surface->bitmap);
        surface->bitmap = NULL;
    }
    free(surface->columns);
    surface->columns = NULL;
}

static void release_surface(MapSurface *surface) {
    release_bitmap(surface);
    if (surface->dc) DeleteDC(surface->dc);
    surface->dc = NULL;
}

static BOOL resize_surface(MapSurface *surface, int width, int height) {
    if (surface->bitmap && surface->width == width && surface->height == height) return TRUE;
    release_bitmap(surface);
    if (width <= 0 || height <= 0) return FALSE;
    if (!surface->dc) surface->dc = CreateCompatibleDC(NULL);
    if (!surface->dc) return FALSE;
    HeatColumn *columns = malloc((size_t)width * sizeof *columns);
    if (!columns) return FALSE;
    BITMAPINFO info = { .bmiHeader = {
        .biSize = sizeof(BITMAPINFOHEADER), .biWidth = width, .biHeight = -height,
        .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB
    }};
    void *pixels = NULL;
    HBITMAP bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    HGDIOBJ original = bitmap ? SelectObject(surface->dc, bitmap) : NULL;
    if (!original || original == HGDI_ERROR) {
        if (bitmap) DeleteObject(bitmap);
        free(columns);
        return FALSE;
    }
    surface->width = width;
    surface->height = height;
    surface->bitmap = bitmap;
    surface->original_bitmap = original;
    surface->pixels = pixels;
    surface->columns = columns;
    return TRUE;
}

/* Natural Earth 1:10m coastlines and boundaries.
   Each line stores a point count, four bounding coordinates, then points in signed centidegrees. */
static unsigned map_word(const unsigned char *p) {
    return p[0] | p[1] << 8;
}

static MapLines load_map_lines(int id) {
    HMODULE module = GetModuleHandleW(NULL);
    HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
    HGLOBAL data = resource ? LoadResource(module, resource) : NULL;
    const unsigned char *line = data ? LockResource(data) : NULL;
    return (MapLines){ line, line ? SizeofResource(module, resource) : 0 };
}

static void draw_map_lines(HDC dc, GpGraphics *graphics, const MapFrame *frame, RECT canvas,
                           MapLines lines, ARGB color, float width) {
    GpPen *pen = NULL;
    HPEN gdi_pen = NULL;
    HGDIOBJ previous = NULL;
    if (graphics) {
        if (GdipCreatePen1(color, width, UnitPixel, &pen) != Ok) return;
    } else {
        COLORREF rgb = RGB(color >> 16, color >> 8, color);
        if (width >= 1.5f) gdi_pen = CreatePen(PS_SOLID, lroundf(width), rgb);
        if (!gdi_pen) SetDCPenColor(dc, rgb);
        previous = SelectObject(dc, gdi_pen ? gdi_pen : GetStockObject(DC_PEN));
    }
    const unsigned char *line = lines.data;
    size_t remaining = lines.size;
    double scale = frame->scale;
    int extra_copies = frame->plot.right <= 360 * scale;
    double units = scale / 100, top = canvas.bottom / 2.0 + frame->camera.latitude * scale;
    double origin = canvas.right / 2.0 - frame->camera.longitude * scale;
    GpPointF points[256];
    while (remaining >= 10) {
        unsigned count = map_word(line);
        size_t bytes = 10 + count * 4;
        if (count < 2 || count > ARRAYSIZE(points) || bytes > remaining) break;
        int west = (int16_t)map_word(line + 2), south = (int16_t)map_word(line + 4);
        int east = (int16_t)map_word(line + 6), north = (int16_t)map_word(line + 8);
        const unsigned char *vertex = line + 10;
        line += bytes;
        remaining -= bytes;
        if (top - north * units >= canvas.bottom + width || top - south * units < -width ||
            max(east - west, north - south) * units < 1.15) continue;
        for (int copy = -extra_copies; copy <= extra_copies; copy++) {
            double left = origin + 360 * copy * scale;
            if (left + west * units >= canvas.right + width || left + east * units < -width) continue;
            for (unsigned i = 0; i < count; i++) {
                int lon = (int16_t)map_word(vertex + i * 4);
                int lat = (int16_t)map_word(vertex + i * 4 + 2);
                points[i] = (GpPointF){ (float)(left + lon * units), (float)(top - lat * units) };
            }
            if (pen) GdipDrawLines(graphics, pen, points, count);
            else {
                POINT integer_points[ARRAYSIZE(points)];
                for (unsigned i = 0; i < count; i++)
                    integer_points[i] = (POINT){ lroundf(points[i].X), lroundf(points[i].Y) };
                Polyline(dc, integer_points, count);
            }
        }
    }
    if (previous) SelectObject(dc, previous);
    if (pen) GdipDeletePen(pen);
    if (gdi_pen) DeleteObject(gdi_pen);
}

static uint32_t heat_palette[10001];
static uint32_t wind_palette[12001];
static INIT_ONCE palette_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK initialize_palette(PINIT_ONCE once, PVOID parameter, PVOID *context) {
    for (int i = 0; i < ARRAYSIZE(heat_palette); i++)
        heat_palette[i] = layer_color(WEATHER_TEMPERATURE, (i - 5000) / 100.0);
    for (int i = 0; i < ARRAYSIZE(wind_palette); i++)
        wind_palette[i] = layer_color(WEATHER_WIND_SPEED, i / 100.0);
    return TRUE;
}

static void render_plot(MapSurface *surface, const MapFrame *frame, RECT canvas, const WeatherGrid *grid) {
#ifdef ASCIIWALL_MONITOR_TEST
    extern void observe_plot(void);
    observe_plot();
#endif
    double step_x = canvas.right / (frame->scale * surface->width);
    double step_y = canvas.bottom / (frame->scale * surface->height);
    /* Finish GDI access to the DIB before updating its pixels. */
    GdiFlush();
    if (grid) InitOnceExecuteOnce(&palette_once, initialize_palette, NULL, NULL);
    BOOL temp = base_layer(frame->camera.layer) == WEATHER_TEMPERATURE;
    const uint32_t *palette = temp ? heat_palette : wind_palette;
    int palette_max = temp ? 10000 : 12000;
    int offset = temp ? 5000 : 0;
    BOOL letterboxed = frame->plot.right > 360 * frame->scale;
    for (int x = 0; x < surface->width; x++) {
        double lon = frame->camera.longitude + (x + 0.5 - surface->width / 2.0) * step_x;
        if (letterboxed && fabs(lon) > 180) {
            surface->columns[x].left = -1;
            continue;
        }
        double sample = lon - 360 * floor(lon / 360);
        int left = (int)sample % WEATHER_LONGITUDES;
        surface->columns[x] = (HeatColumn){ left, (left + 1) % WEATHER_LONGITUDES,
                                           (int)((sample - floor(sample)) * 256) };
    }
    for (int y = 0; y < surface->height; y++) {
        uint32_t *pixels = surface->pixels + (size_t)y * surface->width;
        double row = 90 - frame->camera.latitude + (y + 0.5 - surface->height / 2.0) * step_y;
        if (row < 0 || row > 180 || !grid) {
            for (int x = 0; x < surface->width; x++)
                pixels[x] = (row >= 0 && row <= 180 && surface->columns[x].left >= 0) ? 0x21384b : 0x111d2b;
            continue;
        }
        int north = (int)row, south = min(north + 1, WEATHER_LATITUDES - 1);
        int fraction = (int)((row - north) * 256);
        const int16_t *upper = grid->values[north], *lower = grid->values[south];
        for (int x = 0; x < surface->width; x++) {
            const HeatColumn column = surface->columns[x];
            if (column.left < 0) {
                pixels[x] = 0x111d2b;
                continue;
            }
            int a = upper[column.left] + ((upper[column.right] - upper[column.left]) * column.fraction >> 8);
            int b = lower[column.left] + ((lower[column.right] - lower[column.left]) * column.fraction >> 8);
            int heat = offset + a + ((b - a) * fraction >> 8);
            pixels[x] = palette[min(palette_max, max(0, heat))];
        }
    }
}

static int map_dpi(const WeatherMap *view, int width) {
    return view->wallpaper ? (int)view->dpi : MulDiv(width, 96, WEATHER_MAP_WIDTH);
}

static void paint_badge(HDC dc, RECT bounds, int corner, const WCHAR *text) {
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(NULL_PEN));
    SetDCBrushColor(dc, RGB(18, 30, 46));
    RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, corner, corner);
    SetTextColor(dc, RGB(245, 249, 253));
    DrawTextW(dc, text, -1, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

static unsigned city_threshold(double zoom) {
    if (zoom < 1.5) return 3000000;
    if (zoom < 3) return 700000;
    if (zoom < 6) return 170000;
    if (zoom < 12) return 65000;
    if (zoom < 24) return 25000;
    return 8000;
}

static BOOL show_regions(const MapFrame *frame) {
    return max(frame->plot.right, frame->plot.bottom) <= REGION_SPAN_DEGREES * frame->scale;
}

static int wind_bearing(const WeatherDirections *directions, double lon, double lat) {
    if (!directions) return -1;
    int x = (int)lround(lon < 0 ? lon + 360 : lon) % WEATHER_LONGITUDES;
    int y = min(WEATHER_LATITUDES - 1, max(0, (int)lround(90 - lat)));
    uint8_t bearing = directions->bearing[y][x];
    return bearing == 255 ? -1 : (bearing * 360 + 127) / 255;
}

enum {
    WIND_PARTICLES = 620, WIND_MAX_LENGTH = 34, WIND_MAX_RADIUS = 4,
    WIND_TILE_SIZE = 32, WIND_BAND_ROWS = 4, WIND_TILE_LINKS = 9 * WIND_PARTICLES
};

typedef struct {
    float x, y, age, lifetime;
} WindParticle;

typedef struct {
    float x, y;
} WindVector;

typedef struct {
    float x, y, opacity;
    WindVector tail;
} WindStroke;

struct WindFlow {
    MapFrame frame;
    RECT bounds;
    ULONGLONG last_frame;
    uint32_t random;
    unsigned count, columns, rows, stroke_count;
    float radius;
    WindParticle particles[WIND_PARTICLES];
    WindStroke strokes[WIND_PARTICLES];
};

typedef struct {
    size_t offset;
    unsigned first_stroke;
    BOOL was_animated;
} WindTile;

typedef struct {
    unsigned stroke, next;
} WindTileLink;

struct WindBackdrop {
    MapSurface scratch;
    WindTile *tiles;
    uint32_t *runs;
    RGNDATA *damage;
    int rows, columns;
    WindTileLink links[WIND_TILE_LINKS];
};

static BOOL same_map_view(const MapFrame *a, const MapFrame *b);

static float wind_random(WindFlow *flow) {
    flow->random = flow->random * 1664525u + 1013904223u;
    return (flow->random >> 8) * (1.0f / 16777216);
}

static WindVector mix_wind(WindVector a, WindVector b, float weight) {
    return (WindVector){ a.x + (b.x - a.x) * weight, a.y + (b.y - a.y) * weight };
}

static WindVector model_wind(const WeatherGrid *grid, const WeatherDirections *directions,
                             int column, int row) {
    static WindVector bearings[255];
    static BOOL initialized;
    if (!initialized) {
        for (int i = 0; i < ARRAYSIZE(bearings); i++) {
            double angle = i * (6.28318530717958647692 / 255);
            bearings[i] = (WindVector){ (float)sin(angle), (float)-cos(angle) };
        }
        initialized = TRUE; /* Wind animation runs on the window thread. */
    }
    unsigned bearing = directions->bearing[row][column];
    if (bearing == 255) return (WindVector){0};
    float speed = grid->values[row][column] * 0.01f;
    return (WindVector){ bearings[bearing].x * speed, bearings[bearing].y * speed };
}

static WindVector sample_wind(const MapFrame *frame, const WeatherGrid *grid,
                              const WeatherDirections *directions, float x, float y) {
    double column = frame->camera.longitude + (x - frame->plot.right / 2.0) / frame->scale;
    column -= 360 * floor(column / 360);
    double row = 90 - frame->camera.latitude + (y - frame->plot.bottom / 2.0) / frame->scale;
    row = min(180.0, max(0.0, row));
    int left = (int)column, right = (left + 1) % WEATHER_LONGITUDES;
    int top = (int)row, bottom = min(top + 1, WEATHER_LATITUDES - 1);
    WindVector upper = mix_wind(model_wind(grid, directions, left, top),
                               model_wind(grid, directions, right, top), (float)(column - left));
    WindVector lower = mix_wind(model_wind(grid, directions, left, bottom),
                               model_wind(grid, directions, right, bottom), (float)(column - left));
    return mix_wind(upper, lower, (float)(row - top));
}

static void spawn_wind(WindFlow *flow, unsigned index, BOOL initial) {
    RECT bounds = flow->bounds;
    WindParticle *particle = &flow->particles[index];
    particle->x = bounds.left + (index % flow->columns + wind_random(flow)) *
                  (bounds.right - bounds.left) / flow->columns;
    particle->y = bounds.top + (index / flow->columns + wind_random(flow)) *
                  (bounds.bottom - bounds.top) / flow->rows;
    particle->lifetime = 2.8f + 2.4f * wind_random(flow);
    particle->age = initial ? particle->lifetime * wind_random(flow) : 0;
}

static void reset_wind(WindFlow *flow, const MapFrame *frame) {
    flow->frame = *frame;
    flow->last_frame = 0;
    flow->random = 341891u;
    flow->bounds = frame->plot;
    LONG world_left = (LONG)ceil(frame->plot.right / 2.0 - 180 * frame->scale);
    LONG world_top = (LONG)ceil(frame->plot.bottom / 2.0 - (90 - frame->camera.latitude) * frame->scale);
    LONG world_bottom = (LONG)floor(frame->plot.bottom / 2.0 + (90 + frame->camera.latitude) * frame->scale);
    if (world_left > 0) {
        flow->bounds.left = world_left;
        flow->bounds.right -= world_left;
    }
    flow->bounds.top = max(0, world_top);
    flow->bounds.bottom = min(frame->plot.bottom, world_bottom);
    int width = flow->bounds.right - flow->bounds.left, height = flow->bounds.bottom - flow->bounds.top;
    flow->count = 0;
    if (width <= 0 || height <= 0) return;
    double spacing = max(25.0, frame->dpi * (27.0 / 96));
    spacing = max(spacing, sqrt((double)width * height / WIND_PARTICLES));
    flow->columns = max(1, (int)(width / spacing));
    flow->rows = max(1, (int)(height / spacing));
    flow->count = min(WIND_PARTICLES, flow->columns * flow->rows);
    for (unsigned i = 0; i < flow->count; i++) spawn_wind(flow, i, TRUE);
}

static float wind_fade(float fraction) {
    fraction = min(1.0f, max(0.0f, fraction));
    return fraction * fraction * (3 - 2 * fraction);
}

static void blend_wind_pixel(MapSurface *surface, RECT bounds, POINT origin, const MapBadges *badges,
                             int x, int y, float opacity, float distance, float radius) {
    if (x < bounds.left || x >= bounds.right || y < bounds.top || y >= bounds.bottom) return;
    float core = min(1.0f, max(0.0f, radius + 0.5f - distance));
    float outline = min(1.0f, radius + 1.5f - distance) - core;
    unsigned light = (unsigned)(opacity * core * 256);
    unsigned dark = (unsigned)(opacity * max(0.0f, outline) * 184);
    if (!light && !dark) return;
    for (unsigned i = 0; i < badges->count; i++) {
        const RECT *badge = &badges->bounds[i];
        if (x >= badge->left && x < badge->right && y >= badge->top && y < badge->bottom) return;
    }
    size_t offset = (size_t)(y - origin.y) * surface->width + x - origin.x;
    uint32_t old = surface->pixels[offset];
    unsigned background = 256 - light - dark;
    const uint32_t highlight = 0xF5FCFF, shadow = 0x172637;
    uint32_t rb = ((old & 0xFF00FFu) * background + (highlight & 0xFF00FFu) * light +
                   (shadow & 0xFF00FFu) * dark) >> 8 & 0xFF00FFu;
    uint32_t g = ((old & 0x00FF00u) * background + (highlight & 0x00FF00u) * light +
                  (shadow & 0x00FF00u) * dark) >> 8 & 0x00FF00u;
    surface->pixels[offset] = rb | g;
}

static void draw_wind_stroke(MapSurface *surface, RECT bounds, POINT origin, const MapBadges *badges,
                             const WindStroke *stroke, float radius) {
    float x = stroke->x, y = stroke->y;
    WindVector tail = stroke->tail;
    float left_edge = min(x, x - tail.x) - WIND_MAX_RADIUS, right_edge = max(x, x - tail.x) + WIND_MAX_RADIUS;
    float top_edge = min(y, y - tail.y) - WIND_MAX_RADIUS, bottom_edge = max(y, y - tail.y) + WIND_MAX_RADIUS;
    MapBadges nearby;
    nearby.count = 0;
    for (unsigned i = 0; i < badges->count; i++) {
        RECT badge = badges->bounds[i];
        if (badge.left <= right_edge && badge.right > left_edge &&
            badge.top <= bottom_edge && badge.bottom > top_edge)
            nearby.bounds[nearby.count++] = badge;
    }
    BOOL steep = fabsf(tail.y) > fabsf(tail.x);
    float major = steep ? y : x, minor = steep ? x : y;
    float delta = steep ? tail.y : tail.x, other = steep ? tail.x : tail.y;
    float start = min(major, major - delta), end = max(major, major - delta);
    int lower = max((int)floorf(start), steep ? bounds.top : bounds.left);
    int upper = min((int)ceilf(end), steep ? bounds.bottom : bounds.right);
    for (int i = lower; i < upper; i++) {
        float left = max(start, i), right = min(end, i + 1);
        float along = (major - (left + right) * 0.5f) / delta;
        float center = minor - along * other;
        float width = radius * (1 - 0.60f * along);
        float alpha = stroke->opacity * (right - left) * (1 - 0.66f * along);
        /* Blend the bright core and its dark edge together. */
        int first = (int)ceilf(center - width - 1.5f), last = (int)floorf(center + width + 1.5f);
        for (int j = first; j <= last; j++)
            blend_wind_pixel(surface, bounds, origin, &nearby, steep ? j : i, steep ? i : j,
                             alpha, fabsf(center - j), width);
    }
}

static void advance_wind(WeatherMap *view, const MapFrame *frame) {
    if (!view->wind) view->wind = calloc(1, sizeof *view->wind);
    WindFlow *flow = view->wind;
    if (!flow) return;
    flow->stroke_count = 0;
    if (!wind_available()) return;
    if (!same_map_view(&flow->frame, frame)) reset_wind(flow, frame);
    ULONGLONG now = GetTickCount64();
    float max_dt = max(0.15f, view->wind_interval * 0.0015f);
    float dt = view->wind_timer && flow->last_frame ?
        min(max_dt, (now - flow->last_frame) * 0.001f) : 0;
    flow->last_frame = view->wind_timer ? now : 0;
    const WeatherGrid *grid = feed.layers[WEATHER_WIND_SPEED];
    RECT bounds = flow->bounds;
    float dpi = max(0.75f, frame->dpi / 96.0f);
    flow->radius = min(WIND_MAX_RADIUS - 1.5f, 1.65f * dpi);
    for (unsigned i = 0; i < flow->count; i++) {
        WindParticle *p = &flow->particles[i];
        p->age += dt;
        if (p->age >= p->lifetime) spawn_wind(flow, i, FALSE);
        float edge = min(min(p->x - bounds.left, bounds.right - p->x),
                         min(p->y - bounds.top, bounds.bottom - p->y));
        if (edge < 0) {
            if (dt > 0) spawn_wind(flow, i, FALSE);
            continue;
        }
        WindVector velocity = sample_wind(frame, grid, feed.directions, p->x, p->y);
        float strength = sqrtf(velocity.x * velocity.x + velocity.y * velocity.y);
        if (strength < 0.5f) continue;
        float motion = min(66.0f, 9.0f + strength * 0.7f) * dpi / strength;
        p->x += velocity.x * motion * dt;
        p->y += velocity.y * motion * dt;
        float length = min((float)WIND_MAX_LENGTH, (13.0f + min(9.0f, strength * 0.25f)) * dpi);
        float opacity = wind_fade(p->age / 0.65f) * wind_fade((p->lifetime - p->age) / 0.85f) *
                        wind_fade(edge / (length + 4.0f)) * wind_fade(strength / 3.0f);
        if (opacity > 1.0f / 256)
            flow->strokes[flow->stroke_count++] = (WindStroke){
                p->x, p->y, opacity, { velocity.x * length / strength, velocity.y * length / strength }
            };
    }
}

static void present_preview_wind(WeatherMap *view, HDC dc, MapSurface *surface, const MapFrame *frame,
                                 const MapBadges *badges) {
    advance_wind(view, frame);
    WindFlow *flow = view->wind;
    if (flow) {
        GdiFlush();
        for (unsigned i = 0; i < flow->stroke_count; i++)
            draw_wind_stroke(surface, flow->bounds, (POINT){0}, badges, &flow->strokes[i], flow->radius);
    }
    BitBlt(dc, 0, 0, surface->width, surface->height, surface->dc, 0, 0, SRCCOPY);
}

static void release_wind_backdrop(WeatherMap *view) {
    WindBackdrop *backdrop = view->wind_backdrop;
    if (!backdrop) return;
    free(backdrop->runs);
    free(backdrop->tiles);
    free(backdrop->damage);
    release_surface(&backdrop->scratch);
    free(backdrop);
    view->wind_backdrop = NULL;
}

static BOOL pack_wind_backdrop(WeatherMap *view, const MapSurface *image) {
    WindBackdrop *backdrop = calloc(1, sizeof *backdrop);
    if (!backdrop) return FALSE;
    view->wind_backdrop = backdrop;
    backdrop->columns = (image->width + WIND_TILE_SIZE - 1) / WIND_TILE_SIZE;
    backdrop->rows = (image->height + WIND_TILE_SIZE - 1) / WIND_TILE_SIZE;
    backdrop->tiles = calloc((size_t)backdrop->columns * backdrop->rows, sizeof *backdrop->tiles);
#ifdef ASCIIWALL_MONITOR_TEST
    extern BOOL fail_wall_pack(void);
    if (fail_wall_pack()) {
        free(backdrop->tiles);
        backdrop->tiles = NULL;
    }
#endif
    backdrop->damage = malloc(sizeof(RGNDATAHEADER) + (size_t)backdrop->columns * WIND_BAND_ROWS * sizeof(RECT));
    if (!backdrop->tiles || !backdrop->damage ||
        !resize_surface(&backdrop->scratch, backdrop->columns * WIND_TILE_SIZE, WIND_TILE_SIZE * WIND_BAND_ROWS)) {
        release_wind_backdrop(view);
        return FALSE;
    }

    /* Nearest-neighbor heat colors and flat map artwork compress into short color runs.
       Each tile is independent so motion never needs to decode the rest of the map. */
    size_t used = 0, capacity = 0;
    for (int row = 0; row < backdrop->rows; row++) {
        for (int column = 0; column < backdrop->columns; column++) {
            enum { TILE_PIXELS = WIND_TILE_SIZE * WIND_TILE_SIZE };
            if (capacity - used < TILE_PIXELS) {
                size_t next = max(16384u, capacity + capacity / 2);
                uint32_t *runs = realloc(backdrop->runs, next * sizeof *runs);
                if (!runs) {
                    release_wind_backdrop(view);
                    return FALSE;
                }
                backdrop->runs = runs;
                capacity = next;
            }
            WindTile *tile = &backdrop->tiles[(size_t)row * backdrop->columns + column];
            tile->offset = used;
            int left = column * WIND_TILE_SIZE, top = row * WIND_TILE_SIZE;
            unsigned span = 0;
            uint32_t color = 0;
            for (int y = top; y < top + WIND_TILE_SIZE; y++) {
                const uint32_t *source = image->pixels + (size_t)min(y, image->height - 1) * image->width;
                for (int x = left; x < left + WIND_TILE_SIZE; x++) {
                    uint32_t next = source[min(x, image->width - 1)] & 0xFFFFFFu;
                    if (span == 256 || next != color) {
                        if (span) backdrop->runs[used++] = color | (span - 1u) << 24;
                        span = 0;
                        color = next;
                    }
                    span++;
                }
            }
            backdrop->runs[used++] = color | (span - 1u) << 24;
        }
    }
    uint32_t *runs = realloc(backdrop->runs, used * sizeof *runs);
    if (runs) backdrop->runs = runs;
    return TRUE;
}

static void index_wind_strokes(WindBackdrop *backdrop, const WindFlow *flow) {
    size_t count = (size_t)backdrop->columns * backdrop->rows;
    for (size_t i = 0; i < count; i++) {
        WindTile *tile = &backdrop->tiles[i];
        tile->was_animated = tile->first_stroke != 0;
        tile->first_stroke = 0;
    }
    if (!flow) return;
    unsigned next = 0;
    for (unsigned i = 0; i < flow->stroke_count; i++) {
        const WindStroke *stroke = &flow->strokes[i];
        int left = max(0, (int)floorf(min(stroke->x, stroke->x - stroke->tail.x) - WIND_MAX_RADIUS));
        int top = max(0, (int)floorf(min(stroke->y, stroke->y - stroke->tail.y) - WIND_MAX_RADIUS));
        int right = (int)ceilf(max(stroke->x, stroke->x - stroke->tail.x) + WIND_MAX_RADIUS);
        int bottom = (int)ceilf(max(stroke->y, stroke->y - stroke->tail.y) + WIND_MAX_RADIUS);
        /* A stroke fits in at most three tiles along either axis. */
        for (int row = top / WIND_TILE_SIZE; row <= bottom / WIND_TILE_SIZE && row < backdrop->rows; row++) {
            for (int column = left / WIND_TILE_SIZE;
                 column <= right / WIND_TILE_SIZE && column < backdrop->columns; column++) {
                WindTile *tile = &backdrop->tiles[(size_t)row * backdrop->columns + column];
                backdrop->links[next] = (WindTileLink){ i, tile->first_stroke };
                tile->first_stroke = ++next;
            }
        }
    }
}

static void unpack_wind_tile(uint32_t *pixels, int pitch, const uint32_t *runs) {
    unsigned left = 0;
    uint32_t color = 0;
    for (int y = 0; y < WIND_TILE_SIZE; y++, pixels += pitch) {
        int x = 0;
        while (x < WIND_TILE_SIZE) {
            if (!left) {
                uint32_t run = *runs++;
                left = (run >> 24) + 1;
                color = run & 0xFFFFFFu;
            }
            unsigned count = min(left, (unsigned)(WIND_TILE_SIZE - x));
            int end = x + count;
            while (x < end) pixels[x++] = color;
            left -= count;
        }
    }
}

static void present_wind_band(HDC dc, HDC source, RGNDATA *damage, int top) {
    RGNDATAHEADER *header = &damage->rdh;
    if (!header->nCount) return;
    /* Only these rectangles have been composed in the scratch band. */
    header->nRgnSize = header->nCount * sizeof(RECT);
    HRGN region = ExtCreateRegion(NULL, sizeof *header + header->nRgnSize, damage);
    int saved = region ? SaveDC(dc) : 0;
    if (saved && ExtSelectClipRgn(dc, region, RGN_AND) != ERROR) {
        RECT bounds = header->rcBound;
        BitBlt(dc, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
               source, bounds.left, bounds.top - top, SRCCOPY);
    } else {
        const RECT *rects = (const RECT *)damage->Buffer;
        for (DWORD i = 0; i < header->nCount; i++) {
            RECT rect = rects[i];
            BitBlt(dc, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                   source, rect.left, rect.top - top, SRCCOPY);
        }
    }
    if (saved) RestoreDC(dc, saved);
    if (region) DeleteObject(region);
    GdiFlush();
}

static void present_wind_tiles(WeatherMap *view, HDC dc, RECT plot, RECT damage, BOOL animation) {
    WindBackdrop *backdrop = view->wind_backdrop;
    WindFlow *flow = view->wind;
    MapSurface scratch = backdrop->scratch;
    int first_row = damage.top / WIND_TILE_SIZE;
    int last_row = (damage.bottom + WIND_TILE_SIZE - 1) / WIND_TILE_SIZE;
    RGNDATAHEADER *header = &backdrop->damage->rdh;
    RECT *rects = (RECT *)backdrop->damage->Buffer;
    for (int band = first_row; band < last_row; band += WIND_BAND_ROWS) {
        *header = (RGNDATAHEADER){ .dwSize = sizeof *header, .iType = RDH_RECTANGLES };
        for (int row = band; row < min(last_row, band + WIND_BAND_ROWS); row++) {
            for (int column = damage.left / WIND_TILE_SIZE; column * WIND_TILE_SIZE < damage.right; column++) {
                const WindTile *tile = &backdrop->tiles[(size_t)row * backdrop->columns + column];
                if (animation && !tile->was_animated && !tile->first_stroke) continue;
                int left = column * WIND_TILE_SIZE, top = row * WIND_TILE_SIZE;
                RECT bounds = { left, top, min(left + WIND_TILE_SIZE, plot.right), min(top + WIND_TILE_SIZE, plot.bottom) };
                int source_y = (row - band) * WIND_TILE_SIZE;
                scratch.pixels = backdrop->scratch.pixels + (size_t)source_y * scratch.width + left;
                unpack_wind_tile(scratch.pixels, scratch.width, backdrop->runs + tile->offset);
                RECT clipped;
                if (flow && IntersectRect(&clipped, &bounds, &flow->bounds)) {
                    for (unsigned link = tile->first_stroke; link; link = backdrop->links[link - 1].next) {
                        const WindStroke *stroke = &flow->strokes[backdrop->links[link - 1].stroke];
                        draw_wind_stroke(&scratch, clipped, (POINT){left, top}, &view->wind_badges, stroke, flow->radius);
                    }
                }
                RECT *area = &header->rcBound;
                if (!header->nCount) *area = bounds;
                else {
                    area->left = min(area->left, bounds.left);
                    area->right = max(area->right, bounds.right);
                    area->bottom = bounds.bottom;
                }
                RECT *previous = header->nCount ? &rects[header->nCount - 1] : NULL;
                if (previous && previous->top == top && previous->right == left) previous->right = bounds.right;
                else rects[header->nCount++] = bounds;
            }
        }
        present_wind_band(dc, scratch.dc, backdrop->damage, band * WIND_TILE_SIZE);
#ifdef ASCIIWALL_MONITOR_TEST
        extern void observe_wind_band(void);
        if (animation && header->nCount) observe_wind_band();
#endif
    }
}

static const unsigned char *city_near_center(MapLines cities, const MapFrame *frame, unsigned threshold) {
    if (!show_regions(frame)) return NULL;
    const unsigned char *nearest = NULL, *city = cities.data;
    size_t remaining = cities.size;
    double x_factor = frame->scale / (frame->plot.right * 0.14),
           y_factor = frame->scale / (frame->plot.bottom * 0.20);
    double best = 1.0;
    while (remaining >= 9) {
        unsigned prominence = map_word(city) | (unsigned)map_word(city + 2) << 16;
        size_t bytes = 9u + city[8];
        if (bytes > remaining || (prominence < threshold && frame->camera.zoom < 24)) break;
        double lat = (int16_t)map_word(city + 4) / 100.0;
        double dy = (lat - frame->camera.latitude) * y_factor;
        if (fabs(dy) < 1) {
            double lon = (int16_t)map_word(city + 6) / 100.0;
            // A searched town may be smaller than the normal label cutoff.
            if (lat == frame->camera.latitude && lon == frame->camera.longitude) return city;
            double dx = wrap_longitude(lon - frame->camera.longitude) * x_factor;
            double distance = dx * dx + dy * dy;
            if (prominence >= threshold && distance < best) {
                nearest = city;
                best = distance;
            }
        }
        city += bytes;
        remaining -= bytes;
    }
    return nearest;
}

static void paint_cities(MapLines cities, HDC dc, const MapFrame *frame, const WeatherGrid *grid,
                         const WeatherObservations *observations, const WeatherDirections *directions,
                         BOOL wallpaper, MapBadges *badges) {
    RECT plot = frame->plot;
    double scale = frame->scale;
    RECT occupied[WALLPAPER_CITY_LIMIT + 1];
    unsigned used = 0;
    int gap = max(3, MulDiv(5, frame->dpi, 96));
    SetBkMode(dc, TRANSPARENT);
    if (wallpaper) {
        WCHAR info[160];
        model_status(info, frame->camera.layer, TRUE);
        SIZE size;
        if (GetTextExtentPoint32W(dc, info, (int)wcslen(info), &size)) {
            RECT badge = { max(gap, plot.right - size.cx - 4 * gap), 2 * gap,
                           plot.right - 2 * gap, size.cy + 4 * gap };
            paint_badge(dc, badge, 2 * gap, info);
            occupied[used++] = badge;
            if (badges) badges->bounds[badges->count++] = badge;
        }
    }
    uint64_t now = weather_now();
    BOOL recent_grid = grid && now - min(now, grid->valid_time) <= 3 * 36000000000ULL;
    if (!recent_grid && !observations) return;
    const unsigned char *city = cities.data;
    size_t remaining = cities.size;
    unsigned threshold = city_threshold(frame->camera.zoom);
    unsigned limit = used + (wallpaper ? WALLPAPER_CITY_LIMIT : PREVIEW_CITY_LIMIT);
    int horizontal_gap = max(gap, plot.right / 28), vertical_gap = max(gap, plot.bottom / 12);
    const unsigned char *center = badges->centered_city;
    badges->centered_city = NULL;
    if (!center) center = city_near_center(cities, frame, threshold);
    BOOL reserve_center = center != NULL;
    while (remaining >= 9 && used < limit) {
        const unsigned char *candidate = reserve_center ? center : city;
        unsigned prominence = map_word(candidate) | (unsigned)map_word(candidate + 2) << 16;
        if (!reserve_center && prominence < threshold) break;
        unsigned length = candidate[8];
        if (reserve_center) reserve_center = FALSE;
        else {
            if (length > remaining - 9) break;
            city += 9 + length;
            remaining -= 9 + length;
            if (candidate == center) continue;
        }
        double lat = (int16_t)map_word(candidate + 4) / 100.0;
        double lon = (int16_t)map_word(candidate + 6) / 100.0;
        const char *name = (const char *)candidate + 9;
        int y = (int)lround(plot.bottom / 2.0 - (lat - frame->camera.latitude) * scale);
        if (y < gap || y >= plot.bottom - gap) continue;
        int x = (int)lround(plot.right / 2.0 + wrap_longitude(lon - frame->camera.longitude) * scale);
        if (x < gap || x >= plot.right - gap) continue;

        double value;
        int bearing = -1;
        WeatherLayer layer = base_layer(frame->camera.layer);
        BOOL observed = weather_station_value(observations, now, layer, lon, lat, &value, &bearing);
        if (!observed) {
            if (!recent_grid) continue;
            value = grid_value(grid, wrap_longitude(lon), lat);
            bearing = wind_bearing(directions, wrap_longitude(lon), lat);
        }
        WCHAR label[280];
        int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, length, label, 256);
        if (!chars) continue;
        if (layer == WEATHER_TEMPERATURE)
            swprintf(label + chars, ARRAYSIZE(label) - chars, L"  %ls%ld\u00b0C", observed ? L"" : L"~", lround(value));
        else {
            const WCHAR *const arrows[] = { L" \u2191", L" \u2197", L" \u2192", L" \u2198",
                                            L" \u2193", L" \u2199", L" \u2190", L" \u2196" };
            const WCHAR *arrow = layer == WEATHER_WIND_SPEED && bearing >= 0 && value >= 1 ?
                arrows[((bearing + 22) / 45) % ARRAYSIZE(arrows)] : L"";
            swprintf(label + chars, ARRAYSIZE(label) - chars, L"  %ls%ld km/h%ls",
                     observed ? L"" : L"~", lround(value), arrow);
        }
        SIZE size;
        if (!GetTextExtentPoint32W(dc, label, (int)wcslen(label), &size)) continue;
        int half_width = size.cx / 2 + gap, half_height = size.cy / 2 + gap / 2;
        RECT badge = { x - half_width, y - half_height, x + half_width + 1, y + half_height + 1 };
        if (badge.left < 0 || badge.right > plot.right || badge.top < 0 || badge.bottom > plot.bottom)
            continue;
        BOOL overlaps = FALSE;
        for (unsigned i = 0; i < used && !overlaps; i++) {
            RECT intersection;
            overlaps = IntersectRect(&intersection, &badge, &occupied[i]);
        }
        if (overlaps) continue;
        paint_badge(dc, badge, 2 * gap, label);
#ifdef ASCIIWALL_MONITOR_TEST
        extern void observe_map_city(const char *, unsigned, int, int);
        if (!wallpaper) observe_map_city(name, length, x, y);
#endif
        if (!wallpaper && abs(x - plot.right / 2) <= half_height &&
            abs(y - plot.bottom / 2) <= half_height)
            badges->centered_city = candidate;
        if (badges) badges->bounds[badges->count++] = badge;
        InflateRect(&badge, horizontal_gap, vertical_gap);
        occupied[used++] = badge;
    }
}

static void paint_overlays(MapDrawing *drawing, HDC dc, const MapFrame *frame, RECT canvas,
                           const WeatherGrid *grid, const WeatherObservations *observations,
                           const WeatherDirections *directions, BOOL wallpaper, MapBadges *badges) {
    int saved = SaveDC(dc);
    if (!saved) return;
    IntersectClipRect(dc, 0, 0, canvas.right, canvas.bottom);
    if (!wallpaper && !drawing->graphics_token) {
        GdiplusStartupInput input = { .GdiplusVersion = 1 };
        GdiplusStartup(&drawing->graphics_token, &input, NULL);
    }
    GpGraphics *graphics = NULL;
    if (drawing->graphics_token && GdipCreateFromHDC(dc, &graphics) == Ok)
        GdipSetSmoothingMode(graphics, SmoothingModeAntiAlias);
    float dpi_scale = frame->dpi / 96.0f;
    BOOL detailed = show_regions(frame);
    if (detailed)
        draw_map_lines(dc, graphics, frame, canvas, drawing->regions,
                       grid ? 0x98405a72 : 0xb075a0b2, 0.65f * dpi_scale);
    draw_map_lines(dc, graphics, frame, canvas, detailed ? drawing->coast : drawing->overview_coast,
                   grid ? 0xba233e50 : 0xdc91acbb, 0.65f * dpi_scale);
    if (frame->camera.zoom >= 1.5)
        draw_map_lines(dc, graphics, frame, canvas, detailed ? drawing->borders : drawing->overview_borders,
                       grid ? 0xe82a384e : 0xf0a9c2ce, (detailed ? 1.4f : 1.05f) * dpi_scale);
    if (graphics) GdipDeleteGraphics(graphics);
    if (!drawing->label_font || drawing->label_dpi != frame->dpi) {
        if (drawing->label_font) DeleteObject(drawing->label_font);
        drawing->label_dpi = frame->dpi;
        int height = max(8, MulDiv(wallpaper ? 15 : 11, frame->dpi, 96));
        drawing->label_font = CreateFontW(-height, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    }
    if (drawing->label_font) SelectObject(dc, drawing->label_font);
    SetViewportOrgEx(dc, (canvas.right - frame->plot.right) / 2,
                    (canvas.bottom - frame->plot.bottom) / 2, NULL);
    paint_cities(drawing->cities, dc, frame, grid, observations, directions, wallpaper, badges);
    RestoreDC(dc, saved);
}

static void release_drawing(MapDrawing *drawing) {
    if (drawing->label_font) DeleteObject(drawing->label_font);
    if (drawing->graphics_token) GdiplusShutdown(drawing->graphics_token);
}

static BOOL same_map_view(const MapFrame *a, const MapFrame *b) {
    return a->plot.right == b->plot.right && a->plot.bottom == b->plot.bottom && a->dpi == b->dpi &&
        a->camera.zoom == b->camera.zoom && a->camera.latitude == b->camera.latitude &&
        a->camera.longitude == b->camera.longitude;
}

static BOOL same_frame(const MapFrame *a, const MapFrame *b) {
    return a->camera.layer == b->camera.layer && same_map_view(a, b);
}

static MapFrame map_frame(const WeatherMap *view, RECT plot) {
    RECT client;
    GetClientRect(view->window, &client);
    return (MapFrame){ view->camera, plot, map_scale(view->camera, plot), map_dpi(view, client.right) };
}

static void release_preview(MapPreview *preview) {
    if (InterlockedDecrement(&preview->references)) return;
    WeatherMap pending = { .wind_backdrop = preview->packed };
    release_wind_backdrop(&pending);
    CloseHandle(preview->wake);
    free(preview);
}

static SRWLOCK preview_graphics_lock = SRWLOCK_INIT;

static BOOL wall_request_current(MapPreview *preview, uint64_t request) {
    AcquireSRWLockShared(&preview->lock);
    BOOL current = preview->window && request == preview->request_id;
    ReleaseSRWLockShared(&preview->lock);
    return current;
}

/* The record points into the immutable city resource. A pan or a latitude
   clamp changes the center and returns label selection to the normal rules. */
static const unsigned char *centered_city(const MapPreview *preview, WeatherCamera camera) {
    WeatherCamera shown = preview->presented.camera;
    return shown.longitude == camera.longitude && shown.latitude == camera.latitude &&
           camera.zoom <= shown.zoom ? preview->badges.centered_city : NULL;
}

static DWORD WINAPI render_preview(LPVOID context) {
    MapPreview *preview = context;
    MapSurface back = {0};
    WeatherGrid grid;
    WeatherDirections directions;
    WeatherObservations observations;
    uint64_t revision = 0;
    WeatherLayer cached_layer = WEATHER_LAYER_COUNT;
    uint64_t direction_time = 0;
    uint64_t cached_time = 0, station_time = 0, last_request = 0;
    ULONGLONG next_frame = 0;
    while (WaitForSingleObject(preview->wake, INFINITE) == WAIT_OBJECT_0) {
        ULONGLONG now = GetTickCount64();
        if (now < next_frame) Sleep((DWORD)(next_frame - now));
        AcquireSRWLockExclusive(&preview->lock);
        HWND window = preview->window;
        uint64_t request = preview->request_id;
        MapFrame frame = preview->requested;
        MapBadges badges = { .centered_city = centered_city(preview, frame.camera) };
        BOOL changed = revision != preview->requested_revision;
        revision = preview->requested_revision;
        if (changed || cached_layer != frame.camera.layer || cached_time != preview->requested_time) {
            cached_layer = frame.camera.layer;
            cached_time = preview->requested_time;
            if (cached_time) grid = preview->grid;
        }
        if (changed || direction_time != preview->directions.valid_time) {
            direction_time = preview->directions.valid_time;
            if (direction_time) directions = preview->directions;
        }
        if (changed || station_time != preview->requested_stations_time) {
            station_time = preview->requested_stations_time;
            if (station_time) observations = preview->observations;
        }
        ReleaseSRWLockExclusive(&preview->lock);
        if (!window) break;
        if (frame.scale <= 0 || last_request == request) continue;
        last_request = request;
        next_frame = GetTickCount64() + PREVIEW_FRAME_MS;

        /* Surround the visible map with enough of the next area to reuse it during a drag. */
        RECT canvas = { 0, 0, frame.plot.right + 2 * min(160, frame.plot.right / 6),
                             frame.plot.bottom + 2 * min(96, frame.plot.bottom / 6) };
        BOOL wall = preview->wallpaper;
        if (wall) canvas = frame.plot;
        const WeatherGrid *data = cached_time ? &grid : NULL;
        if (!resize_surface(&back, canvas.right, canvas.bottom)) continue;
        if (wall) {
            double ratio = min(1.0, min(720.0 / canvas.right, 480.0 / canvas.bottom));
            MapSurface base = {0};
            if (!resize_surface(&base, (int)ceil(canvas.right * ratio), (int)ceil(canvas.bottom * ratio))) {
                release_surface(&base);
                release_surface(&back);
                continue;
            }
            render_plot(&base, &frame, canvas, data);
            if (!wall_request_current(preview, request)) {
                release_surface(&base);
                release_surface(&back);
                continue;
            }
            StretchBlt(back.dc, 0, 0, canvas.right, canvas.bottom, base.dc, 0, 0, base.width, base.height, SRCCOPY);
            GdiFlush();
            release_surface(&base);
        } else render_plot(&back, &frame, canvas, data);
        /* Recently closed previews can still be releasing their GDI+ resources. */
        if (!wall) AcquireSRWLockExclusive(&preview_graphics_lock);
        AcquireSRWLockShared(&preview->lock);
        window = preview->window;
        ReleaseSRWLockShared(&preview->lock);
        if (!window) {
            if (!wall) ReleaseSRWLockExclusive(&preview_graphics_lock);
            break;
        }
#ifdef ASCIIWALL_MONITOR_TEST
        extern void observe_wall_overlays(void);
        if (wall) observe_wall_overlays();
#endif
        paint_overlays(&preview->drawing, back.dc, &frame, canvas, data,
                       station_time ? &observations : NULL, direction_time ? &directions : NULL, wall, &badges);
        if (!wall) ReleaseSRWLockExclusive(&preview_graphics_lock);
        GdiFlush();
        WeatherMap result = {0};
        if (wall) {
            // The same camera and feed won't queue another frame. Give a transient
            // allocation failure one retry without rendering the image again.
            BOOL packed = FALSE;
            if (wall_request_current(preview, request)) {
                packed = pack_wind_backdrop(&result, &back);
                if (!packed) {
                    Sleep(100);
                    packed = wall_request_current(preview, request) && pack_wind_backdrop(&result, &back);
                }
            }
            release_surface(&back);
            if (!packed) continue;
        }

        AcquireSRWLockExclusive(&preview->lock);
        /* Settings reprojects intermediate frames while the next camera is queued.
           A wallpaper must match its request exactly. */
        if (!preview->window || (wall && request != preview->request_id)) {
            BOOL closed = !preview->window;
            ReleaseSRWLockExclusive(&preview->lock);
            release_wind_backdrop(&result);
            if (closed) break;
            continue;
        }
        WindBackdrop *old_packed = preview->packed;
        preview->packed = result.wind_backdrop;
        result.wind_backdrop = old_packed;
        preview->completed = request;
        MapSurface old = preview->front;
        preview->front = back;
        back = old;
        preview->presented = frame;
        preview->badges = badges;
        if (preview->window && !preview->notification_pending)
            preview->notification_pending = PostMessageW(preview->window, WM_MAP_FRAME, 0, (LPARAM)preview);
        if (!preview->notification_pending) InvalidateRect(preview->window, NULL, FALSE);
        ReleaseSRWLockExclusive(&preview->lock);
        release_wind_backdrop(&result);
    }
    release_surface(&back);
    release_surface(&preview->front);
    AcquireSRWLockExclusive(&preview_graphics_lock);
    release_drawing(&preview->drawing);
    ReleaseSRWLockExclusive(&preview_graphics_lock);
    release_preview(preview);
    return 0;
}

static MapPreview *start_preview(const WeatherMap *view) {
    MapPreview *preview = calloc(1, sizeof *preview);
    if (!preview) return NULL;
    preview->wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    preview->window = view->window;
    preview->references = 2;
    preview->wallpaper = view->wallpaper;
    preview->drawing = view->drawing;
    HANDLE worker = preview->wake ? CreateThread(NULL, 0, render_preview, preview, 0, NULL) : NULL;
    if (!worker) {
        if (preview->wake) CloseHandle(preview->wake);
        free(preview);
        return NULL;
    }
    CloseHandle(worker);
    return preview;
}

static void queue_preview(WeatherMap *view, RECT plot) {
    MapPreview *preview = view->preview;
    MapFrame frame = map_frame(view, plot);
    if (frame.scale <= 0) return;
    keep_in_bounds(view, plot, frame.scale);
    frame.camera = view->camera;
    const WeatherGrid *grid = feed.layers[base_layer(frame.camera.layer)];
    uint64_t time = grid ? grid->valid_time : 0;
    uint64_t direction_time = frame.camera.layer == WEATHER_WIND_SPEED && feed.directions ?
        feed.directions->valid_time : 0;
    uint64_t station_time = feed.observations ? feed.observations->checked_time : 0;
    AcquireSRWLockExclusive(&preview->lock);
    if (!same_frame(&preview->requested, &frame) || preview->requested_revision != feed.revision) {
        BOOL changed = preview->requested_revision != feed.revision;
        if (time && (changed || preview->requested.camera.layer != frame.camera.layer || preview->requested_time != time))
            preview->grid = *grid;
        preview->requested = frame;
        preview->requested_revision = feed.revision;
        preview->requested_time = time;
        if (direction_time && (changed || preview->directions.valid_time != direction_time))
            preview->directions = *feed.directions;
        else if (!direction_time) preview->directions.valid_time = 0;
        if (station_time && (changed || preview->requested_stations_time != station_time))
            preview->observations = *feed.observations;
        preview->requested_stations_time = station_time;
        if (view->wallpaper) view->dirty = TRUE;
        preview->request_id++;
        SetEvent(preview->wake);
    }
    ReleaseSRWLockExclusive(&preview->lock);
}

static void present_preview(WeatherMap *view, HDC dc, RECT plot) {
    MapPreview *preview = view->preview;
    MapBadges badges = {0};
    BOOL animate = FALSE;
    AcquireSRWLockExclusive(&preview->lock);
    const MapSurface *surface = &preview->front;
    BOOL ready = surface->bitmap && base_layer(preview->presented.camera.layer) == base_layer(view->camera.layer);
    if (ready) {
        const MapFrame *frame = &preview->presented;
        double scale = map_scale(view->camera, plot), ratio = scale / frame->scale;
        double lon = wrap_longitude(frame->camera.longitude - view->camera.longitude);
        double lat = frame->camera.latitude - view->camera.latitude;
        int width = (int)lround(surface->width * ratio), height = (int)lround(surface->height * ratio);
        int left = (int)lround((plot.right - width) / 2.0 + lon * scale);
        int top = (int)lround((plot.bottom - height) / 2.0 - lat * scale);
        int margin_x = (surface->width - frame->plot.right) / 2,
            margin_y = (surface->height - frame->plot.bottom) / 2;
        BOOL covered = left <= 0 && top <= 0 && left + width >= plot.right && top + height >= plot.bottom;
        /* Keep the cached geography under the pointer even beyond the overscan.
           Clear only the newly exposed area until the next render arrives. */
        if (!covered) {
            int saved = SaveDC(dc);
            if (saved) {
                ExcludeClipRect(dc, left, top, left + width, top + height);
                SetDCBrushColor(dc, RGB(17, 29, 43));
                FillRect(dc, &plot, GetStockObject(DC_BRUSH));
                RestoreDC(dc, saved);
            }
        }
        if (left < plot.right && top < plot.bottom && left + width > 0 && top + height > 0) {
            animate = covered && shows_wind(view->camera.layer) && wind_available() &&
                resize_surface(&view->wind_image, plot.right, plot.bottom);
            HDC target = animate ? view->wind_image.dc : dc;
            if (covered && width == surface->width && height == surface->height)
                BitBlt(target, 0, 0, plot.right, plot.bottom, surface->dc, -left, -top, SRCCOPY);
            else {
                int saved = SaveDC(target);
                if (saved) {
                    IntersectClipRect(target, 0, 0, plot.right, plot.bottom);
                    SetStretchBltMode(target, COLORONCOLOR);
                    StretchBlt(target, left, top, width, height, surface->dc, 0, 0,
                               surface->width, surface->height, SRCCOPY);
                    RestoreDC(target, saved);
                }
            }
            if (animate) {
                for (unsigned i = 0; i < preview->badges.count; i++) {
                    RECT badge = preview->badges.bounds[i];
                    badges.bounds[badges.count++] = (RECT){
                        left + (int)floor((margin_x + badge.left) * ratio) - 1,
                        top + (int)floor((margin_y + badge.top) * ratio) - 1,
                        left + (int)ceil((margin_x + badge.right) * ratio) + 1,
                        top + (int)ceil((margin_y + badge.bottom) * ratio) + 1
                    };
                }
            }
        }
        /* The renderer can acquire the old front surface immediately after the swap. */
        GdiFlush();
    } else {
        SetDCBrushColor(dc, RGB(17, 29, 43));
        FillRect(dc, &plot, GetStockObject(DC_BRUSH));
    }
    ReleaseSRWLockExclusive(&preview->lock);
    if (animate) {
        MapFrame frame = map_frame(view, plot);
        present_preview_wind(view, dc, &view->wind_image, &frame, &badges);
    }
}

static void present_wall(WeatherMap *view, HDC dc, RECT plot, RECT damage) {
    MapPreview *worker = view->preview;
    WeatherMap old = {0};
    if (worker && view->wind_interval) {
        AcquireSRWLockExclusive(&worker->lock);
        if (worker->packed && worker->completed == worker->request_id &&
            EqualRect(&worker->presented.plot, &plot)) {
            if (view->fallback) DeleteObject(view->fallback);
            view->fallback = NULL;
            old.wind_backdrop = view->wind_backdrop;
            view->wind_backdrop = worker->packed;
            worker->packed = NULL;
#ifdef ASCIIWALL_MONITOR_TEST
            extern void observe_wall_frame(WeatherCamera camera);
            observe_wall_frame(worker->presented.camera);
#endif
            view->packed_plot = plot;
            view->wind_badges = worker->badges;
            view->dirty = FALSE;
        }
        ReleaseSRWLockExclusive(&worker->lock);
        release_wind_backdrop(&old);
    }
    if (wall_frame_visible(view, plot)) {
        if (IntersectRect(&damage, &damage, &plot)) present_wind_tiles(view, dc, plot, damage, FALSE);
    } else {
        if (!view->fallback)
            view->fallback = LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDB_DISCOVER_WEATHER),
                                        IMAGE_BITMAP, 0, 0, 0);
        HBITMAP poster = view->fallback;
        BITMAP size;
        HDC source = poster ? CreateCompatibleDC(dc) : NULL;
        HGDIOBJ original = source ? SelectObject(source, poster) : NULL;
        if (original && GetObjectW(poster, sizeof size, &size)) {
            StretchBlt(dc, 0, 0, plot.right, plot.bottom, source, 0, 0, size.bmWidth, size.bmHeight, SRCCOPY);
            SelectObject(source, original);
        } else FillRect(dc, &plot, GetStockObject(BLACK_BRUSH));
        if (source) DeleteDC(source);
    }
}

static void paint_legend(HWND map, HDC dc, const RECT *panel, WeatherLayer layer) {
    layer = base_layer(layer);
    HBRUSH background = CreateSolidBrush(RGB(17, 29, 43));
    if (background) {
        FillRect(dc, panel, background);
        DeleteObject(background);
    }
    int dpi = MulDiv(panel->right, 96, WEATHER_MAP_WIDTH), inset = MulDiv(12, dpi, 96);
    int bar_width = max(5, MulDiv(13, dpi, 96));
    RECT title = { panel->left + inset, inset, panel->right, inset + MulDiv(22, dpi, 96) };
    HFONT font = (HFONT)SendMessageW(map, WM_GETFONT, 0, 0);
    if (font) SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(228, 237, 247));
    DrawTextW(dc, layer_names[layer], -1, &title, DT_SINGLELINE | DT_NOPREFIX);
    int start = title.bottom + MulDiv(5, dpi, 96), end = panel->bottom - inset;
    if (end <= start) return;
    SelectObject(dc, GetStockObject(DC_BRUSH));
    BOOL temp = layer == WEATHER_TEMPERATURE;
    for (int y = start; y < end; y++) {
        double fraction = (double)(y - start) / max(1, end - start - 1);
        uint32_t color = layer_color(layer, temp ? 50 - 100 * fraction : 120 * (1 - fraction));
        SetDCBrushColor(dc, RGB(color >> 16, color >> 8, color));
        PatBlt(dc, title.left, y, bar_width, 1, PATCOPY);
    }
    const WCHAR *const labels[] = { L"+50 \u00b0C", L"+25", L"0", L"\u2212" L"25", L"\u2212" L"50" };
    const WCHAR *const winds[] = { L"120 km/h", L"90", L"60", L"30", L"0" };
    for (int i = 0; i < ARRAYSIZE(labels); i++) {
        int y = start + i * (end - start - 1) / (ARRAYSIZE(labels) - 1);
        RECT label = { title.left + bar_width + inset / 2, y - inset / 2, panel->right, y + inset };
        DrawTextW(dc, temp ? labels[i] : winds[i], -1, &label, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    }
}

static void zoom_at(HWND map, WeatherMap *view, double factor, const POINT *cursor) {
    RECT plot = plot_bounds(view);
    double scale = map_scale(view->camera, plot);
    if (!scale) return;
    double zoom = min(MAX_ZOOM, max(1.0, view->camera.zoom * factor));
    if (zoom == view->camera.zoom) return;
    // Keep an intentionally centered city fixed even when the wheel is off-center.
    if (cursor && factor < 1 && view->preview) {
        AcquireSRWLockShared(&view->preview->lock);
        if (centered_city(view->preview, view->camera)) cursor = NULL;
        ReleaseSRWLockShared(&view->preview->lock);
    }
    if (cursor) {
        double offset = (1 - view->camera.zoom / zoom) / scale;
        view->camera.longitude += (cursor->x - plot.right / 2.0) * offset;
        view->camera.latitude -= (cursor->y - plot.bottom / 2.0) * offset;
    }
    view->camera.zoom = zoom;
    keep_in_bounds(view, plot, map_scale(view->camera, plot));
    invalidate_map(map, view);
    show_reading(view, cursor ? *cursor : (POINT){ plot.right / 2, plot.bottom / 2 });
}

static void pan(HWND map, WeatherMap *view, double x, double y) {
    RECT plot = plot_bounds(view);
    double scale = map_scale(view->camera, plot);
    if (!scale) return;
    WeatherCamera previous = view->camera;
    view->camera.longitude += x / scale;
    view->camera.latitude += y / scale;
    keep_in_bounds(view, plot, scale);
    if (previous.longitude != view->camera.longitude || previous.latitude != view->camera.latitude)
        invalidate_map(map, view);
}

static LRESULT CALLBACK map_window(HWND map, UINT message, WPARAM w, LPARAM l,
                                   UINT_PTR subclass, DWORD_PTR context) {
    WeatherMap *view = (WeatherMap *)context;
    if (view->wallpaper && message != WM_PAINT && message != WM_ERASEBKGND &&
        message != WM_NCDESTROY && message != WM_SIZE && message != WM_MAP_FRAME &&
        (message != WM_TIMER || (w != WIND_TIMER && w != WIND_RELEASE_TIMER)))
        return DefSubclassProc(map, message, w, l);
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(map, &paint);
        RECT plot = plot_bounds(view), panel;
        GetClientRect(map, &panel);
        panel.left = plot.right;
        if (plot.right > 0 && plot.bottom > 0 && paint.rcPaint.left < plot.right) {
            update_wind_timer(view);
            if (!view->wallpaper && view->preview) present_preview(view, dc, plot);
            else present_wall(view, dc, plot, paint.rcPaint);
        }
        if (paint.rcPaint.right > panel.left) paint_legend(map, dc, &panel, view->camera.layer);
        if (GetFocus() == map) {
            InflateRect(&plot, -2, -2);
            DrawFocusRect(dc, &plot);
        }
        EndPaint(map, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_TIMER:
        if (w == WIND_RELEASE_TIMER) {
            KillTimer(map, WIND_RELEASE_TIMER);
            if (!view->wind_interval) {
                release_wind_backdrop(view);
                view->dirty = TRUE;
            }
            return 0;
        }
        if (w == WIND_TIMER) {
            update_wind_timer(view);
            if (view->wind_timer) {
                RECT plot = plot_bounds(view);
                if (wall_frame_visible(view, plot)) {
                    if (view->dirty) return 0;
                    /* Leave exposure and map changes to WM_PAINT. Wind ticks update their own rectangles. */
                    if (!GetUpdateRect(map, NULL, FALSE)) {
                        HDC dc = GetDC(map);
                        if (dc) {
                            MapFrame frame = map_frame(view, plot);
                            advance_wind(view, &frame);
                            index_wind_strokes(view->wind_backdrop, view->wind);
                            present_wind_tiles(view, dc, plot, plot, TRUE);
                            ReleaseDC(map, dc);
                        }
                    }
                } else InvalidateRect(map, &plot, FALSE);
            }
            return 0;
        }
        break;
    case WM_MAP_FRAME:
        if (view->preview && (MapPreview *)l == view->preview) {
            AcquireSRWLockExclusive(&view->preview->lock);
            view->preview->notification_pending = FALSE;
            ReleaseSRWLockExclusive(&view->preview->lock);
            RECT plot = plot_bounds(view);
            InvalidateRect(map, &plot, FALSE);
        }
        return 0;
    case WM_SIZE:
        invalidate_map(map, view);
        break;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(map, NULL, FALSE);
        break;
    case WM_KEYDOWN: {
        RECT plot = plot_bounds(view);
        POINT center = { plot.right / 2, plot.bottom / 2 };
        int step = max(1, plot.right / 12);
        switch (w) {
        case VK_LEFT: pan(map, view, -step, 0); break;
        case VK_RIGHT: pan(map, view, step, 0); break;
        case VK_UP: pan(map, view, 0, step); break;
        case VK_DOWN: pan(map, view, 0, -step); break;
        case VK_ADD: case VK_OEM_PLUS: weather_map_command(map, WEATHER_MAP_ZOOM_IN); return 0;
        case VK_SUBTRACT: case VK_OEM_MINUS: weather_map_command(map, WEATHER_MAP_ZOOM_OUT); return 0;
        case VK_HOME: weather_map_command(map, WEATHER_MAP_RESET); return 0;
        default: return DefSubclassProc(map, message, w, l);
        }
        show_reading(view, center);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        RECT plot = plot_bounds(view);
        view->last = (POINT){ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        if (PtInRect(&plot, view->last)) {
            SetFocus(map);
            SetCapture(map);
            view->dragging = GetCapture() == map;
            show_reading(view, view->last);
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT point = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        if (view->dragging) {
            pan(map, view, view->last.x - point.x, point.y - view->last.y);
            view->last = point;
        }
        ULONGLONG now = GetTickCount64();
        if (now - view->last_reading >= 25) {
            view->last_reading = now;
            show_reading(view, point);
        }
        return 0;
    }
    case WM_LBUTTONUP:
        if (view->dragging) {
            ReleaseCapture();
            show_reading(view, (POINT){ GET_X_LPARAM(l), GET_Y_LPARAM(l) });
        }
        return 0;
    case WM_CAPTURECHANGED:
        view->dragging = FALSE;
        break;
    case WM_MOUSEWHEEL: {
        POINT point = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        ScreenToClient(map, &point);
        RECT plot = plot_bounds(view);
        if (PtInRect(&plot, point)) {
            zoom_at(map, view, pow(1.35, (double)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA), &point);
            return 0;
        }
        break;
    }
    case WM_NCDESTROY:
        weather_map_close(map);
        break;
    }
    return DefSubclassProc(map, message, w, l);
}

static void update_wind_timer(WeatherMap *view) {
    BOOL wind = shows_wind(view->camera.layer);
    UINT interval = view->wallpaper ? view->wind_interval : 34;
    BOOL animate = wind && wind_available() && interval && IsWindowVisible(view->window) &&
        (view->wallpaper || !IsIconic(GetAncestor(view->window, GA_ROOT)));
    if (animate && !view->wind_timer)
        view->wind_timer = SetTimer(view->window, WIND_TIMER, interval, NULL) != 0;
    else if (!animate && view->wind_timer) {
        KillTimer(view->window, WIND_TIMER);
        view->wind_timer = FALSE;
        if (view->wind) view->wind->last_frame = 0;
    }
    if (!wind) {
        // Temperature wallpapers also keep a packed backdrop until the pause timeout.
        release_bitmap(&view->wind_image);
        if (!view->wallpaper) release_wind_backdrop(view);
    }
    if (!wind && view->wind) {
        free(view->wind);
        view->wind = NULL;
    }
}

void weather_wallpaper_set_fps(HWND map, unsigned fps) {
    DWORD_PTR context;
    if (!map || !GetWindowSubclass(map, map_window, MAP_SUBCLASS, &context)) return;
    WeatherMap *view = (WeatherMap *)context;
    fps = min(fps, 30u);
    UINT interval = fps ? (1000u + fps - 1) / fps : 0;
    if (view->wind_interval == interval) return;
    if (view->wind_timer) {
        KillTimer(map, WIND_TIMER);
        view->wind_timer = FALSE;
    }
    view->wind_interval = interval;
    if (view->wind) view->wind->last_frame = 0;
    if (interval) {
        KillTimer(map, WIND_RELEASE_TIMER);
        if (view->dirty || !view->wind_backdrop) {
            if (!view->preview) view->preview = start_preview(view);
            if (view->preview) {
                AcquireSRWLockExclusive(&view->preview->lock);
                view->preview->requested.scale = 0;
                view->preview->requested.plot.right = 0;
                ReleaseSRWLockExclusive(&view->preview->lock);
            }
            invalidate_map(map, view);
        }
    }
    else if (view->wind_backdrop)
        SetTimer(map, WIND_RELEASE_TIMER, WIND_RELEASE_MS, NULL);
    update_wind_timer(view);
}

static BOOL open_map(HWND map, HWND status, HWND reading, const WCHAR *settings_ini,
                     WeatherCamera camera, UINT dpi, BOOL wallpaper) {
    DWORD_PTR context;
    if (GetWindowSubclass(map, map_window, MAP_SUBCLASS, &context)) {
        WeatherMap *view = (WeatherMap *)context;
        if (wallpaper && (view->dpi != dpi || view->camera.zoom != camera.zoom ||
            view->camera.longitude != camera.longitude || view->camera.latitude != camera.latitude ||
            view->camera.layer != camera.layer)) {
            BOOL switched = view->camera.layer != camera.layer;
            view->dpi = dpi;
            view->camera = camera;
            if (switched) {
                sync_layers();
                start_download(FALSE);
            }
            update_wind_timer(view);
            invalidate_map(map, view);
        }
        return TRUE;
    }
    WeatherMap *view = calloc(1, sizeof *view);
    if (!view) return FALSE;
    if (!SetWindowSubclass(map, map_window, MAP_SUBCLASS, (DWORD_PTR)view)) {
        free(view);
        return FALSE;
    }
    view->window = map;
    view->status = status;
    view->reading = reading;
    view->camera = camera;
    view->wallpaper = wallpaper;
    view->dpi = dpi;
    view->drawing.coast = load_map_lines(IDR_WEATHER_COAST);
    view->drawing.borders = load_map_lines(IDR_WEATHER_BORDERS);
    view->drawing.regions = load_map_lines(IDR_WEATHER_REGIONS);
    view->drawing.overview_coast = load_map_lines(IDR_WEATHER_OVERVIEW_COAST);
    view->drawing.overview_borders = load_map_lines(IDR_WEATHER_OVERVIEW_BORDERS);
    view->drawing.cities = load_map_lines(IDR_WEATHER_CITIES);
    if (!feed.views) {
        WCHAR directory[MAX_PATH] = L"";
        settings_file_directory(settings_ini, directory);
        if (!feed.worker && wcscmp(feed.directory, directory)) {
            wcscpy(feed.directory, directory);
            memset(feed.last_attempt, 0, sizeof feed.last_attempt);
            feed.last_station_attempt = 0;
            feed.failed_layers = 0;
        }
        if (!feed.observations && *feed.directory) {
            feed.observations = malloc(sizeof *feed.observations);
            if (feed.observations && !weather_observations_read(feed.observations, feed.directory)) {
                free(feed.observations);
                feed.observations = NULL;
            }
        }
        feed.refresh_timer = SetTimer(NULL, 0, REFRESH_INTERVAL, refresh_weather);
    }
    view->next = feed.views;
    feed.views = view;
    sync_layers();
    view->preview = start_preview(view);
    update_wind_timer(view);
    if (reading) show_reading(view, (POINT){-1, -1});
    invalidate_map(map, view);
    InvalidateRect(map, NULL, FALSE);
    start_download(FALSE);
    show_status(view);
    return TRUE;
}

BOOL weather_map_open(HWND map, HWND status, HWND reading, const WCHAR *settings_ini, WeatherCamera camera) {
    return open_map(map, status, reading, settings_ini, camera, 0, FALSE);
}

BOOL weather_wallpaper_open(HWND map, const WCHAR *settings_ini, WeatherCamera camera, UINT dpi) {
    return open_map(map, NULL, NULL, settings_ini, camera, dpi ? dpi : 96, TRUE);
}

BOOL weather_map_camera(HWND map, WeatherCamera *camera) {
    DWORD_PTR context;
    if (!map || !GetWindowSubclass(map, map_window, MAP_SUBCLASS, &context)) return FALSE;
    *camera = ((WeatherMap *)context)->camera;
    return TRUE;
}

WeatherCamera weather_camera_read(const WCHAR *ini, const WCHAR *section) {
    WCHAR value[80];
    int longitude, latitude, zoom, layer = WEATHER_TEMPERATURE;
    WCHAR extra;
    GetPrivateProfileStringW(section, L"weather_view", L"", value, ARRAYSIZE(value), ini);
    int fields = swscanf(value, L"%d %d %d %d %lc", &longitude, &latitude, &zoom, &layer, &extra);
    if ((fields != 3 && fields != 4) ||
        longitude < -180000 || longitude > 180000 || latitude < -90000 || latitude > 90000 ||
        zoom < 1000 || zoom > MAX_ZOOM * 1000)
        return (WeatherCamera){0, 0, 1};
    if (layer < 0 || layer >= WEATHER_LAYER_COUNT) layer = WEATHER_TEMPERATURE;
    return (WeatherCamera){ longitude / 1000.0, latitude / 1000.0, zoom / 1000.0, layer };
}

BOOL weather_camera_write(const WCHAR *ini, const WCHAR *section, WeatherCamera camera) {
    WCHAR value[80];
    swprintf(value, ARRAYSIZE(value), L"%ld %ld %ld %d", lround(camera.longitude * 1000),
             lround(camera.latitude * 1000), lround(camera.zoom * 1000), camera.layer);
    return WritePrivateProfileStringW(section, L"weather_view", value, ini);
}

void weather_map_close(HWND map) {
    DWORD_PTR context;
    if (!map || !GetWindowSubclass(map, map_window, MAP_SUBCLASS, &context)) return;
    WeatherMap *view = (WeatherMap *)context;
    RemoveWindowSubclass(map, map_window, MAP_SUBCLASS);
    KillTimer(map, WIND_TIMER);
    KillTimer(map, WIND_RELEASE_TIMER);
    if (GetCapture() == map) ReleaseCapture();
    WeatherMap **link = &feed.views;
    while (*link != view) link = &(*link)->next;
    *link = view->next;
    if (!feed.views && feed.refresh_timer) {
        KillTimer(NULL, feed.refresh_timer);
        feed.refresh_timer = 0;
    }
    sync_layers();
    if (view->preview) {
        MapPreview *preview = view->preview;
        AcquireSRWLockExclusive(&preview->lock);
        preview->window = NULL;
        SetEvent(preview->wake);
        ReleaseSRWLockExclusive(&preview->lock);
        release_preview(preview);
    }
    free(view->wind);
    release_wind_backdrop(view);
    release_surface(&view->wind_image);
    if (view->fallback) DeleteObject(view->fallback);
    release_drawing(&view->drawing);
    free(view);
}

typedef struct {
    const unsigned char **items;
    unsigned count;
} CityMatches;

// Prefixes can be refined by typing more. Exact names need every location.
static BOOL find_cities(MapLines cities, const WCHAR *query, CityMatches *matches) {
    enum { PREFIX_LIMIT = 12 };
    unsigned capacity = 0;
    BOOL exact = FALSE;
    int length = (int)wcslen(query);
    while (cities.size >= 9) {
        const unsigned char *city = cities.data;
        size_t bytes = 9u + city[8];
        if (bytes > cities.size) break;
        cities.data += bytes;
        cities.size -= bytes;
        WCHAR name[256];
        int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)city + 9,
                                        city[8], name, ARRAYSIZE(name));
        int matched = 0;
        if (!chars || FindNLSStringEx(LOCALE_NAME_INVARIANT, FIND_STARTSWITH | NORM_IGNORECASE | NORM_IGNORENONSPACE,
                                      name, chars, query, length, &matched, NULL, NULL, 0) != 0) continue;
        if (matched == chars && !exact) {
            matches->count = 0;
            exact = TRUE;
        }
        if (matched != chars && (exact || matches->count == PREFIX_LIMIT)) continue;
        if (matches->count == capacity) {
            capacity = capacity ? capacity * 2 : PREFIX_LIMIT;
            const unsigned char **items = realloc(matches->items, capacity * sizeof *items);
            if (!items) return FALSE;
            matches->items = items;
        }
        matches->items[matches->count++] = city;
    }
    return TRUE;
}

static unsigned choose_city(HWND edit, const unsigned char **matches, unsigned count) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return 0;
    for (unsigned i = 0; i < count; i++) {
        const unsigned char *city = matches[i];
        WCHAR label[304];
        int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)city + 9,
                                        city[8], label, 256);
        double lat = (int16_t)map_word(city + 4) / 100.0, lon = (int16_t)map_word(city + 6) / 100.0;
        swprintf(label + chars, ARRAYSIZE(label) - chars, L"\t%.2f\u00b0%lc  %.2f\u00b0%lc",
                 fabs(lat), lat < 0 ? L'S' : L'N', fabs(lon), lon < 0 ? L'W' : L'E');
        AppendMenuW(menu, MF_STRING, i + 1, label);
    }
    RECT rect;
    GetWindowRect(edit, &rect);
#ifdef ASCIIWALL_MONITOR_TEST
    extern unsigned fixture_choose_city(HMENU);
    unsigned choice = fixture_choose_city(menu);
#else
    unsigned choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, rect.left, rect.bottom, 0,
                                     GetAncestor(edit, GA_ROOT), NULL);
#endif
    DestroyMenu(menu);
    return choice;
}

void weather_map_search(HWND map, HWND edit) {
    DWORD_PTR context;
    if (!GetWindowSubclass(map, map_window, MAP_SUBCLASS, &context)) return;
    WeatherMap *view = (WeatherMap *)context;
    if (view->wallpaper) return;
    WCHAR query[256];
    int length = GetWindowTextW(edit, query, ARRAYSIZE(query));
    while (length && iswspace(query[length - 1])) query[--length] = 0;
    WCHAR *start = query;
    while (iswspace(*start)) start++;
    CityMatches matches = {0};
    BOOL ok = !*start || find_cities(view->drawing.cities, start, &matches);
    if (!ok || !matches.count) {
        free(matches.items);
        wcscpy(view->current_reading, !ok ? L"City search failed. Try again." :
               *start ? L"No matching city. Try a shorter name." : L"Enter a city name.");
        SetWindowTextW(view->reading, view->current_reading);
        SetFocus(edit);
        SendMessageW(edit, EM_SETSEL, 0, -1);
        return;
    }
    unsigned choice = matches.count == 1 ? 1 : choose_city(edit, matches.items, matches.count);
    const unsigned char *city = choice && choice <= matches.count ? matches.items[choice - 1] : NULL;
    free(matches.items);
    if (!city || !GetWindowSubclass(map, map_window, MAP_SUBCLASS, &context) ||
        (WeatherMap *)context != view) return;
    WCHAR name[256];
    int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)city + 9, city[8], name, 255);
    name[chars] = 0;
    SetWindowTextW(edit, name);
    view->camera.longitude = (int16_t)map_word(city + 6) / 100.0;
    view->camera.latitude = (int16_t)map_word(city + 4) / 100.0;
    view->camera.zoom = max(24.0, view->camera.zoom);
    RECT plot = plot_bounds(view);
    invalidate_map(map, view);
    show_reading(view, (POINT){plot.right / 2, plot.bottom / 2});
    SetFocus(map);
}

void weather_map_command(HWND map, int command) {
    DWORD_PTR context;
    if (!GetWindowSubclass(map, map_window, MAP_SUBCLASS, &context)) return;
    WeatherMap *view = (WeatherMap *)context;
    RECT plot = plot_bounds(view);
    POINT center = { plot.right / 2, plot.bottom / 2 };
    switch (command) {
    case WEATHER_MAP_ZOOM_IN: zoom_at(map, view, 1.5, NULL); break;
    case WEATHER_MAP_ZOOM_OUT: zoom_at(map, view, 1 / 1.5, NULL); break;
    case WEATHER_MAP_RESET:
        view->camera = (WeatherCamera){0, 0, 1, view->camera.layer};
        invalidate_map(map, view);
        show_reading(view, center);
        break;
    case WEATHER_MAP_REFRESH: start_download(TRUE); break;
    }
}

void weather_map_set_layer(HWND map, WeatherLayer layer) {
    DWORD_PTR context;
    if ((unsigned)layer >= WEATHER_LAYER_COUNT || !GetWindowSubclass(map, map_window, MAP_SUBCLASS, &context)) return;
    WeatherMap *view = (WeatherMap *)context;
    if (view->camera.layer == layer) return;
    view->camera.layer = layer;
    sync_layers();
    update_wind_timer(view);
    invalidate_map(map, view);
    InvalidateRect(map, NULL, FALSE);
    RECT plot = plot_bounds(view);
    show_reading(view, (POINT){plot.right / 2, plot.bottom / 2});
    start_download(FALSE);
    show_status(view);
}
