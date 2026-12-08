// Included in the SP scheduler after its engine and cgame declarations.
namespace {
struct PresentFx {
    const char* control;
    const char* original;
    const char* alternate;
    cvar_t* enabled = nullptr;
    int oldId = 0, newId = 0;
    int last = -1;
};
PresentFx presentFx[] = {
    {"saber_block", "saber/saber_block", "kja/present01_vfx/saber_block"},
    {"blaster_muzzle", "kja/calokit01/bolt_flash", "kja/present01_vfx/calo_bolt"},
    {"blaster_muzzle", "kja/bh/bolt_flash", "kja/present01_vfx/wrist_bolt"},
    {"blaster_wall", "blaster/wall_impact", "kja/present01_vfx/blaster_wall"},
    {"force_hurl", "kja/fxreuse02/hurl_impact", "kja/present01_vfx/force_hurl"},
    {"thermal", "thermal/explosion", "kja/present01_vfx/thermal"},
    {"rocket", "kja/calokit01/rocket_impact", "kja/present01_vfx/calo_rocket"},
    {"rocket", "kja/bh/rocket_impact", "kja/present01_vfx/wrist_rocket"},
    {"wrist_flame", "kja/shared/bh_flame", "kja/present01_vfx/wrist_flame"},
    {"jetpack", "kja/bh/jet_plume", "kja/present01_vfx/jetpack"},
    {"sith_flame", "kja/fxreuse02/flame_end", "kja/present01_vfx/sith_flame"},
    {"unblockable", "kja/calokit01/red_warn", "kja/present01_vfx/calo_warning"},
};

int PRESENT01_SelectFx(int id) {
    if (id <= 0) return id;
    for (auto& fx : presentFx) {
        if (id != fx.oldId || !fx.newId || !fx.enabled) continue;
        const int selected = fx.enabled->integer == 1 ? 1 : 0;
        if (selected != fx.last) {
            fx.last = selected;
            gi.Printf("PRESENT01 VFX select control=%s alias=%s provider=%s\n",
                      fx.control, fx.original, selected ? "new" : "old");
        }
        return selected ? fx.newId : id;
    }
    return id;
}
} // namespace

void PRESENT01_RegisterFx() {
    for (auto& fx : presentFx) {
        fx.oldId = fx.newId = 0;
        fx.last = -1;
        char control[MAX_QPATH], oldPath[MAX_QPATH], newPath[MAX_QPATH];
        Com_sprintf(control, sizeof(control), "kja_present01_fx_%s", fx.control);
        Com_sprintf(oldPath, sizeof(oldPath), "effects/%s.efx", fx.original);
        Com_sprintf(newPath, sizeof(newPath), "effects/%s.efx", fx.alternate);
        fx.enabled = gi.cvar(control, "0", 0);
        if (gi.FS_ReadFile(oldPath, nullptr) > 0) fx.oldId=theFxScheduler.RegisterEffect(fx.original);
        if (fx.oldId&&gi.FS_ReadFile(newPath, nullptr)>0) fx.newId=theFxScheduler.RegisterEffect(fx.alternate);
        gi.Printf("PRESENT01 VFX startup control=%s alias=%s ready=%d base_ready=%d alternate_ready=%d\n",
                  fx.control,fx.original,!!(fx.oldId&&fx.newId),!!fx.oldId,!!fx.newId);
    }
}
