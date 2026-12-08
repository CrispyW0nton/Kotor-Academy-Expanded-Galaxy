#pragma once
#include <cstdint>
#include <cstring>
// Policy only. No engine, filesystem, profile or save services.
namespace kja_menuswitch02 {
enum class Campaign { invalid, k1, k2 };
inline Campaign campaign(const char* s) {
    return s && !std::strcmp(s, "k1") ? Campaign::k1 : s && !std::strcmp(s, "k2") ? Campaign::k2 : Campaign::invalid;
}
inline const char* name(Campaign c) {
    return c == Campaign::k1 ? "k1" : c == Campaign::k2 ? "k2" : "invalid";
}
struct Safety {
    bool enabled = false, exact = false, ui = false, attached = false, main_menu = false;
    bool sole_panel = false, top_focus = false, foreground = false, module_absent = false;
    bool transition_idle = false, save_idle = false, retiring = false, quit_posted = false;
};
inline bool safe(const Safety& s) {
    return s.enabled && s.exact && s.ui && s.attached && s.main_menu && s.sole_panel && s.top_focus && s.foreground &&
           s.module_absent && s.transition_idle && s.save_idle && !s.retiring && !s.quit_posted;
}
enum class Selection { refused, active, unavailable, target };
inline Selection select(Campaign source, Campaign clicked, bool ready) {
    if (source == Campaign::invalid || clicked == Campaign::invalid) return Selection::refused;
    if (source == clicked) return Selection::active;
    return ready ? Selection::target : Selection::unavailable;
}
// Win32 FILETIME ticks, exactly 100 ns. Exactly 60 s remains fresh; future is refused.
inline bool replaceable(std::uint64_t now, std::uint64_t written) {
    return now > written && now - written > 600000000ULL;
}
inline const char* texture(Campaign source, Campaign side, bool ready, bool focus) {
    if (side == Campaign::k1)
        return source == side ? (focus ? "egs_k1af" : "egs_k1a")
               : ready        ? (focus ? "egs_k1f" : "egs_k1")
                              : (focus ? "egs_k1offf" : "egs_k1off");
    return source == side ? (focus ? "egs_k2af" : "egs_k2a")
           : ready        ? (focus ? "egs_k2f" : "egs_k2")
                          : (focus ? "egs_k2offf" : "egs_k2off");
}
} // namespace kja_menuswitch02

// Pure policy, canonical wire bytes and replay bounds. C++14.
#include <cstdio>
#include <limits>
namespace kja_menuswitch02 {
enum class SwitchMode { select, restart, invalid };
enum class Action { none, new_game, load_game };
inline SwitchMode switch_mode(const char* s) {
    return s && !std::strcmp(s, "select")    ? SwitchMode::select
           : s && !std::strcmp(s, "restart") ? SwitchMode::restart
                                             : SwitchMode::invalid;
}
inline const char* action_name(Action a) {
    return a == Action::new_game ? "new" : a == Action::load_game ? "load" : "none";
}
inline Action action_value(const char* s) {
    return s && !std::strcmp(s, "new")    ? Action::new_game
           : s && !std::strcmp(s, "load") ? Action::load_game
                                          : Action::none;
}
inline Selection choose(Campaign selected, Campaign running, Campaign clicked, bool ready) {
    if (selected == Campaign::invalid || running == Campaign::invalid || clicked == Campaign::invalid)
        return Selection::refused;
    if (selected == clicked) return Selection::active;
    return clicked == running || ready ? Selection::target : Selection::unavailable;
}
enum class Navigation { native, restart, refuse };
inline Navigation navigate(Campaign running, Campaign selected, SwitchMode mode, bool ready, bool idle) {
    if (running == selected && running != Campaign::invalid) return Navigation::native;
    if (mode != SwitchMode::select || running == Campaign::invalid || selected == Campaign::invalid)
        return Navigation::refuse;
    return ready && idle ? Navigation::restart : Navigation::refuse;
}
inline unsigned menu_slot(unsigned byte_value) {
    return byte_value < 5 ? byte_value + 1 : 1;
}
// Slot 05 needs an independently constructed saved-PC appearance. Remote preview deliberately uses Sion instead; local
// native slot 05 is retained untouched.
inline unsigned remote_slot(unsigned slot) {
    return slot >= 1 && slot <= 4 ? slot : 1;
}
struct WireCursor {
    const char* data;
    std::size_t size, pos = 0;
    bool literal(const char* s) {
        const auto n = std::strlen(s);
        if (pos > size || n > size - pos || std::memcmp(data + pos, s, n)) return false;
        pos += n;
        return true;
    }
    bool number(std::uint64_t& v) {
        v = 0;
        const auto begin = pos;
        while (pos < size && data[pos] >= '0' && data[pos] <= '9') {
            const unsigned d = unsigned(data[pos] - '0');
            if (v > ((std::numeric_limits<std::uint64_t>::max)() - d) / 10) return false;
            v = v * 10 + d;
            ++pos;
        }
        return pos > begin && (pos - begin == 1 || data[begin] != '0');
    }
    bool token(char (&out)[33]) {
        if (pos > size || size - pos < 32) return false;
        for (unsigned i = 0; i < 32; ++i) {
            const char c = data[pos + i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
            out[i] = c;
        }
        out[32] = 0;
        pos += 32;
        return true;
    }
    bool end() const { return pos == size; }
};
struct Session03 {
    Campaign running = Campaign::invalid;
    bool ready = false, extended = false;
    unsigned other_slot = 1;
    std::uint64_t launcher_start = 0, launch = 0;
    char nonce[33]{};
};
inline bool parse_session03(const char* data, std::size_t size, Session03& result) {
    if (!data || !size || size > 512) return false;
    WireCursor c{data, size};
    Session03 s;
    if (!c.literal("[kja]\ncampaign_folder=")) return false;
    if (c.literal("k1"))
        s.running = Campaign::k1;
    else if (c.literal("k2"))
        s.running = Campaign::k2;
    else
        return false;
    if (!c.literal("\ncampaign_other_ready=")) return false;
    if (c.literal("0"))
        s.ready = false;
    else if (c.literal("1"))
        s.ready = true;
    else
        return false;
    if (!c.literal("\n")) return false;
    if (c.end()) {
        result = s;
        return true;
    } // Exact v1 bytes remain compatible.
    std::uint64_t slot = 0;
    if (!c.literal("other_menu_slot=") || !c.number(slot) || slot < 1 || slot > 5 ||
        !c.literal("\nlauncher_start_ft=") || !c.number(s.launcher_start) || !s.launcher_start ||
        !c.literal("\nlaunch_ft=") || !c.number(s.launch) || s.launch < s.launcher_start || !c.literal("\nnonce=") ||
        !c.token(s.nonce) || !c.literal("\n") || !c.end())
        return false;
    s.other_slot = unsigned(slot);
    s.extended = true;
    result = s;
    return true;
}
inline bool fresh03(std::uint64_t now, std::uint64_t issued, std::uint64_t start) {
    return start && issued >= start && now >= issued && now - issued < 1200000000ULL;
}
inline bool parse_action03(const char* data, std::size_t size, const Session03& session, std::uint64_t now,
                           std::uint64_t written, Action& result) {
    if (!data || !size || size > 256 || !session.extended || !fresh03(now, session.launch, session.launcher_start) ||
        written < session.launch)
        return false;
    WireCursor c{data, size};
    Campaign target = Campaign::invalid;
    Action a = Action::none;
    std::uint64_t start = 0, launch = 0;
    char nonce[33]{};
    if (!c.literal("target=")) return false;
    if (c.literal("k1"))
        target = Campaign::k1;
    else if (c.literal("k2"))
        target = Campaign::k2;
    else
        return false;
    if (!c.literal("\naction=")) return false;
    if (c.literal("new"))
        a = Action::new_game;
    else if (c.literal("load"))
        a = Action::load_game;
    else
        return false;
    if (!c.literal("\nlauncher_start_ft=") || !c.number(start) || !c.literal("\nlaunch_ft=") || !c.number(launch) ||
        !c.literal("\nnonce=") || !c.token(nonce) || !c.literal("\n") || !c.end())
        return false;
    if (target != session.running || start != session.launcher_start || launch != session.launch ||
        std::strcmp(nonce, session.nonce))
        return false;
    result = a;
    return true;
}
inline int request_bytes03(char* out, std::size_t cap, Campaign running, Campaign target, std::uint32_t pid,
                           const char* utc, Action action) {
    if (!out || !cap || running == Campaign::invalid || target == Campaign::invalid || running == target || !pid ||
        !utc)
        return -1;
    if (std::strlen(utc) != 20) return -1;
    for (unsigned i = 0; i < 20; ++i) {
        const char sep = i == 4 || i == 7 ? '-' : i == 10 ? 'T' : i == 13 || i == 16 ? ':' : i == 19 ? 'Z' : 0;
        if (sep ? utc[i] != sep : (utc[i] < '0' || utc[i] > '9')) return -1;
    }
    const int n = action == Action::none
                      ? std::snprintf(out, cap, "target=%s\nsource=%s\npid=%lu\nutc=%s\n", name(target), name(running),
                                      static_cast<unsigned long>(pid), utc)
                      : std::snprintf(out, cap, "target=%s\nsource=%s\npid=%lu\nutc=%s\naction=%s\n", name(target),
                                      name(running), static_cast<unsigned long>(pid), utc, action_name(action));
    return n > 0 && std::size_t(n) < cap ? n : -1;
}
struct Pending03 {
    Action action = Action::none;
    std::uint64_t issued = 0, start = 0;
    Action take(bool idle, std::uint64_t now) {
        if (action == Action::none) return Action::none;
        if (!fresh03(now, issued, start)) {
            action = Action::none;
            return Action::none;
        }
        if (!idle) return Action::none;
        const auto a = action;
        action = Action::none;
        return a; // clear BEFORE the native callback
    }
};
} // namespace kja_menuswitch02
