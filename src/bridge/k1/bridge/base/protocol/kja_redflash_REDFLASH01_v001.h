// Single-threaded JKA combat policy. No renderer, VM, or wire dependency.
#pragma once
#include <cmath>
#include <cstdint>

namespace kja_redflash {
using Tick = std::uint64_t;
constexpr unsigned Victims = 3; // Controlled body plus two live companions.
constexpr Tick MinLeadMs[] = {550, 450, 450};
constexpr Tick MaxLeadMs = 5000;
constexpr Tick PhaseSlackMs = 120;
constexpr Tick HostReceiptMs = 300;
constexpr Tick DashGraceMs = 85;
constexpr Tick GetUpMs = 600;
constexpr Tick KnockCooldownMs = 4000;
constexpr Tick FinalFlashMs = 90;
constexpr Tick RecoveryFloorMs = 450;
constexpr float DashDistance = 0.08f; // Metres of actual horizontal travel since action onset.
constexpr unsigned CompanionPercent = 50;

enum class Difficulty : std::uint8_t { Easy, Normal, Hard };
enum class Family : std::uint8_t { Humanoid, Large, Pack, Droid, Ranged, Force, Boss, Count };
constexpr unsigned MaxHpPercent[] = {24, 34, 16, 28, 24, 28, 34};
constexpr Tick KnockMs[] = {2000, 2500, 2000, 2500, 2000, 2000, 2500};
static_assert(sizeof(MaxHpPercent) / sizeof(*MaxHpPercent) == unsigned(Family::Count));
static_assert(sizeof(KnockMs) / sizeof(*KnockMs) == unsigned(Family::Count));

struct Vec {
    float x = 0, y = 0, z = 0;
};
inline bool finite(Vec v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline float clamp(float x, float low, float high) {
    return x < low ? low : x > high ? high : x;
}

struct Actor {
    std::uint32_t id = 0, generation = 0;
    bool valid() const { return id && generation; }
    bool operator==(Actor b) const { return id == b.id && generation == b.generation; }
};
struct Key {
    std::uint32_t epoch = 0, owner = 0, clip = 0, move = 0;
    std::uint64_t serial = 0;
    Actor attacker{}, target{};
    bool valid() const {
        return epoch && owner && clip && move && serial && attacker.valid() && target.valid() &&
               attacker.id != target.id;
    }
    bool operator==(const Key& b) const {
        return epoch == b.epoch && owner == b.owner && clip == b.clip && move == b.move && serial == b.serial &&
               attacker == b.attacker && target == b.target;
    }
};

enum class ShapeKind : std::uint8_t { Disc, Capsule, Authored };
struct Shape {
    ShapeKind kind = ShapeKind::Disc;
    Vec a{}, b{};
    float radius = 0, bottom = 0, top = 0; // Closed footprint and absolute Z band.
};
struct Body {
    Vec feet{};
    float radius = 0, height = 0;
};
inline bool shape_ok(const Shape& s) {
    return unsigned(s.kind) <= unsigned(ShapeKind::Authored) && finite(s.a) && finite(s.b) && std::isfinite(s.radius) &&
           s.radius > 0 && std::isfinite(s.bottom) && std::isfinite(s.top) && s.top > s.bottom;
}
inline bool body_ok(const Body& b) {
    return finite(b.feet) && std::isfinite(b.height) && std::isfinite(b.radius) && b.height > 0 && b.radius > 0;
}
inline Vec nearest(const Shape& s, Vec p) {
    if (s.kind == ShapeKind::Disc) return s.a;
    const float dx = s.b.x - s.a.x, dy = s.b.y - s.a.y;
    const float side2 = dx * dx + dy * dy;
    const float t = side2 > 0 ? clamp(((p.x - s.a.x) * dx + (p.y - s.a.y) * dy) / side2, 0.0f, 1.0f) : 0.0f;
    return {s.a.x + t * dx, s.a.y + t * dy, s.a.z};
}
inline bool contains(const Shape& s, const Body& b) {
    if (!shape_ok(s) || !body_ok(b) || s.kind == ShapeKind::Authored || b.feet.z > s.top ||
        b.feet.z + b.height < s.bottom)
        return false;
    const Vec q = nearest(s, b.feet);
    const float dx = b.feet.x - q.x, dy = b.feet.y - q.y, r = s.radius + b.radius;
    return dx * dx + dy * dy <= r * r;
}
inline Vec dodge_direction(const Shape& s, const Body& b) {
    if (!shape_ok(s) || !body_ok(b)) return {};
    const Vec q = nearest(s, b.feet);
    float dx = b.feet.x - q.x, dy = b.feet.y - q.y;
    float length = std::sqrt(dx * dx + dy * dy);
    if (length == 0) {
        dx = s.a.y - s.b.y;
        dy = s.b.x - s.a.x;
        length = std::sqrt(dx * dx + dy * dy);
    }
    return length > 0 ? Vec{dx / length, dy / length, 0} : Vec{1, 0, 0};
}

struct Begin {
    Key key{};
    Family family = Family::Humanoid;
    Difficulty difficulty = Difficulty::Normal;
    Tick lead_ms = 0;
    Shape shape{};
    Vec emitter{};
    float bounds_radius = 0;
    bool ground_mark = false;
};
struct Protection {
    bool plot = false, dialogue = false, cutscene = false, dead = false;
    bool down = false, held = false, getup = false, hp_floor = false, lesson = false;
    bool blocks_hit() const { return plot || dialogue || cutscene || dead || down || held || getup; }
};
struct Target {
    Actor actor{};
    Body body{};
    Protection guard{};
    Tick dash_started = 0;
    float dash_travel = 0;
    bool current = false, line_clear = false, overlap = false;
    bool dash_edge = false, companion = false;
};
struct Contact {
    Key key{};
    int phase_before_ms = 0, phase_after_ms = 0, marker_ms = 0;
    bool qualified = false;
    unsigned count = 0;
    Target targets[Victims]{};
};
struct Punish {
    Actor target{};
    unsigned percent = 0;
    Tick knock_ms = 0;
    bool keep_alive = false;
};
struct Request {
    Key key{};
    Tick expires = 0;
    unsigned count = 0;
    Punish victims[Victims]{};
};
enum class Applied : std::uint8_t { Refused, Damaged, Killed };
struct Result {
    Actor actor{};
    Applied applied = Applied::Refused;
    unsigned hp_lost = 0;
    bool down_observed = false;
};
struct Receipt {
    unsigned count = 0;
    Result victims[Victims]{};
};
enum class Event : std::uint8_t { Warning, Clear, Evade, Hit, KnockRefused, HostRefused };
struct Events {
    void* ctx = nullptr;
    // Warning carries the Begin payload on the stack. Copy it synchronously.
    void (*notify)(void*, Event, const Begin&) = nullptr;
    // Enqueue once, with the payload copied. Never call back into Service synchronously.
    bool (*enqueue)(void*, const Request&) = nullptr;
};
enum class Decision : std::uint8_t { Ignore, Refused, Evaded, Queued };

inline unsigned damage(unsigned maximum, unsigned current, const Punish& hit) {
    if (!maximum || !current || !hit.percent || hit.percent >= 100) return 0;
    // Round the percentage once. Full health always leaves at least one HP.
    const auto raw = unsigned((std::uint64_t(maximum) * hit.percent + 50u) / 100u);
    const unsigned floor = (hit.keep_alive || current >= maximum) ? 1u : 0u;
    const unsigned cap = current - floor;
    const unsigned positive = raw ? raw : 1u;
    return positive < cap ? positive : cap;
}

struct Warning {
    const Begin* move = nullptr;
    float buildup = 0;
    bool final_flash = false;
};

class Service {
public:
    bool begin(const Begin& move, Tick now, bool lane_live, const Events& events) {
        const unsigned difficulty = unsigned(move.difficulty);
        if (!lane_live || !events.notify || !events.enqueue || pending_ || stage_ || !move.key.valid() ||
            (epoch_ && move.key.epoch != epoch_) || move.key.serial <= last_serial_ ||
            difficulty >= sizeof(MinLeadMs) / sizeof(*MinLeadMs) || unsigned(move.family) >= unsigned(Family::Count) ||
            move.lead_ms < MinLeadMs[difficulty] || move.lead_ms > MaxLeadMs || !shape_ok(move.shape) ||
            !finite(move.emitter) || !std::isfinite(move.bounds_radius) || move.bounds_radius <= 0 ||
            cooling(move.key.target, now))
            return false;
        epoch_ = move.key.epoch;
        last_serial_ = move.key.serial;
        move_ = move;
        armed_at_ = now;
        stage_ = true;
        events.notify(events.ctx, Event::Warning, move_);
        return true;
    }

    bool cancel(const Key& key, const Events& events) {
        if ((!stage_ && !pending_) || !(key == move_.key)) return false;
        if (stage_ && events.notify) events.notify(events.ctx, Event::Clear, move_);
        stage_ = false;
        pending_ = false;
        request_ = {};
        return true;
    }

    Warning warning(Tick now) const {
        if (!stage_ || now < armed_at_ || now - armed_at_ > move_.lead_ms + PhaseSlackMs) return {};
        const Tick elapsed = now - armed_at_;
        return {&move_, clamp(float(elapsed) / float(move_.lead_ms), 0.0f, 1.0f),
                elapsed + FinalFlashMs >= move_.lead_ms};
    }

    Decision resolve(const Contact& contact, Tick now, const Events& events) {
        if (!stage_ || !(contact.key == move_.key)) return Decision::Ignore;
        if (!contact.qualified || !contact.count || contact.count > Victims || contact.targets[0].companion ||
            !(contact.targets[0].actor == contact.key.target) || now < armed_at_ || contact.marker_ms < 0 ||
            contact.phase_before_ms >= contact.marker_ms || contact.phase_after_ms < contact.marker_ms)
            return Decision::Ignore;
        const Tick elapsed = now - armed_at_;
        const Tick offset = elapsed > move_.lead_ms ? elapsed - move_.lead_ms : move_.lead_ms - elapsed;
        if (offset > PhaseSlackMs || elapsed < MinLeadMs[unsigned(move_.difficulty)]) {
            cancel(contact.key, events);
            return Decision::Refused;
        }
        if (!contact.targets[0].current || contact.targets[0].guard.blocks_hit()) {
            cancel(contact.key, events);
            return Decision::Refused;
        }
        Request request{};
        request.key = contact.key;
        request.expires = now + HostReceiptMs;
        bool primary_evaded = false;
        const unsigned family = unsigned(move_.family);
        for (unsigned i = 0; i < contact.count; ++i) {
            const Target& target = contact.targets[i];
            if (i && !target.companion) continue;
            if (!target.current || !target.actor.valid() || !body_ok(target.body) ||
                target.actor.id == contact.key.attacker.id || target.guard.blocks_hit() || cooling(target.actor, now))
                continue;
            bool repeated = false;
            for (unsigned j = 0; j < i; ++j)
                if (target.actor.id == contact.targets[j].actor.id) repeated = true;
            if (repeated) continue;
            const bool inside =
                move_.shape.kind == ShapeKind::Authored ? target.overlap : contains(move_.shape, target.body);
            const bool grace = target.dash_edge && target.dash_started >= armed_at_ && target.dash_started <= now &&
                               now - target.dash_started <= DashGraceMs && std::isfinite(target.dash_travel) &&
                               target.dash_travel >= DashDistance;
            if (!inside || !target.line_clear || grace) {
                if (!i) primary_evaded = true;
                continue;
            }
            const unsigned percent = MaxHpPercent[family];
            request.victims[request.count++] = {
                target.actor, target.companion ? (percent * CompanionPercent + 50u) / 100u : percent, KnockMs[family],
                target.companion || target.guard.lesson || target.guard.hp_floor};
        }
        stage_ = false;
        if (events.notify) events.notify(events.ctx, Event::Clear, move_);
        if (primary_evaded && events.notify) events.notify(events.ctx, Event::Evade, move_);
        if (!request.count) return primary_evaded ? Decision::Evaded : Decision::Refused;
        request_ = request;
        pending_ = true;
        if (events.enqueue && events.enqueue(events.ctx, request_)) return Decision::Queued;
        pending_ = false;
        request_ = {};
        if (events.notify) events.notify(events.ctx, Event::HostRefused, move_);
        return Decision::Refused;
    }

    bool acknowledge(const Key& key, const Receipt& receipt, Tick now, const Events& events) {
        if (!pending_ || !(key == request_.key) || now > request_.expires || receipt.count != request_.count)
            return false;
        for (unsigned i = 0; i < receipt.count; ++i) {
            const Result& result = receipt.victims[i];
            if (!(result.actor == request_.victims[i].target) || unsigned(result.applied) > unsigned(Applied::Killed) ||
                (result.applied == Applied::Refused && (result.hp_lost || result.down_observed)) ||
                (result.applied != Applied::Refused && !result.hp_lost) ||
                (result.applied == Applied::Killed && result.down_observed))
                return false;
        }
        pending_ = false;
        for (unsigned i = 0; i < receipt.count; ++i) {
            const Result& result = receipt.victims[i];
            if (result.applied != Applied::Refused && events.notify) events.notify(events.ctx, Event::Hit, move_);
            if (result.down_observed) {
                remember(result.actor, now + KnockCooldownMs);
            } else if (result.applied == Applied::Damaged && events.notify) {
                events.notify(events.ctx, Event::KnockRefused, move_);
            }
        }
        request_ = {};
        return true;
    }

    void tick(Tick now, bool lane_live, const Events& events) {
        const bool timed_out = (stage_ && now >= armed_at_ && now - armed_at_ > move_.lead_ms + PhaseSlackMs) ||
                               (pending_ && now > request_.expires);
        if (!lane_live || timed_out) cancel(move_.key, events);
    }
    bool pending() const { return pending_; }
    void reset(const Events& events) {
        cancel(move_.key, events);
        *this = Service{};
    }

private:
    struct Lockout {
        Actor target{};
        Tick until = 0;
    };
    bool cooling(Actor actor, Tick now) const {
        for (const Lockout& entry : locks_)
            if (entry.target == actor && now < entry.until) return true;
        return false;
    }
    void remember(Actor actor, Tick until) {
        Lockout* slot = &locks_[0];
        for (Lockout& entry : locks_) {
            if (entry.target == actor) {
                slot = &entry;
                break;
            }
            if (entry.until < slot->until) slot = &entry;
        }
        *slot = {actor, until};
    }
    Begin move_{};
    Tick armed_at_ = 0;
    std::uint64_t last_serial_ = 0;
    std::uint32_t epoch_ = 0;
    bool stage_ = false, pending_ = false;
    Request request_{};
    Lockout locks_[16]{};
};
} // namespace kja_redflash
