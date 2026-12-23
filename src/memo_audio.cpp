#include "memo_audio.hpp"
#include <Arduino.h>
#include <M5Unified.h>
#include <esp_heap_caps.h>
#include <atomic>

namespace memo_audio {
namespace {
constexpr uint32_t block=rate/100; // 10 ms, always divides a whole second.
int16_t* buffer=nullptr;
uint32_t capacity=0, saved=0;
bool input=false, output=false;
uint32_t lastCount=0, lastProgress=0;
bool draining=false;
uint32_t drainStarted=0;

// Only M5Unified's mic task fills the buffer. Its release callback queues the
// next contiguous range before the task returns to its input loop, without
// waiting for a UI frame. Never call end() from this callback.
std::atomic<uint32_t> complete{0};
std::atomic<bool> accepting{false};
void filled(void* end, void* start, size_t length) {
    auto next=static_cast<int16_t*>(start)+length;
    complete.fetch_add(length,std::memory_order_release);
    if (next==end || (accepting.load() && !M5.Mic.record(next,block)))
        accepting.store(false);
}

bool busy() {
    // Both Core2 revisions share GPIO0 between the PDM and speaker clocks.
    return input || output || M5.Mic.isRunning() || M5.Speaker.isRunning();
}
} // namespace

bool beginRecording(uint32_t maxSeconds) {
    if (!maxSeconds || maxSeconds>60 || busy() || !M5.Mic.isEnabled()) return false;
    uint32_t limit=maxSeconds*rate;
    auto target=buffer;
    if (capacity<limit) {
        target=static_cast<int16_t*>(heap_caps_malloc(limit*sizeof(int16_t),
                                                     MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        if (!target) return false;
    }
    complete.store(0);
    accepting.store(true);
    M5.Mic.setBufferReleaseCallback(target+limit,filled);
    if (!M5.Mic.record(target,block,rate,false)) {
        accepting.store(false);
        M5.Mic.end();
        M5.Mic.setBufferReleaseCallback(nullptr,nullptr);
        if (target!=buffer) heap_caps_free(target);
        return false;
    }
    if (target!=buffer) {
        heap_caps_free(buffer);
        buffer=target;
        capacity=limit;
    }
    lastCount=0;
    lastProgress=millis();
    input=true;
    return true;
}

bool recording() { return input; }
uint32_t sampleCount() { return input ? complete.load(std::memory_order_acquire) : saved; }
const int16_t* data() { return buffer; }

void stopRecording() {
    if (!input) return;
    accepting.store(false);
    M5.Mic.end(); // Joins the task and discards any incomplete final block.
    M5.Mic.setBufferReleaseCallback(nullptr,nullptr);
    saved=complete.load(std::memory_order_acquire);
    input=false;
}

bool play(const int16_t* pcm, uint32_t count) {
    if (!pcm || !count || busy() || !M5.Speaker.isEnabled()) return false;
    if (pcm==buffer && count>saved) return false;
    M5.Speaker.setVolume(160);
    if (!M5.Speaker.playRaw(pcm,count,rate,false,1,0)) {
        // The Core2 amp can have powered up even if I2S startup failed.
        M5.Speaker.end();
        return false;
    }
    draining=false;
    output=true;
    return true;
}

bool playing() { return output; }

void stopPlayback() {
    if (!output) return;
    M5.Speaker.end(); // Stops the task and switches off the amp via the PMIC.
    output=false;
}

void pump() {
    uint32_t now=millis();
    if (input) {
        uint32_t count=sampleCount();
        if (count!=lastCount) {
            lastCount=count;
            lastProgress=now;
        }
        if (!accepting.load() || now-lastProgress>=1000) stopRecording();
    }
    if (output && !M5.Speaker.isPlaying()) {
        // isPlaying() drops after mixing. Allow the remaining 8 x 256 frames
        // at 48 kHz to drain before cutting amp power, without delaying the UI.
        if (!draining) {
            draining=true;
            drainStarted=now;
        } else if (now-drainStarted>=75) stopPlayback();
    }
}

void release() {
    stopRecording();
    stopPlayback();
    heap_caps_free(buffer);
    buffer=nullptr;
    capacity=saved=0;
}
} // namespace memo_audio
