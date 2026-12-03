// Traverse members. The adapter runs on the SP thread with the BHGear lease.
flamelive273::Channel flame;
DWORD flameItem=0, flamePose=0;
bool flamePressed=false, flameHeld=false;
bool hostFlamePressed=false, customFlameKey=false;
DWORD flameHost=0, seenFlameInput=0;
int flameWeapon=-1;

void observeFlameInput(const bhwire::Ledger& current) {
    const auto& input=current.flameInput;
    if (flameHost!=current.pid) seenFlameInput=0;
    hostFlamePressed=seenFlameInput!=input.serial &&
        input.freshPress(GetTickCount()) && input.item==current.flameItem;
    flameHost=current.pid;
    if (input.serial) seenFlameInput=input.serial;
    customFlameKey=current.flameFallback!=0;
}
int flameFx=0, flameModel=-1, flameBolt=-1, flameLoop=0;

bool validFlameSocket(const gentity_t& e) const {
    return e.inuse && e.handLBolt>=0 && e.playerModel>=0 &&
           static_cast<unsigned>(e.playerModel)<e.ghoul2.size();
}

void flameFeedback(gentity_t& e, bool on) {
    if (on) {
        if (!flameFx && validFlameSocket(e)) {
            flameModel=e.playerModel;
            flameBolt=e.handLBolt;
            flameFx=G_EffectIndex("boba/fthrw"); // the KOTOR view draws the stream itself (flame_spray355)
        }
        // The stock entity loop is shared with other powers. Leave their lease alone.
        if (e.s.loopSound!=flameLoop) flameLoop=0;
        if (!e.s.loopSound && !flameLoop) {
            flameLoop=G_SoundIndex("sound/kja/forcevfx05/v_bem_flamespray.wav");
            e.s.loopSound=flameLoop;
        }
    } else {
        if (flameFx && e.inuse) G_StopEffect(flameFx,flameModel,flameBolt,e.s.number);
        if (flameLoop && e.s.loopSound==flameLoop) e.s.loopSound=0;
        flameFx=flameLoop=0;
        flameModel=flameBolt=-1;
    }
}

void flameStopped(flamelive273::Stop why, bhwire::Exchange* offer=nullptr) {
    using flamelive273::Stop;
    flame.cancel(why);
    flameFeedback(g_entities[0],false);
    if (offer && flamePose && offer->live.pose==flamePose) {
        offer->live.stop=static_cast<DWORD>(why);
        if (offer->phase!=bhwire::Fired) offer->phase=bhwire::Denied;
    }
    if (flameItem || why==Stop::Untrained)
        gi.Printf("FLAMELIVE273 stop item=%08x pose=%u charge=%u victims=0 reason=%s\n",
                  unsigned(flameItem),unsigned(flamePose),flame.charge,flamelive273::reason(why));
    if (why==Stop::Empty) CG_CenterPrint("Wrist Flame Projector has no charges.",SCREEN_HEIGHT/4);
    if (why==Stop::Untrained) CG_CenterPrint("Thermal Projector Training required.",SCREEN_HEIGHT/4);
    flameItem=flamePose=0;
    flameWeapon=-1;
}

bool flameAim(gentity_t& e,const kja_ja_block& view,Vec& from,Vec& aim) {
    // FLAME355: the stream starts at the fitted nozzle while its sample is fresh, otherwise at the raised forearm, and goes
    // where the player aims. A late or retired arm pose no longer ends a paid spray.
    namespace wa=wristair163;
    const Vec forward=unit({view.cam_forward.x,view.cam_forward.y,view.cam_forward.z});
    const Vec left=unit({view.cam_left.x,view.cam_left.y,view.cam_left.z});
    const float units=std::isfinite(wristUnits) && wristUnits>0 ? wristUnits : 36.f;
    const Vec camera=Vec{view.cam_pos_k2.x,view.cam_pos_k2.y,view.cam_pos_k2.z}*units;
    if (length(forward)<.5f || !std::isfinite(length(camera))) return false;
    const wa::Key key{uint32_t(pid),uint32_t(actor),0,uint32_t(epoch),uint32_t(area),uint32_t(flamePose)};
    wa::Sample sample{};
    if (playerWrist::bus.open(false) && playerWrist::bus.read(wa::playerSlot,sample) && sample.item==flameItem &&
        wa::freshPose(sample,key,wa::Flame,playerWrist::clock(),playerWrist::frequency()))
        from=xyz(sample.origin)*units;
    else from=xyz(e.currentOrigin)+Vec{0,0,22.f}+forward*16.f+left*9.f;
    const float range=flamelive273::rangeMetres*units;
    const float depth=std::max(0.f,dot(xyz(e.currentOrigin)-camera,forward));
    SpWorld world(&e,*this);
    const auto sight=world.trace(camera,camera+forward*(depth+range));
    aim=sight.solidStart ? forward : unit(sight.end-from);
    if (!(dot(forward,aim)>.2f)) aim=forward;
    return true;
}

void flameFrame(gentity_t& e, const kja_ja_block* view) {
    using namespace flamelive273;
    const bool fromG=hostFlamePressed;
    const bool fromFallback=flamePressed;
    hostFlamePressed=flamePressed=false;
    if (!available || (!fromG && !fromFallback && (flame.state==State::Idle || flame.state==State::Stop))) return;
    auto* shared=bhwire::link().acquire(false);
    // FLAME355: one busy frame on the shared lock is not a lost transport.
    static DWORD missSince=0;
    if (!shared) {
        const DWORD clock=GetTickCount();
        if (!missSince) missSince=clock;
        if (clock-missSince>400) { missSince=0; flameStopped(Stop::Transport); }
        else { hostFlamePressed=fromG; flamePressed=fromFallback; }
        return;
    }
    missSince=0;
    struct Unlock { ~Unlock(){bhwire::link().release();} } unlock;
    const auto current=bhwire::accepted(*shared,qpc,frame,actor);
    if (!current || !owns(*current)) { flameStopped(Stop::Authority); return; }
    auto& offer=bhwire::exchange(*shared,current);
    bhwire::resetExchange(offer,*current);
    auto& live=offer.live;
    const DWORD now=static_cast<DWORD>(level.time);
    const DWORD wall=GetTickCount();
    const bool match=flamePose && live.pose==flamePose && live.item==flameItem;
    const auto& input=current->flameInput;
    const bool gDown=input.stage==bhwire::FlameHeld && input.item==current->flameItem;
    const bool gPress=fromG && gDown && flameHost==current->pid &&
        seenFlameInput==input.serial && input.freshPress(wall);
    const bool pressed=gPress || (!fromG && fromFallback && current->flameFallback);
    const bool gChannel=match ? live.input!=0 : gPress;
    const auto inputStop=match && gChannel ? input.stop(live.input,flameItem,gDown) : Stop::None;
    const int weapon=e.client->ps.weapon;
    Stop gate=Stop::None;
    if (keys.menu) gate=Stop::Menu;
    else if (!gi.cvar("kja_calokit01","0",CVAR_ARCHIVE)->integer || !current->flameContext ||
             (match && live.context!=current->flameContext)) gate=Stop::Authority;
    else if (flamePose && weapon!=flameWeapon) gate=Stop::WrongItem;
    else if (pressed && current->flameRejected && keys.selected==Gear::none) gate=Stop::Untrained;
    else if (flameItem && flameItem!=current->flameItem) gate=Stop::Unequip;
    else if (inputStop!=Stop::None) gate=inputStop;
    else if (!gChannel && (!current->flameFallback || keys.selected!=Gear::flame)) gate=Stop::WrongItem;
    else if (!equippedAndTrained(Gear::flame)) gate=Stop::Untrained;
    else if (!current->flameItem || !validFlameSocket(e)) gate=Stop::Pose;
    else if (flamePose && !match) gate=Stop::Authority;
    else if (!view && flame.state==State::Spray) gate=Stop::Pose;
    if (pressed && gate==Stop::WrongItem && !flameItem) return;
    if (match && !live.stop) live.beat=wall;
    if (match && live.stop && live.stop!=static_cast<DWORD>(Stop::Release))
        gate=static_cast<Stop>(live.stop);
    const bool granted=match && offer.phase==bhwire::Granted;
    const auto event=flame.step(now,pressed,gChannel ? gDown : flameHeld,gate,granted?offer.seq:0,live.last!=0,
                                true,match && offer.phase==bhwire::Denied ? Stop::Refused : Stop::None);
    if (event.stop!=Stop::None) { flameStopped(event.stop,&offer); return; }
    if (event.request) {
        const bool renewing=flame.charge!=0;
        // The first request obeys the ordinary wrist admission and cooldown.
        // Consecutive receipts in this channel use its 2-second clock.
        if (renewing) {
            if (!match || offer.phase!=bhwire::Fired || offer.written!=offer.read ||
                !bhwire::payable(current->pools,bhwire::Flame) || offer.seq==0xffffffffUL) {
                flameStopped(Stop::Refused,&offer);
                return;
            }
            ++offer.seq;
            offer.phase=bhwire::Requested;
            offer.stamp=wall;
            offer.written=offer.read=0;
            live.beat=wall;
            live.tick=0;
            live.last=0;
            flameFeedback(e,false);
        } else {
            flameItem=current->flameItem;
            const DWORD seq=bhwire::ask(offer,*current,bhwire::Flame,wall);
            if (!seq) { flameStopped(Stop::Refused,&offer); return; }
            flamePose=seq;
            flameWeapon=weapon;
            live={seq,flameItem,wall,0,0,0,gPress ? input.serial : 0,current->flameContext};
        }
        return;
    }
    if (!event.tick) return;
    bhgear::Vec from{},aim{};
    if (!view || !flameAim(e,*view,from,aim)) { flameStopped(Stop::Pose,&offer); return; }
    if (offer.written!=offer.read) { flameStopped(Stop::Transport,&offer); return; }
    if (granted) {
        // Retain the original fuel admission and debit, with native charges
        // providing the new channel clock. Never disturb the flight motor.
        if (!bhwire::payable(current->pools,bhwire::Flame)) {
            flameStopped(Stop::Refused,&offer);
            return;
        }
        current->pools.fuel-=20.f;
        if (current->pools.fuel<=0.f) current->pools.exhausted=1;
        current->pools.delay=1.f;
        offer.phase=bhwire::Fired;
        offer.stamp=wall;
    }
    flameFeedback(e,true);
    if (event.start)
        gi.Printf("FLAMELIVE273 start item=%08x pose=%u charge=%u victims=0 fx=%d loop=%d\n",
                  unsigned(flameItem),unsigned(flamePose),flame.charge,flameFx,flameLoop);
    const float range=rangeMetres*wristUnits;
    const auto point=[](bhgear::Vec v){return flamelive273::Vec{v.x,v.y,v.z};};
    SpWorld world(&e,*this);
    offer.written=offer.read=0;
    live.tick=event.index+1;
    for (const auto target : world.nearby(from,range)) {
        if (!world.hostile(target) ||
            !inCone(point(from),point(aim),point(world.center(target)),range) ||
            !world.visible(from,target)) continue;
        bhwire::addHit(offer,offer.seq,target.native,target.generation);
    }
    gi.Printf("FLAMELIVE273 tick item=%08x pose=%u charge=%u tick=%u victims=%u\n",
              unsigned(flameItem),unsigned(flamePose),flame.charge,event.index,unsigned(offer.written));
}
