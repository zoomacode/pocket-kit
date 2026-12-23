#pragma once
#include <cstdint>

namespace kit {

// Only the light output changes. The clock keeps advancing beneath the effect.
struct DigitFlicker {
    uint32_t seed=0x7af324d1u;
    uint32_t wait=20000, age=0, relight=0;
    int digits=0, first=-1, second=-1;

    uint32_t next() {
        seed=seed*1664525u+1013904223u;
        return seed>>8;
    }
    bool active() const { return relight!=0; }
    void advance(uint32_t elapsed,int count) {
        if (count!=digits) {
            digits=count;
            relight=0;
            wait=20000;
            return;
        }
        if (!digits) return;
        if (active()) {
            if (elapsed<relight+320-age) {
                age+=elapsed;
                return;
            }
            relight=0;
            wait=20000;
            return;
        }
        // After 20 quiet seconds each second has an independent 1% chance.
        // This averages about two minutes with no scheduled deadline.
        while (elapsed>=wait) {
            elapsed-=wait;
            wait=1000;
            if (next()%100) continue;
            first=next()%digits;
            second=next()%3 ? -1 : (first+1+int(next()%(digits-1)))%digits;
            age=0;
            relight=1010+next()%300;
            return;
        }
        wait-=elapsed;
    }
    int power(int digit) const {
        if (!active() || (digit!=first && digit!=second)) return 100;
        // Two weak contacts lose power slightly out of step. Leave a dark
        // interval long enough to see the unlit electrodes behind the glass.
        int ms=int(age)-(digit==second ? 110 : 0);
        if (ms<0) return 100;
        if (ms<130) return 18;
        if (ms<325) return 100;
        if (ms<470) return 0;
        if (ms<645) return 74;
        if (ms<int(relight)) return 0;
        if (ms<int(relight)+90) return 32;
        if (ms<int(relight)+190) return 72;
        return 100;
    }
};
} // namespace kit
