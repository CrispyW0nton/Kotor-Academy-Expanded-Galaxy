// Included next to hunterTarget in the ordinary NPC peer, after the wrist provider.
namespace dual163 {
hunter::Channel channel;
uint64_t openAt=0;
}

void dualAim163Publish(int index,Slot& s,uint32_t frame,uint64_t qpc,const kja_npc_status& st) {
    using namespace kja_npcdual;
    if (!dual163::channel.data) {
        const auto now=GetTickCount64();
        if (now<dual163::openAt) return;
        dual163::openAt=now+500;
        if (!dual163::channel.open(false,channelName,channelMagic)) return;
    }
    hunter::Request request{};
    auto* e=s.ent;
    if (usable && st.state==KJA_NPC_JA_ACTIVE && (st.flags&KJA_NPC_S_POSE) &&
        live(s) && e && e->NPC && !s.held && !s.frozen &&
        !(st.flags&(KJA_NPC_S_FOLLOW|KJA_NPC_S_BLOCKING|KJA_NPC_S_FORCE_ANIM|
                    KJA_NPC_S_KNOCKDOWN|KJA_NPC_S_HELD|KJA_NPC_S_KICKING)) &&
        !kja_e07::machine(s.grant) && pistols(s.grant) && e->NPC->behaviorState!=BS_CINEMATIC &&
        e->NPC->tempBehavior!=BS_CINEMATIC && !caloDisabled(s,e) &&
        !KJA_RangedAI01GrenadePreparing(e) && !KJA_RangedAI02KitBusy(e) &&
        std::isfinite(metres) && metres>0.f) {
        request.key=caloKey(s);
        request.scene=k2.area_id;
        request.gear=s.grant.loadout_revision;
        request.tick=frame;
        request.qpc=qpc;
        vec3_t point{};
        if (hunterTarget(e,request.target,request.targetGen,point)) {
            vec3_t direction;
            VectorSubtract(point,e->currentOrigin,direction);
            // Presentation uses the held combat target. Its bearing is independent of movement and fire grants.
            request.los=VectorLengthSquared(direction)>1.f;
            for (unsigned c=0;c<3;++c) request.aim[c]=point[c]/metres;
        }
        // The normal gun pose is independent of the belt. Read wrist occupancy only for an active device.
        kja_calo::Host host{};
        if (s.calo.kitAttack!=kja_calo::None || s.calo.pulseLeft) {
            if (caloRead(index,s,host))
                request.occupied=(s.calo.pulseLeft && (host.ready&wristair163::readyBit)) ?
                    hunter::Both : hunterOccupied(s,host);
        }
    }
    kja_calo::write(dual163::channel.data->requests[index],request);
}
