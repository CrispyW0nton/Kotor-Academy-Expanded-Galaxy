#pragma once
#include <cstddef>
#include <cstdint>
namespace kja_sbr2_voice {
struct Asset {
    const char* name;
    uint32_t audio_size;
    const char* audio_sha;
    uint32_t lip_size;
    const char* lip_sha;
};
// Candidate hashes are for native read-only qualification. Voice listening, closure semantics and retail camera/skip
// evidence outstanding.
inline constexpr bool reviewed_package = false;
inline const Asset manifest[] = {
    {"kja_bd_id02", 22954, "ca336a4bf491fc28276a42c9008873efaf5ed1f7edb929745b64af66d5719299", 286,
     "4254ee9f25f9018060044a668096c0dacf6772775b6ef0933b80460c43f463f8"},
    {"kja_bd_id03", 23602, "da005df751082905efd3ce9ca79f0b1d1d2eb16de162f864ffa12676ca92ae84", 266,
     "0633fe7cfcadd903941d63f3eef53de904aaade8fcca2c27b0be82a438fd6f3f"},
    {"kja_bd_id04", 26410, "4e80cf74abce6f7cab6ac0e2e20459ae4c763c644fbd966fae2ad533bbc2d255", 276,
     "ff97dc10b6812581eafdf65eb6ee66fa9bea0f1f945edaed678c50516cef54a7"},
    {"kja_bd_id05", 14530, "2fa161f121f8ecaf1029c4929149b119e3e4efe193e9f99412dcb575a872e21b", 166,
     "0165de4b4d2810d7eaec583be68e0ab5d0544b974325536843a1812d4f7f7748"},
    {"kja_bd_sb00", 18418, "b6880220c9da02d3fef0ddd8a97a6890ca456c5bacad67da8a3fd65ef278a253", 211,
     "fa587f7bf0906d5937a5be052ee7b0c048e1977e8bcc99d1dc14febc962375fb"},
    {"kja_bd_sb00p", 19930, "e6dfc98ecff601010b6975042092e43fe53bbd8a6331cf58a0b616aa70438f1d", 226,
     "54b6ed6783ec0caf378302c849d32c73ae8cdddedac6f7b278043941d79012e7"},
    {"kja_bd_sb11", 30082, "3c0ed99b6229d42c8ed3b9656519bb9bdec89bd438f3c48adac2861cb59572bf", 311,
     "3efe78ba7e93a0e35af78989182162e86e4522130e811e09098fae2ffe6018a9"},
    {"kja_bd_sb30", 28570, "25984bc33469dfed2d8628161237cab5ff07a1529925ccd1c7eeab8530043b33", 261,
     "aeff8d4f8f88c132d91cbc5dae63c84dcf7fb9cae7593fa62583856a091d3495"},
    {"kja_bd_sb30b", 16258, "8ffe808558198b0bb86085adc72a5135ff69a79ffd0a58f8cd1542727b7a530d", 166,
     "e8d1237492661ac45b8eb571b73ddfac3dd7d883a58e7b1f29b68d3c5768e885"},
};
static_assert(sizeof(manifest) / sizeof(manifest[0]) == 9, "nine exact selected takes");
}
