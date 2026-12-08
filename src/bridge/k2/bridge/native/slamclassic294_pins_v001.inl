// SLAM270B qualified pairs, MDL then MDX. Each campaign has a distinct script.
constexpr const char* scriptPin =
    "d2d0b12a698575100277adffe755de87490d66e893bd8f2aaecf1e489278dc63"; // HURL57 + FXOBJ57 kjf_cast.ncs (patch_fxobj57pins_v001)
struct ReceiverPin {
    const char* provider;
    const char* mdl;
    const char* mdx;
    bool matched;
};
ReceiverPin pins[] = {
    {"s_male01", "f75faeaff4d2c46cb3e83c838171e4592d61704a5af8511d40320d1beb3ef874",
     "3518954b01f3432ee0a0308d75ee2cc14ec6139982c61d66562da32973f8a2c7", false},
    {"p_hk47", "1f2f9ff642cababa34fe1d70ab6d89dbdaad9a8dee7ab86915dda065eae0ecfb",
     "bca4693b12c9012a0b1cd3d995741fbb5c8c30e973910a344324b188bb728c93", false},
    {"c_klorslug", "424bae5b8ae334b63dce0d6eaac23a9002443117d6181357bc9faf69bbff4de2",
     "952c16f8e0199ca1c90ab6e5829659b6533adae5e875f507e6b44d6ae7b4d2b2", false},
    {"c_kinrath", "f4f94cff16bdc1744c0a84f431429321631a76a241160f3e557c823823c7fc2d",
     "c70e6ee5cd6cf2f9afb6d175e43711df9cf3e492c4aa3c6dd6aeff4a360df632", false},
    {"c_zakkeg", "e7ca51896d6384cb8fc8753ad470a8dbe31555acad13f73227b98c132090ab17",
     "a92b9897124b7701a6d77194510cf56a6c5a0358b3df63715bcf9d0c18a232b1", false},
    {"c_drexl", "230d1767579bc96be87d0c6d66b1106560ca126ea7e3b6ffe95a78f610ff1335",
     "740dd3f7cda953cb6fc0f02c777e515bcd5f1d461ee333159f9e00edf3407e15", false},
    {"c_drdsentry", "28a07fbfcf69e6b1e9920cb034198df2fec7b60048d2b71e9d89f687f37ac9a6",
     "1914308c1256f84484a9128c40d5ac05fad1caa96cc2cd1df6fa613237cdf0ff", false},
};
