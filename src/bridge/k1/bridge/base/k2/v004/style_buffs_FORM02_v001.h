#pragma once
#include "../../protocol/kja_style_buffs_FORM02_v001.h"
// Included after KJA_FORM_LOG. Native operations execute only inside the runtime's game-thread SEH boundary. Persistent
// state contains no native pointers.
#ifndef KJA_FORM02_NATIVE_BIAS
#define KJA_FORM02_NATIVE_BIAS 0
#endif
inline constexpr uintptr_t kja_form02_address(uintptr_t address) {
    return address + KJA_FORM02_NATIVE_BIAS;
}
namespace kja_style_native {
template <class T> inline T& field(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}
inline uintptr_t server() {
    auto app = field<uintptr_t>(kja_form02_address(0xa1b4a4), 0);
    return app ? field<uintptr_t>(app, 8) : 0;
}
inline uintptr_t creature(unsigned id) {
    auto s = server();
    return s ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, unsigned)>(kja_form02_address(0x51c100))(s, id) : 0;
}
inline uintptr_t object(unsigned id) {
    auto s = server();
    auto raw =
        s ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, unsigned)>(kja_form02_address(0x51c0a0))(s, id) : 0;
    return raw ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(field<uintptr_t>(field<uintptr_t>(raw, 0), 0x10))(
                     raw)
               : 0;
}
inline int race_all() {
    auto r = field<uintptr_t>(kja_form02_address(0xa1b4d0), 0);
    return r ? field<uint8_t>(r, 0x122) : -1;
}
inline kja_style::Observed observe(uintptr_t e) {
    kja_style::Observed o;
    o.id = field<uint64_t>(e, 0);
    o.effect.type = field<uint16_t>(e, 8);
    o.effect.subtype = field<uint16_t>(e, 10);
    o.effect.creator = field<unsigned>(e, 0x18);
    o.effect.spell = field<int>(e, 0x1c);
    auto ints = field<uintptr_t>(e, 0x34);
    int n = field<int>(e, 0x30);
    if (n >= 8 && n <= 256 && ints) memcpy(o.effect.ints.data(), reinterpret_cast<void*>(ints), 32);
    return o;
}
struct Adapter {
    unsigned id, area;
    int race;
    uintptr_t resolve() {
        auto c = creature(id);
        if (!c || field<unsigned>(c, 4) != id || field<unsigned>(c, 0x90) != area) return 0;
        return object(id);
    }
    std::vector<kja_style::Observed> scan() {
        std::vector<kja_style::Observed> out;
        auto o = resolve();
        if (!o) return out;
        int count = field<int>(o, 0x14c);
        auto a = field<uintptr_t>(o, 0x148);
        if (count < 0 || count > 4096 || (count && !a)) throw 1;
        for (int i = 0; i < count; ++i) {
            auto e = field<uintptr_t>(a, unsigned(i) * 4);
            if (e) out.push_back(observe(e));
        }
        return out;
    }
    bool remove(const kja_style::Observed& expected) {
        auto o = resolve();
        if (!o || !kja_style::owned(expected.effect, id, race)) return false;
        int count = field<int>(o, 0x14c);
        auto a = field<uintptr_t>(o, 0x148);
        if (count < 0 || count > 4096 || (count && !a)) throw 1;
        for (int i = 0; i < count; ++i) {
            auto e = field<uintptr_t>(a, unsigned(i) * 4);
            if (!e) continue;
            auto now = observe(e);
            if (now.id == expected.id && kja_style::signature(now.effect, expected.effect, id)) {
                reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(kja_form02_address(0x544640))(o, e);
                // void native API: report success only after observing disappearance.
                for (const auto& after : scan())
                    if (after.id == expected.id && kja_style::signature(after.effect, expected.effect, id))
                        return false;
                return true;
            }
        }
        return false;
    }
    uint64_t apply(const kja_style::Effect& p) {
        auto o = resolve();
        if (!o) return 0;
        auto e = reinterpret_cast<uintptr_t(__cdecl*)(unsigned)>(kja_form02_address(0x919723))(0x8c);
        if (!e) return 0;
        reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(kja_form02_address(0x5e4920))(e, 1);
        field<uint16_t>(e, 8) = p.type;
        field<uint16_t>(e, 10) = 0x13;
        reinterpret_cast<void(__thiscall*)(uintptr_t, unsigned)>(kja_form02_address(0x5e5ea0))(e, id);
        // SetCreator may copy a current spell ID: restore the specified misc slot.
        field<int>(e, 0x1c) = -1;
        for (int i = 0; i < 8; ++i)
            reinterpret_cast<void(__thiscall*)(uintptr_t, int, int)>(kja_form02_address(0x5e4e80))(e, i, p.ints[i]);
        const uint64_t result = field<uint64_t>(e, 0); // MUST precede ApplyEffect.
        o = resolve();
        if (!o) {
            reinterpret_cast<void(__thiscall*)(uintptr_t)>(kja_form02_address(0x5e4ca0))(e);
            reinterpret_cast<void(__cdecl*)(uintptr_t)>(kja_form02_address(0x9196fd))(e);
            return 0;
        }
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int, int)>(kja_form02_address(0x544210))(o, e, 0, 0);
        return result;
    }
};
inline kja_style::Lifecycle lifecycle;
inline unsigned owner_area = KJA_ITEM_NONE;
inline std::string owner_key;
inline bool enabled = false, warned = false;
inline uint64_t generation = 0;
inline void discard(const char* why) {
    if (lifecycle.record.valid)
        KJA_FORM_LOG("FORM02 buff discard id=%08x reason=%s records=%u", lifecycle.record.creature, why,
                     unsigned(lifecycle.record.ids.size()));
    lifecycle.discard();
    owner_key.clear();
    owner_area = KJA_ITEM_NONE;
    ++generation;
}
inline void remove_owner_inner(const char* why) {
    if (!lifecycle.record.valid) return;
    auto id = lifecycle.record.creature;
    auto c = creature(id);
    int race = race_all();
    if (c && field<unsigned>(c, 0x90) == owner_area && race >= 0) {
        Adapter api{id, owner_area, race};
        int matched = 0, removed = 0;
        for (const auto& e : api.scan())
            if (kja_style::owned(e.effect, id, race)) {
                ++matched;
                if (api.remove(e)) ++removed;
            }
        if (matched)
            KJA_FORM_LOG("FORM02 buff remove id=%08x style=%s reason=%s matched=%d removed=%d", id,
                         kja_form_rules::name(lifecycle.record.plan.shape), why, matched, removed);
    }
    lifecycle.discard();
    owner_key.clear();
}
inline void remove_owner(const char* why) {
    __try {
        remove_owner_inner(why);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        discard("unresolved");
    }
}
inline int speed_tier(unsigned id, bool in_combat, uint64_t frame) {
    auto c = creature(id), o = object(id);
    if (!c || !o) return 0;
    int count = field<int>(o, 0x14c);
    auto a = field<uintptr_t>(o, 0x148);
    if (count < 0 || count > 4096 || (count && !a)) throw 1;
    int64_t sum = 0;
    for (int i = 0; i < count; ++i) {
        auto e = field<uintptr_t>(a, unsigned(i) * 4);
        if (e && field<uint16_t>(e, 8) == 44) {
            auto ints = field<uintptr_t>(e, 0x34);
            if (ints && field<int>(e, 0x30) > 0) sum += field<int>(ints, 0);
        }
    }
    int tier = int(std::max(int64_t(0), std::min(int64_t(2), sum)));
    auto round = field<uintptr_t>(c, 0x10dc);
    if (in_combat && round && frame % 60 == 0) {
        int cache = field<int>(round, 0xaf4);
        cache = std::max(0, std::min(2, cache));
        if (cache != tier) KJA_FORM_LOG("FORM02 speed crosscheck id=%08x list=%d round=%d", id, tier, cache);
    }
    return tier;
}
inline void tick(const kja_form_rules::Table& table, kja_form_rules::Setup setup, unsigned form, unsigned id,
                 unsigned area, const std::string& key, bool rule_state, bool live, bool tempo, bool offhand,
                 bool combat, uint64_t frame) {
    int race = race_all();
    if (race < 0) return;
    int tier = speed_tier(id, combat, frame);
    auto desired = kja_style::plan(table, setup, form, tier, enabled, rule_state, true, live, tempo, offhand, id, race);
    if (enabled && table.buffs) {
        const int ads57_b = kja_ads57::bonus(live);
        if (ads57_b) kja_style::add(desired, kja_style::atk, ads57_b, false, id, race);
        const int ads57_a = kja_ads57::ads_bonus(live);
        if (ads57_a) kja_style::add(desired, kja_style::atk, ads57_a, false, id, race);
    } // Blaster bonus + full-aim bonus
    auto old = lifecycle.record.plan;
    const char* reason = !rule_state || !live           ? "live_off"
                         : old.shape != setup.shape     ? "shape"
                         : old.soresu != desired.soresu ? "soresu"
                         : old.tier != tier             ? "speed"
                                                        : "reload";
    Adapter api{id, area, race};
    auto c = lifecycle.reconcile(api, desired, key, id, race, frame);
    owner_key = key;
    owner_area = area;
    if (c.removed)
        KJA_FORM_LOG("FORM02 buff remove id=%08x style=%s reason=%s matched=%d removed=%d", id,
                     kja_form_rules::name(setup.shape), reason, c.remove_matches, c.removed);
    if (c.adopted)
        KJA_FORM_LOG("FORM02 buff adopt id=%08x style=%s matched=%d", id, kja_form_rules::name(setup.shape), c.adopted);
    if (c.applied) {
        std::string base, speed;
        int bases = 0, speeds = 0;
        for (const auto& p : desired.effects) {
            auto& s = p.speed ? speed : base;
            if (!s.empty()) s += ',';
            s += kja_style::kind_name(p.kind);
            if (p.value > 0) s += '+';
            s += std::to_string(p.value);
            p.speed ? ++speeds : ++bases;
        }
        if (c.base_applied)
            KJA_FORM_LOG(
                "FORM02 buff apply id=%08x style=%s profile=%s tier=%d soresu=%d terms=%s effects=%d verified=%d clamped=%d",
                id, kja_form_rules::name(setup.shape), kja_form_rules::profile_name(desired.profile), tier,
                int(desired.soresu), base.c_str(), bases, c.base_verified, int(desired.clamped));
        if (c.speed_applied)
            KJA_FORM_LOG(
                "FORM02 buff speed id=%08x style=%s profile=%s tier=%d terms=%s effects=%d verified=%d clamped=%d", id,
                kja_form_rules::name(setup.shape), kja_form_rules::profile_name(desired.profile), tier, speed.c_str(),
                speeds, c.speed_verified, int(desired.clamped));
    }
    if (c.attempted && !c.changed)
        KJA_FORM_LOG("FORM02 buff reapply id=%08x style=%s missing=%d", id, kja_form_rules::name(setup.shape),
                     c.missing);
    if (live && !warned && !desired.effects.empty()) {
        warned = true;
        KJA_FORM_LOG("FORM02 atk_off unverified");
        KJA_FORM_LOG("FORM02 atk_main unverified");
    }
}
}
