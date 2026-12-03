// Included inside the existing RANGEDAI02 peer. Read the existing NPCMODES
// seqlock and announce an animation request on the original report path.
struct RegularDroidBash {
    uint32_t actor = 0, gen = 0, epoch = 0, target = 0, target_gen = 0, serial = 0;
    int until = 0, last = 0;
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
                         bool& retreat, bool& settle) {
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
    if (!live(slot) || slot.state != KJA_NPC_JA_ACTIVE || slot.held || slot.frozen || slot.grant.hp <= 0 ||
        !kja_e07::machine(slot.grant) || kja_companion::ally(slot.grant) || kja_hkai01::tagged(slot.grant.reserved[2]) ||
        kja_d13::code(slot.grant.reserved[2]) == 4 || interrupted || damageOrStagger(entity,false)) {
        state.until = 0;
        return false;
    }
    auto* target = entity->enemy;
    uint32_t id = 0, generation = 0;
    kja_npcmodes::Actor order{};
    if (!targetable(entity,target) || !KJA_CompIdentity(target,id,generation) || !regularDroidHost(index,order) ||
        (order.target != KJA_ITEM_NONE && (order.target != id || order.spell != generation))) {
        state.until = 0;
        return false;
    }
    if (order.kit_kind == kja_droid_close::RetreatOffer) {
        state.until = 0;
        retreat = distance < kja_droid_close::ranged_distance(float(order.kit_offer)*.01f);
        return retreat;
    }
    if (order.kit_kind == kja_droid_close::PendingOffer) {
        state.until = 0;
        return true;
    }
    if (order.kit_kind == kja_droid_close::RecoveryOffer) {
        state.until = 0;
        settle = distance <= float(order.kit_offer)*.01f+.22f;
        return false;
    }
    if (order.kit_kind != kja_droid_close::BashOffer) {
        state.until = 0;
        return false;
    }
    const int now = level.time;
    const float reach = float(order.kit_offer)*.01f;
    const float upm = kja_eai04_game::unitsPerMetre();
    if (regularDroidCurrent(index) && state.target == id && state.target_gen == generation) {
        state.last = now;
        if (!state.contact_sent && order.pose_ack == state.serial && order.pose_kind == kja_droid_close::BashTell &&
            order.property && order.commit >= order.property) {
            state.contact_sent = true;
            vec3_t point;
            if (facing && order.commit <= order.property+220 && bashPoint(entity,target,reach*upm,point) &&
                !guardBash(entity,target,point)) {
                const bool sent = KJA_CombatRangedBash(entity,state.serial,target,point);
                if (sent) gi.Printf("DROIDCLOSE227 contact id=%08x target=%08x serial=%u\n",slot.id,id,state.serial);
            }
        }
        return true;
    }
    state.until = 0;
    if (!facing || distance > reach || reach < 1.39f || KJA_RangedAI02KitBusy(entity) ||
        !kja_ranged02::admits(kja_aid02_game::fireHolders(target->s.number,index)+KJA_BrainCommittedOn(target->s.number),
                              2,KJA_RangedAI02GlobalUsed(index),KJA_RangedAI02GlobalLimit())) return false;
    vec3_t point;
    if (!bashPoint(entity,target,reach*upm,point)) return false;
    if (++state.serial==0) ++state.serial;
    state.target = id;
    state.target_gen = generation;
    state.contact_sent = false;
    state.last = now;
    state.until = now + 1250;
    return true;
}
