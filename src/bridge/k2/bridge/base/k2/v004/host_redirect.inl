// The caster's native debit and successful script return are the only source of this witness. It never authorizes a new
// spell or an extra item use.
wrist_rocket_push::Channel wristPushWire;
wrist_rocket_push::Stamp wristPushProof[4]{};

void paidWristPush(uint32_t actor, uint32_t area, uint32_t serial) {
    const auto& rt = kja_enemy::runtime;
    if (!rt.live() || !rt.in.action || rt.in.loading || rt.in.scripted || rt.in.paused || !rt.in.focus ||
        rt.area != area || rt.player != actor || !serial || !rt.out.host_epoch)
        return;
    if (!wristPushWire.open(true)) return;
    const wrist_rocket_push::Stamp cast{rt.out.host_epoch, area, actor, serial, kja::now()};
    wristPushProof[serial % 4] = cast;
    wristPushWire.write(cast);
    log("WRISTROCKET233 paid_push host=%u actor=%08x area=%08x cast=%u", cast.host, actor, area, serial);
}

bool betaRedirect(kja_enemy::Runtime& rt, unsigned i, BetaLease& lease, const kja_calo::Key& key, kja_calo::Host& host,
                  uint64_t stamp, uint64_t frequency) {
    if (!lease.redirectCue || !channel.data) return false;
    if (rt.ms() > lease.redirectUntil) {
        lease.redirectCue = 0;
        return false;
    }
    kja_calo::Status peer{};
    if (!kja_calo::read(channel.data->ja[i], peer) || !kja_calo::fresh(peer.qpc, stamp, frequency) ||
        !peer.key.same(key))
        return false;
    const auto& hit = peer.kitHit;
    if (!hit.stamp || hit.stamp == lease.impact || hit.attack != wrist_rocket_push::redirected) return false;
    host.key = key;
    host.kitImpactAck = lease.impact = hit.stamp;
    const auto victim = hit.targets[0], flight = hit.targets[1], caster = hit.targets[2];
    if (hit.count != 3 || caster.id != rt.player || flight.id != key.id || flight.generation != lease.redirectCue ||
        !wrist_rocket_push::valid(wristPushProof[caster.generation % 4], key.host, rt.area, caster.id, stamp, frequency,
                                  2150) ||
        wristPushProof[caster.generation % 4].cast != caster.generation)
        return true;
    lease.redirectCue = 0; // consume once before native damage, including any target refusal
    lease.rocketPermit.retire();
    lease.ticket.attack = 0;
    const bool valid = victim.id != caster.id && victim.generation && rt.generation(victim.id) == victim.generation &&
                       (nat::is_enemy(caster.id, victim.id) || nat::is_enemy(victim.id, caster.id)) &&
                       betaActorSafe(rt, victim.id, nat::creature(victim.id));
    const bool applied =
        valid && calokit01_native::nativeImpact(caster.id, victim.id, rt.area, calokit01_native::Rocket, true, nullptr,
                                                flight.generation);
    log("WRISTROCKET233 redirected_impact host=%u shooter=%08x cue=%u target=%08x gen=%u caster=%08x cast=%u native=%d",
        key.host, key.id, flight.generation, victim.id, victim.generation, caster.id, caster.generation, int(applied));
    return true;
}
