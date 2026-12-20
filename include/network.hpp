#pragma once
#include <cstddef>
#include <cstring>

namespace kit {
// UTF-8 bytes travel as hex so SSIDs and passwords may contain field separators.
// USB is a local setup link. Never echo these fields or write them to logs.
struct Network {
    char ssid[33] = {};
    char password[64] = {};

    static bool decode(const char* src, size_t len, char* dest, size_t capacity) {
        if (len%2 || len/2 >= capacity) return false;
        constexpr const char* hex = "0123456789abcdef";
        for (size_t i=0; i<len; i+=2) {
            auto a=strchr(hex,src[i]), b=strchr(hex,src[i+1]);
            if (!a || !b || (a==hex && b==hex)) return false;
            dest[i/2]=char((a-hex)*16+(b-hex));
        }
        dest[len/2]=0;
        return true;
    }

    bool parse(const char* args) {
        const char* divider=strchr(args,'|');
        return divider && divider!=args && decode(args,divider-args,ssid,sizeof(ssid))
            && decode(divider+1,strlen(divider+1),password,sizeof(password))
            && strlen(password)>=8;
    }
};
} // namespace kit
