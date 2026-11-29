CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -pedantic

all: build/sr2000 test

test: build/test_unpack build/test_sound build/test_game
	./build/test_unpack
	./build/test_sound
	./build/test_game

build/test_unpack: tests/test_unpack.c src/unpack.c src/unpack.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_unpack.c src/unpack.c

build/test_sound: tests/test_sound.c src/sound.c src/music.c src/mem.c src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_sound.c src/music.c src/mem.c -lm

build/test_game: tests/test_game.c src/game.c src/fixmath.c src/load.c src/unpack.c src/mem.c src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -fwrapv -fno-common -o $@ tests/test_game.c src/game.c src/fixmath.c src/load.c src/unpack.c src/mem.c

clean:
	rm -rf build

.PHONY: all test clean

LIB_SRC = src/fixmath.c src/mem.c src/world.c src/car.c src/poly.c src/model.c src/armlet.c src/view.c src/race.c src/hud.c src/unpack.c src/load.c src/sound.c src/music.c src/game.c src/front.c src/intro.c src/runimage.c

build/libsr.so: $(LIB_SRC) src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -fwrapv -fPIC -fno-common -shared -o $@ $(LIB_SRC) -lm

difftest: build/libsr.so build/test_replay
	.venv/bin/python -I tools/difftest.py orig/dumps/dump01_log.bin
	.venv/bin/python -I tools/difftest.py orig/SR2000-1998 start tracks music fuzz browse map
	./build/test_replay orig/SR2000-1998

build/test_replay: tests/test_replay.c $(LIB_SRC) src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -fwrapv -fno-common -o $@ tests/test_replay.c $(LIB_SRC) -lm

.PHONY: difftest

SDL_CFLAGS = $(shell pkg-config --cflags sdl3)
SDL_LIBS = $(shell pkg-config --libs sdl3)

build/sr2000: $(LIB_SRC) src/sdl.c src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -fwrapv -fno-common $(SDL_CFLAGS) -o $@ $(LIB_SRC) src/sdl.c $(SDL_LIBS) -lm
