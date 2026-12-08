// Bind R (K2's own DefaultAction key, DIK 0x13) as the bridge's "interact" key in the Action context, AFTER
// kja_input::resolve.
//
// Why post-resolve: the JA side runs `kja_binds.cfg` from its own home (deployed by the launcher from the shared
// kja_keys_INPUT01 compiler, not by this DLL) and reports `kja_input_signature`; the bridge releases the native
// takeover on any mismatch ("INPUT02 signature mismatch"). Changing resolve's defaults would change Table::signature
// and break Live with every already-deployed JA binds file. This bind changes only the Action-context owner/action of
// one K2-owned key and the interact binding's key; Table::signature and Table::binds (JA-owned keys only) are untouched
// (tested).
//  - Action context: R -> Bridge "interact" (the K2 event is dropped by kja_input::Filter, as for Q/E/F).
//  - GUI and Classic: R stays K2's (vanilla DefaultAction in KOTOR mode, menus, Classic CM01).
//  - Refused (nothing changed) when the table is invalid, the user bound [bind.interact] explicitly, or R carries a K2
//    action other than DefaultAction (a user remap): R then stays K2's everywhere and INTERACT01 logs "key unbound".
#pragma once
#include "keymap_INPUT01_v001.h"
#include <string>

namespace kja_input {
inline bool interact01_bind(Table& t, int key, std::string& why) {
    why.clear();
    if (!t.valid) {
        why = "table_invalid";
        return false;
    }
    if (key < 1 || key >= 256) {
        why = "key";
        return false;
    }
    if (t.special("interact") >= 0) {
        why = "interact_already_bound";
        return false;
    }
    const std::string& a = t.action[Action][key];
    if (t.owners[Action][key] != K2 || !(a.empty() || a.rfind("action239:", 0) == 0)) {
        why = "occupied:" + (a.empty() ? std::string(owner_name(t.owners[Action][key])) : a);
        return false;
    }
    if (t.native_action[Action][key] >= 0) {
        why = "native_dispatch";
        return false;
    }
    t.owners[Action][key] = Bridge;
    t.action[Action][key] = "interact";
    for (auto& b : t.bindings)
        if (b.id == "interact") {
            b.key = key;
            b.contexts = 2;
        }
    return true;
}
}
