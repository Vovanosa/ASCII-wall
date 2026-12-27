#ifndef ASCIIWALL_BOUQUET_RENDER_H
#define ASCIIWALL_BOUQUET_RENDER_H

#include "../host/renderer.h"
#include "lua.h"

void bouquet_register(lua_State *lua, CellRenderer **renderer);

#endif
