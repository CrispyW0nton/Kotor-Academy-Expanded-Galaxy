#pragma once
#include "devcon_core_DEVCON01_v001.h"
#include "testfix12l_policy_v001.h"
#include "spawnall_catalog_SPAWNALL01_v001.h"
namespace kja_console01 {
enum class Cmd { Help, Where, Noclip, Spawn, God, Kill, Give, Setforce, Unknown };
struct Row {
    Cmd id;
    const char* name;
    unsigned min, max;
    const char* usage;
    bool mutates;
};
inline constexpr Row rows[] = {{Cmd::Help, "help", 0, 1, "help [command]", false},
                               {Cmd::Where, "where", 0, 0, "where", false},
                               {Cmd::Noclip, "noclip", 0, 0, "noclip", true},
                               {Cmd::Spawn, "spawn", 1, 2, "spawn <JA-name|Foundry-creature> [1..7]", true},
                               {Cmd::God, "god", 0, 1, "god [on|off]", true},
                               {Cmd::Kill, "kill", 0, 0, "kill", true},
                               {Cmd::Give, "give", 1, 2, "give <K2-item-resref> [1..99]", true},
                               {Cmd::Setforce, "setforce", 1, 2, "setforce <power|all> <0..3> | setforce reset", true}};
inline const Row* find(const std::string& s) {
    for (const auto& r : rows)
        if (r.name == kja_devcon::lower(s)) return &r;
    return nullptr;
}
inline int force(const std::string& name) {
    // forcePowers_t order, game/bg_public.h; names follow JKA's setForce* command family.
    const char* names[] = {"heal",    "jump",      "speed",      "push",         "pull",         "mindtrick",
                           "grip",    "lightning", "saberthrow", "saberdefense", "saberoffense", "rage",
                           "protect", "absorb",    "drain",      "see"};
    const int ids[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    for (unsigned i = 0; i < 16; ++i)
        if (kja_devcon::lower(name) == names[i]) return ids[i];
    return -1;
}
inline std::string validate(const Row& r, const kja_devcon::Parsed& p) {
    if (!p.error.empty()) return p.error;
    const auto n = p.words.size() - 1;
    if (n < r.min || n > r.max) return r.usage;
    int k;
    if (r.id == Cmd::Spawn || r.id == Cmd::Give) {
        if (!kja_devcon::resref(p.words[1]) ||
            (n == 2 && !kja_devcon::integer(p.words[2], 1, r.id == Cmd::Spawn ? 7 : 99, k)))
            return r.usage;
    }
    if (r.id == Cmd::God && n && kja_devcon::lower(p.words[1]) != "on" && kja_devcon::lower(p.words[1]) != "off")
        return r.usage;
    if (r.id == Cmd::Setforce) {
        const auto a = kja_devcon::lower(p.words[1]);
        if (a == "reset") return n == 1 ? "" : r.usage;
        if (n != 2 || (a != "all" && force(a) < 0) || !kja_devcon::integer(p.words[2], 0, 3, k)) return r.usage;
    }
    return "";
}
struct Spawn {
    const char* name;
    const char* utc;
    const char* npc;
    float radius;
    bool big, foundry;
};
// Visible K2 bodies, not invisible raw NPCs in the hidden JA process.
inline constexpr Spawn spawns[] = {
    {"stormtrooper", "kja_ate05", "stormtrooper", .5f, false, false},
    {"imperial", "kja_ate24", "imperial", .5f, false, false},
    {"reborn", "kja_ate01", "reborn", .5f, false, false},
    {"rebornacrobat", "kja_ate01", "RebornAcrobat", .5f, false, false},
    {"rebornforceuser", "kja_ate04", "RebornForceUser", .5f, false, false},
    {"rebornfencer", "kja_ate04", "RebornFencer", .5f, false, false},
    {"rebornboss", "kja_ate04", "RebornBoss", .5f, false, false},
    {"reborn_new", "kja_ate04", "reborn_new", .5f, false, false},
    {"desann", "kja_ate04", "Desann", .5f, false, false},
    {"tavion", "kja_ate04", "Tavion", .5f, false, false},
    {"zakkeg", "kja_s2_zakkeg", "", 2.f, false, true},
    {"boma", "kja_s2_boma", "", 2.f, true, true},
    {"bomayng", "kja_s2_bomayng", "", 1.f, false, true},
    {"rancor", "kja_s2_rancor", "", 3.5f, true, true},
    {"oberon", "kja_s2_oberon", "", 4.f, true, true},
    {"drexl", "kja_s2_drexl", "", 2.f, true, true},
    {"drxalpha", "kja_s2_drxalpha", "", 3.f, true, true},
    {"borhek", "kja_s2_borhek", "", 3.f, true, true},
    {"klorpack", "kja_s4_klor", "", .85f, false, true},
    {"klor", "kja_kls_hunter", "", 0.85f, false, true},
    {"klorlarva", "kja_kls_larva", "", 0.57f, false, true},
    {"klorqueen", "kja_kls_queen", "", 1.37f, true, true},
    {"klorkillik", "kja_kls_killik", "", 0.77f, false, true},
    {"klorpet", "kja_kls_pet", "", 0.55f, false, true},
    {"nydak", "kja_ate27", "", 1.5f, false, true},
#include "spawnall_rows_SPAWNALL01_v001.inl"
};
inline const Spawn* spawn(const std::string& s) {
    const auto key = kja_devcon::lower(s);
    for (const auto& r : spawns)
        if ((key == r.name || key == r.utc) &&
            (kja_spawnall::enabled || (!kja_spawnall::arena_template(r.utc) && strncmp(r.name, "klor", 4))))
            return &r;
    return nullptr;
}
inline constexpr bool capacity(unsigned shared, unsigned total, unsigned big, unsigned count, bool large) {
    return count >= 1 && count <= 7 && shared + count <= 7 && total + count <= 24 && (!large || big + count <= 2);
}
}
