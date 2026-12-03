#pragma once

namespace kja_ksecon02 {

// Trailing flags are ordered deliberately so a confirmation has one replay spelling.
struct Flags {
    size_t count;
    bool force;
    bool confirm;
};

inline Flags flags(const std::vector<std::string>& words) {
    size_t count = words.size();
    const bool confirm = count > 1 && kja_devcon::lower(words[count - 1]) == "confirm";
    if (confirm) --count;
    const bool force = count > 1 && kja_devcon::lower(words[count - 1]) == "force";
    if (force) --count;
    return {count, force, confirm};
}

inline bool safe_key(const std::string& key, size_t limit) {
    if (key.empty() || key.size() > limit) return false;
    for (const unsigned char ch : key)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_'))
            return false;
    return true;
}

inline constexpr const char* irreversible = "undo=none (load a save to revert)";
inline constexpr const char* help[] = {
    "Identity: identity name, gender, appearance, portrait and soundset. Use help kse for argument ranges and confirmation.",
    "Classes: classes reads the sheet. classes add <loaded class ID> force uses native advancement. Arbitrary level history edits are pending.",
    "Attributes: all six base attributes, set and undo.",
    "Skills: all eight base ranks, set and undo.",
    "Feats: list/search, add/remove <row> force, all force, and uses <row> [remaining]. Use help kse for confirmation and undo.",
    "Powers: add/remove per class. Forms can switch, clear, or be removed after a confirming repeat when active.",
    "HP/FP: vitals hp/maxhp/fp/maxfp <amount>. History HP edits and maximum-FP clamps require confirmation.",
    "Alignment: align <0..100> invokes native alignment and feedback. No undo. Check portrait and aura in the native sheet.",
    "Economy: set/add credits/components/chemicals, and set xp within admitted level-history bounds.",
    "Inventory: list, give, stack, remove and check. Workbench upgrades remain pending.",
    "Equipment: equipment [slot], equip <item> <slot>, unequip <slot>, and check.",
    "Party: retail roster edits and leader. Expanded roster mutation remains pending.",
    "Globals/locals: typed live values, set and undo. The cheat-used byte is read only.",
    "Journal: journal set <active tag> <positive state> force and journal remove <active tag> force have no undo. Set may award quest XP. Adding absent tags is unavailable.",
    "World: world difficulty [row], world time [seconds], and the read-only cheat-used value.",
    "Save metadata: save names, slots and thumbnails are NOT APPLICABLE LIVE.",
};

inline constexpr const char* kse_help[] = {
    "help kse | kse - Show command usage and the coverage summary.",
    "No-undo commands require a confirming repeat as indicated in their result. Restore a copied save to revert.",
    "editor | who [pc|controlled|party|object ID] - Open the editor or choose its live target.",
    "identity - Show the selected actor's live identity.",
    "identity appearance <row> - Set a loaded appearance. Use undo appearance.",
    "identity appearance list [filter] [page] - Browse appearance rows.",
    "identity portrait [row [confirm]] - Read or set a loaded server portrait.",
    "identity name [first [last] [confirm]] - Read or rename the selected actor in the English locale.",
    "identity gender [0..4 [confirm]] - Read or change the saved gender value.",
    "identity soundset [row|none [confirm]] - Read or change the native soundset and refresh its client audio.",
    "classes - Show classes and levels.",
    "classes add <row> force [confirm] - Add a loaded class by native advancement.",
    "classes set <level> - Pending. Requires a coherent native level-history transaction.",
    "attributes [name [value]] - Show or edit a base attribute.",
    "skills [name [value]] - Show or edit a base skill rank.",
    "feats list [filter] [page] - List the actor's learned feats.",
    "feats search [filter] [page] - Find feat definitions admitted against the live rules.",
    "feats add <row> force - Grant a loaded feat.",
    "feats remove <row> force - Remove a loaded feat.",
    "feats all force [confirm] - Grant all admitted loaded feats.",
    "feats uses <row> [remaining [confirm]] - Read or set a tracked feat's remaining uses.",
    "powers list [filter] [page] - List learned powers.",
    "powers add <row> class <1|2> force - Learn a loaded power in one class.",
    "powers remove <row> class <1|2> force - Remove a learned power from one class.",
    "powers forms - List forms.",
    "powers forms add <row> class <1|2> force - Learn a loaded form in one class.",
    "powers forms remove <row> class <1|2> force [confirm] - Remove a form. The active form requires confirmation.",
    "powers forms switch <row> [confirm] - Activate a learned form.",
    "powers forms clear [confirm] - Clear the active server form before removing the last learned form.",
    "vitals - Show native HP, FP and defenses.",
    "vitals hp <amount> - Set living current HP.",
    "vitals maxhp <amount> [confirm] - Set base or history-derived maximum HP.",
    "vitals fp <amount> - Set current FP within the native maximum.",
    "vitals maxfp <amount> [confirm] - Set maximum FP. A current-FP reduction requires confirmation.",
    "align <0..100> [confirm] - Set numeric alignment.",
    "economy - Show XP, credits, components and chemicals.",
    "economy set xp <amount> [confirm] - Set XP within admitted level-history bounds.",
    "economy set <credits|components|chemicals> <total> - Set a native balance.",
    "economy add <credits|components|chemicals> <delta> - Apply a signed balance change.",
    "economy get <components|chemicals> - Read a material balance.",
    "inventory [list [page]] - List carried items and object IDs.",
    "inventory add - Open the item browser.",
    "inventory give <UTI resref> <quantity> [confirm] - Grant an item to the selected actor.",
    "inventory stack <item> <count> - Set an owned item's stack size.",
    "inventory remove <item> [confirm] - Queue destruction of an owned, carried nonplot item.",
    "inventory check - Check the pending removal.",
    "inventory upgrade - Pending. Requires the native workbench transaction.",
    "equipment [slot] - Read all equipment or one native slot.",
    "equipment equip <item> <slot> [confirm] - Queue equipping a carried item.",
    "equipment unequip <slot> [confirm] - Queue returning an equipped item to inventory.",
    "equipment check - Check slot completion and ownership of affected items.",
    "party [list] - List retail roster entries when the owner is admitted.",
    "party capacity - Read the admitted retail roster capacity.",
    "party add <slot> <object ID> force [confirm] - Recruit a live follower to an available slot.",
    "party remove <slot> force [confirm] - Remove an active follower.",
    "party available <slot> [0|1 [UTC] force [confirm]] - Read or change retail availability.",
    "party selectable <slot> [0|1] - Read or change retail selectability.",
    "party influence <slot> [0..100] - Read or change retail influence.",
    "party leader [0..11|pc force [confirm]] - Read or switch the controlled actor.",
    "global list [filter] [page] - List runtime globals.",
    "global get <name> - Read a runtime global.",
    "global set <name> <value> - Change a writable runtime global.",
    "local list [bool|number] [page] - List actor locals.",
    "local get <bool|number> <index> - Read an actor local.",
    "local set <bool|number> <index> <value> - Change an actor local.",
    "journal list [filter] [page] - List catalog tags and native journal states.",
    "journal get <tag> - Read a catalog quest's current state.",
    "journal set <active tag> <state> force [confirm] - Change an existing quest state.",
    "journal remove <tag> force [confirm] - Remove an existing quest state.",
    "world - Show live options, elapsed time and cheat-used state.",
    "world difficulty [row [confirm]] - Read or change live gameplay difficulty.",
    "world time [seconds [confirm]] - Read or rebase the save's active play clock.",
    "world cheat_used - Read the save's cheat-used state.",
    "saveonly - List operations that belong to the save file.",
    "undo <kind> - Reverse the latest supported edit of that kind.",
};

} // namespace kja_ksecon02
