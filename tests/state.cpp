#include "network.hpp"
#include "kit.hpp"
#include "basket.hpp"
#include "market_text.hpp"
#include <cassert>
#include <string>

using kit::Page;
using kit::State;
using kit::Basket;

static void typography() {
    using namespace kit::type;
    for (auto face : {legend, small, label, bold, title, big, giant}) {
        for (char c='1'; c<='9'; ++c) assert(face[c].advance64==face['0'].advance64);
    }
    assert(label.width("Stopwatch")<=85);
    assert(big.width("25:00")<=112);
    assert(giant.width("23:59:59")<=296);
    assert(giant.width("00:00.00")<=296);
    for (auto name : {"A", "ABCD", "WTEST", "WWWWW", "WWWWWWWWWWWW"}) {
        for (float change : {-99.9f, -0.9f, 9.99f, 18.5f, 999.f, 1000.f, 1234567.f}) {
            kit::ui::LegendEntry entry(name,change);
            assert(legend.width(entry.symbol)+legend.width(entry.change)<=82);
        }
    }
    kit::ui::LegendEntry entry("WTEST",-0.9f);
    assert(!strcmp(entry.symbol,"WTEST") && !strcmp(entry.change,"-0.9%"));
}

static void launcherAndSensors() {
    State s;
    s.tap(-1, 80);
    s.tap(320, 80);
    s.tap(120, 240);
    assert(s.page == Page::Home);
    const Page apps[] = {Page::Focus, Page::Markets, Page::Clock,
                         Page::Level, Page::Watch, Page::Dice};
    for (int i = 0; i < 6; ++i) {
        s.tap(53 + (i % 3) * 106, 90 + (i / 3) * 100);
        assert(s.page == apps[i]);
        s.tap(25, 20);
        assert(s.page == Page::Home);
    }
    s.tap(55, 190);
    s.tilt(-2.5f, 4.5f);
    s.tap(70, 210);
    s.tilt(3, 7);
    assert(s.zeroX == -2.5f && s.zeroY == 4.5f && s.x == 3 && s.y == 7);
    s.tap(70, 210);
    assert(s.zeroX == 0 && s.zeroY == 0);
    s.launchShortcut(0);
    s.tap(270, 190);
    s.tap(50, 210);
    assert(!s.twoDice && !s.rollLeft);
    s.tap(210, 210);
    assert(s.rollLeft > 0);
    s.tick(120);
    auto left = s.rollLeft;
    s.roll(); // A second shake mid-animation must not restart the first roll.
    assert(left > 0 && s.rollLeft == left);
    s.tick(120 + left);
    assert(!s.rollLeft && s.die1 >= 1 && s.die1 <= 6 && s.die2 >= 1 && s.die2 <= 6);
    s.roll();
    assert(s.rollLeft > 0);
}

static void preferences() {
    State s;
    auto& p=s.prefs;
    const auto defaults=p.packed();
    assert(p.skin==kit::Skin::Terminal && p.brightness==60 && p.dimSeconds==60 && p.vibration);
    assert(!s.networkConfigured && !s.networkConnected);
    assert(!p.shouldDim(59999) && p.shouldDim(60000));
    s.tap(247,39);
    assert(s.page==Page::Clock);
    s.launchShortcut(0);
    s.focus.running=true;
    s.tap(247,39);
    assert(s.page==Page::Focus);
    s.launchShortcut(0);
    s.tap(248,39);
    assert(s.page==Page::Settings);
    s.tap(0,40);
    assert(s.page==Page::Settings && p.skin==kit::Skin::Amber);
    assert(kit::UserPrefs::unpack(p.packed()).skin==kit::Skin::Amber);
    s.tap(236,65);
    assert(!p.isTerminal() && !strcmp(p.themeName(),"Neon"));
    s.tap(236,65);
    assert(p.skin==kit::Skin::Terminal);
    s.tap(236,65);
    s.tap(236,65);
    for (int v : {80,100,20,40,60}) {
        s.tap(200,80);
        assert(p.brightness==v);
    }
    for (int v : {40,20,100,80}) {
        s.tap(140,83);
        assert(p.brightness==v);
    }
    for (int v : {120,300,0,30,60}) {
        s.tap(139,120);
        assert(p.dimSeconds==v);
    }
    s.tap(199,112);
    s.tap(199,112);
    assert(p.dimSeconds==0 && !p.shouldDim(UINT32_MAX));
    s.tap(160,160);
    assert(!p.vibration);
    auto restored=kit::UserPrefs::unpack(p.packed());
    assert(!restored.vibration && !restored.isTerminal() && restored.brightness==80 && restored.dimSeconds==0);
    for (uint32_t invalid : {0u, 0xffffffffu, (60u<<16)|25u, (21u<<16)|60u, defaults|(3u<<25)})
        assert(kit::UserPrefs::unpack(invalid).packed()==defaults);
    s.tap(52,210);
    assert(s.page==Page::Motion);
    for (auto value : {kit::TurnMode::Display,kit::TurnMode::Off,kit::TurnMode::Focus}) {
        s.tap(250,60);
        assert(p.turn==value && kit::UserPrefs::unpack(p.packed()).turn==value);
    }
    s.tap(200,100); s.tap(200,142); s.tap(200,192);
    auto disabled=kit::UserPrefs::unpack(p.packed());
    assert(!disabled.shakeBack && !disabled.flick && !disabled.tiltNav);
    s.tap(200,100); s.tap(200,142); s.tap(200,192);
    s.tap(30,20);
    s.tap(319,220);
    assert(s.page==Page::Network);
    s.tap(180,215);
    assert(s.page==Page::Network && !s.networkConfigured && s.wifi.busy());
    s.tap(30,20); // Cancel scanning first.
    s.tap(30,20);
    assert(s.page==Page::Settings);
    s.tap(30,20);
    assert(s.page==Page::Home && s.focus.running && p.packed()==restored.packed());
}

static void backgroundTimers() {
    State s;
    s.tick(UINT32_MAX - 499);
    s.launchShortcut(1);
    assert(s.page == Page::Focus && s.focus.left == 25 * 60000);
    for (int i = 0; i < 10; ++i) s.tap(20, 110);
    assert(s.focus.minutes == 5);
    s.tap(160, 210);
    s.tap(285, 110);
    assert(s.focus.running && s.focus.minutes == 5);
    s.launchShortcut(0);
    s.tap(160, 190);
    s.tap(160, 210);
    s.tick(500); // One second elapsed across ESP32 millis() wrap.
    assert(s.page == Page::Watch && s.watch.elapsed == 1000 && s.focus.left == 299000);
    s.tap(280, 210);
    s.tap(35, 210); // Reset is disabled while running.
    assert(s.watch.lap == 1000 && s.watch.laps == 1);
    s.tick(750);
    s.tap(280, 210);
    s.tap(160, 210);
    assert(!s.watch.running && s.watch.lap == 250 && s.watch.laps == 2);
    s.launchShortcut(2);
    s.tick(299500);
    assert(s.page == Page::Markets && s.watch.elapsed == 1250);
    assert(s.focus.alert && s.focus.rest && !s.focus.running && s.focus.completed == 1);
    s.tap(120, 75);
    assert(s.page == Page::Focus && !s.focus.alert && !s.focus.running);
    s.tap(270, 210); // Skip a break without counting another work session.
    assert(!s.focus.rest && s.focus.completed == 1);
    s.tap(160, 210);
    s.tick(300500);
    s.tap(160, 210);
    s.tick(301500);
    assert(!s.focus.running && s.focus.left == 299000);
    s.tap(40, 210);
    assert(s.focus.left == 300000);
    s.launchShortcut(0);
    s.tap(160, 190);
    s.tap(35, 210);
    assert(!s.watch.elapsed && !s.watch.laps);
    s.tap(160, 210);
    s.tick(s.now + 86400001u);
    assert(s.watch.elapsed == 86400000u && !s.watch.running);
}

static void focusCycle() {
    kit::Pomodoro p;
    for (int round = 1; round <= 4; ++round) {
        p.running = true;
        p.advance(p.left + 200);
        assert(p.alert && p.rest && !p.running && p.completed == round);
        assert(p.left == (round == 4 ? 15u : 5u) * 60000);
        p.alert = false;
        p.running = true;
        p.advance(p.left);
        assert(p.alert && !p.rest && !p.running && p.completed == round);
        p.alert = false;
    }
}

static void calendar() {
    State s;
    s.tap(160, 15);
    assert(s.page == Page::Clock && !s.clock.valid());
    s.tap(180, 110);
    assert(s.face==kit::ClockFace::Digital);
    s.setClock(2024, 2, 28, 23, 59, 59);
    s.tick(999);
    assert(s.clock.day == 28 && s.clock.second == 59);
    s.tick(1000);
    assert(s.clock.day == 29 && s.clock.hour == 0 && s.clock.second == 0);
    s.tick(86401000);
    assert(s.clock.month == 3 && s.clock.day == 1);
    s.setClock(2025, 2, 29, 0, 0, 0);
    assert(s.clock.year == 2024);
    s.setClock(2025, 12, 31, 23, 59, 59);
    s.tick(s.now + 1000);
    assert(s.clock.year == 2026 && s.clock.month == 1 && s.clock.day == 1);
}

static void feedAndOffline() {
    State s;
    auto& m = s.market;
    s.tick(UINT32_MAX - 999);
    assert(!m.usb(s.now) && !m.fresh(0, 0, s.now));
    assert(s.ingest("T|12:34:56|2026-04-11|2|XAA,YY"));
    assert(s.clock.hour == 12 && s.clock.minute == 34 && s.clock.second == 56);
    for (auto line : {"", "T|00:00:00|2026-02-29|1|QQQ", "T|24:00:00|2026-04-12|1|QQQ",
                      "T|00:00:00|2026-04-12|2|QQQ", "T|00:00:00|2026-04-12|2|YY,YY",
                      "T|00:00:00|2026-04-12|1|ABCDEFGHIJKLM", "T|00:00:00|2026-04-12|1|A/B"}) {
        assert(!s.ingest(line));
        assert(m.size == 2 && !strcmp(m.names[0], "XAA") && s.clock.hour == 12);
    }
    assert(s.ingest("Q|0|XAA|USD|1D|1750000000|123.5|-1.25|126,124,123.5"));
    const auto& q = m.quotes[0][0];
    assert(q.price == 123.5f && q.change == -1.25f && q.count == 3 && q.points[1] == 124);
    s.tick(0);
    assert(m.usb(s.now) && m.fresh(0, 0, s.now) && !m.fresh(0, 1, s.now));
    for (auto line : {"Q|0|XAA|USD|1D|1750000001|5|0", "Q|1|XAA|USD|1D|1750000001|5|0|5",
                      "Q|2|YY|USD|1D|1750000001|5|0|5", "Q|0|XAA|USD|3M|1750000001|5|0|5",
                      "Q|0|XAA|USD|1D|1749999999|5|0|5", "Q|0|XAA|USD|1D|1750000001|nan|0|5",
                      "Q|0|XAA|USD|1D|1750000001|5|0|5,inf", "Q|0|XAA|USD|1D|1750000001|5|0|5,,4",
                      "Q|0|XAA|USD|1D|1750000001|5|0|5|6", "Q|0|XAA|USD|1D|1750000001|5|0|0"}) {
        assert(!s.ingest(line));
        assert(q.price == 123.5f && q.stamp == 1750000000 && q.count == 3);
    }
    std::string many = "Q|0|XAA|USD|1D|1750000001|5|0|5";
    for (int i = 0; i < kit::maxPoints; ++i) many += ",6";
    assert(!s.ingest(many.c_str()) && !s.ingest(std::string(1500, 'x').c_str()));
    s.tick(15000);
    assert(!m.usb(s.now) && m.fresh(0, 0, s.now));
    s.tick(599000);
    assert(!m.fresh(0, 0, s.now) && q.price == 123.5f); // Retain a stale snapshot offline.
}

static void navigation() {
    State s;
    s.tick(100);
    assert(s.ingest("T|10:00:30|2026-12-01|6|XAA,DEMO,XCC,YY,XDD,BTC-USD"));
    assert(s.ingest("Q|5|BTC-USD|USD|1D|1750000000|12|1|10,11,12"));
    s.launchShortcut(2);
    s.tap(260, 20);
    assert(s.market.first == 5);
    s.tap(170, 120);
    assert(s.page == Page::Markets); // Empty row.
    s.tap(170, 60);
    assert(s.page == Page::Chart && s.market.selected == 5);
    s.tap(160, 115);
    assert(s.market.cursor == 1);
    s.tap(160, 115);
    assert(s.market.cursor == -1);
    s.tap(310, 115);
    assert(s.market.cursor == 2);
    assert(s.ingest("Q|5|BTC-USD|USD|1D|1750000001|13|1|13"));
    assert(s.market.cursor == -1);
    s.tap(210, 215);
    assert(s.market.range == 1);
    s.tap(280, 215);
    assert(s.market.selected == 0);
    s.tap(45, 215);
    assert(s.market.selected == 5);
    s.tap(25, 20);
    assert(s.page == Page::Markets && s.market.first == 5);
    assert(s.ingest("T|10:00:31|2026-12-01|1|XDD"));
    assert(s.market.first == 0 && s.market.selected == 0 && s.market.size == 1);
}

static void shareMessages() {
    State s;
    auto& m = s.market;
    assert(s.ingest("T|12:00:00|2026-01-01|3|XAA,XBB,XCC"));
    assert(!Basket(m, s.now).ready());
    assert(s.ingest("H|XCC=2.5,XAA=0.125"));
    m.valueCursor = 1;
    for (const char* line : {"H|", "H|XAA", "H|XAA=", "H|XAA=0", "H|XAA=-1",
                             "H|XAA=1.5x", "H|XAA=1e999", "H|XAA=1000000001",
                             "H|XAA=nan", "H|XAA=inf", "H|XAA=1,", "H|XBB=3,XZZ=4",
                             "H|XAA=1,XBB=3,XAA=2", "T|12:00:01|2026-01-01|2|XBB,XBB"}) {
        assert(!s.ingest(line));
        // A bad last entry must not partially overwrite the previous positions.
        assert(m.holdingCount == 2 && m.valueCursor == 1);
        assert(m.shares[0] == 0.125 && m.shares[1] == 0 && m.shares[2] == 2.5);
    }
    assert(s.ingest("H|XAA=0.125,XCC=2.5") && m.valueCursor == 1);
    assert(s.ingest("H|XBB=1") && m.valueCursor == -1 && m.shares[0] == 0);
    assert(s.ingest("T|12:00:01|2026-01-01|3|XAA,XBB,XCC") && m.shares[1] == 1);
    assert(s.ingest("T|12:00:02|2026-01-01|3|XBB,XAA,XCC"));
    assert(m.holdingCount == 0 && !m.shares[1]);
    assert(s.ingest("H|XAA=2") && s.ingest("H|-"));
    assert(m.holdingCount == 0 && !m.shares[1]);
}

static void basketRanking() {
    State s;
    auto& m = s.market;
    assert(s.ingest("T|12:00:00|2026-01-01|9|XAA,XBB,XCC,XDD,XEE,XFF,XGG,XHH,XII"));
    assert(s.ingest("H|XAA=0.5,XBB=2,XCC=3,XDD=4,XEE=5,XFF=6,XGG=7,XHH=8"));
    const int prices[] = {100, 20, 10, 15, 1, 15, 10, 4, 9999};
    for (int i = 0; i < m.size; ++i) {
        char line[120];
        snprintf(line, sizeof(line), "Q|%d|%s|USD|1M|1750000000|%d|0|1,2|1704067200,1704153600",
                 i, m.names[i], prices[i]);
        assert(s.ingest(line));
    }
    // The newer intraday price moves XHH below the cutoff on the monthly view.
    assert(Basket(m, s.now).ids[5] == 7);
    assert(s.ingest("Q|7|XHH|USD|1D|1750000001|2|0|2,2|1704067200,1704067500"));
    Basket b(m, s.now);
    const int expected[] = {5, 6, 3, 0, 1, 2}; // USD 90, 70, 60, 50, 40, 30
    assert(b.ready() && b.size == 6 && b.value == 340 && !b.saved);
    for (int i = 0; i < b.size; ++i) assert(b.ids[i] == expected[i]);
    assert(b.dollars[0] == 22.5 && b.dollars[1] == 45);
    assert(Basket(m, s.now + 601000).saved);
}

static void basketCalendar() {
    State s;
    auto& m = s.market;
    assert(s.ingest("T|12:00:00|2026-01-01|2|XAA,XBB"));
    assert(s.ingest("H|XAA=2.5,XBB=4"));
    assert(s.ingest("Q|0|XAA|USD|1M|1750000000|30|0|20,999,30|1704067200,1704240000,1704326400"));
    assert(Basket(m, s.now).missing == 1);
    assert(s.ingest("Q|1|XBB|EUR|1M|1750000000|20|0|10,20|1704067260,1704326460"));
    assert(!Basket(m, s.now).ready()); // Never add different currencies.
    assert(s.ingest("Q|1|XBB|USD|1M|1750000001|20|0|10,888,20|1704067260,1704153660,1704326460"));
    // Only Jan 1 and Jan 4 intersect. Timestamps need not match to the second.
    Basket b(m, s.now);
    assert(b.ready() && b.count == 2 && b.ids[0] == 1 && b.ids[1] == 0);
    assert(b.times[0] == 1704067260 && b.times[1] == 1704326460);
    assert(b.dollars[0] == 90 && b.dollars[1] == 155 && b.value == 155);
    assert(b.returns[0][0] == 0 && b.returns[0][1] == 100 && b.returns[1][1] == 50);
    for (const char* times : {"1704067200", "1704067200,1704153600,1704240000",
                              "1704153600,1704067200", "0,1704067200", "1704067200,bad"}) {
        std::string line = std::string("Q|0|XAA|USD|1M|1750000002|40|0|99,40|") + times;
        assert(!s.ingest(line.c_str()) && Basket(m, s.now).value == 155);
    }
    assert(s.ingest("Q|0|XAA|USD|1M|1750000002|40|0|10,40|1704067200,1704240000"));
    assert(!Basket(m, s.now).ready()); // One shared session is insufficient.

    m.groupRange = 0;
    assert(s.ingest("Q|0|XAA|USD|1D|1750000003|30|0|1,2,3|1704067200,1704067300,1704067500"));
    assert(s.ingest("Q|1|XBB|USD|1D|1750000003|20|0|4,5|1704067260,1704067620"));
    Basket intra(m, s.now);
    assert(intra.ready() && intra.count == 2);
    assert(intra.dollars[0] == 21 && intra.dollars[1] == 27.5); // Last sample per 5 min.
}

static void portfolioJourney() {
    State s;
    s.tick(1000);
    assert(s.ingest("T|10:02:00|2026-12-01|1|XYZ"));
    assert(s.ingest("H|XYZ=1.5"));
    assert(s.ingest("Q|0|XYZ|USD|1M|1704499200|6|100|1,2,3,4,5,6|1704067200,1704153600,1704240000,1704326400,1704412800,1704499200"));
    s.tap(160,92);
    assert(s.page==Page::Compare);
    s.tap(260,20);
    assert(s.page==Page::Value);
    s.tap(306,145);
    assert(s.market.valueCursor==5);
    s.tap(180,20);
    assert(s.market.valueCursor==-1 && s.market.fiveDays);
    Basket b(s.market,s.now);
    assert(b.count==5 && b.dollars[0]==3 && b.dollars[4]==9 && b.returns[0][4]==200);
    s.tap(280,20);
    assert(s.page==Page::Markets);
    s.tap(20,20);
    s.tap(31,190);
    assert(s.page==Page::Chart && s.market.range==1);
    s.tap(20,20);
    assert(s.page==Page::Compare);
    s.tap(20,20);
    assert(s.page==Page::Home);
    s.launchShortcut(2);
    assert(s.page==Page::Compare);
}

static void setupProtocol() {
    kit::Network n;
    assert(n.parse("4e65747c41|3132333435363738"));
    assert(!strcmp(n.ssid,"Net|A") && !strcmp(n.password,"12345678"));
    assert(!n.parse("00|3132333435363738"));
    assert(!n.parse("12|aa"));
    assert(!n.parse("1z|3132333435363738"));
}

int main() {
    typography();
    preferences();
    portfolioJourney();
    setupProtocol();
    launcherAndSensors();
    backgroundTimers();
    focusCycle();
    calendar();
    feedAndOffline();
    navigation();
    shareMessages();
    basketRanking();
    basketCalendar();
}
