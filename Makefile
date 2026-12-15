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

.PHONY: all run stop clean test test-windows test-ui test-preview check check-full check-plan test-check package installer FORCE

all: dist/asciiwall.exe dist/asciiwall.scr

FORCE:

dist/asciiwall.exe: FORCE $(HOST) $(HOST_HEADERS) $(SETTINGS) $(SETTINGS_HEADERS) $(APP_RESOURCES) $(LUA)
> @mkdir -p dist
> $(CC) $(WINDOWS_API_FLAGS) $(CFLAGS) $(HOST) $(SETTINGS) $(APP_RESOURCES) $(LUA) -o $@ $(LDFLAGS) $(LIBS) $(STORE_LIBS)

dist/asciiwall.scr: dist/asciiwall.exe
> cp $< $@

$(APP_RESOURCE): src/app.rc src/app.manifest src/asciiwall.ico src/discover/resources.h src/settings/settings_resources.h dist/scenes/campfire.lua src/settings/campfire-preview.bmp $(DISCOVER_SCENES) $(DISCOVER_POSTERS) $(WEATHER_RESOURCES) Makefile
> @mkdir -p build
> windres -DASCIIWALL_VERSION=$(VERSION) -DASCIIWALL_VERSION_TUPLE=$(subst .,$(COMMA),$(VERSION)),0 src/app.rc -O coff -o $@

# The preview bundle holds the RT_BITMAP entries keyed by src/discover/resources.h.
$(PREVIEW_RESOURCE): src/discover/previews.res Makefile
> @mkdir -p build
> windres -J res -O coff -i $< -o $@

LUA_SUITES := scene hanoi fractals discover-nature deep-sea bouquet neon-grid world
WINDOWS_SUITES := settings registration monitors store-update

.PHONY: audit check-docs clean-temp test-maintenance
audit check-docs:
> @powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/$@.ps1

clean-temp:
> @powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/clean-temp.ps1 $(if $(filter 1,$(APPLY)),-Apply)

test-maintenance:
> @powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/maintenance.ps1

check check-full check-plan test-check: export CHECK_LUA := $(LUA_SUITES)
check check-full check-plan test-check: export CHECK_WINDOWS := $(WINDOWS_SUITES)
check check-full check-plan test-check: export CHECK_SHELL := $(SHELL)
check check-full check-plan:
> @powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/check.ps1 -Mode $@

test-check: build/lua-check.exe
> @powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/check.ps1

test: build/lua-check.exe
> @set -e; for suite in $(LUA_SUITES); do ./build/lua-check.exe tests/$$suite.lua; done

build/lua-check.exe: lua/lua.c $(LUA) $(wildcard lua/*.h)
> @mkdir -p build
> $(CC) -O2 lua/lua.c $(LUA) -o $@

test-windows: $(addprefix build/,$(addsuffix -check.exe,$(WINDOWS_SUITES)))
> @set -e; for suite in $(WINDOWS_SUITES); do ./build/$$suite-check.exe; done

# These fixtures also compile the vendored runtime. Header edits must invalidate both.
build/settings-check.exe build/monitors-check.exe: $(wildcard lua/*.h) tests/ui_resources.h

test-ui: build/settings-check.exe build/monitors-check.exe
> @./build/settings-check.exe
> @./build/monitors-check.exe

test-preview: build/settings-check.exe
> @./build/settings-check.exe --preview

build/store-update-check.exe: tests/store_update.c src/settings/store_update.c src/settings/store_update.h
> @mkdir -p build
> $(CC) $(WINDOWS_API_FLAGS) -O2 -Wall -municode tests/store_update.c -o $@ -luser32 -ladvapi32 $(STORE_LIBS)

build/settings-check.exe: tests/settings.c src/settings/settings_ui.c $(SETTINGS_MODULES) $(SETTINGS_HEADERS) $(HOST_HEADERS) src/host/renderer.c src/host/scene_runtime.c $(APP_RESOURCES) $(LUA)
> $(CC) $(WINDOWS_API_FLAGS) -O2 -Wall -Ilua -municode tests/settings.c $(SETTINGS_MODULES) src/host/renderer.c src/host/scene_runtime.c $(APP_RESOURCES) $(LUA) -o $@ $(LIBS) -loleacc -luuid

build/monitors-check.exe: tests/monitors.c $(HOST) $(HOST_HEADERS) $(SETTINGS) $(SETTINGS_HEADERS) $(APP_RESOURCES) $(LUA)
> $(CC) $(WINDOWS_API_FLAGS) -O2 -Wall -Ilua -municode tests/monitors.c $(filter-out src/host/main.c,$(HOST)) $(SETTINGS) $(APP_RESOURCES) $(LUA) -o $@ $(LIBS) $(STORE_LIBS) -limm32

build/registration-check.exe: tests/registration.c src/host/windows_registration.c src/host/windows_registration.h src/host/windows_paths.h
> @mkdir -p build
> $(CC) -O2 -Wall -municode tests/registration.c -o $@ -luser32 -ladvapi32 -lshell32

build/screensaver-check.exe: tests/screensaver.c
> @mkdir -p build
> $(CC) -O2 -Wall -municode tests/screensaver.c -o $@ -luser32 -lshell32

.PHONY: perf
export PERF_SCENE PERF_SECONDS PERF_WIDTH PERF_HEIGHT PERF_SYMBOL PERF_FPS PERF_DISPLAYS PERF_INPUT
perf: build/scene-perf.exe
> @./build/scene-perf.exe

build/scene-perf.exe: tests/scene-perf.c tests/perf_counters.h $(HOST) $(HOST_HEADERS) $(SETTINGS) $(SETTINGS_HEADERS) $(APP_RESOURCES) $(LUA) $(wildcard lua/*.h)
> @$(CC) $(WINDOWS_API_FLAGS) $(CFLAGS) -municode tests/scene-perf.c $(filter-out src/host/main.c,$(HOST)) $(SETTINGS) $(APP_RESOURCES) $(LUA) -o $@ $(LIBS) $(STORE_LIBS) -lpsapi

build/wallpaper-benchmark.exe: tests/wallpaper-benchmark.c tests/perf_counters.h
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
