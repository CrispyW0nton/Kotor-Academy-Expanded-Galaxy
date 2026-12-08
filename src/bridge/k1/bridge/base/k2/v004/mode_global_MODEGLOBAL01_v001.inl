// Persistent NWScript mode contract. Included once by the exact-EXE-gated bridge. Use the stock globals handler;
// successful readback commits the cache.
namespace kja_mode_global {
struct State {
    uint32_t area = 0, epoch = 0;
    int written = -1;
    bool loading = false;
};
inline State state;
inline bool write(int value) {
    namespace tn = kja_testkit_native;
    namespace sg = kja_sabergui_native;
    tn::Vm v{};
    int back = -1;
    return tn::open(v) == tn::Open::ok && sg::globals_handlers(v) && sg::vm_set_number(v, "KJA_MODE", value) &&
           sg::vm_get_number(v, "KJA_MODE", back) && back == value;
}
inline bool frame(uint32_t area, uint32_t epoch, bool loading, uint32_t combat_mode, uint32_t player_owner) {
    if (loading || !area) {
        state.written = -1;
        state.loading = true;
        return false;
    }
    const int want = combat_mode == KJA_COMBAT_ACTION && player_owner == KJA_OWNER_JA ? 1 : 0;
    if (state.area != area || state.epoch != epoch || state.loading) {
        state.written = -1;
    }
    state.area = area;
    state.epoch = epoch;
    state.loading = false;
    if (state.written == want) return true;
    if (!write(want)) return false;
    state.written = want;
    return true;
}
} // namespace kja_mode_global
