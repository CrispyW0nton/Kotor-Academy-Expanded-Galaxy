//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <string_view>

// A story script waits inside its flight call. The flight's files are checked on a worker behind the mission's own
// loading screen.
namespace kja::space_hold355 {
inline void (*frame)() = nullptr; // draws the loading screen (10 per second) and keeps Windows content

struct Screen { // takes the screen down again when no flight came of it
    HWND window{};
    ~Screen() {
        if (window && space_window251::loadingWindow == window) {
            space_window251::endLoading(window);
            space_window251::loadingProcess = nullptr;
            space_window251::loadingFrom = 0;
        }
    }
};

inline std::string missionOf(std::string_view pack) {
    const auto a = pack.find_last_of("\/") + 1;
    auto b = pack.rfind(".zip");
    if (b == std::string_view::npos || b < a) b = pack.size();
    return std::string(pack.substr(a, b - a));
}

template <class Open>
std::unique_ptr<space_return::VerifiedProduct> checked(const space_return::HostPort& port, const std::string& mission,
                                                       Open open) {
    struct Work {
        std::atomic<bool> done{false};
        std::unique_ptr<space_return::VerifiedProduct> product;
    };
    auto work = std::make_shared<Work>();
    const auto window = space_return::ownedWindow(port);
    if (window) space_window251::beginLoading(window, {}, mission.c_str());
    const auto from = GetTickCount64();
    ::kja::flight_win306::startWorker([work, open] {
        try {
            work->product = open();
        } catch (...) {}
        work->done.store(true, std::memory_order_release);
    });
    while (!work->done.load(std::memory_order_acquire) && GetTickCount64() - from < 60000) {
        space_return::serviceHostWindow(space_return::ownedWindow(port));
        if (frame) frame();
        Sleep(15);
    }
    const bool done = work->done.load(std::memory_order_acquire);
    if (sblive02::reporter)
        sblive02::reporter("HOLD355 checked %s ok=%d waited_ms=%llu", mission.c_str(), int(done && work->product),
                           GetTickCount64() - from);
    if (!done) return {};
    return std::move(work->product);
}
} // namespace kja::space_hold355
