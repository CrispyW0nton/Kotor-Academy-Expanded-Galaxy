#pragma once
#include "../../protocol/kja_blaster02_BLASTER02_v002.h"
#include "../../protocol/retail_blaster_policy.h"
#include "vfx_native_VFX01_v003.h"
#include "native_run_lease_RUNOWN01_v001.h"
#include "native_run_generation_RUNOWN02_v001.h"
// DUALBLAST03 v001 (Claude R15 2026-10-06): BLASTER02 v002 + the client creature resolved through the native ID map.
// Director, arena 2026-10-06: the PC holding two blasters played the single-blaster shot. Root cause (live read-only
// memory walk of the c008 process + EXE disassembly): client objects are keyed by ServerToClientObjectId(id) =
// id|0x80000000 (0x0073FEC0 -> 0x00798160); CGameObjectArray::GetGameObject 0x0053DFB0 hashes bit 31 into the bucket
// (bucket = (id&0xFFF)+((id>>31)<<12)), so GetCreatureById(0x7FFFFFFF) searched bucket 0xFFF while the PC sat in 0x1FFF
// (companions 0x80010023/0x80010028 likewise). v002 body() passed the raw server id, returned 0 for every actor, and
// play_raw() returned false before its diagnostic: shot() counted 19 dual shots, clip_serial stayed 0, no
// "BLASTER02 arms" line was ever logged. v003 = the same native path HUD02/FPV01 (hud_target) already use, plus a
// raw-id fallback for any build that keys without bit 31, plus bounded "BLASTER02 arms refused" lines.
// v010 Gob::PlayAnimation 004E3270, FindAnimation 004DCF50. Game thread only.
// Only names/IDs survive calls. Native resources use the current loaded model
// and supermodels; no stock animation/2DA replacement is installed.
namespace kja_blaster02_native {
using namespace kja_vfx_native;
struct NativeRuns {
    bool available(){return kja_run_generation_native::query&&kja_run_generation_native::owner;}
    uint64_t generation(uintptr_t r,uintptr_t c){return kja_run_generation_native::generation(r,c);}
    template<class T>T read(uintptr_t p,size_t off){return at<T>(p,off);}
    bool named(uintptr_t c,const char* name){return !_stricmp(reinterpret_cast<const char*>(c+8),name);}
    void detach_transition(uintptr_t g,uintptr_t r){
        const auto transition=at<uintptr_t>(g,0x1a0);
        if(transition&&at<uintptr_t>(transition,0xc)==r){
            at<uintptr_t>(transition,0xc)=0;
            vf<void(__thiscall*)(void*,int)>(transition,0)(ptr(transition),1);
            at<uintptr_t>(g,0x1a0)=0;
        }
    }
    void remove(uintptr_t g,uintptr_t r){reinterpret_cast<void(__thiscall*)(void*,uintptr_t)>(0x449170)(ptr(g+0xdc),r);}
    void destroy(uintptr_t r){reinterpret_cast<void(__cdecl*)(void*)>(0x9196fd)(ptr(r));}
};
// Same inherited lookup for native runs and read-only arm sampling.
inline uintptr_t exact_clip(uintptr_t g,const char* wanted) {
    __try {
        using Find=uintptr_t(__cdecl*)(uintptr_t,const char*);
        uintptr_t clip=0;for(unsigned offset:{0x90u,0x84u}){
            const uintptr_t m=at<uintptr_t>(g,offset);if(m)clip=reinterpret_cast<Find>(0x4dcf50)(m,wanted);
            if(clip&&!_stricmp(reinterpret_cast<const char*>(clip+8),wanted))break;clip=0;}
        return clip;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
struct Runtime {
    kja_runown::Lease owned{};
    bool enabled=false,faulted=false,active=false,firing=false,confirmed=false;
    uint32_t player=0,revision=0,area=0,shot_serial=0,seen_serial=0,logged=0,clip_serial=0;
    unsigned hand=0,flags=0;char name[33]{},model[33]{};
    char idle_name[33]="g6r1",fire_name[2][33]={"b6a1","b6a1"};
    // TPBLEND01 v001 (Claude 2026-11-10; director Nov 9: "the single blaster or rifle animation we should do some animation blending so it
    // is held like kotor's animation not jka, as well as fire animation ... i like how our dual blaster blended kotor animation turned
    // out"): the same native K2 arm layer for a single pistol (g5r1 / b5a1), rifles and the disruptor rifle (g7r1 / b7a1) and repeaters /
    // heavy weapons (g9r1 / b9a1). [kja] blaster02_single_arms=0 restores the dual-only layer exactly.
    bool longgun_both=true; // FPPOLISH1 D: two-handed firing must not leave the support arm on the idle guard
    bool single=true;int fam=0; // 0 none, 1 dual pistols, 2 single pistol, 3 rifle / sniper, 4 repeater / heavy
    int family(const kja_loadout& e)const{
        return kja_valid_loadout(&e)?kja_retail_blaster::family(e.right,e.left,single):0;
    }
    const char* clip_name(bool shot)const{
        return fam==kja_retail_blaster::Dual?(shot?fire_name[hand&1]:idle_name):kja_retail_blaster::clip(fam,shot);
    }
    bool both_hands()const{return fam>=3;} // a long gun: both arms follow the fire clip
    double start=0,last=0;float weight=0,fade=.15f,fire_seconds=.22f,idle_seconds=1.5f;
    void(*diag)(const char*,...)=nullptr;bool(*pose_ready)(uintptr_t)=nullptr;
    // PT7 AIM1 (Claude 2026-10-05): model-space chest aim (pose_runtime_v004.h Cache::aim_spine). blaster02_model_aim=0 is the
    // PT6 local-space spine (pistols 50-62 deg left of the crosshair); spine_split_pct moves that share of the chest heading
    // twist into the lower spine (0 = all at the chest).
    bool model_aim=true;float spine_split=.5f;
    // DUALBLAST03: last silent play_raw refusal (static strings only), logged at most 4 times per actor/revision/area.
    const char* refused="none";uint32_t refused_logged=0;
    void configure(const wchar_t* ini){
        enabled=GetPrivateProfileIntW(L"kja",L"blaster02_arms",0,ini)!=0;
        longgun_both=GetPrivateProfileIntW(L"kja",L"fp_polish_longgun_both",1,ini)!=0;
        single=GetPrivateProfileIntW(L"kja",L"blaster02_single_arms",1,ini)!=0; // TPBLEND01
        if(enabled&&!kja_run_generation_native::bind())enabled=false;
        model_aim=GetPrivateProfileIntW(L"kja",L"blaster02_model_aim",1,ini)!=0;
        spine_split=std::clamp(int(GetPrivateProfileIntW(L"kja",L"blaster02_spine_split_pct",50,ini)),0,100)*.01f;
        fade=std::clamp(int(GetPrivateProfileIntW(L"kja",L"blaster02_blend_ms",150,ini)),20,1000)*.001f;
        fire_seconds=std::clamp(int(GetPrivateProfileIntW(L"kja",L"blaster02_fire_ms",220,ini)),50,1500)*.001f;
        // ASCII MDL names (32 bytes); override through ini without replacing data.
        const wchar_t* keys[]={L"blaster02_idle",L"blaster02_fire_right",L"blaster02_fire_left"};
        char* names[]={idle_name,fire_name[0],fire_name[1]};
        for(int i=0;i<3;++i){wchar_t value[33]{};GetPrivateProfileStringW(L"kja",keys[i],i?L"b6a1":L"g6r1",value,33,ini);
            for(int j=0;j<32;++j){names[i][j]=value[j]>0&&value[j]<128?char(value[j]):0;if(!names[i][j])break;}names[i][32]=0;}
    }
    // DUALBLAST03: CClientExoApp::ServerToClientObjectId 0x0073FEC0 then GetCreatureById 0x0073F550 (type 5 + cast +0x2C).
    static uintptr_t client_creature(uintptr_t cl,uint32_t server_id){
        using Convert=uint32_t(__thiscall*)(void*,uint32_t);using Lookup=uintptr_t(__thiscall*)(void*,uint32_t);
        const uint32_t cid=reinterpret_cast<Convert>(0x73fec0)(ptr(cl),server_id);
        uintptr_t cc=reinterpret_cast<Lookup>(0x73f550)(ptr(cl),cid);
        if(!cc&&cid!=server_id)cc=reinterpret_cast<Lookup>(0x73f550)(ptr(cl),server_id); // a build keyed without bit 31
        return cc;
    }
    uintptr_t body(bool any_model=false,uint32_t who=0)const {
        const uint32_t player=who?who:this->player; // ARMSWEEP53: the sweep also resolves the character played before a switch
        if(!player||!area||areaId(player)!=area)return 0; // old actor id/area lease; no dereference across AREA/LOAD
        const uintptr_t cl=client();
        const uintptr_t cc=cl?client_creature(cl,player):0;
        if(!cc||(at<uint32_t>(cc,4)&0x7fffffffu)!=player)return 0;
        const uintptr_t anim=at<uintptr_t>(cc,0x68);if(!anim||at<uint8_t>(anim,0xc6)!=1)return 0;
        if(at<uintptr_t>(at<uintptr_t>(anim),0x4c)!=0x860ac0)return 0;
        const uintptr_t g=at<uintptr_t>(anim,0xb8),m=g?at<uintptr_t>(g,0x84):0;
        if(!m||(!any_model&&model[0]&&strncmp(reinterpret_cast<const char*>(m+8),model,32)))return 0;
        return g;
    }
    uintptr_t run(uintptr_t g)const {
        NativeRuns op;return owned.presence(op,g,name)==kja_runown::Presence::owned?owned.run:0;
    }
    bool stop_raw(){
        NativeRuns op;
        const bool ack=!owned.valid()?!active:owned.release(op,body(),name);
        if(!ack){faulted=true;release_fault=true;sweep_left=240;} // ambiguity/lost identity is never a successful removal
        active=confirmed=false;name[0]=0;weight=0;owned.clear();return ack;
    }
    // ARMSWEEP53 (Dec 3 2026; director: "there is a weird stance with the arms up that happens"): the arm clip is an overlay run.
    // The game keeps overlay runs across every change of its own base animation and only their starter removes them, so a run
    // this layer lost hold of stayed on the body for good and held the arms over the game's own animation (Use, cutscenes).
    // Ours by signature: an arm clip name and every bit of 0x4B. Game thread only; same removal steps as a normal release.
    bool ours(const char* n)const{
        if(!n||!*n)return false;
        if(!_stricmp(n,idle_name)||!_stricmp(n,fire_name[0])||!_stricmp(n,fire_name[1]))return true;
        return (n[0]=='g'||n[0]=='G'||n[0]=='b'||n[0]=='B')&&n[1]>='5'&&n[1]<='9'&&(n[2]=='r'||n[2]=='R'||n[2]=='a'||n[2]=='A')&&n[3]=='1'&&!n[4];
    }
    unsigned sweep_raw(uintptr_t g){
        unsigned removed=0;if(!g)return 0;
        for(int pass=0;pass<8;++pass){
            const unsigned n=at<unsigned>(g,0xe0);const uintptr_t list=at<uintptr_t>(g,0xdc);
            if(n>512||(!list&&n))break;
            uintptr_t hit=0;
            for(unsigned i=0;i<n&&!hit;++i){
                const uintptr_t r=at<uintptr_t>(list,4*i);if(!r)return removed;
                const uintptr_t c=at<uintptr_t>(r,0);
                if(c&&(at<unsigned>(r,8)&0x4bu)==0x4bu&&ours(reinterpret_cast<const char*>(c+8)))hit=r;
            }
            if(!hit)break;
            NativeRuns op;op.detach_transition(g,hit);op.remove(g,hit);
            const unsigned n2=at<unsigned>(g,0xe0);const uintptr_t list2=at<uintptr_t>(g,0xdc);bool still=n2>512;
            for(unsigned i=0;!still&&i<n2;++i)if(at<uintptr_t>(list2,4*i)==hit)still=true;
            if(still)break; // not acknowledged: never free a run the game still lists
            op.destroy(hit);++removed;
        }
        return removed;
    }
    void report_raw(uintptr_t g,const char* why){
        if(!diag||!g||reports>=24)return;++reports;
        char text[224]{};int used=0;const unsigned n=at<unsigned>(g,0xe0);const uintptr_t list=at<uintptr_t>(g,0xdc);
        if(n<=64&&(list||!n))for(unsigned i=0;i<n&&i<6&&used<180;++i){
            const uintptr_t r=at<uintptr_t>(list,4*i);const uintptr_t c=r?at<uintptr_t>(r,0):0;if(!c)break;
            char nm[17]{};memcpy(nm,reinterpret_cast<const void*>(c+8),16);
            for(int j=0;j<16;++j)if(nm[j]<33||nm[j]>126){nm[j]=0;break;}
            used+=sprintf_s(text+used,sizeof(text)-size_t(used)," %s/%x/%.2f",nm,at<unsigned>(r,8),double(at<float>(r,0x10)));
        }
        diag("ARMSWEEP53 runs why=%s player=%08x n=%u%s",why,player,n,text);
    }
    void sweep_all(const char* why,bool report_now){
        if(!enabled)return;
        if(sweep_left){
            const uint32_t ids[2]={player,prev_player==player?0u:prev_player};unsigned removed=0;bool seen=false;
            for(const uint32_t id:ids){if(!id)continue;const uintptr_t g=body(true,id);if(!g)continue;seen=true;removed+=sweep_raw(g);}
            if(seen)--sweep_left;
            if(removed){swept+=removed;sweep_left=240;
                if(diag&&sweep_logged<24){++sweep_logged;diag("ARMSWEEP53 removed=%u total=%u why=%s player=%08x prev=%08x lost=%u",removed,swept,why,player,prev_player,lost);}}
            if(release_fault&&recoveries<8&&body(true)){release_fault=false;faulted=false;++recoveries;
                if(diag)diag("ARMSWEEP53 arm layer back after a failed release n=%u",recoveries);}
        }
        if(report_now)report_raw(body(true),why);
        else if(report_in>0&&--report_in==0)report_raw(body(true),"after");
    }
    void sweep(const char* why,bool report_now){__try{sweep_all(why,report_now);}__except(EXCEPTION_EXECUTE_HANDLER){sweep_left=0;report_in=0;}}
    void stop(){const bool was=active||owned.valid();
        __try{stop_raw();}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;active=confirmed=false;}weight=0;model[0]=0;
        if(was){sweep_left=240;report_in=30;}
        sweep(was?"handover":"idle",was);}
    bool refuse(const char* why){
        if(diag&&refused_logged<4&&strcmp(refused,why)){++refused_logged;
            diag("BLASTER02 arms refused reason=%s player=%08x rev=%u area=%08x keep_ja=1",why,player,revision,area);}
        refused=why;return false;
    }
    bool play_raw(bool shot,double now){
        const uintptr_t g=body();if(!g)return refuse("no_client_body");
        // T3ARM53: a played droid's body is animated by the game itself, so there is no pose cache to wait for
        if(!droid_body&&(!pose_ready||!pose_ready(g)))return refuse("pose_cache_not_this_body");
        const char* wanted=clip_name(shot); // TPBLEND01: per family
        const uintptr_t clip=exact_clip(g,wanted);
        if(!clip){if(diag&&logged<6){++logged;diag("BLASTER02 arms unavailable clip=%s keep_ja=1",wanted);}return false;}
        // FindAnimation's DEFAULT fallback is never accepted as a dual clip.
        const float length=at<float>(clip,0x50);if(!std::isfinite(length)||length<=.01f)return refuse("clip_length");
        if(!stop_raw())return refuse("release_not_acknowledged");
        NativeRuns op;if(!op.available())return refuse("generation_observer_unavailable");
        const unsigned wanted_flags=0x4b;
        if(const unsigned gone=sweep_raw(g)){swept+=gone; // ARMSWEEP53: never play next to a run this layer lost
            if(diag&&sweep_logged<24){++sweep_logged;diag("ARMSWEEP53 removed=%u total=%u why=before_play player=%08x",gone,swept,player);}}
        auto prior=kja_runown::Lease::scan(op,g,wanted,wanted_flags);
        if(!prior.valid||prior.names)return refuse("foreign_or_ambiguous_run");
        const auto model_before=at<uintptr_t>(g,0x84),root_before=at<uintptr_t>(g,0x98);
        if(at<uintptr_t>(at<uintptr_t>(g),0x18)!=0x4e3270)return refuse("play_target");
        strcpy_s(name,wanted);flags=wanted_flags; // qualified bounded one-shot; no name adoption
        if(!shot)idle_seconds=length;
        const float speed=shot?length/fire_seconds:1.f;
        vf<void(__thiscall*)(void*,const char*,float,unsigned,float)>(g,0x18)(ptr(g),name,speed,flags,.001f);
        active=owned.capture(op,g,model_before,root_before,clip,name,flags);
        firing=shot;start=now;confirmed=false;if(active)++clip_serial;
        if(active){const uintptr_t m=at<uintptr_t>(g,0x84);memcpy(model,reinterpret_cast<const void*>(m+8),32);model[32]=0;refused="none";
            sweep_left=240;
            if(droid_body&&diag&&droid_logged<6){++droid_logged;diag("T3ARM53 droid weapon clip=%s fire=%d body=%.16s player=%08x",name,int(shot),model,player);}
            if(diag&&logged<6){++logged;diag("BLASTER02 arms clip=%s hand=%u flags=0x%X fire=%d",name,hand,flags,shot);}}
        else refuse("run_not_created");
        return active;
    }
    void shot(const kja_vfx_event& e,const kja_loadout& gear){
        const int f=family(gear); // TPBLEND01
        if(e.kind!=KJA_VFX_FIRE||e.owner!=gear.player_id||e.revision!=gear.revision||!f)return;
        hand=f==1&&(e.flags&KJA_VFX_LEFT)?1:0;++shot_serial;
    }
    void tick_raw(bool allowed,const kja_loadout& gear,uint32_t area_now,double now){
        const bool changed=player!=gear.player_id||revision!=gear.revision||area!=area_now;
        // Area changed: do not chase an old body, even when IDs are reused.
        if(area!=area_now){active=confirmed=false;model[0]=0;weight=0;owned.clear();name[0]=0;}
        if(changed){stop_raw();
            if(area==area_now&&player){sweep_left=240;sweep("actor_change",false);prev_player=player!=gear.player_id?player:prev_player;} // ARMSWEEP53
            else prev_player=0;
            weight=0;model[0]=0;logged=0;refused="none";refused_logged=0;}
        player=gear.player_id;revision=gear.revision;area=area_now;
        // Armor/appearance may replace the body without changing hand gear.
        // Abandon scalar identity and resolve the new current model. The old
        // native one-shot expires even if its body can no longer be resolved.
        if(active){const uintptr_t current=body();if(!current||!run(current)){
            active=confirmed=false;model[0]=0;weight=0;owned.clear();name[0]=0;
            ++lost;sweep_left=240; // ARMSWEEP53: the run this layer lost hold of is taken off the body, not left to "expire"
            if(diag&&lost<=12)diag("ARMSWEEP53 clip lease lost body=%d player=%08x rev=%u n=%u",int(current!=0),player,revision,lost);
            sweep("lease_lost",false);
        }}
        const int f=family(gear);if(f!=fam){if(active)stop_raw();fam=f;hand=0;logged=0;} // TPBLEND01: a family change restarts the layer
        const bool on=enabled&&!faulted&&allowed&&f&&area;
        if(!on){const bool was=active||owned.valid();stop_raw();
            if(was){sweep_left=240;report_in=30;}
            sweep(was?"off":"idle",was); // ARMSWEEP53
            weight=0;seen_serial=shot_serial;last=now;return;}
        if(!active){enter_time=now;if(!play_raw(shot_serial!=seen_serial,now))return;seen_serial=shot_serial;}
        else if(seen_serial!=shot_serial){seen_serial=shot_serial;if(!play_raw(true,now))stop_raw();}
        else if((firing&&now-start>=fire_seconds)||(!firing&&now-start>=idle_seconds)){if(!play_raw(false,now))stop_raw();}
        last=now;
    }
    void tick(bool allowed,const kja_loadout& gear,uint32_t area_now,double now){
        __try{tick_raw(allowed,gear,area_now,now);}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;active=confirmed=false;weight=0;}
    }
    // Called before the pose writer, after native Animate. Never resubmit here.
    float sample(uintptr_t expected,double now){
        __try{
            const uintptr_t g=body(),r=active&&g==expected?run(g):0;
            if(!r){weight=0;confirmed=false;return 0;}
            const float cursor=at<float>(r,0x10),w=at<float>(r,0x14);
            confirmed=std::isfinite(cursor)&&cursor>.001f&&std::isfinite(w)&&w>=.999f;
            // Absolute entry time prevents render frequency from changing fades.
            if(confirmed)weight=std::clamp(float((now-enter_time)/fade),0.f,1.f);
            return weight;
        }__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;weight=0;confirmed=false;return 0;}
    }
    double enter_time=0;
    bool droid_body=false;uint32_t droid_logged=0; // T3ARM53: set by the bridge before tick()
    uint32_t sweep_left=0,prev_player=0,swept=0,sweep_logged=0,lost=0,recoveries=0,reports=0;int report_in=0;bool release_fault=false; // ARMSWEEP53
};
}
