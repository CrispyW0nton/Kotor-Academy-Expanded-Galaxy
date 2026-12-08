#pragma once
// Separate ring and pinky joints for the first-person Wookiee hands. Bodies (fpjoint_body_v006) carry 8 extra dummy
// nodes with the reserved name prefix "fpj_": fpj_<s>ringb / fpj_<s>pinkb under <s>cfngrb_g and fpj_<s>ringt /
// fpj_<s>pinkt under <s>cfngrt_g (s = l / r). Every native lookup walker (APPEAR01 snapshot, FP1 and FPV06 IO::resolve,
// FPV03P and FPV05 snapshots) skips fpj_ LEAVES (reserved below), so the APPEAR01 records and the FP rows of the
// 86-node body stay valid unchanged and an fpj_ node can never shift a table index. A body without fpj_ nodes is
// untouched by the skip. With no write an fpj_ node keeps its rest local, so ring and pinky follow K2's middle chain
// exactly as K2's one-chain middle-ring-pinky hand does (third person, FPJOINT01 off, self-check fallback). [kja]
// fp_joint01=1 (default 0 = the fpj_ Parts are never written: h26e behaviour) lets the pose stream write the fpj_
// Parts' local
// TRS from the authored rows fp_present_<family>_fngr_{rb,rt,pb,pt}_<l|r> (node-local to the K2 parent, qx,qy,qz,qw,px,py,pz) while
// the FPRIFLE01 authored step applies to that side, and makes the WOOKIEE01 grip curl bias yield on that side (authored
// fingers are final). Self-check at every body bind, one "FPJOINT01 bind" log line per change: switch on, APPEAR01
// exact record (= the lookup tables match the body skeleton once fpj_ leaves are skipped), all 8 joints found as leaf
// children of their parents in the bound map, owned by the Gob, Part+8 writable, Node rest == fp_joint01_rest_<joint>
// (1e-4). Any failure = fallback: no fpj_ write, rest locals, h26e/v003 behaviour; never a refusal of the body. A later
// fault restores the rest locals and disables writes until the next bind.
#include <cstdint>
#include <cmath>
namespace kja_fpj {
inline bool enabled = false; // [kja] fp_joint01
inline void (*logger)(const char*, ...) = nullptr;
constexpr int joint_count = 8;
inline const char* const joint_name[joint_count] = {"fpj_lringb", "fpj_lringt", "fpj_lpinkb", "fpj_lpinkt",
                                                    "fpj_rringb", "fpj_rringt", "fpj_rpinkb", "fpj_rpinkt"};
inline const char* const joint_parent[joint_count] = {"lcfngrb_g", "lcfngrt_g", "lcfngrb_g", "lcfngrt_g",
                                                      "rcfngrb_g", "rcfngrt_g", "rcfngrb_g", "rcfngrt_g"};
inline const wchar_t* const row_tag[4] = {L"fngr_rb", L"fngr_rt", L"fngr_pb",
                                          L"fngr_pt"}; // per side, joint order above
inline int side_of(int k) {
    return k < 4 ? 0 : 1;
}                                        // ArmOverride side: 0 = left, 1 = right
inline float rest_row[joint_count][7]{}; // fp_joint01_rest_<joint>: qx,qy,qz,qw,px,py,pz
inline bool rest_ok[joint_count]{};
// Reserved prefix test used by every walker (case-insensitive "fpj_"). Walkers skip only LEAF Parts with this prefix.
inline bool reserved(const char* n) {
    return n && (n[0] == 'f' || n[0] == 'F') && (n[1] == 'p' || n[1] == 'P') && (n[2] == 'j' || n[2] == 'J') &&
           n[3] == '_';
}
inline bool same_name(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *b; ++a, ++b) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
    }
    return *a == *b;
}
inline int joint_index(const char* n) {
    for (int k = 0; k < joint_count; ++k)
        if (same_name(n, joint_name[k])) return k;
    return -1;
}
// Node rest (Node+0x10: px,py,pz,qw,qx,qy,qz) against the INI row (qx,qy,qz,qw,px,py,pz); quaternion sign-insensitive.
inline bool rest_matches(int k, const float* node_rest, float tol = 1e-4f) {
    if (k < 0 || k >= joint_count || !rest_ok[k]) return false;
    const float* r = rest_row[k];
    for (int i = 0; i < 3; ++i) {
        const float d = node_rest[i] - r[4 + i];
        if (!(d <= tol && d >= -tol)) return false;
    }
    const float q[4] = {node_rest[4], node_rest[5], node_rest[6], node_rest[3]};
    float dp = 0, dm = 0;
    for (int i = 0; i < 4; ++i) {
        if (!std::isfinite(q[i])) return false;
        dp = std::fmax(dp, std::fabs(q[i] - r[i]));
        dm = std::fmax(dm, std::fabs(q[i] + r[i]));
    }
    return dp <= tol || dm <= tol;
}
} // namespace kja_fpj
