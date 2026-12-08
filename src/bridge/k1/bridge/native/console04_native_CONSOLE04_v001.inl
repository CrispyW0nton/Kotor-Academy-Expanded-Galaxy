// Only called at DEVCON's existing game-thread safe point. POD/SEH adapter, no new hook.
namespace console04_native {
namespace tn = kja_testkit_native;
bool faulted = false;
char failure[200]{};
inline void fail(const char* s) {
    strncpy_s(failure, s, _TRUNCATE);
}
inline bool code() {
    __try {
        for (const auto& p : kja_console04::code_pins)
            if (memcmp(reinterpret_cast<const void*>(p.at), p.bytes, 8)) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline const kja_console04::Pin* pin(int slot) {
    for (const auto& p : kja_console04::pins)
        if (p.slot == slot) return &p;
    return nullptr;
}
inline const char* commands(int slot) {
    switch (slot) {
        case 13: return "party leader";
        case 241:
        case 455: return "inventory remove / world remove";
        case 125:
        case 201:
        case 750: return "alignment";
        case 367:
        case 368:
        case 369: return "journal";
        case 389:
        case 342: return "classes";
        case 574: return "party add";
        case 575: return "party remove";
        case 695: return "party available <slot> 0";
        case 697: return "party available <slot> 1 <utc>";
        case 859: return "powers forms";
        case 29: return "inventory possession / equipment / spawn ownership marker";
        case 138:
        case 155:
        case 339:
        case 340: return "inventory / equipment / item grant readback";
        case 31: return "inventory give / item add or equip / spawn ownership marker";
        case 32: return "equipment equip / item equip";
        case 33: return "equipment unequip";
        case 49:
        case 50:
        case 55:
        case 56:
        case 78:
        case 116:
        case 220:
        case 373:
        case 491:
        case 492:
        case 493:
        case 758:
        case 801:
        case 803: return "vitals / derived statistics";
        case 126:
        case 576:
        case 577:
        case 696:
        case 699: return "party / who";
        case 150: return "inventory stack";
        case 548: return "who pc";
        case 139:
        case 833: return "attributes";
        case 160:
        case 194:
        case 578:
        case 579:
        case 580:
        case 581: return "global";
        case 166:
        case 341: return "classes / level";
        case 168: return "who / world / identity / spawn ownership marker";
        case 253: return "who / world / character picker";
        case 197:
        case 200:
        case 210:
        case 513: return "world";
        case 285:
        case 783:
        case 786: return "feats";
        case 784:
        case 787: return "powers";
        case 315:
        case 869:
        case 870: return "skills";
        case 322:
        case 418:
        case 444: return "economy credits";
        case 394:
        case 395: return "economy XP";
        case 358:
        case 524:
        case 850: return "identity";
        case 542: return "all character edits (level-up guard)";
        case 679:
        case 680:
        case 681:
        case 682: return "local";
        case 708:
        case 709: return "party selectability";
        case 771:
        case 774: return "materials";
        case 795:
        case 796: return "party influence";
        default: return "native console operation";
    }
}
inline bool handler(const tn::Vm& v, int slot) {
    const auto* p = pin(slot);
    if (!p) {
        fail("No handler qualification record");
        return false;
    }
    const char* why = "routine table address changed";
    __try {
        if (reinterpret_cast<const uintptr_t*>(v.table)[slot] == p->at) {
            if (!memcmp(reinterpret_cast<const void*>(p->at), p->bytes, 8)) return true;
            why = "original eight entry bytes changed";
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        why = "handler or routine table unreadable";
    }
    snprintf(failure, sizeof(failure), "%s unavailable: %s (%d), %s", commands(slot), p->name, slot, why);
    return false;
}
struct Arg {
    char type;
    uint32_t value;
    const char* text;
};
inline Arg i(int v) {
    return {'i', uint32_t(v), nullptr};
}
inline Arg o(uint32_t v) {
    return {'o', v, nullptr};
}
inline Arg s(const char* v) {
    return {'s', 0, v};
}
enum class Return { none, integer, object, string };
struct Value {
    int integer = 0;
    uint32_t object = tn::invalid_object;
    char text[256]{};
};
inline bool scope(const devcon_native::Position& p) {
    devcon_native::Position now{};
    return GetCurrentThreadId() == game_thread && console04_active() && devcon_cfg.enabled && devcon_native::idle() &&
           devcon_native::position(now) && console01_same(now, p);
}
inline bool invoke(const tn::Vm& v, const devcon_native::Position& p, uint32_t self, uintptr_t identity, int slot,
                   const Arg* args, int count, Return ret, Value& out) {
    out = {};
    failure[0] = 0;
    if (faulted) {
        fail("native fault quarantined this session; outcome may be partial");
        return false;
    }
    if (!scope(p)) {
        fail("loading/dialogue/scripted scene/level-up GUI or controlled player/area changed");
        return false;
    }
    if (!identity || console01_native::identity(self) != identity) {
        fail("selected object incarnation is stale");
        return false;
    }
    if (!code()) {
        fail("NOT DONE: native wrapper/owner preimage mismatch");
        return false;
    }
    if (!handler(v, slot)) return false;
    if (count < 0 || count > 4) {
        fail("internal argument count out of range");
        return false;
    }
    int depth = -1;
    bool staged = false, ok = false;
    uint32_t mode = 0, oldself = 0;
    tn::ExoStr popped{};
    __try {
        depth = tn::depth(v);
        if (tn::at<int>(v.in, tn::in_level) != -1 || depth != 0) {
            fail("VM busy or idle stack is not empty");
            return false;
        }
        mode = tn::at<uint32_t>(v.cmds, 4);
        oldself = tn::at<uint32_t>(v.cmds, 8);
        staged = true;
        tn::at<uint32_t>(v.cmds, 4) = 1;
        tn::at<uint32_t>(v.cmds, 8) = self;
        ok = true;
        // Push in reverse declaration order; each native handler pops argument 1 first.
        for (int n = count - 1; n >= 0 && ok; --n) {
            const auto& a = args[n];
            if (a.type == 'i')
                ok = tn::push_int(v, int(a.value));
            else if (a.type == 'o')
                ok = tn::push_object(v, a.value);
            else if (a.type == 's' && a.text && strnlen(a.text, 256) < 256) {
                tn::ExoStr text{const_cast<char*>(a.text), uint32_t(strlen(a.text))};
                ok = tn::push_string(v, &text);
            } else
                ok = false;
        }
        if (ok) ok = tn::run(v, slot, count) >= 0;
        if (ok && ret == Return::integer)
            ok = reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &out.integer) != 0;
        else if (ok && ret == Return::object)
            ok = tn::pop_object(v, &out.object);
        else if (ok && ret == Return::string) {
            ok = reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*)>(0x6fda70)(v.vm, &popped) != 0;
            if (ok && popped.c) {
                const auto n = strnlen(popped.c, sizeof(out.text));
                if (n >= sizeof(out.text))
                    ok = false;
                else {
                    memcpy(out.text, popped.c, n);
                    out.text[n] = 0;
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
        fail("native SEH fault; outcome may be partial; session quarantined");
    }
    // Each restoration step is attempted even if an earlier cleanup faults.
    __try {
        reinterpret_cast<void(__thiscall*)(tn::ExoStr*)>(0x733780)(&popped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
        fail("returned string cleanup fault; session quarantined");
    }
    __try {
        if (staged) tn::at<uint32_t>(v.cmds, 4) = mode;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
        fail("command mode restoration fault; session quarantined");
    }
    __try {
        if (staged) tn::at<uint32_t>(v.cmds, 8) = oldself;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
        fail("OBJECT_SELF restoration fault; session quarantined");
    }
    tn::restore(v, depth);
    __try {
        if (depth < 0 || tn::depth(v) != depth ||
            (staged && (tn::at<uint32_t>(v.cmds, 4) != mode || tn::at<uint32_t>(v.cmds, 8) != oldself))) {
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
inline bool base_attribute(uint32_t id, int index, int& value) {
    // CNWSCreature::stats +1198; CNWSCreatureStats base abilities +ed,+ef,+f1,+f3,+f5,+f7. Read by 686c80
    // (AdjustCreatureAttributes), written only by its six native stat setters.
    if (index < 0 || index > 5 || !code()) return false;
    __try {
        const auto c = console01_native::identity(id), stats = c ? tn::at<uintptr_t>(c, 0x1198) : 0;
        if (!stats) return false;
        value = tn::at<uint8_t>(stats, 0xed + index * 2);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline uintptr_t item_identity(uint32_t id) {
    // CServerExoApp::GetItemByGameObjectID; read-only object handle, never a slot-pointer write.
    if (!code()) return 0;
    __try {
        const auto srv = kja_vert_native::server();
        return srv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c0e0)(srv, id) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline bool npc_object(const devcon_native::Position& p, int slot, uint32_t& id) {
    id = tn::invalid_object;
    if (slot < 0 || slot > 11 || !scope(p) || !code()) return false;
    // 5faaf0(slot,0,0) returns an already cached live NPC only; its instantiation branch requires arg2!=0.
    __try {
        const auto srv = kja_vert_native::server();
        const auto manager = srv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c8d0)(srv) : 0;
        if (!manager) return false;
        id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, int, int, int)>(0x5faaf0)(manager, slot, 0, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool appearance_ready(uint32_t id) {
    // 585120 refuses while the creature's native disguise flag (+116c) owns appearance.
    __try {
        const auto c = console01_native::identity(id);
        return c && tn::at<int>(c, 0x116c) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool cell(int table_offset, int row, const char* column, char (&out)[256]) {
    out[0] = 0;
    if (!code()) return false;
    tn::ExoStr key{const_cast<char*>(column), uint32_t(strlen(column))}, value{};
    bool ok = false;
    __try {
        __try {
            const auto rules = tn::at<uintptr_t>(0xa1b4d0, 0), arrays = rules ? tn::at<uintptr_t>(rules, 0x130) : 0,
                       table = arrays ? tn::at<uintptr_t>(arrays, table_offset) : 0;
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
inline bool appearance_row(const kja_console04::Appearance& row) {
    for (unsigned n = 0; n < std::size(kja_console04::appearance_columns); ++n) {
        char got[256]{};
        if (!cell(0x10, row.id, kja_console04::appearance_columns[n], got)) return false;
        if (!row.cells[n][0] && (!got[0] || !strcmp(got, "****"))) continue;
        if (strcmp(got, row.cells[n])) return false;
    }
    return true;
}
struct GlobalName {
    char name[23]{};
    int type = -1;
};
inline bool globals(GlobalName* out, int capacity, int& count) {
    count = 0;
    if (!code() || capacity < 0x93d) return false;
    // CServerExoApp::GetGlobalVars 51c890; CGlobalVars inline hash 93d entries, stride 18. 6545b0 resolves those same
    // names; 654740/654860/654aa0 prove type 0 bool,1 number,3 string.
    __try {
        const auto srv = kja_vert_native::server();
        if (!srv) return false;
        const auto table = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c890)(srv);
        if (!table) return false;
        for (unsigned n = 0; n < 0x93d; ++n) {
            const auto ptr = table + n * 0x18;
            const char* name = reinterpret_cast<const char*>(ptr);
            if (!name[0]) continue;
            const size_t size = strnlen(name, 22);
            if (!size || size >= 22) return false;
            for (size_t j = 0; j < size; ++j)
                if (static_cast<unsigned char>(name[j]) < 32 || static_cast<unsigned char>(name[j]) > 126) return false;
            memcpy(out[count].name, name, size);
            out[count].name[size] = 0;
            out[count].type = tn::at<uint16_t>(ptr, 0x16) >> 14;
            ++count;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
