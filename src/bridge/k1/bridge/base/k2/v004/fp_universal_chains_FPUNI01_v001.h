#pragma once
// Generated only from retail KEY/BIF supermodels; see CHAIN_EVIDENCE_v001.json.
namespace kja_fpuni {
struct Chain {
    const char* names[6];
    const char* parents[6];
};
inline constexpr Chain chains[] = {
    {{"lcollar_dum", "lcollar_g", "lbicep_g", "lbicepl_g", "lforearm_g", "lhand_g"},
     {"torsoupr_g", "lcollar_dum", "lcollar_g", "lbicep_g", "lbicepl_g", "lforearm_g"}},
    {{"rcollar_dum", "rcollar_g", "rbicep_g", "rbicepl_g", "rforearm_g", "rhand_g"},
     {"torsoupr_g", "rcollar_dum", "rcollar_g", "rbicep_g", "rbicepl_g", "rforearm_g"}},
};
}
