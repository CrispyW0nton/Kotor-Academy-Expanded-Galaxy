#pragma once
namespace kja_su02_art {
struct Source {
    const char* name;
    const wchar_t* path;
    unsigned offset, size, type;
    unsigned long long hash;
};
inline const Source sources[] = {
    {"pnl_pause_pc", L"TexturePacks/swpc_tex_gui.erf", 114626072u, 1398256u, 3007u, 10179694000563057378ull},
    {"uibit_brdr_16wc", L"TexturePacks/swpc_tex_gui.erf", 131243959u, 1164u, 3007u, 6731182188892269623ull},
    {"uibit_brdr_16we", L"TexturePacks/swpc_tex_gui.erf", 131249773u, 1162u, 3007u, 9696226313646563351ull},
    {"uibit_brdr_16wct", L"TexturePacks/swpc_tex_gui.erf", 131248611u, 1162u, 3007u, 11265891195743581808ull},
    {"uibit_brdr_16wet", L"TexturePacks/swpc_tex_gui.erf", 131254421u, 1162u, 3007u, 14409239231391865025ull},
    {"uibit_fill_2wt", L"TexturePacks/swpc_tex_gui.erf", 131670751u, 1181u, 3007u, 11475164526840268795ull},
    {"uibit_brdr_16gc", L"TexturePacks/swpc_tex_gui.erf", 131236981u, 1163u, 3007u, 16045415918544811165ull},
    {"uibit_brdr_16ge", L"TexturePacks/swpc_tex_gui.erf", 131238144u, 1163u, 3007u, 2352012846487859639ull},
    {"dialogfont16x16", L"TexturePacks/swpc_tex_gui.erf", 389243u, 76657u, 3007u, 5551720448339825710ull},
    {"uibit_fill_16g", L"TexturePacks/swpc_tex_gui.erf", 131662576u, 1163u, 3007u, 12885550884435352314ull},
    {"uibit_uparrowg", L"TexturePacks/swpc_tex_gui.erf", 132734618u, 395u, 3007u, 3478783950691713845ull},
};
}
