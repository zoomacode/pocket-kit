#pragma once

#include <cmath>
#include <cstdint>

namespace kit {

// Accelerometer readings at rest point up in the case's own coordinates.
// Keep a full vector so a reference on a vertical wall works just like a desk.
struct Slope {
    enum class Mode { Free, Edge, Back };
    static constexpr float tolerance = 0.5f;
    static constexpr float degrees = 57.29578f;
    struct Gravity {
        float x=0, y=0, z=1;
        float length() const { return sqrtf(x*x+y*y+z*z); }
        Gravity unit() const {
            float g=length();
            return {x/g,y/g,z/g};
        }
        Gravity cross(Gravity b) const {
            return {y*b.z-z*b.y, z*b.x-x*b.z, x*b.y-y*b.x};
        }
        float angle(Gravity b) const {
            return atan2f(cross(b).length(), x*b.x+y*b.y+z*b.z)*degrees;
        }
        // Positive when the right end is lower. Leaning the display toward
        // the user about the bottom edge does not change this measurement.
        float edge() const { return atan2f(-x,hypotf(y,z))*degrees; }
        float back() const { return atan2f(hypotf(x,y),z)*degrees; }
    };

    Mode mode=Mode::Free;
    Gravity live, reference;
    bool valid=false, ready=false, comparing=false, matched=false;
    float error=0, gravity=0, gyro=0;
    uint32_t matchedAt=0;

    bool locked() const { return mode!=Mode::Free; }
    bool edgeMode() const { return mode==Mode::Edge; }
    float angle(Gravity g) const { return edgeMode() ? g.edge() : g.back(); }
    void unlock() {
        mode=Mode::Free;
        matched=comparing=holding=outside=false;
        error=0;
    }
    void lock(Mode choice) {
        if (!ready || locked()) return;
        reference=live;
        mode=choice;
        lockedAt=last;
    }
    // A slow, perfectly parallel transfer can be invisible to the IMU.
    void compare() { if (locked()) comparing=true; }
    void expire(uint32_t now) {
        if (now-last>160u) invalidate();
    }
    void sample(uint32_t now, float x, float y, float z, float speed) {
        expire(now);
        last=now;
        Gravity a{x,y,z};
        gravity=a.length();
        gyro=speed;
        // Uncalibrated IMUs can have a constant scale or gyro offset. Test
        // for a change in acceleration plus drift in the gravity direction.
        const bool moving=!(gravity>.84f && gravity<1.16f && speed<18.f)
                          || (valid && fabsf(gravity-baseline)>.06f);
        if (locked() && now-lockedAt>180u && moving) compare();
        if (!(gravity>.84f && gravity<1.16f && std::isfinite(speed))) {
            invalidate();
            return;
        }
        a=a.unit();
        // Drop the filter history on a large turn or a gap in sampling.
        bool jump=!valid || live.angle(a)>12.f;
        if (jump) { live=a; baseline=gravity; }
        else {
            baseline+=.15f*(gravity-baseline);
            live=Gravity{live.x*.85f+a.x*.15f, live.y*.85f+a.y*.15f,
                         live.z*.85f+a.z*.15f}.unit();
        }
        valid=true;
        const bool unstable=jump || moving || a.angle(live)>2.5f;
        if (unstable || live.angle(anchor)>.5f) {
            anchor=live;
            stillAt=now;
        }
        ready=now-stillAt>=260u;
        if (!locked()) return;

        const float turn=live.angle(reference);
        error=edgeMode() ? fabsf(live.edge()-reference.edge()) : turn;
        if (now-lockedAt>180u && turn>.75f) compare();
        // Wait for a transfer, then dwell on target. The wider release band
        // keeps a few hundredths of a degree of sensor noise from flashing.
        if (error<=tolerance) outside=false;
        else if (!outside) { outside=true; outsideAt=now; }
        if (!comparing || unstable || error>.70f || (outside && (!matched || now-outsideAt>=160u))) {
            matched=holding=false;
        } else if (!matched) {
            if (!holding) { holding=true; nearAt=now; }
            if (ready && now-nearAt>=400u) { matched=true; matchedAt=now; }
        }
    }

    const char* correction() const {
        if (edgeMode()) return live.edge()>reference.edge() ? "Raise right" : "Raise left";
        // The largest component gives the most useful first correction.
        // Positive rotation about +X lifts the top edge of a face-up case.
        Gravity r=reference.cross(live);
        if (live.angle(reference)>175.f) return "Flip over";
        if (fabsf(r.z)>fabsf(r.x) && fabsf(r.z)>fabsf(r.y))
            return r.z>0 ? "Turn left" : "Turn right";
        if (fabsf(r.x)>fabsf(r.y)) {
            if (fabsf(live.z)<.65f) return r.x>0 ? "Top toward you" : "Top away";
            return r.x>0 ? "Raise top" : "Raise bottom";
        }
        if (fabsf(live.z)<.65f) return r.y>0 ? "Left toward you" : "Left away";
        return r.y>0 ? "Raise left" : "Raise right";
    }

private:
    Gravity anchor;
    float baseline=0;
    uint32_t last=0, stillAt=0, nearAt=0, lockedAt=0, outsideAt=0;
    bool holding=false, outside=false;
    void invalidate() { valid=ready=matched=holding=outside=false; }
};
} // namespace kit
