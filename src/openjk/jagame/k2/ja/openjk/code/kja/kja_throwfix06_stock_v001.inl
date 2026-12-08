// Runs only for the host's authenticated held launch. WP_SaberThrowStock owns
// trajectory, launch and hand catch. The transaction restores local inputs.
static void KJA_HeldSaberThrow(gentity_t* self, const usercmd_t* command, unsigned rank,
                             bool held, bool stop) {
    auto& ps = self->client->ps;
    const int n = ps.saberEntityNum;
    if (n <= 0 || n >= ENTITYNUM_WORLD || !g_entities[n].inuse ||
        g_entities[n].owner != self) {
        KJA_PaidThrowCancel(self);
        KJA_PaidThrowEnd(kja_throwfix02::End::no_launch);
        return;
    }
    usercmd_t cmd = *command;
    const int priorRank = ps.forcePowerLevel[FP_SABERTHROW];
    const bool launching = !ps.saberInFlight;
    const bool priorAlt = (ps.pm_flags & PMF_ALT_ATTACK_HELD) != 0;
    ps.forcePowerLevel[FP_SABERTHROW] = rank == kja_throwfix06::advanced_rank ?
        FORCE_LEVEL_3 : FORCE_LEVEL_1;
    if (launching) {
        // The peer grant can arrive one input frame after the button edge.
        cmd.buttons &= ~BUTTON_ATTACK;
        ps.pm_flags &= ~PMF_ALT_ATTACK_HELD;
    }
    if (held || launching) cmd.buttons |= BUTTON_ALT_ATTACK;
    else cmd.buttons &= ~BUTTON_ALT_ATTACK;
    if (stop && ps.saberInFlight) WP_SaberReturn(self, &g_entities[n]);
    WP_SaberThrowStock(self, &cmd);
    ps.forcePowerLevel[FP_SABERTHROW] = priorRank;
    if (launching && priorAlt) ps.pm_flags |= PMF_ALT_ATTACK_HELD;

    if (!ps.saberInFlight) {
        KJA_PaidThrowEnd(launching ? kja_throwfix02::End::no_launch : kja_throwfix02::End::none);
        return;
    }
    if (g_entities[n].s.pos.trType != TR_LINEAR) {
        // A saber parry can drop the projectile in stock SP. Maintain the
        // protected bridge lease and return it without spawning a pickup.
        WP_SaberPull(self, &g_entities[n]);
        if (g_entities[n].s.pos.trType != TR_LINEAR) {
            KJA_PaidThrowCancel(self);
            KJA_PaidThrowEnd(kja_throwfix02::End::wall);
            return;
        }
    }
    const bool outbound = ps.saberEntityState == SES_LEAVING;
    KJA_HeldThrowPhase(outbound);
    if (launching || !outbound)
        KJA_HeldThrowTrace(self, launching, outbound, held, stop);
}
