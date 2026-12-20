#include <M5GFX.h>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <memory>
#include <poll.h>
#include <stdexcept>
#include <string>
#include <unistd.h>

#include "kit.hpp"
#include "ui.hpp"

namespace {
constexpr int width = 320, height = 240;

void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

// Both directions of portrait are shown upright on the Mac. Keep the canvas
// in logical coordinates so clicks and the device layout use the same pixels.
struct Screen {
    M5Canvas canvas;
    std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> frame{nullptr, SDL_FreeSurface};

    bool resize(const kit::State& state) {
        const bool portrait = state.rotation() % 2 != 0;
        const int w = portrait ? height : width, h = portrait ? width : height;
        if (frame && frame->w == w && frame->h == h) return false;
        canvas.deleteSprite();
        canvas.setColorDepth(16);
        if (!canvas.createSprite(w, h)) throw std::runtime_error("Cannot create canvas");
        frame.reset(SDL_CreateRGBSurfaceWithFormat(0, w, h, 24, SDL_PIXELFORMAT_RGB24));
        check(frame != nullptr);
        return true;
    }

    void render(const kit::State& state) {
        kit::draw(canvas, state);
        // Read the sprite in RGB order. Its internal 565 buffer uses display byte order.
        canvas.readRectRGB(0, 0, frame->w, frame->h, static_cast<uint8_t*>(frame->pixels));
    }
};

// Positive roll lowers the right edge. A pitch of 90 degrees puts the unit
// on its bottom edge. Rotate a unit gravity vector for both sensor views.
void samplePose(kit::State& state, float roll, float pitch, float gyroSpeed = 0) {
    constexpr float rad = 0.01745329252f;
    const float x = -std::sin(roll * rad);
    const float y = std::cos(roll * rad) * std::sin(pitch * rad);
    const float z = std::cos(roll * rad) * std::cos(pitch * rad);
    state.tilt(roll, std::atan2(y, std::hypot(x, z)) / rad);
    if (state.page == kit::Page::Level)
        state.slope.sample(state.now, x, y, z, gyroSpeed);
}

void holdPose(kit::State& state, float roll, float pitch, int milliseconds) {
    for (int t = 0; t < milliseconds; t += 20) {
        state.tick(state.now + 20);
        state.updatePads(0);
        samplePose(state, roll, pitch, t == 0 ? 90.f : 0.f);
    }
}

void snapshots(const std::filesystem::path& dir, kit::State& state) {
    Screen screen;
    std::filesystem::create_directories(dir);
    std::string line;
    while (!isatty(STDIN_FILENO) && std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        state.ingest(line.c_str());
    }
    using kit::Page;
    struct Shot { Page page; const char* name; bool portrait = false, digital = false; };
    const Shot pages[] = {
        {Page::Home, "home"}, {Page::Focus, "focus"}, {Page::Clock, "clock"},
        {Page::Compare, "compare"}, {Page::Value, "value"},
        {Page::Markets, "markets"}, {Page::Chart, "chart"}, {Page::Level, "level"},
        {Page::Watch, "watch"}, {Page::Dice, "dice"},
        {Page::Settings, "settings"}, {Page::Network, "wifi"}, {Page::Motion, "motion"},
        {Page::Buttons, "buttons"},
        {Page::Focus, "portrait-focus", true}, {Page::Watch, "portrait-watch", true},
        {Page::Clock, "portrait-clock", true}, {Page::Clock, "portrait-digital", true, true}
    };
    for (auto skin : {kit::Skin::Terminal, kit::Skin::Amber, kit::Skin::Neon}) {
        const char* prefix = skin == kit::Skin::Terminal ? "" : skin == kit::Skin::Amber ? "amber-" : "neon-";
        auto save = [&](const kit::State& shot, const char* name) {
            screen.resize(shot);
            screen.render(shot);
            auto path = dir / (prefix + std::string(name) + ".bmp");
            check(SDL_SaveBMP(screen.frame.get(), path.c_str()) == 0);
        };
        for (auto [page, name, portrait, digital] : pages) {
            auto shot = state;
            shot.prefs.skin = skin;
            shot.page = page;
            shot.analog = !digital;
            shot.orient(portrait ? 1 : 0);
            if (!portrait && page == Page::Focus) {
                auto holding = shot;
                holding.updatePads(4);
                holding.tick(holding.now + 420);
                holding.updatePads(4);
                save(holding, "holding");

                auto drag = shot;
                drag.touchDown(160, 107);
                drag.touchMove(160, 71);
                save(drag, "focus-drag");

                auto portraitDrag = shot;
                portraitDrag.prefs.turn = kit::TurnMode::Display;
                portraitDrag.orient(1);
                portraitDrag.touchDown(120, 135);
                portraitDrag.touchMove(120, 171);
                save(portraitDrag, "focus-portrait-drag");
            } else if (portrait && page == Page::Focus) {
                shot.focus.running = true;
                shot.focus.advance(8 * 60000 + 43000);
            } else if (portrait && page == Page::Watch) {
                shot.watch.running = true;
                shot.watch.advance(55340);
                shot.watch.splitLap();
                shot.watch.advance(13450);
            }
            if (page == Page::Level) {
                auto edge = shot;
                holdPose(edge, 12.f, 90.f, 800);
                save(edge, "level-edge");
                edge.touchDown(160, 110);
                edge.touchUp();
                save(edge, "slope-lock");
                holdPose(edge, 15.2f, 90.f, 900);
                save(edge, "slope-adjust");
                holdPose(edge, 12.1f, 90.f, 1000);
                save(edge, "slope-match");

                auto back = shot;
                holdPose(back, -4.5f, 7.f, 800);
                back.tap(265, 210);
                holdPose(back, -1.5f, 3.f, 900);
                save(back, "slope-back");
                holdPose(shot, 0.f, 0.f, 800);
            }
            save(shot, name);
        }
    }
}

// Pipe reads can split lines. Never wait for a quote before drawing a frame.
struct Feed {
    pollfd input{isatty(STDIN_FILENO) ? -1 : STDIN_FILENO, POLLIN, 0};
    std::string line;

    void pump(kit::State& state) {
        if (input.fd < 0 || poll(&input, 1, 0) <= 0) return;
        char bytes[8192];
        auto count = read(input.fd, bytes, sizeof(bytes));
        if (count <= 0) {
            input.fd = -1;
            return;
        }
        for (int i = 0; i < count; ++i) {
            if (bytes[i] == '\n') {
                if (line.size() < 1450) state.ingest(line.c_str());
                line.clear();
            } else if (bytes[i] != '\r' && line.size() < 1450) {
                line += bytes[i];
            }
        }
    }
};

void interactive(kit::State& state, const std::filesystem::path& preferences) {
    check(SDL_Init(SDL_INIT_VIDEO) == 0);
    Screen screen;
    int scale = 2, appliedScale = 2, turns = 0;
    auto* window = SDL_CreateWindow("Pocket Kit (2x)", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, width * scale, height * scale, 0);
    check(window);
    auto* renderer = SDL_CreateRenderer(window, -1, 0);
    check(renderer);
    SDL_Texture* texture = nullptr;

    Feed feed;
    uint32_t prior=state.prefs.packed();
    uint16_t priorShortcuts = state.shortcuts.packed();
    uint32_t lastAction=SDL_GetTicks()+1000;
    bool dimmed=false;
    uint8_t pads = 0;
    uint32_t mouseButtons = 0;
    bool touching = false;
    auto endTouch = [&] {
        if (touching) state.touchUp();
        touching = false;
    };
    bool focused = SDL_GetKeyboardFocus() == window;
    auto updatePads = [&] {
        // SDL may synthesize key releases as the window loses focus.
        state.updatePads(pads, dimmed || mouseButtons || !focused || SDL_GetKeyboardFocus() != window);
    };
    bool running = true;
    float x = 0, y = 0;
    while (running) {
        state.tick(SDL_GetTicks() + 1000);
        feed.pump(state);
        const float oldX = x, oldY = y;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = false;
            if (event.type == SDL_WINDOWEVENT) {
                if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    endTouch();
                    focused = false;
                    pads = 0;
                    mouseButtons = 0;
                    updatePads();
                } else if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                    focused = true;
                }
                continue;
            }
            if (event.type == SDL_MOUSEMOTION && touching) {
                if (event.motion.state & SDL_BUTTON_LMASK) {
                    lastAction = state.now;
                    state.touchMove(event.motion.x / scale, event.motion.y / scale);
                } else endTouch();
                continue;
            }
            if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) {
                const uint32_t bit = SDL_BUTTON(event.button.button);
                if (event.type == SDL_MOUSEBUTTONDOWN) {
                    endTouch();
                    touching = focused && !dimmed && !pads && !mouseButtons &&
                               event.button.button == SDL_BUTTON_LEFT;
                    mouseButtons |= bit;
                    lastAction = state.now;
                    if (touching) state.touchDown(event.button.x / scale, event.button.y / scale);
                } else {
                    if (event.button.button == SDL_BUTTON_LEFT) endTouch();
                    mouseButtons &= ~bit;
                }
                updatePads();
                continue;
            }
            if (event.type != SDL_KEYDOWN && event.type != SDL_KEYUP) continue;
            if (event.type == SDL_KEYDOWN && !event.key.repeat) endTouch();
            auto key = event.key.keysym.sym;
            if (key >= SDLK_a && key <= SDLK_c) {
                if (event.key.repeat || !focused) continue;
                const uint8_t bit = 1u << (key - SDLK_a);
                if (event.type == SDL_KEYDOWN) {
                    pads |= bit;
                    lastAction = state.now;
                } else pads &= ~bit;
                updatePads();
                continue;
            }
            if (event.type != SDL_KEYDOWN) continue;
            lastAction = state.now;
            const bool fine = (event.key.keysym.mod & KMOD_SHIFT) != 0;
            const float step = fine ? .1f : 1.f;
            switch (key) {
            case SDLK_ESCAPE: running = false; break;
            case SDLK_s: if (state.page==kit::Page::Home) state.tap(285,20); break;
            case SDLK_BACKSPACE: if (!event.key.repeat) state.shake(); break;
            case SDLK_r: case SDLK_l: {
                const int direction = key == SDLK_r ? 1 : 3;
                if (!event.key.repeat) turns = turns == direction ? 0 : direction;
                break;
            }
            case SDLK_1: case SDLK_2: case SDLK_3:
                scale = int(key - SDLK_0);
                break;
            case SDLK_LEFT: case SDLK_RIGHT: {
                int dir=key==SDLK_RIGHT ? 1 : -1;
                if (state.page==kit::Page::Level) x=std::clamp(x+dir*step,-90.f,90.f);
                else if (!event.key.repeat) state.move(dir,fine);
                break;
            }
            case SDLK_e:
                if (!event.key.repeat && state.page==kit::Page::Level)
                    y = y > 45.f ? 0.f : 90.f;
                break;
            case SDLK_UP:    y = std::min(90.f, y + step); break;
            case SDLK_DOWN:  y = std::max(-90.f, y - step); break;
            case SDLK_SPACE: x = y = 0; break;
            }
        }
        updatePads(); // Advance holds each frame, even if SDL sent no events.
        if (prior!=state.prefs.packed() || priorShortcuts != state.shortcuts.packed()) {
            prior=state.prefs.packed();
            priorShortcuts = state.shortcuts.packed();
            if (!preferences.empty()) std::ofstream(preferences) << prior << '\n' << priorShortcuts << '\n';
        }
        samplePose(state, x, y, oldX != x || oldY != y ? 90.f : 0.f);
        if (state.highlightMatch()) lastAction=state.now;
        state.orient(turns);
        const bool resized = screen.resize(state);
        const auto& frame = screen.frame;
        if (resized) {
            if (texture) SDL_DestroyTexture(texture);
            texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB24,
                                        SDL_TEXTUREACCESS_STREAMING, frame->w, frame->h);
            check(texture);
            check(SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest) == 0);
        }
        if (resized || appliedScale != scale) {
            SDL_SetWindowSize(window, frame->w * scale, frame->h * scale);
            std::string title = "Pocket Kit (" + std::to_string(scale) + "x)";
            SDL_SetWindowTitle(window, title.c_str());
            appliedScale = scale;
        }
        dimmed=state.prefs.shouldDim(state.now-lastAction);
        if (dimmed) endTouch();
        auto light=uint8_t(state.highlightMatch() ? 255 : dimmed ? 65 : 255*std::sqrt(state.prefs.brightness/100.f));
        SDL_SetTextureColorMod(texture,light,light,light);
        screen.render(state);
        check(SDL_UpdateTexture(texture, nullptr, frame->pixels, frame->pitch) == 0);
        check(SDL_RenderCopy(renderer, texture, nullptr, nullptr) == 0);
        SDL_RenderPresent(renderer);
        SDL_Delay(state.page == kit::Page::Level ? 20 : 30);
    }
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
}
} // namespace

int main(int argc, char** argv) try {
    const bool screenshots = argc == 3 && std::string(argv[1]) == "--screens";
    const bool cached = argc == 3 && std::string(argv[1]) == "--cache";
    if (argc != 1 && !screenshots && !cached) {
        std::cerr << "Usage: build/pocket [--screens DIR | --cache FILE]\n";
        return 2;
    }
    kit::State state{};
    state.tick(1000);
    state.updatePads(0);
    state.battery = 85;
    std::filesystem::path preferences;
    if (cached) {
        preferences=std::filesystem::path(argv[2]).parent_path()/"sim-prefs.txt";
        std::ifstream settings(preferences);
        uint32_t packed;
        uint16_t shortcuts;
        if (settings >> packed) state.prefs = kit::UserPrefs::unpack(packed);
        if (settings >> shortcuts) state.shortcuts = kit::Shortcuts::unpack(shortcuts);
        std::ifstream input(argv[2]);
        std::string line;
        while (std::getline(input,line)) state.ingest(line.c_str());
        // A saved file is never a live feed. The simulation has its own clock.
        state.market.lastSync=0;
        for (auto& pair : state.market.received) pair[0]=pair[1]=0;
    }
    std::time_t now = std::time(nullptr);
    std::tm local{};
    if (localtime_r(&now, &local)) {
        state.setClock(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                       local.tm_hour, local.tm_min, local.tm_sec);
    }
    if (screenshots) snapshots(argv[2], state);
    else interactive(state, preferences);
    return 0;
} catch (const std::exception& error) {
    std::cerr << "Pocket Kit: " << error.what() << '\n';
    return 1;
}
