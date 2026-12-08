// Included in the existing bridge namespace after FPWEAP02. No native hook/API.
bool fpbodyanim01_scope() {
    using namespace kja_fpbodyanim;
    const auto* m = pose_stream.cache.map;
    if (!config.enabled || !bank.ready || !m || !m->name || !m->count) return false;
    if (!(polled_equipment.flags & KJA_EQUIP_VALID) || !fpweap02.axis[1].valid ||
        polled_equipment.right.object_id != fpweap02.axis_object[1])
        return false;
    const auto f = fpweap02.pres.shown.family;
    if (!kja_fpweap02::ranged(f)) return false;
    if (!config.scope_all)
        return !_stricmp(m->name, "pmbom") && fpgrip01_obj[1] == fpweap02.axis_object[1] &&
               ((f == kja_fpweap02::Family::pistol && !strcmp(fpgrip01_model[1], "w_blstrpstl_001")) ||
                (f == kja_fpweap02::Family::heavy && !strcmp(fpgrip01_model[1], "w_hvrptbltr_001")));
    // Body geometry/skin/tree admission is already proved by FPV03P / FPUNI01. Do not invent another model whitelist or
    // borrow a donor pose. Both live arm chains and the current native item axes must be available at the existing seam.
    if (!(fpweap02_arm_length(1) > .1 && fpweap02_arm_length(0) > .1)) return false;
    if (f == kja_fpweap02::Family::dual &&
        (!fpweap02.axis[0].valid || kja_fpweapon::normalized(polled_equipment.left.object_id) !=
                                        kja_fpweapon::normalized(fpweap02.axis_object[0])))
        return false;
    return bank.find(unsigned(f), kja_fpbodyanim::flourish) != nullptr;
}
void fpbodyanim01_configure(const wchar_t* ini) {
    using namespace kja_fpbodyanim;
    config = {};
    bank = {};
    motion.reset();
    owns_breath = owns_handling = owns_move = false;
    config.enabled = GetPrivateProfileIntW(L"kja", L"fp_bodyanim", 1, ini) != 0;
    config.idle_on = GetPrivateProfileIntW(L"kja", L"fp_bodyanim_idle", 1, ini) != 0;
    config.heat_on = GetPrivateProfileIntW(L"kja", L"fp_bodyanim_overheat", 1, ini) != 0;
    config.move_on = GetPrivateProfileIntW(L"kja", L"fp_bodyanim_move", 1, ini) != 0;
    wchar_t scope[32]{};
    GetPrivateProfileStringW(L"kja", L"fp_bodyanim_scope", L"all", scope, 32, ini);
    config.scope_all = !_wcsicmp(scope, L"all");
    const bool scope_ok = config.scope_all || !_wcsicmp(scope, L"pmbom");
    if (!scope_ok) config.enabled = false;
    const char* reason = !scope_ok ? "invalid_scope" : config.enabled ? "missing_or_different_pack" : "disabled";
    if (config.enabled) {
        wchar_t file[MAX_PATH]{};
        path(file, L"kjafpba02.bin");
        HANDLE h =
            CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            const DWORD size = GetFileSize(h, nullptr);
            if (size > 0 && size <= 2 * 1024 * 1024) {
                std::vector<uint8_t> data(size);
                DWORD got = 0;
                if (ReadFile(h, data.data(), size, &got, nullptr) && got == size &&
                    kja_sbr2_resources::sha256_hex(data.data(), data.size()) == pack_sha256)
                    reason = bank.parse(data) ? "native_readback_pack" : "invalid_pack";
            }
            CloseHandle(h);
        }
    }
    log("FPBODYANIM2 config v001 enabled=%d idle=%d overheat=%d move=%d scope=%s bank=%d clips=%u transport=ArmOverride native_gob_run=0 reason=%s source_only=1",
        int(config.enabled), int(config.idle_on), int(config.heat_on), int(config.move_on),
        config.scope_all ? "all" : "pmbom", int(bank.ready), unsigned(bank.clips.size()), reason);
}
void fpbodyanim01_frame(const kja_fpweap02::Input& in, const kja_ja_block& j) {
    using namespace kja_fpbodyanim;
    Input i{};
    i.now = in.now;
    i.frame = in.frame;
    i.family = unsigned(fpweap02.pres.shown.family);
    const auto* m = pose_stream.cache.map;
    uint64_t sig = 1469598103934665603ull;
    if (m && m->name)
        for (const char* p = m->name; *p; ++p) {
            char c = *p;
            if (c >= 'A' && c <= 'Z') c += 32;
            sig = (sig ^ uint8_t(c)) * 1099511628211ull;
        }
    i.owner = {combat_stream.cursor.session,
               module_rt.epoch,
               polled_equipment.player_id,
               polled_equipment.revision,
               polled_equipment.right.object_id,
               kja_fpweapon::normalized(polled_equipment.left.object_id),
               vfx01.area,
               m ? sig : 0};
    i.request = fp10_flourish_request;
    i.shot = fpweap02.shots;
    i.valid = in.gate && fpbodyanim01_scope() && fpweap02.pres.state() == kja_fpweap02::State::ready;
    i.drawn = in.drawn;
    i.paused = host.paused;
    i.stationary = in.stationary;
    i.busy = host.gui || control.script_hold || control.resume_wait || kja_force02::yielding() ||
             kja_item_runtime::animation.live() || control.lease_now();
    const auto now = kja::now(), freq = kja::frequency();
    kja_cb_ja peer{};
    const auto& state = combat_stream.state;
    const bool peer_ok = combat_stream.mapping.data && kja_cb::read(combat_stream.mapping.data->ja, peer) &&
                         peer.producer_session == combat_stream.cursor.session && kja_cb::fresh(peer.qpc, now, freq);
    const bool state_ok = state.host_epoch && state.player_id == polled_equipment.player_id && state.player_hp > 0 &&
                          state.area_id == vfx01.area && (state.flags & KJA_CB_ENABLED) &&
                          kja_cb::fresh(state.qpc, now, freq);
    const kja_heat_identity::Owner heat{state.host_epoch,
                                        polled_equipment.player_id,
                                        polled_equipment.revision,
                                        polled_equipment.right.object_id,
                                        0,
                                        polled_equipment.right.weapon_class,
                                        combat_stream.cursor.session};
    if (!i.busy && peer_ok && state_ok && kja_heat_native::rt.have_status) {
        i.heat_verified = kja_heat_identity::matches(kja_heat_native::rt.status, heat, now, freq);
        i.hot = i.heat_verified && kja_heat_identity::overheated(kja_heat_native::rt.status);
    }
    const bool fresh = freq > 0 && j.qpc && j.qpc <= now && now - j.qpc <= freq * 150 / 1000 &&
                       j.ack_command_seq == output.command_seq;
    const unsigned forbidden = KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING | KJA_JA_IN_AIR | KJA_JA_FORCE_JUMP |
                               KJA_JA_WALL_MOVE | KJA_JA_ACROBATIC;
    i.movement_verified = fresh && peer_ok && state_ok && host.player_valid && host.native_qualified &&
                          host.foreground &&
                          (j.flags & (KJA_JA_RUNNING | KJA_JA_ON_GROUND)) == (KJA_JA_RUNNING | KJA_JA_ON_GROUND) &&
                          !(j.flags & forbidden);
    i.grounded = in.on_ground && i.movement_verified;
    i.speed = std::sqrt(in.velocity.x * in.velocity.x + in.velocity.y * in.velocity.y);
    if (!std::isfinite(i.speed)) i.movement_verified = false;
    bool keys = output.mouse_buttons != 0;
    for (auto k : output.keys_down) keys = keys || k != 0;
    i.quiet = i.movement_verified && i.stationary && !keys && std::fabs(fpweap02.motion.yaw_rate) < .02 &&
              std::fabs(fpweap02.off.eye_pitch) < .05 * kja_fpweap02::deg;
    const auto before = motion.current();
    const auto out = motion.step(i, config, bank);
    if (out.started && out.clip)
        log("FPBODYANIM2 selected family=%s clip=%s action=%u variant=%u body=%s owner=%08x revision=%u transport=ArmOverride",
            kja_fpweap02::family_name(fpweap02.pres.shown.family), out.clip->name, out.action, out.clip->variant,
            m ? m->name : "-", i.owner.actor, i.owner.revision);
    if (before.active && !out.active) log("FPBODYANIM2 release result=ready frame=%u rest=unchanged", in.frame);
}
void fpbodyanim01_apply(kja_pose::ArmOverride& world) {
    if (!fpbodyanim01_scope() || !fpweap02_live() || fpweap02.frame != frame) return;
    const auto& out = kja_fpbodyanim::motion.current();
    if (!out.active ||
        !kja_fpbodyanim::apply(world, fpweap02.aim_view.left, fpweap02.aim_view.fwd, fpweap02.aim_view.up, out.delta))
        return;
    static uint64_t last_serial = 0;
    static uint32_t last_actor = 0, last_revision = 0, last_epoch = 0;
    if (!out.clip) return;
    if (out.serial != last_serial || last_actor != polled_equipment.player_id ||
        last_revision != polled_equipment.revision || last_epoch != module_rt.epoch) {
        last_serial = out.serial;
        last_actor = polled_equipment.player_id;
        last_revision = polled_equipment.revision;
        last_epoch = module_rt.epoch;
        if (out.action == kja_fpbodyanim::flourish)
            log("FPHUMAN flourish wanted=%s result=submitted actual=%s owner=FPBODYANIM2 transport=ArmOverride native_gob_run=0",
                out.clip->name, out.clip->name);
        else
            log("FPHUMAN body_action wanted=%s result=submitted actual=%s owner=FPBODYANIM2 transport=ArmOverride native_gob_run=0",
                out.clip->name, out.clip->name);
    }
}
