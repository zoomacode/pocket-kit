#pragma once
#include "fonts/inter.hpp"
#include "markets.hpp"

namespace kit::ui {

// Leave a visible truncation mark. A tap still opens the full symbol.
inline void fitSymbol(Symbol& out, const char* name, int pixels, const type::Face& font=type::legend) {
    std::snprintf(out, sizeof(out), "%s", name);
    for (size_t n=std::strlen(out); n && font.width(out)>pixels; --n) {
        out[n-1]='~';
        out[n]=0;
    }
}

struct LegendEntry {
    Symbol symbol;
    char change[24];

    LegendEntry(const char* name, float percent, const type::Face& font=type::legend) {
        // In a 100 px tile, keep 10 px for the stripe, a 4 px gap and 4 px at right.
        constexpr int space=82;
        if (percent>=1e6f) std::strcpy(change,">999k%");
        else if (percent>=1000) std::snprintf(change,sizeof(change),"+%.0fk%%",percent/1000);
        else {
            std::snprintf(change,sizeof(change),"%+.1f%%",percent);
            if (std::fabs(percent)>=100 ||
                (std::fabs(percent)>=10 && font.width(name)+font.width(change)>space))
                std::snprintf(change,sizeof(change),"%+.0f%%",percent);
        }
        fitSymbol(symbol,name,space-font.width(change),font);
    }
};
} // namespace kit::ui
