// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "travelenc01_commit_v002.h"
#include "sblive01_fleet_wire_v001.h"

#include <windows.h>
#include <array>
#include <filesystem>
#include <string>

namespace sblive01 {
using namespace travelenc01;

// Each completed file is a single-write journal record. The host owns the save
// referenced by the opaque digest and the native continuation behind this key.
class CheckpointJournal {
public:
    struct Owner {
        void* context = nullptr;
        // Must durably save and return the digest of the native checkpoint and
        // serialized continuation for this key before the caller may park it.
        bool (*capture)(void*, const Key&, std::string&) = nullptr;
        // Must return true only after observing this exact effect in durable
        // game state. Repeated calls after interruption must be idempotent.
        bool (*reconcile)(void*, const Key&, std::string_view, Effect) = nullptr;
    };

    CheckpointJournal(std::filesystem::path root, Owner owner) : root_(std::move(root)), owner_(owner) {}

    Boundary boundary() { return {this, readBoundary, selectBoundary, reconcileBoundary}; }

    bool park(const Key& key)
    {
        Record prior;
        if (read(key, prior) != Status::absent || !owner_.capture || !owner_.reconcile) return false;
        std::string snapshot;
        return owner_.capture(owner_.context, key, snapshot) && lowerHex(snapshot, 64) &&
            publish(path(key, L".park"), snapshot + "\n");
    }

    Commit recover(const Key& key)
    {
        return finish(boundary(), key, {Route::reloadCheckpoint, 0, 0, 0});
    }

private:
    static Status readBoundary(void* context, const Key& key, Record& record)
    {
        return static_cast<CheckpointJournal*>(context)->read(key, record);
    }

    static bool selectBoundary(void* context, const Key& key, Effect effect)
    {
        auto& self = *static_cast<CheckpointJournal*>(context);
        Record record;
        if (self.read(key, record) != Status::available || record.phase != Phase::parked) return false;
        const auto bytes = encode(effect);
        if (bytes.empty()) return false;
        return publish(self.path(key, L".select"), bytes);
    }

    static Commit reconcileBoundary(void* context, const Record& record)
    {
        auto& self = *static_cast<CheckpointJournal*>(context);
        std::string snapshot;
        if (readSnapshot(self.path(record.key, L".park"), snapshot) != Status::available ||
            !self.owner_.reconcile ||
            !self.owner_.reconcile(self.owner_.context, record.key, snapshot, record.effect))
            return Commit::deferred;
        if (publish(self.path(record.key, L".commit"), "committed\n")) return Commit::committed;
        Record reread;
        return self.read(record.key, reread) == Status::available && reread.phase == Phase::committed
            ? Commit::committed : Commit::deferred;
    }

    std::filesystem::path path(const Key& key, const wchar_t* suffix) const
    {
        return root_ / (std::to_wstring(key.checkpoint) + L"-" + std::to_wstring(key.visit) + suffix);
    }

    static bool publish(const std::filesystem::path& file, const std::string& bytes)
    {
        auto temporary = file;
        temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
            std::to_wstring(GetCurrentThreadId()) + L"." + std::to_wstring(GetTickCount64()) + L".tmp";
        const HANDLE output = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                          FILE_ATTRIBUTE_NORMAL, nullptr);
        if (output == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        const auto size = static_cast<DWORD>(bytes.size());
        const bool persisted = WriteFile(output, bytes.data(), size, &written, nullptr) &&
            written == size && FlushFileBuffers(output);
        CloseHandle(output);
        if (persisted && MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
        DeleteFileW(temporary.c_str());
        return false;
    }

    static Status readFile(const std::filesystem::path& file, std::string& bytes)
    {
        const HANDLE input = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                         OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (input == INVALID_HANDLE_VALUE)
            return GetLastError() == ERROR_FILE_NOT_FOUND ? Status::absent : Status::unavailable;
        BY_HANDLE_FILE_INFORMATION info{};
        std::array<char, 160> buffer{};
        DWORD size = 0;
        const bool readable = GetFileInformationByHandle(input, &info) &&
            !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) &&
            ReadFile(input, buffer.data(), static_cast<DWORD>(buffer.size()), &size, nullptr) &&
            size && size < buffer.size();
        CloseHandle(input);
        if (!readable) return Status::unavailable;
        bytes.assign(buffer.data(), size);
        return Status::available;
    }

    static Status readSnapshot(const std::filesystem::path& file, std::string& snapshot)
    {
        auto status = readFile(file, snapshot);
        if (status != Status::available) return status;
        if (snapshot.size() != 65 || snapshot.back() != '\n') return Status::unavailable;
        snapshot.pop_back();
        return lowerHex(snapshot, 64) ? Status::available : Status::unavailable;
    }

    static std::string encode(Effect effect)
    {
        if (static_cast<unsigned>(effect.route) > static_cast<unsigned>(Route::storySuccess) ||
            effect.xp < 0 || effect.cooldown < 0 || effect.misses < 0) return {};
        return std::to_string(static_cast<int>(effect.route)) + " " + std::to_string(effect.xp) + " " +
            std::to_string(effect.cooldown) + " " + std::to_string(effect.misses) + "\n";
    }

    static bool decode(std::string_view bytes, Effect& effect)
    {
        std::array<int, 4> fields{};
        const auto* at = bytes.data();
        const auto* end = at + bytes.size();
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const auto result = std::from_chars(at, end, fields[i]);
            if (result.ec != std::errc{} || result.ptr == end ||
                *result.ptr != (i + 1 == fields.size() ? '\n' : ' ')) return false;
            at = result.ptr + 1;
        }
        if (at != end || fields[0] < 0 || fields[0] > static_cast<int>(Route::storySuccess)) return false;
        effect = {static_cast<Route>(fields[0]), fields[1], fields[2], fields[3]};
        return bytes == encode(effect);
    }

    Status read(const Key& key, Record& record) const
    {
        if (!key.checkpoint || !key.visit || !root_.is_absolute()) return Status::unavailable;
        std::string snapshot, selection, completion;
        const auto parked = readSnapshot(path(key, L".park"), snapshot);
        const auto selected = readFile(path(key, L".select"), selection);
        const auto committed = readFile(path(key, L".commit"), completion);
        if (parked == Status::unavailable || selected == Status::unavailable || committed == Status::unavailable)
            return Status::unavailable;
        if (parked == Status::absent)
            return selected == Status::absent && committed == Status::absent ? Status::absent : Status::unavailable;
        record = {key, Phase::parked, {}};
        if (selected == Status::absent)
            return committed == Status::absent ? Status::available : Status::unavailable;
        if (!decode(selection, record.effect)) return Status::unavailable;
        if (committed == Status::available && completion != "committed\n") return Status::unavailable;
        record.phase = committed == Status::available ? Phase::committed : Phase::selected;
        return Status::available;
    }

    std::filesystem::path root_;
    Owner owner_;
};
} // namespace sblive01
