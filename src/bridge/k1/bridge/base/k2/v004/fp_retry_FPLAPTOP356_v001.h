#pragma once
#include <cstdint>
#include <tuple>

namespace kja_fp356 {
struct Key {
    uintptr_t module, camera, body, model, root, context;
    uint64_t load;
    uint32_t epoch, actor, equipment, right, left;
    int width, height;
    bool drawn;
    uintptr_t intake;
    uint64_t asset_revision;
    auto fields() const {
        return std::tie(module, camera, body, model, root, context, load, epoch, actor, equipment, right, left, width,
                        height, drawn, intake, asset_revision);
    }
};

// Game-thread only. The key contains identity tokens, never borrowed resources. A later attempt revalidates every live
// owner, even after a successful recovery.
struct Retry {
    Key key{};
    const char* reason = nullptr;
    uint64_t since = 0, failed_frame = 0;
    unsigned delay = 0;
    bool sealed = false;
    void until_change(const Key& current, uint64_t frame, const char* why) {
        key = current;
        failed_frame = frame;
        reason = why;
        sealed = true;
    }
    bool blocked(const Key& current, uint64_t now, uint64_t frame) const {
        return reason && key.fields() == current.fields() && (sealed || failed_frame == frame || now - since < delay);
    }
    void refuse(const Key& current, uint64_t now, uint64_t frame, const char* why, unsigned initial_ms,
                unsigned maximum_ms, bool immediate_once = false) {
        const bool same = reason && key.fields() == current.fields();
        if (!same)
            delay = immediate_once ? 0 : initial_ms;
        else if (delay < initial_ms)
            delay = initial_ms;
        else
            delay = delay > maximum_ms / 2 ? maximum_ms : delay * 2;
        key = current;
        reason = why;
        since = now;
        failed_frame = frame;
        sealed = false;
    }
};
}
