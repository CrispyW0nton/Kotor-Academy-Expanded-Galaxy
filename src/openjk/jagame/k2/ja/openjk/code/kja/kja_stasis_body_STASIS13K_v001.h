//  GPL-2.0-only. NPC defense lease; never changes health, body contents, damage or native effect duration.
#pragma once
#include "kja_stasis_decl_STASIS13K_v001.h"
namespace kja_stasis13k {
struct State {
    bool active=false;
    int scriptBits=0, blocking=0, saberBits[2]{}, saberNum=-1, saberContents=0;
    float view[3]{}, current[3]{}, angles[3]{}, legsYaw=0;
    uint32_t reason=0;
    void maintain(gentity_t* e) const {
        if(!active || !e || !e->client || !e->NPC || e->health<=0)return;
        auto& ps=e->client->ps;
        e->NPC->scriptFlags|=SCF_DONT_FIRE;
        for(int h=0;h<2;++h)ps.saber[h].saberFlags|=SFL_NOT_ACTIVE_BLOCKING;
        ps.saberBlocking=BLK_NO;ps.saberBlocked=BLOCKED_NONE;
        ps.saberMove=ps.saberBounceMove=LS_READY;
        ps.saberLockTime=0;ps.saberLockEnemy=ENTITYNUM_NONE;
        ps.weaponTime=ps.weaponChargeTime=e->client->fireDelay=0;
        e->client->buttons=e->client->oldbuttons=e->client->latched_buttons=0;
        kja_stun::hold_input(e->client->usercmd);
        kja_stun::hold_input(e->NPC->last_ucmd);
        VectorCopy(view,ps.viewangles);ps.legsYaw=legsYaw;
        VectorCopy(current,e->currentAngles);VectorCopy(angles,e->s.angles);
        e->NPC->desiredYaw=view[YAW];e->NPC->desiredPitch=view[PITCH];
        VectorClear(ps.moveDir);
        const int n=ps.saberEntityNum;
        if(n>0&&n<ENTITYNUM_WORLD&&g_entities[n].inuse&&g_entities[n].owner==e){
            g_entities[n].contents=0;gi.linkentity(&g_entities[n]);
        }
    }
    void status(const gentity_t* e,float metres,kja_npc_status& st) const {
        if(!active||!e||!e->client||metres<=0)return;
        const auto& ps=e->client->ps;
        st.feet={ps.origin[0]/metres,ps.origin[1]/metres,(ps.origin[2]+e->mins[2])/metres};
        st.yaw=view[YAW]*(3.14159265358979323846f/180.f);
        st.flags&=~(KJA_NPC_S_ATTACKING|KJA_NPC_S_BLOCKING|KJA_NPC_S_KICKING|KJA_NPC_S_FORCE_ANIM);
        st.flags|=KJA_NPC_S_HELD;
    }
    void release(gentity_t* e, uint32_t id, const char* why, uint32_t mask=0) {
        if(!active)return;
        if(e&&e->client&&e->NPC&&e->health>0){
            e->NPC->scriptFlags=(e->NPC->scriptFlags&~SCF_DONT_FIRE)|scriptBits;
            for(int h=0;h<2;++h)e->client->ps.saber[h].saberFlags=
                (e->client->ps.saber[h].saberFlags&~SFL_NOT_ACTIVE_BLOCKING)|saberBits[h];
            e->client->ps.saberBlocking=blocking;
            const int n=saberNum;
            if(n>0&&n<ENTITYNUM_WORLD&&e->client->ps.saberEntityNum==n&&g_entities[n].inuse&&g_entities[n].owner==e){
                g_entities[n].contents=saberContents;gi.linkentity(&g_entities[n]);
            }
        }
        gi.Printf("STASIS13K restored actor=%08x ent=%d reason=%s previous=%s mask=0x%x\n",
            id,e?e->s.number:-1,why,kja_stun::name(reason),mask);
        *this=State{};
    }
    void step(gentity_t* e,uint32_t id,uint32_t mask,bool grip) {
        const bool want=e&&e->client&&e->NPC&&e->health>0&&requested(mask,grip);
        if(!want){release(e,id,!e||!e->client||!e->NPC?"body_lost":e->health<=0?"death":(mask&Enabled)?"helpless_cleared":"switch_off",mask);return;}
        if(!active){
            const auto& ps=e->client->ps;
            scriptBits=e->NPC->scriptFlags&SCF_DONT_FIRE;blocking=ps.saberBlocking;
            for(int h=0;h<2;++h)saberBits[h]=ps.saber[h].saberFlags&SFL_NOT_ACTIVE_BLOCKING;
            saberNum=ps.saberEntityNum;
            if(saberNum>0&&saberNum<ENTITYNUM_WORLD&&g_entities[saberNum].inuse&&g_entities[saberNum].owner==e)
                saberContents=g_entities[saberNum].contents;
            VectorCopy(ps.viewangles,view);legsYaw=ps.legsYaw;
            VectorCopy(e->currentAngles,current);VectorCopy(e->s.angles,angles);
            reason=mask&~Enabled;if(grip)reason|=KJA_NPC_E_HELPLESS|KJA_NPC_E_CHOKED_STUN01;
            active=true;
            gi.Printf("STASIS13K frozen actor=%08x ent=%d reason=%s mask=0x%x ai=skip defense=off facing=held hittable=1\n",
                id,e->s.number,kja_stun::name(reason),mask);
        }
        maintain(e);
    }
};
}
