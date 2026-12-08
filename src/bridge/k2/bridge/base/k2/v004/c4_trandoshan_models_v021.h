#pragma once
namespace kja_c4 {
inline bool trandoshan_body(unsigned row, unsigned sex, const std::string& original, const std::string& mapped) {
    const auto* b = binding(row);
    if (!b || b->fullbody || b->sex != sex || strcmp(b->species, "trandoshan")) return false;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbam") && mapped == "ktrfh_pfbam") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "n_commf") && mapped == "ktrfh_ncommf") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbcm") && mapped == "ktrfh_pfbcm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbdm") && mapped == "ktrfh_pfbdm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbem") && mapped == "ktrfh_pfbem") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbfm") && mapped == "ktrfh_pfbfm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbgm") && mapped == "ktrfh_pfbgm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbhm") && mapped == "ktrfh_pfbhm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbim") && mapped == "ktrfh_pfbim") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbjm") && mapped == "ktrfh_pfbjm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbkm") && mapped == "ktrfh_pfbkm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbl") && mapped == "ktrfh_pfbl") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbmm") && mapped == "ktrfh_pfbmm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "pfbnm") && mapped == "ktrfh_pfbnm") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_jrb_f") && mapped == "ktrfh_jrb") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_jrb_f_c02") && mapped == "ktrfh_jrb_c02") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_jrb_f_c03") && mapped == "ktrfh_jrb_c03") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_jrb_f_c04") && mapped == "ktrfh_jrb_c04") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_smg_f") && mapped == "ktrfh_smg") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_smg_f_c02") && mapped == "ktrfh_smg_c02") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_sac_f") && mapped == "ktrfh_sac") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_sac_f_c02") && mapped == "ktrfh_sac_c02") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_tec_f") && mapped == "ktrfh_tec") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_bhn_f") && mapped == "ktrfh_bhn") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_bhn_f_c02") && mapped == "ktrfh_bhn_c02") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_sch_f") && mapped == "ktrfh_sch") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_ech_f") && mapped == "ktrfh_ech") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_plt_f") && mapped == "ktrfh_plt") return true;
    if (sex == 1 && !_stricmp(original.c_str(), "kja_o_plt2f") && mapped == "ktrfh_plt2") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbam") && mapped == "ktrmh_pmbam") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "n_commm") && mapped == "ktrmh_ncommm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbcm") && mapped == "ktrmh_pmbcm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbdm") && mapped == "ktrmh_pmbdm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbem") && mapped == "ktrmh_pmbem") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbfm") && mapped == "ktrmh_pmbfm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbgm") && mapped == "ktrmh_pmbgm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbhm") && mapped == "ktrmh_pmbhm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbim") && mapped == "ktrmh_pmbim") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbjm") && mapped == "ktrmh_pmbjm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbkm") && mapped == "ktrmh_pmbkm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbmm") && mapped == "ktrmh_pmbmm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "pmbnm") && mapped == "ktrmh_pmbnm") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_bhn_m") && mapped == "ktrmh_bhn") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_bhn_m_c02") && mapped == "ktrmh_bhn_c02") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_ech_m") && mapped == "ktrmh_ech") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_hma1a1") && mapped == "ktrmh_hma") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_hma1a1_c02") && mapped == "ktrmh_hma_c02") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_hma1a1_c03") && mapped == "ktrmh_hma_c03") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_hma1a1_c04") && mapped == "ktrmh_hma_c04") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_plt_m") && mapped == "ktrmh_plt") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_plt2m") && mapped == "ktrmh_plt2") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_sac_m") && mapped == "ktrmh_sac") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_sac2m") && mapped == "ktrmh_sac2") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_sch_m") && mapped == "ktrmh_sch") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_smg_m") && mapped == "ktrmh_smg") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_smg_m_c02") && mapped == "ktrmh_smg_c02") return true;
    if (sex == 0 && !_stricmp(original.c_str(), "kja_o_tec_m") && mapped == "ktrmh_tec") return true;
    return false;
}
}

namespace kja_c4 {
inline bool trandoshan_skin(unsigned row, unsigned sex, const std::string& col, const std::string& original,
                            const std::string& mapped) {
    const auto* b = binding(row);
    if (!b || b->fullbody || b->sex != sex || strcmp(b->species, "trandoshan")) return false;
    // Blank = the body model's own bitmaps (claws keep their texture; the skin / clothing is written into the body meshes)
    if (mapped.empty())
        return col == "texa" || col == "texaevil" || col == "texb" || col == "texbevil" ||
               (sex == 1 && (col == "texl" || col == "texlevil"));
    if (sex == 0 && mapped == "ktrmhba")
        return (col == "texa" && !_stricmp(original.c_str(), "pmbama")) ||
               (col == "texaevil" && !_stricmp(original.c_str(), "pmbamd"));
    if (sex == 1 && mapped == "ktrfhba")
        return (col == "texa" && !_stricmp(original.c_str(), "pfbama")) ||
               (col == "texaevil" && !_stricmp(original.c_str(), "pfbamd"));
    if (sex == 1 && mapped == "ktrfhbl")
        return (col == "texl" && !_stricmp(original.c_str(), "pfbla")) ||
               (col == "texlevil" && !_stricmp(original.c_str(), "pfblad"));
    return false;
}

} // namespace kja_c4
