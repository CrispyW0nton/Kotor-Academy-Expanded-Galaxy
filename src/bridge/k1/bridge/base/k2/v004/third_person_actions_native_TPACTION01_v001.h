#pragma once

#include "third_person_actions_TPACTION01_v001.h"

#include "blaster02_native_DUALBLAST03_v001.h"

#include "../../protocol/kja_sha256_MODRT01_v001.h"

namespace kja_tpaction_native {

using namespace kja_vfx_native;

struct Runtime {
    kja_blaster02_native::Runtime native{};
    kja_fpaction::Motion motion{};
    kja_tpaction::RunLease lease{};

    bool enabled = false, qualified = false, faulted = false;
    uint32_t tick_frame = 0;
    uint64_t shot = 0, seen = 0;
    double previous = 0;

    kja_blaster02_native::Runtime* ready = nullptr;

    bool holding_ready() const { return lease.run != 0 || native.active; }

    kja_fpaction::Owner identity{};
    bool paused = false;
    unsigned plays = 0, refused = 0;
    uint32_t sampled_frame = 0;
    float last_cursor = 0;

    static bool hash(uintptr_t addr, size_t n, const char* want) {
        unsigned char digest[32];
        kja_sha256::Ctx c;
        c.update(reinterpret_cast<const void*>(addr), n);
        c.final(digest);
        char got[65]{};
        for (int i = 0; i < 32; ++i) sprintf_s(got + 2 * i, 3, "%02x", digest[i]);
        return !strcmp(got, want);
    }

    void configure(const wchar_t* ini) {
        enabled = GetPrivateProfileIntW(L"kja", L"third_person_blaster_actions", 0, ini) != 0;

        if (!enabled) return;

        __try {
            qualified = hash(0x4dcf50, 298, "ff4b4566a3aeaa29bcef86458be7bc880d1b5167cc9743c1ddf41194e0392c1f") &&
                        kja_run_generation_native::bind() &&
                        hash(0x449170, 76, "e2bdf2c39f23604db5da9442cf9bc8d58b706ecd9757b8beda1f68fae6e31af8");
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            qualified = false;
            faulted = true;
        }
    }

    bool alias(uintptr_t g) const {
        if (!g) return false;
        const auto m = at<uintptr_t>(g, 0x84);
        if (!m) return false;
        const char* n = reinterpret_cast<const char*>(m + 8);

        bool male = !_stricmp(n, "kja_bamview01"), female = !_stricmp(n, "kja_bafview01");
        if (!male && !female) return false;

        const auto super = at<uintptr_t>(m, 0x64);
        if (!super || _stricmp(reinterpret_cast<const char*>(super + 8), male ? "kja_bamact01" : "kja_bafact01"))
            return false;

        const auto original = at<uintptr_t>(super, 0x64);
        return original && !_stricmp(reinterpret_cast<const char*>(original + 8), male ? "s_female02" : "s_female03");
    }

    unsigned matches(uintptr_t g, uintptr_t& run, uintptr_t& clip) const {
        unsigned count = at<unsigned>(g, 0xe0);
        const auto list = at<uintptr_t>(g, 0xdc);
        if (count > 512 || (!list && count)) return 0;

        unsigned found = 0;
        for (unsigned i = 0; i < count; ++i) {
            auto r = at<uintptr_t>(list, i * 4);
            auto c = r ? at<uintptr_t>(r) : 0;

            if (c && at<unsigned>(r, 8) == native.flags &&
                !_stricmp(reinterpret_cast<const char*>(c + 8), native.name)) {
                ++found;
                run = r;
                clip = c;
            }
        }

        return found;
    }

    bool owned(uintptr_t g) const {
        uintptr_t r = 0, c = 0;
        unsigned count = matches(g, r, c);
        return native.run(g) == r && lease.matches(g, at<uintptr_t>(g, 0x84), at<uintptr_t>(g, 0x98), r, c, count);
    }

    void abandon() {
        native.owned.clear();
        native.active = native.confirmed = false;
        native.weight = 0;
        native.model[0] = 0;
        native.name[0] = 0;
        lease.clear();
        sampled_frame = 0;
        last_cursor = 0;
    }

    bool stop_raw() {
        auto g = native.body();
        bool ack = true;

        if (lease.run) {
            ack = g && owned(g) && native.stop_raw();
            if (!ack) faulted = true;
        }

        abandon();
        return ack;
    }

    void stop() {
        __try {
            stop_raw();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            abandon();
        }
        motion.reset();
        identity = {};
        previous = 0;
        seen = shot;
    }

    void fire(const kja_vfx_event& e, const kja_loadout& g) {
        if (e.kind == KJA_VFX_FIRE && e.owner == g.player_id && e.revision == g.revision) ++shot;
    }

    void tick_raw(kja_fpaction::Input in, const kja_loadout& gear, uint32_t area, uint32_t frame, double now) {
        if (!enabled || !qualified || faulted) {
            if (lease.run) stop_raw();
            motion.reset();
            return;
        }

        if (frame == tick_frame) return;
        tick_frame = frame;
        paused = in.paused;

        if (!identity.same(in.owner)) {
            if (identity.session == in.owner.session && identity.epoch == in.owner.epoch)
                stop_raw();
            else
                abandon();
            motion.reset();
            identity = in.owner;
            previous = now;
            seen = shot;
        }

        native.player = gear.player_id;
        native.revision = gear.revision;
        native.area = area;

        auto g = native.body();
        in.available =
            in.available && enabled && qualified && !faulted && alias(g) && native.pose_ready && native.pose_ready(g);

        if (lease.run && (!g || !owned(g))) {
            uintptr_t r = 0, c = 0;
            bool ended = g && g == lease.gob && at<uintptr_t>(g, 0x84) == lease.model &&
                         at<uintptr_t>(g, 0x98) == lease.root && matches(g, r, c) == 0;
            abandon();
            if (!ended) motion.native_failure();
        }

        in.dt = previous && now >= previous ? now - previous : 0;
        previous = now;
        in.accepted_fire = shot != seen;
        seen = shot;

        auto request = motion.step(in);
        if (request.release || request.action == kja_fpaction::Action::none) {
            stop_raw();
            return;
        }

        if (in.paused) return;

        // Shared world Gob uses the already-qualified bounded priority one-shot flags. Heat hold repeats only after its
        // actual native run expires, once per KjaFrame.
        bool restart = false;
        if (lease.run && g && owned(g)) {
            float cursor = at<float>(lease.run, 0x10), length = at<float>(lease.clip, 0x50);

            restart = request.action == kja_fpaction::Action::heat_hold && std::isfinite(cursor) &&
                      std::isfinite(length) && cursor >= length;
        }

        if (!request.play && !restart && lease.run) return;

        if (!stop_raw()) {
            motion.native_failure();
            return;
        }

        const char* wanted = kja_tpaction::name(request.action);
        if (!wanted) return;

        // Release the actual ready run and obtain native absence acknowledgement before PlayAnimation. No direct manipulation
        // of gameplay/input authority.
        if (ready && ready->active && (ready->firing || !ready->stop_raw())) {
            motion.native_failure();
            ++refused;
            return;
        }

        if (ready && (ready->active || ready->owned.valid())) {
            motion.native_failure();
            ++refused;
            return;
        }

        g = native.body();
        if (!g || !alias(g)) {
            motion.native_failure();
            return;
        }

        // Match the actually invoked target, not merely the bytes at an unused address.
        const auto vt = at<uintptr_t>(g);
        if (!vt || !kja_tpaction::play_target(at<uintptr_t>(vt, 0x18))) {
            motion.native_failure();
            ++refused;
            return;
        }

        strcpy_s(native.name, wanted);
        native.flags = 0x4b;
        uintptr_t existing_run = 0, existing_clip = 0;

        if (!kja_tpaction::may_start(matches(g, existing_run, existing_clip))) {
            abandon();
            motion.native_failure();
            ++refused;
            return;
        }

        strcpy_s(native.idle_name, wanted);
        native.enter_time = now;

        if (!native.play_raw(false, now)) {
            motion.native_failure();
            ++refused;
            return;
        }

        g = native.body();
        uintptr_t r = 0, c = 0;
        if (!g || matches(g, r, c) != 1) {
            faulted = true;
            abandon();
            return;
        }

        const float length = at<float>(c, 0x50);
        if (!std::isfinite(length) || std::fabs(length - float(kja_fpaction::length(request.action))) > .001f) {
            native.stop_raw();
            abandon();
            motion.native_failure();
            return;
        }

        lease = {g, at<uintptr_t>(g, 0x84), at<uintptr_t>(g, 0x98), r, c, frame};
        ++plays;
    }

    void tick(kja_fpaction::Input in, const kja_loadout& gear, uint32_t area, uint32_t frame, double now) {
        __try {
            tick_raw(in, gear, area, frame, now);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            abandon();
            motion.native_failure();
        }
    }

    float sample(uintptr_t g, uint32_t frame, double now) {
        __try {
            if (!enabled || !qualified || faulted || tick_frame != frame || !lease.run || native.body() != g ||
                !owned(g) || !alias(g))
                return 0;

            const float cursor = at<float>(lease.run, 0x10);
            if (!std::isfinite(cursor) || cursor <= .001f) return 0;

            if (frame != sampled_frame && !paused && cursor <= last_cursor) return 0;

            sampled_frame = frame;
            last_cursor = cursor;
            return native.sample(g, now);

        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            abandon();
            return 0;
        }
    }
};

}
