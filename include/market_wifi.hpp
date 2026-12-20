#pragma once

#include <stddef.h>
#include "network.hpp"

namespace market_wifi {
void start(kit::Network& net);
// The UI can offer one slot each loop. Only an accepted request advances the list.
bool request(const char* ticker, int index, bool month);
// Poll with a 1450-byte buffer for one Q line including sample times.
bool receive(char* line, size_t len);
const char* status();
}
