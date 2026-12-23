#include "gestures.hpp"
#include <cassert>
#include <cstring>

using kit::ClockFace;
using kit::Page;
using kit::State;

static void entryAndWake() {
    State s;
    s.updateIdle(120000);
    assert(!s.idleActive && s.visiblePage() == Page::Home); // Clock unset.
    s.setClock(2026, 1, 1, 12, 0, 0);
    s.face = ClockFace::VFD;
    for (auto page : {Page::Home, Page::Chart, Page::Settings, Page::Dice}) {
        s.page = page;
        s.market.cursor = 3;
        s.updateIdle(59999);
        assert(!s.idleActive && s.visiblePage() == page);
        s.updateIdle(60000);
        assert(s.idleActive && s.visiblePage() == Page::Clock && s.page == page);
        assert(s.tubeDigits() == 6);
        s.touchDown(20, 20);
        assert(!s.idleActive);
        s.touchUp();
        s.updateIdle(0);
        assert(!s.idleActive && s.visiblePage() == page && s.page == page);
        assert(s.market.cursor == 3 && s.face == ClockFace::VFD);
    }
    s.page = Page::Clock;
    s.updateIdle(60000);
    assert(!s.idleActive && s.visiblePage() == Page::Clock);
    s.tap(160, 120);
    assert(s.face == ClockFace::Analog);
}

static void activeInput() {
    State s;
    s.setClock(2026, 1, 1, 12, 0, 0);
    s.page = Page::Focus;
    s.touchDown(160, 107);
    s.updateIdle(60000);
    assert(s.drag.active && !s.idleActive);
    s.touchUp();
    s.page = Page::Watch;
    s.updatePads(2);
    s.updateIdle(60000);
    assert(!s.idleActive);
    s.updatePads(0, true);
    s.updateIdle(60000);
    assert(s.idleActive);
    s.updatePads(2);
    assert(!s.idleActive);
    s.tick(900);
    s.updatePads(2);
    s.updatePads(0);
    assert(s.page == Page::Watch && !s.watch.running);
    s.updatePads(2);
    s.updatePads(0);
    assert(s.watch.running);
}

static void backgroundTimers() {
    State s;
    s.setClock(2026, 1, 1, 23, 59, 59);
    s.page = Page::Focus;
    s.updateIdle(60000);
    s.orient(1);
    assert(s.idleActive && s.portrait() && !s.focus.running);
    s.tap(120, 292);
    assert(!s.idleActive && s.page == Page::Focus && !s.focus.running);
    s.focus.left = 2000;
    s.focus.running = s.watch.running = true;
    s.updateIdle(60000);
    s.orient(0);
    s.tick(1000);
    assert(s.idleActive && s.focus.running && s.focus.left == 1000);
    assert(s.watch.elapsed == 1000 && s.clock.day == 2 && s.clock.second == 0);
    s.tick(2000);
    s.updateIdle(62000);
    assert(s.focus.alert && !s.idleActive && s.visiblePage() == Page::Focus);
}

static void privacyAndBrightness() {
    for (int delay : {0, 30, 120}) {
        State s;
        s.setClock(2026, 1, 1, 12, 0, 0);
        s.prefs.dimSeconds = delay;
        s.page = Page::Network;
        s.wifi.mode = kit::WifiSetup::Mode::Password;
        s.tap(16, 91);
        s.tap(280, 54);
        assert(s.wifi.show);
        s.updateIdle(60000);
        const auto light = s.screenLight(60000);
        assert(s.idleActive && !light.dimmed && !s.wifi.show);
        assert(light.percent == (delay == 30 ? s.prefs.brightness * 85 / 100 : s.prefs.brightness));
        s.tap(48, 91);
        assert(!s.idleActive && s.page == Page::Network && !s.wifi.show);
        assert(s.wifi.mode == kit::WifiSetup::Mode::Password && !std::strcmp(s.wifi.draft.password, "q"));
    }
}

static void preferences() {
    State s;
    s.setClock(2026, 1, 1, 12, 0, 0);
    s.page=Page::Settings;
    // Legacy settings carry zero in the new field.
    const auto legacy=(80u<<16)|300u;
    s.prefs=kit::UserPrefs::unpack(legacy);
    assert(s.prefs.idleSeconds==60 && s.prefs.packed()==legacy);
    assert(!s.prefs.idlePhotos && s.prefs.cornerClock);
    s.tap(290,141);
    assert(s.page==Page::IdleSettings);
    for (int delay : {120,300,0,30,60}) {
        s.tap(296,114);
        s.prefs=kit::UserPrefs::unpack(s.prefs.packed());
        assert(s.prefs.idleSeconds==delay && s.prefs.dimSeconds==300 && s.prefs.brightness==80);
        const uint32_t timeout=delay*1000u;
        s.updateIdle(timeout-1);
        assert(!s.idleActive);
        s.updateIdle(timeout);
        assert(s.idleActive==(delay!=0));
        if (s.idleActive) s.touchDown(296,141);
        assert(!s.idleActive && s.prefs.idleSeconds==delay);
    }
    s.tap(171,114);
    assert(s.prefs.idleSeconds==30);
    s.tap(171,114);
    assert(s.prefs.idleSeconds==0);
    s.tap(290,66);
    s.tap(290,162);
    s.prefs=kit::UserPrefs::unpack(s.prefs.packed());
    assert(s.prefs.idlePhotos && !s.prefs.cornerClock && s.prefs.idleSeconds==0);
    s.updatePads(1);
    s.updatePads(0);
    assert(s.visiblePage()==Page::Clock && s.idleActive); // No card, manual preview.
    s.touchDown(20,20);
    assert(s.page==Page::IdleSettings && !s.idleActive);
    s.tap(250,210);
    assert(s.page==Page::Settings);
}

static void photoIdle() {
    State s;
    s.setClock(2026,1,1,23,59,56);
    s.face=ClockFace::Nixie;
    s.prefs.idlePhotos=true;
    s.prefs.dimSeconds=30;
    s.media.sd=true;
    s.media.photoCount=3;
    s.media.frame.interval=0;
    s.media.frame.look=kit::FramePrefs::NoisyCRT;
    s.page=Page::Focus;
    s.orient(1);
    s.focus.running=false;
    s.updateIdle(59999);
    assert(!s.idleActive);
    s.updateIdle(60000);
    assert(s.showingIdlePhotos && s.visiblePage()==Page::Photos && !s.portrait());
    assert(s.tubeDigits()==0 && !s.screenLight(60000).dimmed);
    s.tick(4999);
    assert(s.clock.day==2 && s.media.photoIndex==0);
    s.tick(5000);
    assert(s.media.photoIndex==1 && s.page==Page::Focus);
    s.orient(0);
    s.orient(1);
    assert(!s.focus.running && s.showingIdlePhotos);
    s.touchDown(270,215);
    s.touchUp();
    assert(s.portrait() && !s.idleActive && !s.showingIdlePhotos && !s.focus.running);
    s.page=Page::Chart;
    s.market.cursor=17;
    s.updateIdle(60000);
    s.updatePads(4);
    s.tick(6000);
    s.updatePads(4);
    s.updatePads(0);
    assert(!s.idleActive && s.page==Page::Chart && s.market.cursor==17);
    s.updateIdle(60000);
    s.media.sd=false;
    s.tick(7000);
    assert(s.idleActive && !s.showingIdlePhotos && s.tubeDigits()==4);
    s.tap(20,20);
    assert(s.page==Page::Chart);
    s.media.sd=true;
    s.focus.running=true;
    s.focus.left=50;
    s.updateIdle(60000);
    s.tick(7050);
    assert(s.focus.alert && !s.idleActive && !s.showingIdlePhotos);
}

static void idleLap() {
    State s;
    s.setClock(2026,1,1,12,0,0);
    s.prefs.idlePhotos=s.media.sd=true;
    s.media.photoCount=2;
    s.page=Page::Activity;
    kit::Gestures g;
    for (int i=0;i<25;++i) {
        s.tick(s.now+20);
        g.update(s,{s.now,-1,0,0,0},false);
    }
    s.shortPress(1);
    s.updateIdle(60000);
    assert(s.showingIdlePhotos && !s.rotation());
    int turns=0;
    for (int i=0;i<25;++i) {
        s.tick(s.now+20);
        if (g.update(s,{s.now,0,1,0,0},false)==kit::Gesture::Turn) ++turns;
    }
    assert(turns==1 && !s.idleActive && s.activity.pending && s.activity.laps==1);
}

int main() {
    preferences();
    entryAndWake();
    activeInput();
    backgroundTimers();
    privacyAndBrightness();
    photoIdle();
    idleLap();
}
