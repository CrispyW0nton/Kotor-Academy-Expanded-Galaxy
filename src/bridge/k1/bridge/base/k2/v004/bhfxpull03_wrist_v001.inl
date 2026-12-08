// The existing droid clip loader rejects its own native fallback names. These fitted humanoid clips have an independent
// short lease and no fire authority.
namespace kja_bhfx_wrist {
unsigned enabled = 0;

const char* name(const char* module, uint32_t actor, uint32_t move, uintptr_t gob) {
    namespace fit = kja_hunterflight04;
    if (!enabled || !gob || (move != 5u && move != 6u && move != 8u && move != 9u)) return nullptr;
    char tag[32]{}, body[33]{};
    kja_companion_native::tag(actor, tag);
    if (!kja_holster01_native::model_name(gob, body)) return nullptr;
    const auto campaign = bhgear02_host::profile == 3 ? fit::Campaign::HostedK1 : fit::Campaign::FoundryK2;
    const bool taris =
        campaign == fit::Campaign::HostedK1 && !_stricmp(module, "tar_m02ae") && !_stricmp(tag, "bendakstar021");
    const unsigned actorMask = taris                                 ? 8u
                               : campaign == fit::Campaign::HostedK1 ? 1u
                               : !_stricmp(tag, "tm02_calo")         ? 2u
                               : !_stricmp(tag, "br02_bendak")       ? 4u
                                                                     : 0u;
    if (!(enabled & actorMask)) return nullptr;
    char map[17]{};
    if (strlen(module) >= sizeof(map)) return nullptr;
    strcpy_s(map, module);
    for (char* value : {map, tag, body})
        for (; *value; ++value)
            if (*value >= 'A' && *value <= 'Z') *value = char(*value + ('a' - 'A'));
    if (taris) {
        if (_stricmp(body, "n_mandalorian")) return nullptr;
        return move == 5u ? "kja_bd_flame" : move == 6u ? "kja_bd_wmiss" : move == 8u ? "kja_bd_wbolt" : "kja_bd_gcast";
    }
    const auto selected = fit::select({campaign, map, tag, body, true, true},
                                      move == 6u ? fit::Phase::WristMissile : fit::Phase::WristBolt);
    if (!selected.name) return nullptr;
    if (move == 5u) return !_stricmp(tag, "br02_bendak") ? "kja_bd_flame" : "kja_cn_flame";
    if (move == 9u) return !_stricmp(tag, "br02_bendak") ? "kja_bd_gcast" : "kja_cn_gcast";
    return selected.name;
}

bool playing(uintptr_t gob, const kja_droid_native::Clip& lease, uint64_t now) {
    if (!lease.active || now >= lease.until) return false;
    __try {
        return kja_droid_native::owned_run(gob, lease) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
