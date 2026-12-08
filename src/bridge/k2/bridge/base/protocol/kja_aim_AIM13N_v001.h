/* 2.0-only.
 * Byte-identical copies: bridge src/base/protocol/kja_aim_AIM13N_v001.h and JA ja/openjk/code/kja/protocol/kja_aim_AIM13N_v001.h.
 * A NEW additive mapping (pattern: kja_camera_wire_CAM03_v001.h). No existing protocol block, reserved word or ABI is touched;
 * an old peer never opens this name, so either side alone behaves exactly as before (JA: no re-aim; bridge: neutral crosshair).
 *
 * K2 block (bridge, every K2 frame): the [kja] aim13n_* switches and limits JA needs, and whether CAM03 rendered K2's camera
 * (then the screen is not the camera JA published and JA must not re-aim).
 * JA block (JA, every KJA_PublishView): the point under the screen centre of the camera JA just published (trace from the
 * player's depth along that camera's forward axis), what the ray hit, and JA's re-aim counters.
 * Each block is a seqlock (odd = writing) with its own QPC stamp; a block older than KJA_AIM13N_STALE_MS is dead.
 * Units: K2 metres (JA units / units_per_metre, the kja_ja_block.cam_pos_k2 convention).
 */
#ifndef KJA_AIM_AIM13N_V001_H
#define KJA_AIM_AIM13N_V001_H
#include <stdint.h>
#include <stddef.h>
#define KJA_AIM13N_NAME "Local\\EGTEST01_v002.KotorJABridge.aim.AIM13N.v1"
#define KJA_AIM13N_MAGIC 0x4E33414Du /* "MA3N" */
#define KJA_AIM13N_VERSION 1u
#define KJA_AIM13N_STALE_MS 250u
enum kja_aim13n_k2_flags {
    KJA_AIM13N_K2_ON = 1u,   /* [kja] aim13n=1 */
    KJA_AIM13N_K2_FIRE = 2u, /* [kja] aim13n_fire=1: JA re-aims the player's third-person shots */
    KJA_AIM13N_K2_PROBE =
        4u, /* [kja] aim13n_crosshair=1 (or converge): JA traces the crosshair ray every published frame */
    KJA_AIM13N_K2_CAM03 = 8u, /* CAM03 rendered K2's camera on the last K2 frame: the screen is not JA's camera */
    KJA_AIM13N_K2_LOG = 16u   /* [kja] aim13n_log=1 */
};
enum kja_aim13n_ja_flags {
    KJA_AIM13N_JA_VALID = 1u,    /* third person, JA's camera published to K2, Live JA control, no CAM03 */
    KJA_AIM13N_JA_HIT = 2u,      /* the ray hit something (world or entity) */
    KJA_AIM13N_JA_NPC = 4u,      /* ... a living client entity (NPC / creature) */
    KJA_AIM13N_JA_HOSTILE = 8u,  /* ... on the enemy team */
    KJA_AIM13N_JA_IN_RANGE = 16u /* the hit is within range_m of the player's eye */
};
enum kja_aim13n_refusal {
    KJA_AIM13N_R_NONE = 0u,
    KJA_AIM13N_R_OFF = 1u,
    KJA_AIM13N_R_WEAPON = 2u,
    KJA_AIM13N_R_NO_VIEW = 3u,
    KJA_AIM13N_R_STALE = 4u,
    KJA_AIM13N_R_SOLID = 5u,
    KJA_AIM13N_R_CLOSE = 6u,
    KJA_AIM13N_R_BEHIND = 7u,
    KJA_AIM13N_R_ANGLE = 8u,
    KJA_AIM13N_R_COUNT = 9u
};
static inline const char* kja_aim13n_refusal_name(uint32_t r) {
    static const char* n[] = {"none",        "off",       "weapon", "no_view", "stale_view",
                              "start_solid", "too_close", "behind", "angle"};
    return r < KJA_AIM13N_R_COUNT ? n[r] : "?";
}
#pragma pack(push, 8)
typedef struct kja_aim13n_k2 {
    volatile uint32_t seq;
    uint32_t flags; /* kja_aim13n_k2_flags */
    uint64_t qpc;
    uint32_t k2_frame;
    float range_m; /* [kja] aim13n_range_m: in-range test of the crosshair state */
    float max_deg; /* [kja] aim13n_max_deg: largest muzzle re-aim (else JA keeps its view direction) */
    float min_m;   /* [kja] aim13n_min_m: no re-aim to a point nearer than this to the muzzle */
    uint32_t reserved[8];
} kja_aim13n_k2;
typedef struct kja_aim13n_ja {
    volatile uint32_t seq;
    uint32_t ja_frame; /* kja_ja_block.frame of the view it belongs to */
    uint64_t qpc;
    uint32_t flags;          /* kja_aim13n_ja_flags */
    float point_k2[3];       /* the point under the crosshair (K2 metres) */
    float dist_m;            /* from the player's eye to that point */
    float cam_k2[3];         /* the camera it was traced from (K2 metres) */
    uint32_t aimed, refused; /* JA re-aim counters since JA start */
    uint32_t last_refusal;   /* kja_aim13n_refusal of the last refused shot */
    uint32_t last_deg_x100;  /* re-aim angle of the last aimed shot, centi-degrees */
    uint32_t reserved[6];
} kja_aim13n_ja;
typedef struct kja_aim13n_shared {
    uint32_t magic, version, total_size, reserved[5];
    kja_aim13n_k2 k2;
    kja_aim13n_ja ja;
} kja_aim13n_shared;
#pragma pack(pop)
#ifdef __cplusplus
static_assert(sizeof(kja_aim13n_k2) == 64, "AIM13N K2 block ABI");
static_assert(sizeof(kja_aim13n_ja) == 88, "AIM13N JA block ABI");
static_assert(offsetof(kja_aim13n_ja, qpc) == 8 && offsetof(kja_aim13n_ja, point_k2) == 20, "AIM13N JA block layout");
static_assert(sizeof(kja_aim13n_shared) == 184, "AIM13N mapping ABI");
#endif

#if defined(_WIN32) && defined(__cplusplus)
#include <windows.h>
#include <string.h>
namespace kja_aim13n {
inline uint64_t qpc_now() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return uint64_t(v.QuadPart);
}
inline uint64_t qpc_freq() {
    static uint64_t f = 0;
    if (!f) {
        LARGE_INTEGER v;
        QueryPerformanceFrequency(&v);
        f = uint64_t(v.QuadPart);
    }
    return f;
}
inline bool fresh(uint64_t stamp, uint64_t now, uint64_t freq) {
    return stamp && now >= stamp && freq && (now - stamp) * 1000ull / freq <= KJA_AIM13N_STALE_MS;
}
inline void mapping_name(char (&name)[128]) {
    strcpy_s(name, KJA_AIM13N_NAME);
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
    kja_aim13n_shared* data = nullptr;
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
        return data && data->magic == KJA_AIM13N_MAGIC && data->version == KJA_AIM13N_VERSION &&
               data->total_size == sizeof(kja_aim13n_shared);
    }
    bool open(bool as_creator, uint64_t now_ms) {
        if (data && bad && !creator) {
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
        creator = as_creator;
        handle = creator ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                              sizeof(kja_aim13n_shared), name)
                         : OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name);
        if (!handle) return false;
        data = static_cast<kja_aim13n_shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0,
                                                                       sizeof(kja_aim13n_shared),
                                                                       "kja_aim_AIM13N_v001.h:128", [this, as_creator] {
                                                                           next_open = 0;
                                                                           return open(as_creator, GetTickCount64());
                                                                       }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (creator && data->magic == 0) {
            data->version = KJA_AIM13N_VERSION;
            data->total_size = sizeof(kja_aim13n_shared);
            MemoryBarrier();
            InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(KJA_AIM13N_MAGIC));
        }
        bad = !valid_header();
        return !bad;
    }
    bool read_k2(kja_aim13n_k2& out) const { return data && !bad && read_block(data->k2, out); }
    bool read_ja(kja_aim13n_ja& out) const { return data && !bad && read_block(data->ja, out); }
    bool write_k2(const kja_aim13n_k2& in) {
        if (!data || bad || !creator) return false;
        write_block(data->k2, in);
        return true;
    }
    bool write_ja(const kja_aim13n_ja& in) {
        if (!data || bad || creator) return false;
        write_block(data->ja, in);
        return true;
    }
};
} /* namespace kja_aim13n */
#endif
#endif
