//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <windows.h>
#include <atomic>
#include <memory>
#include <thread>
#include <utility>

namespace kja::space_window251 {
// Worker owns all writes until done is released. Only the host collects handles.
struct PendingLaunch {
    std::atomic<bool> done{false}, cancelled{false};
    HANDLE job{}, process{}, thread{};
    DWORD pid{};

    ~PendingLaunch() {
        if (job) CloseHandle(job);
        if (process) CloseHandle(process);
        if (thread) CloseHandle(thread);
    }
};

// Preflight workers only read immutable path/nonce snapshots. They publish the locked product to the game thread and
// never access module or input state.
template <class Product> struct PendingProduct {
    std::atomic<bool> done{false};
    std::unique_ptr<Product> product;

    template <class Check> static std::shared_ptr<PendingProduct> start(Check check) noexcept {
        try {
            auto ticket = std::make_shared<PendingProduct>();
            ::kja::flight_win306::startWorker([ticket, check = std::move(check)] {
                try {
                    ticket->product = check();
                } catch (...) {}
                ticket->done.store(true, std::memory_order_release);
            });
            return ticket;
        } catch (...) {
            return {};
        }
    }
};
}
