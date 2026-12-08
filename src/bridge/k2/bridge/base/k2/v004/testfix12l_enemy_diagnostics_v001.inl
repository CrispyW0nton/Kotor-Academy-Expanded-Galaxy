// Included in Runtime: observations only, no admission, queue or perception writes.
WhyMemo testfix12l_memo;
uint32_t testfix12l_watch_ids[KJA_NPC_SLOTS]{}, testfix12l_watch_area = NONE;
uint64_t testfix12l_watch_after[KJA_NPC_SLOTS]{};
void testfix12l_watch_scope() {
    if (testfix12l_watch_area == area) return;
    testfix12l_watch_area = area;
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
        testfix12l_watch_ids[i] = 0;
        testfix12l_watch_after[i] = 0;
    }
}
void testfix12l_candidate(uint32_t id, const char* gate, bool edge = false) {
    if (!testfix12l_diagnostics || !log || faulted || nat::faulted || in.loading) return;
    if (edge && !std::strncmp(gate, "release:", 8)) {
        testfix12l_watch_scope();
        int at = -1;
        for (int i = 0; i < int(KJA_NPC_SLOTS); ++i)
            if (testfix12l_watch_ids[i] == id) {
                at = i;
                break;
            }
        if (at < 0)
            for (int i = 0; i < int(KJA_NPC_SLOTS); ++i)
                if (!testfix12l_watch_ids[i]) {
                    at = i;
                    break;
                }
        if (at < 0) {
            at = 0;
            for (int i = 1; i < int(KJA_NPC_SLOTS); ++i)
                if (testfix12l_watch_after[i] < testfix12l_watch_after[at]) at = i;
        }
        testfix12l_watch_ids[at] = id;
        testfix12l_watch_after[at] = ms();
    }
    uint32_t code = 2166136261u;
    for (const char* p = gate; *p; ++p) code = (code ^ uint8_t(*p)) * 16777619u;
    if (!edge && !testfix12l_memo.note(id, code, ms(), 5000)) return;
    nat::Facts f{}, p{};
    const bool facts = nat::facts(id, f, false), player_facts = nat::facts(player, p, false);
    kja_stealth_native::Cache cache;
    const bool cache_ok = kja_stealth_native::snapshot(id, area, cache);
    const auto pair = kja_stealth_native::pair(cache, 0, 0, player, 0);
    const auto ns = kja_script::read();
    const unsigned scene_bits = (ns.fault ? 1u : 0u) | (ns.no_world ? 2u : 0u) | (ns.server_dialogue ? 4u : 0u) |
                                (ns.client_dialogue ? 8u : 0u) | (ns.approach ? 16u : 0u) | (ns.cutscene ? 32u : 0u) |
                                (ns.stunt ? 64u : 0u) | (ns.movie ? 128u : 0u) | (ns.party ? 256u : 0u) |
                                (ns.gui ? 512u : 0u) | (ns.pause ? 1024u : 0u) | (ns.loading ? 2048u : 0u);
    const bool hostile = facts && f.valid && f.area == area && player_facts && p.valid &&
                         (nat::is_enemy(id, player) || nat::is_enemy(player, id));
    const bool present = snapshot_entity(combat_context, id) != nullptr;
    const int owned_slot = owner.find(id);
    const uint32_t ownership = owned_slot >= 0 ? owner.slot[owned_slot].state : KJA_NPC_FREE;
    const float dx = f.feet.x - p.feet.x, dy = f.feet.y - p.feet.y, dz = f.feet.z - p.feet.z;
    log("TESTFIX12L enemy id=%08x gate=%s area=%08x host=%u facts=%d player_facts=%d dist=%.2f dz_player=%.2f engage=%.2f commandable=%d head=0x%X scripted_queue=%d dialog=%08x combat=%d scene=%d loading=%d gui=%d paused=%d focus=%d stealth=%d ready=%d live=%d cache=%d sample=%u bits=0x%X backoff=%d scene_bits=0x%X native_mode=%u panels=%u cache_count=%u native_refresh=%u:%u snapshot=%d hostile=%d object_area=%08x ownership=%u cb_flags=0x%X module_ok=%d requested=%d action=%d",
        id, gate, area, combat_context.host_epoch, int(facts), int(player_facts),
        double(std::sqrt(dx * dx + dy * dy + dz * dz)), double(-dz), double(s.engage_range), f.commandable, f.head,
        int(f.scripted_queue), f.dialog_owner, f.combat_state, int(in.scripted), int(in.loading), int(in.gui),
        int(in.paused), int(in.focus), int(kja_stealth_runtime::enabled), int(kja_stealth_runtime::ready),
        int(kja_stealth_runtime::context_live), int(cache_ok), pair.sample, pair.native_bits,
        int(owner.backoff.active(id, ms())), scene_bits, ns.mode, ns.panel_count, cache.count, cache.refresh_day,
        cache.refresh_ms, int(present), int(hostile), f.area, ownership, combat_context.flags, int(module_ok()),
        int(in.requested), int(in.action));
}

// A released actor can disappear from CB01's candidate list. Continue bounded observations there too.
void testfix12l_watch() {
    if (!testfix12l_diagnostics || !log || faulted || nat::faulted || in.loading) return;
    testfix12l_watch_scope();
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
        const uint32_t id = testfix12l_watch_ids[i];
        if (!id) continue;
        if (owner.find_owning(id) >= 0) {
            testfix12l_watch_ids[i] = 0;
            continue;
        }
        if (ms() < testfix12l_watch_after[i]) continue;
        testfix12l_candidate(id, "watch:unowned", true);
        testfix12l_watch_after[i] = ms() + 5000;
        if (!nat::creature(id)) testfix12l_watch_ids[i] = 0;
    }
}
