#pragma once
#include <string>
namespace kja_testfix12l {
enum class GodLife { Keep, Depart, Sync };
// A load/read fault defers native writes. A modal/pause is not departure from the save.
constexpr GodLife god_life(bool fault, bool loading, bool no_world, bool idle) {
    return fault || loading ? GodLife::Keep : no_world ? GodLife::Depart : idle ? GodLife::Sync : GodLife::Keep;
}
inline bool module_scope(const std::string& modules, const std::string& module, bool foundry) {
    if (module.empty()) return false;
    if (foundry && module != "plcaa" && module != "kja_foundry") return false;
    return modules.empty() || ("," + modules + ",").find("," + module + ",") != std::string::npos;
}
}
