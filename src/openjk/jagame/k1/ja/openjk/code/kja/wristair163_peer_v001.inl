// Included in the existing owned NPC release translation unit.
namespace mountedWrist {
namespace wa=::wristair163;
wa::Channel bus;

wa::Ability ability(uint32_t attack) {
    switch (attack) {
    case kja_calo::Flame: return wa::Flame;
    case kja_calo::Rocket: return wa::Missile;
    case kja_calo::Bolt: return wa::Bolt;
    case kja_calo::Grapnel: return wa::Grapple;
    default: return wa::Invalid;
    }
}

bool origin(const Slot& s,uint32_t cue,uint32_t attack,uint32_t target,uint32_t generation,
            const vec3_t aim,vec3_t out,bool aligned=true,unsigned marker=0,wa::Sample* measured=nullptr) {
    const auto i=slotIndex(s.ent);
    wa::Sample sample{};
    const auto kind=ability(attack);
    if (i<0 || kind==wa::Invalid || !std::isfinite(metres) || metres<=0.f ||
        !bus.open(false) || !bus.read(unsigned(i),sample)) return false;
    const auto key=caloKey(s);
    if (!wa::qualified(sample,{key.host,key.id,key.generation,key.epoch,k2.area_id,cue},
                       target,generation,kind,kja::now(),kja::frequency())) return false;
    vec3_t point{};
    VectorScale(aim,1.f/metres,point);
    if (sample.elapsed<marker || (aligned && !wa::pointsAt(sample,point))) return false;
    VectorScale(sample.origin,metres,out);
    if (measured) *measured=sample;
    return true;
}
}
