#pragma once

#include <cstdint>
#include <cstring>

namespace testmap02 {
enum class Role { none, calo, bandon, malak, bendak };
inline constexpr bool flyer(Role role) {
    return role == Role::calo || role == Role::bendak;
}
struct Row {
    Role role;
    const char* tag;
    const char* model;
    const char* carrier;
    const wchar_t* control;
    unsigned appearance;
};
inline constexpr Row rows[] = {
    {Role::bendak, "br02_bendak", "n_mandalorian", "br02_bendak", L"bhroster02_bendak", 352},
    {Role::calo, "tm02_calo", "n_calonord", "calo_hunter01", L"testmap02_calo", 13},
    {Role::bandon, "tm02_bandon", "n_darthband", "bandon_tact01", L"testmap02_bandon", 184},
    {Role::malak, "tm02_malak", "n_darthmalak", "desann_malak01", L"testmap02_malak", 21},
};

inline const Row* by_tag(const char* tag) {
    for (const auto& row : rows)
        if (!_stricmp(tag, row.tag)) return &row;
    return nullptr;
}
inline const Row* by_carrier(const char* carrier) {
    for (const auto& row : rows)
        if (!_stricmp(carrier, row.carrier)) return &row;
    return nullptr;
}

// Diagnostic state lives and expires with the existing identity-bound spawn.
enum class HunterStage142 : unsigned { candidate, grant, published, flight_host, count };
struct HunterNote142 {
    uint32_t generation = 0, epoch = 0;
    const char* last = nullptr;
    unsigned lines = 0;

    bool note(uint32_t gen, uint32_t owner, const char* reason) {
        if (lines >= 6 || (last && generation == gen && epoch == owner && !strcmp(last, reason))) return false;
        generation = gen;
        epoch = owner;
        last = reason;
        ++lines;
        return true;
    }
};

struct Spawn {
    uint32_t id = 0;
    uint32_t area = 0;
    uintptr_t identity = 0;
    const Row* row = nullptr;
    bool player_team = false;
    uint64_t defeat_at = 0;
    bool removal_requested = false;
    HunterNote142 hunter_trace[unsigned(HunterStage142::count)]{};
};
inline Spawn spawns[7]{};

// The campaign donor retains HK501's native tag. Keep its Foundry scope bound to the exact resource creation result
// instead of broadening the HK tag list.
inline constexpr char campaign_hk_resref[] = "ksa_020cff3b2374";
inline constexpr char campaign_hk_tag[] = "hk501";
struct CampaignHk {
    uint32_t id = 0, area = 0;
    uintptr_t identity = 0;
};
inline CampaignHk campaign_hks[7]{};

inline bool owns_campaign_hk(uint32_t id, uint32_t area, uintptr_t identity, const char* tag) {
    if (!id || !area || !identity || !tag || _stricmp(tag, campaign_hk_tag)) return false;
    for (const auto& record : campaign_hks)
        if (record.id == id && record.area == area && record.identity == identity) return true;
    return false;
}

inline bool record_campaign_hk(uint32_t id, uint32_t area, uintptr_t identity, const char* tag) {
    if (!id || !area || !identity || !tag || _stricmp(tag, campaign_hk_tag)) return false;
    if (owns_campaign_hk(id, area, identity, tag)) return true;
    for (auto& record : campaign_hks)
        if (!record.id) {
            record = {id, area, identity};
            return true;
        }
    return false;
}

inline bool foundry(const char* module) {
    return module && !_stricmp(module, "kja_foundry");
}

// Only the authorized developer placement path calls this. Its native walkmesh, clearance and footprint readbacks
// define the placement boundary.
struct BendakDevReadback {
    bool created, placed, same_scene, team, neutral;
    const char* tag;
    const char* model;
    int appearance;
};

inline const char* bendak_dev_refusal(const Row& row, const BendakDevReadback& readback) {
    if (!readback.created) return "native_create_readback";
    if (!readback.placed) return "native_placement";
    if (!readback.same_scene) return "native_scene_or_actor";
    if (readback.neutral || !readback.team) return "native_team";
    if (!readback.tag || _stricmp(readback.tag, row.tag)) return "native_tag";
    if (!readback.model || _stricmp(readback.model, row.model)) return "native_model";
    if (readback.appearance != int(row.appearance)) return "native_appearance";
    return nullptr;
}

inline void reset() {
    for (auto& spawn : spawns) spawn = {};
    for (auto& hk : campaign_hks) hk = {};
}

template <class Identity> inline void prune(uint32_t area, Identity identity) {
    for (auto& spawn : spawns)
        if (spawn.id && (spawn.area != area || identity(spawn.id) != spawn.identity)) spawn = {};
    for (auto& hk : campaign_hks)
        if (hk.id && (hk.area != area || identity(hk.id) != hk.identity)) hk = {};
}

inline const Row* own(uint32_t id, uint32_t area, uintptr_t identity, bool player_team) {
    for (const auto& spawn : spawns)
        if (spawn.id == id && spawn.area == area && spawn.identity == identity && spawn.player_team == player_team)
            return spawn.row;
    return nullptr;
}

inline bool record(uint32_t id, uint32_t area, uintptr_t identity, const Row& row, bool player_team) {
    if (!id || !area || !identity) return false;
    for (const auto& spawn : spawns)
        if (spawn.id == id) return false;
    for (auto& spawn : spawns) {
        if (!spawn.id) {
            spawn = {id, area, identity, &row, player_team};
            return true;
        }
    }
    return false;
}
}
