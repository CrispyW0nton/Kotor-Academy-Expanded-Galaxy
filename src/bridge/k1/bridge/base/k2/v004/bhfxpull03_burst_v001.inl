// Classic keeps the item action and its single debit. The burst resolves only its own next pulse and rechecks the same
// native actor, target and gear.
struct ClassicBurst {
    uint32_t actor = 0, target = 0, item = 0, cue = 0, pulse = 0, drawn = 0;
    uintptr_t source = 0, victim = 0;
    int hp = 0;
    uint64_t due = 0, fired = 0;
};
ClassicBurst bursts[8]{};

void classic_burst(const policy::Cast& cast, uintptr_t source, uintptr_t victim, uint32_t cue, int hp) {
    if (!cue) return;
    for (const auto& burst : bursts)
        if (burst.cue && burst.actor == cast.actor) return;
    for (auto& burst : bursts) {
        if (burst.cue) continue;
        const auto now = classicNow();
        burst = {cast.actor, cast.target, cast.item, cue, 1, 0, source, victim, hp, now + 88u, now};
        return;
    }
}

void tick_bursts(uint64_t now) {
    for (auto& burst : bursts) {
        if (!burst.cue) continue;
        if (!live || kja_script::reason(kja_script::read(), true) != KJA_SCRIPT_NONE ||
            nat::creature(burst.actor) != burst.source || nat::creature(burst.target) != burst.victim ||
            now > burst.due + 100u) {
            burst = {};
            continue;
        }
        if (now < burst.due || burst.pulse == 3) continue;
        nat::Facts from{};
        auto& rt = kja_enemy::runtime;
        const auto item = rt.hk47_slot(burst.source, 0x100u);
        if (!item || field<uint32_t>(item, 0x14) != burst.item || !safe(burst.actor, from) || from.hp < burst.hp ||
            (rt.read_effects(burst.source) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN)) ||
            !target_ok(burst.actor, burst.target, burst.victim, from, policy::bolt)) {
            burst = {};
            continue;
        }
        const auto pulse = ++burst.pulse; // Consume before calling the native resolver.
        burst.fired = now;
        burst.due = now + 88u;
        const auto actor = burst.actor, target = burst.target, cue = burst.cue, gear = burst.item;
        log("BHFXPULL03 pulse mode=classic actor=%08x target=%08x item=%08x cue=%u pulse=%u resolved=0", actor, target,
            gear, cue, pulse);
    }
}
