// Included inside the existing RANGEDAI02 peer. Read the existing NPCMODES
// seqlock and announce an animation request on the original report path.
struct RegularDroidBash {
    uint32_t actor = 0, gen = 0, epoch = 0, target = 0, target_gen = 0, serial = 0;
    int until = 0, last = 0, nextDiagnostic = 0; // DROIDCLOSE53
    uint32_t reported = 0;
    bool contact_sent = false;
};
RegularDroidBash regularDroidBashes[KJA_NPC_SLOTS];

bool regularDroidHost(int index, kja_npcmodes::Actor& actor) {
    static const kja_npcmodes::Shared* current = nullptr;
    static int next_open = 0;
    if (!current && level.time >= next_open) {
        next_open = level.time + 500;
        const auto handle = OpenFileMappingA(FILE_MAP_READ,FALSE,"Local\\EGTEST01_v002.KotorJABridge.NPCMODES01.v2");
        if (handle) {
            current = static_cast<const kja_npcmodes::Shared*>(MapViewOfFile(handle,FILE_MAP_READ,0,0,sizeof(kja_npcmodes::Shared)));
            CloseHandle(handle);
        }
    }
    if (!current || current->magic != kja_npcmodes::Magic || current->version != kja_npcmodes::Version ||
        current->bytes != sizeof(kja_npcmodes::Shared)) return false;
    static LARGE_INTEGER rate{};
    if (!rate.QuadPart) QueryPerformanceFrequency(&rate);
    LARGE_INTEGER now{};
    if (!QueryPerformanceCounter(&now) || rate.QuadPart <= 0) return false;
    kja_npcmodes::Host block{};
    if (!kja_heat::read_block(current->host,block) || !block.active || block.frozen ||
        block.area != k2.area_id || block.host_epoch != k2.host_epoch || !block.qpc ||
        block.qpc > uint64_t(now.QuadPart) || uint64_t(now.QuadPart)-block.qpc > uint64_t(rate.QuadPart)*15/100) return false;
    actor = block.actors[index];
    return actor.id == slots[index].id && actor.epoch == slots[index].epoch;
}

bool regularDroidCurrent(int index) {
    const auto& state = regularDroidBashes[index];
    const auto& slot = slots[index];
    return state.until > level.time && level.time >= state.last && level.time-state.last <= 150 &&
           live(slot) && slot.state == KJA_NPC_JA_ACTIVE && !slot.held && !slot.frozen &&
           state.actor == slot.id && state.gen == slot.generation && state.epoch == slot.epoch;
}

bool regularDroidCommand(gentity_t* entity, float distance, bool facing, bool interrupted,
                         bool& retreat, bool& settle, bool mayStart=true,
                         float preferred=0.f,float* bashReach=nullptr) { // DROIDTAC53
    retreat = false;
    settle = false;
    const int index = slotIndex(entity);
    if (index < 0) return false;
    const auto& slot = slots[index];
    auto& state = regularDroidBashes[index];
    if (state.actor != slot.id || state.gen != slot.generation || state.epoch != slot.epoch) {
        state = {};
        state.actor = slot.id;
        state.gen = slot.generation;
        state.epoch = slot.epoch;
    }
    const bool paired=preferred>0.f && (k2.flags&0x8000u); // DROIDCLOSE53
    const auto gate=[&](const char* why,float reach=0.f,unsigned serial=0) {
        if (paired && (mayStart || state.until>level.time) && level.time>=state.nextDiagnostic) {
            state.nextDiagnostic=level.time+300;
            gi.Printf("DROIDCLOSE53 peer_gate id=%08x epoch=%u reason=%s dist=%dcm reach=%dcm serial=%u\n",
                      slot.id,slot.epoch,why,int(distance*100.f+.5f),int(reach*100.f+.5f),serial);
        }
        return false;
    };
    if (!live(slot) || slot.state != KJA_NPC_JA_ACTIVE || slot.held || slot.frozen || slot.grant.hp <= 0 ||
        !kja_e07::machine(slot.grant) || kja_companion::ally(slot.grant) || kja_hkai01::tagged(slot.grant.reserved[2]) ||
        kja_d13::code(slot.grant.reserved[2]) == 4 || interrupted || damageOrStagger(entity,false)) {
        state.until = 0;
        return gate("lease_body_or_interrupted");
    }
    auto* target = entity->enemy;
    uint32_t id = 0, generation = 0;
    kja_npcmodes::Actor order{};
    if (!targetable(entity,target) || !KJA_CompIdentity(target,id,generation) || !regularDroidHost(index,order) ||
        (order.target != KJA_ITEM_NONE && (order.target != id || order.spell != generation))) {
        state.until = 0;
        return gate("target_or_npcmodes_lease");
    }
    if (paired && order.kit_kind==0x44433206u) {
        state.until=0;
        gate("no_qualified_strike");
        return false; // Host sees the close entry and either uses a ray or publishes retreat.
    }
    if (order.kit_kind == kja_droid_close::RetreatOffer) {
        state.until = 0;
        retreat = distance < (preferred>0.f?preferred:kja_droid_close::ranged_distance(float(order.kit_offer)*.01f));
        return !preferred && retreat;
    }
    if (order.kit_kind == kja_droid_close::PendingOffer) {
        state.until = 0;
        return true;
    }
    if (order.kit_kind == kja_droid_close::RecoveryOffer) {
        state.until = 0;
        settle = distance <= float(order.kit_offer)*.01f+.22f;
        return gate("host_cooldown");
    }
    if (order.kit_kind != kja_droid_close::BashOffer) {
        state.until = 0;
        return gate("no_bash_offer");
    }
    const int now = level.time;
    const float reach = float(order.kit_offer)*.01f;
    if (bashReach) *bashReach=reach;
    const float upm = kja_eai04_game::unitsPerMetre();
    if (regularDroidCurrent(index) && state.target == id && state.target_gen == generation) {
        state.last = now;
        if (!state.contact_sent && order.pose_ack == state.serial && order.pose_kind == kja_droid_close::BashTell &&
            order.property && order.commit >= order.property) {
            state.contact_sent = true;
            vec3_t point;
            if (facing && order.commit <= order.property+220 && bashPoint(entity,target,reach*upm,point) &&
                !guardBash(entity,target,point)) {
                const bool sent = paired?KJA_CombatDroidClose53(entity,state.serial,target,point):
                    KJA_CombatRangedBash(entity,state.serial,target,point); // DROIDCLOSE53
                if (sent) gi.Printf("DROIDCLOSE227 contact id=%08x target=%08x serial=%u\n",slot.id,id,state.serial);
                else gate("combat_submit",reach,state.serial);
            } else gate("contact_facing_trace_or_guard",reach,state.serial);
        } else if (!state.contact_sent && order.pose_ack!=state.serial) gate("pose_ack_wait",reach,state.serial);
        return true;
    }
    state.until = 0;
    if (!mayStart) return false;
    if (!facing) return gate("facing",reach);
    if (distance>reach || reach<1.39f || Distance(entity->currentOrigin,target->currentOrigin)>reach*upm)
        return gate("contact_range",reach);
    if (KJA_RangedAI02KitBusy(entity)) return gate("kit_busy",reach);
    if (!kja_ranged02::admits(kja_aid02_game::fireHolders(target->s.number,index)+KJA_BrainCommittedOn(target->s.number),
                              2,KJA_RangedAI02GlobalUsed(index),KJA_RangedAI02GlobalLimit()))
        return gate("combat_seat",reach);
    vec3_t point;
    if (!bashPoint(entity,target,reach*upm,point)) return gate("contact_trace",reach);
    if (++state.serial==0) ++state.serial;
    state.target = id;
    state.target_gen = generation;
    state.contact_sent = false;
    state.last = now;
    state.until = now + 1250;
    if(paired)state.until=std::min(state.until,kja_aid02_game::droidlive53::motion[index].closeAt+1500);
    return true;
}
