#pragma once
//  GPL-2.0-only. Value policy; never writes a K2 cursor reason or ShowCursor count.
namespace kja_fix13r {
struct CursorState {
    bool initialized = false, native = false, requested = false, world = false, module_allowed = false,
         area_match = false;
    bool action = false, active = false, ja_owner = false, classic = false, console = false;
};
inline const char* cursor_reason(const CursorState& s) {
    if (!s.initialized || !s.native) return "inert";
    if (!s.requested) return "disabled";
    if (!s.world) return "no_world";
    if (!s.module_allowed) return "module_held";
    if (!s.area_match) return "area_changed";
    if (!s.action) return "classic_mode";
    if (s.console) return "console";
    if (!s.active || !s.ja_owner || s.classic) return "k2_control";
    return "gameplay";
}
inline bool area_mode(const CursorState& s) {
    return s.initialized && s.native && s.requested && s.world && s.module_allowed && s.area_match && s.action;
}
inline bool cursor_owned(const CursorState& s) {
    return area_mode(s) && s.active && s.ja_owner && !s.classic && !s.console;
}
}
