/* JA -> K2 melee "bash contact".
 * GPL-2.0-only. A NEW mapping: no existing protocol block, reserved word or ABI is touched (additive protocol).
 *
 * Writer: JA only (the hidden OpenJK SP game DLL). One record per drawn melee swing (sabers excluded) that touches a
 * DOOR08/MOD01b-bound door or placeable (brush entity kja_d<N> / kja_p<N> with a bound K2 id). Reader: the K2 bridge.
 * object_id is the K2 SERVER id that the MOD01b request published for that object (kja_mod_object::object_id).
 * JA never changes a door: K2 decides whether its own Bash is offered and what it does (DOOR08 mirrors the result).
 *
 * Seqlock as protocol v1 (odd = writing). Stale (> 500 ms) or other-producer records are ignored by the reader.
 */
#ifndef KJA_DOORBASH_DOORBASH01_V001_H
#define KJA_DOORBASH_DOORBASH01_V001_H
#include "kja_protocol.h"
#define KJA_DOORBASH_NAME "Local\\EGTEST01_v002.KotorJABridge.doorbash.DOORBASH01.v1"
#define KJA_DOORBASH_MAGIC 0x31424442u /* "BDB1" */
#define KJA_DOORBASH_VERSION 1u
#define KJA_DOORBASH_RING 16u
#define KJA_DOORBASH_STALE_MS 500u
enum kja_doorbash_kind { KJA_DOORBASH_DOOR = 1, KJA_DOORBASH_PLACEABLE = 2 };
#pragma pack(push, 8)
typedef struct kja_doorbash_contact {
    uint32_t sequence;     /* 1-based, monotonic per producer */
    uint32_t swing;        /* JA swing token (one contact per swing) */
    uint32_t object_id;    /* K2 server object id (MOD01b binding) */
    uint32_t kind;         /* kja_doorbash_kind */
    uint32_t index;        /* objects2 index (kja_d<index> / kja_p<index>) */
    uint32_t epoch;        /* MOD01b epoch of the binding */
    uint32_t player_id;    /* loadout player id */
    uint32_t item_id;      /* K2 item object id in the swinging hand */
    uint32_t weapon_class; /* KJA_W_* of that item */
    uint32_t hand;         /* 0 right (saber 0), 1 left (saber 1) */
    uint64_t qpc;          /* JA QueryPerformanceCounter at the contact */
    kja_vec3 point;        /* contact point, K2 metres */
    uint32_t flags;        /* reserved, 0 */
} kja_doorbash_contact;
typedef struct kja_doorbash_ja {
    volatile uint32_t seq;
    uint32_t producer; /* JA session id; a change resets the reader's cursor */
    uint64_t qpc;      /* last write */
    uint32_t head;     /* sequence of the newest record, 0 = none */
    uint32_t dropped, swings, reserved;
    kja_doorbash_contact contacts[KJA_DOORBASH_RING];
} kja_doorbash_ja;
typedef struct kja_doorbash_shared {
    uint32_t magic, version, total_size, reserved[5];
    kja_doorbash_ja ja;
} kja_doorbash_shared;
#pragma pack(pop)
#ifdef __cplusplus
static_assert(sizeof(kja_doorbash_contact) == 64, "DOORBASH01 contact ABI");
static_assert(sizeof(kja_doorbash_ja) == 1056, "DOORBASH01 JA block ABI");
static_assert(sizeof(kja_doorbash_shared) == 1088, "DOORBASH01 mapping ABI");

namespace kja_doorbash_wire {
// Melee classes that may bash (KJA_W_MELEE 4, KJA_W_MELEE_STAFF 5). Ranged classes never produce a contact; BATON01's
// unqualified wield-1 class 13 has no JA blade.
inline bool melee_class(uint32_t c) {
    return c == 4u || c == 5u;
}
// One contact per swing. A swing starts when the saber move enters an attack (or changes to another attack move);
// transitions/returns end it. Pure, so the JA side and the K2 unit tests share it.
struct Swing {
    uint32_t token = 0;
    bool attacking = false, reported = false;
    int move = -1;
    bool step(bool attacking_now, int move_now) {
        bool edge = false;
        if (attacking_now && (!attacking || move_now != move)) {
            ++token;
            reported = false;
            edge = true;
        }
        attacking = attacking_now;
        move = attacking_now ? move_now : -1;
        return edge;
    }
    bool may_report() const { return attacking && !reported; }
    void mark() { reported = true; }
};
}
#endif

#if defined(_WIN32) && defined(__cplusplus)
#include <windows.h>
#include <string.h>
namespace kja_doorbash_wire {
inline void mapping_name(char (&name)[128]) {
    strcpy_s(name, KJA_DOORBASH_NAME);
    char suffix[48] = {};
    const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
    if (!n || n >= sizeof(suffix)) return;
    for (DWORD i = 0; i < n; ++i)
        if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
              (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
            return;
    strcat_s(name, ".");
    strcat_s(name, suffix);
}
inline uint64_t qpc_now() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return uint64_t(v.QuadPart);
}
inline uint64_t qpc_freq() {
    LARGE_INTEGER v;
    QueryPerformanceFrequency(&v);
    return uint64_t(v.QuadPart);
}
struct Channel {
    HANDLE handle = nullptr;
    kja_doorbash_shared* data = nullptr;
    bool writer = false, bad = false;
    uint64_t next_open = 0;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    // JA: writer (creates the mapping, fills the header once). K2: reader (opens the existing one, retries 4 Hz).
    bool open(bool as_writer, uint64_t now_ms) {
        if (data) return !bad;
        if (now_ms < next_open) return false;
        next_open = now_ms + 250;
        char name[128];
        mapping_name(name);
        writer = as_writer;
        handle = writer ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                             sizeof(kja_doorbash_shared), name)
                        : OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (!handle) return false;
        data = static_cast<kja_doorbash_shared*>(switch08::ipc::map_slot(
            handle, data, writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0, sizeof(kja_doorbash_shared),
            "kja_doorbash_DOORBASH01_v001.h:98", [this, as_writer] {
                next_open = 0;
                return open(as_writer, GetTickCount64());
            }));
        if (!data) {
            close();
            return false;
        }
        if (writer && data->magic == 0) {
            data->version = KJA_DOORBASH_VERSION;
            data->total_size = sizeof(kja_doorbash_shared);
            MemoryBarrier();
            InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(KJA_DOORBASH_MAGIC));
        }
        bad = data->magic != KJA_DOORBASH_MAGIC || data->version != KJA_DOORBASH_VERSION ||
              data->total_size != sizeof(kja_doorbash_shared);
        return !bad;
    }
    bool read(kja_doorbash_ja& out) const {
        if (!data || bad) return false;
        for (int i = 0; i < 8; ++i) {
            const uint32_t s = data->ja.seq;
            MemoryBarrier();
            if (s & 1) continue;
            memcpy(&out, const_cast<const kja_doorbash_ja*>(&data->ja), sizeof(out));
            MemoryBarrier();
            if (s == data->ja.seq) {
                out.seq = s;
                return true;
            }
        }
        return false;
    }
    // Appends one record (sequence = head + 1). Single writer.
    bool push(uint32_t producer, kja_doorbash_contact c) {
        if (!data || bad || !writer) return false;
        kja_doorbash_ja& b = data->ja;
        uint32_t s = b.seq;
        if (s & 1) ++s;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&b.seq), LONG(s + 1));
        if (b.producer != producer) {
            b.producer = producer;
            b.head = 0;
            b.dropped = 0;
            b.swings = 0;
        }
        c.sequence = b.head + 1;
        b.contacts[(c.sequence - 1) % KJA_DOORBASH_RING] = c;
        b.head = c.sequence;
        b.qpc = c.qpc;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&b.seq), LONG(s + 2));
        return true;
    }
};
}
#endif
#endif
