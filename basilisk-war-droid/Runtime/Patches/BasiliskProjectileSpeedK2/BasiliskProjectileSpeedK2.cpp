#include "Common.h"
#include "GameAPI/GameVersion.h"
#include <cstdint>
#include <cstring>
#include <cmath>


// Installer-assigned IDs; defaults retain existing development installations.
static int BasiliskInstalledId(const char* key, int fallback, int maximum) {
    char path[MAX_PATH] = {};
    DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return fallback;
    char* slash = std::strrchr(path, '\\');
    if (!slash) return fallback;
    if (static_cast<size_t>(slash - path) + sizeof("\\basilisk_install.ini") > MAX_PATH) return fallback;
    std::strcpy(slash, "\\basilisk_install.ini");
    int value = static_cast<int>(GetPrivateProfileIntA("Basilisk", key, fallback, path));
    return value >= 0 && value <= maximum ? value : fallback;
}

// Exact stock Steam build qualified against the development baseline.
// See release-audit/stock-runtime-qualification.json; hook byte guards remain.
static bool BasiliskSupportedBuild() {
    const auto sha = GameVersion::GetVersionSha();
    return sha == "306F3CF9C45B8D9A086AFE10964A3512FC202477D7F8398511B297550990AE51" ||
           sha == "6A522E71631DCEE93467BD2010F3B23D9145326E1E2E89305F13AB104DBBFFEF";
}

// Exact-build, narrowly scoped adjustment of the server's temporary speed.
// No creature/world transforms or client projectile fields are modified.
extern "C" void __cdecl ScaleBasiliskProjectileSpeed(void* frame) {
    if (!frame || !GameVersion::IsInitialized() || !BasiliskSupportedBuild()) return;
    auto* bp = static_cast<unsigned char*>(frame);
    auto* actor = *reinterpret_cast<unsigned char**>(bp - 0x70);
    static const int spellId = BasiliskInstalledId("ShoulderSpell", 299, 65535);
    if (!actor || actor[8] != 5 || *reinterpret_cast<int*>(actor + 0x1e4) != spellId) return;
    const char* tag = *reinterpret_cast<const char**>(actor + 0x18);
    if (!tag || _stricmp(tag,"BO_Iziz_Basilisk") != 0) return;
    float& speed = *reinterpret_cast<float*>(bp - 0x10);
    if (!std::isfinite(speed) || speed <= 0.0f || speed > 100000.0f) return;
    const float before = speed;
    speed *= 1.25f;
    static LONG count = 0;
    if (InterlockedIncrement(&count) <= 32)
        debugLog("[BasiliskProjectileSpeedK2] spell=%d speed=%f -> %f (1.25x)\n", spellId, before, speed);
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        if (!GameVersion::Initialize() || !BasiliskSupportedBuild()) return FALSE;
        debugLog("[BasiliskProjectileSpeedK2] exact-build speed helper loaded\n");
    } else if (reason == DLL_PROCESS_DETACH) GameVersion::Reset();
    return TRUE;
}
