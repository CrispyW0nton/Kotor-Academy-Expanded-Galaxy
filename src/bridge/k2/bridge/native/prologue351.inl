// Used only on the exact-image K2 frame thread. The placeable owns the opening, while INTFIX01 observes the controlled
// creature's independent action queue.
namespace prologue351 {
using kja_intfix02::read;
constexpr uint32_t invalid = 0x7f000000u;

template <size_t N> bool named(uintptr_t p, const char (&s)[N]) {
    return p && !_strnicmp(reinterpret_cast<const char*>(p), s, N);
}

// 0055eb90: the module tag index has 40-byte records with inline lower-case
// names and an object id at +0x24. Only used at a mature watchdog vote.
uint32_t tag(uintptr_t mod, const char* name) {
    const auto rows = read(mod, 0x150), count = read(mod, 0x154);
    if (!rows || count > 4096) return invalid;
    for (unsigned i = 0; i < count; ++i) {
        const auto row = rows + 40 * i;
        if (!_strnicmp(reinterpret_cast<const char*>(row), name, strlen(name) + 1)) return read(row, 0x24);
    }
    return invalid;
}

bool queued(uintptr_t owner, uint32_t id) {
    const auto list = read(owner, 0x100);
    auto node = list ? read(list) : 0;
    for (unsigned i = 0; node && i < 64; ++i, node = read(node, 4)) {
        const auto action = read(node, 8);
        // 0066ad10 / 0053fa80: object then string, tagged argument slots 0/1.
        if (action && read(action) == 0x18 && read(action, 4) == 3 && read(action, 8) == 4 &&
            read(action, 0x38) == id && read(action, 0x3c) && named(read(read(action, 0x3c)), "intro"))
            return true;
    }
    return false;
}

enum class State { outside, queued_intro, first_entry, pending, stranded };
struct Sample {
    State state = State::outside;
    uintptr_t gui = 0, dialogue = 0;
};

Sample inspect(const kja_script::Sample& s, bool watchdogVote) {
    if (s.fault || s.loading || s.no_world || s.movie || (!watchdogVote && (!s.client_dialogue || s.mode != 3)))
        return {};
    __try {
        uintptr_t app{}, si{};
        const auto mod = kja::telos_return203::currentModule(app, si);
        if (!mod || !named(mod + 0x30, "001ebo")) return {};
        const auto srv = read(app, 8), ci = read(read(app, 4), 4), ig = read(ci, 0x40);
        if (!ig) return {};
        const auto id = watchdogVote ? tag(mod, "prologue") : read(ig, 0x1a8);
        const auto owner = kja_intfix02::object(srv, id);
        if (!owner || read<uint8_t>(owner, 8) != 9 || read(owner, 4) != id || !named(read(owner, 0x18), "prologue"))
            return {};
        const auto dlg = read(owner, 0x34);
        if (!dlg) {
            if (watchdogVote && queued(owner, id)) {
                const auto journal = kja_intfix02::object(srv, tag(mod, "tr_journal"));
                if (journal && read<uint8_t>(journal, 8) == 7 && !(read(journal, 0x118) & 0x100))
                    return {State::queued_intro, ig, 0};
            }
            return {};
        }
        if (read(owner, 0x54) != id || !named(read(owner, 0x1a8), "intro") || read(dlg, 4) != 23 ||
            read(dlg, 0xc) != 23 || read(dlg, 0x74) != 3 || read(dlg, 0x78) != 0xffffffff || read(dlg, 0x80) != id)
            return {};
        const auto e = read(dlg, 8) + 3 * 0x10c;
        if (read(e, 0xc) != 123741 || !named(e + 0x10, "a_video_effect") || read(e, 0x104) != 1 ||
            read(read(e, 0x108), 0x10) != 3)
            return {};
        Sample sample{State::first_entry, ig, dlg};
        if (watchdogVote || read(ig, 0xc8) != 1 || read(ig, 0xe8) != 1 || read(ig, 0xe0) || read(ig, 0xe4) ||
            read(ig, 0xec) || read(ig, 0x134) != 1 || read(ig, 0x1a8) != id || read(ig, 0x190) != (id | 0x80000000u) ||
            read(ig, 0x1a4) != read(ig, 0x190) || !read(ig, 0x138) || read(read(ig, 0x138)) || read(read(ig, 0x138), 4))
            return sample;
        const auto panel = read(ig, 0x3c);
        if (!panel || panel != read(ig, 0x40) || read(panel, 0x68) != 3 || read(panel, 0x275c) != read(ig, 0x190))
            return sample;
        sample.state = State::pending;
        const auto t3 = kja_intfix02::object(srv, s.player_id);
        const auto listeners = read(ig, 0x140), animations = read(ig, 0x174);
        const auto actions = read(owner, 0x100);
        const auto scene = read(ci, 0x18), fade = read(ig, 0x6c);
        const auto t3actions = t3 ? read(t3, 0x100) : 0;
        if (read(ig, 0xcc) == 0 && read(0xa309bc) == 0 && t3 && read(t3, 0x54) == invalid && !read(t3, 0x34) &&
            t3actions && !read(t3actions, 8) && actions && !read(actions) && !read(actions, 8) &&
            read(owner, 0x5c) == 1 && !read(e, 0x68) && read(e, 0x6c) == 1 && !read<uint8_t>(e, 0xcc) &&
            read(si, 0x1f0b4 + 0x118) == 8 && !read(ig, 0x1b8) && !read(ig, 0xf0c) && listeners &&
            read(listeners) == invalid && animations && !read(animations) && named(read(t3, 0x18), "t3m4") &&
            read(si, 0x1f0b4 + 0x3c) == s.player_id && read(ci, 0x20) == (s.player_id | 0x80000000u) && !s.cutscene &&
            !s.stunt && !s.party && !s.pause_mask && !read<uint8_t>(si, 0x10078) && !read(si, 0x10080) &&
            !read(si, 0x100b4) && !read(ci, 0x2dc) && !read(ci, 0x200) && fade && !read(fade, 0x50) && scene &&
            read(scene, 0x130) && named(read(scene, 0x134), "cut001w") && !prologue351CameraPlaying(scene))
            sample.state = State::stranded;
        return sample;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

void frame(kja_script::Sample& s, bool awake) {
    static Sample prior{};
    static bool spent = false;
    const Sample now = awake ? inspect(s, false) : Sample{};
    if (now.state != prior.state || now.dialogue != prior.dialogue || now.gui != prior.gui) {
        spent = false;
        if (now.state != State::outside)
            log("PROLOGUE351 module=001ebo dlg=intro entry=3 wait=%s",
                now.state == State::stranded  ? "empty_reply_approach_off"
                : now.state == State::pending ? "native_empty_reply"
                                              : "native_entry");
        prior = now;
        return;
    }
    if (spent || now.state != State::stranded || !kja_intfix01::qualified()) return;
    // Two identical foreground observations. Restore only the missing stock prerequisite. The next retail update sends
    // its own already staged reply.
    spent = true;
    using Set = void(__thiscall*)(uintptr_t, int);
    reinterpret_cast<Set>(kja_intfix01::set_approach)(now.gui, 1);
    s = kja_script::read();
}
}
