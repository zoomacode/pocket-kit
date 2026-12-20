#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if [ ! -f .pio/libdeps/core2/M5GFX/src/M5GFX.h ]; then
  echo "Build the Core2 firmware first to install M5GFX." >&2
  exit 1
fi
pkg-config --print-errors --exists sdl2
mkdir -p build/sim
make -j4 -f - <<'MAKE'
GFX = .pio/libdeps/core2/M5GFX/src
CPPFLAGS += -Iinclude -I$(GFX) -DLGFX_SDL $(shell pkg-config --cflags sdl2) -MMD -MP -O2
CXXFLAGS += -std=c++17 -Wno-vla-cxx-extension
vpath %.cpp sim $(GFX)/lgfx/v1
vpath %.c $(GFX)/lgfx/utility
OBJECTS = $(addprefix build/sim/,main.o LGFXBase.o lgfx_fonts.o lgfx_v1.o lgfx_v1_platforms.o \
          $(notdir $(patsubst %.c,%.o,$(wildcard $(GFX)/lgfx/utility/*.c))))

# Drop unused device drivers and references to the optional CJK font tables.
build/pocket: $(OBJECTS)
	$(CXX) -Wl,-dead_strip -o $@ $^ $(shell pkg-config --libs sdl2)

$(OBJECTS): sim/build.sh

build/sim/%.o: %.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/sim/%.o: %.c
	$(CC) $(CPPFLAGS) -c $< -o $@

-include $(OBJECTS:.o=.d)
MAKE
