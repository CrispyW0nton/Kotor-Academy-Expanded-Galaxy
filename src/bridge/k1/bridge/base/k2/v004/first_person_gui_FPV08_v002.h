#pragma once
// SUPERSEDES first_person_gui_FPV08_v001.h (include one).
//  - L4 (stale JA): a keep ends with Release::stale when the newest JA block is older than KJA_STALE_MS + [kja]
//    first_person_stale_hold_ms (Config::stale_ms, Input::ja_age_ms): FPV07's "real loss" point; FPV01 then restores.
//  - M2 (pause): boundary is the order fpv01_boundary consults: a K2 GUI keep, FPV04's FP pause, the keep, FPV01's live
//    boundary; yield_to_fpv04 lets FPV04's own render paths draw a pause pressed during a keep.
//  - H1: has_lease_now / has_lease_frame detect INT04's Authority on the bridge's `control` type.
//  - L3 (frozen camera): FrozenId = camera module + area + actor.
// First person stays first person for in-range INT03/INT04 interactions and for K2's interaction GUIs and popups. Pure
// rule: no Windows, no game memory. The bridge glue is first_person_gui_native_FPV08_v001.inl; the FPV01 boundary that
// consults it is first_person_bridge_FPV08_v001.inl.
//
// Checkpoint c008-b P6.1 [C, live.log 20261006T142811]: every INT03 issue made in FP logged "FPV01 first_person off
// restored=1 handoff=1" on the same frame (LIVEDROP: KJA_SCRIPT_APPROACH), every K2 popup logged "FPV04 pause refused
// term=gui" and dropped FP, and FP came back only after the GUI closed and the DL13 resume acked.
//
// Rule (while FP is on, [kja] fpv08_gui_in_fp=1).
//  - KEEP the FP camera, the FP HUD and the body hide for an in-flight INT03/INT04 interaction (no approach longer than
//    approach_m) and for the K2 GUIs it opens or that pop up on their own: container, computer console, tutorial box,
//    message box (the "Experience Points (XP) Received" popup), and the one-liner conversation without a dialogue
//    panel. The K2 GUI draws over the FP view (K2 draws its panels after the world). JA keeps following (INT04 lease or
//    DL13).
//  - RELEASE (FPV01 restores; the K2 camera shows) for a real scene camera: cutscene/stunt (DLG01 reason 4/5)/movie/
//    load, a conversation with K2's dialogue panels (letterbox, cinematic, dialog top), the placed computer camera; for
//    the full-screen menus (Esc/options/equip/inventory/map/journal/store/upgrade/level-up/save, party selection), as
//    FPV04 already does; for an unknown modal panel (logged by vtable); for a K2 approach longer than approach_m
//    (predicted at the click from the prompt distance, or measured); Live off, not Action, focus loss, dead, JA in 3P.
//  - RETURN: after the GUI closes and the interaction ends, the keep holds through the DL13 resume / INT04 lease
//    release until FPV01's own live boundary is back (release reason=live: no FPV01 off/on pair and no 3P blip),
//    bounded by return_ms. FPV07's stale-blip hold still runs inside FPV01's live boundary.
//  - In 3P nothing changes (a keep only starts while FPV01 reports FP on), so the 3P container focus camera stays.
#include <cstdint>
#include <cmath>
#include <type_traits>
#include <utility>

namespace kja_fpv08 {
constexpr uint32_t none_id = 0x7f000000u;

enum class Gui : uint8_t {
    none,            // no K2 GUI: the interaction itself (approach, use animation, lease) or the return window
    container,       // CSWGuiContainer 0x009A77E4 (loot / "Container is Empty")
    computer,        // CSWGuiDialogComputer 0x009A7F3C (CGuiInGame +0x44 via SetConversationType(1), 0x007BFA50)
    tutorial,        // CSWGuiTutorialBox 0x009A6A5C, CSWGuiTutorial 0x009A5F4C
    popup,           // CSWGuiMessageBox 0x0099E6A4 (OK box with optional image; owns a pause; XP received)
    bark,            // server/client conversation without any dialogue panel (one-liner): no scene camera
    dialogue,        // CSWGuiDialog/Letterbox/DialogTop/Cinematic: K2's dialogue camera frames the speakers
    computer_camera, // CSWGuiDialogComputerCamera 0x009A803C: the console shows a placed camera
    cutscene,        // cutscene / stunt (DLG01 reason 4/5) / movie / loading
    menu,            // full-screen in-game menus (FPV04 hands these to native 3P on purpose)
    party,           // party selection
    other            // a modal panel with an unknown vtable
};
inline const char* gui_name(Gui g) {
    switch (g) {
        case Gui::none: return "none";
        case Gui::container: return "container";
        case Gui::computer: return "computer";
        case Gui::tutorial: return "tutorial";
        case Gui::popup: return "popup";
        case Gui::bark: return "bark";
        case Gui::dialogue: return "dialogue";
        case Gui::computer_camera: return "computer_camera";
        case Gui::cutscene: return "cutscene";
        case Gui::menu: return "menu";
        case Gui::party: return "party";
        case Gui::other: return "other";
    }
    return "?";
}
inline bool keepable(Gui g) {
    return g == Gui::none || g == Gui::container || g == Gui::computer || g == Gui::tutorial || g == Gui::popup ||
           g == Gui::bark;
}

// Panel vtables.
enum class Panel : uint8_t {
    unknown,
    ignore,
    container,
    computer,
    computer_camera,
    tutorial,
    popup,
    dialogue,
    menu,
    party
};
struct VtableRow {
    uint32_t vtable;
    Panel panel;
    const char* name;
};
inline constexpr VtableRow vtables[] = {
    {0x009A77E4u, Panel::container, "CSWGuiContainer"},
    {0x009A7F3Cu, Panel::computer, "CSWGuiDialogComputer"},
    {0x009A803Cu, Panel::computer_camera, "CSWGuiDialogComputerCamera"},
    {0x009A6A5Cu, Panel::tutorial, "CSWGuiTutorialBox"},
    {0x009A5F4Cu, Panel::tutorial, "CSWGuiTutorial"},
    {0x0099E6A4u, Panel::popup, "CSWGuiMessageBox"},
    {0x009A7C24u, Panel::dialogue, "CSWGuiDialog"},
    {0x009A7CBCu, Panel::dialogue, "CSWGuiDialogLetterbox"},
    {0x009A7D3Cu, Panel::dialogue, "CSWGuiDialogTop"},
    {0x009A7DCCu, Panel::dialogue, "CSWGuiDialogCinematic"},
    {0x009A6EE4u, Panel::party, "CSWGuiPartySelection"},
    {0x0099E454u, Panel::menu, "CSWGuiInGameMenu"},
    {0x009A701Cu, Panel::menu, "CSWGuiInGameOptions"},
    {0x009A7624u, Panel::menu, "CSWGuiInGameEquip"},
    {0x009A72ACu, Panel::menu, "CSWGuiInGameInventory"},
    {0x009A714Cu, Panel::menu, "CSWGuiInGameAbilities"},
    {0x009A3E7Cu, Panel::menu, "CSWGuiInGameCharacter"},
    {0x009A24DCu, Panel::menu, "CSWGuiInGameJournal"},
    {0x009A67ECu, Panel::menu, "CSWGuiInGameMap"},
    {0x009A69B4u, Panel::menu, "CSWGuiInGameGalaxyMap"},
    {0x0099E5ECu, Panel::menu, "CSWGuiInGameMessages"},
    {0x009A3FBCu, Panel::menu, "CSWGuiSaveLoad"},
    {0x009A42C4u, Panel::menu, "CSWGuiSaveNamePanel"},
    {0x009A79B4u, Panel::menu, "CSWGuiStore"},
    {0x009A88A4u, Panel::menu, "CSWGuiUpgrade"},
    {0x009A86CCu, Panel::menu, "CSWGuiUpgradeSelection"},
    {0x009A876Cu, Panel::menu, "CSWGuiUpgradeItemSelect"},
    {0x009A8B4Cu, Panel::menu, "CSWGuiCreateItem"},
    {0x009A83C4u, Panel::menu, "CSWGuiCreateItemMenu"},
    {0x009A8CBCu, Panel::menu, "CSWGuiCreateMedicalItem"},
    {0x009A8DA4u, Panel::menu, "CSWGuiSwoopUpgrade"},
    {0x009AA1ACu, Panel::menu, "CSWGuiLevelUpPanel"},
    {0x009A8EE4u, Panel::menu, "CSWGuiInGameGameplay"},
    {0x009A8FCCu, Panel::menu, "CSWGuiInGameAutoPause"},
    {0x009A9EA4u, Panel::menu, "CSWGuiInGameOptKeyMappings"},
    {0x009A183Cu, Panel::menu, "CSWGuiOptionsMain"},
    {0x009A7BACu, Panel::menu, "CSWGuiInGamePause"},
    {0x009A7A74u, Panel::menu, "CSWGuiInGameAreaTransition"},
    {0x009A7AECu, Panel::menu, "CSWGuiInGameSoloModeQuery"},
    {0x009A65C4u, Panel::menu, "CSWGuiInGameCredits"},
    {0x009A614Cu, Panel::menu, "CSWGuiPazaakStart"},
    {0x009A6404u, Panel::menu, "CSWGuiPazaakGame"},
    {0x009A6034u, Panel::menu, "CSWGuiWagerPopup"},
    {0x009A80ECu, Panel::ignore, "CSWGuiBarkBubble"}, // non-modal bark text: the world keeps running
};
inline const VtableRow* find_vtable(uint32_t vt) {
    for (const auto& r : vtables)
        if (r.vtable == vt) return &r;
    return nullptr;
}

// One sample of K2's GUI state: the live panel list (manager +0x88/+0x8C, the list kja_script::read walks) and the
// DLG01 script terms. Filled by the bridge glue; built by hand in the tests.
struct Panels {
    bool container = false, computer = false, computer_camera = false, tutorial = false, popup = false,
         dialogue = false, menu = false, party = false;
    uint32_t unknown_modal = 0; // vtable of the first modal panel no row names (0 = none)
    uint32_t seen_vt[8]{};
    bool seen_modal[8]{};
    unsigned count = 0, modal = 0;
    void add(uint32_t vt, bool modal_flag) {
        if (count < 8) {
            seen_vt[count] = vt;
            seen_modal[count] = modal_flag;
        }
        ++count;
        if (modal_flag) ++modal;
        const VtableRow* r = find_vtable(vt);
        if (!r) {
            if (modal_flag && !unknown_modal) unknown_modal = vt ? vt : 1u;
            return;
        }
        switch (r->panel) {
            case Panel::container: container = true; break;
            case Panel::computer: computer = true; break;
            case Panel::computer_camera: computer_camera = true; break;
            case Panel::tutorial: tutorial = true; break;
            case Panel::popup: popup = true; break;
            case Panel::dialogue: dialogue = true; break;
            case Panel::menu: menu = true; break;
            case Panel::party: party = true; break;
            default: break;
        }
    }
};
// minigame = client input context 1 (client internal +0x9C, 007B3050): swoop/turret, K2's own camera.
struct Script {
    bool loading = false, movie = false, cutscene = false, stunt = false, minigame = false, party = false,
         server_dialogue = false, client_dialogue = false;
};
// Priority: a scene camera, then menus, then unknown modal panels, then the keepable GUIs.
inline Gui resolve(const Panels& p, const Script& s) {
    if (s.loading || s.movie || s.cutscene || s.stunt || s.minigame) return Gui::cutscene;
    if (p.dialogue) return Gui::dialogue;
    if (p.computer_camera) return Gui::computer_camera;
    if (p.party || s.party) return Gui::party;
    if (p.menu) return Gui::menu;
    if (p.unknown_modal) return Gui::other;
    if (p.computer) return Gui::computer;
    if (p.container) return Gui::container;
    if (p.tutorial) return Gui::tutorial;
    if (p.popup) return Gui::popup;
    if (s.server_dialogue || s.client_dialogue) return Gui::bark;
    return Gui::none;
}

enum class Release : uint8_t {
    none,
    disabled,
    live,
    live_off,
    not_action,
    focus,
    dead,
    fp_off,
    fault,
    cutscene,
    dialogue,
    computer_camera,
    menu,
    party,
    other_gui,
    approach,
    return_timeout,
    render,
    stale
};
constexpr unsigned release_count = 19;
inline const char* release_name(Release r) {
    switch (r) {
        case Release::none: return "none";
        case Release::disabled: return "disabled";
        case Release::live: return "live";
        case Release::live_off: return "live_off";
        case Release::not_action: return "not_action";
        case Release::focus: return "focus";
        case Release::dead: return "dead";
        case Release::fp_off: return "fp_off";
        case Release::fault: return "fault";
        case Release::cutscene: return "cutscene";
        case Release::dialogue: return "dialogue";
        case Release::computer_camera: return "computer_camera";
        case Release::menu: return "menu";
        case Release::party: return "party";
        case Release::other_gui: return "other_gui";
        case Release::approach: return "approach";
        case Release::return_timeout: return "return_timeout";
        case Release::render: return "render";
        case Release::stale: return "stale";
    }
    return "?";
}

struct Config {
    bool approach_release = true, resume_keep = false;
    uint32_t blip_frames = 0;
    bool enabled = true;     // [kja] fpv08_gui_in_fp (0 = the c009 behaviour: every GUI/approach hands FP to K2's 3P)
    float approach_m = 1.5f; // [kja] fpv08_approach_m: a K2 approach longer than this keeps K2's 3P camera
    float reach_m =
        1.0f; // [kja] fpv08_reach_m: K2 use reach for the click-time prediction (dist - reach) [I, c008 log]
    uint32_t return_ms =
        2000; // [kja] fpv08_return_ms: GUI closed, interaction over, FPV01 live not back yet (DL13 ack/fallback)
    uint32_t render_grace = 3; // frames a keep may go without an FP render before it releases (reason=render)
    float stale_ms = 500.f;
};

struct Input {
    uint32_t frame = 0;
    bool blip = false, owed = false, resume = false;
    uint64_t now_ms = 0;
    bool fp_on = false;   // FPV01 reports FP on (its on/off edge state) at this frame
    bool live_fp = false; // FPV01's own live boundary holds (Live active, JA owns, no GUI, fresh, FP)
    bool requested = false, action = false, foreground = false, alive = false, fault = false;
    bool ja_third_person = false; // a fresh JA block says THIRD_PERSON: the player left FP
    bool paused = false;          // raw client pause mask != 0
    float ja_age_ms = 0.f;        // INFINITY or NaN = no block
    bool interacting = false;     // INT03/INT04 hold in flight this frame (head: INT03 frame; c009: INT04 flow frame)
    uint32_t target = none_id;    // interaction target (server id) for the log
    float predicted_m = NAN;      // click-time K2 approach prediction (prompt dist - reach_m); NaN = unknown
    float moved_m = 0.f;          // XY distance the K2 body moved since the interaction began
    Gui gui = Gui::none;
    uint32_t unrendered = 0; // frames since the last FP render on the keep path (0 = rendered last frame)
};

enum class Edge : uint8_t { none, keep, kind, release };
struct Keeper {
    bool keeping = false;
    Gui kind = Gui::none;
    uint32_t obj = none_id;
    uint64_t since = 0, last_reason = 0;
    uint32_t since_frame = 0;
    bool blipping = false;
    Release last_release = Release::none;
    Edge last_edge = Edge::none;
    uint32_t keeps = 0, kinds = 0, releases = 0, returns = 0; // returns = releases with reason=live (the seamless end)
    uint32_t by_reason[release_count]{};
    uint64_t held_ms(uint64_t now) const { return now >= since ? now - since : 0; }
    void end(Release r, const Input& in) {
        keeping = false;
        last_release = r;
        ++releases;
        if (r == Release::live) ++returns;
        if (unsigned(r) < release_count) ++by_reason[unsigned(r)];
        (void)in;
    }
    static bool approach_over(const Input& in, const Config& c) {
        return c.approach_release && in.interacting &&
               ((std::isfinite(in.predicted_m) && in.predicted_m > c.approach_m) || in.moved_m > c.approach_m);
    }
    // A term that ends a keep and prevents one from starting.
    static Release term(const Input& in, const Config& c) {
        if (!c.enabled) return Release::disabled;
        if (!in.requested) return Release::live_off;
        if (!in.action) return Release::not_action;
        if (in.fault) return Release::fault;
        if (!(in.ja_age_ms <= c.stale_ms)) return Release::stale;
        if (!in.foreground) return Release::focus;
        if (!in.alive) return Release::dead;
        if (in.ja_third_person) return Release::fp_off;
        switch (in.gui) {
            case Gui::cutscene: return Release::cutscene;
            case Gui::dialogue: return Release::dialogue;
            case Gui::computer_camera: return Release::computer_camera;
            case Gui::menu: return Release::menu;
            case Gui::party: return Release::party;
            case Gui::other: return Release::other_gui;
            default: break;
        }
        if (approach_over(in, c)) return Release::approach;
        return Release::none;
    }
    // A reason to keep FP this frame (beside the return window).
    bool reason(const Input& in) const {
        return in.interacting || in.resume || (in.gui != Gui::none && keepable(in.gui)) || (keeping && in.paused);
    }
    Edge step(const Input& in, const Config& c) {
        last_edge = Edge::none;
        if (keeping) {
            if (in.live_fp) {
                end(Release::live, in);
                return last_edge = Edge::release;
            }
            const Release t = term(in, c);
            if (t != Release::none) {
                end(t, in);
                return last_edge = Edge::release;
            }
            if (in.unrendered > c.render_grace) {
                end(Release::render, in);
                return last_edge = Edge::release;
            }
            if (blipping && reason(in)) blipping = false;
            if (blipping && in.frame - since_frame > c.blip_frames) {
                end(Release::return_timeout, in);
                return last_edge = Edge::release;
            }
            if (reason(in) || (blipping && in.frame - since_frame <= c.blip_frames)) {
                last_reason = in.now_ms;
                if (in.interacting && in.target != none_id) obj = in.target;
                if (in.gui != Gui::none && in.gui != kind) {
                    kind = in.gui;
                    ++kinds;
                    return last_edge = Edge::kind;
                }
                return Edge::none;
            }
            if (in.now_ms >= last_reason && in.now_ms - last_reason > c.return_ms) {
                end(Release::return_timeout, in);
                return last_edge = Edge::release;
            }
            return Edge::
                none; // return window: GUI closed, waiting for FPV01's live boundary (DL13 ack / lease release)
        }
        // Start only on the frame FPV01 loses its live boundary while FP is still on, with a reason and no term.
        const bool blip = in.blip && c.blip_frames && in.fp_on && in.gui == Gui::none && !in.interacting;
        if (!(in.fp_on || (c.resume_keep && in.owed)) || in.live_fp || (!reason(in) && !blip) ||
            term(in, c) != Release::none)
            return Edge::none;
        blipping = blip;
        since_frame = in.frame;
        keeping = true;
        kind = in.gui;
        obj = in.interacting ? in.target : none_id;
        since = last_reason = in.now_ms;
        ++keeps;
        return last_edge = Edge::keep;
    }
};
// M2: the order fpv01_boundary consults its sources. A K2 GUI over FP first (FPV04 would refuse that pause with
// term=gui), then FPV04's FP pause (a pause pressed during an in-range interaction or in the return window is a real
// FPV04 pause: PAUSE02 keeps its FP mouse policy, the full native HUD shows, the hold path keeps the arms in JA's
// pose), then the keep, then FPV01's live boundary. The callables run lazily, in that order (fpv03_paused has side
// effects).
enum class Source : uint8_t { none, gui, pause, keep, live };
inline const char* source_name(Source s) {
    switch (s) {
        case Source::none: return "none";
        case Source::gui: return "gui";
        case Source::pause: return "pause";
        case Source::keep: return "keep";
        case Source::live: return "live";
    }
    return "?";
}
template <class Paused, class Live> Source boundary(bool gui_open, Paused&& paused, bool keep, Live&& live) {
    if (gui_open) return Source::gui;
    if (paused()) return Source::pause;
    if (keep) return Source::keep;
    return live() ? Source::live : Source::none;
}
// M2: FPV08's live render steps aside while FPV04's FP pause holds (or bridges the unpause) AND the bridge path that
// renders it runs this frame (INT04's lease block, or the hold path after takeover); otherwise FPV08 renders the FP
// camera itself and stamps FPV04's render frame, so FPV04's render grace (L-a) never drops a pause FPV08 is drawing.
inline bool yield_to_fpv04(bool holding, bool resuming, bool fpv04_path) {
    return (holding || resuming) && fpv04_path;
}
// H1: INT04's Authority (lease_now, lease_frame) is detected on the type of the bridge's `control`, not through the
// KJA_INTERACT_FLOW_INT04 macro (DOORBASH01 includes interact_flow_INT04_v001.h, which defines it even without INT04).
template <class A, class = void> struct has_lease_now : std::false_type {};
template <class A>
struct has_lease_now<A, std::void_t<decltype(std::declval<const A&>().lease_now())>> : std::true_type {};
template <class A, class = void> struct has_lease_frame : std::false_type {};
template <class A>
struct has_lease_frame<A, std::void_t<decltype(std::declval<const A&>().lease_frame)>> : std::true_type {};
// L3: what the frozen FP block belongs to. A keep draws it only for the same camera module, area and actor (an area
// load can reuse the module address).
struct FrozenId {
    uintptr_t module = 0;
    uint32_t area = 0, actor = 0;
    bool same(const FrozenId& o) const {
        return module != 0 && module == o.module && area == o.area && actor == o.actor;
    }
};
}
