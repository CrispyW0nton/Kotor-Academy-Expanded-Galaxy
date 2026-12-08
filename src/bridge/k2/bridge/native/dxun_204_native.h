//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

namespace kja::galaxy_travel204 {

inline constexpr char dxunIngressSha[] = "bb630f736f55b994fd50b08c5359de61c38bb7fa5e3b11ef17c4070f6a85a27f";
inline constexpr char dxunStockSha[] = "4e53e8cf3e9205cf01f9b84aab2f6bacc98dce8d66f8edce196de3f793cd5c54";
inline bool dxunEnabled = false;

struct DxunVisit {
    Address module{};
    Address globals{};
    bool armed{};
    bool delivered{};
};
inline DxunVisit dxun;

inline bool dxunProviders() {
    using telos_return203::game;
    using telos_return203::lockFile;
    const auto over = game / L"Override";
    return flight::absent(game / L"modules/421dxn.mod") && flight::absent(over / L"a_dxun_cs.ncs") &&
           lockFile(over / L"attond.dlg", "6f8805a9bc3b7ec29d852a310f2dee82b281be2680e5055b2137b017875608ad") &&
           lockFile(over / L"a_to_421dxn.ncs", dxunIngressSha) &&
           lockFile(over / L"k_421_modload.ncs", "83c786dd3cb9d383138740f6111300b94087f6c66bfc26d80f830391684703db") &&
           lockFile(over / L"k_421_modheart.ncs", "7b00717f649e697007c94d540a1c17a2824ade78a75fe791cb13e48e95ac13e3") &&
           lockFile(over / L"kja_dx_win.ncs", "f37713b9ebf0d14d9b10991ab18947db4d189388f05b194a185ad0bb63503378") &&
           (lockFile(over / L"globalcat.2da", telosCatalogSha) || lockFile(over / L"globalcat.2da", catalogSha)) &&
           lockFile(game / L"modules/003ebo.mod", "928446d197abdf7ab7d41830333a59fde8c3e9217ffa9a200c94cf834fa2a4c5") &&
           lockFile(game / L"modules/421DXN.rim", "64277fd0a4b7d402f0ec3eb6ca57245bbf9510639a91d7e0ac2e93c098ea390f") &&
           lockFile(game / L"modules/421DXN_s.rim", "44d286eee7391914342e966ce95fe6001dad6992704ce2880199769948bf192a");
}

inline bool dxunEdge(Address& module, Address& globals) {
    Address app{}, server{};
    module = telos_return203::currentModule(app, server);
    globals = server + 0x100fc;
    std::string from;
    return module && native::readString(module + 0x5c, from, true) && from == "003ebo" &&
           globalType(globals, "KJA_DX162_PHASE", 1) && readNumber(globals, "400DXN_Space_Battle") == 1 &&
           readNumber(globals, "401DXN_Visited") == 0 && readNumber(globals, "401DXN_STARTED") == 3;
}

inline void observeDxun(const Address* args) {
    if (!dxunEnabled) return;
    const bool dialogue = args[0] == sblive02::dialogueCall + sizeof(sblive02::dialogueBefore);
    if (!dialogue && !dxun.module) return;
    std::string script;
    const bool selected = dialogue && args[3] == 1 && native::readString(args[1], script) && script == "a_to_421dxn";
    if (!selected && !dxun.module) return;
    Address module{}, globals{};
    const bool edge = dxunEdge(module, globals);
    if (dxun.module != module) dxun = {};
    if (!selected || !edge) return;
    if (dxun.delivered) {
        dxun.armed = true;
        return;
    }
    if (!inActionMode || !inActionMode() ||
        !sblive02::qualification.allows(sblive02::Beat::dxun, sboption01::current().kja_space_battles_enabled()) ||
        GetPrivateProfileIntW(L"kja", L"dxuncut01_hold", 1, native::ini()) != 0 ||
        GetPrivateProfileIntW(L"kja", L"sbseam01_hold_dxun", 1, native::ini()) != 0 ||
        readNumber(globals, "KJA_DX162_PHASE") != 0)
        return;
    dxun = {module, globals, true, false};
}

inline std::unique_ptr<flight::VerifiedProduct> dxunFlight() {
    using namespace telos_return203;
    auto product = flight::openPublishedProduct(game, launchNonce);
    if (!product) return {};
    const auto& p = product->product;
    if (p.executableSha != exeSha || p.manifestSha != setupSha || p.stageSha != stageSha || p.localSha != localSha ||
        !p.pack.empty())
        return {};
    return product;
}

} // namespace kja::galaxy_travel204
