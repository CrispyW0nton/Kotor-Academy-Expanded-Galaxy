// GPL-2.0-only. CAMFIX13P v001; CG_Trace/ClipMoveToEntities derived from the local OpenJK base.
// Included after CG_Trace in cg_predict.cpp so its private solid list remains authoritative.
#include "kja_camfix_core_CAMFIX13P_v001.h"
extern bool KJA_CamFix13pWorldOnly();
extern void KJA_CamFix13pActorSkip();
extern void KJA_CamFix13pWorldHit();
void CG_CamFix13pTrace(trace_t* tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
                       const vec3_t end, int skipNumber, int mask) {
    if(!KJA_CamFix13pWorldOnly()){CG_Trace(tr,start,mins,maxs,end,skipNumber,mask);return;}
    int i,x,zd,zu; trace_t trace; entityState_t* ent; clipHandle_t cmodel;
    vec3_t bmins,bmaxs,origin,angles; centity_t* cent;
    cgi_CM_BoxTrace(tr,start,end,mins,maxs,0,mask);
    tr->entityNum=tr->fraction!=1.f?ENTITYNUM_WORLD:ENTITYNUM_NONE;
	for ( i = 0 ; i < cg_numSolidEntities ; i++ ) {
		cent = cg_solidEntities[ i ];
		ent = &cent->currentState;

		if ( ent->number == skipNumber ) {
			continue;
		}

		if ( ent->eType == ET_PUSH_TRIGGER ) {
			continue;
		}
		if ( ent->eType == ET_TELEPORT_TRIGGER ) {
			continue;
		}

		if ( ent->solid == SOLID_BMODEL ) {
			// special value for bmodel
			cmodel = cgi_CM_InlineModel( ent->modelindex );
			VectorCopy( cent->lerpAngles, angles );

			//Hmm... this would cause traces against brush movers to snap at 20fps (as with the third person camera)...
			//Let's use the lerpOrigin for now and see if it breaks anything...
			//EvaluateTrajectory( &cent->currentState.pos, cg.snap->serverTime, origin );
			VectorCopy( cent->lerpOrigin, origin );

		} else {
			// encoded bbox
			x = (ent->solid & 255);
			zd = ((ent->solid>>8) & 255);
			zu = ((ent->solid>>16) & 255) - 32;

			bmins[0] = bmins[1] = -x;
			bmaxs[0] = bmaxs[1] = x;
			bmins[2] = -zd;
			bmaxs[2] = zu;

			cmodel = cgi_CM_TempBoxModel( bmins, bmaxs );//, cent->gent->contents );
			VectorCopy( vec3_origin, angles );
			VectorCopy( cent->lerpOrigin, origin );
		}


		cgi_CM_TransformedBoxTrace ( &trace, start, end,
			mins, maxs, cmodel,  mask, origin, angles);

        if(kja_camfix13p::actor(cent->gent && cent->gent->client, ent->eType, ET_PLAYER, ET_PLAYER)  /* Claude 13p: SP JA has no ET_NPC; NPCs are ET_PLAYER with a client */) {
            if(trace.startsolid || trace.allsolid || trace.fraction < 1.f) KJA_CamFix13pActorSkip();
            continue; // only the camera query skips; player movement and combat still use CG_Trace
        }

		if (trace.allsolid || trace.fraction < tr->fraction) {
			trace.entityNum = ent->number;
			*tr = trace;
		} else if (trace.startsolid) {
			tr->startsolid = qtrue;
		}
		if ( tr->allsolid ) {
            KJA_CamFix13pWorldHit();
			return;
		}
	}
    if(tr->startsolid || tr->allsolid || tr->fraction < 1.f) KJA_CamFix13pWorldHit();
}
