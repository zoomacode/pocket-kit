#pragma once
#include "kit.hpp"

namespace media_device {
void begin(kit::Media& m);
bool request(kit::State& state, const char* line, bool busy);
bool consume(kit::Media& m, uint8_t byte);
bool transferring();
void pump();
bool update(kit::State& state);
}
