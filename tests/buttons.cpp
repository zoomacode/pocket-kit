#include "kit.hpp"
#include <cassert>
#include <cstdint>

using kit::Page;
using kit::Shortcuts;
constexpr uint8_t A = 1, B = 2, C = 4;

struct Fixture {
    kit::State s;

    void step(uint32_t elapsed, uint8_t mask, bool blocked = false) {
        s.tick(s.now + elapsed);
        s.updatePads(mask, blocked);
    }

    void press(uint8_t pad, uint32_t duration = 60) {
        step(20, pad);
        step(duration, 0);
    }
};

static void timing() {
    Fixture f;
    auto& s = f.s;
    f.step(20, B);
    f.step(648, B);
    assert(s.page == Page::Home);
    f.step(1, 0);
    assert(s.page == Page::Watch);

    f.step(20, B);
    f.step(649, B);
    assert(s.page == Page::Watch && !s.watch.running);
    f.step(1, B);
    assert(s.page == Page::Focus);
    f.step(900, B);
    f.step(20, 0);
    assert(s.page == Page::Focus && !s.focus.running && !s.watch.running);

    f.press(A, 650); // The threshold was crossed on the release frame.
    assert(s.page == Page::Home);
    f.press(C, 900);
    assert(s.page == Page::Markets);

    // Holding C on Compare re-enters the same page and resets its cursor once.
    s.page = Page::Compare;
    s.market.holdingCount = 1;
    s.market.chartFromGroup = true;
    s.market.valueCursor = 2;
    f.step(20, C);
    f.step(650, C);
    assert(s.page == Page::Compare && !s.market.chartFromGroup && s.market.valueCursor == -1);
    s.market.valueCursor = 3;
    f.step(1000, C);
    f.step(800, C);
    f.step(20, 0);
    assert(s.page == Page::Compare && s.market.valueCursor == 3);
}

static void rollover() {
    for (uint32_t duration : {649u, 650u}) {
        Fixture f;
        f.s.now = UINT32_MAX - 300u;
        f.press(B, duration);
        assert(f.s.page == (duration == 649 ? Page::Watch : Page::Focus));
        assert(!f.s.focus.running);
    }
}

static void cancellation() {
    Fixture f;
    auto& s = f.s;
    f.step(20, C, true); // Wake press stays suppressed until lift.
    f.step(20, C);
    f.step(700, C);
    f.step(20, 0);
    assert(s.page == Page::Home);
    f.step(20, B);
    f.step(20, B, true);
    f.step(20, B);
    f.step(20, 0);
    assert(s.page == Page::Home);

    f.step(20, A | C);
    f.step(20, C);
    f.step(20, 0);
    assert(s.page == Page::Home);
    f.step(20, A);
    f.step(20, A | B);
    f.step(20, B);
    f.step(800, B);
    f.step(20, 0);
    assert(s.page == Page::Home);
    f.step(20, B);
    f.step(20, C);
    f.step(20, 0);
    assert(s.page == Page::Home);

    f.step(20, B);
    s.page = Page::Watch;
    f.step(100, 0);
    assert(s.page == Page::Watch && !s.watch.running);
    s.focus.running = true;
    s.focus.left = 80;
    f.step(20, B);
    f.step(100, 0);
    assert(s.focus.alert && s.page == Page::Watch && !s.watch.running);
    f.press(B);
    assert(!s.focus.alert && s.page == Page::Focus && !s.focus.running);
}

static void shortcuts() {
    Fixture f;
    auto& s = f.s;
    const auto defaults = s.shortcuts.packed();
    assert(Shortcuts::unpack(0).packed() == defaults);
    assert(Shortcuts::unpack(0xffff).packed() == defaults);
    assert(Shortcuts::unpack(0xa280)[1].page == Page::Activity);
    assert(Shortcuts::unpack(0xa290).packed() == defaults);
    assert(Shortcuts::unpack(0xa219).packed() == defaults); // Valid tag, invalid A slot.
    s.page = Page::Settings;
    f.press(B);
    assert(s.page == Page::Buttons);
    for (Page target : {Page::Focus, Page::Markets, Page::Clock, Page::Level,
                        Page::Watch, Page::Dice, Page::Settings, Page::Activity, Page::Home}) {
        s.tap(290, 68);
        f.press(A, 700);
        assert(s.page == target);
        s.page = Page::Buttons;
    }
    assert(s.shortcuts.packed() == defaults);
    s.tap(130, 68);  // Home wraps back to Activity.
    s.tap(130, 68);  // Activity steps back to Settings.
    s.tap(290, 116); // Focus advances to Markets.
    s.tap(290, 164); // Markets advances to Clock.
    const auto custom = s.shortcuts.packed();
    assert(custom != defaults);
    s.shortcuts = Shortcuts::unpack(custom);
    assert(s.shortcuts.packed() == custom);
    f.press(A, 700);
    assert(s.page == Page::Settings);
    f.press(B, 700);
    assert(s.page == Page::Markets);
    f.press(C, 700);
    assert(s.page == Page::Clock);
}

static void timers() {
    for (int rotation : {0, 1, 2, 3}) {
        Fixture f;
        auto& s = f.s;
        s.orient(rotation);
        s.page = Page::Focus;
        const auto full = s.focus.left;
        f.press(B);
        assert(s.focus.running);
        f.press(B);
        assert(!s.focus.running && s.focus.left < full);
        f.press(A);
        assert(s.focus.left == full);
        f.press(C);
        assert(s.focus.rest && !s.focus.running && !s.focus.completed);

        s.page = Page::Watch;
        f.press(B);
        f.press(C);
        assert(s.watch.running && s.watch.laps == 1 && s.watch.lap == 80);
        f.press(A);
        assert(s.watch.running && s.watch.laps == 1);
        f.press(B);
        assert(!s.watch.running && s.watch.elapsed > 0);
        f.press(A);
        assert(!s.watch.elapsed && !s.watch.laps);
    }
}

static void homeAndChart() {
    Fixture f;
    auto& s = f.s;
    f.press(A);
    assert(s.page == Page::Level);
    s.page = Page::Home;
    f.press(B);
    assert(s.page == Page::Watch);
    s.page = Page::Home;
    f.press(C);
    assert(s.page == Page::Dice);

    s.openChart(0);
    f.press(A);
    assert(s.market.selected == s.market.size - 1);
    s.market.cursor = 4;
    f.press(B);
    assert(s.market.range == 1 && s.market.cursor == -1);
    f.press(B);
    assert(s.market.range == 0);
    f.press(C);
    assert(s.page == Page::Chart && s.market.selected == 0);
}

static void level() {
    Fixture f;
    auto& s = f.s;
    s.page = Page::Level;
    s.tilt(2, -4);
    f.press(A);
    assert(s.relative && s.zeroX == 2 && s.zeroY == -4);
    for (uint8_t pad : {B, C}) {
        for (int i = 0; i < 25; ++i) {
            f.step(20, 0);
            s.slope.sample(s.now, 0, 1, 0, 0);
        }
        f.press(pad);
        assert(s.slope.mode == (pad == B ? kit::Slope::Mode::Edge : kit::Slope::Mode::Back));
        f.press(C);
        assert(s.slope.comparing);
        f.press(A);
        assert(!s.slope.locked());
    }
}

static void otherPages() {
    Fixture f;
    auto& s=f.s;
    s.page=Page::Settings;
    f.press(A);
    assert(s.page==Page::Motion);
    f.press(A);
    f.press(B);
    assert(s.page==Page::Buttons);
    f.press(B);
    f.press(C);
    assert(s.page==Page::Network);
    f.press(A);
    assert(s.page==Page::Settings);
    s.page=Page::Dice;
    f.press(A);
    assert(!s.twoDice && !s.rollLeft);
    f.press(B);
    assert(s.rollLeft);
    s.focus.alert=true;
    f.press(C);
    assert(!s.focus.alert && s.page==Page::Focus);
    s.page=Page::Value;
    bool before=s.market.fiveDays;
    f.press(B);
    assert(s.market.fiveDays!=before);
    f.press(C);
    assert(s.page==Page::Markets);
    s.market.size=11;
    f.press(A);
    assert(s.market.first==10);
    f.press(C);
    assert(s.market.first==0);
    f.press(B);
    assert(s.page==Page::Home);
}

int main() {
    timing();
    rollover();
    cancellation();
    shortcuts();
    timers();
    homeAndChart();
    level();
    otherPages();
}
