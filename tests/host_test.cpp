// Minimal VST2 regression host. The plug-in and its data live in an isolated folder.
#include "mpc_vst2_abi.h"
#include "storage.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <dlfcn.h>
#include <filesystem>
#include <thread>
using namespace std::chrono_literals;
namespace fs = std::filesystem;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) {
    return op == audioMasterVersion ? 2400 : 0;
}
int main() {
    char dir[] = "build/host.XXXXXX";
    assert(mkdtemp(dir));
    auto folder = fs::absolute(dir);
    fs::create_directories(folder / "VST");
    fs::create_directories(folder / "jv880-roms");
    fs::copy_file("plugin.json", folder / "plugin.json");
    auto lib = folder / "VST/test.so";
    fs::copy_file("build/jv880-native.so", lib);
    auto file = folder / "jv880-roms/jv880-favourites.dat";
    glass::FavBank bank;
    std::string json = R"({"version":2,"preset":1})";
    assert(glass::commitBank(file,"",bank,-1,{true,"One",json}) == 0);
    void* so = dlopen(lib.c_str(), RTLD_NOW);
    assert(so);
    auto entry = reinterpret_cast<AEffect* (*)(audioMasterCallback)>(dlsym(so,"VSTPluginMain"));
    assert(entry);
    auto* e = entry(host);
    assert(e && e->numParams == 667 && e->numPrograms == 65);
    auto dispatch = [&](int op, VstIntPtr n=0, void* p=nullptr, float arg=0.f) {
        return e->dispatcher(e,op,0,n,p,arg);
    };
    dispatch(effOpen); dispatch(effSetSampleRate,0,nullptr,44100); dispatch(effSetBlockSize,128); dispatch(effMainsChanged,1);
    char name[64]{};
    dispatch(effSetProgram,1); dispatch(effGetProgramName,0,name);
    assert(std::string(name)=="1 One");
    assert(!dispatch(effSetChunk,1,json.data()));
    assert(dispatch(effSetChunk,json.size(),json.data()));
    uint8_t* bytes = nullptr;
    auto n = dispatch(effGetChunk,0,&bytes);
    assert(n > 10000);
    std::vector<uint8_t> saved(bytes,bytes+n);
    e->setParameter(e,3,1);
    assert(!dispatch(effSetChunk,n-1,saved.data()));
    assert(e->getParameter(e,3)==1);
    saved[4] = 3;
    assert(!dispatch(effSetChunk,n,saved.data()));
    saved[4] = 2;
    assert(dispatch(effSetChunk,n,saved.data()));
    for(int dir : {1,-1}) for(int i=0;i<128;++i) {
        int step=dir>0?i:127-i;
        e->setParameter(e,3,((step*1000+63)/127)/1000.f);
        assert(std::lround(e->getParameter(e,3)*127)==step);
    }
    e->setParameter(e,3,.504f); e->setParameter(e,474,.1f);
    std::this_thread::sleep_for(350ms);
    assert(std::lround(e->getParameter(e,3)*127)==64 && e->getParameter(e,474)==0);
    dispatch(effSetProgram,1);
    e->setParameter(e,508,1);
    VstMidiEvent cc{}; cc.type=kVstMidiType; cc.byteSize=sizeof cc; cc.midiData[0]=0xb0;
    VstEvents events{}; events.numEvents=1; events.events[0]=reinterpret_cast<VstEvent*>(&cc);
    float block[2][128]{}; float* channels[]={block[0],block[1]};
    for (auto msg : {std::pair{99,3}, {98,124}, {6,127}}) {
        cc.midiData[1]=msg.first; cc.midiData[2]=msg.second;
        dispatch(effProcessEvents,0,&events);
        e->processReplacing(e,nullptr,channels,128);
    }
    std::this_thread::sleep_for(60ms);
    assert(e->getParameter(e,508)==0);
    dispatch(effMainsChanged,0); dispatch(effClose); dlclose(so);
    assert(glass::readBank(file,"",bank) && bank[0].used);
    fs::remove_all(folder);
    puts("OK: VST2 chunks and local action isolation");
}
