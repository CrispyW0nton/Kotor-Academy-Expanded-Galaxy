#pragma once
#include "saber_rebuild_voice_manifest_SBR2_v001.h"
namespace kja_sbr2_voice {
// Read-only qualification remains available while publication is withheld.
struct Check {
    size_t next = 0;
    bool complete = false, refused = false;
    void reset() {
        next = 0;
        complete = refused = false;
    }
    template <class Reader> bool step(Reader& reader) {
        if (refused) return false;
        if (complete) return true;
        const auto& r = manifest[next];
        if (!reader.audio(r) || !reader.lip(r)) {
            refused = true;
            return false;
        }
        if (++next == sizeof(manifest) / sizeof(manifest[0])) complete = true;
        return complete;
    }
    bool permits(bool requested) const { return requested && complete && !refused && reviewed_package; }
};
}
