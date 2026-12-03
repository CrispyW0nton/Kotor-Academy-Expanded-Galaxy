// Consume each native defensive verdict once. Generation mismatches suppress the presentation.
void boltFeedback(gentity_t* actor){
    if(!encounter || !actor)return;
    auto& v=encounter->bolt;
    if(!v.seq || v.seq==encounter->seenBolt)return;
    encounter->seenBolt=v.seq;
    if(v.seq!=encounter->seq || encounter->kind!=bhwire::Bolt || rememberedBolt.entity<=0 ||
       rememberedBolt.entity>=ENTITYNUM_WORLD || rememberedBolt.native!=v.target ||
       rememberedBolt.generation!=v.generation || !(identity(rememberedBolt.entity)==rememberedBolt))return;
    if(v.outcome==bhwire::BoltDeflected || v.outcome==bhwire::BoltReflected){
        vec3_t at,back,dir;
        auto& e=g_entities[rememberedBolt.entity];
        for(int i=0;i<3;++i)at[i]=(e.absmin[i]+e.absmax[i])*.5f;
        VectorCopy(actor->currentOrigin,back);if(actor->client)back[2]+=actor->client->ps.viewheight*.5f;
        VectorSubtract(back,at,dir);if(VectorNormalize(dir)<.1f)return;
        G_PlayEffect("kja/bh/bolt_flash",at,dir);
        if(v.outcome==bhwire::BoltReflected)gearLine(at,back,false);
    }
}
