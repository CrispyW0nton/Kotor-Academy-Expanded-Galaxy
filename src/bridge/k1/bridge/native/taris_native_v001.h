// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "sbseam03_native_v001.h"
#include "space_return_v001.h"
#include "taris_pins_v001.h"

namespace kja::taris_return181 {
namespace native = sbseam03::native;
namespace flight = kja::space_return;
using native::Address;

// The hosted k_ren_taris03 already requests the Hawk. Hook the call before
// the stock worker copies any of the movies (and before SaveArchive).
inline constexpr Address site = 0x0052fe9b;
inline Address originalQueue = 0x007400f0;
inline constexpr std::array<unsigned char, 5> call{0xe8, 0x50, 0x02, 0x21, 0x00};
inline constexpr char entrySha[] = "2bffdf63d50fd7e4736c5ea615ca7f1c321c19aa6f441fce3f09228cf29c0e38";
inline constexpr char authoredEntrySha[] = "6291e87bc6aa770b7c151b938ee475d33809e8f433a87587944a45bbf35de633"; // TARISFLOW355
inline constexpr char authoredStepSha[] = "c742927a5b0226490e6c515505ca941b0d3e804f1a459a15310cce7efeb95948";
inline constexpr char filmSha[] = "fa2e23442cef38bc9e02e395c3653080cfdc2d7f8d630bf5a470aa4fcecc4022";
inline constexpr char stuntSha[] = "1f9f3e89ca3d346aa09fe1120ad6ea2ee4fe316c9d79173e420cdcbe4165894f";
inline constexpr char hawkSha[] = "09c8a85c7c83d35786e917cc8d2793a66f46078dc98c23bd75b77c489700078a";

bool readPlayIdentity(flight::fs::path& root, std::string& nonce);
inline DWORD ownerThread = 0;
inline native::Log report = nullptr;
inline flight::HostPort port{};
inline flight::fs::path game;
inline std::string launchNonce;
inline bool active = false;
inline bool authoredTaris = false;
inline std::uint64_t serial = 0;
inline void (*heldFrame)() = nullptr; // TARISFLOW355: draws the loading screen while the script waits

inline bool flag(const wchar_t* name)
{
    return GetPrivateProfileIntW(L"sbseam03", name, 0, native::ini()) == 1;
}

inline bool edge(Address server, Address destination, Address client)
{
    using native::read;
    using native::readString;
    int pending{}, loading{}, restore{};
    Address internal{};
    std::string from, to, waypoint, movies;
    if (!server || !client || destination != server + 0x10084 ||
        !read(server + 0x10080, pending) || pending != 1 ||
        !read(server + 0x100b4, loading) || loading != 0 ||
        !readString(destination, to, true) || to != "ebo_m12aa" ||
        !readString(server + 0x1008c, waypoint) ||
        !read(client, internal) || !internal || !read(internal + 0x200, restore) || restore != 0)
        return false;
    using Getter = Address (__thiscall*)(Address);
    const Address module = reinterpret_cast<Getter>(0x0052f4c0)(server);
    if (!module || !readString(module + 0x5c, from, true) || from != "stunt_07") return false;
    native::MovieList queue{};
    if (!read(internal + 0x2d8, queue) || queue.count != 3 ||
        queue.capacity < queue.count || !queue.entries) return false;
    for (int index = 0; index < queue.count; ++index) {
        std::string movie;
        if (!readString(queue.entries + sizeof(native::EngineString) * index, movie) || movie.empty())
            return false;
        if (index) movies += ',';
        movies += movie;
    }
    using MovieStatus = int (__thiscall*)(Address);
    return hostedEdge(from, to, waypoint, movies, reinterpret_cast<MovieStatus>(0x00740160)(client) == 0);
}

inline bool provider(const flight::fs::path& file, const char* sha)
{
    if (!flight::noReparseParents(file.parent_path())) return false;
    const auto handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    flight::Handle guard(handle);
    BY_HANDLE_FILE_INFORMATION info{};
    return GetFileInformationByHandle(handle, &info) &&
           !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
           sblive01::lockedHash(handle, sha);
}

inline bool authoredScripts(const flight::fs::path& game)
{
    return provider(game / L"Override/k_ren_taris03.ncs", authoredEntrySha) &&
        provider(game / L"Override/kj_t215_step.ncs", authoredStepSha) &&
        provider(game / L"Override/kj_t215_stock.ncs", entrySha) &&
        flight::absent(game / L"Override/scene_start.dlg") &&
        provider(game / L"modules/stunt_07.mod", stuntSha);
}

inline bool authoredScripts() { return authoredScripts(game); }

inline std::unique_ptr<flight::VerifiedProduct> product(const flight::fs::path& game, const std::string& nonce,
                                                         const flight::PackPin* alternate = nullptr)
{
    const flight::PackPin selected{L"content/packs/authored/k1.taris_escape.v1.zip",
                                    packSha, sceneSha};
    auto verified = flight::openPublishedProduct(game, nonce, alternate ? alternate : &selected);
    if (!verified) return {};
    const auto& pins = verified->product;
    if (pins.executableSha != exeSha || pins.stageSha != stageSha || pins.localSha != localSha ||
        pins.manifestSha != setupSha) return {};
    return verified;
}

inline LONG currentDepartureLoad();

inline bool attempt(std::unique_ptr<flight::VerifiedProduct> mounted, const flight::fs::path& visits,
                    const flight::camp::Key& key, sboption01::Options options,
                    flight::camp::Story story = flight::camp::Story::tarisEscape,
                    const char* destination = "ebo_m12aa", const char* proof = entrySha, unsigned level = 1)
{
    const LONG startLoad = currentDepartureLoad();
    flight::Offer offer;
    offer.ticket = sblive01::ticket();
    if (offer.ticket.empty()) return false;
    offer.visit = visits / flight::fs::path(offer.ticket);
    if (!CreateDirectoryW(offer.visit.c_str(), nullptr)) { if (report) report("STORY355 visit folder error=%lu",GetLastError()); return false; }
    offer.key = key;
    offer.story = story;
    offer.destination = destination;
    offer.nativeProofSha = proof;
    offer.level = level;
    const auto profile = flight::scene(story, level);
    offer.width = 1280;
    offer.height = 720;
    flight::Peer peer(port, true);
    const bool started = peer.beginHeldTaris(std::move(offer), std::move(mounted), options);
    if (report) report("STORY355 flight started=%d",int(started));
    bool success = false;
    const auto startedAt = GetTickCount64();
    using Result = flight::camp::Result;
    while (started && GetTickCount64() - startedAt < 900000) {
        const auto receipt = peer.pollHeldTaris();
        if (receipt.result != Result::pending) {
            success = receipt.result == Result::victory && receipt.key == key &&
                receipt.story == story && receipt.credited == profile.credits;
            break;
        }
        peer.serviceHost();
        if (heldFrame) heldFrame();
        Sleep(25);
    }
    ClipCursor(nullptr); // CLIP355
    const bool returned355 = peer.returnSynchronous();
    if (report) report("RESULT355 success=%d returned=%d load_same=%d",int(success),int(returned355),int(currentDepartureLoad() == startLoad));
    if (!returned355 || currentDepartureLoad() != startLoad) return false;
    return success;
}

inline bool mailboxRequested()
{
    return authoredTaris && flag(L"taris_private") && sblive02::qualification.allows(sblive02::Beat::taris, sboption01::current().kja_space_battles_enabled());
}

#include "taris_authored_async_v001.inl"

inline void configure(const char* sha, DWORD thread, native::Log logger, flight::HostPort callbacks)
{
    if (ownerThread || !logger || !sha || std::strcmp(sha, sblive02::exactSha) ||
        GetCurrentThreadId() != thread || !sboption01::available() ||
        GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x00400000) ||
        !flag(L"native_hook") || (!flag(L"taris_private") && !flag(L"galaxy_private") && !flag(L"lehon_private") && !flag(L"turret_private") && !flag(L"leviathan_private")) || !pinsBound) return;
    report = logger;
    // Capture the extended ordinary Play session while its launch envelope
    // is fresh. Reopen the production mount under that nonce at departure.
    if (!readPlayIdentity(game, launchNonce)) {
        report("TARISRETURN181 hook_refused reason=ordinary_play_identity");
        return;
    }
    port = callbacks;
    authoredTaris = flag(L"taris_private") && authoredScripts();
    ownerThread = thread;

}

} // namespace kja::taris_return181
