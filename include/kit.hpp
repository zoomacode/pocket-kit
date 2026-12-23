#pragma once

#include "basket.hpp"
#include "slope.hpp"
#include "wifi_setup.hpp"
#include "clock_effect.hpp"
#include "activity.hpp"
#include "knock.hpp"
#include "media.hpp"
#include "video.hpp"
#include <algorithm>
#include <array>
#include <iterator>

namespace kit {

enum class Page { Home, Focus, Markets, Clock, Level, Watch, Dice, Chart, Compare, Value, Settings, Network, Motion, Buttons, Activity, LapLog, Tools, Photos, Memo, FrameSettings, IdleSettings, Videos, Player };

enum class Skin : uint8_t { Terminal, Amber, Neon, Count };
enum class TurnMode : uint8_t { Focus, Display, Off };
// Persisted by index. Append faces so upgrades keep the user's selection.
enum class ClockFace : uint8_t { Analog, Digital, Orbit, Flip, Field, Nixie, VFD, Count };
inline constexpr const char* faceNames[]={"Analog","Digital","Orbit","Flip","Field","Nixie","VFD"};
static_assert(sizeof(faceNames)/sizeof(*faceNames)==int(ClockFace::Count));

struct Shortcuts {
    // Persist indices in this list, independent of internal page numbers.
    struct Target { Page page; const char* name; };
    static constexpr Target targets[]={
        {Page::Home,"Home"}, {Page::Focus,"Focus"}, {Page::Markets,"Markets"},
        {Page::Clock,"Clock"}, {Page::Level,"Level"}, {Page::Watch,"Stopwatch"},
        {Page::Dice,"Dice"}, {Page::Settings,"Settings"}, {Page::Activity,"Activity"}
    };
    std::array<uint8_t,3> slots{0,1,2};
    const Target& operator[](int i) const { return targets[slots[i]]; }
    void cycle(int index, int direction) {
        const int n=std::size(targets);
        slots[index]=(slots[index]+n+direction)%n;
    }
    uint16_t packed() const {
        return 0xa000u | (slots[2]<<8) | (slots[1]<<4) | slots[0];
    }
    static Shortcuts unpack(uint16_t value) {
        if ((value>>12)!=0xa) return {};
        Shortcuts result;
        for (int i=0;i<3;++i) {
            auto slot=(value>>(4*i))&15u;
            if (slot>=std::size(targets)) return {};
            result.slots[i]=slot;
        }
        return result;
    }
};

struct PadPress {
    static constexpr uint32_t holdMs=650;
    uint32_t started=0;
    uint8_t mask=0;
    Page source=Page::Home;
    bool alert=false, consumed=false;
    int index() const { return mask==1 ? 0 : mask==2 ? 1 : mask==4 ? 2 : -1; }
    bool pending() const { return mask && !consumed; }
};

struct Feedback {
    uint8_t strength=0;
    uint32_t remaining=0;
    int pending=0;
    bool scrolling=false;

    void startStep() {
        --pending;
        scrolling=true;
        strength=145;
        remaining=22;
    }
    void steps(int count) {
        if (!count) return;
        // Allow a full sweep in each direction without building an
        // unbounded backlog if the finger keeps scrubbing rapidly.
        pending=std::min(22,pending+count);
        if (!remaining) startStep();
    }
    void advance(uint32_t elapsed) {
        if (!remaining) return;
        if (elapsed<remaining) { remaining-=elapsed; return; }
        // Always give the motor a real off interval, even after a slow frame.
        if (strength && (scrolling || pending)) {
            strength=0;
            scrolling=true;
            remaining=34;
        } else if (pending) startStep();
        else *this=Feedback{};
    }
};

struct TimeDrag {
    bool active=false;
    int x=0, y=0, turns=0;
};

struct UserPrefs {
    Skin skin = Skin::Terminal;
    int brightness = 60, dimSeconds = 60;
    bool vibration = true;
    TurnMode turn = TurnMode::Focus;
    bool shakeBack = true, flick = true, tiltNav = true;
    int idleSeconds = 60;
    KnockMode knock = KnockMode::Normal;
    bool idlePhotos=false, cornerClock=true;

    static constexpr std::array<int,5> levels{20,40,60,80,100}, delays{30,60,120,300,0};
    // The old preference record left bits 13..15 clear. Index zero keeps
    // existing brightness, auto-dim, gesture and theme settings intact.
    static constexpr std::array<int,5> idleDelays{60,120,300,0,30};
    bool isTerminal() const { return skin!=Skin::Neon; }
    const char* themeName() const {
        constexpr const char* names[]={"Terminal","Amber","Neon"};
        return names[int(skin)];
    }
    void nextTheme() { skin=Skin((int(skin)+1)%int(Skin::Count)); }

    static int step(const std::array<int,5>& options, int current, bool backward) {
        auto i = std::find(options.begin(),options.end(),current) - options.begin();
        return options[(i + (backward ? options.size()-1 : 1)) % options.size()];
    }
    void stepBrightness(bool backward) { brightness = step(levels,brightness,backward); }
    void stepDim(bool backward) { dimSeconds = step(delays,dimSeconds,backward); }
    void stepIdle(bool backward) { idleSeconds = step(idleDelays,idleSeconds,backward); }
    bool shouldDim(uint32_t elapsed) const {
        return dimSeconds && elapsed >= dimSeconds * 1000u;
    }

    // Old preferences have zero in bits 27-28, selecting the default gesture.
    uint32_t packed() const {
        auto idle=std::find(idleDelays.begin(),idleDelays.end(),idleSeconds)-idleDelays.begin();
        return (uint32_t(!tiltNav)<<31) | (uint32_t(!flick)<<30) | (uint32_t(!shakeBack)<<29) |
               (uint32_t(turn)<<27) | (uint32_t(skin)<<25) | (uint32_t(vibration)<<24) |
               (uint32_t(brightness)<<16) | (uint32_t(idle)<<13) | (uint32_t(!cornerClock)<<12) |
               (uint32_t(idlePhotos)<<11) | (uint32_t(knock)<<9) | uint32_t(dimSeconds);
    }
    static UserPrefs unpack(uint32_t value) {
        int level = (value>>16) & 255, seconds = value & 511;
        unsigned skin=(value>>25)&3, mode=(value>>27)&3, idle=(value>>13)&7;
        if (skin>=unsigned(Skin::Count) || mode>unsigned(TurnMode::Off) ||
            std::find(levels.begin(),levels.end(),level)==levels.end() ||
            std::find(delays.begin(),delays.end(),seconds)==delays.end()) return {};
        return {Skin(skin), level, seconds, bool(value & (1u<<24)), TurnMode(mode),
                !(value & (1u<<29)), !(value & (1u<<30)), !(value & (1u<<31)),
                idle<idleDelays.size() ? idleDelays[idle] : 60, KnockMode((value>>9)&3),
                bool(value&(1u<<11)), !(value&(1u<<12))};
    }
};

struct Pomodoro {
    int minutes = 25, completed = 0;
    bool rest = false, running = false, alert = false;
    uint32_t left = 25 * 60000;
    int length() const { return rest ? (completed && completed % 4 == 0 ? 15 : 5) : minutes; }
    bool editable() const { return !rest && !running && !alert && left==unsigned(minutes)*60000; }
    void reset() { running = alert = false; left = length() * 60000; }
    void change(int by) {
        if (!editable()) return;
        minutes = std::clamp(minutes + by, 5, 60);
        reset();
    }
    void next(bool done) {
        if (done && !rest) ++completed;
        rest = !rest;
        reset();
        alert = done;
    }
    void advance(uint32_t ms) {
        if (!running) return;
        if (ms >= left) next(true);
        else left -= ms;
    }
};

struct Stopwatch {
    bool running = false;
    uint32_t elapsed = 0, lastLap = 0, lap = 0, laps = 0;
    void advance(uint32_t ms) {
        if (running) {
            elapsed += std::min(ms, 86400000u - elapsed);
            if (elapsed >= 86400000u) running = false;
        }
    }
    void splitLap() {
        if (!running) return;
        lap = elapsed - lastLap;
        lastLap = elapsed;
        ++laps;
    }
    void toggle() {
        if (elapsed<86400000u) running=!running;
    }
};

struct State {
    Page page = Page::Home;
    bool idleActive=false, showingIdlePhotos=false;
    Clock clock;
    Markets market;
    Pomodoro focus;
    Stopwatch watch;
    Activity activity;
    Media media;
    Video video;
    bool activityFromTools=false;
    Slope slope;
    UserPrefs prefs;
    Shortcuts shortcuts;
    PadPress pad;
    Feedback feedback;
    TimeDrag drag, slide;
    bool networkConfigured = false, networkConnected = false;
    char networkName[33]{};
    WifiSetup wifi;
    ClockFace face=ClockFace::Analog;
    DigitFlicker flicker;
    uint32_t now = 0;
    int battery = -1;
    float x = 0, y = 0, zeroX = 0, zeroY = 0;
    bool imu = true, twoDice = true, relative = false;
    int die1 = 5, die2 = 3;
    uint32_t rollLeft = 0;
    uint32_t rng = 0x15c13a27;
    int turns = 0;

    // Keep the actual page live underneath. Network replies, timers and
    // partial input still belong to the app that was on screen.
    Page visiblePage() const {
        return !idleActive ? page : showingIdlePhotos ? Page::Photos : Page::Clock;
    }
    bool listeningForKnock() const {
        return imu && page==Page::Activity && activity.running && !focus.alert &&
               prefs.knock!=KnockMode::Off && !pad.mask && !slide.active;
    }
    bool knockLap() {
        if (!listeningForKnock() || !activity.finish(Activity::Trigger::Knock,clock,now,turns))
            return false;
        wakeIdle();
        pulse();
        return true;
    }
    bool presenting() const {
        return page==Page::Player || (page==Page::Photos && media.hasPhotos() && !media.photoError()) ||
               (page==Page::Memo && media.audio());
    }
    void updateIdle(uint32_t elapsed, bool preview=false) {
        if (idleActive || (!preview && (!prefs.idleSeconds || elapsed<uint32_t(prefs.idleSeconds)*1000)) ||
            focus.alert || presenting() || drag.active || slide.active || (pad.mask && !preview)) return;
        const bool photos=prefs.idlePhotos && media.sd && media.photoCount>0 && page!=Page::Photos;
        if (!photos && (page==Page::Clock || !clock.valid())) return;
        wifi.show=false;
        idleActive=true;
        showingIdlePhotos=photos;
        if (photos) {
            media.slideAt=now;
            media.photo=nullptr;
            if (media.frame.random && media.slides()>1 && !media.shuffled)
                media.photoIndex=media.nextRandom()%media.slides();
        }
        flicker.advance(0,tubeDigits());
    }
    bool wakeIdle() {
        if (!idleActive) return false;
        idleActive=showingIdlePhotos=false;
        flicker.advance(0,tubeDigits());
        return true;
    }

    // Always track the physical orientation, including on fixed-layout pages.
    // Opening Focus in portrait is not itself a gesture.
    int rotation() const {
        if (!imu || prefs.turn==TurnMode::Off) return 0;
        const Page shown=visiblePage();
        return focus.alert || shown==Page::Focus || shown==Page::Clock ||
               shown==Page::Watch || shown==Page::Activity ? turns : 0;
    }
    bool portrait() const { return (rotation() & 1)!=0; }
    struct Light { int percent; bool dimmed; };
    Light screenLight(uint32_t elapsed) const {
        if (highlightMatch()) return {100,false};
        if (presenting() || !prefs.shouldDim(elapsed)) return {prefs.brightness,false};
        // A desk clock stays readable and accepts the very first tap.
        if ((idleActive || page==Page::Clock) && !focus.alert) return {prefs.brightness*85/100,false};
        return {10,true};
    }
    int tubeDigits() const {
        if (visiblePage()!=Page::Clock || focus.alert || !clock.valid()) return 0;
        return face==ClockFace::VFD ? 6 : face==ClockFace::Nixie ? 4 : 0;
    }
    void changeFace(int step) {
        const int count=int(ClockFace::Count);
        face=ClockFace((int(face)+count+step)%count);
        flicker.advance(0,tubeDigits());
    }
    void wifiResult(const WifiResult& result) {
        using Code=WifiResult::Code;
        using Mode=WifiSetup::Mode;
        if (page!=Page::Network) return;
        if (wifi.mode==Mode::Scanning && (result.code==Code::Scanned || result.code==Code::ScanFailed)) {
            wifi.command=WifiCommand::None;
            if (result.code==Code::Scanned && result.count) {
                wifi.list=result;
                wifi.mode=Mode::List;
            } else {
                wifi.mode=Mode::Info;
                wifi.message=result.code==Code::Scanned ? "No networks found" : "Scan failed. Try again";
            }
        } else if (wifi.mode==Mode::Joining && result.code==Code::Joined) {
            strcpy(networkName,wifi.draft.ssid);
            networkConfigured=networkConnected=true;
            wifi=WifiSetup{};
            wifi.message="Connected and saved";
        } else if (wifi.mode==Mode::Joining && (result.code==Code::JoinFailed || result.code==Code::SaveFailed)) {
            wifi.command=WifiCommand::None;
            wifi.show=false;
            wifi.mode=Mode::Password;
            wifi.message=result.code==Code::JoinFailed ? "Could not join" : "Could not save";
        } else if (wifi.mode==Mode::Forgetting && (result.code==Code::Forgotten || result.code==Code::ForgetFailed)) {
            wifi=WifiSetup{};
            if (result.code==Code::Forgotten) {
                networkConfigured=networkConnected=false;
                networkName[0]=0;
                wifi.message="Network forgotten";
            } else wifi.message="Could not forget network";
        }
    }
    void orient(int quarters) {
        int next=(quarters%4+4)%4;
        if (next!=turns && prefs.turn!=TurnMode::Off) touchUp(true);
        // A stable quarter-turn splits the active interval, including when
        // the idle screen covers Activity. A half-turn or a flat rest doesn't.
        if (((turns^next)&1) && imu && prefs.turn!=TurnMode::Off &&
            page==Page::Activity && !focus.alert && activity.running &&
            activity.finish(Activity::Trigger::Turn,clock,now,next)) {
            wakeIdle();
            pulse();
        }
        if (((turns^next)&1) && imu && visiblePage()==Page::Focus && !focus.alert &&
            prefs.turn==TurnMode::Focus) {
            focus.running=(next&1)!=0;
        }
        turns=next;
    }

    void setClock(int yr, int mo, int day, int h, int m, int sec) {
        Clock t{yr, mo, day, h, m, sec};
        if (t.valid()) clock = t;
    }
    bool ingest(const char* line) { return market.ingest(line, clock, now); }
    void tilt(float a, float b) { x = a; y = b; }
    bool matching() const { return visiblePage()==Page::Level && slope.locked() && !focus.alert; }
    bool uprightLevel() const { return slope.valid && fabsf(slope.live.z)<.58f; }
    bool highlightMatch() const {
        return matching() && slope.matched && now-slope.matchedAt<1400u;
    }
    int die() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return int(rng % 6 + 1);
    }
    void roll() {
        if (rollLeft) return;
        rng ^= now;
        if (!rng) rng = 1;
        rollLeft = 540;
    }
    void tick(uint32_t ms) {
        uint32_t dt = ms - now; // Subtraction also works over the millis() wrap.
        now = ms;
        if (!prefs.vibration || (feedback.scrolling && (page!=Page::Focus || !focus.editable())))
            feedback={};
        else feedback.advance(dt);
        slope.expire(now);
        focus.advance(dt);
        if (focus.alert) { wakeIdle(); touchUp(true); }
        else if (page==Page::Player) video.tick(now);
        if (showingIdlePhotos) {
            if (!media.hasPhotos()) showingIdlePhotos=false;
            else if (media.slides()>1 && now-media.slideAt>=media.frame.slides[media.frame.interval]*1000u)
                media.stepPhoto(1,now,true);
        } else if (page==Page::Photos && !idleActive) media.frameTick(now);
        if (focus.alert && page==Page::Network && wifi.mode!=WifiSetup::Mode::Info) wifi.leave();
        watch.advance(dt);
        clock.advance(dt);
        activity.advance(dt,clock,now,turns);
        flicker.advance(dt,tubeDigits());
        if (rollLeft) {
            auto previous = rollLeft;
            rollLeft -= std::min(rollLeft, dt);
            if (!rollLeft || previous / 60 != rollLeft / 60) {
                die1 = die();
                die2 = die();
            }
        }
    }
    void enterMarkets() {
        page=market.holdingCount ? Page::Compare : Page::Markets;
        market.valueCursor=-1;
        market.chartFromGroup=false;
    }
    void back() {
        if (page==Page::Player) {
            video.up(now,true);
            video.playing=false;
            video.selected=-1;
            video.pixels=nullptr;
            video.error=nullptr;
            page=Page::Videos;
            return;
        }
        if (page==Page::Videos) {
            if (video.folder>=0) { video.folder=-1; video.first=0; }
            else page=Page::Tools;
            return;
        }
        if (page==Page::IdleSettings) { page=Page::Settings; return; }
        if (page==Page::FrameSettings) {
            page=Page::Photos;
            media.controlsAt=media.slideAt=now;
            media.controls=true;
            return;
        }
        if (page==Page::LapLog) { page=Page::Activity; return; }
        if (page==Page::Photos || page==Page::Memo || (page==Page::Activity && activityFromTools)) {
            page=Page::Tools;
            return;
        }
        if (matching()) { slope.unlock(); return; }
        if (page==Page::Network && !wifi.back()) return;
        if (page == Page::Chart) {
            market.first = (market.selected / rows) * rows;
            page = market.chartFromGroup ? Page::Compare : Page::Markets;
        } else if (page==Page::Value || (page==Page::Markets && market.holdingCount)) {
            enterMarkets();
        } else page = page==Page::Network || page==Page::Motion || page==Page::Buttons ? Page::Settings : Page::Home;
    }
    void openChart(int i) {
        if (i < 0 || i >= market.size) return;
        market.selected = i;
        market.cursor = -1;
        page = Page::Chart;
    }
    void shake() {
        if (idleActive || focus.alert || matching()) return;
        if (page==Page::Dice) roll();
        else if (prefs.shakeBack) back();
    }
    void move(int direction, bool desk=false) {
        if (idleActive || focus.alert || !(desk ? prefs.tiltNav : prefs.flick) || (direction!=1 && direction!=-1)) return;
        const bool right=direction>0;
        const int last=(market.size-1)/rows*rows;
        switch (page) {
        case Page::Home:
            if (right) enterMarkets();
            else page=Page::Focus;
            break;
        case Page::Focus: page=Page::Watch; break;
        case Page::Watch: activityFromTools=false; page=right ? Page::Activity : Page::Focus; break;
        case Page::Activity: page=Page::Watch; break;
        case Page::LapLog: break;
        case Page::Tools: page=Page::Home; break;
        case Page::Photos: media.stepPhoto(direction,now); break;
        case Page::Memo: media.chooseMemo(direction); break;
        case Page::Clock: changeFace(direction); break;
        case Page::Chart:
            if (market.size) openChart((market.selected+market.size+direction)%market.size);
            break;
        case Page::Compare:
            market.valueCursor=-1;
            if (right) page=Page::Value;
            else { page=Page::Markets; market.first=last; }
            break;
        case Page::Value:
            if (right) { page=Page::Markets; market.first=0; }
            else enterMarkets();
            break;
        case Page::Markets:
            if (right && market.first==last) {
                market.first=0;
                enterMarkets();
            } else if (!right && !market.first) {
                if (market.holdingCount) { page=Page::Value; market.valueCursor=-1; }
                else market.first=last;
            } else market.first+=direction*rows;
            break;
        default: break;
        }
    }
    void tap(int a, int b) {
        const bool tall=portrait();
        if (a<0 || a>=(tall ? 240 : 320) || b<0 || b>=(tall ? 320 : 240)) return;
        if (wakeIdle()) return;
        if (focus.alert) {
            focus.alert = false;
            page = Page::Focus;
            return;
        }
        if (page == Page::Home) {
            if (b < 40) {
                if (a >= 248) page = Page::Settings;
                else if (a>=176 && a<242) page=Page::Tools;
                else if (focus.running) page = Page::Focus;
                else page = Page::Clock;
                return;
            }
            constexpr Page apps[] = {Page::Focus, Page::Markets, Page::Clock,
                                     Page::Level, Page::Watch, Page::Dice};
            page = apps[(b >= 140 ? 3 : 0) + a * 3 / 320];
            if (page==Page::Markets) enterMarkets();
            return;
        }
        if (page==Page::Photos && media.hasPhotos() && !media.controls) { media.frameTap(a,b,now); return; }
        if (b < (page==Page::Settings || page==Page::Network ? 40 : 42) && a < 60) { back(); return; }
        switch (page) {
        case Page::Tools:
            if (b<40) break;
            if (b<90) { page=Page::Activity; activityFromTools=true; }
            else if (b<188) { page=b<139 ? Page::Photos : Page::Memo; media.open(page==Page::Photos,now); }
            else {
                page=Page::Videos;
                video.library();
                if (!media.sd) media.command=Media::Command::Mount;
            }
            break;
        case Page::Videos:
            if (video.browse(a,b,now)) page=Page::Player;
            if (video.scan && !media.sd) media.command=Media::Command::Mount;
            break;
        case Page::Memo: media.memoTap(a,b); break;
        case Page::Photos:
            if (b<40 && a>=242) page=Page::FrameSettings;
            else media.frameTap(a,b,now);
            break;
        case Page::FrameSettings:
            if (b>=186 && a>=98 && a<222) back();
            else if (b>=42 && b<186) {
                int row=(b-42)/29;
                media.frame.cycle(row,a>=137 && a<193 ? -1 : 1);
                if (row==3) media.shuffled=0;
                pulse();
            }
            break;
        case Page::Settings: {
            bool backward = a>=140 && a<200;
            if (b<40) break;
            switch ((b-40)/29) {
            case 0: prefs.nextTheme(); break;
            case 1: prefs.stepBrightness(backward); break;
            case 2: prefs.stepDim(backward); break;
            case 3: page=Page::IdleSettings; break;
            case 4: prefs.vibration = !prefs.vibration; break;
            default:
                if (b>=184) page=a<100 ? Page::Motion : a<220 ? Page::Buttons : Page::Network;
                break;
            }
            break;
        }
        case Page::IdleSettings:
            if (b<42) break;
            if (b<90) prefs.idlePhotos=!prefs.idlePhotos;
            else if (b<138) prefs.stepIdle(a>=137 && a<193);
            else if (b<186) {
                if (prefs.idlePhotos) prefs.cornerClock=!prefs.cornerClock;
                else changeFace(a>=137 && a<193 ? -1 : 1);
            } else if (a<160) updateIdle(0,true);
            else back();
            break;
        case Page::Buttons:
            if (b>=190) back();
            else if (b>=42 && b<186 && a>=104) shortcuts.cycle((b-42)/48,a<160 ? -1 : 1);
            break;
        case Page::Network:
            if (b>=186 && (wifi.busy() || (a<120 && !networkConfigured && wifi.mode==WifiSetup::Mode::Info)))
                back();
            else wifi.tap(a,b,networkConfigured);
            break;
        case Page::Motion:
            if (b<42) break;
            if (b<81) prefs.turn=TurnMode((int(prefs.turn)+1)%3);
            else if (b<120) prefs.shakeBack=!prefs.shakeBack;
            else if (b<159) prefs.flick=!prefs.flick;
            else if (b<198) prefs.tiltNav=!prefs.tiltNav;
            else prefs.knock=KnockMode((int(prefs.knock)+1)%4);
            break;
        case Page::Focus:
            if (b >= (tall ? 265 : 186)) {
                if (a < (tall ? 72 : 100)) focus.reset();
                else if (a >= (tall ? 168 : 220)) focus.next(false);
                else focus.running = !focus.running;
            } else if (tall ? b>=212 : b>64 && b<162) {
                if (a < (tall ? 60 : 68)) focus.change(-5);
                if (a >= (tall ? 180 : 253)) focus.change(5);
            }
            break;
        case Page::Compare:
        case Page::Value:
            if (b<43) {
                if (a>=222) page=page==Page::Compare ? Page::Value : Page::Markets;
                else if (a>=146) market.fiveDays=!market.fiveDays;
                market.valueCursor=-1;
            } else if (page==Page::Compare && b>=169) {
                int which=(b>=204 ? 3 : 0)+a*3/320;
                Basket group(market,now);
                if (group.ready() && which<group.size) {
                    market.chartFromGroup=true;
                    market.range=1;
                    openChart(group.ids[which]);
                }
            } else if (page==Page::Value && b>=85 && b<220) {
                Basket group(market,now);
                if (group.ready()) {
                    int idx=(std::clamp(a-14,0,292)*(group.count-1)+146)/292;
                    market.valueCursor=market.valueCursor==idx ? -1 : idx;
                }
            } else if (page==Page::Compare) page=Page::Value;
            break;
        case Page::Markets:
            market.chartFromGroup=false;
            if (b < 40) {
                if (a >= 218) market.cycle();
            } else openChart(market.first + (b - 40) / 40);
            break;
        case Page::Chart:
            if (b >= 191) {
                if (a < 70) openChart((market.selected + market.size - 1) % market.size);
                else if (a >= 250) openChart((market.selected + 1) % market.size);
                else { market.range = a >= 160; market.cursor = -1; }
            } else if (b > 75 && b <= 181) {
                int count = market.quotes[market.selected][market.range].count;
                if (count) {
                    int point = (std::clamp(a - 14, 0, 292) * (count - 1) + 146) / 292;
                    market.cursor = market.cursor == point ? -1 : point;
                }
            }
            break;
        case Page::Level:
            if (imu && b>=42 && b<184 && !slope.locked()) {
                slope.lock(uprightLevel() ? Slope::Mode::Edge : Slope::Mode::Back);
            } else if (imu && b>=184) {
                if (slope.locked()) {
                    if (a<160) slope.unlock();
                    else slope.compare();
                } else if (a<98) {
                    relative=!relative;
                    zeroX=relative ? x : 0;
                    zeroY=relative ? y : 0;
                } else slope.lock(a<208 ? Slope::Mode::Edge : Slope::Mode::Back);
            }
            break;
        case Page::Clock:
            if (b > 42) changeFace(1);
            break;
        case Page::Watch:
            if (b<42 && a>=(tall ? 134 : 210)) { page=Page::Activity; activityFromTools=false; break; }
            if (std::abs(a-(tall ? 120 : 160))<=104 && std::abs(b-(tall ? 103 : 96))<30) {
                watch.toggle();
            } else if (b >= (tall ? 265 : 180)) {
                if (a < (tall ? 72 : 98)) { if (!watch.running) watch = Stopwatch{}; }
                else if (a >= (tall ? 168 : 222)) watch.splitLap();
                else watch.toggle();
            }
            break;
        case Page::Activity:
            if (b<42 && a>=(tall ? 150 : 210)) page=Page::Watch;
            else if (b>=(tall ? 265 : 186)) {
                if (a<(tall ? 72 : 98)) {
                    activity.first=0;
                    page=Page::LapLog;
                } else if (a>=(tall ? 168 : 222)) {
                    if (activity.error) activity.retry();
                    else activity.finish(Activity::Trigger::Button,clock,now,turns);
                } else if (activity.running) activity.finish(Activity::Trigger::Stop,clock,now,turns);
                else activity.start(clock);
            }
            break;
        case Page::LapLog:
            if (b>=186) {
                if (a<98) activity.first=std::max(0,activity.first-4);
                else if (a<222) back();
                else if (activity.first+4<activity.kept) activity.first+=4;
            }
            break;
        case Page::Dice:
            if (b >= 186 && a < 130) twoDice = !twoDice;
            else if (b > 44) roll();
            break;
        default: break;
        }
    }
    void pulse(bool strong=false) {
        if (!prefs.vibration || focus.alert) return;
        feedback=strong ? Feedback{185,70} : Feedback{160,36};
    }
    uint8_t hapticLevel() const {
        return prefs.vibration && !focus.alert && feedback.remaining ? feedback.strength : 0;
    }
    void touchUp(bool cancel=false) {
        video.up(now,cancel || focus.alert || page!=Page::Player);
        drag.active=false;
        if (!slide.active) return;
        slide.active=false;
        if (!cancel && !focus.alert && (page==Page::Watch || page==Page::Tools || page==Page::Home || page==Page::Photos)) {
            bool before=watch.running;
            tap(slide.x,slide.y);
            if (before!=watch.running) pulse();
        }
    }
    void touchDown(int x, int y) {
        touchUp(true);
        const bool tall=portrait();
        if (x<0 || x>=(tall ? 240 : 320) || y<0 || y>=(tall ? 320 : 240)) return;
        if (wakeIdle()) return;
        if (page==Page::Player && !focus.alert) {
            if (video.controls(now) && y<40 && x<60) back();
            else if (video.controls(now) && y<40 && x>=225) {
                video.style=(video.style+1)%3;
                video.overlayAt=now;
            } else video.down(x,y,now);
            return;
        }
        // Defer the stopwatch's centre tap until release so a horizontal
        // swipe through its digits can't also start or stop the stopwatch.
        if (!focus.alert && y>=42 && (page==Page::Home || page==Page::Tools ||
            ((page==Page::Watch || page==Page::Activity || page==Page::Photos) && y<(tall ? 265 : 180)))) {
            slide={true,x,y,rotation()};
            return;
        }
        if (page==Page::Focus && focus.editable() &&
            std::abs(x-(tall ? 120 : 160))<=(tall ? 86 : 64) &&
            std::abs(y-(tall ? 133 : 107))<=(tall ? 40 : 32)) {
            drag={true,x,y,rotation()};
            return;
        }
        // Only a successful action on the measuring area gets a tick.
        const bool locked=slope.locked(), timing=watch.running, relativeBefore=relative;
        const bool checking=slope.comparing;
        const bool footer=y>=(tall ? 265 : 186) && (page==Page::Focus || page==Page::Watch ||
            page==Page::Activity || page==Page::LapLog ||
            page==Page::Chart || page==Page::Settings || page==Page::Buttons || page==Page::Dice);
        const bool level=page==Page::Level;
        const int minutes=focus.minutes;
        tap(x,y);
        if (footer || page==Page::Network || watch.running!=timing || focus.minutes!=minutes ||
            (level && (locked!=slope.locked() || relativeBefore!=relative || checking!=slope.comparing)))
            pulse();
    }
    void touchMove(int x, int y) {
        if (video.touching) { video.motion(x,y,now); return; }
        if (slide.active) {
            if (focus.alert || slide.turns!=rotation() || std::abs(y-slide.y)>46) {
                slide.active=false;
            } else if (std::abs(x-slide.x)>=60) {
                if (page==Page::Watch) { page=Page::Activity; activityFromTools=false; }
                else if (page==Page::Activity) page=Page::Watch;
                else if (page==Page::Home) page=Page::Tools;
                else if (page==Page::Tools) page=Page::Home;
                else if (page==Page::Photos) media.stepPhoto(x<slide.x ? 1 : -1,now);
                slide.active=false;
                pulse();
            }
            return;
        }
        if (!drag.active) return;
        if (page!=Page::Focus || !focus.editable() || rotation()!=drag.turns ||
            std::abs(x-drag.x)>64) {
            touchUp();
            return;
        }
        // Move the origin after each detent so a direction change works
        // immediately, including at the 5 and 60 minute limits.
        int steps=(drag.y-y)/12;
        if (steps) {
            const int before=focus.minutes;
            focus.change(steps*5);
            if (prefs.vibration) feedback.steps(std::abs(focus.minutes-before)/5);
            drag.y-=steps*12;
        }
    }
    void launchShortcut(int index) {
        if (focus.alert || index<0 || index>=3) return;
        if (page==Page::Network) wifi.leave();
        page=shortcuts[index].page;
        activityFromTools=false;
        if (page==Page::Markets) enterMarkets();
    }
    void shortPress(int index) {
        if (index<0 || index>=3) return;
        if (wakeIdle()) return;
        if (focus.alert) { tap(160,100); return; }
        // Share hit testing with the visible controls, including disabled
        // actions. A/B/C are the logical left/center/right in both layouts.
        int x=portrait() ? 40+index*80 : 54+index*106;
        int y=portrait() ? 291 : 211;
        switch (page) {
        case Page::Tools: tap(160,65+49*index); return;
        case Page::Player:
            if (index==1) video.toggle(now);
            else video.skip(index-1,now);
            return;
        case Page::Photos: media.frameTap(x,y,now,true); return;
        case Page::Chart:
            if (!market.size) return;
            if (index==1) x=market.range ? 110 : 210; // 1D / 1M toggle
            break;
        case Page::Compare:
            y=market.holdingCount>index+3 ? 220 : 186;
            break;
        case Page::Value:
            if (index==0) { back(); return; }
            x=index==1 ? 183 : 260;
            y=20;
            break;
        case Page::Markets:
            if (index==1) { back(); return; }
            if (index==2) market.cycle();
            else market.first=market.first>=rows ? market.first-rows : (market.size-1)/rows*rows;
            return;
        case Page::Clock:
            changeFace(index==0 ? -1 : 1);
            return;
        case Page::Network:
            if (wifi.mode==WifiSetup::Mode::ConfirmForget && index==1) return;
            break;
        case Page::Motion:
            if (index==0) back();
            return;
        default: break;
        }
        tap(x,y);
    }
    void updatePads(uint8_t mask, bool blocked=false) {
        if (mask && wakeIdle()) blocked=true;
        if (!pad.mask) {
            if (!mask) return;
            touchUp(true);
            pad={now,mask,page,focus.alert,false};
            if (!blocked && pad.index()>=0) pulse();
        }
        // A sliding contact can latch two pads. Consume the entire contact
        // on a chord, wake, or screen change, until all pads are released.
        if (blocked || pad.index()<0 || (mask && mask!=pad.mask) ||
            page!=pad.source || focus.alert!=pad.alert) pad.consumed=true;
        const bool held=now-pad.started>=PadPress::holdMs;
        if (pad.pending() && (held || !mask)) {
            pad.consumed=true;
            if (held) { pulse(true); launchShortcut(pad.index()); }
            else shortPress(pad.index());
        }
        if (!mask) pad=PadPress{};
    }
};
} // namespace kit
