#pragma once

#include <M5GFX.h>
#include "fonts/inter.hpp"

namespace kit::type {

// Both targets use an unrotated 16-bit M5Canvas. Blend into its actual pixels
// so the same glyphs work over colored tiles, dark panels and bright buttons.
inline void drawGlyph(M5Canvas& d, const Face& face, const Glyph& g, int x, int y, uint32_t color) {
    int w=d.width(), h=d.height();
    auto* pixels=static_cast<lgfx::swap565_t*>(d.getBuffer());
    const uint8_t r=color>>16, green=color>>8, b=color;
    const lgfx::swap565_t solid(r,green,b);
    for (int j=0;j<g.height;++j) {
        if (y+j<0 || y+j>=h) continue;
        auto row=face.mask+g.offset+j*((g.width+1)/2);
        for (int i=0;i<g.width;++i) {
            if (x+i<0 || x+i>=w) continue;
            int a=i&1 ? row[i/2]&15 : row[i/2]>>4;
            if (!a) continue;
            auto& pixel=pixels[(y+j)*w+x+i];
            if (a==15) { pixel=solid; continue; }
            auto mix=[a](int fg,int bg) { return (a*fg+(15-a)*bg+7)/15; };
            pixel.set(mix(r,pixel.R8()),mix(green,pixel.G8()),mix(b,pixel.B8()));
        }
    }
}

inline void drawText(M5Canvas& d, const Face& face, const char* value, int x, int y,
                     uint32_t color, lgfx::textdatum_t align) {
    if (align==lgfx::middle_right) x-=face.width(value);
    if (align==lgfx::middle_center) x-=face.width(value)/2;
    int pen=32;
    while (*value) {
        const auto& g=face[*value++];
        drawGlyph(d,face,g,x+pen/64+g.left,y+face.baseline-g.top,color);
        pen+=g.advance64;
    }
}

} // namespace kit::type
