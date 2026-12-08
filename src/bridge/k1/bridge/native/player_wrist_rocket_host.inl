namespace calokit01_player_rocket {
namespace wr = player_wrist_rocket;
wr::Wire wire;
wr::Key settled{};

bool readPaid(const wr::Key& key, wr::Hit& terminal) {
    if (!wire.open(true)) return false;
    auto& rt = kja_enemy::runtime;
    const auto now = GetTickCount();
    wire.page->host.post({key, rt.nm_catch_player(rt.nm_rocket_catch_enabled), now});
    if (!wire.page->peer.read(terminal) || !terminal.key.same(key) || settled.same(key) ||
        !wr::fresh(terminal.when, now, 700) || (terminal.outcome != wr::Caught && terminal.outcome != wr::Reflected))
        return false;
    settled = key;
    return true;
}

void impact(const wr::Hit& message, uint32_t actor, uint32_t area) {
    auto& rt = kja_enemy::runtime;
    if (!rt.live() || rt.area != area || rt.player != actor || message.source == message.target) return;
    const bool caught = message.outcome == wr::Caught;
    if (caught ? (message.source != actor || message.sourceGen || message.target == actor ||
                  !kja_forcefix05::catcher_present(rt.nm_catch_player(rt.nm_rocket_catch_enabled)))
               : (message.source == actor || !message.sourceGen || rt.generation(message.source) != message.sourceGen))
        return;
    if (message.target == actor ? message.targetGen != 0
                                : (!message.targetGen || rt.generation(message.target) != message.targetGen))
        return;
    const auto source = kja_enemy_native::creature(message.source);
    const auto target = kja_enemy_native::creature(message.target);
    if (!kja_calo_host::betaActorSafe(rt, message.source, source) ||
        !kja_calo_host::betaActorSafe(rt, message.target, target) ||
        !(kja_enemy_native::is_enemy(message.source, message.target) ||
          kja_enemy_native::is_enemy(message.target, message.source)))
        return;
    const bool applied = calokit01_native::nativeImpact(message.source, message.target, area, calokit01_native::Rocket,
                                                        message.target == actor, nullptr, message.key.cue);
    log("WRISTPLAYER235 terminal cue=%u caster=%08x target=%08x mode=%s native=%d", message.key.cue, message.source,
        message.target, caught ? "caught" : "reflected", int(applied));
}
}
