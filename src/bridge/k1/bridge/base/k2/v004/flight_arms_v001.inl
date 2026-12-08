// Inside kja_calo_host. The incumbent native run supplies the approved legs and clock. The inherited fit supplies only
// its explicitly authored locals.
namespace jetsuper163 {
struct Profile {
    const char* body;
    uint32_t base, variation;
    unsigned weaponClass;
    const char* clips[5];
};
#include "flight_arms_rows_v001.inl"

constexpr const char* joints[2][6] = {
    {"rcollar_dum", "rcollar_g", "rbicep_g", "rbicepl_g", "rforearm_g", "rhand_g"},
    {"lcollar_dum", "lcollar_g", "lbicep_g", "lbicepl_g", "lforearm_g", "lhand_g"},
};

struct Item {
    uint32_t id = 0, base = 0, variation = 0;
};

bool equipped(uintptr_t creature, const kja_npc_grant& grant, Item& out) {
    if (!creature || !grant.right.object_id || grant.right.object_id == KJA_ITEM_NONE ||
        grant.left.weapon_class != KJA_W_NONE)
        return false;
    __try {
        using kja_item_native::field;
        const auto inv = field<uintptr_t>(creature, 0x1150);
        if (!inv || kja_int04::api.item_in_slot(inv, 0x20)) return false;
        const auto item = kja_int04::api.item_in_slot(inv, 0x10);
        const auto server = kja_item_native::server();
        if (!item || !server || kja_item_native::resolve(server, grant.right.object_id, true) != item) return false;
        const Item live{field<uint32_t>(item, 0x14), field<uint32_t>(item, 0xc), field<uint8_t>(item, 0x2a4)};
        if (live.id != grant.right.object_id || live.base != grant.right.base_item) return false;
        out = live;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

const Profile* select(uintptr_t creature, uintptr_t gob, const kja_npc_grant& grant, Item& item) {
    if (grant.right.weapon_class != KJA_W_RIFLE && grant.right.weapon_class != KJA_W_REPEATER &&
        grant.right.weapon_class != KJA_W_MELEE)
        return nullptr;
    char body[33]{};
    if (!hn::model_name(gob, body)) return nullptr;
    // Avoid native inventory queries on bodies and item families we cannot fit.
    for (const auto& row : profiles) {
        if (grant.right.weapon_class != row.weaponClass || grant.right.base_item != row.base ||
            _stricmp(body, row.body))
            continue;
        if (!item.id && !equipped(creature, grant, item)) return nullptr;
        if (item.base == row.base && item.variation == row.variation) return &row;
    }
    return nullptr;
}

const char* clip(const Profile& profile, unsigned stage) {
    switch (stage) {
        case hunter::Takeoff: return profile.clips[0];
        case hunter::Hover: return profile.clips[1];
        case hunter::StrafeLeft: return profile.clips[2];
        case hunter::StrafeRight: return profile.clips[3];
        case hunter::Landing: return profile.clips[4];
        default: return nullptr;
    }
}

bool liveActor(uintptr_t creature, uint32_t scene, int& hp) {
    if (!creature) return false;
    __try {
        if (kja_item_native::field<uint32_t>(creature, 0x90) != scene) return false;
        hp = kja_cb_native::hp(creature);
        return hp > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool fitPose(hp::Cache& cache, hp::PartTRS* next, uintptr_t gob, const char* name, uint64_t elapsed,
             unsigned occupied) {
    if (!name) return false;
    __try {
        const auto clip = kja_blaster02_native::exact_clip(gob, name);
        if (!clip) return false;
        const float length = hp::field<float>(clip, 0x50);
        if (!(length > .01f && length < 60.f)) return false;
        const auto& map = *cache.map;
        int ids[hp::max_nodes], index[2][6];
        std::fill_n(ids, hp::max_nodes, -1);
        for (unsigned hand = 0; hand < 2; ++hand)
            for (unsigned k = 0; k < 6; ++k) {
                const int j = hunterJoint(map, joints[hand][k]);
                if (j < 0) return false;
                index[hand][k] = j;
                ids[j] = hp::field<int32_t>(cache.h[j].part, 0x28);
                if (ids[j] < 0 || ids[j] > 32767) return false;
            }
        kja_npcdual::Clip source{};
        unsigned budget = 768;
        if (!kja_npcdual::visit(hp::field<uintptr_t>(clip, 0x28), ids, map.count, source, 0, budget)) return false;
        const float t = std::min(float(elapsed) * .001f, length);
        hp::PartTRS sampled[2][6]{};
        for (unsigned hand = 0; hand < 2; ++hand)
            for (unsigned k = 0; k < 6; ++k) {
                const int j = index[hand][k];
                auto& part = sampled[hand][k];
                part = next[j];
                // Keep the receiver's native joint offsets. The authored channels are orientation only. Weapon attachment
                // nodes stay in next.
                const auto& native = cache.h[j].saved;
                if (!hp::unit_trs(part) || !hp::unit_trs(native) || !source.track[j].rows ||
                    !kja_npcdual::sample(source.track[j], t, part))
                    return false;
                std::memcpy(part.p, native.p, sizeof(part.p));
                // Match the cache's quaternion hemisphere.
                double dot = 0.;
                for (unsigned c = 0; c < 4; ++c) dot += double(part.q[c]) * next[j].q[c];
                if (dot < 0.)
                    for (float& q : part.q) q = -q;
            }
        for (unsigned hand = 0; hand < 2; ++hand)
            if (!(occupied & (1u << hand)))
                for (unsigned k = 0; k < 6; ++k) next[index[hand][k]] = sampled[hand][k];
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool rigidAim(const hp::Map& map, hp::T* local, hp::T* global, const hp::T& fit, hp::V target,
              const hunter::Chain& right) {
    const int root[2] = {hunterJoint(map, joints[0][0]), hunterJoint(map, joints[1][0])};
    const int leftHook = hunterJoint(map, "lhand");
    if (root[0] < 0 || root[1] < 0 || leftHook < 0 || !hunter::descendant(map, right.hook, root[0]) ||
        !hunter::descendant(map, leftHook, root[1]) || hunter::descendant(map, root[1], root[0]) ||
        hunter::descendant(map, root[0], root[1]))
        return false;
    const auto pivot = (global[root[0]].p + global[root[1]].p) * .5;
    const auto bore = hunter::barrel_at(global, right, fit);
    auto rotation = hunter::swing(hp::rotate(bore, hunter::bore), target - bore.p, 35.);
    // Both arms turn about one pivot, so the support hand stays in the same frame relative to the equipped rifle. The
    // chest and pack stay fixed.
    rotation.p = pivot - hp::rotate(rotation, pivot);
    for (int j : root) {
        const int parent = map.entries[j].parent;
        const auto moved = hp::mul(rotation, global[j]);
        local[j] = parent < 0 ? moved : hp::mul(hp::inverse(global[parent]), moved);
    }
    return true;
}

bool rifleAim(const hp::Map& map, hp::PartTRS* next, const hp::T& fit, hp::V target, unsigned occupied) {
    if ((occupied & hunter::Right) || !hp::finite(target)) return false;
    hunter::Chain right{};
    right.hook = hunterJoint(map, "rhand");
    if (right.hook < 0) return false;
    for (unsigned k = 0; k < 4; ++k) right.joints[k] = hunterJoint(map, joints[0][k < 2 ? k + 1 : k + 2]);
    hp::T local[hp::max_nodes]{}, global[hp::max_nodes]{};
    for (int j = 0; j < map.count; ++j) {
        if (!hp::unit_trs(next[j]) || std::abs(next[j].scale - 1.f) > .001f) return false;
        local[j] = hp::from_native(next[j]);
    }
    if (!hunter::transforms(map, local, global)) return false;
    const bool solo = (occupied & hunter::Left) != 0;
    if (solo ? !hunter::solve_arm(map, local, global, right, fit, target)
             : !rigidAim(map, local, global, fit, target, right))
        return false;
    const auto commit = [&](int j) {
        auto part = hp::native(local[j], &next[j]);
        part.scale = next[j].scale;
        next[j] = part;
    };
    if (solo)
        for (int j : right.joints) commit(j);
    else
        for (const auto& side : joints) commit(hunterJoint(map, side[0]));
    return true;
}
}
