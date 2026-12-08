#pragma once
#include "saber_rebuild_resources_SBR2_v001.h"
namespace kja_sbr2_resources {
struct Check {
    size_t next = 0;
    bool refused = false, complete = false;
    void reset() {
        next = 0;
        refused = complete = false;
    }
    template <class Reader> bool step(Reader& reader, size_t budget = 16) {
        if (refused || complete) return complete;
        for (size_t n = 0; n < budget && next < sizeof(manifest) / sizeof(manifest[0]); ++n) {
            if (!reader.matches(manifest[next])) {
                refused = true;
                return false;
            }
            ++next;
        }
        complete = next == sizeof(manifest) / sizeof(manifest[0]);
        return complete;
    }
};
}
