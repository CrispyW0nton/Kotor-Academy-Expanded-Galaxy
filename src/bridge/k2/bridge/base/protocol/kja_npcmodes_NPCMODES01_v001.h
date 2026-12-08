#ifndef KJA_NPCMODES01_SHARED_V001_H
#define KJA_NPCMODES01_SHARED_V001_H
#include "kja_npc_ENEMY01_v002.h"
#include "kja_heat_HEAT01_v001.h"
#include "kja_ranged_wire_RANGEDAI02_v001.h"
#include <algorithm>
#include <windows.h>

// Additive mapping. Existing movement, equipment, NPC and combat ABIs are unchanged.
namespace kja_npcmodes {
enum Mode { Disabled = -1, Normal = 0, Rapid = 1, Sniper = 2, Power = 3 };
constexpr unsigned All = (1u << Rapid) | (1u << Sniper) | (1u << Power);
// key, default, inclusive lower bound, inclusive upper bound; all values are integers.
#define KJA_NPCMODES_KEYS(X)                                                                                           \
    X(enabled, 1, 0, 1)                                                                                                \
    X(rapid_min_cm, 400, 100, 3000) X(rapid_max_cm, 1600, 200, 4000) X(sniper_min_cm, 1600, 500, 4000)                 \
        X(stationary_cmps, 40, 0, 200) X(stationary_ms, 600, 500, 3000) X(tell_ms, 700, 500, 3000)                     \
            X(power_step_ms, 200, 100, 1000) X(power_levels, 5, 1, 5) X(normal_ms, 500, 100, 3000)                     \
                X(rapid_pct, 40, 10, 100) X(sniper_pct, 165, 100, 400) X(power_pct, 155, 100, 400)                     \
                    X(burst_shots, 4, 2, 12) X(burst_gap_ms, 800, 200, 3000) X(heat_per_shot, 14, 1, 100)              \
                        X(heat_cool_per_s, 16, 1, 100) X(heat_vent_at, 70, 20, 100) X(vent_ms, 1600, 500, 6000)        \
                            X(grenades, 1, 0, 1) X(grenade_min_cm, 700, 650, 3000) X(grenade_max_cm, 1800, 700, 4000)  \
                                X(blast_cm, 600, 600, 1200) X(grenade_cooldown_ms, 12000, 4000, 60000)                 \
                                    X(grenade_flight_ms, 1200, 1000, 2500) X(grenade_timeout_ms, 8000, 4000, 20000)    \
                                        X(cue_vfx, 2067, 1, 65535) X(vent_vfx, 2067, 1, 65535)
struct Config {
#define KJA_NM_FIELD(k, d, lo, hi) uint32_t k = d;
    KJA_NPCMODES_KEYS(KJA_NM_FIELD)
#undef KJA_NM_FIELD
};
inline bool key(const char* name) {
#define KJA_NM_KNOWN(k, d, lo, hi)                                                                                     \
    if (!std::strcmp(name, #k)) return true;
    KJA_NPCMODES_KEYS(KJA_NM_KNOWN)
#undef KJA_NM_KNOWN
    return false;
}
template <class Read> inline Config config(Read read) {
    Config c;
#define KJA_NM_BOUND(k, d, lo, hi)                                                                                     \
    {                                                                                                                  \
        const int64_t v = read(#k, d);                                                                                 \
        c.k = uint32_t(v < lo ? lo : v > hi ? hi : v);                                                                 \
    }
    KJA_NPCMODES_KEYS(KJA_NM_BOUND)
#undef KJA_NM_BOUND
    if (c.rapid_max_cm < c.rapid_min_cm) c.rapid_max_cm = c.rapid_min_cm;
    if (c.grenade_max_cm < c.grenade_min_cm) c.grenade_max_cm = c.grenade_min_cm;
    return c;
}
inline uint32_t vfx_tag(unsigned mode, unsigned charge = 0) {
    return 0xe2020000u | mode | (charge << 4);
}
inline bool vfx_valid(uint32_t tag) {
    return (tag & 0xffffff00u) == 0xe2020000u && (tag & 15u) <= Power && ((tag >> 4) & 15u) <= 5;
}
inline bool red(unsigned) {
    return false;
}
inline bool grenade_red() {
    return false;
}
inline bool grenade_spell(unsigned spell) {
    return (spell >= 87 && spell <= 95) || spell == 186 || spell == 187;
}
inline unsigned feat_mask(const uint16_t* feats, int n) {
    unsigned mask = 0;
    for (int i = 0; i < n; ++i) switch (feats[i]) {
            case 30:
            case 92:
            case 26: mask |= 1u << Rapid; break;
            case 31:
            case 20:
            case 77: mask |= 1u << Sniper; break;
            case 29:
            case 18:
            case 82: mask |= 1u << Power; break;
        }
    return mask;
}
inline unsigned role_mask(unsigned weapon, unsigned cls, bool droid) {
    if (weapon == KJA_W_SNIPER) return 1u << Sniper;
    if (!(weapon >= KJA_W_PISTOL && weapon <= KJA_W_HEAVY)) return 0;
    if (droid || weapon == KJA_W_HEAVY || weapon == KJA_W_REPEATER) return (1u << Rapid) | (1u << Power);
    if (cls == 1) return (1u << Rapid) | (1u << Sniper); // scout
    if (cls == 2) return (1u << Sniper) | (1u << Power); // scoundrel
    return (1u << Rapid) | (1u << Power);                // soldier/default gunner
}
inline int select(const Config& c, unsigned mask, unsigned weapon, unsigned cm, bool los, bool stationary) {
    if (!los || !(weapon >= KJA_W_PISTOL && weapon <= KJA_W_HEAVY)) return Disabled;
    if (cm >= c.sniper_min_cm && (mask & (1u << Sniper))) return Sniper;
    if (stationary && (mask & (1u << Power))) return Power;
    if (cm >= c.rapid_min_cm && cm <= c.rapid_max_cm && (mask & (1u << Rapid))) return Rapid;
    return Normal;
}
inline unsigned shot_family(unsigned mode, unsigned charge) {
    return mode == Power && charge < 3 ? Normal : mode;
}
inline unsigned cadence(const Config& c, unsigned mode) {
    const unsigned pct = mode == Rapid    ? c.rapid_pct
                         : mode == Sniper ? c.sniper_pct
                         : mode == Power  ? c.power_pct
                                          : 100;
    return std::max(90u, (c.normal_ms * pct + 50u) / 100u);
}
struct Input {
    uint64_t now = 0;
    unsigned target = 0, mask = 0, weapon = 0, distance_cm = 0;
    bool los = false, stationary = false, trigger = false, blocked = false, cue_ack = true;
};
struct Decision {
    bool fire = false, telling = false, changed = false, venting = false;
};
struct ModeState {
    kja_heat::NpcGun gun{};
    unsigned mode = Normal, charge = 0, target = 0, cue_seq = 0;
    uint64_t at = 0, next = 0, stationary_since = 0, tell_at = 0, ack_at = 0;
    bool pending = false, armed = false;
    kja_heat::Tune tune(const Config& c) const {
        kja_heat::Tune t;
        t.hps = float(c.heat_per_shot);
        t.cool_per_s = float(c.heat_cool_per_s);
        return t;
    }
    kja_heat::NpcTune npc(const Config& c) const {
        kja_heat::NpcTune n;
        n.vent_at = float(c.heat_vent_at);
        n.vent_ms = float(c.vent_ms);
        return n;
    }
    bool ready() const { return kja_heat::npc_ready(gun); }
    void advance(const Config& c, float dt) { kja_heat::npc_step(gun, tune(c), npc(c), dt); }
    Decision update(const Config& c, const Input& i) {
        Decision d{};
        armed = false;
        if (at && i.now >= at) advance(c, float(i.now - at));
        at = i.now;
        if (target != i.target) {
            target = i.target;
            pending = false;
            ack_at = 0;
            stationary_since = i.now;
        }
        if (!i.stationary) stationary_since = i.now;
        const int chosen = select(c, i.mask, i.weapon, i.distance_cm, i.los,
                                  i.stationary && i.now >= stationary_since + c.stationary_ms);
        if (i.blocked || chosen == Disabled || !ready()) {
            pending = false;
            ack_at = 0;
            d.venting = !ready();
            return d;
        }
        if (unsigned(chosen) != mode) {
            mode = unsigned(chosen);
            pending = false;
            ack_at = 0;
            d.changed = true;
        }
        if (i.now < next) return d;
        if (!i.trigger && !pending) return d;
        if (mode == Sniper || mode == Power) {
            if (!pending) {
                pending = true;
                tell_at = i.now;
                ack_at = 0;
                if (++cue_seq == 0) ++cue_seq;
            }
            if (i.cue_ack && !ack_at) ack_at = i.now;
            charge = mode == Power ? c.power_levels : 0;
            const uint64_t duration = mode == Power ? std::max(c.tell_ms, c.power_step_ms * charge) : c.tell_ms;
            if (!ack_at || i.now < ack_at + duration) {
                d.telling = true;
                return d;
            }
        } else
            charge = 0;
        armed = d.fire = true;
        return d;
    }
    int shot(const Config& c, uint64_t now) {
        if (!armed || !ready()) return -1;
        armed = false;
        pending = false;
        ack_at = 0;
        const unsigned physical = shot_family(mode, charge);
        auto t = tune(c);
        t.hps *= physical == Power ? 1.f + .5f * charge : physical == Sniper ? 1.3f : 1.f;
        const int ev = kja_heat::npc_fire(gun, t, npc(c));
        next = now + cadence(c, physical);
        if (mode == Rapid && ++gun.burst >= c.burst_shots) {
            gun.burst = 0;
            next = std::max(next, now + c.burst_gap_ms);
        }
        return ev;
    }
};
struct GrenadeGate {
    bool enabled, inventory, los, arc, friends, active, cue;
    unsigned distance_cm, min_cm, max_cm, blast_cm, self_cm;
    uint64_t now, cooldown_until;
    bool squad_busy;
};
inline bool grenade_allowed(const GrenadeGate& g) {
    return g.enabled && g.inventory && g.los && g.arc && g.friends && g.active && g.cue && g.distance_cm >= g.min_cm &&
           g.distance_cm <= g.max_cm && g.self_cm > g.blast_cm && g.now >= g.cooldown_until && !g.squad_busy;
}
struct Commit {
    unsigned token = 0, item = 0, consumed = 0;
    bool spent = false;
    bool prepare(unsigned t, unsigned it) {
        if (!t || !it) return false;
        token = t;
        item = it;
        spent = false;
        return true;
    }
    bool consume(unsigned t) {
        if (t != token || spent) return false;
        spent = true;
        ++consumed;
        return true;
    }
};
enum Phase : unsigned { G_IDLE = 0, G_TELL = 1, G_READY = 2, G_THROWN = 3, G_DONE = 4, G_REJECTED = 5 };
enum Cue : unsigned { C_NONE = 0, C_SNIPER = 1, C_POWER = 2, C_GRENADE = 3, C_VENT = 4 };
struct Actor {
    unsigned id = 0, epoch = 0, token = 0, item = KJA_ITEM_NONE, property = 0, spell = 0, target = KJA_ITEM_NONE,
             commit = 0, cue_ack = 0;
    unsigned kit_offer = 0, kit_kind = 0, kit_spent = 0, pose_ack = 0, pose_kind = 0;
};
struct Report {
    unsigned id = 0, epoch = 0, mode = 0, charge = 0, cue_seq = 0, cue = 0, token = 0, phase = 0,
             target = KJA_ITEM_NONE;
    kja_vec3 point{}, endpoint{};
    unsigned aim_kit = 0, kit_ms = 0, kit_serial = 0, kit_stage = 0, pose = 0;
};
struct Host {
    uint32_t seq = 0, pad = 0;
    uint64_t qpc = 0;
    unsigned host_epoch = 0, area = 0, active = 0, player = KJA_ITEM_NONE, frozen = 0;
    Config cfg{};
    Actor actors[KJA_NPC_SLOTS]{};
};
struct Peer {
    uint32_t seq = 0, pad = 0;
    uint64_t qpc = 0;
    unsigned host_epoch = 0, area = 0;
    Report actors[KJA_NPC_SLOTS]{};
};
struct Shared {
    unsigned magic = 0, version = 0, bytes = 0, pad = 0;
    Host host{};
    Peer peer{};
};
static_assert(sizeof(Actor) == 56 && sizeof(Report) == 80 && offsetof(Host, qpc) == 8 && offsetof(Peer, qpc) == 8,
              "NPCMODES01 pointer-free wire ABI");
constexpr unsigned Magic = 0x314d504e, Version = 2;
inline bool fresh(uint64_t q, uint64_t now, uint64_t freq) {
    return q && q <= now && now - q <= freq / 2;
}
struct Mapping {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    bool open(bool create) {
        if (data) return true;
        handle = create
                     ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared),
                                          "Local\\EGTEST01_v002.KotorJABridge.NPCMODES01.v2")
                     : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Local\\EGTEST01_v002.KotorJABridge.NPCMODES01.v2");
        if (!handle) return false;
        const bool init = create && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                            "kja_npcmodes_NPCMODES01_v001.h:153",
                                                            [this, create] { return open(create); }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (init) {
            std::memset(data, 0, sizeof(Shared));
            data->magic = Magic;
            data->version = Version;
            data->bytes = sizeof(Shared);
        }
        if (data->magic != Magic || data->version != Version || data->bytes != sizeof(Shared)) {
            close();
            return false;
        }
        return true;
    }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
};
}

#endif
