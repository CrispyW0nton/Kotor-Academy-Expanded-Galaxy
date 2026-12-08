#pragma once
// KLORK2 exact native-body identities. No humanoid ownership while pack timing is unqualified.
#include <cstring>
namespace kja_klork2 {
struct Row {
    unsigned row;
    const char* label;
    const char* model;
    const char* tag;
    float radius, height;
};
inline constexpr Row rows[] = {
    {21664, "Creature_Klorslug_KJA", "c_klorslug", "KJA_KLS_HUNTER", 0.85f, 1.4531f},
    {21665, "Creature_Klorslug_Larva_KJA", "c_klslarva", "KJA_KLS_LARVA", 0.57f, 0.9688f},
    {21666, "Creature_Klorslug_Queen_KJA", "c_klsqueen", "KJA_KLS_QUEEN", 1.37f, 2.2209f},
    {21667, "Creature_Klorslug_Killik_KJA", "c_klskillik", "KJA_KLS_KILLIK", 0.77f, 1.2656f},
    {21668, "Creature_Klorslug_Pet_KJA", "c_klspet", "KJA_KLS_PET", 0.55f, 0.9655f},
};
// The installed hosted K1 appearance table allocates five different rows and uses the model names as labels. Keep the
// original K2 rows exact.
inline constexpr Row hosted_k1_rows[] = {
    {21677, "c_klorslug", "c_klorslug", "KJA_KLS_HUNTER", 0.85f, 1.4531f},
    {21678, "c_klslarva", "c_klslarva", "KJA_KLS_LARVA", 0.57f, 0.9688f},
    {21679, "c_klsqueen", "c_klsqueen", "KJA_KLS_QUEEN", 1.37f, 2.2209f},
    {21680, "c_klskillik", "c_klskillik", "KJA_KLS_KILLIK", 0.77f, 1.2656f},
    {21681, "c_klspet", "c_klspet", "KJA_KLS_PET", 0.55f, 0.9655f},
};
inline const Row* find(unsigned row, const char* label, const char* model, const char* tag, bool hosted_k1 = false) {
    if (hosted_k1) {
        for (const auto& r : hosted_k1_rows)
            if (r.row == row && label && model && tag && !_stricmp(r.label, label) && !_stricmp(r.model, model) &&
                (!_stricmp(r.tag, tag) || (row == 21677 && !_stricmp(tag, "KJA_S2_OWNED"))))
                return &r;
        return nullptr;
    }
    for (const auto& r : rows)
        if (r.row == row && label && model && tag && !_stricmp(r.label, label) && !_stricmp(r.model, model) &&
            (!_stricmp(r.tag, tag) || (row == 21664 && !_stricmp(tag, "KJA_S2_OWNED"))))
            return &r;
    return nullptr;
}
inline bool native_identity(unsigned row, const char* label, const char* model, const char* tag,
                            bool hosted_k1 = false) {
    return find(row, label, model, tag, hosted_k1) != nullptr;
}
inline const Row* hitbox(unsigned row, const char* type, const char* model, int category) {
    if (!type || !model || _stricmp(type, "S")) return nullptr;
    for (const auto& r : rows)
        if (r.row == row && !_stricmp(r.model, model)) return &r;
    for (const auto& r : hosted_k1_rows)
        if (r.row == row && !_stricmp(r.model, model)) return &r;
    return nullptr;
}
}
