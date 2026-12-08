#pragma once
#include "bhkitbeta_policy_v001.h"

namespace kja_bhkitbeta {
struct CampaignRow {
    const char* module;
    const wchar_t* utc;
    uint32_t allowed;
    unsigned profile; // 3 hosted K1, 2 K2
};
// Candidates need a separately staged provider witness (native tag and appearance) and the live, trained device. Story
// variants are omitted.
constexpr CampaignRow campaign[] = {
    {"tar_m03ab", L"tar03_selven031", rocket, 3}, {"tar_m08aa", L"tar08_davik082", flame | rocket, 3},
    {"tat_m18aa", L"hi144j", rocket, 3},          {"liv_m99aa", L"yav47_trand01", rocket, 3},
    {"liv_m99aa", L"yav47_trand02", rocket, 3},   {"liv_m99aa", L"yav47_trand03", rocket, 3},
    {"liv_m99aa", L"yav47_trand04", rocket, 3},   {"351nar", L"zhugdogad2", flame, 2},
    {"351nar", L"zhugdogad3", rocket, 2},         {"351nar", L"n_twilekf001", hook | bolt, 2},
    {"351nar", L"n_twilekf002", hook | bolt, 2},  {"352nar", L"n_twilekf001", hook | bolt, 2},
    {"352nar", L"n_twilekf002", hook | bolt, 2},
};
struct FoundryRow {
    const char* tag;
    uint32_t allowed;
};
constexpr FoundryRow foundry[] = {
    {"br03_davik", flame | rocket},
    {"br03_mandalore", flame | rocket},
    {"br03_mira", rocket},
    {"br03_canderous", flame | rocket},
    {"br03_flyer", rocket},
    {"br03_stealth", rocket},
    {"br03_zhug_flame", flame},
    {"br03_zhug_rocket", rocket},
    {"br03_twin_suns", hook | bolt},
    {"br03_dxun_scout", rocket},
    {"br03_assassin", hook | bolt | flame},
    {"br03_grenadier", rocket},
    {"br03_wrist", rocket},
};
}
