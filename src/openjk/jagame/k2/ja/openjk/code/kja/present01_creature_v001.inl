// Included inside kja_cr02_game after bodyIndex and before frame.
void present01Creature(int i, bool fresh, bool paused) {
    using present01::Clear;
    using kja_cr02::Att;
    if (!fresh || !glue.E.live[i] || !bodyIndex(i)) {
        PRESENT01_Clear(i, fresh ? Clear::Cancel : Clear::Session);
        return;
    }
    const auto& b = glue.E.brain[i];
    const auto* actor = slots[i].ent;
    if (actor->health <= 0 || (actor->client && actor->client->ps.pm_type == PM_DEAD)) {
        PRESENT01_Clear(i, Clear::Death);
        return;
    }
    if (b.att == Att::Stagger || b.last_event == kja_cr02::EV_CANCEL_STATUS) {
        PRESENT01_Clear(i, Clear::Stagger);
        return;
    }
    if (paused) return;
    if (b.x.a < 0) {
        PRESENT01_Clear(i, Clear::Cancel);
        return;
    }
    const auto& row = glue.T.at[static_cast<size_t>(b.x.a)];
    if (!row.red || !row.nbeat ||
        !(b.att == Att::Tell || b.att == Att::Lock || b.att == Att::Active || b.att == Att::Chain)) {
        PRESENT01_Clear(i, row.red && b.att == Att::Recover ? Clear::Window : Clear::Cancel);
        return;
    }
    const auto serial = present01::milliseconds(b.x.commit_clock) + 1;
    const auto lead = present01::milliseconds(row.beat[0].a0.at(b.x.D));
    const auto age = present01::milliseconds(b.clock() - b.x.commit_clock);
    PRESENT01_Observe(i, {b.id, b.generation, b.owner_epoch, serial}, actor,
                      lead, age, static_cast<unsigned>(b.difficulty), row.id.c_str());
}
