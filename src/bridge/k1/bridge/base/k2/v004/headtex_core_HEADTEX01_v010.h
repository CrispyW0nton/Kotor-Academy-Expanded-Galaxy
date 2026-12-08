#pragma once
// No hooks or disk I/O. Native lifecycle installation remains an integration prerequisite.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace kja_headtex {
inline constexpr const char* columns[] = {"label", "appearance", "part",    "match",    "tex",
                                          "tex_e", "tex_ve",     "tex_vve", "tex_vvve", "flags"};
inline constexpr size_t max_rows = 16384;
struct alignas(4) ResRef {
    char bytes[16]{};
};
static_assert(sizeof(ResRef) == 16, "Native CResRef is exactly 16 bytes, including empty match");
inline bool empty_cell(const std::string& s) {
    return s.empty() || s == "****";
}
inline bool valid_ref(const std::string& s) {
    if (s.empty() || s.size() > 16) return false;
    for (unsigned char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline ResRef resref(const std::string& s) {
    ResRef r{};
    if (valid_ref(s)) std::memcpy(r.bytes, s.data(), s.size());
    return r;
}
inline bool decimal(const std::string& s, unsigned limit, unsigned& out) {
    if (s.empty()) return false;
    unsigned n = 0;
    for (unsigned char c : s) {
        if (c < '0' || c > '9') return false;
        const unsigned d = c - '0';
        if (d > limit || n > (limit - d) / 10) return false;
        n = n * 10 + d;
    }
    out = n;
    return true;
}
struct Row {
    std::string label, match;
    uint16_t appearance = 0;
    std::array<std::string, 5> tex{};
    unsigned flags = 0;
};
struct Table {
    std::map<uint16_t, std::vector<Row>> by_appearance;
    size_t rows = 0;
};
struct Error {
    size_t line = 0;
    std::string reason;
};
using Cells = std::array<std::string, 10>;
// Shared validator for text fixtures and a future native C2DA reader. Build into a temporary Table, then publish
// atomically; a failed load must never expose a prefix.
inline bool add_row(Table& t, const Cells& c, std::string& why) {
    unsigned appearance = 0, flags = 0;
    if (t.rows >= max_rows) {
        why = "row limit";
        return false;
    }
    if (empty_cell(c[0]) || c[0].size() > 64) {
        why = "invalid label";
        return false;
    }
    if (!decimal(c[1], 65534, appearance)) {
        why = "invalid appearance";
        return false;
    }
    if (c[2] != "fe") {
        why = "part must be fe; ff reserved for SKIN01";
        return false;
    }
    if (!decimal(c[9], 7, flags)) {
        why = "unknown flags";
        return false;
    }
    Row r;
    r.label = c[0];
    r.appearance = static_cast<uint16_t>(appearance);
    r.flags = flags;
    if (!empty_cell(c[3])) {
        if (!valid_ref(c[3])) {
            why = "invalid match resref";
            return false;
        }
        r.match = c[3];
    }
    bool any = false;
    for (size_t i = 0; i < 5; ++i) {
        if (empty_cell(c[i + 4])) continue;
        if (!valid_ref(c[i + 4])) {
            why = "invalid texture resref";
            return false;
        }
        r.tex[i] = c[i + 4];
        any = true;
    }
    if (!any) {
        why = "all texture cells empty";
        return false;
    }
    const auto found = t.by_appearance.find(r.appearance);
    if (found != t.by_appearance.end())
        for (const Row& prior : found->second)
            if (prior.match == r.match) {
                why = "duplicate (appearance, match)";
                return false;
            }
    t.by_appearance[r.appearance].push_back(r);
    ++t.rows;
    return true;
}
inline std::vector<std::string> words(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> w;
    std::string v;
    while (in >> v) w.push_back(v);
    return w;
}
// Deliberately strict ASCII V2.0 input for fixtures. Binary V2.b must be decoded by K2's C2DA lookup, never interpreted
// as text. Quoted labels/default rows are refused.
inline bool parse_text(const std::string& text, Table& out, Error& error) {
    error = {};
    Table tmp;
    if (text.size() > 8u * 1024u * 1024u) {
        error.reason = "input limit";
        return false;
    }
    for (unsigned char c : text)
        if (c == 0 || c > 127) {
            error.reason = "ASCII V2.0 required";
            return false;
        }
    std::istringstream stream(text);
    std::string line;
    unsigned stage = 0;
    std::array<size_t, 10> index{};
    size_t number = 0;
    std::set<unsigned> ids;
    while (std::getline(stream, line)) {
        ++number;
        const auto w = words(line);
        if (w.empty()) continue;
        auto fail = [&](const char* why) {
            error = {number, why};
            return false;
        };
        if (stage == 0) {
            if (w != std::vector<std::string>{"2DA", "V2.0"}) return fail("expected 2DA V2.0");
            stage = 1;
            continue;
        }
        if (stage == 1) {
            if (w.size() != 10) return fail("expected ten schema columns");
            for (size_t i = 0; i < 10; ++i) {
                if (std::count(w.begin(), w.end(), columns[i]) != 1) return fail("missing or duplicate column");
                index[i] = static_cast<size_t>(std::find(w.begin(), w.end(), columns[i]) - w.begin());
            }
            stage = 2;
            continue;
        }
        if (w.size() != 11) return fail("row must have index plus ten cells; use **** for empty");
        unsigned id = 0;
        if (!decimal(w[0], 65534, id) || !ids.insert(id).second) return fail("invalid or duplicate row index");
        Cells cells;
        for (size_t i = 0; i < 10; ++i) cells[i] = w[index[i] + 1];
        std::string why;
        if (!add_row(tmp, cells, why)) {
            error = {number, why};
            return false;
        }
    }
    if (stage != 2) {
        error = {number, "missing header"};
        return false;
    }
    // Deterministic order: primary wildcard FIRST, then named overrides. RE.
    // 0x426D00 compares logicalName (+0x7C), but 0x4269F0 can alias materials
    // by image/palette cache key. Named plans REQUIRE an engine qualification gate.
    for (auto& group : tmp.by_appearance)
        std::stable_sort(group.second.begin(), group.second.end(),
                         [](const Row& a, const Row& b) { return a.match < b.match; });
    out = std::move(tmp);
    return true;
}

// Import already-decoded native text OR binary cells. This is deliberately not another 2DA parser. Reader owns the
// resource for the complete synchronous call. shape(int& rows,int& columns), column_index(name,int&),
// cell(row,name,string&) return false on faults; an empty valid cell is success with an empty string. A table is
// published only after complete validation, never as a partial prefix.
template <class Reader> bool read_decoded_table(Reader& reader, Table& out, Error& error) {
    error = {};
    Table next;
    int rows = 0, count = 0;
    if (!reader.shape(rows, count) || rows < 0 || rows > static_cast<int>(max_rows) || count != 10) {
        error.reason = "invalid decoded table dimensions";
        return false;
    }
    std::set<int> indices;
    for (const char* name : columns) {
        int index = -1;
        if (!reader.column_index(name, index) || index < 0 || index >= count || !indices.insert(index).second) {
            error.reason = "missing, duplicate or invalid decoded column";
            return false;
        }
    }
    for (int row = 0; row < rows; ++row) {
        error.line = static_cast<size_t>(row) + 1;
        Cells cells;
        for (size_t col = 0; col < 10; ++col) {
            if (!reader.cell(row, columns[col], cells[col])) {
                error.reason = "decoded cell read failed";
                return false;
            }
            // Native cell reads are bounded; mocks must obey the same contract.
            if (cells[col].size() > 255 || cells[col].find('\0') != std::string::npos) {
                error.reason = "invalid decoded cell length";
                return false;
            }
        }
        if (!add_row(next, cells, error.reason)) return false;
    }
    for (auto& group : next.by_appearance)
        std::stable_sort(group.second.begin(), group.second.end(),
                         [](const Row& a, const Row& b) { return a.match < b.match; });
    out.by_appearance.swap(next.by_appearance);
    std::swap(out.rows, next.rows);
    error = {};
    return true;
}

// Future native resource owner contract: allowed precedes any acquisition; open("kja_headtex") uses K2 lookup; close is
// safe even after partial open, releases all owned state, returns false on cleanup failure and NEVER retries. RAII
// covers C++ failures; thin native calls separately catch SEH. The production resource owner is supplied by the native
// adapter; tests use the same owner logic.
template <class Provider> bool load_resource_table(Provider& provider, Table& out, Error& error) {
    error = {};
    if (!provider.allowed()) {
        error.reason = "resource gate closed";
        return false;
    }
    struct Lease {
        Provider& owner;
        bool pending = true;
        bool close() noexcept {
            if (!pending) return true;
            pending = false;
            try {
                return owner.close();
            } catch (...) {
                return false;
            }
        }
        ~Lease() { close(); }
    } lease{provider};
    try {
        if (!provider.open("kja_headtex")) {
            error.reason = "resource unavailable";
            return false;
        }
        Table next;
        if (!read_decoded_table(provider, next, error)) return false;
        if (!lease.close()) {
            error.reason = "resource cleanup failed";
            return false;
        }
        out.by_appearance.swap(next.by_appearance);
        std::swap(out.rows, next.rows);
        return true;
    } catch (...) {
        error.reason = "resource import exception";
        return false;
    }
}

// Common ownership state machine, also used with the real native API. Storage is local; no resource/table address is
// retained once the synchronous import ends.
template <class Api> struct OwnedDecodedTable {
    Api& api;
    typename Api::Storage storage{};
    bool constructed = false, attempted = false, closed = false;
    explicit OwnedDecodedTable(Api& value) : api(value) {}
    OwnedDecodedTable(const OwnedDecodedTable&) = delete;
    OwnedDecodedTable& operator=(const OwnedDecodedTable&) = delete;
    bool allowed() { return api.allowed(); }
    bool open(const char* name) {
        if (attempted || closed) return false;
        attempted = true;
        if (!api.exists(name)) return false;
        if (!api.construct(storage, name, constructed)) return false;
        return constructed && api.load(storage);
    }
    bool close() noexcept {
        if (closed) return true;
        closed = true;
        if (!constructed) return true;
        constructed = false; // clear BEFORE destruction, including fault paths
        try {
            return api.destroy(storage);
        } catch (...) {
            return false;
        }
    }
    ~OwnedDecodedTable() { close(); }
    bool shape(int& rows, int& count) { return constructed && !closed && api.shape(storage, rows, count); }
    bool column_index(const char* name, int& index) {
        return constructed && !closed && api.column_index(storage, name, index);
    }
    bool cell(int row, const char* name, std::string& out) {
        return constructed && !closed && api.cell(storage, row, name, out);
    }
};

inline int tier(int alignment) {
    if (alignment < 0 || alignment > 100) return -1;
    if (alignment < 11) return 4;
    if (alignment < 21) return 3;
    if (alignment < 31) return 2;
    if (alignment < 41) return 1;
    return 0;
}
struct Choice {
    int requested = -1, selected = -1;
    const std::string* texture = nullptr;
};
inline Choice choose(const Row& row, int alignment) {
    Choice c;
    c.requested = tier(alignment);
    for (int i = c.requested; i >= 0; --i)
        if (!row.tex[static_cast<size_t>(i)].empty()) {
            c.selected = i;
            c.texture = &row.tex[static_cast<size_t>(i)];
            break;
        }
    return c;
}
enum class Path { game, preview };
enum class Reason { head_build, alignment, area_reload };
struct Event {
    uint64_t serial = 0;
    uint16_t appearance = 0;
    int alignment = 100;
    Path path = Path::game;
    Reason reason = Reason::head_build;
    bool native_complete = false;
};
struct Apply {
    uint64_t serial = 0;
    uint16_t appearance = 0;
    int requested = 0, selected = 0;
    Path path = Path::game;
    std::string match, texture;
    bool dispatched = false;
};
struct Counters {
    uint64_t events = 0, skipped = 0, attempts = 0, dispatched = 0, missing = 0, missing_logs = 0, absent_head = 0,
             invalid = 0, failed = 0;
};
struct Runtime {
    bool enabled = false, preview = true, logging = true;
    Counters count{};
    std::set<std::string> missing_logged;
    std::array<Apply, 8> last{};
    size_t last_count = 0, next = 0;
    void remember(const Apply& a) {
        last[next] = a;
        next = (next + 1) % 8;
        if (last_count < 8) ++last_count;
    }
};
// Seam contract: one invocation at the end of a SYNCHRONOUS native transaction. No pointer, dedup key, or creature
// lifetime survives this function. Nested hooks must coalesce before entering here. Serial is telemetry only, not a
// stale cache. Engine: allowed, supports_named_match, head_present, exists(ResRef,type), apply(match,replacement),
// missing(name,error), applied(Apply). Native implementation guards each call by SEH.
template <class Engine> void after_native(Runtime& rt, const Table& table, const Event& event, Engine& engine) {
    if (!rt.enabled || (event.path == Path::preview && !rt.preview)) return;
    if (!engine.allowed()) return;
    ++rt.count.events;
    if (!event.native_complete || tier(event.alignment) < 0) {
        ++rt.count.invalid;
        return;
    }
    const auto found = table.by_appearance.find(event.appearance);
    if (found == table.by_appearance.end()) {
        ++rt.count.skipped;
        return;
    }
    // Check the complete selected plan before ANY wildcard mutation. Native S2 refuses named matches until its
    // cache/material identity fixture is qualified.
    for (const Row& row : found->second) {
        const unsigned mask = event.path == Path::preview ? 1u : 2u;
        if ((row.flags & mask) && !row.match.empty() && choose(row, event.alignment).texture &&
            !engine.supports_named_match()) {
            ++rt.count.invalid;
            return;
        }
    }
    struct Planned {
        const Row* row;
        Choice choice;
    };
    std::vector<Planned> plan;
    bool missing_any = false;
    // Preflight the whole event. Otherwise a wildcard applied first could replace hair with skin when the later named
    // hair replacement is missing.
    for (const Row& row : found->second) {
        const unsigned mask = event.path == Path::preview ? 1u : 2u;
        if (!(row.flags & mask)) continue;
        const Choice c = choose(row, event.alignment);
        if (!c.texture) continue;
        const auto replacement = resref(*c.texture);
        if (!engine.exists(replacement, 3) && !engine.exists(replacement, 0xbbf)) {
            ++rt.count.missing;
            missing_any = true;
            if (rt.logging && rt.missing_logged.insert(*c.texture).second) {
                engine.missing(*c.texture, (row.flags & 4u) != 0);
                ++rt.count.missing_logs;
            }
        }
        plan.push_back({&row, c});
    }
    if (missing_any || plan.empty()) return;
    for (const Planned& p : plan) {
        const Row& row = *p.row;
        const Choice c = p.choice;
        if (!engine.head_present()) {
            ++rt.count.absent_head;
            return;
        }
        const auto replacement = resref(*c.texture);
        ++rt.count.attempts;
        Apply a{event.serial, event.appearance, c.requested, c.selected, event.path, row.match, *c.texture, false};
        a.dispatched = engine.apply(resref(row.match), replacement);
        if (a.dispatched)
            ++rt.count.dispatched;
        else
            ++rt.count.failed;
        rt.remember(a);
        if (rt.logging) engine.applied(a);
    }
}

// Stack-owned transaction aggregates nested native head/alignment notifications. One finish at the OUTERMOST return
// applies once, after all native texture writes. No native pointer or frame-spanning cache. The native adapter must
// supply the desired descriptor row and captured alignment argument; neither is guessed.
struct Transaction {
    Event event;
    unsigned depth = 1;
    bool relevant = false, finished = false, valid = true;
    explicit Transaction(Event initial) : event(initial) { event.native_complete = false; }
    void enter() {
        if (finished || depth == 0)
            valid = false;
        else
            ++depth;
    }
    void head_built(uint16_t desired_row) {
        if (finished || depth == 0) {
            valid = false;
            return;
        }
        event.appearance = desired_row;
        relevant = true;
    }
    void aligned(int current_alignment) {
        if (finished || depth == 0) {
            valid = false;
            return;
        }
        event.alignment = current_alignment;
        relevant = true;
    }
    template <class Engine> void leave(Runtime& rt, const Table& table, Engine& engine) {
        if (finished || depth == 0) return;
        if (--depth) return;
        finished = true;
        if (valid && relevant) {
            event.native_complete = true;
            after_native(rt, table, event, engine);
        }
    }
};

// S3: synchronous dispatcher. Frames are owned by native wrapper stacks. Only the stack link lives in the dispatcher,
// and it is cleared before root emission. Identity is an opaque creature token here, never dereferenced in the core.
enum class Operation { appearance, head, alignment };
struct Capture {
    uintptr_t creature = 0;
    uint16_t row = 0;
    int alignment = 100;
    Path path = Path::game;
    bool valid = false, classified = false;
};
struct LifecycleFrame {
    LifecycleFrame* previous = nullptr;
    LifecycleFrame* root = nullptr;
    uintptr_t creature = 0;
    Event event{};
    Operation operation = Operation::appearance;
    bool linked = false, valid = false, classified = false, relevant = false;
    bool require_head = false, observed_head = false;
};
struct LifecycleCounters {
    uint64_t entered = 0, roots = 0, coalesced = 0, emitted = 0, suppressed = 0, failed_native = 0, invalid_capture = 0,
             unclassified = 0, invariant_faults = 0;
};
struct Completion {
    uintptr_t creature = 0;
    Event event{};
    bool emit = false;
};
class Lifecycle {
    LifecycleFrame* top_ = nullptr;
    uint64_t serial_ = 0;

public:
    LifecycleCounters count{};
    bool idle() const noexcept { return top_ == nullptr; }
    void begin(LifecycleFrame& f, Operation op, const Capture& c, bool require_head = false) noexcept {
        // Reusing an active frame is a caller bug. Preserve the existing stack.
        if (f.linked) {
            ++count.invariant_faults;
            if (f.root) f.root->valid = false;
            return;
        }
        f = {};
        f.previous = top_;
        f.creature = c.creature;
        f.operation = op;
        f.valid = c.valid && c.creature != 0 && c.row != 0xffff && tier(c.alignment) >= 0;
        f.classified = c.classified;
        f.require_head = require_head;
        f.event = {
            ++serial_, c.row, c.alignment, c.path, op == Operation::alignment ? Reason::alignment : Reason::head_build,
            false};
        for (auto* p = top_; p; p = p->previous)
            if (c.creature && p->creature == c.creature) {
                f.root = p->root;
                break;
            }
        if (!f.root) {
            f.root = &f;
            ++count.roots;
        } else {
            ++count.coalesced;
            if (!f.valid) f.root->valid = false;
            // A nested unclassified callback inherits the established same-object path. A contradictory positive
            // classification invalidates the batch.
            if (c.classified && f.root->classified && c.path != f.root->event.path) f.root->valid = false;
        }
        if (!f.valid) ++count.invalid_capture;
        f.linked = true;
        top_ = &f;
        ++count.entered;
    }
    Completion end(LifecycleFrame& f, const Capture& c, bool native_ok) noexcept {
        Completion out;
        if (!f.linked) {
            ++count.invariant_faults;
            return out;
        }
        if (top_ != &f) {
            // Never leave a dangling link if a client violates LIFO. Quarantine all frames; this invocation and later
            // unmatched ends emit nothing.
            ++count.invariant_faults;
            while (top_) {
                auto* p = top_;
                top_ = p->previous;
                p->linked = false;
                p->root = nullptr;
                p->previous = nullptr;
            }
            return out;
        }
        auto* root = f.root;
        const bool stable = c.valid && c.creature == f.creature && c.creature != 0;
        if (!native_ok) {
            root->valid = false;
            ++count.failed_native;
        }
        if (!stable) {
            root->valid = false;
            ++count.invalid_capture;
        }
        if (c.classified && root->classified && c.path != root->event.path) root->valid = false;
        if (native_ok && stable && f.valid) {
            if (f.operation == Operation::head) {
                root->event.appearance = f.event.appearance; // captured desired descriptor, never committed row
                root->relevant = true;
                for (auto* p = top_; p; p = p->previous)
                    if (p->creature == f.creature) p->observed_head = true;
            } else if (f.operation == Operation::alignment) {
                root->event.alignment = f.event.alignment; // supplied short, not subsequently clamped stats
                root->event.reason = Reason::alignment;
                root->relevant = true;
            }
        }
        // Native UpdateAppearance ignores RebuildHeadAppearance's return value. A missing/failed head notification must
        // never become success here.
        if (f.require_head && !f.observed_head) root->valid = false;
        top_ = f.previous;
        f.previous = nullptr;
        f.linked = false;
        if (root == &f) {
            if (!root->classified) ++count.unclassified;
            out.creature = f.creature;
            out.event = f.event;
            out.emit = f.valid && f.classified && f.relevant;
            out.event.native_complete = out.emit;
            if (out.emit)
                ++count.emitted;
            else
                ++count.suppressed;
        }
        f.root = nullptr;
        f.creature = 0;
        return out;
    }
};

// Confirmed direct-call return PCs from the exact image. An unknown caller is NOT presumed to be gameplay. In-game
// character/party GUI proxies use bit1; only chargen uses bit0. CHARGEN05's DLL path has a separate classifier.
inline bool classify_update_caller(uintptr_t pc, Path& path) noexcept {
    switch (pc) {
        case 0x7748bc:
        case 0x805fa3:
        case 0x8060d6:
        case 0x84f356:
        case 0x8812d8:
        case 0x89f392: path = Path::game; return true;
        case 0x8f9dd9:
        case 0x9066aa:
        case 0x918512: path = Path::preview; return true;
        default: return false;
    }
}
inline bool classify_alignment_caller(uintptr_t pc, Path& path) noexcept {
    if (pc == 0x77d305) {
        path = Path::game;
        return true;
    }
    if (pc == 0x84f3a4) {
        path = Path::game;
        return true;
    }
    return false; // 0x76d4cc inherits the same-creature outer frame
}
struct HookWriteResult {
    bool installed = false, rollback_complete = true;
    unsigned writes = 0;
};
// Backend read verifies the whole original site; write(i,restore) may fail after a partial write. Always roll back the
// failed site as well as preceding sites. Retain trampolines if restoration cannot be verified: wrappers must still be
// able to forward safely while runtime.enabled remains false.
template <class Backend> HookWriteResult install_hook_batch(Backend& io, size_t count, bool qualified) noexcept {
    HookWriteResult result;
    if (!qualified || !count) return result;
    for (size_t i = 0; i < count; ++i)
        if (!io.matches(i, true)) return result;
    for (size_t i = 0; i < count; ++i) {
        ++result.writes;
        if (io.write(i, false) && io.matches(i, false)) continue;
        for (size_t n = i + 1; n > 0; --n) {
            const bool wrote = io.write(n - 1, true);
            const bool verified = io.matches(n - 1, true);
            if (!wrote || !verified) result.rollback_complete = false;
        }
        return result;
    }
    result.installed = true;
    return result;
}

} // namespace kja_headtex
