#include "gestures.hpp"
#include <cassert>
#include <cstdint>
#include <cstring>

using kit::KnockMode;
using kit::Page;

struct Trace {
    kit::State s;
    kit::Gestures gestures;
    int knocks = 0;
    bool touching = false;

    explicit Trace(KnockMode mode = KnockMode::Normal, uint32_t start = 0) {
        s.now = start;
        s.page = Page::Activity;
        s.setClock(2026, 1, 1, 12, 0, 0);
        s.prefs.knock = mode;
        s.shortPress(1);
        assert(s.activity.running);
    }

    void hold(int ms, float z = 1, float x = 0, float speed = 0) {
        for (int i = 0; i < ms; i += 5) {
            s.tick(s.now + 5);
            if (gestures.update(s, {s.now, x, 0, z, speed}, touching) == kit::Gesture::Knock)
                ++knocks;
        }
    }

    void impact(float peak = 0.12f) {
        hold(10, 1 + peak);
        hold(5, 1 - peak * (0.05f / 0.12f));
    }

    void pair(int spacing = 250, float peak = 0.12f) {
        hold(750);
        impact(peak);
        hold(spacing - 15);
        impact(peak);
    }

    void rejected() {
        hold(1000);
        assert(!knocks && !s.activity.pending && !s.activity.laps);
    }
};

static void accepted(KnockMode mode, float peak, uint32_t start = 0, bool idle = false) {
    Trace t(mode, start);
    auto& s = t.s;
    if (idle) {
        s.updateIdle(60000);
        assert(s.visiblePage() == Page::Clock);
    }
    t.pair(250, peak);
    assert(!t.knocks && !s.activity.pending);
    t.hold(100);
    assert(t.knocks == 1 && s.activity.pending && s.activity.laps == 1);
    assert(s.activity.running && s.visiblePage() == Page::Activity);
    assert(std::strstr(s.activity.row, ",knock,0"));
    s.activity.saved(true);
    t.hold(2000);
    assert(t.knocks == 1 && !s.activity.pending && s.activity.records == 1);
}

static void timingAndMotion() {
    Trace single;
    single.hold(750);
    single.impact();
    single.rejected();
    for (int spacing : {50, 650}) {
        Trace t;
        t.pair(spacing);
        t.rejected();
    }
    Trace tilt;
    tilt.hold(750);
    tilt.hold(750, 0.866f, 0.5f);
    for (int i = 0; i < 2; ++i) {
        tilt.hold(10, 0.986f, 0.5f);
        tilt.hold(240, 0.866f, 0.5f);
    }
    tilt.rejected();
    Trace shake;
    shake.hold(750);
    for (int i = 0; i < 20; ++i) shake.hold(50, i % 2 ? 1.2f : 0.8f);
    shake.rejected();
}

static void suppressed() {
    Trace off(KnockMode::Off);
    off.pair();
    off.rejected();
    Trace faint;
    faint.pair(250, 0.026f);
    faint.rejected();
    Trace touched;
    touched.hold(750);
    touched.impact();
    touched.hold(235);
    touched.touching = true;
    touched.impact();
    touched.touching = false;
    touched.rejected();
    for (Page page : {Page::Home, Page::Watch, Page::Clock, Page::LapLog}) {
        Trace other;
        other.s.page = page;
        other.pair();
        other.rejected();
    }
    Trace stopped;
    stopped.s.shortPress(1);
    assert(!stopped.s.activity.running);
    stopped.pair();
    stopped.rejected();
}

int main() {
    kit::State settings;
    settings.page=Page::Motion;
    auto old=settings.prefs.packed();
    for (auto value : {KnockMode::Sensitive,KnockMode::Firm,KnockMode::Off,KnockMode::Normal}) {
        settings.tap(250,217);
        auto p=kit::UserPrefs::unpack(settings.prefs.packed());
        assert(p.knock==value && p.dimSeconds==60 && p.idleSeconds==60);
    }
    assert(settings.prefs.packed()==old);
    accepted(KnockMode::Firm, 0.12f);
    accepted(KnockMode::Normal, 0.12f);
    accepted(KnockMode::Normal, 0.12f, UINT32_MAX - 875u, true);
    accepted(KnockMode::Sensitive, 0.026f);
    timingAndMotion();
    suppressed();
}
