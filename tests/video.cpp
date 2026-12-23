#include "kit.hpp"
#include <cassert>
using namespace kit;

static void tap(State& s,int x,int y) {
    s.touchDown(x,y);
    s.touchUp();
}

int main() {
    Movie files[]={
        {{{'P','K','V','1'},1350,1,"","Feature",0},""},
        {{{'P','K','V','1'},100,0,"","Short",0},""},
        {{{'P','K','V','1'},30,1,"Trip","A",0},""},
        {{{'P','K','V','1'},40,1,"Trip","B",0},""},
        {{{'P','K','V','1'},50,1,"Trip","C",0},""}
    };
    assert(files[0].valid(5000000) && !files[0].valid(5000));
    assert(!files[0].valid(0x80000000ull));
    State s;
    s.tick(UINT32_MAX-200);
    auto& v=s.video;
    s.page=Page::Tools;
    s.media.sd=true;
    tap(s,140,210);
    assert(s.page==Page::Videos && v.scan);
    v.scan=false;
    v.items=files;
    v.count=5;
    assert(v.row(2)==2 && v.groupSize(2)==3 && v.row(3)<0);
    tap(s,250,20);
    assert(v.style==2);
    tap(s,130,60);
    assert(s.page==Page::Player && v.playing);
    s.tick(s.now+3000);
    assert(v.position==3000 && !v.controls(s.now));
    s.updateIdle(90000);
    assert(!s.idleActive);
    tap(s,160,125);
    s.tick(s.now+1000);
    assert(!v.playing && v.position==3000);
    s.touchDown(90,170);
    s.touchMove(100,10);
    s.touchUp();
    assert(v.volume==100 && v.selected==0 && !v.playing);
    s.touchDown(12,211);
    s.touchMove(160,210);
    s.touchUp();
    assert(v.position==67500);
    s.shortPress(1);
    s.touchDown(180,120);
    s.touchMove(80,120);
    s.tick(s.now+500);
    assert(v.position==67500 && v.target==37500);
    s.touchUp();
    assert(v.position==37500 && v.playing);
    s.touchDown(180,120);
    s.touchMove(0,120);
    s.touchUp(true);
    assert(v.position==37500);
    tap(s,290,100);
    assert(v.selected==1);
    s.tick(s.now+10001);
    assert(!v.playing && v.position==10000);
    tap(s,40,100);
    assert(v.selected==0 && v.playing);
    tap(s,20,20);
    assert(s.page==Page::Videos && !v.playing);
    tap(s,160,132);
    assert(v.folder==2 && v.row(2)==4 && v.row(3)<0);
    s.shortPress(1);
    assert(v.selected==2);
    s.tick(s.now+3000);
    assert(v.selected==3 && v.playing);
    s.shortPress(2);
    assert(v.selected==4);
    s.tick(s.now+5000);
    assert(!v.playing);
    tap(s,300,100);
    assert(v.selected==2);
    s.touchDown(160,100);
    s.focus.alert=true;
    s.tick(s.now+10);
    assert(!v.touching);
    tap(s,160,100);
    assert(s.page==Page::Focus);
}
