CC          = gcc
AR          = ar
BASE_CFLAGS = -std=c89 -Wall -Wextra -pedantic -Wno-long-long -Isrc
SDL_CFLAGS  = $(shell sdl-config --cflags)
SDL_LDFLAGS = $(shell sdl-config --libs) -lm

DEV_CFLAGS  = $(BASE_CFLAGS) $(SDL_CFLAGS) -O2 -g -DLBOX_DEV=1
REL_CFLAGS  = $(BASE_CFLAGS) $(SDL_CFLAGS) -O2 -DNDEBUG -DLBOX_DEV=0
TOOL_CFLAGS = $(BASE_CFLAGS) -O2 -DLBOX_SDL_CFLAGS='"$(SDL_CFLAGS)"' -DLBOX_SDL_LIBS='"$(SDL_LDFLAGS)"'

LIB_SRCS = src/lbox_core.c src/engine.c src/platform.c src/math3d.c src/draw.c src/raster.c src/tex.c src/shader.c src/physics.c src/world.c src/audio.c src/pkg.c
DEV_LIB_OBJS = $(patsubst src/%.c,build/dev/%.o,$(LIB_SRCS))
REL_LIB_OBJS = $(patsubst src/%.c,build/release/%.o,$(LIB_SRCS))

PKG_SRCS = src/pkg_tool.c src/pkg.c
PKG_OBJS = $(patsubst src/%.c,build/pkg/%.o,$(PKG_SRCS))

WIN_CC      = i686-w64-mingw32-gcc
WIN_SDL_DIR = thirdparty/SDL-1.2.15-win32
WIN_CFLAGS  = -std=c89 -Wall -Wextra -pedantic -Wno-long-long -O2 -Isrc -I$(WIN_SDL_DIR)/include/SDL
WIN_LDFLAGS = -L$(WIN_SDL_DIR)/lib -lmingw32 -lSDLmain -lSDL -lm -mwindows

all: lbox build/liblbox.a build/liblbox_dev.a lbox-pkg packages

dev: lbox-dev build/liblbox_dev.a lbox-pkg
	cp lbox-dev lbox

release: lbox-release build/liblbox.a lbox-pkg
	cp lbox-release lbox

lbox: lbox-dev
	cp lbox-dev lbox

lbox-dev: build/dev/main.o build/liblbox_dev.a
	$(CC) build/dev/main.o build/liblbox_dev.a -o $@ $(SDL_LDFLAGS)

lbox-release: build/release/main.o build/liblbox.a
	$(CC) build/release/main.o build/liblbox.a -o $@ $(SDL_LDFLAGS)

build/liblbox_dev.a: $(DEV_LIB_OBJS)
	$(AR) rcs $@ $(DEV_LIB_OBJS)

build/liblbox.a: $(REL_LIB_OBJS)
	$(AR) rcs $@ $(REL_LIB_OBJS)

lbox-pkg: $(PKG_OBJS)
	$(CC) $(PKG_OBJS) -o $@

build/dev/%.o: src/%.c
	@mkdir -p build/dev
	$(CC) $(DEV_CFLAGS) -c $< -o $@

build/release/%.o: src/%.c
	@mkdir -p build/release
	$(CC) $(REL_CFLAGS) -c $< -o $@

build/pkg/%.o: src/%.c
	@mkdir -p build/pkg
	$(CC) $(TOOL_CFLAGS) -c $< -o $@

packages: lbox-pkg
	@mkdir -p packages
	@for d in games_src/*; do \
		if [ -d "$$d" ] && [ -f "$$d/game.cfg" ]; then \
			name=$$(basename "$$d"); \
			./lbox-pkg pack "$$d" "packages/$$name.lpk"; \
		fi; \
	done

games: build/liblbox.a lbox-pkg packages
	@mkdir -p bin
	@for d in games_src/*; do \
		if [ -d "$$d" ] && [ -f "$$d/game.cfg" ]; then \
			name=$$(basename "$$d"); \
			./lbox-pkg build "$$d" -o "bin/$$name"; \
		fi; \
	done

win32: win32-release

win32-dev:
	$(WIN_CC) $(WIN_CFLAGS) -DLBOX_DEV=1 src/main.c $(LIB_SRCS) -o lbox-dev.exe $(WIN_LDFLAGS)

win32-release:
	$(WIN_CC) $(WIN_CFLAGS) -DLBOX_DEV=0 src/main.c $(LIB_SRCS) -o lbox.exe $(WIN_LDFLAGS)

run: lbox packages
	./lbox

clean:
	rm -rf build bin src/*.o lbox lbox-dev lbox-release lbox-pkg lbox.exe lbox-dev.exe

.PHONY: all dev release packages games win32 win32-dev win32-release run clean
