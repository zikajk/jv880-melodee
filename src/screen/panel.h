#pragma once
#include "sample_screen.h"
#include <array>
#include <deque>
#include <algorithm>
#include <string>
#include <vector>

namespace glass {
using std::string;
using std::to_string;
struct Cell { int id; const char* label; };
struct Row { const char* name; Cell cell[3]; };
struct Section { const char* title; int count; Row rows[5]; };
#include "../../build/sections.h"
struct Bank { string name; int start, count; };
struct Item { int id; string name; };
struct Sound { string name, state; };
struct Action {
    enum Kind { Set, Save, Remove, Restore, Recall, Select } kind;
    int id=0, value=0;
};
inline int bound(int n,int size) { return std::max(0,std::min(n,size-1)); }
inline int wrap(int n,int size) { return (n%size+size)%size; }
inline string number(int n) { return (n<10?"00":n<100?"0":"")+to_string(n); }
inline string clean(string s) {
    while(!s.empty() && s.back()==' ') s.pop_back();
    return s;
}
inline bool soundParam(int i) {
    return (i>=1 && i<=16) || (i>=225 && i<=414) || (i>=472 && i<=503);
}
struct Panel {
    enum View { Play, Browse, Tone, Patch } view=Play;
    int page=0, lane=0, toneSection=0, patchSection=0;
    int toneRows[6]={}, patchRows[6]={};
    bool ready=false, error=false, edited=false, warning=false;
    string status="Loading ROMs...", name, ring, message;
    int current=0, drops=0, cards=0, total=0, serial=-1;
    std::array<int,504> v{}, loaded{};
    string waves[4];
    std::vector<Bank> banks;
    std::vector<string> names, waveNames;
    std::vector<Item> favourites;
    Sound initial, last;
    int group=-1, waveSerial=-1, favCount=0;
    bool right=true;
    int bank=0, pick=-1, target=-1, pendingFav=-1, playingFav=-1;
    bool loading=false;
    int confirmSlot=-1;
    void cancelSelection() {
        due=confirm=0; target=pendingFav=confirmSlot=-1; actions.clear(); dirty();
    }
    long long due=0, confirm=0, until=0, dropUntil=0, touchedUntil=0;
    int touched=-1;
    std::deque<Action> actions;
    unsigned revision=1, drawn=0;
    int previous[3]={-1,-1,-1};
    bool live[3]={}, shift=false;
    uint32_t colour=0;
    void dirty() { ++revision; }
    void notice(const string& s,long long now,int duration=1500) {
        message=s; until=now+duration; dirty();
    }
    int tone() const { return view==Tone || (view==Play && page==3 && lane<4) ? lane : -1; }
    int first() const { for(int i=0;i<4;i++) if(v[13+i]) return i; return -1; }
    int section() const { return view==Tone?toneSection:view==Patch?patchSection:page; }
    int row() const { return view==Tone?toneRows[toneSection]:view==Patch?patchRows[patchSection]:page==3?lane:0; }
    const Section& part() const {
        return pages[view==Tone?4+6*lane+toneSection:view==Patch?28+patchSection:page];
    }
    const Cell* cells() const {
        return ready && row()<part().count ? part().rows[row()].cell : nullptr;
    }
    void controls(uint32_t* ids) const {
        const Cell* c=loading?nullptr:cells();
        for(int i=0;i<3;i++) ids[i]=c && c[i].id>=0?uint32_t(c[i].id):SAMPLE_SCREEN_NO_CONTROL;
    }
    bool isWave() const { return view==Tone && toneSection==0; }
    int waveId() const { return 244+43*lane; }
    bool changedRow() const {
        if(!cells()) return false;
        for(int i=0;i<3;i++) { int id=cells()[i].id; if(id>=0 && loaded[id]!=v[id]) return true; }
        return isWave() && loaded[waveId()]!=v[waveId()];
    }
    int selectedFav() const {
        return bank==0 && right && pick>=0 && pick<int(favourites.size()) ? favourites[pick].id : -1;
    }
    int keys() const {
        if(!ready || loading) return 0;
        bool erase=view==Play?edited:view==Browse?selectedFav()>=0:changedRow();
        return (tone()>=0?SAMPLE_SCREEN_KEY_MUTE:0) | (erase?SAMPLE_SCREEN_KEY_ERASE:0);
    }
    int bankOf(int patch) const {
        for(int i=int(banks.size())-1;i>0;--i) if(patch>=banks[i].start) return i;
        return 0;
    }
    int shown() const { return target>=0 ? target : current; }
    string title() const {
        if(pendingFav>=0) for(auto& f:favourites) if(f.id==pendingFav) return f.name;
        int p=shown();
        return p!=current && p>=0 && p<int(names.size()) && !names[p].empty()?names[p]:name;
    }
    int listSize() const { return bank?banks[bank].count:int(favourites.size()); }
    void focus() {
        pick=-1;
        int fav=pendingFav>=0?pendingFav:playingFav;
        if(!bank) {
            for(int i=0;i<int(favourites.size());i++) if(favourites[i].id==fav) pick=i;
        } else if(bank==bankOf(shown()) && fav<0) pick=shown()-banks[bank].start;
    }
    void queue(int p,int fav,long long now) {
        target=p; pendingFav=fav; due=now+200;
        if(fav<0 && p==current && playingFav<0 && !loading) { due=0; target=-1; }
    }
    void set(int id,int value) {
        v[id]=value; actions.push_back({Action::Set,id,value}); dirty();
    }
    void wheel(int delta,bool fast,long long now) {
        if(view==Browse) {
            int step=delta*(fast?10:1);
            if(!right) { bank=bound(bank+step,int(banks.size())); focus(); return; }
            int n=listSize(); if(!n) return;
            int next=pick<0?(step<0?n-1:0):bound(pick+step,n);
            if(next==pick) return;
            pick=next;
            queue(bank?banks[bank].start+pick:-1,selectedFav(),now);
        } else if(view==Tone || view==Patch) {
            if(fast && view==Tone) lane=bound(lane+delta,4);
            else if(isWave()) {
                if(!waveNames.empty() && group==v[waveId()-1]) set(waveId(),bound(v[waveId()]+delta,int(waveNames.size())));
                else notice("NO WAVES",now);
            } else {
                int& r=view==Tone?toneRows[toneSection]:patchRows[patchSection];
                r=bound(r+delta,part().count);
            }
        } else if(page==3) lane=bound(lane+delta,7);
        else {
            int p=shown();
            if(fast) {
                int b=std::max(1,bound(bankOf(p)+delta,int(banks.size())));
                if(b!=bankOf(p)) p=banks[b].start;
            } else p=bound(p+delta,total);
            if(p!=shown()) queue(p,-1,now);
        }
    }
    void input(const sample_screen_input_t& e,long long now) {
        if(!ready || banks.size()<2 || loading) return;
        dirty(); touched=-1; until=0; message.clear();
        if(e.kind!=SAMPLE_SCREEN_ERASE) confirm=0;
        if(e.kind==SAMPLE_SCREEN_WHEEL) wheel(e.value,e.shift!=0,now);
        else if(e.kind==SAMPLE_SCREEN_STEP) {
            if(view==Browse) { right=e.value>0; focus(); }
            else if(view==Tone) toneSection=wrap(toneSection+e.value,6);
            else if(view==Patch) patchSection=wrap(patchSection+e.value,6);
            else page=wrap(page+e.value,4);
        } else if(e.kind==SAMPLE_SCREEN_PUSH) {
            if(view!=Play) view=Play;
            else if(page!=3) {
                view=Browse; right=true; bank=pendingFav>=0 || playingFav>=0?0:bankOf(shown()); focus();
            } else if(lane<5) view=lane<4?Tone:Patch;
            else if(!loading && !due) actions.push_back({lane==5?Action::Save:Action::Select});
        } else if(e.kind==SAMPLE_SCREEN_MUTE && (keys()&SAMPLE_SCREEN_KEY_MUTE)) {
            int id=13+tone(); set(id,!v[id]);
        } else if(e.kind==SAMPLE_SCREEN_ERASE && (keys()&SAMPLE_SCREEN_KEY_ERASE)) {
            if(view==Browse) {
                if(now<confirm && confirmSlot==selectedFav()) {
                    actions.push_back({Action::Remove,selectedFav()}); confirm=0; due=0; pendingFav=-1; pick=-1;
                } else { confirmSlot=selectedFav(); confirm=now+2000; notice("ERASE AGAIN TO DELETE",now,2000); }
            } else if(view==Play) {
                due=0; target=pendingFav=-1; actions.push_back({Action::Restore});
            } else {
                for(int i=0;i<3;i++) { int id=cells()[i].id; if(id>=0 && v[id]!=loaded[id]) set(id,loaded[id]); }
                if(isWave()) set(waveId(),loaded[waveId()]);
                notice("ROW PUT BACK",now);
            }
        }
    }
    bool redraw(const sample_screen_frame_t& f,long long now) {
        if(f.redraw_all || colour!=f.colour || shift!=bool(f.shift)) dirty();
        colour=f.colour; shift=f.shift!=0;
        for(int k=0;k<3;k++) {
            if(previous[k]==f.pots[k] && live[k]==bool(f.pots_live[k])) continue;
            if(!f.redraw_all && previous[k]>=0 && previous[k]!=f.pots[k] && f.pots_live[k] && cells() && cells()[k].id>=0) {
                touched=k; touchedUntil=now+1000;
            }
            previous[k]=f.pots[k]; live[k]=f.pots_live[k]!=0; dirty();
        }
        if(drawn==revision) return false;
        drawn=revision; return true;
    }
};
} // namespace glass
