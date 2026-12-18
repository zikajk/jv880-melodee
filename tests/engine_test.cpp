// Exercise the real transport without starting the emulator or using ROMs.
#include "dsp/jv880_plugin.cpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <memory>
int main() {
    auto in = std::make_unique<jv880_instance_t>();
    auto* inst = in.get();
    inst->loading_complete = 1;
    int16_t block[256];
    std::fill_n(block,256,1234);
    auto start = std::chrono::steady_clock::now();
    for (int i=0;i<100;i++) v2_render_block(inst,block,128);
    assert(std::chrono::steady_clock::now()-start < std::chrono::milliseconds(100));
    for (int v : block) assert(v==0);
    assert(inst->underrun_count==100);
    uint8_t on[]={0x90,60,100}, off[]={0x80,60,0};
    for (int i=0;i<1000;i++) v2_on_midi(inst,on,3,0);
    assert(inst->live_in==448 && inst->lost_midi==552);
    v2_on_midi(inst,off,3,0);
    assert(inst->live[448].bytes[0]==0x80);
    for (int i=0;i<64;i++) v2_on_midi(inst,off,3,0);
    assert(inst->emergency);
    char dir[]="build/cards.XXXXXX";
    assert(mkdtemp(dir));
    std::filesystem::create_directories(std::string(dir)+"/roms/expansions");
    strcpy(inst->module_dir,dir);
    auto& x=inst->expansions[0];
    strcpy(x.filename,"SR-JV80-01.bin");
    strcpy(inst->expansion_files[0],x.filename);
    std::string file = std::string(dir)+"/roms/expansions/"+x.filename;
    int fd=open(file.c_str(), O_CREAT|O_RDWR,0600);
    assert(fd>=0 && !ftruncate(fd,EXPANSION_SIZE_2MB)); close(fd);
    x.identity=0x10002; x.rom_size=inst->expansion_sizes[0]=EXPANSION_SIZE_2MB;
    x.patch_count=2; x.patches_offset=100;
    inst->expansion_count=inst->expansion_file_count=1;
    inst->rom2=(uint8_t*)calloc(1,ROM2_SIZE);
    v2_build_patch_list(inst);
    assert(inst->total_patches==194);
    v2_save_cache(inst);
    free(inst->patches); inst->patches=nullptr;
    assert(v2_load_cache(inst) && inst->total_patches==194);
    assert(truncate((std::string(dir)+"/roms/" CACHE_FILENAME).c_str(),17)==0);
    assert(!v2_load_cache(inst));
    inst->mcu=new MCU();
    pthread_mutex_init(&inst->req_mutex,nullptr);
    pthread_mutex_init(&inst->ring_mutex,nullptr);
    inst->current_expansion=-1;
    for(int depth=1;depth<=16;depth++) {
        char value[64];
        const char* key="nvram_tone_0_fxmdepth";
        v2_set_param(inst,key,std::to_string(depth).c_str());
        assert(v2_get_param(inst,key,value,sizeof value)>0 && atoi(value)==depth);
    }
    v2_set_param(inst,"factory_reload","0");
    assert(inst->patch_serial==1);
    char state[16384];
    int len=v2_get_param(inst,"state",state,sizeof state);
    std::string canonical;
    assert(len>0 && glass::parseState(state,canonical));
    v2_set_param(inst,"state",R"({"preset":200,"card_hi":1,"card_lo":2,"card_local":1})");
    assert(inst->current_patch==193 && inst->req_patch==193);
    v2_set_param(inst,"state",R"({"preset":2,"card_hi":1,"card_lo":3,"card_local":0})");
    assert(inst->patch_failed && inst->current_patch==193);
    pthread_mutex_destroy(&inst->req_mutex); pthread_mutex_destroy(&inst->ring_mutex);
    delete inst->mcu; free(inst->patches); free(inst->rom2);
    std::filesystem::remove_all(dir);
    puts("OK: live rendering, MIDI pressure, cache and card restore");
}
