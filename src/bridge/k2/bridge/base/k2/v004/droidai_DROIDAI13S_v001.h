#pragma once
// Included after enemy_tactics_AIDROID02_v001.h; no native calls other than INI read/log.
#include "../../protocol/kja_droidai13s_DROIDAI13S_v001.h"
#include "../../protocol/kja_brain_ENEMYAI05_v002.h"
namespace kja_d13_bridge {
inline bool enabled = false;
inline bool hk50ai_enabled = false;
inline bool testmap01_hk_enabled = false;
inline bool droid02_enabled = false;
// Observers may queue presentation work by identity after the native release commits.
struct DeathEvent {
    uint32_t object_id, generation, owner_epoch, host_epoch;
    int slot;
};
inline void (*death_observer)(const DeathEvent&) = nullptr;

struct CandidateRow {
    unsigned appearance;
    const char* label;
    const char* model;
    unsigned code;
};
inline const kja_d13::Profile* candidate(unsigned row, const char* label, const char* model) {
    static constexpr CandidateRow rows[] = {{66, "Droid_War_01", "c_drdwar", 1},
                                            {236, "Droid_War_02", "c_drdwar", 1},
                                            {237, "Droid_War_03", "c_drdwar", 1},
                                            {238, "Droid_War_04", "c_drdwar", 1},
                                            {239, "Droid_War_05", "c_drdwar", 1},
                                            {56, "Droid_Assassin", "c_drdassassin", 2},
                                            {59, "Droid_Mark_Four", "c_drdmkfour", 2},
                                            {60, "Droid_Mark_One", "c_drdmkone", 2},
                                            {489, "Droid_Telos_Military", "c_drdmkone", 2},
                                            {64, "Droid_Sentry", "c_drdsentry", 3},
                                            {490, "Droid_Telos_Sentry", "c_drdsentry", 3},
                                            {62, "Droid_Probe", "c_drdprobe", 5},
                                            {571, "Droid_SensorBall", "c_senball", 5},
                                            {460, "Droid_Mining_Mark_One_A", "c_mk1_drd", 7},
                                            {583, "Droid_Mining_Mark_One_B", "c_mk1_drd", 7},
                                            {584, "Droid_Mining_Mark_One_C", "c_mk1_drd", 7},
                                            {461, "Droid_Mining_Mark_Two_A", "c_mk2_drd", 7},
                                            {581, "Droid_Mining_Mark_Two_B", "c_mk2_drd", 7},
                                            {582, "Droid_Mining_Mark_Two_C", "c_mk2_drd", 7}};
    for (const auto& v : rows)
        if (row == v.appearance && kja_d13::same(label, v.label) && kja_d13::same(model, v.model))
            return kja_d13::profile(v.code);
    return nullptr;
}
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    enabled = GetPrivateProfileIntW(L"kja", L"droidai13s", 0, ini) == 1;
    hk50ai_enabled = enabled && GetPrivateProfileIntW(L"kja", L"hk50ai01", 0, ini) == 1;
    testmap01_hk_enabled = hk50ai_enabled && GetPrivateProfileIntW(L"kja", L"testmap01", 0, ini) == 1 &&
                           GetPrivateProfileIntW(L"kja", L"testmap01_hk", 0, ini) == 1;
    droid02_enabled = enabled && GetPrivateProfileIntW(L"kja", L"droidai02", 0, ini) == 1;
    if (log) log("DROIDAI02 config enabled=%d", int(droid02_enabled));
    if (log) log("HK50AI01 config enabled=%d", int(hk50ai_enabled));
    if (log) log("DROIDAI13S npc=none profile=none tier=0 reason=config enabled=%d table=v001", int(enabled));
}
inline uint32_t tactics(const kja_d13::Profile& d, unsigned tier, kja_enemy_cfg::Profile& p,
                        kja_enemy_cfg::Plan& plan) {
    const auto& t = kja_d13::skill(tier);
    kja_eai04::Params b;
    b.range_m = d.range_m;
    b.band_m = d.band_m;
    b.burst = d.burst + t.burst_add;
    b.cooldown_ms = unsigned(float(d.cooldown_ms) * t.cooldown_scale + .5f);
    b.spacing_m = d.spacing_m;
    b.react = false;
    p.tactics_ms = d.stance_ms;
    p.strafe_ms = 0;
    p.cover_radius_cm = unsigned(d.move_mps * 100.f + .5f);
    p.regular_jumps = false;
    p.kicks = false;
    p.native_items = true;
    plan.cover = 0;
    plan.kicks = false;
    plan.force_mask = 0;
    std::memset(plan.force_level, 0, sizeof plan.force_level);
    return kja_eai04::pack(b) | kja_aid02::pack(d.turn_dps);
}
inline kja_d13::HkStage hk_stage(const char* module) {
    using Stage = kja_d13::HkStage;
    if (!hk50ai_enabled) return Stage::none;
    if (kja_d13::same(module, "103per") || kja_d13::same(module, "001ebo")) return Stage::peragus;
    if (kja_d13::same(module, "261tel") || kja_d13::same(module, "232tel")) return Stage::polar;
    static const char* const late[] = {"201tel", "298tel", "299tel", "301nar", "303nar", "350nar",
                                       "351nar", "352nar", "402dxn", "501ond", "502ond", "601dan",
                                       "605dan", "701kor", "803dro", "902mal", "931cor"};
    for (const char* name : late)
        if (kja_d13::same(module, name)) return Stage::veteran;
    return Stage::none;
}
inline kja_d13::HkStage testmap01_hk_stage(const char* module, unsigned appearance, const char* tag) {
    if (testmap01_hk_enabled && appearance == 538 && kja_d13::same(module, "kja_foundry") &&
        (kja_d13::same(tag, "tm01_hk50") || kja_d13::same(tag, "tm01_hksquad") || kja_d13::same(tag, "br03_hk")))
        return kja_d13::HkStage::polar;
    return kja_d13::HkStage::none;
}
inline void grant(kja_npc_grant& g, const kja_d13::Profile& d, unsigned tier) {
    auto x = kja_eai05::ext_unpack(g.profile_id);
    x.ranged = d.ranged;
    x.guard = true;
    g.profile_id = kja_eai05::ext_pack(x);
    g.reserved[2] = kja_d13::stamp(g.reserved[2], d.code, tier);
    g.reserved[0] &= ~0x800u;
    g.flags &= ~uint32_t(KJA_NPC_G_FORCE | KJA_NPC_G_KICKS);
    g.force_mask = 0;
    std::memset(g.force_level, 0, sizeof g.force_level);
}
}
