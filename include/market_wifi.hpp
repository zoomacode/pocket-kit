#pragma once

#include <stddef.h>
#include "wifi_setup.hpp"

namespace market_wifi {
void start(const kit::Network& net);
// False means the single worker is busy. Retry while the UI still wants
// the operation. Each accepted setup request must end in poll() or cancel().
bool scan();
bool join(const kit::Network& candidate);
bool forget();
bool setupBusy();
void cancel();
bool poll(kit::WifiResult& out);

// The UI can offer one slot each loop. Only an accepted request advances the list.
bool request(const char* ticker, int index, bool month);
// Poll with a 1450-byte buffer for one Q line including sample times.
bool receive(char* line, size_t len);
const char* status();
}
