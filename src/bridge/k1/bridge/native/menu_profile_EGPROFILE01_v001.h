#pragma once
// Adapter to the actual EGPROFILE01_v002 source. No missing startup/resource/save capability is asserted by this
// adapter.
#include "menu_state_MENUIMPL01_v002.h"
#include "campaign_profile_EGPROFILE01_v001.h"
#include "campaign_startup_EGPROFILE01_v002.h"

namespace kja_menuimpl01 {
struct VerifiedInstallEvidence {
    bool verified_receipt = false; // Profile owner validates hashes, ownership and isolation.
    bool isolated_save_consumers = false;
    bool inherited_menu_gates = false;
    bool k1_layer_installed = false; // No producer field exists yet; default must stay false.
    std::uint64_t generation = 0;
};
inline Admission from_profile(const kja_egprofile::Profile& p, const VerifiedInstallEvidence& i) {
    Admission a;
    if (p.campaign() == "k1")
        a.campaign = Campaign::k1;
    else if (p.campaign() == "k2")
        a.campaign = Campaign::k2;
    else
        return a;
    a.profile_sha256 = p.profile_hash();
    a.generation = i.generation;
    a.verified = p.bound() && i.verified_receipt;
    a.isolated_saves = i.isolated_save_consumers;
    a.k1_layer_installed = i.k1_layer_installed;
    a.menu_admitted = i.inherited_menu_gates &&
                      kja_egprofile_native::QualifiedAdapterMask == kja_egprofile_native::RequiredAdapterMask;
    return a; // Current EGPROFILE mask is 0/0xff, so available(a) is false.
}
inline SaveBinding from_save(const kja_egprofile::Profile& p, const kja_egprofile::SaveIdentity& s, std::uint32_t abi,
                             const std::string& save_id, bool payload_and_sidecar_verified,
                             bool atomic_commit_complete) {
    SaveBinding out;
    if (s.campaign != "k1" && s.campaign != "k2") return out;
    out.campaign = s.campaign == "k1" ? Campaign::k1 : Campaign::k2;
    out.profile_sha256 = s.profile;
    out.save_id = save_id;
    out.verified = payload_and_sidecar_verified && p.admit_save(s, abi);
    out.committed = atomic_commit_complete;
    return out;
}
inline Capabilities current_profile_capabilities() {
    // EGPROFILE currently parses --kja-campaign=k1|k2 and the startup INI.
    // then refuses requested startup. It supplies no menu/load/restart adapter.
    return {1, false, false, false};
}
} // namespace kja_menuimpl01
