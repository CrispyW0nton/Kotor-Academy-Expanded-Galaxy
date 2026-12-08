//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "sbseam03_native_v001.h"
#include "space_return_v001.h"
#include "telos_return203_pins.h"

namespace kja::telos_return203 {

namespace native = sbseam03::native;
namespace flight = kja::space_return;
using native::Address;
inline constexpr char moduleSha[] = "020277c7c6d766d69f32dfcebedc0459639847ce23fa94c687a998a125ebd20f";
inline constexpr char ravagerSha[] = "8dc9cde5262ca74513bf50b4b358ef318192115e13f9a8c6f725aad323cbf3d2";
inline constexpr char movieSha[] = "bbf8888809dffe377f52ea58dee36b61692b292ba68fc659f63eb3af6bfc942d";
inline constexpr char scriptSha[] = "4ff8ee93e55c5b41efb4261d7f89c76e169a920ed2ff6889a99cbe159329898c";

bool readPlayIdentity(flight::fs::path& root, std::string& nonce);
inline flight::HostPort host;
inline flight::fs::path game;
inline std::string launchNonce;
inline std::uint64_t transitionSerial = 0;

inline Address currentModule(Address& app, Address& server) {
    Address wrapper{};
    if (!native::read(0x00a1b4a4, app) || !app || !native::read(app + 8, wrapper) || !wrapper ||
        !native::read(wrapper + 4, server) || !server)
        return {};
    using Getter = Address(__thiscall*)(Address);
    return reinterpret_cast<Getter>(0x0052f4c0)(server);
}

inline bool lockFile(const flight::fs::path& path, const char* sha) {
    if (!flight::noReparseParents(path.parent_path())) return false;
    flight::Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    return file.get() && file.get() != INVALID_HANDLE_VALUE && GetFileInformationByHandle(file.get(), &info) &&
           !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
           sblive01::lockedHash(file.get(), sha);
}

inline bool providers(const flight::fs::path& game) {
    const auto override = game / L"Override";
    return flight::noReparseParents(override) && flight::absent(override / L"a_to851.ncs") &&
           flight::absent(override / L"carth.dlg") && flight::absent(override / L"222mand.dlg") &&
           flight::absent(override / L"a_playmovie.ncs") && flight::absent(override / L"kja_tel210_step.ncs") &&
           lockFile(game / L"modules/222tel.mod", moduleSha) && lockFile(game / L"modules/851nih.mod", ravagerSha) &&
           lockFile(game / L"movies/MalMov04.bik", movieSha);
}

inline bool providers() {
    return providers(game);
}

inline std::unique_ptr<flight::VerifiedProduct>
openFlight(const flight::PackPin& selected, const flight::fs::path& game = kja::telos_return203::game,
           const std::string& launchNonce = kja::telos_return203::launchNonce) {
    auto product = flight::openPublishedProduct(game, launchNonce, &selected);
    if (!product) return {};
    const auto& identity = product->product;
    if (identity.executableSha != exeSha || identity.manifestSha != setupSha || identity.stageSha != stageSha ||
        identity.localSha != localSha)
        return {};
    return product;
}

[[noreturn]] inline void abandon(const char* reason) {
    sblive02::reporter("TELOSRETURN203 abort reason=%s resumed_stock=0", reason);
    ExitProcess(0);
}

inline bool attempt(std::unique_ptr<flight::VerifiedProduct> mounted, const flight::fs::path& visits,
                    const flight::camp::Key& key, sboption01::Options options, flight::camp::Story story,
                    const char* destination, const char* proofSha) {
    flight::Offer offer;
    offer.ticket = sblive01::ticket();
    if (offer.ticket.empty()) return false;
    offer.visit = visits / flight::fs::path(offer.ticket);
    if (!CreateDirectoryW(offer.visit.c_str(), nullptr)) return false;
    offer.key = key;
    offer.story = story;
    offer.destination = destination;
    offer.nativeProofSha = proofSha;
    offer.level = 1;
    offer.width = 1280;
    offer.height = 720;
    flight::Peer peer(host, true);
    bool success = false;
    if (peer.beginHeldK2(std::move(offer), std::move(mounted), options)) {
        const auto start = GetTickCount64();
        using Result = flight::camp::Result;
        // The Ravager sortie has 330 seconds of simulation time. Use the same outer watchdog as Dxun to allow for
        // loading and short player pauses.
        while (GetTickCount64() - start < 900000) {
            const auto result = peer.pollHeldTelos();
            if (result.result != Result::pending) {
                success = result.result == Result::victory && result.key == key && result.story == story &&
                          (story == flight::camp::Story::dxun ? dxun_return180::fighterKillsValid(result.credited)
                                                              : result.credited == 0);
                break;
            }
            peer.serviceHost();
            if (space_hold355::frame) space_hold355::frame();
            Sleep(25);
        }
    }
    ClipCursor(nullptr);
    if (!peer.returnSynchronous()) return false;
    return success;
}

// The authored terminal reply and a deferred module action own this entry.
inline bool mailboxRequested() {
    return native::field(L"telos_private") == L"1" &&
           sblive02::qualification.allows(sblive02::Beat::telos, sboption01::current().kja_space_battles_enabled()) &&
           GetPrivateProfileIntW(L"kja", L"teloscut01_hold", 1, native::ini()) == 0 &&
           GetPrivateProfileIntW(L"kja", L"sbseam01_hold_telos", 1, native::ini()) == 0;
}

// Cede's terminal dialogue arms one flight. The authored module script polls on its own action queue, so Windows and
// the game keep their normal frame pumps.
enum class BoardingState { idle, preparing, flying, draining, decision, victory, hold };
struct BoardingVisit {
    BoardingState state = BoardingState::idle;
    Address module{};
    std::uint64_t load{}, serial{}, visit{};
    ULONGLONG launched{}, nextCheck{};
    bool accepted{}, abandoned{};
    ULONGLONG checkingSince{};
    flight::fs::path visitRoot;
    std::shared_ptr<space_window251::PendingProduct<flight::VerifiedProduct>> checking;
    std::unique_ptr<flight::Peer> peer;
};
inline BoardingVisit boarding;
inline std::uint64_t boardingLoadGeneration{};

inline Address boardingModule() {
    Address app{}, server{};
    return currentModule(app, server);
}

inline void beginBoardingReturn(bool accepted) {
    boarding.accepted = accepted;
    boarding.peer->beginAsyncReturn();
    boarding.state = BoardingState::draining;
    boarding.nextCheck = 0;
}

inline bool launchBoardingVisit(std::unique_ptr<flight::VerifiedProduct>, const flight::fs::path&);

inline void boardingFrame() {
    if (boarding.state == BoardingState::idle || GetCurrentThreadId() != sblive02::ownerThread) return;
    const auto now = GetTickCount64();
    if (now < boarding.nextCheck) return;
    boarding.nextCheck = now + 100;
    if (boarding.load != boardingLoadGeneration || boarding.module != boardingModule()) {
        boarding.abandoned = true;
        if (boarding.state == BoardingState::flying) beginBoardingReturn(false);
        if (boarding.state != BoardingState::draining) {
            boarding = {};
            return;
        }
    }
    if (boarding.state == BoardingState::preparing) {
        if (now - boarding.checkingSince >= 20000) {
            boarding.checking.reset();
            boarding.state = BoardingState::hold;
            sblive02::reporter("TELOSFLIGHT252 stage=preflight_or_ui_ready_timeout");
            return;
        }
        if (!boarding.checking->done.load(std::memory_order_acquire)) return;
        if (!boarding.checking->product) {
            sblive02::reporter("TELOSFLIGHT252 stage=product_preflight_refused reason=%s", boarding.checking->stage);
            boarding.checking.reset();
            boarding.state = BoardingState::hold;
            return;
        }
        const auto window = flight::ownedWindow(host);
        if (window && GetForegroundWindow() == window && host.releasedControls && host.releasedControls(host.context)) {
            auto product = std::move(boarding.checking->product);
            boarding.checking.reset();
            if (!launchBoardingVisit(std::move(product), boarding.visitRoot)) boarding.state = BoardingState::hold;
        }
        return;
    }
    if (boarding.state == BoardingState::flying) {
        using Result = flight::camp::Result;
        const auto result = boarding.peer->pollHeldTelos();
        if (result.result == Result::pending && now - boarding.launched < 900000) return;
        const flight::camp::Key key{boarding.serial, boarding.visit};
        beginBoardingReturn(result.result == Result::victory && result.key == key &&
                            result.story == flight::camp::Story::telosRavager && result.credited == 0);
    }
    if (boarding.state == BoardingState::draining) {
        const auto outcome = boarding.peer->pollAsyncReturn();
        if (!outcome.has_value()) return;
        const bool returned = *outcome;
        boarding.peer.reset();
        if (boarding.abandoned) {
            boarding = {};
            return;
        }
        boarding.state = !returned           ? BoardingState::hold
                         : boarding.accepted ? BoardingState::victory
                                             : BoardingState::decision;
        sblive02::reporter("TELOSASYNC220 job_drained=1 controls_reset=%d accepted=%d", int(returned),
                           int(boarding.accepted));
    }
}

inline bool prepareBoardingVisit() {
    const flight::fs::path visits(native::field(L"handoff_root"));
    if (!flight::safePath(visits)) {
        sblive02::reporter("TELOSBREAK251 hold reason=visit_path");
        return false;
    }
    using Check = space_window251::PendingProduct<flight::VerifiedProduct>;
    auto pending = Check::start([root = game, nonce = launchNonce, visits](const char*& stage) {
        using Product = std::unique_ptr<flight::VerifiedProduct>;
        stage = "story_providers";
        if (!providers(root)) return Product{};
        stage = "visit_root";
        if (!flight::noReparseParents(visits) || !flight::directory(visits)) return Product{};
        stage = "published_flight_product";
        const flight::PackPin selected{L"content/packs/authored/k2.telos_ravager.v1.zip", packSha, sceneSha};
        return openFlight(selected, root, nonce);
    });
    if (!pending) {
        sblive02::reporter("TELOSFLIGHT252 stage=start_product_preflight_worker");
        return false;
    }
    boarding.checking = std::move(pending);
    boarding.visitRoot = visits;
    boarding.checkingSince = GetTickCount64();
    boarding.state = BoardingState::preparing;
    return true;
}

inline bool launchBoardingVisit(std::unique_ptr<flight::VerifiedProduct> mounted, const flight::fs::path& visits) {
    flight::Offer offer;
    offer.ticket = sblive01::ticket();
    if (offer.ticket.empty()) {
        sblive02::reporter("TELOSBREAK251 hold reason=ticket_id");
        return false;
    }
    offer.visit = visits / flight::fs::path(offer.ticket);
    if (!CreateDirectoryW(offer.visit.c_str(), nullptr)) {
        sblive02::reporter("TELOSBREAK251 hold reason=ticket_directory error=%lu", GetLastError());
        return false;
    }
    offer.key = {boarding.serial, ++boarding.visit};
    offer.story = flight::camp::Story::telosRavager;
    offer.destination = "851nih";
    offer.nativeProofSha = scriptSha;
    offer.level = 1;
    offer.width = 1280;
    offer.height = 720;
    boarding.peer = std::make_unique<flight::Peer>(host, true);
    boarding.launched = GetTickCount64();
    boarding.nextCheck = 0;
    boarding.state = BoardingState::flying;
    if (!boarding.peer->beginHeldK2(std::move(offer), std::move(mounted), sboption01::current())) {
        sblive02::reporter("TELOSBREAK251 hold reason=child_begin");
        beginBoardingReturn(false);
        return true;
    }
    sblive02::reporter("TELOSASYNC220 launched visit=%llu continuation=851nih game_pump=running", boarding.visit);
    return true;
}

inline unsigned char finishBriefing() {
    if (boarding.state == BoardingState::idle) {
        if (!mailboxRequested()) {
            sblive02::reporter("TELOSBREAK251 hold reason=admission_changed");
            return 0;
        }
        boarding.module = boardingModule();
        boarding.load = boardingLoadGeneration;
        boarding.serial = ++transitionSerial;
        if (!boarding.module || !boarding.serial) sblive02::reporter("TELOSBREAK251 hold reason=module_or_serial");
        if (!boarding.module || !boarding.serial || !prepareBoardingVisit()) {
            boarding = {};
            return 0;
        }
        return 3;
    }
    boardingFrame();
    if (boarding.state == BoardingState::decision) {
        sblive02::reporter("TELOSASYNC220 continue_held reason=cancel_or_unavailable");
        boarding = {};
        return 0;
    }
    if (boarding.state == BoardingState::victory) {
        // Recheck at consumption, even between the throttled frame samples.
        const auto window = flight::ownedWindow(host);
        if (boarding.abandoned || boarding.load != boardingLoadGeneration || boarding.module != boardingModule()) {
            boarding = {};
            return 0;
        }
        if (!window || GetForegroundWindow() != window || !host.releasedControls ||
            !host.releasedControls(host.context))
            return 3;
        sblive02::reporter("TELOSBRIEF210 accepted movie=MalMov04 to=851nih entry=from_222tel");
        boarding = {};
        return 1;
    }
    if (boarding.state == BoardingState::hold || boarding.state == BoardingState::idle) {
        boarding = {};
        return 0;
    }
    return 3;
}

inline void heldPeragus(const native::Snapshot& context, sboption01::Options options) {
    if (context.from != "003ebo" || context.to != "201tel" || context.waypoint != "wp_from_ebonhawk" ||
        !context.moviesRetired())
        native::abandon("peragus_edge_changed");
    struct Provider {
        const wchar_t* leaf;
        const char* sha;
    };
    constexpr Provider providers[] = {
        {L"modules/003ebo.mod", "9451066a88922957218b19afccea3d5f8ef534d6e83f643acf0230101fe48888"},
        {L"modules/201tel.mod", "eaa3c419967d522a8ff03c139ed9f83082131b5de25e0e543b33d66f96c580d5"},
        {L"movies/PerMov06.bik", "4763ed3b212b29722ace709185c49d08a140e5afc605a8787dcd9c6a23d09bd6"},
        {L"movies/PerMov07.bik", "24b7bfefee85eb75550f927b0e74c718f8ddd3a5eabfa36494b96250227155bc"},
        {L"movies/TelMov01.bik", "517ab86dbd0a409d64277b3f309a56223d7cd66a3f4ba1011281aa1e158bca89"},
    };
    for (const auto& provider : providers)
        if (!lockFile(game / provider.leaf, provider.sha)) native::abandon("peragus_provider");
    const flight::fs::path visits(native::field(L"handoff_root"));
    if (!flight::safePath(visits) || !flight::noReparseParents(visits) || !flight::directory(visits))
        native::abandon("peragus_visit_root");
    const auto serial = ++transitionSerial;
    if (!serial) native::abandon("peragus_transition_exhausted");
    const flight::PackPin selected{L"content/packs/authored/k2.peragus_chase.v1.zip",
                                   flight_pins306::k2_peragus_chase_v1_pack, flight_pins306::k2_peragus_chase_v1_scene};
    for (std::uint64_t visit = 1; visit; ++visit) {
        auto mounted = openFlight(selected);
        if (!mounted) native::abandon("peragus_committed_setup");
        if (attempt(std::move(mounted), visits, {serial, visit}, options, flight::camp::Story::peragus, "003ebo",
                    providers[0].sha)) {
            native::log("SPACEHOOK203 Peragus continue_original from=003ebo to=201tel waypoint=wp_from_ebonhawk");
            return;
        }
        if (flight::retryFlight(host,
                                L"The flight ended before the jump. Retry, or cancel and reload the earlier save.") !=
            flight::RetryChoice::retry)
            native::abandon("peragus_cancel");
    }
    native::abandon("peragus_visit_exhausted");
}

inline bool installable(flight::HostPort callbacks) {
    if (!pinsBound ||
        (native::field(L"telos_private") != L"1" && native::field(L"peragus_rust") != L"1" &&
         native::field(L"galaxy_private") != L"1" && native::field(L"dxun_private") != L"1") ||
        !readPlayIdentity(game, launchNonce))
        return false;
    host = callbacks;
    return true;
}

} // namespace kja::telos_return203
