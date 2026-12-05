// Included from kja_game.cpp after equipment and CastGuard state.
#include "kja_throwfix02_api_v001.h"
#include "sabercontact147_wire_v001.h"

extern bool KJA_CompIdentity(gentity_t*, uint32_t&, uint32_t&);

namespace kja_paid_throw {
using namespace kja_throwfix02;
Link link;
SaberImageLink image_link;
Grant grant{};
Echo echo{};
bool flying = false;
unsigned index = 0;
float units = 0;
constexpr float jetflight50_range_m=36.f;
float jetflight50_farthest_m=0.f;
vec3_t jetflight50_launch{};
int aim_time = 0, at_end = 0;
End result = End::miss;
vec3_t miss_point{};

void push() {
    echo.stamp = GetTickCount64();
    if (link.data) publish(link.data->echo, echo);
}

Point point(const float* p) { return {p[0]/units, p[1]/units, p[2]/units}; }

void image(gentity_t*, const float*, const float*);

#include "sabercontact147_peer_v001.inl"

void frame(gentity_t* self) {
    const bool allowed = CastGuardEligible(self) && !CastGuardInterrupted(self) &&
        kja_input_ja02::state.drawn && !kja_classic::cursor(input) &&
        !KJA_NpcFrozen(self) && KJA_OriginalSaberThrow();
    Grant next{};
    const uint64_t now = GetTickCount64();
    if (link.open(false) && read(link.data->grant, next) && next.host == link.data->host &&
        fresh(next.stamp, now)) grant = next;
    kja_loadout gear{};
    kja_get_loadout(&input, &gear);
    units = mapping.data ? mapping.data->units_per_metre : 0;
    const bool scope = kja_valid_loadout(&gear) && gear.player_id == grant.player &&
        gear.right.object_id == grant.item && std::isfinite(units) && units > 0;
    const bool valid = allowed && scope && fresh(grant.stamp, now);

    if (flying && (!valid || grant.token != echo.token || grant.host != echo.host || now >= grant.expires ||
                   !self->client->ps.saberInFlight)) {
        KJA_PaidThrowCancel(self);
        KJA_PaidThrowEnd(!valid ? End::stun : grant.token != echo.token ? End::mode_switch :
                         now >= grant.expires ? End::timeout : result);
    }
    if (echo.host != grant.host || echo.player != gear.player_id ||
        echo.area != grant.area || echo.item != gear.right.object_id) {
        echo = {};
        echo.host = grant.host;
        echo.player = gear.player_id;
        echo.area = grant.area;
        echo.item = gear.right.object_id;
    }
    echo.ready = valid && !grant.token && KJA_PaidThrowReady(self);
    // Let an interruption clear an already-issued grant before it can launch.
    if (!flying && grant.token && grant.token != echo.token) {
        if (valid && now < grant.expires && grant.count <= (grant.rank ? kja_throwfix06::contacts : max_targets) && KJA_PaidThrowReady(self)) {
            echo.token = grant.token;
            echo.contacts = 0;
            echo.outbound = 0;
            echo.terminal = End::none;
            index = 0;
            aim_time = at_end = 0;
            result = End::miss;
        } else {
            echo.token = grant.token;
            echo.contacts = 0;
            echo.outbound = 0;
            echo.terminal = End::no_launch;
        }
    }
    if (flying && self && self->client) {
        if (grant.rank && grant.live_targets==1) result=End::hit;
        const int n = self->client->ps.saberEntityNum;
        if (n > 0 && n < ENTITYNUM_WORLD)
            image(&g_entities[n], g_entities[n].currentOrigin, g_entities[n].currentAngles);
    }
    push();
}

gentity_t* find(Target target) {
    for (int i = 1; i < globals.num_entities; ++i) {
        auto* candidate = &g_entities[i];
        uint32_t id = 0, generation = 0;
        if (candidate->inuse && candidate->health > 0 &&
            KJA_CompIdentity(candidate, id, generation) &&
            id == target.id && generation == target.generation) return candidate;
    }
    return nullptr;
}
}

bool KJA_PaidThrowActive(const gentity_t* self) {
    return self && self->s.number == 0 && kja_paid_throw::flying;
}

bool KJA_PaidThrowStart(gentity_t* self) {
    using namespace kja_paid_throw;
    if (!self || self->s.number || !grant.token || grant.token != echo.token ||
        echo.terminal != End::none || flying || !fresh(grant.stamp, GetTickCount64()) ||
        GetTickCount64() >= grant.expires || !KJA_PaidThrowReady(self)) return false;
    vec3_t direction;
    AngleVectors(self->client->ps.viewangles, direction, nullptr, nullptr);
    VectorMA(self->client->renderInfo.handRPoint,jetflight50_range_m*units,direction,miss_point);
    VectorCopy(self->client->renderInfo.handRPoint,jetflight50_launch);
    jetflight50_farthest_m=0.f;
    gi.Printf("JETFLIGHT50 throw_begin token=%u range_m=%.1f units_per_m=%.1f\n",
              echo.token,double(jetflight50_range_m),double(units));
    reset_sweeps();
    flying = true;
    gi.Printf("THROWFIX02 launch token=%u targets=%u\n", echo.token, grant.count);
    return true;
}

float KJA_Jetflight50ThrowRange(const gentity_t* self){
    using namespace kja_paid_throw;
    return KJA_PaidThrowActive(self) && grant.rank && std::isfinite(units) && units>0.f
        ? jetflight50_range_m*units : 0.f;
}

void KJA_PaidThrowEnd(kja_throwfix02::End reason) {
    using namespace kja_paid_throw;
    if (!flying || echo.terminal != End::none) return;
    if (image_link.slot && image_link.identity == echo.host) {
        SaberImage ended{};
        ended.host = echo.host;
        ended.token = echo.token;
        publish(*image_link.slot, ended);
    }
    flying = false;
    echo.outbound = 0;
    echo.terminal = reason == End::none ? result : reason;
    gi.Printf("JETFLIGHT50 throw_end token=%u reach_m=%.2f reason=%s\n",
              echo.token,double(jetflight50_farthest_m),name(echo.terminal));
    if (grant.rank)
        gi.Printf("JETFIX50 throw_samples token=%u spans=%u gaps=%u obstructed=%u\n",
                  echo.token,unsigned(sweep_stream.head),jetfix50_gap,jetfix50_obstructed);
    gi.Printf("THROWFIX02 hand token=%u reason=%s\n", echo.token, name(echo.terminal));
    push();
}

bool KJA_PaidThrowAim(gentity_t* self, const float* from, float* dest, float step) {
    using namespace kja_paid_throw;
    if (!KJA_PaidThrowActive(self)) return false;
    if (!grant.count) {
        VectorCopy(miss_point, dest);
        return Distance(from, dest) > step;
    }
    while (index < grant.count) {
        if (echo.contacts & kja_throwfix06::contact_bit(index)) {
            result = End::hit;
        } else if (!(grant.live_targets & kja_throwfix06::contact_bit(index))) {
            if (result != End::hit) result = End::target_dead;
        } else if (auto* victim = find(grant.targets[index])) {
            VectorAdd(victim->absmin, victim->absmax, dest);
            VectorScale(dest, .5f, dest);
            vec3_t delta;
            VectorSubtract(dest,jetflight50_launch,delta);
            if(VectorNormalize(delta)>jetflight50_range_m*units)
                VectorMA(jetflight50_launch,jetflight50_range_m*units,delta,dest);
            if (Distance(from, dest) > step) {
                at_end = 0;
                return true;
            }
            // Let the JA blade sweep run at the end of this leg before moving on.
            if (!at_end) at_end = level.time + 120;
            if (level.time < at_end) return true;
        } else {
            // New proxies may arrive one frame after a grant.
            if (!aim_time) aim_time = level.time + 180;
            if (level.time < aim_time) {
                VectorCopy(from, dest);
                return true;
            }
            if (result != End::hit) result = End::target_dead;
        }
        ++index;
        aim_time = at_end = 0;
    }
    return false;
}

void KJA_PaidThrowWall() { kja_paid_throw::result = kja_throwfix02::End::wall; }

void KJA_PaidThrowContact(gentity_t* victim, const float* hit, const float* a, const float* b,
                         const float* c, const float* d, bool blade) {
    using namespace kja_paid_throw;
    if (grant.rank || !flying || !victim || echo.terminal != End::none || !a || !b || !c || !d ||
        !fresh(grant.stamp, GetTickCount64()) || (frozen || !live) || units <= 0) return;
    uint32_t id = 0, gen = 0;
    if (!KJA_CompIdentity(victim, id, gen)) return;
    for (unsigned i = 0; i < grant.count; ++i) {
        if ((echo.contacts & kja_throwfix06::contact_bit(i)) || !(grant.live_targets & kja_throwfix06::contact_bit(i)) ||
            grant.targets[i].id != id || grant.targets[i].generation != gen) continue;
        LARGE_INTEGER stamp{};
        if (!QueryPerformanceCounter(&stamp)) return;
        echo.hits[i] = {uint64_t(stamp.QuadPart), point(hit), point(a), point(b), point(c), point(d), blade ? 1u : 0u};
        echo.contacts |= kja_throwfix06::contact_bit(i);
        gi.Printf("SABERTHROW02 hit token=%u target=%08x generation=%u source=paid_contact\n", echo.token, id, gen);
        result = End::hit;
        push();
        return;
    }
}

unsigned KJA_HeldThrowRank() { return kja_paid_throw::grant.rank; }
bool KJA_HeldThrowDown() { return kja_paid_throw::grant.held != 0; }
bool KJA_HeldThrowStopped() { return kja_paid_throw::grant.stop != 0; }

void KJA_HeldThrowPhase(bool outbound) {
    const unsigned next = outbound ? 1u : 0u;
    if (kja_paid_throw::echo.outbound == next) return;
    if (!next) kja_paid_throw::closed_sweep=true;
    kja_paid_throw::echo.outbound = next;
    kja_paid_throw::push();
}

void KJA_HeldThrowSweep(gentity_t* self, unsigned blade,const float* root,const float* tip,bool clear,bool cut) {
    kja_paid_throw::sweep_pose(self,blade,root,tip,clear,cut);
}
void KJA_HeldThrowFlush(const gentity_t* self) {
    if (KJA_PaidThrowActive(self) && KJA_HeldThrowRank() && self->client &&
        self->client->ps.saberEntityState==SES_LEAVING) kja_paid_throw::flush_sweeps();
}

void KJA_HeldThrowTrace(gentity_t* self, bool launch, bool outbound, bool held, bool stop) {
    const auto token = kja_paid_throw::echo.token;
    static uint32_t return_token;
    if (!launch && (outbound || return_token == token)) return;
    if (!launch) return_token = token;
    else return_token = 0;
    gi.Printf("THROWFIX06 phase token=%u phase=%s rank=%u held=%d stop=%d time_ms=%d yaw=%.2f\n",
        token, launch ? "launch" : "return", KJA_HeldThrowRank(), int(held), int(stop), level.time,
        double(self->client->ps.viewangles[YAW]));
}

// Both callers run on the SP frame thread. CG supplies the actual interpolated draw position.
namespace kja_paid_throw {
void image(gentity_t* saber, const float* position, const float* angles) {
    if (!flying || frozen || !live || !saber || !position || !angles ||
        !std::isfinite(units) || units <= 0 || !grant.token || echo.token != grant.token ||
        echo.host != grant.host || echo.terminal != End::none ||
        !fresh(grant.stamp, GetTickCount64())) return;
    const auto* self = &g_entities[0];
    if (!self->client || !self->client->ps.saberInFlight || !saber->inuse || saber->owner != self ||
        saber->s.number <= 0 || saber->s.number >= ENTITYNUM_WORLD ||
        self->client->ps.saberEntityNum != saber->s.number) return;
    for (int i = 0; i < 3; ++i)
        if (!std::isfinite(position[i]) || !std::isfinite(angles[i])) return;
    if(echo.outbound)
        jetflight50_farthest_m=std::max(jetflight50_farthest_m,Distance(jetflight50_launch,position)/units);
    SaberImage s{};
    s.host = grant.host;
    s.token = grant.token;
    s.player = grant.player;
    s.area = grant.area;
    s.item = grant.item;
    s.entity = uint32_t(saber->s.number);
    s.active = 1;
    s.stamp = GetTickCount64();
    s.origin = point(position);
    s.angles = {angles[0], angles[1], angles[2]};
    if (image_link.open(s.host, true)) publish(*image_link.slot, s);
}
}
void KJA_SaberThrow02Rendered(gentity_t* saber, const float* origin, const float* angles) {
    kja_paid_throw::image(saber, origin, angles);
}
