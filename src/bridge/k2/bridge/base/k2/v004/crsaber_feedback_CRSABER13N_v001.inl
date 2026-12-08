// 2.0-only. Readable feedback on EVERY K2-accepted player saber hit on
//  a big creature (one of the stream-selected rider-large creatures, kja_crsaber13n::big). Included in the
//  compiled native root right after sabervfx_bridge_SABERVFX03_v001.inl and reuses its route-c presentation:
//  the camera kick (SABERVFX03 amplitude, 120 ms decay) and the two-draw blade flash at the hit point.
//  Before this, ordinary hits on the zakkeg showed only the SABERVFX01 burst, an 80 ms sprite light and the
//  SLICE01 mark; the kick/flash fired for power-3 or killing hits only.
//  The K2 verdict handed to combat_stream.saber_accepted is the receipt: no roll, no damage, no creature
//  animation (a flinch would interrupt the creature's attacks and soften it), no time freeze (SABERVFX03's
//  hold stays unqualified; the blade flash is its existing substitute). Kills keep SABERVFX03 cause=kill.
namespace crsaber13n_fx {
bool enabled = true;
void (*previous)(const kja_cb_verdict&, kja_vec3) = nullptr;
uint64_t logged = 0;
uint32_t logged_target = 0;
unsigned shown = 0;
void accept(const kja_cb_verdict& v, kja_vec3 p) {
    if (previous) previous(v, p);
    if (!enabled || !kja_crsaber13n::enabled || !sabervfx03::live()) return;
    if (v.attacker != polled_equipment.player_id || v.target == polled_equipment.player_id ||
        !kja_crsaber13n::big(v.target))
        return;
    if (v.status != KJA_CB_VS_ROLLED || v.result < 1 || v.result > 3 || v.damage <= 0 || (v.flags & KJA_CB_VF_KILLED))
        return;
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return;
    kja_sabervfx03::Event e{};
    e.cause = kja_sabervfx03::heavy;
    e.attacker = v.attacker;
    e.victim = v.target;
    e.sequence = v.event_sequence;
    e.session = v.producer_session;
    e.qpc = kja::now();
    e.color = KJA_COLOR_ENUM((v.hand ? polled_equipment.left : polled_equipment.right).color);
    e.point[0] = p.x;
    e.point[1] = p.y;
    e.point[2] = p.z;
    e.point_known = 1;
    const bool kicked = sabervfx03::kick && sabervfx03::gain > 0,
               flashed = sabervfx03::flash && sabervfx03::flash_gain > 0;
    if (kicked) sabervfx03::impulse = e;
    if (flashed) sabervfx03::flashes[sabervfx03::head++ % 8] = {e, 0, ~0u};
    ++shown;
    const uint64_t now = GetTickCount64();
    if (!logged || now - logged >= 1000 || logged_target != v.target) {
        logged = now;
        logged_target = v.target;
        log("CRSABER13N feedback v001 target=%08x seq=%u result=%u dmg=%d kick=%d kick_deg=%.3f flash=%d shown=%u receipt=K2_verdict",
            v.target, v.event_sequence, unsigned(v.result), int(v.damage), int(kicked),
            kicked ? kja_sabervfx03::amplitude(sabervfx03::gain) : 0.f, int(flashed), shown);
    }
}
// The same presentation for a thrown saber that hit (receipt = K2's own damage readback).
void thrown(uint32_t target, kja_vec3 p, uint32_t sequence, bool killed) {
    if (!sabervfx03::live() || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return;
    kja_sabervfx03::Event e{};
    e.cause = killed ? kja_sabervfx03::kill : kja_sabervfx03::heavy;
    e.attacker = polled_equipment.player_id;
    e.victim = target;
    e.sequence = sequence;
    e.session = combat_stream.cursor.session;
    e.qpc = kja::now();
    e.color = KJA_COLOR_ENUM(polled_equipment.right.color);
    e.point[0] = p.x;
    e.point[1] = p.y;
    e.point[2] = p.z;
    e.point_known = 1;
    if (sabervfx03::kick && sabervfx03::gain > 0) sabervfx03::impulse = e;
    if (sabervfx03::flash && sabervfx03::flash_gain > 0) sabervfx03::flashes[sabervfx03::head++ % 8] = {e, 0, ~0u};
}
void configure(const wchar_t* ini) {
    combat_stream.throw_impact355 = thrown;
    enabled = GetPrivateProfileIntW(L"kja", L"crsaber13n_feedback", 1, ini) != 0;
    if (combat_stream.saber_accepted != &accept) {
        previous = combat_stream.saber_accepted;
        combat_stream.saber_accepted = accept;
    }
    log("CRSABER13N feedback config v001 enabled=%d master=%d kick=%d flash=%d hit_stop=unqualified_blade_flash_substitute creature_flinch=0 targets=stream_selected_big_creatures",
        int(enabled), int(kja_crsaber13n::enabled), int(sabervfx03::kick), int(sabervfx03::flash));
}
}
