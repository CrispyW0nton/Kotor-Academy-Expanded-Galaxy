#pragma once
// Pure data + pure functions.
#include <cstdint>
#include <cstring>
namespace kja_creature_cues {
enum class Mode : uint8_t {
    RedOn = 1,
    OpenOn = 2,
    Clear = 3,
    AreaVfx = 4,
    Shake = 5,
    SelfImpact = 6,
    Tremor = 7,
    SelfDuration = 8
};
inline constexpr uint32_t mode_bit(Mode m) {
    return 1u << (uint32_t(m) - 1u);
}
struct KjaRow {
    const char* label;
    uint16_t preferred_id;
    uint32_t modes;
};
inline constexpr KjaRow kKjaRows[] = {
    {"KJA_DUR_RED_TELL", 9200u, 1u},      {"KJA_DUR_OPEN", 9201u, 2u},          {"KJA_IMP_HEAVY_SILENT", 9202u, 40u},
    {"KJA_CR_RING_ZAKKEG", 9203u, 8u},    {"KJA_CR_RING_BORHEK", 9204u, 8u},    {"KJA_CR_RING_DREXL", 9205u, 8u},
    {"KJA_CR_RING_RANCOR5", 9206u, 8u},   {"KJA_CR_RING_RANCOR3", 9207u, 8u},   {"KJA_CR_TREMOR_SEG", 9208u, 64u},
    {"KJA_CR_ZK_PLATEFLARE", 9209u, 32u}, {"KJA_CR_RING_RANCOR140", 9210u, 8u}, {"KJA_CR_RING_OBERON135", 9211u, 8u},
    {"KJA_CR_RING_OBERON160", 9212u, 8u}, {"KJA_CR_TREMOR_SEG140", 9213u, 64u}, {"KJA_CR_TREMOR_SEG135", 9214u, 64u},
    {"KJA_CR_TREMOR_SEG160", 9215u, 64u},
};
struct StockRow {
    uint16_t id;
    uint32_t modes;
};
inline constexpr StockRow kStockRows[] = {
    {5900u, 40u}, {5902u, 8u}, {3014u, 8u}, {3015u, 8u}, {4011u, 32u}, {2067u, 128u}, {6002u, 16u},
};
enum class Profile : uint8_t { Zakkeg = 0, Boma = 1, Rancor = 2, Oberon = 3, Drexl = 4, Borhek = 5, Count };
inline constexpr const char* kProfileNames[] = {"zakkeg", "boma", "rancor", "oberon", "drexl", "borhek"};
struct Variant {
    const char* section;
    const char* match_label;
    Profile profile;
    float scale;
};
inline constexpr Variant kVariants[] = {
    {"boma", "Creature_Bomabeast_KJA_L", Profile::Boma, 1.40f},
    {"rancor", "Creature_Rancor_KJA", Profile::Rancor, 1.40f},
    {"oberon", "Creature_Rancor_Oberon_KJA", Profile::Oberon, 1.35f},
    {"oberon_f", "Creature_Rancor_Oberon160_KJA", Profile::Oberon, 1.60f},
    {"drexl", "Creature_Drexl_KJA", Profile::Drexl, 1.00f},
    {"borhek", "KJA_Creature_Borhek", Profile::Borhek, 1.00f},
};
struct Sound {
    const char* resref;
    Profile profile;
};
inline constexpr Sound kSounds[] = {
    {"zk_bat1_70", Profile::Zakkeg},     {"zk_redroar_s", Profile::Zakkeg},     {"zk_atk1_82", Profile::Zakkeg},
    {"zk_atk2_74", Profile::Zakkeg},     {"zk_atk2_86", Profile::Zakkeg},       {"zk_slct_74", Profile::Zakkeg},
    {"zk_slct_86", Profile::Zakkeg},     {"zk_huff", Profile::Zakkeg},          {"zk_hit1_74", Profile::Zakkeg},
    {"zk_hit1_86", Profile::Zakkeg},     {"zk_dead_72", Profile::Zakkeg},       {"zk_stomp1", Profile::Zakkeg},
    {"zk_stomp2", Profile::Zakkeg},      {"zk_stomp3", Profile::Zakkeg},        {"zk_sub", Profile::Zakkeg},
    {"zk_crush_imp", Profile::Zakkeg},   {"zk_wall_imp", Profile::Zakkeg},      {"kja_bom_bat_p3", Profile::Boma},
    {"kja_bom_bat_p5", Profile::Boma},   {"kja_bom_atk_p2", Profile::Boma},     {"kja_bom_atk_p4", Profile::Boma},
    {"kja_bom_snort", Profile::Boma},    {"kja_bom_swell", Profile::Boma},      {"kja_bom_thud", Profile::Boma},
    {"kja_bom_step", Profile::Boma},     {"kja_bom_scrape", Profile::Boma},     {"kja_bom_rattle", Profile::Boma},
    {"kja_bom_dam_p3", Profile::Boma},   {"c_boma_bat", Profile::Boma},         {"c_boma_atk", Profile::Boma},
    {"c_boma_dam", Profile::Boma},       {"c_boma_die", Profile::Boma},         {"c_boma_cdamages", Profile::Boma},
    {"kja_rv_bat1", Profile::Rancor},    {"kja_rv_bat2", Profile::Rancor},      {"kja_rv_atk1", Profile::Rancor},
    {"kja_rv_atk2", Profile::Rancor},    {"kja_rv_atk3", Profile::Rancor},      {"kja_rv_hit1", Profile::Rancor},
    {"kja_rv_hit2", Profile::Rancor},    {"kja_rv_low", Profile::Rancor},       {"kja_rv_dead", Profile::Rancor},
    {"kja_rv_atk1m2", Profile::Rancor},  {"kja_rv_huff", Profile::Rancor},      {"kja_rsub", Profile::Rancor},
    {"kja_rstomp1", Profile::Rancor},    {"kja_rstomp2", Profile::Rancor},      {"kja_rstomp3", Profile::Rancor},
    {"kja_ro_bat1", Profile::Oberon},    {"kja_ro_bat2", Profile::Oberon},      {"kja_ro_atk1", Profile::Oberon},
    {"kja_ro_atk2", Profile::Oberon},    {"kja_ro_atk3", Profile::Oberon},      {"kja_ro_hit1", Profile::Oberon},
    {"kja_ro_hit2", Profile::Oberon},    {"kja_ro_low", Profile::Oberon},       {"kja_ro_dead", Profile::Oberon},
    {"kja_ro_atk1m2", Profile::Oberon},  {"kja_ro_huff", Profile::Oberon},      {"kja_rsub", Profile::Oberon},
    {"kja_rstomp1", Profile::Oberon},    {"kja_rstomp2", Profile::Oberon},      {"kja_rstomp3", Profile::Oberon},
    {"as_ot_acidevap", Profile::Oberon}, {"v_bem_flamespray", Profile::Oberon}, {"drx_red_s", Profile::Drexl},
    {"drx_roar1", Profile::Drexl},       {"drx_roar2", Profile::Drexl},         {"drx_shriek", Profile::Drexl},
    {"drx_snarl1", Profile::Drexl},      {"drx_snarl2", Profile::Drexl},        {"drx_snarl3", Profile::Drexl},
    {"drx_huff", Profile::Drexl},        {"drx_hiss", Profile::Drexl},          {"drx_click", Profile::Drexl},
    {"drx_pain1", Profile::Drexl},       {"drx_pain2", Profile::Drexl},         {"drx_pant", Profile::Drexl},
    {"drx_slam", Profile::Drexl},        {"drx_land", Profile::Drexl},          {"drx_dead", Profile::Drexl},
    {"c_bor_huff", Profile::Borhek},     {"c_bor_scrm", Profile::Borhek},       {"c_bor_scrm2", Profile::Borhek},
    {"c_bor_bark", Profile::Borhek},     {"c_bor_bellow", Profile::Borhek},     {"c_bor_yell1", Profile::Borhek},
    {"c_bor_yell2", Profile::Borhek},    {"c_bor_click", Profile::Borhek},      {"c_bor_click2", Profile::Borhek},
    {"c_bor_hiss", Profile::Borhek},     {"c_bor_rattle", Profile::Borhek},     {"c_bor_tick", Profile::Borhek},
    {"c_bor_grunt", Profile::Borhek},    {"c_bor_growl1", Profile::Borhek},     {"c_bor_growl2", Profile::Borhek},
    {"c_bor_growl3", Profile::Borhek},   {"c_bor_imphorn", Profile::Borhek},    {"c_bor_impwall", Profile::Borhek},
    {"c_bor_cry", Profile::Borhek},      {"c_bor_daze", Profile::Borhek},       {"c_bor_pain1", Profile::Borhek},
    {"c_bor_pain2", Profile::Borhek},    {"c_bor_pain3", Profile::Borhek},      {"c_bor_pain4", Profile::Borhek},
    {"c_bor_pain5", Profile::Borhek},    {"c_bor_pant", Profile::Borhek},       {"c_bor_breath", Profile::Borhek},
    {"c_bor_die", Profile::Borhek},      {"c_bor_slamsub", Profile::Borhek},    {"bf_huge", Profile::Borhek},
};
inline constexpr const char* kRedSting[] = {"zk_redroar_s", "kja_bom_swell", "kja_rv_huff",
                                            "kja_ro_huff",  "drx_red_s",     "c_bor_scrm"};
struct Alias {
    const char* token;
    Profile profile;
    const char* label;
    uint16_t stock_id;
    Mode mode;
};
inline constexpr Alias kAliases[] = {
    {"5901S", Profile::Zakkeg, "KJA_IMP_HEAVY_SILENT", 0u, Mode(4)},
    {"KJA_ZK_RING4", Profile::Zakkeg, "KJA_CR_RING_ZAKKEG", 0u, Mode(4)},
    {"KJA_DUR_STIM", Profile::Borhek, nullptr, 2067u, Mode(8)},
};
// Visual = contact: one entry per ring/ringx contact (mode 4) and per tremor line (mode 7; two for a V). spawn_s is
// from commit (+D when plus_d); fwd/yaw are the kja_cr_cue offsets. The framework spawns these at the contact window
// (hook H-CUE-5).
struct RingVisual {
    const char* variant;
    const char* attack;
    const char* label;
    Mode mode;
    float fwd_m;
    float yaw_deg;
    float spawn_s;
    bool plus_d;
};
inline constexpr RingVisual kRingVisuals[] = {
    {"zakkeg", "A4_crush", "KJA_CR_RING_ZAKKEG", Mode(4), 4.15f, 0.0f, 1.243f, false},
    {"rancor", "hammerfall", "KJA_CR_RING_RANCOR140", Mode(4), 6.00f, 0.0f, 1.420f, false},
    {"rancor", "hammerfall", "KJA_CR_TREMOR_SEG140", Mode(7), 0.00f, 0.0f, 1.470f, false},
    {"oberon", "hammerfall_v", "KJA_CR_RING_OBERON135", Mode(4), 6.90f, 0.0f, 1.420f, false},
    {"oberon", "hammerfall_v", "KJA_CR_TREMOR_SEG135", Mode(7), 0.00f, -15.0f, 1.470f, false},
    {"oberon", "hammerfall_v", "KJA_CR_TREMOR_SEG135", Mode(7), 0.00f, 15.0f, 1.470f, false},
    {"oberon_f", "hammerfall_v", "KJA_CR_RING_OBERON160", Mode(4), 8.20f, 0.0f, 1.420f, false},
    {"oberon_f", "hammerfall_v", "KJA_CR_TREMOR_SEG160", Mode(7), 0.00f, -15.0f, 1.470f, false},
    {"oberon_f", "hammerfall_v", "KJA_CR_TREMOR_SEG160", Mode(7), 0.00f, 15.0f, 1.470f, false},
    {"drexl", "shatter", "KJA_CR_RING_DREXL", Mode(4), 1.68f, 0.0f, 1.400f, true},
    {"borhek", "shell_buck", "KJA_CR_RING_BORHEK", Mode(4), 0.00f, 0.0f, -1.000f, false},
};
inline constexpr int kKjaRowCount = int(sizeof(kKjaRows) / sizeof(kKjaRows[0]));
inline constexpr uint32_t kShakeMinIntervalMs = 1500u;
inline constexpr float kShakeHardMaxM = 10.0f;
struct Resolved {
    uint16_t id[kKjaRowCount];
};
inline Resolved preferred() {
    Resolved r{};
    for (int i = 0; i < kKjaRowCount; ++i) r.id[i] = kKjaRows[i].preferred_id;
    return r;
}
inline int row_index(const char* label) {
    if (!label) return -1;
    for (int i = 0; i < kKjaRowCount; ++i)
        if (!strcmp(kKjaRows[i].label, label)) return i;
    return -1;
}
inline bool profile_of_label(const char* match_label, Profile& p) {
    if (!match_label) return false;
    for (const auto& v : kVariants)
        if (!strcmp(v.match_label, match_label)) {
            p = v.profile;
            return true;
        }
    return false;
}
inline bool vfx_allowed(Mode m, int id, const Resolved& r) {
    if (m == Mode::Clear) return true;
    if (m == Mode::Shake) return id == 6002;
    for (int i = 0; i < kKjaRowCount; ++i)
        if (r.id[i] == id) return (kKjaRows[i].modes & mode_bit(m)) != 0;
    for (const auto& s : kStockRows)
        if (s.id == id) return (s.modes & mode_bit(m)) != 0;
    return false;
}
inline bool resolve_alias(Profile p, const char* token, const Resolved& r, Mode& mode, int& id) {
    if (!token) return false;
    for (const auto& a : kAliases)
        if (a.profile == p && !strcmp(a.token, token)) {
            mode = a.mode;
            if (a.label) {
                const int i = row_index(a.label);
                if (i < 0) return false;
                id = r.id[i];
            } else
                id = a.stock_id;
            return vfx_allowed(mode, id, r);
        }
    return false;
}
struct Request {
    Mode mode;
    int vfx_id;
    float seconds_or_range;
    float fwd_m;
    float side_m;
    float yaw_deg;
};
struct Globals {
    int mode, vhi, vlo, ms, fwd, side, yaw;
}; // KJA_CR_MODE, _VHI, _VLO, _MS, _FWD, _SIDE, _YAW
inline int q(float v, float unit, int bias) {
    const float x = v / unit;
    return int(x < 0 ? x - 0.5f : x + 0.5f) + bias;
}
inline bool in7(int v) {
    return v >= 0 && v <= 127;
}
// False = do not call the script. Mode 4: a negative forward offset
// becomes |fwd| with YAW +180 deg and the side mirrored.
inline bool encode(const Request& rq, const Resolved& r, Globals& g) {
    g = {int(rq.mode), 0, 0, 0, 0, 64, 64};
    if (int(rq.mode) < 1 || int(rq.mode) > 8) return false;
    if (rq.mode == Mode::Clear) return true;
    const int id = rq.mode == Mode::Shake ? 6002 : rq.vfx_id;
    if (!vfx_allowed(rq.mode, id, r) || id < 0 || id > 16383) return false;
    g.vhi = id / 128;
    g.vlo = id % 128;
    if (rq.mode == Mode::RedOn || rq.mode == Mode::OpenOn || rq.mode == Mode::SelfDuration) {
        g.ms = q(rq.seconds_or_range, 0.1f, 0);
        if (g.ms < 1 || g.ms > 50) return false;
    }
    if (rq.mode == Mode::Shake) {
        if (rq.seconds_or_range > kShakeHardMaxM) return false;
        g.ms = q(rq.seconds_or_range, 0.1f, 0);
        if (g.ms < 1 || g.ms > 100) return false;
    }
    float fwd = rq.fwd_m, side = rq.side_m, yaw = rq.yaw_deg;
    if (rq.mode == Mode::AreaVfx && fwd < 0.0f) {
        fwd = -fwd;
        side = -side;
        yaw += 180.0f;
    }
    g.fwd = q(fwd, 0.1f, 0);
    g.side = q(side, 0.1f, 64);
    g.yaw = q(yaw, 3.0f, 64);
    return in7(g.fwd) && in7(g.side) && in7(g.yaw) && in7(g.vhi) && in7(g.vlo) && in7(g.ms);
}
inline bool shake_allowed(uint32_t last_ms, bool any_before, uint32_t now_ms, float dist_m, float creature_max_m) {
    if (dist_m > creature_max_m || dist_m > kShakeHardMaxM) return false;
    return !any_before || uint32_t(now_ms - last_ms) >= kShakeMinIntervalMs;
}
inline bool resref_ok(const char* s) {
    if (!s) return false;
    const size_t n = strlen(s);
    if (n == 0 || n > 16) return false;
    for (size_t i = 0; i < n; ++i) {
        const char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    }
    return true;
}
inline bool sound_allowed(Profile p, const char* resref) {
    if (!resref_ok(resref)) return false;
    for (const auto& s : kSounds)
        if (s.profile == p && !strcmp(s.resref, resref)) return true;
    return false;
}
}
