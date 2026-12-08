// Included in the bridge NPC runtime. The peer owns all tactical choices.
struct DroidAI53Receipt {
    uint32_t id = 0, generation = 0, epoch = 0, target = 0, hpDrop = 0;
    unsigned sample = 0, role = 0;
    uint64_t cueAt = 0, roleLog = 0, pickLog[16]{};
};
DroidAI53Receipt droidai53_receipts[KJA_NPC_SLOTS]{};
bool droidai53_on = true;

bool droidai53_sample(const SlotRt& r, const kja_npc_status& st) const {
    return droidai53_on && droidtac53_word(r) && kja_droidlive::tagged(st.force_requests) &&
           (st.force_requests & 0x00800000u) && (st.reserved[2] & 0xff00u) && live() && !in.gui && !in.paused &&
           !in.loading && in.focus && !in.scripted;
}

void droidai53_status(int i, const kja_npc_status& st, uint64_t now) {
    using namespace kja_droidai53;
    const auto& r = slot[i];
    auto& receipt = droidai53_receipts[i];
    if (!droidai53_sample(r, st)) {
        receipt.sample = receipt.role = 0;
        receipt.cueAt = 0;
        return;
    }
    if (receipt.id != st.object_id || receipt.generation != st.generation || receipt.epoch != st.owner_epoch) {
        receipt = {};
        receipt.id = st.object_id;
        receipt.generation = st.generation;
        receipt.epoch = st.owner_epoch;
    }
    const unsigned sample = (st.reserved[2] >> DecisionShift) & 255u;
    const unsigned action = sample >> 4, score = sample & 15u;
    const unsigned role = (st.flags >> RoleShift) & 3u;
    const unsigned target =
        kja_droidlive::target_seat(st.force_requests) & 15u; // DROIDCLOSE53 receipt bits are outside the seat.
    const bool ownsAttack = role == Suppressor || role == Closer;
    if (role != receipt.role && now >= receipt.roleLog && log) {
        log("DROIDAI53 token id=%08x role=%s target_seat=%u attack=%u", st.object_id, roles[role], target,
            unsigned(ownsAttack));
        receipt.roleLog = now + 300;
    }
    if (sample != receipt.sample && now >= receipt.pickLog[action] && log) {
        log("DROIDAI53 pick id=%08x act=%s score=%d role=%s target_seat=%u feet=%.2f,%.2f,%.2f", st.object_id,
            decisions[action], int(score), roles[role], target, double(st.feet.x), double(st.feet.y),
            double(st.feet.z));
        receipt.pickLog[action] = now + 700;
    }
    if (action != Cue || !ownsAttack || !target || !(st.force_requests & kja_droidlive::Visible) ||
        (st.flags & (KJA_NPC_S_HELD | KJA_NPC_S_KNOCKDOWN))) {
        receipt.cueAt = 0;
    } else if ((receipt.sample >> 4) != Cue && kja_cb::finite(st.feet)) {
        auto point = st.feet;
        point.z += .70f;
        const bool glint = kja_blaster13n_hook::prefire_glint != nullptr;
        if (glint) kja_blaster13n_hook::prefire_glint(point, st.object_id);
        const bool sound = kja_vfx_native::sound("k18_click", point);
        const bool effect = nm_effect(point, nm_cfg.cue_vfx);
        if (sound || effect || (droidanim53_on && glint)) {
            receipt.cueAt = now;
            droidclip53_tell_at[i] = now; // The body starts its planted-shot clip
            receipt.target = target;
            receipt.hpDrop = r.grant.hp_drop_sequence;
            if (log) {
                if (droidanim53_on)
                    log("DROIDAI53 cue kind=planted_shot id=%08x floor_ms=600 sound=%d effect=%d glint=%d",
                        st.object_id, int(sound), int(effect), int(glint));
                else
                    log("DROIDAI53 cue id=%08x kind=planted_shot floor_ms=600", st.object_id);
            }
        } else if (droidanim53_on && log)
            log("DROIDANIM53 cue_failed id=%08x", st.object_id);
    }
    receipt.sample = sample;
    receipt.role = role;
}

uint32_t droidai53_ack(int i) {
    using namespace kja_droidai53;
    auto& receipt = droidai53_receipts[i];
    const auto& r = slot[i];
    const auto& st = r.status;
    if (!r.active_echo || !kja_npc::fresh(st.qpc, now_qpc, freq) || !droidai53_sample(r, st) ||
        receipt.id != st.object_id || receipt.generation != st.generation || receipt.epoch != st.owner_epoch ||
        receipt.hpDrop != r.grant.hp_drop_sequence ||
        receipt.target != (kja_droidlive::target_seat(st.force_requests) & 15u) || (receipt.sample >> 4) != Cue ||
        r.droidlive53_tell.at) {
        receipt.cueAt = 0;
        return 0;
    }
    const auto now = ms();
    return receipt.cueAt && now >= receipt.cueAt + 600 && now < receipt.cueAt + (droidanim53_on ? 2850u : 1400u)
               ? CueReady
               : 0; // A committed shot can wait briefly for a fire seat.
}

bool droidai53_device_window(int i) {
    using namespace kja_droidai53;
    const auto& r = slot[i];
    const auto& received = droidai53_receipts[i];
    if (!droidai53_on || !droidtac53_word(r)) return true;
    if (received.id != r.grant.object_id || received.generation != r.grant.generation ||
        received.epoch != r.grant.owner_epoch)
        return !droidgear53_marked(i);
    if (!droidai53_sample(r, r.status) || !kja_npc::fresh(r.status.qpc, now_qpc, freq) ||
        !(r.status.force_requests & kja_droidlive::Visible))
        return false;
    const unsigned role = (r.status.flags >> RoleShift) & 3u;
    const auto action = (r.status.reserved[2] >> (DecisionShift + 4)) & 15u;
    return (role == Suppressor || role == Closer) && (r.droidlive53_tell.at || action == Aim || action == Burst);
}
