// Included inside rag01_visible, after the qualified skin writer.
inline bool jka_pose_world() {
    const auto& rt = kja_enemy::runtime;
    return kja_mdrag13s1::rag01_enabled && producer != kja_throwfix02::classic_session &&
           kja_ragdism07::ragdollFamilies && rt.live() && rt.in.requested && rt.in.action && !rt.in.loading &&
           !rt.in.scripted && rt.peer.producer_session == producer &&
           kja_cb::fresh(rt.peer.qpc, kja_cb::now(), kja_cb::frequency());
}

inline bool write_frozen_pose(Corpse& corpse) {
    std::vector<kja_dism4_native::Node> nodes;
    if (!live_parts(corpse, nodes) || corpse.written.size() != nodes.size() || corpse.touched.size() != nodes.size())
        return false;
    for (size_t i = 0; i < nodes.size(); ++i) {
        if (!corpse.touched[i] || !kja_pose::unit_trs(corpse.written[i])) return false;
    }
    for (size_t i = 0; i < nodes.size(); ++i) {
        auto& current = kja_vfx_native::at<PartTRS>(nodes[i].part, 8);
        kja_dlgpose13s::observe_channels(corpse.saved[i], current, corpse.written[i]);
        current = corpse.written[i];
    }
    if (kja_enemy::runtime.update_dependents) kja_enemy::runtime.update_dependents(corpse.identity.track.gob);
    return true;
}

namespace death_play {
inline bool (*classic_slam)(uintptr_t, uint16_t) = nullptr;
using Setter = int(__thiscall*)(uintptr_t, uint16_t, int, int);
inline Setter original = nullptr;
inline bool busy = false;

inline bool suppress_impl(uintptr_t client, uint16_t animation) {
    if (classic_slam && classic_slam(client, animation)) return true;
    if (!jka_pose_world() || !client) return false;
    const auto& owner = kja_enemy::runtime.owner;
    const bool nativeCorpse = kja_ragdollstuck01::native_corpse_clip(animation);
    for (auto& corpse : corpses) {
        if (!corpse || corpse->identity.track.client_obj != client || !corpse->rendered || owner.owns(corpse->target))
            continue;
        const auto native = kja_cb_native::creature(kja_cb_native::server(), corpse->target);
        if (native && kja_cb_native::hp(native) > 0) return false;
        if (kja_mdrag13s1_native::current(corpse->identity)) return !nativeCorpse;
    }

    // Admit the first native death request only after the ordinary corpse, protection, room and skin gates can acquire
    // the current pose.
    if (!roomQualified || !kja_ragdism07::live || !kja_ragdism10::death_or_knockdown_animation(animation)) return false;
    const auto witness =
        std::find_if(watched.begin(), watched.end(), [client](const Watch& row) { return row.client == client; });
    if (witness == watched.end()) return false;
    const auto id = witness->id;
    const auto generation = witness->generation;
    if (owner.owns(id) || !eligible(id, generation)) return false;
    enroll(id, generation);
    auto* corpse = find(id, generation);
    if (!corpse || corpse->identity.track.client_obj != client) return false;
    if (corpse->requested) seed_draw(*corpse);
    if (corpse->requested) return false;
    if (nativeCorpse) {
        // Seed from the current skin for physics and Force launch. Let K2 evaluate its death clip under the bridge's
        // next final skin write.
        corpse->early_pose = true;
        if (kja_mesh_native::diag)
            kja_mesh_native::diag("RAGDOLLSTUCK01 forward_native_death id=%08x generation=%u anim=%u", id, generation,
                                  unsigned(animation));
        return false;
    }
    if (!pose_source(*corpse)) return false;
    corpse->early_pose = true;
    corpse->rendered = true;
    if (kja_mesh_native::diag)
        kja_mesh_native::diag("RAGDISM10 first_pose id=%08x generation=%u suppressed_anim=%u", id, generation,
                              unsigned(animation));
    return true;
}

inline bool suppress(uintptr_t client, uint16_t animation) {
    if (busy || GetCurrentThreadId() != kja_dism4_native::runtime.backend.thread) return false;
    busy = true;
    bool result = false;
    __try {
        result = suppress_impl(client, animation);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        result = false;
    }
    busy = false;
    return result;
}

inline int __fastcall set_animation(uintptr_t client, void*, uint16_t animation, int flags, int param) {
    if (suppress(client, animation)) return 1;
    return original(client, animation, flags, param);
}

// Both bridge campaigns use the Steam/Aspyr K2 host. Exact executable SHA admission precedes this call. Refuse foreign
// or already-owned slots.
inline bool install() {
    static_assert(sizeof(uintptr_t) == 4, "K2 creature animation ABI is x86");
    constexpr uintptr_t expected = 0x007ed9a0;
    auto* slot = reinterpret_cast<void* volatile*>(0x0099ee14 + 0x9c);
    if (reinterpret_cast<uintptr_t>(*slot) != expected || original) return false;
    DWORD previous = 0;
    auto* address = const_cast<void**>(slot);
    if (!VirtualProtect(address, sizeof(void*), PAGE_READWRITE, &previous)) return false;
    original = reinterpret_cast<Setter>(expected);
    void* const stock = reinterpret_cast<void*>(expected);
    void* const hook = reinterpret_cast<void*>(&set_animation);
    const bool installed = InterlockedCompareExchangePointer(slot, hook, stock) == stock;
    DWORD ignored = 0;
    if (!VirtualProtect(address, sizeof(void*), previous, &ignored)) {
        if (installed) InterlockedCompareExchangePointer(slot, stock, hook);
        VirtualProtect(address, sizeof(void*), previous, &ignored);
        return false;
    }
    return installed;
}
}
