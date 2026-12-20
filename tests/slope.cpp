#include "kit.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>

struct Gravity {
    float x, y, z;
};

constexpr float radians = 0.01745329252f;

// Lean rotates the device around its long edge, keeping that edge's pitch fixed.
static Gravity onEdge(float pitch, float lean = 0) {
    float p = pitch * radians, l = lean * radians;
    return {-std::sin(p), std::cos(p) * std::cos(l), std::cos(p) * std::sin(l)};
}

struct Fixture {
    kit::State s;

    explicit Fixture(uint32_t start = 0) {
        s.page = kit::Page::Level;
        s.now = start;
    }

    void hold(Gravity g, float speed = 0) {
        for (int i = 0; i < 50; ++i) {
            s.tick(s.now + 20u);
            s.slope.sample(s.now, g.x, g.y, g.z, speed);
        }
    }

    void lock(Gravity reference, int x) {
        hold(reference);
        s.tap(x, 210);
        assert(s.slope.locked() && !s.slope.matched);
    }

    void check(float degrees, bool matched) const {
        assert(s.slope.locked() && s.slope.matched == matched);
        assert(s.slope.error >= 0 && std::abs(s.slope.error - degrees) < 0.1f);
    }
};

static void matchEdge() {
    Fixture f;
    f.lock(onEdge(23), 155);
    f.hold(onEdge(23));
    f.check(0, false);
    f.hold(onEdge(23, 45));
    f.check(0, true); // Transferred to the same incline with different lean.
    f.hold(onEdge(13, 45));
    f.check(10, false);
    f.hold(onEdge(23.3f, -35));
    f.check(0.3f, true);
    f.hold(onEdge(21.5f));
    f.check(1.5f, false);
    f.s.tap(50, 210);
    assert(!f.s.slope.locked() && f.s.page == kit::Page::Level);
}

static void matchWall() {
    Fixture f;
    f.lock(onEdge(0, 5), 265);
    f.hold(onEdge(0, -5));
    f.check(10, false);
    f.hold(onEdge(0, 5.3f));
    f.check(0.3f, true);
    f.s.tap(20, 20);
    assert(!f.s.slope.locked() && !f.s.slope.matched && f.s.page == kit::Page::Level);
    f.s.tap(20, 20);
    assert(f.s.page == kit::Page::Home);
}

static void matchPlaneAcrossRollover() {
    Fixture f(UINT32_MAX - 2500u);
    f.lock({0, 0, 1}, 265);
    // Tilt by ten degrees along a 3:4 diagonal across the screen.
    const float horizontal = std::sin(10 * radians);
    f.hold({0.6f * horizontal, 0.8f * horizontal, std::cos(10 * radians)});
    f.check(10, false);
    f.hold({0, 0, 1});
    f.check(0, true);
}

static void angleWrap() {
    Fixture f;
    f.lock(onEdge(0, 179.8f), 265);
    f.hold(onEdge(0, -170.2f));
    f.check(10, false);
    f.hold(onEdge(0, -179.9f));
    f.check(0.3f, true);
}

static void rejectMotion() {
    Fixture f;
    f.hold(onEdge(0));
    f.hold({0, 1.7f, 0});
    f.s.tap(155, 210);
    assert(!f.s.slope.locked());
    f.hold(onEdge(0), 160);
    f.s.tap(265, 210);
    assert(!f.s.slope.locked());

    f.lock(onEdge(0), 155);
    f.hold(onEdge(10));
    f.hold(onEdge(0), 160);
    assert(!f.s.slope.matched);
    f.hold({0, 1.7f, 0});
    assert(!f.s.slope.matched);
    f.hold(onEdge(0));
    f.check(0, true);
}

static void transferAndTiming() {
    Fixture f;
    f.lock(onEdge(0), 155);
    f.s.shake();
    assert(f.s.matching());
    f.hold(onEdge(0));
    assert(!f.s.slope.comparing);
    f.s.tap(235, 210); // Check now, for a perfectly parallel transfer.
    auto sample = [&f](float pitch) {
        Gravity a=onEdge(pitch);
        f.s.tick(f.s.now+20);
        f.s.slope.sample(f.s.now,a.x,a.y,a.z,0);
    };
    for (int i=0;i<20;++i) sample(.2f);
    assert(!f.s.slope.matched);
    sample(.2f);
    assert(f.s.slope.matched && f.s.highlightMatch());
    f.hold(onEdge(.2f));
    f.hold(onEdge(.2f));
    assert(f.s.slope.matched && !f.s.highlightMatch());
    f.hold(onEdge(.6f));
    assert(!f.s.slope.matched);
    f.hold(onEdge(.4f));
    f.check(.4f,true);
    f.s.tick(f.s.now+250); // A lost sensor must never leave the green panel on.
    assert(f.s.matching() && !f.s.slope.valid && !f.s.slope.matched);
    f.hold({NAN,0,0});
    assert(!f.s.slope.valid);
}

static void adjustmentDirections() {
    Fixture f;
    f.lock(onEdge(12),155);
    f.hold(onEdge(15.2f));
    assert(!std::strcmp(f.s.slope.correction(),"Raise right"));
    f.hold(onEdge(10.4f));
    assert(!std::strcmp(f.s.slope.correction(),"Raise left"));
    f.s.tap(50,210);
    f.lock(onEdge(0),265);
    f.hold(onEdge(0,5));
    assert(!std::strcmp(f.s.slope.correction(),"Top toward you"));
    f.hold(onEdge(-4));
    assert(!std::strcmp(f.s.slope.correction(),"Turn right"));
}

static void steadySensorOffset() {
    Fixture f;
    // Constant acceleration scale and gyro bias should not look like motion.
    auto hold=[&f](float angle) {
        for (int i=0;i<75;++i) {
            float jitter=.35f*std::sin(i*1.8f);
            auto v=onEdge(angle+jitter);
            f.s.tick(f.s.now+20);
            f.s.slope.sample(f.s.now,v.x*1.08f,v.y*1.08f,v.z*1.08f,9+jitter);
        }
    };
    hold(27);
    f.s.tap(155,210);
    hold(27);
    f.check(0,false);
    assert(!f.s.slope.comparing);
    hold(17);
    f.check(10,false);
    hold(27);
    f.check(0,true);
}

int main() {
    matchEdge();
    matchWall();
    matchPlaneAcrossRollover();
    angleWrap();
    rejectMotion();
    transferAndTiming();
    adjustmentDirections();
    steadySensorOffset();
}
