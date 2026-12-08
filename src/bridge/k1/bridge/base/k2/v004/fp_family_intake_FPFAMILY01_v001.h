#pragma once
// Immutable, source-sealed family intake. Pure matching is NOT native cache or artist approval.
#include "fp_authored_actions_FPACTION03_v002.h"
#include "../../protocol/kja_equipment_v001.h"
#include "fp_loaded_core_FPLOAD01_v001.h"
#include "fp_species_core_FPSKIN01_v001.h"
namespace kja_fpintake {
using Family = kja_fprun::Family;
constexpr unsigned proof_count = 8, resource_limit = 32;
constexpr uint32_t resource_byte_limit = 64u * 1024u * 1024u;
inline bool text(const char* s) {
    return s && s[0];
}
inline bool eq(const char* a, const char* b) {
    return a && b && !std::strcmp(a, b);
}
inline bool hash(const char* s) {
    if (!s) return false;
    bool nonzero = false;
    for (unsigned i = 0; i < 64; ++i) {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        nonzero |= c != '0';
    }
    return s[64] == 0 && nonzero;
}
inline bool ref(const char* s) {
    if (!s) return false;
    unsigned i = 0;
    for (; i < 17 && s[i]; ++i)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '_')) return false;
    return i > 0 && i <= 16;
}
struct Wear {
    bool absent = true;
    unsigned base = 0, variation = 0;
    const char* model = "";
    bool matches(const kja_fpskin::Wear& w) const {
        return absent ? !w.id && !w.object && !w.model[0]
                      : w.id && w.object && base == w.base && variation == w.variation && eq(model, w.model);
    }
};
struct Skin {
    int row = -1, sex = -1;
    uint32_t profile = 0;
    const char *digest = nullptr, *palette = nullptr, *hand_profile = nullptr;
    std::array<const char*, kja_fpskin::cg::axis_count> keys{};
    const char *body_model = nullptr, *texture_prefix = nullptr, *texture_source = nullptr, *skin_resource = nullptr;
    Wear clothes{}, gloves{};
    bool matches(const kja_fpskin::Identity& i, const kja_fpskin::Raw& r) const {
        if (row != i.row || sex != i.sex || profile != i.profile || !eq(digest, i.digest.c_str()) ||
            !eq(palette, i.palette.c_str()) || !eq(hand_profile, i.hand_profile.c_str()) ||
            !eq(body_model, i.body_model.c_str()) || !eq(texture_prefix, i.texture_prefix.c_str()) ||
            !eq(texture_source, i.texture_source.c_str()) || !eq(skin_resource, i.skin_resource.c_str()) ||
            !clothes.matches(r.clothes) || !gloves.matches(r.gloves))
            return false;
        for (unsigned n = 0; n < keys.size(); ++n)
            if (!eq(keys[n], i.keys[n].c_str())) return false;
        return true;
    }
};
struct Resource {
    const char* name = nullptr;
    uint16_t type = 0;
    uint32_t size = 0;
    const char* sha = nullptr;
};
// New complete banks opt in only through a sealed runtime contract. This is not a native cache, contact, artist or
// resource admission replacement.
struct Runtime {
    bool authored_clock = false, weapon_clips = false, heavy_arch_foley = false;
    const char* proof = nullptr;
    uint32_t disabled_actions = 0;
    unsigned foley_profile = 0;
};
struct Row {
    bool held = true;
    bool production = false;
    Family family = Family::rifle;
    uint64_t asset_revision = 0, binding_revision = 0;
    const char* manifest_sha = nullptr;
    Runtime runtime{};
    Skin skin{};
    const char *model[2]{}, *arms_model = nullptr, *camera_hook = nullptr;
    unsigned base[2]{}, weapon_class[2]{}, variation[2]{}, gender[2]{};
    float fov_v = 0;
    const char *skin_left = nullptr, *skin_right = nullptr, *mask_left = nullptr, *mask_right = nullptr,
               *grip_sha = nullptr;
    const char*
        proof[proof_count]{}; // export,art,skin,contacts,motion-readback,muzzle-hooks,camera,alias-readback receipts
    kja_fpauthored::Clip clips[unsigned(kja_fpauthored::Action::count)]{};
    bool holster_lifecycle = false, unarmed_lifecycle = false;
    const Resource* resources = nullptr;
    unsigned resource_count = 0;
    kja_fpload::Asset loaded[3]{}; // arms,right,left: role-specific immutable native cache aliases
};
inline bool required(Family f, kja_fpauthored::Action a) {
    using A = kja_fpauthored::Action;
    if (a == A::idle || a == A::draw || a == A::holster || a == A::inspect || a == A::run || a == A::overheat ||
        a == A::holstered_idle || a == A::holstered_run)
        return true;
    if (f == Family::dual) return a == A::fire_right || a == A::fire_left || a == A::spin;
    return a == A::fire || (f == Family::single && a == A::spin);
}
inline bool clip(const Row& r, kja_fpauthored::Action a) {
    const auto& c = r.clips[unsigned(a)];
    return kja_fpauthored::name(r.family, a) && (r.production || c.reviewed) && c.native_verified &&
           std::isfinite(c.seconds) && c.seconds > 0 && c.seconds <= 30;
}
inline bool has(const Row& r, const char* name, unsigned type, const char* sha = nullptr, unsigned size = 0) {
    unsigned hits = 0;
    for (unsigned i = 0; i < r.resource_count; ++i) {
        const auto& p = r.resources[i];
        if (eq(p.name, name) && p.type == type && (!sha || eq(p.sha, sha)) && (!size || p.size == size)) ++hits;
    }
    return hits == 1;
}
inline bool texture(const Row& r, const char* n) {
    return ref(n) && (has(r, n, 3) != has(r, n, 3007));
}
inline bool shape(const Row& r) {
    if (unsigned(r.family) > 3 || !ref(r.model[0]) || !r.base[0] || !r.weapon_class[0] || r.variation[0] > 255 ||
        r.gender[0] > 255)
        return false;
    if (r.family == Family::single && r.weapon_class[0] != KJA_W_PISTOL) return false;
    if (r.family == Family::rifle && r.weapon_class[0] != KJA_W_RIFLE && r.weapon_class[0] != KJA_W_SNIPER)
        return false;
    if (r.family == Family::heavy && r.weapon_class[0] != KJA_W_REPEATER && r.weapon_class[0] != KJA_W_HEAVY)
        return false;
    if (r.family == Family::dual)
        return r.weapon_class[0] == KJA_W_PISTOL && r.weapon_class[1] == KJA_W_PISTOL && ref(r.model[1]) && r.base[1] &&
               r.variation[1] <= 255 && r.gender[1] <= 255;
    return !text(r.model[1]) && !r.base[1] && !r.weapon_class[1] && !r.variation[1] && !r.gender[1];
}
inline bool runtime_valid(const Row& r) {
    const auto& p = r.runtime;
    if (!p.authored_clock && !p.weapon_clips && !p.heavy_arch_foley && !p.disabled_actions && !p.foley_profile)
        return !text(p.proof);
    if (!p.authored_clock || !p.weapon_clips || !hash(p.proof)) return false;
    // The current focused exception may hold optional inspect, never an essential idle/draw/fire/flourish/holster/run/heat
    // or unarmed lifecycle action.
    if (p.disabled_actions & ~(1u << unsigned(kja_fpauthored::Action::inspect))) return false;
    // Source-timed cues require an explicitly sealed, complete six-second bank.
    if (p.foley_profile) {
        const bool family = (p.foley_profile == 1 && r.family == Family::single) ||
                            (p.foley_profile == 2 && r.family == Family::dual) ||
                            (p.foley_profile == 3 && r.family == Family::rifle && r.weapon_class[0] == KJA_W_RIFLE);
        if (!family || p.heavy_arch_foley || !clip(r, kja_fpauthored::Action::spin) ||
            std::abs(r.clips[unsigned(kja_fpauthored::Action::spin)].seconds - 6.) > 1e-6)
            return false;
    }
    if (p.heavy_arch_foley && (r.family != Family::heavy || !clip(r, kja_fpauthored::Action::spin) ||
                               std::abs(r.clips[unsigned(kja_fpauthored::Action::spin)].seconds - 4.) > 1e-6))
        return false;
    return true;
}
inline bool valid(const Row& r) {
    if (!runtime_valid(r)) return false;
    if (r.held || !shape(r) || !r.asset_revision || !r.binding_revision ||
        (!r.production && (!hash(r.manifest_sha) || !hash(r.grip_sha))) || !ref(r.arms_model) ||
        !eq(r.camera_hook, "fp_camera") || !std::isfinite(r.fov_v) || r.fov_v < 40 || r.fov_v > 110 ||
        !r.holster_lifecycle || !r.unarmed_lifecycle || !r.resources || !r.resource_count ||
        r.resource_count > resource_limit)
        return false;
    if (r.skin.row < 0 || r.skin.sex < 0 || r.skin.sex > 1 || !r.skin.profile || !text(r.skin.digest) ||
        !text(r.skin.palette) || !text(r.skin.hand_profile) || !text(r.skin.body_model) ||
        !text(r.skin.texture_prefix) || !text(r.skin.texture_source) || !ref(r.skin.skin_resource))
        return false;
    for (auto k : r.skin.keys)
        if (!text(k)) return false;
    if (!r.production)
        for (auto p : r.proof)
            if (!hash(p)) return false;
    uint64_t bytes = 0;
    for (unsigned i = 0; i < r.resource_count; ++i) {
        const auto& p = r.resources[i];
        if (!ref(p.name) || !hash(p.sha) || !p.size || p.size > resource_byte_limit ||
            (p.type != 2002 && p.type != 3008 && p.type != 3 && p.type != 3007 && p.type != 2022))
            return false;
        if (p.type == 2022 && p.size > 65536u) return false;
        bytes += p.size;
        if (bytes > 4ull * resource_byte_limit) return false;
        for (unsigned j = 0; j < i; ++j)
            if (eq(p.name, r.resources[j].name) && p.type == r.resources[j].type) return false;
    }
    if (!has(r, r.arms_model, 2002) || !has(r, r.arms_model, 3008) || !has(r, r.model[0], 2002) ||
        !has(r, r.model[0], 3008))
        return false;
    if (r.family == Family::dual && (!has(r, r.model[1], 2002) || !has(r, r.model[1], 3008))) return false;
    if (!texture(r, r.skin_left) || !texture(r, r.skin_right)) return false;
    if (!r.production && (!texture(r, r.mask_left) || !texture(r, r.mask_right) || eq(r.mask_left, r.mask_right)))
        return false;
    for (unsigned i = 0; i < unsigned(kja_fpauthored::Action::count); ++i) {
        auto a = kja_fpauthored::Action(i);
        const auto& c = r.clips[i];
        if ((required(r.family, a) || c.reviewed || c.native_verified || c.seconds != 0) && !clip(r, a)) return false;
    }
    const unsigned roles = r.family == Family::dual ? 3 : 2;
    for (unsigned n = 0; n < roles; ++n) {
        const auto& a = r.loaded[n];
        const char* logical = n ? r.model[n - 1] : r.arms_model;
        if (unsigned(a.role) != n || !eq(a.logical, logical) || !ref(a.alias) || !hash(a.mdl_hash) ||
            !hash(a.mdx_hash) || !has(r, a.alias, 2002, a.mdl_hash, a.mdl_size) ||
            !has(r, a.alias, 3008, a.mdx_hash, a.mdx_size))
            return false;
        for (unsigned j = 0; j < n; ++j)
            if (eq(a.alias, r.loaded[j].alias)) return false;
    }
    // Partial heat triples must not become a half-authored transition.
    using A = kja_fpauthored::Action;
    const unsigned heat =
        unsigned(clip(r, A::heat_in)) + unsigned(clip(r, A::heat_hold)) + unsigned(clip(r, A::heat_out));
    return heat == 0 || heat == 3;
}
template <class Snapshot> inline bool matches(const Row& r, const Snapshot& s) {
    if (!s.identity_valid() || !shape(r)) return false; // pre-resource lookup grants no scene permission
    for (unsigned n = 0; n < 2; ++n) {
        const auto& h = s.hands[n];
        if (n && r.family != Family::dual) {
            if (h.id || h.native_identity || h.model[0]) return false;
            continue;
        }
        if (!h.id || h.id == 0x7f000000u || !h.native_identity || r.base[n] != h.base_item ||
            r.variation[n] != h.variation || r.gender[n] != h.gender || !eq(r.model[n], h.model))
            return false;
    }
    return r.family != Family::dual ||
           (s.hands[0].id != s.hands[1].id && s.hands[0].native_identity != s.hands[1].native_identity);
}
inline const kja_fpload::Asset* loaded(const Row* r, const char* logical, kja_fpload::Role role) {
    if (!r || !valid(*r) || unsigned(role) > 2 || (!text(r->model[1]) && role == kja_fpload::Role::left))
        return nullptr;
    const auto& a = r->loaded[unsigned(role)];
    return kja_fpload::same_name(logical, a.logical) ? &a : nullptr;
}
inline kja_fpskin::Binding skin_binding(const Row& r, const kja_fpskin::Identity& i, const kja_fpskin::Raw& raw) {
    kja_fpskin::Binding b;
    b.exact = i;
    b.clothes = raw.clothes;
    b.gloves = raw.gloves;
    b.arms_model = r.arms_model;
    b.skin_left = r.skin_left;
    b.skin_right = r.skin_right;
    b.mask_left = r.mask_left;
    b.mask_right = r.mask_right;
    b.grip_revision = r.grip_sha;
    b.held = !valid(r);
    return b;
}
}
