.RECIPEPREFIX := >
CC      := gcc
VERSION ?= $(strip $(file <VERSION))
COMMA   := ,
APP_RESOURCE := build/app-$(VERSION).res.o
PREVIEW_RESOURCE := build/discover-previews.res.o
APP_RESOURCES := $(APP_RESOURCE) $(PREVIEW_RESOURCE)
DISCOVER_SCENES := $(addprefix src/discover/,hanoi.lua fractals.lua aquarium.lua ants.lua neon-grid.lua world.lua deep-sea.lua bouquet.lua)
DISCOVER_POSTERS := $(addprefix src/discover/,deep-sea-preview.bmp bouquet-preview.bmp)
WEATHER_RESOURCES := $(addprefix src/discover/,weather-coast.bin weather-borders.bin weather-regions.bin weather-overview-coast.bin weather-overview-borders.bin weather-cities.bin weather-preview.bmp)
WINDOWS_API_FLAGS := -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00
CFLAGS  := -O2 -Wall -DNDEBUG -Ilua -DASCIIWALL_VERSION=\"$(VERSION)\"
LDFLAGS := -s -static -mwindows -municode
LIBS    := -luser32 -lgdi32 -lgdiplus -ladvapi32 -lwtsapi32 -ldwmapi -lshell32 -lcomctl32 -lcomdlg32 -lwinhttp -lole32 -loleaut32
LUA     := $(filter-out lua/lua.c lua/luac.c lua/onelua.c,$(wildcard lua/*.c))
SETTINGS_MODULES := $(addprefix src/settings/,settings_appearance.c settings_data.c settings_preset.c settings_search.c live_weather_page.c) src/host/live_weather.c src/host/monitors.c src/host/legacy_visualizer.c $(addprefix src/discover/,discover.c bouquet_render.c weather_data.c weather_map.c puff.c)
SETTINGS := src/settings/settings_ui.c $(SETTINGS_MODULES) src/settings/store_update.c
SETTINGS_HEADERS := $(SETTINGS:.c=.h) src/discover/resources.h src/settings/settings_resources.h
HOST := $(addprefix src/host/,main.c renderer.c scene_runtime.c windows_registration.c wallpaper_audio.c)
HOST_HEADERS := $(addprefix src/host/,renderer.h scene_runtime.h windows_registration.h windows_paths.h monitors.h wallpaper_audio.h)
STORE_LIBS := -lruntimeobject -luuid

.PHONY: all run stop clean test test-windows package installer FORCE

all: dist/asciiwall.exe dist/asciiwall.scr

FORCE:

dist/asciiwall.exe: FORCE $(HOST) $(HOST_HEADERS) $(SETTINGS) $(SETTINGS_HEADERS) $(APP_RESOURCES) $(LUA)
> @mkdir -p dist
> $(CC) $(WINDOWS_API_FLAGS) $(CFLAGS) $(HOST) $(SETTINGS) $(APP_RESOURCES) $(LUA) -o $@ $(LDFLAGS) $(LIBS) $(STORE_LIBS)

dist/asciiwall.scr: dist/asciiwall.exe
> cp $< $@

$(APP_RESOURCE): src/app.rc src/app.manifest src/asciiwall.ico src/discover/resources.h src/settings/settings_resources.h $(DISCOVER_SCENES) $(DISCOVER_POSTERS) $(WEATHER_RESOURCES) Makefile
> @mkdir -p build
> windres -DASCIIWALL_VERSION=$(VERSION) -DASCIIWALL_VERSION_TUPLE=$(subst .,$(COMMA),$(VERSION)),0 src/app.rc -O coff -o $@

# The preview bundle holds the RT_BITMAP entries keyed by src/discover/resources.h.
$(PREVIEW_RESOURCE): src/discover/previews.res Makefile
> @mkdir -p build
> windres -J res -O coff -i $< -o $@

test: build/lua-check.exe
> ./build/lua-check.exe tests/scene.lua
> ./build/lua-check.exe tests/hanoi.lua
> ./build/lua-check.exe tests/fractals.lua
> ./build/lua-check.exe tests/discover-nature.lua
> ./build/lua-check.exe tests/deep-sea.lua
> ./build/lua-check.exe tests/bouquet.lua
> ./build/lua-check.exe tests/neon-grid.lua
> ./build/lua-check.exe tests/world.lua

build/lua-check.exe: lua/lua.c $(LUA) $(wildcard lua/*.h)
> @mkdir -p build
> $(CC) -O2 lua/lua.c $(LUA) -o $@

test-windows: build/settings-check.exe build/registration-check.exe build/monitors-check.exe build/store-update-check.exe
> ./build/settings-check.exe
> ./build/registration-check.exe
> ./build/monitors-check.exe
> ./build/store-update-check.exe

build/store-update-check.exe: tests/store_update.c src/settings/store_update.c src/settings/store_update.h
> @mkdir -p build
> $(CC) $(WINDOWS_API_FLAGS) -O2 -Wall -municode tests/store_update.c -o $@ -luser32 -ladvapi32 $(STORE_LIBS)

build/settings-check.exe: tests/settings.c src/settings/settings_ui.c $(SETTINGS_MODULES) $(SETTINGS_HEADERS) $(HOST_HEADERS) src/host/renderer.c src/host/scene_runtime.c $(APP_RESOURCES) $(LUA)
> $(CC) $(WINDOWS_API_FLAGS) -O2 -Wall -Ilua -municode tests/settings.c $(SETTINGS_MODULES) src/host/renderer.c src/host/scene_runtime.c $(APP_RESOURCES) $(LUA) -o $@ $(LIBS) -loleacc -luuid

build/monitors-check.exe: tests/monitors.c $(HOST) $(HOST_HEADERS) $(SETTINGS) $(SETTINGS_HEADERS) $(APP_RESOURCES) $(LUA)
> $(CC) $(WINDOWS_API_FLAGS) -O2 -Wall -Ilua -municode tests/monitors.c $(filter-out src/host/main.c,$(HOST)) $(SETTINGS) $(APP_RESOURCES) $(LUA) -o $@ $(LIBS) $(STORE_LIBS)

build/registration-check.exe: tests/registration.c src/host/windows_registration.c src/host/windows_registration.h src/host/windows_paths.h
> @mkdir -p build
> $(CC) -O2 -Wall -municode tests/registration.c -o $@ -luser32 -ladvapi32 -lshell32

build/screensaver-check.exe: tests/screensaver.c
> @mkdir -p build
> $(CC) -O2 -Wall -municode tests/screensaver.c -o $@ -luser32 -lshell32

build/wallpaper-benchmark.exe: tests/wallpaper-benchmark.c
> @mkdir -p build
> $(CC) -O2 -Wall -municode tests/wallpaper-benchmark.c -o $@ -ldwmapi -lpsapi

build/shortcut-check.exe: tests/shortcut.c
> @mkdir -p build
> $(CC) -O2 -Wall -municode tests/shortcut.c -o $@ -lole32 -luuid

run:
> -@./dist/asciiwall.exe --quit >/dev/null 2>&1; sleep 1
> $(MAKE) all
> ./dist/asciiwall.exe &

stop:
> -@./dist/asciiwall.exe --quit

package: dist/asciiwall.exe dist/asciiwall.scr
> powershell.exe -NoProfile -ExecutionPolicy Bypass -File "scripts\package-release.ps1" -Version "$(VERSION)"

installer: dist/asciiwall.exe dist/asciiwall.scr
> powershell.exe -NoProfile -ExecutionPolicy Bypass -File "scripts\build-installer.ps1" -Version "$(VERSION)"

clean:
> rm -rf build dist/asciiwall.exe dist/asciiwall.scr
