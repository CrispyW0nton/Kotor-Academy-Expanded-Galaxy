// KJA evaluated Ghoul2 pose stream. GPL-2.0-only, like OpenJK.
#include "kja_mapping.h"
#include "../game/g_local.h"
#include "../cgame/cg_local.h"
#include "kja_pose.h"
#include "kja_pose_v2.h"
#include "pose_resume_v001.h"
#include "kja_pose_schema_v001.h"
#include "kja_npc_game_ENEMY01_v002.h" // ENEMY01 v002: owned NPC poses in slots 1..7
#include "kja_groundclip_GROUNDCLIP13Q_v002.h"
#include "kja_footstep_FOOTSTEP01_v001.h" // FOOTSTEP01 v002 writer restore (MOBFX13M): the s3/protocol copy, same path as kja_pose_v2.h
uint32_t KJA_MdMobilityWordMOBFX13M(); // MOBFX13M: kja_md_mobility_game_MDFEATURES13M_v004.inl (unit kja_game.cpp)
static_assert(offsetof(kja_pose_block_v2, reserved) + sizeof(uint32_t) == 92, "MOBFX13M word = pose v2 reserved[1] at offset 92");

static_assert(sizeof(kja_pose_shared_v2) == 15168, "pose mapping ABI");
static_assert(offsetof(kja_pose_shared_v2, entities) == 64, "pose header ABI");
static_assert(offsetof(kja_pose_block_v2, bones) == 96, "pose bones ABI");

namespace {
HANDLE poseHandle = NULL;
kja_pose_shared_v2* shared = nullptr;
uint64_t openedAt = 0;
bool failed = false, initialized = false, captured = false;
uint32_t owner = KJA_OWNER_JA, epoch = 0, generation = 0;
kja_pose_resume::Echo currentInput{},captureInput{};
CGhoul2Info* captureModel=nullptr;
const void* captureHeader=nullptr;
char captureFile[MAX_QPATH]={};
vec3_t entityOrigin, entityAxis[3], entityScale;
CGhoul2Info* lastModel = nullptr;
const void* lastHeader = nullptr;
char lastFile[MAX_QPATH] = {};
uint32_t assetCrc = 0;
cvar_t *testEnabled = nullptr, *testAnim = nullptr, *testFrame = nullptr;
// SABERFP03 v001: the last published cervical joint of the player (actor-local metres: forward along the legs yaw, left,
// up above the feet), read by the first-person eye of the NEXT frame. Written only with a valid full pose.
struct NeckSABERFP03 { bool valid = false; uint32_t frame = 0; float p[3] = {0, 0, 0}; } neckSABERFP03;
// ENEMY01 v002: per-slot render captures of owned NPCs (slot i -> pose v2 entities[i + 1], design 4.3 / 6.10).
struct NpcPose {
    bool captured = false, used = false;
    vec3_t origin, axis[3], scale;
    CGhoul2Info* model = nullptr; const void* header = nullptr; char file[MAX_QPATH] = {};
    uint32_t crc = 0, generation = 0, id = 0, epoch = 0;
};
NpcPose npcPoses[KJA_NPC_SLOTS];
// FOOTSTEP01 v002 = the v001 JA writer (Claude 2026-10-08) restored by MOBFX13M: it was lost from the kja_pose.cpp lineage after
// Nov 1 (13l: 0 "FOOTSTEP01 arm" lines). Per pose slot foot-contact counters (slot 0 = player, i + 1 = owned NPC slot i).
// JA only counts; K2 gates (pause, menus, scenes, death, stun, knockdown, hand-back, still, airborne) and plays.
kja_footstep::Counter footCounters[KJA_POSE_MAX_ENTITIES];
cvar_t *footEvents = nullptr, *footLand = nullptr;
void FootstepCvars() {
    if (footEvents) return;
    footEvents = gi.cvar("kja_footstep_events", "1", 0); // 0 = publish no tag: K2 FOOTSTEP01 stays inert
    footLand = gi.cvar("kja_footstep_land", "1", 0);     // 0 = landings (EV_FALL_*) add no K2 step
    gi.Printf("FOOTSTEP01 writer v002 events=%d land=%d slots=%d word=pose.reserved0 tag=0x%02x source=AEV_FOOTSTEP+EV_FALL (MOBFX13M restore)\n",
        footEvents->integer, footLand->integer, KJA_POSE_MAX_ENTITIES, unsigned(kja_footstep::Tag));
}
uint32_t FootstepWord(int slot) {
    FootstepCvars();
    return footEvents->integer && slot >= 0 && slot < KJA_POSE_MAX_ENTITIES ? kja_footstep::word(footCounters[slot]) : 0u;
}
struct MappingLifetime { ~MappingLifetime() { KJA_PoseClose(); } } mappingLifetime;

// M1FIX B2 (Claude 2026-10-05): table-driven CRC-32, same reflected 0xedb88320 result (_humanoid.gla stays d826ddec).
uint32_t Crc32(const unsigned char* p, size_t n) {
    static uint32_t table[256]; static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u))); table[i] = c; }
        ready = true;
    }
    uint32_t crc = ~0u;
    while (n--) crc = table[(crc ^ *p++) & 0xffu] ^ (crc >> 8);
    return ~crc;
}

// M1FIX B2 (Claude 2026-10-05): every NPC grant re-read and CRC'd the 11.8 MB _humanoid.gla on the game thread (~160 ms
// per NPC = the Tab/grant LIVEDROPs). Cache {path,size,crc}; read+CRC only on a miss. POD, so MappingLifetime may clear it.
constexpr int CrcSlots = 16;
struct CrcEntry { char path[MAX_QPATH]; long size; uint32_t crc; };
CrcEntry crcCache[CrcSlots]; int crcCount = 0, crcHitLogs = 0, crcMissLogs = 0;
uint32_t AssetCrc(const char* path) {
    const uint64_t t0=kja::now();
    const long size=gi.FS_ReadFile(path,nullptr);   // size probe only: opens and closes, no read
    if (size<=0) return 0;
    uint32_t crc=0; bool hit=false;
    for (int i=0;i<crcCount;++i) if (crcCache[i].size==size && !Q_stricmp(crcCache[i].path,path)) { crc=crcCache[i].crc; hit=true; break; }
    if (!hit) {
        void* bytes=nullptr;
        const long read=gi.FS_ReadFile(path,&bytes);
        if (read>0 && bytes) crc=Crc32(static_cast<const unsigned char*>(bytes),read);
        if (bytes) gi.FS_FreeFile(bytes);
        if (crc) { CrcEntry& e=crcCache[crcCount<CrcSlots?crcCount++:CrcSlots-1]; Q_strncpyz(e.path,path,sizeof(e.path)); e.size=read; e.crc=crc; }
    }
    int& logs=hit?crcHitLogs:crcMissLogs;
    if (logs<8) { ++logs; gi.Printf("KJA pose crc cache %s path=%s ms=%.1f\n",hit?"hit":"miss",path,1000.0*double(kja::now()-t0)/double(kja::frequency())); }
    return crc;
}

// Unit quaternion from a proper column basis. Remove GLA's .64 base scale and
// tiny interpolation shear without rescaling authored translations.
bool Rotation(const float m[3][3], float q[4]) {
    vec3_t x = {m[0][0],m[1][0],m[2][0]}, y = {m[0][1],m[1][1],m[2][1]}, z;
    if (VectorNormalize(x) < 1e-6f) return false;
    const float d = DotProduct(x,y);
    VectorMA(y,-d,x,y);
    if (VectorNormalize(y) < 1e-6f) return false;
    CrossProduct(x,y,z);
    if (z[0]*m[0][2]+z[1]*m[1][2]+z[2]*m[2][2] <= 0) return false;
    float r[3][3] = {{x[0],y[0],z[0]},{x[1],y[1],z[1]},{x[2],y[2],z[2]}};
    float t = r[0][0]+r[1][1]+r[2][2];
    if (t > 0) {
        float s = sqrtf(t+1)*2;
        q[3]=s*.25f; q[0]=(r[2][1]-r[1][2])/s; q[1]=(r[0][2]-r[2][0])/s; q[2]=(r[1][0]-r[0][1])/s;
    } else {
        int i = r[1][1]>r[0][0] ? 1 : 0;
        if (r[2][2]>r[i][i]) i=2;
        int j=(i+1)%3, k=(i+2)%3;
        float s=sqrtf(1+r[i][i]-r[j][j]-r[k][k])*2;
        q[i]=s*.25f; q[j]=(r[j][i]+r[i][j])/s; q[k]=(r[k][i]+r[i][k])/s; q[3]=(r[k][j]-r[j][k])/s;
    }
    float n=0; for (int i=0;i<4;++i) n+=q[i]*q[i];
    if (!std::isfinite(n) || n<1e-6f) return false;
    n=1/sqrtf(n); for (int i=0;i<4;++i) q[i]*=n;
    return true;
}

float AnimTime(CGhoul2Info* model, const char* bone, int anim, const gentity_t& owner = g_entities[0]) {
    const int index=owner.client->clientInfo.animFileIndex;
    if (index<0 || index>=level.numKnownAnimFileSets || anim<0 || anim>=MAX_ANIMATIONS) return -1;
    float current=0, speed=0; int start=0,end=0,flags=0;
    if (!gi.G2API_GetBoneAnim(model,bone,cg.time,&current,&start,&end,&flags,&speed,nullptr)) return -1;
    const animation_t& a=level.knownAnimFileSets[index].animations[anim];
    if (current<a.firstFrame-.01f || current>a.firstFrame+a.numFrames) return -1;
    return (current-a.firstFrame)*abs(a.frameLerp)*.001f;
}

void Publish(const kja_pose_block_v2& out, int slot = 0) {
    kja_pose_block_v2& dst=shared->entities[slot];
    uint32_t seq=dst.seq;
    if (seq&1) ++seq;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq),seq+1);
    memcpy(reinterpret_cast<char*>(&dst)+4,reinterpret_cast<const char*>(&out)+4,sizeof(out)-4);
    if(slot==0)kja_pose_resume::stamp(*shared, captured ? captureInput : currentInput);
    dst.reserved[0]=FootstepWord(slot); // FOOTSTEP01 v002 (restore): every publish of this slot carries its counter (writers zero it)
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq),seq+2);
}
// ENEMY01: same bone math as the player (KJA_PublishPose), on an owned NPC's own Ghoul2 instance and capture.
bool NpcBones(gentity_t& ent, NpcPose& n, float units, const float* drawOrigin, kja_pose_block_v2& out) {
    if (!ent.client || ent.playerModel<0 || ent.playerModel>=ent.ghoul2.size()) return false;
    CGhoul2Info* model=&ent.ghoul2[ent.playerModel];
    char* animName=nullptr;
    if (!gi.G2API_GetAnimFileName(model,&animName) || !animName) return false;
    if (model!=n.model || model->aHeader!=n.header || strcmp(n.file,model->mFileName)) {
        if (n.model) { ++n.generation; if (!n.generation) ++n.generation; }
        n.model=model; n.header=model->aHeader; Q_strncpyz(n.file,model->mFileName,sizeof(n.file));
        char path[MAX_QPATH]; Com_sprintf(path,sizeof(path),"%s.gla",animName);
        n.crc=AssetCrc(path); // M1FIX B2 (Claude 2026-10-05): cached; a regrant no longer re-reads/CRCs the GLA
        gi.Printf("KJA: npc pose source id=%08x %s crc=%08x generation=%u\n",n.id,path,n.crc,n.generation);
    }
    out.entity_generation=n.generation; out.source_asset_crc=n.crc;
    mdxaBone_t joints[KJA_POSE_BONE_COUNT_V001];
    if (!n.crc || !gi.G2API_GetRenderPose(ent.ghoul2,ent.playerModel,KJA_POSE_BONE_COUNT_V001,
        kja_pose_bone_names_v001,joints,cg.time,n.scale)) return false;
    out.legs_time_s=AnimTime(model,"model_root",out.legs_anim,ent);
    out.torso_time_s=AnimTime(model,"lower_lumbar",out.torso_anim,ent);
    if (out.torso_time_s<0 && out.torso_anim==out.legs_anim) out.torso_time_s=out.legs_time_s;
    const float c=cosf(out.body_yaw_k2),s=sinf(out.body_yaw_k2);
    for (int b=0;b<KJA_POSE_BONE_COUNT_V001;++b) {
        float world[3][4]={};
        for (int r=0;r<3;++r) for (int col=0;col<4;++col) {
            for (int k=0;k<3;++k) world[r][col]+=n.axis[k][r]*joints[b].matrix[k][col];
            if (col==3) world[r][col]=(world[r][col]+drawOrigin[r])/units-out.feet_k2[r];
        }
        float rot[3][3];
        for (int k=0;k<3;++k) {
            rot[0][k]=c*world[0][k]+s*world[1][k]; rot[1][k]=-s*world[0][k]+c*world[1][k]; rot[2][k]=world[2][k];
        }
        auto& bone=out.bones[b];
        bone.p_m[0]=c*world[0][3]+s*world[1][3]; bone.p_m[1]=-s*world[0][3]+c*world[1][3]; bone.p_m[2]=world[2][3];
        if (!Rotation(rot,bone.q_xyzw)) return false;
        for (float v:bone.p_m) if (!std::isfinite(v)) return false;
    }
    out.valid_mask_lo=0xffffffffu; out.valid_mask_hi=(1u<<(KJA_POSE_BONE_COUNT_V001-32))-1;
    return true;
}
}

// FOOTSTEP01 v002 (restore of v001): CG_PlayerFootsteps runs for the player and every humanoid in the same CG_Player pass that
// captures the pose (cg_players.cpp); only the player and owned NPC slots are counted, the next Publish of that slot carries the count.
static void FootstepCount(int number, uint32_t kind) {
    FootstepCvars();
    if (!footEvents->integer || kind == kja_footstep::K_NONE) return;
    int slot = 0;
    if (number != 0) { const int npc = KJA_NpcSlotOfNumber(number); if (npc < 0) return; slot = npc + 1; }
    if (slot >= KJA_POSE_MAX_ENTITIES) return;
    kja_footstep::note(footCounters[slot], kind);
}
void KJA_FootstepEvent(int entityNumber, int jaFootstepType) { FootstepCount(entityNumber, kja_footstep::from_ja(jaFootstepType)); }
void KJA_FootstepLand(int entityNumber) {
    FootstepCvars();
    if (footLand->integer) FootstepCount(entityNumber, kja_footstep::K_LAND);
}

void KJA_PoseClose() {
    if (shared) UnmapViewOfFile(shared);
    if (poseHandle) CloseHandle(poseHandle);
    shared=nullptr; poseHandle=NULL; initialized=false; failed=false; captured=false;
    currentInput={};captureInput={};captureModel=nullptr;captureHeader=nullptr;
    lastModel=nullptr; lastHeader=nullptr; assetCrc=0;
    crcCount=0; // M1FIX B2 (Claude 2026-10-05): drop the GLA crc cache with the stream
}

void KJA_PoseOpen() {
    if (failed) return;
    const char* error=nullptr;
    if (!poseHandle) {
        char name[128]; kja::mappingName(name,KJA_POSE_SHM_NAME);
        poseHandle=CreateFileMappingA(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,sizeof(kja_pose_shared_v2),name);
        const bool created=poseHandle && GetLastError()!=ERROR_ALREADY_EXISTS;
        if (!poseHandle) error="CreateFileMapping failed";
        else {
            shared=static_cast<kja_pose_shared_v2*>(MapViewOfFile(poseHandle,FILE_MAP_ALL_ACCESS,0,0,sizeof(kja_pose_shared_v2)));
            if (!shared) error="mapping too small or inaccessible";
            else if (created) {
                shared->version=KJA_POSE_VERSION; shared->total_size=sizeof(*shared); shared->entity_count=1;
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&shared->magic),KJA_POSE_MAGIC);
            }
        }
        openedAt=kja::now();
    }
    if (!error) {
        MemoryBarrier();
        if (!shared->magic && kja::now()-openedAt<kja::frequency()/4) return;
        if (shared->magic!=KJA_POSE_MAGIC || shared->version!=KJA_POSE_VERSION
            || shared->total_size!=sizeof(*shared) || shared->entity_count>KJA_POSE_MAX_ENTITIES)
            error="magic/version/total_size/entity_count mismatch";
    }
    if (error) {
        gi.Printf("KJA: pose stream disabled: %s (v1 remains active)\n",error);
        KJA_PoseClose(); failed=true; return;
    }
    if (!initialized) {
        epoch=shared->entities[0].ownership_epoch;
        generation=shared->entities[0].entity_generation+1;
        if (!generation) ++generation;
        if (!shared->entity_count) InterlockedExchange(reinterpret_cast<volatile LONG*>(&shared->entity_count),1);
        // M1FIX B2 (Claude 2026-10-05): prime the shared humanoid GLA at map start (the SP game DLL reloads per map), so the
        // player source and every later NPC grant are crc cache hits instead of a mid-fight 11.8 MB read.
        AssetCrc("models/players/_humanoid/_humanoid.gla");
        initialized=true;
        gi.Printf("KJA: pose v2 ready, schema=%08x, bones=%d\n",KJA_POSE_SCHEMA_V001,KJA_POSE_BONE_COUNT_V001);
    }
}

void KJA_PoseOwner(uint32_t next) {
    if(owner!=next){
        if(owner==KJA_OWNER_JA)++epoch;
        captured=false;
        gi.Printf("POSERESUME159 peer_owner old=%u next=%u epoch=%u gen=%u prior_host=%u\n",
                  owner,next,epoch,generation,currentInput.host_frame);
    }
    owner=next;
}

void KJA_PoseInput159(const kja_k2_block& input,uint32_t actor,bool bound) {
    const bool eligible=initialized && !failed && bound && owner==KJA_OWNER_JA;
    const bool rekey=eligible && kja_pose_resume::needs_renewal(input.flags,epoch);
    const uint32_t version=eligible ? kja_pose_resume::tag : 0;
    if(rekey || currentInput.actor!=actor || currentInput.version!=version ||
       ((currentInput.flags^input.flags)&kja_pose_resume::request_mask)){
        if(rekey)++epoch;
        captured=false;
        gi.Printf("POSERESUME159 peer_input host=%u qpc=%llu actor=%08x wire_owner=%u effective=%u bound=%u flags=%08x rekey=%u epoch=%u gen=%u\n",
                  input.frame,input.qpc,actor,input.player_owner,owner,unsigned(eligible),input.flags,
                  unsigned(rekey),epoch,generation);
    }
    currentInput={version,input.frame,input.qpc,actor,input.flags};
}

void KJA_PoseBeginFrame() { captured=false; for (auto& n : npcPoses) n.captured=false; }

void KJA_PosePlayerEntity(const centity_t* cent, const refEntity_t& entity) {
    if (!shared || !initialized) return;
    if (cent->currentState.number!=0) {   // ENEMY01: CG_Player runs for every humanoid; keep owned NPCs only
        const int slot=KJA_NpcSlotOfNumber(cent->currentState.number);
        if (slot<0) return;
        NpcPose& n=npcPoses[slot];
        VectorCopy(entity.origin,n.origin);
        for (int i=0;i<3;++i) VectorCopy(entity.axis[i],n.axis[i]);
        VectorCopy(entity.modelScale,n.scale);
        n.captured=true;
        return;
    }
    VectorCopy(entity.origin,entityOrigin);
    for (int i=0;i<3;++i) VectorCopy(entity.axis[i],entityAxis[i]);
    VectorCopy(entity.modelScale,entityScale);
    auto& player=g_entities[0];
    captured=false;
    if(player.playerModel<0 || player.playerModel>=player.ghoul2.size())return;
    captureModel=&player.ghoul2[player.playerModel];
    captureHeader=captureModel->aHeader;
    Q_strncpyz(captureFile,captureModel->mFileName,sizeof(captureFile));
    captureInput=currentInput;
    captured=true;
    // Opt-in cheat fixture: neutralize aim/facial overrides and pin a GLA frame on
    // the ACTUAL player renderer instance, solely for offline decoder parity.
    if (!testEnabled) {
        testEnabled=gi.cvar("kja_pose_test","0",CVAR_CHEAT);
        testAnim=gi.cvar("kja_pose_test_anim","0",CVAR_CHEAT);
        testFrame=gi.cvar("kja_pose_test_frame","0",CVAR_CHEAT);
    }
    if (!testEnabled->integer || !g_cheats->integer) return;
    gentity_t& ent=*cent->gent;
    const int a=testAnim->integer, index=ent.client->clientInfo.animFileIndex;
    if (a<0 || a>=MAX_ANIMATIONS || index<0 || index>=level.numKnownAnimFileSets) return;
    const animation_t& clip=level.knownAnimFileSets[index].animations[a];
    const float f=testFrame->value;
    if (!std::isfinite(f) || f<0 || f>=clip.numFrames) return;
    CGhoul2Info& model=ent.ghoul2[ent.playerModel];
    // Keep bone-list indices alive: game code caches root/lumbar/head handles.
    for (auto& bone : model.mBlist) bone.flags &= ~(BONE_ANIM_TOTAL|BONE_ANGLES_TOTAL);
    const int sample=clip.firstFrame+int(f);
    gi.G2API_SetBoneAnim(&model,"model_root",sample,sample+1,
        BONE_ANIM_OVERRIDE_FREEZE,1,cg.time,float(sample),0);
    ent.client->ps.legsAnim=ent.client->ps.torsoAnim=a;
    cg.predicted_player_state.legsAnim=cg.predicted_player_state.torsoAnim=a;
    model.mSkelFrameNum=0;
}

float KJA_MeshRideDropRW13N(int now_ms,bool third); // RIDEWALK13N v001: third-person K2 body drop (JA unit 185, kja_mesh_surface_game_MESHCOLL02_v001.inl)
void KJA_PublishPose(const kja_ja_block& view, float units, bool owned) {
    if (!shared || !initialized || failed) return;
    kja_pose_block_v2 out={};
    out.frame=view.frame; out.qpc=view.qpc; out.payload_bytes=sizeof(out);
    out.entity_generation=generation; out.skeleton_schema=KJA_POSE_SCHEMA_V001;
    out.ownership_epoch=epoch; out.bone_count=KJA_POSE_BONE_COUNT_V001;
    out.legs_anim=view.legs_anim; out.torso_anim=view.torso_anim;
    out.legs_time_s=out.torso_time_s=-1;
    out.feet_k2[0]=view.feet_k2.x; out.feet_k2[1]=view.feet_k2.y; out.feet_k2[2]=view.feet_k2.z;
    out.body_yaw_k2=view.body_yaw_k2;
    // Publish an invalid heartbeat/epoch on handback; no bone extraction or
    // valid pose stream while K2 is in dialogue, even if a render pose was cached.
    if(!owned || owner!=KJA_OWNER_JA || currentInput.version!=kja_pose_resume::tag){
        Publish(out);return;
    }
    out.flags=KJA_POSE_JA_OWNED;
    out.reserved[1]=KJA_MdMobilityWordMOBFX13M(); // MOBFX13M: sprint/dash word on owned publishes only (0 = kja_md_fx_word off)
    gentity_t& ent=g_entities[0];
    if (!captured || ent.playerModel<0 || ent.playerModel>=ent.ghoul2.size()) { Publish(out); return; }
    CGhoul2Info* model=&ent.ghoul2[ent.playerModel];
    char* animName=nullptr;
    if (!gi.G2API_GetAnimFileName(model,&animName) || !animName) { Publish(out); return; }
    if(model!=captureModel || model->aHeader!=captureHeader ||
       strcmp(captureFile,model->mFileName)){Publish(out);return;}
    if (model!=lastModel || model->aHeader!=lastHeader || strcmp(lastFile,model->mFileName)) {
        if (lastModel) ++generation;
        lastModel=model; lastHeader=model->aHeader; Q_strncpyz(lastFile,model->mFileName,sizeof(lastFile));
        char path[MAX_QPATH]; Com_sprintf(path,sizeof(path),"%s.gla",animName);
        assetCrc=AssetCrc(path); // M1FIX B2 (Claude 2026-10-05): cached; read+CRC only on a cache miss
        gi.Printf("KJA: pose source %s crc=%08x generation=%u\n",path,assetCrc,generation);
    }
    out.entity_generation=generation; out.source_asset_crc=assetCrc;
    mdxaBone_t joints[KJA_POSE_BONE_COUNT_V001];
    if (!assetCrc || !gi.G2API_GetRenderPose(ent.ghoul2,ent.playerModel,KJA_POSE_BONE_COUNT_V001,
        kja_pose_bone_names_v001,joints,cg.time,entityScale)) { Publish(out); return; }
    out.legs_time_s=AnimTime(model,"model_root",view.legs_anim);
    out.torso_time_s=AnimTime(model,"lower_lumbar",view.torso_anim);
    // No independent lumbar animation means it inherits the root clock.
    if (out.torso_time_s<0 && view.torso_anim==view.legs_anim) out.torso_time_s=out.legs_time_s;
    const float c=cosf(view.body_yaw_k2),s=sinf(view.body_yaw_k2);
    const float rw13nDrop=KJA_MeshRideDropRW13N(cg.time,(view.flags&KJA_JA_THIRD_PERSON)!=0); // RIDEWALK13N: bones lowered; feet_k2 unchanged
    for (int b=0;b<KJA_POSE_BONE_COUNT_V001;++b) {
        float world[3][4]={};
        for (int r=0;r<3;++r) for (int col=0;col<4;++col) {
            for (int k=0;k<3;++k) world[r][col]+=entityAxis[k][r]*joints[b].matrix[k][col];
            if (col==3) world[r][col]=(world[r][col]+entityOrigin[r])/units-out.feet_k2[r]-(r==2?rw13nDrop:0.f); // RIDEWALK13N
        }
        float rot[3][3];
        for (int k=0;k<3;++k) {
            rot[0][k]=c*world[0][k]+s*world[1][k]; rot[1][k]=-s*world[0][k]+c*world[1][k]; rot[2][k]=world[2][k];
        }
        auto& bone=out.bones[b];
        bone.p_m[0]=c*world[0][3]+s*world[1][3]; bone.p_m[1]=-s*world[0][3]+c*world[1][3]; bone.p_m[2]=world[2][3];
        if (!Rotation(rot,bone.q_xyzw)) { Publish(out); return; }
        for (float p:bone.p_m) if (!std::isfinite(p)) { Publish(out); return; }
    }
    { // SABERFP03 v001: keep the cervical joint for the first-person eye (looked up by name once; absent = never valid)
        static int cervical=-2;
        if (cervical==-2) { cervical=-1; for (int b=0;b<KJA_POSE_BONE_COUNT_V001;++b) if (!strcmp(kja_pose_bone_names_v001[b],"cervical")) cervical=b; }
        if (cervical>=0) { neckSABERFP03.valid=true; neckSABERFP03.frame=out.frame; for (int k=0;k<3;++k) neckSABERFP03.p[k]=out.bones[cervical].p_m[k]; }
    }
    out.valid_mask_lo=0xffffffffu; out.valid_mask_hi=(1u<<(KJA_POSE_BONE_COUNT_V001-32))-1;
    out.flags|=KJA_POSE_VALID|KJA_POSE_FULL;
    Publish(out);
}

// SABERFP03 v001: see neckSABERFP03. The caller checks the frame for freshness.
bool KJA_PoseNeckSABERFP03(float p_m[3], uint32_t& frame) {
    if (!neckSABERFP03.valid) return false;
    for (int k=0;k<3;++k) p_m[k]=neckSABERFP03.p[k];
    frame=neckSABERFP03.frame; return true;
}

// ENEMY01 v002 (design 4.3 / 6.10): owned NPC slots 1..7. Writes k2_object_id and ownership_epoch from the grant, a
// per-slot entity_generation (bumped when the JA model changes or the slot is reused) and the same frame/qpc as the
// player slot and the npc status record. A slot that was used and is no longer owned is published invalid once.
bool KJA_GripDrawOrigin(int,const gentity_t*,uint32_t,uint32_t,float*);
void KJA_PublishNpcPoses(float units, uint32_t frame, uint64_t qpc) {
    const bool poseOk=shared && initialized && !failed && std::isfinite(units) && units>0;
    for (int slot=0; slot<int(KJA_NPC_SLOTS) && slot+1<KJA_POSE_MAX_ENTITIES; ++slot) {
        NpcPose& n=npcPoses[slot];
        kja_npc_pose_info info={};
        if (!KJA_NpcPoseInfo(slot,info)) {
            if (n.used && poseOk) {
                kja_pose_block_v2 out={};
                out.frame=frame; out.qpc=qpc; out.payload_bytes=sizeof(out); out.k2_object_id=n.id;
                out.entity_generation=n.generation; out.skeleton_schema=KJA_POSE_SCHEMA_V001; out.ownership_epoch=n.epoch;
                out.legs_time_s=out.torso_time_s=-1;
                Publish(out,slot+1);
            }
            n.used=false; continue;
        }
        gentity_t& ent=*info.ent;
        if (!n.used || n.id!=info.id || n.epoch!=info.epoch) {
            n.used=true; n.id=info.id; n.epoch=info.epoch; ++n.generation; if (!n.generation) ++n.generation;
            n.model=nullptr; n.header=nullptr; n.file[0]=0; n.crc=0; // M1FIX B2 (Claude 2026-10-05): NpcBones re-entry is now a crc cache hit
        }
        // Every physics/pose-source transition reaches this publication seam.
        kja_groundclip13q_ja::body(&ent,info.id,"publish_server");
        float feet[3], yaw, tracedOrigin[3];
        const bool carried = KJA_GripDrawOrigin(slot,&ent,info.id,info.epoch,tracedOrigin);
        const float* drawOrigin = carried ? tracedOrigin : n.origin;
        // Claude 2026-10-04 (live): a fresh NPC's render origin can lag at (0,0,0); trust the server origin then.
        if (n.captured && DistanceSquared(n.origin,ent.currentOrigin)>(2.f*units)*(2.f*units)) n.captured=false;
        if (n.captured) {
            // Raise the captured origin AND its feet frame together; changing only
            // feet would be cancelled by NpcBones' world-to-feet subtraction.
            if (!carried) kja_groundclip13q_ja::raise(&ent,info.id,n.origin,"publish_render");
            yaw=atan2f(n.axis[0][1],n.axis[0][0]);
            feet[0]=drawOrigin[0]/units; feet[1]=drawOrigin[1]/units; feet[2]=(drawOrigin[2]+ent.mins[2])/units;
        } else {
            yaw=ent.client->ps.legsYaw*float(M_PI)/180.f;
            feet[0]=ent.currentOrigin[0]/units; feet[1]=ent.currentOrigin[1]/units; feet[2]=(ent.currentOrigin[2]+ent.mins[2])/units;
        }
        bool valid=false;
        if (poseOk) {
            kja_pose_block_v2 out={};
            out.frame=frame; out.qpc=qpc; out.payload_bytes=sizeof(out); out.k2_object_id=info.id;
            out.entity_generation=n.generation; out.skeleton_schema=KJA_POSE_SCHEMA_V001; out.ownership_epoch=info.epoch;
            out.bone_count=KJA_POSE_BONE_COUNT_V001; out.flags=KJA_POSE_JA_OWNED;
            out.legs_anim=ent.client->ps.legsAnim; out.torso_anim=ent.client->ps.torsoAnim; out.legs_time_s=out.torso_time_s=-1;
            out.feet_k2[0]=feet[0]; out.feet_k2[1]=feet[1]; out.feet_k2[2]=feet[2]; out.body_yaw_k2=yaw;
            // An old K2 reads only entities[0] and accepts entity_count 1..8 (pose_core_v004.h:58).
            if (shared->entity_count<KJA_POSE_MAX_ENTITIES)
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&shared->entity_count),KJA_POSE_MAX_ENTITIES);
            if (n.captured && NpcBones(ent,n,units,drawOrigin,out)) { out.flags|=KJA_POSE_VALID|KJA_POSE_FULL; valid=true; }
            else { memset(out.bones,0,sizeof(out.bones)); out.valid_mask_lo=out.valid_mask_hi=0; }
            Publish(out,slot+1);
        }
        KJA_NpcPosePublished(slot,feet,yaw,valid,frame,qpc);
    }
}

// DUELFX02: value-only player pose generation/ownership identity.
bool KJA_DuelFxPoseIdentity(uint32_t& g,uint32_t& e){g=generation;e=epoch+1u;return initialized&&!failed&&shared&&owner==KJA_OWNER_JA&&g&&e;}
