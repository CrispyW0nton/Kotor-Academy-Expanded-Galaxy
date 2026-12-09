#pragma once
// Live Combat = clashes only from moves: with patch_clash57ja_v002 the JA runtime lets no JA-owned NPC auto-parry and
// rolls no random saber lock; every normal hit keeps the KOTOR
// attack roll (ruled). Saved in the options ini ([clash57] mode=mix|moves), re-read every second, published to JA as
// kja_cb_k2.flags 0x00100000 (combat_runtime_CB01_v002.h). Game thread only.
namespace kja_clash57 {
constexpr uint32_t flag = 0x00100000u; // KJA_CB_CLASH_MOVES (JA: kja_combat_impl KJA_ClashMovesOnly)
inline wchar_t ini[MAX_PATH]{};
inline int mode = -1; // 1 not configured, 0 Kotor Mix, 1 Live Combat (moves only)
inline uint32_t next_ms = 0, window_ms = 0, window_blocks = 0;
inline unsigned (*natural_blocks)() = nullptr; // JA-owned NPCs' natural-block delta since the last call
inline const char* name(int m) {
    return m == 1 ? "moves" : "mix";
}
inline int read_file() {
    if (!ini[0]) return 0;
    wchar_t v[16]{};
    GetPrivateProfileStringW(L"clash57", L"mode", L"mix", v, 16, ini);
    return (!_wcsicmp(v, L"moves") || !_wcsicmp(v, L"live") || !wcscmp(v, L"1")) ? 1 : 0;
}
inline void poll(bool force = false) {
    const uint32_t now = GetTickCount();
    if (!force && mode >= 0 && int32_t(now - next_ms) < 0) return;
    next_ms = now + 1000;
    const int m = read_file();
    if (m != mode) {
        if (mode >= 0) log("CLASH57 mode %s -> %s why=ini", name(mode), name(m));
        mode = m;
    }
    __try {
        if (natural_blocks) window_blocks += natural_blocks();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        natural_blocks = nullptr;
    }
    if (!window_ms) window_ms = now + 30000;
    if (int32_t(now - window_ms) >= 0) {
        if (window_blocks)
            log("CLASH57 window 30s mode=%s npc_natural_blocks=+%u (JA-owned NPC parries of player swings; Dueling Off expects 0)",
                name(mode), window_blocks);
        window_blocks = 0;
        window_ms = now + 30000;
    }
}
inline bool moves() {
    poll();
    return mode == 1;
}
inline bool toggle() {
    poll(true);
    const int next = mode == 1 ? 0 : 1;
    if (!ini[0] || !WritePrivateProfileStringW(L"clash57", L"mode", next ? L"moves" : L"mix", ini)) {
        log("CLASH57 write failed mode=%s", name(next));
        return false;
    }
    log("CLASH57 mode %s -> %s why=options (%s)", name(mode), name(next),
        next ? "label Dueling: Off (Z feats, every swing on the KOTOR roll)" : "label Dueling: Kotor Mix");
    mode = next;
    next_ms = GetTickCount() + 1000;
    return true;
}
inline void configure(const wchar_t* path) {
    wcscpy_s(ini, path ? path : L"");
    mode = -1;
    poll(true);
    kja_clash57_hook = &moves;
    log("CLASH57 config v003 mode=%s ([clash57] mode=mix|moves in the options ini; Game options row Dueling; JA half patch_clash57ja_v002) label=\"Dueling: %s\"",
        name(mode), mode == 1 ? "Off" : "Kotor Mix");
}
} // namespace kja_clash57
