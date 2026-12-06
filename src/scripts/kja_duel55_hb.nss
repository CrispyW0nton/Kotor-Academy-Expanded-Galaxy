// DUEL55 v004 exit guard (Dec 5 2026, GitHub #11). Run by the KJA bridge every 2 s in tar_m02ae (Taris duel ring).
// Director: "make sure they always get sent back to the cantina after winning". The ring's own exit is the announcer's end
// script k_ptar_duelend (player jumps to tar02_spbendak, TAR_DUELINPROGRESS = 0, party back, first aid after a loss). A duel
// that is decided (Tar_DuelOver set by k_ptar_dueler_ud 1003 / 1006 or Bendak's death 1007) but still in progress with no
// conversation for 10 s gets that same exit. Covers win and loss.
void kja_duel55_exit()
{
    object oSpk = GetObjectByTag("k_ptar_invis_speaker", 0);
    SetLocalBoolean(oSpk, 63, FALSE);
    if (GetGlobalBoolean("TAR_DUELINPROGRESS") && GetGlobalBoolean("Tar_DuelOver") && !GetIsConversationActive())
        ExecuteScript("k_ptar_duelend", oSpk, -1);
}
void main()
{
    object oSpk = GetObjectByTag("k_ptar_invis_speaker", 0);
    if (!GetIsObjectValid(oSpk)) return;
    if (!GetGlobalBoolean("TAR_DUELINPROGRESS") || !GetGlobalBoolean("Tar_DuelOver") || GetIsConversationActive()) return;
    if (GetLocalBoolean(oSpk, 63)) return;
    SetLocalBoolean(oSpk, 63, TRUE);
    AssignCommand(oSpk, DelayCommand(10.0, kja_duel55_exit()));
}
