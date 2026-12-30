CC      ?= gcc
CFLAGS  ?= -O3 -Wall -Wextra -std=c11 $(shell pkg-config --cflags sdl2)
LDFLAGS ?= $(shell pkg-config --libs sdl2) -lm -lpthread

SRCS = src/main.c src/game.c src/world.c src/renderer.c src/font.c src/audio.c
TARGET = eattheearth

.PHONY: all clean verify aarch64 package

all: $(TARGET)

$(TARGET): $(SRCS) src/game.h src/font.h
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)

verify: $(TARGET)
	mkdir -p build_shots
	./$(TARGET) --verify-shots build_shots

aarch64: $(SRCS) src/game.h src/font.h
	docker run --rm -v "$(CURDIR):/work" -w /work debian:bullseye-slim bash -c '\
	  set -e; \
	  printf "deb [trusted=yes] http://archive.debian.org/debian bullseye main\ndeb [trusted=yes] http://archive.debian.org/debian-security bullseye-security main\n" > /etc/apt/sources.list; \
	  dpkg --add-architecture arm64; \
	  apt-get -o Acquire::Check-Valid-Until=false update -qq; \
	  DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends gcc-aarch64-linux-gnu libsdl2-dev:arm64 >/dev/null; \
	  aarch64-linux-gnu-gcc -O3 -mcpu=cortex-a35 -Wall -Wextra -std=c11 -I/usr/include/SDL2 -D_REENTRANT $(SRCS) -o eattheearth.aarch64 -L/usr/lib/aarch64-linux-gnu -lSDL2 -lm -lpthread; \
	  aarch64-linux-gnu-strip eattheearth.aarch64'

package: eattheearth.aarch64
	cp eattheearth.aarch64 dist/ports/eattheearth/eattheearth.aarch64
	cp README.md dist/ports/eattheearth/README.md
	chmod +x "dist/ports/Eat the Earth.sh" dist/ports/eattheearth/eattheearth.aarch64
	cd dist/ports && zip -r ../../eattheearth-r36ultra-portmaster.zip "Eat the Earth.sh" eattheearth/

clean:
	rm -f $(TARGET) eattheearth.aarch64 eattheearth-r36ultra-portmaster.zip
	rm -rf build_shots
