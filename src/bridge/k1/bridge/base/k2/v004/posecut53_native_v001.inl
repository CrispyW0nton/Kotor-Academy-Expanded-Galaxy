// One-render pose override for native interludes after JKA action ownership. Use native locomotion for feet and native
// relaxed arm tracks for carry. The server action queue, combat flags, equipment and animation clock belong to the host
// throughout.
namespace posecut53 {
using kja_pose::field;
using kja_pose::PartTRS;
constexpr const char* joints[2][4] = {{"rbicep_g", "rbicepl_g", "rforearm_g", "rhand_g"},
                                      {"lbicep_g", "lbicepl_g", "lforearm_g", "lhand_g"}};
struct Rotation {
    float q[4];
};
struct Joint {
    uintptr_t part = 0, node = 0;
    Rotation saved{}, written{};
    bool touched = false;
};
struct Actor {
    uint32_t id = 0, area = 0, visit = 0, right = 0, left = 0;
    uint64_t seen = 0;
    uintptr_t creature = 0, gob = 0, model = 0, root = 0;
    const char* weapon = nullptr;
    const char* scene = nullptr;
    unsigned hands = 0;
    bool player = false, longgun = false, logged = false,
         drawn = true; // Drawn=false = the weapon is holstered on the body
    Joint joint[2][4]{};
};
Actor actors[3]{};
uint64_t last_log[3]{};
bool enabled = false, decoder_ok = false, use_lease = true; // use_lease = [kja] posecut53_use
uint32_t sampled_frame = ~0u;
// The 21:04 round logged no relax line. miss keeps the condition that stopped the last attempt; diag below prints it.
// holstered_too = [kja] posecut53_holstered, diag_on = [kja] posecut53_diag.
bool holstered_too = true, diag_on = true;
const char* miss_why = nullptr;
unsigned miss_anim = 0, miss_found = 0, diag_lines = 0;
uint64_t diag_at = 0;
bool miss(const char* w) {
    miss_why = w;
    return false;
}

bool valid_id(uint32_t id) {
    return id && id != KJA_ITEM_NONE;
}
bool available() {
    return enabled && decoder_ok && native_enabled && host.native_qualified && GetCurrentThreadId() == game_thread;
}
bool safe(const kja_script::Sample& s) {
    return !s.fault && !s.loading && !s.no_world && !s.movie;
}
bool live_owner() {
    return control.requested && control.combat_mode == KJA_COMBAT_ACTION && control.active && control.synced &&
           !control.script_hold && !control.resume_wait && output.player_owner == KJA_OWNER_JA &&
           !kja_script_blocked(&output);
}
const char* scene_kind(const kja_script::Sample& s) {
    if (s.stunt) return "stunt";
    if (s.cutscene) return "cutscene";
    if (s.server_dialogue) return "server_dialogue";
    if (s.client_dialogue) return "client_dialogue";
    if (s.approach) return "script_move";
    // The walk to a door, container or terminal under the bridge's own use lease is a hand-back to the game as well.
    // Not while a weapon action of the game runs.
    if (use_lease && output.player_owner == KJA_OWNER_K2 && (kja_int04_flow::held() || control.lease_now()) &&
        !kja_throw::yielding() && !holster13s1::native_weapon_action())
        return "use_lease";
    // An otherwise unmarked MoveToPoint may be a player-controlled action. Use the qualified restriction getter only
    // after actual native hand-back.
    const uint32_t id = polled_equipment.player_id;
    if (output.player_owner == KJA_OWNER_K2 && valid_id(id)) {
        const auto c = kja_enemy_native::creature(id);
        if (c && kja_enemy_native::queue_head(c) == 1 && holster13s1::restricted(id)) return "script_move";
    }
    return nullptr;
}
bool resuming() {
    return control.script_hold || control.resume_wait || (kja_get_script(&output).flags & KJA_SCRIPT_RESUMING);
}
bool hand_in_scene(const kja_script::Sample& s, const kja_loadout& gear, uint32_t area) {
    if (!available() || !safe(s) || !control.requested || control.combat_mode != KJA_COMBAT_ACTION) return false;
    __try {
        const auto now = GetTickCount64();
        for (const auto& a : actors)
            if (a.id == gear.player_id && a.area == area && a.visit == module_rt.epoch &&
                a.right == gear.right.object_id && a.left == gear.left.object_id && a.seen && a.drawn &&
                (a.scene || now - a.seen <= 500))
                return scene_kind(s) || (a.scene && resuming() && !live_owner());
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}
const char* weapon_name(const kja_loadout& gear) {
    const auto r = gear.right.weapon_class, l = gear.left.weapon_class;
    if (r == KJA_W_PISTOL && l == KJA_W_PISTOL) return "dual_pistol";
    switch (r ? r : l) {
        case KJA_W_PISTOL: return "pistol";
        case KJA_W_RIFLE: return "rifle";
        case KJA_W_REPEATER:
        case KJA_W_HEAVY: return "heavy";
        case KJA_W_SABER:
        case KJA_W_SHORT:
        case KJA_W_STAFF: return "saber";
        case KJA_W_MELEE:
        case KJA_W_MELEE_STAFF:
        case KJA_W_BATON_PENDING: return "melee";
        default: return nullptr;
    }
}
void observe(Actor& a, const kja_loadout& gear, uint32_t area, bool player_owned, uint64_t now, bool drawn = true) {
    if (a.scene || !kja_valid_loadout(&gear) || !valid_id(gear.player_id)) return;
    const char* cls = weapon_name(gear);
    const auto c = cls ? kja_enemy_native::creature(gear.player_id) : 0;
    if (!c || field<uint32_t>(c, 0x90) != area || kja_cb_native::hp(c) <= 0) return;
    const auto r = gear.right.weapon_class, l = gear.left.weapon_class;
    a = {};
    a.id = gear.player_id;
    a.area = area;
    a.visit = module_rt.epoch;
    a.creature = c;
    a.seen = now;
    a.right = gear.right.object_id;
    a.left = gear.left.object_id;
    a.weapon = cls;
    a.player = player_owned;
    a.hands = (r != KJA_W_NONE ? 1u : 0u) | (l != KJA_W_NONE ? 2u : 0u);
    a.longgun = r == KJA_W_RIFLE || r == KJA_W_HEAVY || r == KJA_W_REPEATER;
    if (a.longgun || r == KJA_W_STAFF || r == KJA_W_MELEE_STAFF) a.hands = 3;
    a.drawn = drawn;
    if (!drawn) a.longgun = false; // Holstered = empty hands, the plain walk arms
}
uintptr_t current_client(const Actor& a) {
    const auto c = kja_enemy_native::creature(a.id);
    if (!c || c != a.creature || field<uint32_t>(c, 0x90) != a.area || module_rt.epoch != a.visit) return 0;
    const auto cc = kja_enemy_native::client_creature(c);
    return cc && (field<uint32_t>(cc, 4) & 0x7fffffffu) == a.id ? cc : 0;
}
void restore_parts(Actor& a) {
    if (!a.gob) return;
    const auto cc = current_client(a);
    const auto gob = cc ? kja_enemy_native::gob_of(cc) : 0;
    if (gob == a.gob && field<uintptr_t>(gob, 0x84) == a.model && field<uintptr_t>(gob, 0x98) == a.root) {
        bool changed = false;
        for (auto& side : a.joint)
            for (auto& j : side)
                if (j.touched) {
                    const auto addr = j.part + 0x14;
                    Rotation cur{};
                    if (field<uintptr_t>(j.part, 4) == j.node && field<uintptr_t>(j.part, 0x40) == gob &&
                        kja_pose::copy_read(addr, &cur, sizeof cur) && !memcmp(&cur, &j.written, sizeof cur))
                        changed = kja_pose::copy_write(addr, &j.saved, sizeof j.saved) || changed;
                }
        if (changed) {
            const uint8_t dirty = 1;
            kja_pose::copy_write(gob + 0x13, &dirty, 1);
            update_dependents(gob);
        }
    }
    a.gob = a.model = a.root = 0;
    for (auto& side : a.joint)
        for (auto& j : side) j = {};
}
void end(Actor& a, bool world) {
    if (world) restore_parts(a);
    if (a.logged) log("POSECUT53 restore id=%08x", a.id);
    a = {};
}
void update(const kja_script::Sample& sample) {
    const bool world = safe(sample);
    if (!world || !host.player_valid || !control.requested || control.combat_mode != KJA_COMBAT_ACTION) {
        for (auto& a : actors)
            if (a.id) end(a, world);
        return;
    }
    const uint32_t area = input02_area();
    if (!valid_id(area)) return;
    const auto now = GetTickCount64();
    const auto why = scene_kind(sample);
    const bool live = live_owner();
    const auto& npc = kja_enemy::runtime;
    for (auto& a : actors)
        if (a.id) {
            const bool wrong = a.area != area || a.visit != module_rt.epoch ||
                               (a.player ? a.id != polled_equipment.player_id : !kja_companion_native::member(a.id));
            const bool retaken = a.player ? live : npc.owner.find_owning(a.id) >= 0;
            if (wrong || (a.scene && (retaken || (!why && !resuming()))) || (!a.scene && now - a.seen > 500)) {
                end(a, !wrong);
                continue;
            }
            if (why && !a.scene && !retaken && output.player_owner == KJA_OWNER_K2) a.scene = why;
        }
    // Sample drawn state before the native scene borrows the actor. FPCUT01 can publish its temporary sheath state
    // after the hand-back.
    if (why || !live || sampled_frame == frame) return;
    sampled_frame = frame;
    bool drawn = false;
    if (!holster13s1::action_drawn(drawn)) drawn = party01_valid && input02_drawn;
    // A holstered weapon is still equipped for the game, so the game's weapon walk raises an empty hand.
    if (drawn || holstered_too)
        observe(actors[0], polled_equipment, area, true, now, drawn);
    else if (!actors[0].scene)
        actors[0] = {};
    unsigned n = 1;
    if (npc.area == area && npc.peer_fresh) {
        for (const auto& a : holster13s1::actors) {
            const uint32_t id = a.state.actor;
#ifdef KJA_LEVELPICK_K1
            const bool companion_drawn = a.state.drawn;
#else
            const bool companion_drawn = a.state.sheath == kja_h13::Sheath::Drawn;
#endif
            if (n == 3 || id == polled_equipment.player_id || !a.state.initialized || !companion_drawn) continue;
            const int slot = npc.owner.find_owning(id);
            if (slot >= 0 && npc.slot[slot].active_echo && kja_companion::ally(npc.slot[slot].grant) &&
                kja_companion_native::member(id))
                observe(actors[n++], a.gear, area, false, now);
        }
    }
    for (; n < 3; ++n)
        if (!actors[n].scene) actors[n] = {};
}
void poll(const kja_script::Sample& s) {
    if (!available()) return;
    __try {
        update(s);
    } __except (EXCEPTION_EXECUTE_HANDLER) {} // refuse the current sample
}
void finish() {
    if (!available() || (!actors[0].gob && !actors[1].gob && !actors[2].gob)) return;
    const auto s = kja_script::read();
    __try {
        if (!safe(s)) {
            for (auto& a : actors)
                if (a.id) end(a, false);
            return;
        }
        for (auto& a : actors) restore_parts(a);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

// The animation tree is walked the proven way (dual_clip_v001.h). Children sit at +0x2c (table) / +0x30 (count); an
// animation node carries no name, it is matched by its short id (+2) to Part+0x28; the orientation track (controller
// 20: packed or four floats) is sampled here.
bool sample_track(uintptr_t node, float seconds, Rotation& out, bool& has_track) {
    has_track = false;
    const auto keys = field<uintptr_t>(node, 0x38), data = field<uintptr_t>(node, 0x44);
    const unsigned count = field<uint32_t>(node, 0x3c), size = field<uint32_t>(node, 0x48);
    if (count > 64 || (count && (!keys || !data)) || size > 262144) return miss("track_table");
    for (unsigned i = 0; i < count; ++i) {
        const auto key = keys + i * 16;
        if (field<uint32_t>(key, 0) != 20) continue; // orientation
        const unsigned kind = field<uint8_t>(key, 0xc) & 15u, width = kind == 4 ? 4u : 1u;
        const unsigned rows = field<uint16_t>(key, 6), times = field<uint16_t>(key, 8),
                       first = field<uint16_t>(key, 10);
        if (!rows || rows > 1024 || (kind != 2 && kind != 4) || times + rows > size || first + rows * width > size)
            return miss("track_bounds");
        unsigned upper = 0;
        for (; upper < rows; ++upper) {
            const float k = field<float>(data, 4 * (times + upper));
            if (!std::isfinite(k)) return miss("track_time");
            if (k >= seconds) break;
        }
        const unsigned left = upper ? upper - 1 : 0, right = std::min(upper, rows - 1);
        auto value = [&](unsigned row, float* q) {
            const unsigned index = first + width * row;
            if (width == 4) {
                float xyzw[4]{};
                if (!kja_pose::copy_read(data + 4 * index, xyzw, sizeof xyzw)) return false;
                for (unsigned c = 0; c < 4; ++c) q[c] = xyzw[(c + 3) % 4];
            } else {
                uint32_t packed = 0;
                if (!kja_pose::copy_read(data + 4 * index, &packed, sizeof packed)) return false;
                float x = float(packed & 2047u) / 1023.f - 1.f, y = float((packed >> 11) & 2047u) / 1023.f - 1.f,
                      z = float(packed >> 22) / 511.f - 1.f;
                const float squared = x * x + y * y + z * z;
                if (squared > 1.f) {
                    const float n = std::sqrt(squared);
                    x /= n;
                    y /= n;
                    z /= n;
                }
                q[0] = std::sqrt(std::max(0.f, 1.f - squared));
                q[1] = x;
                q[2] = y;
                q[3] = z;
            }
            double n2 = 0;
            for (unsigned c = 0; c < 4; ++c) n2 += double(q[c]) * q[c];
            return std::isfinite(n2) && std::abs(n2 - 1.) <= .1;
        };
        float a[4]{}, b[4]{};
        if (!value(left, a) || !value(right, b)) return miss("track_value");
        const float from = field<float>(data, 4 * (times + left)), to = field<float>(data, 4 * (times + right));
        if (right != left && !(to > from)) return miss("track_order");
        const double w = right == left ? 0. : std::clamp(double(seconds - from) / double(to - from), 0., 1.);
        double dot = 0.;
        for (unsigned c = 0; c < 4; ++c) dot += double(a[c]) * b[c];
        const double angle = std::acos(std::clamp(std::abs(dot), 0., 1.)), sine = std::sin(angle);
        const double wa = sine > 1.e-5 ? std::sin((1. - w) * angle) / sine : 1. - w;
        const double wb = (dot < 0. ? -1. : 1.) * (sine > 1.e-5 ? std::sin(w * angle) / sine : w);
        double norm = 0.;
        for (unsigned c = 0; c < 4; ++c) {
            out.q[c] = float(wa * a[c] + wb * b[c]);
            norm += double(out.q[c]) * out.q[c];
        }
        if (!(norm > .5 && norm < 1.5)) return miss("track_norm");
        for (float& q : out.q) q /= float(std::sqrt(norm));
        has_track = true;
        return true;
    }
    return true; // no orientation track on this node: the joint keeps its pose
}
bool collect_tracks(uintptr_t node, const int (&ids)[2][4], unsigned mask, float time, Rotation (&out)[2][4],
                    unsigned& found, unsigned& budget, unsigned depth) {
    if (!node || !budget || depth > 48) return miss(!node ? "track_null" : budget ? "track_depth" : "track_budget");
    --budget;
    const int id = field<int16_t>(node, 2);
    if (id >= 0)
        for (unsigned side = 0; side < 2; ++side)
            if (mask & (1u << side))
                for (unsigned j = 0; j < 4; ++j)
                    if (ids[side][j] == id) {
                        const unsigned bit = 1u << (side * 4 + j);
                        if (found & bit) return miss("track_twice");
                        bool has = false;
                        if (!sample_track(node, time, out[side][j], has)) return false;
                        if (has) found |= bit;
                    }
    const auto children = field<uintptr_t>(node, 0x2c);
    const unsigned count = field<uint32_t>(node, 0x30);
    if (count > 192 || (count && !children)) return miss("track_children");
    for (unsigned n = 0; n < count; ++n)
        if (!collect_tracks(field<uintptr_t>(children, n * 4), ids, mask, time, out, found, budget, depth + 1))
            return false;
    return true;
}
float phase(uintptr_t gob) {
    const auto count = field<uint32_t>(gob, 0xe0), list = field<uintptr_t>(gob, 0xdc);
    if (count > 512 || !list) return 0;
    for (uint32_t i = 0; i < count; ++i) {
        const auto run = field<uintptr_t>(list, i * 4);
        if (!run || (field<unsigned>(run, 8) & 0x28)) continue;
        const auto clip = field<uintptr_t>(run, 0);
        if (!clip) return 0;
        const float time = field<float>(run, 0x10), length = field<float>(clip, 0x50);
        return std::isfinite(time) && time >= 0 && std::isfinite(length) && length > 0
                   ? std::fmod(time, length) / length
                   : 0.f;
    }
    return 0;
}
bool armed_and_present(Actor& a) {
    kja_loadout gear{};
    return kja_cb_native::hp(a.creature) > 0 && kja_enemy_native::loadout(a.id, gear) &&
           gear.right.object_id == a.right && gear.left.object_id == a.left;
}
bool apply(Actor& a, uintptr_t cc, uintptr_t gob) {
    if (!gob || field<uintptr_t>(cc, 0x68) == 0) return miss("no_body");
    if (!armed_and_present(a)) return miss("loadout");
    const auto animbase = field<uintptr_t>(cc, 0x68);
    if (field<uint8_t>(animbase, 0xc6) != 1) return miss("not_humanoid"); // humanoid family only
    const auto id = field<uint16_t>(cc, 0x48);
    const bool moving = id == 0x2712 || id == 0x2713 || id == 0x2714;
    miss_anim = id;
    if (!moving && id != 0x2710 && id != 0x2711) return miss("anim_id");
    const char* carry = moving ? "walk" : "pause1";
    if (a.longgun) carry = id == 0x2714 ? "runrf" : "walkrf";
    const auto clip = kja_blaster02_native::exact_clip(gob, carry);
    if (!clip) return miss("no_clip");
    const float length = field<float>(clip, 0x50);
    if (!std::isfinite(length) || length <= 0 || length > 60.f) return miss("clip_length");
    const auto root = field<uintptr_t>(gob, 0x98), model = field<uintptr_t>(gob, 0x84);
    if (!root || !model) return miss("no_root");
    if (a.gob && (a.gob != gob || a.root != root || a.model != model)) restore_parts(a);
    const unsigned required = ((a.hands & 1) ? 0xdu : 0u) | ((a.hands & 2) ? 0xd0u : 0u);
    Rotation sampled[2][4]{};
    unsigned found = 0, budget = 768;
    const float time = moving || !a.longgun ? phase(gob) * length : 0.f;
    miss_why = nullptr;
    // The animation's nodes are matched by id to Part+0x28, so the parts are looked up first.
    int ids[2][4];
    for (unsigned s = 0; s < 2; ++s)
        for (unsigned j = 0; j < 4; ++j) {
            ids[s][j] = -1;
            if (!(a.hands & (1u << s))) continue;
            const auto part = find_part(root, joints[s][j], 0);
            const int id = part && field<uintptr_t>(part, 0x40) == gob ? field<int32_t>(part, 0x28) : -1;
            if (id >= 0 && id <= 32767) ids[s][j] = id;
        }
    const bool walked =
        required && collect_tracks(field<uintptr_t>(clip, 0x28), ids, a.hands, time, sampled, found, budget, 0);
    miss_found = found | (budget ? 0u : 0x100u);
    if (!walked) {
        if (!miss_why) miss_why = "track_walk";
        return false;
    }
    if ((found & required) != required) return miss("track_missing");
    Joint next[2][4]{};
    for (unsigned s = 0; s < 2; ++s)
        for (unsigned j = 0; j < 4; ++j)
            if (found & (1u << (s * 4 + j))) {
                auto& n = next[s][j];
                n.part = find_part(root, joints[s][j], 0);
                PartTRS cur{};
                if (!n.part || field<uintptr_t>(n.part, 0x40) != gob ||
                    !kja_pose::copy_read(n.part + 8, &cur, sizeof cur) || !kja_pose::unit_trs(cur) ||
                    !kja_pose::writable(n.part + 0x14, sizeof(Rotation)))
                    return miss("part");
                n.node = field<uintptr_t>(n.part, 4);
                if (!n.node) return miss("node");
                memcpy(n.saved.q, cur.q, sizeof cur.q);
                const auto& previous = a.joint[s][j];
                if (previous.touched && previous.part == n.part && previous.node == n.node &&
                    !memcmp(&n.saved, &previous.written, sizeof n.saved))
                    n.saved = previous.saved;
                n.written = sampled[s][j];
            }
    a.gob = gob;
    a.root = root;
    a.model = model;
    for (unsigned s = 0; s < 2; ++s)
        for (unsigned j = 0; j < 4; ++j) {
            auto& n = next[s][j];
            if (!n.part) continue;
            if (!kja_pose::copy_write(n.part + 0x14, &n.written, sizeof n.written)) {
                restore_parts(a);
                return miss("write");
            }
            n.touched = true;
            a.joint[s][j] = n;
        }
    const uint8_t dirty = 1;
    kja_pose::copy_write(gob + 0x13, &dirty, 1);
    update_dependents(gob);
    miss_why = nullptr;
    return true;
}
void draw(uintptr_t skin_gob) {
    if (!available() || live_owner() ||
        (skin_gob && skin_gob != actors[0].gob && skin_gob != actors[1].gob && skin_gob != actors[2].gob))
        return;
    if (!skin_gob && !actors[0].id && !actors[1].id && !actors[2].id) return;
    const auto s = kja_script::read();
    poll(s);
    if (!skin_gob) miss_why = nullptr; // This pass's own reason
    __try {
        if (!safe(s) || !scene_kind(s) || output.player_owner != KJA_OWNER_K2 || live_owner()) return;
        const auto now = GetTickCount64();
        for (unsigned i = 0; i < 3; ++i) {
            auto& a = actors[i];
            if (!a.scene || (!a.player && kja_enemy::runtime.owner.find_owning(a.id) >= 0)) continue;
            if (skin_gob && skin_gob != a.gob) continue;
            const auto cc = current_client(a);
            const auto gob = cc ? kja_enemy_native::gob_of(cc) : 0;
            if (!gob || (skin_gob && gob != skin_gob)) {
                if (!gob && !i && !skin_gob) miss(cc ? "no_gob" : "no_client");
                continue;
            }
            // Remove any earlier write on this draw if a native action has replaced the cycle, for example an authored
            // dialogue gesture.
            if (!apply(a, cc, gob)) {
                restore_parts(a);
                continue;
            }
            if (!a.logged && (!last_log[i] || now - last_log[i] >= 250)) {
                last_log[i] = now;
                a.logged = true;
                log("POSECUT53 relax id=%08x reason=%s weapon=%s held=%d v004 joints=%03x", a.id, a.scene, a.weapon,
                    int(a.drawn), miss_found);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
// Names what stopped the relax in the scene that runs now. Read only, one line a second, 120 a session.
void run_names(uintptr_t gob, char* out, size_t cap) {
    out[0] = 0;
    if (!gob) return;
    const auto count = field<uint32_t>(gob, 0xe0), list = field<uintptr_t>(gob, 0xdc);
    if (count > 512 || !list) return;
    size_t used = 0;
    for (uint32_t i = 0; i < count && i < 4; ++i) {
        const auto run = field<uintptr_t>(list, i * 4);
        const auto clip = run ? field<uintptr_t>(run, 0) : 0;
        char name[17]{};
        if (!clip || !kja_pose::copy_read(clip + 8, name, 16)) continue;
        const int n = _snprintf_s(out + used, cap - used, _TRUNCATE, "%s%s/%x", used ? "," : "", name,
                                  field<unsigned>(run, 8) & 0xffu);
        if (n < 0) break;
        used += size_t(n);
    }
}
void diag() {
    if (!diag_on || diag_lines >= 120 || GetCurrentThreadId() != game_thread) return;
    const auto now = GetTickCount64();
    if (diag_at && now - diag_at < 1000) return;
    const auto s = kja_script::read();
    __try {
        if (!safe(s) || !host.player_valid || !control.requested || control.combat_mode != KJA_COMBAT_ACTION) return;
        const char* why = scene_kind(s);
        const auto& a = actors[0];
        if (!why || a.logged || !weapon_name(polled_equipment)) return;
        bool drawn = false;
        const bool known = holster13s1::action_drawn(drawn);
        const char* gate = !enabled                                    ? "off"
                           : !decoder_ok                               ? "decoder"
                           : !native_enabled || !host.native_qualified ? "native_off"
                           : output.player_owner != KJA_OWNER_K2       ? "owner_ja"
                           : live_owner()                              ? "live"
                           : !a.id                                     ? "not_observed"
                           : !a.scene                                  ? "not_marked"
                           : miss_why                                  ? miss_why
                                                                       : "applied";
        const auto c = kja_enemy_native::creature(polled_equipment.player_id);
        const auto cc = c ? kja_enemy_native::client_creature(c) : 0;
        const auto gob = cc ? kja_enemy_native::gob_of(cc) : 0;
        char runs[96];
        run_names(gob, runs, sizeof runs);
        diag_at = now;
        ++diag_lines;
        log("POSECUT53 skip scene=%s gate=%s actor=%08x marked=%s held=%d/%d known=%d seen_ms=%u anim=%04x last_anim=%04x found=%03x runs=%s",
            why, gate, a.id, a.scene ? a.scene : "-", int(a.id && a.drawn), int(drawn), int(known),
            unsigned(a.seen ? now - a.seen : 0), unsigned(cc ? field<uint16_t>(cc, 0x48) : 0), miss_anim, miss_found,
            runs);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"posecut53", 1, ini) != 0;
    use_lease = GetPrivateProfileIntW(L"kja", L"posecut53_use", 1, ini) != 0;
    holstered_too = GetPrivateProfileIntW(L"kja", L"posecut53_holstered", 1, ini) != 0;
    diag_on = GetPrivateProfileIntW(L"kja", L"posecut53_diag", 1, ini) != 0;
    constexpr uint8_t sig[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x24};
    decoder_ok = enabled && kja_intfix03::bytes(0x4de880, sig, sizeof sig);
}
} // namespace posecut53

void posecut53_skin(uintptr_t gob) {
    posecut53::draw(gob);
}
