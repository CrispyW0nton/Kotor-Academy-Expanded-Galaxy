// Existing KjaConsole export is routed through this fixed gate; all other input delegates unchanged.
#include "s1_invocation_native_JR01_v001.h"
#include <cwchar>
#include "s1_report_core_JR01_v001.h"
namespace kja_s1_root_console {
namespace N = kja_s1_invocation;
using Command = kja_s1_root_route::Command;
using kja_s1_root_route::parse;
static_assert(parse("hair observer root report") == Command::report, "Fixed bounded report");
struct Packet {
    uint32_t magic = 0x3130524a, version = 1, size = sizeof(Packet), action = 0;
    N::Admission admission{};
};
static_assert(sizeof(N::Admission) == 136 && sizeof(Packet) == 152 && offsetof(Packet, admission) == 16,
              "Fixed reviewed root packet");
static_assert(sizeof(N::RootAPI) == 40 && sizeof(N::EntryPlan) == 72 && sizeof(N::Status) == 152,
              "Existing x86 layout unchanged");
// Separate SEH reads from the C++ routing body; no remote call or new authority.
inline Command safe_command(const char* text) noexcept {
    if (!text) return Command::none;
    __try {
        char line[64]{};
        unsigned i = 0;
        for (; i < 63 && text[i]; ++i) line[i] = text[i];
        return i == 63 ? Command::none : parse(line);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return Command::none;
    }
}
inline bool console_open() noexcept {
    __try {
        return *reinterpret_cast<const uint32_t*>(0xa1b4e8) || *reinterpret_cast<const uint32_t*>(0xa1b4f0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool read_packet(Packet& packet) noexcept {
    wchar_t filename[MAX_PATH]{};
    const DWORD count = GetModuleFileNameW(nullptr, filename, MAX_PATH);
    if (!count || count >= MAX_PATH) return false;
    auto* slash = std::wcsrchr(filename, L'\\');
    if (!slash) return false;
    if (wcscpy_s(slash + 1, MAX_PATH - size_t(slash + 1 - filename), L"patches\\kja_s1_root_observation_v001.bin"))
        return false;
    HANDLE file =
        CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER bytes{};
    DWORD got = 0;
    const bool ok = GetFileSizeEx(file, &bytes) && bytes.QuadPart == sizeof(Packet) &&
                    ReadFile(file, &packet, sizeof packet, &got, nullptr) && got == sizeof packet;
    CloseHandle(file);
    return ok && packet.magic == 0x3130524a && packet.version == 1 && packet.size == sizeof(Packet);
}
inline void run(Command command) noexcept {
    N::EntryPlan plan;
    if (!N::plan(&plan)) return;
    if (command == Command::plan) {
        char line[384]{};
        sprintf_s(
            line,
            "JR01 ROOT plan API=1 layout=40 contract=%llx revision=%llu pid=%lu thread=%lu entry=%08x site=0085b50a packet=152 admission=136; no mutation",
            static_cast<unsigned long long>(plan.source_revision), static_cast<unsigned long long>(plan.revision),
            GetCurrentProcessId(), GetCurrentThreadId(), unsigned(plan.entry));
        N::transaction_log(line);
        return;
    }
    Packet packet;
    if (!read_packet(packet) || packet.action != uint32_t(command)) {
        N::transaction_log("JR01 ROOT refused: missing/invalid fixed admission packet; no mutation");
        return;
    }
    bool ok = false;
    if (command == Command::admit)
        ok = N::arm(&packet.admission);
    else if (command == Command::stop) {
        const auto& a = packet.admission;
        // Stop must remain available after an observer fault; don't require a healthy observer.
        if (a.intent == N::Intent::apply && a.version == 1 && a.size == sizeof(N::Admission) &&
            a.source_revision == N::source_contract && a.process == GetCurrentProcessId() &&
            a.thread == GetCurrentThreadId() && a.entry == plan.entry && a.idempotency_key && a.loaded_exe_verified &&
            a.shared_owner_verified && a.rollback_prepared && a.observation_only &&
            !std::memcmp(a.exe_sha, N::exact_sha, sizeof N::exact_sha))
            ok = N::stop(a.expected_revision, a.idempotency_key);
    }
    N::transaction_log(
        ok ? "JR01 ROOT fixed request accepted (dry-run intent performs no write)"
           : "JR01 ROOT fixed request refused/failed; inspect transaction status/site before continuing");
}
}
extern "C" void __cdecl KjaConsole(const char*);
namespace kja_s1_root_console {
struct Delegate {
    const char* text;
    void operator()() const { KjaConsole(text); }
};
struct Run {
    bool operator()(Command command) const {
        if (command == Command::report)
            return kja_s1_root_route::report<N::Status>(GetCurrentProcessId(), GetCurrentThreadId(),
                                                        N::runtime.on_thread(), N::runtime.exact, console_open(),
                                                        N::status, N::read, N::transaction_log);
        run(command);
        return true;
    }
};
inline void gate_body(const char* text) {
    const auto command = safe_command(text);
    if (command == Command::none) {
        KjaConsole(text);
        return;
    }
    // The portable dispatcher is also exercised by the actual-core fixtures.
    const char* literal = command == Command::plan    ? "hair observer root plan"
                          : command == Command::admit ? "hair observer root admit"
                          : command == Command::stop  ? "hair observer root stop"
                                                      : "hair observer root report";
    const auto result = kja_s1_root_route::dispatch(literal, N::runtime.on_thread(), N::runtime.exact, console_open(),
                                                    N::runtime.busy, Delegate{text}, Run{});
    if (result == kja_s1_root_route::Result::refused)
        N::transaction_log("JR01 ROOT fixed route refused (thread/console/busy/report); no mutation");
}
}
extern "C" void __cdecl KjaS1ConsoleGateV1(const char* text) {
    __try {
        kja_s1_root_console::gate_body(text);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (kja_s1_root_console::safe_command(text) == kja_s1_root_route::Command::report)
            kja_s1_invocation::transaction_log("JR01 REPORT refused: read/log fault; no runtime mutation");
        else {
            kja_s1_invocation::runtime.fault();
            kja_s1_invocation::transaction_log("JR01 ROOT request faulted; observation off; root inspection required");
        }
    }
}
extern "C" kja_s1_invocation::RootAPI* __cdecl JR01RequiredS1OwnerRoot() {
    return &KjaS1InvocationObserverV1;
}
