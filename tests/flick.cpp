#include "flick.hpp"
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <vector>

struct Trace {
    kit::FlickDetector detector;
    uint32_t now;
    float gx, gy, gz;
    std::vector<int> events;

    explicit Trace(float x=0, float y=0, float z=1, uint32_t start=0)
        : now(start), gx(x), gy(y), gz(z) { rest(); }

    void sample(float x, float y, float z, float speed=5, int interval=20) {
        now += interval;
        const int event = detector.sample(now, gx+x, gy+y, gz+z, speed);
        if (event) events.push_back(event);
    }
    void rest(int steps=12) {
        for (int i=0; i<steps; ++i)
            sample(i%2 ? .015f : -.015f, -.01f, .02f);
    }
    void flick(int direction, float speed=35) {
        // Whole-device movement over ~200 ms, with a softer braking pulse.
        for (float g : {.19f,.52f,.77f,.56f,.14f,-.18f,-.47f,-.61f,-.52f,-.24f})
            sample(g*direction, .06f, -.08f, speed);
    }
};

static void flicks() {
    Trace t;
    t.flick(1);
    t.rest(4);
    assert(t.events.empty()); // Wait long enough to rule out a shake.
    t.rest(3);
    assert(t.events == std::vector<int>{1});
    t.flick(1); // Still cooling down.
    t.rest(25);
    assert(t.events.size() == 1);
    t.flick(-1);
    t.rest();
    assert((t.events == std::vector<int>{1,-1}));

    // Gravity need not be along Z. The impulse crosses millis() rollover.
    Trace tilted(.6f, .8f, 0, UINT32_MAX - 350);
    tilted.flick(-1);
    tilted.rest();
    assert(tilted.events == std::vector<int>{-1});
    Trace upright(0, 1, 0);
    upright.flick(1);
    upright.rest();
    assert(upright.events == std::vector<int>{1});
}

static void shakes() {
    for (int axis=0; axis<4; ++axis) {
        Trace t;
        // Four and a half cycles at 5 Hz. A sustained shake emits just once.
        for (int i=0; i<45; ++i) {
            const float a = .97f * std::sin(.62831853f*i);
            const float x = axis==0 ? a : axis==3 ? a*.6f : 0;
            const float y = axis==1 ? a : axis==3 ? a*.8f : 0;
            t.sample(x, y, axis==2 ? a : 0, 65, 18 + i%5);
        }
        t.rest(25);
        assert(t.events == std::vector<int>{2});
    }
    Trace t;
    t.flick(1);
    // A strong, fast third excursion after a flick-like start.
    for (float a : {.11f, .51f, .94f, .74f, .19f}) t.sample(a, 0, 0);
    t.rest();
    assert(t.events == std::vector<int>{2});

    Trace lead;
    for (float a : {.42f,.45f,-.83f,-1.f,-.55f,.53f,.95f,.67f,-.83f,-.91f})
        lead.sample(0, a, 0);
    lead.rest();
    assert(lead.events == std::vector<int>{2});
}

static void rejectIncidentalMotion() {
    Trace t;
    t.flick(1, 240);
    t.rest();
    t.sample(1, 0, 0); // A single tap with a short rebound.
    t.sample(-.75f, 0, 0);
    t.rest();
    for (float a : {.66f,.79f,.49f,-.33f,-.55f,-.62f}) t.sample(0, a, 0);
    t.rest();
    t.flick(-1);
    t.detector.reset(); // A touch/page change cancels a pending decision.
    t.rest();
    t.flick(1);
    t.now += 500;
    t.rest();
    assert(t.events.empty());

    // Reorient from upright to landscape, then gently tilt back and forth.
    Trace upright(0, 1, 0);
    for (int i=0; i<=15; ++i) {
        float angle = i * 1.5707963f / 15;
        upright.sample(std::sin(angle), std::cos(angle)-1, 0, 300);
    }
    for (int i=0; i<100; ++i) {
        float tilt = .35f * std::sin(.09f*i);
        upright.sample(std::cos(tilt), -1, std::sin(tilt), 90);
    }
    assert(upright.events.empty());

    Trace twist(0, 1, 0);
    for (int i=0; i<30; ++i) {
        const float angle = .95f * std::sin(.62831853f*i);
        twist.sample(std::sin(angle), std::cos(angle)-1, 0, 450);
    }
    twist.rest();
    assert(twist.events.empty());
}

int main() {
    flicks();
    shakes();
    rejectIncidentalMotion();
}
