/* JA -> K2 lit-saber "use lightsaber contact".
 * GPL-2.0-only. A NEW mapping with the DOORBASH01 record ABI (protocol/kja_doorbash_DOORBASH01_v001.h, unchanged): same
 * 64-byte kja_doorbash_contact, same 1088-byte block, same seqlock, magic and version, only another name, so the DOORBASH01
 * reader (which refuses sabers with reason=weapon) never sees these records and each side keeps one writer per mapping.
 *
 * Writer: JA only (kja_saberunlock_SABERUNLOCK01_v001.h in the game DLL). One record per drawn, LIT saber swing (KJA_W_SABER,
 * _STAFF, _SHORT; flags bit 0 = lit) whose blade touches a DOOR08/MOD01b-bound door or placeable (kja_d<N>/kja_p<N> with a
 * bound K2 server id). Reader: the K2 bridge (k2/v004/saberunlock_SABERUNLOCK01_v001.h), which runs K2's own
 * "Use Lightsaber" (CSWCDoor::OnSaberAction 0x87BAD0, menu id 0x407) when K2 itself lists it for that door.
 */
#ifndef KJA_SABERUNLOCK_SABERUNLOCK01_V001_H
#define KJA_SABERUNLOCK_SABERUNLOCK01_V001_H
#include "kja_doorbash_DOORBASH01_v001.h"
#define KJA_SABERUNLOCK_NAME "Local\\EGTEST01_v002.KotorJABridge.doorbash.SABERUNLOCK01.v1"
#define KJA_SABERUNLOCK_LIT 1u /* kja_doorbash_contact.flags: the touching blade was lit */
#ifdef __cplusplus
namespace kja_saberunlock_wire {
// KJA_W_SABER 1, KJA_W_STAFF 2, KJA_W_SHORT 3 (protocol/kja_equipment_BATON01_v002.h order).
inline bool saber_class(uint32_t c) {
    return c >= 1u && c <= 3u;
}
}
#endif

#if defined(_WIN32) && defined(__cplusplus)
#include <windows.h>
#include <string.h>
namespace kja_saberunlock_wire {
inline void mapping_name(char (&name)[128]) {
    strcpy_s(name, KJA_SABERUNLOCK_NAME);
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
// DOORBASH01's Channel (read/push/close inherited) opened under the SABERUNLOCK01 name.
struct Channel : kja_doorbash_wire::Channel {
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
            "kja_saberunlock_SABERUNLOCK01_v001.h:43", [this, as_writer] {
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
};
}
#endif
#endif
