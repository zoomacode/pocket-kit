#include "kit.hpp"
#include <cassert>
#include <cstdint>

using kit::Page;
using kit::State;

static void tap(State& s, int x, int y) {
    s.touchDown(x, y);
    s.touchUp();
}

static void drag(State& s, int x, int from, int to) {
    s.touchDown(x, from);
    s.touchMove(x, to);
    s.touchUp();
}

static void idleMinutes(const State& s, int minutes) {
    assert(s.page == Page::Focus && !s.focus.running && !s.focus.rest);
    assert(s.focus.minutes == minutes && s.focus.left == minutes * 60000u);
}

static void editDuration(int rotation) {
    State s;
    s.prefs.turn = kit::TurnMode::Display;
    s.page = Page::Focus;
    s.orient(rotation);
    const bool tall = s.portrait();
    const int x = tall ? 120 : 160, y = tall ? 133 : 107;
    tap(s, x, y);
    idleMinutes(s, 25);
    drag(s, x, 50, y); // Passing over the digits from outside does nothing.
    idleMinutes(s, 25);

    s.touchDown(x, y);
    s.touchMove(x, y - 11);
    idleMinutes(s, 25);
    s.touchMove(x, y - 12);
    idleMinutes(s, 30);
    s.touchMove(x, y - 36);
    idleMinutes(s, 40);
    s.touchMove(x, y + 12); // Reverse past the initial duration in one movement.
    idleMinutes(s, 20);
    s.touchMove(x, y - 96);
    idleMinutes(s, 60);
    s.touchMove(x, tall ? 292 : 210);
    s.touchUp();
    idleMinutes(s, 5); // Lifting over Start must leave the timer idle.

    drag(s, x, y, y - 24);
    idleMinutes(s, 15);
    tap(s, tall ? 30 : 42, tall ? 237 : 111);
    idleMinutes(s, 10);
    tap(s, tall ? 210 : 278, tall ? 237 : 111);
    idleMinutes(s, 15);
}

static void expectPulses(State& s, int expected) {
    int count = 0;
    bool previous = false;
    for (int ms = 0; ms <= 1000; ms += 5) {
        if (ms) s.tick(s.now + 5);
        const bool active = s.hapticLevel() != 0;
        if (active && !previous) ++count;
        previous = active;
    }
    assert(count == expected && !previous);
}

static void durationPulses() {
    State s;
    s.page = Page::Focus;
    s.touchDown(160, 107);
    assert(!s.hapticLevel());
    s.touchMove(160, 71); // One motion event crosses three five-minute steps.
    idleMinutes(s, 40);
    assert(s.hapticLevel());
    s.touchUp();
    expectPulses(s, 3);

    s.touchDown(160, 107);
    s.touchMove(160, 95);
    idleMinutes(s, 45);
    s.touchMove(160, 107);
    idleMinutes(s, 40);
    expectPulses(s, 2); // Reversing direction counts both changes.
    s.touchMove(160, 96);
    s.touchMove(160, 107);
    s.touchMove(160, 118);
    idleMinutes(s, 40);
    expectPulses(s, 0);
    s.touchUp();
    expectPulses(s, 0);

    s.focus.change(15);
    drag(s, 160, 107, 71);
    idleMinutes(s, 60);
    expectPulses(s, 1);
    drag(s, 160, 107, 71);
    expectPulses(s, 0);
    s.focus.change(-50);
    drag(s, 160, 107, 143);
    idleMinutes(s, 5);
    expectPulses(s, 1);
    drag(s, 160, 107, 143);
    expectPulses(s, 0);

    s.prefs.vibration = false;
    drag(s, 160, 107, 71);
    idleMinutes(s, 20);
    expectPulses(s, 0);
}

static void cancelDrag() {
    State s;
    s.page = Page::Focus;
    s.prefs.turn = kit::TurnMode::Display;
    s.touchDown(160, 107);
    s.orient(1);
    s.touchMove(120, 70);
    s.touchUp();
    idleMinutes(s, 25);
    s.touchDown(120, 133);
    s.touchMove(210, 133);
    s.touchMove(120, 109);
    s.touchUp();
    idleMinutes(s, 25);
    drag(s, 120, 133, 121);
    idleMinutes(s, 30);
}

static void protectSessions() {
    State s;
    s.page = Page::Focus;
    tap(s, 160, 210);
    const auto full = s.focus.left;
    drag(s, 160, 107, 83);
    assert(s.focus.running && s.focus.minutes == 25 && s.focus.left == full);
    s.tick(700);
    tap(s, 160, 210);
    drag(s, 160, 107, 131);
    assert(!s.focus.running && s.focus.minutes == 25 && s.focus.left == full - 700);
    tap(s, 160, 210);
    drag(s, 160, 107, 83);
    assert(s.focus.running && s.focus.minutes == 25 && s.focus.left == full - 700);
    tap(s, 270, 210);
    drag(s, 160, 107, 83);
    assert(s.focus.rest && !s.focus.running && s.focus.left == 5 * 60000u);
    assert(s.focus.minutes == 25);
}

static void stopwatch(int rotation) {
    State s;
    s.page = Page::Watch;
    s.orient(rotation);
    const int x = s.portrait() ? 120 : 160, y = s.portrait() ? 103 : 96;
    tap(s, x, y);
    assert(s.watch.running);
    s.tick(750);
    tap(s, x, y);
    s.tick(1000);
    assert(!s.watch.running && s.watch.elapsed == 750 && !s.watch.laps);
    tap(s, x, y);
    s.tick(1250);
    assert(s.watch.running && s.watch.elapsed == 1000);
}

static void lockLevel(bool upright) {
    State s;
    s.page = Page::Level;
    auto sample = [&](float speed) {
        s.tick(s.now + 20);
        s.slope.sample(s.now, 0, upright ? 1 : 0, upright ? 0 : 1, speed);
    };
    for (int i = 0; i < 30; ++i) sample(120);
    tap(s, 160, 120);
    assert(!s.slope.locked());
    for (int i = 0; i < 30; ++i) sample(0);
    tap(s, 160, 120);
    const auto expected = upright ? kit::Slope::Mode::Edge : kit::Slope::Mode::Back;
    assert(s.slope.mode == expected);
    tap(s, 160, 120);
    assert(s.slope.mode == expected && !s.slope.comparing);
}

static void padPulses(uint32_t start) {
    State s;
    s.now = start;
    auto sample = [&](uint32_t elapsed, uint8_t mask) {
        s.tick(start + elapsed);
        s.updatePads(mask);
    };
    assert(!s.hapticLevel());
    sample(0, 2);
    const auto light = s.hapticLevel();
    assert(light > 0);
    sample(100, 2);
    assert(!s.hapticLevel());
    sample(649, 2);
    assert(!s.hapticLevel());
    sample(650, 2);
    assert(s.hapticLevel() > light && s.page == Page::Focus);
    sample(750, 2);
    assert(!s.hapticLevel());
    sample(1400, 2);
    assert(!s.hapticLevel());
    sample(1420, 0);
    assert(!s.hapticLevel() && !s.focus.running);
    sample(1500, 2);
    assert(s.hapticLevel() == light);
    sample(1600, 0);
    assert(!s.hapticLevel() && s.focus.running);
}

static void silentPads() {
    for (bool wake : {true, false}) {
        State s;
        s.prefs.vibration = wake;
        s.updatePads(2, wake);
        assert(!s.hapticLevel());
        for (uint32_t ms : {20u, 650u, 670u}) {
            s.tick(ms);
            s.updatePads(2);
            assert(!s.hapticLevel());
        }
        s.updatePads(0);
        assert(!s.hapticLevel() && s.page == (wake ? Page::Home : Page::Focus));
    }
}

int main() {
    for (int rotation : {0, 1, 2, 3}) {
        editDuration(rotation);
        stopwatch(rotation);
    }
    durationPulses();
    cancelDrag();
    protectSessions();
    lockLevel(true);
    lockLevel(false);
    padPulses(0);
    padPulses(UINT32_MAX - 5u);
    padPulses(UINT32_MAX - 655u);
    silentPads();
}
