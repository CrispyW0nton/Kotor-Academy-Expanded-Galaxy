// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "sblive01_story_peer_v001.h"
#include "travel_terminal_v001.h"
#include "sblive02_native_observation_v002.h"
#include "taris_result_v001.h"
#include "../base/protocol/kja_sha256_MODRT01_v001.h"
#include <cstdio>
#include "space_window251.h"
#include "space_loading251.h"
#include "space_launch251.h"
#include <optional>
#include "FLIGHTHOST306_PINS.h"

namespace kja::space_return {
namespace fs = std::filesystem;
namespace camp = sbcampaign01;
using so01::host::Handle;

struct StoryScene {
    const char* id;
    const char* from;
    const char* to;
    const char* alternateTo;
    const char* victory;
    int credits;
};

inline StoryScene scene(camp::Story story, unsigned level)
{
    switch (story) {
    case camp::Story::dxun: return {"k2.dxun_first_arrival.v1", "003ebo", "421dxn", "", "", 6};
    case camp::Story::tarisEscape: return {"k1.taris_escape.v1", "stunt_07", "ebo_m12aa", "", "jumped_taris_blockade", kja::taris_return181::requiredKills};
    case camp::Story::leviathan: return {"k1.leviathan_escape.v1", "m40ad", "ebo_m40ad", "", "fighter_screen_cleared", 6};
    case camp::Story::hkSimulation: return {"k1.hk47_simulation.v1", "ebo_m12aa", "ebo_m12aa", "", "fighter_screen_cleared", 6};
    case camp::Story::lehon: return {"k1.unknown_world_arrival.v1", "stunt_34", "stunt_35", "", "fighter_screen_cleared", 6};
    case camp::Story::peragus: return {"k2.peragus_chase.v1", "003ebo", "003ebo", "", "escaped_peragus_field", 0};
    case camp::Story::telosRavager: return {"k2.telos_ravager.v1", "222tel", "851nih", "", "escorted_shuttle_to_ravager", 0};
    }
    return {};
}

struct Product {
    fs::path executable, stage, pack;
    std::string executableSha, stageSha, localSha, packSha, sceneSha, manifestSha;
};

struct Offer {
    Product product;
    fs::path visit;
    camp::Key key{};
    camp::Story story{};
    std::string ticket, destination, nativeProofSha;
    std::string tripId;
    unsigned level{}, width{}, height{};
#ifdef KJA_SPACERETURN148_FIXTURE
    std::wstring fixture;
#endif
};

// Owned by the existing native producer. It witnesses the currently loaded
// build, installed manifest, save lineage and exact continuation independently.
struct HostPort {
    void* context{};
    bool (*qualified)(void*, const Offer&, const camp::Evidence&){};
    bool (*releaseInput)(void*){};
    HWND (*window)(void*){};
    bool (*releasedControls)(void*){};
    void (*restoreInput)(void*){};
    bool (*qualifiedTravel)(void*, const Offer&, const so01::host::Trip&, const so01::host::Plan&){};
    void (*restoreSnapshot)(void*, bool active){};
};

#include "space_focus218_v001.inl"

inline bool hexPin(std::string_view value, size_t digits = 64)
{
    return sblive01::lowerHex(value, digits) && value.find_first_not_of('0') != value.npos;
}

inline bool safePath(const fs::path& path)
{
    const auto value = path.wstring();
    return so01::host::safePath(value) && value.find(L'\0') == value.npos &&
        value.find_first_of(L":*?<>|", 2) == value.npos &&
        path == path.lexically_normal();
}

inline bool directory(const fs::path& path)
{
    const auto bits = GetFileAttributesW(path.c_str());
    return bits != INVALID_FILE_ATTRIBUTES && (bits & FILE_ATTRIBUTE_DIRECTORY) &&
        !(bits & FILE_ATTRIBUTE_REPARSE_POINT);
}

inline bool noReparseParents(fs::path path)
{
    for (; path.has_relative_path(); path = path.parent_path())
        if (!directory(path)) return false;
    return true;
}

inline bool absent(const fs::path& path)
{
    return GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES &&
        GetLastError() == ERROR_FILE_NOT_FOUND;
}

inline HANDLE readFile(const fs::path& path)
{
    const auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) return nullptr;
    BY_HANDLE_FILE_INFORMATION info{};
    if (GetFileInformationByHandle(file, &info) && info.nNumberOfLinks == 1 &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return file;
    CloseHandle(file);
    return nullptr;
}

inline std::string smallFile(const fs::path& path)
{
    Handle file(readFile(path));
    LARGE_INTEGER size{};
    if (!file.get() || !GetFileSizeEx(file.get(), &size) || size.QuadPart < 1 || size.QuadPart > 4096)
        return {};
    std::string bytes(static_cast<size_t>(size.QuadPart), '\0');
    DWORD read{};
    return ReadFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr) &&
        read == bytes.size() ? bytes : std::string{};
}

inline bool writeNew(const fs::path& path, std::string_view bytes)
{
    const auto raw = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                 FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (raw == INVALID_HANDLE_VALUE) return false;
    Handle file(raw);
    DWORD written{};
    return WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
        written == bytes.size() && FlushFileBuffers(file.get());
}

inline std::string digest(std::string_view bytes)
{
    kja_sha256::Ctx hash;
    hash.update(bytes.data(), bytes.size());
    unsigned char raw[32];
    hash.final(raw);
    char hex[65];
    kja_sha256::hex(raw, hex);
    return hex;
}

// Prepare package bytes before the callback waits for game-thread ownership.
// Deny replacement of these files until the child has drained.
class VerifiedProduct {
public:
    static std::unique_ptr<VerifiedProduct> open(Product product)
    {
        auto result = std::unique_ptr<VerifiedProduct>(new VerifiedProduct(std::move(product)));
        const auto& p = result->product;
        if (!safePath(p.executable) || !safePath(p.stage) || !noReparseParents(p.stage) ||
            !hexPin(p.manifestSha) || p.executable.extension() != L".exe" ||
            !result->lock(p.executable, p.executableSha) ||
            !result->lock(p.stage / L"manifest.json", p.stageSha) ||
            !result->lock(p.stage / L"LOCAL_INPUTS_v001.json", p.localSha) ||
            (!p.pack.empty() && (!safePath(p.pack) || !hexPin(p.sceneSha) ||
                                  !result->lock(p.pack, p.packSha)))) return {};
        return result;
    }

    const Product product;

private:
    explicit VerifiedProduct(Product p) : product(std::move(p)) {}
    bool lock(const fs::path& path, std::string_view pin)
    {
        if (!noReparseParents(path.parent_path()) || !hexPin(pin)) return false;
        auto file = std::make_unique<Handle>(readFile(path));
        if (!file->get() || !sblive01::lockedHash(file->get(), pin)) return false;
        locks.push_back(std::move(file));
        return true;
    }
    std::vector<std::unique_ptr<Handle>> locks;
};

inline fs::path campaignVisitRoot(const fs::path& game)
{
    const auto patches = game / L"patches";
    if (!safePath(patches) || !noReparseParents(patches) || !directory(patches)) return {};
    const auto visits = patches / L"kja_space_visits_v001";
    if (!CreateDirectoryW(visits.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return {};
    return noReparseParents(visits) && directory(visits) ? visits : fs::path{};
}

struct PackPin {
    fs::path target;
    std::string sha, sceneSha;
};

// The load owner supplies the already verified ordinary launch nonce. The
// producer must still authenticate native admission and the retained action.
inline std::unique_ptr<VerifiedProduct> openPublishedProduct(const fs::path& hostRoot,
    const std::string& sessionNonce, const PackPin* selected = nullptr)
{
    if (!safePath(hostRoot) || !hexPin(sessionNonce, 32)) return {};
    const auto patches = hostRoot / L"patches";
    if (!noReparseParents(patches)) return {};
    const auto data = smallFile(patches / L"kja_space_runtime_v001");
    const auto missing = []() {
        static volatile LONG reported{};
        if (sblive02::reporter && !InterlockedExchange(&reported,1))
            sblive02::reporter("SPACEHOST358 no published Rust runtime; using campaign script");
    };
    if (data.empty()) { missing(); return {}; }
    const auto first = data.find('\n');
    if (first == data.npos || data.find('\n', first + 1) != data.size() - 1) return {};
    Product product;
    std::istringstream words(data.substr(0, first));
    std::string magic, nonce, extra;
    if (!(words >> magic >> nonce >> product.manifestSha >> product.executableSha >>
          product.stageSha >> product.localSha) || words >> extra ||
        magic != "SPACEINST1" || nonce != sessionNonce ||
        product.executableSha != flight_pins306::exe || product.manifestSha != flight_pins306::setup ||
        product.stageSha != flight_pins306::stage || product.localSha != flight_pins306::local) return {};
    const auto root = data.substr(first + 1, data.size() - first - 2);
    if (root.empty()) return {};
    const auto size = static_cast<int>(root.size());
    const auto wideSize = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, root.data(), size, nullptr, 0);
    if (wideSize <= 0) return {};
    std::wstring wide(wideSize, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, root.data(), size, wide.data(), wideSize)) return {};
    const fs::path installed(wide);
    if (!safePath(installed) || installed.filename() != L"space" ||
        installed.parent_path().filename() != L"runtime" ||
        installed.parent_path().parent_path().filename() != L".kja") return {};
    product.executable = installed / L"kja_dxun_flight.exe";
    if (absent(product.executable)) { missing(); return {}; }
    product.stage = installed / L"content/dxun";
    if (selected) {
        const auto& rel = selected->target;
        if (rel.empty() || rel.has_root_path() || rel.extension() != L".zip" ||
            rel != rel.lexically_normal() || rel.begin() == rel.end() || *rel.begin() != L"content")
            return {};
        const auto parent = rel.parent_path();
        if (parent != fs::path(L"content/packs/story") && parent != fs::path(L"content/packs/travel") &&
            parent != fs::path(L"content/packs/authored")) return {};
        product.pack = installed / rel;
        product.packSha = selected->sha;
        product.sceneSha = selected->sceneSha;
    }
    return VerifiedProduct::open(std::move(product));
}

inline std::wstring quote(const fs::path& arg)
{
    // This function takes validated path arguments with no quotes or terminal
    // slash. All remaining arguments are fixed words, numeric or lowercase hex.
    return L"\"" + arg.wstring() + L"\"";
}

inline bool drained(HANDLE job)
{
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION status{};
    return QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &status,
                                      sizeof(status), nullptr) && !status.ActiveProcesses;
}

inline StoryScene travelScene(const so01::host::Trip& trip, const so01::host::Plan& plan)
{
    if (!plan.eligible || !plan.launch || !plan.origin || !plan.destination)
        return {};
    const auto faction = plan.contact.faction;
    const auto* from = plan.origin->id;
    const auto* to = plan.destination->id;
    if (trip.campaign == so01::Campaign::k1 && faction == so01::Faction::sith)
        return plan.hunter ? StoryScene{"k1.travel_pursuer.v1", from, to, "", "capital_objective_completed", 0}
                           : StoryScene{"k1.travel_sith.v1", from, to, "", "fighter_screen_cleared", plan.contact.count};
    if (trip.campaign != so01::Campaign::k2) return {};
    if (faction == so01::Faction::exchange)
        return {plan.hunter ? "k2.travel_krail.v1" : "k2.travel_exchange.v1", from, to, "",
                "fighter_screen_cleared", plan.contact.count};
    if (faction == so01::Faction::pirates)
        return {plan.hunter ? "k2.travel_vexa.v1" : "k2.travel_hunters.v1", from, to, "",
                "fighter_screen_cleared", plan.contact.count};
    return {};
}

class Peer {
public:
    explicit Peer(HostPort port, bool requireRust = false)
        : host(port), thread(GetCurrentThreadId()), requireRust(requireRust) {}
    bool strict() const { return requireRust; }

    // SBSEAM03's held K1 call owns the admission and the stock queue. Reuse
    // this peer's locked product, private request, process and result reader.
    bool beginHeldTaris(Offer next, std::unique_ptr<VerifiedProduct> product, sboption01::Options options)
    {
        if (!requireRust || (next.story != camp::Story::tarisEscape && next.story != camp::Story::lehon &&
            next.story != camp::Story::leviathan && next.story != camp::Story::hkSimulation) || !next.tripId.empty() ||
            !options.kja_space_battles_enabled()) { if (sblive02::reporter) sblive02::reporter("LAUNCH355 refused rust=%d story=%d option=%d",int(requireRust),int(next.story),int(options.kja_space_battles_enabled())); return false; }
        const bool armed355 = arm(std::move(next), std::move(product));
        const bool can355 = armed355 && canPrepare(offer.key, offer.ticket);
        const bool reserved355 = can355 && reserve();
        const bool launched355 = reserved355 && launch();
        if (sblive02::reporter) sblive02::reporter("LAUNCH355 arm=%d can=%d reserve=%d launch=%d",int(armed355),int(can355),int(reserved355),int(launched355));
        return launched355;
    }

    camp::Receipt pollHeldTaris() { return poll(); }
    void serviceHost() const { serviceHostWindow(ownedWindow(host)); }

    void beginAsyncReturn() { stop(); }

    std::optional<bool> pollAsyncReturn()
    {
        if (!closeDrainedJob()) return std::nullopt;
        if (!held) return true;
        if (!retainedWindow || ownedWindow(host) != retainedWindow || !releaseHostSnapshot(host)) return false;
        held = false;
        return true;
    }

    bool returnSynchronous()
    {
        beginAsyncReturn();
        const auto returning = GetTickCount64();
        for (;;) {
            if (auto result = pollAsyncReturn()) return *result;
            if (GetTickCount64() - returning >= 15000) return false;
            serviceHost();
            Sleep(25);
        }
    }
    Peer(const Peer&) = delete;
    Peer& operator=(const Peer&) = delete;
    ~Peer() {
        stop();
        if (job) CloseHandle(job);
        if (held && host.restoreSnapshot) host.restoreSnapshot(host.context,false);
    }

    bool arm(Offer next, std::unique_ptr<VerifiedProduct> product)
    {
        if (thread != GetCurrentThreadId() || prepared || process || job || held ||
            (spentKey.visit && spentKey == next.key) || !product ||
            !safePath(next.visit) || !noReparseParents(next.visit) ||
            !next.key.checkpoint || !next.key.visit || !hexPin(next.ticket, 32) ||
            next.level < 1 || next.level > 50 || next.width < 640 || next.width > 3840 ||
            next.height < 360 || next.height > 2160) return false;
#ifndef KJA_SPACERETURN148_FIXTURE
        if (!hexPin(next.nativeProofSha)) return false;
#endif
        if (next.tripId.empty()) {
            const auto contract = scene(next.story, next.level);
            if (!contract.id || next.destination.empty() ||
                (next.destination != contract.to && next.destination != contract.alternateTo) ||
                (next.story == camp::Story::dxun) != product->product.pack.empty()) return false;
        } else if (product->product.pack.empty() || !hexPin(next.tripId, 32)) {
            return false;
        }
        next.product = product->product;
        travel = {};
        seed = 0;
        offer = std::move(next);
        mount = std::move(product);
        return true;
    }

    camp::FlightPeer binding()
    {
        return {this,
            [](void* self, const camp::Evidence& e, camp::Story s, const camp::Key& k,
               const std::string& t, sboption01::Options o) {
                return static_cast<Peer*>(self)->prepare(e, s, k, t, o);
            },
            [](void* self) { return static_cast<Peer*>(self)->launch(); },
            [](void* self) { return static_cast<Peer*>(self)->poll(); },
            [](void* self) { static_cast<Peer*>(self)->stop(); },
            [](void* self) { return static_cast<Peer*>(self)->returned(); }, requireRust
        };
    }

    std::string ticket(const camp::Key& key) const
    {
        return thread == GetCurrentThreadId() && mount && offer.key == key ? offer.ticket : std::string{};
    }

    travelenc01::Session::Flight travelBinding()
    {
        return {this,
            [](void* p, const so01::host::Trip& trip, const so01::host::Plan& plan,
               const camp::Key& key, const std::string& token) {
                return static_cast<Peer*>(p)->prepareTravel(trip, plan, key, token);
            },
            [](void* p) { return static_cast<Peer*>(p)->launch(); },
            [](void* p, so01::Result& outcome, int& credits) {
                auto& peer = *static_cast<Peer*>(p);
                const auto receipt = peer.poll();
                using R = camp::Result;
                if (receipt.result == R::pending) return false;
                outcome = travelOutcome(receipt.result);
                const bool capitalClear = outcome == so01::Result::arrived && peer.travel.victory &&
                    std::string_view(peer.travel.victory) == "capital_objective_completed";
                credits = capitalClear ? 1 : receipt.credited;
                return true;
            },
            [](void* p) { static_cast<Peer*>(p)->stop(); },
            [](void* p) { return static_cast<Peer*>(p)->returned(); }, requireRust};
    }

private:
    bool prepare(const camp::Evidence& evidence, camp::Story story, const camp::Key& key,
                 const std::string& ticket, sboption01::Options options)
    {
        if (!offer.tripId.empty() || story != offer.story || !options.kja_space_battles_enabled() ||
            !canPrepare(key, ticket) || !host.qualified ||
            !host.qualified(host.context, offer, evidence)) return false;
        return reserve();
    }

    bool prepareTravel(const so01::host::Trip& trip, const so01::host::Plan& plan,
                       const camp::Key& key, const std::string& ticket)
    {
        const auto profile = travelScene(trip, plan);
        if (offer.tripId.empty() || !profile.id || offer.level != static_cast<unsigned>(trip.partyLevel) ||
            offer.destination != profile.to || !canPrepare(key, ticket) || !host.qualifiedTravel ||
            !host.qualifiedTravel(host.context, offer, trip, plan)) return false;
        travel = profile;
        seed = trip.seed;
        return reserve();
    }

    bool canPrepare(const camp::Key& key, const std::string& ticket) const
    {
        return thread == GetCurrentThreadId() && mount && !prepared && !process && !job && !held &&
            offer.key == key && offer.ticket == ticket &&
            host.releaseInput && host.window && host.releasedControls && host.restoreInput;
    }

    bool reserve()
    {
        for (const auto* leaf : {L"host_ready_v001.txt", L"rust_space_request_v001.json",
             L"space_request_v001.json", L"rust_space_claim_v001", L"cancel_v001.flag",
             L"terminal_v001.wire", L"qa_terminal_v001.wire", L"terminal_v001.json",
             L"qa_terminal_v001.json", L"space_result_v001.json", L"qa_space_result_v001.json"})
            if (!absent(offer.visit / leaf)) return false;
        const auto random = sblive01::ticket();
        if (!hexPin(random, 32)) return false;
        nonce = random.substr(0, 12);
        for (const size_t i : {0u, 6u}) nonce[i] = "4567"[static_cast<unsigned>(nonce[i]) % 4];
        prepared = true;
        return true;
    }

    bool dxun() const { return !travel.id && offer.story == camp::Story::dxun; }
    StoryScene contract() const { return travel.id ? travel : scene(offer.story, offer.level); }
    const char* route() const
    {
#ifdef KJA_SPACERETURN148_FIXTURE
        return "copied_save_qa";
#else
        return "release";
#endif
    }

    std::string edge() const
    {
        char text[33]{};
        std::snprintf(text, sizeof(text), "%016llx%016llx", offer.key.checkpoint, offer.key.visit);
        return text;
    }

    std::string request() const
    {
        const auto sc = contract();
        auto json = std::string("{\"schema\":\"kja.rust_space.") +
            (dxun() ? "request.v1" : "campaign_request.v1") + "\",\"route\":\"" + route() +
            "\",\"transition\":\"" + edge() + "\",\"host_ticket\":\"" + offer.ticket +
            "\",\"nonce\":\"" + nonce + "\",\"mission\":\"" + (dxun() ? "dxbg_ass" : sc.id) +
            "\",\"from\":\"" + sc.from + "\",\"to\":\"" + offer.destination +
            "\",\"host_pid\":" + std::to_string(GetCurrentProcessId());
        if (embedding.window()) json += ",\"parent_hwnd\":" +
            std::to_string(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(embedding.window())));
        if (!dxun())
            json += ",\"host\":\"" + std::string(sc.id, 2) + "\",\"scene_sha256\":\"" +
                offer.product.sceneSha + "\",\"pack_sha256\":\"" + offer.product.packSha +
                "\",\"player_level\":" + std::to_string(offer.level);
        if (travel.id)
            json += ",\"trip_id\":\"" + offer.tripId + "\",\"seed\":" + std::to_string(seed);
        return json + "}\n";
    }

    std::string ready(std::string_view json) const
    {
        if (!dxun()) return "SPR1 " + digest(json) + "\n";
        const auto& p = offer.product;
        const bool qa = std::string_view(route()) == "copied_save_qa";
        return std::string("DXR1 ") + (qa ? "qa " : "release ") + edge() + " " + offer.ticket +
            " " + nonce + " " + p.manifestSha + " " + p.executableSha + " " + p.stageSha + " " +
            p.localSha + " " + (qa ? "-" : offer.nativeProofSha) + "\n";
    }

    bool launch()
    {
        const auto options = sboption01::current();
        if (!options.kja_space_battles_enabled() ||
            (!offer.tripId.empty() && !options.kja_space_encounters_enabled())) return false;
        if (!prepared || spentKey == offer.key) { if (sblive02::reporter) sblive02::reporter("LAUNCH355 prepared=%d spent=%d",int(prepared),int(spentKey == offer.key)); return false; }
        spentKey = offer.key;
        retainedWindow = ownedWindow(host);
        if (sblive02::reporter) sblive02::reporter("LAUNCH355 window=%p raw=%p thread_window=%lu thread=%lu",static_cast<void*>(retainedWindow),static_cast<void*>(host.window(host.context)),
            retainedWindow ? GetWindowThreadProcessId(retainedWindow,nullptr) : 0ul,GetCurrentThreadId());
#ifdef KJA_SPACERETURN148_FIXTURE
        if (offer.fixture.empty())
#endif
        if (!embedding.open(retainedWindow, offer.ticket)) { if (sblive02::reporter) sblive02::reporter("LAUNCH355 embedding refused error=%lu",GetLastError()); return false; }
        const auto json = request();
        const auto requestPath = offer.visit / (dxun() ? L"rust_space_request_v001.json" : L"space_request_v001.json");
        const auto& p = offer.product;
        auto command = quote(p.executable) + L" preview --stage " + quote(p.stage) +
            L" --mission " + so01::host::ascii(contract().id) +
            L" --host-request " + quote(requestPath) + L" --width " + std::to_wstring(offer.width) +
            L" --height " + std::to_wstring(offer.height);
        if (!dxun()) command += L" --pack " + quote(p.pack) + L" --pack-sha256 " +
            so01::host::ascii(p.packSha.c_str());
#ifdef KJA_SPACERETURN148_FIXTURE
        if (!offer.fixture.empty()) command += L" --host-fixture " + offer.fixture;
#endif
        if (command.size() >= 32767) return false;
        held = host.releaseInput(host.context);
        if (!held) { if (sblive02::reporter) sblive02::reporter("LAUNCH355 input release refused (window not in front)"); return false; }
        if (embedding.window()) {
            if (!embedding.armInput()) { if (sblive02::reporter) sblive02::reporter("LAUNCH355 raw input refused error=%lu",GetLastError()); return false; }
            space_window251::beginLoading(embedding.window(), p.executable.parent_path() / L"content/space_load_v001", contract().id);
        }
        try {
            auto state = std::make_shared<space_window251::PendingLaunch>();
            ::kja::flight_win306::startWorker([state, requestPath, json, readyPath = offer.visit / L"host_ready_v001.txt",
                         seal = ready(json), executable = p.executable, command = std::move(command)]() mutable {
                try {
                    if (!state->cancelled.load(std::memory_order_acquire) &&
                        writeNew(requestPath, json) && writeNew(readyPath, seal))
                        spawn(*state, executable, command);
                } catch (...) {}
                state->done.store(true, std::memory_order_release);
            });
            launching = std::move(state);
        } catch (...) {
            if (sblive02::reporter) sblive02::reporter("LAUNCH355 worker refused");
            return false;
        }
        return true;
    }

    static void spawn(space_window251::PendingLaunch& state, const fs::path& executable, std::wstring& command)
    {
        Handle group(CreateJobObjectW(nullptr, nullptr));
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!group.get() || !SetInformationJobObject(group.get(), JobObjectExtendedLimitInformation,
                                                      &limits, sizeof(limits))) return;
        STARTUPINFOW start{};
        start.cb = sizeof(start);
        PROCESS_INFORMATION child{};
        if (state.cancelled.load(std::memory_order_acquire) ||
            !CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
                            CREATE_SUSPENDED | DETACHED_PROCESS, nullptr, executable.parent_path().c_str(),
                            &start, &child)) return;
        Handle proc(child.hProcess), mainThread(child.hThread);
        if (!AssignProcessToJobObject(group.get(), proc.get())) {
            TerminateProcess(proc.get(), 2);
            WaitForSingleObject(proc.get(), INFINITE); // Worker owns the unassigned suspended child.
            return;
        }
        // Always let the game thread collect the assigned job, including on cancel.
        state.job = group.release();
        state.process = proc.release();
        state.thread = mainThread.release();
        state.pid = child.dwProcessId;
    }

    bool collectLaunch()
    {
        if (!launching) return true;
        if (!launching->done.load(std::memory_order_acquire)) return false;
        job = std::exchange(launching->job, nullptr);
        process = std::exchange(launching->process, nullptr);
        childPid = launching->pid;
        const Handle mainThread(std::exchange(launching->thread, nullptr));
        const bool cancelled = launching->cancelled.load(std::memory_order_acquire);
        launching.reset();
        if (job && (cancelled || !mainThread.get() || ResumeThread(mainThread.get()) != 1))
            TerminateJobObject(job, 2);
        return true;
    }

    std::string campaignResult(const char* outcome, const char* reason, int credits) const
    {
        const auto sc = contract();
        const auto& p = offer.product;
        // SPACEPORT144 emits compact JSON ordered by serde_json's default map.
        // Match the whole result to reject duplicates and every foreign field.
        return "{\"credited\":" + std::to_string(credits) + ",\"from\":\"" + sc.from +
            "\",\"host\":\"" + std::string(sc.id, 2) + "\",\"host_pid\":" + std::to_string(GetCurrentProcessId()) +
            ",\"host_ticket\":\"" + offer.ticket + "\",\"mission\":\"" + sc.id + "\",\"nonce\":\"" + nonce +
            "\",\"outcome\":\"" + outcome + "\",\"pack_sha256\":\"" + p.packSha + "\",\"player_level\":" +
            std::to_string(offer.level) + ",\"reason\":\"" + reason + "\",\"route\":\"" + route() +
            "\",\"scene_sha256\":\"" + p.sceneSha + "\",\"schema\":\"kja.rust_space.campaign_result.v1\",\"seed\":" +
            (travel.id ? std::to_string(seed) : "null") + ",\"to\":\"" + offer.destination +
            "\",\"transition\":\"" + edge() + "\",\"trip_id\":" +
            (travel.id ? "\"" + offer.tripId + "\"" : "null") + "}";
    }

    camp::Receipt poll()
    {
        using R = camp::Result;
        camp::Receipt result{offer.key, offer.story, R::pending, -1};
        if (!collectLaunch()) {
            if (embedding.window() && !embedding.starting(ownedWindow(host))) result.result = R::failed;
            return result;
        }
        const auto wait = WaitForSingleObject(process, 0);
        if (space_window251::loadingFrom) space_window251::loadingProcess = process; // LOADBAR355
        if (wait == WAIT_TIMEOUT && embedding.window()) {
            const auto window = ownedWindow(host);
            const auto state = embedding.poll(window, childPid, window == GetForegroundWindow());
            if (state == space_window251::Pulse::live) { space_window251::loadingDone(); space_window251::endLoading(embedding.window()); }
            if (state != space_window251::Pulse::failed) return result;
            space_window251::endLoading(embedding.window());
            const auto* written = dxun() ? L"terminal_v001.wire" : L"space_result_v001.json";
            if (!absent(offer.visit / written)) {       // RESULT355: the result is there, the program is on its way out
                if (!closing355) closing355 = GetTickCount64();
                if (GetTickCount64() - closing355 < 20000) return result;
            }
            if (sblive02::reporter) sblive02::reporter("RESULT355 flight window lost, result written=%d",int(!absent(offer.visit / written)));
            result.result = R::failed;
            return result;
        }
        if (wait == WAIT_TIMEOUT || (wait == WAIT_OBJECT_0 && !drained(job))) return result;
        result.result = R::failed;
        DWORD code{};
        if ((embedding.window() && !embedding.presented()) ||
            wait != WAIT_OBJECT_0 || !GetExitCodeProcess(process, &code) || code != 0 ||
            !absent(offer.visit / L"cancel_v001.flag") ||
            smallFile(offer.visit / L"rust_space_claim_v001") != std::to_string(childPid) + "\n") return result;
        const bool qa = std::string_view(route()) == "copied_save_qa";
        const auto* leaf = dxun() ? (qa ? L"qa_terminal_v001.wire" : L"terminal_v001.wire") :
            (qa ? L"qa_space_result_v001.json" : L"space_result_v001.json");
        const auto terminal = smallFile(offer.visit / leaf);
        const auto sc = contract();
        const auto win = dxun() ? std::string(qa ? "DXQ1 " : "DXB1 ") + edge() + " " + offer.ticket +
            " " + nonce + " dxbg_ass victory 6\n" : campaignResult("victory", sc.victory, sc.credits);
        if (sblive02::reporter) sblive02::reporter("RESULT355 flight ended code=%lu bytes=%u expected=%u same=%d",code,unsigned(terminal.size()),
            unsigned(win.size()),int(terminal == win));
        const bool accepted = offer.story == camp::Story::tarisEscape && !travel.id
            ? kja::taris_return181::win(terminal, win) : terminal == win;
        if (accepted) {
            result.result = R::victory;
            result.credited = sc.credits;
        } else if (travel.id && !terminal.empty()) {
            readPartialTravel(terminal, sc.credits, [this](const char* outcome, const char* reason, int n) {
                return campaignResult(outcome, reason, n);
            }, result);
        }
        return result;
    }

    ULONGLONG closing355 = 0;
    void stop()
    {
        if (launching) {
            launching->cancelled.store(true, std::memory_order_release);
            // Drain the worker and its possibly suspended child before input handback.
        }
        if (embedding.window()) space_window251::endLoading(embedding.window());
        if (job && !drained(job)) TerminateJobObject(job, 2);
        space_window251::loadingProcess = nullptr;
        space_window251::loadingFrom = 0;
        if (process) CloseHandle(std::exchange(process, nullptr));
        if (prepared) spentKey = offer.key;
        prepared = false;
        if (!job && !launching) { embedding.close(); mount.reset(); }
    }

    bool closeDrainedJob()
    {
        if (!collectLaunch()) return false;
        if (job) {
            if (!drained(job)) return false;
            CloseHandle(std::exchange(job, nullptr));
            mount.reset();
        }
        if (process) CloseHandle(std::exchange(process, nullptr));
        embedding.close();
        mount.reset();
        return true;
    }

    bool returned()
    {
        if (!closeDrainedJob()) return false;
        if (!held) return true;
        DWORD pid{};
        const auto window = host.window(host.context);
        if (window != retainedWindow || !window || !GetWindowThreadProcessId(window, &pid) || pid != GetCurrentProcessId() ||
            window != GetForegroundWindow() || !host.releasedControls(host.context)) return false;
        host.restoreInput(host.context);
        held = false;
        return true;
    }

    HWND retainedWindow{};
    space_window251::Session embedding;
    std::shared_ptr<space_window251::PendingLaunch> launching;
    HostPort host;
    DWORD thread;
    const bool requireRust;
    Offer offer;
    std::unique_ptr<VerifiedProduct> mount;
    camp::Key spentKey{};
    std::string nonce;
    StoryScene travel{};
    unsigned seed{};
    HANDLE job{}, process{};
    DWORD childPid{};
    bool prepared{}, held{};
};
}

#include "space_hold355.h"
