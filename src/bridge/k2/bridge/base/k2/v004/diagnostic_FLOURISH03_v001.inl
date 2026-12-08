// Included after find_part/part_model; read-only except scalar motion evidence. Native samples run before cull's JA
// writer, including at weight zero.
static void flourish_bones_FLOURISH03(uintptr_t gob, const char* stage, bool confirm) {
    if (!flourish_direct.active || !gob) return;
    alignas(16) unsigned char fp_state[512];
    _fxsave(fp_state);
    __try {
        auto& lease = flourish_direct;
        if (kja_flourish::sample_run(lease, gob)) {
            const uintptr_t root = *reinterpret_cast<uintptr_t*>(gob + 0x98);
            const uintptr_t hand = root ? find_part(root, "rhand", 0) : 0;
            const uintptr_t wrist = root ? find_part(root, "Rhand_g", 0) : 0;
            const uintptr_t head = root ? find_part(root, "headhook", 0) : 0;
            const uintptr_t bodyroot = root ? find_part(root, "rootdummy", 0) : 0;
            if (hand && wrist && head && bodyroot) {
                const auto hm = part_model(hand);
                float hq[4];
                kja_pose::to_quat(hm, hq);
                float sample[7] = {float(hm.p.x), float(hm.p.y), float(hm.p.z), hq[0], hq[1], hq[2], hq[3]};
                if (confirm) kja_flourish::observe(lease.motion, lease.cursor, sample);
                const float* wq = reinterpret_cast<const float*>(wrist + 0x14);
                const float* rq = reinterpret_cast<const float*>(hand + 0x14);
                const float* nq = reinterpret_cast<const float*>(head + 0x14);
                const float* bq = reinterpret_cast<const float*>(bodyroot + 0x14);
                const float* gq = reinterpret_cast<const float*>(gob + 0xb0);
                const double yaw = 2 * std::atan2(gq[3], gq[0]);
                const double expected = 2 * std::atan2(root_q[3], root_q[0]);
                lease.diagnostic.sample(confirm, lease.motion.moving, flourish.phase, yaw, expected);
                const unsigned stage_id = confirm ? 1u : !strcmp(stage, "skin") ? 2u : 0u;
                if (lease.diagnostic.due(stage_id, double(kja::now()) / double(kja::frequency()), flourish.phase,
                                         lease.motion.moving))
                    log("flourish: bones stage=%s phase=%s cursor=%.4f native_w=%.3f flags=0x%X moving=%d delta=%.6f changes=%u "
                        "Rhand_g=(%.4f,%.4f,%.4f,%.4f) rhand=(%.4f,%.4f,%.4f,%.4f) headhook=(%.4f,%.4f,%.4f,%.4f) "
                        "hand_model=(%.4f,%.4f,%.4f) rootlocal=(%.4f,%.4f,%.4f,%.4f) ja_body=%.4f k2_facing=%.4f gob_yaw=%.4f expected=%.4f yaw_error=%.5f repairs=0",
                        stage, kja_flourish::phase_name(flourish.phase), double(lease.cursor),
                        double(lease.native_weight), lease.flags, int(lease.motion.moving), double(lease.motion.delta),
                        lease.motion.changes, double(wq[0]), double(wq[1]), double(wq[2]), double(wq[3]), double(rq[0]),
                        double(rq[1]), double(rq[2]), double(rq[3]), double(nq[0]), double(nq[1]), double(nq[2]),
                        double(nq[3]), hm.p.x, hm.p.y, hm.p.z, double(bq[0]), double(bq[1]), double(bq[2]),
                        double(bq[3]), double(flourish_ja_yaw), double(flourish_k2_yaw), yaw, expected,
                        std::remainder(yaw - expected, 2 * kja_pose::pi));
            } else if (confirm &&
                       lease.diagnostic.due(3, double(kja::now()) / double(kja::frequency()), flourish.phase, false))
                log("flourish: bone proof unavailable; missing native hand/head/root");
        } else if (confirm &&
                   lease.diagnostic.due(3, double(kja::now()) / double(kja::frequency()), flourish.phase, false))
            log("flourish: bone proof unavailable; body/run mismatch");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (flourish_direct.diagnostic.due(3, double(kja::now()) / double(kja::frequency()), flourish.phase, false))
            log("flourish: bone diagnostic fault; no confirmation");
    }
    _fxrstor(fp_state);
}
