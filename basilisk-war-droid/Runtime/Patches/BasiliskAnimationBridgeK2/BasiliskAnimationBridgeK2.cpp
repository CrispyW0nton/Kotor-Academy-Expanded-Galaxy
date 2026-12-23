#include "Common.h"
#include "GameAPI/GameVersion.h"
#include <cstdint>
#include <cstring>

// Exact stock Steam build qualified against the development baseline.
// See release-audit/stock-runtime-qualification.json; hook byte guards remain.
static bool BasiliskSupportedBuild() {
    const auto sha = GameVersion::GetVersionSha();
    return sha == "306F3CF9C45B8D9A086AFE10964A3512FC202477D7F8398511B297550990AE51" ||
           sha == "6A522E71631DCEE93467BD2010F3B23D9145326E1E2E89305F13AB104DBBFFEF";
}

// The creature branch of 863650 leaves abstract cast-loop IDs 10017..10019
// unmapped. The client then queries nonexistent 2DA rows: neither looping nor
// fireforget, so 777E30 never consumes subsequent queued body animations.
// Resolve only the Basilisk's existing cast clips to their actual table rows.
// This runs inside native resolution; no queue, timer, target or pose is forced.
extern "C" void __cdecl ResolveBasiliskCastLoop(void* frame) {
    if (!frame) return;
    __try {
        auto* bp = static_cast<unsigned char*>(frame);
        auto& id = *reinterpret_cast<uint16_t*>(bp + 8);
        if (id < 10017 || id > 10019) return;
        auto* visual = *reinterpret_cast<unsigned char**>(bp - 0x34);
        if (!visual || visual[0xc6] != 2) return;
        auto* gob = *reinterpret_cast<unsigned char**>(visual + 0xb8);
        if (!gob) return;
        auto* model = *reinterpret_cast<unsigned char**>(gob + 0x84);
        if (!model || _strnicmp(reinterpret_cast<const char*>(model + 8),
                               "c_bslkenemy", 12) != 0) return;
        const uint16_t before = id;
        id = static_cast<uint16_t>(63 + 2 * (id - 10017));
        static LONG logged = 0;
        if (InterlockedIncrement(&logged) <= 16)
            debugLog("[BasiliskAnimationBridgeK2] creature cast loop %u -> row %u\n", before, id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // A disappearing visual object must leave native resolution untouched.
    }
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        if (!GameVersion::Initialize() || !BasiliskSupportedBuild()) return FALSE;
        debugLog("[BasiliskAnimationBridgeK2] qualified creature cast-loop bridge loaded\n");
    } else if (reason == DLL_PROCESS_DETACH) GameVersion::Reset();
    return TRUE;
}
