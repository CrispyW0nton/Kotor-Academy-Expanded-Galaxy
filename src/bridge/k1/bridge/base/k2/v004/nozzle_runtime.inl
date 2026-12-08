bool partPose(uintptr_t gob, const char* name, ch::hc::TRS& value) {
    __try {
        const auto root = hn::root(gob);
        uintptr_t part = 0;
        if (!root.part || !hn::part_named_raw(root.part, name, 0, part) || part == root.part ||
            std::memcmp(reinterpret_cast<const void*>(0x457510), "\x55\x8b\xec\x81\xec\x30\x01\x00\x00", 9))
            return false;
        float p[3]{NAN, NAN, NAN}, q[4]{};
        reinterpret_cast<void(__thiscall*)(uintptr_t, float*, float*)>(0x457510)(part, p, q);
        const double norm = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
        if (!(norm >= .98 && norm <= 1.02) || !finite({p[0], p[1], p[2]})) return false;
        value = {{p[0], p[1], p[2]}, ch::hc::unit(ch::hc::Q{q[0], q[1], q[2], q[3]})};
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

const char* npcNozzles(unsigned i, const ch::Pack& pack, uintptr_t gob, Position (&at)[2], Position (&axis)[2],
                       const ch::hc::TRS* committedFit = nullptr) {
    using ch::hc::TRS;
    auto pair = [&](const TRS& l, const TRS& r) {
        const auto v = [](const ch::hc::V& p) { return jetgren236::V{p.x, p.y, p.z}; };
        const auto direction = [&](const TRS& t) { return ch::hc::rotate(t.q, {0, 0, -1}); };
        const auto ld = direction(l), rd = direction(r);
        if (!jetgren236::nozzle_pair(v(l.p), v(r.p), v(ld), v(rd))) return false;
        auto atf = [](const ch::hc::V& p) { return Position{float(p.x), float(p.y), float(p.z)}; };
        at[0] = atf(l.p);
        at[1] = atf(r.p);
        axis[0] = atf(ld);
        axis[1] = atf(rd);
        return true;
    };
    TRS live[2]{};
    if (!pack.packSkinned || !gob) return nullptr;
    const bool livePair = partPose(gob, "cj_nozzle_l", live[0]) && partPose(gob, "cj_nozzle_r", live[1]);
    if (!committedFit) {
        if (!livePair) return nullptr;
        if (pair(live[0], live[1])) return "parts";
    }

    // The two shipped pack families have bare static Part nodes with no position controller. Preserve their exact
    // serialized nozzle offsets on the fitted body hook when the live runtime Parts read as coincident.
    const auto& record = pack.registry.rec[0];
    const bool calo = !_stricmp(record.model, "cj_calo_idle") || !_stricmp(record.model, "cj_calo_thrust");
    const bool bendak = !_stricmp(record.model, "hp151_bd_idle") || !_stricmp(record.model, "hp151_bd_thrust");
    TRS socket{};
    if ((!calo && !bendak) || !partPose(pack.body, record.hook, socket)) return nullptr;
    const auto root = ch::hc::compose(socket, committedFit ? *committedFit : ch::hunterPack(i, pack));
    const double x = calo ? .143 : .130, y = calo ? -.128 : -.015, z = calo ? -.197 : -.211;
    const auto left = ch::hc::compose(root, {{-x, y, z}, {}});
    const auto right = ch::hc::compose(root, {{x, y, z}, {}});
    const auto closeEnough = [](const TRS& a, const TRS& b) {
        const auto dx = a.p.x - b.p.x, dy = a.p.y - b.p.y, dz = a.p.z - b.p.z;
        return dx * dx + dy * dy + dz * dz <= .05 * .05;
    };
    const auto aligned = [](const TRS& a, const TRS& b) {
        const auto aa = ch::hc::rotate(a.q, {0, 0, -1});
        const auto bb = ch::hc::rotate(b.q, {0, 0, -1});
        return aa.x * bb.x + aa.y * bb.y + aa.z * bb.z >= .98;
    };
    if (committedFit && livePair && closeEnough(live[0], left) && closeEnough(live[1], right) &&
        aligned(live[0], left) && aligned(live[1], right) && pair(live[0], live[1]))
        return "committed_parts";
    return pair(left, right) ? (committedFit ? "committed_fit" : "fitted_model") : nullptr;
}
