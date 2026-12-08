#pragma once
#include <cstdint>
namespace kja_fp1_gate {
enum class Stage {
    resolve_walk,
    pack,
    module_epoch,
    pause,
    pose_ready,
    lease_owned,
    pose_fault,
    same_layout,
    cache_handles,
    pass_gates,
    transaction,
    admitted
};
inline const char* name(Stage s) {
    switch (s) {
        case Stage::resolve_walk: return "resolve_walk";
        case Stage::pack: return "pack";
        case Stage::module_epoch: return "module_rt.need_epoch";
        case Stage::pause: return "pause_identity";
        case Stage::pose_ready: return "pose_stream.ready";
        case Stage::lease_owned: return "lease.owned";
        case Stage::pose_fault: return "pose_stream.faulted";
        case Stage::same_layout: return "same_layout";
        case Stage::cache_handles: return "cache_handles";
        case Stage::pass_gates: return "pass_gates";
        case Stage::transaction: return "transaction";
        default: return "admitted";
    }
}
// Inputs are the existing reader's qualified observations. No native reads or alternative owners are admitted by this
// diagnostic split of the old gate.
inline Stage pose(bool module_ready, bool pose_ready, bool lease_owned, bool faulted, bool layout, bool handles) {
    if (!module_ready) return Stage::module_epoch;
    if (!pose_ready) return Stage::pose_ready;
    if (!lease_owned) return Stage::lease_owned;
    if (faulted) return Stage::pose_fault;
    if (!layout) return Stage::same_layout;
    if (!handles) return Stage::cache_handles;
    return Stage::admitted;
}
// One line for the first body draw attempt in each module epoch / FP entry. Release runs every frame: only a real
// camera exit rearms this diagnostic.
class EventLog {
    uint32_t epoch_ = 0;
    bool emitted_ = false;

public:
    void observe(uint32_t epoch, bool first_person) {
        if (epoch_ != epoch || !first_person) {
            epoch_ = epoch;
            emitted_ = false;
        }
    }
    bool emit(uint32_t epoch) {
        observe(epoch, true);
        if (emitted_) return false;
        emitted_ = true;
        return true;
    }
};
}
