// DUEL55 v004 (Dec 5 2026, GitHub #11): run by the KJA bridge in place of a JA-owned duel opponent's end-of-round script.
// Director: "For the duel ring just add the end of round check to the jka mode" and "we also need a condition for if the
// player wins in jka mode". Signals the opponent's own user events: 1003 = end of round (its handler: player at 1 HP = you
// lost) and, when the opponent itself is at its 1 HP floor, 1006 = damaged (its handler: opponent at 1 HP = you won). Both
// handlers guard themselves against repeats (local boolean 0). The stock end-of-round script is not run.
void main()
{
    SignalEvent(OBJECT_SELF, EventUserDefined(1003));
    if (GetCurrentHitPoints(OBJECT_SELF) <= 1)
        SignalEvent(OBJECT_SELF, EventUserDefined(1006));
}
