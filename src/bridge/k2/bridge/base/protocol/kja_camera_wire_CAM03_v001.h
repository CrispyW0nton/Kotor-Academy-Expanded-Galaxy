/* 2.0-only.
 * A NEW mapping, additive: no existing protocol block, reserved word or ABI is touched; old peers never open this name.
 * Pattern: protocol/kja_bashproxy_BASH02_v001.h (K2 creates and writes the K2 block; JA opens it and writes the JA block).
 * Each block is a seqlock (odd = writing) with its own qpc; a block older than KJA_CAM03_STALE_MS is dead.
 *
 * K2 block, every K2 frame: CAM03 configuration that JA needs (enabled, pitch policy, seeding), the area camerastyle rows,
 * the camerahook height, K2's OWN camera pose sampled before the bridge overrides it (JA seeds its view from it while K2
 * owns the player, so Live starts exactly where KOTOR's camera looked), the last CAM03 pose and K2's mouse scale.
 * JA block, every KJA_PublishView: ALLOW / SPECIAL predicate, CAM02 combat factor (computed whether or not cam02 is on),
 * whether JA's CAM01 export refused (so the bridge never renders a refused JA camera when CAM03 falls back).
 * Pairing: the bridge uses the JA block only when ja_frame == kja_ja_block.frame (or frame - 1, one-frame grace).
 * Units: K2 metres, degrees. Yaws use the PROTOCOL convention (CCW from +X); elevation is + up (JA pitch = -elevation).
 */
#ifndef KJA_CAMERA_WIRE_CAM03_V001_H
#define KJA_CAMERA_WIRE_CAM03_V001_H
#include "kja_protocol.h"
#ifdef __cplusplus
#include "camera_stability_JKAFLICK01_v001.h"
#endif
#define KJA_CAM03_NAME "Local\\EGTEST01_v002.KotorJABridge.camera.CAM03.v1"
#define KJA_CAM03_MAGIC 0x334D4143u /* "CAM3" */
#define KJA_CAM03_VERSION 1u
#define KJA_CAM03_STALE_MS 250u
enum kja_cam03_k2_flags {
    KJA_CAM03_ON = 1u,          /* [kja] cam03=1 and no fault this session */
    KJA_CAM03_K2CAM_VALID = 2u, /* k2_cam_* hold K2's own pre-override camera this frame */
    KJA_CAM03_ACTIVE = 4u,      /* CAM03 rendered this K2 frame */
    KJA_CAM03_EXIT_BLEND = 8u,
    KJA_CAM03_K2_COMBAT_CAM = 16u, /* K2's own combat behaviour (0x1070) is installed */
    KJA_CAM03_FAULT = 32u,
    KJA_CAM03_SEED = 64u,      /* [kja] cam03_seed_from_k2 */
    KJA_CAM03_AIM_CLAMP = 128u /* pitch policy aim_clamped: JA clamps its own view pitch to [aim_lo, aim_hi] */
};
enum kja_cam03_ja_flags {
    KJA_CAM03_JA_ALLOW =
        1u, /* Live 3P frame CAM03 may render (fresh, live, !follow, !frozen, JA owner, Action, !script, 3P, !special) */
    KJA_CAM03_JA_ENGAGED = 2u,       /* CAM02 combat signal on (engaged or holding) */
    KJA_CAM03_JA_CAM01_REFUSED = 4u, /* JA's CAM01 export refused this frame */
    KJA_CAM03_JA_SEEDED = 8u,        /* JA's view was seeded from k2_cam_* this frame */
    KJA_CAM03_JA_SPECIAL =
        16u, /* JA special camera: vehicle, held by a creature, dead, zoom, view entity, 3P override */
    KJA_CAM03_JA_CLASSIC = 32u /* Classic cursor frame in 3P without SPECIAL (K2 owns the body, JA's cursor view) */
};
enum kja_cam03_reason {
    KJA_CAM03_REASON_NONE = 0,
    KJA_CAM03_REASON_K2 = 1,
    KJA_CAM03_REASON_JA_HOSTILE = 2,
    KJA_CAM03_REASON_ATTACK = 3
};
#pragma pack(push, 8)
typedef struct kja_cam03_style {
    float distance, height, pitch, tiltup, tiltdown, viewangle, fl_lookup, fl_lookdown;
} kja_cam03_style;
typedef struct kja_cam03_k2 {
    volatile uint32_t seq;
    uint32_t producer; /* bridge session id */
    uint64_t qpc;
    uint32_t flags;                /* kja_cam03_k2_flags */
    uint32_t k2_frame, generation; /* generation +1 on area/style/hook change */
    int32_t style_index;
    uint32_t area_tag;     /* low 32 bits of the client area pointer (identity only) */
    uint32_t pitch_policy; /* kja_cam03::PitchPolicy */
    kja_cam03_style area, row0, row8;
    float hook_z_m;
    float k2_cam_yaw_deg, k2_cam_elev_deg;
    kja_vec3 k2_cam_pos; /* K2's own camera, pre-override */
    float cam03_yaw_deg, cam03_elev_deg;
    kja_vec3 cam03_pos;           /* last CAM03 pose */
    float k2_mouse_deg_per_count; /* (10 + 0.45 * swkotor2.ini MouseSensitivity) / 100: 0.298 at 44 */
    float aim_lo_deg, aim_hi_deg; /* mouse-look window (elevation) for aim_clamped */
    uint32_t reserved[18];
} kja_cam03_k2;
typedef struct kja_cam03_ja {
    volatile uint32_t seq;
    uint32_t ja_frame; /* == kja_ja_block.frame of the packet it belongs to */
    uint64_t qpc;
    uint32_t flags;  /* kja_cam03_ja_flags */
    float combat_c;  /* CAM02 eased combat factor 0..1 */
    uint32_t reason; /* kja_cam03_reason */
    uint32_t reserved[9];
} kja_cam03_ja;
typedef struct kja_cam03_shared {
    uint32_t magic, version, total_size, reserved[5];
    kja_cam03_k2 k2;
    kja_cam03_ja ja;
} kja_cam03_shared;
#pragma pack(pop)
#ifdef __cplusplus
static_assert(sizeof(kja_cam03_style) == 32, "CAM03 style ABI");
static_assert(sizeof(kja_cam03_k2) == 264, "CAM03 K2 block ABI");
static_assert(sizeof(kja_cam03_ja) == 64, "CAM03 JA block ABI");
static_assert(sizeof(kja_cam03_shared) == 360, "CAM03 mapping ABI");
#endif

#if defined(_WIN32) && defined(__cplusplus)
#include <windows.h>
#include <string.h>
namespace kja_cam03_wire {
inline void mapping_name(char (&name)[128]) {
    strcpy_s(name, KJA_CAM03_NAME);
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
template <class B> inline bool read_block(const volatile B& src, B& out) {
    for (int i = 0; i < 8; ++i) {
        const uint32_t s = src.seq;
        MemoryBarrier();
        if (s & 1) continue;
        const volatile unsigned char* a = reinterpret_cast<const volatile unsigned char*>(&src);
        unsigned char* b = reinterpret_cast<unsigned char*>(&out);
        for (size_t n = 0; n < sizeof(out); ++n) b[n] = a[n];
        MemoryBarrier();
        if (s == src.seq) {
            out.seq = s;
            return true;
        }
    }
    return false;
}
template <class B> inline void write_block(B& dst, const B& in) {
    uint32_t s = dst.seq;
    if (s & 1) ++s;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(s + 1));
    memcpy(reinterpret_cast<char*>(&dst) + sizeof(dst.seq), reinterpret_cast<const char*>(&in) + sizeof(in.seq),
           sizeof(dst) - sizeof(dst.seq));
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(s + 2));
}
// K2: creator (fills the header once, writes the K2 block). JA: opener (writes the JA block). Both map read/write.
struct Channel {
    HANDLE handle = nullptr;
    kja_cam03_shared* data = nullptr;
    bool creator = false, bad = false;
    uint64_t next_open = 0;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        bad = false;
    }
    bool valid_header() const {
        return data && data->magic == KJA_CAM03_MAGIC && data->version == KJA_CAM03_VERSION &&
               data->total_size == sizeof(kja_cam03_shared);
    }
    bool open(bool as_creator, uint64_t now_ms) {
        if (data && bad && !creator) {
            if (valid_header())
                bad = false;
            else if (data->magic == 0)
                close();
        } /* BASH02 r1 fix 3 */
        if (data) return !bad;
        if (now_ms < next_open) return false;
        next_open = now_ms + 250;
        char name[128];
        mapping_name(name);
        creator = as_creator;
        handle = creator ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                              sizeof(kja_cam03_shared), name)
                         : OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name);
        if (!handle) return false;
        data = static_cast<kja_cam03_shared*>(
            switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(kja_cam03_shared),
                                    "kja_camera_wire_CAM03_v001.h:127", [this, as_creator] {
                                        next_open = 0;
                                        return open(as_creator, GetTickCount64());
                                    }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (creator && data->magic == 0) {
            data->version = KJA_CAM03_VERSION;
            data->total_size = sizeof(kja_cam03_shared);
            MemoryBarrier();
            InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(KJA_CAM03_MAGIC));
        }
        bad = !valid_header();
        return !bad;
    }
    bool read_k2(kja_cam03_k2& out) const { return data && !bad && read_block(data->k2, out); }
    bool read_ja(kja_cam03_ja& out) const { return data && !bad && read_block(data->ja, out); }
    bool write_k2(const kja_cam03_k2& in) {
        if (!data || bad || !creator) return false;
        write_block(data->k2, in);
        return true;
    }
    bool write_ja(const kja_cam03_ja& in) {
        if (!data || bad || creator) return false;
        write_block(data->ja, in);
        return true;
    }
};
inline bool fresh(uint64_t stamp, uint64_t now, uint64_t freq) {
    return stamp && now >= stamp && freq && (now - stamp) * 1000ull / freq <= KJA_CAM03_STALE_MS;
}
}
#endif
#endif
