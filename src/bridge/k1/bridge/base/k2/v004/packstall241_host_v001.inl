// Included by JR01 after the logger and game-thread state.
namespace packstall241 {

inline Cycle cycle;
inline Work work[detail_count]{};
inline PackCounters counts;
inline uint64_t frequency = 0;
constexpr unsigned threshold_ms = 100;

// Included inside packstall241. Read CPU time only at existing native-gap edges.
struct ThreadCpu {
    uint64_t ticks = 0;
    bool valid = false;
};

inline ThreadCpu threadCpu() {
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user)) return {};
    const auto ticks = [](FILETIME time) { return (uint64_t(time.dwHighDateTime) << 32) | time.dwLowDateTime; };
    return {ticks(kernel) + ticks(user), true};
}

struct NativeGapSample {
    Phase before = phase_count, after = phase_count;
    uint64_t begin = 0, end = 0;
    // GetThreadTimes ticks are 100 ns. A negative value marks an unavailable reading.
    int64_t cpu = -1;
    uint64_t ticks() const { return end - begin; }
};

inline ThreadCpu gapStart;
inline NativeGapSample gapLongest, gapSecond;

inline void enterPhase(Phase next, uint64_t now) {
    if (now < cycle.since || cycle.phase == phase_count) return;
    if (cycle.phase == native_gap) {
        const auto end = threadCpu();
        const auto cpu = gapStart.valid && end.valid && end.ticks >= gapStart.ticks
                             ? int64_t(end.ticks - gapStart.ticks)
                             : int64_t(-1);
        const NativeGapSample gap{cycle.last, next, cycle.since, now, cpu};
        if (gap.ticks() > gapLongest.ticks()) {
            gapSecond = gapLongest;
            gapLongest = gap;
        } else if (gap.ticks() > gapSecond.ticks()) {
            gapSecond = gap;
        }
        gapStart = end;
    } else if (next == native_gap) {
        gapStart = threadCpu();
    }
    cycle.enter(next, now);
}

inline bool active() {
    return cycle.begin != 0;
}
inline void boundary(Phase phase) {
    if (active()) enterPhase(phase, kja::now());
}

inline bool beginDroidSuspend() {
    if (GetCurrentThreadId() != game_thread || cycle.phase != native_gap) return false;
    boundary(native_droid_disarm);
    return true;
}
inline void endDroidSuspend() {
    boundary(native_gap);
}

struct WorkScope {
    Detail detail;
    uint64_t started;
    explicit WorkScope(Detail d)
        : detail(d), started(active() && GetCurrentThreadId() == game_thread ? kja::now() : 0) {}
    ~WorkScope() {
        if (started) work[detail].add(started, kja::now());
    }
    WorkScope(const WorkScope&) = delete;
    WorkScope& operator=(const WorkScope&) = delete;
};

inline double ms(uint64_t ticks) {
    return double(ticks) * 1000.0 / double(frequency);
}

inline void edge(unsigned next) {
    if (!frequency) frequency = kja::frequency();
    if (!frequency) return;
    const auto now = kja::now();
    const bool closed = active();
    if (closed) enterPhase(phase_count, now);
    const auto longestGap = gapLongest, secondGap = gapSecond;
    gapLongest = gapSecond = {};
    gapStart = {};
    const auto prev = cycle;
    Work previous[detail_count]{};
    for (unsigned i = 0; i < detail_count; ++i) {
        previous[i] = work[i];
        work[i] = {};
    }
    cycle.start(next, now, frequency * threshold_ms / 1000);
    if (!closed || prev.crossing.phase == phase_count) return;
    const auto& crossed = prev.crossing;
    const auto& worst = prev.longest;
    log("PACKSTALL241 event=slow_frame cycle_frame=%u edge_frame=%u begin=%llu end=%llu hz=%llu "
        "elapsed_ms=%.2f threshold_ms=%u threshold_phase=%s last_complete=%s threshold_seen_qpc=%llu "
        "longest_phase=%s longest_ms=%.2f longest_begin=%llu longest_end=%llu "
        "native_gap_ms=%.2f pack_ms=%.2f classic_pack_ms=%.2f mdjet_ms=%.2f "
        "hunter_av_ms=%.2f droid_sound_ms=%.2f stale_disarm_ms=%.2f bridge_sound_ms=%.2f "
        "probe_ms=%.2f/%u bind_ms=%.2f/%u release_ms=%.2f/%u place_ms=%.2f/%u hunter_sound_ms=%.2f/%u "
        "model_probes=%llu kept=%llu attached=%llu disposed=%llu forgotten=%llu held=%llu parked=%llu "
        "body_changes=%llu invalid_links=%llu refused=%llu",
        prev.frame, next, prev.begin, now, frequency, ms(now - prev.begin), threshold_ms, name(crossed.phase),
        name(crossed.prior), crossed.end, name(worst.phase), ms(worst.ticks()), worst.begin, worst.end,
        ms(prev.totals[native_gap]), ms(prev.totals[hunter_pack]), ms(prev.totals[classic_pack]),
        ms(prev.totals[mdjet_pack]), ms(prev.totals[hunter_av]), ms(prev.totals[droid_sound]),
        ms(prev.totals[native_droid_disarm]), ms(prev.totals[bridge_sound]), ms(previous[pack_probe].ticks),
        previous[pack_probe].calls, ms(previous[pack_bind].ticks), previous[pack_bind].calls,
        ms(previous[pack_release].ticks), previous[pack_release].calls, ms(previous[pack_place].ticks),
        previous[pack_place].calls, ms(previous[hunter_sound].ticks), previous[hunter_sound].calls, counts.modelProbes,
        counts.kept, counts.attached, counts.disposed, counts.forgotten, counts.held, counts.parked, counts.bodyChanges,
        counts.invalidLinks, counts.refused);
    if (longestGap.ticks()) {
        log("GRIPFRAME259 native_gap cycle_frame=%u edge_frame=%u hz=%llu "
            "gap1_before=%s gap1_after=%s gap1_begin=%llu gap1_end=%llu gap1_cpu_100ns=%lld "
            "gap2_before=%s gap2_after=%s gap2_begin=%llu gap2_end=%llu gap2_cpu_100ns=%lld",
            prev.frame, next, frequency, name(longestGap.before), name(longestGap.after), longestGap.begin,
            longestGap.end, longestGap.cpu, name(secondGap.before), name(secondGap.after), secondGap.begin,
            secondGap.end, secondGap.cpu);
    }
}

} // namespace packstall241
