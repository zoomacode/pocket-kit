#include "gestures.hpp"
#include <cassert>
#include <cstring>
#include <string>

using kit::Page;
using kit::State;

static void navigation() {
    State s;
    s.shortPress(1);
    assert(s.page == Page::Watch);
    for (int turn : {0, 1}) {
        s.orient(turn);
        const int x = turn ? 120 : 160;
        s.touchDown(x, 96);
        s.touchMove(x - 75, 100);
        s.touchUp();
        assert(s.page == Page::Activity && !s.watch.running && !s.activity.running);
        s.touchDown(x, 110);
        s.touchMove(x + 75, 110);
        s.touchUp();
        assert(s.page == Page::Watch && !s.watch.running);
        s.tap(turn ? 195 : 260, 20);
        assert(s.page == Page::Activity);
        s.tap(turn ? 195 : 260, 20);
        assert(s.page == Page::Watch);
    }
    s.move(1);
    assert(s.page == Page::Activity);
    s.move(-1);
    assert(s.page == Page::Watch);
    s.shortcuts.cycle(0, -1);
    s.updatePads(1);
    s.tick(700);
    s.updatePads(0);
    assert(s.page == Page::Activity && !s.activity.running);
}

static void timestamps() {
    State s;
    auto& a = s.activity;
    s.page = Page::Activity;
    s.now = UINT32_MAX - 300;
    s.setClock(2026, 12, 31, 23, 59, 59);
    s.tick(s.now + 123);
    s.shortPress(1);
    assert(a.running && a.session == 1 && !a.laps);
    s.tick(s.now + 1000); // Both midnight and millis() rollover.
    s.orient(1);
    assert(a.pending && a.running && a.split == 1000 && !a.records);
    assert(!std::strcmp(a.row, "1,1,2026-12-31T23:59:59.123,2027-01-01T00:00:00.123,1000,1000,turn,90"));
    a.saved(true);
    assert(a.records == 1 && !a.pending && !a.row[0]);
    s.tick(s.now + 250);
    s.shortPress(2); // Manual lap in portrait.
    assert(a.pending && a.last == 250 && a.elapsed == 1250);
    assert(!std::strcmp(a.row, "1,2,2027-01-01T00:00:00.123,2027-01-01T00:00:00.373,250,1250,button,90"));
    a.saved(true);
    s.tick(s.now + 127);
    s.shortPress(1);
    assert(a.pending && !a.running && a.laps == 3);
    assert(!std::strcmp(a.row, "1,3,2027-01-01T00:00:00.373,2027-01-01T00:00:00.500,127,1377,stop,90"));
    a.saved(true);
    assert(a.recent[0].source == 's' && !std::strcmp(a.recent[0].time, "00:00"));
    s.shortPress(1);
    assert(a.session == 2 && !a.laps && !a.elapsed && a.records == 3);
    s.setClock(2026, 12, 31, 23, 0, 0); // A wall clock correction must preserve elapsed time.
    s.tick(s.now + 500);
    s.shortPress(1);
    assert(a.pending && a.last == 500 && a.elapsed == 500);
    a.saved(true);
}

static void turns() {
    State s;
    kit::Gestures gestures;
    auto& a = s.activity;
    auto hold = [&](float x, float y, float z, int ms = 500) {
        for (int t = 0; t < ms; t += 20) {
            s.tick(s.now + 20);
            gestures.update(s, {s.now, x, y, z, 0}, false);
            if (a.pending) a.saved(true);
        }
    };
    s.page = Page::Activity;
    s.setClock(2026, 1, 1, 10, 0, 0);
    s.shortPress(1);
    hold(0, 1, 0);
    hold(-1, 0, 0, 200); // Brief excursion.
    hold(0, 0, 1);
    hold(0, -1, 0); // Half turn.
    assert(s.rotation() == 2 && !a.records);
    hold(1, 0, 0); // Clockwise to 270 degrees.
    assert(s.rotation() == 3 && a.records == 1 && a.recent[0].source == 't');
    hold(1, 0, 0);
    hold(0, 0, 1);
    hold(1, 0, 0);
    assert(a.records == 1);
    s.tick(s.now + 60000);
    s.updateIdle(60000);
    assert(s.idleActive && s.visiblePage() == Page::Clock && a.running);
    hold(0, -1, 0); // Counterclockwise from the idle clock.
    assert(!s.idleActive && s.page == Page::Activity && s.rotation() == 2);
    assert(a.records == 2 && a.last > 60000 && a.running);

    s.tap(260, 20);
    assert(s.page == Page::Watch);
    hold(-1, 0, 0);
    assert(a.running && a.records == 2);
    s.tap(195, 20);
    assert(s.page == Page::Activity);
    s.prefs.turn = kit::TurnMode::Off;
    hold(0, 1, 0);
    assert(a.records == 2);
    s.shortPress(2);
    assert(a.pending && a.laps == 3);
    a.saved(true);
}

static void failedSave() {
    State s;
    auto& a = s.activity;
    s.page = Page::Activity;
    a.available = false;
    s.shortPress(1);
    assert(!a.running && !a.session);
    a.available = true;
    s.shortPress(1);
    s.shortPress(2);
    assert(!a.pending && !a.laps); // Zero-length lap.
    s.tick(750);
    s.shortPress(2);
    const std::string row = "1,1,,,750,750,button,0"; // Unset RTC.
    assert(a.pending && a.row == row);
    a.saved(false);
    assert(a.error && !a.running && !a.pending && !a.kept && !a.records);
    s.tick(1500);
    s.shortPress(1);
    assert(!a.running && a.elapsed == 750 && a.row == row);
    s.shortPress(2);
    assert(a.pending && a.row == row);
    a.saved(true);
    assert(!a.error && !a.pending && !a.running && a.records == 1);
    assert(a.recent[0].duration == 750 && !std::strcmp(a.recent[0].time, "--:--"));
}

static void history() {
    State s;
    auto& a = s.activity;
    s.page = Page::Activity;
    s.shortPress(1);
    for (int i = 0; i < 14; ++i) {
        s.tick(s.now + 100);
        s.shortPress(2);
        assert(a.pending);
        a.saved(true);
    }
    s.shortPress(1); // Stop immediately after a split without duplicating it.
    assert(!a.running && !a.pending && a.records == 14 && a.kept == 12);
    s.shortPress(0);
    assert(s.page == Page::LapLog && !a.first);
    for (int i = 0; i < a.kept; ++i) {
        assert(a.recent[i].lap == unsigned(14 - i) && a.recent[i].source == 'b');
    }
    s.shortPress(2);
    assert(a.first == 4);
    s.shortPress(2);
    s.shortPress(2);
    assert(a.first == 8);
    s.shortPress(0);
    assert(a.first == 4);
    s.shortPress(1);
    assert(s.page == Page::Activity);
    s.shortPress(0);
    assert(a.first == 0);
    s.tap(20, 20);
    assert(s.page == Page::Activity);
}

int main() {
    navigation();
    timestamps();
    turns();
    failedSave();
    history();
}
