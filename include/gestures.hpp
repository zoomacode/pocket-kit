#pragma once
#include "kit.hpp"
#include "orientation.hpp"
#include "flick.hpp"

namespace kit {

struct Sample {
    uint32_t time;
    float x,y,z,speed;
};

enum class Gesture { None, Turn, Shake, Flick, Tilt, Roll };

struct Gestures {
    Orientation orientation;
    DeskTilt desk;
    FlickDetector flick;
    uint32_t lastEvent=0;
    bool cooling=false;
    void suppress(uint32_t time) {
        desk.reset();
        flick.reset();
        lastEvent=time;
        cooling=true;
    }

    Gesture update(State& s, const Sample& a, bool touching) {
        // Keep the physical orientation current even when a fixed page is open.
        int turn=orientation.sample(a.time,a.x,a.y,a.z,a.speed);
        if (turn>=0) {
            int old=s.rotation();
            s.orient(turn);
            suppress(a.time);
            if (old!=s.rotation()) return Gesture::Turn;
        }
        if (touching || s.focus.alert || s.matching()) {
            suppress(a.time);
            return Gesture::None;
        }
        if (cooling && a.time-lastEvent<450u) return Gesture::None;
        cooling=false;
        if (s.page==Page::Dice) {
            if (!s.rollLeft && a.x*a.x+a.y*a.y+a.z*a.z>3.4f) {
                s.roll();
                suppress(a.time);
                return Gesture::Roll;
            }
            return Gesture::None;
        }
        // Interpret sideways acceleration in the same axes as the visible UI.
        float x=a.x, y=a.y;
        switch (s.rotation()) {
        case 1: x=a.y; y=-a.x; break;
        case 2: x=-a.x; y=-a.y; break;
        case 3: x=-a.y; y=a.x; break;
        }
        int impulse=flick.sample(a.time,x,y,a.z,a.speed);
        int lean=desk.sample(a.time,x,y,a.z,a.speed);
        if (!impulse && !lean) return Gesture::None;
        suppress(a.time);
        if (impulse==2) {
            if (s.prefs.shakeBack && s.page!=Page::Home) {
                s.shake();
                return Gesture::Shake;
            }
            return Gesture::None;
        }
        bool onDesk=!impulse;
        if (!(onDesk ? s.prefs.tiltNav : s.prefs.flick)) return Gesture::None;
        if (s.page==Page::Level || s.page==Page::Settings ||
            s.page==Page::Motion || s.page==Page::Network || s.page==Page::Buttons) return Gesture::None;
        s.move(onDesk ? lean : impulse,onDesk);
        return onDesk ? Gesture::Tilt : Gesture::Flick;
    }
};

} // namespace kit
