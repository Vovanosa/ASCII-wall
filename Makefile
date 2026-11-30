.RECIPEPREFIX := >
CC      := gcc
VERSION ?= $(strip $(file <VERSION))
CFLAGS  := -O2 -Wall -DNDEBUG -Ilua -DASCIIWALL_VERSION=\"$(VERSION)\"
LDFLAGS := -s -static -mwindows -municode
LIBS    := -luser32 -lgdi32 -ladvapi32 -lwtsapi32 -ldwmapi -lshell32 -lcomctl32 -lcomdlg32
LUA     := $(filter-out lua/lua.c lua/luac.c lua/onelua.c,$(wildcard lua/*.c))

.PHONY: all run stop clean test test-windows package installer FORCE

all: dist/asciiwall.exe dist/asciiwall.scr

FORCE:

dist/asciiwall.exe: FORCE src/main.c src/settings_ui.c src/settings_ui.h build/app.res.o $(LUA)
> @mkdir -p dist
> $(CC) $(CFLAGS) src/main.c src/settings_ui.c build/app.res.o $(LUA) -o $@ $(LDFLAGS) $(LIBS)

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

build/settings-check.exe: tests/settings.c src/settings_ui.c src/settings_ui.h build/app.res.o
> $(CC) -O2 -Wall -municode tests/settings.c build/app.res.o -o $@ $(LIBS) -loleacc -loleaut32 -luuid

build/registration-check.exe: tests/registration.c src/main.c src/settings_ui.c src/settings_ui.h $(LUA) $(wildcard lua/*.h)
> @mkdir -p build
> $(CC) -O2 -Wall -municode -Ilua tests/registration.c src/settings_ui.c $(LUA) -o $@ $(LIBS)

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
