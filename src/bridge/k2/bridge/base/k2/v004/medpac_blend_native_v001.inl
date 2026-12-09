// Samples the retail row 37 clip into the host's JA-owned pose solve. The pose transaction owns the only body write and
// its normal restore.
#include "medpac_blend_core_v001.h"

namespace quickitem355 {
namespace hp = kja_pose;
namespace tracks = kja_npcdual;

struct Cue {
    uint32_t actor = KJA_ITEM_NONE, area = KJA_ITEM_NONE, epoch = 0;
    uint32_t frame = 0;
};

struct Rig {
    uintptr_t gob = 0, model = 0, animation_model = 0, root = 0;
    uint32_t generation = 0;
    int left = -1;
    tracks::Clip clip{};
};
Cue cue;
Rig rig;
kja_medpac_blend::Clock clock;
uint64_t pose_ms = 0;
bool reported = false;

void reset() {
    clock = {};
    cue = {};
    rig = {};
    pose_ms = 0;
    reported = false;
}

void update(const kja_ja_block* peer, bool blocked) {
    if (!clock.started) return;
    const uint64_t now = GetTickCount64();
    if (!quickitem355_context() || !peer || (peer->flags & (KJA_JA_DEAD | KJA_JA_FOLLOWING | KJA_JA_PAUSED)) ||
        cue.actor != polled_equipment.player_id || cue.area != kja_item_runtime::area || cue.epoch != handoff.epoch) {
        reset();
        return;
    }
    if (blocked || (peer->flags & (KJA_JA_WALL_MOVE | KJA_JA_ACROBATIC))) {
        if (!clock.interrupted && clock.sample(now).gain > 0.f && kja_item_runtime::quick_live_trace)
            log("MEDPACBLEND355 fade reason=combat actor=%08x", cue.actor);
        clock.interrupt(now);
    }
    if (clock.sample(now).gain <= 0.f) {
        reset();
        return;
    }
    cue.frame = frame;
    pose_ms = now; // The cull and skin passes sample the same cursor.
}

bool bind(hp::Cache& cache) {
    const auto animation = kja_blaster02_native::exact_clip(cache.gob, "inject");
    if (!animation) return false;
    rig.clip = tracks::bind(cache, animation);
    if (!rig.clip.ready || std::fabs(rig.clip.length * 1000.f - float(kja_medpac_blend::clip_ms)) > 5.f) return false;
    rig.gob = cache.gob;
    rig.root = cache.root;
    rig.model = cache.model;
    rig.animation_model = hp::field<uintptr_t>(cache.gob, 0x90);
    rig.generation = cache.generation;
    for (int i = 0; i < cache.map->count; ++i)
        if (!_stricmp(cache.map->entries[i].name, "lhand_g")) rig.left = i;
    return true;
}

// Preserve the base pose's hand-to-hook offset when a hook is mapped independently of the articulated hand.
void carry_hook(const hp::Cache& cache, const hp::PartTRS* base, hp::PartTRS* posed, int hand, int hook) {
    if (hand < 0 || hook < 0) return;
    bool hand_ok = true, hook_ok = true, posed_ok = true, parent_ok = true;
    const auto original_hand = cache.chain(base, hand, nullptr, hand_ok);
    const auto original_hook = cache.chain(base, hook, nullptr, hook_ok);
    const auto new_hand = cache.chain(posed, hand, nullptr, posed_ok);
    const int parent = cache.map->entries[hook].parent;
    const auto parent_world = parent < 0 ? hp::T{} : cache.chain(posed, parent, nullptr, parent_ok);
    if (!hand_ok || !hook_ok || !posed_ok || !parent_ok) return;
    const auto target = hp::mul(new_hand, hp::mul(hp::inverse(original_hand), original_hook));
    const auto local = parent < 0 ? target : hp::mul(hp::inverse(parent_world), target);
    const auto next = hp::native(local, &base[hook]);
    if (hp::unit_trs(next)) posed[hook] = next;
}

bool compose(hp::Cache& cache, hp::PartTRS* next, const kja_medpac_blend::Blend& blend) {
    if (!cache.identity()) return false;
    if (!rig.gob && !bind(cache)) return false;
    if (rig.gob != cache.gob || rig.root != cache.root || rig.model != cache.model ||
        rig.generation != cache.generation || rig.animation_model != hp::field<uintptr_t>(cache.gob, 0x90))
        return false;

    hp::PartTRS posed[hp::max_nodes];
    std::copy_n(next, cache.map->count, posed);
    for (int i = 0; i < cache.map->count; ++i) {
        if (cache.arm_group[i] != 1 && cache.arm_group[i] != 2) continue;
        const auto& track = rig.clip.track[i];
        if (!track.rows) continue;
        auto current = next[i], prior = next[i];
        if (!tracks::sample(track, blend.current.seconds, current) ||
            (blend.prior.weight > 0.f && !tracks::sample(track, blend.prior.seconds, prior)))
            return false;
        const auto old_pose = hp::mix(next[i], prior, blend.prior.weight);
        const auto new_pose = hp::mix(next[i], current, blend.current.weight);
        const auto crossfade = hp::mix(old_pose, new_pose, blend.transition);
        const auto arm = hp::mix(next[i], crossfade, blend.gain);
        std::memcpy(posed[i].q, arm.q, sizeof arm.q);
    }
    carry_hook(cache, next, posed, cache.rhand, cache.saber_hook);
    carry_hook(cache, next, posed, cache.rhand, cache.deflect_hook);
    carry_hook(cache, next, posed, rig.left, cache.lhand_hook);
    std::copy_n(posed, cache.map->count, next);
    return true;
}

void layer(hp::Cache& cache, hp::PartTRS* next, void* context) {
    const auto render_frame = *static_cast<const uint32_t*>(context);
    const auto blend = clock.sample(pose_ms);
    if ((blend.current.weight > 0.f || blend.prior.weight > 0.f) && blend.gain > 0.f && pose_ms &&
        cue.frame == render_frame && cue.epoch == handoff.epoch && cue.actor == polled_equipment.player_id &&
        cue.area == kja_item_runtime::area && control.active && output.player_owner == KJA_OWNER_JA &&
        pose_stream.blend >= .999f) {
        __try {
            if (!compose(cache, next, blend)) {
                if (kja_item_runtime::quick_live_trace)
                    log("MEDPACBLEND355 refused actor=%08x reason=clip_or_rig model=%.32s", cue.actor, cache.name);
                reset();
            } else if (!reported) {
                reported = true;
                if (kja_item_runtime::quick_live_trace)
                    log("MEDPACBLEND355 inject actor=%08x area=%08x generation=%u model=%.32s row=37 seconds=1.500 owner=ja",
                        cue.actor, cue.area, cache.generation, cache.name);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            reset();
        }
    }
    kja_calo_host::playerWristLayer(cache, next, context);
}
}

void quickitem355_present(const kja_item_native::Use& use) {
    using namespace quickitem355;
    if (cue.actor != use.actor || cue.area != use.area || cue.epoch != handoff.epoch) reset();
    cue.actor = use.actor;
    cue.area = use.area;
    cue.epoch = handoff.epoch;
    if (quickitem355::clock.start(GetTickCount64())) reported = false;
}

void quickitem355_cancel() {
    if (quickitem355::clock.started) quickitem355::reset();
}

void quickitem355_tick(const kja_ja_block* peer, bool blocked) {
    if (GetCurrentThreadId() == game_thread) quickitem355::update(peer, blocked);
}
