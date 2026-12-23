#pragma once
#include <cmath>
#include <cstdint>

namespace kit {

// Zero is also the setting for older devices with no saved sensitivity.
enum class KnockMode : uint8_t { Normal, Sensitive, Firm, Off };

struct DeskKnock {
    enum class Phase { Rest, Armed, First, Second };
    Phase phase=Phase::Rest;
    float baseline=0;
    uint32_t last=0, quietSince=0, hit=0, lastPeak=0;
    bool waiting() const { return phase==Phase::First; }
    void reset() { *this=DeskKnock{}; }

    // Desk impacts are short vertical pulses, often followed by a few
    // oscillations. Group that ringing into one hit and require quiet on
    // either side of each hit before a pair can mark a lap.
    bool sample(uint32_t now,float x,float y,float z,float speed,KnockMode mode) {
        if (mode==KnockMode::Off || !(x*x+y*y<0.075f && z>0.18f && z<1.85f && speed<35.f)) {
            reset();
            return false;
        }
        if (!baseline || now-last>65u) {
            reset();
            if (std::abs(z-1.f)>.13f || speed>12.f) return false;
            baseline=z;
            quietSince=last=now;
            return false;
        }
        last=now;
        float threshold=mode==KnockMode::Sensitive ? .017f : mode==KnockMode::Firm ? .085f : .040f;
        float change=std::abs(z-baseline);
        if (phase==Phase::Rest) {
            if (change>threshold*.8f || speed>12.f) quietSince=now;
            baseline+=(z-baseline)*.12f;
            if (now-quietSince>=350u) phase=Phase::Armed;
            return false;
        }
        if (phase==Phase::First && now-hit>480u) { reset(); return false; }
        if (change>=threshold) {
            if (phase==Phase::Armed) {
                phase=Phase::First;
                hit=lastPeak=now;
            } else if (now-hit<=65u) {
                lastPeak=now;
            } else if (phase==Phase::First && now-hit>=135u && now-lastPeak>=65u) {
                phase=Phase::Second;
                hit=lastPeak=now;
            } else reset(); // Long vibration, bounce, or continuing motion.
            return false;
        }
        if (speed>15.f || change>threshold*.7f) {
            if (phase!=Phase::Armed && now-hit>70u) reset();
            return false;
        }
        baseline+=(z-baseline)*.03f;
        if (phase!=Phase::Second || now-hit<80u || now-lastPeak<35u) return false;
        reset();
        return true;
    }
};
} // namespace kit
