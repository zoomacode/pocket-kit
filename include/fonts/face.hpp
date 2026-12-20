#pragma once
#include <cstdint>

namespace kit::type {
struct Glyph {
    uint16_t offset, advance64;
    uint8_t width, height;
    int8_t left, top;
};

struct Face {
    const Glyph* glyphs;
    const uint8_t* mask;
    int first, last, baseline;

    const Glyph& operator[](char c) const {
        return glyphs[(c >= first && c <= last) ? c-first : 0];
    }
    int width(const char* text) const {
        int total = 0;
        while (*text) total += (*this)[*text++].advance64;
        return (total+32)/64;
    }
};
} // namespace kit::type
