.RECIPEPREFIX := >
CC      := gcc
VERSION ?= $(strip $(file <VERSION))
CFLAGS  := -O2 -Wall -DNDEBUG -Ilua -DASCIIWALL_VERSION=\"$(VERSION)\"
ifeq ($(STORE_UPDATE_PREVIEW),1)
CFLAGS += -DASCIIWALL_STORE_UPDATE_PREVIEW
endif
LDFLAGS := -s -static -mwindows -municode
LIBS    := -luser32 -lgdi32 -ladvapi32 -lwtsapi32 -ldwmapi -lshell32 -lcomctl32 -lcomdlg32
LUA     := $(filter-out lua/lua.c lua/luac.c lua/onelua.c,$(wildcard lua/*.c))
SETTINGS_MODULES := $(addprefix src/settings/,settings_appearance.c settings_data.c settings_preset.c settings_search.c)
SETTINGS := src/settings/settings_ui.c $(SETTINGS_MODULES) src/settings/store_update.c
SETTINGS_HEADERS := $(SETTINGS:.c=.h)
HOST := $(addprefix src/host/,main.c renderer.c scene_runtime.c windows_registration.c)
HOST_HEADERS := $(addprefix src/host/,renderer.h scene_runtime.h windows_registration.h windows_paths.h)
STORE_LIBS := -lruntimeobject -luuid

.PHONY: all run stop clean test test-windows package installer FORCE

all: dist/asciiwall.exe dist/asciiwall.scr

FORCE:

dist/asciiwall.exe: FORCE $(HOST) $(HOST_HEADERS) $(SETTINGS) $(SETTINGS_HEADERS) build/app.res.o $(LUA)
> @mkdir -p dist
> $(CC) $(CFLAGS) $(HOST) $(SETTINGS) build/app.res.o $(LUA) -o $@ $(LDFLAGS) $(LIBS) $(STORE_LIBS)

dist/asciiwall.scr: dist/asciiwall.exe
> cp $< $@

build/app.res.o: src/app.rc src/app.manifest src/asciiwall.ico
> @mkdir -p build
> windres src/app.rc -O coff -o $@

test: build/lua-check.exe
> ./build/lua-check.exe tests/scene.lua

build/lua-check.exe: lua/lua.c $(LUA) $(wildcard lua/*.h)
> @mkdir -p build
> $(CC) -O2 lua/lua.c $(LUA) -o $@

test-windows: build/settings-check.exe build/registration-check.exe
> ./build/settings-check.exe
> ./build/registration-check.exe

build/settings-check.exe: tests/settings.c src/settings/settings_ui.c $(SETTINGS_MODULES) $(SETTINGS_HEADERS) build/app.res.o
> $(CC) -O2 -Wall -municode tests/settings.c $(SETTINGS_MODULES) build/app.res.o -o $@ $(LIBS) -loleacc -loleaut32 -luuid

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
