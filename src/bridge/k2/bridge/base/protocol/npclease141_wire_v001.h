#pragma once

// Additive flags and one previously unused JA word in the NPC v2 mapping. The peer answers only after running the
// follower over that host snapshot.
namespace kja_npclease141 {
constexpr uint32_t Quarantine = 0x20u; // kja_npc_k2::flags
constexpr uint32_t Ready = 0x08u;      // kja_npc_ja::flags
constexpr unsigned EchoFrame = 3;      // kja_npc_ja::reserved

inline bool ready(const kja_npc_k2& host, bool usable) {
    return usable && (host.flags & Quarantine) && !(host.flags & KJA_NPC_K_FAULTED);
}

inline void publish(kja_npc_ja& peer, const kja_npc_k2& host, bool usable) {
    peer.flags &= ~Ready;
    peer.reserved[EchoFrame] = 0;
    if (!ready(host, usable)) return;
    peer.flags |= Ready;
    peer.reserved[EchoFrame] = host.k2_frame;
}

// Caller must independently qualify mapping freshness, real peer, session and host epoch.
inline bool echoed(const kja_npc_ja& peer, uint32_t quarantine_frame, uint32_t now_frame) {
    const uint32_t interval = now_frame - quarantine_frame;
    const uint32_t echo = peer.reserved[EchoFrame] - quarantine_frame;
    return (peer.flags & Ready) && interval < 0x80000000u && echo <= interval;
}
}
