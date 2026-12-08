// This observes the hosted F-cast queue acceptance. The existing script still creates and owns both allies. The look
// attaches only when their pose arrives.
inline void forcefix05_summon_look(uint32_t player, uint32_t area) {
    if (!player || player == KJA_ITEM_NONE || !area) return;
    uint32_t item_id = KJA_ITEM_NONE, packed = 0;
    __try {
        const auto server = kja_cb_native::server();
        const auto caster = server ? kja_cb_native::creature(server, player) : 0;
        if (!caster || kja_cb_native::hp(caster) <= 0 || kja_cb_native::field<uint32_t>(caster, 0x90) != area) return;
        const auto inventory = kja_cb_native::field<uintptr_t>(caster, 0x1150);
        using GetSlot = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
        const auto right = inventory ? reinterpret_cast<GetSlot>(0x6d0620)(inventory, 0x10) : 0;
        if (!right) return;
        kja_equipped_weapon equipped{};
        if (!kja_equip::weapon(inventory, 0x10, equipped) ||
            (equipped.weapon_class != KJA_W_SABER && equipped.weapon_class != KJA_W_SHORT &&
             equipped.weapon_class != KJA_W_STAFF))
            return;
        const auto variation = kja_cb_native::field<uint8_t>(right, 0x2a4);
        const auto colour = kja_saber_mv_colour(equipped.weapon_class, variation);
        item_id = kja_cb_native::field<uint32_t>(right, 0x14);
        if (item_id != equipped.object_id || colour == KJA_COLOR_DEFAULT) return;
        packed = KJA_COLOR_PACK(colour, variation);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    kjfd::visual(kja_forcefix05::summon_look_event, player, item_id, area, 0.f, 0.f, 0.f, 0.f, packed);
    KJA_THROW_LOG("FORCEFIX05 summon queue_snapshot actor=%08x area=%08x right=%08x colour=%u variation=%u", player,
                  area, item_id, KJA_COLOR_ENUM(packed), KJA_COLOR_MV(packed));
}
