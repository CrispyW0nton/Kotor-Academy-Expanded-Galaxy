#pragma once
#include "../../protocol/kja_enemy_bosses_ENEMYAI08B_v002.h"
// Included after ECHANI01 by the compiled x86 native root. Existing exact-image,
// SEH-wrapped reads/release are reused; no native address or detour is introduced.
namespace kja_e08b_native {
inline kja_e08b::Config cfg;
inline void(*logger)(const char*,...)=nullptr;
inline kja_e08b::State states[KJA_CB_ENTITIES]{};
inline uint64_t next_log[kja_e08b::FamilyCap]{};
inline unsigned turned_installed=0;inline uint64_t turned_log_at=0;
inline uint32_t area=KJA_ITEM_NONE,host=0;inline bool failed=false;
inline void reset(){for(auto& s:states)s={};for(auto& t:next_log)t=0;area=KJA_ITEM_NONE;host=0;}
inline void configure(const wchar_t* ini,const wchar_t* dir,void(*log)(const char*,...)){
    cfg={};logger=log;failed=false;turned_installed=0;turned_log_at=0;reset();
    wchar_t name[MAX_PATH]{},path[MAX_PATH]{};std::string text;const char* state="off";
    const bool on=GetPrivateProfileIntW(L"kja",L"enemyai08b",1,ini)!=0;
    GetPrivateProfileStringW(L"kja",L"enemy_bosses",L"",name,MAX_PATH,ini);
    if(on&&name[0]){
        if((name[0]&&name[1]==L':')||(name[0]==L'\\'&&name[1]==L'\\'))wcsncpy_s(path,name,_TRUNCATE);
        else swprintf_s(path,L"%s\\%s",dir?dir:L".",name);
        FILE* f=nullptr;
        if(!_wfopen_s(&f,path,L"rb")&&f){char b[65537]{};const size_t n=fread(b,1,sizeof b,f);const bool ok=n<=65536&&!ferror(f);fclose(f);
            if(ok){text.assign(b,n);state=kja_e08b::parse(text.c_str(),cfg)?"ok":"bad";}else state="oversize";
        }else state="missing";
    }
    if(cfg.enabled&&cfg.turned_enabled){
        if(kja_e08b::install_turned(cfg,kja_eai05_k2::rt.cfg)){turned_installed=cfg.nturned;kja_eai05_k2::rt.clear_memo();}
        else{cfg.turned_enabled=false;state="partial";}
    }
    if(logger)logger("ENEMYAI08B config v001 bosses=%u flyers=%u turned=%u state=%s observe=%d floor=%d flyer_enabled=0 turned_enabled=%u rows=%u bad=%u",
        kja_e08b::families(cfg),cfg.nfly,cfg.nturned,state,int(cfg.observe&&cfg.enabled),int(cfg.floor_guard&&cfg.enabled),turned_installed,cfg.nboss,cfg.bad);
}

inline bool turned_identity(const kja_e08b::Identity& r,const char* module,const char* tag,unsigned appearance){
    return r.appearance==appearance&&kja_e08b::equal(r.module,module)&&kja_e08b::equal(r.tag,tag);
}
inline void turned_frame(const kja_cb_k2& cb,const char* module,bool live){
    if(!turned_installed)return;auto& er=kja_enemy::runtime;
    char labels[kja_e08b::TurnCap][128]{};const char* active[kja_e08b::TurnCap]{};
    bool in_module=false;for(unsigned j=0;j<cfg.nturned;++j)in_module|=kja_e08b::equal(cfg.turned[j].module,module);
    if(live&&in_module&&cfg.turned_enabled){
        for(unsigned k=0;k<cb.entity_count&&k<KJA_CB_ENTITIES;++k){const auto& e=cb.entities[k];if(!kja_cb::valid(e))continue;
            char tag[32]{};kja_companion_native::tag(e.object_id,tag);
            bool possible=false;for(unsigned j=0;j<cfg.nturned;++j)if(kja_e08b::equal(cfg.turned[j].module,module)&&kja_e08b::equal(cfg.turned[j].tag,tag)){possible=true;break;}
            if(!possible)continue;
            if(!kja_enemy_native::is_enemy(e.object_id,cb.player_id)&&!kja_enemy_native::is_enemy(cb.player_id,e.object_id))continue;
            kja_enemy_native::Facts live_f{};
            if(!kja_enemy_native::facts(e.object_id,live_f,false)||live_f.area!=cb.area_id)continue;
            const auto creature=kja_enemy_native::creature(e.object_id);
            const unsigned appearance=unsigned(kja_dm01_k2::appearance_row(creature));
            for(unsigned j=0;j<cfg.nturned;++j)if(turned_identity(cfg.turned[j],module,tag,appearance)&&
                kja_droid_native::appearance_label(creature,labels[j]))active[j]=labels[j];
        }
        // Hostility can disappear before the next snapshot. Release such an
        // already-owned exact actor immediately; no stale neutral attack lease.
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(kja_npc_core::owning(er.owner.slot[i].state)){
            const auto id=er.owner.slot[i].object_id;char tag[32]{};kja_companion_native::tag(id,tag);
            bool possible=false;for(unsigned j=0;j<cfg.nturned;++j)if(kja_e08b::equal(cfg.turned[j].module,module)&&kja_e08b::equal(cfg.turned[j].tag,tag)){possible=true;break;}
            if(!possible)continue;const unsigned appearance=unsigned(kja_dm01_k2::appearance_row(kja_enemy_native::creature(id)));
            for(unsigned j=0;j<cfg.nturned;++j)if(turned_identity(cfg.turned[j],module,tag,appearance)&&
                !kja_enemy_native::is_enemy(id,cb.player_id)&&!kja_enemy_native::is_enemy(cb.player_id,id)){er.release(i,KJA_NPC_R_SCRIPTED);break;}
        }
    }
    if(kja_e08b::sync_turned(cfg,kja_eai05_k2::rt.cfg,active)){
        kja_eai05_k2::rt.clear_memo();bool any=false;for(unsigned j=0;j<cfg.nturned;++j)any|=active[j]!=nullptr;
        const auto now=er.ms();if(logger&&now>=turned_log_at){logger("ENEMYAI08B phase boss=turned_droid phase=%u cause=%s archetype=rammer",any?1u:0u,any?"native_hostile":"native_neutral_or_suspend");turned_log_at=now+1000;}
    }
}

inline void frame(const kja_enemy::FrameIn& in,const kja_cb_k2& cb,const char* module){
    auto& er=kja_enemy::runtime;
    if(!cfg.enabled||failed||!er.live()||!er.peer_fresh||in.loading||in.paused||in.gui||in.scripted||!in.focus||!in.requested||!in.action){turned_frame(cb,module,false);reset();return;}
    turned_frame(cb,module,true);
    if(area!=cb.area_id||host!=cb.host_epoch){reset();area=cb.area_id;host=cb.host_epoch;}
    bool present=false;for(unsigned j=0;j<cfg.nboss;++j)if(kja_e08b::equal(cfg.bosses[j].module,module)){present=true;break;}if(!present)return;
    const uint64_t now=er.ms();
    // Only the existing 64-actor snapshot is inspected. State is keyed to the
    // same object generation and owner epoch, with no retained native pointers.
    bool retained[KJA_CB_ENTITIES]{};
    for(unsigned k=0;k<cb.entity_count&&k<KJA_CB_ENTITIES;++k){
        const auto& e=cb.entities[k];if(!kja_cb::valid(e))continue;
        char tag[32]{};kja_companion_native::tag(e.object_id,tag);if(!tag[0])continue;
        bool possible=false;for(unsigned j=0;j<cfg.nboss;++j)if(kja_e08b::equal(cfg.bosses[j].module,module)&&kja_e08b::equal(cfg.bosses[j].tag,tag)){possible=true;break;}
        if(!possible)continue;
        const unsigned appearance=unsigned(kja_dm01_k2::appearance_row(kja_enemy_native::creature(e.object_id)));
        const int row=kja_e08b::match(cfg,module,tag,appearance);if(row<0)continue;
        kja_enemy_native::Facts f{};if(!kja_enemy_native::facts(e.object_id,f,false)||f.area!=cb.area_id)continue;
        int min1=0;
        if(!kja_echani_native::runtime.read_min1(e.object_id,min1)){
            failed=true;turned_frame(cb,module,false);reset();
            if(logger)logger("ENEMYAI08B phase boss=%s phase=0 cause=native_read_failed",cfg.bosses[row].family);return;
        }
        retained[k]=true;
        const bool hostile=kja_enemy_native::is_enemy(e.object_id,cb.player_id)||kja_enemy_native::is_enemy(cb.player_id,e.object_id);
        const bool echani=kja_echani_native::runtime.s.active&&kja_echani_native::runtime.s.opponent==e.object_id;
        kja_e08b::Observe o{f.hp,hostile,min1!=0,f.scripted_queue,f.commandable!=0,f.dialog_owner!=kja_enemy::DIALOG_NONE,echani};
        const auto p=kja_e08b::phase(o);const int slot=er.owner.find_owning(e.object_id);
        const uint32_t epoch=slot>=0?er.owner.slot[slot].owner_epoch:0;
        auto& s=states[k];if(s.id!=e.object_id||s.generation!=e.generation||s.epoch!=epoch)s={e.object_id,e.generation,epoch,~0u};
        if(cfg.observe&&s.seen!=unsigned(p)&&now>=next_log[cfg.bosses[row].family_index]){
            if(logger)logger("ENEMYAI08B phase boss=%s phase=%u cause=%s id=%08x generation=%u owner=%u observed=1",
                cfg.bosses[row].family,unsigned(p),kja_e08b::cause(p),e.object_id,e.generation,epoch);
            s.seen=unsigned(p);next_log[cfg.bosses[row].family_index]=now+1000;
        }
        if(slot>=0&&er.area==cb.area_id&&kja_e08b::yield_floor(cfg,cfg.bosses[row],o)){
            // Native HP, immortality, queues and quest state are never written.
            // The existing release restores ownership/leases and its own backoff.
            er.slot[slot].grant.hp=f.hp;er.release(slot,KJA_NPC_R_SCRIPTED);
        }
    }
    for(unsigned k=0;k<KJA_CB_ENTITIES;++k)if(!retained[k])states[k]={};
}
} // namespace kja_e08b_native
