// Included in JV880Plugin. Only its worker accesses the engine for this panel.
private:
    std::mutex panelMutex_;
    glass::Panel panel_;
    std::atomic<bool> hasScreen_{false}, hasKeys_{false};
    int lastKeys_=-1, nextName_=0;
    long long nextDraw_=0, loadStarted_=0;
    unsigned notified_=0;
    bool resnapshot_=false;

    std::string readText(const std::string& key) {
        char text[256];
        return engineGet(key.c_str(),text,sizeof text)?glass::clean(text):std::string();
    }
    int readInt(const std::string& key) { return std::atoi(readText(key).c_str()); }
    void requestPanel(int flags) {
        if(hasScreen_ && host_ && effect_)
            host_(effect_,audioMasterVendorSpecific,SAMPLE_SCREEN_VST2,flags,nullptr,0);
    }
    void sendKeys(int keys) {
        if(hasKeys_ && keys!=lastKeys_) {
            lastKeys_=keys;
            host_(effect_,audioMasterVendorSpecific,SAMPLE_SCREEN_VST2_KEYS,keys,nullptr,0);
        }
    }
    void indexBanks() {
        auto& p=panel_;
        p.total=readInt("total_patches");
        p.cards=readInt("expansion_count");
        int n=readInt("bank_count");
        if(p.total<=0 || n<=0) return;
        p.banks={{"FAVOURITES",0,0}};
        for(int i=0;i<n;++i) {
            auto k="bank_"+std::to_string(i)+"_";
            int start=readInt(k+"start"),count=readInt(k+"count");
            if(count>0 && start>=0 && start+count<=p.total)
                p.banks.push_back({readText(k+"name"),start,count});
        }
        p.names.resize(p.total);
        p.ready=p.banks.size()>1;
        p.dirty();
    }
    void refreshFavourites() {
        auto& p=panel_;
        p.favourites.clear();
        if(!p.last.state.empty()) p.favourites.push_back({64,p.last.name});
        std::lock_guard<std::mutex> g(favMu_);
        p.favCount=0;
        for(int i=0;i<kFavSlots;i++) if(favs_[i].used) {
            p.favourites.push_back({i,favs_[i].name}); ++p.favCount;
        }
        if(p.view==glass::Panel::Browse && p.bank==0) p.focus();
        p.dirty();
    }
    void remember() {
        auto& p=panel_;
        if(!p.edited) return;
        auto state=engineState();
        if(!state.empty()) p.last={p.name,state};
    }
    void changeSound(int target,int slot,long long now) {
        auto& p=panel_;
        // Take the requested copy before LAST EDIT is replaced.
        std::string state;
        if(slot==64) state=p.last.state;
        else if(slot>=0) {std::lock_guard<std::mutex> g(favMu_);state=favs_[slot].state;}
        else if(slot==-2) state=p.initial.state;
        p.due=0;
        if((slot!=-1 && state.empty()) || (slot==-1 && target<0)) {
            p.target=p.pendingFav=-1; p.notice("NO PATCH",now);return;
        }
        remember();
        int before=readInt("patch_serial");
        if(!state.empty()) applyState(state);
        else selectPatch(target);
        // A state restore can replace NVRAM in place without moving the preset.
        resnapshot_=readInt("patch_serial")==before && readInt("preset")==p.current;
        p.loading=true; loadStarted_=now;
        if(slot!=-2) p.playingFav=slot==64?-1:slot;
        refreshFavourites();
        requestPanel(SAMPLE_SCREEN_RUN);
    }
    void panelAction(glass::Action act,long long now) {
        using A=glass::Action;
        auto& p=panel_;
        if(act.kind==A::Set) {
            ccSet(act.id,param(act.id).toNormalised(float(act.value)));
            requestPanel(SAMPLE_SCREEN_RUN);
        } else if(act.kind==A::Save) {
            std::string state=engineState();
            if(state.empty()) {p.notice("NOT READY",now);return;}
            int i=0;
            {
                std::lock_guard<std::mutex> g(favMu_);
                while(i<kFavSlots && favs_[i].used) ++i;
                if(i==kFavSlots) {p.notice("FAVOURITES FULL",now);return;}
                favs_[i]={true,p.name,state}; nameProgram(i);
            }
            favDirty_=true;refreshFavourites();
            p.notice("SAVED "+glass::number(i+1)+" "+p.name,now);
        } else if(act.kind==A::Remove) {
            if(act.id==64) p.last={};
            else {
                std::lock_guard<std::mutex> g(favMu_);
                favs_[act.id]={};nameProgram(act.id);favDirty_=true;
                if(p.playingFav==act.id) p.playingFav=-1;
            }
            refreshFavourites();p.notice("DELETED",now);
        } else if(act.kind==A::Restore) {
            changeSound(-1,-2,now);p.notice("SOUND PUT BACK",now);
        } else if(act.kind==A::Select && p.total>1) {
            int n=std::uniform_int_distribution<int>(0,p.total-2)(rng_);
            p.target=n+(n>=p.current);changeSound(p.target,-1,now);
        }
    }
    void panelValues(long long now,bool full,bool texts) {
        auto& p=panel_;
        const int serial=readInt("patch_serial");
        bool snapshot=p.serial!=serial || resnapshot_;
        if(snapshot) {
            // Avoid capturing old values during the worker's 300 ms pot hold-off.
            if(!full || resnapshot_) {resync_=true;}
            for(int i=1;i<=503;i++) if(glass::soundParam(i)) {
                hostAt_[i]=0;
                int val=readInt(g_pspecs[i].key);
                p.v[i]=std::clamp(val,int(g_pspecs[i].min),int(g_pspecs[i].max));
                store(i,float(p.v[i]));
            }
            p.name=readText("patch_name");p.current=readInt("preset");
            p.initial={p.name,engineState()};
            if(!p.loading) p.playingFav=-1;
            p.serial=serial; p.loaded=p.v; p.edited=false; p.loading=false; resnapshot_=false;
            if(!p.due) p.target=p.pendingFav=-1;
            refreshFavourites(); p.dirty();
        } else if(!p.loading) {
            for(int i=1;i<=503;i++) if(glass::soundParam(i)) {
                int val=int(std::lround(get(i)));
                if(p.v[i]!=val) {p.v[i]=val;p.dirty();}
                if(val!=p.loaded[i] && !p.edited) {p.edited=true;p.dirty();}
            }
        } else if(now-loadStarted_>5000) {
            p.loading=false;p.target=p.pendingFav=-1;p.notice("LOAD TIMED OUT",now);
        }
        if(snapshot || texts) for(int i=0;i<4;i++) {
            auto wave=readText("wavename_"+std::to_string(i));
            if(p.waves[i]!=wave) {p.waves[i]=wave;p.dirty();}
        }
        // Prime the first tone at load, before the wheel opens WAVE.
        int waveGroup=p.isWave()?p.v[p.waveId()-1]:p.v[243];
        if((snapshot || p.isWave()) && (p.group!=waveGroup || serial!=p.waveSerial)) {
            p.group=waveGroup;p.waveSerial=serial;
            auto group=std::to_string(p.group);
            int n=std::min(256,readInt("wave_count_"+group));
            p.waveNames.clear();
            for(int i=0;i<n;i++) p.waveNames.push_back(readText("wave_label_"+group+"_"+std::to_string(i)));
            p.dirty();
        }
        if(tick_%25==0) {
            int drops=readInt("underruns");
            if(drops>p.drops) {p.dropUntil=now+1200;p.dirty();}
            p.drops=drops;
            if(p.view==glass::Panel::Patch && p.patchSection==5) {
                auto s=readText("audio_diag");auto i=s.find("ring=");
                if(i!=std::string::npos) {auto ring=s.substr(i+5,s.find(' ',i)-i-5);if(p.ring!=ring){p.ring=ring;p.dirty();}}
            }
        }
        if(p.warning!=(now<p.dropUntil)) {p.warning=now<p.dropUntil;p.dirty();}
    }
    void panelTick(long long now,bool full,bool texts) {
        std::unique_lock<std::mutex> guard(panelMutex_,std::try_to_lock);
        if(!guard) return;
        auto& p=panel_;
        if(!p.ready) {
            if(readInt("loading_complete")) indexBanks();
            else {
                auto s=readText("loading_status");bool error=!readInt("is_loading");
                if(p.status!=s || error!=p.error) {p.status=s;p.error=error;p.dirty();}
            }
        }
        if(p.ready) {
            // Incremental indexing keeps the emulator responsive with a full card set.
            auto fetch=[&](int i) {
                if(i>=0 && i<p.total && p.names[i].empty()) {
                    p.names[i]=readText("patch_"+std::to_string(i)+"_name");
                    if(i==p.target || p.view==glass::Panel::Browse) p.dirty();
                }
            };
            for(int i=0;i<32 && nextName_<p.total;i++) fetch(nextName_++);
            fetch(p.target);
            if(p.view==glass::Panel::Browse && p.bank) {
                int start=p.banks[p.bank].start+std::max(0,p.pick-4);
                for(int i=0;i<10;i++) fetch(start+i);
            }
            while(!p.actions.empty()) {auto act=p.actions.front();p.actions.pop_front();panelAction(act,now);}
            panelValues(now,full,texts);
            if(p.due && now>=p.due && !p.loading) changeSound(p.target,p.pendingFav,now);
            if(p.until && now>=p.until) {p.until=0;p.message.clear();p.dirty();}
            if(p.touched>=0 && now>=p.touchedUntil) {p.touched=-1;p.dirty();}
        }
        if(notified_!=p.revision && now>=nextDraw_) {
            notified_=p.revision; nextDraw_=now+30; guard.unlock();requestPanel(0);
        }
    }
public:
    void openPanel() {
        if(!host_ || !effect_) return;
        hasKeys_=host_(effect_,audioMasterCanDo,0,0,const_cast<char*>(SAMPLE_SCREEN_VST2_KEYS_CANDO),0)==1;
        if(host_(effect_,audioMasterCanDo,0,0,const_cast<char*>(SAMPLE_SCREEN_VST2_CANDO),0)==1) hasScreen_=true;
    }
    static JV880Plugin& fromScreen(const void* plugin) {
        return *static_cast<JV880Plugin*>(static_cast<const AEffect*>(plugin)->object);
    }
    static bool drawPanel(const void* plugin,const sample_screen_frame_t* f) {
        auto& j=fromScreen(plugin);auto& p=j.panel_;
        std::lock_guard<std::mutex> guard(j.panelMutex_);
        j.sendKeys(p.keys());
        if(!p.redraw(*f,nowMs())) return false;
        glass::Canvas(*f,p).draw();return true;
    }
    static bool inputPanel(const void* plugin,const sample_screen_input_t* e) {
        auto& j=fromScreen(plugin);
        std::lock_guard<std::mutex> guard(j.panelMutex_);
        j.panel_.input(*e,nowMs());j.sendKeys(j.panel_.keys());return true;
    }
    static void controlPanel(const void* plugin,uint32_t ids[3]) {
        auto& j=fromScreen(plugin);
        std::lock_guard<std::mutex> guard(j.panelMutex_);j.panel_.controls(ids);
    }
