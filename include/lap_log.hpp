#pragma once
#include <stdint.h>

// All calls run on the UI task. Rows are NUL-terminated, without a newline.
namespace lap_log {
bool begin(void (*onRow)(const char*) = nullptr);
uint32_t lastSession();
uint32_t count();
bool append(const char* row);

// A snapshot ends at the last lap saved when exportUsb() was called.
void exportUsb();
bool exporting();
void pump();
}
