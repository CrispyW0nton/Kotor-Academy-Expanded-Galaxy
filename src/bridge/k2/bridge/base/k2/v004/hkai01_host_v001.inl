// Included in ENEMY01 Runtime after ENEMYKIT04. All native calls stay on its game thread.
char hkStatement[17]{};
struct HkBarkClock { uint32_t id=0, generation=0, area_id=0, host=0; };
HkBarkClock hkBarks[KJA_NPC_SLOTS]{};
uint64_t hkBarkNext=0;

void hkai01_configure(const wchar_t* path) {
    wchar_t raw[18]{};
    const auto count=GetPrivateProfileStringW(L"hkai01",L"statement_resref",L"",raw,18,path);
    hkStatement[0]=0;
    if (!count || count>16) return;
    for (unsigned i=0;i<count;++i) {
        const auto c=raw[i];
        if (!((c>=L'a'&&c<=L'z') || (c>=L'0'&&c<=L'9') || c==L'_')) {
            hkStatement[0]=0;
            return;
        }
        hkStatement[i]=char(c);
    }
    hkStatement[count]=0;
}

bool hkai01_owned(unsigned i) const {
    const auto& r=slot[i];
    const auto& g=r.grant;
    return kja_hkai01::tagged(g.reserved[2]) && owner.slot[i].state==KJA_NPC_OWNED &&
        r.active_echo && g.hp>0 && !kja_companion::ally(g) && !r.cast.active &&
        !(r.effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits | kja_forcepwr13_wire::Whirl));
}

bool hkai01_play(int i, uintptr_t gob, kja_hkai01::Clip clip, unsigned duration=0) {
    auto& r=slot[i];
    if (!hkai01_owned(unsigned(i)) || !r.transform_only || r.native_anim_failed) return false;
    const char* requested=kja_hkai01::name(clip);
    if (!requested) return false;
    const uint32_t bit=1u<<unsigned(clip);
    if (r.hkMissingClips&bit) return false;
    const auto now=ms();
    if (r.native_clip.active && !strcmp(r.native_clip.name,requested) &&
        clip!=kja_hkai01::Clip::fire &&
        (now<r.native_clip.until || clip==kja_hkai01::Clip::launcher ||
         clip==kja_hkai01::Clip::flamethrower)) return true;
    if (!kja_droid_native::play(gob,requested,duration,now,r.native_clip)) {
        r.hkMissingClips|=bit;
        if (log && s.debug) log("HKAI01 clip_fallback actor=%08x name=%s",r.grant.object_id,requested);
        return false;
    }
    ++native_anim_plays;
    if (log && (clip==kja_hkai01::Clip::fire || clip==kja_hkai01::Clip::launcher ||
                clip==kja_hkai01::Clip::flamethrower))
        log("HKTACTICS147 clip_applied host=%u id=%08x gen=%u ep=%u serial=%u model=%s clip=%s",
            out.host_epoch,r.grant.object_id,r.grant.generation,r.grant.owner_epoch,
            ++r.hkClipSerial,r.native_clip.model,requested);
    return true;
}

void hkai01_bark(unsigned i) {
    if (!hkStatement[0] || !devices_live08() || !hkai01_owned(i) || ms()<hkBarkNext) return;
    const auto& r=slot[i];
    const auto& g=r.grant;
    auto& bark=hkBarks[i];
    if (bark.id==g.object_id && bark.generation==g.generation && bark.area_id==area &&
        bark.host==out.host_epoch) return;
    bark={g.object_id,g.generation,area,out.host_epoch};
    if (kja_vfx_native::sound(hkStatement,r.feet,15)) {
        hkBarkNext=ms()+9000;
        if (log) log("HKAI01 statement actor=%08x resource=%s",g.object_id,hkStatement);
    }
}

void hkai01_shield_supply(const kja_testkit_native::Vm& vm, uint32_t actor) {
    constexpr kja_enemykit04::Item shield{"d_shield_01",75,kja_hkai01::shield_spell};
    uint32_t installed=KJA_ITEM_NONE;
    if (!kja_testkit_native::in_slot(vm,10,actor,installed) ||
        (installed && installed!=KJA_ITEM_NONE)) return;
    kja_testkit_native::ItemInfo item{};
    if (!kja_testkit_native::possessed(vm,actor,shield.resref,item)) return;
    if (!item.valid && !kja_testkit_native::create(vm,shield.resref,actor,1,true,item)) return;
    const bool equipped=item.valid && ek04_binding(item.id,shield,"k_sup_bands") &&
        ek04_equip(vm,actor,item.id,10);
    if (log) log("HKAI01 shield_equip actor=%08x item=%08x equipped=%d",actor,item.id,int(equipped));
}

void hkai01_wrist_supply(const kja_testkit_native::Vm& vm, const kja_npc_grant& grant) {
    constexpr kja_enemykit04::Item wrist{kja_hkai01::wrist_item,kja_hkai01::wrist_base,kja_hkai01::wrist_spell};
    const auto actor = grant.object_id;
    auto refused = [&](const char* reason) {
        if (log) log("HKAI01 grant_refused tool=rocket id=%08x gen=%u epoch=%u reason=%s",
            actor, grant.generation, grant.owner_epoch, reason);
    };
    auto equipped = [&](uint32_t item, int arm) {
        if (log) log("HKAI01 grant tool=rocket id=%08x gen=%u epoch=%u item=%08x slot=%d",
            actor, grant.generation, grant.owner_epoch, item, arm);
    };
    if (kja_chargen5::raw_exists(wrist.resref,2025)!=1) {
        refused("provider_missing");
        return;
    }
    kja_testkit_native::ItemInfo item{};
    if (!kja_testkit_native::possessed(vm,actor,wrist.resref,item)) {
        refused("inventory_probe");
        return;
    }
    int free_arm = -1;
    for (int arm : {7,8}) {
        uint32_t installed = KJA_ITEM_NONE;
        if (!kja_testkit_native::in_slot(vm,arm,actor,installed)) {
            refused("slot_probe");
            return;
        }
        if (item.valid && installed == item.id) {
            if (ek04_binding(item.id,wrist,"k_sup_grenade")) equipped(item.id,arm);
            else refused("item_binding");
            return;
        }
        if ((!installed || installed == KJA_ITEM_NONE) && free_arm < 0) free_arm = arm;
    }
    if (free_arm < 0) {
        refused("slots_occupied");
        return;
    }
    if ((item.valid || kja_testkit_native::create(vm,wrist.resref,actor,1,true,item)) &&
        item.valid && ek04_binding(item.id,wrist,"k_sup_grenade") &&
        ek04_equip(vm,actor,item.id,free_arm)) {
        if (log) log("HKAI01 wrist_equip actor=%08x item=%08x slot=%d equipped=1", actor, item.id, free_arm);
        equipped(item.id,free_arm);
    } else refused("native_equip");
}

bool hkai01_wrist_round(uint32_t actor, kja_item_native::Use& use, uint16_t& charges) {
    constexpr kja_enemykit04::Item wrist{kja_hkai01::wrist_item,kja_hkai01::wrist_base,kja_hkai01::wrist_spell};
    kja_testkit_native::Vm vm{};
    kja_testkit_native::ItemInfo info{};
    if (kja_testkit_native::open(vm)!=kja_testkit_native::Open::ok ||
        !kja_testkit_native::possessed(vm,actor,wrist.resref,info) || !info.valid ||
        !ek04_binding(info.id,wrist,"k_sup_grenade")) return false;
    bool equipped=false;
    for (int arm:{7,8}) {
        uint32_t found=KJA_ITEM_NONE;
        if (!kja_testkit_native::in_slot(vm,arm,actor,found)) return false;
        equipped|=found==info.id;
    }
    if (!equipped) return false;
    __try {
        using kja_item_native::field;
        const auto srv=kja_item_native::server();
        const auto item=srv?kja_item_native::resolve(srv,info.id,true):0;
        const auto creature=nat::creature(actor);
        if (!item || !creature ||
            !reinterpret_cast<bool(__thiscall*)(uintptr_t,uintptr_t,int,int)>(0x5d2f80)(creature,item,0,0)) return false;
        const auto prop=ek04_item_property(item,0);
        if (!prop || field<uint16_t>(prop,0)!=10 || field<uint16_t>(prop,2)!=wrist.spell ||
            !field<uint8_t>(prop,12) || field<uint8_t>(prop,17)!=255 || ek04_item_property(item,1)) return false;
        charges=reinterpret_cast<uint16_t(__thiscall*)(uintptr_t,uint8_t)>(0x603b50)(item,0);
        if (!kja_hkai01::finite_round(charges,field<uint16_t>(prop,6))) return false;
        use={actor,area,info.id,0,wrist.spell,player,kja_items::Kind{}};
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKAI01 wrist item readback");
        return false;
    }
}

bool hkai01_pay_round(uint32_t actor,uint32_t expected) {
    kja_item_native::Use use{};
    uint16_t before=0;
    if (!hkai01_wrist_round(actor,use,before) || use.item!=expected) return false;
    __try {
        kja_item_native::consume(use);
        const auto srv=kja_item_native::server();
        const auto item=srv?kja_item_native::resolve(srv,use.item,true):0;
        if (!item) return false;
        const auto after=reinterpret_cast<uint16_t(__thiscall*)(uintptr_t,uint8_t)>(0x603b50)(item,0);
        if (log) log("HKAI01 wrist_charge actor=%08x item=%08x before=%u after=%u",actor,use.item,unsigned(before),unsigned(after));
        return after+1==before;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKAI01 wrist item debit");
        return false;
    }
}
