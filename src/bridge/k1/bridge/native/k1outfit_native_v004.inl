// Included in the existing bridge frame owner, after its native inventory helpers.
#include "name_format_v001.h"
namespace k1outfit01 {
namespace vm = kja_testkit_native;
namespace saber = kja_sabergui_native;
constexpr char pending[] = "K1OUTFIT01 pending";
using k1outfit_name::max_name;
using k1outfit_name::format;
struct Loc { void* strings; int strref; };
static_assert(sizeof(Loc)==8, "K1 campaign uses the x86 TSL host");
using SetSubstring = int (__thiscall*)(Loc*,int,const vm::ExoStr*,unsigned char);
using ReadSubstring = int (__thiscall*)(Loc*,int,vm::ExoStr*);
using InitLoc = Loc* (__thiscall*)(Loc*);
using DropLoc = void (__thiscall*)(Loc*);
using DropText = void (__thiscall*)(vm::ExoStr*);
inline bool valid(uint32_t id){return id && id!=vm::invalid_object;}
inline void release(vm::ExoStr& text){
    if(text.c)reinterpret_cast<DropText>(saber::vmaddr::exo_dtor)(&text);
}
// KOTOR passes its own encoded bytes. Append only ASCII and never shorten a character.
inline bool folder(){
    wchar_t ini[MAX_PATH]{};
    path(ini,L"kja_bridge.ini");
    return kja_k1class::admitted_for(ini);
}
inline bool pins(const vm::Vm& v){
    const auto handlers=reinterpret_cast<const uintptr_t*>(v.table);
    struct Handler {int slot;uintptr_t at;const char* bytes;};
    static const Handler used[]={
        {200,0x685500,"\x55\x8b\xec\x6a\xff\x68\x20\xa5"},
        {253,0x683bd0,"\x55\x8b\xec\x6a\xff\x68\x78\xa9"},
        {548,0x6875e0,"\x55\x8b\xec\x83\xec\x2c\x89\x4d"},
        {30,0x681050,"\x55\x8b\xec\x6a\xff\x68\xb0\xa3"},
        {155,0x680f20,"\x55\x8b\xec\x83\xec\x30\x89\x4d"},
        {339,0x680830,"\x55\x8b\xec\x81\xec\xd4\x00\x00"},
        {340,0x680830,"\x55\x8b\xec\x81\xec\xd4\x00\x00"},
        {29,0x681350,"\x55\x8b\xec\x83\xec\x28\x89\x4d"},
        {168,0x689560,"\x55\x8b\xec\x6a\xff\x68\xb8\xab"}
    };
    for(const auto& h:used)if(handlers[h.slot]!=h.at||memcmp(reinterpret_cast<const void*>(h.at),h.bytes,8))return false;
    struct Site {uintptr_t at;const char* bytes;};
    static const Site sites[]={
        {0x735240,"\x55\x8b\xec\x6a\xff\x68\x7b\x1f"}, // CExoLocString ctor
        {0x735360,"\x55\x8b\xec\x83\xec\x10\x89\x4d"}, // dtor
        {0x735440,"\x55\x8b\xec\x6a\xff\x68\x48\x04"}, // same setter as native GFF reader
        {0x735860,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b"}, // literal substring by id
        {0x601740,"\x55\x8b\xec\x6a\xff\x68\xab\x4e"}, // item reader
        {0x602dd0,"\x55\x8b\xec\x83\xec\x78\x89\x4d"}, // item save writer
        {vm::item_by_id_fn,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b"},
        {vm::push_int_fn,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b"},
        {vm::push_string_fn,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b"},
        {vm::push_object_fn,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b"},
        {vm::pop_object_fn,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b"},
        {vm::stack_resize_fn,"\x55\x8b\xec\x83\xec\x20\x89\x4d"},
        {saber::vmaddr::pop_string,"\x55\x8b\xec\x51\x89\x4d\xfc\x8b"},
        {saber::vmaddr::exo_dtor,"\x55\x8b\xec\x83\xec\x08\x89\x4d"}
    };
    for(const auto& s:sites)if(memcmp(reinterpret_cast<const void*>(s.at),s.bytes,8))return false;
    return true;
}
inline bool tagged(const vm::Vm& v,const char* tag,uint32_t& result){
    char key[33]{};vm::ExoStr s{};vm::copy_name(key,tag,s);
    const int d=vm::depth(v);
    bool ok=false;
    __try {ok=vm::push_int(v,0)&&vm::push_string(v,&s)&&vm::run(v,200,2)>=0&&vm::pop_object(v,&result);}
    __finally {vm::restore(v,d);}
    return ok&&vm::depth(v)==d;
}
inline bool player_name(const vm::Vm& v,uint32_t pc,char (&out)[max_name+8]){
    const int d=vm::depth(v);vm::ExoStr text{};bool ok=false;
    __try {
        if(vm::push_object(v,pc)&&vm::run(v,253,1)>=0&&
            reinterpret_cast<int(__thiscall*)(uintptr_t,vm::ExoStr*)>(saber::vmaddr::pop_string)(v.vm,&text))
            ok=format(text.c,out)!=0;
    } __finally {release(text);vm::restore(v,d);}
    return ok&&vm::depth(v)==d;
}
inline bool literal(Loc& loc,const char* expected){
    if(!loc.strings||loc.strref!=-1)return false;
    vm::ExoStr text{};bool same=false;
    __try {
        same=reinterpret_cast<ReadSubstring>(0x735860)(&loc,0,&text)!=0&&text.c&&!strcmp(text.c,expected);
    } __finally {release(text);}
    return same;
}
inline uintptr_t candidate(uint32_t id){
    if(!valid(id))return 0;
    const uintptr_t app=*reinterpret_cast<uintptr_t*>(vm::app_global);
    const uintptr_t server=app?vm::at<uintptr_t>(app,8):0;
    if(!server)return 0;
    const uintptr_t it=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(vm::item_by_id_fn)(server,id);
    if(!it||vm::at<int>(it,0x0c)!=85||vm::at<uint8_t>(it,0x2a5)!=2||
       vm::at<uint8_t>(it,0x2a6)!=1||(vm::at<uint32_t>(it,0x2cc)&0xffff)!=1)return 0;
    return literal(vm::at<Loc>(it,0x2c0),pending)?it:0;
}
inline bool personalize(uintptr_t it,char* name){
    Loc temp{};
    reinterpret_cast<InitLoc>(0x735240)(&temp);
    bool ok=false;
    __try {
        vm::ExoStr text{name,static_cast<uint32_t>(strlen(name)+1)};
        if(temp.strings&&reinterpret_cast<SetSubstring>(0x735440)(&temp,0,&text,0)&&literal(temp,name)){
            // Both lists use the game's allocator. Publish a complete verified value on this thread.
            Loc& slot=vm::at<Loc>(it,0x2c0);
            if(literal(slot,pending)){
                Loc old=slot;slot=temp;temp=old;
                ok=literal(slot,name);
                if(!ok){old=slot;slot=temp;temp=old;}
            }
        }
    } __finally {reinterpret_cast<DropLoc>(0x735360)(&temp);}
    return ok;
}
// The private name marker exists only on the one module-local UTI. Keep the retail tag for quests.
// Walk actual container items. The body-slot fallback covers looting/equipping before the first idle tick.
inline bool scan(const vm::Vm& v,uint32_t owner,uintptr_t& match){
    uint32_t id=vm::invalid_object;
    for(int j=0;j<=512;++j){
        if(!saber::sbr2host::object_action(v,j?340:339,owner,id))return false;
        if(!valid(id))return true;
        if(j==512)return false;
        const uintptr_t it=candidate(id);
        if(it){
            char tag[33]{};uint32_t possessor=vm::invalid_object;
            if(!saber::sbr2host::tag(v,id,tag)||_stricmp(tag,"G_A_CLOTHES01")||
               !saber::sbr2host::object_action(v,29,id,possessor)||possessor!=owner||(match&&match!=it))return false;
            match=it;
        }
    }
    return false;
}
// Keep C++ objects in a separate frame from the SEH guard.
__declspec(noinline) inline void tick_impl(ULONGLONG now,ULONGLONG& next,bool& disabled){
    const auto world=kja_script::read();
    if(world.fault||world.loading||world.no_world||world.player_id!=polled_equipment.player_id||kja_form_native::save_load_flag())return;
    vm::Vm v{};if(vm::open(v)!=vm::Open::ok||vm::depth(v)!=0)return;
    if(!pins(v)){disabled=true;log("K1OUTFIT01 native signature mismatch");return;}
    uint32_t pc=vm::invalid_object,locker=vm::invalid_object;
    if(!saber::sbr2host::object_action(v,548,0,pc,false)||pc!=world.player_id||
       !tagged(v,"end_locker01",locker)||!valid(locker))return;
    vm::ItemInfo clothing{};
    if(!vm::possessed(v,locker,"G_A_CLOTHES01",clothing))return;
    uintptr_t it=clothing.valid?candidate(clothing.id):0;
    if(!it){
        if(!vm::possessed(v,pc,"G_A_CLOTHES01",clothing))return;
        it=clothing.valid?candidate(clothing.id):0;
        if(clothing.valid&&!it&&!scan(v,pc,it))return; // Several same-tag garments after looting.
    }
    uint32_t equipped=vm::invalid_object;
    if(!vm::in_slot(v,vm::slot_body,pc,equipped))return;
    auto body=candidate(equipped);
    if(body){char tag[33]{};if(!saber::sbr2host::tag(v,equipped,tag)||_stricmp(tag,"G_A_CLOTHES01"))body=0;}
    if(body&&it&&body!=it)return;
    if(!it)it=body;
    if(!it){next=now+1000;return;}
    if(vm::depth(v)!=0)return;
    char named[max_name+8]{};
    if(!player_name(v,pc,named))return;
    if(!personalize(it,named)){disabled=true;log("K1OUTFIT01 instance name refused");return;}
    log("K1OUTFIT01 verified literal outfit name on existing clothes (bytes=%u)",unsigned(strlen(named)));
    next=now+1000;
}
// This frame has no C++ objects or dynamic statics to unwind.
__declspec(noinline) inline bool tick_guarded(ULONGLONG now,ULONGLONG& next,bool& disabled){
    __try {tick_impl(now,next,disabled);return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline void tick(){
    static bool disabled=false;
    static ULONGLONG next=0;
    if(disabled||!native_enabled||!host.player_valid||GetCurrentThreadId()!=game_thread||
       _stricmp(output.module_name,"001ebo")||!valid(polled_equipment.player_id))return;
    const auto now=GetTickCount64();if(now<next)return;
    next=now+250;
    static const bool target=folder()&&!strcmp(measured_exe_sha,EXPECTED_SHA)&&
        GetModuleHandleW(nullptr)==reinterpret_cast<HMODULE>(0x400000);
    if(!target)return;
    if(!tick_guarded(now,next,disabled)){disabled=true;log("K1OUTFIT01 native path quarantined");}
}
} // namespace k1outfit01
