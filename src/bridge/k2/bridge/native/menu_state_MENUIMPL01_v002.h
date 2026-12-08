#pragma once
// Original portable C++17 domain implementation. No EXE detours or game assets. This is an integration boundary for
// EGPROFILE01, not a claim that its API exists.
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>
#include <utility>

namespace kja_menuimpl01 {
enum class Campaign { k1, k2 };
enum class Action { new_game, load };
enum class Phase { unavailable, menu, new_game, load, restarting };
enum class Result { ready, unavailable, busy, restart_required, failed, wrong_thread };
enum class Focus { k1, k2, new_game, load, movies, music, options, quit };

inline bool campaign_ok(Campaign c) {
    return c == Campaign::k1 || c == Campaign::k2;
}
inline bool hash_ok(const std::string& s) {
    return s.size() == 64 &&
           std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}
inline bool save_id_ok(const std::string& s) {
    return !s.empty() && s.size() <= 96 && std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}
struct Admission {
    Campaign campaign = Campaign::k2;
    std::string profile_sha256;
    std::uint64_t generation = 0;
    bool verified = false;      // Resolver validates complete manifest/EXE/hook set.
    bool menu_admitted = false; // Existing gates remain the resolver's authority.
    bool isolated_saves = false;
    bool k1_layer_installed = false; // Verified K1BUILD manifest flag, not file existence.
};
inline bool available(const Admission& a) {
    return campaign_ok(a.campaign) && a.verified && a.menu_admitted && a.isolated_saves && a.generation != 0 &&
           hash_ok(a.profile_sha256) && (a.campaign != Campaign::k1 || a.k1_layer_installed);
}
inline bool same_profile(const Admission& a, const Admission& b) {
    return a.campaign == b.campaign && a.profile_sha256 == b.profile_sha256 && a.generation == b.generation;
}
struct SaveBinding {
    Campaign campaign = Campaign::k2;
    std::string profile_sha256;
    std::string save_id;
    bool committed = false;
    bool verified = false; // Profile owner verifies payload+sidecar; legacy/unknown never true.
};
inline bool visible_save(const Admission& a, const SaveBinding& s) {
    return available(a) && s.verified && s.committed && save_id_ok(s.save_id) && s.campaign == a.campaign &&
           s.profile_sha256 == a.profile_sha256;
}
struct Request {
    unsigned version = 1;
    std::string session_id; // Profile-owned, local process nonce; no command interpolation.
    std::uint64_t sequence = 0;
    Admission target;
    Action action = Action::new_game;
    std::string save_id;
};
struct Capabilities {
    unsigned interface_version = 0;
    bool native_bindings = false;
    bool filtered_load = false;
    bool startup_handoff = false;
};
struct Host {
    virtual ~Host() = default;
    virtual Capabilities capabilities() const = 0;
    virtual Admission mounted() const = 0;
    virtual Admission query(Campaign) const = 0;
    virtual bool begin_new(const Request&) = 0;
    // Must open a profile-owned, positively filtered view. Never the mixed retail list.
    virtual bool open_filtered_load(const Request&) = 0;
    virtual bool load_verified_save(const Request&, const SaveBinding&) = 0;
    // Queues the EGPROFILE/launcher startup request; does not swap or mount files.
    virtual bool request_restart(const Request&) = 0;
};

class Controller {
    Host& host_;
    std::thread::id ui_thread_ = std::this_thread::get_id();
    Admission mounted_;
    Campaign selected_ = Campaign::k2;
    Phase phase_ = Phase::unavailable;
    Focus focus_ = Focus::new_game, return_focus_ = Focus::new_game;
    std::string session_id_;
    std::uint64_t sequence_ = 0;
    Request pending_;
    bool load_committed_ = false;

    bool thread_ok() const { return std::this_thread::get_id() == ui_thread_; }
    bool mount_ok() const {
        const auto current = host_.mounted();
        return available(current) && same_profile(current, mounted_);
    }
    bool capabilities_ok() const {
        auto c = host_.capabilities();
        return c.interface_version == 1 && c.native_bindings && c.filtered_load;
    }
    Admission admitted(Campaign c) const {
        auto a = host_.query(c);
        if (a.campaign != c) a.verified = false;
        return a;
    }

public:
    Controller(Host& host, std::string process_session_id)
        : host_(host), mounted_(host.mounted()), session_id_(std::move(process_session_id)) {
        if (!session_id_.empty() && session_id_.size() <= 96 && available(mounted_) && capabilities_ok()) {
            selected_ = mounted_.campaign;
            phase_ = Phase::menu;
        }
    }
    Phase phase() const { return phase_; }
    Focus focus() const { return focus_; }
    Campaign selected() const { return selected_; }
    bool enabled(Campaign c) const {
        return thread_ok() && phase_ != Phase::unavailable && capabilities_ok() && mount_ok() && campaign_ok(c) &&
               available(admitted(c));
    }
    Result select(Campaign c) {
        if (!thread_ok()) return Result::wrong_thread;
        if (phase_ != Phase::menu) return phase_ == Phase::unavailable ? Result::unavailable : Result::busy;
        if (!enabled(c)) return Result::unavailable;
        selected_ = c;
        focus_ = c == Campaign::k1 ? Focus::k1 : Focus::k2;
        return Result::ready;
    }
    Result move_vertical(int direction) {
        if (!thread_ok()) return Result::wrong_thread;
        if (phase_ != Phase::menu) return Result::busy;
        std::vector<Focus> rows;
        rows.push_back(selected_ == Campaign::k1 ? Focus::k1 : Focus::k2);
        for (auto f : {Focus::new_game, Focus::load, Focus::movies, Focus::music, Focus::options, Focus::quit})
            rows.push_back(f);
        auto i = std::find(rows.begin(), rows.end(), focus_);
        std::size_t n = i == rows.end() ? 0 : static_cast<std::size_t>(i - rows.begin());
        if (direction < 0 && n > 0) --n;
        if (direction > 0 && n + 1 < rows.size()) ++n;
        focus_ = rows[n];
        return Result::ready;
    }
    Result move_horizontal(int direction) {
        if (!thread_ok()) return Result::wrong_thread;
        if (phase_ != Phase::menu) return Result::busy;
        if (focus_ != Focus::k1 && focus_ != Focus::k2) return Result::ready;
        const Campaign c = direction < 0 ? Campaign::k1 : Campaign::k2;
        return direction == 0 ? Result::ready : select(c);
    }
    Result activate(Action action) {
        if (!thread_ok()) return Result::wrong_thread;
        if (phase_ != Phase::menu) return phase_ == Phase::unavailable ? Result::unavailable : Result::busy;
        if (action != Action::new_game && action != Action::load) return Result::unavailable;
        if (!capabilities_ok() || !mount_ok()) {
            phase_ = Phase::unavailable;
            return Result::unavailable;
        }
        const auto target = admitted(selected_);
        if (!available(target) || sequence_ == UINT64_MAX) return Result::unavailable;
        return_focus_ = action == Action::new_game ? Focus::new_game : Focus::load;
        pending_ = {1, session_id_, ++sequence_, target, action, {}};
        load_committed_ = false;
        if (!same_profile(target, mounted_)) {
            if (!host_.capabilities().startup_handoff) return Result::unavailable;
            phase_ = Phase::restarting; // Guard before external callbacks/re-entrancy.
            if (host_.request_restart(pending_)) return Result::restart_required;
            phase_ = Phase::menu;
            focus_ = return_focus_;
            return Result::failed;
        }
        phase_ = action == Action::new_game ? Phase::new_game : Phase::load;
        const bool ok = action == Action::new_game ? host_.begin_new(pending_) : host_.open_filtered_load(pending_);
        if (ok) return Result::ready;
        phase_ = Phase::menu;
        focus_ = return_focus_;
        return Result::failed;
    }
    bool save_visible(const SaveBinding& save) const {
        return thread_ok() && phase_ == Phase::load && mount_ok() && available(admitted(selected_)) &&
               same_profile(admitted(selected_), pending_.target) && visible_save(pending_.target, save);
    }
    Result confirm_save(const std::string& session, std::uint64_t sequence, const SaveBinding& save) {
        if (!thread_ok()) return Result::wrong_thread;
        if (phase_ != Phase::load || load_committed_) return Result::busy;
        if (session != pending_.session_id || sequence != pending_.sequence) return Result::unavailable;
        if (!capabilities_ok() || !save_visible(save)) return Result::unavailable;
        load_committed_ = true; // Remains consumed if the host reports failure.
        pending_.save_id = save.save_id;
        return host_.load_verified_save(pending_, save) ? Result::ready : Result::failed;
    }
    Result cancel_flow(const std::string& session, std::uint64_t sequence) {
        if (!thread_ok()) return Result::wrong_thread;
        if (phase_ != Phase::new_game && phase_ != Phase::load) return Result::unavailable;
        if (session != pending_.session_id || sequence != pending_.sequence) return Result::unavailable;
        // Host calls only after its New/Load subpage has really closed.
        phase_ = Phase::menu;
        focus_ = return_focus_;
        pending_ = {};
        load_committed_ = false;
        return Result::ready;
    }
    // Restart cancellation must be acknowledged by the profile owner so a deferred startup request cannot race a second
    // menu action.
    Result restart_cancelled(const std::string& session, std::uint64_t sequence) {
        if (!thread_ok()) return Result::wrong_thread;
        if (phase_ != Phase::restarting || session != pending_.session_id || sequence != pending_.sequence)
            return Result::unavailable;
        phase_ = Phase::menu;
        focus_ = return_focus_;
        pending_ = {};
        return Result::ready;
    }
};
} // namespace kja_menuimpl01
