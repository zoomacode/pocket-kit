#include "kit.hpp"
#include <bitset>
#include <cassert>
#include <cstdint>

using kit::ClockFace;
using kit::Page;
using kit::State;

// Start during a visible dropout, then keep sampling after leaving the face.
static void hidden(State s, Page page, ClockFace face, bool alert = false) {
    const int digits = s.face == ClockFace::VFD ? 6 : 4;
    s.page = page;
    s.face = face;
    s.focus.alert = alert;
    for (int ms = 0; ms < 600000; ms += 50) {
        s.tick(s.now + 50);
        assert(!s.flicker.active());
        for (int i = 0; i < digits; ++i) assert(s.flicker.power(i) == 100);
    }
}

static void run(ClockFace face, int digits) {
    State s;
    s.page = Page::Clock;
    s.face = face;
    s.setClock(2026, 1, 1, 23, 59, 59);
    s.flicker.seed = 123;
    constexpr uint32_t hour = 3600000u;
    s.now = UINT32_MAX - hour; // Cross millis() rollover partway through.
    uint32_t quietSince = 0, previousGap = 0;
    int events = 0;
    bool wasActive = false, varied = false, single = false, pair = false, dim = false, dark = false;
    std::bitset<6> affected;
    for (uint32_t ms = 50; ms <= 3 * hour; ms += 50) {
        if (ms % (hour / 2) == 0) s.orient((ms / (hour / 2)) % 4);
        s.tick(s.now + 50);
        const auto seconds = 86399u + ms / 1000;
        assert(s.clock.day == int(1 + seconds / 86400));
        assert(s.clock.hour == int(seconds / 3600 % 24));
        assert(s.clock.minute == int(seconds / 60 % 60) && s.clock.second == int(seconds % 60));

        const bool active = s.flicker.active();
        if (active && !wasActive) {
            if (events) {
                const auto gap = ms - quietSince;
                assert(gap >= 20000);
                varied |= previousGap && previousGap != gap;
                previousGap = gap;
            }
            ++events;
            affected.reset();
        }
        for (int i = 0; i < digits; ++i) {
            const int power = s.flicker.power(i);
            assert(power >= 0 && power <= 100);
            if (!active) assert(power == 100);
            if (power < 100) affected.set(i);
            if (power > 0 && power < 100) dim = true;
            if (!power && !dark) {
                dark = true;
                const int turn = (s.rotation() + 1) % 4;
                s.orient(turn);
                assert(s.rotation() == turn && s.flicker.power(i) == 0);
                hidden(s, Page::Home, face);
                hidden(s, Page::Clock, face, true);
                for (auto other : {ClockFace::Analog, ClockFace::Digital, ClockFace::Orbit,
                                   ClockFace::Flip, ClockFace::Field})
                    hidden(s, Page::Clock, other);
            }
        }
        assert(affected.count() <= 2);
        if (!active && wasActive) {
            quietSince = ms;
            assert(affected.any());
            single |= affected.count() == 1;
            pair |= affected.count() == 2;
        }
        wasActive = active;
    }
    // Check the aggregate rate without imposing a deadline on any single gap.
    assert(varied && events >= 45 && events <= 180);
    assert(single && pair && dim && dark);
}

static void deskBrightness() {
    State s;
    s.prefs.dimSeconds=30;
    for (int level: kit::UserPrefs::levels) {
        s.prefs.brightness=level;
        s.page=Page::Clock;
        assert(s.screenLight(29999).percent==level);
        const auto idle=s.screenLight(30000);
        assert(!idle.dimmed && idle.percent==level*85/100);
        s.page=Page::Home;
        assert(s.screenLight(30000).dimmed);
    }
    s.page=Page::Clock;
    s.prefs.dimSeconds=0;
    assert(s.screenLight(3600000).percent==s.prefs.brightness);
}

int main() {
    deskBrightness();
    run(ClockFace::VFD, 6);
    run(ClockFace::Nixie, 4);
}
