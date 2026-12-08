#pragma once
#include <cstdint>
#include <cstring>
#include <string>
namespace kja_racial {
struct Trait {
    const char* key;
    uint16_t feat;
    int name_ref, description_ref;
    const char* description;
};
inline constexpr int effect_spell = 300;
// It carried the name catalog_sha, so the bridge driver's catalog re-seal overwrote it with the recipe catalog digest;
// configure_racial_catalog then never matched and no racial trait was granted or pulsed. The value now lives under a
// name the re-seal pattern does not match.
inline constexpr const char* traits_file_sha256 = "5bab4a6bce74b8f6256b8dd8a0df492bc7240966cd0e546f1c1a6eea3b30ddb4";
inline constexpr const char* catalog_sha = traits_file_sha256;
inline constexpr const char* recipe_catalog_file_sha =
    "795a7bfa1561b6e20870760d85ba249e36a0de5dc4388ac5aa3d2657550c76c1";
inline constexpr Trait traits[] = {
    {"ithorian", 250, 136533, 136534,
     "Racial traits: +25% maximum Force points; Force Cure, Heal and Master Heal restore 50% more HP; immune to poison. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"gran", 251, 136535, 136536,
     "Racial traits: +2 Constitution; immune to stun and knockdown. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"bith", 252, 136537, 136538,
     "Racial traits: +2 Intelligence; Computer Use +4; Repair +4. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"quarren", 253, 136539, 136540,
     "Racial traits: +2 Wisdom; all saving throws against Force powers +2. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"sullustan", 254, 136541, 136542,
     "Racial traits: +2 Dexterity; Awareness +4. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"weequay", 255, 136543, 136544,
     "Racial traits: Energy damage resistance 2/- (unlimited absorption). Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"wookiee", 256, 136545, 136546,
     "Racial traits: Strength +2; Constitution +2; ranged attack -1 (-2 Dexterity equivalent); damage +2 below 50% HP. Whole-body equipment: belt, energy shield, implant, weapons only."},
    {"twilek", 257, 136547, 136548,
     "Racial traits: Persuade +4; +2 Charisma. Drawback: -2 Wisdom. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"cathar", 258, 136562, 136563,
     "Cathar are a feline species known for keen reflexes. Racial traits: +2 Dexterity. Drawback: Will -2."},
    {"human", 259, 136564, 136565, "Racial traits: +1 to every skill. Drawback: Awareness -2."},
    {"zabrak", 260, 136566, 136567, "Racial traits: Fortitude +2; Will +2. Drawback: Persuade -2."},
    {"nautolan", 261, 136568, 136569, "Racial traits: +2 Constitution; Awareness +2. Drawback: -2 Intelligence."},
    {"togruta", 262, 136570, 136571, "Racial traits: +2 Dexterity; Awareness +4. Drawback: -2 Constitution."},
    {"rodian", 263, 136572, 136573, "Racial traits: +2 Dexterity; Awareness +2. Drawback: -2 Charisma."},
    {"mirialan", 264, 136574, 136575, "Racial traits: +2 Dexterity; Reflex +1. Drawback: -2 Strength."},
    {"echani", 265, 136576, 136577, "Racial traits: Defense +1; melee and unarmed attack +1. Drawback: Persuade -2."},
    {"devaronian", 266, 136578, 136579, "Racial traits: immune to poison. Drawback: -2 Wisdom."},
    {"duros", 267, 136580, 136581, "Racial traits: +2 Intelligence; Computer Use +2. Drawback: -2 Constitution."},
    {"keldor", 268, 136582, 136583, "Racial traits: +2 Wisdom. Drawback: -2 Constitution."},
    {"trandoshan", 269, 136584, 136585,
     "Racial traits: +2 Strength; regenerates 1 HP every 6 seconds. Drawback: -2 Dexterity."},
    // The nine SWTOR species. The two strrefs are the KOTOR II ones; nothing reads them (feat.2da and the scripts carry
    // each game's own).
    {"sith", 278, 136790, 136791,
     "Racial traits: +2 Charisma; all saving throws against Force powers +2. Drawback: -2 Wisdom."},
    {"chagrian", 279, 136792, 136793, "Racial traits: +2 Constitution; Fortitude +2. Drawback: -2 Dexterity."},
    {"nikto", 280, 136794, 136795, "Racial traits: +2 Strength; Fortitude +1. Drawback: -2 Intelligence."},
    {"kaleesh", 281, 136796, 136797, "Racial traits: +2 Strength; Awareness +2. Drawback: -2 Charisma."},
    {"bothan", 282, 136798, 136799, "Racial traits: +2 Dexterity; Stealth +4. Drawback: -2 Constitution."},
    {"neimoidian", 283, 136800, 136801, "Racial traits: +2 Intelligence; Persuade +2. Drawback: Will -2."},
    {"advozse", 284, 136802, 136803, "Racial traits: +2 Wisdom; Awareness +2. Drawback: -2 Charisma."},
    {"arcona", 285, 136804, 136805, "Racial traits: +2 Constitution; Treat Injury +2. Drawback: Awareness -2."},
    {"evocii", 286, 136806, 136807, "Racial traits: +2 Wisdom; Treat Injury +2. Drawback: -2 Intelligence."}};
inline const Trait* find(const char* key) {
    for (const auto& t : traits)
        if (!std::strcmp(t.key, key)) return &t;
    return nullptr;
}
// 2 Dexterity corresponds to one point of attack modifier; never alter AC or saves.
inline int heal_amount(int amount, bool ithorian, int spell) {
    return ithorian && (spell == 10 || spell == 28 || spell == 134) && amount > 0 ? amount + amount / 2 : amount;
}
template <class Store> bool finish(Store& store, const char* species, bool valid) {
    if (!valid) return true;
    const auto* target = find(species);
    // IDs are exclusive to this namespaced feature; never touch native race feats.
    for (const auto& t : traits) {
        bool present = false;
        if (!store.has(t.feat, present)) return false;
        if (present && (!target || target->feat != t.feat) && !store.remove(t.feat)) return false;
    }
    if (!target) return true;
    bool present = false;
    if (!store.has(target->feat, present)) return false;
    if (!present && !store.add(target->feat)) return false;
    return store.has(target->feat, present) && present;
}
}
