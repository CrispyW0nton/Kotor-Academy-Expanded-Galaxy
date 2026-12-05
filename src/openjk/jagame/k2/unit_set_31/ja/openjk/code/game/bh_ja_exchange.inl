// Members of the SP traversal/offense adapter. Commands arrive on the engine's SP thread.
bhwire::Exchange* encounter=nullptr;
DWORD waiting=0,waitingGear=0;
std::uint64_t originalPress=0;
trackrocket243::FireRequest rocketRequest{}, lastRocketEdge{};
void cancelWaiting(){
    if(encounter && book)bhwire::cancelUnfired(*encounter,*book,waiting,waitingGear);
    waiting=waitingGear=0;originalPress=0;
    rocketRequest={};
}
Input actionInput(){
    Input in;in.allowed=available;keys.sample(in);
    if(!book || !encounter)return in;
    auto& e=*encounter;
    using namespace trackrocket243;
    FireRequest fire{};
    const bool received=enabled() && channel().readFire(fire);
    if (waiting && rocketRequest.edge && received &&
        !fire.matches(pid,area,actor,epoch,rocketRequest.item,rocketRequest.edge,uint32_t(rocketRequest.mode)))
        cancelWaiting();
    if (received && fire.host==pid && fire.actor==actor &&
        fire.area==area && fire.epoch==epoch && fire.edge &&
        (lastRocketEdge.host!=fire.host || lastRocketEdge.area!=fire.area ||
         lastRocketEdge.actor!=fire.actor || lastRocketEdge.epoch!=fire.epoch || lastRocketEdge.edge<fire.edge)) {
        // Consume the release even when current input/authority refuses it.
        lastRocketEdge=fire;
        if (!waiting && !keys.menu && !in.paused && GetTickCount()-fire.when<=250 &&
            finite(fire.aim) && canUse(fire.mode,(book->mask&(1u<<bhwire::Rocket))!=0,
                                    (book->mask&trackingMask)!=0)) {
            rocketRequest=fire;
            in.pressSerial=++keys.issued;
        }
    }
    if (rocketRequest.edge) {
        in.selected=Gear::rocket;
        in.aimedRocket=true;
        in.selectedRocketAim={rocketRequest.aim.x,rocketRequest.aim.y,rocketRequest.aim.z};
    }
    DWORD gear=static_cast<DWORD>(in.selected);
    if(waiting && (keys.menu || gear!=waitingGear || !bhwire::sameEncounter(e,*book) ||
                   e.seq!=waiting || e.phase==bhwire::Denied || !equippedAndTrained(in.selected) ||
                   (e.rocketMode && !(book->mask&trackingMask)))){gi.Printf("WRIST355 wait dropped menu=%d gear=%u/%u same=%d seq=%u/%u phase=%u trained=%d mode=%u mask=%x\n",int(keys.menu),unsigned(gear),unsigned(waitingGear),int(bhwire::sameEncounter(e,*book)),unsigned(e.seq),unsigned(waiting),unsigned(e.phase),int(equippedAndTrained(in.selected)),unsigned(e.rocketMode),unsigned(book->mask));cancelWaiting();}
    if (gear==bhwire::Flame) {
        in.pressSerial=0; // The player's live frame exclusively owns this press.
        return in;
    }
    if(!bhwire::wrist(gear))return in;
    const auto edge=in.pressSerial;in.pressSerial=0;
    if (!gi.cvar("kja_calokit01", "0", CVAR_ARCHIVE)->integer) {
        cancelWaiting();
        return in;
    }
    if(edge && !waiting){
        DWORD seq=bhwire::ask(e,*book,gear,GetTickCount());
        gi.Printf("WRIST355 ask seq=%u gear=%u phase=%u\n",unsigned(seq),unsigned(gear),unsigned(e.phase));
        if (seq) {
            waiting=seq;waitingGear=gear;originalPress=edge;
            e.rocketMode=rocketRequest.edge?static_cast<DWORD>(rocketRequest.mode):0;
            e.rocketItem=rocketRequest.item;
            e.rocketEdgeLow=uint32_t(rocketRequest.edge);
            e.rocketEdgeHigh=uint32_t(rocketRequest.edge>>32);
        } else rocketRequest={};
    }
    if(waiting && !keys.menu && e.seq==waiting && e.phase==bhwire::Granted){
        if(GetTickCount()-e.stamp>=750 || !bhwire::payable(book->pools,gear)){gi.Printf("WRIST355 grant dropped age=%u payable=%d\n",unsigned(GetTickCount()-e.stamp),int(bhwire::payable(book->pools,gear)));cancelWaiting();return in;}
        in.pressSerial=originalPress;
    }
    return in;
}
std::uint64_t reserve(Gear gear,std::uint64_t press) override{
    if(!press || !book || !encounter || !waiting || press!=originalPress ||
       static_cast<DWORD>(gear)!=waitingGear || !equippedAndTrained(gear) ||
       !bhwire::payable(book->pools,waitingGear))return 0;
    auto& e=*encounter;
    if(!bhwire::sameEncounter(e,*book) || e.seq!=waiting || e.kind!=waitingGear ||
       e.phase!=bhwire::Granted || GetTickCount()-e.stamp>=750)return 0;
    e.phase=bhwire::Fired;e.stamp=GetTickCount();
    if (gear==Gear::bolt) playerWrist::arm(waiting);
    const DWORD token=waiting;waiting=waitingGear=0;originalPress=0;rocketRequest={};return token;
}
bool transferRocket(std::uint64_t action,Target target,Vec point,float life,float step) override{
    const auto transfer=kj3sp::api().wristRocketImpact;
    if(!transfer || !book || !encounter || !action || action!=encounter->seq ||
       !bhwire::sameEncounter(*encounter,*book) ||
       encounter->kind!=bhwire::Rocket || encounter->phase!=bhwire::Fired ||
       !(life>0.12f+step) || !(step>0.f) || !hostile(&g_entities[0],target))
        return false;
    const float position[3]={point.x,point.y,point.z};
    return transfer(pid,epoch,area,profile,encounter->seq,&g_entities[0],
        &g_entities[target.entity],position,life,step);
}
Target identity(int n) override{
    if(n<=0 || n>=ENTITYNUM_WORLD)return {};
    uint32_t native=0,gen=0;
    if(!KJA_CompIdentity(&g_entities[n],native,gen))return {};
    return {n,gen,native};
}
bool hostile(gentity_t* who,Target t) override{
    return t.entity>0 && t.entity<ENTITYNUM_WORLD && identity(t.entity)==t &&
           KJA_CompOpponents(who,&g_entities[t.entity]);
}
void contact(const Contact& c) override{
    if (c.kind==Gear::flame) return; // Live batches publish directly to their paid receipt.
    if(!encounter || !book || !bhwire::sameEncounter(*encounter,*book) ||
       !gi.cvar("kja_calokit01", "0", CVAR_ARCHIVE)->integer ||
       !bhwire::wrist(static_cast<DWORD>(c.kind)) ||
       encounter->kind!=static_cast<DWORD>(c.kind) || !hostile(&g_entities[0],c.target))return;
    const auto cue=static_cast<DWORD>(c.action);
    if (c.kind==Gear::bolt && cue==encounter->seq) {
        const unsigned pulse=unsigned(c.action>>32);
        if (playerWrist::submitBolt(cue,pulse?pulse:1,c.target) || pulse) return;
    }
    bhwire::addHit(*encounter,cue,c.target.native,c.target.generation);
}
