// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sbseam01_checkpoint_v001.h"

namespace sbseam02 {
using namespace sbseam01;

// Values are supplied by the existing K2 save and dispatcher owners. The digest
// covers the archive member hashes, launcher row, providers, branch, ordered
// original actions and stable object identities. It must be independent of PID.
struct Boundary {
    Key key{};
    Beat beat = Beat::taris;
    std::string digest;
    bool imageAndSitesVerified = false;
    bool rowAndProviderVerified = false;
    bool completeCallerCanBeHeld = false;
    bool capturedOutsideDialogue = false;
    bool archiveReopened = false;
    bool loadedLineageMatches = false;

    bool matches(const Key& candidate) const
    {
        return key == candidate && key.checkpoint && key.visit &&
            sblive01::lowerHex(digest, 64) && imageAndSitesVerified && rowAndProviderVerified &&
            completeCallerCanBeHeld && capturedOutsideDialogue && archiveReopened &&
            loadedLineageMatches;
    }
};

enum class ArchiveState {
    unknown, preAction, retryRestored, postAction
};

struct Completion {
    ArchiveState archive = ArchiveState::unknown;
    bool digestMatches = false;
    bool orderedOriginalEffectsVerified = false;
    bool movieVerified = false;
};

struct Engine {
    void* context = nullptr;
    Boundary (*readBoundary)(void*, const Key&) = nullptr;
    Completion (*readCompletion)(void*, const Key&, std::string_view, Effect) = nullptr;
    // Queue on the same safe dispatcher. Retry uses the original native save
    // and rolls. Success replays the whole original caller from the boundary,
    // using the captured trigger/replies and bypassing just this same offer.
    void (*restore)(void*, const Key&, std::string_view) = nullptr;
    void (*continueOriginal)(void*, const Key&, std::string_view) = nullptr;

    bool complete() const
    {
        return readBoundary && readCompletion && restore && continueOriginal;
    }
};

class NativeSaveOwner final : public NativeCheckpoint {
public:
    NativeSaveOwner(std::filesystem::path privateRoot, Engine engine)
        : root_(std::move(privateRoot)), engine_(engine), thread_(GetCurrentThreadId()) {}

    bool matches(const Key& key, Beat beat) const override
    {
        const auto b = boundary(key);
        return supported(beat) && b.matches(key) && b.beat == beat;
    }

    bool capture(const Key& key, Beat beat, std::string& digest) override
    {
        const auto b = boundary(key);
        if (!supported(beat) || !b.matches(key) || b.beat != beat) return false;
        digest = b.digest;
        return true;
    }

    bool owns(const Key& key) const override
    {
        const auto b = boundary(key);
        return supported(b.beat) && b.matches(key);
    }

    NativeState inspect(const Key& key, std::string_view digest, Effect effect) override
    {
        const auto b = boundary(key);
        if (!b.matches(key) || !supported(b.beat) || b.digest != digest || !validEffect(effect))
            return NativeState::conflict;
        const auto intent = readIntent(key, digest);
        if (intent == Intent::damaged) return NativeState::conflict;
        const auto result = engine_.readCompletion(engine_.context, key, digest, effect);
        if (!result.digestMatches) return NativeState::conflict;

        if (effect.route == Route::reloadCheckpoint) {
            if (intent != Intent::absent || result.archive == ArchiveState::postAction)
                return NativeState::conflict;
            if (result.archive == ArchiveState::retryRestored) return NativeState::durable;
            if (pendingRetry_ == key) return NativeState::inProgress;
            return result.archive == ArchiveState::preAction ? NativeState::before : NativeState::conflict;
        }

        if (result.archive == ArchiveState::postAction)
            return intent == Intent::present && result.orderedOriginalEffectsVerified && result.movieVerified
                ? NativeState::durable : NativeState::conflict;
        if (intent == Intent::present)
            return pendingSuccess_ == key ? NativeState::inProgress : NativeState::conflict;
        return result.archive == ArchiveState::preAction ? NativeState::before : NativeState::conflict;
    }

    void request(const Key& key, std::string_view digest, Effect effect) override
    {
        if (inspect(key, digest, effect) != NativeState::before) return;
        if (effect.route == Route::reloadCheckpoint) {
            pendingRetry_ = key;
            engine_.restore(engine_.context, key, digest);
            return;
        }
        // An ambiguous movie must never be replayed or marked complete. Make
        // the irreversible attempt visible across a process restart first.
        if (!createIntent(key, digest)) return;
        pendingSuccess_ = key;
        engine_.continueOriginal(engine_.context, key, digest);
    }

private:
    enum class Intent { absent, present, damaged };

    static bool supported(Beat beat) { return beat == Beat::taris || beat == Beat::peragus || beat == Beat::dxun ||
        beat == Beat::telos || beat == Beat::starForgeLight || beat == Beat::starForgeDark; }

    static bool validEffect(Effect effect)
    {
        // Story rewards are applied by the original caller, never by the peer.
        return (effect.route == Route::storySuccess || effect.route == Route::reloadCheckpoint) &&
            effect.xp == 0 && effect.cooldown == 0 && effect.misses == 0;
    }

    Boundary boundary(const Key& key) const
    {
        if (GetCurrentThreadId() != thread_ || !root_.is_absolute() || !engine_.complete()) return {};
        const auto flags = GetFileAttributesW(root_.c_str());
        if (flags == INVALID_FILE_ATTRIBUTES || !(flags & FILE_ATTRIBUTE_DIRECTORY) ||
            (flags & FILE_ATTRIBUTE_REPARSE_POINT))
            return {};
        return engine_.readBoundary(engine_.context, key);
    }

    std::filesystem::path path(const Key& key) const
    {
        return root_ / (std::to_wstring(key.checkpoint) + L"-" + std::to_wstring(key.visit) + L".apply");
    }

    Intent readIntent(const Key& key, std::string_view digest) const
    {
        const HANDLE file = CreateFileW(path(key).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                             OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return GetLastError() == ERROR_FILE_NOT_FOUND ? Intent::absent : Intent::damaged;
        BY_HANDLE_FILE_INFORMATION info{};
        char bytes[66]{};
        DWORD size = 0;
        const bool readable = GetFileInformationByHandle(file, &info) &&
            !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) &&
            ReadFile(file, bytes, static_cast<DWORD>(sizeof(bytes)), &size, nullptr);
        CloseHandle(file);
        if (!readable || size != 65 || bytes[64] != '\n' || std::string_view(bytes, 64) != digest)
            return Intent::damaged;
        return Intent::present;
    }

    bool createIntent(const Key& key, std::string_view digest) const
    {
        const HANDLE file = CreateFileW(path(key).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        const std::string bytes = std::string(digest) + "\n";
        DWORD written = 0;
        const bool saved = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
            written == bytes.size() && FlushFileBuffers(file);
        CloseHandle(file);
        return saved && readIntent(key, digest) == Intent::present;
    }

    std::filesystem::path root_;
    Engine engine_;
    const DWORD thread_;
    Key pendingRetry_{};
    Key pendingSuccess_{};
};

} // namespace sbseam02
