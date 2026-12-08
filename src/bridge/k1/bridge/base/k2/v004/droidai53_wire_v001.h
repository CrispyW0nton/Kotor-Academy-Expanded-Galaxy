#pragma once

// DROIDAI53 uses previously unused bits of existing records. No layout change.
namespace kja_droidai53 {
constexpr uint32_t Enabled = 1u << 23;  // kja_npc_k2::flags
constexpr uint32_t CueReady = 1u << 26; // published k2_defense, only with the DROIDTAC53 tag
constexpr unsigned RoleShift = 28;      // kja_npc_status::flags, outside the HK clip bits
constexpr unsigned DecisionShift = 8;   // status reserved[2], the hostile actor's unused FOLLOW branch
enum Role : unsigned { Support, Flanker, Suppressor, Closer };
enum Decision : unsigned {
    None,
    Hold,
    Advance,
    Flank,
    Retreat,
    Investigate,
    Search,
    Aim,
    Burst,
    Close,
    Damaged,
    Cue,
    NativeCue,
    Release,
    Cancel,
    Blocked
};
constexpr const char* roles[] = {"support", "flanker", "suppressor", "closer"};
constexpr const char* decisions[] = {"none",          "hold",    "advance", "flank",  "retreat",         "investigate",
                                     "search",        "aim",     "burst",   "close",  "damaged_retreat", "windup",
                                     "native_windup", "release", "cancel",  "blocked"};
constexpr unsigned decisionByte(Decision action, unsigned score) {
    return (unsigned(action) << 4) | (score & 15u);
}
static_assert(decisionByte(Cancel, 13) == 0xedu);
}
