// Included inside the existing ENEMY01 Runtime.
bool enemykit01_enabled = false;
unsigned enemykit01_medpacs = kja_enemykit01::medpac_limit;
struct EnemyKitThreat {
    uint32_t id = 0, generation = 0, epoch = 0, area_id = 0;
    kja_enemykit01::Hit hit{};
};
EnemyKitThreat enemykit01_threat[KJA_NPC_SLOTS]{};
unsigned enemykit01_hit_serial = 0;

void enemykit01_hit(uint32_t attacker, uint32_t target, uint32_t hit_area, unsigned channels) {
    if (!enemykit01_enabled || !live() || hit_area != area || attacker == target) return;
    const int i = owner.find_owning(target);
    if (i < 0 || !nat::is_enemy(attacker, target)) return;
    const auto& g = slot[i].grant;
    if (!++enemykit01_hit_serial) ++enemykit01_hit_serial;
    enemykit01_threat[i] = {
        target, g.generation, g.owner_epoch, area, {attacker, enemykit01_hit_serial, channels, ms()}};
}

kja_enemykit01::Hit enemykit01_recent_hit(int i) {
    const auto& g = slot[i].grant;
    const auto& t = enemykit01_threat[i];
    if (t.id != g.object_id || t.generation != g.generation || t.epoch != g.owner_epoch || t.area_id != area) return {};
    return t.hit;
}

const char* enemykit01_kit_reason(unsigned item) {
    using namespace kja_ranged02;
    switch (item) {
        case Heal: return "low_hp_safe_gap";
        case Shield: return "recent_energy";
        case Stim: return "opening";
        default: return "existing_repair";
    }
}
