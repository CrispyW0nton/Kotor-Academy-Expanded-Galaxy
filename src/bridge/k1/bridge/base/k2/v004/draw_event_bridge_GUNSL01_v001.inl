// Included after all active bridge globals, not a native animation owner.
#include "../../protocol/kja_draw_win_GUNSL01_v001.h"
kja_gunslinger::DrawChannel gunsl01_channel;
kja_gunslinger::DrawConsumer gunsl01_consumer;
kja_gunslinger::Identity gunsl01_identity{};
kja_gunslinger::DrawEvent gunsl01_event{};
uint32_t gunsl01_frame = 0;
void gunsl01_clear() {
    gunsl01_consumer.clear();
    gunsl01_identity = {};
    gunsl01_event = {};
    gunsl01_frame = 0;
}
void gunsl01_close() {
    gunsl01_clear();
    gunsl01_channel.close();
}
void gunsl01_sample(bool stun_held) {
    using namespace kja_gunslinger;
    gunsl01_event = {};
    gunsl01_frame = 0;
    if (GetCurrentThreadId() != game_thread || !native_enabled || !input02_active || !control.active || host.paused ||
        host.gui || !host.foreground || control.script_hold || control.resume_wait || kja_script_blocked(&output) ||
        stun_held || !kja_valid_loadout(&polled_equipment) || polled_equipment.right.object_id == KJA_ITEM_NONE) {
        gunsl01_clear();
        return;
    }
    const auto& s = combat_stream.state;
    const auto freq = kja::frequency();
    kja_cb_ja peer{};
    DrawEvent e{};
    kja_input_state acknowledged{};
    if (!freq || !combat_stream.mapping.data || !kja_cb::read(combat_stream.mapping.data->ja, peer) ||
        !gunsl01_channel.open(false, GetTickCount64()) || !gunsl01_channel.read(e) ||
        !input02_channel.read(acknowledged)) {
        gunsl01_clear();
        return;
    }
    // Sample AFTER every shared-memory read; a producer can advance during a frame.
    const auto now = kja::now();
    if (!peer.producer_session || peer.producer_session != combat_stream.cursor.session ||
        !kja_cb::fresh(peer.qpc, now, freq) || !s.host_epoch || s.player_id != polled_equipment.player_id ||
        s.player_hp <= 0 || !(s.flags & KJA_CB_ENABLED) || !kja_cb::fresh(s.qpc, now, freq)) {
        gunsl01_clear();
        return;
    }
    const Identity owner{peer.producer_session,
                         s.host_epoch,
                         polled_equipment.player_id,
                         polled_equipment.revision,
                         polled_equipment.right.object_id,
                         polled_equipment.left.object_id == KJA_ITEM_NONE ? 0 : polled_equipment.left.object_id};
    if (!owner.valid()) {
        gunsl01_clear();
        return;
    }
    if (!(owner == gunsl01_identity)) {
        gunsl01_identity = owner;
        gunsl01_consumer.arm(owner, now);
        return;
    }
    // JA publishes the event only after this normal input acknowledgement. A new holster/pause/swap refuses it now, never
    // queues a draw for a later frame.
    const bool allowed = kja_input02::valid(acknowledged, now, freq, owner.actor, owner.revision) &&
                         acknowledged.drawn && acknowledged.signature == input01.signature &&
                         acknowledged.qpc >= e.accepted_qpc && !kja_force02::yielding() && !kja_throw::yielding() &&
                         !kja_item_runtime::animation.live() && flourish.phase == kja_flourish::idle;
    if (gunsl01_consumer.take(e, now, freq, allowed)) {
        gunsl01_event = e;
        gunsl01_frame = frame;
        log("GUNSL01 observed serial=%llu session=%u epoch=%u actor=%08x revision=%u right=%08x left=%08x reason=%u age_ms=%.3f frame=%u native_action=0",
            static_cast<unsigned long long>(e.serial), owner.producer, owner.epoch, owner.actor, owner.revision,
            owner.right, owner.left, e.reason, double(now - e.accepted_qpc) * 1000. / double(freq), frame);
    }
    // Motion/ready ownership is deliberately separate. No play/write native call.
}
