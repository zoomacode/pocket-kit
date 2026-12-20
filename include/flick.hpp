#pragma once

#include <cmath>
#include <cstdint>

namespace kit {

// Acceleration in g, with +X towards the right edge of the current screen.
// Sample at roughly 50 Hz. A decision is emitted once per gesture.
class FlickDetector {
    enum class Phase : uint8_t { Rest, Armed, Motion };
    Phase phase = Phase::Rest;
    bool seeded = false, translated = false;
    uint32_t last = 0;
    uint16_t age = 0, quiet = 0, cooldown = 0;
    float gx = 0, gy = 0, gz = 0;
    float ux = 0, uy = 0, uz = 0;
    int direction = 0;
    int pulse = 0;

    struct Pulse {
        float area = 0; // g * ms
        float peak = 0;
        int samples = 0;
        bool strong() const { return samples >= 2 && peak >= 0.60f && area >= 19; }
    } pulses[3];

    int finish(int event) {
        phase = Phase::Rest;
        cooldown = event ? 350 : 0;
        quiet = 0;
        seeded = false;
        return event;
    }

public:
    void reset() { *this = FlickDetector{}; }

    // Returns -1/+1 for a left/right flick, 2 for a shake, or 0 while undecided.
    int sample(uint32_t now, float x, float y, float z, float gyroSpeed) {
        const uint32_t dt = now - last; // Safe across millis() wrap.
        if (dt > 80) reset(); // A sampling gap must not join two unrelated impulses.
        last = now;
        const float gravity2 = x*x + y*y + z*z;
        if (!std::isfinite(gravity2) || !std::isfinite(gyroSpeed)) return finish(0);
        const float dx = x - gx, dy = y - gy, dz = z - gz;
        const float magnitude2 = dx*dx + dy*dy + dz*dz;

        if (phase == Phase::Rest) {
            cooldown = dt >= cooldown ? 0 : cooldown - dt;
            if (gyroSpeed > 65 || gravity2 < 0.72f || gravity2 > 1.32f) {
                seeded = false;
                quiet = 0;
                return 0;
            }
            quiet = seeded && magnitude2 < 0.15f*0.15f ? quiet + dt : 0;
            gx = x; gy = y; gz = z;
            seeded = true;
            if (quiet >= 100 && !cooldown) phase = Phase::Armed;
            return 0;
        }
        if (!dt) return 0;
        if (phase == Phase::Armed) {
            if (magnitude2 < 0.38f*0.38f) {
                // Track slow changes of pose. Freeze gravity during the gesture.
                float alpha = dt / (90.f + dt);
                gx += dx*alpha; gy += dy*alpha; gz += dz*alpha;
                return 0;
            }
            float norm = std::sqrt(magnitude2);
            ux = dx/norm; uy = dy/norm; uz = dz/norm;
            direction = ux > 0 ? 1 : -1;
            phase = Phase::Motion;
            age = quiet = pulse = 0;
            translated = false;
            for (auto& p : pulses) p = Pulse{};
        }

        age += dt;
        if (age > 460) return finish(0);
        // A turn or a substantial off-axis component rules out navigation.
        // A shake can still be recognized along any initial impulse vector.
        if (gyroSpeed > 140 || (magnitude2 > 0.32f*0.32f && dx*dx < 0.64f*magnitude2))
            direction = 0;
        // Turning back and forth can also alternate signs, but pure rotation
        // keeps the acceleration magnitude near 1 g throughout.
        translated |= std::fabs(gravity2 - 1.f) > 0.19f;
        const float along = ux*dx + uy*dy + uz*dz;
        const bool reverse = (along < 0) != (pulse % 2 != 0);
        const float strength = std::fabs(along);
        if (strength >= (reverse && pulse ? 0.38f : 0.27f)) {
            if (reverse) {
                if (age > 200) direction = 0;
                ++pulse;
                pulses[pulse % 3] = Pulse{};
            }
            // Use a rolling window so a weak lead-in doesn't hide a shake.
            auto& p = pulses[pulse % 3];
            p.area += strength * dt;
            if (strength > p.peak) p.peak = strength;
            ++p.samples;
            if (pulse >= 2 && translated && age >= 90 && age <= 340 &&
                pulses[0].strong() && pulses[1].strong() && pulses[2].strong())
                return finish(2);
        }

        // Wait for a return to the starting pose. This also gives the next
        // reversal time to turn a candidate flick into a shake instead.
        quiet = magnitude2 < 0.22f*0.22f && gyroSpeed < 75 ? quiet + dt : 0;
        if (quiet < 120) return 0;
        const auto& push = pulses[0];
        const auto& brake = pulses[1];
        const bool balanced = brake.area >= 0.30f*push.area && brake.area <= 2.5f*push.area;
        return finish(pulse == 1 && push.samples >= 2 && brake.samples >= 2 &&
                      push.area >= 14 && brake.area >= 10 && balanced ? direction : 0);
    }
};

} // namespace kit
