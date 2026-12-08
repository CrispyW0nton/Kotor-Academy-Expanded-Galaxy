#pragma once
#include <array>
#include <cstdint>
#include <cstring>

namespace kja_slam294 {
struct Leaf {
    std::uint16_t type;
    std::uint32_t size;
    const char* sha;
};

struct Receiver {
    bool k1;
    const char* name;
    const wchar_t* key;
    Leaf mdl, mdx;
    const char* parent = nullptr;
};

#include "slam294_receiver_pins_v001.inl"

inline constexpr bool approved(const wchar_t* value) {
    return value && value[0] == L'1' && value[1] == L'\0';
}

struct Inheritance {
    bool action, classic;
};
template <class Read> Inheritance inheritance(bool enabled, const Read& read) {
    if (!enabled) return {};
    const bool action = read(L"slam270b_inherited", 0) != 0;
    return {action, read(L"slamclassic294_inherited", int(action)) != 0};
}

struct Selection {
    std::array<bool, receivers.size()> enabled{};

    template <class Read> bool configure(bool k1, const Read& read) {
        bool any = false;
        for (std::size_t i = 0; i < receivers.size(); ++i) {
            const auto& row = receivers[i];
            enabled[i] = row.k1 == k1 && read(row.key);
            any |= enabled[i];
        }
        return any;
    }

    const Receiver* find(bool k1, const char* model, const char* provider, bool inherited = false) const {
        if (!model || !provider) return nullptr;
        for (std::size_t i = 0; i < receivers.size(); ++i) {
            const auto& row = receivers[i];
            if (!enabled[i] || row.k1 != k1 || std::strcmp(row.name, model)) continue;
            if (row.parent && !inherited) return nullptr;
            return std::strcmp(provider, row.parent ? "s_male01" : model) ? nullptr : &row;
        }
        return nullptr;
    }
};

template <class Match> bool verify(const Receiver& receiver, const Match& match) {
    return match(receiver.name, receiver.mdl) && match(receiver.name, receiver.mdx);
}

template <class Match> bool verifyBorrowedChain(const Receiver& body, const Match& match) {
    if (!body.parent) return false;
    const Receiver* link = &body;
    for (std::size_t depth = 0; depth < receivers.size(); ++depth) {
        if (!verify(*link, match)) return false;
        if (!link->parent) return !std::strcmp(link->name, "s_male01");
        const char* parent = link->parent;
        link = nullptr;
        for (const auto& candidate : receivers)
            if (candidate.k1 == body.k1 && !std::strcmp(candidate.name, parent)) {
                link = &candidate;
                break;
            }
        if (!link) return false;
    }
    return false;
}
}
