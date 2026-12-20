# Pocket Kit type

The device and SDL preview share pre-rendered glyphs. The 13–24 px sizes cover printable ASCII. The 37 and 52 px sizes cover the digits and punctuation used by timers. Each pixel uses four bits of coverage, blended onto the RGB565 canvas at draw time.

* `inter.hpp` provides [Inter](https://github.com/google/fonts/tree/main/ofl/inter) with tabular digits in `kit::type`. Copyright 2020 The Inter Project Authors. See [OFL.txt](OFL.txt).
* `mono.hpp` provides [JetBrains Mono](https://github.com/google/fonts/tree/main/ofl/jetbrainsmono) in `kit::type::mono`. Copyright 2020 The JetBrains Mono Project Authors. See [OFL-mono.txt](OFL-mono.txt).

Both fonts and their derived glyphs are licensed under the SIL Open Font License 1.1. Include the corresponding licenses with redistributions.

JetBrains Mono uses a fixed horizontal advance for each size. Multiply the string length by that advance to get its width in pixels.

| Face | Size (px) | Weight | Advance (px) |
| --- | ---: | ---: | ---: |
| legend | 13 | 500 | 7 |
| small | 14 | 450 | 8 |
| label | 16 | 500 | 9 |
| bold | 17 | 550 | 10 |
| title | 24 | 500 | 14 |
| big | 37 | 500 | 22 |
| giant | 52 | 460 | 31 |

## Optional regeneration

Regular builds use the supplied headers. To change a size or weight, edit `interSizes` or `monoSizes` in `tools/make_fonts.cpp`. Run the following from the project root on a Mac with the Xcode command line tools.

```sh
brew install freetype harfbuzz pkg-config
mkdir -p build/fonts
curl -fLsS 'https://raw.githubusercontent.com/google/fonts/main/ofl/inter/Inter%5Bopsz,wght%5D.ttf' -o build/fonts/Inter.ttf
curl -fLsS 'https://raw.githubusercontent.com/google/fonts/main/ofl/jetbrainsmono/JetBrainsMono%5Bwght%5D.ttf' -o build/fonts/JetBrainsMono.ttf
shasum -a 256 build/fonts/Inter.ttf build/fonts/JetBrainsMono.ttf
```

Compare the SHA-256 checksums against these source files. A newer source or different rasterizer can change glyphs and spacing.

```text
29160a80ff49ddcab2c97711247e08b1fab27a484a329ce8b813d820dc559031  build/fonts/Inter.ttf
48715a42ec242c21e9f02692891e147d022299a52e48d5e413e1a942193ffeda  build/fonts/JetBrainsMono.ttf
```

Compile the generator once and run the generation command for each font you changed.

```sh
c++ -std=c++17 -O2 tools/make_fonts.cpp $(pkg-config --cflags --libs freetype2 harfbuzz) -o build/fonts/generate
build/fonts/generate build/fonts/Inter.ttf > build/fonts/inter.hpp && mv build/fonts/inter.hpp include/fonts/inter.hpp
build/fonts/generate --mono build/fonts/JetBrainsMono.ttf > build/fonts/mono.hpp && mv build/fonts/mono.hpp include/fonts/mono.hpp
make test simulator firmware
build/pocket --screens build/screens < /dev/null
```

Inspect the output at 320×240. To include cached market data in the screenshots, use `build/feed.txt` as input and keep the resulting images private.
