#include "gestures.hpp"
#include <array>
#include <cassert>

using namespace kit;

static void pixelsAndTouch() {
    static std::array<int,320*240> src, dst;
    for (int i=0;i<int(src.size());++i) src[i]=i;
    for (int q : {1,3}) {
        blitPortrait(dst.data(),src.data(),q);
        for (int v=0;v<320;++v) for (int u=0;u<240;++u) {
            int x=q==1 ? v : 319-v, y=q==1 ? 239-u : u;
            assert(dst[y*320+x]==v*240+u);
            auto p=logicalTouch(x,y,q);
            assert(p.x==u && p.y==v);
        }
    }
    auto p=logicalTouch(19,17,2);
    assert(p.x==300 && p.y==222);
}

struct Fixture {
    Gestures detector;
    State s;
    int count=0;
    Gesture last=Gesture::None;
    uint32_t t=UINT32_MAX-740;
    void hold(int ms,float x,float y,float z,float speed=0,bool touched=false) {
        for (int k=0;k<ms;k+=20) {
            s.tick(s.now+20);
            t+=20;
            auto event=detector.update(s,{t,x,y,z,speed},touched);
            if (event!=Gesture::None) {++count; last=event;}
        }
    }
};

static void quarterTurn() {
    Fixture f;
    f.s.page=Page::Focus;
    f.hold(500,0,1,0);
    f.hold(300,-1,0,0);
    f.hold(500,-.7f,.7f,0);
    f.hold(600,-1,0,0,200);
    f.hold(300,-1,0,0);
    assert(!f.s.focus.running && f.count==0);
    f.hold(100,-1,0,0);
    assert(f.s.focus.running && f.s.rotation()==1 && f.count==1 && f.last==Gesture::Turn);
    f.hold(1000,0,0,1);
    assert(f.s.focus.running && f.s.rotation()==1);
    f.hold(600,0,1,0);
    assert(!f.s.focus.running && f.count==2 && f.s.rotation()==0);
    auto paused=f.s.focus.left;
    f.hold(700,0,1,0);
    assert(paused==f.s.focus.left);
    f.hold(400,1,0,0);
    assert(f.s.focus.running && f.s.rotation()==3);
}

static void navigation() {
    Fixture f;
    f.s.market.size=11;
    f.s.market.holdingCount=6;
    f.hold(700,0,0,1);
    f.hold(1100,-.50f,0,.866f);
    assert(f.count==1 && f.s.page==Page::Compare && f.last==Gesture::Tilt);
    f.hold(2200,-.50f,0,.866f);
    assert(f.count==1);
    f.hold(1000,0,0,1);
    f.hold(400,-.50f,0,.866f);
    assert(f.count==2 && f.s.page==Page::Value);
    f.hold(1100,0,0,1);
    f.hold(400,.50f,0,.866f);
    assert(f.count==3 && f.s.page==Page::Compare);
    f.hold(1000,0,0,1);
    f.hold(80,.65f,0,1); f.hold(80,-.65f,0,1); f.hold(160,0,0,1);
    assert(f.count==4 && f.last==Gesture::Flick && f.s.page==Page::Value);
    f.hold(850,0,0,1);
    for (int i=0;i<8;++i) f.hold(60,i%2 ? -1.15f : 1.15f,0,1);
    assert(f.count==5 && f.last==Gesture::Shake && f.s.page==Page::Compare);
    f.hold(1000,0,0,1);
    f.hold(300,-.42f,0,.91f,0,true);
    assert(f.count==5);
    f.s.move(-1);
    assert(f.s.page==Page::Markets && f.s.market.first==10);
    f.s.move(1);
    assert(f.s.page==Page::Compare);
    f.s.openChart(0);
    f.s.move(-1);
    assert(f.s.market.selected==10);
    f.s.move(1);
    assert(f.s.market.selected==0);
    f.s.page=Page::Clock;
    f.s.move(1);
    assert(f.s.face==kit::ClockFace::Digital);
    f.s.page=Page::Focus;
    f.s.focus.running=true;
    f.s.move(-1);
    assert(f.s.page==Page::Watch && f.s.focus.running);
    f.s.shake();
    assert(f.s.page==Page::Home && f.s.focus.running);
    f.s.move(-1);
    assert(f.s.page==Page::Focus);
    f.s.prefs.shakeBack=f.s.prefs.flick=f.s.prefs.tiltNav=false;
    f.s.move(1); f.s.move(-1,true); f.s.shake();
    assert(f.s.page==Page::Focus);
    f.s.page=Page::Dice;
    f.s.shake();
    assert(f.s.page==Page::Dice && f.s.rollLeft);
}

static void idleRotation() {
    Fixture f;
    f.s.setClock(2026,1,1,12,30,0);
    f.s.page=Page::Dice;
    f.s.updateIdle(60000);
    f.hold(700,0,0,1);
    f.hold(100,2,0,1); // A shake can't roll the hidden dice.
    assert(f.s.idleActive && !f.s.rollLeft && f.count==0);
    f.hold(700,0,1,0);
    f.hold(700,-1,0,0);
    assert(f.s.portrait() && f.s.idleActive && f.last==Gesture::Turn);
    f.s.touchDown(88,180);
    assert(f.s.page==Page::Dice && !f.s.idleActive && !f.s.portrait() && !f.s.rollLeft);
}

static void ordinaryMovement() {
    Fixture f;
    f.hold(700,0,0,1);
    // Pick up from the desk and slowly change the viewing angle.
    for (float a=0;a<1.57f;a+=0.04f) f.hold(20,0,std::sin(a),std::cos(a),105);
    f.hold(700,0,1,0);
    assert(f.count==0 && f.s.page==Page::Home);
    f.s.page=Page::Level;
    f.hold(800,0,0,1);
    f.hold(600,-.5f,0,.866f);
    assert(f.s.page==Page::Level && f.count==0);
    f.s.page=Page::Focus;
    f.s.focus.alert=true;
    f.hold(1200,0,0,1);
    for (int i=0;i<10;++i) f.hold(60,i%2 ? -1.1f : 1.1f,0,1);
    assert(f.s.focus.alert && !f.s.focus.running && f.s.page==Page::Focus);
}

int main() {
    pixelsAndTouch();
    quarterTurn();
    navigation();
    idleRotation();
    ordinaryMovement();
}
