// Read-only render proof admission in the existing weapon call. No additional shot is dispatched here.
bool KJA_HunterAimFlight(const gentity_t* e) {
    const int index=slotIndex(e);
    return index>=0 && hunterFlight(slots[index]);
}

int KJA_HunterAimHand(const gentity_t* e) {
    const int index=slotIndex(e);
    return index>=0 && hunterFlight(slots[index]) ? slots[index].calo.hunterFire : -1;
}

bool KJA_HunterAimMuzzle(gentity_t* e,vec3_t point,vec3_t axis) {
    const int index=slotIndex(e);
    if (index<0) return false;
    auto& s=slots[index];
    hunter::Reply reply{};
    unsigned hand=0;
    if (!hunterFlight(s) || !s.calo.fireArmed ||
        !hunterAttempt(s,e,reply,hand) || int(hand)!=s.calo.hunterFire) return false;
    VectorScale(reply.barrel[hand].point,metres,point);
    VectorCopy(reply.barrel[hand].axis,axis);
    const auto& m=reply.barrel[hand];
    gi.Printf("HUNTERAIM03 dispatch actor=%08x gen=%u epoch=%u scene=%08x target=%08x tgen=%u rev=%u tick=%u pose_tick=%u frame=%u cue=%u hand=%u point=%.4f,%.4f,%.4f axis=%.4f,%.4f,%.4f err=%.2f\n",
        s.id,s.generation,s.epoch,k2.area_id,reply.target,reply.targetGen,reply.revision,
        uint32_t(level.time),reply.tick,reply.renderFrame,reply.cue,hand,
        m.point[0],m.point[1],m.point[2],m.axis[0],m.axis[1],m.axis[2],m.error);
    return true;
}
