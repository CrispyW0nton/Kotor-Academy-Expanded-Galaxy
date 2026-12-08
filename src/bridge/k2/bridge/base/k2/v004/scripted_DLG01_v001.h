#pragma once
#include "../../protocol/kja_scripted_DLG01_v001.h"
#include <windows.h>
#include "engine13s_native_v001.h"

namespace kja_script {
// Native evidence: research/dlg01_v001. Values only; no object pointer escapes read.
struct Sample {
    bool fault = false, no_world = false, server_dialogue = false, client_dialogue = false;
    bool approach = false, cutscene = false, stunt = false, movie = false, party = false;
    bool gui = false, pause = false, loading = false;
    uint32_t player_id = 0x7f000000u, mode = 0, panel_count = 0;
    uint8_t pause_mask = 0;
    bool auto_pause = false;
};
inline bool scripted_pause(uint8_t mask) {
    return (mask & uint8_t(~2u)) != 0;
}
inline uint32_t reason(const Sample& s, bool player_valid) {
    if (s.fault) return KJA_SCRIPT_READ_FAULT;
    if (s.loading) return KJA_SCRIPT_LOADING;
    if (s.movie) return KJA_SCRIPT_MOVIE;
    if (s.stunt) return KJA_SCRIPT_STUNT;
    if (s.cutscene) return KJA_SCRIPT_CUTSCENE;
    if (s.server_dialogue) return KJA_SCRIPT_SERVER_DIALOGUE;
    if (s.client_dialogue) return KJA_SCRIPT_CLIENT_DIALOGUE;
    if (s.approach) return KJA_SCRIPT_APPROACH;
    if (s.party) return KJA_SCRIPT_PARTY;
    if (s.pause) return KJA_SCRIPT_PAUSE;
    if (s.gui) return KJA_SCRIPT_GUI;
    if (s.no_world || !player_valid) return KJA_SCRIPT_NO_PLAYER;
    return KJA_SCRIPT_NONE;
}
// Read at both the frame hook and immediately before native rendering/input masking. Game-thread caller only. All calls
// are getters, bounded and protected by SEH.
inline Sample read() {
    Sample s;
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
        const uintptr_t ci = client ? *reinterpret_cast<uintptr_t*>(client + 4) : 0;
        const uintptr_t ig = ci ? *reinterpret_cast<uintptr_t*>(ci + 0x40) : 0;
        if (!ci || !ig) {
            s.no_world = true;
            return s;
        }
        // 0073f750 -> client.internal+40; 007b3050: context 0/4 gameplay.
        // 1 minigame, 2 GUI, 3 dialogue. 00740020 exposes the transition gate.
        s.mode = *reinterpret_cast<uint32_t*>(ci + 0x9c);
        s.loading = *reinterpret_cast<uint32_t*>(ci + 0x288) != 0;
        // 00784420/00784440: pause mask, bit 0 player / bit 1 focus.
        // Player pause hands control to K2.
        s.pause_mask = *reinterpret_cast<const uint8_t*>(ci + 0x1cc);
        s.pause = scripted_pause(s.pause_mask);
        // 00740960 reads this separate stock autopause latch. Mask 2 alone can also
        // be a modal or a focus change and grants no permission to toggle the game.
        s.auto_pause = (s.pause_mask & 2u) && (*reinterpret_cast<const uint32_t*>(ci + 0x384) & 1u);
        s.gui = (s.mode != 0 && s.mode != 4) || *reinterpret_cast<uint32_t*>(0xa1b4e8) != 0;
        s.approach = *reinterpret_cast<uint32_t*>(ig + 0xcc) != 0; // 007ceb80, set by 0066ad10 before queueing 0x18
        s.cutscene = *reinterpret_cast<uint32_t*>(ig + 0xf0) != 0; // 007d0af0, AnimatedCut/save/movie lock
        s.client_dialogue = s.mode == 3 || *reinterpret_cast<uint32_t*>(ig + 0xc8) != 0; // 007bfb10 / 007c6a20
        s.movie = (*reinterpret_cast<uint32_t*>(ci + 0x3d8) & 8) != 0;                   // 007a0fb0 / 007b38d0
        // Exact IsMoviePlaying chain: 0069a3a0 -> 00740160 -> 00798c00 -> 0093b570 -> 006f3d90. Disassembly confirms
        // wrapper dereference.
        const uintptr_t movie_wrapper = *reinterpret_cast<uintptr_t*>(ci + 0x130);
        const uintptr_t movie_state = movie_wrapper ? *reinterpret_cast<uintptr_t*>(movie_wrapper) : 0;
        s.movie = s.movie || (movie_state && *reinterpret_cast<uint32_t*>(movie_state + 0x30) != 0);
        s.no_world = *reinterpret_cast<uintptr_t*>(ci + 0x18) == 0;
        const uintptr_t manager = *reinterpret_cast<uintptr_t*>(ci + 0x274);
        if (!manager) {
            s.no_world = true;
            return s;
        }
        // 00410890 enumerates live panels (+88/+8c), not merely allocated GUIs.
        const uintptr_t list = *reinterpret_cast<uintptr_t*>(manager + 0x88);
        const int n = *reinterpret_cast<int*>(manager + 0x8c);
        if (n < 0 || n > 128 || (n && !list)) {
            s.fault = true;
            return s;
        }
        s.panel_count = uint32_t(n);
        const uintptr_t party = *reinterpret_cast<uintptr_t*>(ig + 0x1c);
        const uintptr_t dialog = *reinterpret_cast<uintptr_t*>(ig + 0x3c);
        const uintptr_t cinematic = *reinterpret_cast<uintptr_t*>(ig + 0x44);
        const uintptr_t dialog_overlay = *reinterpret_cast<uintptr_t*>(ig + 0x48);
        const uintptr_t loading = *reinterpret_cast<uintptr_t*>(ci + 0x278);
        for (int i = 0; i < n; ++i) {
            const uintptr_t p = *reinterpret_cast<uintptr_t*>(list + 4 * i);
            if (!p) continue;
            if (kja_engine13s_native::presentation_only(ci, p)) continue;
            const uint32_t flags = *reinterpret_cast<uint32_t*>(p + 0x48);
            // Pending removal (bits 8..9) is still blocked until actually removed.
            s.gui = s.gui || (flags & 8) != 0; // 00410530 param bit 1 -> panel bit 3 (modal)
            s.party = s.party || p == party;
            s.loading = s.loading || p == loading;
            s.client_dialogue = s.client_dialogue || p == dialog || p == cinematic || p == dialog_overlay;
        }
        const uintptr_t server = app ? *reinterpret_cast<uintptr_t*>(app + 8) : 0;
        if (!server) {
            s.no_world = true;
            return s;
        }
        using Id = uint32_t(__thiscall*)(void*);
        using Object = uintptr_t(__thiscall*)(void*, uint32_t);
        using AsObject = uintptr_t(__thiscall*)(void*);
        s.player_id = reinterpret_cast<Id>(0x51c8f0)(reinterpret_cast<void*>(server));
        if (s.player_id == 0x7f000000u) return s;
        // Exact GetIsInConversation algorithm (0068b810). Cast via +10: CSWSCreature is not interchangeable with its
        // CSWSObject subobject.
        uintptr_t raw = reinterpret_cast<Object>(0x51c0a0)(reinterpret_cast<void*>(server), s.player_id);
        uintptr_t object = raw ? (*reinterpret_cast<AsObject*>(*reinterpret_cast<uintptr_t*>(raw) + 0x10))(
                                     reinterpret_cast<void*>(raw))
                               : 0;
        if (object) {
            const uint32_t owner = *reinterpret_cast<uint32_t*>(object + 0x54);
            if (owner != 0x7f000000u) {
                raw = reinterpret_cast<Object>(0x51c0a0)(reinterpret_cast<void*>(server), owner);
                const uintptr_t talker = raw ? (*reinterpret_cast<AsObject*>(*reinterpret_cast<uintptr_t*>(raw) +
                                                                             0x10))(reinterpret_cast<void*>(raw))
                                             : 0;
                s.server_dialogue = talker && *reinterpret_cast<uint32_t*>(talker + 0x54) == owner;
                const uintptr_t dlg = s.server_dialogue ? *reinterpret_cast<uintptr_t*>(talker + 0x34) : 0;
                s.stunt = dlg && *reinterpret_cast<uint32_t*>(dlg + 0x48) != 0; // 006c53f0 StuntList count
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s.fault = true;
    }
    return s;
}
}
