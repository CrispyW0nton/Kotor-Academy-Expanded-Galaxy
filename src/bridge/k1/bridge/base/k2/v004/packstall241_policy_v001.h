#pragma once
#include <cstdint>
#include <cstring>

namespace packstall241 {

// Address fields are witnesses from a freshly resolved client creature.
struct Body {
    uintptr_t gob = 0, model = 0, part = 0, node = 0, scene = 0;
    bool valid() const { return gob && model && part && node && scene; }
    bool same(const Body& b) const {
        return valid() && b.valid() && gob == b.gob && model == b.model && part == b.part && node == b.node &&
               scene == b.scene;
    }
};

enum class Disposition { absent, parked, ready };

struct Presence {
    uintptr_t provider = 0;
    unsigned count = 0;
    char names[128][17]{};

    void reset() {
        provider = 0;
        count = 0;
    }
    bool select(uintptr_t current) {
        if (provider != current) {
            reset();
            provider = current;
        }
        return provider != 0;
    }
    template <class Equal, class Probe> bool available(const char* name, Equal equal, Probe probe) {
        for (unsigned i = 0; i < count; ++i)
            if (equal(names[i], name)) return true;
        if (!probe()) return false;
        if (count < 128) std::strcpy(names[count++], name); // caller validates ResRef length
        return true;
    }
};

} // namespace packstall241
