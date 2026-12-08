// Included after HEAL01, VFX01 and HOLSTER01 in the existing bridge TU.
#include "force_judgment_trace_JUDGMENT294_v001.h"
#include "fp_pose_pins_FPMUZZLE02_v001.h"

namespace kja_judgment294 {
using kja_vfx_native::at;
using kja_vfx_native::vf;
inline void (*report)(const char*, ...) = nullptr;
inline DWORD trace_thread = 0;
inline unsigned serial = 0, pending = 0;
inline CastWindow casts[8]{};
inline bool enabled = false;

inline bool world_pin_matches() {
    for (const auto& pin : kja_fppose_native::pins) {
        if (pin.address == 0x462b90)
            return !std::memcmp(reinterpret_cast<const void*>(pin.address), pin.bytes, pin.size);
    }
    return false;
}

inline bool observing() {
    return enabled && GetCurrentThreadId() == trace_thread;
}

inline Identity identity(uintptr_t gob) {
    const auto root = gob ? at<uintptr_t>(gob, 0x98) : 0;
    if (!root || at<uintptr_t>(root, 0x40) != gob) return {};
    return {gob, at<uintptr_t>(gob, 0x84), root};
}

inline Identity body(uint32_t server_id) {
    const auto cc = kja_vfx_native::resolve(kja_vfx_native::client(), server_id | 0x80000000u);
    if (!cc || at<uint32_t>(cc, 4) != (server_id | 0x80000000u)) return {};
    // OBSERVE the same main Gob slot as the beam loader, with force=0 so this query cannot request a rebuild. No
    // selection of a guessed body slot.
    return identity(vf<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(cc, 0x98)(cc, 0xff, 0));
}

inline bool beam_tag(uintptr_t gob) {
    return !std::memcmp(reinterpret_cast<const void*>(gob + 0x64), "fxbeam", sizeof("fxbeam"));
}

inline uintptr_t attachment(uintptr_t child) {
    const auto link = at<uintptr_t>(child, 0x1b4);
    return link && at<uintptr_t>(link) == 0x9918d8 && at<uintptr_t>(link, 0x10) == child ? link : 0;
}

inline bool exclude_existing(CastWindow& cast) {
    const auto gob = cast.body.gob;
    const auto entries = at<uintptr_t>(gob, 0x1bc);
    const auto count = at<unsigned>(gob, 0x1c0);
    if (count > 512 || (count && !entries)) return false;
    for (unsigned i = 0; i < count; ++i) {
        const auto entry = at<uintptr_t>(entries, i * sizeof(uintptr_t));
        if (!entry || at<uintptr_t>(entry, 0x20) != 0x5045e0) continue;
        const auto link = at<uintptr_t>(entry, 0x24);
        if (!link || at<uintptr_t>(link, 0x14) != gob) return false;
        const auto child = at<uintptr_t>(link, 0x10);
        if (!child || !beam_tag(child)) continue;
        const auto key = identity(child);
        if (!key || attachment(child) != link || !cast.exclude(key)) return false;
    }
    return true;
}

inline void retire(CastWindow& cast, const char* reason) {
    report(
        "JUDGMENT294 summary seq=%u row=%u actor=%08x aim=%08x reason=%s constructions=%u beams=%u samples=%u capped=%d",
        cast.seq, cast.row, cast.actor, cast.aim, reason, cast.constructions, cast.draw_count, cast.beam_frames,
        int(cast.saturated));
    cast.seq = 0;
    --pending;
}

inline void tick(uint64_t now) {
    if (!observing() || !pending) return;
    for (auto& cast : casts) {
        if (cast.seq && !cast.active(now))
            retire(cast, cast.ambiguous ? "overlap_ambiguous" : cast.beam_frames ? "captured" : "no_attributable_beam");
    }
}

inline void begin_raw(uintptr_t text, uint32_t actor, int valid, uint32_t mode) {
    if (!text || !valid || !actor || actor >= invalid) return;
    const auto creature = kja_heal01::creature(actor);
    if (!creature || at<uint32_t>(creature, 4) != actor) return;
    const uint32_t row = at<uint32_t>(creature, 0x170);
    const auto spec = power(row);
    if (!spec.script) return;

    const auto now = GetTickCount64();
    tick(now);
    const auto aim = at<uint32_t>(creature, 0x1e0);
    const auto area = at<uint32_t>(creature, 0x90);
    const auto server = kja_throw_trace::server();
    const auto controlled = server ? reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(server) : invalid;
    char script[17]{};
    const auto length = at<uint32_t>(text, 4);
    const auto name = at<const char*>(text);
    if (name && length && length < sizeof(script)) std::memcpy(script, name, length);
    const auto seq = ++serial;
    report(
        "JUDGMENT294 impact seq=%u row=%u actor=%08x role=%s mode=%u aim=%08x area=%08x script=%s expected_visual=%u expected_model=%s",
        seq, row, actor,
        controlled == invalid ? "unknown"
        : controlled == actor ? "player"
                              : "npc",
        mode, aim, area, script, spec.visual, spec.model);
    if (serial == cast_limit) report("JUDGMENT294 cast budget exhausted after seq=%u", seq);
    if (_stricmp(spec.script, script) || !area || area >= invalid) {
        report("JUDGMENT294 missing seq=%u reason=provider_or_area", seq);
        return;
    }

    CastWindow* free = nullptr;
    for (auto& cast : casts) {
        if (!cast.seq && !free) free = &cast;
        if (cast.seq && cast.actor == actor && cast.area == area) {
            // Two active casts by one actor cannot prove which made a late Gob.
            cast.ambiguous = true;
            cast.until = now + observation_ms;
            report("JUDGMENT294 missing seq=%u reason=overlap_ambiguous prior_seq=%u", seq, cast.seq);
            return;
        }
    }
    const auto source = body(actor);
    const auto scene = source ? at<uintptr_t>(source.gob, 0x94) : 0;
    if (!free || !scene) {
        report("JUDGMENT294 missing seq=%u reason=%s", seq, free ? "body_or_scene_missing" : "cast_slots_full");
        return;
    }
    *free = {};
    free->row = row;
    free->actor = actor;
    free->aim = aim;
    free->area = area;
    free->body = source;
    free->scene = scene;
    free->until = now + observation_ms;
    if (!exclude_existing(*free)) {
        report("JUDGMENT294 missing seq=%u reason=prior_attachments_unavailable", seq);
        return;
    }
    free->seq = seq;
    ++pending;
}

inline void begin(uintptr_t text, uint32_t actor, int valid) {
    if (!observing() || serial >= cast_limit) return;
    alignas(16) unsigned char saved[512];
    _fxsave(saved);
    __try {
        __try {
            begin_raw(text, actor, valid, kja_throw_trace::mode);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            report("JUDGMENT294 impact_read_fault actor=%08x", actor);
        }
    } __finally {
        _fxrstor(saved);
    }
}

// Runs within FORCEFX01's existing SEH and FP preservation, after native SetObjectID and the inherited redirect. The
// operands are copied only.
inline void constructed(uintptr_t effect, int index, uint32_t source) {
    if (!observing() || !pending || index || !effect || at<uint16_t>(effect, 8) != 32 ||
        at<uint32_t>(effect, 0x18) != source || at<uint32_t>(effect, 0x78) != source)
        return;
    const auto count = at<unsigned>(effect, 0x30);
    const auto ints = at<uintptr_t>(effect, 0x34);
    if (count < 3 || count > 4096 || !ints) return;
    const auto visual = at<unsigned>(ints, 0);
    const auto now = GetTickCount64();
    for (auto& cast : casts) {
        if (!cast.active(now) || cast.ambiguous || cast.actor != source || visual != power(cast.row).visual) continue;
        const auto creator = kja_heal01::creature(source);
        if (!creator || at<uint32_t>(creator, 0x90) != cast.area || cast.constructions == CastWindow::draw_limit)
            return;
        // Judgment and its stock controls create their beams inside impact. Destruction's linked Storm runs later under
        // DelayCommand.
        if (cast.row != 320 && at<uint32_t>(creator, 0x170) != cast.row) return;
        ++cast.constructions;
        report("JUDGMENT294 beam_requested seq=%u row=%u actor=%08x visual=%u node_operand=%d miss=%d", cast.seq,
               cast.row, source, visual, at<int>(ints, 4), at<int>(ints, 8));
        return;
    }
}

struct Position {
    float xyz[3]{};
    bool valid = false;
};
inline Position part_position(uintptr_t part) {
    Position value{};
    value.valid = kja_holster01_native::world_pos(part, value.xyz);
    return value;
}
inline Position node_position(uintptr_t gob, const char* name) {
    Position value{};
    if (!gob) return value;
    const auto fn = vf<int(__thiscall*)(uintptr_t, const char*, float*, float*)>(gob, 0x98);
    value.valid = reinterpret_cast<uintptr_t>(fn) == 0x462b90 && fn(gob, name, value.xyz, nullptr) &&
                  std::isfinite(value.xyz[0]) && std::isfinite(value.xyz[1]) && std::isfinite(value.xyz[2]);
    return value;
}
inline void sample(char (&out)[64], Position value) {
    if (!value.valid) {
        strcpy_s(out, "unavailable");
        return;
    }
    snprintf(out, sizeof(out), "(%.4f,%.4f,%.4f)", value.xyz[0], value.xyz[1], value.xyz[2]);
}

inline void beam_draw(CastWindow& cast, Identity effect, uintptr_t link, uint32_t frame, const char* model) {
    const auto ap = at<uintptr_t>(link, 0x18);
    if (!ap || at<uintptr_t>(ap, 0x40) != cast.body.gob) return;
    if (!cast.first_frames(effect, frame)) return;
    char caster[33]{};
    kja_holster01_native::model_name(cast.body.gob, caster);
    const auto node = at<uintptr_t>(ap, 4);
    const char* raw = node ? reinterpret_cast<kja_holster01_native::GetName>(0x44b350)(node) : nullptr;
    char attached[65] = "unavailable";
    if (raw && strnlen(raw, sizeof(attached)) < sizeof(attached)) strcpy_s(attached, raw);
    char root[64], resolved[64], socket[64], left_joint[64], right_joint[64], left_hook[64], right_hook[64],
        aim_impact[64];
    sample(root, part_position(effect.root));
    sample(resolved, part_position(ap));
    sample(socket, node_position(cast.body.gob, "handconjure"));
    sample(left_joint, node_position(cast.body.gob, "lhand_g"));
    sample(right_joint, node_position(cast.body.gob, "rhand_g"));
    sample(left_hook, node_position(cast.body.gob, "lhand"));
    sample(right_hook, node_position(cast.body.gob, "rhand"));
    const auto target = cast.aim && cast.aim < invalid ? body(cast.aim) : Identity{};
    sample(aim_impact,
           target && at<uintptr_t>(target.gob, 0x94) == cast.scene ? node_position(target.gob, "impact") : Position{});
    report(
        "JUDGMENT294 beam_draw seq=%u row=%u actor=%08x aim=%08x caster_model=%s effect_model=%s expected_model=%d "
        "beam=%p attach_node=%s attach_world=%s beam_root_world=%s handconjure=%s lhand_g=%s rhand_g=%s lhand=%s rhand=%s aim_impact=%s",
        cast.seq, cast.row, cast.actor, cast.aim, caster, model, int(_stricmp(model, power(cast.row).model) == 0),
        reinterpret_cast<void*>(effect.gob), attached, resolved, root, socket, left_joint, right_joint, left_hook,
        right_hook, aim_impact);
}

inline void draw_raw(uintptr_t gob, uint32_t frame) {
    char model[33]{};
    if (!kja_holster01_native::model_name(gob, model)) return;
    for (char& c : model)
        if (c >= 'A' && c <= 'Z') c = char(c + 'a' - 'A');
    const auto kind = classify(beam_tag(gob) ? "fxbeam" : "", model);
    if (kind == Draw::other) return;
    const auto effect = identity(gob);
    const auto scene = at<uintptr_t>(gob, 0x94);
    if (!effect || !scene) return;
    const auto now = GetTickCount64();
    if (kind == Draw::beam) {
        const auto link = attachment(gob);
        if (!link) return;
        const auto parent = at<uintptr_t>(link, 0x14);
        for (auto& cast : casts) {
            if (!cast.active(now) || cast.ambiguous || !cast.constructions || cast.body.gob != parent ||
                cast.scene != scene)
                continue;
            const auto creature = kja_heal01::creature(cast.actor);
            if (creature && cast.accepts(now, at<uint32_t>(creature, 0x90), body(cast.actor), scene, parent))
                beam_draw(cast, effect, link, frame, model);
        }
        return;
    }
    // Location VFX have no beam attachment. This is a scene/timing witness. Isolate a row-320 cast in the test so
    // independent Repulse can be excluded.
    for (auto& cast : casts) {
        if (!cast.active(now) || cast.ambiguous || cast.row != 320 || cast.scene != scene) continue;
        const auto creature = kja_heal01::creature(cast.actor);
        if (!creature || !cast.accepts(now, at<uint32_t>(creature, 0x90), body(cast.actor), scene, cast.body.gob))
            continue;
        bool& drawn = kind == Draw::destruction ? cast.destruction_drawn : cast.repulse_drawn;
        if (drawn) continue;
        drawn = true;
        char root[64];
        sample(root, part_position(effect.root));
        report(
            "JUDGMENT294 layer_draw candidate_seq=%u row=320 layer=%u model=%s root_world=%s attribution=scene_and_window",
            cast.seq, kind == Draw::destruction ? 1311u : 1301u, model, root);
    }
}

inline void draw(uintptr_t gob, uint32_t frame) {
    if (!observing() || !pending || !gob) return;
    alignas(16) unsigned char saved[512];
    _fxsave(saved);
    __try {
        __try {
            draw_raw(gob, frame);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            enabled = false;
            report("JUDGMENT294 draw_read_fault observer_disabled");
        }
    } __finally {
        _fxrstor(saved);
    }
}
}
