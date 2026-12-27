#include "bouquet_render.h"
#include "lauxlib.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>

typedef struct { double x, y, z; } Point;
typedef struct { Point position; double flex; } Vertex;
typedef struct { size_t a, b, c; WCHAR glyph; COLORREF ink, paper; } Face;
typedef struct { size_t a, b; COLORREF ink; } Line;

typedef struct {
    size_t vertices_count, faces_count, lines_count;
    Vertex *vertices;
    Point *projected;
    Face *faces;
    Line *lines;
    BOOL projected_ready;
} Mesh;

typedef struct {
    int cols, rows;
    double values[];
} Depth;

static const char mesh_type[] = "AsciiWall.bouquet_mesh";
static const char depth_type[] = "AsciiWall.bouquet_depth";

static lua_Number number_at(lua_State *lua, int table, size_t index) {
    lua_rawgeti(lua, table, index);
    lua_Number value = luaL_checknumber(lua, -1);
    lua_pop(lua, 1);
    return value;
}

static lua_Integer integer_at(lua_State *lua, int table, size_t index) {
    lua_rawgeti(lua, table, index);
    lua_Integer value = luaL_checkinteger(lua, -1);
    lua_pop(lua, 1);
    return value;
}

static size_t vertex_at(lua_State *lua, int table, size_t index, size_t vertex_count) {
    lua_Integer vertex = integer_at(lua, table, index);
    if (vertex < 1 || (vertex - 1) % 3 || (size_t)(vertex - 1) / 3 >= vertex_count)
        luaL_error(lua, "invalid bouquet vertex index");
    return (size_t)(vertex - 1) / 3;
}

static COLORREF ink_color(lua_Integer color) {
    return RGB((color >> 16) & 255, (color >> 8) & 255, color & 255);
}

static size_t array_count(lua_State *lua, int table, size_t components, size_t stride) {
    luaL_checktype(lua, table, LUA_TTABLE);
    size_t length = lua_rawlen(lua, table);
    luaL_argcheck(lua, length % components == 0 && length / components <= SIZE_MAX / 4 / stride,
                  table, "invalid bouquet mesh array length");
    return length / components;
}

static void set_type(lua_State *lua, const char *type) {
    luaL_newmetatable(lua, type);
    lua_setmetatable(lua, -2);
}

static int new_mesh(lua_State *lua) {
    size_t vertices = array_count(lua, 1, 3, sizeof(Vertex) + sizeof(Point));
    size_t faces = array_count(lua, 2, 5, sizeof(Face));
    size_t lines = array_count(lua, 3, 3, sizeof(Line));
    luaL_checktype(lua, 4, LUA_TTABLE);
    double pivot_y = luaL_checknumber(lua, 5), sway_base = luaL_checknumber(lua, 6), sway_span = luaL_checknumber(lua, 7);
    luaL_argcheck(lua, isfinite(pivot_y), 5, "invalid bouquet pivot");
    luaL_argcheck(lua, isfinite(sway_base), 6, "invalid bouquet sway start");
    luaL_argcheck(lua, isfinite(sway_span) && sway_span > 0, 7, "invalid bouquet sway length");
    Mesh *mesh = lua_newuserdatauv(lua, sizeof *mesh + vertices * (sizeof(Vertex) + sizeof(Point)) +
                                  faces * sizeof(Face) + lines * sizeof(Line), 0);
    set_type(lua, mesh_type);
    mesh->vertices_count = vertices;
    mesh->faces_count = faces;
    mesh->lines_count = lines;
    mesh->vertices = (Vertex *)(mesh + 1);
    mesh->projected = (Point *)(mesh->vertices + vertices);
    mesh->faces = (Face *)(mesh->projected + vertices);
    mesh->lines = (Line *)(mesh->faces + faces);
    mesh->projected_ready = FALSE;
    for (size_t i = 0; i < vertices; i++) {
        double x = number_at(lua, 1, i * 3 + 1), y = number_at(lua, 1, i * 3 + 2), z = number_at(lua, 1, i * 3 + 3);
        luaL_argcheck(lua, isfinite(x) && isfinite(y) && isfinite(z), 1, "invalid bouquet coordinates");
        mesh->vertices[i] = (Vertex){ {x, y - pivot_y, z}, pow(fmax(0, (y - sway_base) / sway_span), 2) };
    }
    const CellRenderer *renderer = *(CellRenderer **)lua_touserdata(lua, lua_upvalueindex(1));
    for (size_t i = 0; i < faces; i++) {
        size_t first = i * 5 + 1;
        size_t a = vertex_at(lua, 2, first, vertices), b = vertex_at(lua, 2, first + 1, vertices);
        size_t c = vertex_at(lua, 2, first + 2, vertices);
        lua_rawgeti(lua, 2, first + 3);
        size_t length;
        const char *glyph = luaL_checklstring(lua, -1, &length);
        luaL_argcheck(lua, length == 1 && (unsigned char)glyph[0] < 128, 2, "expected an ASCII glyph");
        WCHAR ch = (unsigned char)glyph[0];
        lua_pop(lua, 1);
        lua_Integer ink = integer_at(lua, 2, first + 4);
        lua_rawgeti(lua, 4, ink);
        COLORREF paper = lua_isnil(lua, -1) ? renderer->style.background : ink_color(luaL_checkinteger(lua, -1));
        lua_pop(lua, 1);
        mesh->faces[i] = (Face){a, b, c, ch, ink_color(ink), paper};
    }
    for (size_t i = 0; i < lines; i++) {
        size_t first = i * 3 + 1;
        size_t a = vertex_at(lua, 3, first, vertices), b = vertex_at(lua, 3, first + 1, vertices);
        mesh->lines[i] = (Line){a, b, ink_color(integer_at(lua, 3, first + 2))};
    }
    return 1;
}

static int begin_frame(lua_State *lua) {
    CellRenderer *renderer = *(CellRenderer **)lua_touserdata(lua, lua_upvalueindex(1));
    lua_Integer requested = luaL_checkinteger(lua, 2);
    luaL_argcheck(lua, requested >= 0 && requested <= renderer->rows, 2, "invalid bouquet grid height");
    int rows = (int)requested, cols = renderer->cols;
    size_t count = (size_t)cols * rows;
    Depth *depth = luaL_testudata(lua, 1, depth_type);
    if (!depth || depth->cols != cols || depth->rows != rows) {
        luaL_argcheck(lua, count <= (SIZE_MAX - sizeof *depth) / sizeof(double), 2, "bouquet grid is too large");
        depth = lua_newuserdatauv(lua, sizeof *depth + count * sizeof(double), 0);
        set_type(lua, depth_type);
        depth->cols = cols;
        depth->rows = rows;
        renderer->cache_cell_paint = TRUE;
    } else {
        lua_pushvalue(lua, 1);
    }
    for (size_t i = 0; i < count; i++) depth->values[i] = -INFINITY;
    renderer_clear(renderer, renderer->style.background);
    return 1;
}

static inline void write_cell(CellRenderer *renderer, double *row, int x, int y, double z,
                              WCHAR ch, COLORREF ink, COLORREF paper) {
    if (z <= row[x] + 1e-8) return;
    row[x] = z;
    renderer_put(renderer, x, y, ch, ink, paper);
}

static void draw_face(CellRenderer *renderer, Depth *depth, const Point *p, const Face *face) {
    Point a = p[face->a], b = p[face->b], c = p[face->c];
    int left = max(0, (int)ceil(fmin(a.x, fmin(b.x, c.x))));
    int right = min(depth->cols - 1, (int)floor(fmax(a.x, fmax(b.x, c.x))));
    int top = max(0, (int)ceil(fmin(a.y, fmin(b.y, c.y))));
    int bottom = min(depth->rows - 1, (int)floor(fmax(a.y, fmax(b.y, c.y))));
    if (left > right || top > bottom) return;
    double ux = b.x - a.x, uy = b.y - a.y, vx = c.x - a.x, vy = c.y - a.y;
    double area = ux * vy - uy * vx;
    if (fabs(area) < 1e-8) return;
    double dx_u = vy / area, dx_v = -uy / area, dy_u = -vx / area, dy_v = ux / area;
    double dz_u = b.z - a.z, dz_v = c.z - a.z;
    for (int y = top; y <= bottom; y++) {
        double u = (left - a.x) * dx_u + (y - a.y) * dy_u;
        double v = (left - a.x) * dx_v + (y - a.y) * dy_v;
        double *row = depth->values + (size_t)y * depth->cols;
        for (int x = left; x <= right; x++) {
            if (u >= -1e-8 && v >= -1e-8 && u + v <= 1.00000001)
                write_cell(renderer, row, x, y, a.z + u * dz_u + v * dz_v, face->glyph, face->ink, face->paper);
            u += dx_u;
            v += dx_v;
        }
    }
}

static void draw_line(CellRenderer *renderer, Depth *depth, const Point *p, const Line *line) {
    Point a = p[line->a], b = p[line->b];
    double dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    int steps = max(1, (int)ceil(fmax(fabs(dx), fabs(dy))));
    WCHAR glyph = fabs(dy) > 1.8 * fabs(dx) ? L'|' :
        fabs(dx) > 2.3 * fabs(dy) ? L'-' : dx * dy > 0 ? L'\\' : L'/';
    for (int i = 0; i <= steps; i++) {
        double fraction = (double)i / steps;
        int x = (int)floor(a.x + fraction * dx + 0.5), y = (int)floor(a.y + fraction * dy + 0.5);
        if (x >= 0 && x < depth->cols && y >= 0 && y < depth->rows)
            write_cell(renderer, depth->values + (size_t)y * depth->cols, x, y, a.z + fraction * dz,
                       glyph, line->ink, renderer->style.background);
    }
}

static int project_mesh(lua_State *lua) {
    Mesh *mesh = luaL_checkudata(lua, 1, mesh_type);
    double sway_x = luaL_checknumber(lua, 2), sway_z = luaL_checknumber(lua, 3);
    double yaw_cos = luaL_checknumber(lua, 4), yaw_sin = luaL_checknumber(lua, 5);
    double pitch_cos = luaL_checknumber(lua, 6), pitch_sin = luaL_checknumber(lua, 7);
    double cx = luaL_checknumber(lua, 8);
    double sx = luaL_checknumber(lua, 9), sy = luaL_checknumber(lua, 10);
    double sway_y = (sway_x * yaw_sin + sway_z * yaw_cos) * pitch_sin * sy;
    double top = INFINITY, bottom = -INFINITY;
    mesh->projected_ready = FALSE;
    for (size_t i = 0; i < mesh->vertices_count; i++) {
        const Vertex *vertex = &mesh->vertices[i];
        double x = vertex->position.x + sway_x * vertex->flex;
        double y = vertex->position.y, z = vertex->position.z + sway_z * vertex->flex;
        double side = x * yaw_cos - z * yaw_sin, forward = x * yaw_sin + z * yaw_cos;
        Point p = { cx + side * sx, (forward * pitch_sin - y * pitch_cos) * sy,
                    forward * pitch_cos + y * pitch_sin };
        // Keep coordinate-to-integer conversions and line lengths in range.
        if (!(fabs(p.x) < INT_MAX / 4 && fabs(p.y) < INT_MAX / 4 && isfinite(p.z)))
            return luaL_error(lua, "invalid projected bouquet point");
        mesh->projected[i] = p;
        double rest_y = p.y - sway_y * vertex->flex;
        top = min(top, rest_y);
        bottom = max(bottom, rest_y);
    }
    lua_pushnumber(lua, top);
    lua_pushnumber(lua, bottom);
    mesh->projected_ready = TRUE;
    return 2;
}

static int draw_mesh(lua_State *lua) {
    CellRenderer *renderer = *(CellRenderer **)lua_touserdata(lua, lua_upvalueindex(1));
    Depth *depth = luaL_checkudata(lua, 1, depth_type);
    Mesh *mesh = luaL_checkudata(lua, 2, mesh_type);
    luaL_argcheck(lua, depth->cols == renderer->cols && depth->rows <= renderer->rows, 1, "resize bouquet depth buffer");
    double offset = luaL_checknumber(lua, 3);
    luaL_argcheck(lua, fabs(offset) < INT_MAX / 4, 3, "invalid bouquet framing offset");
    luaL_argcheck(lua, mesh->projected_ready, 2, "project the bouquet mesh before drawing");
    mesh->projected_ready = FALSE;
    for (size_t i = 0; i < mesh->vertices_count; i++) mesh->projected[i].y += offset;
    for (size_t i = 0; i < mesh->faces_count; i++) draw_face(renderer, depth, mesh->projected, &mesh->faces[i]);
    for (size_t i = 0; i < mesh->lines_count; i++) draw_line(renderer, depth, mesh->projected, &mesh->lines[i]);
    return 0;
}

void bouquet_register(lua_State *lua, CellRenderer **renderer) {
    static const luaL_Reg api[] = {
        {"bouquet_mesh", new_mesh}, {"bouquet_frame", begin_frame}, {"bouquet_project", project_mesh},
        {"bouquet_draw", draw_mesh}, {NULL, NULL}
    };
    lua_pushglobaltable(lua);
    lua_pushlightuserdata(lua, renderer);
    luaL_setfuncs(lua, api, 1);
    lua_pop(lua, 1);
}
