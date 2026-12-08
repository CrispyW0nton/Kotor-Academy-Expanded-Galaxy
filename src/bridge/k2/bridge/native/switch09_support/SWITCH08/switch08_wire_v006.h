#pragma once
#include "switch08_core_v004.h"
#include <cstdint>
namespace switch08 {
constexpr std::uint32_t magic = 0x3853574b, version = 3;
enum class Op : std::uint32_t {
    status = 1,
    enroll,
    prepare,
    park,
    release,
    transfer,
    activate,
    commit,
    consume,
    action,
    cancel,
    fence,
    resume,
    close,
    observe,
    quit
};
enum class Code : std::uint32_t { ok, refused, busy, expired, identity, generation, unsafe, unbound, io, recovery };
#pragma pack(push, 1)
struct Frame {
    std::uint32_t magic_value = magic, abi = version, bytes = sizeof(Frame);
    Op op = Op::status;
    switch06::IdWire sender{}, recipient{};
    std::uint64_t session = 0, sequence = 0, generation = 0, expires = 0;
    Side side = Side::none;
    Action action = Action::none;
    std::int32_t rect[4]{};
    std::uint32_t dpi = 0;
    std::int64_t awareness = 0;
    std::uint16_t monitor[32]{};
    std::uint32_t journal_handle = 0, issuer_handle = 0, peer_handle = 0, ja_handle = 0;
    switch06::IdWire ja_identity{};
    std::uint64_t offer_sequence = 0;
    Side offer_target = Side::none;
    Action offer_action = Action::none;
    Code code = Code::refused;
    std::uint32_t safety = 0, flags = 0;
    std::uint64_t frame = 0;
    std::uint8_t reserved[16]{};
};
#pragma pack(pop)
enum Flag : std::uint32_t {
    hidden = 1,
    silent = 2,
    gated = 4,
    peer_exited = 8,
    ipc_released = 16,
    renderer = 32,
    own_tab = 64,
    foreground = 128,
    recovery_armed = 256,
    quit = 512,
    action_ui = 1024
};
inline bool frame_valid(const Frame& f, std::uint64_t now, Identity sender, Identity recipient, std::uint64_t session) {
    if (f.magic_value != magic || f.abi != version || f.bytes != sizeof(f) || f.op < Op::status || f.op > Op::quit ||
        !(switch06::identity(f.sender) == sender) || !(switch06::identity(f.recipient) == recipient) || !session ||
        f.session != session || f.expires <= now || f.expires - now > 5000 ||
        unsigned(f.action) > unsigned(Action::load_game) || unsigned(f.side) > 2)
        return false;
    for (auto b : f.reserved)
        if (b) return false;
    return (f.op == Op::status || f.op == Op::enroll || f.op == Op::close || f.op == Op::observe) || f.sequence != 0;
}
inline Proof proof(const Frame& f) {
    return {switch06::identity(f.recipient),
            f.generation,
            f.sequence,
            f.safety,
            bool(f.flags & hidden),
            bool(f.flags & silent),
            bool(f.flags & gated),
            bool(f.flags & peer_exited),
            bool(f.flags & ipc_released),
            bool(f.flags & renderer),
            bool(f.flags & own_tab),
            bool(f.flags & foreground),
            f.code == Code::ok,
            bool(f.flags & action_ui)};
}
// Shared kernel mapping duplicated only into the retained pair. It outlives a supervisor crash. Fixed-width aligned
// interlocked members; no process-local pointers, mutexes or reserved-byte meanings.
struct alignas(8) Journal {
    std::uint32_t magic_value = magic, abi = version, bytes = sizeof(Journal), reserved = 0;
    std::uint64_t session = 0;
    switch06::IdWire k1{}, k2{};
    alignas(8) volatile std::int64_t sequence = 0, generation = 1, consumed = 0;
    volatile std::int32_t revision = 0, committed = 2, source = 0, target = 0, boundary = 0, quit = 0,
                          recovery_claim = 0;
    volatile std::int32_t fenced[2]{0, 0}, armed[2]{0, 0};
};
}
