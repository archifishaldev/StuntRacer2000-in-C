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
