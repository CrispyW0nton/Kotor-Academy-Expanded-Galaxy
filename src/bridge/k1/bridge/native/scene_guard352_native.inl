// Included in the registrar after its existing scene and handoff helpers.
namespace scene352_native {
using scene352::Facts;
using scene352::Why;
constexpr uint32_t invalid = 0x7f000000u;
using Getter = uintptr_t(__thiscall*)(uintptr_t);
using Lookup = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
template <class T = uint32_t> T field(uintptr_t p, unsigned offset = 0) {
    return *reinterpret_cast<const T*>(p + offset);
}
struct Native {
    Facts facts{};
    char module[32]{};
    uintptr_t gui{}, manager{};
    bool actor_work = false;
    uint32_t subject = invalid, area_id = invalid;
};

Why pending_list(uintptr_t list, bool events) {
    if (!list) return Why::unknown;
    const unsigned count = field(list, 8);
    if (count > 512) return Why::unknown;
    const auto head = field(list), tail = field(list, 4);
    if (!count) return head || tail ? Why::unknown : Why::clear;
    if (!head || !tail || field(head) || field(tail, 4)) return Why::unknown;
    const auto record = field(head, 8);
    if (!record) return Why::unknown;
    const auto id = field(record, events ? 0x10 : 0);
    if (events && (id == 1 || id == 10)) return Why::timer;
    if (!events && (id == 0x18 || id == 0x25 || id == 30 || id == 5 || id == 48)) return Why::queue;
    return Why::unknown;
}

Why area_work(uintptr_t srv, uintptr_t area, Native& n) {
    const auto ids = field(area, 0x194), count = field(area, 0x198);
    if (!ids || !count || count > 2048) return Why::unknown;
    const auto lookup = reinterpret_cast<Lookup>(0x51c0a0);
    for (unsigned i = 0; i < count; ++i) {
        const auto id = field(ids, i * 4);
        const auto raw = lookup(srv, id);
        if (!raw) return Why::unknown;
        const auto obj = field<Getter>(field(raw), 0x10)(raw);
        if (!obj) continue; // area members can be non-CSWSObjects
        if (field(obj, 4) != id) return Why::unknown;
        const auto dlg = field(obj, 0x34);
        if (dlg || field(obj, 0x54) != invalid) {
            n.subject = id;
            if (dlg) n.facts.entry = field(dlg, 0x74);
            return Why::dialogue;
        }
        const auto actions = field(obj, 0x100);
        if (!actions) return Why::unknown;
        n.actor_work |= field(actions, 8) != 0;
        const auto q = pending_list(actions, false);
        if (q != Why::clear) {
            n.subject = id;
            return q;
        }
    }
    return Why::clear;
}

Why inspect(const kja_script::Sample& s, Native& n) {
    __try {
        if (!sblive02::heldAction || !kja_handoff_hooks::original[11] || s.fault) return Why::unknown;
        const auto app = field(0xa1b4a4);
        if (!app) return Why::loading;
        const auto cl = field(app, 4), srv = field(app, 8), loader = field(app, 0x14);
        if (!cl || !srv || !loader || field(loader) || field(loader, 0x38) || s.no_world || s.loading)
            return Why::loading;
        const auto ci = field(cl, 4), si = field(srv, 4);
        if (!ci || !si || !(n.gui = field(ci, 0x40)) || !(n.manager = field(ci, 0x274))) return Why::unknown;
        const auto mod = reinterpret_cast<Getter>(0x51bd90)(srv);
        if (!mod) return Why::loading;
        const auto tag = field<const char*>(mod, 0x5c);
        const auto len = field(mod, 0x60);
        if (!tag || !len || len > 255) return Why::unknown;
        unsigned begin = 0;
        for (unsigned i = 0; i < len && tag[i]; ++i)
            if (tag[i] == ':' || tag[i] == '/' || tag[i] == '\\') begin = i + 1;
        unsigned k = 0;
        while (begin + k < len && tag[begin + k] && tag[begin + k] != '.') {
            if (k >= 16) return Why::unknown;
            n.module[k] = tag[begin + k];
            ++k;
        }
        if (!k) return Why::unknown;
        n.facts.world.module = mod;
        n.facts.world.player = s.player_id;
        if (s.player_id == invalid) return Why::loading;
        const auto pc = reinterpret_cast<Lookup>(0x51c100)(srv, s.player_id);
        if (!pc) return Why::loading;
        const auto area = reinterpret_cast<Getter>(0x5453c0)(pc);
        if (!area) return Why::loading;
        n.facts.world.area = area;
        n.area_id = field(area, 4);
        if (field(si, 0x10080) || field(si, 0x100b4) || field(area, 0x2f8)) return Why::transition;
        if (s.movie || field(ci, 0x2dc) || field(ci, 0x200)) return Why::movie;
        const auto gui = n.gui, currentPanel = field(gui, 0x3c);
        const auto panels = field(n.manager, 0x88), count = field(n.manager, 0x8c);
        if (count > 128 || (count && !panels)) return Why::unknown;
        bool otherModal = false;
        for (unsigned j = 0; j < count; ++j) {
            const auto panel = field(panels, 4 * j);
            if (!panel) return Why::unknown;
            if (panel == field(gui, 0x6c)) {
                // Retail 007bcab0 keeps the fade panel mounted after alpha reaches zero.
                const float elapsed = field<float>(panel, 0x70), delay = field<float>(panel, 0x68);
                const float duration = field<float>(panel, 0x6c);
                if (!std::isfinite(elapsed) || !std::isfinite(delay) || !std::isfinite(duration)) return Why::unknown;
                if (field(panel, 0x50) || (elapsed >= 0 && elapsed < delay + duration)) return Why::fade;
                continue;
            }
            const bool companion =
                currentPanel && currentPanel == field(gui, 0x40) && s.mode == 3 &&
                (panel == field(gui, 0x60) || panel == field(gui, 0x64) || panel == field(gui, 0x68));
            if (panel == currentPanel && panel == field(gui, 0x40))
                n.facts.panel = panel;
            else if (!companion && (field(panel, 0x48) & 8))
                otherModal = true;
        }
        // The panel's speaker can be a placeable while T3/another creature is controlled.
        if (n.facts.panel && (s.client_dialogue || s.mode == 3)) {
            const auto clientOwner = field(currentPanel, 0x275c);
            n.facts.owner = reinterpret_cast<Lookup>(0x51c8b0)(srv, clientOwner);
            const auto raw = reinterpret_cast<Lookup>(0x51c0a0)(srv, n.facts.owner);
            const auto owner = raw ? field<Getter>(field(raw), 0x10)(raw) : 0;
            if (n.facts.owner != invalid && (!owner || field(owner, 4) != n.facts.owner)) return Why::unknown;
            if (owner && field(owner, 0x34)) {
                n.facts.entry = field(field(owner, 0x34), 0x74);
                return Why::dialogue;
            }
        }
        if (s.stunt) return Why::stunt;
        if (s.cutscene || field(gui, 0xd8)) return Why::cutscene;
        if (!foreground()) return Why::focus;
        if (s.pause || field<uint8_t>(ci, 0x1cc) || field<uint8_t>(si, 0x10078)) return Why::paused;
        if (s.party || otherModal) return Why::modal;
        if (!kja_trig01_native::Retail{}.vm_idle()) return Why::vm;
        const auto ai = field(si, 0x10044);
        if (!ai) return Why::unknown;
        const auto events = field(ai, 0x54);
        if (s.approach) return Why::approach;
        const auto queued = pending_list(events, true);
        if (queued != Why::clear) return queued;
        const auto actors = area_work(srv, area, n);
        if (actors != Why::clear) return actors;
        if (s.server_dialogue || s.client_dialogue || n.facts.panel) {
            // Recover only an abandoned ordinary dialogue surface. An existing stream, queued event, reply, camera
            // participant, modal, or native owner vetoes.
            n.facts.orphan = n.facts.owner != invalid && n.facts.panel && currentPanel == field(gui, 0x40) &&
                             s.mode == 3 && !s.server_dialogue && !n.actor_work && !field(events, 8) &&
                             !field(gui, 0xffc) && !field(gui, 0xf30) && !field(gui, 0xf34) && !field(gui, 0xf20) &&
                             !field(gui, 0xef4) && !field(gui, 0xe8) && !field(gui, 0xe4) && !field(gui, 0x130) &&
                             !field(gui, 0x134) && !field(gui, 0x1ac) && field(gui, 0x190) == invalid &&
                             field(gui, 0x194) == invalid && field(gui, 0x1a4) == invalid &&
                             field(gui, 0x1a8) == invalid && field(gui, 0xf84) == invalid && field(gui, 0x128) != 0;
            return Why::dialogue;
        }
        return s.gui ? Why::modal : Why::clear;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return Why::unknown;
    }
}

scene352::Guard gate;
bool reading = false;
char last_module[32]{};
uint32_t last_area = invalid;
void close_if_same(const Native& before) {
    Native again;
    auto s = kja_script::read();
    again.facts.reason = inspect(s, again);
    const auto& a = again.facts;
    if (!a.orphan || a.world != before.facts.world || a.panel != before.facts.panel || a.owner != before.facts.owner ||
        a.entry != before.facts.entry) {
        gate.attempted = false;
        gate.timing_orphan = false;
        return;
    }
    log("SCENEGUARD352 module=%s visit=%u entry=%u wait=orphan-20s action=native-close", again.module, gate.visit,
        a.entry);
    gate.recovering = true;
    __try {
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x7c6a20)(again.gui);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("SCENEGUARD352 orphan-close fault");
    }
    gate.recovering = false;
}

void observe(bool native_input_down = false) {
    if (reading || !native_enabled || failed || GetCurrentThreadId() != game_thread) return;
    reading = true;
    Native n;
    const auto s = kja_script::read();
    n.facts.reason = inspect(s, n);
    static Why reported_why = Why::unknown;
    static uint32_t reported_scene = ~0u, reported_entry = ~0u, reported_owner = ~0u, reported_subject = ~0u;
    if (gate.held() && native_input_down && n.facts.reason == Why::clear) n.facts.reason = Why::native_input;
    const bool recover = gate.update(n.facts, GetTickCount64());
    last_area = n.area_id;
    if (n.module[0]) strcpy_s(last_module, n.module);
    if (reported_scene != gate.scene || reported_why != gate.reason || reported_entry != gate.entry ||
        reported_owner != gate.owner || reported_subject != n.subject)
        log("SCENEGUARD352 module=%s visit=%u scene=%u entry=%u owner=%08x subject=%08x wait=%s",
            n.module[0] ? n.module : "<loading>", gate.visit, gate.scene, gate.entry, gate.owner, n.subject,
            scene352::name(gate.reason));
    reported_scene = gate.scene;
    reported_why = gate.reason;
    reported_entry = gate.entry;
    reported_owner = gate.owner;
    reported_subject = n.subject;
    if (recover) close_if_same(n);
    reading = false;
}
}
