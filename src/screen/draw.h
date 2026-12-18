#pragma once
#include "panel.h"
#include <cmath>
#include <cctype>

namespace glass {
using Color=uint32_t;
constexpr Color bg=0x101820, stripe=0x192631, rule=0x364554, muted=0x8897a5,
    sub=0xb1c2cf, fg=0xf1f7fc, cyan=0x6bd9ff, lcd=0xd1e965, ink=0x192304, red=0xff5945;
struct Font { int size, cap; const unsigned char* pixels; int widths[95]; };
#include "../../build/type.h"
inline int ascii(unsigned char c) { return c>=32 && c<127?c-32:31; }
inline int width(const string& s,const Font& ft=small) {
    int n=0; for(char c:s) n+=ft.widths[ascii(c)]; return n;
}
inline Color blend(Color a,Color b,int amount) {
    constexpr Color rb=0xff00ff, g=0xff00;
    int inv=256-amount;
    return ((((a&rb)*inv+(b&rb)*amount)>>8)&rb) | ((((a&g)*inv+(b&g)*amount)>>8)&g);
}
struct Canvas {
    const sample_screen_frame_t& f;
    const Panel& p;
    int w,h,bar,top,hint,foot;
    bool compact;
    Canvas(const sample_screen_frame_t& frame,const Panel& model):f(frame),p(model),w(f.width),h(f.height) {
        compact=w<288; bar=h<195?26:32; top=bar+(h<195?19:23);
        foot=h-(h<195?47:63); hint=foot-(h<195?18:20);
    }
    void dot(int x,int y,Color c) {
        if(unsigned(x)<f.width && unsigned(y)<f.height) f.pixels[y*f.stride+x]=c;
    }
    void fill(int x,int y,int r,int b,Color c) {
        x=std::max(0,x); r=std::min(w-1,r); b=std::min(h-1,b);
        if(x>r) return;
        for(int i=std::max(0,y);i<=b;i++) std::fill_n(f.pixels+i*f.stride+x,r-x+1,c);
    }
    void line(int x,int y,int r,int b,Color c) {
        int n=std::max(1,std::max(std::abs(x-r),std::abs(y-b)));
        for(int i=0;i<=n;i++) {int u=x+(r-x)*i/n,v=y+(b-y)*i/n;dot(u,v,c);dot(u,v+1,c);}
    }
    // Centre vertically on the cap height. Shrink long bank names horizontally only.
    int text(int x,int y,const string& s,Color c=fg,const Font& ft=small,int align=0,int limit=0) {
        int len=width(s,ft), span=limit?std::min(limit,len):len;
        if(!len) return x;
        x-=span*align/2; y-=ft.cap/2+3;
        int start=x,advance=0;
        for(char ch:s) {
            int k=ascii(ch), a=ft.widths[k]; advance+=a;
            int end=start+advance*span/len;
            for(int j=0;j<ft.size+4;j++) {
                int yy=y+j; if(unsigned(yy)>=f.height) continue;
                const auto* src=ft.pixels+(j*95+k)*ft.size;
                for(int i=x;i<end;i++) if(unsigned(i)<f.width) {
                    unsigned char mask=src[std::min(ft.size-1,(i-x)*a/(end-x))];
                    if(mask) { auto& dst=f.pixels[yy*f.stride+i]; dst=blend(dst,c,mask); }
                }
            }
            x=end;
        }
        return x;
    }
    void matrix(int x,int y,const string& name,int space) {
        // Five columns per glyph, low bit at the top.
        static const unsigned char letters[][5]={
            {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
            {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
            {65,65,127,65,65},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
            {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
            {62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
            {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
            {3,4,120,4,3},{97,81,73,69,67},{62,81,73,69,62},{0,66,127,64,0},
            {98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},{39,69,69,69,57},
            {62,73,73,73,50},{1,113,9,5,3},{54,73,73,73,54},{38,73,73,73,62},
            {20,8,62,8,20},{8,8,8,8,8},{0,96,96,0,0},{0,0,0,0,0}};
        string chars="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789*-. ";
        if(compact || int(name.size())*12>space) { text(x,y,name,ink,small,0,space);return; }
        for(unsigned char c:name) {
            auto k=chars.find(char(std::toupper(c)));
            if(k==string::npos) text(x+5,y,string(1,c),ink,small,1,11);
            else for(int i=0;i<5;i++) for(int j=0;j<7;j++) if(letters[k][i]&(1<<j))
                fill(x+2*i,y-7+j*2,x+2*i+1,y-6+j*2,ink);
            x+=12;
        }
    }
    string value(int id) const {
        if(id<0) return "-";
        const auto& spec=g_pspecs[id]; int n=p.v[id];
        if(n>=0 && n<spec.nchoices) return spec.choices[n];
        return to_string(n);
    }
    void header() {
        int cw=w-(compact?77:96), tag=compact?49:57;
        fill(3,2,cw+2,bar-2,0x04080a); fill(5,4,cw,bar-4,lcd);fill(7,6,tag,bar-6,ink);
        int b=p.bankOf(p.shown());
        string bank=b==1?"A":b==2?"B":b==3?"I":"X"+to_string(b-3);
        text((tag+7)/2,bar/2,bank+" "+number(p.shown()-p.banks[b].start+1),lcd,small,1,tag-10);
        matrix(tag+6,bar/2,p.title()+(p.loading||p.due?"...":p.edited?"*":""),cw-tag-8);
        int step=compact?17:21;
        for(int i=0;i<4;i++) {
            int x=w-6-4*step+step*i+step/2,y=bar/2;bool on=p.v[13+i];
            if(p.tone()==i) {fill(x-step/2+2,y-11,x+step/2-2,y+11,cyan);fill(x-step/2+3,y-10,x+step/2-3,y+10,bg);}
            fill(x-6,y-8,x+6,y-5,on?0xf53029:0x51312f);
            if(on) fill(x-5,y-7,x+5,y-6,0xff9b77);
            text(x,y+3,to_string(i+1),on?fg:muted,small,1);
        }
        int y=(bar+top)/2;
        fill(6,top-2,w-7,top-2,rule);
        if(p.view==Panel::Browse) {
            text(8,y,"BROWSE",cyan);text(w-8,y,p.right?"BANK   > PATCH":"BANK <   PATCH",fg,small,2); return;
        }
        bool lanes=p.view==Panel::Play && p.page==3;
        int x=7;
        if(!lanes) {
            string scope=p.view==Panel::Play?"ALL":p.view==Panel::Tone?"T"+to_string(p.lane+1):"PATCH";
            int sw=width(scope)+10; fill(7,y-8,7+sw,y+7,cyan);text(12,y,scope,bg);x=14+sw;
        }
        x=text(x,y,p.part().title,lanes?cyan:fg,compact?small:title)+10;
        for(int i=0;i<(p.view==Panel::Play?4:6);i++,x+=compact?8:11)
            fill(x,y-2,x+(compact?5:8),y+1,i==p.section()?(p.colour?p.colour:cyan):rule);
        if(lanes) {
            text(w-(compact?58:81),y,"LEVEL",sub,small,2);text(w-13,y,"PAN",sub,small,2);
        } else if(p.warning) text(w-8,y,"DROP!",red,small,2);
        else if(p.view==Panel::Play && p.first()>=0) {
            int t=p.first();text(w-10,y,"T"+to_string(t+1)+(p.page==0?"   "+value(474+t*8):""),sub,small,2);
        } else if(p.view==Panel::Tone && !p.v[13+p.lane]) text(w-9,y,"OFF",sub,small,2);
    }
    void footer() {
        fill(0,foot,w-1,h-1,0x111921);
        bool shortRow=h-foot<55;
        for(int k=0;k<3;k++) {
            int a=k*w/3,b=(k+1)*w/3,mid=(a+b)/2;
            if(k) fill(a,foot+5,a,h-6,rule);
            int id=p.cells()?p.cells()[k].id:-1;
            if(id<0) {text(mid,(h+foot)/2,"-",muted,title,1);continue;}
            text(mid,foot+(shortRow?9:12),p.cells()[k].label,sub,small,1,b-a-6);
            text(mid,foot+(shortRow?24:32),value(id),fg,shortRow?title:big,1,b-a-10);
            const auto& spec=g_pspecs[id];
            int l=a+(compact?9:12),r=b-(compact?10:13),y=h-(shortRow?10:13);
            auto pos=[&](float v){return l+int(std::lround((v-spec.min)*(r-l)/(spec.max-spec.min)));};
            int zero=spec.min<0?pos(0):l, mark=pos(p.v[id]);
            fill(l,y-1,r,y+1,0x425361);fill(std::min(mark,zero),y-1,std::max(mark,zero),y+1,cyan);
            fill(mark-1,y-3,mark+1,y+3,cyan);
            if(spec.min<0) fill(zero,y-4,zero,y+4,fg);
            if(!f.pots_live[k] && f.pots[k]>=0) {
                int x=l+(r-l)*f.pots[k]/127;
                for(int j=0;j<5;j++) fill(x-j,y+3+j,x+j,y+3+j,fg);
            }
        }
    }
    void hints() {
        fill(0,hint,w-1,foot-1,stripe); int y=(hint+foot)/2;
        bool play=p.view==Panel::Play, lanes=play && p.page==3, browse=p.view==Panel::Browse;
        string note=p.message;
        if(note.empty() && p.loading) note="LOADING CARD";
        if(note.empty() && p.first()<0) note="ALL TONES OFF";
        if(note.empty() && p.shift) note=string("SHIFT + WHEEL   ")+(browse?"10 ROWS":play&&!lanes?"BANK":p.view==Panel::Tone?"TONE":lanes?"LANE":"ROW");
        if(!note.empty()) {text(w/2,y,note,lcd,small,1,w-10);return;}
        int count=p.tone()>=0 && !compact?3:2;
        string labels[]={"WHEEL","PUSH","MUTE"};
        string actions[]={browse?(p.right?"Patch":"Bank"):lanes?"Lane":play?"Patch":p.isWave()?"Wave":"Row",
            !play?"Back":!lanes?"Browse":p.lane==5?"Save":p.lane==6?"Random":"Edit", "T"+to_string(p.tone()+1)};
        for(int i=0;i<count;i++) {
            int x=i*w/count, mid=x+w/count/2;
            if(i) fill(x,hint+4,x,foot-5,rule);
            int start=mid-(width(labels[i])+5+width(actions[i]))/2;
            text(text(start,y,labels[i],cyan)+5,y,actions[i]);
        }
    }
    void grid(int l,int t,int r,int b) {
        for(int i=1;i<8;i++) for(int y=t+2;y<b;y+=4) dot(l+i*(r-l)/8,y,rule);
        for(int i=1;i<4;i++) for(int x=l;x<r;x+=4) dot(x,t+i*(b-t)/4,rule);
    }
    void filter(int t,int l,int a,int r,int b) {
        int base=472+8*t, mode=p.v[base+2];
        grid(l,a,r,b);
        if(!mode) {text((l+r)/2,(a+b)/2,"FILTER OFF",sub,title,1);return;}
        int peak=l+(r-l)*p.v[base]/127, prev=0;
        for(int x=l;x<=r;x++) {
            float u=float((x-peak)*(mode==1?1:-1))/(r-l);
            float bend=std::clamp((u+.012f)*9.f,0.f,1.f);
            float q=std::max(0.f,1.f-u*u*135.f);
            int y=a+int((b-a)*(.52f+.39f*bend*bend*(3-2*bend)-.43f*p.v[base+1]/127*q*q));
            fill(x,y,x,b,x%3?0x183446:0x1b3d51);
            if(x!=l) line(x-1,prev,x,y,cyan);
            prev=y;
        }
        int y=a+int((b-a)*(.532f-.43f*p.v[base+1]/127));
        for(int j=y+5;j<b;j+=3) dot(peak,j,sub);
        fill(peak-3,y-3,peak+3,y+3,cyan);fill(peak-1,y-1,peak+1,y+1,bg);
        int end=std::clamp(peak+(r-l)*p.v[base+3]/127,l,r),dir=end>peak?1:-1;
        if(std::abs(end-peak)>6) {
            line(peak+dir*4,y,end,y,lcd);
            for(int j=0;j<5;j++) fill(end-dir*j,y-j,end-dir*j,y+j,lcd);
        }
    }
    void envelope(int t,int section,int l,int a,int r,int b,int stage) {
        int base=243+t*43, xbase=472+t*8;
        int tm=base+(section==1?10:section==2?18:25),lv=base+(section==1?6:section==2?14:22);
        int dur[4]={p.v[tm]+5,p.v[tm+1]+5,p.v[tm+2]+5,p.v[section==3?xbase+7:tm+3]+5};
        int span=dur[0]+dur[1]+dur[2]+dur[3]+30;
        grid(l,a,r,b);
        int x=l,y=section==1?(a+b)/2:b;
        for(int i=0;i<4;i++) {
            int next=x+dur[i]*(r-l)/span;
            int val=section==3 && i==3?0:p.v[lv+i]+(section==1?63:0);
            int ny=b-val*(b-a)/127;
            Color col=stage==i+1?lcd:stage<0 && i==3?muted:cyan;
            if(i==3) next=r;
            line(x,y,next,ny,col); x=next;y=ny;
            fill(x-2,y-2,x+2,y+2,col);
            if(i==2) {int hold=30*(r-l)/span;line(x,y,x+hold,y,col);x+=hold;}
        }
    }
    void play() {
        int t=p.first(),a=top+3,b=hint-6;
        if(t<0) {text(w/2,(a+b)/2,"TONES: MUTE TO ENABLE",sub,title,1);return;}
        if(!p.page) filter(t,10,a,w-11,b);
        if(p.page==1) {
            envelope(t,3,10,a,w-11,b,-1);
            text(w-8,a+6,"REL: SPACE",sub,small,2);
        }
        if(p.page==2) {
            text(9,a+8,"RELEASE",sub);
            int end=12+(w/2-20)*p.v[10]/127;
            line(9,a+18,end,b,cyan);line(end,b,w/2,b,sub);
            for(int i=0;i<2;i++) {
                int y=a+7+(b-a)*i/2; text(w/2+10,y,value(235+3*i),fg,small,0,w/2-20);
                fill(w/2+10,y+10,w-10,y+12,rule);fill(w/2+10,y+10,w/2+10+(w/2-20)*p.v[11+i]/127,y+12,i?lcd:cyan);
            }
        }
    }
    template<class RowDraw> void list(int l,int r,int n,int cursor,bool focus,RowDraw drawRow) {
        if(!n) return;
        int slots=std::min(n,(hint-top)/16),start=std::clamp(cursor-slots/2,0,n-slots);
        if(n==7 && slots>=5 && cursor<=3) start=0;
        for(int j=0;j<slots;j++) {
            int i=start+j,a=top+j*(hint-top)/slots,b=top+(j+1)*(hint-top)/slots;
            bool selected=i==cursor && focus;
            fill(l,a,r,b-1,selected?cyan:i==cursor?rule:i%2?bg:stripe);
            drawRow(i,(a+b)/2,selected?bg:fg);
        }
        if(n>slots) {fill(r+1,top,r+2,hint-1,rule);fill(r+1,top+start*(hint-top)/n,r+2,top+(start+slots)*(hint-top)/n,cyan);}
    }
    void tones() {
        list(5,w-6,7,p.lane,true,[&](int i,int y,Color col){
            if(i<4) {
                bool on=p.v[13+i]; if(!on && i!=p.lane) col=muted;
                text(10,y,"T"+to_string(i+1),col);text(compact?34:41,y,on?"ON":"OFF",col);
                auto s=p.waves[i]; auto pos=s.find(' '); if(pos!=string::npos) s=s.substr(pos+1);
                int left=compact?69:83, right=w-(compact?58:81);
                text(left,y,s,col,small,0,right-left-30);
                text(right,y,value(476+i*8),col,small,2);text(w-13,y,value(477+i*8),col,small,2);
            } else if(i==4) text(10,y,"PATCH      "+value(228)+"     "+value(235)+"     "+value(238),col,small,0,w-20);
            else text(10,y,i==5?"SAVE FAVOURITE     "+to_string(p.favCount)+" / 64":"RANDOM PATCH",col);
        });
    }
    void browse() {
        int split=w*2/5;
        list(5,split-4,int(p.banks.size()),p.bank,!p.right,[&](int i,int y,Color c){text(9,y,p.banks[i].name,c,small,0,split-15);});
        if(!p.listSize()) {
            text(split+6,top+10,"NO FAVOURITES YET",sub,small,0,w-split-12);
            text(split+6,top+29,"SAVE ON TONES",sub);return;
        }
        list(split,w-6,p.listSize(),p.pick,p.right,[&](int i,int y,Color c){
            string s;
            if(p.bank) s=number(i+1)+"  "+p.names[p.banks[p.bank].start+i];
            else {auto& item=p.favourites[i];s=(item.id==64?"LAST EDIT: ":number(item.id+1)+"  ")+item.name;}
            text(split+5,y,s,c,small,0,w-split-12);
        });
    }
    void editor() {
        if(p.isWave()) {
            if(p.waveSerial!=p.serial || p.group!=p.v[p.waveId()-1]) {
                text(w/2,(top+hint)/2,p.waves[p.lane],fg,title,1,w-16);return;
            }
            if(p.waveNames.empty()) {text(w/2,(top+hint)/2,"NO CARD",sub,title,1);return;}
            list(5,w-6,int(p.waveNames.size()),p.v[p.waveId()],true,[&](int i,int y,Color c){text(10,y,p.waveNames[i],c);});return;
        }
        if(p.view==Panel::Patch && p.patchSection==5) {
            int d=(hint-top)/3;
            text(9,top+d/2,"JV-880   2.0.4    ROM OK    CARDS  "+to_string(p.cards),fg,small,0,w-18);
            text(9,top+d*3/2,"BANKS  "+to_string(p.banks.size()-1)+"     PATCHES  "+to_string(p.total),sub);
            text(9,top+d*5/2,"DROPS  "+to_string(p.drops)+"     RING  "+p.ring,p.warning?red:cyan,small,0,w-18);return;
        }
        auto& section=p.part();int n=section.count;
        bool across=(hint-top)<16*n;
        int l=across?10:72,a=top+(across?23:6),r=w-11,b=hint-7;
        for(int i=0;i<n;i++) {
            int y=across?top+8:top+(2*i+1)*(hint-top)/(2*n);
            int x=across?5+i*(w-10)/n:5;
            int end=across?5+(i+1)*(w-10)/n-2:61;
            fill(x,y-8,end,y+7,p.row()==i?cyan:stripe);
            text((x+end)/2,y,section.rows[i].name,p.row()==i?bg:sub,small,1,end-x-2);
        }
        if(p.view==Panel::Tone && p.toneSection<=3) {
            if(p.toneSection==2 && !p.row()) filter(p.lane,l,a,r,b);
            else envelope(p.lane,p.toneSection,l,a,r,b,p.row());
        } else if(p.view==Panel::Tone) {
            int id=243+43*p.lane+(p.toneSection==4?28:36),form=p.v[id];
            grid(l,a,r,b);int prev=0;
            for(int x=l;x<=r;x++) {
                float u=float(x-l)/(r-l)*(1+p.v[id+(p.toneSection==4?2:1)]/64.f);u-=int(u);
                float wave=form==0?1-4*std::abs(.5f-u):form==1?std::sin(u*6.283185f):form==2?2*u-1:form==3?(u<.5f?1.f:-1.f):0.f;
                int y=(a+b)/2-int(wave*(b-a)*.44f);
                if(x!=l && form<4) line(x-1,prev,x,y,cyan);
                prev=y;
            }
            if(form>=4) text((l+r)/2,(a+b)/2,value(id),cyan,title,1);
        } else {
            for(int i=0;i<n;i++) {
                int y=top+(2*i+1)*(hint-top)/(2*n);string s;
                for(auto& c:section.rows[i].cell) if(c.id>=0) s+=string(c.label)+" "+value(c.id)+"   ";
                text(l,y,s,p.row()==i?fg:muted,small,0,r-l);
            }
        }
    }
    void draw() {
        fill(0,0,w-1,h-1,bg);
        if(!p.ready) {
            text(9,13,"JV-880    /    SPLIT GLASS",lcd,title);
            text(9,37,p.status,p.error?red:cyan,small,0,w-18);
            if(p.error) {
                const char* lines[]={"v1.0.0 dump: Melodee/Plugins/","sd88me - VST - JV-880/","jv880-roms/roms/","jv880_rom1.bin   jv880_rom2.bin","jv880_waverom1.bin   jv880_waverom2.bin","jv880_nvram.bin"};
                for(int i=0;i<6;i++) text(9,59+i*17,lines[i],i<3?fg:sub,small,0,w-18);
            }
            return;
        }
        header();footer();hints();
        if(p.touched>=0 && p.cells() && p.cells()[p.touched].id>=0) {
            auto c=p.cells()[p.touched];int y=(top+hint)/2;
            text(w/2-10,y,c.label,sub,title,2,w/2-15);text(w/2+10,y,value(c.id),cyan,big,0,w/2-15);
        } else if(p.view==Panel::Browse) browse();
        else if(p.view!=Panel::Play) editor();
        else if(p.page==3) tones();
        else play();
    }
};
} // namespace glass
