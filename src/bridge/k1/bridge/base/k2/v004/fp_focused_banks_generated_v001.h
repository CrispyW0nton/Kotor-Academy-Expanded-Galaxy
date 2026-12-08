#pragma once
// Included inside kja_fp3 after its data types. No program/global API access. The five arm MDLs (k26hmdb011 k26hmhv002
// k26hmpb012 k26hrfl007 k26wmpst007) are pinned as patched copies with supermodel NULL (was S_Female02, which FPLOAD01
// acquire_raw refuses: every viewmodel create was a clean refusal). Clips are self-contained.
inline constexpr bool focused_heavy_enabled = true;
inline constexpr kja_fpintake::Resource focused_heavy_arm_resources[] = {
    {"k26hmhv002", 2002, 1730656, "23021509eca95c369d0d2b507345d683087d6ad94cd4b1d1256e128aa575980c"},
    {"k26hmhv002", 3008, 235984, "87c218707a87f339ae76666efcbadd010bfab52d4075bc7556afda36f940939f"},
    {"kja_o_hma1a1_01", 3, 12582930, "962c824c6062c322571774ca1d7ad66cecbafa0ed7edeaee9f18b1a1c05edfcc"}};
inline constexpr kja_fpintake::Resource focused_heavy_weapon_resources[] = {
    {"w_hvrptbltr_002", 2002, 104969, "2f446ca9ac2b49c7e124a58a421e7daf3ae26977e338d3ae74aafc8def053de9"},
    {"w_hvrptbltr_002", 3008, 52064, "ef298500989d4f6042571f8805197f7fec5724c8b4d14e7d801079edd743a6d1"},
    {"k26hvg003", 2002, 177260, "3e1627f1789df5495aca975ae4a902347842e5d050110f9c2a97a8d08ec3defd"},
    {"k26hvg003", 3008, 52064, "ef298500989d4f6042571f8805197f7fec5724c8b4d14e7d801079edd743a6d1"},
    {"kfp3t12cc891e11", 3, 1048620, "12cc891e112d72bb0be5de8d9def5cee3fde9ec0a60e29673decfc4c53f45eac"},
    {"kfp3t12cc891e11", 2022, 26, "4b9307b430891abb901f228ca9a9f56ead0ca77db83f58cf6c78873ed04b50ec"}};
inline constexpr Weapon focused_heavy_weapon = {
    "w_hvrptbltr_002",
    24,
    KJA_W_HEAVY,
    focused_heavy_weapon_resources,
    6,
    {{"w_hvrptbltr_002", "k26hvg003", kja_fpload::Role::right,
      "3e1627f1789df5495aca975ae4a902347842e5d050110f9c2a97a8d08ec3defd",
      "ef298500989d4f6042571f8805197f7fec5724c8b4d14e7d801079edd743a6d1", 177260, 52064},
     {}}};
inline constexpr Clip focused_heavy_clips[] = {{"fp_holstered_idle", 1.0},
                                               {"fp_holstered_run", 0.6499999761581421},
                                               {"fp_hvy_draw", 1.2000000476837158},
                                               {"fp_hvy_fidget", 1.7999999523162842},
                                               {"fp_hvy_fire", 0.3333333432674408},
                                               {"fp_hvy_flr", 4.0},
                                               {"fp_hvy_holster", 1.0},
                                               {"fp_hvy_idle", 1.0},
                                               {"fp_hvy_inspect", 3.0},
                                               {"fp_hvy_overheat", 2.0},
                                               {"fp_hvy_run", 0.800000011920929},
                                               {"fp_hvy_vent", 1.0},
                                               {"fp_hvy_vent_in", 0.44999998807907104},
                                               {"fp_hvy_vent_out", 0.4000000059604645}};
inline constexpr Arm focused_heavy_arm = {
    "k26hmhv002",
    "kja_o_hma1a1_01",
    2026110802ull,
    focused_heavy_arm_resources,
    3,
    {"k26hmhv002", "k26hmhv002", kja_fpload::Role::arms,
     "23021509eca95c369d0d2b507345d683087d6ad94cd4b1d1256e128aa575980c",
     "87c218707a87f339ae76666efcbadd010bfab52d4075bc7556afda36f940939f", 1730656, 235984},
    {true, true, true, "967444c6dccafba37d77fd78d27c1dae31a8873b5f0adda6acb567ee4481bd06",
     (1u << unsigned(kja_fpauthored::Action::inspect))},
    202611080201ull,
    focused_heavy_clips,
    14,
    &focused_heavy_weapon,
    96.f};
inline const Arm* focused_bank_arm(const Arm& base, const Weapon& w, const kja_fpskin::Raw& raw) {
    if (!focused_heavy_enabled || raw.sex != 0 || !kja_fpintake::eq(raw.body_name, "kja_o_hma1a1") || raw.gloves.id ||
        raw.gloves.object || raw.gloves.model[0] || !kja_fpintake::eq(base.model, "kfp7a000") ||
        !kja_fpintake::eq(w.model, "w_hvrptbltr_002") || w.base != 24 || w.weapon_class != KJA_W_HEAVY)
        return nullptr;
    return &focused_heavy_arm;
}

// Engineering candidates remain disabled until saved-grip/contact/art admission.
inline constexpr bool focused_p01_enabled = true;
inline constexpr kja_fpintake::Resource focused_p01_arm_resources[] = {
    {"k26hmpb012", 2002, 2557592, "6c4f1330fbd27915cf1c9dfe6212c5a9d3d1a188fd2132d5da7c2697a18f15b8"},
    {"k26hmpb012", 3008, 287888, "50be7fa544ae395efd5be5411cc82e7123f19f5bde4818515bac00e447a8251c"},
    {"kja_o_hma1a1_01", 3, 12582930, "962c824c6062c322571774ca1d7ad66cecbafa0ed7edeaee9f18b1a1c05edfcc"}};
inline constexpr kja_fpintake::Resource focused_p01_weapon_resources[] = {
    {"w_blstrpstl_002", 2002, 31503, "fee37984d3b8f91d6f19e0e1e08ddbebf4b5ed9685a7a6b30c944bf75c053f93"},
    {"w_blstrpstl_002", 3008, 14272, "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71"},
    {"k26hmpg002", 2002, 67840, "85883b077222d1f001b3f3561ca8ae83b11d99d91d4ab8d6719e5949cace4224"},
    {"k26hmpg002", 3008, 14272, "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71"},
    {"kfp3t7af1e681a8", 3, 262188, "7af1e681a81e6b57eabfb60cd6e0ddedff2c84f69fe7aaf2f237b420f14edf12"},
    {"kfp3t7af1e681a8", 2022, 28, "f58587df0f6ef15c881fa6fed5accc5ba2899ffadc3a4d78ef00787010724956"}};
inline constexpr Weapon focused_p01_weapon = {
    "w_blstrpstl_002",
    12,
    KJA_W_PISTOL,
    focused_p01_weapon_resources,
    6,
    {{"w_blstrpstl_002", "k26hmpg002", kja_fpload::Role::right,
      "85883b077222d1f001b3f3561ca8ae83b11d99d91d4ab8d6719e5949cace4224",
      "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71", 67840, 14272},
     {}}};
inline constexpr Clip focused_p01_clips[] = {{"fp_pst_draw", 3.5},
                                             {"fp_pst_idle", 1.0},
                                             {"fp_pst_run", 0.800000011920929},
                                             {"fp_pst_holster", 1.0},
                                             {"fp_pst_inspect", 3.0},
                                             {"fp_pst_overheat", 2.0},
                                             {"fp_pst_fire", 0.3333333432674408},
                                             {"fp_pst_spin", 6.0},
                                             {"fp_holstered_run", 0.6499999761581421},
                                             {"fp_holstered_idle", 1.0},
                                             {"fp_pst_fidget", 1.7999999523162842},
                                             {"fp_pst_vent_in", 0.44999998807907104},
                                             {"fp_pst_vent", 1.0},
                                             {"fp_pst_vent_out", 0.4000000059604645}};
inline constexpr Arm focused_p01_arm = {
    "k26hmpb012",
    "kja_o_hma1a1_01",
    2026110912ull,
    focused_p01_arm_resources,
    3,
    {"k26hmpb012", "k26hmpb012", kja_fpload::Role::arms,
     "6c4f1330fbd27915cf1c9dfe6212c5a9d3d1a188fd2132d5da7c2697a18f15b8",
     "50be7fa544ae395efd5be5411cc82e7123f19f5bde4818515bac00e447a8251c", 2557592, 287888},
    {true, true, false, "c4b449e2eac10dc7fca3d8a4bad0445723d773ea7719887ea9db8fb1dc834746",
     (1u << unsigned(kja_fpauthored::Action::inspect)), 1},
    202611091201ull,
    focused_p01_clips,
    14,
    &focused_p01_weapon,
    96.f,
    nullptr};
inline constexpr bool focused_dd02_enabled = true;
inline constexpr kja_fpintake::Resource focused_dd02_arm_resources[] = {
    {"k26hmdb011", 2002, 4892420, "2843ddd56c324c421346ef405b141a440f4a0ff4a4550977c9181b9e8d53891d"},
    {"k26hmdb011", 3008, 287888, "50be7fa544ae395efd5be5411cc82e7123f19f5bde4818515bac00e447a8251c"},
    {"kja_o_hma1a1_01", 3, 12582930, "962c824c6062c322571774ca1d7ad66cecbafa0ed7edeaee9f18b1a1c05edfcc"}};
inline constexpr kja_fpintake::Resource focused_dd02_weapon_resources[] = {
    {"w_blstrpstl_002", 2002, 31503, "fee37984d3b8f91d6f19e0e1e08ddbebf4b5ed9685a7a6b30c944bf75c053f93"},
    {"w_blstrpstl_002", 3008, 14272, "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71"},
    {"k26hmdgr008", 2002, 123384, "b6ab2a448a557e0311250838198acfa821afb68c4b828fe187ad813bde896dbe"},
    {"k26hmdgr008", 3008, 14272, "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71"},
    {"k26hmdgl008", 2002, 137784, "a3b8101c4549f31b61ffed3e58cf981eaefcf0dfcf0d4ab9d8c6f0d2c226a684"},
    {"k26hmdgl008", 3008, 14272, "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71"},
    {"kfp3t7af1e681a8", 3, 262188, "7af1e681a81e6b57eabfb60cd6e0ddedff2c84f69fe7aaf2f237b420f14edf12"},
    {"kfp3t7af1e681a8", 2022, 28, "f58587df0f6ef15c881fa6fed5accc5ba2899ffadc3a4d78ef00787010724956"}};
inline constexpr Weapon focused_dd02_weapon = {
    "w_blstrpstl_002",
    12,
    KJA_W_PISTOL,
    focused_dd02_weapon_resources,
    8,
    {{"w_blstrpstl_002", "k26hmdgr008", kja_fpload::Role::right,
      "b6ab2a448a557e0311250838198acfa821afb68c4b828fe187ad813bde896dbe",
      "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71", 123384, 14272},
     {"w_blstrpstl_002", "k26hmdgl008", kja_fpload::Role::left,
      "a3b8101c4549f31b61ffed3e58cf981eaefcf0dfcf0d4ab9d8c6f0d2c226a684",
      "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71", 137784, 14272}}};
inline constexpr Clip focused_dd02_clips[] = {{"fp_dual_draw", 4.5},
                                              {"fp_dual_idle", 1.0},
                                              {"fp_dual_run", 0.800000011920929},
                                              {"fp_dual_holster", 1.2666666507720947},
                                              {"fp_dual_inspect", 4.0},
                                              {"fp_dual_overheat", 2.0},
                                              {"fp_dual_fire_r", 0.3333333432674408},
                                              {"fp_dual_fire_l", 0.3333333432674408},
                                              {"fp_dual_spin", 6.0},
                                              {"fp_holstered_run", 0.6499999761581421},
                                              {"fp_holstered_idle", 1.0},
                                              {"fp_dual_fidget", 1.7999999523162842},
                                              {"fp_dual_vent_in", 0.44999998807907104},
                                              {"fp_dual_vent", 1.0},
                                              {"fp_dual_vent_out", 0.4000000059604645}};
inline constexpr Arm focused_dd02_arm = {
    "k26hmdb011",
    "kja_o_hma1a1_01",
    2026110911ull,
    focused_dd02_arm_resources,
    3,
    {"k26hmdb011", "k26hmdb011", kja_fpload::Role::arms,
     "2843ddd56c324c421346ef405b141a440f4a0ff4a4550977c9181b9e8d53891d",
     "50be7fa544ae395efd5be5411cc82e7123f19f5bde4818515bac00e447a8251c", 4892420, 287888},
    {true, true, false, "f846ca9c8d46869f833882266f7248488b42c7915d7de2c57019b2051c08d49c",
     (1u << unsigned(kja_fpauthored::Action::inspect)), 2},
    202611091102ull,
    focused_dd02_clips,
    15,
    &focused_dd02_weapon,
    96.f,
    &focused_dd02_weapon};

inline constexpr bool focused_rifle_enabled = true;
inline constexpr kja_fpintake::Resource focused_rifle_arm_resources[] = {
    {"k26hrfl007", 2002, 2521868, "b143b88268355d73d2ddc25051ee4f58d76bf643367d5d7f7b07a06ef2c35334"},
    {"k26hrfl007", 3008, 235984, "a2f4f1521df4e1153b2976909d597debc4a4e0f4fe62a73d350f13119d6dc4dc"},
    {"kja_o_hma1a1_01", 3, 12582930, "962c824c6062c322571774ca1d7ad66cecbafa0ed7edeaee9f18b1a1c05edfcc"}};
inline constexpr kja_fpintake::Resource focused_rifle_weapon_resources[] = {
    {"w_blstrrfl_002", 2002, 51930, "fdd6c74295919c67020a35e542338d1c9c5e0b2738c455911dcd0f4e6db78032"},
    {"w_blstrrfl_002", 3008, 23072, "cb01e1a8b95ca406ccee8b9d074c62b06960e5c721d4eeacd571a4a9500433ac"},
    {"k26hrfg007", 2002, 152424, "c1c10e91db2fa6f80e23177b1cb2efe168887d3fbd7f511fe1cacfa1b4c6becf"},
    {"k26hrfg007", 3008, 23072, "cb01e1a8b95ca406ccee8b9d074c62b06960e5c721d4eeacd571a4a9500433ac"},
    {"kfp3tf647c6e85f", 3, 1048620, "f647c6e85f320548deaa9803443696895f2627561e9002b1bd8a1a59b9748443"},
    {"kfp3tf647c6e85f", 2022, 28, "f58587df0f6ef15c881fa6fed5accc5ba2899ffadc3a4d78ef00787010724956"}};
inline constexpr Clip focused_rifle_clips[] = {{"fp_idle", 1.0},
                                               {"fp_draw", 1.2000000476837158},
                                               {"fp_fire", 0.3333333432674408},
                                               {"fp_holster", 1.0},
                                               {"fp_rfl_flr", 6.0},
                                               {"fp_inspect", 3.0},
                                               {"fp_run", 0.800000011920929},
                                               {"fp_overheat", 2.0},
                                               {"fp_holstered_idle", 1.0},
                                               {"fp_holstered_run", 0.6499999761581421},
                                               {"fp_fidget", 1.7999999523162842},
                                               {"fp_vent_in", 0.44999998807907104},
                                               {"fp_vent", 1.0},
                                               {"fp_vent_out", 0.4000000059604645}};
inline constexpr Weapon focused_rifle77_weapon = {
    "w_blstrrfl_002",
    77,
    KJA_W_RIFLE,
    focused_rifle_weapon_resources,
    6,
    {{"w_blstrrfl_002", "k26hrfg007", kja_fpload::Role::right,
      "c1c10e91db2fa6f80e23177b1cb2efe168887d3fbd7f511fe1cacfa1b4c6becf",
      "cb01e1a8b95ca406ccee8b9d074c62b06960e5c721d4eeacd571a4a9500433ac", 152424, 23072},
     {}}};
inline constexpr Arm focused_rifle77_arm = {
    "k26hrfl007",
    "kja_o_hma1a1_01",
    2026110911ull,
    focused_rifle_arm_resources,
    3,
    {"k26hrfl007", "k26hrfl007", kja_fpload::Role::arms,
     "b143b88268355d73d2ddc25051ee4f58d76bf643367d5d7f7b07a06ef2c35334",
     "a2f4f1521df4e1153b2976909d597debc4a4e0f4fe62a73d350f13119d6dc4dc", 2521868, 235984},
    {true, true, false, "c58df4d22fd0b75698e2d3ac80a0bd0711a4aed46aa0aeffbb6ac716ba8f93d1", 0, 3},
    202611091101ull,
    focused_rifle_clips,
    14,
    &focused_rifle77_weapon,
    96.f,
    nullptr};
inline constexpr Weapon focused_rifle105_weapon = {
    "w_blstrrfl_002",
    105,
    KJA_W_RIFLE,
    focused_rifle_weapon_resources,
    6,
    {{"w_blstrrfl_002", "k26hrfg007", kja_fpload::Role::right,
      "c1c10e91db2fa6f80e23177b1cb2efe168887d3fbd7f511fe1cacfa1b4c6becf",
      "cb01e1a8b95ca406ccee8b9d074c62b06960e5c721d4eeacd571a4a9500433ac", 152424, 23072},
     {}}};
inline constexpr Arm focused_rifle105_arm = {
    "k26hrfl007",
    "kja_o_hma1a1_01",
    2026110911ull,
    focused_rifle_arm_resources,
    3,
    {"k26hrfl007", "k26hrfl007", kja_fpload::Role::arms,
     "b143b88268355d73d2ddc25051ee4f58d76bf643367d5d7f7b07a06ef2c35334",
     "a2f4f1521df4e1153b2976909d597debc4a4e0f4fe62a73d350f13119d6dc4dc", 2521868, 235984},
    {true, true, false, "c58df4d22fd0b75698e2d3ac80a0bd0711a4aed46aa0aeffbb6ac716ba8f93d1", 0, 3},
    202611091101ull,
    focused_rifle_clips,
    14,
    &focused_rifle105_weapon,
    96.f,
    nullptr};
inline const Arm* focused_rifle_arm_for(const Arm& base, const Weapon& right, const Weapon* left,
                                        const kja_fpskin::Raw& raw) {
    if (!focused_rifle_enabled || left || raw.sex != 0 || !kja_fpintake::eq(raw.body_name, "kja_o_hma1a1") ||
        raw.gloves.id || raw.gloves.object || raw.gloves.model[0] || !kja_fpintake::eq(base.model, "kfp7a000") ||
        !kja_fpintake::eq(right.model, "w_blstrrfl_002") || right.weapon_class != KJA_W_RIFLE)
        return nullptr;
    if (right.base == 77) return &focused_rifle77_arm;
    if (right.base == 105) return &focused_rifle105_arm;
    return nullptr;
}

inline constexpr bool focused_wookiee_enabled = true;
inline constexpr kja_fpintake::Resource focused_wookiee_arm_resources[] = {
    {"k26wmpst007", 2002, 3718952, "0131352e520a0ed4f912aa0dc62688d1b21835fcbee6d7b4639ae6b147eb0c5a"},
    {"k26wmpst007", 3008, 2281568, "23765803eddd77499b42ad275c28887cce492b6348f407b6f03fe3bc64df02c1"},
    {"kwmthm001", 3, 50331692, "e12f358145b8c1979416f0bcaf94c9e8461e1f8b7c95cd497b201d6c56e73cb8"},
    {"kf_w2m_arm_grey", 3, 50331692, "917dab27ca2467390baac44c660f827d54718cd014c4f9ce47138cfe5673519d"},
    {"kf_w2m_shl_grey", 3, 50331692, "30d6923ef25189897ba04a29041787669c9d6eb888847b81d8726a2857c2c513"},
    {"kfp3t30d6923ef2", 3, 50331692, "30d6923ef25189897ba04a29041787669c9d6eb888847b81d8726a2857c2c513"}};
inline constexpr kja_fpintake::Resource focused_wookiee_weapon_resources[] = {
    {"w_blstrpstl_002", 2002, 31503, "fee37984d3b8f91d6f19e0e1e08ddbebf4b5ed9685a7a6b30c944bf75c053f93"},
    {"w_blstrpstl_002", 3008, 14272, "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71"},
    {"k26wmpg006", 2002, 103196, "2ba853e45d496f39d628da39f128ee418bcebeabef7cde53ca5de45aaa9ddcc4"},
    {"k26wmpg006", 3008, 14272, "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71"},
    {"kfp3t7af1e681a8", 3, 262188, "7af1e681a81e6b57eabfb60cd6e0ddedff2c84f69fe7aaf2f237b420f14edf12"},
    {"kfp3t7af1e681a8", 2022, 28, "f58587df0f6ef15c881fa6fed5accc5ba2899ffadc3a4d78ef00787010724956"}};
inline constexpr Weapon focused_wookiee_weapon = {
    "w_blstrpstl_002",
    12,
    KJA_W_PISTOL,
    focused_wookiee_weapon_resources,
    6,
    {{"w_blstrpstl_002", "k26wmpg006", kja_fpload::Role::right,
      "2ba853e45d496f39d628da39f128ee418bcebeabef7cde53ca5de45aaa9ddcc4",
      "b249ec22a571571bfd3760edd4049ac296250d6029198726160510a868a59e71", 103196, 14272},
     {}}};
inline constexpr Clip focused_wookiee_clips[] = {{"fp_pst_idle", 1.0},
                                                 {"fp_pst_fire", 0.3333333432674408},
                                                 {"fp_pst_draw", 3.5},
                                                 {"fp_pst_holster", 1.0},
                                                 {"fp_pst_run", 0.800000011920929},
                                                 {"fp_pst_inspect", 3.0},
                                                 {"fp_pst_overheat", 2.0},
                                                 {"fp_pst_fidget", 1.7999999523162842},
                                                 {"fp_pst_vent_in", 0.44999998807907104},
                                                 {"fp_pst_vent", 1.0},
                                                 {"fp_pst_vent_out", 0.4000000059604645},
                                                 {"fp_holstered_idle", 1.0},
                                                 {"fp_holstered_run", 0.6499999761581421},
                                                 {"fp_pst_spin", 6.0}};
inline constexpr Arm focused_wookiee_arm = {
    "k26wmpst007",
    "kfp3t30d6923ef2",
    2026110913ull,
    focused_wookiee_arm_resources,
    6,
    {"k26wmpst007", "k26wmpst007", kja_fpload::Role::arms,
     "0131352e520a0ed4f912aa0dc62688d1b21835fcbee6d7b4639ae6b147eb0c5a",
     "23765803eddd77499b42ad275c28887cce492b6348f407b6f03fe3bc64df02c1", 3718952, 2281568},
    {true, true, false, "5bbc520c8c9095e52d61a1bc5ec7b6add42280121f3ee7829c7d77d528a83eee", 0, 1},
    202611091301ull,
    focused_wookiee_clips,
    14,
    &focused_wookiee_weapon,
    96.f};
inline const Arm* focused_wookiee_arm_for(const Arm& base, const Weapon& right, const Weapon* left,
                                          const kja_fpskin::Raw& raw) {
    if (!focused_wookiee_enabled || left || raw.drawn_row != 1628 || raw.sex != 0 ||
        !kja_fpintake::eq(raw.body_name, "kja_w2m_grey") || raw.gloves.id || raw.gloves.object || raw.gloves.model[0] ||
        !kja_fpintake::eq(base.model, "kfp7a023") || base.revision != 913333925925137552ull ||
        !kja_fpintake::eq(base.texture, "kfp3t30d6923ef2") || !kja_fpintake::eq(right.model, "w_blstrpstl_002") ||
        right.base != 12 || right.weapon_class != KJA_W_PISTOL)
        return nullptr;
    return &focused_wookiee_arm;
}

inline const Arm* focused_bank_arm(const Arm& base, const Weapon& right, const Weapon* left,
                                   const kja_fpskin::Raw& raw) {
    if (auto* w = focused_wookiee_arm_for(base, right, left, raw)) return w;
    if (!left)
        if (auto* heavy = focused_bank_arm(base, right, raw)) return heavy;
    if (auto* rifle = focused_rifle_arm_for(base, right, left, raw)) return rifle;
    if (raw.sex != 0 || !kja_fpintake::eq(raw.body_name, "kja_o_hma1a1") || raw.gloves.id || raw.gloves.object ||
        raw.gloves.model[0] || !kja_fpintake::eq(base.model, "kfp7a000") ||
        !kja_fpintake::eq(right.model, "w_blstrpstl_002") || right.base != 12 || right.weapon_class != KJA_W_PISTOL)
        return nullptr;
    if (left) {
        if (!focused_dd02_enabled || !kja_fpintake::eq(left->model, "w_blstrpstl_002") || left->base != 12 ||
            left->weapon_class != KJA_W_PISTOL)
            return nullptr;
        return &focused_dd02_arm;
    }
    return focused_p01_enabled ? &focused_p01_arm : nullptr;
}
