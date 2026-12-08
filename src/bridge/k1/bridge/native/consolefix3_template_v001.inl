// Current native resource scope, read-only UTC + loaded appearance metadata. No cross-module resource substitution.
namespace consolefix3_native {
struct TemplateInfo {
    int appearance = -1;
    float radius = 3.5f;
    bool large = true;
    char model[33]{};
    bool known = false;
};
inline bool template_info(const char* resref, TemplateInfo& out) {
    out = {};
    if (!qualified() || !devcon_native::idle() || !devcon_v2_code_qualified()) return false;
    alignas(4) unsigned char storage[0xa0]{};
    char name[17]{};
    bool constructed = false, ok = false;
    if (!resref || !resref[0] || strlen(resref) > 16) return false;
    strncpy_s(name, resref, _TRUNCATE);
    __try {
        const auto g = reinterpret_cast<uintptr_t>(storage);
        reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint16_t, const char*, const char*)>(0x716fd0)(g, 2027,
                                                                                                          "UTC ", name);
        constructed = true;
        uint32_t top = 0;
        int present = 0;
        if (tn::at<uint32_t>(g, 0x94) && reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t*)>(0x7189d0)(g, &top)) {
            out.appearance =
                int(reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, const uint32_t*, const char*, int*, uint16_t)>(
                    0x718b00)(g, &top, "Appearance_Type", &present, 0xffff));
            ok = present && out.appearance != 0xffff;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
    }
    if (constructed) {
        __try {
            reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x7171b0)(reinterpret_cast<uintptr_t>(storage));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ok = false;
            faulted = true;
        }
    }
    if (!ok) return false;
    const auto table = kja_dm01_k2::appearance_table();
    char hit[32]{}, space[32]{}, personal[32]{};
    if (!table) return false;
    // Existing exact-image C2DA/string owner; no pointer or allocated native string is retained.
    const bool h = kja_playdroid_native::cell(table, out.appearance, "hitradius", hit, sizeof hit);
    const bool s = kja_playdroid_native::cell(table, out.appearance, "creperspace", space, sizeof space);
    const bool ps =
        spawnnear_use() && kja_playdroid_native::cell(table, out.appearance, "perspace", personal, sizeof personal);
    char* end = nullptr;
    float radius = 0;
    if (h) {
        const float v = strtof(hit, &end);
        if (end != hit && !*end && std::isfinite(v) && v > 0 && v <= 10) radius = std::max(radius, v);
    }
    if (s) {
        const float v = strtof(space, &end);
        if (end != space && !*end && std::isfinite(v) && v > 0 && v <= 10) radius = std::max(radius, v);
    }
    if (ps) {
        const float v = strtof(personal, &end);
        if (end != personal && !*end && std::isfinite(v) && v > 0 && v <= 10) radius = std::max(radius, v);
    }
    if (radius <= 0) return false;
    if (!kja_playdroid_native::cell(table, out.appearance, "race", out.model, sizeof out.model))
        kja_playdroid_native::cell(table, out.appearance, "modela", out.model, sizeof out.model);
    out.radius = std::max(.35f, radius);
    out.large = out.radius >= 2.f;
    out.known = true;
    return true;
}
} // namespace consolefix3_native
