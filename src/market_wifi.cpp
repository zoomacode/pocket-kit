#include "market_wifi.hpp"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <atomic>
#include <esp_http_client.h>
#include <esp_sntp.h>
#include <esp_wifi.h>

// Arduino's WiFiClientSecure shadows the IDF esp_crt_bundle.h with a different
// API. Use the native IDF bundle already linked into the ESP32 framework.
extern "C" esp_err_t esp_crt_bundle_attach(void* conf);

namespace market_wifi {
namespace {
constexpr size_t bodyCapacity = 48 * 1024;
constexpr time_t minClock = 1700000000;

// One producer (the UI) and one worker. An operation owns the mailbox until
// delivery or cancellation has been acknowledged. Only the worker changes
// radio configuration and waits for a scan, connection or quote.
enum class State { Starting, Idle, Fetching, Ready, Failed,
                   Scanning, Joining, Forgetting, SetupReady, Accepted, Cancelled };
using Code = kit::WifiResult::Code;
std::atomic<State> state{State::Starting};
std::atomic<bool> configured{false};
TaskHandle_t worker;
kit::Network saved, candidate;
kit::WifiResult result;
char ticker[13];
int slot;
bool monthly;
char reply[1450];
uint32_t finished;

bool price(double n) {
    return n >= 0.000001 && n < 1e9;
}

bool chart(char* body, size_t length) {
    // Decode only what the USB protocol uses, in place in the response buffer.
    StaticJsonDocument<512> filter;
    JsonObject keep = filter["chart"]["result"][0].to<JsonObject>();
    keep["meta"]["currency"] = true;
    keep["meta"]["regularMarketTime"] = true;
    keep["meta"]["regularMarketPrice"] = true;
    keep["meta"]["chartPreviousClose"] = true;
    keep["timestamp"] = true;
    keep["indicators"]["quote"][0]["close"] = true;
    // A full 24-hour session at five-minute intervals has 288 bars.
    constexpr unsigned maxBars = 320;
    DynamicJsonDocument doc(2 * JSON_ARRAY_SIZE(maxBars) + 1024);
    if (deserializeJson(doc, body, length, DeserializationOption::Filter(filter))) return false;

    JsonObject result = doc["chart"]["result"][0];
    JsonObject meta = result["meta"];
    const char* currency = meta["currency"] | "";
    uint32_t stamp = meta["regularMarketTime"];
    double last = meta["regularMarketPrice"], base = meta["chartPreviousClose"];
    if (!stamp || !price(last) || !price(base) || strlen(currency) != 3 ||
        strspn(currency, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != 3) return false;

    JsonArray closes = result["indicators"]["quote"][0]["close"];
    JsonArray timestamps = result["timestamp"];
    if (closes.size() != timestamps.size()) return false;
    double values[maxBars];
    uint32_t times[maxBars];
    unsigned count = 0;
    auto nextTime = timestamps.begin();
    for (JsonVariant v : closes) {
        JsonVariant t = *nextTime;
        ++nextTime;
        if (v.isNull() || t.isNull()) continue;
        if (count == maxBars || !price(v.as<double>()) || !t.as<uint32_t>()) return false;
        times[count] = t.as<uint32_t>();
        values[count++] = v.as<double>();
    }
    if (!count) return false;

    int pos = snprintf(reply, sizeof(reply), "Q|%d|%s|%s|%s|%lu|%.6f|%.2f|",
                       slot, ticker, currency, monthly ? "1M" : "1D",
                       (unsigned long)stamp, last, (last / base - 1) * 100);
    if (pos < 0 || pos >= int(sizeof(reply))) return false;
    auto append = [&](const char* fmt, auto... args) {
        int n = snprintf(reply + pos, sizeof(reply) - pos, fmt, args...);
        if (n < 0 || pos + n >= int(sizeof(reply))) return false;
        pos += n;
        return true;
    };
    // Select once so the two lists stay aligned, including both endpoints.
    unsigned samples = count < 40 ? count : 40;
    unsigned selected[40];
    for (unsigned i = 0; i < samples; ++i) {
        selected[i] = count <= 40 ? i : (i * (count - 1) + 19) / 39;
        if (!append("%s%.6f", i ? "," : "", values[selected[i]])) return false;
    }
    for (unsigned i = 0; i < samples; ++i) {
        if (!append("%s%lu", i ? "," : "|", (unsigned long)times[selected[i]])) return false;
    }
    return true;
}

bool fetch(char* body) {
    String symbol(ticker);
    symbol.replace("^", "%5E");
    symbol.replace("=", "%3D");
    char url[128];
    snprintf(url, sizeof(url), "https://query1.finance.yahoo.com/v8/finance/chart/%s?%s",
             symbol.c_str(), monthly ? "range=1mo&interval=1d" : "range=1d&interval=5m");
    esp_http_client_config_t config{};
    config.url = url;
    config.user_agent = "Mozilla/5.0 Core2";
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = 6000;
    auto client = esp_http_client_init(&config);
    if (!client) return false;
    int bytes = 0;
    if (esp_http_client_open(client, 0) == ESP_OK &&
        esp_http_client_fetch_headers(client) >= 0 &&
        esp_http_client_get_status_code(client) == 200) {
        bytes = esp_http_client_read_response(client, body, bodyCapacity);
        if (!esp_http_client_is_complete_data_received(client)) bytes = 0;
    }
    esp_http_client_cleanup(client);
    return bytes > 0 && chart(body, bytes);
}

bool supported(wifi_auth_mode_t auth) {
    return auth==WIFI_AUTH_WPA_PSK || auth==WIFI_AUTH_WPA2_PSK ||
           auth==WIFI_AUTH_WPA_WPA2_PSK || auth==WIFI_AUTH_WPA3_PSK ||
           auth==WIFI_AUTH_WPA2_WPA3_PSK;
}

bool storeNetwork(const kit::Network& net) {
    Preferences storage;
    if (!storage.begin("pocket-kit",false)) return false;
    bool ok = *net.ssid ? storage.putBytes("network",&net,sizeof(net))==sizeof(net)
                        : !storage.isKey("network") || storage.remove("network");
    storage.end();
    return ok;
}

void resumeSaved(bool replace=false) {
    if (replace) {
        WiFi.setAutoReconnect(false);
        WiFi.disconnect(false,true);
    }
    if (*saved.ssid) {
        WiFi.setAutoReconnect(true);
        if (replace || !WiFi.isConnected()) WiFi.begin(saved.ssid,saved.password);
    } else {
        WiFi.setAutoReconnect(false);
        WiFi.mode(WIFI_OFF);
    }
}

Code findNetworks() {
    // Keep an established connection, but suspend attempts to rejoin an
    // unavailable network while the radio is scanning.
    WiFi.setAutoReconnect(false);
    if (*saved.ssid && !WiFi.isConnected()) {
        WiFi.disconnect();
        delay(80);
    }
    if (state==State::Cancelled || !WiFi.enableSTA(true)) return Code::ScanFailed;
    // Wait on the network worker only. Arduino owns the AP list until the
    // scan-complete callback has finished copying the driver's results.
    const int count=WiFi.scanNetworks(false,false,false,160);
    for (int i=0;i<count && state!=State::Cancelled;++i) {
        const auto* ap=static_cast<const wifi_ap_record_t*>(WiFi.getScanInfoByIndex(i));
        if (!ap) continue;
        char name[33]{};
        memcpy(name,ap->ssid,sizeof(name)-1);
        result.add(name,ap->rssi,supported(ap->authmode));
    }
    WiFi.scanDelete();
    return count<0 ? Code::ScanFailed : Code::Scanned;
}

Code testConnection() {
    if (!*candidate.ssid || candidate.ssid[32] || candidate.password[63] ||
        strlen(candidate.password)<8) return Code::JoinFailed;
    WiFi.setAutoReconnect(false);
    // Drop even an existing connection to the same SSID so a changed password
    // has to authenticate. persistent(false) keeps this trial entirely in RAM.
    WiFi.disconnect();
    uint32_t start=millis();
    while (WiFi.isConnected() && millis()-start<1000 && state!=State::Cancelled) delay(30);
    if (state==State::Cancelled || WiFi.isConnected()) return Code::JoinFailed;
    WiFi.begin(candidate.ssid,candidate.password);
    start=millis();
    while (state!=State::Cancelled && millis()-start<15000) {
        if (WiFi.isConnected()) {
            wifi_ap_record_t ap{};
            if (esp_wifi_sta_get_ap_info(&ap)==ESP_OK && supported(ap.authmode) &&
                !strncmp(reinterpret_cast<const char*>(ap.ssid),candidate.ssid,sizeof(ap.ssid))) {
                if (state==State::Cancelled) break;
                return Code::Joined;
            }
        }
        delay(80);
    }
    return Code::JoinFailed;
}

void setupRequest(State job) {
    if (job==State::Scanning) result.code=findNetworks();
    else if (job==State::Joining) result.code=testConnection();
    else if (job==State::Forgetting) result.code=Code::Forgotten;

    // Leave the candidate untouched until the UI accepts or cancels it.
    State expected=job;
    if (job!=State::Cancelled && state.compare_exchange_strong(expected,State::SetupReady)) {
        while (state==State::SetupReady) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    }
    bool accepted=state==State::Accepted;
    bool wrote=result.code==Code::Joined || result.code==Code::Forgotten;
    if (wrote && accepted) {
        saved=result.code==Code::Joined ? candidate : kit::Network{};
        configured=bool(*saved.ssid);
    }
    bool undoTrial=job==State::Joining && !(accepted && result.code==Code::Joined);
    resumeSaved(undoTrial || (accepted && result.code==Code::Forgotten));
    candidate={};
    result={};
    state=State::Idle;
}

void syncClock() {
    // Keep the user's timezone intact while synchronizing UTC for TLS.
    if (!esp_sntp_enabled()) {
        esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "pool.ntp.org");
        esp_sntp_setservername(1, "time.google.com");
        esp_sntp_init();
    }
}

void run(void*) {
    WiFi.persistent(false);
    WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);
    resumeSaved();
    uint32_t retried=millis();
    state=State::Idle;
    for (;;) {
        // Never block provisioning on the previous network being available.
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000));
        State job=state.load();
        if (job==State::Scanning || job==State::Joining ||
            job==State::Forgetting || job==State::Cancelled) {
            setupRequest(job);
            retried=millis();
            continue;
        }
        if (*saved.ssid && WiFi.isConnected()) syncClock();
        else if (*saved.ssid && millis()-retried>=30000) {
            resumeSaved();
            retried=millis();
        }
        if (job!=State::Fetching) continue;
        char* body = static_cast<char*>(ps_malloc(bodyCapacity));
        bool ok = body && fetch(body);
        free(body);
        finished = millis();
        state = ok ? State::Ready : State::Failed;
    }
}
} // namespace

void start(const kit::Network& net) {
    if (worker) return;
    saved=net;
    configured=bool(*net.ssid);
    if (xTaskCreate(run,"market",12288,nullptr,1,&worker)!=pdPASS) worker=nullptr;
}

static bool submit(State job, const kit::Network& net={}) {
    if (!worker) {
        if (state!=State::Starting) return false;
        result.code=job==State::Joining ? Code::JoinFailed :
                    job==State::Forgetting ? Code::ForgetFailed : Code::ScanFailed;
        state=State::SetupReady;
        return true;
    }
    State current=state.load();
    if (current!=State::Idle && current!=State::Failed) return false;
    candidate=net;
    state=job;
    xTaskNotifyGive(worker);
    return true;
}

bool scan() { return submit(State::Scanning); }
bool join(const kit::Network& net) { return submit(State::Joining,net); }
bool forget() { return submit(State::Forgetting); }

bool setupBusy() {
    State current=state.load();
    return current==State::Scanning || current==State::Joining || current==State::Forgetting ||
           current==State::SetupReady || current==State::Accepted || current==State::Cancelled;
}

void cancel() {
    State current=state.load();
    if (current!=State::Scanning && current!=State::Joining &&
        current!=State::Forgetting && current!=State::SetupReady) return;
    state=worker ? State::Cancelled : State::Starting;
    if (worker) xTaskNotifyGive(worker);
}

bool poll(kit::WifiResult& out) {
    if (state!=State::SetupReady) return false;
    // The UI processes Back before polling. Commit only a result it is about
    // to accept, so cancellation never requires rolling back a flash write.
    if (result.code==Code::Joined && !storeNetwork(candidate)) result.code=Code::SaveFailed;
    if (result.code==Code::Forgotten && !storeNetwork({})) result.code=Code::ForgetFailed;
    out=result;
    state=worker ? State::Accepted : State::Starting;
    if (worker) xTaskNotifyGive(worker);
    return true;
}

bool request(const char* symbol, int index, bool month) {
    State s = state.load();
    if (!worker || !configured || (s != State::Idle && s != State::Failed) || millis() - finished < 1000 ||
        !WiFi.isConnected() || time(nullptr) < minClock) return false;
    if (!symbol || !*symbol || index < 0 || index >= 12 || strlen(symbol) >= sizeof(ticker) ||
        symbol[strspn(symbol, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789^.=-")]) return false;
    strcpy(ticker, symbol);
    slot = index;
    monthly = month;
    state = State::Fetching;
    xTaskNotifyGive(worker);
    return true;
}

bool receive(char* line, size_t len) {
    if (state != State::Ready || !line || len <= strlen(reply)) return false;
    strcpy(line, reply);
    state = State::Idle;
    return true;
}

const char* status() {
    if (!worker || !configured) return "USB only";
    if (state == State::Starting || !WiFi.isConnected()) return "Connecting";
    if (time(nullptr) < minClock) return "Sync clock";
    if (state == State::Failed) return "Fetch failed";
    return "WiFi";
}
} // namespace market_wifi
