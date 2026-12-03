#pragma once
// GP1110 RANCOR02. Independent, pointer-free capture contract; existing wire layouts stay frozen.
// Include beside the current CREATURE02 policy on both x86 K2 and x64 JA.
#include "kja_creature_policy_CREATURE02_v001.h"
#include <map>
#include <set>
namespace kja_r2 {
enum State : uint32_t { Free, Hold, Bite, Eat, Throw, Drop, Releasing };
enum Flags : uint32_t { Enabled=1, Paused=2, Jaw=4, Launch=8, Pinned=16, Clear=32, Landed=64, Escape=128 };
// Values are adaptation defaults, not measurements of the new retargeted clips. See REPORT.
#define R2_NUMBERS(X) \
 X(grab_chance,.5f,0,1) X(hand_radius_m,2.444444f,.1f,8) X(jaw_radius_m,2.777778f,.1f,8) \
 X(grab_mid_height_m,1.777778f,0,10) X(grab_hi_height_m,3.555556f,0,15) \
 X(grab_cooldown_ms,4000,0,30000) X(hold_ms,3000,1000,10000) X(sniff_extra_min_ms,500,0,5000) \
 X(sniff_extra_max_ms,2000,0,5000) X(bite_chance,.5f,0,1) X(throw_chance,.25f,0,1) X(drop_chance,.1f,0,1) \
 X(bite_ms,1600,500,10000) X(bite_hit_ms,450,100,5000) X(eat_ms,4850,1000,10000) \
 X(eat_hit_ms,900,100,5000) X(eat_jaw_ms,2250,100,8000) X(throw_ms,2000,500,10000) \
 X(throw_release_ms,1250,100,8000) X(drop_ms,1000,100,10000) X(drop_release_ms,500,0,5000) X(transfer_ms,400,0,1000) \
 X(end_epsilon_ms,50,1,100) X(hold_tail_ms,500,100,2000) X(lunge_fallback_ms,2200,1800,10000) X(launch_lock_ms,250,0,1000) X(throw_speed_mps,6.944444f,0,20) \
 X(throw_up_mps,4.166667f,0,20) X(smack_speed_mps,6.944444f,0,20) X(smack_up_mps,4.166667f,0,20) \
 X(damage_escape_hp,20,1,500) X(escape_attack_gap_ms,450,100,3000) X(max_hold_ms,12000,1000,30000) \
 X(heartbeat_ms,250,50,1000) X(landing_timeout_ms,5000,1000,15000) X(release_clearance_m,1,0,5) \
 X(eat_damage_milli,3000,1000,3000) X(hand_offset_x_m,0,-5,5) X(hand_offset_y_m,0,-5,5) \
 X(hand_offset_z_m,-.8f,-5,5) X(jaw_offset_x_m,0,-5,5) X(jaw_offset_y_m,0,-5,5) X(jaw_offset_z_m,-.8f,-5,5)
struct Settings {
#define R2_FIELD(n,d,lo,hi) float n=d;
 R2_NUMBERS(R2_FIELD)
#undef R2_FIELD
 std::string hand="Ran_handR",left="Ran_handL",jaw="Ran_Jaw";
 uint32_t hash=0;
};
struct Clip {const char* name;const char* fallback;};
inline constexpr Clip clips[]={
 {"kjr_grab_lo","g0a2"},{"kjr_grab_mid","g0a2"},{"kjr_grab_hi","g0a2"},
 {"kjr_hold_sniff","cpause1"},{"kjr_hold_drop","cdodgeg"},{"kjr_bite","g0a2"},
 {"kjr_eat","g0a2"},{"kjr_throw","g0a2"},{"kjr_smack_r","g0a1"},
 {"kjr_smack_l","g0a2"},{"kjr_lunge_bite","g0a2"},{"kjr_roar","ctaunt"}};
inline int alias(const char* n){for(int i=0;i<12;++i)if(!kja_cr02::Creature::_stricmp_portable(n,clips[i].name))return i;return -1;}
inline bool parse(const std::string& text,const kja_cr02::Table& t,Settings& cfg,std::string& err){
 cfg=Settings{};bool found=false;std::set<std::string> seen;
 for(const auto& sec:kja_cr02::parse_ini(text))if(sec.name=="rancor02"){
  if(found){err="duplicate rancor02 section";return false;}found=true;kja_cr02::hash_section(cfg.hash,sec);
  for(const auto& kv:sec.kv){if(!seen.insert(kv.k).second){err="duplicate rancor02 key "+kv.k;return false;}
   float v=0;bool known=false;
#define R2_PARSE(n,d,lo,hi) if(kv.k==#n){known=true;if(!kja_cr02::num(kv.v,v)||v<float(lo)||v>float(hi)){err="range rancor02." #n;return false;}cfg.n=v;}
   R2_NUMBERS(R2_PARSE)
#undef R2_PARSE
   if(kv.k=="hand_node"){known=true;cfg.hand=kv.v;}
   if(kv.k=="left_node"){known=true;cfg.left=kv.v;}
   if(kv.k=="jaw_node"){known=true;cfg.jaw=kv.v;}
   if(!known){err="unknown rancor02 key "+kv.k;return false;}
  }
 }
 if(!found){err="missing [rancor02]";return false;}
#define R2_REQUIRE(n,d,lo,hi) if(!seen.count(#n)){err="missing rancor02." #n;return false;}
 R2_NUMBERS(R2_REQUIRE)
#undef R2_REQUIRE
 if(cfg.sniff_extra_max_ms<cfg.sniff_extra_min_ms||cfg.drop_release_ms>=cfg.drop_ms||cfg.transfer_ms>=cfg.bite_hit_ms||cfg.grab_hi_height_m<cfg.grab_mid_height_m||cfg.bite_hit_ms>=cfg.bite_ms||cfg.eat_hit_ms>=cfg.eat_jaw_ms||
    cfg.eat_jaw_ms>=cfg.eat_ms||cfg.throw_release_ms>=cfg.throw_ms||cfg.max_hold_ms<cfg.hold_ms+cfg.sniff_extra_max_ms+cfg.eat_ms){err="rancor02 timeline";return false;}
 for(const auto* n:{&cfg.hand,&cfg.left,&cfg.jaw})if(n->empty()||n->size()>32){err="rancor02 node name";return false;}
 bool rancor=false;for(const auto& c:t.cr)if(c.profile==KJA_CR_P_RANCOR){rancor=true;
  for(const auto& a:clips)if(c.clip_index(a.name)<0||c.clip_index(a.fallback)<0){err="rancor02 whitelist "+std::string(a.name);return false;}}
 if(!rancor){err="missing rancor profile";return false;}return true;
}
// One globally serialized victim lease. No stale pointer or saved player position is replayed on release.
struct Owner {
 State state=Free;uint32_t serial=0,slot=0,attacker=0,generation=0,epoch=0,target=0,target_gen=0,host=0,area=0,player=0;
 int target_slot=-1,damage=0,last_hp=0;bool hit=false,jaw=false;float duration=0,last_phase=0;
 double started=0,next=0,release_at=0;uint32_t session=0;uint64_t clip_token=0;
 constexpr bool live()const{return state!=Free&&state!=Releasing;}
 constexpr bool blocks(uint32_t id)const{return live()&&(id==attacker||id==target);}
 constexpr bool release(){if(!live())return false;state=Releasing;return true;}
};
constexpr bool due(float previous,float current,float event){return previous<event&&current>=event;}
constexpr bool accepted(int route,uint8_t result,bool killed){return route==1&&(result==1||result==2)&&!killed;}
constexpr bool same_combo(const kja_cr_strike& first,const kja_cr_strike& next){
 return first.beat==0&&next.beat==1&&first.token&&first.token==next.token&&next.sequence_id==next.token&&
 first.producer_session==next.producer_session&&first.host_epoch==next.host_epoch&&first.attacker==next.attacker&&
 first.attacker_generation==next.attacker_generation&&first.owner_epoch==next.owner_epoch&&first.target==next.target&&
 first.target_generation==next.target_generation&&first.clip_seq==next.clip_seq&&first.attack_id==next.attack_id;
}
// Explicit alignment makes the x86/x64 transport layout identical. Never contains a pointer or bool.
#pragma pack(push,8)
struct alignas(8) Host {
 uint32_t seq=0,version=1;uint64_t qpc=0;uint32_t rows=0,settings=0,host=0,area=0,flags=0,serial=0;
 uint32_t attacker=0,generation=0,epoch=0,target=0,target_gen=0,player=0,state=0,slot=0;
 kja_vec3 feet{},velocity{};float yaw=0;uint32_t event=0;
 uint32_t event_target=0,event_gen=0,event_slot=0,event_kind=0; // persistent event until landed ACK or timeout
 kja_vec3 event_velocity{};float escape_gap_ms=450;uint32_t session=0;
};
struct alignas(8) Peer {
 uint32_t seq=0,version=1;uint64_t qpc=0;uint32_t rows=0,settings=0,host=0,area=0,serial=0,flags=0;
 uint32_t attacker=0,target=0,target_gen=0,event=0,event_flags=0,session=0,escape_seq=0;
 kja_vec3 feet{};
};
struct Shared {uint32_t magic=0,bytes=0;Host k2;Peer ja;};
#pragma pack(pop)
static_assert(sizeof(Host)==144&&sizeof(Peer)==80,"RANCOR02 transport ABI");
} // namespace kja_r2
#ifdef _WIN32
#include <windows.h>
namespace kja_r2 {
struct Mapping {
 HANDLE handle=nullptr;Shared* data=nullptr;
 bool open(){if(data)return data->magic==0x3252434bu&&data->bytes==sizeof(Shared);
  char name[128]="Local\\EGTEST01_v002.KotorJABridge.rancor02.v1",suf[48]{};DWORD n=GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suf,sizeof suf);
  if(n){if(n>=sizeof suf)return false;for(DWORD i=0;i<n;++i)if(!std::isalnum(static_cast<unsigned char>(suf[i]))&&suf[i]!='_')return false;strcat_s(name,".");strcat_s(name,suf);}
  handle=CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Shared),name);if(!handle)return false;
  bool created=GetLastError()!=ERROR_ALREADY_EXISTS;data=static_cast<Shared*>(switch08::ipc::map_slot(handle,data,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared),"kja_rancor02_v001.h:109",[this]{return open();}));
  if(!data){CloseHandle(handle);handle=nullptr;return false;}
  if(created){data->bytes=sizeof(Shared);MemoryBarrier();InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic),0x3252434b);}
  return data->magic==0x3252434bu&&data->bytes==sizeof(Shared);
 }
 void close(){if(data)UnmapViewOfFile(data);if(handle)CloseHandle(handle);data=nullptr;handle=nullptr;}
};
}
#endif
