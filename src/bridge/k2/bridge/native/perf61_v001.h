#pragma once
// One log line per >= 1 s of K2 frames: n, fps, frame time p50/p95/p99/max, and the average ms per KjaFrame section
// plus pre_render / render / cull / skin / post, built from the PERF01 breadcrumbs (perf_io_PERF106_v001.h) of EVERY
// frame.
//  - [kja] perf61=1 turns it on. The default 0 leaves everything exactly as before: PERF01 untouched, no PERF61 code
//    runs.
//  - perf61 on + PERF01 off: PERF01 collection is switched on with a threshold no frame reaches (slow_ms=1e30), so the
//    existing PERF01 path runs (marks + render/cull/skin hook timing) but writes no PERF01 lines. perf61 on + PERF01
//    on: PERF01 lines are unchanged.
//  - add reads pf::cur at the frame edge BEFORE pf::begin resets it, and writes only its own window state.
//  - Percentiles: nearest rank over up to `cap` frames per window (kept=); n, fps, max and the averages count every
//    frame.
//  - Section / hook names are PERF01's: s1 input.. s11 party publish/write/CSV; pre = KjaFrame end -> first render hook
//    (K2 native update); render/cull/skin = our hook time with calls per frame; post = last hook end -> next KjaFrame
//    (K2 native render + present). A section that had no mark in a frame is not averaged for that frame ("-" if never).
// Game thread only. Pure arithmetic on QPC values already read by PERF01; no native K2 addresses.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
namespace perf61 {
namespace pf = kja_perf106::perf01;
enum : unsigned { cap = 4096 };
struct Sum {
    double ms = 0;
    uint32_t n = 0;
    void add(double v) {
        if (v >= 0) {
            ms += v;
            ++n;
        }
    }
    double avg() const { return n ? ms / double(n) : -1.0; }
};
struct Window {
    uint64_t begin = 0;
    uint32_t n = 0, kept = 0, live = 0, paused = 0, gui = 0;
    double max = 0, total = 0;
    Sum sec[pf::sections], kja, tail, pre, post;
    double render = 0, cull = 0, skin = 0;
    uint64_t render_calls = 0, cull_calls = 0, skin_calls = 0;
};
inline bool on = false;
inline Window w{};
inline float ft[cap]{};
inline uint32_t lines = 0;
inline void configure(bool enable) {
    on = enable;
    w = Window{};
    if (on && !pf::on) {
        pf::configure(0);
        pf::on = true;
        pf::slow_ms = 1e30;
    } // collect only: finish never reaches the threshold
}
inline double rank(uint32_t k, double q) { // nearest-rank percentile of ft[0..k)
    if (!k) return -1.0;
    uint32_t i = uint32_t(std::ceil(q * double(k)));
    i = i ? i - 1 : 0;
    if (i >= k) i = k - 1;
    std::nth_element(ft, ft + i, ft + k);
    return double(ft[i]);
}
// t = QPC of the edge that ends the frame recorded in pf::cur. Returns true when out holds a PERF61 line.
inline bool add(uint64_t t, bool live, bool paused, bool gui, char* out, size_t out_cap) {
    if (!on || !pf::freq) return false;
    const pf::Frame& c = pf::cur;
    if (!c.begin || t <= c.begin) return false;
    if (!w.begin) w.begin = c.begin;
    const double total = pf::ms(c.begin, t);
    ++w.n;
    w.total += total;
    if (total > w.max) w.max = total;
    if (w.kept < cap) ft[w.kept++] = float(total);
    uint64_t prev = c.begin;
    for (unsigned i = 1; i < pf::sections; ++i)
        if (c.mark[i]) {
            w.sec[i].add(pf::ms(prev, c.mark[i]));
            prev = c.mark[i];
        }
    const uint64_t kend = c.end ? c.end : prev;
    w.kja.add(pf::ms(c.begin, kend));
    w.tail.add(pf::ms(prev, kend));
    if (c.first_hook) w.pre.add(pf::ms(kend, c.first_hook));
    w.post.add(pf::ms(c.last_hook_end ? c.last_hook_end : kend, t));
    const double f = 1000.0 / double(pf::freq);
    w.render += double(c.render.total) * f;
    w.cull += double(c.cull.total) * f;
    w.skin += double(c.skin.total) * f;
    w.render_calls += c.render.calls;
    w.cull_calls += c.cull.calls;
    w.skin_calls += c.skin.calls;
    w.live += live ? 1u : 0u;
    w.paused += paused ? 1u : 0u;
    w.gui += gui ? 1u : 0u;
    const double span = pf::ms(w.begin, t);
    if (span < 1000.0) return false;
    char sec[pf::sections * 10 + 8]{};
    size_t used = 0;
    for (unsigned i = 1; i < pf::sections; ++i) {
        const double a = w.sec[i].avg();
        const int k = a < 0 ? snprintf(sec + used, sizeof(sec) - used, "%s-", i > 1 ? "," : "")
                            : snprintf(sec + used, sizeof(sec) - used, "%s%.2f", i > 1 ? "," : "", a);
        if (k < 0 || size_t(k) >= sizeof(sec) - used) break;
        used += size_t(k);
    }
    const double n = double(w.n);
    const double p50 = rank(w.kept, .50), p95 = rank(w.kept, .95), p99 = rank(w.kept, .99);
    ++lines;
    snprintf(
        out, out_cap,
        "PERF61 n=%u span_ms=%.0f fps=%.1f ft_ms=%.2f/%.2f/%.2f/%.2f avg_ms=%.2f kja_ms=%.2f sec_ms=[%s] tail_ms=%.2f "
        "pre_ms=%.2f render_ms=%.2f/%.1f cull_ms=%.2f/%.1f skin_ms=%.2f/%.1f post_ms=%.2f live=%u paused=%u gui=%u kept=%u line=%u",
        w.n, span, n * 1000.0 / span, p50, p95, p99, w.max, w.total / n, w.kja.avg(), sec, w.tail.avg(), w.pre.avg(),
        w.render / n, double(w.render_calls) / n, w.cull / n, double(w.cull_calls) / n, w.skin / n,
        double(w.skin_calls) / n, w.post.avg(), w.live, w.paused, w.gui, w.kept, lines);
    w = Window{};
    w.begin = t;
    return true;
}
}
