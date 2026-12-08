// kja_protocol.h - KOTOR II <-> Jedi Academy (OpenJK SP) passthrough, shared-memory protocol v1.
//
// One named file mapping shared by two processes.
// swkotor2.exe (x86) with the kja-bridge-k2 KotorPatcher DLL -> writes kja_shared.k2, reads kja_shared.ja
// the OpenJK SP fork (x64), running hidden -> writes kja_shared.ja, reads kja_shared.k2
//
// Rules
// Fixed layout: only 4-byte fields plus one uint64 per block, no pointers, no size_t. Both sides check
// magic, version and total_size == sizeof(kja_shared) and fail open (feature off) on any mismatch.
// Whoever opens the mapping first creates it (CreateFileMappingA on INVALID_HANDLE_VALUE) and fills the header
// when magic is 0. The other side opens the existing mapping. Never clear the other side's block.
// Each block is a seqlock: the writer increments seq to an odd value, writes the payload, then increments it
// to the next even value (with full barriers). A reader copies the block and retries if seq was odd or changed.
// Staleness: a block whose qpc is older than 250 ms (QueryPerformanceCounter, same machine) is dead.
// K2 releases the player and camera; JA releases every held key.
//
// World contract (v1)
// K2 space: metres, x east, y north, z up (right-handed). JA space: units, x/y/z with the same axes.
// ja = k2 * units_per_metre (no offset in v1; default 36 u/m so JA's 60-unit eye height ~ 1.67 m).
// JA player origin.z = feet.z + feet_offset_units (playerMins z = -24 in JA SP).
// Yaw: K2 radians counter-clockwise from +x; JA degrees counter-clockwise from +x. Same zero, convert units only.
// JA converts everything it publishes into K2 space; K2 never needs to know JA units.


#ifndef KJA_PROTOCOL_H
#define KJA_PROTOCOL_H

#include <stdint.h>

#define KJA_SHM_NAME                 "Local\\EGTEST01_v002.KotorJABridge.v1"
#define KJA_MAGIC                    0x314A414Bu /* "KJA1" little-endian */
#define KJA_VERSION                  1u
#define KJA_MAX_ENTITIES             64
#define KJA_STALE_MS                 250
#define KJA_DEFAULT_UNITS_PER_METRE  36.0f
#define KJA_DEFAULT_FEET_OFFSET      24.0f

#if defined(_MSC_VER)
#pragma pack(push, 8)
#endif

typedef struct kja_vec3 { float x, y, z; } kja_vec3;

// JA -> K2 ----------------------------------------------------------------------------------------------

enum kja_ja_flags {
    KJA_JA_RUNNING      = 1u << 0,  /* bridge alive and a map is loaded */
    KJA_JA_ON_GROUND    = 1u << 1,
    KJA_JA_CROUCHED     = 1u << 2,
    KJA_JA_THIRD_PERSON = 1u << 3,  /* cg_thirdPerson active; K2 shows the player model only when set */
    KJA_JA_IN_AIR       = 1u << 4,
    KJA_JA_FORCE_JUMP   = 1u << 5,  /* force jump in progress */
    KJA_JA_WALL_MOVE    = 1u << 6,  /* wall run / wall flip / wall grab anim playing */
    KJA_JA_ACROBATIC    = 1u << 7,  /* flip, roll, cartwheel, butterfly */
    KJA_JA_DEAD         = 1u << 8,
    KJA_JA_INPUT_LIVE   = 1u << 9,  /* JA consumed K2 input this frame */
    KJA_JA_PAUSED       = 1u << 10, /* JA simulation paused (K2 GUI open or passthrough off) */
    KJA_JA_FOLLOWING    = 1u << 11, /* v1.1: player_owner == K2, JA is following K2's player kinematically */
    KJA_JA_SABER_LIT    = 1u << 12  /* v1.2: JA's lightsaber blades are on (key 1 toggles); K2 powers its blade to match */
};

typedef struct kja_ja_block {          /* written by JA only */
    volatile uint32_t seq;
    uint32_t frame;                     /* JA client frame counter */
    uint64_t qpc;                       /* QueryPerformanceCounter at publish */
    uint32_t flags;                     /* kja_ja_flags */
    uint32_t ack_command_seq;           /* last kja_k2_block.command_seq JA has executed */
    kja_vec3 feet_k2;                   /* rendered (interpolated) player feet position, K2 metres */
    kja_vec3 velocity_k2;               /* metres per second */
    float    body_yaw_k2;               /* radians: legs/body facing */
    float    view_yaw_k2;               /* radians: view facing */
    float    view_pitch_deg;            /* JA pitch, degrees, positive looks down */
    kja_vec3 cam_pos_k2;                /* refdef.vieworg in K2 metres */
    kja_vec3 cam_forward;               /* refdef.viewaxis[0], unit vector in K2 axes */
    kja_vec3 cam_left;                  /* refdef.viewaxis[1] */
    kja_vec3 cam_up;                    /* refdef.viewaxis[2] */
    float    fov_x_deg, fov_y_deg;      /* refdef fov */
    int32_t  legs_anim, torso_anim;     /* raw JA animNumber_t (toggle bit stripped) */
    float    legs_anim_time_s;          /* seconds into the legs anim, -1 if unknown */
    int32_t  pm_type, pm_flags;         /* raw playerState fields */
    int32_t  ground_entity;             /* -1 when airborne (ENTITYNUM_NONE) */
    int32_t  health, force_power;       /* raw JA values (diagnostic in M0) */
    float    ground_below_m;            /* distance from feet to the first solid straight down, metres */
    char     map_name[32];
    uint32_t reserved[32];
} kja_ja_block;

// K2 -> JA ----------------------------------------------------------------------------------------------

enum kja_k2_flags {
    KJA_K2_RUNNING      = 1u << 0,  /* K2 bridge alive */
    KJA_K2_PASSTHROUGH  = 1u << 1,  /* JA drives the player and camera; K2 forwards input */
    KJA_K2_FOREGROUND   = 1u << 2,  /* K2 window is foreground: input below is live */
    KJA_K2_GUI_OPEN     = 1u << 3,  /* K2 menu, dialogue or pause: JA releases keys and pauses */
    KJA_K2_IN_COMBAT    = 1u << 4   /* v1.1: K2 has the player in combat */
};

// v1.1: combat mode is a game setting.
// ACTION - Jedi Academy combat (JA decides hits, K2 applies damage/saves/XP).
// CLASSIC - KOTOR's D20 round combat with the original KOTOR animations; the player still moves and jumps with JA.
// player_owner says who drives the player this frame. K2 takes it during Classic attack rounds (approach + attack
// animation), dialogue and cutscenes; JA then follows player_feet_k2/player_yaw_k2 kinematically (no input, no physics)
// and resumes physics from that spot with zero velocity when ownership returns.
enum kja_combat_mode { KJA_COMBAT_ACTION = 0, KJA_COMBAT_CLASSIC = 1 };
enum kja_owner { KJA_OWNER_JA = 0, KJA_OWNER_K2 = 1 };

enum kja_command {
    KJA_CMD_NONE      = 0,
    KJA_CMD_TELEPORT  = 1,  /* put the JA player at command_pos_k2 / command_yaw_k2 (feet, K2 space) */
    KJA_CMD_RESET     = 2,  /* respawn at the map spawn point */
    KJA_CMD_EXEC      = 3   /* run command_text in the JA console (e.g. "setforceall 3", "cg_thirdperson 0") */
};

enum kja_entity_kind { KJA_ENT_NONE = 0, KJA_ENT_CREATURE = 1, KJA_ENT_DOOR = 2, KJA_ENT_PLACEABLE = 3 };

typedef struct kja_entity {            /* K2 object mirrored into JA as a solid proxy (M0 stretch goal) */
    uint32_t k2_object_id;              /* 0 = unused slot */
    uint32_t kind;                      /* kja_entity_kind */
    kja_vec3 feet_k2;
    float    yaw_k2;
    float    radius_m, height_m;
} kja_entity;

typedef struct kja_k2_block {          /* written by K2 only */
    volatile uint32_t seq;
    uint32_t frame;                     /* K2 frame counter */
    uint64_t qpc;                       /* QueryPerformanceCounter at publish */
    uint32_t flags;                     /* kja_k2_flags */
    uint32_t keys_down[8];              /* 256-bit bitmap of DirectInput DIK_* scancodes held (E0 keys = code | 0x80) */
    int32_t  mouse_dx_total;            /* monotonic raw-input accumulators; the reader diffs against its last copy */
    int32_t  mouse_dy_total;
    int32_t  mouse_wheel_total;
    uint32_t mouse_buttons;             /* bit0 L, bit1 R, bit2 M, bit3 X1, bit4 X2 */
    kja_vec3 player_feet_k2;            /* K2's current player position */
    float    player_yaw_k2;
    char     module_name[32];           /* current K2 module resref, e.g. "plcaa" */
    uint32_t command;                   /* kja_command */
    uint32_t command_seq;               /* incremented once per new command */
    kja_vec3 command_pos_k2;
    float    command_yaw_k2;
    int32_t  command_arg;
    char     command_text[128];
    uint32_t entity_count;
    kja_entity entities[KJA_MAX_ENTITIES];
    uint32_t combat_mode;               /* v1.1: kja_combat_mode (from the game setting) */
    uint32_t player_owner;              /* v1.1: kja_owner */
    uint32_t reserved[30];              /* v1.1 took two words; layout and size are unchanged */
} kja_k2_block;

// Mapping ------------------------------------------------------------------------------------------------

typedef struct kja_shared {
    uint32_t magic;                     /* KJA_MAGIC */
    uint32_t version;                   /* KJA_VERSION */
    uint32_t total_size;                /* sizeof(kja_shared) as compiled by the creator */
    uint32_t creator;                   /* 1 = K2, 2 = JA */
    float    units_per_metre;           /* KJA_DEFAULT_UNITS_PER_METRE unless calibrated */
    float    feet_offset_units;         /* KJA_DEFAULT_FEET_OFFSET */
    uint32_t reserved0[10];
    kja_ja_block ja;
    kja_k2_block k2;
} kja_shared;

#if defined(_MSC_VER)
#pragma pack(pop)
#endif

#endif /* KJA_PROTOCOL_H */
