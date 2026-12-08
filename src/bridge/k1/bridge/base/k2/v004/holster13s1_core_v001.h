#pragma once
// Kotor Academy sheathing: when a weapon is out, and for how long. No inventory, attack resolution, damage, native
// addresses, or platform APIs.
#include <cstdint>
#include <cmath>
#include "fpcut01_resume_v001.h"
namespace kja_h13 {
enum class Sheath : uint32_t { Fight, Holstered, Lit, Holstering, Drawn };
inline const char* name(Sheath s) {
    switch (s) {
        case Sheath::Holstered: return "Holstered";
        case Sheath::Lit: return "Lit";
        case Sheath::Holstering: return "Holstering";
        case Sheath::Drawn: return "Drawn";
        default: return "Fight";
    }
}
enum class Choice : uint8_t { Automatic, Away, Drawn };
constexpr unsigned roster_slots = 12;
constexpr unsigned save_slots = roster_slots + 1; // original PC, then the native cached roster indexes
constexpr const char* save_global = "KJA_HOLSTER_AWAY";
struct Saved {
    Choice choice[save_slots]{};
    constexpr bool decode(const char* text) {
        Saved next{};
        if (text[0]) {
            if (text[0] != '1' || text[1] != ':') return false;
            for (unsigned i = 0; i < save_slots; ++i) {
                const char c = text[i + 2];
                if (c < '0' || c > '2') return false;
                next.choice[i] = Choice(c - '0');
            }
            if (text[save_slots + 2]) return false;
        }
        *this = next;
        return true;
    }
    constexpr void encode(char (&text)[33]) const {
        text[0] = '1';
        text[1] = ':';
        for (unsigned i = 0; i < save_slots; ++i) text[i + 2] = char('0' + uint8_t(choice[i]));
        text[save_slots + 2] = 0;
    }
};
struct SaveJournal {
    Saved state;
    uint32_t pending = 0;
    bool loaded = false;
    constexpr bool restore(const char* text) {
        Saved prior{};
        if (!prior.decode(text)) return false;
        for (unsigned n = 0; n < save_slots; ++n)
            if (!(pending & (1u << n))) state.choice[n] = prior.choice[n];
        loaded = true;
        return true;
    }
    constexpr void choose(unsigned slot, Choice choice) {
        state.choice[slot] = choice;
        pending |= 1u << slot;
    }
};
constexpr bool initial_draw(Choice choice, bool combat) {
    return choice == Choice::Drawn || (choice == Choice::Automatic && combat);
}
// An undrawn primary click belongs to native interaction, including a refusal. An alternate press is combat only if it
// started in an actionable context.
struct AttackInput {
    bool alt_down = false;
    constexpr bool step(bool primary, bool alt, bool actionable, bool drawn) {
        const bool alt_edge = alt && !alt_down;
        alt_down = alt;
        return actionable && ((drawn && (primary || alt)) || (!primary && alt_edge));
    }
};
struct Input {
    uint32_t actor = 0, area = 0, right = 0, left = 0;
    uint64_t now = 0;
    uint32_t frame = 0;
    bool controlled = false, combat = false, attack = false, toggle = false, draw = false;
    bool scene = false, restricted = false, busy = false, paused = false, valid = true;
    bool suspended = false, incoming = false;
    Choice seed = Choice::Automatic;
    bool resume_ranged = false, resume_wait = false;
    kja_fpcut01::Scene cinematic = kja_fpcut01::Scene::none;
};
struct State {
    uint32_t actor = 0, area = 0, right = 0, left = 0, serial = 0;
    Sheath sheath = Sheath::Fight;
    Choice choice = Choice::Automatic;
    uint64_t until = 0, transition = 0, last = 0;
    uint64_t away_at = 0;                          // Game-clock ms of the last holster key
    static constexpr uint64_t busy_wait_ms = 1000; // Longest wait for a running move before the weapon goes away
    bool initialized = false, drawn = false, controlled = false;
    const char* reason = "init";
    kja_fpcut01::DrawContinuity cinematic_draw;
    static constexpr uint64_t stay_ready_ms = 8000; // how long a fight keeps the weapon out
    // Kotor Academy's own rule set: one wish per step, taken from the strongest cause present. Clocks are the caller's
    // pause-stopped game clock in milliseconds.
    constexpr bool same_body(const Input& i) const {
        return initialized && actor == i.actor && area == i.area && i.now >= last;
    }
    constexpr void adopt(const Input& i) {
        *this = State{};
        initialized = true;
        actor = i.actor;
        area = i.area;
        right = i.right;
        left = i.left;
        choice = i.seed;
    }
    constexpr void ready_until(uint64_t now) { until = now + stay_ready_ms; }
    constexpr void step(const Input& i) {
        if (!i.valid) return;
        const bool fresh = !same_body(i);
        if (fresh) adopt(i);
        const bool gear = right != i.right || left != i.left;
        const bool was = drawn;
        const bool continuing = !fresh && !gear && controlled && i.controlled;
        if (gear && cinematic_draw.pending != kja_fpcut01::Scene::none) {
            choice = Choice::Automatic;
            until = 0;
        } // what was remembered belonged to the old gear
        right = i.right;
        left = i.left;
        controlled = i.controlled;
        last = i.now;
        const bool blocked = i.scene || i.restricted;
        const bool free = !(blocked || i.paused || i.suspended);
        reason = fresh ? "spawn" : "hold";
        if (i.incoming || (free && i.attack)) { // being attacked, or attacking: always ready
            if (choice == Choice::Away) choice = Choice::Automatic;
            ready_until(i.now);
            reason = i.incoming ? "incoming" : "attack";
        } else if (free) {
            if (i.combat || (gear && choice == Choice::Automatic)) ready_until(i.now);
            const bool asked = i.controlled && (i.draw || i.toggle);
            if (asked) {
                const bool put_away_now =
                    choice == Choice::Away || (choice == Choice::Automatic && !i.combat && until <= i.now);
                choice = (i.draw || put_away_now) ? Choice::Drawn : Choice::Away;
                reason = choice == Choice::Drawn ? "draw_key" : "holster_key";
                if (choice == Choice::Away) away_at = i.now;
            } else if (gear)
                reason = "weapon_change";
        }
        const bool back = cinematic_draw.step(i.cinematic, continuing, i.resume_ranged, was, choice == Choice::Drawn,
                                              free && !i.resume_wait, choice == Choice::Away || i.toggle || i.draw,
                                              i.now, until, i.frame);
        bool want = was;
        if (blocked) {
            want = false;
            reason = i.scene ? "scene" : "restrict";
        } else if (fresh || free || i.incoming || !i.paused)
            want = back || initial_draw(choice, (free && i.combat) || until > i.now);
        if (back) reason = "scene_resume";
        // A busy source that never cleared held Holstering for good (4 of 4 presses). Let a running move finish, but
        // for at most busy_wait_ms.
        if (!blocked && was && i.busy && choice == Choice::Away) {
            if (i.now < away_at + busy_wait_ms)
                want = true;
            else if (want != was)
                reason = "busy_timeout";
        }
        if (cinematic_draw.pending != kja_fpcut01::Scene::none) want = false;
        switch (choice) {
            case Choice::Drawn: sheath = Sheath::Drawn; break;
            case Choice::Away: sheath = want ? Sheath::Holstering : Sheath::Holstered; break;
            default: sheath = Sheath::Fight;
        }
        drawn = want;
        if (want != was) {
            transition = i.now;
            serial = serial + 1 ? serial + 1 : 1;
        }
    }
};
// Buffered native input can contain a complete press/release between frames. A key held across UI/focus boundaries is
// drained, never replayed later.
struct Key {
    bool down = false, claimed = false, pending = false;
    bool event(bool pressed, bool eligible) {
        if (!pressed) {
            bool swallow = claimed;
            down = claimed = false;
            return swallow;
        }
        if (down) return claimed;
        down = true;
        claimed = eligible;
        if (eligible) pending = true;
        return claimed;
    }
    bool take(bool eligible) {
        bool out = pending && eligible;
        pending = false;
        return out;
    }
};
enum class Place : uint32_t { None, Hip, Thigh, Back, Staff, BackGun };
inline Place place(uint32_t cls, uint32_t base) {
    if (base == 109) return Place::None; // the cannon built into the Basilisk
    if (base == 1) return Place::Hip;    // stun baton
    static constexpr Place by_class[] = {Place::None,    Place::Hip,     Place::Hip,    Place::Hip,
                                         Place::Back,    Place::Staff,   Place::Hip,    Place::BackGun,
                                         Place::BackGun, Place::BackGun, Place::BackGun};
    return cls < sizeof(by_class) / sizeof(by_class[0]) ? by_class[cls] : Place::None;
}
}
