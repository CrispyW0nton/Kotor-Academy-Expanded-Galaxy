// Preserve the campaign's follow hold on the shared Force receiver.
static void forcefix01_campaign_frame(gentity_t* player, bool live, bool follow, float units) {
    kjfp::presentation(player, live && !follow, units);
}
