// Included by the existing native hunter effect owner. The stock HK item still runs k_sup_droid. Custom wrist combat
// supplies visual effects only here.
struct FlameShell {
    uint32_t actor = 0, target = 0, area = 0, epoch = 0, cue = 0;
    uintptr_t source = 0, victim = 0;
    uint64_t at = 0;
    bool classic = false;
};
FlameShell shells[32]{};
bool flameFxFault = false;

bool flame_fx(uint32_t actor, uint32_t target, uint32_t area, uint16_t visual, float duration, uintptr_t source,
              uintptr_t victim) {
    using namespace kja_cb_native;
    if (flameFxFault) return false;
    __try {
        const auto srv = server();
        if (!srv || creature(srv, actor) != source || creature(srv, target) != victim || !sameArea(source, area) ||
            !sameArea(victim, area))
            return false;
        const bool beam = visual == 2053;
        using Allocate = uintptr_t(__cdecl*)(size_t);
        using Construct = uintptr_t(__thiscall*)(uintptr_t, int);
        using SetCreator = void(__thiscall*)(uintptr_t, uint32_t);
        using SetInteger = void(__thiscall*)(uintptr_t, int, int);
        using SetObject = void(__thiscall*)(uintptr_t, int, uint32_t);
        const auto effect = reinterpret_cast<Allocate>(0x919723)(0x8c);
        if (!effect) return false;
        reinterpret_cast<Construct>(0x5e4920)(effect, 1);
        field<uint16_t>(effect, 8) = beam ? 0x20 : 0x1e;
        field<uint16_t>(effect, 10) = (field<uint16_t>(effect, 10) & ~uint16_t(31)) | 8u | (duration > 0.f ? 1u : 0u);
        if (duration > 0.f) field<float>(effect, 0xc) = duration;
        reinterpret_cast<SetCreator>(0x5e5ea0)(effect, actor);
        const auto integer = reinterpret_cast<SetInteger>(0x5e4e80);
        integer(effect, 0, visual);
        integer(effect, 2, 0);
        if (beam) {
            integer(effect, 1, 0);
            reinterpret_cast<SetObject>(0x5e4f00)(effect, 0, actor);
        }
        apply(victim, effect);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        flameFxFault = true;
        return false;
    }
}

void flame_start(uint32_t actor, uint32_t target, uint32_t area, uintptr_t source, uintptr_t victim, uint32_t cue,
                 bool classic, unsigned playerFlameFx) {
    if (flameFxFault) return;
    const auto epoch = kja_enemy::runtime.out.host_epoch;
    const auto now = GetTickCount64();
    // The hosted cone settles through its existing peer hit list. A single native droid beam supplies the KOTOR
    // viewport jet and sound per paid cue.
    const bool beam = (classic || playerFlameFx == 2) && flame_fx(actor, target, area, 2053, 1.f, source, victim);
    const bool impact = (classic || playerFlameFx) && flame_fx(actor, target, area, 1039, 0.f, source, victim);
    if (playerFlameFx)
        log("PLAYERGEAR256 flame actor=%08x target=%08x area=%08x epoch=%u cue=%u beam2053=%d impact1039=%d", actor,
            target, area, epoch, cue, int(beam), int(impact));
    for (auto& entry : shells) {
        if (entry.at && entry.epoch == epoch && entry.area == area && now <= entry.at + 150u) continue;
        entry = {actor, target, area, epoch, cue, source, victim, now + 330u, classic};
        log("BHFXPULL03 flame mode=%s actor=%08x target=%08x epoch=%u cue=%u beam2053=%d target1039=%d shell2062_queued=1",
            classic ? "classic" : "jka", actor, target, epoch, cue, int(beam), int(impact));
        return;
    }
    log("BHFXPULL03 flame actor=%08x target=%08x epoch=%u cue=%u shell2062_queued=0", actor, target, epoch, cue);
}

void flame_tick(uint32_t area, uint32_t epoch, bool allowed, bool classic) {
    const auto now = GetTickCount64();
    for (auto& entry : shells) {
        if (!entry.at) continue;
        if (!allowed || classic != entry.classic || entry.area != area || entry.epoch != epoch ||
            now > entry.at + 150u) {
            entry = {};
            continue;
        }
        if (now < entry.at) continue;
        const auto shell = entry;
        entry = {};
        const bool applied = flame_fx(shell.actor, shell.target, shell.area, 2062, 1.5f, shell.source, shell.victim);
        log("BHFXPULL03 flame_shell mode=%s actor=%08x target=%08x epoch=%u cue=%u visual=2062 applied=%d",
            classic ? "classic" : "jka", shell.actor, shell.target, epoch, shell.cue, int(applied));
    }
}
