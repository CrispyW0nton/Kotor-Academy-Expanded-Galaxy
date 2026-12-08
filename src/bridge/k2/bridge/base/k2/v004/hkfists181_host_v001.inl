// Replace the HKTACTIC181 named strike callbacks inside kja_calo_host.
using HkMove = hkfists181::Move;
using HkForm = hkfists181::Form;

bool hkFistsMode(const kja_enemy::Runtime& rt) {
    return rt.in.action && rt.combat_context.combat_mode == KJA_COMBAT_ACTION;
}

bool hkFistsActor(kja_enemy::Runtime& rt, unsigned i) {
    const auto id = rt.slot[i].grant.object_id;
    const auto source = nat::creature(id);
    if (!source || kja_companion_native::member(id) || kja_tame_native::member(id)) return false;
    char tag[32]{}, model[33]{};
    kja_companion_native::tag(id, tag);
    return kja_dm01_k2::model_of(source, model) &&
           hkcombat187::selected(kja_dm01_k2::appearance_row(source), model, rt.module, tag);
}

bool hkFistsLookup(uintptr_t gob, const char* modelName, const char* clipName, unsigned duration = 0) {
    if (!gob || !hkfists181::named(modelName) || !hkfists181::named(clipName)) return false;
    __try {
        using namespace kja_droid_native;
        const auto model = at<uintptr_t>(gob, 0x84);
        if (!model || _strnicmp(reinterpret_cast<const char*>(model + 8), modelName, 32)) return false;
        const auto clip = reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t, const char*)>(KJA_DROID01_ADDRESS(0x4dcf50))(
            model, clipName);
        if (!clip || _stricmp(reinterpret_cast<const char*>(clip + 8), clipName)) return false;
        const float length = at<float>(clip, 0x50) * 1000.f;
        return std::isfinite(length) && length > 10.f && (!duration || std::fabs(length - float(duration)) <= 2.f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uintptr_t hkFistsRun(uintptr_t body, const kja_droid_native::Clip& clip) {
    __try {
        return kja_droid_native::owned_run(body, clip);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int hkFistsPartnerSlot(kja_enemy::Runtime& rt, hkreal148::Target target) {
    if (!target.id || target.id == rt.player || !target.generation) return -1;
    const int i = rt.owner.find_owning(target.id);
    if (i < 0) return -1;
    const auto& s = rt.slot[i];
    const auto c = nat::creature(target.id);
    if (!s.transform_only || !s.active_echo || !s.gob || s.grant.generation != target.generation || s.grant.hp <= 0 ||
        s.cast.active || s.native_firing || !c || nat::queued(c, 0x2e) ||
        (s.effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits | kja_forcepwr13_wire::Whirl)) ||
        !rt.scene_actor_allowed02(target.id) || mdjet13s1::body_now(target.id) != s.gob)
        return -1;
    return i;
}

uint32_t hkFistsReady(kja_enemy::Runtime& rt, unsigned i, hkreal148::Target target) {
    if (!hkFistsMode(rt)) return 0;
    const auto& s = rt.slot[i];
    if (!hkFistsActor(rt, i) || !target.id || !hk181LiveTarget(rt, s.grant, target)) return 0;
    const auto body = mdjet13s1::body_now(s.grant.object_id);
    if (!body || body != s.gob || !hkFistsLookup(body, hkcombat187::model, hkfists181::rangedAim)) return 0;
    const int partner = hkFistsPartnerSlot(rt, target);
    uint32_t ready = 0;
    for (unsigned n = 1; n < unsigned(HkMove::count); ++n) {
        const auto m = HkMove(n);
        const auto& p = hkfists181::pose(m);
        if (!hkfists181::complete(m, p) || !hkFistsLookup(body, p.actorModel, p.clip, p.durationMs)) continue;
        if (hkfists181::command(m).origin == hkfists181::Origin::jka &&
            !hkFistsLookup(body, p.actorModel, hkfists181::stance))
            continue;
        if (hkfists181::command(m).form == HkForm::pair &&
            (partner < 0 || !hkFistsLookup(body, p.actorModel, p.follow, p.pairDurationMs) ||
             !hkFistsLookup(body, p.actorModel, p.miss, p.missDurationMs) ||
             !hkFistsLookup(rt.slot[partner].gob, p.partnerModel, p.partner, p.pairDurationMs)))
            continue;
        ready |= hkfists181::bit(m);
    }
    return ready;
}

void hkFistsRestore(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease) {
    auto& slot = rt.slot[i];
    const auto body = rt.area == hkAttackArea ? mdjet13s1::body_now(lease.key.id) : 0;
    const auto root = body ? hn::root(body) : kja_fpv01::Root{};
    if (root.part && root.same(lease.strikeBody)) {
        hn::Graph graph{};
        if (hn::graph(body, graph)) {
            for (unsigned n = 0; n < lease.hiddenCount; ++n) {
                const auto& saved = lease.hidden[n];
                const int node = graph.find(saved.gob);
                const auto part = node > 0 ? hn::root(graph.gob[node]) : kja_fpv01::Root{};
                if (part.part && part.same(saved) && part.visible == 0) hk181Visibility(part.part, saved.visible);
            }
        }
        if (slot.grant.object_id == lease.key.id && slot.grant.generation == lease.key.generation &&
            slot.grant.owner_epoch == lease.key.epoch && slot.native_clip.active && lease.strikeRun &&
            hkFistsRun(body, slot.native_clip) == lease.strikeRun) {
            rt.stop_native_clip(int(i), body);
            slot.native_firing = false;
        }
    }
}

void hkFistsStopPartner(kja_enemy::Runtime& rt, HkAttackLease& lease) {
    if (lease.partnerSlot < 0 || rt.area != hkAttackArea) return;
    auto& slot = rt.slot[lease.partnerSlot];
    const auto& g = slot.grant;
    const auto body = mdjet13s1::body_now(lease.partnerKey.id);
    if (lease.partnerKey.same({rt.out.host_epoch, g.object_id, g.generation, g.owner_epoch}) && body &&
        body == slot.gob && hn::root(body).same(lease.partnerBody) && lease.partnerRun &&
        hkFistsRun(body, slot.native_clip) == lease.partnerRun) {
        rt.stop_native_clip(lease.partnerSlot, body);
        slot.native_firing = false;
    }
    lease.partnerSlot = -1;
    lease.partnerRun = 0;
}

void hk181Stop(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease) {
    if (!lease.strike.cue) return;
    hkFistsStopPartner(rt, lease);
    hkFistsRestore(rt, i, lease);
    lease.strikeDone = lease.strike.cue;
    lease.hiddenCount = 0;
    lease.strikeRun = 0;
    lease.strikeMove = HkMove::none;
    lease.strikePhase = HkStrikePhase::contact;
    lease.strike.retire();
}

bool hk181StrikeAllowed(kja_enemy::Runtime& rt, unsigned i, hkreal148::Target target, HkMove move) {
    const auto& g = rt.slot[i].grant;
    const auto source = nat::creature(g.object_id);
    kja_e08::Context context{};
    return hkFistsMode(rt) && hkFistsActor(rt, i) && rt.hkai01_owned(i) && rt.nm_slot != int(i) && source &&
           !nat::queued(source, 0x2e) && kja_companion::direction(rt.combat_context, g.object_id, target.id) == 2 &&
           rt.scene_actor_allowed02(g.object_id) && hk181LiveTarget(rt, g, target) &&
           rt.device_context08(g.object_id, target.id, nullptr, context) &&
           context.range <= hkfists181::pose(move).reach + .15f;
}

bool hkFistsPlay(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease, const char* clip, unsigned duration,
                 uint64_t now) {
    auto& slot = rt.slot[i];
    if (!kja_droid_native::play(slot.gob, clip, duration, now, slot.native_clip)) return false;
    lease.strikeRun = hkFistsRun(slot.gob, slot.native_clip);
    slot.native_firing = lease.strikeRun != 0;
    if (!slot.native_firing) return false;
    ++rt.native_anim_plays;
    return true;
}

bool hkFistsBeginContact(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease, hkreal148::Target target,
                         const hkfists181::Pose& p, uint64_t now) {
    if (!hkFistsPlay(rt, i, lease, p.clip, p.durationMs, now)) return false;
    lease.strikePhase = HkStrikePhase::contact;
    log("HKFISTS181 pose host=%u area=%08x id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u move=%s model=%s clip=%s marker_ms=%u hands_empty=1",
        lease.key.host, rt.area, lease.key.id, lease.key.generation, lease.key.epoch, lease.strike.cue, target.id,
        target.generation, hkfists181::command(lease.strikeMove).name, rt.slot[i].native_clip.model, p.clip,
        p.markerMs);
    return true;
}

bool hkFistsPairVerdict(const kja_cb_k2& snapshot, const kja_calo::Key& key, hkreal148::Target target, uint32_t cue,
                        const hkfists181::Contact& contact, bool& hit) {
    if (!contact.eventSequence) return false;
    for (const auto& v : snapshot.verdicts) {
        if (v.host_epoch != key.host || v.attacker != key.id || v.target != target.id ||
            v.target_generation != target.generation || v.attack_token != cue ||
            v.event_sequence != contact.eventSequence || v.qpc < contact.eventStamp)
            continue;
        hit = v.status == KJA_CB_VS_ROLLED &&
              (v.result == KJA_CB_HIT || v.result == KJA_CB_CRIT || v.result == KJA_CB_AUTO);
        return true;
    }
    return false;
}

bool hkFistsPairSet(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease, hkreal148::Target target,
                    const hkfists181::Pose& p, uint64_t now, bool hit) {
    lease.strikePhase = HkStrikePhase::follow;
    const int j = hit ? hkFistsPartnerSlot(rt, target) : -1;
    if (j < 0) return hkFistsPlay(rt, i, lease, p.miss, p.missDurationMs, now);
    auto& peer = rt.slot[j];
    const auto& g = peer.grant;
    const auto root = hn::root(peer.gob);
    if (!root.part || !hkFistsLookup(peer.gob, p.partnerModel, p.partner, p.pairDurationMs) ||
        !kja_droid_native::play(peer.gob, p.partner, p.pairDurationMs, now, peer.native_clip))
        return hkFistsPlay(rt, i, lease, p.miss, p.missDurationMs, now);
    lease.partnerSlot = j;
    lease.partnerKey = {rt.out.host_epoch, g.object_id, g.generation, g.owner_epoch};
    lease.partnerBody = root;
    lease.partnerRun = hkFistsRun(peer.gob, peer.native_clip);
    lease.partnerFeet = peer.feet;
    peer.native_firing = true;
    if (!lease.partnerRun || !hkFistsPlay(rt, i, lease, p.follow, p.pairDurationMs, now)) {
        hkFistsStopPartner(rt, lease);
        return false;
    }
    ++rt.native_anim_plays;
    return true;
}

bool hkFistsPartnerHeld(kja_enemy::Runtime& rt, const HkAttackLease& lease, const hkfists181::Pose& p) {
    if (lease.partnerSlot < 0) return true;
    const auto& slot = rt.slot[lease.partnerSlot];
    const auto& g = slot.grant;
    const auto& start = lease.partnerFeet;
    const auto& feet = slot.feet;
    const auto body = mdjet13s1::body_now(g.object_id);
    const auto c = nat::creature(g.object_id);
    return lease.partnerKey.same({rt.out.host_epoch, g.object_id, g.generation, g.owner_epoch}) && slot.active_echo &&
           g.hp > 0 && !slot.cast.active && c && !nat::queued(c, 0x2e) &&
           !(slot.effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits | kja_forcepwr13_wire::Whirl)) && body &&
           body == slot.gob && hn::root(body).same(lease.partnerBody) &&
           hkFistsRun(body, slot.native_clip) == lease.partnerRun &&
           std::hypot(feet.x - start.x, feet.y - start.y) <= p.pairTolerance &&
           std::fabs(feet.z - start.z) <= p.pairTolerance;
}

void hk181Strike(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease, const kja_calo::Status& peer, uint64_t now,
                 kja_calo::Host& host) {
    auto& slot = rt.slot[i];
    const auto& g = slot.grant;
    const hkreal148::Target target{peer.kitTarget, peer.kitTargetGen};
    const auto move = hkfists181::decode(peer.kitAttack);
    if (move == HkMove::none || !hk181StrikeAllowed(rt, i, target, move)) {
        hk181Stop(rt, i, lease);
        return;
    }
    const auto& p = hkfists181::pose(move);
    const auto& command = hkfists181::command(move);
    if (!lease.strike.matches(peer.kitTell, target) || lease.strikeMove != move) {
        hk181Stop(rt, i, lease);
        if (!hkreal148::newer(peer.kitTell, lease.strike.retired)) return;
        lease.strike.begin(peer.kitTell, target, 0);
        lease.strikeMove = move;
        lease.strikeContact = {};
        if (!(hkFistsReady(rt, i, target) & hkfists181::bit(move)) || !hk181EmptyHands(rt, i, lease, true)) {
            hk181Stop(rt, i, lease);
            return;
        }
        if (command.origin == hkfists181::Origin::jka) {
            if (!hkFistsLookup(slot.gob, p.actorModel, hkfists181::stance) ||
                !hkFistsPlay(rt, i, lease, hkfists181::stance, 0, now)) {
                hk181Stop(rt, i, lease);
                return;
            }
            lease.strikePhase = HkStrikePhase::stance;
            lease.strikeStageAt = now + hkfists181::regripMs;
        } else if (!hkFistsBeginContact(rt, i, lease, target, p, now)) {
            hk181Stop(rt, i, lease);
            return;
        }
    }
    if (hkFistsRun(slot.gob, slot.native_clip) != lease.strikeRun || !hk181EmptyHands(rt, i, lease, false) ||
        !hkFistsPartnerHeld(rt, lease, p)) {
        hk181Stop(rt, i, lease);
        return;
    }
    if (lease.strikePhase == HkStrikePhase::stance) {
        if (now >= lease.strikeStageAt && !hkFistsBeginContact(rt, i, lease, target, p, now)) hk181Stop(rt, i, lease);
        return;
    }
    if (lease.strikePhase == HkStrikePhase::contact) {
        const bool unmarked = !lease.strikeContact.marked;
        lease.strikeContact.observe(rt.animwire02CrossedHit(slot.gob, slot.native_clip, int(p.markerMs)), now);
        if (unmarked && lease.strikeContact.marked)
            log("HKFISTS181 marker host=%u area=%08x id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u move=%s",
                lease.key.host, rt.area, g.object_id, g.generation, g.owner_epoch, peer.kitTell, target.id,
                target.generation, command.name);
        if (command.form == HkForm::pair && lease.strikeContact.marked) {
            bool hit = false;
            if (hkFistsPairVerdict(rt.combat_context, lease.key, target, peer.kitTell, lease.strikeContact, hit) ||
                !lease.strikeContact.open(now)) {
                if (!hkFistsPairSet(rt, i, lease, target, p, now, hit)) hk181Stop(rt, i, lease);
                return;
            }
        }
        if (now < slot.native_clip.until && lease.strikeContact.open(now)) host.ready |= hktactic181::strikeMarker;
    }
    const auto end = lease.strikePhase == HkStrikePhase::regrip ? lease.strikeStageAt : slot.native_clip.until;
    if (now >= end) {
        hkFistsStopPartner(rt, lease);
        if (lease.strikePhase == HkStrikePhase::regrip ||
            (g.right.object_id == KJA_ITEM_NONE && g.left.object_id == KJA_ITEM_NONE) ||
            !hkFistsPlay(rt, i, lease, hkfists181::rangedAim, 0, now)) {
            hk181Stop(rt, i, lease);
            return;
        }
        lease.strikePhase = HkStrikePhase::regrip;
        lease.strikeStageAt = now + hkfists181::regripMs;
    }
    host.pullAck = peer.kitTell;
}

// Ready is a quarantine handshake. Both strike admission and contact authenticate the current ordinary NPC seat and its
// same-owner status.
bool hk181CurrentTell(const kja_enemy::Runtime& rt, unsigned i, const kja_calo::Key& key, uint64_t tell, uint64_t now,
                      uint64_t frequency) {
    const auto& s = rt.slot[i];
    kja_npc_grant seat{};
    rt.owner.publish(i, seat);
    return rt.peer_fresh && !rt.owner.disabled && s.active_echo &&
           hkactive181::current(rt.peer, seat, s.status, rt.seat_session02, key.host, key.id, key.generation, key.epoch,
                                tell, now, frequency);
}

int hk181StrikeRoute(kja_enemy::Runtime& rt, unsigned i, const kja_cb_event& e, const kja_cb_k2& hb, uint64_t now,
                     uint64_t f, kja_cb::DamageRequest& req) {
    auto& lease = hkRockets[i];
    const auto& s = rt.slot[i];
    const auto& g = s.grant;
    const hkreal148::Target target{e.target, e.target_generation};
    const kja_calo::Key key{hb.host_epoch, g.object_id, g.generation, g.owner_epoch};
    const auto move = lease.strikeMove;
    kja_calo::Status peer{};
    const auto clock = rt.ms();
    if (hb.combat_mode != KJA_COMBAT_ACTION || move == HkMove::none || lease.strikePhase != HkStrikePhase::contact ||
        !lease.key.same(key) || rt.area != hkAttackArea || !kja_npc_core::common_gates(e, hb, now, f) ||
        e.kind != KJA_CB_MELEE || e.hand || e.critical_hint || e.loadout_revision != g.owner_epoch ||
        e.item_id != g.right.object_id || e.weapon_class != g.right.weapon_class ||
        !hk181StrikeAllowed(rt, i, target, move) || !channel.data || !kja_calo::read(channel.data->ja[i], peer) ||
        !peer.key.same(key) || !hk181CurrentTell(rt, i, key, peer.qpc, now, f) ||
        !kja_bhkitbeta::mountedFresh(peer.qpc, now, f) || hkfists181::decode(peer.kitAttack) != move ||
        !hktactic181::sameTarget(e.target, e.target_generation, peer.kitTarget, peer.kitTargetGen) ||
        peer.kitTell != e.attack_token || !lease.strike.matches(e.attack_token, target) ||
        clock >= s.native_clip.until || hkFistsRun(s.gob, s.native_clip) != lease.strikeRun ||
        !hk181EmptyHands(rt, i, lease, false))
        return 0;
    const bool first = lease.strikeContact.eventSequence == 0;
    if (!lease.strikeContact.admit(clock, e.sequence, e.qpc)) return 0;
    const auto* victim = kja_npc_core::snapshot_entity(hb, e.target);
    req = {e.attacker,
           e.target,
           KJA_ITEM_NONE,
           0,
           0,
           KJA_CB_MELEE,
           e.location,
           e.point,
           victim ? victim->flags : 0u,
           victim ? victim->weapon_class : uint32_t(KJA_W_NONE)};
    if (first)
        log("HKFISTS181 contact host=%u area=%08x id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u move=%s sequence=%u",
            key.host, rt.area, g.object_id, g.generation, g.owner_epoch, e.attack_token, e.target, e.target_generation,
            hkfists181::command(move).name, e.sequence);
    return 2;
}

const bool hk181RouteRegistered = (kja_enemy::hk181_strike_route = hk181StrikeRoute, true);
