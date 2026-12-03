// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "spaceopen01_host_policy_v002.h"
#include "space_options_ini_SBOPTION01_v001.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string>
#include <utility>

namespace so01::host {
struct Install {
    std::wstring executable;
    std::wstring gameData;
    std::wstring retailGameData;
    std::wstring handoffRoot;
};

struct Native {
    void* context = nullptr;
    // The owner verifies exact EXE, action/bytes, peer binaries, package, profile and a fresh per-user handoff root.
    bool (*verified)(void*, const Trip&, const Install&) = nullptr;
    // This creates a reversible game-thread lease on the original continuation.
    bool (*park)(void*, unsigned long long visit) = nullptr;
    // This releases the lease and dispatches one native continuation on the game thread.
    // Its implementation is also the save/visit owner and applies any receipt-backed XP once.
    void (*complete)(void*, unsigned long long visit, const Outcome&) = nullptr;
};

class Handle {
public:
    explicit Handle(HANDLE handle = nullptr) : value(handle) {}
    ~Handle() { if (value) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    HANDLE get() const { return value; }
    HANDLE release() { return std::exchange(value, nullptr); }
private:
    HANDLE value;
};

inline bool safePath(const std::wstring& value)
{
    return value.size() > 3 && value[1] == L':' && (value[2] == L'\\' || value[2] == L'/') &&
        value.find_first_of(L"\"+;\r\n") == std::wstring::npos && value.back() != L'\\' && value.back() != L'/';
}

inline std::wstring ascii(const char* value)
{
    std::wstring result;
    for (; *value; ++value) result.push_back(static_cast<unsigned char>(*value));
    return result;
}

inline bool validTicket(const std::string& token)
{
    return token.size() == 32 && token.find_first_not_of("0123456789abcdef") == std::string::npos;
}

class TravelProcess {
public:
    TravelProcess() = default;
    TravelProcess(const TravelProcess&) = delete;
    TravelProcess& operator=(const TravelProcess&) = delete;
    ~TravelProcess() { closeProcess(); }

    // Call from the same game thread as poll() and cancel(). A false return leaves the native action runnable.
    bool start(const Trip& trip, const Install& install, Native binding, const std::string& ticket)
    {
        const Plan candidate = plan(trip);
        if (busy() || !candidate.launch || !binding.verified || !binding.park || !binding.complete ||
            !validTicket(ticket) || !safePath(install.executable) || !safePath(install.gameData) ||
            !safePath(install.retailGameData) || !safePath(install.handoffRoot) ||
            !binding.verified(binding.context, trip, install)) return false;

        const auto home = install.handoffRoot + L"\\so_" + ascii(ticket.c_str());
        if (!CreateDirectoryW(home.c_str(), nullptr)) return false;
        std::wstring command = L"\"" + install.executable + L"\"";
        auto option = [&](const wchar_t* name, const std::wstring& value) {
            command += L" +set ";
            command += name;
            command += L" \"" + value + L"\"";
        };
        option(L"fs_basepath", install.gameData);
        option(L"fs_cdpath", install.retailGameData);
        option(L"fs_homepath", home);
        option(L"fs_game", L"sb01");
        option(L"kja_enable", L"0");
        option(L"logfile", L"2");
        option(L"r_fullscreen", L"0");
        option(L"r_mode", L"-1");
        option(L"r_customwidth", L"1600");
        option(L"r_customheight", L"900");
        command += L" +exec spaceopen_v001.cfg +exec sb12b_av_v001.cfg +exec sbint16_flight_tuning_v001.cfg";
        option(L"kja_travelenc01_rehearsal", L"0");
        option(L"kja_so_campaign", std::to_wstring(static_cast<int>(trip.campaign)));
        option(L"kja_so_origin", ascii(candidate.origin->id));
        option(L"kja_so_destination", ascii(candidate.destination->id));
        option(L"kja_so_seed", std::to_wstring(trip.seed));
        option(L"kja_so_level", std::to_wstring(trip.partyLevel));
        option(L"kja_so_roll", std::to_wstring(static_cast<int>(candidate.roll)));
        option(L"kja_so_ticket", ascii(ticket.c_str()));
        wchar_t options[2];
        sboption01::witness_value(trip.options, options);
        option(sboption01::witness_cvar_w, options);
        option(L"kja_travelenc01_boss", candidate.hunter ? L"1" : L"0");
        command += L" +unbind F8 +devmap kja_spacebattle";
        if (command.size() >= 8192 || std::count(command.begin(), command.end(), L'+') > 31) return false;

        // Own only our spawned process. Exiting KOTOR closes the job and cannot leave the peer running.
        Handle newJob(CreateJobObjectW(nullptr, nullptr));
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!newJob.get() || !SetInformationJobObject(newJob.get(), JobObjectExtendedLimitInformation,
            &limits, sizeof(limits))) return false;
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION child{};
        if (!CreateProcessW(install.executable.c_str(), command.data(), nullptr, nullptr, FALSE,
            CREATE_SUSPENDED, nullptr, install.gameData.c_str(), &startup, &child)) return false;
        Handle newProcess(child.hProcess), thread(child.hThread);
        if (!AssignProcessToJobObject(newJob.get(), newProcess.get())) {
            TerminateProcess(newProcess.get(), 1);
            return false;
        }

        // Prepare bookkeeping before parking KOTOR. Failures up to this point leave it in retail.
        pending = trip;
        accepted = candidate;
        identity = ticket;
        receipt = std::filesystem::path(home) / L"sb01" / L"spaceopen01.result";
        if (!binding.park(binding.context, trip.visit)) return false;
        native = binding;
        process = newProcess.release();
        job = newJob.release();
        deadline = GetTickCount64() + 15ull * 60 * 1000;
        if (ResumeThread(thread.get()) == DWORD(-1)) {
            // The parked continuation is ours now. Release it through the same single dispatcher.
            cancel();
        }
        return true;
    }

    bool busy() const { return process != nullptr; }

    void poll()
    {
        if (!busy()) return;
        const DWORD status = WaitForSingleObject(process, 0);
        if (status == WAIT_TIMEOUT && GetTickCount64() < deadline) return;
        Outcome outcome = resolve(pending, accepted, Result::aborted, 0);
        DWORD exitCode = 1;
        if (status == WAIT_OBJECT_0 && GetExitCodeProcess(process, &exitCode) && exitCode == 0)
            outcome = readReceipt();
        dispatch(outcome);
    }

    void cancel()
    {
        if (busy()) dispatch(resolve(pending, accepted, Result::aborted, 0));
    }

private:
    Outcome readReceipt() const
    {
        const Outcome fallback = resolve(pending, accepted, Result::aborted, 0);
        std::ifstream in(receipt, std::ios::binary);
        if (!in) return fallback;
        std::array<char, 160> bytes{};
        in.read(bytes.data(), bytes.size());
        const auto count = in.gcount();
        if (!in.eof() || count < 1 || count >= static_cast<std::streamsize>(bytes.size()))
            return fallback;
        const auto size = static_cast<std::size_t>(count);
        if (bytes[size - 1] != '\n')
            return fallback;
        const std::string raw(bytes.data(), size);
        std::istringstream payload(raw);
        std::string version, ticket, origin, destination, hunter, status, score, trailing;
        if (!(payload >> version >> ticket >> origin >> destination >> hunter >> status >> score) || payload >> trailing ||
            version != "SO01/2" || hunter != (accepted.hunter ? "1" : "0") ||
            ticket != identity || origin != accepted.origin->id ||
            destination != accepted.destination->id)
            return fallback;
        int credited = 0;
        const auto parsed = std::from_chars(score.data(), score.data() + score.size(), credited);
        if (parsed.ec != std::errc{} || parsed.ptr != score.data() + score.size() ||
            credited < 0 || credited > accepted.contact.count ||
            raw != "SO01/2 " + ticket + " " + origin + " " + destination + " " + hunter + " " + status + " " +
                std::to_string(credited) + "\n")
            return fallback;
        for (const auto result : {Result::arrived, Result::escaped, Result::destroyed, Result::aborted})
            if (status == resultName(result)) return resolve(pending, accepted, result, credited);
        return fallback;
    }

    void dispatch(const Outcome& outcome)
    {
        const auto binding = native;
        const auto visit = pending.visit;
        closeProcess();
        pending = {};
        native = {};
        binding.complete(binding.context, visit, outcome);
    }

    void closeProcess()
    {
        if (job) CloseHandle(std::exchange(job, nullptr));
        if (process) CloseHandle(std::exchange(process, nullptr));
    }

    HANDLE process = nullptr, job = nullptr;
    ULONGLONG deadline = 0;
    Native native{};
    Trip pending{};
    Plan accepted{};
    std::string identity;
    std::filesystem::path receipt;
};
} // namespace so01::host
