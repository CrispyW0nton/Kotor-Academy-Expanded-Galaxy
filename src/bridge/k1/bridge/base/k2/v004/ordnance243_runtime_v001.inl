void grenade01_end_aim() {
    kja_target02::grenade_aim = false;
    kja_target02::grenade_key = {};
    kja_target02::grenade_qpc = 0;
    if (!grenade01_aiming) return;
    grenade01_aiming = false;
    ++grenade01_revision;
    grenade01_publish_aim(false,0);
}

namespace ordnance_host {
Context live() {
    __try {
        const uint32_t actor = polled_equipment.player_id;
        const auto srv = kja_item_native::server();
        const auto body = srv && actor && actor != KJA_ITEM_NONE ? kja_item_native::resolve(srv,actor) : 0;
        const auto inv = body ? kja_item_native::field<uintptr_t>(body,0x1150) : 0;
        const auto& state = combat_stream.state;
        if (!inv || !state.host_epoch || state.player_id != actor ||
            kja_item_native::field<uint32_t>(body,0x90) != state.area_id ||
            kja_cb_native::hp(body) <= 0) return {};
        return {body,actor,state.area_id,state.host_epoch,polled_equipment.revision,
                worn(inv,0x100),worn(inv,0x80),worn(inv,0x400),worn(inv,0x2),
                worn(inv,0x10),worn(inv,0x20)};
    } __except (EXCEPTION_EXECUTE_HANDLER) { return {}; }
}

void cancelFlameInput() {
    flameInput.cancel();
    if (!++flameContext) ++flameContext;
}

bool paidFlameRemoval(const Context& before,const Context& after) {
    if (!before.left || after.left) return false;
    auto expected = before;
    expected.left = 0;
    return expected==after && bhgear02_host::ordnance243_paid_flame_removal(
        before.actor,before.area,before.epoch,before.left);
}

void interrupt() {
    hookItem=0; stunHeld=false;
    cancelFlameInput();
    if (keyboard.picker()) log("FOUNDRYGEAR257 chooser cancel reason=context actor=%08x",context.actor);
    keyboard.interrupt();
    pickerWidth = pickerHeight = 0;
    fire = {};
    armed = highlight = 0;
    cursorActive = false;
    wheelRemainder = 0;
    grenade01_end_aim();
}

void contextAt(bool gate, uint64_t now) {
    const auto current = gate ? live() : Context{};
    const bool open = current.body != 0;
    // A proven terminal debit can delete the projector during its paid spray.
    const auto phase=keyboard.gesture.phase;
    const bool ballisticPending=fire.spell || phase==input::Phase::pressed ||
        phase==input::Phase::aiming || phase==input::Phase::selector;
    const bool paidRemoval = admitted && open && !ballisticPending &&
        (flameInput.item || customFlameKey) && paidFlameRemoval(context,current);
    const bool changed = open && !(context == current) && !paidRemoval;
    if (paidRemoval) { context = current; grenade01_scan_at = 0; }
    if (admitted && (!open || changed))
        bhgear02_host::ordnance243_cancel(context.actor,context.area,context.epoch);
    if (changed) {
        if (context.actor != current.actor || context.area != current.area ||
            context.epoch != current.epoch || context.body != current.body) {
            // A new JKA session or area keeps the chosen kind; validSelection drops it when it is not owned.
            if (context.actor != current.actor) grenade01_selected = 0;
            grenade01_nrows = 0;
            grenade01_note[0] = 0;
            grenade01_toast_until = 0;
        }
        context = current;
        grenade01_scan_at = 0;
    }
    if (admitted != open || changed) {
        interrupt();
        admittedAt = now;
    }
    admitted = open;
}

bool sight(ordnance243::Aim& at, kja_vec3* camera = nullptr, kja_vec3* feet = nullptr) {
    kja_ja_block view{};
    if (!shared || !kja::header(*shared) || !kja::read(shared->ja,view) ||
        !kja_grenade::fresh(view.qpc,kja::now(),kja::frequency(),150) ||
        !(view.flags & KJA_JA_RUNNING) || (view.flags & (KJA_JA_DEAD|KJA_JA_FOLLOWING|KJA_JA_PAUSED))) return false;
    at = {view.view_yaw_k2 * 57.295779513f,view.view_pitch_deg};
    if (!at.valid()) return false;
    if (camera) *camera = view.cam_pos_k2;
    if (feet) *feet = view.feet_k2;
    return true;
}

int rowAtCursor() {
    int w = 0,h = 0;
    w = pickerWidth; h = pickerHeight;
    if (!w || !h) return -1;
    const auto layout = input::PickerLayout::make(w,h,grenade01_nrows,grenade01_index(highlight));
    return layout.hit(cursorX * w,cursorY * h);
}

void button(bool down) {
    if (!pointer.sample(down,keyboard.picker())) return;
    const int row = rowAtCursor();
    if (row >= 0) highlight = grenade01_rows[row].spell;
}

void mouseTotals(uint32_t x, uint32_t y) {
    const int32_t mx = int32_t(x - mouseX), my = int32_t(y - mouseY);
    mouseX = x;
    mouseY = y;
    if (!keyboard.picker() || !cursorActive) return;
    int w = 0,h = 0;
    w = pickerWidth; h = pickerHeight;
    if (!w || !h) return;
    cursorX = std::clamp(cursorX + float(mx) / w,0.f,1.f);
    cursorY = std::clamp(cursorY + float(my) / h,0.f,1.f);
}

void moveHighlight(int step) {
    if (!step || !grenade01_nrows) return;
    const int selected = std::max(0,grenade01_index(highlight));
    const int next = (selected + step % grenade01_nrows + grenade01_nrows) % grenade01_nrows;
    highlight = grenade01_rows[next].spell;
}

static bool chargedThrow361=false;
void handle(input::Edge e) {
    if (e.armed) {
        log("JETGEAR361 G owner=ordnance modifier=%s actor=%08x",keyboard.alt?"Alt":"none",context.actor);
        grenade01_scan();
        chargedThrow361=(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0;
        armed = grenade01_selected;
        // The projector has a dedicated hold. A tap uses the last ballistic/tool row.
        if (armed==input::flame) {
            armed=0;
            for (int i=0;i<grenade01_nrows;++i) if (grenade01_rows[i].spell!=input::flame) {
                armed=grenade01_rows[i].spell; break;
            }
        }
    }
    switch (e.event) {
    case input::Event::show_aim: {
        const int row=grenade01_index(input::flame);
        // The hold sprays only when the flame projector or the stun beam is the selected row (rockets aim on hold).
        const bool flameSel=grenade01_selected==input::flame && row>=0;
        const bool stunSel=grenade01_selected==input::stun && bhgear02_host::stun361(context.body);
        if (!chargedThrow361 && (flameSel || stunSel)) {
            keyboard.gesture.beginFlame();
            if (stunSel) { stunHeld=true; stunAt=e.when; }
            else if (grenade01_rows[row].count)
                flameInput.press(grenade01_rows[row].item,DWORD(e.when));
            else grenade01_toast("Reloading",1600);
            armed=0;
        }
        return;
    }
    case input::Event::open_selector:
        stunHeld=false;
        cancelFlameInput();
        grenade01_end_aim();
        fire = {};
        grenade01_scan();
        highlight = grenade01_selected;
        pickerDrawn = false;
        pickerWidth = pickerHeight = 0;
        log("FOUNDRYGEAR257 chooser open actor=%08x rows=%d selected=%u",context.actor,grenade01_nrows,unsigned(highlight));
        pointer.open((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
        rightPointer.open((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
        cursorX = .5f;
        cursorY = .5f;
        cursorActive = false;
        wheelRemainder = 0;
        return;
    case input::Event::keep_selection:
        grenade01_scan();
        log("FOUNDRYGEAR257 chooser commit actor=%08x row=%u visible_pass=%d",context.actor,unsigned(highlight),int(pickerDrawn));
        if (pickerDrawn && grenade01_index(highlight) >= 0 && grenade01_selected != highlight) {
            grenade01_selected = highlight;
            ++grenade01_cycles;
            grenade01_toast("",1500);
            log("ORDNANCE243 equip actor=%08x area=%08x id=%u name=%s",
                context.actor,context.area,unsigned(highlight),grenade01_name(highlight));
        }
        highlight = armed = 0;
        cursorActive = false;
        return;
    case input::Event::release_flame:
        stunHeld=false;
        flameInput.release();
        armed = 0;
        return;
    case input::Event::quick_fire:
    case input::Event::aimed_fire:
        // A complete held gesture can arrive between presentation ticks.
        if (!chargedThrow361 && e.event==input::Event::aimed_fire &&
            ((grenade01_selected==input::flame && grenade01_index(input::flame)>=0) ||
             (grenade01_selected==input::stun && bhgear02_host::stun361(context.body)))) { armed=0; return; }
        if (!armed && hint[0]) grenade01_toast(hint,1600);
        if (!fire.spell && armed) {
            fire = {armed,e.event == input::Event::aimed_fire,e.when,e.held,{},false};
            fire.aimValid = sight(fire.aim);
        }
        armed = 0;
        return;
    case input::Event::cancel:
        log("FOUNDRYGEAR257 ordnance cancel actor=%08x row=%u",context.actor,unsigned(grenade01_selected));
        interrupt();
        return;
    default:
        return;
    }
}

bool down(int vk) { return vk && (GetAsyncKeyState(vk) & 0x8000) != 0; }
int ordnanceVk() {
    const auto dik = unsigned(grenade01_cfg.dik);
    return int(MapVirtualKeyW((dik & 0x7f) | ((dik & 0x80) ? 0xe000u : 0u), MAPVK_VSC_TO_VK_EX));
}

void seed(const kja::KeyEvent* events, uint32_t count) {
    if (seeded) return;
    // Reconstruct the pre-buffer state. Async state alone is the end of this
    // poll, and would erase a complete press/release pair in the buffer.
    const auto pre = [&](unsigned dik, int vk) {
        for (uint32_t i = 0; i < count; ++i)
            if (events[i].offset == dik) return (events[i].data & 0x80u) == 0;
        return down(vk);
    };
    keyboard.g = pre(unsigned(grenade01_cfg.dik),ordnanceVk());
    keyboard.alt = pre(input::leftAlt,VK_LMENU);
    keyboard.ctrlLeft = pre(input::leftCtrl,VK_LCONTROL);
    keyboard.ctrlRight = pre(input::rightCtrl,VK_RCONTROL);
    seeded = true;
}
}

bool ordnance243_gate(const kja_script::Sample& s,bool keys) {
    auto g = qs01_gate(s);
    g.keys = keys;
    g.pause_keys = false;
    g.foreground = g.foreground && foreground();
    g.player_valid = g.player_valid && s.player_id == polled_equipment.player_id;
    return control.active && output.player_owner == KJA_OWNER_JA &&
        kja_item_runtime::active && kja_item_runtime::peer && !kja_script_blocked(&output) &&
        !host.gui && !devcon_capture() && !host.paused && !mdcam13s1_photo_capture() &&
        !bhgear02_host::playerOrdnanceBlocked() && kja_qs01::gate(g) == kja_qs01::Block::none;
}

bool grenade01_gate(const kja_script::Sample& s) { return ordnance243_gate(s,grenade01_cfg.on); }

namespace ordnance_host {
void windowBlur() {
    contextAt(false,GetTickCount64());
    keyboard = {};
    windowEdges = {};
    seeded = false;
    missingAltSince = missingSince = 0;
}

bool windowMessage(UINT message, WPARAM key, LPARAM bits) {
    if (!grenade01_cfg.on) return false;
    const unsigned scan = (uint32_t(bits) >> 16) & 0xffu;
    const unsigned code = scan | ((uint32_t(bits) & (1u << 24)) ? 0x80u : 0u);
    const unsigned gCode = unsigned(grenade01_cfg.dik);
    const bool system = message == WM_SYSKEYDOWN || message == WM_SYSKEYUP;
    if ((message == WM_CHAR || message == WM_SYSCHAR) && code == gCode && windowEdges.chord)
        return true;
    if (message == WM_SYSCOMMAND && (key & 0xfff0u) == SC_KEYMENU &&
        foreground() && (windowEdges.altHeld ||
        (windowEdges.chord && GetTickCount64() - windowEdges.alt.time <= 250))) return true;
    const bool press = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
    if (!press && message != WM_KEYUP && message != WM_SYSKEYUP) return false;
    auto* mirrored = windowEdges.forCode(code,gCode);
    if (!mirrored) return false;
    const auto now = GetTickCount64();
    const auto when = input::edgeTime(uint32_t(GetMessageTime()),now);
    const bool gate = grenade01_gate(kja_script::read());
    contextAt(gate,now);
    if (code == gCode && press && !(uint32_t(bits) & (1u << 30)))
        windowEdges.chord = admitted && (windowEdges.altHeld || keyboard.alt || down(VK_LMENU));
    if (code == gCode) windowEdges.gHeld = press;
    if (code == input::leftAlt && press) windowEdges.altHeld = admitted;
    const bool altWasHeld = windowEdges.altHeld;
    if (code == input::leftAlt && !press) windowEdges.altHeld = false;
    const bool capture = admitted && (code == input::leftAlt || code == gCode ||
        (code == input::escape && keyboard.owned));
    if (!capture && !(mirrored->consumed && !press)) return false;

    if (!seeded) {
        // The current window message is already reflected in asynchronous state.
        seed(nullptr,0);
        if (code == gCode) keyboard.g = !press;
        if (code == input::leftAlt) keyboard.alt = !press;
    }
    if (admitted && code == gCode && press && !keyboard.alt &&
        (windowEdges.altHeld || down(VK_LMENU)))
        handle(keyboard.key(input::leftAlt,true,gCode,true,false,false,when,grenade01_cfg.hold_ms));
    if (admitted && code == input::leftAlt && press && !keyboard.g && windowEdges.gHeld) {
        handle(keyboard.tick(true,when,grenade01_cfg.hold_ms));
        handle(keyboard.key(gCode,true,gCode,true,false,false,when,grenade01_cfg.hold_ms));
    }
    if (!keyboard.g) handle(keyboard.tick(admitted,when,grenade01_cfg.hold_ms));
    if (code == gCode && press) {
        keyboard.ctrlLeft = down(VK_LCONTROL);
        keyboard.ctrlRight = down(VK_RCONTROL);
    }
    const bool steering = admitted && flightSteering && flightSteering(context.actor,context.area,context.epoch);
    const auto result = keyboard.key(code,press,gCode,admitted,grenade01_cfg.ctrl_stealth,steering,when,grenade01_cfg.hold_ms);
    handle(result);
    if (keyboard.picker()) windowEdges.chord = true;
    const bool consumed = result.eat || (code == gCode && windowEdges.chord) ||
        (code == input::leftAlt && system && (admitted || altWasHeld));
    mirrored->time = when;
    // An Alt up can still be needed by a native DirectInput subscriber.
    mirrored->consumed = code != input::leftAlt ? consumed : press && keyboard.picker();
    if (code == gCode && press && result.eat) ++grenade01_swallowed;
    return consumed;
}
}

uint32_t grenade01_wheel_total(uint32_t raw) {
    using namespace ordnance_host;
    if (!grenade01_wheel_init) {
        grenade01_wheel_init = true;
        wheelLast = raw;
    }
    const int32_t delta = int32_t(raw - wheelLast);
    wheelLast = raw;
    if (keyboard.picker() && delta > -15360 && delta < 15360) {
        grenade01_wheel_consumed += uint32_t(delta);
        wheelRemainder += delta;
        const int steps = wheelRemainder / WHEEL_DELTA;
        moveHighlight(-steps);
        wheelRemainder -= steps * WHEEL_DELTA;
    } else {
        wheelRemainder = 0;
    }
    return raw - grenade01_wheel_consumed;
}

void grenade01_picker_input(uint32_t x, uint32_t y, uint32_t total) {
    using namespace ordnance_host;
    if (keyboard.picker() && !cursorActive) {
        mouseX = x;
        mouseY = y;
        cursorActive = true;
    }
    mouseTotals(x,y);
    grenade01_wheel_total(total);
    button(down(VK_LBUTTON));
    rightPointer.sample(down(VK_RBUTTON),keyboard.picker());
}

void grenade01_keyboard(kja::KeyEvent** pack, uint32_t* count, const kja_script::Sample& scene) {
    using namespace ordnance_host;
    if (!grenade01_cfg.on || !pack || !*pack || !count || *count > 256) return;
    auto* events = *pack;
    const auto now = GetTickCount64();
    seed(events,*count);
    contextAt(grenade01_gate(scene),now);
    if (!keyboard.g) handle(keyboard.tick(admitted,now,grenade01_cfg.hold_ms));
    const bool steering = admitted && flightSteering &&
        flightSteering(context.actor,context.area,context.epoch);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < *count; ++i) {
        const auto e = events[i];
        const bool press = (e.data & 0x80u) != 0;
        const auto when = input::edgeTime(e.timestamp,now);
        const auto* mirrored = windowEdges.forCode(e.offset,unsigned(grenade01_cfg.dik));
        if (input::WindowEdges::alreadySampled(mirrored,when)) {
            if (!mirrored->consumed || (e.offset == input::leftAlt && !press)) events[kept++] = e;
            continue;
        }
        const auto result = keyboard.key(e.offset,press,unsigned(grenade01_cfg.dik),
            admitted && when >= admittedAt,grenade01_cfg.ctrl_stealth,steering,when,grenade01_cfg.hold_ms);
        handle(result);
        if (e.offset == unsigned(grenade01_cfg.dik) && press) {
            if (result.eat) ++grenade01_swallowed;
            else if (admitted && !keyboard.alt && (keyboard.ctrlLeft || keyboard.ctrlRight)) ++grenade01_stealth_pass;
        }
        const bool staleG = admitted && when < admittedAt && e.offset == unsigned(grenade01_cfg.dik);
        if (!result.eat && !staleG) events[kept++] = e;
    }
    *count = kept;
}

float grenade01_strength(uint64_t held, bool aimed, bool charged) {
    if (charged) {
        if (!aimed) return kja_g13n::cfg.min_strength;
        return kja_grenade13n::strength(unsigned(std::min<uint64_t>(held,kja_g13n::cfg.charge_ms)),
            kja_g13n::cfg.charge_ms,kja_g13n::cfg.min_strength);
    }
    if (!aimed || held <= grenade01_cfg.hold_ms) return grenade01_cfg.tap_power;
    const float ramp = std::min(1.f,float(held - grenade01_cfg.hold_ms) / grenade01_cfg.ramp_ms);
    return grenade01_cfg.tap_power + (1.f - grenade01_cfg.tap_power) * ramp;
}

void grenade01_fire_unsafe(const ordnance_host::Fire& fired) {
    using namespace ordnance_host;
    grenade01_scan();
    const int slot = grenade01_index(fired.spell);
    if (slot < 0 || (grenade01_selected != fired.spell && grenade01_selected!=input::flame)) {
        grenade01_toast("Selected item unavailable",1600);
        return;
    }
    const auto row = grenade01_rows[slot];
    if (row.spell==input::hook) {
        hookItem=row.item;
        if (!++hookSerial) ++hookSerial;
        return;
    }
    if (input::hostedRocket(row.spell) && row.property==1) { grenade01_toast("Reloading",1600); return; }
    if (row.spell == input::stun) { bhgear02_host::fireStun361(context.body); return; }
    if (row.spell == input::bolt57) { bhgear02_host::fireBolt57(context.body); return; }
    if (row.spell == input::flame) return; // Only a held edge can reach FLAMELIVE273.
    if (input::hostedRocket(row.spell)) {
        const bool offered = fired.aimValid && bhgear02_host::ordnance243_release(
            context.actor,context.area,context.epoch,row.item,row.spell==input::tracking,fired.aim,fired.when);
        if (offered) ++bh13m_fires;
        else ++grenade01_refused;
        grenade01_toast(offered ? "Wrist rocket" : "Wrist rocket unavailable",1600);
        return;
    }

    if (grenade01_launcher(row.spell)) {
        const auto now = kja::now();
        kja_bh13m::Release release{};
        release.launcher_row = true;
        release.target_cfg = true;
        release.aimed = fired.aimed;
        release.hud_active = kja_hud02::runtime.active;
        release.fresh_pick = kja_grenade::fresh(kja_target02::grenade_qpc,now,kja::frequency());
        release.tap_target_cfg = bh13m_cfg.tap_target;
        release.pick = kja_target02::grenade_key.id;
        release.selection = !fired.aimed ? kja_target02::force_target() : KJA_ITEM_NONE;
        uint32_t target = KJA_ITEM_NONE;
        const auto decision = kja_bh13m::g_release(release,target);
        if (decision == kja_bh13m::RefuseNoTarget || decision == kja_bh13m::RefuseTargetOff)
            bh13m_refuse(row.spell,decision,!fired.aimed);
        else
            grenade01_throw_unsafe(grenade01_cfg.tap_power,0,target,!fired.aimed,nullptr,fired.spell);
        return;
    }

    if (!fired.aimValid || !grenade01_map) {
        grenade01_toast("No fresh aim",1600);
        return;
    }
    const bool charged = grenade13n_charge_hand(fired.spell) && (fired.aimed || !kja_g13n::cfg.tap_quick);
    if (!fired.aimed && grenade13n_charge_hand(fired.spell) && !charged) ++grenade13n_quick;
    grenade13n_charged = charged;
    // Holding to sight changes power only. Fuse time starts at physical launch.
    grenade01_throw_unsafe(grenade01_strength(fired.held,fired.aimed,charged),0,KJA_ITEM_NONE,!fired.aimed,&fired.aim,fired.spell);
}

void grenade01_fire(const ordnance_host::Fire& shot) {
    __try { grenade01_fire_unsafe(shot); }
    __except (EXCEPTION_EXECUTE_HANDLER) { grenade01_toast("Item use unavailable",1600); }
}

void grenade01_frame(const kja_script::Sample& scene) {
    using namespace ordnance_host;
    if (GetCurrentThreadId() != game_thread) return;
    grenpad53_dik_now = grenade01_cfg.on ? grenade01_cfg.dik : 0; // The pad presses this key (LT + RB)
    const int grenpad53_take = int(InterlockedExchange(&grenpad53_step,0));
    if (!grenade01_cfg.on) {
        contextAt(customFlameKey && ordnance243_gate(scene,true),GetTickCount64());
        return;
    }
    const auto now = GetTickCount64();
    seed(nullptr,0);
    contextAt(grenade01_gate(scene),now);
    if (!admitted) return;
    if (now >= grenade01_scan_at) {
        grenade01_scan_at = now + 250;
        grenade01_scan();
        if (keyboard.picker()) highlight = input::validSelection(grenade01_rows,grenade01_nrows,highlight);
    }
    if (grenpad53_take && !keyboard.picker() && !keyboard.g) { // Previous / next ordnance row without the picker
        grenade01_scan();
        if (grenade01_nrows > 0) {
            const int cur = std::max(0,grenade01_index(grenade01_selected));
            const int next = ((cur + grenpad53_take) % grenade01_nrows + grenade01_nrows) % grenade01_nrows;
            grenade01_selected = grenade01_rows[next].spell;
            ++grenade01_cycles;
            grenade01_toast("",1500);
            log("GRENPAD53 select actor=%08x id=%u name=%s rows=%d",context.actor,unsigned(grenade01_selected),
                grenade01_name(grenade01_selected),grenade01_nrows);
        } else {
            grenade01_toast("no grenades",1500);
            log("GRENPAD53 select refused rows=0");
        }
    }

    if (!down(VK_LMENU) && keyboard.alt) {
        if (!missingAltSince) missingAltSince = now;
        if (now - missingAltSince > 250) {
            // Give DirectInput time to deliver the real release. If it was
            // lost, cancel the chord and clear stale modifier state.
            if (keyboard.picker()) handle({input::Event::cancel});
            keyboard.alt = keyboard.blockedAlt = false;
        }
    } else {
        missingAltSince = 0;
    }
    if (keyboard.g && !down(ordnanceVk())) {
        if (flameInput.stage==bhwire::FlameHeld) flameInput.cancel();
        if (!missingSince) missingSince = now;
        if (now - missingSince > 250) {
            interrupt();
            keyboard.g = keyboard.owned = false;
        }
    } else {
        missingSince = 0;
    }
    if (!missingSince) handle(keyboard.tick(admitted,now,grenade01_cfg.hold_ms));

    if (stunHeld && !missingSince && down(ordnanceVk()) && now>=stunAt && keyboard.gesture.phase==input::Phase::flame) {
        stunAt=now+2000;
        bhgear02_host::fireStun361(context.body);
    }
    if (hookItem && ((grenade01_selected!=input::hook && grenade01_selected!=input::flame) || grenade01_index(input::hook)<0 ||
        grenade01_rows[grenade01_index(input::hook)].item!=hookItem)) hookItem=0;
    if (fire.spell) {
        const auto shot = fire;
        fire = {};
        if (shot.when <= now && now - shot.when < input::releaseWindowMs && grenade01_gate(kja_script::read()))
            grenade01_fire(shot);
        grenade01_end_aim();
    }
    if (keyboard.aiming() && armed && grenade01_index(armed) >= 0 && (armed == grenade01_selected || grenade01_selected==input::flame)) {
        if (!grenade01_aiming) ++grenade01_revision;
        grenade01_aiming = true;
        const bool hand = kja_grenade::hand_grenade(armed);
        const bool retail = grenade01_launcher(armed);
        grenade13n_charged = hand && grenade13n_charge_hand(armed);
        kja_target02::grenade_aim = retail;
        grenade01_power = grenade01_strength(now - keyboard.gesture.pressed_at,true,grenade13n_charged);
        grenade01_cook = 0;
        if (hand) grenade01_publish_aim(true,0,armed);
    } else {
        grenade01_end_aim();
    }
}
