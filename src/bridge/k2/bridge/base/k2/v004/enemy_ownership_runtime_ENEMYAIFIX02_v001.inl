// Included inside kja_enemy::Runtime. Native hooks run on its game thread.
uint32_t seat_session02 = 0, seat_host02 = 0;
bool (*suppression_scope02)() = nullptr;
bool (*gripctrl_native_hold02)(uint32_t) = nullptr;
kja_enemy_ownership::Audit suppression_audit02{};
// Game-thread diagnostics. All ownership checks and their counters still run on every invocation.
struct RoundAuditStamp264 {
    bool valid{};
    uint32_t frame{}, actor{}, generation{}, epoch{}, host{}, session{};
    bool first(uint32_t next_frame, uint32_t next_actor, uint32_t next_gen, uint32_t next_epoch, uint32_t next_host,
               uint32_t next_session) {
        if (valid && frame == next_frame && actor == next_actor && generation == next_gen && epoch == next_epoch &&
            host == next_host && session == next_session)
            return false;
        *this = {true, next_frame, next_actor, next_gen, next_epoch, next_host, next_session};
        return true;
    }
};
RoundAuditStamp264 round_audit264[KJA_NPC_SLOTS]{};

bool diagnostic_due264(int i, const char* action, const kja_enemy_ownership::Witness& w, bool allowed) {
    if (!allowed) {
        if (i >= 0 && i < int(KJA_NPC_SLOTS)) round_audit264[i].valid = false;
        return true;
    }
    if (!s.debug) return false;
    if (i >= 0 && i < int(KJA_NPC_SLOTS) && action && strcmp(action, "round") != 0) {
        // A vetoed native movement attempt repeats about 50 times a frame for one owned enemy; with debug logging on
        // that wrote a 5 MB log every 5 to 9 s during a fight. One line per seat, action and frame.
        static uint32_t seen_frame[KJA_NPC_SLOTS];
        static const char* seen_action[KJA_NPC_SLOTS];
        if (seen_frame[i] == uint32_t(frame) && seen_action[i] == action) return false;
        seen_frame[i] = uint32_t(frame);
        seen_action[i] = action;
        return true;
    }
    if (i < 0 || i >= int(KJA_NPC_SLOTS) || !action || strcmp(action, "round") != 0) return true;
    return round_audit264[i].first(frame, w.actor, w.generation, w.epoch, w.host, w.session);
}

bool read_suppression_peer02(kja_npc_ja& current, uint64_t& now, DroidChurnDetail* detail = nullptr) const {
    if (!live() || nat::faulted || !frame_ok || owner.disabled || !in.requested || !in.action || in.loading ||
        in.scripted || in.gui || in.paused || !in.focus || !mapping.data || !suppression_scope02 ||
        !suppression_scope02()) {
        if (detail)
            *detail = {"scope:runtime_live,native_fault,frame_ok,owner_disabled", live(), nat::faulted, frame_ok,
                       owner.disabled};
        return false;
    }
    if (!kja_npc::read(mapping.data->ja, current)) {
        if (detail) *detail = {"peer_read:copied", 0};
        return false;
    }
    now = kja_npc::now();
    const bool live_peer = kja_enemy_ownership::peer_live(current, seat_session02, seat_host02, now, freq);
    if (!live_peer && detail)
        *detail = {"peer_live:session,required_session,required_host,flags", current.producer_session, seat_session02,
                   seat_host02, current.flags};
    return live_peer;
}

int live_slot02(uint32_t id, uintptr_t expected = 0, DroidChurnDetail* detail = nullptr) const {
    const auto fail = [&](DroidChurnDetail why) {
        if (detail) *detail = why;
        return -1;
    };
    if (!live() || id == player || id == NONE)
        return fail({"runtime_gate:live,player,none", live(), id == player, id == NONE});
    const int i = owner.find_owning(id);
    if (i < 0 || owner.slot[i].state != KJA_NPC_OWNED || !slot[i].identity02)
        return fail(
            {"slot_gate:index,state,identity", i, i < 0 ? 0u : owner.slot[i].state, i >= 0 && slot[i].identity02});
    const uintptr_t current_actor = nat::creature(id);
    if (current_actor != slot[i].identity02 || (expected && expected != current_actor))
        return fail({"actor_identity:present,matches,expected_matches", current_actor != 0,
                     current_actor == slot[i].identity02, !expected || expected == current_actor});
    const auto* current = snapshot_entity(combat_context, id);
    if (!current || !kja_cb::valid(*current) || current->hp <= 0 || current->generation != owner.slot[i].generation ||
        combat_context.area_id != area)
        return fail({"snapshot:present,hp,gen,area", current != nullptr, current ? current->hp : 0,
                     current ? current->generation : 0u, combat_context.area_id});

    kja_npc_ja status{};
    uint64_t now = 0;
    if (!read_suppression_peer02(status, now, detail)) return -1;
    kja_npc_grant seat{};
    owner.publish(i, seat);
    const auto& echo = status.status[i];
    if (!kja_enemy_ownership::seat_live(seat, echo, id, current->generation, now, freq))
        return fail({"seat_echo:state,exact,fresh,entity", echo.state, kja_npc::echoes(echo, seat),
                     kja_npc::fresh(echo.qpc, now, freq), echo.entity});

    nat::Facts facts{};
    if (!nat::facts(id, facts, false) || !facts.valid || facts.hp <= 0 || facts.area != area)
        return fail({"native_facts:valid,hp,area,commandable", facts.valid, facts.hp, facts.area, facts.commandable});
    if (facts.dialog_owner != DIALOG_NONE || facts.scripted_queue)
        return fail({"native_authority:dialog_owner,script_queue,hp,head", facts.dialog_owner, facts.scripted_queue,
                     facts.hp, facts.head});
    const bool effect = (slot[i].effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits)) != 0;
    // The native impact can make a victim uncommandable before upkeep refreshes its effect mask.
    if (!facts.commandable && !effect && !(gripctrl_native_hold02 && gripctrl_native_hold02(id)))
        return fail({"commandable:commandable,effect_mask,hp,head", facts.commandable, slot[i].effects.mask, facts.hp,
                     facts.head});
    return i;
}

bool stealth_handback02(int i) const {
    if (!kja_stealth_runtime::enabled) return false;
    const auto& lost = kja_stealth_runtime::loss[i];
    const auto& seat = owner.slot[i];
    return !kja_stealth_runtime::evaluable() ||
           (lost.pending && lost.id == seat.object_id && lost.gen == seat.generation && lost.owner == seat.owner_epoch);
}

int suppression_slot02(uint32_t id, uintptr_t c = 0) const {
    const int i = live_slot02(id, c);
    return i >= 0 && !stealth_handback02(i) && !kja_e09::native_round(slot[i].grant) ? i : -1;
}

bool audit_suppression02(int i, uint32_t id, const char* action) {
    kja_enemy_ownership::Witness witness{};
    if (i >= 0 && i < int(KJA_NPC_SLOTS) && owner.slot[i].state == KJA_NPC_OWNED) {
        const auto& seat = owner.slot[i];
        witness = {seat.object_id, seat.generation, seat.owner_epoch, seat_host02, seat_session02, i};
    }
    const bool allowed = suppression_audit02.record(true, id, witness);
    if (log && diagnostic_due264(i, action, witness, allowed))
        log("ENEMYAIFIX02 audit action=%s actor=%08x slot=%d owner=%08x gen=%u epoch=%u host=%u session=%u owning=%d suppressed=%d orphan=%llu total=%llu",
            action, id, witness.slot, witness.actor, witness.generation, witness.epoch, witness.host, witness.session,
            int(allowed), int(allowed), static_cast<unsigned long long>(suppression_audit02.orphan),
            static_cast<unsigned long long>(suppression_audit02.total));
    return allowed;
}

bool veto_npc02(uintptr_t c, const char* action) {
    const uint32_t id = id_of(c);
    const int i = suppression_slot02(id, c);
    return i >= 0 && audit_suppression02(i, id, action);
}
