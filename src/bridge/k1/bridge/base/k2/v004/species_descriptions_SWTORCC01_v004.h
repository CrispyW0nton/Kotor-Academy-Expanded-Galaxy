#pragma once
#include <cstring>
namespace kja_species {
struct Description {
    const char* key;
    const char* text;
};
inline constexpr Description descriptions[] = {
    {"human",
     "Humans are a diverse species found across the galaxy. Racial traits: +1 to every skill. Drawback: Awareness -2."},
    {"twilek",
     "Twi'leks are a species with two head-tails called lekku. Racial traits: Persuade +4; +2 Charisma. Drawback: -2 Wisdom. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"zabrak", "Zabraks are a horned humanoid species. Racial traits: Fortitude +2; Will +2. Drawback: Persuade -2."},
    {"mirialan",
     "Mirialans are humanoids known for their geometric facial tattoos. Racial traits: +2 Dexterity; Reflex +1. Drawback: -2 Strength."},
    {"devaronian",
     "Devaronians are a humanoid species from Devaron. Racial traits: immune to poison. Drawback: -2 Wisdom."},
    {"togruta",
     "Togruta have distinctive montrals and lekku, which are part of their species appearance. Racial traits: +2 Dexterity; Awareness +4. Drawback: -2 Constitution."},
    {"echani",
     "Echani are humanoids known for their martial traditions. Racial traits: Defense +1; melee and unarmed attack +1. Drawback: Persuade -2."},
    {"wookiee",
     "Wookiees are tall, fur-covered beings from Kashyyyk. Racial traits: Strength +2; Constitution +2; ranged attack -1 (-2 Dexterity equivalent); damage +2 below 50% HP. Whole-body equipment: belt, energy shield, implant, weapons only."},
    {"rodian",
     "Rodians have large eyes, antennae and a distinctive snout. Racial traits: +2 Dexterity; Awareness +2. Drawback: -2 Charisma."},
    {"duros",
     "Duros are a large-eyed species with a long history of space travel. Racial traits: +2 Intelligence; Computer Use +2. Drawback: -2 Constitution."},
    {"trandoshan",
     "Trandoshans are a reptilian species. Racial traits: +2 Strength; regenerates 1 HP every 6 seconds. Drawback: -2 Dexterity."},
    {"keldor",
     "Kel Dor are a species from Dorin who wear breathing masks away from their homeworld. Racial traits: +2 Wisdom. Drawback: -2 Constitution."},
    {"nautolan",
     "Nautolans are an amphibious species with long head-tresses. Racial traits: +2 Constitution; Awareness +2. Drawback: -2 Intelligence."},
    {"gran",
     "Gran are a three-eyed humanoid species. Racial traits: +2 Constitution; immune to stun and knockdown. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"bith",
     "Bith are a large-headed species known for fine sensory perception. Racial traits: +2 Intelligence; Computer Use +4; Repair +4. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"quarren",
     "Quarren are an aquatic species with facial tentacles. Racial traits: +2 Wisdom; all saving throws against Force powers +2. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"sullustan",
     "Sullustans are a species from the underground settlements of Sullust. Racial traits: +2 Dexterity; Awareness +4. Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"weequay",
     "Weequay are a tough-skinned humanoid species from Sriluur. Racial traits: Energy damage resistance 2/- (unlimited absorption). Whole-body equipment: belt, energy shield, implant and weapons only."},
    {"cathar", "Cathar are a feline species known for keen reflexes. Racial traits: +2 Dexterity. Drawback: Will -2."},
    {"sith",
     "Sith Purebloods are the red-skinned descendants of the ancient Sith species. Racial traits: +2 Charisma; all saving throws against Force powers +2. Drawback: -2 Wisdom."},
    {"chagrian",
     "Chagrians are a horned amphibious species from Champala. Racial traits: +2 Constitution; Fortitude +2. Drawback: -2 Dexterity."},
    {"nikto",
     "Nikto are a hardy reptilian species with leathery skin and facial horns. Racial traits: +2 Strength; Fortitude +1. Drawback: -2 Intelligence."},
    {"kaleesh",
     "Kaleesh are a warrior species from Kalee. Racial traits: +2 Strength; Awareness +2. Drawback: -2 Charisma."},
    {"bothan",
     "Bothans are a furred species from Bothawui known for their spy networks. Racial traits: +2 Dexterity; Stealth +4. Drawback: -2 Constitution."},
    {"neimoidian",
     "Neimoidians are a species of merchants and negotiators from Neimoidia. Racial traits: +2 Intelligence; Persuade +2. Drawback: Will -2."},
    {"advozse",
     "Advozse are a horned species from Riflor with large dark eyes. Racial traits: +2 Wisdom; Awareness +2. Drawback: -2 Charisma."},
    {"arcona",
     "Arcona are a reptilian species from the desert world Cona. Racial traits: +2 Constitution; Treat Injury +2. Drawback: Awareness -2."},
    {"evocii",
     "Evocii are the original people of Hutta. Racial traits: +2 Wisdom; Treat Injury +2. Drawback: -2 Intelligence."},
};
inline const char* description(const char* key) {
    for (const auto& s : descriptions)
        if (!std::strcmp(key, s.key)) return s.text;
    return "Species unavailable.";
}
}
