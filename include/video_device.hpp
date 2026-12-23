#pragma once
#include "kit.hpp"

namespace video_device {
bool request(kit::State& state,const char* line,bool busy);
bool transferring();
bool consume(uint8_t byte);
bool update(kit::State& state);
}
