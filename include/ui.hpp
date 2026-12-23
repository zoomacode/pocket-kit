#pragma once

#include <M5GFX.h>
#include <ctime>
#include "kit.hpp"
#include "market_text.hpp"
#include "typography.hpp"
#include "fonts/mono.hpp"

namespace kit {
namespace ui {

using Color = uint32_t;
struct Theme {
    Color ink, panel, line, white, dim, red, green, sun, blue, violet, pink, dark;
    const type::Face &legend, &small, &label, &bold, &title, &big, &giant;
};
inline constexpr Theme neon {
    0x070a14, 0x131d32, 0x2b405c, 0xeff9ff, 0xafc3e1, 0xff526f, 0x44ffb3, 0xf5ff36,
    0x35edff, 0xb48aff, 0xff58d1, 0x080c1a,
    type::legend,type::small,type::label,type::bold,type::title,type::big,type::giant
};
inline constexpr Theme terminalTheme {
    0x030708, 0x102025, 0x315359, 0xe6f6ec, 0x98b8b6, 0xff746b, 0x69efad, 0xffba56,
    0x62dafa, 0xbf9eff, 0xf894c8, 0x030708,
    type::mono::legend,type::mono::small,type::mono::label,type::mono::bold,
    type::mono::title,type::mono::big,type::mono::giant
};
inline constexpr Theme amberTheme {
    0x0c0703, 0x321c0b, 0x835526, 0xffe1a4, 0xdea05c, 0xff8660, 0xffb545, 0xffcf75,
    0xffb545, 0xffc455, 0xffd181, 0x0c0703,
    type::mono::legend,type::mono::small,type::mono::label,type::mono::bold,
    type::mono::title,type::mono::big,type::mono::giant
};
inline const Theme& themeFor(Skin skin) {
    return skin==Skin::Neon ? neon : skin==Skin::Amber ? amberTheme : terminalTheme;
}
constexpr float rad = 0.017453293f;
using namespace lgfx::textdatum;

struct Screen : Theme {
    M5Canvas& d;
    const State& s;
    const bool terminal;
    char buf[72] = {};

    Screen(M5Canvas& canvas, const State& state)
        : Theme(themeFor(state.prefs.skin)), d(canvas), s(state),
          terminal(state.prefs.isTerminal()) {}

    void text(const char* value, int x, int y, Color color = 0) {
        text(value,x,y,color ? color : white,bold);
    }
    void text(const char* value, int x, int y, Color color,
              const type::Face& font, textdatum_t align = middle_center) {
        type::drawText(d,font,value,x,y,color,align);
    }
    void dot(int x, int y, int radius, Color color) {
        d.fillSmoothCircle(x,y,radius,color);
    }
    void stroke(int x1, int y1, int x2, int y2, float r, Color color) {
        if (terminal) r=std::max(0.55f,r*0.63f);
        d.drawWideLine(x1,y1,x2,y2,r,color);
    }
    // Two clipped corners keep controls distinct even on the 320 x 240 panel.
    void cut(int x,int y,int w,int h,int n,Color c) {
        d.fillRect(x,y+n,w,h-2*n,c);
        for (int k=0;k<n;++k) {
            d.drawFastHLine(x,y+k,w-n+k,c);
            d.drawFastHLine(x+n-k,y+h-1-k,w-n+k,c);
        }
    }
    void plate(int x,int y,int w,int h,int n,Color face=0,Color edge=0) {
        if (terminal) {
            d.drawRect(x,y,w,h,edge ? edge : line);
            return;
        }
        if (!edge) edge=line;
        if (!face) face=panel;
        cut(x,y,w,h,n,edge);
        cut(x+1,y+1,w-2,h-2,n-1,face);
    }
    void slash(int x,int y,int w,int h,Color c) {
        for (int i=0;i<h;++i) d.drawFastHLine(x+(h-1-i)/2,y+i,w,c);
    }
    void rail(Color color) {
        d.drawFastHLine(9,38,d.width()-18,line);
        if (terminal) return;
        d.drawFastHLine(9,38,40,color);
        for (int i=0;i<3;++i) slash(d.width()-32+8*i,36,4,5,i==2 ? color : line);
    }
    void action(int x, int w, const char* label, Color color=0, Color fg=0) {
        int y=d.height()-50;
        if (!color) color=panel;
        if (!fg) fg=white;
        if (terminal) {
            auto tint=color==panel ? fg : color;
            d.drawRect(x,y,w,43,color==panel ? line : color);
            text(label,x+w/2,y+21,tint,fit(label,w-8));
            return;
        }
        if (color==panel) plate(x,y,w,43,8);
        else {
            cut(x,y,w,43,8,color);
            for (int i=0;i<3;++i) slash(x+w-20+5*i,y+34,2,6,dark);
        }
        text(label,x+w/2,y+22,fg,fit(label,w-8));
    }
    void hand(int cx, int cy, float angle, int r0, int r1, float width, Color color) {
        auto x = [=](int r) { return cx + lroundf(r * sinf(angle * rad)); };
        auto y = [=](int r) { return cy - lroundf(r * cosf(angle * rad)); };
        stroke(x(r0), y(r0), x(r1), y(r1), width, color);
    }
    void arrow(int cx, int cy, int direction, Color color) {
        stroke(cx - 3*direction,cy-6,cx+3*direction,cy,1.6,color);
        stroke(cx+3*direction,cy,cx-3*direction,cy+6,1.6,color);
    }
    const type::Face& fit(const char* value, int width) const {
        if (bold.width(value)<=width) return bold;
        if (label.width(value)<=width) return label;
        if (small.width(value)<=width) return small;
        return legend;
    }
    void top(const char* name, Color color, const char* right = nullptr) {
        rail(color);
        arrow(20,20,-1,blue);
        if (!terminal) arrow(28,20,-1,0x23778c);
        int available=right ? d.width()-70-small.width(right) : d.width()-136;
        const auto& font=fit(name,available);
        if (terminal) {
            int start=46+font.width(name);
            int end=right ? (*right ? d.width()-26-small.width(right) : 0) : d.width()-92;
            if (end>start) d.fillRect(start,12,end-start,15,color);
        }
        text(name,terminal ? 34 : 45,20,color,font,middle_left);
        if (right) text(right,d.width()-15,20,dim,small,middle_right);
        else time(d.width()-15,20);
    }
    void time(int x,int y) {
        const auto& t = s.clock;
        if (s.focus.running) {
            unsigned sec = (s.focus.left+999)/1000;
            snprintf(buf,sizeof(buf),"%02u:%02u",sec/60,sec%60);
            dot(x-62,y,4,s.focus.rest ? green : red);
        } else if (t.valid()) snprintf(buf,sizeof(buf),"%02d:%02d",t.hour,t.minute);
        else strcpy(buf,"--:--");
        text(buf,x,y,white,bold,middle_right);
    }
    void die(int x, int y, int r, int n, Color color, Color shadow) {
        int bevel=std::max(4,r/4);
        if (terminal) {
            d.fillRect(x-r,y-r,2*r+1,2*r+1,ink);
            d.drawRect(x-r,y-r,2*r+1,2*r+1,color);
        } else {
            cut(x-r,y-r+3,2*r,2*r,bevel,shadow);
            cut(x-r,y-r,2*r,2*r,bevel,color);
        }
        auto pip = [&](int a, int b){ dot(x+a*r/2,y+b*r/2,std::max(2,r/8),terminal ? color : dark); };
        if (n%2) pip(0,0);
        if (n>=2) { pip(-1,-1); pip(1,1); }
        if (n>=4) { pip(-1,1); pip(1,-1); }
        if (n==6) { pip(-1,0); pip(1,0); }
    }
    void tomato(int x,int y) {
        dot(x-5,y+4,19,0xa42059); dot(x+5,y+4,19,0xa42059);
        dot(x-5,y,19,red); dot(x+5,y,19,red);
        stroke(x,y-15,x+5,y-24,2.5,green);
        d.fillTriangle(x-16,y-20,x+15,y-16,x-5,y-10,green);
        d.fillTriangle(x-7,y-17,x+3,y-21,x+8,y-9,green);
        cut(x-21,y-6,42,14,4,0x230e36);
        stroke(x-15,y-2,x+13,y-2,0.8,0x514277);
        for (int i : {-9,7}) stroke(x+i,y+3,x+i+2,y-1,1.5,blue);
        stroke(x-3,y+12,x+2,y+12,1,ink); stroke(x+2,y+12,x+5,y+10,1,ink);
    }
    void icon(int i,int x,int y) {
        switch (i) {
        case 0: tomato(x,y); break;
        case 1:
            for (int j=0;j<4;++j) {
                int h[] = {10,20,15,28};
                cut(x-22+j*13,y+21-h[j],8,h[j],2,j==3 ? green : 0x1d987d);
            }
            stroke(x-24,y-1,x-9,y-14,2,green);
            stroke(x-9,y-14,x+1,y-7,2,green);
            stroke(x+1,y-7,x+20,y-23,2,green);
            stroke(x+20,y-23,x+20,y-14,2,green);
            stroke(x+20,y-23,x+11,y-23,2,green);
            break;
        case 2:
            dot(x,y,24,0x545929); dot(x,y,21,ink);
            d.fillArc(x,y,24,21,-90,130,sun);
            for (int j=0;j<12;++j) hand(x,y,j*30,j%3 ? 16 : 14,17,1,j%3 ? 0x808749 : sun);
            hand(x,y,-58,0,9,1.6,white); hand(x,y,29,0,12,1.6,sun);
            dot(x,y,3,sun);
            break;
        case 3:
            cut(x-28,y-14,56,30,7,0x137596); cut(x-28,y-17,56,30,7,blue);
            cut(x-23,y-11,46,18,4,ink);
            stroke(x-17,y-2,x+17,y-2,1,0x1482a1);
            dot(x,y-2,6,blue); dot(x-1,y-3,2,white);
            for (int j : {-10,10}) d.drawFastVLine(x+j,y-9,14,blue);
            d.fillTriangle(x-5,y+25,x+5,y+25,x,y+19,blue);
            break;
        case 4:
            cut(x-7,y-26,14,6,2,violet); d.fillRect(x-3,y-21,6,6,violet);
            stroke(x+13,y-11,x+18,y-16,2.6,violet);
            dot(x,y+3,21,violet); dot(x,y+3,18,0x190f31);
            d.fillArc(x,y+3,14,0,-90,11,0x7651c9);
            hand(x,y+3,43,0,14,1.6,white); dot(x,y+3,2,white);
            for (int j=0;j<3;++j) d.fillRect(x-28+j*2,y-4+6*j,9,2,violet);
            break;
        default:
            die(x-10,y-7,16,4,blue,0x2e74a0);
            die(x+10,y+6,17,5,pink,0x991969);
            break;
        }
    }
    void setupButton() {
        plate(248,5,66,30,6,panel,terminal ? green : line);
        for (int j=0;j<3;++j) {
            int y=14+6*j;
            d.drawFastHLine(256,y,15,green);
            d.fillRect(258+j%2*7,y-2,3,5,green);
        }
        text("SET",291,20,green,label);
    }
    void terminalHome() {
        d.fillRect(6,10,4,18,green);
        d.fillRect(13,10,4,18,green);
        text("POCKET KIT",21,19,green,bold,middle_left);
        if (s.battery>=0) {
            snprintf(buf,sizeof(buf),"%d%%",s.battery);
            text(buf,169,19,s.battery<20 ? red : dim,small,middle_right);
        }
        if (s.networkConfigured) dot(128,19,3,s.networkConnected ? green : sun);
        moreButton();
        setupButton();
        const char* names[] = {"FOCUS","MARKETS","CLOCK","LEVEL","STOPWATCH","DICE"};
        const Color colors[] = {sun,green,blue,blue,sun,green};
        for (int i=0;i<6;++i) {
            int x=55+i%3*105, y=40+i/3*100, cy=y+46;
            Color c=colors[i];
            d.drawRect(x-50,y,100,95,c);
            d.fillRect(x-50,y,100,20,c);
            text(names[i],x,y+10,ink,label);
            Color reading=white;
            switch (i) {
            case 0: {
                auto& f=s.focus;
                unsigned t=(f.left+999)/1000;
                snprintf(buf,sizeof(buf),"%02u:%02u",t/60,t%60);
                int ticks=(f.left*24u+f.length()*60000-1)/(f.length()*60000);
                for (int j=0;j<24;++j) hand(x,cy,15*j,16,20,1.0,j<ticks ? c : line);
                if (f.running) {
                    d.fillRect(x-5,cy-6,3,13,c); d.fillRect(x+2,cy-6,3,13,c);
                } else d.fillTriangle(x-4,cy-7,x-4,cy+7,x+7,cy,c);
                if (f.rest) reading=green;
                break;
            }
            case 1: {
                const auto& m=s.market;
                const auto& q=m.quotes[0][0];
                const auto& quote=q.count ? q : m.quotes[0][1];
                for (int j=-1;j<2;++j) d.drawFastHLine(x-42,cy+j*13,84,panel);
                if (quote.count) {
                    graph(quote,x-41,cy-16,82,32);
                    reading=quote.change>=0 ? green : red;
                    snprintf(buf,sizeof(buf),"%.5s %+.1f%%",m.names[0],quote.change);
                    if (!m.fresh(0,q.count ? 0 : 1,s.now)) dot(x-43,y+10,2,ink);
                } else {
                    text("...",x,cy,dim);
                    strcpy(buf,"NO DATA");
                }
                break;
            }
            case 2: {
                const auto& t=s.clock;
                d.drawCircle(x,cy,19,c);
                for (int j=0;j<12;++j) hand(x,cy,j*30,14,16,0.9,dim);
                if (t.valid()) {
                    hand(x,cy,t.hour*30+t.minute*0.5,0,9,1.6,white);
                    hand(x,cy,t.minute*6,0,13,1.2,white);
                    hand(x,cy,t.second*6,-3,16,0.8,c);
                    snprintf(buf,sizeof(buf),"%02d:%02d:%02d",t.hour,t.minute,t.second);
                } else strcpy(buf,"--:--:--");
                break;
            }
            case 3: {
                float dx=s.x-s.zeroX, dy=s.y-s.zeroY, dist=hypotf(dx,dy);
                for (int r : {9,19}) d.drawCircle(x,cy,r,r==9 ? line : c);
                d.drawFastHLine(x-32,cy,65,line); d.drawFastVLine(x,cy-21,43,line);
                if (s.imu) {
                    float scale=std::min(2.f,15.f/std::max(dist,0.01f));
                    dot(x+lroundf(dx*scale),cy+lroundf(dy*scale),4,dist<1 ? green : c);
                    snprintf(buf,sizeof(buf),"%.1f deg",dist);
                } else strcpy(buf,"NO IMU");
                break;
            }
            case 4: {
                unsigned ms=s.watch.elapsed;
                d.drawCircle(x,cy+2,17,c);
                d.drawFastHLine(x-4,cy-19,9,c);
                d.drawFastVLine(x,cy-18,3,c);
                stroke(x+12,cy-11,x+15,cy-14,1.2,c);
                for (int j=0;j<12;++j) hand(x,cy+2,j*30,12,14,0.9,dim);
                hand(x,cy+2,(ms%60000)*0.006f,0,11,1.5,c);
                dot(x,cy+2,2,c);
                if (ms<3600000) snprintf(buf,sizeof(buf),"%02u:%02u.%02u",ms/60000,ms/1000%60,ms/10%100);
                else snprintf(buf,sizeof(buf),"%02u:%02u:%02u",ms/3600000,ms/60000%60,ms/1000%60);
                break;
            }
            default:
                die(s.twoDice ? x-14 : x,s.twoDice ? cy-6 : cy,12,s.die1,c,c);
                if (s.twoDice) die(x+14,cy+6,12,s.die2,c,c);
                snprintf(buf,sizeof(buf),"SUM %d",s.die1+(s.twoDice ? s.die2 : 0));
            }
            text(buf,x,y+80,reading,fit(buf,92));
        }
    }
    const char* networkState() {
        return !s.networkConfigured ? "Not set" : s.networkConnected ? "Connected" : "Connecting";
    }
    void settings() {
        const auto& p=s.prefs;
        top("Settings",green);
        const char* names[]={"Theme","Brightness","Auto-dim","Idle screen","Vibration"};
        for (int i=0;i<5;++i) {
            int y=54+i*29;
            if (i) d.drawFastHLine(10,40+i*29,300,line);
            text(names[i],14,y,white,bold,middle_left);
            if (i==3) {
                const char* mode=p.idlePhotos ? "Photos" : "Clock";
                if (!p.idleSeconds) strcpy(buf,"Off");
                else if (p.idleSeconds<60) snprintf(buf,sizeof(buf),"%s %ds",mode,p.idleSeconds);
                else snprintf(buf,sizeof(buf),"%s %dm",mode,p.idleSeconds/60);
                text(buf,275,y,p.idleSeconds ? green : dim,bold,middle_right);
            } else if (i==1 || i==2) {
                int seconds=p.dimSeconds;
                if (i==1) snprintf(buf,sizeof(buf),"%d%%",p.brightness);
                else if (!seconds) strcpy(buf,"Never");
                else if (seconds<60) snprintf(buf,sizeof(buf),"%d sec",seconds);
                else snprintf(buf,sizeof(buf),"%d min",seconds/60);
                arrow(171,y,-1,blue);
                text(buf,233,y,blue,bold);
            } else if (i==0) text(p.themeName(),275,y,green,bold,middle_right);
            else text(p.vibration ? "On" : "Off",275,y,p.vibration ? green : dim,bold,middle_right);
            arrow(296,y,1,blue);
        }
        action(8,89,"Motion");
        action(103,114,"Buttons",blue,dark);
        action(223,89,"Wi-Fi");
        dot(300,211,3,s.networkConnected ? green : s.networkConfigured ? sun : dim);
    }
    void idleSettings() {
        const auto& p=s.prefs;
        if (p.idlePhotos && s.media.sd && s.media.photoCount)
            snprintf(buf,sizeof(buf),"%d photo%s",s.media.photoCount,s.media.photoCount==1 ? "" : "s");
        else strcpy(buf,p.idlePhotos ? "No photos" : "");
        top("Idle screen",green,buf);
        const char* names[]={"Show","After",p.idlePhotos ? "Corner clock" : "Clock face"};
        for (int i=0;i<3;++i) {
            int y=66+48*i;
            text(names[i],14,y,white,label,middle_left);
            arrow(160,y,-1,blue);
            arrow(300,y,1,blue);
            if (!i) strcpy(buf,p.idlePhotos ? "Photo Frame" : "Clock");
            else if (i==2) strcpy(buf,p.idlePhotos ? (p.cornerClock ? "On" : "Off") : faceNames[int(s.face)]);
            else if (!p.idleSeconds) strcpy(buf,"Off");
            else if (p.idleSeconds<60) snprintf(buf,sizeof(buf),"%d sec",p.idleSeconds);
            else snprintf(buf,sizeof(buf),"%d min",p.idleSeconds/60);
            text(buf,230,y,i==0 ? green : blue,fit(buf,118));
            d.drawFastHLine(10,y+21,300,line);
        }
        action(8,148,"Preview",panel,blue);
        action(164,148,"Done",green,dark);
    }
    void buttonSettings() {
        snprintf(buf,sizeof(buf),"Hold %.2f s",PadPress::holdMs*.001);
        top("Shortcuts",blue,buf);
        for (int i=0;i<3;++i) {
            int cy=66+i*48;
            if (i) d.drawFastHLine(10,cy-24,300,line);
            snprintf(buf,sizeof(buf),"Hold %c",'A'+i);
            text(buf,16,cy,white,bold,middle_left);
            arrow(130,cy,-1,blue);
            text(s.shortcuts[i].name,211,cy,green,bold);
            arrow(291,cy,1,blue);
        }
        action(8,304,"Done");
    }
    void holdProgress() {
        if (!s.pad.pending() || s.focus.alert) return;
        auto elapsed=s.now-s.pad.started;
        if (elapsed<160u) return;
        int i=s.pad.index(), w=d.width();
        d.fillRect(0,0,w,39,panel);
        snprintf(buf,sizeof(buf),"Hold %c",'A'+i);
        text(buf,14,19,white,bold,middle_left);
        arrow(90,19,1,blue);
        text(s.shortcuts[i].name,w-14,19,blue,bold,middle_right);
        d.fillRect(0,36,w,3,line);
        d.fillRect(0,36,w*std::min(elapsed,PadPress::holdMs)/PadPress::holdMs,3,blue);
    }
    void motionSettings() {
        const auto& p=s.prefs;
        top("Motion",blue,s.imu ? "Gestures" : "No IMU");
        const char* names[]={"Rotation","Shake back","Side flick","Desk tilt","Lap knock"};
        const char* knocks[]={"Normal","Sensitive","Firm","Off"};
        const char* modes[]={"Focus + UI","Screen only","Off"};
        const bool active[]={p.turn!=TurnMode::Off,p.shakeBack,p.flick,p.tiltNav,p.knock!=KnockMode::Off};
        for (int i=0;i<5;++i) {
            int y=61+i*39;
            text(names[i],14,y,white,bold,middle_left);
            text(i==4 ? knocks[int(p.knock)] : i ? (active[i] ? "On" : "Off") : modes[int(p.turn)],275,y,
                 active[i] ? green : dim,label,middle_right);
            arrow(296,y,1,blue);
            d.drawFastHLine(10,y+19,300,line);
        }
    }
#include "wifi_views.inc"
#include "media_views.inc"
#include "video_views.inc"
    void moreButton() {
        plate(178,5,64,29,5,panel,blue);
        text("MORE",204,19,blue,label);
        arrow(231,19,1,blue);
    }
    void home() {
        if (terminal) { terminalHome(); return; }
        setupButton();
        for (int j=0;j<3;++j) slash(8+6*j,13,3,14,j==2 ? blue : sun);
        text("Pocket Kit",35,20,white,bold,middle_left);
        if (s.battery>=0) {
            snprintf(buf,sizeof(buf),"%d%%",s.battery);
            text(buf,168,19,s.battery<20 ? red : dim,small,middle_right);
        }
        moreButton();
        const char* names[] = {"Focus","Markets","Clock","Level","Stopwatch","Dice"};
        const Color colors[] = {red,green,sun,blue,violet,pink};
        const Color bg[] = {0x231325,0x092222,0x1e201a,0x0b1e30,0x1a1634,0x23132e};
        const Color edges[] = {0x733244,0x17604d,0x57582d,0x185061,0x47376c,0x622854};
        for (int i=0;i<6;++i) {
            int x = 56 + 104*(i%3), y = 42+98*(i/3);
            plate(x-48,y,96,92,11,bg[i],edges[i]);
            d.fillRect(x-48,y,23,2,colors[i]);
            for (int j=0;j<3;++j) slash(x+24+j*5,y+8,2,6,edges[i]);
            icon(i,x,y+34);
            text(names[i],x,y+72,white,label);
        }
    }
    void timerKeys(const char* middle,const char* right,Color c,bool stopwatch=false) {
        bool tall=s.portrait();
        action(tall ? 6 : 8,tall ? 63 : 87,"Reset",panel,stopwatch && s.watch.running ? dim : white);
        action(tall ? 75 : 101,tall ? 90 : 118,middle,c,dark);
        action(tall ? 171 : 225,tall ? 63 : 87,right,panel,stopwatch && !s.watch.running ? dim : white);
    }
    void focus() {
        const auto& f=s.focus;
        const auto color=f.rest ? green : red;
        bool tall=s.portrait(), gesture=s.imu && s.prefs.turn==TurnMode::Focus;
        bool ready=f.left==unsigned(f.length())*60000;
        if (s.drag.active) strcpy(buf,"Drag up / down");
        else if (gesture && !tall && !f.running) strcpy(buf,ready ? "Turn to start" : "Turn to resume");
        else snprintf(buf,sizeof(buf),"%d done",f.completed);
        top(f.rest ? "Break" : "Pomodoro",color,buf);
        int cx=d.width()/2,cy=tall ? 137 : 111,r=tall ? 89 : 67;
        int remaining=(f.left+f.length()*1000-1)/(f.length()*1000);
        for (int i=0;i<60;++i)
            hand(cx,cy,i*6,r-(i%5 ? 3 : 6),r,tall ? 2.2 : 1.9,i<remaining ? color : line);
        int cycle=f.rest && f.completed ? 1+(f.completed-1)%4 : f.completed%4;
        for (int j=0;j<4;++j) slash(cx-18+j*10,cy-(tall ? 54 : 40),6,7,j<cycle ? color : line);
        unsigned t=(f.left+999)/1000;
        snprintf(buf,sizeof(buf),"%02u:%02u",t/60,t%60);
        text(buf,cx,cy-4,s.drag.active ? sun : white,tall ? giant : big);
        const char* status=f.running ? (f.rest ? "REST" : "FOCUS") : (ready ? "READY" : "PAUSED");
        if (f.editable()) status=s.drag.active ? "5 MIN STEPS" : "DRAG TIME";
        text(status,cx,cy+(tall ? 33 : 24),s.drag.active ? sun : color,tall ? label : small);
        if (f.editable()) {
            int x=tall ? 30 : 42, y=tall ? 237 : 111;
            for (int a : {x,d.width()-x}) {
                plate(a-22,y-22,44,44,9);
                stroke(a-7,y,a+7,y,1.5,white);
                if (a!=x) stroke(a,y-7,a,y+7,1.5,white);
            }
            if (tall) text(s.drag.active ? "Lift to set" : "5 min steps",120,247,dim,small);
        } else if (tall) {
            if (gesture && f.running) strcpy(buf,"Turn back to pause");
            else snprintf(buf,sizeof(buf),"%d min %s",f.length(),f.rest ? "break" : "session");
            text(buf,cx,247,dim,small);
        }
        timerKeys(f.running ? "Pause" : ready ? "Start" : "Resume","Skip",color);
    }
#include "clock_faces.inc"
    void clockFace() {
        if (s.clock.valid() && s.face>=ClockFace::Orbit) { artClock(); return; }
        const Clock& t=s.clock;
        bool tall=s.portrait();
        int cx=d.width()/2,cy=tall ? 150 : 116;
        snprintf(buf,sizeof(buf),"%s %d/%d",faceNames[int(s.face)],int(s.face)+1,int(ClockFace::Count));
        top("Clock",sun,buf);
        if (!t.valid()) {
            text("Set local time",cx,cy-20,white,title);
            text(tall ? "USB: make sync" : "Connect USB and run make sync",cx,cy+20,dim,small);
            return;
        }
        if (s.face==ClockFace::Analog) {
            int r=tall ? 98 : 74;
            dot(cx,cy,r,panel);
            if (t.second) d.fillArc(cx,cy,r,r-2,-90,-90+6*t.second,sun);
            for (int i=0;i<60;++i)
                hand(cx,cy,i*6,r-(i%5 ? 8 : 16),r-6,i%5 ? 0.6 : 1.7,i%5 ? dim : white);
            hand(cx,cy,t.hour*30+t.minute*0.5,0,r*45/100,3,white);
            hand(cx,cy,t.minute*6+t.second*0.1,0,r*68/100,2,white);
            hand(cx,cy,t.second*6,-11,r*77/100,0.85,sun);
            dot(cx,cy,4,sun);
        } else if (tall) {
            snprintf(buf,sizeof(buf),"%02d:%02d",t.hour,t.minute);
            text(buf,cx,118,white,giant);
            snprintf(buf,sizeof(buf),"%02d SEC",t.second);
            text(buf,cx,174,sun,bold);
            for (int j=0;j<60;++j)
                d.fillRect(30+3*j,204,2,j%5 ? 7 : 15,j<t.second ? sun : line);
        } else {
            snprintf(buf,sizeof(buf),"%02d:%02d:%02d",t.hour,t.minute,t.second);
            text(buf,cx,110,white,giant);
            d.fillRect(31,158,258,5,panel);
            d.fillRect(31,158,t.second*258/60,5,sun);
        }
        const char* months[] = {"","Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
        snprintf(buf,sizeof(buf),"%s %d, %d",months[t.month],t.day,t.year);
        text(buf,cx,tall ? 281 : 214,sun);
    }
    void graph(const Quote& q, int x, int y, int w, int h, int cursor=-1) {
        if (!q.count) return;
        Color c = q.change >= 0 ? green : red;
        auto bounds = std::minmax_element(q.points,q.points+q.count);
        float low=*bounds.first, span=*bounds.second-low;
        int px = x, py = y;
        for (int j=0;j<q.count;++j) {
            int nx = q.count==1 ? x+w/2 : x + j*w/(q.count-1);
            int ny = y+h-(span>0 ? lroundf((q.points[j]-low)/span*h) : h/2);
            if (j) stroke(px,py,nx,ny,h<40 ? 0.85f : 1.3f,c);
            if (j==cursor) {
                d.drawFastVLine(nx,y-7,h+14,white);
                dot(nx,ny,5,white); dot(nx,ny,3,c);
            }
            px=nx; py=ny;
        }
        dot(px,py,h<40 ? 1 : 3,c);
    }
    const char* money(float v) {
        snprintf(buf,sizeof(buf),v >= 1e6 ? "%.1fM" : v >= 10000 ? "%.0f" : v<0.1f ? "%.5f" : "%.2f",
                 v >= 1e6 ? v/1e6 : v);
        return buf;
    }
    void markets() {
        const auto& m=s.market;
        top("Markets",green,"");
        const char* status = m.usb(s.now) ? "USB" : m.status;
        Color tint = dim;
        const auto& firstQuote=m.quotes[m.first][0];
        if (firstQuote.stamp) {
            if (!m.fresh(m.first,0,s.now)) { status="Saved"; tint=sun; }
            else {
                time_t stamp=firstQuote.stamp;
                struct tm utc{};
                gmtime_r(&stamp,&utc);
                strftime(buf,sizeof(buf),"%b %d",&utc);
                status=buf;
            }
        }
        text(status,211,20,tint,small,middle_right);
        if (m.size > rows) {
            plate(225,5,87,30,7);
            snprintf(buf,sizeof(buf),"%d / %d",1+m.first/rows,(m.size+rows-1)/rows);
            text(buf,260,20,white,small);
            arrow(294,20,1,green);
        } else text("1 DAY",302,20,dim,small,middle_right);
        for (int i=m.first;i<m.first+rows && i<m.size;++i) {
            const auto& q=m.quotes[i][0];
            int y=60+(i-m.first)*40;
            if (i>m.first) d.drawFastHLine(12,y-20,296,panel);
            Symbol symbol;
            fitSymbol(symbol,m.names[i],67,legend);
            text(symbol,12,y,white,fit(symbol,67),middle_left);
            if (!q.count) {
                text("No quote",305,y,dim,small,middle_right);
                continue;
            }
            graph(q,84,y-10,54,20);
            if (!m.fresh(i,0,s.now)) dot(150,y,2,sun);
            money(q.price);
            text(buf,222,y,white,fit(buf,68),middle_right);
            snprintf(buf,sizeof(buf),"%+.2f%%",q.change);
            text(buf,308,y,q.change>=0 ? green : red,fit(buf,80),middle_right);
        }
    }
    void groupHeader(bool total, int n) {
        rail(green);
        arrow(20,20,-1,blue);
        if (!terminal) arrow(28,20,-1,0x23778c);
        if (total) strcpy(buf,"Value");
        else if (n) snprintf(buf,sizeof(buf),"Top %d",n);
        else strcpy(buf,"Holdings");
        text(buf,terminal ? 34 : 44,20,white,bold,middle_left);
        plate(151,4,64,30,7);
        text(s.market.fiveDays ? "5D" : "1M",183,20,sun);
        plate(222,4,91,30,7,0x092925,terminal ? green : 0x17604d);
        text(total ? "List" : "Value",260,20,green);
        arrow(297,20,1,green);
    }
    void dateLabel(uint32_t stamp, int x, int y, textdatum_t align) {
        time_t t=stamp;
        struct tm utc{};
        gmtime_r(&t,&utc);
        strftime(buf,sizeof(buf),"%b %d",&utc);
        text(buf,x,y,dim,small,align);
    }
    void compare(const Basket& g) {
        // Keep six distinct series even in the single-hue Amber theme.
        const auto& plot=s.prefs.skin==Skin::Amber ? terminalTheme : static_cast<const Theme&>(*this);
        const Color palette[]={plot.green,terminal ? 0xffde70u : sun,plot.blue,plot.red,plot.violet,terminal ? 0xff95ccu : 0xffa442u};
        float lo=-0.1f, hi=0.1f;
        for (int j=0;j<g.size;++j) for (int k=0;k<g.count;++k) {
            lo=std::min(lo,g.returns[j][k]);
            hi=std::max(hi,g.returns[j][k]);
        }
        auto y=[&](float v){return 50+int(lroundf(94*(hi-v)/(hi-lo)));};
        auto x=[&](int k){return 48+259*k/(g.count-1);};
        for (int k=0;k<5;++k) d.drawFastVLine(48+k*259/4,49,97,panel);
        for (float v : {lo,hi}) {
            d.drawFastHLine(48,y(v),260,panel);
            snprintf(buf,sizeof(buf),fabsf(v)<1 ? "%.1f%%" : "%.0f%%",v);
            text(buf,42,y(v),dim,legend,middle_right);
        }
        d.drawFastHLine(48,y(0),260,0x566179);
        if (y(0)>65 && y(0)<129) text("0%",42,y(0),dim,legend,middle_right);
        for (int j=g.size-1;j>=0;--j) {
            auto pts=g.returns[j];
            for (int k=1;k<g.count;++k)
                stroke(x(k-1),y(pts[k-1]),x(k),y(pts[k]),1.0f,palette[j]);
            dot(307,y(pts[g.count-1]),2,palette[j]);
        }
        dateLabel(g.times[0],48,159,middle_left);
        dateLabel(g.times[g.count-1],308,159,middle_right);
        if (g.saved) text("Saved",175,159,sun,small);
        for (int j=0;j<g.size;++j) {
            int left=6+j%3*104, topY=171+j/3*34;
            if (terminal) d.drawRect(left,topY,100,30,line);
            else cut(left,topY,100,30,5,panel);
            d.fillRect(left+4,topY+7,terminal ? 1 : 3,16,palette[j]);
            LegendEntry item(s.market.names[g.ids[j]],g.returns[j][g.count-1],legend);
            text(item.symbol,left+10,topY+15,palette[j],legend,middle_left);
            text(item.change,left+96,topY+15,white,legend,middle_right);
        }
    }
    void usd(double amount) {
        char digits[48];
        snprintf(digits,sizeof(digits),"%.2f",amount);
        int whole=int(strlen(digits))-3, write=0;
        buf[write++]='$';
        for (int i=0;digits[i];++i) {
            if (i && i<whole && (whole-i)%3==0) buf[write++]=',';
            buf[write++]=digits[i];
        }
        buf[write]=0;
    }
    void portfolioValue(const Basket& g) {
        int cursor=s.market.valueCursor;
        if (cursor>=g.count) cursor=-1;
        const double value=cursor>=0 ? g.dollars[cursor] : g.value;
        const double gain=(value/g.dollars[0]-1)*100;
        Color c=gain>=0 ? green : red;
        usd(value);
        text(buf,13,62,white,title.width(buf)>180 ? fit(buf,180) : title,middle_left);
        snprintf(buf,sizeof(buf),"%+.2f%%",gain);
        text(buf,305,62,c,bold,middle_right);
        auto limits=std::minmax_element(g.dollars,g.dollars+g.count);
        double low=*limits.first, span=*limits.second-low;
        auto x=[&](int j) {return 14+j*292/(g.count-1);};
        auto y=[&](int j) {return span<=0 ? 137 : 184-int(lround(94*(g.dollars[j]-low)/span));};
        for (int i=1;i<g.count;++i) {
            for (int p=x(i-1);p<x(i);++p) {
                int start=y(i-1)+(y(i)-y(i-1))*(p-x(i-1))/(x(i)-x(i-1));
                Color fill=s.prefs.skin==Skin::Amber ? 0x7f4819u : gain>=0 ? 0x056959u : 0x702441u;
                if (!terminal || p%3==0) d.drawGradientVLine(p,start,192-start,fill,ink);
            }
        }
        for (int j=0;j<3;++j) d.drawFastHLine(14,90+47*j,292,line);
        for (int j=1;j<g.count;++j) stroke(x(j-1),y(j-1),x(j),y(j),1.4f,c);
        int i=cursor>=0 ? cursor : g.count-1;
        if (cursor>=0) d.drawFastVLine(x(i),85,106,white);
        dot(x(i),y(i),5,white); dot(x(i),y(i),3,c);
        dateLabel(g.times[0],14,202,middle_left);
        dateLabel(g.times[g.count-1],306,202,middle_right);
        if (cursor>=0) dateLabel(g.times[cursor],160,202,middle_center);
        else if (g.saved) text("Saved",160,202,sun,small);
        snprintf(buf,sizeof(buf),"Estimate / %d positions / Fixed shares",g.size);
        text(buf,160,225,dim,small);
    }
    void basket(bool total) {
        Basket g(s.market,s.now);
        groupHeader(total,s.market.holdingCount>=6 ? 6 : s.market.holdingCount);
        if (!g.ready()) {
            text(!g.size && !g.missing ? "No positions" :
                 g.missing ? "Waiting for quotes" : "No shared dates",160,100,white,title);
            text(s.market.usb(s.now) ? "Receiving prices over USB" : s.market.status,160,137,green);
            text(total ? "Tap List for individual prices" : "Tap Value, then List for prices",160,178,dim,small);
        } else if (total) portfolioValue(g);
        else compare(g);
    }
    void chart() {
        const auto& m = s.market;
        const auto& q = m.quotes[m.selected][m.range];
        if (!q.count) {
            top(m.names[m.selected],green,m.usb(s.now) ? "USB" : m.status);
            text("Waiting for prices",160,97,white,title);
            text(m.usb(s.now) ? "Checking the USB feed" : !strcmp(m.status,"USB only")
                 ? "Connect USB and run make sync" : "Check Wi-Fi or connect USB",160,128,dim,small);
        } else {
            time_t stamp = q.stamp;
            struct tm utc{};
            gmtime_r(&stamp,&utc);
            strftime(buf,sizeof(buf),"%b %d  %H:%M UTC",&utc);
            top(m.names[m.selected],white,buf);
            text(money(q.price),14,60,white,title,middle_left);
            snprintf(buf,sizeof(buf),"%s   %+.2f%%",q.currency,q.change);
            text(buf,305,60,q.change>=0 ? green : red,fit(buf,141),middle_right);
            for (int y=90;y<=158;y+=34) d.drawFastHLine(14,y,292,panel);
            graph(q,14,90,292,68,m.cursor);
            if (m.cursor>=0 && m.cursor<q.count)
                snprintf(buf,sizeof(buf),"Point %d / %d     %.2f %s",m.cursor+1,q.count,q.points[m.cursor],q.currency);
            else {
                auto bounds=std::minmax_element(q.points,q.points+q.count);
                snprintf(buf,sizeof(buf),"%sLow %.2f    High %.2f",
                         m.fresh(m.selected,m.range,s.now) ? "" : "Saved    ",*bounds.first,*bounds.second);
            }
            text(buf,160,178,dim,small.width(buf)>300 ? legend : small);
        }
        action(8,54,""); arrow(35,211,-1,white);
        action(69,88,"1D",m.range ? panel : green,m.range ? white : ink);
        action(163,88,"1M",m.range ? green : panel,m.range ? ink : white);
        action(258,54,""); arrow(285,211,1,white);
    }
    void dial(int cx, int cy) {
        dot(cx,cy,68,panel);
        d.drawCircle(cx,cy,58,line);
        for (int i=0;i<36;++i) hand(cx,cy,i*10,i%9 ? 63 : 57,67,0.8,i%9 ? line : blue);
    }
    void bubble(int cx, int cy, float x, float y, Color tint) {
        dial(cx,cy);
        for (int r : {17,38}) d.drawCircle(cx,cy,r,line);
        d.drawFastHLine(cx-65,cy,131,dim); d.drawFastVLine(cx,cy-65,131,dim);
        float factor=std::min(5.f,52.f/std::max(hypotf(x,y),0.01f));
        int bx=cx+int(x*factor), by=cy+int(y*factor);
        dot(bx,by,12,tint); dot(bx-4,by-4,3,white);
    }
    void edgeDial(int cx, int cy, float angle, Color tint) {
        dial(cx,cy);
        d.drawFastHLine(cx-58,cy,117,line);
        const auto& p=s.slope;
        if (p.locked()) {
            for (int sign : {-90,90}) for (int i=6;i<55;i+=9)
                hand(cx,cy,sign+p.reference.edge(),i,i+4,1.4f,blue);
        }
        for (int sign : {-90,90}) hand(cx,cy,sign+angle,0,55,2.3f,tint);
        dot(cx,cy,5,tint);
        dot(cx,cy,2,panel);
    }
    void transfer(bool edge) {
        // Two contact surfaces and a transfer arrow. Keep the same side down.
        for (int x : {91,229}) {
            const int w=edge ? 30 : 38, h=edge ? 42 : 13;
            auto color=x<160 ? blue : white;
            d.drawRect(x-w,106-h,2*w+1,h,color);
            if (edge) {
                d.drawRect(x-w+4,110-h,2*w-7,h-14,color);
                for (int i : {-12,0,12}) dot(x+i,101,1,color);
            }
            d.drawFastHLine(x-43,107,87,dim);
            for (int i=-36;i<=36;i+=9) d.drawLine(x+i,108,x+i-5,113,line);
        }
        d.drawFastHLine(142,86,36,blue);
        arrow(175,86,1,blue);
        text("Move to next surface",160,141,white,bold);
        text(edge ? "Use the same bottom edge" : "Keep the same edge up",160,166,dim,small);
    }
    void matchLevel() {
        const auto& p=s.slope;
        bool edge=p.edgeMode();
        snprintf(buf,sizeof(buf),edge ? "Ref %+.1f deg" : "Ref %.1f deg",p.angle(p.reference));
        top(edge ? "Edge locked" : "Back locked",blue,buf);
        action(8,149,"Unlock");
        if (!p.comparing) {
            transfer(edge);
            action(163,149,"Check now",blue,dark);
            return;
        }
        snprintf(buf,sizeof(buf),"+/- %.1f deg",Slope::tolerance);
        text(buf,237,211,dim,label);
        if (!p.valid) { text("Hold still",160,113,sun,title); return; }
        const bool close=p.error<=Slope::tolerance;
        const Color tint=close ? blue : sun;
        const int cx=233;
        if (p.matched) {
            d.fillRect(8,46,304,136,0x5af49bu);
            d.drawCircle(83,114,48,dark);
            stroke(57,114,76,133,5,dark);
            stroke(76,133,111,94,5,dark);
            text("MATCHED",cx,70,dark,title);
        } else {
            if (edge) edgeDial(81,113,p.live.edge(),tint);
            else {
                auto r=p.reference.cross(p.live);
                // Drop the axis closest to gravity. The two remaining axes
                // stay sensitive to tilt even with the case standing on end.
                float x=-r.y, y=-r.x;
                const auto& ref=p.reference;
                if (fabsf(ref.x)>fabsf(ref.z) && fabsf(ref.x)>fabsf(ref.y)) y=r.z;
                else if (fabsf(ref.y)>fabsf(ref.z)) x=r.z;
                if (p.error>175) y=1;
                bubble(81,113,x*Slope::degrees,y*Slope::degrees,tint);
            }
            auto cue=close ? "Hold still" : p.correction();
            text(cue,cx,68,tint,fit(cue,152));
        }
        Color fg=p.matched ? dark : white;
        snprintf(buf,sizeof(buf),"%.1f",p.error);
        text(buf,cx-10,113,fg,big);
        d.drawCircle(cx-5+big.width(buf)/2,100,4,fg);
        snprintf(buf,sizeof(buf),"Now %+.1f deg",p.live.edge());
        text(edge ? buf : "2-axis error",cx,158,p.matched ? dark : dim,small);
    }
    void level() {
        if (s.matching()) { matchLevel(); return; }
        const auto& p=s.slope;
        float x=s.x-s.zeroX, y=s.y-s.zeroY;
        const char* hint=!s.imu ? "No IMU" : !p.ready ? "Hold still" :
                         s.uprightLevel() ? "Tap to lock edge" : "Tap to lock back";
        top(s.relative ? "Relative" : "Level",blue,hint);
        if (!s.imu) { text("No motion sensor",160,110); return; }
        if (!s.relative && s.uprightLevel()) {
            edgeDial(90,112,p.live.edge(),blue);
            text("EDGE",185,62,blue,bold,middle_left);
            snprintf(buf,sizeof(buf),"%+.1f deg",p.live.edge());
            text(buf,185,91,white,bold,middle_left);
            text("BACK",185,134,blue,bold,middle_left);
            snprintf(buf,sizeof(buf),"%.1f deg",p.live.back());
            text(buf,185,161,white,bold,middle_left);
        } else {
            bool flat=hypotf(x,y)<1;
            bubble(90,112,x,y,flat ? green : blue);
            text(flat ? "LEVEL" : "TILT",185,66,flat ? green : blue,bold,middle_left);
            snprintf(buf,sizeof(buf),"X  %+.1f",x); text(buf,185,107,white,bold,middle_left);
            snprintf(buf,sizeof(buf),"Y  %+.1f",y); text(buf,185,137,white,bold,middle_left);
            text("degrees",185,162,dim,small,middle_left);
        }
        action(8,87,s.relative ? "Reset" : "Set zero");
        action(101,104,"Lock edge",p.ready ? blue : panel,p.ready ? dark : dim);
        action(211,101,"Lock back",p.ready ? blue : panel,p.ready ? dark : dim);
    }
#include "activity.inc"
    void lapHistory() {
        const auto& a=s.activity;
        snprintf(buf,sizeof(buf),"%u saved",unsigned(a.records));
        top("Lap log",green,buf);
        if (!a.kept) {
            text(a.available ? "No laps saved" : "Storage unavailable",160,98,white,bold);
            text("Stopwatch / Activity",160,129,dim,small);
        } else {
            text("LAP",12,54,dim,legend,middle_left);
            text("END",103,54,dim,legend,middle_left);
            text("VIA",167,54,dim,legend,middle_left);
            text("DURATION",307,54,dim,legend,middle_right);
            for (int row=0;row<4 && row+a.first<a.kept;++row) {
                const auto& lap=a.recent[row+a.first];
                const int y=79+row*29;
                snprintf(buf,sizeof(buf),"%u.%02u",unsigned(lap.session),unsigned(lap.lap));
                text(buf,12,y,white,fit(buf,86),middle_left);
                text(lap.time,103,y,dim,label,middle_left);
                text(lap.source=='t' ? "Turn" : lap.source=='b' ? "Tap" : lap.source=='k' ? "Knock" : "Stop",
                     166,y,lap.source=='s' ? sun : green,small,middle_left);
                unsigned ms=lap.duration;
                if (ms>=3600000) snprintf(buf,sizeof(buf),"%02u:%02u:%02u",ms/3600000,ms/60000%60,ms/1000%60);
                else snprintf(buf,sizeof(buf),"%02u:%02u.%02u",ms/60000,ms/1000%60,ms/10%100);
                text(buf,307,y,white,fit(buf,95),middle_right);
            }
        }
        action(8,87,"Newer",panel,a.first ? white : dim);
        action(101,118,"Activity",green,dark);
        action(225,87,"Older",panel,a.first+4<a.kept ? white : dim);
    }
    void stopwatch() {
        const auto& w=s.watch;
        const bool tall=s.portrait();
        int left=tall ? 134 : 210;
        rail(violet);
        arrow(20,20,-1,blue);
        text("Stopwatch",34,20,violet,fit("Stopwatch",left-38),middle_left);
        plate(left,5,d.width()-left-7,30,6,panel,line);
        text("Activity",(left+d.width()-7)/2-8,20,white,label);
        arrow(d.width()-20,20,1,green);
        unsigned ms=w.elapsed;
        if (ms<3600000) snprintf(buf,sizeof(buf),"%02u:%02u.%02u",ms/60000,ms/1000%60,ms/10%100);
        else snprintf(buf,sizeof(buf),"%02u:%02u:%02u",ms/3600000,ms/60000%60,ms/1000%60);
        int cx=d.width()/2;
        text(buf,cx,tall ? 103 : 96,white,tall ? big : giant);
        for (unsigned i=0;i<30;++i)
            slash(tall ? 29+6*i : 39+8*i,tall ? 143 : 130,tall ? 3 : 5,5,i<ms%1000*30/1000 ? violet : line);
        if (tall) {
            text(w.running ? "RUNNING" : w.elapsed ? "STOPPED" : "READY",cx,184,violet,label);
            d.drawFastHLine(14,207,212,line);
            if (w.laps) {
                snprintf(buf,sizeof(buf),"Lap %u",w.laps);
                text(buf,14,233,dim,fit(buf,94),middle_left);
                snprintf(buf,sizeof(buf),"%02u:%02u.%02u",w.lap/60000,w.lap/1000%60,w.lap/10%100);
                text(buf,226,233,white,bold,middle_right);
            } else text("No laps yet",cx,233,dim,small);
        } else if (w.laps) snprintf(buf,sizeof(buf),"Lap %u     %02u:%02u.%02u",w.laps,w.lap/60000,w.lap/1000%60,w.lap/10%100);
        else strcpy(buf,w.running ? "Running" : w.elapsed ? "Stopped" : "Ready");
        if (!tall) text(buf,160,151,violet,fit(buf,300));
        timerKeys(w.running ? "Stop" : "Start","Lap",violet,true);
    }
    void dice() {
        snprintf(buf,sizeof(buf),"Total  %d",s.die1+(s.twoDice ? s.die2 : 0));
        top("Dice",pink,s.rollLeft ? "Rolling..." : buf);
        int jump=s.rollLeft ? int(9*sin(s.rollLeft*0.04f)) : 0;
        die(s.twoDice ? 104 : 160,110+jump,42,s.die1,pink,0x991969);
        if (s.twoDice) die(216,110-jump,42,s.die2,blue,0x2e74a0);
        action(8,116,s.twoDice ? "Use 1 die" : "Use 2 dice");
        action(130,182,"Roll",pink,dark);
    }
    void render() {
        d.fillScreen(ink);
        if (s.focus.alert) {
            int cx=d.width()/2,dy=s.portrait() ? 35 : 0;
            tomato(cx,52+dy);
            text(s.focus.rest ? "Focus complete" : "Break complete",cx,110+dy,white,title);
            snprintf(buf,sizeof(buf),"Next up   %d min %s",s.focus.length(),s.focus.rest ? "break" : "focus");
            text(buf,cx,150+dy,dim,fit(buf,d.width()-20));
            action(32,d.width()-64,"Continue",green,ink);
            return;
        }
        switch (s.visiblePage()) {
        case Page::Home: home(); break;
        case Page::Settings: settings(); break;
        case Page::IdleSettings: idleSettings(); break;
        case Page::Network: networkInfo(); break;
        case Page::Motion: motionSettings(); break;
        case Page::Buttons: buttonSettings(); break;
        case Page::Focus: focus(); break;
        case Page::Markets: markets(); break;
        case Page::Compare: basket(false); break;
        case Page::Value: basket(true); break;
        case Page::Chart: chart(); break;
        case Page::Clock: clockFace(); break;
        case Page::Level: level(); break;
        case Page::Watch: stopwatch(); break;
        case Page::Activity: activityTracker(); break;
        case Page::LapLog: lapHistory(); break;
        case Page::Tools: moreTools(); break;
        case Page::Videos: videoLibrary(); break;
        case Page::Player: player(); break;
        case Page::Photos: photoFrame(); break;
        case Page::FrameSettings: frameSettings(); break;
        case Page::Memo: voiceMemo(); break;
        case Page::Dice: dice(); break;
        }
        holdProgress();
    }
};

} // namespace ui
inline void draw(M5Canvas& d, const State& state) { ui::Screen{d,state}.render(); }
} // namespace kit
