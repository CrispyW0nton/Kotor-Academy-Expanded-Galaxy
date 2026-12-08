/* can bash in game"). GPL-2.0-only. A NEW mapping, K2 -> JA: hit proxies for bashable objects that JA cannot trace.
 * No existing protocol block, reserved word or ABI is touched; old peers never open this name (additive protocol).
 *
 * DOORBASH01 contacts only come from JA brush entities (DOOR08 doors, COLL01 solid-PWK placeables kja_p<N>). Small
 * bashable placeables (locked footlockers, containers, crates) usually have no PWK and so no JA collision: a drawn melee
 * swing passed through them. The K2 bridge now publishes, at a modest rate, an oriented box for every door/placeable in the
 * player's area within range whose native action menu currently offers Bash (the BuildActionMenu conditions DOORBASH01
 * already reads: placeable +0x110 plot == 0, server area +0x2E4 == 0, +0x118 locked != 0; door locked, not plot, not
 * animating, closed). The box is the placeable's own model bounds (Gob::GetBoundingBox 0x460040, slot +0xF0, local to the
 * object, with Gob scale) rotated by the object's K2 orientation (+0xA0, the Y axis of the Bearing quaternion), or a fixed
 * fallback box when the model has no mesh. JA's drawn-melee swing trace tests these boxes as well (same one-contact-per-swing
 * rule, sabers/guns/fists excluded) and reports the hit object id through the UNCHANGED DOORBASH01 contact ring, with
 * kja_doorbash_contact.flags |= KJA_DOORBASH_FLAG_PROXY and index = the proxy slot. The bridge path is unchanged: K2's own
 * menu is rebuilt for that target and its Bash entry dispatched with INT04's waiver (DOORBASH01 handle()).
 *
 * Writer: the K2 bridge (creates the mapping). Reader: the JA game DLL (opens it, retries at 4 Hz). Seqlock (odd = writing).
 * Units: K2 metres, K2 world frame (JA = K2 * units_per_metre, the MODRT01 global frame). Stale after 1000 ms.
 */
#ifndef KJA_BASHPROXY_BASH02_V001_H
#define KJA_BASHPROXY_BASH02_V001_H
#include "kja_protocol.h"
#define KJA_BASHPROXY_NAME "Local\\EGTEST01_v002.KotorJABridge.bashproxy.BASH02.v1"
#define KJA_BASHPROXY_MAGIC 0x32504242u /* "BBP2" */
#define KJA_BASHPROXY_VERSION 1u
#define KJA_BASHPROXY_MAX 16u /* hard cap (performance bound): nearest first */
#define KJA_BASHPROXY_STALE_MS 1000u
#define KJA_DOORBASH_FLAG_PROXY 1u /* kja_doorbash_contact.flags: the contact hit a BASH02 proxy (index = proxy slot) */
enum kja_bashproxy_source { KJA_BASHPROXY_MODEL = 1, KJA_BASHPROXY_FALLBACK = 2 };
#pragma pack(push, 8)
typedef struct kja_bashproxy {
    uint32_t object_id; /* K2 server object id (what DOORBASH01 contacts carry) */
    uint32_t kind;      /* KJA_DOORBASH_DOOR 1 / KJA_DOORBASH_PLACEABLE 2 */
    uint32_t source;    /* kja_bashproxy_source */
    uint32_t flags;     /* reserved, 0 */
    kja_vec3 center;    /* world centre of the box, K2 metres */
    kja_vec3 half;      /* half extents along axis_x, axis_y = (-axis_x[1], axis_x[0]) and world Z, metres */
    float axis_x[2];    /* unit box X axis in the K2 XY plane */
    float distance;     /* player distance at publication, metres */
    uint32_t reserved[3];
} kja_bashproxy;
typedef struct kja_bashproxy_k2 {
    volatile uint32_t seq;
    uint32_t producer;   /* bridge session id */
    uint64_t qpc;        /* last publication; refreshed every period even when nothing changed (heartbeat) */
    uint32_t generation; /* +1 whenever the set or a box changes */
    uint32_t area_id, player_id, count, considered, dropped, reserved[2];
    kja_bashproxy proxies[KJA_BASHPROXY_MAX];
} kja_bashproxy_k2;
typedef struct kja_bashproxy_shared {
    uint32_t magic, version, total_size, reserved[5];
    kja_bashproxy_k2 k2;
} kja_bashproxy_shared;
#pragma pack(pop)
#ifdef __cplusplus
#include <cmath>
static_assert(sizeof(kja_bashproxy) == 64, "BASH02 proxy ABI");
static_assert(sizeof(kja_bashproxy_k2) == 1072, "BASH02 K2 block ABI");
static_assert(sizeof(kja_bashproxy_shared) == 1104, "BASH02 mapping ABI");

namespace kja_bashproxy_wire {
inline bool finite3(const kja_vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
// A proxy JA may test: known kind, real id, finite, sane size (half 0 < h <= 10 m), unit axis.
inline bool valid(const kja_bashproxy& p) {
    if ((p.kind != 1u && p.kind != 2u) || !p.object_id || p.object_id == 0x7f000000u) return false;
    if (!finite3(p.center) || !finite3(p.half) || !std::isfinite(p.axis_x[0]) || !std::isfinite(p.axis_x[1]))
        return false;
    const float h[3] = {p.half.x, p.half.y, p.half.z};
    for (float v : h)
        if (!(v > 0.f && v <= 10.f)) return false;
    const float l = p.axis_x[0] * p.axis_x[0] + p.axis_x[1] * p.axis_x[1];
    return l > .98f && l < 1.02f;
}
// Entry fraction in [0,1] of the segment a->b (K2 metres) into the box inflated by r on every side; -1 = miss. 0 when a
// starts inside. Slab test in box coordinates (X = axis_x, Y = (-axis_x.y, axis_x.x), Z = world Z).
inline float segment_entry(const kja_bashproxy& p, const float a[3], const float b[3], float r) {
    const float X[2] = {p.axis_x[0], p.axis_x[1]}, Y[2] = {-p.axis_x[1], p.axis_x[0]};
    const float da[3] = {a[0] - p.center.x, a[1] - p.center.y, a[2] - p.center.z};
    const float db[3] = {b[0] - p.center.x, b[1] - p.center.y, b[2] - p.center.z};
    const float la[3] = {da[0] * X[0] + da[1] * X[1], da[0] * Y[0] + da[1] * Y[1], da[2]};
    const float lb[3] = {db[0] * X[0] + db[1] * X[1], db[0] * Y[0] + db[1] * Y[1], db[2]};
    const float h[3] = {p.half.x + r, p.half.y + r, p.half.z + r};
    float t0 = 0.f, t1 = 1.f;
    for (int k = 0; k < 3; ++k) {
        const float d = lb[k] - la[k];
        if (std::fabs(d) < 1e-7f) {
            if (la[k] < -h[k] || la[k] > h[k]) return -1.f;
            continue;
        }
        float u = (-h[k] - la[k]) / d, v = (h[k] - la[k]) / d;
        if (u > v) {
            const float s = u;
            u = v;
            v = s;
        }
        if (u > t0) t0 = u;
        if (v < t1) t1 = v;
        if (t0 > t1) return -1.f;
    }
    return t0;
}
// Box from the object's local model bounds (Gob::GetBoundingBox: min/max relative to the object origin, unrotated, Gob
// scale applied), its position and its K2 orientation vector o = (-sin Bearing, cos Bearing) (the model's local Y
// axis). Local X in the world is (o.y, -o.x). Thin sides are widened to min_half so a blade can meet them, and a low
// object (a footlocker) is raised to min_height above its base, so JKA's waist-high swings still meet it. False =
// unusable bounds (no mesh: GetBoundingBox leaves the +/-10000 sentinels, i.e. min > max), caller uses fallback.
inline bool from_bounds(const float pos[3], const float o[2], const float mn[3], const float mx[3], float min_half,
                        kja_bashproxy& p, float min_height = 0.f) {
    const float ol = std::sqrt(o[0] * o[0] + o[1] * o[1]);
    if (!(ol > .5f && ol < 2.f)) return false;
    const float X[2] = {o[1] / ol, -o[0] / ol}, Y[2] = {-X[1], X[0]};
    float c[3], h[3];
    for (int k = 0; k < 3; ++k) {
        if (!std::isfinite(mn[k]) || !std::isfinite(mx[k]) || mn[k] > mx[k]) return false;
        c[k] = (mn[k] + mx[k]) * .5f;
        h[k] = (mx[k] - mn[k]) * .5f;
        if (h[k] > 8.f) return false;
        if (h[k] < min_half) h[k] = min_half;
    }
    if (2.f * h[2] < min_height) {
        const float base = c[2] - h[2];
        h[2] = min_height * .5f;
        c[2] = base + h[2];
    }
    p.center = {pos[0] + c[0] * X[0] + c[1] * Y[0], pos[1] + c[0] * X[1] + c[1] * Y[1], pos[2] + c[2]};
    p.half = {h[0], h[1], h[2]};
    p.axis_x[0] = X[0];
    p.axis_x[1] = X[1];
    p.source = KJA_BASHPROXY_MODEL;
    return true;
}
// No usable model bounds: a 0.8 m box standing on the object origin (at least min_height tall), facing the object.
inline void fallback(const float pos[3], const float o[2], kja_bashproxy& p, float min_height = 0.f) {
    const float ol = std::sqrt(o[0] * o[0] + o[1] * o[1]);
    p.axis_x[0] = ol > .5f ? o[1] / ol : 1.f;
    p.axis_x[1] = ol > .5f ? -o[0] / ol : 0.f;
    const float hz = min_height > .8f ? min_height * .5f : .4f;
    p.center = {pos[0], pos[1], pos[2] + hz};
    p.half = {.4f, .4f, hz};
    p.source = KJA_BASHPROXY_FALLBACK;
}
}
#endif

#if defined(_WIN32) && defined(__cplusplus)
#include <windows.h>
#include <string.h>
namespace kja_bashproxy_wire {
inline void mapping_name(char (&name)[128]) {
    strcpy_s(name, KJA_BASHPROXY_NAME);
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
struct Channel {
    HANDLE handle = nullptr;
    kja_bashproxy_shared* data = nullptr;
    bool writer = false, bad = false;
    uint64_t next_open = 0;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        bad = false;
    }
    // K2: writer (creates the mapping, fills the header once). JA: reader (opens the existing one, retries at 4 Hz).
    bool open(bool as_writer, uint64_t now_ms) {
        // r1 fix 3: a reader that mapped the view between K2's CreateFileMapping and its magic store saw magic 0.
        // Re-validate (K2 stores version/size before the magic); still magic 0: close and retry at 4 Hz. A non-zero
        // foreign magic/version stays refused.
        if (data && bad && !writer) {
            if (valid_header())
                bad = false;
            else if (data->magic == 0)
                close();
        }
        if (data) return !bad;
        if (now_ms < next_open) return false;
        next_open = now_ms + 250;
        char name[128];
        mapping_name(name);
        writer = as_writer;
        handle = writer ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                             sizeof(kja_bashproxy_shared), name)
                        : OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (!handle) return false;
        data = static_cast<kja_bashproxy_shared*>(
            switch08::ipc::map_slot(handle, data, writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0,
                                    sizeof(kja_bashproxy_shared), "kja_bashproxy_BASH02_v001.h:151", [this, as_writer] {
                                        next_open = 0;
                                        return open(as_writer, GetTickCount64());
                                    }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (writer && data->magic == 0) {
            data->version = KJA_BASHPROXY_VERSION;
            data->total_size = sizeof(kja_bashproxy_shared);
            MemoryBarrier();
            InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(KJA_BASHPROXY_MAGIC));
        }
        bad = !valid_header();
        return !bad;
    }
    bool valid_header() const {
        return data && data->magic == KJA_BASHPROXY_MAGIC && data->version == KJA_BASHPROXY_VERSION &&
               data->total_size == sizeof(kja_bashproxy_shared);
    }
    bool read(kja_bashproxy_k2& out) const {
        if (!data || bad) return false;
        for (int i = 0; i < 8; ++i) {
            const uint32_t s = data->k2.seq;
            MemoryBarrier();
            if (s & 1) continue;
            memcpy(&out, const_cast<const kja_bashproxy_k2*>(&data->k2), sizeof(out));
            MemoryBarrier();
            if (s == data->k2.seq) {
                out.seq = s;
                return true;
            }
        }
        return false;
    }
    // Single writer: replaces the whole block (seq/producer kept by the channel).
    bool write(const kja_bashproxy_k2& in) {
        if (!data || bad || !writer) return false;
        kja_bashproxy_k2& b = data->k2;
        uint32_t s = b.seq;
        if (s & 1) ++s;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&b.seq), LONG(s + 1));
        memcpy(reinterpret_cast<char*>(&b) + sizeof(b.seq), reinterpret_cast<const char*>(&in) + sizeof(in.seq),
               sizeof(b) - sizeof(b.seq));
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&b.seq), LONG(s + 2));
        return true;
    }
};
}
#endif
#endif
