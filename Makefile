CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -pedantic

test: build/test_unpack
	./build/test_unpack

build/test_unpack: tests/test_unpack.c src/unpack.c src/unpack.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_unpack.c src/unpack.c

clean:
	rm -rf build

.PHONY: test clean

LIB_SRC = src/fixmath.c src/mem.c src/world.c src/car.c src/poly.c src/model.c src/armlet.c src/view.c src/race.c

build/libsr.so: $(LIB_SRC) src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -fwrapv -fPIC -fno-common -shared -o $@ $(LIB_SRC)

difftest: build/libsr.so
	.venv/bin/python -I tools/difftest.py orig/dumps/dump01_log.bin

.PHONY: difftest
