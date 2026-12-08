#pragma once
// No Windows, no game headers. Used unchanged by the K2 bridge (Win32) and the JA game module (x64) and by both offline
// test suites.
#include "kja_npc_ENEMY01_v002.h"
namespace kja_npc {
inline bool fresh(uint64_t qpc, uint64_t now, uint64_t freq) {
    return qpc && freq && qpc <= now && now - qpc <= freq * KJA_STALE_MS / 1000;
}
// owner_epoch: one K2-wide counter, bumped on every grant and every release. Compared ONLY for equality.
inline uint32_t next_epoch(uint32_t e) {
    ++e;
    return e ? e : 1u;
}
inline bool header_ok(const kja_npc_shared& s) {
    return s.magic == KJA_NPC_MAGIC && s.version == KJA_NPC_VERSION && s.total_size == sizeof(kja_npc_shared) &&
           s.slots == KJA_NPC_SLOTS && s.casts == KJA_NPC_CASTS && s.replies == KJA_NPC_REPLIES;
}
// Releases that skip the regrant backoff. Every other reason arms it.
inline bool terminal(uint32_t reason) {
    return reason == KJA_NPC_R_DEATH || reason == KJA_NPC_R_AREA || reason == KJA_NPC_R_LOAD ||
           reason == KJA_NPC_R_DESTROYED;
}
// A JA status record acts on a grant only when all three keys match exactly.
inline bool echoes(const kja_npc_status& s, const kja_npc_grant& g) {
    return s.object_id == g.object_id && s.generation == g.generation && s.owner_epoch == g.owner_epoch;
}
// Cast request ring: JA produces, K2 consumes. Never overwrites unacknowledged records. ----------------
// Backpressure drops the NEW request and counts it. Unsigned differences support sequence wrap.
inline bool push_cast(kja_npc_ja& out, const kja_npc_k2& peer, kja_npc_cast c, uint32_t& dropped) {
    const uint32_t ack = peer.ack_session == out.producer_session ? peer.ack_cast : 0u;
    if (uint32_t(out.cast_head - ack) >= KJA_NPC_CASTS) {
        ++dropped;
        return false;
    }
    c.sequence = out.cast_head + 1u;
    out.casts[(c.sequence - 1u) % KJA_NPC_CASTS] = c;
    out.cast_head = c.sequence;
    return true;
}
struct CastCursor { // K2 side. Publish ack_session=session, ack_cast=sequence every K2 frame.
    uint32_t session = 0, sequence = 0;
    bool next(const kja_npc_ja& in, kja_npc_cast& c) {
        if (!in.producer_session) return false;
        if (session != in.producer_session) {
            session = in.producer_session;
            sequence = 0;
        }
        const uint32_t n = in.cast_head - sequence;
        if (!n) return false;
        if (n > KJA_NPC_CASTS) {
            sequence = in.cast_head;
            return false;
        } // corrupted/foreign producer: discard
        c = in.casts[sequence % KJA_NPC_CASTS];
        if (c.sequence != sequence + 1u) {
            sequence = in.cast_head;
            return false;
        }
        ++sequence; // advance BEFORE any native call; never retry an ambiguous SEH fault
        return true;
    }
};
// Cast reply ring: K2 produces (overwrites oldest, like the CB02 verdict ring), JA consumes. ----------
inline void push_reply(kja_npc_k2& out, kja_npc_cast_reply r) {
    r.ordinal = out.reply_head + 1u;
    out.replies[(r.ordinal - 1u) % KJA_NPC_REPLIES] = r;
    out.reply_head = r.ordinal;
}
struct ReplyCursor { // JA side. Publish ja.reply_seen=seen every JA frame.
    uint32_t epoch = 0, seen = 0, lost = 0;
    bool synced = false;
    bool next(const kja_npc_k2& in, kja_npc_cast_reply& r) {
        if (!synced || epoch != in.host_epoch ||
            int32_t(in.reply_head - seen) < 0) { // first read, load/area, K2 restart
            synced = true;
            epoch = in.host_epoch;
            seen = in.reply_head;
            return false;
        }
        uint32_t n = in.reply_head - seen;
        if (!n) return false;
        if (n > KJA_NPC_REPLIES) {
            lost += n - KJA_NPC_REPLIES;
            seen = in.reply_head - KJA_NPC_REPLIES;
        }
        r = in.replies[seen % KJA_NPC_REPLIES];
        if (r.ordinal != seen + 1u) {
            ++lost;
            seen = in.reply_head;
            return false;
        }
        ++seen;
        return true;
    }
};
}
