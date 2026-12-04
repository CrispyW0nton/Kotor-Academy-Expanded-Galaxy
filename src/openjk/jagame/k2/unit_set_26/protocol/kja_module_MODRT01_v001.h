/* MODRT01 v001 (Claude, 2026-10-06), GPL-2.0-only. Additive meaning for kja_mod_request.settings_flags, a MOD01b
 * protocol v2 field that every earlier writer left 0. Same mapping name, magic, version and sizes: no ABI change.
 *
 * K2 writes MANIFEST or LEGACY (either may carry HELD), or HELD alone, per frame:
 *   MANIFEST  K2 validated a READY [manifest.<module>] row (map name kja_<module>, content sha256, 36 u/m, origin 0)
 *             and runs the MOD01b REQUEST/READY epoch for it (epoch != 0, flags 7 while Live is wanted).
 *   LEGACY    legacy exemption (default: plcaa). epoch == 0, no devmap. K2 lets JA run live only while JA's own
 *             published mapname equals kja_<module>. A JA build that gates live on MOD01b READY must treat
 *             (fresh request && LEGACY && epoch == 0 && mapname == "kja_" + module) as module-ready.
 *             C007 v002: the JA engine additionally verifies the module (launch status row READY + legacy=1 + BSP
 *             sha256) before the game accepts it, and devmaps back to kja_<module> once when JA is elsewhere (also
 *             for LEGACY|HELD, while flags has ENABLED).
 *   HELD      K2 keeps this module in native KOTOR control (no READY row, refused row, failed epoch, loading).
 *             epoch == 0 or flags != 7; JA must not run live.
 *   READY     informational: K2 accepted JA's READY for the published epoch.
 */
#pragma once
#include "kja_module_MOD01b_v001.h"
enum {
    KJA_MODRT_MANIFEST = 1u << 0,
    KJA_MODRT_LEGACY   = 1u << 1,
    KJA_MODRT_HELD     = 1u << 2,
    KJA_MODRT_READY    = 1u << 3
};
#define KJA_MODRT_SCHEMA "KJA.MODRT01.manifest.v1"
