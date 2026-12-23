#include "kit.hpp"
#include <cassert>
#include <cstdint>

using kit::Page;
using kit::State;
using kit::FramePrefs;
using Command = kit::Media::Command;

static void tap(State& s, int x, int y) {
    s.touchDown(x, y);
    s.touchUp();
}

static void swipe(State& s, int from, int to, int y) {
    s.touchDown(from, y);
    s.touchMove(to, y);
    s.touchUp();
}

static void pad(State& s, uint8_t mask) {
    s.updatePads(mask);
    s.updatePads(0);
}

static void consume(State& s, Command expected) {
    assert(s.media.command == expected);
    s.media.command = Command::None;
}

static void launcher() {
    State s;
    s.media.sd = true;
    s.focus.running = true;
    tap(s, 205, 20); // MORE retains its own hit area during a Pomodoro.
    assert(s.page == Page::Tools);
    pad(s, 1);
    assert(s.page == Page::Activity);
    tap(s, 20, 20);
    assert(s.page == Page::Tools);
    swipe(s, 160, 270, 205);
    assert(s.page == Page::Home);
    swipe(s, 160, 50, 205);
    assert(s.page == Page::Tools);
    s.touchDown(160, 205);
    s.touchMove(165, 100);
    s.touchUp();
    assert(s.page == Page::Tools);
    s.touchDown(160, 163);
    assert(s.page == Page::Tools);
    s.touchUp();
    assert(s.page == Page::Memo && !s.media.recording);
    consume(s, Command::None); // The opening touch overlaps Record on the next page.
    tap(s, 20, 20);
    pad(s, 2);
    assert(s.page == Page::Photos);
    tap(s, 20, 20);
    tap(s, 20, 20);
    assert(s.page == Page::Home);
    tap(s, 160, 190);
    assert(s.page == Page::Watch && !s.watch.running);
}

static void frame() {
    State s;
    auto& m = s.media;
    s.setClock(2026, 1, 1, 12, 0, 0);
    s.now = UINT32_MAX - 3000;
    s.page = Page::Tools;
    m.sd = true;
    m.photoCount = 3;
    tap(s, 160, 114);
    assert(s.page == Page::Photos && m.controls && m.slideShow);
    s.tick(s.now + 3999);
    assert(m.controls);
    s.tick(s.now + 1);
    assert(!m.controls);
    tap(s, 270, 210); // Reveal the hidden footer without advancing.
    assert(m.controls && m.photoIndex == 0);
    tap(s, 160, 110);
    assert(!m.controls);
    tap(s, 20, 20);
    assert(m.controls && s.page == Page::Photos);
    s.tick(s.now + 5999);
    assert(!m.controls && !m.photoIndex);
    s.tick(s.now + 1);
    assert(m.photoIndex == 1);
    pad(s, 2); // Pads work even when the overlay is hidden.
    assert(m.controls && !m.slideShow);
    s.tick(s.now + 60000);
    s.updateIdle(60000);
    const auto light = s.screenLight(60000);
    assert(!s.idleActive && !light.dimmed && light.percent == s.prefs.brightness);
    assert(m.photoIndex == 1 && !m.controls);
    pad(s, 1);
    assert(m.photoIndex == 0 && m.controls);
    tap(s, 50, 210);
    assert(m.photoIndex == 2);
    tap(s, 270, 210);
    assert(m.photoIndex == 0);
    swipe(s, 235, 85, 110);
    assert(m.photoIndex == 1);
    swipe(s, 85, 235, 110);
    assert(m.photoIndex == 0);
    tap(s, 160, 210);
    assert(m.slideShow);
    s.tick(s.now + 9000);
    pad(s, 4);
    assert(m.photoIndex == 1);
    s.tick(s.now + 9999);
    assert(m.photoIndex == 1);
    s.tick(s.now + 1);
    assert(m.photoIndex == 2);
}

static void framePersistence() {
    const FramePrefs defaults;
    assert(defaults.look == FramePrefs::Clean && defaults.interval == 1 && defaults.hide == 1);
    // Older settings default to the original ordering and full-screen portraits.
    const auto old=FramePrefs::unpack(0xf125);
    assert(!old.random && old.fill && old.look==FramePrefs::CRT && old.packed()==0xf125);
    for (uint16_t word : {0, 0xffff, 0xf200, 0xf103, 0xf114, 0xf11c})
        assert(FramePrefs::unpack(word).packed() == defaults.packed());

    constexpr uint32_t slides[] = {5000, 10000, 30000, 60000, 300000};
    constexpr uint32_t delays[] = {2000, 4000, 8000, 15000};
    for (auto look : {FramePrefs::Clean, FramePrefs::CRT, FramePrefs::NoisyCRT}) {
        for (uint8_t i = 0; i < 5; ++i) {
            for (uint8_t h = 0; h < 4; ++h) {
                const FramePrefs saved{look, i, h};
                kit::Media m;
                m.frame = FramePrefs::unpack(saved.packed());
                assert(m.frame.look == look && m.frame.interval == i && m.frame.hide == h);
                m.sd = true;
                m.photoCount = 2;
                constexpr uint32_t start = UINT32_MAX - 1000;
                m.open(true, start);
                m.frameTick(start + slides[i] - 1);
                assert(m.photoIndex == 0);
                m.frameTick(start + slides[i]);
                assert(m.photoIndex == 1);
                m.open(true, start);
                m.frameTick(start + delays[h] - 1);
                assert(m.controls);
                m.frameTick(start + delays[h]);
                assert(!m.controls);
            }
        }
    }
}

static void frameSettings() {
    State s;
    auto& m = s.media;
    s.page = Page::Tools;
    m.sd = true;
    m.photoCount = 2;
    pad(s, 2);
    s.tick(s.now + 4000);
    assert(!m.controls);
    tap(s, 290, 20); // The first tap on the hidden SET button only reveals it.
    assert(m.controls && s.page == Page::Photos);
    tap(s, 290, 20);
    assert(s.page == Page::FrameSettings);
    tap(s, 300, 66);
    assert(m.frame.look == FramePrefs::CRT);
    tap(s, 300, 66);
    assert(m.frame.look == FramePrefs::NoisyCRT);
    tap(s, 300, 66);
    assert(m.frame.look == FramePrefs::Clean);
    tap(s, 160, 66);
    assert(m.frame.look == FramePrefs::NoisyCRT);
    tap(s, 160, 85);
    tap(s, 160, 85);
    assert(m.frame.interval == 4);
    tap(s, 300, 85);
    tap(s, 300, 114);
    assert(m.frame.interval == 0 && m.frame.hide == 2);
    tap(s, 300, 143);
    tap(s, 300, 172);
    assert(m.frame.random && !m.frame.fill);
    auto prefs=FramePrefs::unpack(m.frame.packed());
    assert(prefs.random && !prefs.fill && prefs.hide==2 && prefs.interval==0);
    const auto saved = m.frame.packed();
    s.tick(s.now + 20000);
    assert(m.photoIndex == 0); // Browsing settings suspends the slideshow.
    pad(s, 2);
    assert(s.page == Page::Photos && m.controls && m.slideShow);
    s.tick(s.now + 4999);
    assert(m.photoIndex == 0);
    s.tick(s.now + 1);
    assert(m.photoIndex == 1 && m.controls);
    s.tick(s.now + 2999);
    assert(m.controls);
    s.tick(s.now + 1);
    assert(!m.controls); // Automatic advances must not restart the hide timer.
    s.tick(s.now + 2000);
    assert(m.photoIndex == 0 && !m.controls);
    tap(s, 160, 210);
    assert(m.controls && m.slideShow);
    tap(s, 160, 210);
    assert(!m.slideShow);
    tap(s, 290, 20);
    tap(s, 20, 20);
    assert(s.page == Page::Photos && !m.slideShow && m.controls);
    tap(s, 20, 20);
    pad(s, 2);
    assert(s.page == Page::Photos && m.slideShow && m.frame.packed() == saved);
    consume(s, Command::None);
}

static void randomSlideshow() {
    for (int count : {1,2,3,17,1024}) {
        kit::Media m;
        m.sd=true;
        m.photoCount=count;
        m.frame.random=true;
        m.open(true,0);
        bool seen[1024]={};
        int prev=-1;
        for (int i=0;i<count;++i) {
            assert(m.photoIndex>=0 && m.photoIndex<count && !seen[m.photoIndex]);
            seen[m.photoIndex]=true;
            prev=m.photoIndex;
            m.frameTick(m.slideAt+10000);
        }
        assert(count==1 || prev!=m.photoIndex);
        m.stepPhoto(-1,0);
        assert(m.photoIndex==prev);
        m.frame.random=false;
        m.stepPhoto(1,0);
        assert(m.photoIndex==(prev+1)%count);
    }
}

static void missingCard() {
    State s;
    s.setClock(2026, 1, 1, 12, 0, 0);
    s.page = Page::Tools;
    pad(s, 2);
    consume(s, Command::Mount);
    tap(s, 160, 210);
    consume(s, Command::Mount);
    s.media.sd = true; // Mounted but empty.
    pad(s, 2);
    consume(s, Command::Mount);
    State preview=s;
    pad(preview, 4);
    assert(preview.media.demo && preview.media.slides()==3 && !preview.media.photoCount);
    preview.tick(preview.now+10000);
    assert(preview.media.photoIndex==1 && !preview.media.controls && preview.presenting());
    tap(preview,290,20);
    tap(preview,290,20);
    assert(preview.page==Page::FrameSettings && preview.media.demo);
    s.updateIdle(60000);
    assert(s.idleActive);
    tap(s, 160, 210);
    consume(s, Command::None);
    s.media.sd = false;
    s.media.controls = false;
    s.media.photoCount = 1; // Removed with an active slide.
    assert(!s.presenting());
    tap(s, 160, 210);
    consume(s, Command::Mount);
    s.media.controls = false;
    tap(s, 20, 20);
    assert(s.page == Page::Tools);
    pad(s, 4);
    assert(s.page == Page::Memo);
    consume(s, Command::Mount);
    pad(s, 2);
    consume(s, Command::Mount);
    assert(!s.media.audio());
}

static void voiceMemo() {
    State s;
    auto& m = s.media;
    s.setClock(2026, 1, 1, 12, 0, 0);
    s.page = Page::Tools;
    m.sd = true;
    pad(s, 4);
    assert(s.page == Page::Memo && !m.audio());
    pad(s, 1);
    pad(s, 4);
    consume(s, Command::None);
    s.updateIdle(60000);
    assert(s.idleActive);
    tap(s, 160, 210);
    assert(!s.idleActive);
    s.updatePads(2, true);
    s.updatePads(0);
    consume(s, Command::None);
    m.memoCount = 3;
    tap(s, 30, 105);
    assert(m.memoIndex == 2);
    consume(s, Command::Select);
    pad(s, 4);
    assert(m.memoIndex == 0);
    consume(s, Command::Select);
    pad(s, 1);
    consume(s, Command::Play);
    m.playing = true;
    s.updateIdle(60000);
    assert(!s.idleActive && !s.screenLight(60000).dimmed);
    tap(s, 50, 210);
    consume(s, Command::Stop);
    m.playing = false;
    tap(s, 160, 210);
    consume(s, Command::Record);
    m.recording = true;
    s.updateIdle(60000);
    assert(!s.idleActive && !s.screenLight(60000).dimmed);
    pad(s, 1);
    pad(s, 4);
    tap(s, 290, 105);
    s.move(-1);
    assert(m.memoIndex == 0);
    consume(s, Command::None);
    pad(s, 2);
    consume(s, Command::Save);
    m.recording = m.sd = false; // Card removed during the recording.
    m.unsaved = true;
    tap(s, 50, 210);
    s.move(1);
    consume(s, Command::None);
    tap(s, 160, 210);
    consume(s, Command::Save);
    assert(m.unsaved && !m.recording);
}

int main() {
    launcher();
    frame();
    framePersistence();
    frameSettings();
    randomSlideshow();
    missingCard();
    voiceMemo();
}
