#pragma once
#include "jump_config_VERT01_v001.h"
#include "vertical_native_VERT01_v001.h"
#include <fstream>
namespace kja_vert {
struct Runtime {
    bool enabled = false, failed = false;
    uint32_t epoch = 0, rank = 0, force_user_base_rank = 1;
    // JKA acrobatics level (wall run/flips/wall jump), separate from the Force Jump height rank.
    uint32_t acro = 0, force_user_acro_base = kja_acro::default_base;
    kja_acro::Caps acro_caps{};
    uint32_t feats02_bits =
        0; // FP02 flag bits, set every frame by kja_feats02_native::Runtime::apply (0 = FEATS02 off)
    kja_vert_native::Actor actor{};
    Rules rules{};
    bool had_world = false;
    std::string diagnostic;
    HANDLE handle = nullptr;
    Shared* shared = nullptr;
    bool open() {
        if (shared) return true;
        char name[128]{};
        strcpy_s(name, mapping_name);
        char suffix[48]{};
        DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < n; ++i)
            if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                  (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                return false;
        if (n) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
        if (!handle) return false;
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(handle);
            handle = nullptr;
            failed = true;
            return false;
        }
        shared = (Shared*)switch08::ipc::map_slot(handle, shared, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                  "jump_runtime_VERT01_v001.h:23", [this] { return open(); });
        if (!shared) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        memset(shared, 0, sizeof(*shared));
        shared->version = version;
        shared->size = sizeof(*shared);
        MemoryBarrier();
        shared->magic = magic;
        return true;
    }
    // Only an owned Advanced Acrobatics feat, sampled by the guarded FEATS02 adapter, unlocks height 3 for a live Force
    // user. Reuse jump_rank so native Force Jump feats, invalid-rule closure and both caps still win.
    void upgrade_jump_from_advanced(bool feature_on, bool owns_advanced) {
        if (!feature_on || !owns_advanced || !enabled || failed || !actor.valid || !actor.alive || !actor.force_user)
            return;
        rank = jump_rank(actor.feat101, actor.feat102, actor.feat103, rules, 3u);
    }
    // Return true only on an area/rule reload, so bridge logs are bounded.
    bool tick(const wchar_t* file, const kja_k2_block& input, DWORD thread, bool loading) {
        rank = 0;
        acro = 0;
        if (!enabled || failed || GetCurrentThreadId() != thread) return false;
        auto a = loading ? kja_vert_native::Actor{} : kja_vert_native::read(thread);
        bool changed =
            a.valid && (!had_world || a.id != actor.id || a.area != actor.area || strcmp(a.module, actor.module));
        if (changed) {
            if (++epoch == 0) ++epoch;
            rules = Rules{};
            acro_caps = kja_acro::Caps{};
            std::ifstream in(file, std::ios::binary);
            if (in)
                load_rules(in, a.module, rules, diagnostic, &acro_caps);
            else if (GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES) {
                rules.global_cap = rules.module_cap = 0;
                rules.normal_scale = 0;
                acro_caps.global_cap = acro_caps.module_cap = 0;
                diagnostic = "unreadable file: jumping closed";
            } else
                diagnostic = "missing file: conservative defaults";
        }
        actor = a;
        had_world = a.valid;
        if (a.valid && a.alive)
            rank = jump_rank(a.feat101, a.feat102, a.feat103, rules, a.force_user ? force_user_base_rank : 0);
        if (a.valid && a.alive) acro = kja_acro::rank(rank, a.force_user != 0, force_user_acro_base, acro_caps);
        if (!open()) return changed;
        Packet p{};
        p.frame = input.frame;
        p.qpc = input.qpc;
        p.epoch = epoch;
        p.actor = a.id;
        p.area = a.area;
        p.enabled = a.valid && a.alive ? 1 : 0;
        strcpy_s(p.module, a.module);
        p.rules = rules;
        auto* seq = (volatile LONG*)&shared->k2.seq;
        InterlockedIncrement(seq);
        MemoryBarrier();
        memcpy((char*)&shared->k2 + 4, (char*)&p + 4, sizeof(p) - 4);
        MemoryBarrier();
        InterlockedIncrement(seq);
        return changed;
    }
};
} // namespace kja_vert
