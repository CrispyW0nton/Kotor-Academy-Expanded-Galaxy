// DROIDLIVE53. Included inside the NPC Runtime, after native device declarations.
    bool droidlive53_on=true, droidlive53_devices=true;
    uint32_t droidlive53_control=0, droidlive53_release_actor=NONE, droidlive53_release_epoch=0;
    struct LiveProfileKey { bool used=false; uint32_t id=0,generation=0; };
    LiveProfileKey droidlive53_profiles[512]{};
    uint32_t droidlive53_profile_host=0, droidlive53_profile_area=0;

    // DROIDTAC53. Upper bits 16..27 of the published diagnostic defense word.
    // Low 16 bits retain the native defense diagnostic; bits 28..31 remain DROIDLIVE53's family.
    // 0x08000000 tags two 5-bit overrides, where 0 selects the peer's family default.
    uint32_t droidtac53_settings[12]{};
    bool droidclose53_on=true, droidanim53_on=true; // DROIDCLOSE53 / DROIDANIM53
    uint32_t droidanim53_settings[12]{};
    static unsigned droidanim53_family_index(const SlotRt& r) {
        switch (kja_enemy02::droid_family(r.grant)) {
        case kja_enemy02::Spyder: return 10;
        case kja_enemy02::War: return 11;
        default: return r.droidlive53_family;
        }
    }
    uint32_t droidanim53_word(int i) {
        auto& r=slot[i];
        const unsigned n=droidanim53_family_index(r);
        if(!droidanim53_on || !droidai53_on || !r.transform_only || !n || n>=12 ||
            !droidtac53_word(r) || r.droidlive53_family==kja_droidlive::Hk) return 0;
        const bool back=r.gob && droidclip50_pick(i,r.gob,10,nullptr);
        const bool flinch=!r.gob || droidclip50_pick(i,r.gob,9,nullptr);
        return droidanim53_settings[n]|(back?0x4000u:0u)|(flinch?0x2000u:0u);
    }
    bool droidclose53_peer(const SlotRt& r) const {
        return droidclose53_on && droidai53_on && droidtac53_peer(r) && (r.status.force_requests&0x00400000u);
    }
    bool droidclose53_attack(const SlotRt& r) const {
        using namespace kja_droidai53;
        return ((r.status.flags>>RoleShift)&3u)==Closer &&
            ((r.status.reserved[2]>>(DecisionShift+4))&15u)==Close &&
            (r.status.force_requests&kja_droidlive::Visible);
    }
    void droidtac53_configure(const wchar_t* ini) {
        droidclose53_on=GetPrivateProfileIntW(L"kja",L"droidclose53",1,ini)!=0;
        const bool enabled=GetPrivateProfileIntW(L"kja",L"droidtac53",1,ini)!=0;
        const wchar_t* families[]={L"",L"mining",L"mining_mk2",L"protocol",L"assault",
            L"utility",L"sentry",L"probe",L"",L"heavy",L"spyder",L"war"};
        for (unsigned n=1;n<12;++n) {
            droidtac53_settings[n]=0;
            if (!enabled || !*families[n]) continue;
            const auto read=[&](const wchar_t* suffix,int fallback) {
                wchar_t key[48]{};
                swprintf_s(key,L"%ls_%ls",families[n],suffix);
                return int(GetPrivateProfileIntW(L"droidtac53",key,fallback,ini));
            };
            if (!read(L"enabled",1)) continue;
            const int speed=read(L"speed_cmps",0), turn=read(L"turn_dps",0);
            // DROIDANIM53: enabled host copies use the diagnostic low halfword.
            const unsigned hold=unsigned((std::clamp(read(L"action_hold_ms",1200),1000,3000)+25)/50);
            const unsigned length=unsigned((std::clamp(read(L"move_min_cm",250),200,375)+2)/5);
            droidanim53_settings[n]=0x8000u|(hold<<7)|length;
            const unsigned speedCode=speed<=0?0u:unsigned((std::clamp(speed,100,400)-95)/10+1);
            const unsigned turnCode=turn<=0?0u:unsigned((std::clamp(turn,80,230)-78)/5+1);
            droidtac53_settings[n]=0x08000000u|(speedCode<<16)|(turnCode<<21);
        }
    }

    uint32_t droidtac53_word(const SlotRt& r) const {
        unsigned n=r.droidlive53_family;
        const auto& g=r.grant;
        if (!n || n==kja_droidlive::Hk || !kja_enemy02::valid(g) || !kja_e07::machine(g) ||
            kja_hkai01::tagged(g.reserved[2]) ||
            (n==kja_droidlive::Tank && kja_enemy02::droid_family(g)!=kja_enemy02::Heavy)) return 0;
        switch (kja_enemy02::droid_family(g)) {
        case kja_enemy02::Spyder: n=10; break;
        case kja_enemy02::War: n=11; break;
        }
        return droidtac53_settings[n];
    }

    bool droidtac53_peer(const SlotRt& r) const {
        const auto status=r.status.force_requests;
        return droidtac53_word(r) && kja_droidlive::tagged(status) && (status&0x00800000u) &&
            kja_npc::fresh(r.status.qpc,now_qpc,freq);
    }

    unsigned droidlive53_family(const SlotRt& r) const {
        using namespace kja_droidlive;
        const auto& g=r.grant;
        if (!droidlive53_on || kja_companion::ally(g) || kja_e09::native_round(g) ||
            (g.flags&KJA_NPC_G_BOSS) || kja_eai05::stationary(g)) return None;
        if (!_stricmp(r.appearance_label,"Droid_Tank")) return Tank; // Existing CREATURE02 identity.
        if (!kja_enemy02::valid(g) || !kja_e07::machine(g)) return None;
        if (kja_e07::hk_body(r.appearance_label)) return Hk;
        char model[33]{};
        kja_dm01_k2::model_of(nat::creature(g.object_id),model);
        const unsigned chassis=droidfx50_family(r.appearance_label,model);
        switch (chassis) {
            case kja_enemy02::MiningOne: return Mining;
            case kja_enemy02::MiningTwo: return MiningTwo;
            case kja_enemy02::Assault:
            case kja_enemy02::War: return Assassin;
            case kja_enemy02::Sentry: return Sentry;
            case kja_enemy02::Probe: return Hover;
            case kja_enemy02::Heavy: return Tank;
        }
        if (!_strnicmp(r.appearance_label,"Droid_Protocol",14) || !_strnicmp(model,"c_3po",5) || !_strnicmp(model,"c_drdproto",10))
            return Protocol;
        if (!_strnicmp(r.appearance_label,"Droid_Tank",10) || !_strnicmp(model,"c_basilisk",10))
            return Tank;
        if (kja_eai05::ranged_brain(g)==kja_eai05::RB_HOVER) return Hover;
        return Utility;
    }

    void droidlive53_act(unsigned kind, uint32_t id) {
        if (log) log("DROIDLIVE53 act id=%08x kind=%s",id,kja_droidlive::acts[kind]);
    }

    bool droidlive53_first(uint32_t id,uint32_t generation) {
        const uint32_t host=combat_context.host_epoch;
        if (droidlive53_profile_host!=host || droidlive53_profile_area!=area) {
            for (auto& key:droidlive53_profiles) key={};
            droidlive53_profile_host=host;droidlive53_profile_area=area;
        }
        for (auto& key:droidlive53_profiles) {
            if (key.used && key.id==id && key.generation==generation) return false;
            if (!key.used) {key={true,id,generation};return true;}
        }
        return false;
    }

#include "droidai53_host_v001.inl"

    void droidlive53_status(int i,const kja_npc_status& st) {
        using namespace kja_droidlive;
        auto& r=slot[i];
        if (!droidlive53_on || !r.droidlive53_family || !tagged(st.force_requests) ||
            !live() || in.gui || in.paused || in.loading || !in.focus || in.scripted) return;
        const auto id=r.grant.object_id;
        const auto& p=profiles[r.droidlive53_family];
        if (!r.droidlive53_announced) {
            r.droidlive53_announced=true;
            if (log && droidlive53_first(id,r.grant.generation)) {
                log("DROIDLIVE53 profile id=%08x family=%s burst=%u refire_ms=%u strafe_ms=%u tactics_ms=%u",
                    id,p.name,p.burst,st.force_requests&DedicatedTank?0u:p.refire,p.strafe,p.tactics);
            }
        }
        const uint64_t now=ms();
        droidai53_status(i,st,now);
        const unsigned edges=(st.force_requests&0x3fu)&~r.droidlive53_status;
        r.droidlive53_status=st.force_requests&0x3fu;
        for (unsigned n=0;n<Ability;++n) {
            if ((edges&(1u<<n)) && now>=r.droidlive53_log_at[n]) {
                droidlive53_act(n,id);
                if (log && n<=Retreat && droidtac53_word(r) && (st.force_requests&0x00800000u))
                    log("DROIDTAC53 event id=%08x kind=%s",id,acts[n]);
                r.droidlive53_log_at[n]=now+600;
            }
        }
        const unsigned serial=cosmetic(st.force_requests);
        if (serial==r.droidlive53_cosmetic) return;
        r.droidlive53_cosmetic=serial;
        if (now<r.droidlive53_fx_at || !kja_blaster13n_hook::droidlive53_miss ||
            !std::isfinite(st.yaw) || !kja_cb::finite(st.feet)) return;
        r.droidlive53_fx_at=now+90;
        const bool left=r.grant.right.weapon_class==KJA_W_NONE;
        const auto& w=left?r.grant.left:r.grant.right;
        if (w.weapon_class!=KJA_W_NONE)
            kja_blaster13n_hook::droidlive53_miss(id,r.grant.owner_epoch,w,left,st.feet,st.yaw,serial);
    }

    bool droidlive53_ability(int i) const {
        return droidlive53_on && droidlive53_devices && slot[i].droidlive53_family &&
            kja_droidlive::tagged(slot[i].status.force_requests)&&
            !(slot[i].status.force_requests&kja_droidlive::DedicatedTank)&&
            kja_npc::fresh(slot[i].status.qpc,now_qpc,freq);
    }

    static bool droidlive53_hostile(uint32_t actor,uint32_t target) {
        return nat::is_enemy(actor,target)||nat::is_enemy(target,actor);
    }

    void droidlive53_skip(int i,const char* reason,int count=-1) {
        auto& r=slot[i];
        const uint64_t now=ms();
        if (!log || now<r.droidlive53_diag_at) return;
        r.droidlive53_diag_at=now+5000;
        log("DROIDLIVE53 device id=%08x state=%s equipped=%d",r.grant.object_id,reason,count);
    }
