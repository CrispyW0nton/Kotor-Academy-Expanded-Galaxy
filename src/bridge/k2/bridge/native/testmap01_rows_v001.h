#pragma once

struct Testmap01Spawn {
    const char* key;
    const char* utc;
    const char* category;
    int count;
    float radius;
    bool hk;
    const wchar_t* second_pass = nullptr;
};

inline constexpr Testmap01Spawn testmap01_spawns[] = {
    {"foundry_hk50", "tm01_hk50", "Droids", 1, .36f, true},
    {"foundry_hk_squad", "tm01_hksquad", "Droids", 3, .36f, true},
    {"foundry_troopers", "tm01_troopers", "Sith", 2, .40f, false},
    {"foundry_calo", "tm02_calo", "Bounty Hunters", 1, .40f, false, L"testmap02_calo"},
    {"br02_bendak", "br02_bendak", "Bounty Hunters", 1, .40f, false, L"bhroster02_bendak"},
    {"foundry_bandon", "tm02_bandon", "Sith", 1, .40f, false, L"testmap02_bandon"},
    {"foundry_malak", "tm02_malak", "Sith", 1, .40f, false, L"testmap02_malak"},
    {"foundry_br03_davik", "br03_davik", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_mandalore", "br03_mandalore", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_mira", "br03_mira", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_canderous", "br03_canderous", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_hk", "br03_hk", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_ram", "br03_ram", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_flyer", "br03_flyer", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_stealth", "br03_stealth", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_zhug_air", "br03_zhug_air", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_zhug_flame", "br03_zhug_flame", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_zhug_rocket", "br03_zhug_rocket", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_twin_suns", "br03_twin_suns", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_dxun_scout", "br03_dxun_scout", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_circle", "br03_circle", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_assassin", "br03_assassin", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_grenadier", "br03_grenadier", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_br03_wrist", "br03_wrist", "Bounty Hunters", 1, .40f, false, L"bhroster03_foundry"},
    {"foundry_ek_frag", "ek01_frag", "Enemy kit", 2, .40f, false, L"enemykit01_foundry"},
    {"foundry_ek_ion", "ek01_ion", "Enemy kit", 1, .40f, false, L"enemykit01_foundry"},
    {"foundry_ek_shield", "ek01_shield", "Enemy kit", 1, .40f, false, L"enemykit01_foundry"},
    {"foundry_ek_medic", "ek01_medic", "Enemy kit", 1, .40f, false, L"enemykit01_foundry"},
    {"foundry_ek_melee", "ek01_melee", "Enemy kit", 1, .40f, false, L"enemykit01_foundry"},
    {"foundry_ek_rifle", "ek01_rifle", "Enemy kit", 2, .40f, false, L"enemykit01_foundry"},
    {"foundry_ek_darkjedi", "ek01_darkjedi", "Enemy kit", 1, .40f, false, L"enemykit01_foundry"},
};

inline const Testmap01Spawn* testmap01_row(const std::string& utc) {
    for (const auto& row : testmap01_spawns)
        if (utc == row.utc) return &row;
    return nullptr;
}
