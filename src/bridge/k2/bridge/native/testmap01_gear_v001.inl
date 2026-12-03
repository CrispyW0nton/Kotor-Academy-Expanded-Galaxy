// Included in the K2 console translation unit after CONSOLE04 and SPAWNUI.
namespace testmap01_gear {
struct Device {
    const char* key;
    const char* uti;
    int feat;
    int prerequisite;
};

#include "testmap01_gear_ids_v001.h"

bool qualified(const Device& device, unsigned index) {
    wchar_t ini[MAX_PATH]{}, profile[24]{}, key[24]{};
    path(ini, L"kja_bridge.ini");
    GetPrivateProfileStringW(L"bhauthority", L"profile", L"", profile, 24, ini);
    swprintf_s(key, L"feat%u", index + 1);
    return wcscmp(profile, L"K2") == 0 &&
           GetPrivateProfileIntW(L"bhauthority", key, 65535, ini) == unsigned(device.feat) &&
           devcon_native::resource(device.uti, 2025);
}

bool remove_feat(const devcon_native::Position& position, uintptr_t identity, uint16_t feat) {
    if (!console04_native::scope(position) || !console04_native::code() ||
        !identity || console01_native::identity(position.actor) != identity)
        return false;
    constexpr uintptr_t remove_address = 0x006b85f0;
    constexpr char preimage[] = "\x55\x8b\xec\x83\xec\x18\x89\x4d"
                                "\xe8\x0f\xb7\x45\x08\x50\x8b\x4d";
    __try {
        if (memcmp(reinterpret_cast<const void*>(remove_address), preimage, sizeof(preimage) - 1))
            return false;
        const auto stats = kja_testkit_native::at<uintptr_t>(identity, 0x1198);
        if (!stats) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint16_t)>(remove_address)(stats, feat);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        console04_native::faulted = true;
        return false;
    }
}

bool execute(const std::string& text) {
    const auto parsed = kja_devcon::parse(text);
    if (parsed.words.empty()) return false;
    const auto& words = parsed.words;
    const auto name = kja_devcon::lower(words[0]);
    const bool help = name == "help" && words.size() == 2 && kja_devcon::lower(words[1]) == "gearfeat";
    if (name != "gearfeat" && !help) return false;
    const auto reply = [](const std::string& line) {
        console02_result("TESTMAP01 gearfeat " + line);
        return true;
    };
    if (help || !parsed.error.empty() || words.size() != 3)
        return reply("usage: gearfeat status|grant|remove jet|hook|flame|blaster|rocket");
    const auto action = kja_devcon::lower(words[1]);
    if (action != "status" && action != "grant" && action != "remove")
        return reply("use status, grant or remove");
    const auto key = kja_devcon::lower(words[2]);
    unsigned index = 0;
    while (index < std::size(devices) && key != devices[index].key) ++index;
    if (index == std::size(devices)) return reply("unknown Foundry gear key");
    const auto& device = devices[index];

    devcon_native::Position position{};
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    if (strcmp(measured_exe_sha, EXPECTED_SHA) || GetCurrentThreadId() != game_thread ||
        !console04_developer() || GetPrivateProfileIntW(L"kja", L"testmap01", 0, ini) != 1 ||
        !devcon_native::position(position) || _stricmp(position.module, "kja_foundry") ||
        !console04_native::scope(position))
        return reply("refused: needs a stable Foundry world and the enabled developer console");
    if (!qualified(device, index)) return reply("refused: install the matching K2 BHGEAR02 binding and item");
    namespace vm_api = kja_testkit_native;
    vm_api::Vm vm{};
    if (vm_api::open(vm) != vm_api::Open::ok || vm_api::depth(vm) != 0)
        return reply("refused: native VM busy");
    const auto identity = console01_native::identity(position.actor);
    const auto invoke = [&](int slot, int feat, console04_native::Return type, console04_native::Value& value) {
        const console04_native::Arg args[] = {console04_native::i(feat), console04_native::o(position.actor)};
        return console04_native::invoke(vm, position, position.actor, identity, slot, args, 2, type, value);
    };
    const auto learned = [&](int feat, bool& yes) {
        console04_native::Value value{};
        if (!invoke(783, feat, console04_native::Return::integer, value)) return false;
        yes = value.integer != 0;
        return true;
    };
    bool before = false;
    if (!learned(device.feat, before)) return reply("refused: native feat readback failed");
    const auto state = [](bool known) { return known ? "known" : "absent"; };
    if (action == "status") return reply(key + " " + state(before));
    const bool want = action == "grant";
    if (before == want) return reply(key + " " + state(before) + " (unchanged)");

    const auto check_related = [&](bool required, const Device& other) {
        bool known = false;
        if (!learned(other.feat, known)) {
            reply("refused: related feat readback failed");
            return false;
        }
        if (known == required) return true;
        reply(std::string(required ? "grant first: " : "remove first: ") + other.key);
        return false;
    };
    for (const auto& other : devices) {
        if (want && device.prerequisite == other.feat && !check_related(true, other)) return true;
        if (!want && other.prerequisite == device.feat && !check_related(false, other)) return true;
    }

    console04_native::Value ignored{};
    const bool dispatched = want ? invoke(786, device.feat, console04_native::Return::none, ignored)
                                 : remove_feat(position, identity, uint16_t(device.feat));
    bool after = false;
    if (!learned(device.feat, after) || !dispatched || after != want)
        return reply("mutation unconfirmed: check " + key + " status before continuing");
    log("TESTMAP01 gearfeat actor=%08x feat=%d key=%s before=%d after=%d",
        position.actor, device.feat, device.key, int(before), int(after));
    return reply(key + " " + state(after));
}
}
