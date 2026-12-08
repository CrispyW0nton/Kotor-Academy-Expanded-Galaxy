#pragma once
// From the installed K1HEADS03 catalog and its exact model, light and dark texture cells. Only bodies with an existing
// same-sex, same-tone FP3 art witness are enrolled.
namespace kja_k1fp329 {
struct Skin {
    unsigned arm, sex;
    const char* bodies;
};
inline constexpr Skin skins[] = {
    {0, 0, "|kja_o_bhn_m_c02|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_bhn_m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_ech_m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_hma1a1_c02|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_hma1a1_c03|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_hma1a1_c04|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_hma1a1|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_plt2m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_plt_m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_sac2m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_sac_m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_sch_m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_smg_m_c02|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_smg_m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|kja_o_tec_m|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|n_commm|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|p_attonbb|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {0, 0, "|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {1, 0, "|n_commm|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {1, 0, "|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {2, 0, "|n_commm|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {2, 0, "|pmbam|pmbcm|pmbdm|pmbem|pmbfm|pmbgm|pmbhm|pmbim|pmbjm|pmbkm|pmbmm|pmbnm|pmbom|"},
    {3, 1, "|kja_o_bhn_f_c02|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_bhn_f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_ech_f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_jrb_f_c02|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_jrb_f_c03|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_jrb_f_c04|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_jrb_f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_plt2f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_plt_f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_sac_f_c02|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_sac_f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_sch_f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_smg_f_c02|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_smg_f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|kja_o_tec_f|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|n_commf|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|n_twilekf|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {3, 1, "|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {4, 1, "|n_commf|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {4, 1, "|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {5, 1, "|n_commf|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
    {5, 1, "|pfbam|pfbcm|pfbdm|pfbem|pfbfm|pfbgm|pfbhm|pfbim|pfbjm|pfbkm|pfbl|pfbmm|pfbnm|pfbom|"},
};
inline constexpr unsigned first_row = 21699;
inline constexpr unsigned char skin_for_row[] = {
    37, 28, 25, 26, 27, 35, 34, 32, 31, 33, 36, 23, 22, 24, 30, 29, 38, 39, 37, 28, 25, 26, 27, 35, 34, 32, 31, 33, 36,
    23, 22, 24, 30, 29, 38, 39, 37, 28, 25, 26, 27, 35, 34, 32, 31, 33, 36, 23, 22, 24, 30, 29, 38, 39, 42, 43, 43, 43,
    43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 42, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43,
    43, 43, 43, 42, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 42, 43, 43, 43, 43, 43, 43, 43,
    43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 40, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 40,
    41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 40, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41,
    41, 41, 41, 41, 41, 41, 40, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 15, 6,  3,  4,  5,
    13, 12, 10, 9,  11, 14, 1,  0,  2,  8,  7,  16, 17, 15, 6,  3,  4,  5,  13, 12, 10, 9,  11, 14, 1,  0,  2,  8,  7,
    16, 17, 15, 6,  3,  4,  5,  13, 12, 10, 9,  11, 14, 1,  0,  2,  8,  7,  16, 17, 20, 21, 21, 21, 21, 21, 21, 21, 21,
    21, 21, 21, 21, 21, 21, 21, 21, 21, 20, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 20, 21,
    21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 20, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21,
    21, 21, 21, 21, 21, 20, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 18, 19, 19, 19, 19, 19,
    19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 18, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19,
    19, 18, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 18, 19, 19, 19, 19, 19, 19, 19, 19, 19,
    19, 19, 19, 19, 19, 19, 19, 19, 18, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 37, 28, 25,
    26, 27, 35, 34, 32, 31, 33, 36, 23, 22, 24, 30, 29, 38, 39, 37, 28, 25, 26, 27, 35, 34, 32, 31, 33, 36, 23, 22, 24,
    30, 29, 38, 39, 42, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 40, 41, 41, 41, 41, 41, 41,
    41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 15, 6,  3,  4,  5,  13, 12, 10, 9,  11, 14, 1,  0,  2,  8,  7,  16, 17,
    15, 6,  3,  4,  5,  13, 12, 10, 9,  11, 14, 1,  0,  2,  8,  7,  16, 17,
};
inline bool retail(unsigned row) {
    return row >= first_row && row - first_row < sizeof(skin_for_row);
}
inline bool supports(const Skin& skin, const kja_fpskin::Raw& raw) {
    const size_t n = strnlen(raw.body_name, sizeof(raw.body_name));
    if (raw.sex != skin.sex || !n || n == sizeof(raw.body_name)) return false;
    for (const char* p = skin.bodies; p && p[1]; p = std::strchr(p + 1, '|')) {
        if (!_strnicmp(p + 1, raw.body_name, n) && p[n + 1] == '|') return true;
    }
    return false;
}
// Supply only the captured descriptor and, if qualified, the actual saved row. The original selector still validates
// the transition, equipment, resources and clips.
inline unsigned select_rows(bool campaign, const kja_chargen5::Catalog& catalog, const kja_fpskin::Raw& raw,
                            kja_fp3::Appearance (&pair)[2]) {
    if (!campaign || !raw.valid || !retail(raw.drawn_row) || !catalog.k1_heads_ready || !catalog.supplement_tables ||
        catalog.error != kja_chargen5::CatalogError::none ||
        catalog.digest != "7f7920590cec0b9d4b7ce01651f4e48471ded873e60115fbd34bf57872b2173d")
        return 0;
    const auto& drawn = skins[skin_for_row[raw.drawn_row - first_row]];
    if (!supports(drawn, raw)) return 0;
    pair[0] = {raw.drawn_row, drawn.arm, drawn.sex, drawn.bodies};
    if (raw.saved_row == raw.drawn_row || !retail(raw.saved_row)) return 1;
    const auto& saved = skins[skin_for_row[raw.saved_row - first_row]];
    if (!supports(saved, raw)) return 1;
    pair[1] = {raw.saved_row, saved.arm, saved.sex, saved.bodies};
    return 2;
}
} // namespace kja_k1fp329
