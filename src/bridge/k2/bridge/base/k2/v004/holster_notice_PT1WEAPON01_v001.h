#pragma once
#include <cstdint>
#include <cstring>
namespace kja_h13 {
// Bounded per-actor/hand diagnostics. Refusals are keyed by actual K2 item and reason, independent of sheath state and
// the later pair verdict. No allocation.
struct NoticeMemo {
    struct Key {
        uint32_t item = 0;
        char reason[64]{};
        bool detail = false;
    };
    Key seen[64]{};
    unsigned count = 0;
    char last[192]{};
    bool once(uint32_t item, const char* reason, bool detail) {
        if (!reason || std::strlen(reason) >= sizeof(seen[0].reason)) return false;
        for (unsigned i = 0; i < count; ++i)
            if (seen[i].item == item && seen[i].detail == detail && !std::strcmp(seen[i].reason, reason)) return false;
        if (count == 64) return false; // a full diagnostic cache stays quiet
        auto& k = seen[count++];
        k.item = item;
        k.detail = detail;
        std::strcpy(k.reason, reason);
        return true;
    }
    // Detail is the refusal event; the following generic note stays suppressed.
    bool detail(uint32_t item, const char* reason) { return once(item, reason, false); }
    bool accept(uint32_t item, const char* reason, const char* line) {
        if (!line || std::strlen(line) >= sizeof(last)) return false;
        if (reason && std::strstr(reason, "refused") && !once(item, reason, false)) return false;
        if (!std::strcmp(last, line)) return false;
        std::strcpy(last, line);
        return true;
    }
};
}
