// Included after CONSOLE02 runtime. All VM calls are POD/SEH transactions on the existing game thread.
namespace console03_native {
namespace tn = kja_testkit_native;
bool faulted = false;
char failure[192]{};
inline void fail(const char* why) {
    strncpy_s(failure, why, _TRUNCATE);
}
inline const kja_console03::Pin* pin(int slot) {
    for (const auto& p : kja_console03::pins)
        if (p.slot == slot) return &p;
    return nullptr;
}
inline bool code() {
    __try {
        for (const auto& p : kja_console03::code_pins)
            if (memcmp(reinterpret_cast<const void*>(p.at), p.bytes, 8)) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool handler(const tn::Vm& v, int slot) {
    const auto* p = pin(slot);
    if (!p) {
        fail("handler has no qualification record");
        return false;
    }
    __try {
        if (reinterpret_cast<const uintptr_t*>(v.table)[slot] == p->at &&
            !memcmp(reinterpret_cast<const void*>(p->at), p->bytes, 8))
            return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    snprintf(failure, sizeof(failure), "NOT DONE: %s slot=%d table/preimage mismatch", p->name, slot);
    return false;
}
inline bool scope(const devcon_native::Position& p) {
    devcon_native::Position now{};
    return GetCurrentThreadId() == game_thread && devcon_cfg.enabled && devcon_native::idle() &&
           devcon_native::position(now) && console01_same(now, p);
}
enum class Shape { object_read, object_set, spell_read, spell_grant, effect, count_read, index_object };
inline bool invoke(const tn::Vm& v, const devcon_native::Position& p, uint32_t target, uintptr_t identity, int slot,
                   Shape shape, int arg, int& result) {
    failure[0] = 0;
    result = 0;
    if (faulted || consolefix2_native::faulted) {
        fail("native fault quarantined this session; outcome may be partial");
        return false;
    }
    if (!scope(p)) {
        fail("loading/dialogue/scripted scene or player/area changed");
        return false;
    }
    if (!identity || console01_native::identity(target) != identity) {
        fail("target incarnation is stale");
        return false;
    }
    if (!code()) {
        fail("NOT DONE: VM/C2DA wrapper preimage mismatch");
        return false;
    }
    if (!handler(v, slot) || (shape == Shape::effect && !handler(v, 220))) return false;
    int depth = -1;
    bool staged = false, ok = false;
    uint32_t mode = 0, self = 0, object = tn::invalid_object;
    consolefix2_native::Summary summary{};
    __try {
        depth = tn::depth(v);
        // Idle VM must have an empty stack. Refuse rather than risk consuming somebody else's values.
        if (tn::at<int>(v.in, tn::in_level) != -1 || depth != 0) {
            fail("VM busy or idle stack is not empty");
            return false;
        }
        mode = tn::at<uint32_t>(v.cmds, 4);
        self = tn::at<uint32_t>(v.cmds, 8);
        staged = true;
        tn::at<uint32_t>(v.cmds, 4) = 1;
        tn::at<uint32_t>(v.cmds, 8) = p.actor;
        const bool quietSummary = shape == Shape::object_set && (slot == 322 || slot == 801);
        if (quietSummary && !consolefix2_native::summary_begin(v, summary)) {
            fail("quiet status-summary suppression unavailable; no award attempted");
        } else {
            if (shape == Shape::object_read)
                ok = tn::push_object(v, target) && tn::run(v, slot, 1) >= 0 &&
                     reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &result);
            else if (shape == Shape::object_set) {
                if (slot == 394)
                    ok = consolefix2_native::quiet_xp(target, arg);
                else
                    ok = tn::push_int(v, arg) && tn::push_object(v, target) && tn::run(v, slot, 2) >= 0;
            } else if (shape == Shape::spell_read || shape == Shape::spell_grant) {
                ok = tn::push_object(v, target) && tn::push_int(v, arg) && tn::run(v, slot, 2) >= 0;
                if (ok && shape == Shape::spell_read)
                    ok = reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &result) != 0;
            } else if (shape == Shape::effect) {
                // ApplyEffectToObject(INSTANT, EffectHeal[ForcePoints](amount), target, 0.0).
                ok = console01_native::push_float(v, 0.f) && tn::push_object(v, target) && tn::push_int(v, arg) &&
                     tn::run(v, slot, 1) >= 0 && tn::push_int(v, 0) && tn::run(v, 220, 4) >= 0;
            } else if (shape == Shape::count_read)
                ok = tn::run(v, slot, 0) >= 0 &&
                     reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &result);
            else if (shape == Shape::index_object) {
                ok = tn::push_int(v, arg) && tn::run(v, slot, 1) >= 0 && tn::pop_object(v, &object);
                result = int(object);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
        fail("native SEH fault; partial outcome, session quarantined");
    }
    __try {
        if (staged) {
            tn::at<uint32_t>(v.cmds, 4) = mode;
            tn::at<uint32_t>(v.cmds, 8) = self;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
        fail("command context restoration fault; session quarantined");
    }
    tn::restore(v, depth);
    if (!consolefix2_native::summary_end(v, summary)) {
        ok = false;
        faulted = true;
        fail("status-summary prior-count restoration failed; native calls quarantined");
    }
    __try {
        if (depth < 0 || tn::depth(v) != depth ||
            (staged && (tn::at<uint32_t>(v.cmds, 4) != mode || tn::at<uint32_t>(v.cmds, 8) != self))) {
            ok = false;
            faulted = true;
            fail("VM stack/context restoration mismatch; session quarantined");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
        fail("VM restoration readback fault; session quarantined");
    }
    if (!ok && !failure[0])
        snprintf(failure, sizeof(failure), "%s slot=%d push/dispatch/pop failed; outcome may be partial",
                 pin(slot)->name, slot);
    return ok;
}
inline bool xp_manual_only(uint32_t id, int level) {
    // SetXP -> 006b6bd0 can replay saved level choices when history count > current level. Refuse that state before
    // awarding, so only the player opens/completes level-up.
    __try {
        const auto creature = console01_native::identity(id);
        const auto stats = creature ? tn::at<uintptr_t>(creature, 0x1198) : 0;
        if (!stats || level < 1 || level > 50) return false;
        const int history = tn::at<int>(stats, 0x2c);
        return history >= 0 && history <= level;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool cell(int row, const char* column, char (&out)[192]) {
    out[0] = 0;
    tn::ExoStr key{const_cast<char*>(column), uint32_t(strlen(column))}, value{};
    bool ok = false;
    __try {
        __try {
            const auto rules = tn::at<uintptr_t>(0xa1b4d0, 0);
            const auto arrays = rules ? tn::at<uintptr_t>(rules, 0x130) : 0;
            const auto table = arrays ? tn::at<uintptr_t>(arrays, 0xf8) : 0;
            // 0071b1d0 returns false for a valid blank/default cell. Verify row/column separately.
            if (table && row >= 0 && row < tn::at<int>(table, 0x24) &&
                reinterpret_cast<int(__thiscall*)(uintptr_t, const tn::ExoStr*)>(0x71aef0)(table, &key) >= 0) {
                reinterpret_cast<bool(__thiscall*)(uintptr_t, int, const tn::ExoStr*, tn::ExoStr*)>(0x71b1d0)(
                    table, row, &key, &value);
                if (!value.c)
                    ok = true;
                else {
                    const size_t n = strnlen(value.c, sizeof(out));
                    if (n < sizeof(out)) {
                        memcpy(out, value.c, n);
                        out[n] = 0;
                        ok = true;
                    }
                }
            }
        } __finally {
            reinterpret_cast<void(__thiscall*)(tn::ExoStr*)>(0x733780)(&value);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}
inline bool power_row(const kja_console03::Power& p) {
    if (!code()) return false;
    for (unsigned n = 0; n < std::size(kja_console03::power_columns); ++n) {
        char value[192]{};
        if (!cell(p.id, kja_console03::power_columns[n], value)) return false;
        if (!p.cells[n][0] && (!value[0] || !strcmp(value, "****"))) continue;
        if (strcmp(value, p.cells[n])) return false;
    }
    return true;
}
inline bool level_xp(int level, int& xp) {
    xp = 0;
    if (level < 1 || level > 50 || !code()) return false;
    __try {
        const auto rules = *reinterpret_cast<const uintptr_t*>(0xa1b4d0);
        if (!rules) return false;
        int previous = -1;
        for (int n = 0; n < 50; ++n) {
            const int x = tn::at<int>(rules, 0x38 + n * 4);
            if (x < 0 || x > 50000000 || x <= previous) return false;
            if (n == level - 1) xp = x;
            previous = x;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
