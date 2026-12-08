/*
===========================================================================
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

#include "g_local.h"
#include "b_local.h"
#include "g_functions.h"
#include "wp_saber.h"
#include "w_local.h"

#ifdef KJA_BRIDGE
#include "../kja/kja_combat_CB01_v001.h"
#include "../kja/kja_vfx_VFX01_v001.h"
#endif

namespace {
void RepeaterPrimaryProjectile(gentity_t* missile,int damage){
    missile->classname="repeater_proj";
    missile->s.weapon=WP_REPEATER;
    missile->damage=damage;
    missile->dflags=DAMAGE_DEATH_KNOCKBACK;
    missile->methodOfDeath=MOD_REPEATER;
    missile->clipmask=MASK_SHOT|CONTENTS_LIGHTSABER;
    missile->bounceCount=8;
}

void RepeaterAltProjectile(gentity_t* missile,int damage){
    missile->classname="repeater_alt_proj";
    missile->s.weapon=WP_REPEATER;
    missile->mass=10;
    VectorSet(missile->maxs,REPEATER_ALT_SIZE,REPEATER_ALT_SIZE,REPEATER_ALT_SIZE);
    VectorScale(missile->maxs,-1,missile->mins);
    missile->s.pos.trType=TR_GRAVITY;
    missile->s.pos.trDelta[2]+=40.f;
    missile->damage=damage;
    missile->dflags=DAMAGE_DEATH_KNOCKBACK;
    missile->methodOfDeath=MOD_REPEATER_ALT;
    missile->splashMethodOfDeath=MOD_REPEATER_ALT;
    missile->clipmask=MASK_SHOT|CONTENTS_LIGHTSABER;
    missile->splashDamage=weaponData[WP_REPEATER].altSplashDamage;
    missile->splashRadius=weaponData[WP_REPEATER].altSplashRadius;
    missile->bounceCount=8;
}
}

#ifdef KJA_BRIDGE
bool KJA_TankProjectile(const gentity_t* missile){
    return missile&&missile->s.weapon==WP_REPEATER&&missile->classname&&
        !Q_stricmp(missile->classname,missile->alt_fire?"kja_tank_bomb":"kja_tank_bolt");
}

gentity_t* WP_TankRepeater(gentity_t* owner,vec3_t muzzlePoint,vec3_t velocity,
                          const float* landing,unsigned hand,int life){
    if(!owner||!owner->client)return nullptr;
    const bool bomb=landing!=nullptr;
    vec3_t direction;
    VectorCopy(velocity,direction);
    const float speed=bomb?VectorNormalize(direction):float(REPEATER_VELOCITY);
    if(speed<=0.f)return nullptr;
    auto* missile=KJA_CreateTankMissile(muzzlePoint,direction,speed,life,owner,bomb?qtrue:qfalse);
    if(bomb){
        RepeaterAltProjectile(missile,0);
        VectorCopy(velocity,missile->s.pos.trDelta); // the preflight already included the loft
        missile->classname="kja_tank_bomb";
        missile->clipmask=MASK_SOLID; // airburst must not be triggered by a saber or a companion
        missile->splashDamage=0; // CREATURE02 owns the roll and the only damage path
    }else{
        RepeaterPrimaryProjectile(missile,0);
        missile->classname="kja_tank_bolt";
    }
    gi.linkentity(missile);
    KJA_CombatShot(missile,owner);
    if(!KJA_VfxTankCreated(missile,landing,hand)){
        G_FreeEntity(missile);
        return nullptr;
    }
    const auto& asset=weaponData[WP_REPEATER];
    const char* flash=bomb&&asset.mAltMuzzleEffect[0]?asset.mAltMuzzleEffect:asset.mMuzzleEffect;
    if(*flash)G_PlayEffect(flash,muzzlePoint,direction);
    G_SoundOnEnt(missile,CHAN_KJA_TANK_REPEATER,bomb?
        "sound/weapons/repeater/alt_fire.mp3":"sound/weapons/repeater/fire.wav");
    return missile;
}
#endif

//-------------------
//	Heavy Repeater
//-------------------

//---------------------------------------------------------
static void WP_RepeaterMainFire( gentity_t *ent, vec3_t dir )
//---------------------------------------------------------
{
	vec3_t	start;
	int		damage	= weaponData[WP_REPEATER].damage;

	VectorCopy( muzzle, start );
	WP_TraceSetStart( ent, start, vec3_origin, vec3_origin );//make sure our start point isn't on the other side of a wall

	WP_MissileTargetHint(ent, start, dir);

	gentity_t *missile = CreateMissile( start, dir, REPEATER_VELOCITY, 10000, ent );

	// Do the damages
	if ( ent->s.number != 0 )
	{
		if ( g_spskill->integer == 0 )
		{
			damage = REPEATER_NPC_DAMAGE_EASY;
		}
		else if ( g_spskill->integer == 1 )
		{
			damage = REPEATER_NPC_DAMAGE_NORMAL;
		}
		else
		{
			damage = REPEATER_NPC_DAMAGE_HARD;
		}
	}

//	if ( ent->client && ent->client->ps.powerups[PW_WEAPON_OVERCHARGE] > 0 && ent->client->ps.powerups[PW_WEAPON_OVERCHARGE] > cg.time )
//	{
//		// in overcharge mode, so doing double damage
//		missile->flags |= FL_OVERCHARGED;
//		damage *= 2;
//	}

	RepeaterPrimaryProjectile(missile,damage);
}

//---------------------------------------------------------
static void WP_RepeaterAltFire( gentity_t *ent )
//---------------------------------------------------------
{
	vec3_t	start;
	int		damage	= weaponData[WP_REPEATER].altDamage;
	gentity_t *missile = NULL;

	VectorCopy( muzzle, start );
	WP_TraceSetStart( ent, start, vec3_origin, vec3_origin );//make sure our start point isn't on the other side of a wall

	if ( ent->client && ent->client->NPC_class == CLASS_GALAKMECH )
	{
		missile = CreateMissile( start, ent->client->hiddenDir, ent->client->hiddenDist, 10000, ent, qtrue );
	}
	else
	{
		WP_MissileTargetHint(ent, start, forwardVec);
		missile = CreateMissile( start, forwardVec, REPEATER_ALT_VELOCITY, 10000, ent, qtrue );
	}

	// Do the damages
	if ( ent->s.number != 0 )
	{
		if ( g_spskill->integer == 0 )
		{
			damage = REPEATER_ALT_NPC_DAMAGE_EASY;
		}
		else if ( g_spskill->integer == 1 )
		{
			damage = REPEATER_ALT_NPC_DAMAGE_NORMAL;
		}
		else
		{
			damage = REPEATER_ALT_NPC_DAMAGE_HARD;
		}
	}

	RepeaterAltProjectile(missile,damage);
}

//---------------------------------------------------------
void WP_FireRepeater( gentity_t *ent, qboolean alt_fire )
//---------------------------------------------------------
{
#ifdef KJA_BRIDGE
    extern float KJA_Blaster13LSpread(gentity_t*,float);
    const float bl13Spread=KJA_Blaster13LSpread(ent,1.f);
#else
    const float bl13Spread=1.f;
#endif

	vec3_t	dir, angs;

	vectoangles( forwardVec, angs );

	if ( alt_fire )
	{
		WP_RepeaterAltFire( ent );
	}
	else
	{
		if ( !(ent->client->ps.forcePowersActive&(1<<FP_SEE))
			|| ent->client->ps.forcePowerLevel[FP_SEE] < FORCE_LEVEL_2 )
		{//force sight 2+ gives perfect aim
			//FIXME: maybe force sight level 3 autoaims some?
			// Troopers use their aim values as well as the gun's inherent inaccuracy
			// so check for all classes of stormtroopers and anyone else that has aim error
			if ( ent->client && ent->NPC &&
				( ent->client->NPC_class == CLASS_STORMTROOPER ||
				  ent->client->NPC_class == CLASS_SWAMPTROOPER ||
				  ent->client->NPC_class == CLASS_SHADOWTROOPER ) )
			{
				angs[PITCH] += ( (Q_flrand(-1.0f, 1.0f) * bl13Spread) * (REPEATER_NPC_SPREAD+(6-ent->NPC->currentAim)*0.25f) );
				angs[YAW]	+= ( (Q_flrand(-1.0f, 1.0f) * bl13Spread) * (REPEATER_NPC_SPREAD+(6-ent->NPC->currentAim)*0.25f) );
			}
			else
			{
				// add some slop to the alt-fire direction
				angs[PITCH] += (Q_flrand(-1.0f, 1.0f) * bl13Spread) * REPEATER_SPREAD;
				angs[YAW]	+= (Q_flrand(-1.0f, 1.0f) * bl13Spread) * REPEATER_SPREAD;
			}
		}

		AngleVectors( angs, dir, NULL, NULL );

		// FIXME: if temp_org does not have clear trace to inside the bbox, don't shoot!
		WP_RepeaterMainFire( ent, dir );
	}
}