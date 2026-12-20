#pragma once

#include "basket.hpp"
#include "slope.hpp"
#include <algorithm>
#include <array>
#include <iterator>

namespace kit {

enum class Page { Home, Focus, Markets, Clock, Level, Watch, Dice, Chart, Compare, Value, Settings, Network, Motion, Buttons };

enum class Skin : uint8_t { Terminal, Amber, Neon, Count };
enum class TurnMode : uint8_t { Focus, Display, Off };

struct Shortcuts {
    // Persist indices in this list, independent of internal page numbers.
    struct Target { Page page; const char* name; };
    static constexpr Target targets[]={
        {Page::Home,"Home"}, {Page::Focus,"Focus"}, {Page::Markets,"Markets"},
        {Page::Clock,"Clock"}, {Page::Level,"Level"}, {Page::Watch,"Stopwatch"},
        {Page::Dice,"Dice"}, {Page::Settings,"Settings"}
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

    static constexpr std::array<int,5> levels{20,40,60,80,100}, delays{30,60,120,300,0};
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
    bool shouldDim(uint32_t elapsed) const {
        return dimSeconds && elapsed >= dimSeconds * 1000u;
    }

    // Old preferences have zero in bits 27-28, selecting the default gesture.
    uint32_t packed() const {
        return (uint32_t(!tiltNav)<<31) | (uint32_t(!flick)<<30) | (uint32_t(!shakeBack)<<29) |
               (uint32_t(turn)<<27) | (uint32_t(skin)<<25) | (uint32_t(vibration)<<24) |
               (uint32_t(brightness)<<16) | uint32_t(dimSeconds);
    }
    static UserPrefs unpack(uint32_t value) {
        int level = (value>>16) & 255, seconds = value & 65535;
        unsigned skin=(value>>25)&3, mode=(value>>27)&3;
        if (skin>=unsigned(Skin::Count) || mode>unsigned(TurnMode::Off) ||
            std::find(levels.begin(),levels.end(),level)==levels.end() ||
            std::find(delays.begin(),delays.end(),seconds)==delays.end()) return {};
        return {Skin(skin), level, seconds, bool(value & (1u<<24)), TurnMode(mode),
                !(value & (1u<<29)), !(value & (1u<<30)), !(value & (1u<<31))};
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
    Clock clock;
    Markets market;
    Pomodoro focus;
    Stopwatch watch;
    Slope slope;
    UserPrefs prefs;
    Shortcuts shortcuts;
    PadPress pad;
    Feedback feedback;
    TimeDrag drag;
    bool networkConfigured = false, networkConnected = false;
    uint32_t now = 0;
    int battery = -1;
    float x = 0, y = 0, zeroX = 0, zeroY = 0;
    bool imu = true, analog = true, twoDice = true, relative = false;
    int die1 = 5, die2 = 3;
    uint32_t rollLeft = 0;
    uint32_t rng = 0x15c13a27;
    int turns = 0;

    // Always track the physical orientation, including on fixed-layout pages.
    // Opening Focus in portrait is not itself a gesture.
    int rotation() const {
        if (!imu || prefs.turn==TurnMode::Off) return 0;
        return focus.alert || page==Page::Focus || page==Page::Clock || page==Page::Watch ? turns : 0;
    }
    bool portrait() const { return (rotation() & 1)!=0; }
    void orient(int quarters) {
        int next=(quarters%4+4)%4;
        if (next!=turns && prefs.turn!=TurnMode::Off) touchUp();
        if (((turns^next)&1) && imu && page==Page::Focus && !focus.alert &&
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
    bool matching() const { return page==Page::Level && slope.locked() && !focus.alert; }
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
        watch.advance(dt);
        clock.advance(dt);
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
        if (matching()) { slope.unlock(); return; }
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
        if (focus.alert || matching()) return;
        if (page==Page::Dice) roll();
        else if (prefs.shakeBack) back();
    }
    void move(int direction, bool desk=false) {
        if (focus.alert || !(desk ? prefs.tiltNav : prefs.flick) || (direction!=1 && direction!=-1)) return;
        const bool right=direction>0;
        const int last=(market.size-1)/rows*rows;
        switch (page) {
        case Page::Home:
            if (right) enterMarkets();
            else page=Page::Focus;
            break;
        case Page::Focus: page=Page::Watch; break;
        case Page::Watch: page=Page::Focus; break;
        case Page::Clock: analog=!analog; break;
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
        if (focus.alert) {
            focus.alert = false;
            page = Page::Focus;
            return;
        }
        if (page == Page::Home) {
            if (b < 40) {
                if (a >= 248) page = Page::Settings;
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
        if (b < (page==Page::Settings ? 40 : 42) && a < 60) { back(); return; }
        switch (page) {
        case Page::Settings: {
            bool backward = a>=140 && a<200;
            if (b<40) break;
            switch ((b-40)/35) {
            case 0: prefs.nextTheme(); break;
            case 1: prefs.stepBrightness(backward); break;
            case 2: prefs.stepDim(backward); break;
            case 3: prefs.vibration = !prefs.vibration; break;
            default:
                if (b>=184) page=a<100 ? Page::Motion : a<220 ? Page::Buttons : Page::Network;
                break;
            }
            break;
        }
        case Page::Buttons:
            if (b>=190) back();
            else if (b>=42 && b<186 && a>=104) shortcuts.cycle((b-42)/48,a<160 ? -1 : 1);
            break;
        case Page::Motion:
            if (b<42) break;
            if (b<85) prefs.turn=TurnMode((int(prefs.turn)+1)%3);
            else if (b<128) prefs.shakeBack=!prefs.shakeBack;
            else if (b<171) prefs.flick=!prefs.flick;
            else if (b<214) prefs.tiltNav=!prefs.tiltNav;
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
            if (b > 42) analog = !analog;
            break;
        case Page::Watch:
            if (std::abs(a-(tall ? 120 : 160))<=104 && std::abs(b-(tall ? 103 : 96))<30) {
                watch.toggle();
            } else if (b >= (tall ? 265 : 180)) {
                if (a < (tall ? 72 : 98)) { if (!watch.running) watch = Stopwatch{}; }
                else if (a >= (tall ? 168 : 222)) watch.splitLap();
                else watch.toggle();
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
    void touchUp() { drag.active=false; }
    void touchDown(int x, int y) {
        touchUp();
        const bool tall=portrait();
        if (x<0 || x>=(tall ? 240 : 320) || y<0 || y>=(tall ? 320 : 240)) return;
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
            page==Page::Chart || page==Page::Settings || page==Page::Buttons || page==Page::Dice);
        const bool level=page==Page::Level;
        const int minutes=focus.minutes;
        tap(x,y);
        if (footer || watch.running!=timing || focus.minutes!=minutes ||
            (level && (locked!=slope.locked() || relativeBefore!=relative || checking!=slope.comparing)))
            pulse();
    }
    void touchMove(int x, int y) {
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
        page=shortcuts[index].page;
        if (page==Page::Markets) enterMarkets();
    }
    void shortPress(int index) {
        if (index<0 || index>=3) return;
        if (focus.alert) { tap(160,100); return; }
        // Share hit testing with the visible controls, including disabled
        // actions. A/B/C are the logical left/center/right in both layouts.
        int x=portrait() ? 40+index*80 : 54+index*106;
        int y=portrait() ? 291 : 211;
        switch (page) {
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
        case Page::Motion: case Page::Network:
            if (index==0) back();
            return;
        default: break;
        }
        tap(x,y);
    }
    void updatePads(uint8_t mask, bool blocked=false) {
        if (!pad.mask) {
            if (!mask) return;
            touchUp();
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
