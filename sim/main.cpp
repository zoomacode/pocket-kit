#include <M5GFX.h>
#include <algorithm>
#include <cmath>
#include <cstring>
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
    if (state.visiblePage() == kit::Page::Level)
        state.slope.sample(state.now, x, y, z, gyroSpeed);
}

void holdPose(kit::State& state, float roll, float pitch, int milliseconds) {
    for (int t = 0; t < milliseconds; t += 20) {
        state.tick(state.now + 20);
        state.updatePads(0);
        samplePose(state, roll, pitch, t == 0 ? 90.f : 0.f);
    }
}

// Simulate the device's asynchronous responses without accessing host networks
// or copying credentials out of the on-screen editor.
struct DemoWifi {
    using Command = kit::WifiCommand;
    using Code = kit::WifiResult::Code;
    static constexpr uint32_t delayMs = 650;
    static constexpr const char* offlineName = "Offline test";
    Command pending = Command::None;
    uint32_t started = 0;
    bool offline = false;

    void update(kit::State& state) {
        auto& command = state.wifi.command;
        if (command != Command::None) {
            pending = command == Command::Cancel ? Command::None : command;
            command = Command::None;
            started = state.now;
            offline = pending == Command::Join && std::strcmp(state.wifi.draft.ssid, offlineName) == 0;
        }
        if (pending == Command::None || state.now - started < delayMs) return;
        kit::WifiResult result{};
        switch (pending) {
        case Command::Scan:
            result.code = Code::Scanned;
            result.add("Studio", -45, true);
            result.add("Moonbase", -53, true);
            result.add(offlineName, -61, true);
            result.add("Pixel Guest", -66, false);
            result.add("Orbit 2G", -72, true);
            result.add("Pocket Lab", -80, true);
            break;
        case Command::Join:
            result.code = offline ? Code::JoinFailed : Code::Joined;
            break;
        case Command::Forget:
            result.code = Code::Forgotten;
            break;
        default: return;
        }
        pending = Command::None;
        state.wifiResult(result);
    }
};

// UI-only media fixtures. The simulator never starts a Mac microphone,
// reads a Pictures folder or exports audio.
struct DemoMedia {
    uint32_t started=0;
    void setup(kit::Media& m) {
        m.demo=m.sd=true;
        m.photoCount=3;
        m.memoCount=2;
        m.memoIndex=1;
        m.memoId=2;
        m.durationMs=27500;
    }
    void update(kit::State& s) {
        using Command=kit::Media::Command;
        auto& m=s.media;
        auto c=m.command;
        m.command=Command::None;
        bool closed=s.page!=kit::Page::Memo || s.focus.alert;
        if (closed || c==Command::Stop || c==Command::Select) m.playing=false;
        if (m.recording || m.playing) m.positionMs=s.now-started;
        if (m.recording) {
            m.level=25+int(55*std::abs(std::sin(m.positionMs/138.f)));
            if (closed || c==Command::Save || m.positionMs>=kit::Media::maxSeconds*1000u) {
                m.recording=false;
                m.memoIndex=m.memoCount++;
                m.memoId=m.memoCount;
                m.durationMs=m.positionMs;
                m.message="Demo saved in memory";
            }
        }
        if (closed) return;
        if (c==Command::Record || c==Command::Play) {
            started=s.now;
            m.positionMs=0;
            m.recording=c==Command::Record;
            m.playing=!m.recording;
            m.message=m.recording ? "Demo only / mic off" : "Silent demo";
        }
        if (m.playing && m.positionMs>=m.durationMs) m.playing=false;
        if (c==Command::Select) {
            m.memoId=m.memoIndex+1;
            m.durationMs=m.memoId==1 ? 9250 : 27500;
            m.message=nullptr;
        }
    }
};

void snapshots(const std::filesystem::path& dir, kit::State& state) {
    DemoMedia{}.setup(state.media);
    Screen screen;
    std::filesystem::create_directories(dir);
    std::string line;
    while (!isatty(STDIN_FILENO) && std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        state.ingest(line.c_str());
    }
    using kit::ClockFace;
    using kit::Page;
    struct Shot {
        Page page;
        const char* name;
        bool portrait = false;
        ClockFace face = ClockFace::Analog;
    };
    const Shot pages[] = {
        {Page::Home, "home"}, {Page::Tools,"tools"}, {Page::Videos,"videos"}, {Page::Player,"player"}, {Page::Photos,"photos"}, {Page::Memo,"memo"}, {Page::Focus, "focus"}, {Page::Clock, "clock"},
        {Page::Clock, "clock-digital", false, ClockFace::Digital},
        {Page::Clock, "clock-orbit", false, ClockFace::Orbit},
        {Page::Clock, "clock-flip", false, ClockFace::Flip},
        {Page::Clock, "clock-field", false, ClockFace::Field},
        {Page::Clock, "clock-nixie", false, ClockFace::Nixie},
        {Page::Clock, "clock-vfd", false, ClockFace::VFD},
        {Page::Compare, "compare"}, {Page::Value, "value"},
        {Page::Markets, "markets"}, {Page::Chart, "chart"}, {Page::Level, "level"},
        {Page::Watch, "watch"}, {Page::Dice, "dice"},
        {Page::Activity, "activity"}, {Page::Activity, "portrait-activity", true},
        {Page::LapLog, "activity-log"},
        {Page::Settings, "settings"}, {Page::Network, "wifi"}, {Page::Motion, "motion"},
        {Page::Buttons, "buttons"},
        {Page::Focus, "portrait-focus", true}, {Page::Watch, "portrait-watch", true},
        {Page::Clock, "portrait-clock", true},
        {Page::Clock, "portrait-digital", true, ClockFace::Digital},
        {Page::Clock, "portrait-orbit", true, ClockFace::Orbit},
        {Page::Clock, "portrait-flip", true, ClockFace::Flip},
        {Page::Clock, "portrait-field", true, ClockFace::Field},
        {Page::Clock, "portrait-nixie", true, ClockFace::Nixie},
        {Page::Clock, "portrait-vfd", true, ClockFace::VFD}
    };
    for (auto skin : {kit::Skin::Terminal, kit::Skin::Amber, kit::Skin::Neon}) {
        const char* prefix = skin == kit::Skin::Terminal ? "" : skin == kit::Skin::Amber ? "amber-" : "neon-";
        auto save = [&](const kit::State& shot, const char* name) {
            screen.resize(shot);
            screen.render(shot);
            auto path = dir / (prefix + std::string(name) + ".bmp");
            check(SDL_SaveBMP(screen.frame.get(), path.c_str()) == 0);
        };
        for (auto [page, name, portrait, face] : pages) {
            auto shot = state;
            shot.prefs.skin = skin;
            shot.page = page;
            shot.face = face;
            if (page==Page::Player) {
                shot.video.start(0,shot.now);
                shot.video.resetTime(38000,shot.now);
            }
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
            if (page == Page::Memo) {
                auto recording=shot;
                recording.media.recording=true;
                recording.media.level=63;
                recording.media.positionMs=18200;
                save(recording,"recording");
            }
            if (page == Page::Photos) {
                auto idle=shot;
                idle.page=Page::IdleSettings;
                idle.prefs.idlePhotos=true;
                save(idle,"idle-settings");
                idle.updateIdle(60000);
                save(idle,"idle-photos");
                auto full=shot;
                full.media.controls=false;
                save(full,"slideshow");
                full.media.frame.look=kit::FramePrefs::CRT;
                save(full,"photo-crt");
                full.media.frame.look=kit::FramePrefs::NoisyCRT;
                save(full,"photo-noise");
                full.page=Page::FrameSettings;
                full.media.frame.random=true;
                save(full,"frame-settings");
            }
            if (page == Page::Activity || page == Page::LapLog) {
                shot.page=Page::Activity;
                auto& a=shot.activity;
                if (!portrait && page==Page::Activity) save(shot,"activity-ready");
                a.start(shot.clock);
                for (int ms : {61020,184040,112860,155200}) {
                    shot.tick(shot.now+ms);
                    if (page==Page::LapLog && ms==112860) shot.knockLap();
                    else shot.orient(shot.turns+1);
                    a.saved(true);
                }
                if (portrait) save(shot,"activity-saved");
                shot.tick(shot.now+72880);
                shot.page=page;
            }
            if (page == Page::Network) {
                auto wifi = shot;
                DemoWifi demo;
                wifi.tap(250, 210);
                demo.update(wifi);
                wifi.tick(wifi.now + DemoWifi::delayMs);
                demo.update(wifi);
                save(wifi, "wifi-list");
                wifi.tap(90, 60);
                save(wifi, "wifi-keyboard");
                auto connected=shot;
                connected.networkConfigured=connected.networkConnected=true;
                strcpy(connected.networkName, wifi.wifi.draft.ssid);
                connected.market.lastSync=0;
                connected.market.status="WiFi";
                save(connected, "wifi-connected");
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
    DemoWifi wifi;
    DemoMedia media;
    media.setup(state.media);
    bool wifiTitle = false;
    uint32_t prior=state.prefs.packed();
    uint16_t priorShortcuts = state.shortcuts.packed();
    auto priorFace = state.face;
    auto priorFrame = state.media.frame.packed();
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
        const bool wasAlert=state.focus.alert;
        state.tick(SDL_GetTicks() + 1000);
        if (state.focus.alert && !wasAlert) lastAction=state.now;
        feed.pump(state);
        const float oldX = x, oldY = y;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = false;
            if (event.type == SDL_WINDOWEVENT) {
                if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    state.touchUp(true);
                    touching=false;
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
            if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                state.touchUp(true);
                touching=false;
            }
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
            if (state.idleActive && key!=SDLK_r && key!=SDLK_l && key!=SDLK_k && key!=SDLK_ESCAPE &&
                key!=SDLK_1 && key!=SDLK_2 && key!=SDLK_3) {
                if (!event.key.repeat) state.wakeIdle();
                continue;
            }
            const bool fine = (event.key.keysym.mod & KMOD_SHIFT) != 0;
            const float step = fine ? .1f : 1.f;
            switch (key) {
            case SDLK_ESCAPE: running = false; break;
            case SDLK_s: if (state.page==kit::Page::Home) state.tap(285,20); break;
            case SDLK_BACKSPACE: if (!event.key.repeat) state.shake(); break;
            case SDLK_k: if (!event.key.repeat) state.knockLap(); break;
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
        wifi.update(state);
        media.update(state);
        if (prior!=state.prefs.packed() || priorShortcuts != state.shortcuts.packed() ||
            priorFace != state.face || priorFrame != state.media.frame.packed()) {
            prior=state.prefs.packed();
            priorShortcuts = state.shortcuts.packed();
            priorFace = state.face;
            priorFrame = state.media.frame.packed();
            if (!preferences.empty())
                std::ofstream(preferences) << prior << '\n' << priorShortcuts << '\n'
                                           << int(priorFace) << '\n' << priorFrame << '\n';
        }
        samplePose(state, x, y, oldX != x || oldY != y ? 90.f : 0.f);
        if (state.highlightMatch() || mouseButtons || pads) lastAction=state.now;
        state.orient(turns);
        if (state.activity.pending) {
            // The desktop preview keeps a private in-memory log for this run.
            state.activity.saved(true);
            lastAction=state.now;
        }
        state.updateIdle(state.now-lastAction);
        const bool resized = screen.resize(state);
        const auto& frame = screen.frame;
        if (resized) {
            if (texture) SDL_DestroyTexture(texture);
            texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB24,
                                        SDL_TEXTUREACCESS_STREAMING, frame->w, frame->h);
            check(texture);
            check(SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest) == 0);
        }
        if (resized || appliedScale != scale)
            SDL_SetWindowSize(window, frame->w * scale, frame->h * scale);
        const bool onNetwork = state.visiblePage() == kit::Page::Network;
        if (wifiTitle != onNetwork || appliedScale != scale) {
            std::string title = "Pocket Kit (" + std::to_string(scale) + "x)";
            if (onNetwork) title += " (Wi-Fi demo)";
            SDL_SetWindowTitle(window, title.c_str());
            wifiTitle = onNetwork;
            appliedScale = scale;
        }
        auto target=state.screenLight(state.now-lastAction);
        dimmed=target.dimmed;
        if (dimmed) { endTouch(); state.wifi.show=false; }
        auto light=uint8_t(dimmed ? 65 : 255*std::sqrt(target.percent/100.f));
        SDL_SetTextureColorMod(texture,light,light,light);
        screen.render(state);
        check(SDL_UpdateTexture(texture, nullptr, frame->pixels, frame->pitch) == 0);
        check(SDL_RenderCopy(renderer, texture, nullptr, nullptr) == 0);
        SDL_RenderPresent(renderer);
        SDL_Delay(state.visiblePage() == kit::Page::Level ? 20 : 30);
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
    static const kit::Movie movies[]={
        {{"PKV",1250,1,"","Alpine crossing",0},""},
        {{"PKV",385,1,"","Night train",0},""},
        {{"PKV",80,1,"Family clips","First steps",0},""},
        {{"PKV",110,1,"Family clips","On the beach",0},""},
        {{"PKV",56,1,"Road trip","Sunrise",0},""},
        {{"PKV",96,1,"Road trip","Seaside",0},""},
        {{"PKV",64,1,"Road trip","The pier",0},""}
    };
    state.video.items=movies;
    state.video.count=std::size(movies);
    state.tick(1000);
    state.updatePads(0);
    state.battery = 85;
    std::filesystem::path preferences;
    if (cached) {
        preferences=std::filesystem::path(argv[2]).parent_path()/"sim-prefs.txt";
        std::ifstream settings(preferences);
        uint32_t packed;
        uint16_t shortcuts;
        unsigned face;
        if (settings >> packed) state.prefs = kit::UserPrefs::unpack(packed);
        if (settings >> shortcuts) state.shortcuts = kit::Shortcuts::unpack(shortcuts);
        if (settings >> face && face < unsigned(kit::ClockFace::Count)) state.face = kit::ClockFace(face);
        uint16_t frame;
        if (settings >> frame) state.media.frame=kit::FramePrefs::unpack(frame);
        std::ifstream input(argv[2]);
        std::string line;
        while (std::getline(input,line)) state.ingest(line.c_str());
        // A saved file is never a live feed. The simulation has its own clock.
        state.market.lastSync=0;
        for (auto& pair : state.market.received) pair[0]=pair[1]=0;
    }
    std::time_t now = std::time(nullptr);
    state.flicker.seed=uint32_t(now);
    state.media.seed=uint32_t(now)|1u;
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
