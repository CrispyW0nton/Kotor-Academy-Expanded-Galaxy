// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sb_campaign_callbacks_v001.h"
#include "sblive01_checkpoint_v001.h"
#include "sbseam02_taris_receipt_v002.h"

#include <bcrypt.h>
#include <memory>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace sblive01 {
using sbcampaign01::Evidence;
using sbcampaign01::Receipt;
using sbcampaign01::Result;
using sbcampaign01::Story;
using sbcampaign01::StoryBinding;

inline std::string lowerDigest(const unsigned char* bytes, std::size_t size)
{
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    result.reserve(size * 2);
    for (std::size_t i = 0; i < size; ++i) {
        result += hex[bytes[i] >> 4];
        result += hex[bytes[i] & 15];
    }
    return result;
}

inline std::string ticket()
{
    unsigned char bytes[16]{};
    if (BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) return {};
    return lowerDigest(bytes, sizeof(bytes));
}

inline bool lockedHash(HANDLE file, std::string_view expected)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::array<unsigned char, 65536> buffer{};
    std::array<unsigned char, 32> digest{};
    if (!lowerHex(expected, 64) ||
        BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        return false;
    bool ok = BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
    while (ok) {
        DWORD size = 0;
        ok = ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &size, nullptr) &&
            (!size || BCryptHashData(hash, buffer.data(), size, 0) >= 0);
        if (!size) break;
    }
    ok = ok && BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0) >= 0 &&
        lowerDigest(digest.data(), digest.size()) == expected;
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return ok;
}

class StoryPeer {
public:
    struct Mount {}; // Source-compatible placeholder for the checkpoint constructor.
    StoryPeer(Mount, CheckpointJournal& journal, sbcampaign01::Callbacks::Log)
        : journal_(journal) {}

    StoryBinding binding()
    {
        StoryBinding result{};
        result.context = &journal_;
        result.park = [](void* p, const Key& key) {
            return static_cast<CheckpointJournal*>(p)->park(key);
        };
        result.durable = journal_.boundary();
        return result;
    }

private:
    CheckpointJournal& journal_;
};

} // namespace sblive01
