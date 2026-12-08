#pragma once
#include "devcon_core_DEVCON01_v001.h"
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstddef>
namespace kja_devcon_v2 {
// Exact SEAL06 source_v001/load_progress_v001.h ABI, no reserved-byte extension.
struct Progress {
    uint32_t magic, version, size;
    volatile LONG sequence;
    uint32_t session_lo, session_hi, ready_lo, ready_hi, total_lo, total_hi, reserved[6];
};
static_assert(sizeof(Progress) == 64 && offsetof(Progress, sequence) == 12 && offsetof(Progress, reserved) == 40,
              "SEAL06 ABI");
inline uint64_t join(uint32_t lo, uint32_t hi) {
    return uint64_t(lo) | (uint64_t(hi) << 32);
}
inline bool decode_progress(const Progress& v, uint64_t session, uint64_t& ready, uint64_t& total) {
    if (!session || v.magic != 0x36504c4b || v.version != 1 || v.size != 64 || v.sequence < 0 || (v.sequence & 1) ||
        join(v.session_lo, v.session_hi) != session)
        return false;
    for (auto x : v.reserved)
        if (x) return false;
    const auto r = join(v.ready_lo, v.ready_hi), t = join(v.total_lo, v.total_hi);
    if (!t || r > t) return false;
    ready = r;
    total = t;
    return true;
}
inline bool progress_snapshot(const Progress* p, uint64_t session, uint64_t& ready, uint64_t& total) {
    if (!p) return false;
    for (unsigned i = 0; i < 3; ++i) {
        LONG before = p->sequence;
        if (before < 0 || (before & 1)) continue;
        MemoryBarrier();
        Progress v{};
        memcpy(&v, p, sizeof(v));
        MemoryBarrier();
        if (before != p->sequence || before != v.sequence) continue;
        return decode_progress(v, session, ready, total);
    }
    return false;
}
inline std::wstring progress_name(uint64_t session) {
    wchar_t b[96]{};
    swprintf_s(b, L"Local\\KDR_SEAL06_Load_%016llx", session);
    return b;
}
class ReadProgress {
    HANDLE handle = nullptr;
    const Progress* view = nullptr;
    uint64_t session = 0;

public:
    ~ReadProgress() { close(); }
    ReadProgress() = default;
    ReadProgress(const ReadProgress&) = delete;
    ReadProgress& operator=(const ReadProgress&) = delete;
    void close() {
        if (view) UnmapViewOfFile(view);
        if (handle) CloseHandle(handle);
        view = nullptr;
        handle = nullptr;
        session = 0;
    }
    bool sample(uint64_t next, uint64_t& ready, uint64_t& total) {
        if (!next) {
            close();
            return false;
        }
        if (session != next || !view) {
            close();
            handle = OpenFileMappingW(FILE_MAP_READ, FALSE, progress_name(next).c_str());
            if (!handle) return false;
            view = static_cast<const Progress*>(
                switch08::ipc::map_slot(handle, view, FILE_MAP_READ, 0, 0, 64, "devcon_status_DEVCON01_v002.h:27"));
            if (!view) {
                close();
                return false;
            }
            session = next;
        }
        return progress_snapshot(view, next, ready, total);
    }
};
inline unsigned percent(uint64_t ready, uint64_t total) {
    return total && ready <= total ? unsigned((static_cast<long double>(ready) * 100) / total) : 0;
}
inline bool token_u64(const std::string& s, const char* key, uint64_t& out) {
    const std::string k = std::string(key) + "=";
    size_t p = 0;
    while ((p = s.find(k, p)) != s.npos) {
        if (!p || s[p - 1] == ' ') {
            p += k.size();
            if (p == s.size() || s[p] < '0' || s[p] > '9') return false;
            uint64_t n = 0;
            while (p < s.size() && s[p] >= '0' && s[p] <= '9') {
                unsigned d = unsigned(s[p++] - '0');
                if (n > (UINT64_MAX - d) / 10) return false;
                n = n * 10 + d;
            }
            if (p < s.size() && s[p] != ' ' && s[p] != '\r') return false;
            out = n;
            return true;
        }
        p += k.size();
    }
    return false;
}
inline std::string token_text(const std::string& s, const char* key) {
    const std::string k = std::string(key) + "=";
    auto p = s.find(k);
    if (p == s.npos) return {};
    p += k.size();
    const auto end = s.find_first_of(" \r\"", p);
    return s.substr(p, end - p);
}
// Incremental bounded parser for this process's SEAL06 log. Counts are explicitly log samples.
struct RendererTrace {
    uint64_t session = 0, drawn = 0, faults = 0;
    bool have_counts = false, launched = false, ready = false, disabled = false, admitted = false;
    std::string scene, module, pending;
    bool dropping = false;
    void line(const std::string& s) {
        if (s.find(" RT-08i ") == s.npos) return;
        const auto note = token_text(s, "note");
        uint64_t n = 0;
        if (note == "launch" || note == "server_started") {
            if (token_u64(s, "a", n) && n) {
                if (session != n) {
                    scene.clear();
                    have_counts = false;
                    drawn = faults = 0;
                }
                session = n;
            }
        }
        if (token_u64(s, "launched", n)) launched = n != 0;
        if (token_u64(s, "ready", n)) ready = n != 0;
        if (token_u64(s, "disabled", n)) disabled = n != 0;
        if (token_u64(s, "drawn", n)) {
            drawn = n;
            have_counts = true;
        }
        if (token_u64(s, "faults", n)) faults = n;
        if (note == "module_admission" || note == "scroll_lock_admission") {
            auto m = token_text(s, "module");
            if (kja_devcon::resref(m)) module = m;
            admitted = token_text(s, "admission") == "admitted";
        }
        if (note == "loading") {
            auto pos = s.find(" scene=");
            if (pos != s.npos) {
                pos += 7;
                auto end = s.rfind('"');
                if (end > pos && end - pos <= 1024) scene = s.substr(pos, end - pos);
            }
        }
        if (note == "module_retired") {
            session = 0;
            scene.clear();
            launched = ready = false;
        }
    }
    void feed(const std::string& bytes) {
        for (char c : bytes) {
            if (c == '\n') {
                if (!dropping) line(pending);
                pending.clear();
                dropping = false;
            } else if (!dropping) {
                if (pending.size() < 2048)
                    pending += c;
                else {
                    pending.clear();
                    dropping = true;
                }
            }
        }
    }
};
struct RendererStatus {
    bool original = false, trace_ok = false, caught_up = true, progress_ok = false;
    uint64_t ready_bytes = 0, total_bytes = 0, log_age_ms = 0;
    RendererTrace trace;
    std::string reason;
    std::string json() const {
        using kja_devcon::json_string;
        const auto nullnum = [](bool ok, uint64_t n) { return ok ? std::to_string(n) : std::string("null"); };
        return "{\"mode\":" + json_string(original ? "original" : "remaster") +
               ",\"mode_basis\":\"Scroll Lock LED selection; not proof of a composited frame\",\"load_percent\":" +
               nullnum(progress_ok, percent(ready_bytes, total_bytes)) +
               ",\"ready_bytes\":" + nullnum(progress_ok, ready_bytes) +
               ",\"total_bytes\":" + nullnum(progress_ok, total_bytes) +
               ",\"session\":" + (trace.session ? json_string(std::to_string(trace.session)) : "null") +
               ",\"scene\":" + (trace_ok && !trace.scene.empty() ? json_string(trace.scene) : "null") +
               ",\"scene_basis\":\"last path logged for this session; may remain cached across unmapped areas\",\"current_module_admitted\":" +
               (trace_ok ? (trace.admitted ? "true" : "false") : "null") +
               ",\"module\":" + (trace_ok && !trace.module.empty() ? json_string(trace.module) : "null") +
               ",\"drawn\":" + nullnum(trace_ok && trace.have_counts, trace.drawn) +
               ",\"faults\":" + nullnum(trace_ok && trace.have_counts, trace.faults) +
               ",\"counts_source\":\"current-process RT-08i log sample, cumulative\",\"log_age_ms\":" +
               nullnum(trace_ok, log_age_ms) + ",\"log_caught_up\":" + (caught_up ? "true" : "false") +
               ",\"progress_source\":\"SEAL06 v011 session-keyed 64-byte mapping, FILE_MAP_READ\",\"status_reason\":" +
               json_string(reason) + "}";
    }
};
inline std::string mode_guidance(bool original) {
    return std::string("renderer ") + (original ? "original" : "remaster") +
           ": use the physical Scroll Lock key while K2 has focus; LED " +
           (original ? "ON = ORIGINAL (native rooms/lightmaps)"
                     : "OFF = REMASTER (when the current scene is admitted/ready)") +
           ". LED OFF = REMASTER; LED ON = ORIGINAL. Close DEVCON with F6/Esc first if input is captured. No qualified comparison-control API; no key was sent.";
}
} // namespace kja_devcon_v2
