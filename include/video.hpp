#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <strings.h>

namespace kit {

// On-disk layout shared with tools/video.py. All frames are independently
// decodable, so a seek costs one indexed read even near the end of a movie.
struct VideoHeader {
    char magic[4];
    uint32_t frames,audio;
    char folder[48],title[64];
    uint32_t reserved;
    bool valid(uint64_t bytes) const {
        return !memcmp(magic,"PKV1",4) && frames && frames<=200000 && audio<=1 &&
               folder[47]==0 && title[0] && title[63]==0 && !reserved &&
               bytes<=0x7fffffff && bytes>=sizeof(VideoHeader)+frames*(8+3200*audio)+4;
    }
};
static_assert(sizeof(VideoHeader)==128);
struct Movie : VideoHeader {
    char file[30];
};

struct Video {
    enum Drag { None, Seek, Volume };
    static constexpr int rows=4;
    const Movie* items=nullptr;
    int count=0, folder=-1, first=0, selected=-1, volume=35;
    int style=1; // Clean, CRT, CRT + noise.
    uint32_t position=0, anchor=0, overlayAt=0, revision=0;
    bool playing=false, scan=false, touching=false, fromBar=false;
    Drag drag=None;
    int x=0,y=0,initialVolume=0;
    uint32_t initialPosition=0, target=0;
    const void* pixels=nullptr;
    const char* error=nullptr;
    bool folderRow(int i) const { return folder<0 && items[i].folder[0]; }
    bool same(int a,int b) const {
        return a>=0 && b>=0 && a<count && b<count && !strcmp(items[a].folder,items[b].folder);
    }
    // Root rows are individual movies and one entry per sorted folder.
    int row(int index) const {
        if (folder>=0) return same(folder,folder+index) ? folder+index : -1;
        for (int i=0;i<count;++i) {
            if (folderRow(i) && same(i-1,i)) continue;
            if (!index--) return i;
        }
        return -1;
    }
    int groupSize(int i) const {
        int n=1;
        while (same(i,i+n)) ++n;
        return n;
    }
    void library() {
        selected=folder=-1;
        first=0;
        error=nullptr;
        scan=true;
        playing=touching=false;
        drag=None;
    }
    bool controls(uint32_t now) const {
        return !playing || touching || now-overlayAt<2400u || error;
    }
    uint32_t duration() const { return selected<0 ? 0 : items[selected].frames*100; }
    void resetTime(uint32_t ms,uint32_t now) {
        position=ms;
        anchor=now-ms;
        overlayAt=now;
        ++revision;
    }
    void start(int i,uint32_t now) {
        if (i<0 || i>=count) return;
        touching=false;
        drag=None;
        selected=i;
        playing=true;
        error=nullptr;
        pixels=nullptr;
        resetTime(0,now);
    }
    void skip(int step,uint32_t now) {
        if (selected<0 || !step) return;
        int next=selected+step;
        if (!same(selected,next)) {
            next=selected;
            while(same(selected,next-step)) next-=step;
        }
        start(next,now);
    }
    void toggle(uint32_t now) {
        if (error) { start(selected,now); return; }
        playing=!playing;
        resetTime(position>=duration() ? 0 : position,now);
    }
    void tick(uint32_t now) {
        if (!playing || drag==Seek) return;
        position=now-anchor;
        if (position<duration()) return;
        if (folder>=0 && same(selected,selected+1)) start(selected+1,now);
        else { playing=false; resetTime(duration(),now); }
    }
    void down(int a,int b,uint32_t now) {
        x=a; y=b;
        fromBar=controls(now) && y>=190;
        touching=true;
        drag=None;
        initialVolume=volume;
        target=initialPosition=position;
    }
    void motion(int a,int b,uint32_t now) {
        if (!touching) return;
        int dx=a-x,dy=y-b;
        if (drag==None) {
            if (std::max(std::abs(dx),std::abs(dy))<10) return;
            drag=std::abs(dx)>=std::abs(dy) ? Seek : Volume;
        }
        overlayAt=now;
        if (drag==Volume) volume=std::clamp(initialVolume+dy*100/160,0,100);
        else {
            // The lower timeline spans the movie. Swipes over the picture
            // make smaller, relative adjustments in a long movie.
            int64_t span=std::min(duration(),90000u);
            int64_t ms=fromBar ? int64_t(a-12)*duration()/296 : initialPosition+dx*span/300;
            target=std::clamp<int64_t>(ms,0,duration() ? duration()-1 : 0);
        }
    }
    void up(uint32_t now,bool cancel=false) {
        if (!touching) return;
        touching=false;
        if (drag==Seek) resetTime(cancel ? initialPosition : target,now);
        else if (drag==None && !cancel) {
            if (x<105 || x>=215) skip(x<105 ? -1 : 1,now);
            else toggle(now);
        }
        drag=None;
        overlayAt=now;
    }
    // True when a tap opens the player.
    bool browse(int a,int b,uint32_t now) {
        if (b<42) { if (a>=225) style=(style+1)%3; return false; }
        if (b>=186) {
            if (a<98) first=std::max(0,first-rows);
            else if (a>=222) { if (row(first+rows)>=0) first+=rows; }
            else if (folder>=0) { start(folder,now); return true; }
            else library();
            return false;
        }
        int i=row(first+(b-42)/36);
        if (i<0) return false;
        if (folderRow(i)) { folder=i; first=0; return false; }
        start(i,now);
        return true;
    }
};
} // namespace kit
