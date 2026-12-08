// Acquisition-only producer. Does NOT authorize/pay/dispatch a Force cast.
#pragma once
#include "jump_runtime_VERT01_v001.h"
#include "../../protocol/kja_force_FP02_v001.h"
#include "../../protocol/kja_feats_FEATS02_v001.h"
namespace kja_fp02 {
struct Gate {
    bool enabled = false, failed = false;
    bool (*lockout)() = nullptr; // K2 no-Force duel rules -> no ranks, no jump rank, no throw
    HANDLE handle = nullptr;
    kja_force::Shared* shared = nullptr;
    bool open() {
        if (shared) return true;
        char name[128] = KJA_FORCE_NAME, suffix[48]{};
        DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n >= sizeof(suffix)) {
            failed = true;
            return false;
        }
        for (DWORD i = 0; i < n; ++i)
            if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                  (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_')) {
                failed = true;
                return false;
            }
        if (n) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(*shared), name);
        if (!handle) return false;
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(handle);
            handle = nullptr;
            failed = true;
            return false;
        }
        shared = (kja_force::Shared*)switch08::ipc::map_slot(handle, shared, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(*shared),
                                                             "force_gate_FP02_v002.h:24", [this] { return open(); });
        if (!shared) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        memset(shared, 0, sizeof(*shared));
        shared->version = KJA_FORCE_VERSION;
        shared->size = sizeof(*shared);
        MemoryBarrier();
        shared->magic = KJA_FORCE_MAGIC;
        return true;
    }
    void tick(const kja_k2_block& input, const kja_cb_native::Runtime& combat, DWORD thread,
              const kja_vert::Runtime& vertical) {
        if ((!enabled && !vertical.enabled) || failed || GetCurrentThreadId() != thread || !open()) return;
        kja_force::Request r{};
        r.frame = input.frame;
        r.qpc = kja_cb::now();
        uint32_t acro = 0;
        r.epoch = combat.state.host_epoch;
        r.actor = combat.state.player_id;
        r.actor_generation = r.epoch;
        if (vertical.enabled && vertical.actor.valid) {
            r.actor = vertical.actor.id;
            r.epoch = vertical.epoch;
            r.actor_generation = r.epoch;
        }
        // Do not cache acquisition across frame/party/epoch changes; no pointer escapes SEH.
        __try {
            if (enabled && (combat.state.flags & KJA_CB_ENABLED) && combat.state.player_hp > 0 &&
                input.combat_mode == KJA_COMBAT_ACTION && input.player_owner == KJA_OWNER_JA &&
                !(input.flags & KJA_K2_GUI_OPEN)) {
                uintptr_t srv = kja_cb_native::server(), p = kja_cb_native::creature(srv, r.actor);
                uintptr_t stats = p ? kja_cb_native::field<uintptr_t>(p, 0x1198) : 0;
                if (stats) {
                    using Has = int(__thiscall*)(uintptr_t, uint8_t, uint32_t, int);
                    for (uint32_t id : {4u, 49u})
                        if (!kja_force::lookup(id)->disabled && reinterpret_cast<Has>(0x6bd9c0)(stats, 0, id, 0))
                            r.known[id / 32] |= 1u << (id % 32);
                    kja_loadout gear{};
                    kja_get_loadout(&input, &gear);
                    auto saber = [](uint32_t c) { return c == KJA_W_SABER || c == KJA_W_SHORT || c == KJA_W_STAFF; };
                    if (kja_valid_loadout(&gear) && gear.player_id == r.actor &&
                        (saber(gear.right.weapon_class) || saber(gear.left.weapon_class)))
                        r.item_mask = 0x40;
                    r.flags = kja_force::Enabled; // NEVER NativeValidated or CostCommitted.
                }
            }
            if (vertical.enabled && !vertical.failed && vertical.shared && vertical.actor.valid &&
                vertical.actor.alive && input.player_owner == KJA_OWNER_JA && (input.flags & KJA_K2_PASSTHROUGH) &&
                !(input.flags & KJA_K2_GUI_OPEN)) {
                r.flags |= kja_force::Enabled;
                r.jump_rank = vertical.rank;
                acro = vertical.acro;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            r.jump_rank = 0;
            r.flags = 0;
            acro = 0;
            memset(r.known, 0, sizeof(r.known));
            failed = true;
        }
        if (lockout && lockout()) {
            r.jump_rank = 0;
            r.item_mask = 0;
            memset(r.known, 0, sizeof(r.known));
        } // Enabled stays (JA keeps the regular jump)
        // Always mark the level (0 when there is no Force Jump), so a WALLACRO01 JA never falls back to the stock
        // FP_LEVITATION tie while this bridge is the producer. Spare flag bits; Request ABI unchanged.
        r.flags = kja_acro::pack(r.flags, r.jump_rank ? acro : 0u);
        // The feat bits ride beside the WALLACRO01 level; strikes/advanced drop whenever the jump rank was zeroed
        // (lockout, fault, not passthrough).
        r.flags = kja_feats02::merge(r.flags, (r.flags & kja_force::Enabled) ? vertical.feats02_bits : 0u, r.jump_rank);
        auto* seq = (volatile LONG*)&shared->k2.seq;
        InterlockedIncrement(seq);
        MemoryBarrier();
        memcpy((char*)&shared->k2 + 4, (char*)&r + 4, sizeof(r) - 4);
        MemoryBarrier();
        InterlockedIncrement(seq);
    }
};
}
