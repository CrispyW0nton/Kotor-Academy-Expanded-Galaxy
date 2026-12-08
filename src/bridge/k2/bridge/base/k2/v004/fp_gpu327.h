#pragma once
#include <windows.h>
#include <GL/gl.h>
#include <cstdio>
#include <cstring>

namespace fp327_gpu {
using Gen = void(APIENTRY*)(GLsizei, GLuint*);
using Counter = void(APIENTRY*)(GLuint, GLenum);
using Available = void(APIENTRY*)(GLuint, GLenum, GLint*);
using Result = void(APIENTRY*)(GLuint, GLenum, unsigned long long*);
struct Gl {
    HGLRC context = nullptr;
    Gen gen = nullptr;
    Counter counter = nullptr;
    Available available = nullptr;
    Result result = nullptr;
    bool ready = false, retired = false;
    template <class F> static F proc(const char* name) {
        const auto p = reinterpret_cast<uintptr_t>(wglGetProcAddress(name));
        return p > 3 && p != ~uintptr_t(0) ? reinterpret_cast<F>(p) : nullptr;
    }
    bool current() {
        const HGLRC now = wglGetCurrentContext();
        if (!now || retired) return false;
        if (context && context != now) {
            retired = true;
            return false;
        }
        if (context) return ready;
        context = now;
        int major = 0, minor = 0;
        const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if (!version || sscanf_s(version, "%d.%d", &major, &minor) != 2) return false;
        if (major < 3 || (major == 3 && minor < 3)) {
            const char* ext = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
            const char* word = ext ? strstr(ext, "GL_ARB_timer_query") : nullptr;
            if (!word || (word != ext && word[-1] != ' ') || (word[18] && word[18] != ' ')) return false;
        }
        gen = proc<Gen>("glGenQueries");
        counter = proc<Counter>("glQueryCounter");
        available = proc<Available>("glGetQueryObjectiv");
        result = proc<Result>("glGetQueryObjectui64v");
        return ready = gen && counter && available && result;
    }
};
enum Pass { body, shadow, vm, count };
struct Slot {
    GLuint q[2]{};
    unsigned frame = 0, actor = 0, revision = 0;
    bool pending = false;
};
struct Ring {
    Slot slots[4]{};
    unsigned cursor = 0, last_frame = 0;
    uintptr_t bracket = 0;
    bool sampled = false;
    unsigned samples = 0, dropped = 0;
    double sum_ms = 0;
};
inline Gl gl;
inline Ring rings[count]{};
// At most one sample per stage per host frame. Pending samples have an owner and frame tag. Reading availability never
// requests the duration itself.
inline void begin(Pass stage, uintptr_t bracket, unsigned frame, unsigned actor, unsigned revision) {
    auto& r = rings[stage];
    if (!bracket || r.bracket || (r.sampled && r.last_frame == frame) || !gl.current()) return;
    r.sampled = true;
    r.last_frame = frame;
    for (auto& s : r.slots)
        if (s.pending && unsigned(frame - s.frame) >= 3) {
            GLint ready = 0;
            gl.available(s.q[1], 0x8867, &ready);
            if (!ready) continue;
            gl.available(s.q[0], 0x8867, &ready);
            if (!ready) continue;
            unsigned long long a = 0, b = 0;
            gl.result(s.q[0], 0x8866, &a);
            gl.result(s.q[1], 0x8866, &b);
            if (b >= a && s.actor == actor && s.revision == revision) {
                r.sum_ms += double(b - a) * 1.e-6;
                ++r.samples;
            } else
                ++r.dropped;
            s.pending = false;
        }
    auto& s = r.slots[r.cursor];
    if (s.pending) {
        ++r.dropped;
        return;
    }
    if (!s.q[0]) gl.gen(2, s.q);
    if (!s.q[0] || !s.q[1]) {
        ++r.dropped;
        return;
    }
    s.frame = frame;
    s.actor = actor;
    s.revision = revision;
    r.bracket = bracket;
    gl.counter(s.q[0], 0x8E28);
}
inline void end(Pass stage, uintptr_t bracket) {
    auto& r = rings[stage];
    if (!bracket || r.bracket != bracket) return;
    r.bracket = 0;
    if (!gl.current()) {
        ++r.dropped;
        return;
    }
    auto& s = r.slots[r.cursor];
    gl.counter(s.q[1], 0x8E28);
    s.pending = true;
    r.cursor = (r.cursor + 1) % 4;
}
inline double mean(Pass stage) {
    const auto& r = rings[stage];
    return r.samples ? r.sum_ms / r.samples : -1.;
}
inline void next_window() {
    for (auto& r : rings) {
        r.samples = 0;
        r.dropped = 0;
        r.sum_ms = 0;
    }
}
}
