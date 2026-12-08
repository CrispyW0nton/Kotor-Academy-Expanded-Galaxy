// One bounded census per reporting window. Reuse the currently bound controlled actor. The fields match FPUNI and
// MESHCOLL; never map vertex buffers here.
bool fp327_body(char (&model)[33], char (&species)[64], int& appearance, unsigned& meshes, unsigned& vertices,
                unsigned& skin_vertices) {
    __try {
        kja_fpv03::Identity id{};
        if (!fpv03_identity(id) || !kja_appear::fixed_name(id.model + 8, model)) return false;
        uintptr_t desc = 0;
        uint16_t row = 0;
        if (kja_appear::get(id.creature, 0x224, desc) && desc && kja_appear::get(desc, 0x18, row)) {
            appearance = row;
            const auto& cat = kja_chargen5::recipes;
            if (const auto* recipe = cat.by_row(row)) {
                constexpr unsigned axis = kja_fpskin::cg::species;
                const auto choice = recipe->choice[axis];
                if (choice < cat.axes[axis].keys.size())
                    strncpy_s(species, cat.axes[axis].keys[choice].c_str(), _TRUNCATE);
            }
        }
        if (!strcmp(species, "unknown") && kja_fpsuper::body_class_w(model)) strcpy_s(species, "wookiee_model");
        const auto& c = pose_stream.cache;
        if (!c.map || c.map->count <= 0 || c.map->count > kja_pose::max_nodes || id.gob != c.gob || id.root != c.root ||
            id.model != c.model || !c.identity())
            return false;
        unsigned mesh_count = 0, vertex_count = 0, skin_count = 0;
        for (int i = 0; i < c.map->count; ++i) {
            const auto node = c.h[i].node;
            uint16_t flags = 0, n = 0;
            uint8_t rendered = 0;
            if (!kja_appear::get(node, 0, flags)) return false;
            if ((flags & 0x21) != 0x21) continue;
            if (!kja_appear::get(node, 0x189, rendered)) return false;
            if (!rendered) continue;
            if (!kja_appear::get(node, 0x180, n)) return false;
            ++mesh_count;
            vertex_count += n;
            if ((flags & 0x61) == 0x61) skin_count += n;
        }
        meshes = mesh_count;
        vertices = vertex_count;
        skin_vertices = skin_count;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Called on the game thread at the leading edge of KjaFrameBody, before release_camera.
void fp327_edge() {
    using namespace fp327;
    if (!active()) return;
    const auto now = fp327::clock();
    const auto& cache = pose_stream.cache;
    if (!edge(now, polled_equipment.player_id, polled_equipment.revision, cache.model, frame)) return;
    const unsigned frames = window.frames;
    const auto& s = window.stages;
    auto per_frame = [&](Stage stage) { return ms(s[stage].ticks) / frames; };
    const int view = window.fp_frames == frames ? 1 : window.fp_frames == 0 ? 0 : -1;
    char model[33]{}, species[64] = "unknown";
    unsigned meshes = 0, vertices = 0, skin_vertices = 0;
    int appearance = -1;
    const bool geometry = fp327_body(model, species, appearance, meshes, vertices, skin_vertices);
    const auto* body = kja_fpfix_bodies::find(model);
    const auto* race_body = kja_fpv06_native::find(model);
    const auto* arm = fpvm01_visibility.active() ? fpvm01_admitted_row : nullptr;
    log("FPPERF327 frame=%u actor=%08x area=%08x rev=%u view=%d mixed_owner=%d frames=%u fp_frames=%u mean_ms=%.3f max_ms=%.3f race=%s appearance=%d model=%s model_name_fnv=%08x",
        frame, polled_equipment.player_id, vfx01.area, polled_equipment.revision, view, int(window.mixed), frames,
        window.fp_frames, ms(now - start) / frames, ms(window.worst), species, appearance, model[0] ? model : "unknown",
        model[0] ? name_hash(model) : 0);
    log("FPPERF327 assets frame=%u catalog_mdl=%s catalog_mdx=%s private_arm_mdl=%s live_tree_stamp=%s census_valid=%d meshes=%u model_vertices=%u skin_mesh_vertices=%u body_passes=%u shadow_passes=%u private_draws=%u",
        frame,
        body        ? body->mdl_sha
        : race_body ? race_body->mdl_sha
                    : "unknown",
        body        ? body->mdx_sha
        : race_body ? race_body->mdx_sha
                    : "unknown",
        arm && arm->loaded[0].mdl_hash ? arm->loaded[0].mdl_hash : "none",
        geometry && cache.appear_stamp[0] ? cache.appear_stamp : "unknown", int(geometry), meshes, vertices,
        skin_vertices, window.world_draws, window.shadow_passes, window.private_draws);
    log("FPPERF327 cpu_ms_per_frame frame=%u vm_tick=%.3f prep=%.3f hide=%.3f weapon=%.3f bodyclip=%.3f finish=%.3f skin_mask=%.3f finger_solve=%.3f draw_mask=%.3f shadow_mask=%.3f vm_draw=%.3f hud=%.3f world_body=%.3f world_shadow=%.3f",
        frame, per_frame(frame_vm), per_frame(camera_prepare), per_frame(body_hide), per_frame(weapon_pose),
        per_frame(body_clip), per_frame(camera_finish), per_frame(pre_skin_mask), per_frame(fingers),
        per_frame(draw_mask), per_frame(shadow_mask), per_frame(private_draw), per_frame(hud), per_frame(body_native),
        per_frame(shadow_native));
    log("FPPERF327 calls frame=%u vm_tick=%u prep=%u hide=%u weapon=%u bodyclip=%u finish=%u skin_mask=%u finger_solve=%u draw_mask=%u shadow_mask=%u vm_draw=%u hud=%u world_body=%u world_shadow=%u",
        frame, s[frame_vm].calls, s[camera_prepare].calls, s[body_hide].calls, s[weapon_pose].calls, s[body_clip].calls,
        s[camera_finish].calls, s[pre_skin_mask].calls, s[fingers].calls, s[draw_mask].calls, s[shadow_mask].calls,
        s[private_draw].calls, s[hud].calls, s[body_native].calls, s[shadow_native].calls);
    unsigned draws = 0, array_vertices = 0, indices = 0;
    const bool gl = renderer_delta(draws, array_vertices, indices);
    log("FPPERF327 submissions frame=%u gl_counts_valid=%d exe_gl_draws=%u array_vertices=%u indexed_elements=%u",
        frame, int(gl), draws, array_vertices, indices);
    log("FPPERF327 path frame=%u retarget_ms=%.3f/%u skin_select_ms=%.3f/%u resource_admit_ms=%.3f/%u bodyanim_cfg=%d bodyanim_active=%d super_lease=%d private_visible=%d",
        frame, per_frame(retarget_body), s[retarget_body].calls, per_frame(skin_select), s[skin_select].calls,
        per_frame(admit_resources), s[admit_resources].calls, int(kja_fpbodyanim::config.enabled),
        int(kja_fpbodyanim::motion.current().active), int(fpsuper01_lease.active), int(fpvm01_visibility.active()));
    log("FPPERF327 gpu_ms_per_sample frame=%u timestamp_available=%d body=%.3f/%u shadow=%.3f/%u vm=%.3f/%u dropped=%u",
        frame, int(fp327_gpu::gl.ready && !fp327_gpu::gl.retired), fp327_gpu::mean(fp327_gpu::body),
        fp327_gpu::rings[0].samples, fp327_gpu::mean(fp327_gpu::shadow), fp327_gpu::rings[1].samples,
        fp327_gpu::mean(fp327_gpu::vm), fp327_gpu::rings[2].samples,
        fp327_gpu::rings[0].dropped + fp327_gpu::rings[1].dropped + fp327_gpu::rings[2].dropped);
    log("FPWOOK365 frame=%u changed_actor=%u changed_gear=%u changed_pose_model=%u committed_entries=%u entries_ge30=%u peak_entry_frame=%u peak_entry_ms=%.3f worst_render_frame=%u worst_committed_fp=%u hud_subset_ms=%.3f/%u weapon_axes_ms=%.3f/%u rig_warm_ms=%.3f/%u",
        frame, window.changed & 1, (window.changed >> 1) & 1, (window.changed >> 2) & 1, window.entries,
        window.slow_entries, window.entry_frame, ms(window.entry_peak), window.worst_frame,
        unsigned(window.worst_first), per_frame(hud_subset), s[hud_subset].calls, per_frame(weapon_axes),
        s[weapon_axes].calls, ms(s[rig_warm].ticks), s[rig_warm].calls);
    fp327_gpu::next_window();
    window = {};
    start = now;
}
