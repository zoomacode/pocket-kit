#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace kit {

constexpr int maxSymbols = 12;
constexpr int maxPoints = 40;
constexpr int rows = 5;
using Symbol = char[13];

struct Quote {
    uint32_t stamp = 0;
    char currency[4] = {};
    float price = 0, change = 0;
    int count = 0;
    float points[maxPoints] = {};
    uint32_t times[maxPoints] = {};
};

struct Clock {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    uint32_t fraction = 0;

    int monthDays() const {
        static const int lengths[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
        return lengths[month] + (month == 2 && year % 4 == 0);
    }

    bool valid() const {
        return year >= 2024 && year < 2100 && month >= 1 && month <= 12 &&
               day >= 1 && day <= monthDays() && hour >= 0 && hour < 24 &&
               minute >= 0 && minute < 60 && second >= 0 && second < 60;
    }

    void advance(uint32_t ms) {
        if (!valid()) return;
        uint64_t elapsed = uint64_t(ms) + fraction;
        fraction = elapsed % 1000;
        if (elapsed < 1000) return;
        unsigned total = hour * 3600 + minute * 60 + second + elapsed / 1000;
        hour = total / 3600 % 24;
        minute = total / 60 % 60;
        second = total % 60;
        day += total / 86400;
        while (day > monthDays()) {
            day -= monthDays();
            if (++month > 12) { month = 1; ++year; }
        }
    }
};

// Split in place, rejecting extra or missing fields instead of truncating them.
inline int split(char* text, char delim, char** fields, int limit) {
    int n = 0;
    while (text && n < limit) {
        char* next = strchr(text, delim);
        if (next) *next++ = 0;
        if (!*text) return -1;
        fields[n++] = text;
        text = next;
    }
    return text ? -1 : n;
}

inline bool number(const char* s, float& dst, float lo, float hi) {
    char* end;
    float v = strtof(s, &end);
    if (end == s || *end || !std::isfinite(v) || v < lo || v > hi) return false;
    dst = v;
    return true;
}

struct Markets {
    Symbol names[maxSymbols] = {"VOO","QQQ","DIA","IWM","GLD"};
    int size = 5, first = 0, selected = 0, range = 0, cursor = -1;
    Quote quotes[maxSymbols][2];
    double shares[maxSymbols] = {};
    int holdingCount = 0, groupRange = 1, valueCursor = -1;
    bool chartFromGroup = false, fiveDays = false;

    bool positions(char* pairs) {
        double next[maxSymbols] = {};
        char* fields[maxSymbols];
        int n = !strcmp(pairs, "-") ? 0 : split(pairs, ',', fields, maxSymbols);
        if (n < 0) return false;
        for (int j=0; j<n; ++j) {
            char* sep=strrchr(fields[j], '=');
            if (!sep) return false;
            *sep++=0;
            int index=0;
            while (index<size && strcmp(names[index],fields[j])) ++index;
            if (index==size || next[index]) return false;
            char* end;
            next[index]=strtod(sep,&end);
            if (*end || !(next[index]>0 && next[index]<=1e9)) return false;
        }
        if (memcmp(shares,next,sizeof(next))) valueCursor=-1;
        memcpy(shares,next,sizeof(next));
        holdingCount=n;
        return true;
    }
    uint32_t received[maxSymbols][2] = {};
    uint32_t lastSync = 0;
    const char* status = "USB only";
    int lastIndex = -1, lastRange = -1;

    bool configure(const char* symbols) {
        if (strlen(symbols) >= maxSymbols * sizeof(Symbol)) return false;
        char buf[maxSymbols * sizeof(Symbol)];
        strcpy(buf, symbols);
        char* items[maxSymbols];
        int n = split(buf, ',', items, maxSymbols);
        if (n < 1) return false;
        for (int i = 0; i < n; ++i) {
            size_t len = strlen(items[i]);
            if (len >= sizeof(Symbol) ||
                strspn(items[i], "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.^-=") != len) return false;
            for (int j = 0; j < i; ++j) if (!strcmp(items[j], items[i])) return false;
        }
        bool changed = n != size;
        for (int i = 0; i < n; ++i) {
            if (strcmp(names[i], items[i])) {
                changed=true;
                strcpy(names[i], items[i]);
                quotes[i][0] = quotes[i][1] = Quote{};
                received[i][0] = received[i][1] = 0;
                if (selected == i) cursor = -1;
            }
        }
        if (changed) {
            memset(shares,0,sizeof(shares));
            holdingCount=0;
            valueCursor=-1;
        }
        size = n;
        if (selected >= size) { selected = 0; cursor = -1; }
        if (first >= size) first = 0;
        return true;
    }

    bool ingest(const char* line, Clock& clock, uint32_t now) {
        char buf[1450];
        if (!line || strlen(line) >= sizeof(buf)) return false;
        strcpy(buf, line);
        char* f[10];
        int fields = split(buf, '|', f, 10);
        if (fields == 2 && !strcmp(f[0],"H")) return strlen(line)<512 && positions(f[1]);
        if (fields == 5 && !strcmp(f[0], "T")) {
            Clock t;
            char extra;
            int n = 1;
            for (char* p = f[4]; *p; ++p) n += *p == ',';
            char expected[5];
            snprintf(expected, sizeof(expected), "%d", n);
            if (strlen(f[1]) != 8 || strlen(f[2]) != 10 ||
                sscanf(f[1], "%2d:%2d:%2d%c", &t.hour, &t.minute, &t.second, &extra) != 3 ||
                sscanf(f[2], "%4d-%2d-%2d%c", &t.year, &t.month, &t.day, &extra) != 3 ||
                !t.valid() || strcmp(expected, f[3]) || !configure(f[4])) return false;
            clock = t;
            lastSync = now ? now : UINT32_MAX;
            return true;
        }
        if ((fields != 9 && fields != 10) || strcmp(f[0],"Q")) return false;
        char* end;
        unsigned long i = strtoul(f[1], &end, 10);
        if (*end || i >= unsigned(size) || strcmp(names[i], f[2])) return false;
        int r = !strcmp(f[4],"1M");
        if (!r && strcmp(f[4],"1D")) return false;
        Quote q;
        unsigned long stamp = strtoul(f[5], &end, 10);
        if (*end || stamp < 946684800UL || stamp > 4102444800UL ||
            stamp < quotes[i][r].stamp || strlen(f[3]) != 3 ||
            strspn(f[3], "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != 3) return false;
        q.stamp = stamp;
        strcpy(q.currency, f[3]);
        if (!number(f[6], q.price, 0.000001f, 1e9f) ||
            !number(f[7], q.change, -100, 1e9f)) return false;
        char* samples[maxPoints];
        q.count = split(f[8], ',', samples, maxPoints);
        if (q.count < 1) return false;
        for (int j = 0; j < q.count; ++j)
            if (!number(samples[j], q.points[j], 0.000001f, 1e9f)) return false;
        if (fields == 10) {
            if (split(f[9], ',', samples, maxPoints) != q.count) return false;
            for (int j=0; j<q.count; ++j) {
                unsigned long t=strtoul(samples[j], &end, 10);
                if (*end || t<946684800UL || t>4102444800UL || (j && t<q.times[j-1])) return false;
                q.times[j]=t;
            }
        }
        quotes[i][r] = q;
        if (int(i) == selected && r == range && cursor >= q.count) cursor = -1;
        received[i][r] = now ? now : UINT32_MAX;
        lastIndex = i;
        lastRange = r;
        return true;
    }

    bool usb(uint32_t now) const { return lastSync && now - lastSync < 16000; }
    bool fresh(int i, int r, uint32_t now) const {
        return received[i][r] && now - received[i][r] < 600000;
    }
    void cycle() {
        first = (first + rows >= size) ? 0 : first + rows;
    }
};
} // namespace kit
