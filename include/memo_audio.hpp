#pragma once
#include <stdint.h>

// Enable internal_mic and internal_spk in M5.config() before M5.begin().
// Call from one UI task with the same I2C lock as M5.update(). Call pump()
// each loop, including during playback, and stop on leaving the recorder.
namespace memo_audio {
constexpr int rate=16000; // Signed, mono, 16-bit PCM.

// Only this operation activates capture. Accepts 1..60 seconds.
// Both starts refuse to interrupt an active recording or playback.
bool beginRecording(uint32_t maxSeconds);
bool recording();
void stopRecording();
// The first sampleCount() samples are readable during capture. They remain
// valid after stop until release() or the next successful recording start.
uint32_t sampleCount();
const int16_t* data();

// Borrow immutable PCM until playing() becomes false or stopPlayback() returns.
bool play(const int16_t* pcm, uint32_t count);
bool playing();
void stopPlayback();

void pump();
// Stops both modes and frees only the driver's own recording buffer.
void release();
}
