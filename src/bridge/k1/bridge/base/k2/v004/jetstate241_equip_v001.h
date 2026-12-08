//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "jetstate241_policy_v001.h"

namespace jetstate241 {
// Host-side data only. Keep the memo with the native actor incarnation over a JKA release/regrant. Object IDs and an
// explicit empty left hand survive slot remapping; the native inventory provider verifies them at dispatch.
struct Loadout {
    std::uint32_t right = 0, left = 0;
};
constexpr bool same(Loadout a, Loadout b) {
    return a.right == b.right && a.left == b.left;
}
struct Blade {
    std::uint32_t id = 0;
    bool vibro = false, owned = false, plot = false, authored = false;
};
struct LoadoutMemo {
    Loadout guns{};
    std::uint32_t blade = 0;
    Draw pending = Draw::none;
    bool selectionDone = false, managed = false;
    int readyAt = 0;
};

// Inventory implements chooseOwned, grantAuthored and owns(id). An authored row supplies the finite provider pool and
// persisted seeded pick. grantAuthored makes one native item or reports failure. No pose-side item.
template <class Inventory>
Loadout planDraw(LoadoutMemo& memo, Draw want, Loadout worn, bool ranged, bool authGrant, int now,
                 Inventory& inventory) {
    if (want == Draw::none || memo.pending != Draw::none || now < memo.readyAt) return {};
    if (want == Draw::guns) {
        if (!memo.managed || !memo.guns.right || !inventory.owns(memo.guns.right) ||
            (memo.guns.left && !inventory.owns(memo.guns.left)) || same(worn, memo.guns))
            return {};
        return memo.guns;
    }
    if (!ranged || !worn.right || !inventory.owns(worn.right) || (worn.left && !inventory.owns(worn.left))) return {};
    if (!memo.selectionDone) {
        memo.selectionDone = true;
        const auto owned = inventory.chooseOwned();
        if (owned.id && owned.owned && owned.vibro && !owned.plot)
            memo.blade = owned.id;
        else if (authGrant) {
            const auto grant = inventory.grantAuthored();
            if (grant.id && grant.owned && grant.vibro && grant.authored && !grant.plot) memo.blade = grant.id;
        }
    }
    if (!memo.blade || !inventory.owns(memo.blade)) return {};
    // Snapshot the equipped gun pair when entering melee, including a real native change by a script while ranged.
    memo.guns = worn;
    return {memo.blade, 0};
}

inline bool beginDraw(LoadoutMemo& memo, Draw want, Loadout request, int now) {
    if (!request.right || want == Draw::none || memo.pending != Draw::none || now < memo.readyAt) return false;
    memo.pending = want;
    if (want == Draw::blade) memo.managed = true; // A partial native swap may need recovery.
    memo.readyAt = now + 800;
    return true;
}

inline bool finishDraw(LoadoutMemo& memo, Loadout worn, int now) {
    if (memo.pending == Draw::none) return false;
    const bool melee = memo.pending == Draw::blade;
    const bool confirmed = same(worn, melee ? Loadout{memo.blade, 0} : memo.guns);
    if (!confirmed && now < memo.readyAt) return false;
    if (confirmed) memo.managed = melee;
    memo.pending = Draw::none;
    return confirmed;
}
}
