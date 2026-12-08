#pragma once
#include "console04_policy_KSECON02_v001.h"
// Pure command/catalog policy. No native calls, save APIs, filesystem writes, or GL.
namespace kja_console04 {
struct Feature {
    const char* title;
    const char* command;
    const char* status;
    const char* reason;
};
inline const Feature features[] = {
    {"Identity", "identity", "PARTIAL", "Live appearance and undo. Name/gender read."},
    {"Classes / level", "classes", "PARTIAL", "Native class add: no undo. Level set unavailable."},
    {"Attributes", "attributes", "DONE", "native base 1..99; derived HP/FP/saves/defence read; undo"},
    {"Skills", "skills", "DONE", "all eight native base 0..99; modified ranks read; undo"},
    {"Feats", "feats", "SOURCE", "Loaded row set, remaining uses, undo; all has no undo."},
    {"Force powers / forms", "powers", "PARTIAL", "Explicit class owner; switch before active form removal."},
    {"HP / FP", "vitals", "PARTIAL", "Native sets and undo within engine limits."},
    {"Alignment", "align", "SOURCE", "Native adjust and readback. No undo."},
    {"XP / credits / materials", "economy", "PARTIAL", "Credits/materials with undo; XP increase only, no undo."},
    {"Inventory", "inventory", "PARTIAL", "Native give and stack. Give has no undo."},
    {"Equipment", "equipment", "REFUSED",
     "native per-slot read; equip/unequip completion/undo acknowledgement unqualified"},
    {"Party / influence", "party", "PARTIAL",
     "Verified retail capacity and roster edits; extended slots and leader unavailable."},
    {"Globals / locals", "global", "DONE",
     "live name table; bool/number/string get/set/undo; developer global writes; bounded locals"},
    {"Journal", "journal", "PARTIAL", "Set/remove existing live tags. No undo."},
    {"World", "world", "PARTIAL", "Read difficulty, played time and cheat state."},
    {"Save metadata", "saveonly", "NOT APPLICABLE LIVE",
     "save label/thumbnail/order belong to serialized save metadata; no save writes; deck/records not exposed here"}};
inline const char* initial[] = {
    "identity", "classes",        "attributes", "skills",     "feats list",  "powers list",  "vitals", "align",
    "economy",  "inventory list", "equipment",  "party list", "global list", "journal list", "world",  "saveonly"};
inline const char* undo_kinds[] = {"appearance", "classes", "attributes", "skills",    "feats",     "powers",
                                   "vitals",     "align",   "economy",    "inventory", "equipment", "party",
                                   "global",     "journal", "world",      "saveonly"};
static_assert(std::size(kja_ksecon02::help) == std::size(features));
struct Control {
    int feature;
    const char* title;
    const char* command;
};
inline const Control controls[] = {
    // KSECON02 adds field templates here.
    {4, "Live remaining uses (row ID)", "feats uses "},
    {5, "Switch learned form (row ID)", "powers forms switch "},
    {5, "Grant form (row ID, class position, force)", "powers forms add "},
    {5, "Remove form (row ID, class position, force)", "powers forms remove "},
    {6, "Set maximum FP", "vitals maxfp "},
    {8, "Add credits (signed delta)", "economy add credits "},
    {9, "Give (UTI resref, count)", "inventory give "},
    {11, "Read roster capacity", "party capacity"},
    {13, "Remove quest entry (tag, force)", "journal remove "},
    {1, "Class add (row ID, force)", "classes add "},
    {2, "Set STR", "attributes str "},
    {2, "Set DEX", "attributes dex "},
    {2, "Set CON", "attributes con "},
    {2, "Set INT", "attributes int "},
    {2, "Set WIS", "attributes wis "},
    {2, "Set CHA", "attributes cha "},
    {3, "Computer use", "skills computer "},
    {3, "Demolitions", "skills demolitions "},
    {3, "Stealth", "skills stealth "},
    {3, "Awareness", "skills awareness "},
    {3, "Persuade", "skills persuade "},
    {3, "Repair", "skills repair "},
    {3, "Security", "skills security "},
    {3, "Treat injury", "skills treatinjury "},
    {4, "Choose feats...", "feats pick"},
    {4, "Known feats (filter, page)", "feats list "},
    {4, "Search editable feats", "feats search "},
    {4, "Add feat (row ID, force)", "feats add "},
    {4, "Remove feat (row ID, force)", "feats remove "},
    {4, "Grant all feats (force)", "feats all"},
    {5, "Choose Force powers...", "powers pick"},
    {5, "Known powers (filter, page)", "powers list "},
    {5, "Add power (row ID, class position, force)", "powers add "},
    {5, "Remove power (row ID, class position, force)", "powers remove "},
    {5, "Known forms", "powers forms"},
    {5, "Undo power or form grant/removal", "undo powers"},
    {6, "Read HP / FP", "vitals"},
    {6, "Set current HP", "vitals hp "},
    {6, "Set max HP", "vitals maxhp "},
    {6, "Set FP", "vitals fp "},
    {7, "Read alignment", "align"},
    {7, "Set alignment", "align "},
    {8, "Read XP / credits / materials", "economy"},
    {8, "Set credits", "economy set credits "},
    {8, "Set components", "economy set components "},
    {8, "Add components", "economy add components "},
    {8, "Set chemicals", "economy set chemicals "},
    {8, "Add chemicals", "economy add chemicals "},
    {8, "Undo materials", "undo materials"},
    {8, "Increase XP", "economy set xp "},
    {9, "List inventory (page)", "inventory list "},
    {9, "Open item browser (controlled)", "inventory add"},
    {9, "Set stack (item id, count)", "inventory stack "},
    {9, "Remove item [NOT DONE]", "inventory remove "},
    {9, "Upgrades [NOT DONE]", "inventory upgrade "},
    {10, "Read equipment slots", "equipment"},
    {10, "Equip [NOT DONE]", "equipment equip "},
    {10, "Unequip [NOT DONE]", "equipment unequip "},
    {11, "Read party manager", "party list"},
    {11, "Set influence (slot, value)", "party influence "},
    {11, "Set selectable (DEV; slot, 0/1)", "party selectable "},
    {11, "Availability (slot, flag, UTC for 1, force)", "party available "},
    {11, "Add follower (slot, object ID, force)", "party add "},
    {11, "Remove follower (slot, force)", "party remove "},
    {11, "Leader [NOT DONE]", "party leader "},
    {12, "List live global names", "global list "},
    {12, "Get global", "global get "},
    {12, "Set global (DEV)", "global set "},
    {12, "Read local numbers", "local list number"},
    {12, "Read local booleans", "local list bool"},
    {12, "Set local number (index, value)", "local set number "},
    {12, "Set local bool (index, 0/1)", "local set bool "},
    {12, "Undo local", "undo local"},
    {13, "Journal list (filter, page)", "journal list "},
    {13, "Read quest state", "journal get "},
    {13, "Set quest state (tag, state, force)", "journal set "},
    {14, "Read world", "world"},
    {14, "Read elapsed seconds", "world time"},
    {14, "Set time [refused]", "world time "},
    {14, "Set difficulty [refused]", "world difficulty "},
    {14, "Read cheat-used byte", "world cheat_used"},
    {15, "Why save metadata is N/A live", "saveonly"}};
inline const char* abilities[] = {"str", "dex", "con", "int", "wis", "cha"};
inline const char* skill_names[] = {"computer", "demolitions", "stealth",  "awareness",
                                    "persuade", "repair",      "security", "treatinjury"};
inline int named_index(const std::string& value, const char* const* names, int n) {
    const auto q = kja_devcon::lower(value);
    int id = -1;
    if (kja_devcon::integer(q, 0, n - 1, id)) return id;
    for (int i = 0; i < n; ++i)
        if (q == names[i]) return i;
    return -1;
}
inline bool owns(const std::string& cmd) {
    for (const char* s :
         {"editor",    "kse",        "who",   "identity", "name",  "gender",  "portrait", "appearance", "soundset",
          "classes",   "attributes", "attr",  "skills",   "feats", "powers",  "vitals",   "align",      "economy",
          "inventory", "equipment",  "party", "global",   "local", "journal", "world",    "saveonly",   "undo"})
        if (cmd == s) return true;
    return false;
}
inline const char* usage(const std::string& cmd) {
    if (cmd != "kse" && cmd != "editor" && cmd != "undo" && cmd != "who" && cmd != "global" && cmd != "local" &&
        cmd != "attributes" && cmd != "skills")
        for (size_t n = 0; n < std::size(features); ++n)
            if (cmd == features[n].command) return kja_ksecon02::help[n];
    if (cmd == "editor")
        return "editor opens Editor tab; who, identity, classes, attributes, skills, feats, powers, vitals, align, economy, inventory, equipment, party, global, local, journal, world, saveonly, undo; help <command> gives ranges; all results are source-only until seen in game";
    if (cmd == "kse")
        return "kse | feature table (DONE means source implemented; REFUSED groups may have supported individual commands; native acceptance pending)";
    if (cmd == "who")
        return "who | who controlled | who pc | who <exact tag|exact quoted name|NPC slot 0..11> | who slot <NPC slot> | who active <active index> (inactive NPC save records have no qualified live object)";
    if (cmd == "identity")
        return "identity | identity name/gender/portrait/soundset [value] | appearance list [filter] [page] | appearance <row id|unique label>; only appearance mutates; native disguise refuses";
    if (cmd == "classes")
        return "classes | classes set/add/prestige ... (NOT DONE: no qualified manual native level-up transaction; use CONSOLE03 xp/level)";
    if (cmd == "attributes" || cmd == "attr")
        return "attributes | attributes <str|dex|con|int|wis|cha|0..5> <1..99>; native base set using AdjustCreatureAttributes, derived re-read; undo attributes";
    if (cmd == "skills")
        return "skills | skills <computer|demolitions|stealth|awareness|persuade|repair|security|treatinjury|0..7> <0..99>; undo skills";
    if (cmd == "feats")
        return "feats list [filter] [page] | feats search [filter] [page] | feats add/remove <name|id> force | undo feats. Loaded passive feat rows only. Batch refused.";
    if (cmd == "powers")
        return "powers list [filter] [page] | powers add/remove <name|id> force | powers forms [add/remove <name|id> force] | undo powers | undo forms. One native class, matching loaded row. Switch away before removing a form.";
    if (cmd == "vitals")
        return "vitals | vitals hp <1..native max> | undo vitals. Living target without temporary HP. Arbitrary max HP and FP setters refused. CONSOLE03 heal/fp commands remain available.";
    if (cmd == "align")
        return "align (read 0..100) | align <0..100> NOT DONE: native setter located, full portrait/aura refresh qualification pending";
    if (cmd == "economy")
        return "economy | economy set credits <0..999999999> | undo economy | economy get <components|chemicals> | economy set/add <components|chemicals> <integer> | undo materials. XP lowering and XP undo refused.";
    if (cmd == "inventory")
        return "inventory list [page] | inventory stack <decimal item object id> <1..99> | inventory add (CONSOLE02 item browser; gives to controlled actor) | inventory remove/upgrade NOT DONE; undo inventory";
    if (cmd == "equipment")
        return "equipment [slot 0..19]; native slot read; equipment equip/unequip NOT DONE: queued action completion/undo path not qualified";
    if (cmd == "party")
        return "party list | party influence <NPC slot 0..11> [0..100] | party selectable <NPC slot 0..11> [0|1]; selectable needs [devcon] developer=1; other membership/availability/leader mutations NOT DONE; undo party";
    if (cmd == "global")
        return "global list [filter] [page] | global get <live name> | global set <live name> <quoted string|bool 0/1|signed number -128..127>; set/undo needs [devcon] developer=1; location globals read-only; undo global";
    if (cmd == "local")
        return "local list [bool|number] [page] | local get <bool|number> <index> | local set <bool|number> <index> <value>; bool index 0..127 value 0/1; number index 0..31 value 0..127; undo local";
    if (cmd == "journal")
        return "journal list [filter] [page] | journal get <catalog tag>; journal set NOT DONE: native AddJournalQuestEntry touches multiple party journals; complete reversible old-state capture unqualified";
    if (cmd == "world")
        return "world | world time | world cheat_used. Elapsed seconds and serialized cheat-used byte are read-only. Difficulty and time setters refused.";
    if (cmd == "saveonly")
        return "saveonly: save name, thumbnail, slot ordering NOT APPLICABLE LIVE (serialized metadata); pazaak/swoop editor has no qualified live path; this console never opens a save file";
    if (cmd == "undo")
        return "undo <appearance|attributes|skills|feats|powers|vitals|maxhp|fp|maxfp|materials|inventory|party|global|local|economy>. Same scope and target incarnation. Applied value must still match.";
    return "identity <name|gender|portrait|soundset> [value]: native setter/refresh unqualified; name/gender are read-only";
}
inline std::string token(const std::string& name) {
    std::string s;
    for (unsigned char c : name) {
        if (c >= 'A' && c <= 'Z')
            s += char(c + 32);
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            s += char(c);
        else if (!s.empty() && s.back() != '_')
            s += '_';
    }
    if (!s.empty() && s.back() == '_') s.pop_back();
    return s;
}
inline bool page_arg(const std::vector<std::string>& a, size_t at, int& page) {
    page = 0;
    return a.size() <= at || (a.size() == at + 1 && kja_devcon::integer(a[at], 0, 4095, page));
}
inline bool contains(const std::string& a, const std::string& b) {
    return kja_devcon::lower(a).find(kja_devcon::lower(b)) != std::string::npos;
}
inline std::vector<std::string> complete(const std::string& line, size_t cursor) {
    std::vector<std::string> out;
    const auto s = line.substr(0, cursor);
    auto p = kja_devcon::parse(s);
    if (!p.error.empty()) return out;
    const bool space = !s.empty() && s.back() == ' ';
    const size_t at = p.words.size() + (space ? 1 : 0);
    const auto word = space || p.words.empty() ? std::string() : kja_devcon::lower(p.words.back());
    if (at <= 1) {
        for (const char* c : {"editor",    "kse",   "who",    "identity", "appearance", "classes", "attributes",
                              "skills",    "feats", "powers", "vitals",   "align",      "economy", "inventory",
                              "equipment", "party", "global", "local",    "journal",    "world",   "undo"})
            if (std::string(c).compare(0, word.size(), word) == 0) out.push_back(c);
        return out;
    }
    const auto cmd = kja_devcon::lower(p.words[0]);
    if (cmd == "feats" && at == 3) {
        for (const auto& f : feats) {
            const auto t = token(f.name);
            if (std::string(f.label).compare(0, word.size(), word) == 0) out.push_back(f.label);
            if (t.compare(0, word.size(), word) == 0) out.push_back(t);
            if (std::to_string(f.id).compare(0, word.size(), word) == 0) out.push_back(std::to_string(f.id));
        }
    }
    if (cmd == "attributes" || cmd == "attr")
        for (const auto* n : abilities)
            if (at == 2 && std::string(n).compare(0, word.size(), word) == 0) out.push_back(n);
    if (cmd == "skills")
        for (const auto* n : skill_names)
            if (at == 2 && std::string(n).compare(0, word.size(), word) == 0) out.push_back(n);
    return out;
}
}
