CC ?= cc
CFLAGS ?= -O2
WARNINGS = -std=c17 -Wall -Wextra -Wpedantic -Werror
COMMON = src/rally.c src/rally_draw.c
HEADERS = src/rally.h

.PHONY: check sim fap clean

check: build/check
	./build/check

sim: build/play
	./build/play

fap:
	ufbt

build/check: sim/check.c $(COMMON) $(HEADERS) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) -Isrc sim/check.c $(COMMON) $(LDFLAGS) -o $@

build/play: sim/play.c $(COMMON) $(HEADERS) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) -Isrc $$(pkg-config --cflags sdl2) sim/play.c $(COMMON) $(LDFLAGS) $$(pkg-config --libs sdl2) -o $@

build:
	mkdir -p $@

clean:
	rm -rf build
