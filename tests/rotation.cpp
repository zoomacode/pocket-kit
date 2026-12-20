#include "kit.hpp"
#include <cassert>

using kit::Page;
using kit::State;
using kit::TurnMode;
using kit::UserPrefs;

static void preferences() {
    assert(UserPrefs{}.turn == TurnMode::Focus);
    // A record written before rotation settings existed. Neon, 80%, 5 min, vibration off.
    constexpr uint32_t legacy = (2u << 25) | (80u << 16) | 300u;
    auto p = UserPrefs::unpack(legacy);
    assert(p.turn == TurnMode::Focus && p.packed() == legacy);
    for (auto mode : {TurnMode::Display, TurnMode::Off, TurnMode::Focus}) {
        p.turn = mode;
        p = UserPrefs::unpack(p.packed());
        assert(p.turn == mode && p.skin == kit::Skin::Neon);
        assert(p.brightness == 80 && p.dimSeconds == 300 && !p.vibration);
    }
    assert(UserPrefs::unpack(legacy | (3u << 27)).packed() == UserPrefs{}.packed());
}

static void supportedPages() {
    State s;
    s.prefs.turn = TurnMode::Display;
    for (auto page : {Page::Focus, Page::Clock, Page::Watch}) {
        s.page = page;
        for (int q : {1, 2, 3, 0}) {
            s.orient(q);
            assert(s.rotation() == q && s.portrait() == (q % 2 == 1));
            assert(!s.focus.running && !s.watch.running);
        }
    }
    for (auto page : {Page::Home, Page::Markets, Page::Chart, Page::Compare, Page::Value,
                      Page::Level, Page::Dice, Page::Settings, Page::Network}) {
        s.page = page;
        for (int q : {1, 2, 3, 0}) {
            s.orient(q);
            assert(s.rotation() == 0 && !s.portrait());
        }
    }
    s.page = Page::Focus;
    s.prefs.turn = TurnMode::Off;
    for (int q : {1, 2, 3, 0}) {
        s.orient(q);
        assert(s.rotation() == 0 && !s.portrait() && !s.focus.running);
    }
    s.prefs.turn = TurnMode::Focus;
    s.imu = false;
    s.orient(1);
    assert(s.rotation() == 0 && !s.focus.running);
}

static void focusTransitions() {
    State s;
    s.page = Page::Focus;
    const auto full = s.focus.left;
    s.orient(1);
    assert(s.focus.running && s.portrait());
    s.tick(750);
    s.orient(2);
    s.tick(1750);
    assert(!s.focus.running && s.focus.left == full - 750);
    s.orient(3);
    s.tick(2000);
    assert(s.focus.running && s.focus.left == full - 1000);

    // A manual pause survives steady readings and a 180-degree flip.
    s.tap(120, 292);
    s.orient(3);
    s.orient(1);
    assert(!s.focus.running && s.focus.left == full - 1000);
    s.orient(0);
    s.tap(160, 210);
    s.orient(0);
    s.orient(2);
    assert(s.focus.running && !s.portrait());
    s.orient(1);
    assert(s.focus.running);
    s.orient(0);
    assert(!s.focus.running);
}

static void portraitControls() {
    State s;
    s.prefs.turn = TurnMode::Display;
    s.page = Page::Focus;
    s.orient(1);
    s.tap(30, 237);
    assert(s.focus.minutes == 20);
    s.tap(210, 237);
    assert(s.focus.minutes == 25);
    s.tap(120, 292);
    s.tick(500);
    s.orient(0);
    assert(s.focus.running && s.focus.left == 25 * 60000 - 500);
    s.orient(3);
    s.tap(32, 292);
    assert(!s.focus.running && s.focus.left == 25 * 60000);
    s.tap(207, 292);
    assert(s.focus.rest && !s.focus.completed && !s.focus.running);
    s.tap(20, 20);
    assert(s.page == Page::Home && !s.portrait());

    s.page = Page::Clock;
    s.orient(3);
    const auto before = s.analog;
    s.tap(240, 190);
    assert(s.analog == before);
    s.tap(120, 320);
    assert(s.analog == before);
    s.tap(120, 250);
    assert(s.analog != before);

    s.page = Page::Watch;
    s.orient(1);
    s.tap(120, 292);
    s.tick(s.now + 500);
    s.tap(207, 292);
    s.tap(32, 292);
    assert(s.watch.running && s.watch.laps == 1 && s.watch.lap == 500);
    s.tap(120, 292);
    s.tap(32, 292);
    assert(!s.watch.running && !s.watch.elapsed && !s.watch.laps);
}

static void backgroundAndAlerts() {
    State s;
    s.page = Page::Clock;
    s.orient(1);
    assert(!s.focus.running);
    s.page = Page::Focus;
    s.orient(1);
    assert(!s.focus.running); // Opening Focus in portrait keeps the timer paused.
    s.tap(120, 292);
    s.tap(20, 20);
    s.orient(0);
    assert(s.page == Page::Home && s.focus.running);

    s.tick(s.focus.left);
    assert(s.focus.alert && s.focus.rest && s.focus.completed == 1);
    s.orient(3);
    assert(s.portrait() && s.rotation() == 3 && !s.focus.running);
    s.tap(120, 292);
    assert(s.page == Page::Focus && !s.focus.alert && !s.focus.running);

    // A break ending on the Focus page also needs acknowledgement.
    s.tap(120, 292);
    s.tick(s.now + s.focus.left);
    s.orient(0);
    s.orient(1);
    assert(s.focus.alert && !s.focus.rest && !s.focus.running);
    s.tap(120, 292);
    s.orient(1);
    assert(!s.focus.alert && !s.focus.running && s.focus.completed == 1);
}

int main() {
    preferences();
    supportedPages();
    focusTransitions();
    portraitControls();
    backgroundAndAlerts();
}
