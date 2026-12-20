#include "market_wifi.hpp"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <atomic>
#include <esp_http_client.h>
#include <esp_sntp.h>

// Arduino's WiFiClientSecure shadows the IDF esp_crt_bundle.h with a different
// API. Use the native IDF bundle already linked into the ESP32 framework.
extern "C" esp_err_t esp_crt_bundle_attach(void* conf);

namespace market_wifi {
namespace {
constexpr size_t bodyCapacity = 48 * 1024;
constexpr time_t minClock = 1700000000;

// One mailbox, owned by the UI except while the network task is fetching.
enum class State { Starting, Idle, Fetching, Ready, Failed };
std::atomic<State> state{State::Starting};
TaskHandle_t worker;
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

void run(void* arg) {
    auto net = static_cast<const kit::Network*>(arg);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);
    WiFi.begin(net->ssid, net->password);
    while (!WiFi.isConnected()) delay(250);
    // Keep the user's timezone intact while synchronizing UTC for TLS.
    if (!esp_sntp_enabled()) {
        esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "pool.ntp.org");
        esp_sntp_setservername(1, "time.google.com");
        esp_sntp_init();
    }
    state = State::Idle;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        char* body = static_cast<char*>(ps_malloc(bodyCapacity));
        bool ok = body && fetch(body);
        free(body);
        finished = millis();
        state = ok ? State::Ready : State::Failed;
    }
}
} // namespace

void start(kit::Network& net) {
    if (!worker && *net.ssid) xTaskCreate(run, "market", 12288, &net, 1, &worker);
}

bool request(const char* symbol, int index, bool month) {
    State s = state.load();
    if ((s != State::Idle && s != State::Failed) || millis() - finished < 1000 ||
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
    if (!worker) return "USB only";
    if (state == State::Starting || !WiFi.isConnected()) return "Connecting";
    if (time(nullptr) < minClock) return "Sync clock";
    if (state == State::Failed) return "Fetch failed";
    return "WiFi";
}
} // namespace market_wifi
