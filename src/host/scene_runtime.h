#ifndef ASCIIWALL_SCENE_RUNTIME_H
#define ASCIIWALL_SCENE_RUNTIME_H

#include "renderer.h"
#include "live_weather.h"

typedef struct {
    double x, y, dx, dy, vx, vy;
    double press_x, press_y, drag_x, drag_y, wheel;
    BOOL inside, left_down, pressed, released, moved;
} SceneInput;

typedef struct {
    struct lua_State *lua;
    struct SceneBinding *binding;
    CellRenderer *renderer;
    const WCHAR *ini;
    const WCHAR *profile_section;
    BOOL (*read_value)(void *context, const WCHAR *key, double *value);
    void *value_context;
    struct SceneSetting *settings;
    size_t setting_count;
    LiveSceneValues live;
    double terrain_generation;
    BOOL running;
    char error[300];
} SceneRuntime;

BOOL scene_load(SceneRuntime *scene, const WCHAR *path, RenderTarget target);
BOOL scene_load_source(SceneRuntime *scene, const char *source, size_t length, RenderTarget target);
BOOL scene_settings_changed(SceneRuntime *scene, BOOL ignore_profile_metadata);
BOOL scene_resize_renderer(SceneRuntime *scene, RenderTarget target);
void scene_reinitialize(SceneRuntime *scene);
void scene_refresh_grid(SceneRuntime *scene);
BOOL scene_update_conditions(SceneRuntime *scene);
void scene_frame(SceneRuntime *scene, double t, double dt, const SceneInput *input, BOOL mouse_enabled);
void scene_set_error(SceneRuntime *scene, const char *message);
void scene_rebind(SceneRuntime *scene, CellRenderer *renderer);
void scene_close(SceneRuntime *scene);

#endif
