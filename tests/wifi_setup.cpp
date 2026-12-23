#include "kit.hpp"
#include <cassert>
#include <cstring>
#include <string>

using kit::ClockFace;
using kit::Page;
using kit::State;
using kit::WifiCommand;
using kit::WifiResult;
using Code = WifiResult::Code;
using Keys = kit::WifiSetup::Keys;
using Mode = kit::WifiSetup::Mode;

// Consume each command as the device loop would, then supply a synthetic result.
static void consume(State& s, WifiCommand command) {
    assert(s.wifi.command == command);
    s.wifi.command = WifiCommand::None;
}

static void finish(State& s, Code code) {
    WifiResult result;
    result.code = code;
    s.wifiResult(result);
}

static void scan(State& s) {
    s.tap(250, 210);
    assert(s.wifi.mode == Mode::Scanning);
    consume(s, WifiCommand::Scan);
}

static void selectNetwork(State& s, const char* name) {
    scan(s);
    WifiResult result;
    result.code = Code::Scanned;
    result.add(name, -40, true);
    s.wifiResult(result);
    assert(s.wifi.mode == Mode::List);
    s.tap(90, 60);
    assert(s.wifi.mode == Mode::Password && !std::strcmp(s.wifi.draft.ssid, name));
    assert(!s.wifi.show && !s.wifi.draft.password[0]);
}

static void cleared(const State& s) {
    assert(!s.wifi.show && s.wifi.keys == Keys::Lower);
    for (char c : s.wifi.draft.ssid) assert(c == 0);
    for (char c : s.wifi.draft.password) assert(c == 0);
}

static void scanResults() {
    State s;
    s.page = Page::Network;
    auto& w = s.wifi;
    scan(s);
    WifiResult result;
    result.code = Code::Scanned;
    result.add("Loft", -75, true);
    result.add("Relay", -70, true);
    result.add("Studio", -25, false);
    result.add("North", -48, true);
    result.add("Guest", -40, false);
    result.add("Library", -62, true);
    result.add("Relay", -35, true);
    result.add("Relay", -18, false);
    result.add("Relay", -80, true);
    result.add("Studio", -55, true);
    s.wifiResult(result);
    assert(w.mode == Mode::List && w.first == 0 && w.list.count == 6);
    const char* order[] = {"Relay", "Guest", "North", "Studio", "Library", "Loft"};
    for (int i = 0; i < w.list.count; ++i) assert(!std::strcmp(w.list.aps[i].ssid, order[i]));
    assert(w.list.aps[0].rssi == -35 && w.list.aps[0].supported);
    assert(w.list.aps[3].rssi == -55 && w.list.aps[3].supported);
    s.tap(90, 95); // Unsupported network.
    assert(w.mode == Mode::List && !w.draft.ssid[0]);
    s.tap(265, 210);
    s.tap(265, 210);
    assert(w.first == 4);
    s.tap(90, 165); // Blank row on the final page.
    assert(w.mode == Mode::List);
    s.tap(90, 95);
    assert(w.mode == Mode::Password && !std::strcmp(w.draft.ssid, "Loft"));
    s.tap(20, 20);
    assert(w.mode == Mode::List && w.first == 4);
    s.tap(50, 210);
    assert(w.first == 0);
    s.tap(160, 210);
    consume(s, WifiCommand::Scan);
    assert(w.mode == Mode::Scanning && !w.list.count);
    s.tap(20, 20);
    consume(s, WifiCommand::Cancel);
    s.wifiResult(result); // Late response after cancellation.
    assert(w.mode == Mode::Info && !w.list.count);
    for (auto code : {Code::Scanned, Code::ScanFailed}) {
        scan(s);
        finish(s, code);
        assert(w.mode == Mode::Info && w.message && !w.list.count);
    }
    s.tap(20, 20);
    assert(s.page == Page::Settings);
}

static void scanLimits() {
    WifiResult r;
    r.add(nullptr, -10, true);
    r.add("", -10, true);
    r.add(std::string(33, 'x').c_str(), -10, true);
    assert(!r.count);
    r.add(std::string(32, 'x').c_str(), -10, true);
    assert(r.count == 1 && std::strlen(r.aps[0].ssid) == 32);
    for (int i = 0; i < WifiResult::limit; ++i)
        r.add(std::to_string(i).c_str(), -90 + i, true);
    r.add("Weak", -100, true);
    assert(r.count == WifiResult::limit && r.aps[r.count - 1].rssi == -89);
}

static void keyboard() {
    State s;
    s.page = Page::Network;
    selectNetwork(s, "Studio");
    auto& w = s.wifi;
    bool seen[127]{};
    auto checkKey = [&](int x, int y, char expected) {
        s.tap(x, y);
        const auto c = static_cast<unsigned char>(w.draft.password[0]);
        assert(c >= 32 && c <= 126 && c == expected && !w.draft.password[1]);
        seen[c] = true;
        s.tap(296, 167); // Delete.
        assert(!w.draft.password[0]);
    };
    s.tap(296, 167);
    checkKey(150, 210, ' ');
    for (Keys keys : {Keys::Lower, Keys::Upper, Keys::Digits, Keys::Symbols}) {
        if (keys == Keys::Digits) s.tap(40, 210);
        if (keys == Keys::Upper || keys == Keys::Symbols) s.tap(24, 167);
        assert(w.keys == keys);
        for (int row = 0; row < 3; ++row) {
            const char* layout = w.keyRow(row);
            const int count = int(std::strlen(layout));
            assert(count == w.keyCount(row));
            for (int i = 0; i < count; ++i)
                checkKey(160 - 16 * count + 16 + 32 * i, 91 + 38 * row, layout[i]);
        }
    }
    for (int c = 32; c <= 126; ++c) assert(seen[c]);
    s.tap(40, 210);
    assert(w.keys == Keys::Lower);
    for (int i = 0; i < 63; ++i) s.tap(16, 91);
    s.tap(48, 91);
    assert(w.draft.password == std::string(63, 'q'));
    s.tap(296, 167);
    s.tap(48, 91);
    assert(w.draft.password == std::string(62, 'q') + 'w');
    s.tap(280, 54);
    assert(w.show);
    s.tap(24, 167);
    s.tap(20, 20);
    assert(w.mode == Mode::List);
    cleared(s);
    s.tap(20, 20);
    assert(w.mode == Mode::Info);
}

static void joinAndForget() {
    State s;
    s.page = Page::Network;
    auto& w = s.wifi;
    selectNetwork(s, "Studio");
    for (int i = 0; i < 7; ++i) s.tap(16, 91);
    s.tap(260, 210);
    assert(!w.canJoin() && w.mode == Mode::Password && w.command == WifiCommand::None);
    s.tap(16, 91);
    assert(w.canJoin());
    s.tap(280, 54);
    assert(w.show);
    s.tap(260, 210);
    consume(s, WifiCommand::Join);
    assert(w.mode == Mode::Joining && !w.show);
    finish(s, Code::Joined);
    assert(w.mode == Mode::Info && s.networkConfigured && s.networkConnected);
    assert(!std::strcmp(s.networkName, "Studio"));
    cleared(s);

    selectNetwork(s, "Loft");
    for (int i = 0; i < 8; ++i) s.tap(48, 91);
    for (auto code : {Code::JoinFailed, Code::SaveFailed}) {
        s.tap(280, 54);
        s.tap(260, 210);
        consume(s, WifiCommand::Join);
        finish(s, code);
        assert(w.mode == Mode::Password && w.message && !w.show);
        assert(!std::strcmp(w.draft.ssid, "Loft") && w.draft.password == std::string(8, 'w'));
        assert(s.networkConfigured && s.networkConnected && !std::strcmp(s.networkName, "Studio"));
    }
    s.tap(260, 210);
    consume(s, WifiCommand::Join);
    s.tap(20, 20);
    consume(s, WifiCommand::Cancel);
    finish(s, Code::Joined);
    assert(w.mode == Mode::Password && !w.show && !std::strcmp(s.networkName, "Studio"));
    s.tap(20, 20);
    cleared(s);
    s.tap(20, 20);
    s.tap(50, 210);
    assert(w.mode == Mode::ConfirmForget && w.command == WifiCommand::None);
    s.tap(50, 210);
    assert(w.mode == Mode::Info && s.networkConfigured);
    for (auto code : {Code::ForgetFailed, Code::Forgotten}) {
        s.tap(50, 210);
        s.tap(260, 210);
        assert(w.mode == Mode::Forgetting);
        consume(s, WifiCommand::Forget);
        finish(s, code);
        assert(w.mode == Mode::Info);
        if (code == Code::ForgetFailed)
            assert(s.networkConfigured && s.networkConnected && !std::strcmp(s.networkName, "Studio"));
    }
    assert(!s.networkConfigured && !s.networkConnected && !s.networkName[0]);
}

static void interruptedEntry() {
    State s;
    s.page = Page::Network;
    selectNetwork(s, "Studio");
    s.tap(16, 91);
    s.tap(280, 54);
    s.launchShortcut(0);
    assert(s.page == Page::Home);
    cleared(s);
    s.page = Page::Network;
    selectNetwork(s, "Loft");
    for (int i = 0; i < 8; ++i) s.tap(48, 91);
    s.tap(260, 210);
    consume(s, WifiCommand::Join);
    s.focus.running = true;
    s.focus.left = 100;
    s.tick(100);
    consume(s, WifiCommand::Cancel);
    cleared(s);
    s.tap(250, 210);
    assert(s.page == Page::Focus && !s.focus.alert && s.wifi.command == WifiCommand::None);
    finish(s, Code::Joined);
    assert(!s.networkConfigured);
}

static void usbSetup() {
    kit::Network net;
    assert(net.parse("4e65747c41|3132333435363738"));
    assert(!std::strcmp(net.ssid, "Net|A") && !std::strcmp(net.password, "12345678"));
    assert(!net.parse("41|31323334353637"));
    assert(!net.parse("00|3132333435363738"));
    assert(!net.parse("41|313233343536373g"));
    const auto longest = std::string(64, '4') + "|" + std::string(126, '5');
    assert(net.parse(longest.c_str()));
    assert(!net.parse(("44" + longest).c_str()));
    assert(!net.parse((longest + "55").c_str()));
}

static void clockFaces() {
    State s;
    s.page = Page::Clock;
    assert(s.face == ClockFace::Analog);
    for (int rotation : {0, 1}) {
        s.orient(rotation);
        for (auto face : {ClockFace::Digital, ClockFace::Orbit, ClockFace::Flip,
                          ClockFace::Field, ClockFace::Nixie, ClockFace::VFD, ClockFace::Analog}) {
            s.tap(s.portrait() ? 120 : 160, 120);
            assert(s.face == face);
        }
        s.shortPress(0);
        assert(s.face == ClockFace::VFD);
        s.back();
        s.tap(265,85);
        assert(s.page==Page::Clock && s.face==ClockFace::VFD);
        s.shortPress(2);
        assert(s.face == ClockFace::Analog);
    }
}

int main() {
    scanResults();
    scanLimits();
    keyboard();
    joinAndForget();
    interruptedEntry();
    usbSetup();
    clockFaces();
}
