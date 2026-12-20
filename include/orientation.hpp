#pragma once

#include <cmath>
#include <cstdint>

namespace kit {

// Quarter turns clockwise as seen by the user. M5Unified reports +X to
// the right, +Y at the top, and +Z out through the glass, in units of g.
struct Orientation {
    int candidate=-1, stable=0;
    uint32_t since=0, last=0;

    // Return a new orientation only after a continuous, upright hold.
    int sample(uint32_t now, float x, float y, float z, float speed) {
        float g2=x*x+y*y+z*z;
        int q=-1;
        if (g2>0.70f && g2<1.36f && std::fabs(z)<0.64f && speed<65.f) {
            if (std::fabs(x)>0.72f && std::fabs(y)<0.42f) q=x<0 ? 1 : 3;
            if (std::fabs(y)>0.72f && std::fabs(x)<0.42f) q=y>0 ? 0 : 2;
        }
        if (candidate!=q || now-last>175u) { candidate=q; since=now; }
        last=now;
        if (q<0 || q==stable || now-since<340u) return -1;
        stable=q;
        return q;
    }
};

// A face-up rest arms one deliberate side tilt. Do not treat standing
// the device up, a flick while walking or a diagonal lean as a desk tilt.
struct DeskTilt {
    bool armed=false;
    int side=0;
    uint32_t since=0, last=0;
    void reset() { *this=DeskTilt{}; }
    int sample(uint32_t now, float x, float y, float z, float speed) {
        if (now-last>160) reset();
        last=now;
        float g2=x*x+y*y+z*z;
        if (z<0.69f || std::fabs(y)>0.33f || g2<0.70f || g2>1.34f || speed>190) {
            reset();
            return 0;
        }
        bool still=speed<32;
        if (!armed) {
            if (!still || std::fabs(x)>0.15f || std::fabs(y)>0.2f || z<0.88f) side=0;
            else if (!side) { side=1; since=now; }
            else if (now-since>=450u) { armed=true; side=0; }
            return 0;
        }
        int dir=still && std::fabs(x)>0.38f ? (x<0 ? 1 : -1) : 0;
        if (dir!=side) { since=now; side=dir; }
        if (!dir || now-since<250u) return 0;
        reset();
        return dir;
    }
};

struct Point { int x, y; };
inline Point logicalTouch(int x,int y,int turns) {
    switch (turns) {
    case 1: return {239-y,x};
    case 2: return {319-x,239-y};
    case 3: return {y,319-x};
    default: return {x,y};
    }
}

// The Core2 panel and its A/B/C touch strip stay in their native orientation.
// Transpose in small tiles to keep the reads from PSRAM close together.
template <typename Pixel>
inline void blitPortrait(Pixel* dst, const Pixel* src, int turns) {
    for (int j=0;j<240;j+=16) for (int i=0;i<320;i+=16) {
        for (int y=j;y<j+16;++y) {
            for (int x=i;x<i+16;++x) {
                auto p=logicalTouch(x,y,turns);
                dst[y*320+x]=src[p.y*240+p.x];
            }
        }
    }
}

} // namespace kit
