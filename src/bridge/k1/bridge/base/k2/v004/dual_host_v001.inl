// Included after the fitted hunter prepare and pose callbacks.
namespace dual163 {
namespace policy = kja_npcdual;
struct Seat {
    kja_calo::Key key{};
    hunter::Request request{};
    uintptr_t body = 0, model = 0, animationModel = 0, root = 0, client = 0;
    uintptr_t gun[2]{};
    hp::T fit[2]{}, bodyWorld{};
    policy::Clip clip[2]{};
    policy::Motion motion{};
    hp::Cache::FinalLayer parent = nullptr;
    void* context = nullptr;
    uint32_t right = 0, left = 0, gear = 0, draw = ~0u, reported = ~0u;
    uint32_t target = 0, targetGeneration = 0, traceLines = 0;
    uint64_t frameNow = 0;
    unsigned occupied = 0, authored = 0;
    float sourceDistance[2]{};
    bool bound = false, ownLayer = false;
};
Seat seats[KJA_NPC_SLOTS];
hunter::Channel channel;
uint64_t openAt = 0;
bool enabled = false, trace = false, review = false;

bool live(const kja_enemy::Runtime& rt, int i) {
    const auto& r = rt.slot[i];
    return rt.in.action && rt.in.focus && !rt.in.loading && !rt.in.paused && !rt.in.gui && !rt.in.scripted &&
           rt.peer_fresh && r.active_echo && !r.transform_only && r.pose.ready && !r.pose.held_dead &&
           r.pose.lease.owned && r.pose.blend >= .999f && r.status.state == KJA_NPC_JA_ACTIVE &&
           r.status.generation == r.grant.generation && rt.owner.slot[i].state == KJA_NPC_OWNED &&
           kja_retail_blaster::enabled(rt.s.npc_arms, kja_companion::ally(r.grant)) && !kja_e07::machine(r.grant) &&
           policy::pistols(r.grant) && !r.cast.active && !kja_stun::held(r.effects.mask) &&
           !(r.effects.mask & KJA_NPC_E_KNOCKDOWN) &&
           !(r.status.flags &
             (KJA_NPC_S_HELD | KJA_NPC_S_KNOCKDOWN | KJA_NPC_S_FORCE_ANIM | KJA_NPC_S_KICKING | KJA_NPC_S_BLOCKING));
}

bool refresh(Seat& seat, kja_enemy::Runtime& rt, unsigned i, kja_npc_pose::Slot& slot) {
    const auto& grant = rt.slot[i].grant;
    const kja_calo::Key key{rt.out.host_epoch, grant.object_id, grant.generation, grant.owner_epoch};
    if (!live(rt, i) || !rt.humanoid_body(grant.object_id) || !slot.rendered_actor(grant) || !slot.cache.identity())
        return false;
    hunter::Request request{};
    const auto& fitted = hunterSlots[i];
    const bool flight = fitted.pose == &slot && fitted.profile && fitted.gob == slot.gob &&
                        fitted.request.key.same(key) && fitted.request.stage != hunter::Idle;
    if (flight)
        request = fitted.request;
    else {
        if (!channel.data) {
            const auto now = GetTickCount64();
            if (now >= openAt) {
                openAt = now + 500;
                channel.open(true, policy::channelName, policy::channelMagic);
            }
            if (!channel.data) return false;
        }
        if (!kja_calo::read(channel.data->requests[i], request) || request.tick != slot.status.frame ||
            request.qpc != slot.status.qpc)
            return false;
    }
    if (!request.key.same(key) || request.scene != rt.area || request.gear != grant.loadout_revision ||
        request.los > 1 || request.occupied > hunter::Both ||
        !hunter::recent(request.qpc, kja::now(), kja::frequency(), hunter::requestMs))
        return false;
    if (request.target) {
        nat::Facts facts{};
        if (request.target == key.id ||
            (request.target == rt.player ? request.targetGen != 0
                                         : !request.targetGen || request.targetGen != rt.generation(request.target)) ||
            !(flight || kja_companion::ally(grant) ? nat::is_enemy(request.target, key.id)
                                                   : nat::is_enemy(key.id, request.target)) ||
            !nat::facts(request.target, facts, false) || facts.area != rt.area || facts.hp <= 0 ||
            !hp::finite({request.aim[0], request.aim[1], request.aim[2]}))
            return false;
    }
    kja_loadout equipment{};
    uintptr_t client = 0;
    if (!rt.visual_source(key.id, key.epoch, equipment, client) || nat::gob_of(client) != slot.gob) return false;
    const auto animationModel = hp::field<uintptr_t>(slot.gob, 0x90);
    if (!seat.key.same(key) || seat.body != slot.gob || seat.root != slot.cache.root ||
        seat.model != slot.cache.model || seat.animationModel != animationModel ||
        seat.right != grant.right.object_id || seat.left != grant.left.object_id ||
        seat.gear != grant.loadout_revision) {
        seat = {};
        seat.key = key;
        seat.body = slot.gob;
        seat.root = slot.cache.root;
        seat.model = slot.cache.model;
        seat.animationModel = animationModel;
        seat.client = client;
        seat.gear = grant.loadout_revision;
        seat.right = grant.right.object_id;
        seat.left = grant.left.object_id;
    }
    if (seat.target != request.target || seat.targetGeneration != request.targetGen ||
        (!request.los && seat.request.los)) {
        seat.motion.shot = 0;
        seat.target = request.target;
        seat.targetGeneration = request.targetGen;
    }
    seat.request = request;
    return true;
}

bool hook(const Seat& seat, unsigned hand, uintptr_t& gun, hp::T& muzzle) {
    return hunterMuzzle(seat.client, hand ? seat.left : seat.right, hand, gun, muzzle);
}

bool fittings(Seat& seat, hp::V& origin) {
    unsigned count = 0;
    for (unsigned h = 0; h < 2; ++h) {
        if (seat.occupied & (1u << h)) continue;
        uintptr_t gun = 0;
        hp::T muzzle{}, socket{};
        if (!hook(seat, h, gun, muzzle) || !hunterWorldHook(seat.body, h ? "lhand" : "rhand", socket)) return false;
        const auto fit = hp::mul(hp::inverse(socket), muzzle);
        const auto length = hp::length(fit.p);
        if (!(length > .03 && length < 1.25)) return false;
        if (seat.gun[h] && seat.gun[h] != gun) {
            seat.motion.weight[h] = 0.f;
            if (seat.motion.shotHand == h) seat.motion.shot = 0;
        }
        seat.gun[h] = gun;
        seat.fit[h] = fit;
        origin = origin + muzzle.p;
        ++count;
    }
    if (!count) return false;
    origin = origin * (1. / count);
    return count == 1 || seat.gun[0] != seat.gun[1];
}

unsigned occupancy(const Seat& seat, unsigned index) {
    auto& sleeve = mountedWrist::seats[index];
    if (sleeve.motion && sleeve.body == seat.body && mountedWrist::poseAllowed(kja_enemy::runtime, index) &&
        mountedWrist::live(sleeve))
        return mountedWrist::needsSupport(sleeve) ? hunter::Both : hunter::Left;
    const auto& state = hunterSlots[index];
    if (state.gob == seat.body && kja_bhfx_wrist::playing(state.gob, state.wrist, GetTickCount64()))
        return hunter::Left; // the legacy fitted sleeve is attached to lforearm_g
    return seat.request.occupied;
}

bool freeRight(unsigned index) {
    const auto& s = seats[index];
    return s.ownLayer && !(s.occupied & hunter::Right);
}

bool buildMask(Seat& s, hp::Cache& cache, hp::PartTRS* next, hp::PartTRS* guard, hp::PartTRS* fire,
               hp::BlasterMask& mask, uint64_t now) {
    if (!s.clip[0].ready || !s.clip[1].ready) return false;
    const bool recoil =
        s.request.los && !(s.occupied & (1u << s.motion.shotHand)) && s.motion.recoiling(now, s.motion.shotHand);
    const float seconds = float(now - s.motion.started) * .001f;
    const float readyTime = std::fmod(seconds + .001f, s.clip[0].length);
    const float fireTime = recoil ? float(now - s.motion.shot) * s.clip[1].length / 220.f : 0.f;
    for (int i = 0; i < cache.map->count; ++i) {
        hp::T rest{};
        guard[i] = fire[i] = next[i];
        if (!cache.arm_group[i]) continue;
        if (!kja_appear::rest(cache.h[i].node, rest)) return false;
        auto sample = hp::native(rest, &next[i]);
        std::memcpy(sample.p, next[i].p, sizeof(sample.p));
        sample.scale = next[i].scale;
        guard[i] = fire[i] = sample;
        if (!policy::sample(s.clip[0].track[i], readyTime, guard[i])) return false;
        if (recoil) {
            fire[i] = guard[i];
            if (!policy::sample(s.clip[1].track[i], fireTime, fire[i])) return false;
        }
    }
    mask.weight = 1.f;
    mask.firing = recoil;
    mask.hand = s.motion.shotHand;
    mask.spine = s.occupied == 0;
    mask.model_aim = true;
    mask.spine_split = 0.f; // keep the locomotion lower spine
    return true;
}

void compose(hp::Cache& cache, hp::PartTRS* next, void* raw) {
    auto& s = *static_cast<Seat*>(raw);
    const unsigned index = unsigned(&s - seats);
    auto& hunterState = hunterSlots[index];
    const bool fitted = s.parent == hunterCompose;
    // Let the outgoing native run release before its replacement touches these joints.
    if (kja_enemy::runtime.slot[index].pose.arms_on) {
        if (s.parent) s.parent(cache, next, s.context);
        return;
    }
    const auto ready = hunterState.ready;
    auto runParent = [&](bool replaceArms) {
        if (!s.parent) return;
        s.ownLayer = replaceArms;
        if (replaceArms && fitted) hunterState.ready = 0;
        s.parent(cache, next, s.context);
        if (replaceArms && fitted) hunterState.ready = ready;
        s.ownLayer = false;
    };
    s.authored = 0;
    const auto frame = kja_enemy::runtime.slot[index].pose.render_frame;
    if (s.draw != frame) s.frameNow = GetTickCount64();
    s.draw = cache.gob == s.body ? frame : ~0u;
    hp::V origin{};
    if (s.draw == ~0u || !fittings(s, origin) || !enabled) {
        runParent(false);
        return;
    }
    if (!s.bound) {
        using kja_blaster02_native::exact_clip;
        s.clip[0] = policy::bind(cache, exact_clip(s.body, "g6r1"));
        s.clip[1] = policy::bind(cache, exact_clip(s.body, "b6a1"));
        s.bound = true;
    }
    if (fitted)
        for (unsigned h = 0; h < 2; ++h)
            if ((ready & (1u << h)) && s.gun[h] == hunterState.gun[h]) s.fit[h] = hunterState.fit[h];
    const auto now = s.frameNow;
    s.motion.advance(now, s.occupied);
    hp::PartTRS guard[hp::max_nodes]{}, fire[hp::max_nodes]{};
    hp::BlasterMask mask{};
    if (!buildMask(s, cache, next, guard, fire, mask, now)) {
        runParent(false);
        return;
    }
    const hp::V point{s.request.aim[0], s.request.aim[1], s.request.aim[2]};
    const hp::V toward = point - origin;
    const bool tracking = s.request.los && s.request.target && hp::length(toward) > .1;
    const auto& slot = kja_enemy::runtime.slot[index].pose;
    if (tracking) {
        mask.yaw = float(std::remainder(std::atan2(toward.y, toward.x) - slot.packet.body_yaw_k2, 2 * hp::pi));
        mask.pitch = float(std::clamp(-std::atan2(toward.z, std::hypot(toward.x, toward.y)), -1.3963, 1.3963));
    }
    const bool sameFiringRequest =
        fitted && s.request.qpc == hunterState.request.qpc && s.request.revision == hunterState.request.revision;
    runParent(!review && (!fitted || sameFiringRequest));
    for (unsigned h = 0; h < 2; ++h) {
        const int joint = hunterJoint(*cache.map, h ? "lbicep_g" : "rbicep_g");
        if (joint >= 0) {
            const auto a = hp::from_native(guard[joint]), b = hp::from_native(next[joint]);
            const auto d = hp::mul(hp::inverse(a), b);
            s.sourceDistance[h] =
                float(std::acos(std::clamp((d.r[0] + d.r[4] + d.r[8] - 1.) * .5, -1., 1.)) * 180. / hp::pi);
        }
    }
    if (review || (fitted && !sameFiringRequest)) return;

    const auto& map = *cache.map;
    hp::T local[hp::max_nodes]{}, world[hp::max_nodes]{};
    const int pack = fitted ? hunterJoint(map, hunterState.packHook) : -1;
    hp::T previousPack{};
    if (pack >= 0) {
        bool ok = true;
        previousPack = hp::mul(cache.chain(next, pack, nullptr, ok), hunterState.packCorrection);
        if (!ok) return;
    }
    s.authored = cache.compose_blaster(next, mask, mask.firing ? fire : guard, guard, s.motion.weight);
    for (int j = 0; j < map.count; ++j) local[j] = hp::from_native(next[j]);
    if (!hunter::transforms(map, local, world)) return;
    for (unsigned h = 0; h < 2; ++h) {
        if (!(s.authored & (1u << h))) continue;
        const char* names[2][5] = {{"rcollar_g", "rbicep_g", "rforearm_g", "rhand_g", "rhand"},
                                   {"lcollar_g", "lbicep_g", "lforearm_g", "lhand_g", "lhand"}};
        hunter::Chain arm{};
        for (int k = 0; k < 4; ++k) arm.joints[k] = hunterJoint(map, names[h][k]);
        arm.hook = hunterJoint(map, names[h][4]);
        if (arm.hook < 0 || arm.joints[0] < 0 || arm.joints[1] < 0 || arm.joints[2] < 0 || arm.joints[3] < 0) continue;
        if (tracking) {
            const auto target = hp::rotate(hp::inverse(s.bodyWorld), point - s.bodyWorld.p);
            if (hunter::solve_arm(map, local, world, arm, s.fit[h], target)) {
                const float correction = (mask.firing && mask.hand == h ? .60f : 1.f) * s.motion.weight[h];
                for (int joint : arm.joints) {
                    auto part = hp::native(local[joint], &next[joint]);
                    part.scale = next[joint].scale;
                    next[joint] = hp::mix(next[joint], part, correction);
                }
            }
            for (int j : arm.joints) local[j] = hp::from_native(next[j]);
            if (!hunter::transforms(map, local, world)) return;
        }
        if (fitted && (ready & (1u << h)) && s.gun[h] == hunterState.gun[h]) {
            hunterState.solvedMuzzle[h] = hp::mul(s.bodyWorld, hunter::barrel_at(world, arm, s.fit[h]));
            hunterState.staged |= 1u << h;
        }
    }
    if (pack >= 0) hunterState.packCorrection = hp::mul(hp::inverse(world[pack]), previousPack);
}

void prepare(kja_npc_pose::Slot& slot, const hp::T& world, hp::Cache::FinalLayer& layer, void*& context) {
    hunterPrepare(slot, world, layer, context);
    if (!enabled) return;
    auto& rt = kja_enemy::runtime;
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
        if (&rt.slot[i].pose != &slot) continue;
        auto& s = seats[i];
        if (!refresh(s, rt, i, slot)) {
            s = {};
            return;
        }
        s.occupied = occupancy(s, i);
        s.bodyWorld = world;
        s.parent = layer;
        s.context = context;
        layer = compose;
        context = &s;
        return;
    }
}

void skinned(int index, uintptr_t gob, uint32_t frame) {
    hunterSkinned(index, gob, frame);
    auto& s = seats[index];
    if (!trace || s.body != gob || s.draw != frame || s.reported == frame || s.traceLines >= 480) return;
    s.reported = frame;
    ++s.traceLines;
    const hp::V aim{s.request.aim[0], s.request.aim[1], s.request.aim[2]};
    const auto& slot = kja_enemy::runtime.slot[index];
    for (unsigned h = 0; h < 2; ++h) {
        hp::T muzzle{}, grip{};
        uintptr_t gun = 0;
        const bool valid = hook(s, h, gun, muzzle) && gun == s.gun[h];
        if (!hunterWorldHook(gob, h ? "lhand" : "rhand", grip)) continue;
        const auto axis = valid ? hp::rotate(muzzle, hunter::bore) : hp::V{};
        float q[4]{};
        hp::to_quat(grip, q);
        const bool fire = s.request.los && s.motion.recoiling(s.frameNow, h) && !(s.occupied & (1u << h));
        const bool authored = (s.authored & (1u << h)) != 0;
        log("NPCDUALAIM163 pose id=%08x gen=%u epoch=%u frame=%u ja=%u target=%08x tgen=%u gear=%u right=%08x left=%08x hand=%u base=%s exact=%u weight=%.3f state=%s air=%u occupied=%u fitted=%u source_deg=%.3f aim=%.4f,%.4f,%.4f grip=%.4f,%.4f,%.4f,%.4f muzzle=%.4f,%.4f,%.4f bore=%.4f,%.4f,%.4f error=%.2f muzzle_valid=%u",
            s.key.id, s.key.generation, s.key.epoch, frame, s.request.tick, s.target, s.targetGeneration, s.gear,
            s.right, s.left, h, authored ? (fire ? "b6a1" : "g6r1") : "incumbent",
            unsigned(s.clip[0].ready && s.clip[1].ready), double(s.motion.weight[h]),
            fire            ? "recoil"
            : s.request.los ? "aim"
                            : "idle",
            unsigned(!(slot.pose.status.flags & KJA_NPC_S_GROUND)), s.occupied, unsigned(s.parent == hunterCompose),
            double(s.sourceDistance[h]), aim.x, aim.y, aim.z, q[0], q[1], q[2], q[3], muzzle.p.x, muzzle.p.y,
            muzzle.p.z, axis.x, axis.y, axis.z, hunter::angular_error(axis, aim - muzzle.p), unsigned(valid));
    }
}

void shot(int index, const kja_vfx_event& e) {
    if (!enabled || !live(kja_enemy::runtime, index)) return;
    auto& s = seats[index];
    const auto& r = kja_enemy::runtime.slot[index];
    const unsigned hand = (e.flags & KJA_VFX_LEFT) ? 1u : 0u;
    if (s.key.id != e.owner || s.key.epoch != e.revision || !s.request.los || !s.target ||
        !hunter::recent(s.request.qpc, kja::now(), kja::frequency(), hunter::requestMs) ||
        s.gear != r.grant.loadout_revision || (s.occupied & (1u << hand)))
        return;
    const auto& weapon = hand ? r.grant.left : r.grant.right;
    if (e.item_id != weapon.object_id || e.base_item != weapon.base_item || e.weapon_class != weapon.weapon_class)
        return;
    kja_loadout current{};
    uintptr_t client = 0;
    if (kja_enemy::runtime.visual_source(e.owner, e.revision, current, client) && client == s.client)
        s.motion.fired(GetTickCount64(), hand, e.sequence, e.epoch);
}

void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"npcdualaim163", L"enabled", 1, ini) == 1 && kja_run_generation_native::bind();
    trace = GetPrivateProfileIntW(L"npcdualaim163", L"trace", 0, ini) == 1;
    review = GetPrivateProfileIntW(L"npcdualaim163", L"baseline", 0, ini) == 1;
    if (!enabled) return;
    kja_npc_pose::hunter_prepare = prepare;
    kja_enemy::runtime.hunter_skinned = skinned;
    kja_enemy::runtime.dual_shot = shot;
    kja_enemy::runtime.dual_pose_owns = [](int i) {
        auto& rt = kja_enemy::runtime;
        if (!enabled || review || !live(rt, i)) return false;
        const auto& grant = rt.slot[i].grant;
        const auto& s = seats[i];
        const kja_calo::Key now{rt.out.host_epoch, grant.object_id, grant.generation, grant.owner_epoch};
        return s.key.same(now) && s.gear == grant.loadout_revision && s.body == rt.slot[i].gob &&
               (!s.bound || (s.clip[0].ready && s.clip[1].ready)) &&
               hunter::recent(s.request.qpc, kja::now(), kja::frequency(), hunter::requestMs);
    };
}
}
