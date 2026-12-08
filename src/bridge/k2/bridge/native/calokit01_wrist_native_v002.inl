void (*playerJetWristPose)(DWORD,DWORD,DWORD,DWORD)=nullptr;

// Included inside bhgear02_host after readSlot. All native calls run on the game thread.
struct WristTicket {
    DWORD pid=0, actor=0, area=0, epoch=0, profile=0, seq=0, kind=0, item=0;
    uintptr_t actorPtr=0, itemPtr=0, actionPtr=0;
    uint32_t rocketMode=0, livePose=0;
    bool liveLast=false;
    uint64_t rocketEdge=0;
};
WristTicket calokit01Wrist;
WristTicket calokit01Spent;
WristTicket playergear256Exhausted;
DWORD playergear256ExhaustedAt = 0;

bool playergear256DeletionObserved(uintptr_t expected, DWORD item) {
    __try {
        const auto server = kja_item_native::server();
        const auto found = server ? kja_item_native::resolve(server,item,true) : 0;
        return found && found == expected && (kja_item_native::field<uint32_t>(found,0x2c8) & 0x100u);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void playergear256FinishLastUse(DWORD actor, DWORD area, DWORD epoch, Worn& worn) {
    const auto& ticket = playergear256Exhausted;
    if (!ticket.seq) return;
    const auto age = GetTickCount() - playergear256ExhaustedAt;
    const DWORD limit=ticket.livePose ? flamelive273::chargeMs+flamelive273::paymentTimeoutMs : 750;
    if (age >= limit || ticket.actor != actor || ticket.area != area || ticket.epoch != epoch) {
        playergear256Exhausted = {};
        return;
    }
    __try {
        const auto server = kja_item_native::server();
        const auto body = server ? kja_cb_native::creature(server,actor) : 0;
        if (!body || body != ticket.actorPtr) return;
        const auto inventory = kja_item_native::field<uintptr_t>(body,0x1150);
        const bool left = ticket.kind == bhwire::Flame;
        const DWORD slot = left ? 128u : 256u;
        const auto inSlot = inventory ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,DWORD)>(0x6d0620)(inventory,slot) : 0;
        const bool gone=!kja_item_native::resolve(server,ticket.item,true);
        const bool retain=ticket.livePose ? inventory && !inSlot && gone :
            playergear256::retainLastUse(age,inventory != 0,!inSlot,gone,true);
        if (!retain) return;
        // Complete the already-paid peer lease across native item destruction.
        // New requests still resolve the exact item in calokit01Worn.
        (left ? worn.left : worn.right) = ticket.kind;
        worn.mask |= 1u << ticket.kind;
        if (ticket.livePose) worn.flameItem=ticket.item;
        if (ticket.rocketMode) worn.mask |= trackrocket243::trackingMask;
    } __except (EXCEPTION_EXECUTE_HANDLER) { playergear256Exhausted = {}; }
}
bool ordnance243_paid_flame_removal(uint32_t actor,uint32_t area,uint32_t epoch,uintptr_t previous) {
    const auto& ticket=playergear256Exhausted;
    if (!ticket.livePose || !ticket.item || ticket.itemPtr!=previous) return false;
    Worn worn{};
    playergear256FinishLastUse(actor,area,epoch,worn);
    return worn.flameItem && worn.flameItem==ticket.item;
}

bool calokit01InDispatch = false;

bool calokit01Matches(const WristTicket& t, const bhwire::Exchange& e) {
    return t.seq && t.pid==e.pid && t.actor==e.actor && t.area==e.area &&
        t.epoch==e.epoch && t.profile==e.profile && t.seq==e.seq && t.kind==e.kind &&
        t.livePose==e.live.pose && (!t.livePose || t.item==e.live.item) && t.rocketMode==e.rocketMode && t.rocketEdge==bhwire::rocketEdge(e);
}

bool calokit01RequestLive(const WristTicket& t) {
    if (!t.rocketEdge) return true;
    trackrocket243::FireRequest request{};
    return trackrocket243::channel().readFire(request) &&
        request.matches(t.pid,t.area,t.actor,t.epoch,t.item,t.rocketEdge,t.rocketMode);
}

uintptr_t calokit01Worn(uintptr_t actor, DWORD gear, uint32_t rocketMode=0,bool forDisplay=false) {
    if (gear<bhwire::Flame || gear>bhwire::Rocket) return 0;
    const auto inventory = kja_cb_native::field<uintptr_t>(actor,0x1150);
    const auto stats = kja_cb_native::field<uintptr_t>(actor,0x1198);
    if (rocketMode && (gear!=bhwire::Rocket || rocketMode!=1 || !trackrocket243::trained(stats))) return 0;
    const DWORD slot = gear==bhwire::Flame ? 128u : 256u;
    DWORD rejected=0;
    if (!inventory || !stats) return 0;
    using Slot = uintptr_t(__thiscall*)(uintptr_t,DWORD);
    auto item = readSlot(inventory,stats,slot,rejected,true)==gear ? reinterpret_cast<Slot>(0x6d0620)(inventory,slot) : 0;
    if (!item && gear==bhwire::Flame && learned(stats,2,true)) item=allInOneWorn355(inventory);
    if (!item && gear==bhwire::Bolt && learned(stats,3,true)) // The all-in-one's wrist blaster (324)
        if (const auto all57=allInOneWorn355(inventory); all57 && wristProperty355(all57,bhwire::Bolt)>0) item=all57;
    if (!item) return 0;
    using CanUse = bool(__thiscall*)(uintptr_t,uintptr_t,int,int);
    if (!forDisplay && !reinterpret_cast<CanUse>(0x5d2f80)(actor,item,0,0)) return 0;
    const int index355=std::max(0,wristProperty355(item,gear));
    const auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(0x604260)(item,index355);
    if (!prop || kja_cb_native::field<uint16_t>(prop,0)!=10 ||
        !kja_cb_native::field<uint8_t>(prop,12)) return 0;
    const auto spell = kja_cb_native::field<uint16_t>(prop,2);
    const auto row = kja_item_native::row(spell);
    return row && kja_item_native::script_is(row,"kja_bhselect") ? item : 0;
}

bool calokit01Decide(const WristTicket& ticket, DWORD phase,
                     flamelive273::Stop why=flamelive273::Stop::None) {
    auto* shared = bhwire::link().acquire(false);
    if (!shared) return false;
    auto* book = bhwire::ledger(*shared,ticket.pid,false);
    if (book) {
        auto& offer = bhwire::exchange(*shared,book);
        if (bhwire::sameEncounter(offer,*book) && calokit01Matches(ticket,offer) &&
            offer.phase==bhwire::Scheduled) {
            offer.phase=phase;
            if (ticket.livePose && phase==bhwire::Granted) offer.live.last=ticket.liveLast;
            if (ticket.livePose && why!=flamelive273::Stop::None) offer.live.stop=static_cast<DWORD>(why);
            offer.stamp=GetTickCount();
        }
    }
    bhwire::link().release();
    return true;
}

bool calokit01IsScheduled(const WristTicket& ticket) {
    auto* shared = bhwire::link().acquire(false);
    if (!shared) return false;
    auto* book = bhwire::ledger(*shared,ticket.pid,false);
    bool same = false;
    if (book) {
        const auto& offer = bhwire::exchange(*shared,book);
        same = bhwire::sameEncounter(offer,*book) && calokit01Matches(ticket,offer) &&
            offer.phase==bhwire::Scheduled && GetTickCount()-book->stamp<750 &&
            (!ticket.livePose || (!offer.live.stop && GetTickCount()-offer.live.beat<250 &&
             book->flameItem==ticket.item && liveFlameInput(offer)==flamelive273::Stop::None)) &&
            (book->mask&(1u<<ticket.kind)) && bhwire::payable(book->pools,ticket.kind);
    }
    bhwire::link().release();
    return same;
}

bool calokit01ExactAction(uintptr_t node, const WristTicket& ticket) {
    return node && kja_item_native::field<uint32_t>(node,0)==0x2e &&
        kja_item_native::field<uint16_t>(node,0x6e)>=7 &&
        kja_item_native::field<uint32_t>(node,0x38)==ticket.item &&
        kja_item_native::field<uint32_t>(node,0x3c)==0 &&
        kja_item_native::field<uint32_t>(node,0x44)==ticket.actor;
}

int calokit01Dispatch(uintptr_t actor, uintptr_t action) {
    using namespace kja_item_runtime;
    const auto ticket=calokit01Wrist;
    if (GetCurrentThreadId()!=thread || actor!=ticket.actorPtr || action!=ticket.actionPtr ||
        !ticket.seq || !original || !calokit01ExactAction(action,ticket)) return -1;
    if (calokit01InDispatch) return 1;
    calokit01InDispatch = true;
    int result=3;
    bool spent=false, castCommitted=false;
    __try {
        if (!authorized(actor) || !calokit01RequestLive(ticket) || !calokit01IsScheduled(ticket) ||
            calokit01Worn(actor,ticket.kind,ticket.rocketMode)!=ticket.itemPtr) { log("WRIST355 dispatch refused step=live kind=%lu seq=%lu",ticket.kind,ticket.seq); return 3; }
        const auto round = kja_cb_native::field<uintptr_t>(actor,0x10dc);
        if (!round) return 3;
        const int mounted=ticket.livePose
            ? kja_calo_host::playerLiveFlameReady(ticket.actor,ticket.area,ticket.epoch,ticket.livePose,ticket.item)
            : kja_calo_host::playerWristReady(ticket.actor,ticket.area,ticket.epoch,ticket.seq,ticket.item,ticket.kind);
        if (!mounted) { result=1; return result; } // wait within the original Scheduled lease
        if (mounted<0 || (ticket.livePose && mounted!=1)) { log("WRIST355 dispatch refused step=mounted value=%d live=%lu kind=%lu",mounted,ticket.livePose,ticket.kind); return 3; }
        // IT01's original handler increments the combat-round cast counter at
        // ScheduleSpellImpact, before consuming the actual property use.
        const auto before = kja_cb_native::field<uint32_t>(round,0xab8);
        const auto property = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(0x604260)(ticket.itemPtr,0);
        if (!property) return 3;
        const auto spell = kja_cb_native::field<uint16_t>(property,2);
        const bool finite = kja_cb_native::field<uint16_t>(property,6) == 6u;
        if (ticket.livePose && (!finite || spell!=332)) return 3;
        const kja_e08::Item device{ticket.item,0,spell,true};
        uint16_t usesBefore=0, usesAfter=0;
        if (finite && (!kja_enemy::runtime.hk_flame_uses(device,usesBefore) || !usesBefore)) return 3;
        result=original(actor,action);
        const auto server=kja_cb_native::server();
        const auto current=server ? kja_cb_native::creature(server,ticket.actor) : 0;
        const bool sameRound=current==actor && kja_cb_native::field<uint32_t>(actor,0x10dc)==round;
        const auto after=sameRound ? kja_cb_native::field<uint32_t>(round,0xab8) : before;
        castCommitted=sameRound && after==before+1u;
        const bool observed=finite && castCommitted && kja_enemy::runtime.hk_flame_uses(device,usesAfter);
        spent=playergear256::paid(sameRound,before,after,finite,usesBefore,observed,usesAfter);
        if (castCommitted) {
            log("PLAYERGEAR256 charge mode=action actor=%08lx area=%08lx epoch=%lu item=%08lx kind=%lu cue=%lu edge=%llu cast=%u finite=%d before=%u after=%u observed=%d paid=%d",
                ticket.actor,ticket.area,ticket.epoch,ticket.item,ticket.kind,ticket.seq,ticket.rocketEdge,
                after,int(finite),unsigned(usesBefore),unsigned(usesAfter),int(observed),int(spent));
        }
        if (spent && finite && !usesAfter && playergear256DeletionObserved(ticket.itemPtr,ticket.item)) {
            playergear256Exhausted=ticket;
            playergear256ExhaustedAt=GetTickCount();
        }
        if (spent) {
            auto receipt=ticket;
            receipt.liveLast=ticket.livePose && !usesAfter;
            if (mounted==1)
                kja_calo_host::playerWristPaid(ticket.actor,ticket.area,ticket.epoch,
                    ticket.livePose ? ticket.livePose : ticket.seq,ticket.item);
            if (mounted==1 && kja_calo_host::playerWristTrace())
                log("WRISTAIR163 player_debit actor=%08lx epoch=%lu cue=%lu item=%08lx cast_before=%lu cast_after=%lu",
                    ticket.actor,ticket.epoch,ticket.seq,ticket.item,before,before+1);
            if (mounted==2 && playerJetWristPose) playerJetWristPose(ticket.actor,ticket.area,ticket.epoch,ticket.kind);
            if (!calokit01Decide(receipt,bhwire::Granted)) calokit01Spent=receipt;
            log("CALOKIT01 wrist_grant actor=%08lx item=%08lx kind=%lu seq=%lu native_cast=1",
                ticket.actor,ticket.item,ticket.kind,ticket.seq);
        }
        return result;
    } __finally {
        if (castCommitted || (result!=1 && result!=4)) {
            if (!spent) calokit01Decide(ticket,bhwire::Denied);
            calokit01Wrist = {};
        }
        calokit01InDispatch = false;
    }
}

WristTicket direct355;
DWORD direct355At=0;

void direct355Frame() {
    if (!direct355.seq) return;
    const auto ticket=direct355;
    const char* why=nullptr;
    auto stop=flamelive273::Stop::None;
    __try {
        const auto server=kja_cb_native::server();
        const auto actor=server ? kja_cb_native::creature(server,ticket.actor) : 0;
        if (!actor || actor!=ticket.actorPtr || !kja_item_runtime::authorized(actor)) why="actor";
        else if (GetTickCount()-direct355At>1500) why="pose_timeout";
        else if (!calokit01RequestLive(ticket) || !calokit01IsScheduled(ticket)) why="request_gone";
        else if (calokit01Worn(actor,ticket.kind,ticket.rocketMode)!=ticket.itemPtr) why="not_worn";
        else {
            const int mounted=ticket.livePose
                ? kja_calo_host::playerLiveFlameReady(ticket.actor,ticket.area,ticket.epoch,ticket.livePose,ticket.item)
                : kja_calo_host::playerWristReady(ticket.actor,ticket.area,ticket.epoch,ticket.seq,ticket.item,ticket.kind);
            if (!mounted) return; // the arm is still coming up
            const int index355=std::max(0,wristProperty355(ticket.itemPtr,ticket.kind));
            const bool all=allInOne355(ticket.itemPtr);
            const auto property=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(0x604260)(ticket.itemPtr,index355);
            if (mounted<0) why="pose"; // A flame without an arm pose starts at the forearm
            else if (!property) why="property";
            else {
                // The all-in-one's bolt is unlimited, as kja_bhbolt; rocket and flame keep their pools.
                const bool finite=(all && ticket.kind!=bhwire::Bolt) || kja_cb_native::field<uint16_t>(property,6)==6u;
                auto& pool=pools355(ticket.item);
                auto& charges=all ? (ticket.kind==bhwire::Flame ? pool.flame : pool.rocket) : *reinterpret_cast<int*>(ticket.itemPtr+0x298);
                if (finite && charges<=0) { why="empty"; stop=flamelive273::Stop::Empty; }
                else {
                    const int before=charges;
                    if (finite) --charges;
                    auto receipt=ticket;
                    receipt.liveLast=ticket.livePose && finite && charges<=0;
                    if (mounted==1)
                        kja_calo_host::playerWristPaid(ticket.actor,ticket.area,ticket.epoch,
                            ticket.livePose ? ticket.livePose : ticket.seq,ticket.item);
                    if (mounted==2 && playerJetWristPose && !ticket.livePose) playerJetWristPose(ticket.actor,ticket.area,ticket.epoch,ticket.kind);
                    direct355={};
                    if (!calokit01Decide(receipt,bhwire::Granted)) calokit01Spent=receipt;
                    log("WRIST355 paid actor=%08lx item=%08lx kind=%lu seq=%lu charges=%d->%d mounted=%d",
                        ticket.actor,ticket.item,ticket.kind,ticket.seq,before,charges,mounted);
                    return;
                }
            }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) { why="fault"; }
    direct355={};
    log("WRIST355 refused step=%s kind=%lu seq=%lu",why?why:"none",ticket.kind,ticket.seq);
    calokit01Decide(ticket,bhwire::Denied,ticket.livePose?stop:flamelive273::Stop::None);
}

bool calokit01Schedule(WristTicket ticket) {
    using namespace kja_item_runtime;
    __try {
        auto no=[&](const char* why){ log("WRIST355 schedule refused step=%s kind=%lu item=%08lx seq=%lu",why,ticket.kind,ticket.item,ticket.seq); return false; };
        if (!original || !original_select) return no("hook");
        const auto server=kja_cb_native::server();
        const auto actor=server ? kja_cb_native::creature(server,ticket.actor) : 0;
        if (!actor || !authorized(actor) || !calokit01_native::sameArea(actor,ticket.area)) return no(!actor?"actor":!authorized(actor)?"authorized":"area");
        using Find=uintptr_t(__thiscall*)(uintptr_t,uint32_t);
        const auto find=reinterpret_cast<Find>(0x53f560);

        if (find(actor,0x2e)) return no("older_cast_queued");
        auto item=calokit01Worn(actor,ticket.kind,ticket.rocketMode);
        if (!item) return no("not_worn");
        const auto wornId=kja_item_native::field<uint32_t>(item,0x14);
        if (ticket.item && (ticket.item!=wornId || !calokit01RequestLive(ticket))) return no(ticket.item!=wornId?"other_item":"request_gone");
        ticket.item=wornId;
        ticket.actorPtr=actor;
        ticket.itemPtr=item;
        // The native use-item action goes into the combat round instead of the action list (measured: no 0x2e
        // action, the sabre is drawn, the charge is spent a round later). In live combat the wrist gear is an ability
        // now: the charge is taken here, as soon as the forearm pose is ready.
        ticket.actionPtr=0;
        direct355=ticket;
        direct355At=GetTickCount();
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        fault=true;
        return false;
    }
}

#include "player_wrist_rocket_host.inl"

bool flameSpray355=false;
void calokit01WristFrame(bool active, DWORD actor, DWORD area, DWORD epoch, DWORD flameItem) {
    flameSpray355=false;
    if (!active || fault || calokit01InDispatch) return;
    if (calokit01Spent.seq && calokit01Decide(calokit01Spent,bhwire::Granted)) calokit01Spent = {};
    direct355Frame();
    auto* shared=bhwire::link().acquire(false);
    if (!shared) return;
    const DWORD pid=GetCurrentProcessId();
    auto* book=bhwire::ledger(*shared,pid,false);
    WristTicket schedule{};
    bhwire::Hit contacts[bhwire::MaxContacts]{};
    DWORD count=0, kind=0, seq=0, liveTick=0, livePose=0;
    bool keepFlame=false;
    using FlameStop=flamelive273::Stop;
    player_wrist_rocket::Hit redirected{};
    bool nativeTerminal=false;
    trackrocket243::Blast blast{};
    bool areaTerminal=false;
    if (book && book->actor==actor && book->area==area && book->epoch==epoch) {
        auto& offer=bhwire::exchange(*shared,book);
        bhwire::resetExchange(offer,*book);
        const auto age=GetTickCount()-offer.stamp;
        auto& flame=offer.live;
        const bool fresh=flame.pose && flame.item==flameItem && GetTickCount()-flame.beat<250;
        const auto intent=flame.pose && offer.phase!=bhwire::Denied ? liveFlameInput(offer) : FlameStop::None;
        if (intent!=FlameStop::None && (!flame.stop || flame.stop==static_cast<DWORD>(FlameStop::Release)))
            flame.stop=static_cast<DWORD>(intent);
        keepFlame=fresh && !flame.stop && offer.phase!=bhwire::Denied;
        flameSpray355=keepFlame && offer.phase==bhwire::Fired;
        if (flame.pose && !keepFlame) {
            // A tick already produced before an ordinary release can settle once.
            const bool finalTick=fresh && intent!=FlameStop::Authority &&
                flame.stop==static_cast<DWORD>(FlameStop::Release) && offer.phase==bhwire::Fired;
            if (!finalTick) {
                offer.phase=bhwire::Denied;
                offer.read=offer.written;
            }
        }
        if ((offer.phase==bhwire::Scheduled && age>9000) ||
            (offer.phase==bhwire::Granted && age>=750)) offer.phase=bhwire::Denied;
        if (offer.phase==bhwire::Requested) {
            const bool valid=age<750 && bhwire::wrist(offer.kind) &&
                (book->mask&(1u<<offer.kind)) && bhwire::payable(book->pools,offer.kind);
            offer.phase=valid ? bhwire::Scheduled : bhwire::Denied;
            if (!valid) log("WRIST355 request invalid kind=%lu age=%lu wrist=%d mask=%08lx payable=%d",offer.kind,age,int(bhwire::wrist(offer.kind)),book->mask,int(bhwire::payable(book->pools,offer.kind)));
            offer.stamp=GetTickCount();
            if (valid) {
                schedule={pid,actor,area,epoch,book->profile,offer.seq,offer.kind};
                schedule.livePose=flame.pose;
                if (flame.pose) schedule.item=flame.item;
                schedule.rocketMode=offer.rocketMode;
                schedule.rocketEdge=bhwire::rocketEdge(offer);
                if (offer.rocketItem) schedule.item=offer.rocketItem;
            }
        } else if (offer.phase==bhwire::Fired && age<3000 && bhwire::wrist(offer.kind) &&
                   offer.read<=offer.written && offer.written<=bhwire::MaxContacts) {
            kind=offer.kind;
            seq=offer.seq;
            livePose=flame.pose;
            liveTick=flame.tick;
            while (offer.read<offer.written) contacts[count++]=offer.contacts[offer.read++];
            if (kind==bhwire::Rocket && trackrocket243::hostEnabled &&
                trackrocket243::channel().open(true) && trackrocket243::channel().read(0,blast) &&
                blast.matches(pid,area,epoch,seq,{actor,0},0,GetTickCount()) &&
                offer.rocketTerminal!=blast.serial) {
                offer.rocketTerminal=blast.serial;
                areaTerminal=true;
            }
            if (kind==bhwire::Rocket && !offer.written)
                nativeTerminal=calokit01_player_rocket::readPaid(
                    {pid,actor,area,epoch,book->profile,seq},redirected);
        }
    }
    bhwire::link().release();
    if (!keepFlame) kja_calo_host::playerLiveFlameStop(true);
    if (schedule.seq) {
        uint16_t uses=0;
        const bool empty=schedule.livePose &&
            kja_enemy::runtime.hk_flame_uses({schedule.item,0,332,true},uses) && !uses;
        if (empty || !calokit01Schedule(schedule))
            calokit01Decide(schedule,bhwire::Denied,empty ? FlameStop::Empty : FlameStop::None);
    }
    if (kind==bhwire::Bolt) kja_calo_host::playerWristPulses(actor,area,epoch,seq);
    if (nativeTerminal) calokit01_player_rocket::impact(redirected,actor,area);
    if (areaTerminal) trackrocket243::applyBlast(kja_enemy::runtime,blast);
    auto& rt=kja_enemy::runtime;

    static DWORD liveActor=0, liveArea=0, liveEpoch=0, liveStream=0;
    static flamelive273::Victims liveVictims;
    if (livePose && (liveActor!=actor || liveArea!=area || liveEpoch!=epoch ||
        liveStream!=livePose || liveVictims.charge!=seq)) {
        liveActor=actor; liveArea=area; liveEpoch=epoch; liveStream=livePose;
        liveVictims.reset(seq);
    }
    static DWORD flameActor=0, flameArea=0, flameEpoch=0, flameCue=0;
    for (DWORD i=0;i<count;++i) {
        const auto& t=contacts[i];
        if (!rt.live() || rt.area!=area || rt.player!=actor || !t.generation ||
            rt.generation(t.target)!=t.generation) continue;
        if (livePose) {
            if (kind!=bhwire::Flame || !liveTick || rt.out.host_epoch!=epoch ||
                !rt.in.action || !rt.in.focus || rt.in.loading || rt.in.scripted || rt.in.paused) continue;
            auto* token=liveVictims.claim(seq,t.target,t.generation,liveTick-1);
            if (token)
                calokit01_native::nativeImpact(actor,t.target,area,calokit01_native::Flame,
                    false,nullptr,seq,false,liveTick,0,false,2,token);
            continue;
        }
        const auto attack=kind==bhwire::Rocket ? calokit01_native::Rocket :
                          kind==bhwire::Flame ? calokit01_native::Flame : calokit01_native::Bolt;
        const bool firstFlame = flameActor!=actor || flameArea!=area || flameEpoch!=epoch || flameCue!=seq;
        const unsigned flameFx = attack == calokit01_native::Flame ? (firstFlame ? 2u : 1u) : 0u;
        if (calokit01_native::nativeImpact(actor,t.target,area,attack,false,nullptr,seq,false,0,0,false,flameFx)) {
            if (flameFx) { flameActor=actor; flameArea=area; flameEpoch=epoch; flameCue=seq; }
            log("CALOKIT01 wrist_impact actor=%08lx target=%08lx kind=%lu seq=%lu",
                actor,t.target,kind,seq);
        }
    }
}
