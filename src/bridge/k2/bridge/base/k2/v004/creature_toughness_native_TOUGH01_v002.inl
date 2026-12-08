// Copy of creature_toughness_native_TOUGH01_v001.inl (kept) with.
//  * FIX: the creature object id is read at +4 (CGameObject Id 0x4; CSWSCreature::SetObjectId stores object+4:
//    disassembly known_functions.tsv:3245, known_offsets.tsv:13; every other bridge identity check reads +4, e.g.
//    capability_DROIDMELEE01 id_of). Borhek 97/97; ZAKKEG NOTES 3).
//  * one log line per decision (change, refusal or fault), never per frame: `TOUGH01 apply id=... Base=a->b max=c->d
//    cur=e->f`; the raw +4 / +0x14 words are printed once per session for the record.
//  * donor rows chosen by profile AND live base.
// Included inside kja_cr02_bridge, after op_identity; no new detour or VM call.
namespace tough01 {
inline kja_tough01::Config config{};
inline bool native_ready = false, faulted = false, raw_logged = false;
inline void (*tlog)(const char*, ...) = nullptr;
inline bool qualify() {
    __try {
        return !memcmp(reinterpret_cast<const void*>(0x5413c0), "\x55\x8b\xec\x51\x89\x4d\xfc\x83", 8) &&
               !memcmp(reinterpret_cast<const void*>(0x57e8c0), "\x55\x8b\xec\x81\xec\x94\x00\x00", 8) &&
               !memcmp(reinterpret_cast<const void*>(0x54a610), "\x55\x8b\xec\x83\xec\x08\x89\x4d", 8) &&
               !memcmp(reinterpret_cast<const void*>(0x699666), "\x8b\x4d\xf4\x89\x4d\xe8\x8b\x55", 8);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline int number(const wchar_t* ini, const wchar_t* key, int def, int low, int high) {
    const int n = int(GetPrivateProfileIntW(L"creature_toughness", key, def, ini));
    return n < low || n > high ? def : n;
}
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    tlog = log;
    config = kja_tough01::Config{};
    config.enabled = GetPrivateProfileIntW(L"kja", L"creature_toughness01", 1, ini) != 0;
    config.percent[kja_tough01::Medium] = number(ini, L"medium_base_pct", 120, 100, 300);
    config.percent[kja_tough01::Large] = number(ini, L"large_base_pct", 175, 100, 300);
    config.percent[kja_tough01::Huge] = number(ini, L"huge_base_pct", 225, 100, 300);
    config.huge_min = number(ini, L"huge_base_min", 160, 0, 10000);
    native_ready = qualify();
    faulted = false;
    raw_logged = false;
    if (log)
        log("TOUGH01 config v002 enabled=%d native_ready=%d base_pct=small:100,medium:%d,large:%d,huge:%d huge_base_min=%d scope=KJA_S2_OWNED id_offset=+4 rows=zakkeg:70|264 hp=K2 damage=unchanged rollback=next_acquire",
            int(config.enabled), int(native_ready), config.percent[1], config.percent[2], config.percent[3],
            config.huge_min);
}
enum class Why {
    Applied,
    NoRow,
    NotReady,
    Faulted,
    Player,
    Tag,
    Creature,
    Identity,
    Vtable,
    Plan,
    Readback,
    Exception
};
inline const char* why_name(Why w) {
    static const char* n[] = {"applied", "no_row",       "native_not_ready",  "faulted",
                              "player",  "tag",          "no_creature",       "identity",
                              "vtable",  "plan_refused", "readback_restored", "exception"};
    return n[int(w)];
}
struct Seen {
    uint32_t id = 0;
    int why = -1;
};
inline Seen seen[32]{};
inline int seen_next = 0;
// Log a decision once per (id, reason): attach can repeat on re-grants, the outcome is logged on change only.
inline bool changed(uint32_t id, Why w) {
    for (auto& s : seen)
        if (s.id == id) {
            if (s.why == int(w)) return false;
            s.why = int(w);
            return true;
        }
    seen[seen_next] = {id, int(w)};
    seen_next = (seen_next + 1) % 32;
    return true;
}
struct Raw {
    Why why = Why::Exception;
    uint32_t w4 = 0, w14 = 0;
    int base = 0, cur = 0, max = 0;
    kja_tough01::Change ch{};
    const kja_tough01::Row* row = nullptr;
};
inline void apply_raw(uint32_t id, unsigned profile, Raw& o) {
    __try {
        const uintptr_t c = nat::creature(id);
        if (!c) {
            o.why = Why::Creature;
            return;
        }
        o.w4 = rd<uint32_t>(c, 4);
        o.w14 = rd<uint32_t>(c, 0x14);
        if ((o.w4 & 0x7fffffffu) != (id & 0x7fffffffu)) {
            o.why = Why::Identity;
            return;
        }
        const uintptr_t vt = rd<uintptr_t>(c, 0);
        if (rd<uintptr_t>(vt, 0x98) != 0x57e8c0 || rd<uintptr_t>(vt, 0x9c) != 0x5413c0) {
            o.why = Why::Vtable;
            return;
        }
        o.base = rd<int>(c, 0xe4);
        o.cur = rd<int>(c, 0xe0);
        o.max = kja_cb_native::hp(c, true);
        o.row = kja_tough01::row_for(config, profile, o.base);
        if (!o.row) {
            o.why = Why::NoRow;
            return;
        }
        o.ch = kja_tough01::plan(config, *o.row, o.base, o.cur, o.max);
        if (!o.ch.change) {
            o.why = Why::Plan;
            return;
        }
        // 699672: SetMaxHitPoints writes object+E4 then calls 54A610 (current HP, Min1HP-aware). Unlike that script
        // handler, preserve the existing wound deficit. Temp HP at E8 is untouched.
        *reinterpret_cast<int*>(c + 0xe4) = o.ch.base;
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x54a610)(c, o.ch.current);
        if (kja_cb_native::hp(c, true) != o.ch.maximum || rd<int>(c, 0xe0) != o.ch.current) {
            *reinterpret_cast<int*>(c + 0xe4) = o.base;
            reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x54a610)(c, o.cur);
            o.why = Why::Readback;
            return;
        }
        o.why = Why::Applied;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        o.why = Why::Exception;
    }
}
inline void apply(void*, uint32_t id, const kja_cr02::Creature& profile) {
    Why pre = Why::Applied;
    if (!kja_tough01::row(profile.profile))
        pre = Why::NoRow;
    else if (!native_ready)
        pre = Why::NotReady;
    else if (faulted)
        pre = Why::Faulted;
    else if (id == kja_enemy::runtime.player)
        pre = Why::Player;
    else if (kja_cr02::Creature::_stricmp_portable(profile.match_tag.c_str(), "KJA_S2_OWNED"))
        pre = Why::Tag;
    if (pre != Why::Applied) {
        if (pre != Why::NoRow && tlog && changed(id, pre))
            tlog("TOUGH01 apply id=%08x profile=%s result=skip:%s", id, profile.id.c_str(), why_name(pre));
        return;
    }
    // Layer::attach already checked exact live label, tag and model against this row. The bridge root has the
    // exact-EXE/game-thread gate. Never retain a native pointer.
    Raw o{};
    apply_raw(id, profile.profile, o);
    if (o.why == Why::Readback || o.why == Why::Exception) faulted = true;
    if (tlog && !raw_logged && o.why != Why::Creature) {
        raw_logged = true;
        tlog("TOUGH01 identity words id=%08x +4=%08x +0x14=%08x (v001 compared +0x14)", id, o.w4, o.w14);
    }
    if (tlog && changed(id, o.why)) {
        if (o.why == Why::Applied)
            tlog("TOUGH01 apply id=%08x profile=%s size=%d base=%d->%d max=%d->%d cur=%d->%d result=applied", id,
                 profile.id.c_str(), o.row ? int(o.row->size) : -1, o.base, o.ch.base, o.max, o.ch.maximum, o.cur,
                 o.ch.current);
        else
            tlog("TOUGH01 apply id=%08x profile=%s base=%d max=%d cur=%d result=%s:%s", id, profile.id.c_str(), o.base,
                 o.max, o.cur, o.why == Why::Readback || o.why == Why::Exception ? "fault" : "skip", why_name(o.why));
    }
}
}
