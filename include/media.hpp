#pragma once
#include <cstdint>
#include <utility>

namespace kit {

struct FramePrefs {
    enum Look : uint8_t { Clean, CRT, NoisyCRT, Count };
    static constexpr uint16_t slides[]={5,10,30,60,300};
    static constexpr uint8_t delays[]={2,4,8,15};
    Look look=Clean;
    uint8_t interval=1, hide=1;
    bool random=false, fill=true;
    void cycle(int row,int delta) {
        if (row==0) look=Look((look+Count+delta)%Count);
        if (row==1) interval=(interval+5+delta)%5;
        if (row==2) hide=(hide+4+delta)%4;
        if (row==3) random=!random;
        if (row==4) fill=!fill;
    }
    uint16_t packed() const {
        return 0xf000 | (fill<<8) | (random<<7) | (hide<<5) | (interval<<2) | look;
    }
    static FramePrefs unpack(uint16_t word) {
        if ((word&0xfe00)!=0xf000 || (word&3)>=Count || ((word>>2)&7)>=5) return {};
        return {Look(word&3),uint8_t((word>>2)&7),uint8_t((word>>5)&3),bool(word&128),bool(word&256)};
    }
};

struct Media {
    FramePrefs frame;
    enum class Command { None, Mount, Record, Save, Play, Stop, Select };
    Command command=Command::None;
    bool sd=false, unsaved=false, demo=false, controls=true, slideShow=true, recording=false, playing=false;
    int photoIndex=0, photoCount=0, memoIndex=0, memoCount=0, memoId=0, level=0;
    uint32_t durationMs=0, positionMs=0, controlsAt=0, slideAt=0;
    const void* photo=nullptr;
    const char* message=nullptr;
    static constexpr uint32_t maxSeconds=60;
    static constexpr int maxPhotos=1024;
    uint16_t order[maxPhotos]{};
    int shuffled=0, cursor=0;
    uint32_t seed=0x364f5d09;
    bool audio() const { return recording || playing; }
    int slides() const { return demo ? 3 : sd ? photoCount : 0; }
    bool hasPhotos() const { return slides()>0; }
    bool photoError() const { return !photo && !demo && message; }
    void open(bool isFrame,uint32_t now) {
        controlsAt=slideAt=now;
        controls=true;
        message=nullptr;
        if (isFrame) {
            slideShow=true;
            photo=nullptr;
            shuffled=0;
            if (frame.random && slides()>1) photoIndex=nextRandom()%slides();
        }
        if (!sd) command=Command::Mount;
    }
    uint32_t nextRandom() {
        seed^=seed<<13;
        seed^=seed>>17;
        seed^=seed<<5;
        return seed;
    }
    // One random permutation per visit. Prev follows the same path backwards.
    void shuffle(int n) {
        for (int i=0;i<n;++i) order[i]=i;
        std::swap(order[0],order[photoIndex]);
        for (int i=n-1;i>1;--i) std::swap(order[i],order[1+nextRandom()%i]);
        shuffled=n;
        cursor=0;
    }
    void stepPhoto(int step,uint32_t now,bool automatic=false) {
        if (!automatic) controlsAt=now;
        slideAt=now;
        int n=slides();
        if (n<2) return;
        if (frame.random && n<=maxPhotos) {
            if (shuffled!=n || order[cursor]!=photoIndex) shuffle(n);
            cursor=(cursor+n+step)%n;
            photoIndex=order[cursor];
        } else {
            shuffled=0;
            photoIndex=(photoIndex+n+step)%n;
        }
    }
    void frameTick(uint32_t now) {
        if (!hasPhotos()) { controls=true; return; }
        if (photoError()) controls=true;
        else if (now-controlsAt>=frame.delays[frame.hide]*1000u) controls=false;
        if (slideShow && slides()>1 && now-slideAt>=frame.slides[frame.interval]*1000u)
            stepPhoto(1,now,true);
    }
    void frameTap(int x,int y,uint32_t now,bool pad=false) {
        controlsAt=now;
        if (!hasPhotos()) {
            controls=true;
            if (y>=186 && x>=98 && x<222) command=Command::Mount;
            if (y>=186 && x>=222) {
                demo=slideShow=true;
                photo=nullptr;
                photoIndex=0;
                slideAt=now;
            }
            return;
        }
        if (!controls && !pad) { controls=true; return; }
        if (y<186) { controls=photoError(); return; }
        if (x<98 || x>=222) stepPhoto(x<98 ? -1 : 1,now);
        else if (photoError()) command=Command::Mount;
        else { slideShow=!slideShow; slideAt=now; }
        controls=true;
    }
    void chooseMemo(int step) {
        if (recording || unsaved || !memoCount) return;
        memoIndex=(memoIndex+memoCount+step)%memoCount;
        command=Command::Select;
    }
    void memoTap(int x,int y) {
        if (y<186) {
            if (y>=45 && y<178 && (x<65 || x>=255)) chooseMemo(x<65 ? -1 : 1);
        } else if (x>=98 && x<222) {
            command=recording || unsaved ? Command::Save : !sd ? Command::Mount : Command::Record;
        } else if (sd && !recording && !unsaved && memoCount) {
            if (x<98) command=playing ? Command::Stop : Command::Play;
            else chooseMemo(1);
        }
    }
};
} // namespace kit
