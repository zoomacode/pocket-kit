#include <M5Unified.h>
#include <Preferences.h>
#include <WiFi.h>
#include "kit.hpp"
#include "gestures.hpp"
#include "market_wifi.hpp"
#include "ui.hpp"

namespace {
using kit::Page;
kit::State state;
kit::Network network;
M5Canvas canvas(&M5.Display), portrait(&M5.Display);
SemaphoreHandle_t bus;
QueueHandle_t samples;
kit::Gestures gestures;
kit::Gesture lastGesture=kit::Gesture::None;
uint32_t sampleCount=0, eventCount=0;
Preferences storage;
constexpr char prefsKey[] = "prefs-v1";
constexpr char shortcutsKey[] = "pads-v1";
bool haveStorage = false;
uint32_t savedAt[kit::maxSymbols][2]{}, attempted[kit::maxSymbols][2]{};
uint32_t lastAction = 0, lastRTC = 0, alarmAt = 0;
bool redraw = true, dimmed = false;
uint8_t motorLevel=0;
uint32_t motorStopped=0;
bool settling=false;
uint32_t frames = 0;
char symbols[kit::maxSymbols * sizeof(kit::Symbol)] = {};
char holdings[512] = {};

// NVS keeps a small offline snapshot. Avoid flash writes on USB replays.
struct Snapshot {
    kit::Symbol name;
    kit::Quote q;
};

void keyFor(char* key, int i, int r) {
    snprintf(key, 12, "q%d_%d", i, r);
}

void loadStorage() {
    haveStorage = storage.begin("pocket-kit", false);
    if (!haveStorage) return;
    state.prefs = kit::UserPrefs::unpack(storage.getUInt(prefsKey));
    state.shortcuts = kit::Shortcuts::unpack(storage.getUShort(shortcutsKey));
    if (storage.getBytes("network", &network, sizeof(network)) != sizeof(network) ||
        network.ssid[32] || network.password[63]) network = kit::Network{};
    state.networkConfigured = network.ssid[0]!=0;
    auto& m = state.market;
    if (storage.getString("symbols", symbols, sizeof(symbols))) m.configure(symbols);
    if (storage.getString("holdings", holdings, sizeof(holdings)) && !strncmp(holdings,"H|",2))
        state.ingest(holdings);
    for (int i = 0; i < m.size; ++i) for (int r=0; r<2; ++r) {
        char key[12];
        keyFor(key,i,r);
        Snapshot cache{};
        if (storage.getBytes(key, &cache, sizeof(cache)) == sizeof(cache) &&
            !strncmp(cache.name, m.names[i], sizeof(cache.name)) &&
            cache.q.count > 0 && cache.q.count <= kit::maxPoints && !cache.q.currency[3]) {
            m.quotes[i][r] = cache.q;
            savedAt[i][r] = cache.q.stamp;
        }
    }
}

// USB diagnostics report readiness and counts only. Keep holdings, balances,
// network settings and symbol names off the serial output.
// Keep the temporary Basket off the normal serial parser's stack.
__attribute__((noinline)) void reportStatus() {
    const auto& m=state.market;
    int loaded=0, saved=0;
    for (int i=0;i<m.size;++i) for (int r=0;r<2;++r) {
        loaded+=m.quotes[i][r].count>0;
        saved+=savedAt[i][r]!=0;
    }
    char value[sizeof(holdings)]{};
    bool settings=haveStorage && storage.getString("symbols",value,sizeof(value))
                  && !strcmp(symbols,value) && storage.getString("holdings",value,sizeof(value))
                  && !strcmp(holdings,value);
    const kit::Basket group(m,state.now);
    const auto& c=state.clock;
    const auto& prefs=state.prefs;
    const char* wifi = !state.networkConfigured ? "off" : state.networkConnected ? "connected" : "connecting";
    const char* events[]={"none","turn","shake","flick","tilt","roll"};
    Serial.printf("POCKET-STATUS/1 board=%s display=%dx%d touch=%d imu=%d rtc=%d "
                  "time=%04d-%02d-%02dT%02d:%02d:%02d storage=%d settings=%d "
                  "charts=%d saved=%d group=%d points=%d frames=%lu uptime=%lu "
                  "theme=%s brightness=%d dim=%d vibration=%d wifi=%s "
                  "samples=%lu turns=%d gesture=%s events=%lu focus=%d "
                  "steady=%d locked=%d matched=%d mg=%.0f gyro=%.1f\n",
                  M5.getBoard()==m5::board_t::board_M5StackCore2 ? "core2" : "other",
                  M5.Display.width(),M5.Display.height(),M5.Touch.isEnabled(),state.imu,
                  M5.Rtc.isEnabled(),c.year,c.month,c.day,c.hour,c.minute,c.second,
                  haveStorage,settings,loaded,saved,group.ready() ? group.size : 0,
                  group.count,(unsigned long)frames,(unsigned long)state.now,
                  prefs.themeName(),prefs.brightness,prefs.dimSeconds,
                  prefs.vibration,wifi,(unsigned long)sampleCount,state.rotation(),
                  events[int(lastGesture)],(unsigned long)eventCount,state.focus.running,
                  state.slope.ready,state.matching(),state.matching() && state.slope.matched,
                  state.slope.gravity*1000.f,state.slope.gyro);
}

void ingest(const char* line) {
    if (!strcmp(line,"KIT?")) { Serial.println("POCKET-KIT/1"); return; }
    if (!strcmp(line,"STATUS?")) { reportStatus(); return; }
    if (!strncmp(line,"W|",2)) {
        kit::Network next{};
        bool ok = !strcmp(line+2,"forget") || next.parse(line+2);
        if (!ok || !haveStorage || storage.putBytes("network",&next,sizeof(next))!=sizeof(next)) {
            Serial.println("W ERROR");
            return;
        }
        Serial.println("W OK");
        Serial.flush();
        ESP.restart();
        return;
    }
    if (!state.ingest(line)) return;
    redraw = true;
    auto& m = state.market;
    if (*line == 'H') {
        if (strcmp(holdings,line)) {
            strcpy(holdings,line);
            if (haveStorage) storage.putString("holdings",holdings);
        }
        return;
    }
    if (*line == 'T') {
        const char* names = strrchr(line, '|') + 1;
        if (strcmp(symbols, names)) {
            strcpy(symbols, names);
            holdings[0]=0;
            if (haveStorage) {
                storage.remove("holdings");
                storage.putString("symbols", symbols);
            }
            memset(savedAt, 0, sizeof(savedAt));
            memset(attempted, 0, sizeof(attempted));
        }
        if (!lastRTC || state.now - lastRTC >= 3600000u) {
            const auto& c = state.clock;
            m5::rtc_datetime_t dt{m5::rtc_date_t(c.year,c.month,c.day),
                                  m5::rtc_time_t(c.hour,c.minute,c.second)};
            if (M5.Rtc.setDateTime(dt)) lastRTC = state.now;
        }
        return;
    }
    int i=m.lastIndex, r=m.lastRange;
    auto& q=m.quotes[i][r];
    if (!haveStorage || (savedAt[i][r] && q.stamp < savedAt[i][r]+1800)) return;
    Snapshot cache{};
    strcpy(cache.name,m.names[i]);
    cache.q=q;
    char key[12];
    keyFor(key,i,r);
    if (storage.putBytes(key,&cache,sizeof(cache)) == sizeof(cache)) savedAt[i][r]=q.stamp;
}

void pollFeed() {
    static char line[1450], response[1450];
    static size_t n=0;
    state.networkConnected = state.networkConfigured && WiFi.isConnected();
    for (int budget=2048; budget && Serial.available(); --budget) {
        int c=Serial.read();
        if (c=='\n') {
            if (n && n<sizeof(line)) { line[n]=0; ingest(line); }
            n=0;
        } else if (c!='\r' && n<sizeof(line)) {
            if (c<32 || c>126) n=sizeof(line);
            else line[n++]=char(c);
        }
    }
    auto& m=state.market;
    if (market_wifi::receive(response,sizeof(response))) ingest(response);
    m.status=market_wifi::status();
    // Only fetch visible data. A chart takes priority over the next summary row.
    bool group=state.page==Page::Compare || state.page==Page::Value;
    if (m.usb(state.now) || dimmed || (!group && state.page!=Page::Markets && state.page!=Page::Chart)) return;
    int first = state.page==Page::Chart ? m.selected : m.first;
    int end = state.page==Page::Chart ? first+1 : std::min(first+kit::rows,m.size);
    int r = state.page==Page::Chart ? m.range : 0;
    if (group) { first=0; end=m.size; r=1; }
    for (int i=first; i<end; ++i) {
        if (group && !m.shares[i]) continue;
        if ((m.received[i][r] && state.now-m.received[i][r]<300000u) ||
            (attempted[i][r] && state.now-attempted[i][r]<30000u)) continue;
        if (market_wifi::request(m.names[i],i,r)) attempted[i][r]=state.now;
        break;
    }
}

// Sample independently of LCD transfers. Only the UI task changes application
// state. Its I2C work (touch, power, RTC) shares this lock with the IMU reader.
void readSensor(void*) {
    TickType_t wake=xTaskGetTickCount();
    for (;;) {
        xSemaphoreTake(bus,portMAX_DELAY);
        if (M5.Imu.update()) {
            const auto& data=M5.Imu.getImuData();
            const auto& g=data.gyro;
            kit::Sample sample{millis(),data.accel.x,data.accel.y,data.accel.z,
                               sqrtf(g.x*g.x+g.y*g.y+g.z*g.z)};
            xQueueSend(samples,&sample,0);
        }
        xSemaphoreGive(bus);
        vTaskDelayUntil(&wake,pdMS_TO_TICKS(20));
    }
}

void motion() {
    if (!state.imu) return;
    static uint32_t previous=0, dashboardAt=0;
    kit::Sample a{};
    bool touching=M5.Touch.getDetail().isPressed();
    while (xQueueReceive(samples,&a,0)==pdTRUE) {
        if (state.now-a.time>180u) continue;
        ++sampleCount;
        // A motor pulse can reach the accelerometer as a shake or a tilt.
        // Ignore the contaminated readings, including the brief spin-down.
        if (motorLevel || (settling && a.time-motorStopped<65u)) {
            gestures.suppress(a.time);
            continue;
        }
        settling=false;
        auto event=gestures.update(state,a,touching);
        if (event!=kit::Gesture::None) {
            lastAction=state.now;
            redraw=true;
            lastGesture=event;
            ++eventCount;
        }
        bool home=state.page==Page::Home && !dimmed;
        if (state.focus.alert || (!home && state.page!=Page::Level)) continue;
        // Pre-fill the filter on Home so a stationary unit is ready when
        // Level opens. Don't run an existing comparison in the background.
        if (!home || !state.slope.locked()) {
            state.slope.sample(a.time,a.x,a.y,a.z,a.speed);
            if (state.matching() && (a.speed>18.f || state.highlightMatch())) lastAction=state.now;
        }
        if (home && !state.prefs.isTerminal()) continue;
        float x=atan2f(-a.x,hypotf(a.y,a.z))*57.29578f;
        float y=atan2f(a.y,hypotf(a.x,a.z))*57.29578f;
        if (a.time-previous<120) { x=0.78f*state.x+0.22f*x; y=0.78f*state.y+0.22f*y; }
        previous=a.time;
        state.tilt(x,y);
        if (home && a.time-dashboardAt>=150) { redraw=true; dashboardAt=a.time; }
    }
}

void input() {
    const auto& t=M5.Touch.getDetail();
    uint8_t pads=M5.BtnA.isPressed() | (M5.BtnB.isPressed()<<1) | (M5.BtnC.isPressed()<<2);
    // The strip is also reported as a touch. Split in physical coordinates,
    // before applying the rotation for the visible panel.
    bool tap=t.wasPressed() && M5.Touch.getTouchPointRaw().y<240 && t.y>=0 && t.y<240;
    if (state.drag.active) {
        if (!t.isPressed() || M5.Touch.getCount()!=1 || pads || dimmed ||
            M5.Touch.getTouchPointRaw().y>=240) {
            state.touchUp();
            redraw=true;
        } else {
            const auto point=kit::logicalTouch(t.x,t.y,state.rotation());
            int before=state.focus.minutes;
            state.touchMove(point.x,point.y);
            if (before!=state.focus.minutes || !state.drag.active) redraw=true;
            lastAction=state.now;
        }
    }
    if (!tap && !pads && !state.pad.mask) return;
    bool screen=false;
    for (int i=0;i<M5.Touch.getCount();++i) {
        if (M5.Touch.getDetail(i).isPressed() && M5.Touch.getTouchPointRaw(i).y<240) screen=true;
    }
    auto before=state.prefs.packed();
    auto previous=state.shortcuts.packed();
    bool pending=state.pad.pending();
    bool panelTap=tap && !dimmed && !pads && !state.pad.mask;
    lastAction=state.now;
    state.updatePads(pads,dimmed || screen);
    if (panelTap) {
        const auto point=kit::logicalTouch(t.x,t.y,state.rotation());
        state.touchDown(point.x,point.y);
    }
    if (tap || pending!=state.pad.pending()) redraw=true;
    auto after=state.prefs.packed();
    auto shortcuts=state.shortcuts.packed();
    if (before!=after && (!haveStorage || storage.putUInt(prefsKey,after)!=sizeof(after)))
        Serial.println("Pocket Kit could not save preferences.");
    if (previous!=shortcuts && (!haveStorage || storage.putUShort(shortcutsKey,shortcuts)!=sizeof(shortcuts)))
        Serial.println("Pocket Kit could not save shortcuts.");
}

void powerAndAlert() {
    if (state.focus.alert && !alarmAt) {
        alarmAt=lastAction=state.now;
        redraw=true;
    } else if (!state.focus.alert) alarmAt=0;
    bool buzz=state.prefs.vibration && alarmAt && state.now-alarmAt<1150 && (state.now-alarmAt)%420<170;
    uint8_t target=buzz ? 180 : state.hapticLevel();
    if (target!=motorLevel) {
        // An enable can partially succeed. Always schedule a stop, and
        // retry a failed disable on the next loop.
        const bool ok=M5.Power.setVibration(target);
        if (target || ok) motorLevel=target;
        if (!motorLevel) { motorStopped=millis(); settling=true; }
    }
    bool idle=state.prefs.shouldDim(state.now-lastAction);
    uint8_t brightness=state.highlightMatch() ? 255 : idle ? 24 : state.prefs.brightness * 255 / 100;
    if (M5.Display.getBrightness()!=brightness) M5.Display.setBrightness(brightness);
    if (idle!=dimmed) { dimmed=idle; redraw=true; }
}

void battery() {
    static uint32_t batteryAt=0;
    if (!batteryAt || state.now-batteryAt>20000) {
        state.battery=M5.Power.getBatteryLevel();
        batteryAt=state.now;
    }
}

void paint() {
    static uint32_t last=0;
    bool moving = !dimmed && (state.pad.pending() || state.page==Page::Level || state.page==Page::Watch || state.rollLeft);
    if (!redraw && state.now-last<(moving ? 36u : 250u)) return;
    const int turns=state.rotation();
    using Pixel=lgfx::swap565_t;
    auto* pixels=static_cast<Pixel*>(canvas.getBuffer());
    if (state.portrait()) {
        kit::draw(portrait,state);
        kit::blitPortrait(pixels,static_cast<const Pixel*>(portrait.getBuffer()),turns);
    } else {
        kit::draw(canvas,state);
        if (turns==2) std::reverse(pixels,pixels+320*240);
    }
    canvas.pushSprite(0,0);
    ++frames;
    redraw=false;
    last=state.now;
}
} // namespace

void setup() {
    auto cfg=M5.config();
    cfg.internal_mic=false;
    cfg.internal_spk=false;
    M5.begin(cfg);
    Serial.setRxBufferSize(4096);
    Serial.begin(115200);
    if (M5.Display.width()!=320) M5.Display.setRotation(1);
    canvas.setPsram(true);
    canvas.setColorDepth(16);
    if (!canvas.createSprite(320,240)) {
        M5.Display.println("Pocket Kit needs PSRAM.");
        while (true) delay(1000);
    }
    state.tick(millis());
    state.rng=esp_random();
    portrait.setPsram(true);
    portrait.setColorDepth(16);
    bus=xSemaphoreCreateMutex();
    samples=xQueueCreate(16,sizeof(kit::Sample));
    state.imu=M5.Imu.isEnabled() && bus && samples && portrait.createSprite(240,320);
    auto dt=M5.Rtc.getDateTime();
    if (dt.isValid()) state.setClock(dt.date.year,dt.date.month,dt.date.date,
                                    dt.time.hours,dt.time.minutes,dt.time.seconds);
    loadStorage();
    if (state.imu && xTaskCreatePinnedToCore(readSensor,"motion",4096,nullptr,2,nullptr,
                                           xPortGetCoreID())!=pdPASS) state.imu=false;
    market_wifi::start(network);
    lastAction=state.now;
}

void loop() {
    if (state.imu) xSemaphoreTake(bus,portMAX_DELAY);
    M5.update();
    state.tick(millis());
    motion();
    input();
    powerAndAlert();
    pollFeed();
    battery();
    if (state.imu) xSemaphoreGive(bus);
    paint();
    delay(5);
}
