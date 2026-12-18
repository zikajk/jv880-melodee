// Standalone: generate with tools/split_glass.py first. No ROMs or SDK needed.
#include <cassert>
#include <chrono>
#include <cstdio>
#include "params_gen.h"
#include "screen/draw.h"
using namespace glass;
int main() {
    Panel p;
    p.banks={{"FAVOURITES",0,0},{"Preset A",0,64},{"Preset B",64,64}};
    p.names.resize(128,"Test");p.total=128;p.name="Warm Glass";
    p.group=0;p.waveNames={"1 Saw","2 Sine","3 Bell"};p.ready=true;
    p.favourites={{3,"Test"}};p.v[13]=1;p.v[474]=1;p.v[472]=78;p.v[473]=49;
    p.v[3]=78;p.v[4]=49;p.v[5]=20;p.v[475]=20;p.loaded=p.v;
    uint32_t ids[3]; long long now=2000;
    auto event=[&](uint32_t k,int d=1,bool shift=false){p.input({k,d,shift},now++);};
    auto step=[&](int n){event(SAMPLE_SCREEN_STEP,n);};
    auto turn=[&](int n,bool shift=false){event(SAMPLE_SCREEN_WHEEL,n,shift);};
    auto push=[&](){event(SAMPLE_SCREEN_PUSH);};
    auto check=[&](int a,int b,int c){p.controls(ids);assert(ids[0]==unsigned(a)&&ids[1]==unsigned(b)&&ids[2]==unsigned(c));};
    check(3,4,5);turn(3);assert(p.due==now+199 && p.target==3);turn(-3);assert(!p.due);
    push();step(-1);turn(1);assert(!p.due && p.bank==2);step(1);assert(p.pick==-1 && !p.due);
    turn(1);assert(p.target==64);turn(1,true);assert(p.target==74);check(3,4,5);
    step(-1);turn(-2);step(1);turn(1);assert(p.keys()==2);event(SAMPLE_SCREEN_ERASE);
    assert(p.actions.empty());event(SAMPLE_SCREEN_ERASE);assert(p.actions.front().kind==Action::Remove);p.actions.clear();push();
    step(-1);check(476,477,247);turn(1);push();check(286,288,289);assert(p.keys()==1);
    turn(1);assert(p.actions.front().id==287 && p.actions.front().value==1 && p.keys()==3);
    event(SAMPLE_SCREEN_ERASE);assert(p.v[287]==0);step(3);turn(4);check(487,484,-1);
    turn(1,true);check(495,492,-1);event(SAMPLE_SCREEN_MUTE);assert(p.v[15]);push();
    turn(3);check(-1,-1,-1);push();assert(p.actions.back().kind==Action::Save);
    turn(-1);push();step(-1);check(-1,-1,-1);assert(p.keys()==0);push();assert(p.lane==4);
    p.edited=true;event(SAMPLE_SCREEN_ERASE);assert(p.actions.back().kind==Action::Restore);
    p.cancelSelection();
    p.view=Panel::Tone;p.toneSection=0;p.lane=1;p.loading=true;
    check(-1,-1,-1);turn(1);assert(p.actions.empty() && p.keys()==0);
    p.loading=false;p.view=Panel::Play;p.page=0;
    turn(1);assert(p.due);p.cancelSelection();assert(!p.due && p.target<0);
    int count=0;
    for(int w:{240,320}) for(int h:{160,218}) {
        std::vector<uint32_t> pix((w+1)*h,0xdeadbeef);
        sample_screen_frame_t f{};f.width=w;f.height=h;f.stride=w+1;f.pixels=pix.data();f.pots[0]=29;f.pots[2]=104;
        auto paint=[&](){
            p.controls(ids);
            for(auto id:ids) assert(id==SAMPLE_SCREEN_NO_CONTROL || (id<504 && soundParam(id) && g_pspecs[id].max>g_pspecs[id].min));
            p.dirty();assert(p.redraw(f,now));Canvas(f,p).draw();assert(!p.redraw(f,now));
            for(int y=0;y<h;y++) assert(pix[y*(w+1)+w]==0xdeadbeef);
            ++count;
        };
        p.view=Panel::Play;p.page=0;p.lane=0;p.bank=1;p.pick=0;
        for(int i=0;i<3;i++){paint();push();paint();push();step(1);}
        for(int i=0;i<7;i++) {
            p.lane=i;paint();if(i>=5) continue;
            push();
            for(int s=0;s<6;s++) {
                turn(-30);
                for(int r=0;r<p.part().count;r++) {assert(p.row()==r);paint();turn(1);}
                step(1);
            }
            push();
        }
        p.page=0;f.shift=1;paint();f.pots_live[0]=1;f.pots[0]=78;paint();assert(p.touched==0);p.touched=-1;
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<200;i++) Canvas(f,p).draw();
        printf("%d x %d FILTER: %.3f ms\n",w,h,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/200);
    }
    printf("OK: %d layouts\n",count);
}
