/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (c) ZeniMax Media Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * =======================================================================
 *
 * Miscellaneos entities, functs and functions.
 *
 * =======================================================================
 */

#include "header/local.h"

#define SPAWNFLAG_POINT_COMBAT_HOLD 1
#define SPAWNFLAG_WALL_TRIGGER_SPAWN 1
#define SPAWNFLAG_WALL_TOGGLE 2
#define SPAWNFLAG_WALL_START_ON 4
#define SPAWNFLAG_WALL_ANIMATED 8
#define SPAWNFLAG_WALL_ANIMATED_FAST 16
#include "monster/misc/player.h"

int debristhisframe;
int gibsthisframe;

/*
 * QUAKED func_group (0 0 0) ?
 * Used to group brushes together just for editor convenience.
 */

/* ===================================================== */

void
Use_Areaportal(edict_t *ent, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!ent)
	{
		return;
	}

	ent->count ^= 1; /* toggle state */
	gi.SetAreaPortalState(ent->style, ent->count);
}

/*
 * QUAKED func_areaportal (0 0 0) ?
 *
 * This is a non-visible object that divides the world into
 * areas that are seperated when this portal is not activated.
 * Usually enclosed in the middle of a door.
 */
void
SP_func_areaportal(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->use = Use_Areaportal;
	ent->count = 0; /* always start closed; */
}

/* ===================================================== */

static void
VelocityForDamage(int damage, vec3_t v)
{
	v[0] = 100.0 * crandom();
	v[1] = 100.0 * crandom();
	v[2] = 200.0 + 100.0 * random();

	if (damage < 50)
	{
		VectorScale(v, 0.7, v);
	}
	else
	{
		VectorScale(v, 1.2, v);
	}
}

void
ClipGibVelocity(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (ent->velocity[0] < -300)
	{
		ent->velocity[0] = -300;
	}
	else if (ent->velocity[0] > 300)
	{
		ent->velocity[0] = 300;
	}

	if (ent->velocity[1] < -300)
	{
		ent->velocity[1] = -300;
	}
	else if (ent->velocity[1] > 300)
	{
		ent->velocity[1] = 300;
	}

	if (ent->velocity[2] < 200)
	{
		ent->velocity[2] = 200; /* always some upwards */
	}
	else if (ent->velocity[2] > 500)
	{
		ent->velocity[2] = 500;
	}
}

/* ===================================================== */

void
gib_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->s.frame++;
	self->nextthink = level.time + FRAMETIME;

	if (self->s.frame == 10)
	{
		self->think = G_FreeEdict;
		self->nextthink = level.time + 8 + random() * 10;
	}
}

void
gib_touch(edict_t *self, edict_t *other /* unused */, const cplane_t *plane,
	const csurface_t *surf /* unused */)
{
	if (!self)
	{
		return;
	}

	if (!self->groundentity)
	{
		return;
	}

	self->touch = NULL;

	if (plane)
	{
		vec3_t normal_angles, right;

		gi.sound(self, CHAN_VOICE, gi.soundindex("misc/fhit3.wav"), 1, ATTN_NORM, 0);

		vectoangles(plane->normal, normal_angles);
		AngleVectors(normal_angles, NULL, right, NULL);
		vectoangles(right, self->s.angles);

		if (self->s.modelindex == sm_meat_index)
		{
			self->s.frame++;
			self->think = gib_think;
			self->nextthink = level.time + FRAMETIME;
		}
	}
}

void
gib_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker /* unused */,
	int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	G_FreeEdict(self);
}

edict_t * /* optech2: the gib, or NULL, so callers can place it */
ThrowGib(edict_t *self, const char *gibname, int damage, gibtype_t type)
{
	edict_t *gib;
	vec3_t vd;
	vec3_t origin;
	vec3_t size;
	float vscale;

	if (!self)
	{
		return NULL;
	}

	if (!gibname)
	{
		switch (type)
		{
			case GIB_NONE:
				/* no gib expected */
				return NULL;
			case GIB_ORGANIC:
				gibname = "models/objects/gibs/sm_meat/tris.md2";
				break;
			case GIB_METALLIC:
				gibname = "models/objects/gibs/sm_metal/tris.md2";
				break;
			default:
				/* unknow gib */
				return NULL;
		}
	}

	if (gibsthisframe >= MAX_GIBS)
	{
		return NULL;
	}

	gib = G_SpawnOptional();

	if (!gib)
	{
		return NULL;
	}

	gibsthisframe++;

	VectorScale(self->size, 0.5, size);
	VectorAdd(self->absmin, size, origin);
	gib->s.origin[0] = origin[0] + crandom() * size[0];
	gib->s.origin[1] = origin[1] + crandom() * size[1];
	gib->s.origin[2] = origin[2] + crandom() * size[2];
	VectorCopy(self->rrs.scale, gib->rrs.scale);

	gi.setmodel(gib, gibname);
	gib->solid = SOLID_BBOX;
	gib->svflags = SVF_DEADMONSTER;
	gib->s.effects |= EF_GIB;
	gib->flags |= FL_NO_KNOCKBACK;
	gib->takedamage = DAMAGE_YES;
	gib->die = gib_die;
	gib->health = 250;

	if (type == GIB_ORGANIC)
	{
		gib->movetype = MOVETYPE_TOSS;
		gib->touch = gib_touch;
		vscale = 0.5;
	}
	else
	{
		gib->movetype = MOVETYPE_BOUNCE;
		vscale = 1.0;
	}

	VelocityForDamage(damage, vd);
	VectorMA(self->velocity, vscale, vd, gib->velocity);
	ClipGibVelocity(gib);
	gib->avelocity[0] = random() * 600;
	gib->avelocity[1] = random() * 600;
	gib->avelocity[2] = random() * 600;

	gib->think = G_FreeEdict;
	gib->nextthink = level.time + 10 + random() * 10;
	gib->s.renderfx |= RF_IR_VISIBLE;

	/* optech2: a rigid body that tumbles and settles (g_physics) */
	G_PhysicsBody(gib, 3, 20, (type == GIB_ORGANIC) ? 0.1f : 0.4f);

	gi.linkentity(gib);

	return gib;
}

void
ThrowHead(edict_t *self, const char *gibname, int damage, gibtype_t type)
{
	vec3_t vd;
	float vscale;

	if (!self)
	{
		return;
	}

	if (!gibname)
	{
		switch (type)
		{
			case GIB_NONE:
				/* no gib expected */
				return;
			case GIB_ORGANIC:
				gibname = "models/objects/gibs/head2/tris.md2";
				break;
			case GIB_METALLIC:
				gibname = "models/objects/gibs/gear/tris.md2";
				break;
			default:
				/* unknow gib */
				return;
		}
	}

	self->s.skinnum = 0;
	self->s.frame = 0;
	VectorClear(self->mins);
	VectorClear(self->maxs);

	self->s.modelindex2 = 0;
	gi.setmodel(self, gibname);
	self->solid = SOLID_BBOX;
	self->s.effects |= EF_GIB;
	self->s.effects &= ~EF_FLIES;
	self->s.sound = 0;
	self->flags |= FL_NO_KNOCKBACK;
	self->svflags &= ~SVF_MONSTER;
	self->takedamage = DAMAGE_YES;
	self->targetname = NULL;
	self->die = gib_die;

	// The entity still has the monsters clipmaks.
	// Reset it to MASK_SHOT to be on the save side.
	// (MASK_SHOT is used by xatrix)
	self->clipmask = MASK_SHOT;

	if (type == GIB_ORGANIC)
	{
		self->movetype = MOVETYPE_TOSS;
		self->touch = gib_touch;
		vscale = 0.5;
	}
	else
	{
		self->movetype = MOVETYPE_BOUNCE;
		vscale = 1.0;
	}

	VelocityForDamage(damage, vd);
	VectorMA(self->velocity, vscale, vd, self->velocity);
	ClipGibVelocity(self);

	self->avelocity[YAW] = crandom() * 600;

	self->think = G_FreeEdict;
	self->nextthink = level.time + 10 + random() * 10;

	/* optech2: a rigid body that tumbles and settles (g_physics) */
	G_PhysicsBody(self, 6, 40, (type == GIB_ORGANIC) ? 0.1f : 0.4f);

	gi.linkentity(self);
}

void
ThrowGibACID(edict_t *self, const char *gibname, int damage, gibtype_t type)
{
	edict_t *gib;
	vec3_t vd;
	vec3_t origin;
	vec3_t size;
	float vscale;

	if (!self || !gibname)
	{
		return;
	}

	gibsthisframe++;

	if (gibsthisframe > MAX_GIBS)
	{
		return;
	}

	gib = G_Spawn();

	VectorScale(self->size, 0.5, size);
	VectorAdd(self->absmin, size, origin);
	gib->s.origin[0] = origin[0] + crandom() * size[0];
	gib->s.origin[1] = origin[1] + crandom() * size[1];
	gib->s.origin[2] = origin[2] + crandom() * size[2];

	/* gi.setmodel (gib, gibname); */
	gib->s.modelindex = gi.modelindex(gibname);

	gib->clipmask = MASK_SHOT;
	gib->solid = SOLID_BBOX;

	gib->s.effects |= EF_GREENGIB;
	/* note to self check this */
	gib->s.renderfx |= RF_FULLBRIGHT;
	gib->flags |= FL_NO_KNOCKBACK;
	gib->takedamage = DAMAGE_YES;
	gib->die = gib_die;
	gib->dmg = 2;
	gib->health = 250;

	if (type == GIB_ORGANIC)
	{
		gib->movetype = MOVETYPE_TOSS;
		vscale = 3.0;
	}
	else
	{
		gib->movetype = MOVETYPE_BOUNCE;
		vscale = 1.0;
	}

	VelocityForDamage(damage, vd);
	VectorMA(self->velocity, vscale, vd, gib->velocity);
	ClipGibVelocity(gib);
	gib->avelocity[0] = random() * 600;
	gib->avelocity[1] = random() * 600;
	gib->avelocity[2] = random() * 600;

	gib->think = G_FreeEdict;
	gib->nextthink = level.time + 10 + random() * 10;

	gi.linkentity(gib);
}

void
ThrowHeadACID(edict_t *self, const char *gibname, int damage, gibtype_t type)
{
	vec3_t vd;
	float vscale;

	if (!self || !gibname)
	{
		return;
	}

	self->s.skinnum = 0;
	self->s.frame = 0;
	VectorClear(self->mins);
	VectorClear(self->maxs);

	self->s.modelindex2 = 0;
	gi.setmodel(self, gibname);

	self->clipmask = MASK_SHOT;
	self->solid = SOLID_BBOX;

	self->s.effects |= EF_GREENGIB;
	self->s.effects &= ~EF_FLIES;
	self->s.effects |= RF_FULLBRIGHT;
	self->s.sound = 0;
	self->flags |= FL_NO_KNOCKBACK;
	self->svflags &= ~SVF_MONSTER;
	self->takedamage = DAMAGE_YES;
	self->die = gib_die;
	self->dmg = 2;

	if (type == GIB_ORGANIC)
	{
		self->movetype = MOVETYPE_TOSS;
		vscale = 0.5;
	}
	else
	{
		self->movetype = MOVETYPE_BOUNCE;
		vscale = 1.0;
	}

	VelocityForDamage(damage, vd);
	VectorMA(self->velocity, vscale, vd, self->velocity);
	ClipGibVelocity(self);

	self->avelocity[YAW] = crandom() * 600;

	self->think = G_FreeEdict;
	self->nextthink = level.time + 10 + random() * 10;

	gi.linkentity(self);
}

void
ThrowClientHead(edict_t *self, int damage)
{
	vec3_t vd;
	char *gibname;

	if (!self)
	{
		return;
	}

	if (randk() & 1)
	{
		gibname = "models/objects/gibs/head2/tris.md2";
		self->s.skinnum = 1; /* second skin is player */
	}
	else
	{
		gibname = "models/objects/gibs/skull/tris.md2";
		self->s.skinnum = 0;
	}

	self->s.origin[2] += 32;
	self->s.frame = 0;
	gi.setmodel(self, gibname);
	VectorSet(self->mins, -16, -16, 0);
	VectorSet(self->maxs, 16, 16, 16);

	self->takedamage = DAMAGE_NO;
	self->solid = SOLID_BBOX;
	self->s.effects = EF_GIB;
	self->s.sound = 0;
	self->flags |= FL_NO_KNOCKBACK;

	// The entity still has the monsters clipmaks.
	// Reset it to MASK_SHOT to be on the save side.
	// (MASK_SHOT is used by xatrix)
	self->clipmask = MASK_SHOT;

	self->movetype = MOVETYPE_BOUNCE;
	VelocityForDamage(damage, vd);
	VectorAdd(self->velocity, vd, self->velocity);

	if (self->client) /* bodies in the queue don't have a client anymore */
	{
		self->client->anim_priority = ANIM_DEATH;
		self->client->anim_end = self->s.frame;
	}
	else
	{
		self->think = NULL;
		self->nextthink = 0;
	}

	gi.linkentity(self);
}

/* ===================================================== */

void
debris_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker /* unused */,
	int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	G_FreeEdict(self);
}

void
ThrowDebris(edict_t *self, char *modelname, float speed, vec3_t origin)
{
	edict_t *chunk;
	vec3_t v;

	if (!self || !modelname)
	{
		return;
	}

	if (debristhisframe >= MAX_DEBRIS)
	{
		return;
	}

	chunk = G_SpawnOptional();

	if (!chunk)
	{
		return;
	}

	debristhisframe++;

	VectorCopy(origin, chunk->s.origin);
	gi.setmodel(chunk, modelname);
	v[0] = 100 * crandom();
	v[1] = 100 * crandom();
	v[2] = 100 + 100 * crandom();
	VectorMA(self->velocity, speed, v, chunk->velocity);
	chunk->movetype = MOVETYPE_BOUNCE;
	chunk->solid = SOLID_NOT;
	chunk->avelocity[0] = random() * 600;
	chunk->avelocity[1] = random() * 600;
	chunk->avelocity[2] = random() * 600;
	chunk->think = G_FreeEdict;
	chunk->nextthink = level.time + 5 + random() * 5;
	chunk->s.frame = 0;
	chunk->flags = 0;
	chunk->classname = "debris";
	chunk->takedamage = DAMAGE_YES;
	chunk->die = debris_die;
	chunk->health = 250;

	/* optech2: a rigid body that tumbles and settles (g_physics) */
	G_PhysicsBody(chunk, 4, 30, 0.3f);

	gi.linkentity(chunk);
}

void
BecomeExplosion1(edict_t *self)
{
	if (!self)
	{
		return;
	}

	/* flags are important */
	if (strcmp(self->classname, "item_flag_team1") == 0)
	{
		CTFResetFlag(CTF_TEAM1); /* this will free self! */
		gi.bprintf(PRINT_HIGH, "The %s flag has returned!\n",
			CTFTeamName(CTF_TEAM1));
		return;
	}

	if (strcmp(self->classname, "item_flag_team2") == 0)
	{
		CTFResetFlag(CTF_TEAM2); /* this will free self! */
		gi.bprintf(PRINT_HIGH, "The %s flag has returned!\n",
			CTFTeamName(CTF_TEAM2));
		return;
	}

	/* techs are important too */
	if (self->item && (self->item->flags & IT_TECH))
	{
		CTFRespawnTech(self); /* this frees self! */
		return;
	}

	gi.WriteByte(svc_temp_entity);
	gi.WriteByte(TE_EXPLOSION1);
	gi.WritePosition(self->s.origin);
	gi.multicast(self->s.origin, MULTICAST_PVS);

	G_FreeEdict(self);
}

static void
BecomeExplosion2(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.WriteByte(svc_temp_entity);
	gi.WriteByte(TE_EXPLOSION2);
	gi.WritePosition(self->s.origin);
	gi.multicast(self->s.origin, MULTICAST_PVS);

	G_FreeEdict(self);
}

/* ===================================================== */

/*
 * QUAKED path_corner (.5 .3 0) (-8 -8 -8) (8 8 8) TELEPORT
 *
 * Target: next path corner
 * Pathtarget: gets used when an entity that has
 *  this path_corner targeted touches it
 */
void
path_corner_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	vec3_t v;
	edict_t *next;

	if (!self || !other)
	{
		return;
	}

	if (other->movetarget != self)
	{
		return;
	}

	if (other->enemy)
	{
		return;
	}

	if (self->pathtarget)
	{
		char *savetarget;

		savetarget = self->target;
		self->target = self->pathtarget;
		G_UseTargets(self, other);
		self->target = savetarget;
	}

	if (self->target)
	{
		next = G_PickTarget(self->target);
	}
	else
	{
		next = NULL;
	}

	if ((next) && (next->spawnflags & SPAWNFLAG_MONSTER_AMBUSH))
	{
		VectorCopy(next->s.origin, v);
		v[2] += next->mins[2];
		v[2] -= other->mins[2];
		VectorCopy(v, other->s.origin);
		next = G_PickTarget(next->target);
		other->s.event = EV_OTHER_TELEPORT;
	}

	other->goalentity = other->movetarget = next;

	if (self->wait)
	{
		other->monsterinfo.pausetime = level.time + self->wait;
		other->monsterinfo.stand(other);
		return;
	}

	if (!other->movetarget)
	{
		/* optech2: a monster in Quake II 64's end scene (hackflags 4) is
		   gone at its path's end */
		if (other->hackflags & HACKFLAG_END_CUTSCENE)
		{
			G_FreeEdict(other);
			return;
		}

		other->monsterinfo.pausetime = level.time + 100000000;
		other->monsterinfo.stand(other);
	}
	else
	{
		VectorSubtract(other->goalentity->s.origin, other->s.origin, v);
		other->ideal_yaw = vectoyaw(v);
	}
}

void
SP_path_corner(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->targetname)
	{
		gi.dprintf("path_corner with no targetname at %s\n",
			vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	self->solid = SOLID_TRIGGER;
	self->touch = path_corner_touch;
	VectorSet(self->mins, -8, -8, -8);
	VectorSet(self->maxs, 8, 8, 8);
	self->svflags |= SVF_NOCLIENT;
	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED point_combat (0.5 0.3 0) (-8 -8 -8) (8 8 8) Hold
 *
 * Makes this the target of a monster and it will head here
 * when first activated before going after the activator.  If
 * hold is selected, it will stay here.
 */
void
point_combat_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	edict_t *activator;

	if (!self || !other)
	{
		return;
	}

	if (other->movetarget != self)
	{
		return;
	}

	if (self->target)
	{
		other->target = self->target;
		other->goalentity = other->movetarget = G_PickTarget(other->target);

		if (other->goalentity)
		{
			vec3_t v;

			VectorSubtract(other->goalentity->s.origin, other->s.origin, v);
			other->ideal_yaw = vectoyaw(v);
		}
		else
		{
			gi.dprintf("%s at %s target %s does not exist\n",
				self->classname,
				vtos(self->s.origin),
				self->target);

			other->movetarget = self;
		}

		self->target = NULL;
	}
	else if ((self->spawnflags & SPAWNFLAG_POINT_COMBAT_HOLD) && !(other->flags & (FL_SWIM | FL_FLY)))
	{
		other->monsterinfo.pausetime = level.time + 100000000;
		other->monsterinfo.aiflags |= AI_STAND_GROUND;
		other->monsterinfo.stand(other);
	}

	if (other->movetarget == self)
	{
		other->target = NULL;
		other->movetarget = NULL;
		other->goalentity = other->enemy;
		other->monsterinfo.aiflags &= ~AI_COMBAT_POINT;
	}

	if (self->pathtarget)
	{
		char *savetarget;

		savetarget = self->target;
		self->target = self->pathtarget;

		if (other->enemy && other->enemy->client)
		{
			activator = other->enemy;
		}
		else if (other->oldenemy && other->oldenemy->client)
		{
			activator = other->oldenemy;
		}
		else if (other->activator && other->activator->client)
		{
			activator = other->activator;
		}
		else
		{
			activator = other;
		}

		G_UseTargets(self, activator);
		self->target = savetarget;
	}
}

void
SP_point_combat(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return;
	}

	self->solid = SOLID_TRIGGER;
	self->touch = point_combat_touch;
	VectorSet(self->mins, -8, -8, -16);
	VectorSet(self->maxs, 8, 8, 16);
	self->svflags = SVF_NOCLIENT;
	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED viewthing (0 .5 .8) (-8 -8 -8) (8 8 8)
 *
 * Just for the debugging level.  Don't use
 */
void
viewthing_think(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->s.frame = (ent->s.frame + 1) % 7;
	ent->nextthink = level.time + FRAMETIME;

	if (ent->spawnflags)
	{
		if (ent->s.frame == 0)
		{
			ent->spawnflags = (ent->spawnflags + 1) % 4 + 1;
		}
	}
}

void
SP_viewthing(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.dprintf("viewthing spawned\n");

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->s.renderfx = RF_FRAMELERP;
	VectorSet(ent->mins, -16, -16, -24);
	VectorSet(ent->maxs, 16, 16, 32);
	ent->s.modelindex = gi.modelindex("models/objects/banner/tris.md2");
	gi.linkentity(ent);
	ent->nextthink = level.time + 0.5;
	ent->think = viewthing_think;
	return;
}

/* ===================================================== */

/*
 * QUAKED info_null (0 0.5 0) (-4 -4 -4) (4 4 4)
 *
 * Used as a positional target for spotlights, etc.
 */
void
SP_info_null(edict_t *self)
{
	if (!self)
	{
		return;
	}

	G_FreeEdict(self);
}

/*
 * QUAKED info_notnull (0 0.5 0) (-4 -4 -4) (4 4 4)
 *
 * Used as a positional target for lighting.
 */
void
SP_info_notnull(edict_t *self)
{
	if (!self)
	{
		return;
	}

	VectorCopy(self->s.origin, self->absmin);
	VectorCopy(self->s.origin, self->absmax);
}

#define SPAWNFLAG_LIGHT_START_OFF 1
#define SPAWNFLAG_LIGHT_ALLOW_IN_DM 2
#define START_OFF SPAWNFLAG_LIGHT_START_OFF
#define LIGHT_ALLOW_IN_DM SPAWNFLAG_LIGHT_ALLOW_IN_DM

/*
 * QUAKED light (0 1 0) (-8 -8 -8) (8 8 8) START_OFF
 *
 * Non-displayed light.
 * Default light value is 300.
 * Default style is 0.
 * If targeted, will toggle between on and off.
 * Default _cone value is 10 (used to set size of light for spotlights)
 */
void
light_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->spawnflags & SPAWNFLAG_LIGHT_START_OFF)
	{
		gi.configstring(CS_LIGHTS + self->style, self->style_on);
		self->spawnflags &= ~SPAWNFLAG_LIGHT_START_OFF;
	}
	else
	{
		gi.configstring(CS_LIGHTS + self->style, self->style_off);
		self->spawnflags |= SPAWNFLAG_LIGHT_START_OFF;
	}
}

/* -------------------------------------------------------------------------
 * Shadow / dynamic light support
 * ------------------------------------------------------------------------- */

typedef struct
{
	int entity_number;
	shadow_light_data_t shadowlight;
} shadow_light_info_t;

static shadow_light_info_t shadowlightinfo[MAX_SHADOW_LIGHTS];

static void
setup_dynamic_light(edict_t *self)
{
	if (st.sl_radius > 0 && level.shadow_light_count < MAX_SHADOW_LIGHTS)
	{
		shadow_light_info_t *shadowlight;

		shadowlight = &shadowlightinfo[level.shadow_light_count];

		self->s.renderfx = RF_CASTSHADOW;
		self->itemtarget = st.sl_lightstyletarget;

		shadowlight->entity_number = self->s.number;
		/* copy spawn data into our shadowlightinfo entry */
		shadowlight->shadowlight.radius = st.sl_radius;
		shadowlight->shadowlight.resolution = st.sl_resolution;
		shadowlight->shadowlight.intensity = st.sl_intensity;
		shadowlight->shadowlight.fade_start = st.sl_fade_start;
		shadowlight->shadowlight.fade_end = st.sl_fade_end;
		shadowlight->shadowlight.lightstyle = st.sl_lightstyle;
		shadowlight->shadowlight.coneangle = st.sl_coneangle;
		VectorClear(shadowlight->shadowlight.conedirection);

		level.shadow_light_count++;

		VectorClear(self->mins);
		VectorClear(self->maxs);

		gi.linkentity(self);
	}
}

void
SP_light(edict_t *self)
{
	if (!self)
	{
		return;
	}

	/* no targeted lights in deathmatch, because they cause global messages */
	if ((!self->targetname ||
			(deathmatch->value && !(self->spawnflags & SPAWNFLAG_LIGHT_ALLOW_IN_DM))) &&
		st.sl_radius == 0)
	{
		G_FreeEdict(self);
		return;
	}

	if (self->style >= 32)
	{
		self->use = light_use;

		if (!self->style_on || !*self->style_on)
		{
			self->style_on = "m";
		}
		else if (*self->style_on >= '0' && *self->style_on <= '9')
		{
			int style_on = atoi(self->style_on);

			if (style_on < MAX_LIGHTSTYLES)
			{
				self->style_on = gi.GetConfigString(CS_LIGHTS + style_on);
			}
		}

		if (!self->style_off || !*self->style_off)
		{
			self->style_off = "a";
		}
		else if (*self->style_off >= '0' && *self->style_off <= '9')
		{
			int style_off = atoi(self->style_off);

			if (style_off < MAX_LIGHTSTYLES)
			{
				self->style_off = gi.GetConfigString(CS_LIGHTS + style_off);
			}
		}

		if (self->spawnflags & SPAWNFLAG_LIGHT_START_OFF)
		{
			gi.configstring(CS_LIGHTS + self->style, self->style_off);
		}
		else
		{
			gi.configstring(CS_LIGHTS + self->style, self->style_on);
		}
	}

	setup_dynamic_light(self);
}

void
setup_shadow_lights(void)
{
	int i;

	for (i = 0; i < level.shadow_light_count; ++i)
	{
		edict_t *self = &g_edicts[shadowlightinfo[i].entity_number];

		shadowlightinfo[i].shadowlight.lighttype = SHADOW_LIGHT_POINT;
		VectorClear(shadowlightinfo[i].shadowlight.conedirection);

		if (self->target)
		{
			edict_t *target = G_Find(NULL, FOFS(targetname), self->target);
			if (target)
			{
				vec3_t dir;

				VectorSubtract(target->s.origin, self->s.origin, dir);
				VectorNormalize(dir);
				VectorCopy(dir, shadowlightinfo[i].shadowlight.conedirection);
				shadowlightinfo[i].shadowlight.lighttype = SHADOW_LIGHT_CONE;
			}
		}

		if (self->itemtarget)
		{
			const edict_t *target = G_Find(NULL, FOFS(targetname), self->itemtarget);
			if (target)
			{
				shadowlightinfo[i].shadowlight.lightstyle = target->style;
			}
		}

		gi.configstring(CS_SHADOWLIGHTS + i, va("%d;%d;%.3f;%d;%.3f;%.3f;%.3f;%d;%.3f;%.3f;%.3f;%.3f",
												 self->s.number,
												 (int)shadowlightinfo[i].shadowlight.lighttype,
												 shadowlightinfo[i].shadowlight.radius,
												 shadowlightinfo[i].shadowlight.resolution,
												 shadowlightinfo[i].shadowlight.intensity,
												 shadowlightinfo[i].shadowlight.fade_start,
												 shadowlightinfo[i].shadowlight.fade_end,
												 shadowlightinfo[i].shadowlight.lightstyle,
												 shadowlightinfo[i].shadowlight.coneangle,
												 shadowlightinfo[i].shadowlight.conedirection[0],
												 shadowlightinfo[i].shadowlight.conedirection[1],
												 shadowlightinfo[i].shadowlight.conedirection[2]));
	}
}

static double
ParseShadowLight(const char **line)
{
	const char *end_line;
	char token[64];
	size_t len;

	/* entity number */
	end_line = strchr(*line, ';');
	if (!end_line)
	{
		return 0;
	}

	len = Q_min(end_line - *line, sizeof(token) - 1);
	strncpy(token, *line, len);
	token[len] = 0;
	*line = end_line + 1;
	return strtod(token, (char **)NULL);
}

void
G_LoadShadowLights(void)
{
	size_t i;

	for (i = 0; i < level.shadow_light_count; i++)
	{
		const char *s;

		s = gi.GetConfigString(CS_SHADOWLIGHTS + i);
		if (!s || !*s)
		{
			continue;
		}

		shadowlightinfo[i].entity_number = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.lighttype = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.radius = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.resolution = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.intensity = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.fade_start = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.fade_end = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.lightstyle = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.coneangle = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.conedirection[0] = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.conedirection[1] = ParseShadowLight(&s);
		shadowlightinfo[i].shadowlight.conedirection[2] = ParseShadowLight(&s);
	}
}

void
dynamic_light_use(edict_t *self, edict_t *other, edict_t *activator)
{
	self->svflags ^= SVF_NOCLIENT;
}

/*
 * QUAKED dynamic_light (1 0.5 0) (-8 -8 -8) (8 8 8) START_OFF
 *
 * Dynamic KEX light
 */
void
SP_dynamic_light(edict_t *self)
{
	setup_dynamic_light(self);

	if (self->targetname)
	{
		self->use = dynamic_light_use;
	}

	if (self->spawnflags & SPAWNFLAG_LIGHT_START_OFF)
	{
		self->svflags ^= SVF_NOCLIENT;
	}
}

/* ===================================================== */

/*
 * QUAKED func_wall (0 .5 .8) ? TRIGGER_SPAWN TOGGLE START_ON ANIMATED ANIMATED_FAST
 * This is just a solid wall if not inhibited
 *
 * TRIGGER_SPAWN	the wall will not be present until triggered
 *                  it will then blink in to existance; it will
 *                  kill anything that was in its way
 *
 * TOGGLE			only valid for TRIGGER_SPAWN walls
 *                  this allows the wall to be turned on and off
 *
 * START_ON		only valid for TRIGGER_SPAWN walls
 *              the wall will initially be present
 */

void
func_wall_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->solid == SOLID_NOT)
	{
		self->solid = SOLID_BSP;
		self->svflags &= ~SVF_NOCLIENT;
		KillBox(self);
	}
	else
	{
		self->solid = SOLID_NOT;
		self->svflags |= SVF_NOCLIENT;
	}

	gi.linkentity(self);

	if (!(self->spawnflags & SPAWNFLAG_WALL_TOGGLE))
	{
		self->use = NULL;
	}
}

void
SP_func_wall(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_PUSH;
	gi.setmodel(self, self->model);

	if (self->spawnflags & SPAWNFLAG_WALL_ANIMATED)
	{
		self->s.effects |= EF_ANIM_ALL;
	}

	if (self->spawnflags & SPAWNFLAG_WALL_ANIMATED_FAST)
	{
		self->s.effects |= EF_ANIM_ALLFAST;
	}

	/* just a wall */
	if ((self->spawnflags & (SPAWNFLAG_WALL_TRIGGER_SPAWN | SPAWNFLAG_WALL_TOGGLE |
								SPAWNFLAG_WALL_START_ON)) == 0)
	{
		self->solid = SOLID_BSP;
		gi.linkentity(self);
		return;
	}

	/* it must be TRIGGER_SPAWN */
	if (!(self->spawnflags & SPAWNFLAG_WALL_TRIGGER_SPAWN))
	{
		self->spawnflags |= SPAWNFLAG_WALL_TRIGGER_SPAWN;
	}

	/* yell if the spawnflags are odd */
	if (self->spawnflags & SPAWNFLAG_WALL_START_ON)
	{
		if (!(self->spawnflags & SPAWNFLAG_WALL_TOGGLE))
		{
			gi.dprintf("%s START_ON without TOGGLE\n", self->classname);
			self->spawnflags |= SPAWNFLAG_WALL_TOGGLE;
		}
	}

	self->use = func_wall_use;

	if (self->spawnflags & SPAWNFLAG_WALL_START_ON)
	{
		self->solid = SOLID_BSP;
	}
	else
	{
		self->solid = SOLID_NOT;
		self->svflags |= SVF_NOCLIENT;
	}

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED func_animation (0 .5 .8) ? START_ON
 *
 * Similar to func_wall, but triggering it will toggle animation
 * state rather than going on/off.
 *
 * START_ON		will start in alterate animation
 */

#define SPAWNFLAG_ANIMATION_START_ON 1
#define START_ON SPAWNFLAG_ANIMATION_START_ON

void
func_animation_use(edict_t *self, edict_t *other, edict_t *activator)
{
	self->bmodel_anim.alternate = self->bmodel_anim.alternate ? false : true;
}

void
SP_func_animation(edict_t *self)
{
	if (!self->bmodel_anim.enabled)
	{
		gi.dprintf("%s: has no animation data\n", __func__);
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_PUSH;
	gi.setmodel(self, self->model);
	self->solid = SOLID_BSP;

	self->use = func_animation_use;
	self->bmodel_anim.alternate = (self->spawnflags & SPAWNFLAG_ANIMATION_START_ON) ? true : false;

	if (self->bmodel_anim.alternate)
	{
		self->s.frame = self->bmodel_anim.alt_start;
	}
	else
	{
		self->s.frame = self->bmodel_anim.start;
	}

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED func_object (0 .5 .8) ? TRIGGER_SPAWN ANIMATED ANIMATED_FAST
 *
 * This is solid bmodel that will fall if it's support it removed.
 */

void
func_object_touch(edict_t *self, edict_t *other, const cplane_t *plane,
	const csurface_t *surf /* unused */)
{
	/* only squash thing we fall on top of */

	if (!self || !other || !plane)
	{
		return;
	}

	/* only squash thing we fall on top of */
	if (plane->normal[2] < 1.0)
	{
		return;
	}

	if (other->takedamage == DAMAGE_NO)
	{
		return;
	}

	T_Damage(other, self, self, vec3_origin, self->s.origin,
		vec3_origin, self->dmg, 1, 0, MOD_CRUSH);
}

void
func_object_release(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_TOSS;
	self->touch = func_object_touch;
}

void
func_object_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_BSP;
	self->svflags &= ~SVF_NOCLIENT;
	self->use = NULL;
	KillBox(self);
	func_object_release(self);
}

void
SP_func_object(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.setmodel(self, self->model);

	self->mins[0] += 1;
	self->mins[1] += 1;
	self->mins[2] += 1;
	self->maxs[0] -= 1;
	self->maxs[1] -= 1;
	self->maxs[2] -= 1;

	if (!self->dmg)
	{
		self->dmg = 100;
	}

	if (self->spawnflags == 0)
	{
		self->solid = SOLID_BSP;
		self->movetype = MOVETYPE_PUSH;
		self->think = func_object_release;
		self->nextthink = level.time + 2 * FRAMETIME;
	}
	else
	{
		self->solid = SOLID_NOT;
		self->movetype = MOVETYPE_PUSH;
		self->use = func_object_use;
		self->svflags |= SVF_NOCLIENT;
	}

	if (self->spawnflags & 2)
	{
		self->s.effects |= EF_ANIM_ALL;
	}

	if (self->spawnflags & 4)
	{
		self->s.effects |= EF_ANIM_ALLFAST;
	}

	self->clipmask = MASK_MONSTERSOLID;

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED func_explosive (0 .5 .8) ? Trigger_Spawn ANIMATED ANIMATED_FAST INACTIVE
 *
 * Any brush that you want to explode or break apart.  If you want an
 * explosion, set dmg and it will do a radius explosion of that amount
 * at the center of the bursh.
 *
 * If targeted it will not be shootable.
 *
 * INACTIVE - specifies that the entity is not explodable until triggered. If you use this you must
 * target the entity you want to trigger it. This is the only entity approved to activate it.
 *
 * health defaults to 100.
 *
 * mass defaults to 75.  This determines how much debris is emitted when
 * it explodes.  You get one large chunk per 100 of mass (up to 8) and
 * one small chunk per 25 of mass (up to 16).  So 800 gives the most.
 */
void
func_explosive_explode(edict_t *self, edict_t *inflictor, edict_t *attacker,
	int damage /* unused */, const vec3_t point /* unused */)
{
	vec3_t origin;
	vec3_t chunkorigin;
	vec3_t size;
	int count;
	int mass;
	edict_t *master;

	if (!self || !inflictor || !attacker)
	{
		return;
	}

	/* bmodel origins are (0 0 0), we need to adjust that here */
	VectorScale(self->size, 0.5, size);
	VectorAdd(self->absmin, size, origin);
	VectorCopy(origin, self->s.origin);

	self->takedamage = DAMAGE_NO;

	if (self->dmg)
	{
		T_RadiusDamage(self, attacker, self->dmg, NULL,
			self->dmg + 40, MOD_EXPLOSIVE);
	}

	VectorSubtract(self->s.origin, inflictor->s.origin, self->velocity);
	VectorNormalize(self->velocity);
	VectorScale(self->velocity, 150, self->velocity);

	/* start chunks towards the center */
	VectorScale(size, 0.5, size);

	mass = self->mass;

	if (!mass)
	{
		mass = 75;
	}

	/* big chunks */
	if (mass >= 100)
	{
		count = mass / 100;

		if (count > 8)
		{
			count = 8;
		}

		while (count--)
		{
			chunkorigin[0] = origin[0] + crandom() * size[0];
			chunkorigin[1] = origin[1] + crandom() * size[1];
			chunkorigin[2] = origin[2] + crandom() * size[2];
			ThrowDebris(self, "models/objects/debris1/tris.md2", 1, chunkorigin);
		}
	}

	/* small chunks */
	count = mass / 25;

	if (count > 16)
	{
		count = 16;
	}

	while (count--)
	{
		chunkorigin[0] = origin[0] + crandom() * size[0];
		chunkorigin[1] = origin[1] + crandom() * size[1];
		chunkorigin[2] = origin[2] + crandom() * size[2];
		ThrowDebris(self, "models/objects/debris2/tris.md2", 2, chunkorigin);
	}

	if (self->flags & FL_TEAMSLAVE)
	{
		master = self->teammaster;

		/* because mappers (other than jim (usually)) are stupid.... */
		while (master)
		{
			if (master->teamchain == self)
			{
				master->teamchain = self->teamchain;
				break;
			}

			master = master->teamchain;
		}
	}

	G_UseTargets(self, attacker);

	if (self->dmg)
	{
		BecomeExplosion1(self);
	}
	else
	{
		G_FreeEdict(self);
	}
}

void
func_explosive_use(edict_t *self, edict_t *other, edict_t *activator /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	func_explosive_explode(self, self, other, self->health, vec3_origin);
}

void
func_explosive_activate(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->use = func_explosive_use;

	if (!self->health)
	{
		self->health = 100;
	}

	self->die = func_explosive_explode;
	self->takedamage = DAMAGE_YES;
}

void
func_explosive_spawn(edict_t *self, edict_t *other, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_BSP;
	self->svflags &= ~SVF_NOCLIENT;
	self->use = NULL;
	KillBox(self);
	gi.linkentity(self);
}

void
SP_func_explosive(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		/* auto-remove for deathmatch */
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_PUSH;

	gi.modelindex("models/objects/debris1/tris.md2");
	gi.modelindex("models/objects/debris2/tris.md2");

	gi.setmodel(self, self->model);

	if (self->spawnflags & 1)
	{
		self->svflags |= SVF_NOCLIENT;
		self->solid = SOLID_NOT;
		self->use = func_explosive_spawn;
	}
	else if (self->spawnflags & 8)
	{
		self->solid = SOLID_BSP;

		if (self->targetname)
		{
			self->use = func_explosive_activate;
		}
	}
	else
	{
		self->solid = SOLID_BSP;

		if (self->targetname)
		{
			self->use = func_explosive_use;
		}
	}

	if (self->spawnflags & 2)
	{
		self->s.effects |= EF_ANIM_ALL;
	}

	if (self->spawnflags & 4)
	{
		self->s.effects |= EF_ANIM_ALLFAST;
	}

	if ((self->use != func_explosive_use) &&
		(self->use != func_explosive_activate))
	{
		if (!self->health)
		{
			self->health = 100;
		}

		self->die = func_explosive_explode;
		self->takedamage = DAMAGE_YES;
	}

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED misc_explobox (0 .5 .8) (-16 -16 0) (16 16 40)
 *
 * Large exploding box.  You can override its mass (100),
 * health (80), and dmg (150).
 */

void
barrel_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */, const csurface_t *surf /*unused */)
{
	float ratio;
	vec3_t v;

	if (!self || !other)
	{
		return;
	}

	if ((!other->groundentity) || (other->groundentity == self))
	{
		return;
	}

	ratio = (float)other->mass / (float)self->mass;
	VectorSubtract(self->s.origin, other->s.origin, v);
	M_walkmove(self, vectoyaw(v), 20 * ratio * FRAMETIME);
}

void
barrel_explode(edict_t *self)
{
	vec3_t org, save;
	float spd;

	if (!self)
	{
		return;
	}

	T_RadiusDamage(self, self->activator, self->dmg, NULL,
		self->dmg + 40, MOD_BARREL);
	VectorCopy(self->s.origin, save);
	VectorMA(self->absmin, 0.5, self->size, self->s.origin);

	/* a few big chunks */
	spd = 1.5 * (float)self->dmg / 200.0;
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris1/tris.md2", spd, org);
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris1/tris.md2", spd, org);

	/* bottom corners */
	spd = 1.75 * (float)self->dmg / 200.0;
	VectorCopy(self->absmin, org);
	ThrowDebris(self, "models/objects/debris3/tris.md2", spd, org);
	VectorCopy(self->absmin, org);
	org[0] += self->size[0];
	ThrowDebris(self, "models/objects/debris3/tris.md2", spd, org);
	VectorCopy(self->absmin, org);
	org[1] += self->size[1];
	ThrowDebris(self, "models/objects/debris3/tris.md2", spd, org);
	VectorCopy(self->absmin, org);
	org[0] += self->size[0];
	org[1] += self->size[1];
	ThrowDebris(self, "models/objects/debris3/tris.md2", spd, org);

	/* a bunch of little chunks */
	spd = 2.0 * (float)self->dmg / 200.0;
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris2/tris.md2", spd, org);
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris2/tris.md2", spd, org);
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris2/tris.md2", spd, org);
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris2/tris.md2", spd, org);
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris2/tris.md2", spd, org);
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris2/tris.md2", spd, org);
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris2/tris.md2", spd, org);
	org[0] = self->s.origin[0] + crandom() * self->size[0];
	org[1] = self->s.origin[1] + crandom() * self->size[1];
	org[2] = self->s.origin[2] + crandom() * self->size[2];
	ThrowDebris(self, "models/objects/debris2/tris.md2", spd, org);

	VectorCopy(save, self->s.origin);

	if (self->groundentity)
	{
		BecomeExplosion2(self);
	}
	else
	{
		BecomeExplosion1(self);
	}
}

void
barrel_delay(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker,
	int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self || !attacker)
	{
		return;
	}

	self->takedamage = DAMAGE_NO;
	self->nextthink = level.time + 2 * FRAMETIME;
	self->think = barrel_explode;
	self->activator = attacker;
}

void
barrel_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	/* the think needs to be first since later stuff may override. */
	self->think = barrel_think;
	self->nextthink = level.time + FRAMETIME;

	M_CatagorizePosition(self);
	self->flags |= FL_IMMUNE_SLIME;
	self->air_finished = level.time + 100;
	M_WorldEffects(self);
}

void
barrel_start(edict_t *self)
{
	if (!self)
	{
		return;
	}

	M_droptofloor(self);
	self->think = barrel_think;
	self->nextthink = level.time + FRAMETIME;
}

void
SP_misc_explobox(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		/* auto-remove for deathmatch */
		G_FreeEdict(self);
		return;
	}

	gi.modelindex("models/objects/debris1/tris.md2");
	gi.modelindex("models/objects/debris2/tris.md2");
	gi.modelindex("models/objects/debris3/tris.md2");

	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_STEP;

	self->model = "models/objects/barrels/tris.md2";
	self->s.modelindex = gi.modelindex(self->model);
	VectorSet(self->mins, -16, -16, 0);
	VectorSet(self->maxs, 16, 16, 40);

	if (!self->mass)
	{
		self->mass = 400;
	}

	if (!self->health)
	{
		self->health = 10;
	}

	if (!self->dmg)
	{
		self->dmg = 150;
	}

	self->die = barrel_delay;
	self->takedamage = DAMAGE_YES;
	self->monsterinfo.aiflags = AI_NOSTEP;

	self->touch = barrel_touch;
	self->think = barrel_start;
	self->nextthink = level.time + 2 * FRAMETIME;

	/* optech2: with g_physics, a rigid body that tips, rolls and gets
	   blown around; it still explodes the same */
	if (G_PhysicsProp(self, 0.2f))
	{
		self->touch = physics_prop_touch;
		self->think = barrel_think; /* slime and lava as before; it lands on its own */
		self->nextthink = level.time + FRAMETIME;
	}

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED misc_physics_prop (1 .5 0) (-16 -16 0) (16 16 32)
 * optech2: a loose object that tumbles, gets pushed, shot and blown
 * around (g_physics; without it, it just stands there).
 *  "model"  its model (needed)
 *  "size"   its box, full size: "32 32 32" by default; the origin is the
 *           middle of the box's bottom, like a barrel's
 *  "mass"   100 by default (a player is 200, a barrel 400)
 *  "health" breaks into debris after this much damage; none: it can't break
 *  "skinnum" its skin number
 */
void
physics_prop_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker /* unused */,
	int damage /* unused */, const vec3_t point /* unused */)
{
	vec3_t middle;
	int chunk;

	if (!self)
	{
		return;
	}

	VectorMA(self->absmin, 0.5f, self->size, middle);

	for (chunk = 0; chunk < 4; chunk++)
	{
		vec3_t at;
		int n;

		for (n = 0; n < 3; n++)
		{
			at[n] = middle[n] + crandom() * self->size[n] * 0.4f;
		}

		ThrowDebris(self, (chunk & 1) ? "models/objects/debris2/tris.md2" : "models/objects/debris1/tris.md2",
			1.0f, at);
	}

	gi.sound(self, CHAN_BODY, gi.soundindex("world/brkglas.wav"), 1, ATTN_NORM, 0);
	G_FreeEdict(self);
}

void
SP_misc_physics_prop(edict_t *self)
{
	vec3_t size;

	if (!self)
	{
		return;
	}

	if (!self->model || !self->model[0])
	{
		gi.dprintf("misc_physics_prop at %s without a \"model\"\n", vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	VectorCopy(self->phys_half, size); /* the "size" key, full size */

	if (!size[0] || !size[1] || !size[2])
	{
		VectorSet(size, 32, 32, 32);
	}

	gi.setmodel(self, self->model);
	VectorSet(self->mins, -size[0] / 2, -size[1] / 2, 0);
	VectorSet(self->maxs, size[0] / 2, size[1] / 2, size[2]);
	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_NONE;

	if (!self->mass)
	{
		self->mass = 100;
	}

	if (self->health > 0)
	{
		gi.modelindex("models/objects/debris1/tris.md2");
		gi.modelindex("models/objects/debris2/tris.md2");
		gi.soundindex("world/brkglas.wav");
		self->takedamage = DAMAGE_YES;
		self->die = physics_prop_die;
	}
	else
	{
		/* shots push it but don't hurt it */
		self->takedamage = DAMAGE_YES;
		self->health = 100000;
		self->flags |= FL_GODMODE;
	}

	if (G_PhysicsProp(self, 0.2f))
	{
		self->touch = physics_prop_touch;
	}

	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED misc_blackhole (1 .5 0) (-8 -8 -8) (8 8 8)
 */
void
misc_blackhole_use(edict_t *ent, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!ent)
	{
		return;
	}

	G_FreeEdict(ent);
}

void
misc_blackhole_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 19)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->s.frame = 0;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
misc_blackhole_transparent(edict_t *ent)
{
	ent->s.renderfx = RF_TRANSLUCENT | RF_NOSHADOW;
	ent->prethink = NULL;
	gi.linkentity(ent);
}

void
SP_misc_blackhole(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_NOT;
	VectorSet(ent->mins, -64, -64, 0);
	VectorSet(ent->maxs, 64, 64, 8);
	ent->s.modelindex = gi.modelindex("models/objects/black/tris.md2");
	ent->s.renderfx = RF_TRANSLUCENT;
	ent->use = misc_blackhole_use;
	ent->think = misc_blackhole_think;
	ent->prethink = misc_blackhole_transparent;
	ent->nextthink = level.time + 2 * FRAMETIME;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_eastertank (1 .5 0) (-32 -32 -16) (32 32 32)
 */
void
misc_eastertank_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 293)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->s.frame = 254;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
SP_misc_eastertank(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -32, -32, -16);
	VectorSet(ent->maxs, 32, 32, 32);
	ent->s.modelindex = gi.modelindex("models/monsters/tank/tris.md2");
	ent->s.frame = 254;
	ent->think = misc_eastertank_think;
	ent->nextthink = level.time + 2 * FRAMETIME;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_easterchick (1 .5 0) (-32 -32 0) (32 32 32)
 */
void
misc_easterchick_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 247)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->s.frame = 208;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
SP_misc_easterchick(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -32, -32, 0);
	VectorSet(ent->maxs, 32, 32, 32);
	ent->s.modelindex = gi.modelindex("models/monsters/bitch/tris.md2");
	ent->s.frame = 208;
	ent->think = misc_easterchick_think;
	ent->nextthink = level.time + 2 * FRAMETIME;
	gi.linkentity(ent);
}

/*
 * QUAKED misc_easterchick2 (1 .5 0) (-32 -32 0) (32 32 32)
 */
void
misc_easterchick2_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 287)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->s.frame = 248;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
SP_misc_easterchick2(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -32, -32, 0);
	VectorSet(ent->maxs, 32, 32, 32);
	ent->s.modelindex = gi.modelindex("models/monsters/bitch/tris.md2");
	ent->s.frame = 248;
	ent->think = misc_easterchick2_think;
	ent->nextthink = level.time + 2 * FRAMETIME;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED monster_commander_body (1 .5 0) (-32 -32 0) (32 32 48)
 *
 * Not really a monster, this is the Tank Commander's decapitated body.
 * There should be a item_commander_head that has this as it's target.
 */
void
commander_body_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (++self->s.frame < 24)
	{
		self->nextthink = level.time + FRAMETIME;
	}
	else
	{
		self->nextthink = 0;
	}

	if (self->s.frame == 22)
	{
		gi.sound(self, CHAN_BODY, gi.soundindex("tank/thud.wav"), 1, ATTN_NORM, 0);
	}
}

void
commander_body_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->think = commander_body_think;
	self->nextthink = level.time + FRAMETIME;
	gi.sound(self, CHAN_BODY, gi.soundindex("tank/pain.wav"), 1, ATTN_NORM, 0);
}

void
commander_body_drop(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_TOSS;
	self->s.origin[2] += 2;
}

void
commander_body_die(edict_t *self, edict_t *inflictor /* unused */,
	edict_t *attacker /* unused */, int damage, const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	/* check for gib */
	if (self->health <= self->gib_health)
	{
		int n;

		gi.sound(self, CHAN_BODY, gi.soundindex("tank/pain.wav"), 1, ATTN_NORM, 0);

		ThrowGib(self, NULL, damage, GIB_ORGANIC);

		for (n = 0; n < 4; n++)
		{
			ThrowGib(self, NULL, damage, GIB_METALLIC);
		}

		ThrowGib(self, "models/objects/gibs/chest/tris.md2", damage, GIB_ORGANIC);
		ThrowHead(self, NULL, damage, GIB_METALLIC);
		self->deadflag = DEAD_DEAD;

		return;
	}
}

void
SP_monster_commander_body(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_BBOX;
	self->model = "models/monsters/commandr/tris.md2";
	self->s.modelindex = gi.modelindex(self->model);
	VectorSet(self->mins, -32, -32, 0);
	VectorSet(self->maxs, 32, 32, 48);
	self->use = commander_body_use;
	self->takedamage = DAMAGE_YES;
	self->s.renderfx |= RF_FRAMELERP;

	if (g_commanderbody_nogod->value)
	{
		self->deadflag = DEAD_DEAD;
		self->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
		self->die = commander_body_die;
	}
	else
	{
		self->flags = FL_GODMODE;
	}

	gi.linkentity(self);

	gi.soundindex("tank/thud.wav");
	gi.soundindex("tank/pain.wav");

	self->think = commander_body_drop;
	self->nextthink = level.time + 5 * FRAMETIME;
}

/* ===================================================== */

/*
 * QUAKED misc_banner (1 .5 0) (-4 -4 -4) (4 4 4)
 *
 * The origin is the bottom of the banner.
 * The banner is 128 tall.
 */
void
misc_banner_think(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->s.frame = (ent->s.frame + 1) % 16;
	ent->nextthink = level.time + FRAMETIME;
}

void
SP_misc_banner(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/objects/banner/tris.md2");
	ent->s.frame = randk() % 16;
	gi.linkentity(ent);

	ent->think = misc_banner_think;
	ent->nextthink = level.time + FRAMETIME;
}

/* ===================================================== */

/*
 * QUAKED misc_deadsoldier (1 .5 0) (-16 -16 0) (16 16 16) ON_BACK ON_STOMACH BACK_DECAP FETAL_POS SIT_DECAP IMPALED
 *
 * This is the dead player model. Comes in 6 exciting different poses!
 */
void
misc_deadsoldier_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker /* unused */,
	int damage, const vec3_t point /* unused */)
{
	int n;

	if (!self)
	{
		return;
	}

	if (self->health > -80)
	{
		return;
	}

	gi.sound(self, CHAN_BODY, gi.soundindex("misc/udeath.wav"), 1, ATTN_NORM, 0);

	for (n = 0; n < 4; n++)
	{
		ThrowGib(self, NULL, damage, GIB_ORGANIC);
	}

	ThrowHead(self, NULL, damage, GIB_ORGANIC);
}

void
SP_misc_deadsoldier(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (deathmatch->value)
	{
		/* auto-remove for deathmatch */
		G_FreeEdict(ent);
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->s.modelindex = gi.modelindex("models/deadbods/dude/tris.md2");

	/* Defaults to frame 0 */
	if (ent->spawnflags & 2)
	{
		ent->s.frame = 1;
	}
	else if (ent->spawnflags & 4)
	{
		ent->s.frame = 2;
	}
	else if (ent->spawnflags & 8)
	{
		ent->s.frame = 3;
	}
	else if (ent->spawnflags & 16)
	{
		ent->s.frame = 4;
	}
	else if (ent->spawnflags & 32)
	{
		ent->s.frame = 5;
	}
	else
	{
		ent->s.frame = 0;
	}

	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 16);
	ent->deadflag = DEAD_DEAD;
	ent->takedamage = DAMAGE_YES;
	ent->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
	ent->die = misc_deadsoldier_die;
	ent->monsterinfo.aiflags |= AI_GOOD_GUY;

	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_viper (1 .5 0) (-16 -16 0) (16 16 32)
 *
 * This is the Viper for the flyby bombing.
 * It is trigger_spawned, so you must have something use it for it to show up.
 * There must be a path for it to follow once it is activated.
 *
 * "speed"		How fast the Viper should fly
 */

extern void train_use(edict_t *self, edict_t *other, edict_t *activator);
extern void func_train_find(edict_t *self);

void
misc_viper_use(edict_t *self, edict_t *other, edict_t *activator)
{
	if (!self || !other || !activator)
	{
		return;
	}

	self->svflags &= ~SVF_NOCLIENT;
	self->use = train_use;
	train_use(self, other, activator);
}

void
SP_misc_viper(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!ent->target)
	{
		gi.dprintf("%s without a target at %s\n", ent->classname,
			vtos(ent->absmin));
		G_FreeEdict(ent);
		return;
	}

	if (!ent->speed)
	{
		ent->speed = 300;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/ships/viper/tris.md2");
	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 32);

	ent->think = func_train_find;
	ent->nextthink = level.time + FRAMETIME;
	ent->use = misc_viper_use;
	ent->svflags |= SVF_NOCLIENT;
	ent->moveinfo.accel = ent->moveinfo.decel = ent->moveinfo.speed =
		ent->speed;

	gi.linkentity(ent);
}

/*
 * QUAKED misc_crashviper (1 .5 0) (-176 -120 -24) (176 120 72)
 * This is a large viper about to crash
 */
void
SP_misc_crashviper(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!ent->target)
	{
		gi.dprintf("%s without a target at %s\n", ent->classname,
			vtos(ent->absmin));
		G_FreeEdict(ent);
		return;
	}

	if (!ent->speed)
	{
		ent->speed = 300;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/ships/bigviper/tris.md2");
	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 32);

	ent->think = func_train_find;
	ent->nextthink = level.time + FRAMETIME;
	ent->use = misc_viper_use;
	ent->svflags |= SVF_NOCLIENT;
	ent->moveinfo.accel = ent->moveinfo.decel = ent->moveinfo.speed = ent->speed;

	gi.linkentity(ent);
}

/*
 * QUAKED misc_bigviper (1 .5 0) (-176 -120 -24) (176 120 72)
 *
 * This is a large stationary viper as seen in Paul's intro
 */
void
SP_misc_bigviper(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -176, -120, -24);
	VectorSet(ent->maxs, 176, 120, 72);
	ent->s.modelindex = gi.modelindex("models/ships/bigviper/tris.md2");
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_viper_bomb (1 0 0) (-8 -8 -8) (8 8 8)
 *
 * "dmg"	how much boom should the bomb make?
 */
void
misc_viper_bomb_touch(edict_t *self, edict_t *other /* unused */, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self)
	{
		return;
	}

	G_UseTargets(self, self->activator);

	self->s.origin[2] = self->absmin[2] + 1;
	T_RadiusDamage(self, self, self->dmg, NULL, self->dmg + 40, MOD_BOMB);
	BecomeExplosion2(self);
}

void
misc_viper_bomb_prethink(edict_t *self)
{
	vec3_t v;
	float diff;

	if (!self)
	{
		return;
	}

	self->groundentity = NULL;

	diff = self->timestamp - level.time;

	if (diff < -1.0)
	{
		diff = -1.0;
	}

	VectorScale(self->moveinfo.dir, 1.0 + diff, v);
	v[2] = diff;

	diff = self->s.angles[ROLL];
	vectoangles(v, self->s.angles);
	self->s.angles[ROLL] = diff + 10;
}

void
misc_viper_bomb_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	edict_t *viper;

	if (!self || !activator)
	{
		return;
	}

	self->solid = SOLID_BBOX;
	self->svflags &= ~SVF_NOCLIENT;
	self->s.effects |= EF_ROCKET;
	self->use = NULL;
	self->movetype = MOVETYPE_TOSS;
	self->prethink = misc_viper_bomb_prethink;
	self->touch = misc_viper_bomb_touch;
	self->activator = activator;

	viper = G_Find(NULL, FOFS(classname), "misc_viper");
	VectorScale(viper->moveinfo.dir, viper->moveinfo.speed, self->velocity);

	self->timestamp = level.time;
	VectorCopy(viper->moveinfo.dir, self->moveinfo.dir);
}

void
SP_misc_viper_bomb(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	VectorSet(self->mins, -8, -8, -8);
	VectorSet(self->maxs, 8, 8, 8);

	self->s.modelindex = gi.modelindex("models/objects/bomb/tris.md2");

	if (!self->dmg)
	{
		self->dmg = 1000;
	}

	self->use = misc_viper_bomb_use;
	self->svflags |= SVF_NOCLIENT;

	gi.linkentity(self);
}

/*
 * QUAKED misc_viper_missile (1 0 0) (-8 -8 -8) (8 8 8)
 * "dmg"	how much boom should the bomb make? the default value is 250
 */

void
misc_viper_missile_use(edict_t *self, edict_t *other, edict_t *activator)
{
	vec3_t forward, right, up;
	vec3_t start, dir;
	vec3_t vec;

	if (!self)
	{
		return;
	}

	AngleVectors(self->s.angles, forward, right, up);

	self->enemy = G_Find(NULL, FOFS(targetname), self->target);

	VectorCopy(self->enemy->s.origin, vec);

	VectorCopy(self->s.origin, start);
	VectorSubtract(vec, start, dir);
	VectorNormalize(dir);

	monster_fire_rocket(self, start, dir, self->dmg, 500, MZ2_CHICK_ROCKET_1);

	self->nextthink = level.time + 0.1;
	self->think = G_FreeEdict;
}

void
SP_misc_viper_missile(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	VectorSet(self->mins, -8, -8, -8);
	VectorSet(self->maxs, 8, 8, 8);

	if (!self->dmg)
	{
		self->dmg = 250;
	}

	self->s.modelindex = gi.modelindex("models/objects/bomb/tris.md2");

	self->use = misc_viper_missile_use;
	self->svflags |= SVF_NOCLIENT;

	gi.linkentity(self);
}

/*
 * QUAKED misc_strogg_ship (1 .5 0) (-16 -16 0) (16 16 32)
 *
 * This is a Storgg ship for the flybys.
 * It is trigger_spawned, so you must have something use it for it to show up.
 * There must be a path for it to follow once it is activated.
 *
 * "speed"		How fast it should fly
 */

extern void train_use(edict_t *self, edict_t *other, edict_t *activator);
extern void func_train_find(edict_t *self);

void
misc_strogg_ship_use(edict_t *self, edict_t *other /* other */, edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	self->svflags &= ~SVF_NOCLIENT;
	self->use = train_use;
	train_use(self, other, activator);
}

void
SP_misc_strogg_ship(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!ent->target)
	{
		gi.dprintf("%s without a target at %s\n", ent->classname,
			vtos(ent->absmin));
		G_FreeEdict(ent);
		return;
	}

	if (!ent->speed)
	{
		ent->speed = 300;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/ships/strogg1/tris.md2");
	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 32);

	ent->think = func_train_find;
	ent->nextthink = level.time + FRAMETIME;
	ent->use = misc_strogg_ship_use;
	ent->svflags |= SVF_NOCLIENT;
	ent->moveinfo.accel = ent->moveinfo.decel =
		ent->moveinfo.speed = ent->speed;

	gi.linkentity(ent);
}

/*
 * QUAKED misc_transport (1 0 0) (-8 -8 -8) (8 8 8) TRIGGER_SPAWN
 * Maxx's transport at end of game
 */
void
SP_misc_transport(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!ent->target)
	{
		gi.dprintf("%s without a target at %s\n", ent->classname,
			vtos(ent->absmin));
		G_FreeEdict(ent);
		return;
	}

	if (!ent->speed)
	{
		ent->speed = 300;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_NOT;
	ent->s.modelindex = gi.modelindex("models/objects/ship/tris.md2");

	VectorSet(ent->mins, -16, -16, 0);
	VectorSet(ent->maxs, 16, 16, 32);

	ent->think = func_train_find;
	ent->nextthink = level.time + FRAMETIME;
	ent->use = misc_strogg_ship_use;
	ent->svflags |= SVF_NOCLIENT;
	ent->moveinfo.accel = ent->moveinfo.decel = ent->moveinfo.speed = ent->speed;

	if (!(ent->spawnflags & SPAWNFLAG_TRAIN_START_ON))
	{
		ent->spawnflags |= SPAWNFLAG_TRAIN_START_ON;
	}

	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_satellite_dish (1 .5 0) (-64 -64 0) (64 64 128)
 */
void
misc_satellite_dish_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->s.frame++;

	if (self->s.frame < 38)
	{
		self->nextthink = level.time + FRAMETIME;
	}
}

void
misc_satellite_dish_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->s.frame = 0;
	self->think = misc_satellite_dish_think;
	self->nextthink = level.time + FRAMETIME;
}

void
SP_misc_satellite_dish(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -64, -64, 0);
	VectorSet(ent->maxs, 64, 64, 128);
	ent->s.modelindex = gi.modelindex("models/objects/satellite/tris.md2");
	ent->use = misc_satellite_dish_use;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED light_mine1 (0 1 0) (-2 -2 -12) (2 2 12)
 */
void
SP_light_mine1(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->s.modelindex =
		gi.modelindex("models/objects/minelite/light1/tris.md2");
	gi.linkentity(ent);
}

/*
 * QUAKED light_mine2 (0 1 0) (-2 -2 -12) (2 2 12)
 */
void
SP_light_mine2(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_BBOX;
	ent->s.modelindex =
		gi.modelindex("models/objects/minelite/light2/tris.md2");
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED misc_gib_arm (1 0 0) (-8 -8 -8) (8 8 8)
 *
 * Intended for use with the target_spawner
 */
void
SP_misc_gib_arm(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/gibs/arm/tris.md2");
	ent->solid = SOLID_BBOX;
	ent->s.effects |= EF_GIB;
	ent->takedamage = DAMAGE_YES;
	ent->die = gib_die;
	ent->movetype = MOVETYPE_TOSS;
	ent->svflags |= SVF_MONSTER;
	ent->deadflag = DEAD_DEAD;
	ent->avelocity[0] = random() * 200;
	ent->avelocity[1] = random() * 200;
	ent->avelocity[2] = random() * 200;
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + 30;
	gi.linkentity(ent);
}

/*
 * QUAKED misc_gib_leg (1 0 0) (-8 -8 -8) (8 8 8)
 * Intended for use with the target_spawner
 */
void
SP_misc_gib_leg(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/gibs/leg/tris.md2");
	ent->solid = SOLID_BBOX;
	ent->s.effects |= EF_GIB;
	ent->takedamage = DAMAGE_YES;
	ent->die = gib_die;
	ent->movetype = MOVETYPE_TOSS;
	ent->svflags |= SVF_MONSTER;
	ent->deadflag = DEAD_DEAD;
	ent->avelocity[0] = random() * 200;
	ent->avelocity[1] = random() * 200;
	ent->avelocity[2] = random() * 200;
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + 30;
	gi.linkentity(ent);
}

/*
 * QUAKED misc_gib_head (1 0 0) (-8 -8 -8) (8 8 8)
 * Intended for use with the target_spawner
 */
void
SP_misc_gib_head(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/gibs/head/tris.md2");
	ent->solid = SOLID_BBOX;
	ent->s.effects |= EF_GIB;
	ent->takedamage = DAMAGE_YES;
	ent->die = gib_die;
	ent->movetype = MOVETYPE_TOSS;
	ent->svflags |= SVF_MONSTER;
	ent->deadflag = DEAD_DEAD;
	ent->avelocity[0] = random() * 200;
	ent->avelocity[1] = random() * 200;
	ent->avelocity[2] = random() * 200;
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + 30;
	gi.linkentity(ent);
}

/* ===================================================== */

/*
 * QUAKED target_character (0 0 1) ?
 *
 * used with target_string (must be on same "team")
 * "count" is position in the string (starts at 1)
 */
#define TARGET_CHAR_DASH 10
#define TARGET_CHAR_COLON 11
#define TARGET_CHAR_BLANK 12

static int
_target_character_getframe(char c)
{
	if ((c >= '0') && (c <= '9'))
	{
		return c - '0';
	}

	if (c == '-')
	{
		return TARGET_CHAR_DASH;
	}

	if (c == ':')
	{
		return TARGET_CHAR_COLON;
	}

	return TARGET_CHAR_BLANK;
}

void
SP_target_character(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_PUSH;
	gi.setmodel(self, self->model);
	self->solid = SOLID_BSP;
	self->s.frame = TARGET_CHAR_BLANK;
	gi.linkentity(self);
}

/* ===================================================== */

/*
 * QUAKED target_string (0 0 1) (-8 -8 -8) (8 8 8)
 */
static void
_target_string_apply(edict_t *tm, const char *str)
{
	edict_t *e;
	size_t l;

	l = str ? strlen(str) : 0;

	for (e = tm; e && e->inuse; e = e->teamchain)
	{
		if (e->count > 0)
		{
			size_t n;

			n = e->count - 1;
			e->s.frame = _target_character_getframe((n < l) ? str[n] : ' ');
		}
	}
}

void
target_string_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	_target_string_apply(self->teammaster, self->message);
}

void
SP_target_string(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->message)
	{
		self->message = "";
	}

	self->use = target_string_use;
}

/* ===================================================== */

/*
 * QUAKED func_clock (0 0 1) (-8 -8 -8) (8 8 8) TIMER_UP TIMER_DOWN START_OFF MULTI_USE
 *
 * target a target_string with this
 *
 * The default is to be a time of day clock
 *
 * TIMER_UP and TIMER_DOWN run for "count" seconds and the fire "pathtarget"
 * If START_OFF, this entity must be used before it starts
 *
 * "style"	0 "xx"
 *          1 "xx:xx"
 *          2 "xx:xx:xx"
 */
#define FUNC_CLOCK_SF_UP 1
#define FUNC_CLOCK_SF_DOWN 2
#define FUNC_CLOCK_SF_OFF 4
#define FUNC_CLOCK_SF_MULUSE 8

#define CLOCK_TYPE_S 0
#define CLOCK_TYPE_MS 1
#define CLOCK_TYPE_HMS 2

#define CLOCK_MESSAGE_SIZE 16

static void
func_clock_reset(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->activator = NULL;

	if (self->spawnflags & FUNC_CLOCK_SF_UP)
	{
		self->health = 0;
	}
	else if (self->spawnflags & FUNC_CLOCK_SF_DOWN)
	{
		self->health = self->count;
	}
}

static void
func_clock_format_counter(int type, int t, char *str, size_t str_sz)
{
	if (!str || !str_sz)
	{
		return;
	}

	switch (type)
	{
		case CLOCK_TYPE_S:
			Com_sprintf(str, str_sz, "%2i", t);
			break;
		case CLOCK_TYPE_MS:
			Com_sprintf(str, str_sz, "%2i:%02i",
				t / 60, t % 60);
			break;
		case CLOCK_TYPE_HMS:
			Com_sprintf(str, str_sz, "%2i:%02i:%02i",
				t / 3600,
				(t - ((t / 3600) * 3600)) / 60,
				t % 60);
			break;
		default:
			*str = '\0';
	}
}

static void
func_clock_format_currtime(char *str, size_t str_sz)
{
	struct tm *ltime;
	struct tm ltime_buffer; // optech2: for Q_localtime_r
	time_t gmtime;

	if (!str || !str_sz)
	{
		return;
	}

	time(&gmtime);
	ltime = Q_localtime_r(&gmtime, &ltime_buffer);

	if (!ltime)
	{
		*str = '\0';
		return;
	}

	Com_sprintf(str, str_sz, "%2i:%02i:%02i",
		ltime->tm_hour, ltime->tm_min, ltime->tm_sec);
}

static qboolean
ent_is_target_string(const edict_t *e)
{
	return (e && e->inuse &&
			   e->classname && strcmp(e->classname, "target_string") == 0)
			   ? true
			   : false;
}

static qboolean
_func_clock_check_strent(edict_t *self)
{
	if (ent_is_target_string(self->enemy))
	{
		return true;
	}

	self->enemy = G_Find(NULL, FOFS(targetname), self->target);

	if (!ent_is_target_string(self->enemy))
	{
		self->enemy = NULL;
		return false;
	}

	return true;
}

void
func_clock_think(edict_t *self)
{
	char str[CLOCK_MESSAGE_SIZE];

	if (!self)
	{
		return;
	}

	if (_func_clock_check_strent(self))
	{
		*str = '\0';

		if (self->spawnflags & (FUNC_CLOCK_SF_UP | FUNC_CLOCK_SF_DOWN))
		{
			func_clock_format_counter(self->style, self->health, str, sizeof(str));
		}
		else
		{
			func_clock_format_currtime(str, sizeof(str));
		}

		_target_string_apply(self->enemy->teammaster, str);
	}

	if (self->spawnflags & FUNC_CLOCK_SF_UP)
	{
		self->health++;
	}
	else if (self->spawnflags & FUNC_CLOCK_SF_DOWN)
	{
		self->health--;
	}

	if (((self->spawnflags & FUNC_CLOCK_SF_UP) && (self->health > self->count)) ||
		((self->spawnflags & FUNC_CLOCK_SF_DOWN) && (self->health < 0)))
	{
		if (self->pathtarget)
		{
			char *savetarget;
			char *savemessage;

			savetarget = self->target;
			savemessage = self->message;
			self->target = self->pathtarget;
			self->message = NULL;
			G_UseTargets(self, self->activator);
			self->target = savetarget;
			self->message = savemessage;
		}

		if (!(self->spawnflags & FUNC_CLOCK_SF_MULUSE))
		{
			self->think = G_FreeEdict;
			self->nextthink = level.time + 1;
			return;
		}

		func_clock_reset(self);

		if (self->spawnflags & FUNC_CLOCK_SF_OFF)
		{
			return;
		}
	}

	self->nextthink = level.time + 1;
}

void
func_clock_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	if (!self->think)
	{
		return;
	}

	if (!(self->spawnflags & FUNC_CLOCK_SF_MULUSE))
	{
		self->use = NULL;
	}

	if (self->activator)
	{
		return;
	}

	self->activator = activator;
	self->think(self);
}

void
SP_func_clock(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->target)
	{
		gi.dprintf("%s with no target at %s\n", self->classname,
			vtos(self->s.origin));

		G_FreeEdict(self);
		return;
	}

	if ((self->spawnflags & FUNC_CLOCK_SF_DOWN) &&
		(self->count <= 0))
	{
		gi.dprintf("%s with no count at %s\n", self->classname,
			vtos(self->s.origin));

		G_FreeEdict(self);
		return;
	}

	if ((self->spawnflags & FUNC_CLOCK_SF_UP) &&
		(self->count <= 0))
	{
		self->count = 3600;
	}

	func_clock_reset(self);

	self->think = func_clock_think;

	if (self->spawnflags & FUNC_CLOCK_SF_OFF)
	{
		self->use = func_clock_use;
	}
	else
	{
		self->nextthink = level.time + 1;
	}
}

/* ================================================================================= */

#define SPAWNFLAG_TELEPORTER_NO_SOUND 1
#define SPAWNFLAG_TELEPORTER_NO_TELEPORT_EFFECT 2

void
teleporter_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	edict_t *dest;
	int i;

	if (!self || !other)
	{
		return;
	}

	if (!other->client)
	{
		/* optech2: a monster whose path takes this teleporter */
		if (monster_on_nav_teleport(other))
		{
			monster_nav_teleport(other, G_Find(NULL, FOFS(targetname), self->target));
		}

		return;
	}

	dest = G_Find(NULL, FOFS(targetname), self->target);

	if (!dest)
	{
		gi.dprintf("Couldn't find destination\n");
		return;
	}

	CTFPlayerResetGrapple(other);

	/* unlink to make sure it can't possibly interfere with KillBox */
	gi.unlinkentity(other);

	VectorCopy(dest->s.origin, other->s.origin);
	VectorCopy(dest->s.origin, other->s.old_origin);
	other->s.origin[2] += 10;

	/* clear the velocity and hold them in place briefly */
	VectorClear(other->velocity);
	other->client->ps.pmove.pm_time = 160 >> 3; /* hold time */
	other->client->ps.pmove.pm_flags |= PMF_TIME_TELEPORT;

	/* draw the teleport splash at source and on the player */
	if (!(self->spawnflags & SPAWNFLAG_TELEPORTER_NO_TELEPORT_EFFECT))
	{
		self->owner->s.event = EV_PLAYER_TELEPORT;
		other->s.event = EV_PLAYER_TELEPORT;
	}
	else
	{
		self->owner->s.event = EV_OTHER_TELEPORT;
		other->s.event = EV_OTHER_TELEPORT;
	}

	/* set angles */
	for (i = 0; i < 3; i++)
	{
		other->client->ps.pmove.delta_angles[i] = ANGLE2SHORT(
			dest->s.angles[i] - other->client->resp.cmd_angles[i]);
	}

	VectorClear(other->s.angles);
	VectorClear(other->client->ps.viewangles);
	VectorClear(other->client->v_angle);

	/* kill anything at the destination */
	KillBox(other);

	gi.linkentity(other);
}

#define SPAWNFLAG_TEMEPORTER_N64_EFFECT 4

/*
 * QUAKED misc_teleporter (1 0 0) (-32 -32 -24) (32 32 -16)
 *
 * Stepping onto this disc will teleport players to the targeted misc_teleporter_dest object.
 */
void
SP_misc_teleporter(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	edict_t *trig;

	gi.setmodel(ent, "models/objects/dmspot/tris.md2");
	ent->s.skinnum = 1;
	if (level.is_n64 || ent->spawnflags & SPAWNFLAG_TEMEPORTER_N64_EFFECT)
	{
		ent->rrs.effects = EF_TELEPORTER2;
	}
	else
	{
		ent->s.effects = EF_TELEPORTER;
	}

	if (!(ent->spawnflags & SPAWNFLAG_TELEPORTER_NO_SOUND))
	{
		ent->s.sound = gi.soundindex("world/amb10.wav");
	}

	ent->solid = SOLID_BBOX;

	VectorSet(ent->mins, -32, -32, -24);
	VectorSet(ent->maxs, 32, 32, -16);
	gi.linkentity(ent);

	/* N64 has some of these for visual effects */
	if (!ent->target)
	{
		gi.dprintf("teleporter without a target.\n");
		G_FreeEdict(ent);
		return;
	}

	trig = G_Spawn();
	trig->touch = teleporter_touch;
	trig->solid = SOLID_TRIGGER;
	trig->target = ent->target;
	trig->owner = ent;
	VectorCopy(ent->s.origin, trig->s.origin);
	VectorSet(trig->mins, -8, -8, 8);
	VectorSet(trig->maxs, 8, 8, 24);
	gi.linkentity(trig);
}

/*
 * QUAKED misc_teleporter_dest (1 0 0) (-32 -32 -24) (32 32 -16)
 *
 * Point teleporters at these.
 */
void
SP_misc_teleporter_dest(edict_t *ent)
{
	/* Paril-KEX N64 doesn't display these */
	if (!ent || level.is_n64)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/dmspot/tris.md2");
	ent->s.skinnum = 0;
	ent->solid = SOLID_BBOX;
	VectorSet(ent->mins, -32, -32, -24);
	VectorSet(ent->maxs, 32, 32, -16);
	gi.linkentity(ent);
}

/*
 * QUAKED misc_amb4 (1 0 0) (-16 -16 -16) (16 16 16)
 * Mal's amb4 loop entity
 */
static int amb4sound;

void
amb4_think(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->nextthink = level.time + 2.0;
	gi.sound(ent, CHAN_VOICE, amb4sound, 1, ATTN_NONE, 0);
}

void
SP_misc_amb4(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->think = amb4_think;
	ent->nextthink = level.time + 1;
	amb4sound = gi.soundindex("world/amb4.wav");
	gi.linkentity(ent);
}

/*
 * QUAKED misc_nuke (1 0 0) (-16 -16 -16) (16 16 16)
 */
void
use_nuke(edict_t *self, edict_t *other, edict_t *activator)
{
	edict_t *from = g_edicts;

	if (!self)
	{
		return;
	}

	for (; from < &g_edicts[globals.num_edicts]; from++)
	{
		if (from == self)
		{
			continue;
		}

		if (from->client)
		{
			T_Damage(from, self, self, vec3_origin, from->s.origin,
				vec3_origin, 100000, 1, 0, MOD_TRAP);
		}
		else if (from->svflags & SVF_MONSTER)
		{
			G_FreeEdict(from);
		}
	}

	self->use = NULL;
}

void
SP_misc_nuke(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->use = use_nuke;
}

void
misc_nuke_core_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->svflags & SVF_NOCLIENT)
	{
		self->svflags &= ~SVF_NOCLIENT;
	}
	else
	{
		self->svflags |= SVF_NOCLIENT;
	}
}

/*
 * QUAKED misc_nuke_core (1 0 0) (-16 -16 -16) (16 16 16)
 *
 * toggles visible/not visible. starts visible.
 */
void
SP_misc_nuke_core(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	gi.setmodel(ent, "models/objects/core/tris.md2");
	gi.linkentity(ent);

	ent->use = misc_nuke_core_use;
}

/*
 * QUAKED misc_flare (1.0 1.0 0.0) (-32 -32 -32) (32 32 32) RED GREEN BLUE LOCK_ANGLE
 * Creates a flare seen in the N64 version.
 */
#define SPAWNFLAG_FLARE_RED 1
#define SPAWNFLAG_FLARE_GREEN 2
#define SPAWNFLAG_FLARE_BLUE 4
#define SPAWNFLAG_FLARE_LOCK_ANGLE 8

void
misc_flare_use(edict_t *self, edict_t *other, edict_t *activator)
{
	self->svflags ^= SVF_NOCLIENT;
	gi.linkentity(self);
}

void
SP_misc_flare(edict_t *ent)
{
	int i;

	ent->s.modelindex = gi.modelindex("misc/flare.tga");
	ent->s.frame = 0;
	ent->s.renderfx = RF_FLARE;
	ent->solid = SOLID_NOT;

	/* Radius saved to scale */
	for (i = 0; i < 3; i++)
	{
		ent->rrs.scale[i] = st.radius;
	}

	if (ent->spawnflags & SPAWNFLAG_FLARE_RED)
	{
		ent->s.renderfx |= RF_SHELL_RED;
	}

	if (ent->spawnflags & SPAWNFLAG_FLARE_GREEN)
	{
		ent->s.renderfx |= RF_SHELL_GREEN;
	}

	if (ent->spawnflags & SPAWNFLAG_FLARE_BLUE)
	{
		ent->s.renderfx |= RF_SHELL_BLUE;
	}

	if (ent->spawnflags & SPAWNFLAG_FLARE_LOCK_ANGLE)
	{
		ent->s.renderfx |= RF_FLARE_LOCK_ANGLE;
	}

	if (st.image && *st.image)
	{
		ent->s.renderfx |= RF_CUSTOMSKIN;
		ent->s.modelindex = gi.modelindex(st.image);
	}

	VectorSet(ent->mins, -32, -32, -32);
	VectorSet(ent->maxs, 32, 32, 32);

	ent->s.modelindex2 = Q_max(st.fade_start_dist, 0);
	ent->s.modelindex3 = Q_max(st.fade_end_dist, 0);
	ent->s.skinnum = st.rgba;
	if (!ent->s.skinnum)
	{
		ent->s.skinnum = -1;
	}

	if (ent->targetname)
	{
		ent->use = misc_flare_use;
	}

	gi.linkentity(ent);
}

void
misc_hologram_think(edict_t *ent)
{
	ent->s.angles[1] += 100 * FRAMETIME;
	ent->nextthink = level.time + FRAMETIME;
	ent->rrs.alpha = 0.2f + 0.4f * random(); /* 0.2..0.6 */
}

void misc_hologram_infinity_think(edict_t *self);

void
misc_hologram_infinity_destroy(edict_t *self)
{
	self->s.modelindex = 0;
	self->spawnflags |= 1;
	self->think = misc_hologram_infinity_think;
}

void
misc_hologram_infinity_gib(edict_t *self)
{
	int i;

	/* Gib explosion, throw 8 hologram gibs */
	for (i = 0; i < 8; i++)
	{
		const char *model;
		float rnd;

		rnd = frandk();

		if (rnd < 0.25f)
		{
			model = "models/objects/gibs/blood/tris.md2";
		}
		else if (rnd < 0.5f)
		{
			model = "models/objects/gibs/meat1/tris.md2";
		}
		else if (rnd < 0.75f)
		{
			model = "models/objects/gibs/meat2/tris.md2";
		}
		else
		{
			model = "models/objects/gibs/meat3/tris.md2";
		}

		ThrowGib(self, model, 8, GIB_ORGANIC);
	}

	M_SetAnimGroupFrame(self, "headless", false);
	self->think = misc_hologram_infinity_destroy;
	self->nextthink = level.time + 2.0f;
}

void
misc_hologram_infinity_think(edict_t *self)
{
	/* Animate flicker */
	if (self->s.modelindex != 0)
	{
		int ofs_frames = 0, num_frames = 1;

		M_SetAnimGroupFrameValues(self, "headless", &ofs_frames, &num_frames, 0);

		self->s.frame++;
		if (self->s.frame >= ofs_frames)
		{
			self->s.frame = 0;
		}
	}

	/* hologram flicker */
	self->rrs.alpha = 0.2f + 0.4f * random(); /* 0.2..0.6 */
	self->nextthink = level.time + FRAMETIME;
}

/*
 * Player interaction with hologram.
 */
void
misc_hologram_infinity_use(edict_t *self, edict_t *other /* unused */,
	edict_t *activator /* unused */)
{
	self->s.modelindex = gi.modelindex("models/objects/holo/tris.md2");

	if (self->spawnflags & 1)
	{
		self->spawnflags &= ~1;
		self->think = misc_hologram_infinity_think;
	}
	else
	{
		/* trigger gib explosion next think */
		self->think = misc_hologram_infinity_gib;
	}
}

/*
 * QUAKED misc_hologram (1.0 1.0 0.0) (-16 -16 0) (16 16 32)
 *
 * Ship hologram seen in the N64 version or infinity hologram.
 */
void
SP_misc_hologram(edict_t *ent)
{
	const dmdxframegroup_t *frames;
	int num, modelindex;

	ent->solid = SOLID_NOT;
	ent->rrs.effects = EF_HOLOGRAM;

	/* Check infinity hologram model */
	modelindex = gi.modelindex("models/objects/holo/tris.md2");
	frames = gi.GetModelInfo(modelindex, &num, NULL, NULL);

	if (frames && (num > 0))
	{
		ent->s.modelindex = 0;
		ent->use = misc_hologram_infinity_use;
		ent->think = misc_hologram_infinity_think;
	}
	else
	{
		ent->think = misc_hologram_think;
		VectorSet(ent->rrs.scale, 0.75f, 0.75f, 0.75f);
	}

	ent->nextthink = level.time + FRAMETIME;
	ent->rrs.alpha = 0.2f + 0.4f * random(); /* 0.2..0.6 */

	gi.linkentity(ent);
}

void
misc_lightning_think(edict_t *self)
{
	/* Randomly decide whether to play thunder sound or just reschedule */
	if (frandk() < 0.38f)
	{
		/* Schedule another quick think without sound */
		self->nextthink = level.time + frandk();
	}
	else
	{
		float attenuation = 0.0f;
		float volume = 1.0f;
		char *soundname;
		int soundindex;

		/* Play thunder sound effect */
		if (frandk() >= 0.5f)
		{
			soundname = "world/amb2.wav";
		}
		else
		{
			soundname = "world/amb1.wav";
		}

		soundindex = gi.soundindex(soundname);
		gi.positioned_sound(self->s.origin, self, CHAN_AUTO, soundindex, 1.0, ATTN_NORM, 0);
		gi.sound(self, CHAN_AUTO, soundindex, volume, attenuation, 0);

		/* Schedule next thunder event */
		self->nextthink = level.time + 38.0f + frandk() * 28.0f;
	}
}

/*
 * QUAKED misc_lightning (.5 .5 .5) (0 0 0) (0 0 0)
 *
 * Infinity: Lightning sound spawner.
 */
void
SP_misc_lightning(edict_t *self)
{
	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->touch = NULL;

	VectorClear(self->mins);
	VectorClear(self->maxs);

	self->s.modelindex = 0;
	self->classname = "misc_lightning";

	self->think = misc_lightning_think;
	self->nextthink = level.time + 8.0f + frandk() * 8.0f;

	gi.linkentity(self);
}

void
misc_text_caption_use(edict_t *self, edict_t *other, edict_t *activator)
{
	char filepath[MAX_QPATH];
	void *raw = NULL;
	int len;

	if (!self || !self->message || !activator || !activator->client)
	{
		return;
	}

	if (!strncmp(self->message, "infinity/", 9) ||
		!strncmp(self->message, "infinity\\", 9))
	{
		/* infinity demo has infinity prefix */
		Q_strlcpy(filepath, self->message + 9, sizeof(filepath));
	}
	else
	{
		Q_strlcpy(filepath, self->message, sizeof(filepath));
	}

	Q_replacebackslash(filepath);

	len = gi.LoadFile(filepath, &raw);
	if (len > 0 && raw)
	{
		char *buf;

		buf = malloc(len + 1);
		if (buf)
		{
			memcpy(buf, raw, len);
			buf[len] = 0;
			gi.centerprintf(activator, "%s", buf);
			free(buf);
		}

		gi.FreeFile(raw);
		return;
	}
}

/*
 * QUAKED misc_text_caption (0.5 0.5 0.5) (0 0 0) (0 0 0)
 *
 * Infinity: show text from file.
 */
void
SP_misc_text_caption(edict_t *self)
{
	if (deathmatch->value || !self || !self->message)
	{
		G_FreeEdict(self);
		return;
	}

	self->s.modelindex = 0;
	self->solid = SOLID_NOT;
	self->use = misc_text_caption_use;
	gi.linkentity(self);
}

void
misc_rain_touch(edict_t *self, edict_t *other, const cplane_t *plane,
	const csurface_t *surf)
{
	G_FreeEdict(self);
}

/*
 * Spawns a single raindrop entity with randomized position and downward velocity.
 */
static void
ThrowRainDropGib(edict_t *self)
{
	edict_t *ent;
	vec3_t point;

	VectorCopy(self->s.origin, point);

	/* If inside solid, remove source */
	if (gi.pointcontents(point) & MASK_SOLID)
	{
		G_FreeEdict(self);
		return;
	}

	ent = G_Spawn();
	ent->owner = self;
	ent->movetype = MOVETYPE_TOSS;
	ent->solid = SOLID_NOT;
	ent->touch = misc_rain_touch;

	VectorCopy(self->s.origin, ent->s.origin);

	/* Randomize X/Y slightly */
	ent->s.origin[0] -= frandk() * 256 - 128;
	ent->s.origin[1] -= frandk() * 256 - 128;
	ent->s.origin[2] -= 2.0f;

	/* Give downward velocity */
	ent->velocity[2] -= frandk() * 64 + 128;

	ent->s.modelindex = gi.modelindex("models/objects/rain/tris.md2");

	ent->think = G_FreeEdict;
	ent->classname = "rain";
	ent->nextthink = level.time + 2.0f;

	gi.linkentity(ent);
}

/*
 * Periodic update for rain source: plays ambient sound and spawns raindrops.
 */
void
misc_rain_think(edict_t *self)
{
	/* Occasionally play ambient rain sound */
	if ((randk() & 1) == 0)
	{
		char name[MAX_OSPATH];
		int soundindex;

		/* Pick one of several ambient rain sounds */
		snprintf(name, sizeof(name), "world/amb%i.wav", (randk() % 4) + 1);
		soundindex = gi.soundindex(name);

		gi.positioned_sound(self->s.origin, self, CHAN_AUTO, soundindex, 1.0, ATTN_NORM, 0);
	}

	/* Spawn a raindrop gib */
	ThrowRainDropGib(self);

	self->think = misc_rain_think;
	self->nextthink = level.time + FRAMETIME;
}

/*
 * QUAKED misc_rain (.5 .5 .5) (0 0 0) (0 0 0)
 *
 * Infinity: misc_rain entities.
 */
void
SP_misc_rain(edict_t *self)
{
	/* Disable in deathmatch/coop */
	if (deathmatch->value || coop->value)
	{
		G_FreeEdict(self);
		return;
	}

	/* Check if origin is inside solid contents */
	if (gi.pointcontents(self->s.origin) & MASK_SOLID)
	{
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->touch = NULL;

	self->s.modelindex = 0;

	self->think = misc_rain_think;
	self->nextthink = level.time + FRAMETIME;

	gi.linkentity(self);
}

/* Drip sound effect thinker */
void
misc_drip_touch(edict_t *self, edict_t *other, const cplane_t *plane,
	const csurface_t *surf)
{
	if (!self->s.skinnum)
	{
		float timeofs;

		timeofs = frandk();

		if (frandk() < 0.28f)
		{
			gi.sound(self, CHAN_AUTO, gi.soundindex("world/h2odrip.wav"), 1, ATTN_NORM, timeofs);
		}
		else
		{
			gi.sound(self, CHAN_AUTO, gi.soundindex("world/h2odpsph.wav"), 1, ATTN_NORM, timeofs);
		}
	}

	G_FreeEdict(self);
}

/* Spawn a drip effect entity */
static void
misc_drip_effect(edict_t *self)
{
	edict_t *ent;

	if (gi.pointcontents(self->s.origin) & MASK_WATER)
	{
		G_FreeEdict(self);
		return;
	}

	ent = G_Spawn();
	ent->owner = self;
	ent->movetype = MOVETYPE_TOSS;
	ent->solid = SOLID_NOT;
	ent->touch = misc_drip_touch;

	VectorCopy(self->s.origin, ent->s.origin);

	/* Randomize position slightly */
	ent->s.origin[0] -= frandk() * 16 - 8;
	ent->s.origin[1] -= frandk() * 16 - 8;

	ent->s.modelindex = gi.modelindex("models/objects/drip/tris.md2");

	self->s.skinnum = randk() % 3;

	ent->s.origin[2] -= 5.0f;
	ent->think = G_FreeEdict;
	ent->classname = "drip";
	ent->nextthink = level.time + 2.0f;

	gi.linkentity(ent);
}

/* Thinker for drip source */
void
misc_drip_think(edict_t *self)
{
	if (gi.pointcontents(self->s.origin) & MASK_WATER)
	{
		G_FreeEdict(self);
		return;
	}

	misc_drip_effect(self);
	self->nextthink = level.time + 1.0f + (frandk() * 2.0f);
}

/*
 * QUAKED misc_drip (.5 .5 .5) (0 0 0) (0 0 0)
 *
 * Infinity: misc_drip entities.
 */
void
SP_misc_drip(edict_t *self)
{
	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_NOT;
	self->touch = NULL;

	self->think = misc_drip_think;
	self->nextthink = level.time + 1.0f + (frandk() * 2.0f);

	gi.linkentity(self);
}

/*
 * QUAKED misc_lavaball (0 .5 .8) (-8 -8 -8) (8 8 8) NO_EXPLODE
 *
 * Lava Balls. Shamelessly copied from Quake 1, like N64 guys
 * probably did too.
 */
#define SPAWNFLAG_LAVABALL_NO_EXPLODE 1

void
fire_fly_touch(edict_t *self, edict_t *other /* unused */, const cplane_t *plane,
	const csurface_t *surf /* unused */)
{
	if (self->spawnflags & SPAWNFLAG_LAVABALL_NO_EXPLODE)
	{
		G_FreeEdict(self);
		return;
	}

	if (other->takedamage)
	{
		T_Damage(other, self, self, vec3_origin, self->s.origin, vec3_origin,
			20, 0, DAMAGE_NO, MOD_EXPLOSIVE);
	}

	if (gi.pointcontents(self->s.origin) & CONTENTS_LAVA)
	{
		G_FreeEdict(self);
	}
	else
	{
		BecomeExplosion1(self);
	}
}

void
fire_fly_think(edict_t *self)
{
	edict_t *fireball = G_Spawn();
	fireball->s.effects = EF_ROCKET | EF_GIB; /* ReRelease EF_FIREBALL */
	fireball->s.renderfx = RF_MINLIGHT;
	fireball->solid = SOLID_BBOX;
	fireball->movetype = MOVETYPE_TOSS;
	fireball->clipmask = MASK_SHOT;
	fireball->velocity[0] = crandom() * 50;
	fireball->velocity[1] = crandom() * 50;
	VectorSet(fireball->avelocity, crandom() * 360, crandom() * 360, crandom() * 360);
	fireball->velocity[2] = (self->speed * 1.75f) + (random() * 200);
	fireball->classname = "fireball";
	gi.setmodel(fireball, "models/objects/gibs/sm_meat/tris.md2");
	VectorCopy(self->s.origin, fireball->s.origin);
	fireball->nextthink = level.time + 5;
	fireball->think = G_FreeEdict;
	fireball->touch = fire_fly_touch;
	fireball->spawnflags = self->spawnflags;
	gi.linkentity(fireball);
	self->nextthink = level.time + 5.0 * random(); /* 5 seconds */
}

void
SP_misc_lavaball(edict_t *self)
{
	self->classname = "fireball";
	self->nextthink = level.time + 5.0 * random(); /* 5 seconds */
	self->think = fire_fly_think;
	if (!self->speed)
	{
		self->speed = 185;
	}
}

void
SP_info_landmark(edict_t *self)
{
	VectorCopy(self->s.origin, self->absmin);
	VectorCopy(self->s.origin, self->absmax);
}

void
misc_player_mannequin_use(edict_t *self, edict_t *other, edict_t *activator)
{
	int firstframe, lastframe;
	const char *animname = NULL;

	self->monsterinfo.aiflags |= AI_TARGET_ANGER;
	self->enemy = activator;

	switch (self->count)
	{
		case GESTURE_FLIP_OFF:
			animname = "flipoff";
			firstframe = FRAME_flip01;
			lastframe = FRAME_flip12;
			break;
		case GESTURE_SALUTE:
			animname = "salute";
			firstframe = FRAME_salute01;
			lastframe = FRAME_salute11;
			break;
		case GESTURE_TAUNT:
			animname = "taunt";
			firstframe = FRAME_taunt01;
			lastframe = FRAME_taunt17;
			break;
		case GESTURE_WAVE:
			animname = "wave";
			firstframe = FRAME_wave01;
			lastframe = FRAME_wave11;
			break;
		case GESTURE_POINT:
		default:
			animname = "point";
			firstframe = FRAME_point01;
			lastframe = FRAME_point12;
			break;
	}

	lastframe -= firstframe;
	M_SetAnimGroupFrameValues(self, animname, &firstframe, &lastframe, 0);
	lastframe += firstframe;

	self->s.frame = firstframe;
	self->monsterinfo.nextframe = lastframe;
}

void
misc_player_mannequin_think(edict_t *self)
{
	if (self->last_sound_time <= level.time)
	{
		int firstframe = FRAME_stand01, lastframe = FRAME_stand40;

		lastframe -= firstframe;
		M_SetAnimGroupFrameValues(self, "stand", &firstframe, &lastframe, 0);
		lastframe += firstframe;

		self->s.frame++;

		if ((self->monsterinfo.aiflags & AI_TARGET_ANGER) == 0)
		{
			if (self->s.frame > lastframe)
			{
				self->s.frame = firstframe;
			}
		}
		else
		{
			if (self->s.frame > self->monsterinfo.nextframe)
			{
				self->s.frame = firstframe;
				self->monsterinfo.aiflags &= ~AI_TARGET_ANGER;
				self->enemy = NULL;
			}
		}

		self->last_sound_time = level.time + FRAMETIME;
	}

	if (self->enemy)
	{
		vec3_t vec;

		VectorSubtract(self->enemy->s.origin, self->s.origin, vec);
		self->ideal_yaw = vectoyaw(vec);
		M_ChangeYaw(self);
	}

	self->nextthink = level.time + FRAMETIME;
}

static void
SetupMannequinModel(edict_t *self, int modelType, const char *weapon, const char *skin)
{
	const char *model_name = NULL;
	const char *default_skin = NULL;

	switch (modelType)
	{
		case 1:
		{
			self->s.skinnum = (MAX_CLIENTS - 1);
			model_name = "female";
			default_skin = "venus";
			break;
		}

		case 2:
		{
			self->s.skinnum = (MAX_CLIENTS - 2);
			model_name = "male";
			default_skin = "rampage";
			break;
		}

		case 3:
		{
			self->s.skinnum = (MAX_CLIENTS - 3);
			model_name = "cyborg";
			default_skin = "oni911";
			break;
		}

		default:
		{
			self->s.skinnum = (MAX_CLIENTS - 1);
			model_name = "female";
			default_skin = "venus";
			break;
		}
	}

	if (model_name)
	{
		char line[MAX_QPATH] = {0};

		snprintf(line, sizeof(line), "players/%s/tris.md2", model_name);
		self->model = ED_NewString(line, true, TAG_LEVEL);

		if (weapon)
		{
			snprintf(line, sizeof(line), "players/%s/%s.md2", model_name, weapon);
		}
		else
		{
			snprintf(line, sizeof(line), "players/%s/w_hyperblaster.md2", model_name);
		}
		self->s.modelindex2 = gi.modelindex(line);

		if (skin)
		{
			snprintf(line, sizeof(line), "%s/%s", model_name, skin);
		}
		else
		{
			snprintf(line, sizeof(line), "%s/%s", model_name, default_skin);
		}
		gi.configstring(CS_PLAYERSKINS + self->s.skinnum, line);
	}
}

/*
 * QUAKED misc_player_mannequin (1.0 1.0 0.0) (-32 -32 -32) (32 32 32)
 * Creates a player mannequin that stands around.
 *
 * NOTE: this is currently very limited, and only allows one unique model
 * from each of the three player model types.
 *
 *
 * "distance"		- Sets the type of gesture mannequin when use when triggered
 * "height"		- Sets the type of model to use ( valid numbers: 1 - 3 )
 * "goals"		- Name of the weapon to use.
 * "image"		- Name of the player skin to use.
 * "radius"		- How much to scale the model in-game
 */
void
SP_misc_player_mannequin(edict_t *self)
{
	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_BBOX;
	if (!st.effects)
	{
		self->s.effects = 0;
	}

	if (!st.renderfx)
	{
		self->s.renderfx = RF_MINLIGHT;
	}

	VectorSet(self->mins, -16, -16, -24);
	VectorSet(self->maxs, 16, 16, 32);
	self->yaw_speed = 30;
	self->ideal_yaw = 0;
	self->last_sound_time = level.time + FRAMETIME;
	self->s.modelindex = CUSTOM_PLAYER_MODEL;
	self->count = st.distance;

	SetupMannequinModel(self, st.height, st.goals, st.image);

	VectorSet(self->rrs.scale, 1.0f, 1.0f, 1.0f);
	if (ai_model_scale->value > 0.0f)
	{
		VectorSet(self->rrs.scale,
			ai_model_scale->value, ai_model_scale->value, ai_model_scale->value);
	}
	else if (st.radius > 0.0f)
	{
		VectorSet(self->rrs.scale,
			st.radius, st.radius, st.radius);
	}

	monster_sync_scale_mins_maxs(self);

	self->think = misc_player_mannequin_think;
	self->nextthink = level.time + FRAMETIME;

	if (self->targetname)
	{
		self->use = misc_player_mannequin_use;
	}

	gi.linkentity(self);
}

/* optech2: misc_model spawnflag 1: loop "count" frames from "frame" */
#define MISC_MODEL_ANIMATE 1

void
misc_model_animate(edict_t *self)
{
	int first_frame = self->style; /* frame the loop starts at */

	self->s.frame++;

	if (self->s.frame >= first_frame + self->count)
	{
		self->s.frame = first_frame;
	}

	self->nextthink = level.time + self->wait;
}

/*
 * QUAKED misc_model (1 0 0) (-8 -8 -8) (8 8 8) ANIMATE
 *
 * model   model to show (any format, e.g. models/x/y.iqm)
 * frame   frame shown (with ANIMATE: first frame of the loop)
 * ANIMATE (optech2) loop "count" frames from "frame",
 *         "wait" seconds per frame (default 0.1)
 */
void
SP_misc_model(edict_t *ent)
{
	gi.setmodel(ent, ent->model);

	if ((ent->spawnflags & MISC_MODEL_ANIMATE) && (ent->count > 1))
	{
		if (ent->wait <= 0)
		{
			ent->wait = 0.1f;
		}

		ent->style = ent->s.frame;
		ent->think = misc_model_animate;
		ent->nextthink = level.time + ent->wait;
	}

	gi.linkentity(ent);
}

/*
 * QUAKED npc_timeminder (0 1 0) (-8 -8 -8) (8 8 8)
 *
 * Anachronox: Save menu open.
 */
void
touch_npc_timeminder(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	gi.AddCommandString("menu_savegame\n");
}

void
SP_npc_timeminder(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return;
	}

	self->movetype = MOVETYPE_NONE;
	self->solid = SOLID_BBOX;
	self->touch = touch_npc_timeminder;
	self->monsterinfo.action = "idle";
	self->think = object_think;

	self->nextthink = level.time + FRAMETIME;

	gi.linkentity(self);
}

/*
 * QUAKED func_eye (0 1 0) ?
 *
 * optech2: Call of the Machine's watching eyes (re-release): turns to watch
 * the nearest player. "eye_position": the eye, forward right up from the
 * brush's origin along its angles (or "pathtarget": an info_notnull there);
 * "radius" (512) how far it sees; "vision_cone" (0.5) how wide, as a dot
 * product with its angles; "speed" (45) degrees a second it turns; its
 * targets fire the first time it sees a player.
 */
#define SPAWNFLAG_FUNC_EYE_FIRED_TARGETS 0x10000 /* optech2: internal: targets fired once */

/* optech2: the re-release's func_eye: a brush that turns to watch the nearest
   player in its view cone and radius, fires its targets the first time it
   sees one, and turns back to its own angles "wait" seconds after losing them */
void
func_eye_think(edict_t *self)
{
	edict_t *closest_player = NULL;
	float closest_dist = 0;
	vec3_t wanted_angles, forward, right, up, eye_pos;
	int i;

	for (i = 1; i <= maxclients->value; i++)
	{
		edict_t *player = &g_edicts[i];
		vec3_t dir;
		float dist;

		if (!player->inuse || !player->client || (player->svflags & SVF_NOCLIENT))
		{
			continue;
		}

		VectorSubtract(player->s.origin, self->s.origin, dir);
		dist = VectorNormalize(dir);

		if ((DotProduct(dir, self->movedir) < self->yaw_speed) || (dist >= self->dmg_radius))
		{
			continue;
		}

		if (!closest_player || (dist < closest_dist))
		{
			closest_player = player;
			closest_dist = dist;
		}
	}

	self->enemy = closest_player;

	AngleVectors(self->s.angles, forward, right, up);
	VectorCopy(self->s.origin, eye_pos);
	VectorMA(eye_pos, self->move_origin[0], forward, eye_pos);
	VectorMA(eye_pos, self->move_origin[1], right, eye_pos);
	VectorMA(eye_pos, self->move_origin[2], up, eye_pos);

	if (self->enemy)
	{
		vec3_t dir;

		if (!(self->spawnflags & SPAWNFLAG_FUNC_EYE_FIRED_TARGETS))
		{
			G_UseTargets(self, self->enemy);
			self->spawnflags |= SPAWNFLAG_FUNC_EYE_FIRED_TARGETS;
		}

		VectorSubtract(self->enemy->s.origin, eye_pos, dir);
		VectorNormalize(dir);
		vectoangles(dir, wanted_angles);
		self->s.frame = 2;
		self->timestamp = level.time + self->wait;
	}
	else if (self->timestamp <= level.time)
	{
		VectorCopy(self->move_angles, wanted_angles); /* back to neutral */
		self->s.frame = 0;
	}
	else
	{
		VectorCopy(self->s.angles, wanted_angles);
	}

	/* optech2: pitch and yaw, at most "speed" degrees a second each */
	for (i = 0; i < 2; i++)
	{
		float current = anglemod(self->s.angles[i]);
		float ideal = anglemod(wanted_angles[i]);
		float step = self->speed * level.ticktime;
		float move = ideal - current;

		if (current == ideal)
		{
			continue;
		}

		if ((ideal > current) && (move >= 180))
		{
			move -= 360;
		}
		else if ((ideal < current) && (move <= -180))
		{
			move += 360;
		}

		move = Q_clamp(move, -step, step);
		self->s.angles[i] = anglemod(current + move);
	}

	gi.linkentity(self);
	self->nextthink = level.time + level.ticktime;
}

/* optech2: the eye position from "pathtarget" (an info_notnull), then watching */
void
func_eye_setup(edict_t *self)
{
	edict_t *eye_pos = G_PickTarget(self->pathtarget);

	if (!eye_pos)
	{
		gi.dprintf("%s at %s: bad pathtarget\n", self->classname, vtos(self->s.origin));
	}
	else
	{
		VectorSubtract(eye_pos->s.origin, self->s.origin, self->move_origin);
	}

	VectorCopy(self->move_origin, self->movedir);
	VectorNormalize(self->movedir);
	self->think = func_eye_think;
	self->nextthink = level.time + FRAMETIME;
}

void
SP_func_eye(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->movetype = MOVETYPE_PUSH;
	self->solid = SOLID_BSP;
	gi.setmodel(self, self->model);

	self->dmg_radius = st.radius ? st.radius : 512; /* optech2: how far it sees */

	if (!self->speed)
	{
		self->speed = 45; /* optech2: degrees a second */
	}

	if (!self->yaw_speed)
	{
		self->yaw_speed = 0.5f; /* optech2: "vision_cone": the dot product it sees within */
	}

	VectorCopy(self->s.angles, self->move_angles);
	self->wait = 1.0f;

	if (self->pathtarget)
	{
		self->think = func_eye_setup;
	}
	else
	{
		/* optech2: "eye_position" is forward, right, up from the brush's origin and angles */
		vec3_t forward, right, up, eye_offset;

		VectorCopy(self->move_origin, eye_offset);
		AngleVectors(self->move_angles, forward, right, up);
		VectorScale(forward, eye_offset[0], self->move_origin);
		VectorMA(self->move_origin, eye_offset[1], right, self->move_origin);
		VectorMA(self->move_origin, eye_offset[2], up, self->move_origin);
		VectorCopy(forward, self->movedir);
		self->think = func_eye_think;
	}

	self->nextthink = level.time + FRAMETIME;
	gi.linkentity(self);
}

/*
 * QUAKED target_poi (1 0 0) (-4 -4 -4) (4 4 4) NEAREST DUMMY DYNAMIC DISABLED
 *
 * optech2: re-release point of interest, where the compass points
 * (ported from the re-release's g_target.cpp). Targeting it makes it the
 * level's current one. "count": the stage it belongs to (only takes effect
 * at or after the level's current stage, and moves the stage on). "team":
 * teamed POIs act as one: activating any picks the best one (lowest
 * "style", and the nearest with NEAREST). DUMMY: a team member that can be
 * activated but isn't a place itself; DYNAMIC: the path picks the nearest
 * teamed POI each time; DISABLED: off until targeted. "image": the
 * marker's picture (default "friend").
 */
#define SPAWNFLAG_POI_NEAREST 1
#define SPAWNFLAG_POI_DUMMY 2
#define SPAWNFLAG_POI_DYNAMIC 4
#define SPAWNFLAG_POI_DISABLED 8

/* how far, along a path, a POI is; huge when there's no path */
static float
distance_to_poi(const vec3_t start, const vec3_t end)
{
	optech2_path_request_t request;
	optech2_path_info_t info;
	vec3_t delta;

	if (gi_optech2 && gi_optech2->GetPathToGoal)
	{
		memset(&request, 0, sizeof(request));
		VectorCopy(start, request.start);
		VectorCopy(end, request.goal);
		request.move_dist = 64;
		request.path_flags = OPTECH2_PATH_ALL;
		request.ignore_node_flags = 1;
		request.min_height = request.max_height = 128;
		request.radius = 1024;
		memset(&info, 0, sizeof(info));

		if (gi_optech2->GetPathToGoal(&request, &info))
		{
			return info.path_dist_sqr;
		}

		if (info.return_code != OPTECH2_PATH_NO_NAV_AVAILABLE)
		{
			return 1e30f;
		}
	}

	VectorSubtract(end, start, delta);
	return DotProduct(delta, delta);
}

void
target_poi_use(edict_t *ent, edict_t *other /* unused */, edict_t *activator)
{
	if (!ent)
	{
		return;
	}

	/* we were disabled, so remove the disable check */
	ent->spawnflags &= ~SPAWNFLAG_POI_DISABLED;

	/* early stage check */
	if (ent->count && (level.current_poi_stage > ent->count))
	{
		return;
	}

	/* teamed POIs work a bit differently */
	if (ent->team && ent->teammaster)
	{
		edict_t *poi_master = ent->teammaster, *poi, *dummy_fallback = NULL;
		float best_distance = 1e30f;
		int best_style = 0x7fffffff;
		qboolean nearest = (poi_master->spawnflags & SPAWNFLAG_POI_NEAREST) ? true : false;

		ent = NULL;

		for (poi = poi_master; poi; poi = poi->teamchain)
		{
			float dist;

			if (poi->spawnflags & SPAWNFLAG_POI_DISABLED)
			{
				continue;
			}

			if (poi->spawnflags & SPAWNFLAG_POI_DUMMY)
			{
				dummy_fallback = poi;
				continue;
			}

			if ((poi->count && (level.current_poi_stage > poi->count)) || (poi->style > best_style))
			{
				continue;
			}

			dist = (activator && nearest) ? distance_to_poi(activator->s.origin, poi->s.origin) : 0;

			if (nearest && ent && (dist > best_distance))
			{
				continue;
			}

			if (poi->style < best_style)
			{
				if (nearest && (dist >= 1e30f))
				{
					continue;
				}

				best_style = poi->style;
				best_distance = dist;
				ent = poi;
				continue;
			}

			if (nearest)
			{
				if (dist < best_distance)
				{
					best_distance = dist;
					ent = poi;
				}
			}
			else
			{
				ent = poi; /* order of appearance */
			}
		}

		if (!ent)
		{
			if (dummy_fallback && (dummy_fallback->spawnflags & SPAWNFLAG_POI_DYNAMIC))
			{
				ent = dummy_fallback;
			}
			else
			{
				return;
			}
		}

		if (ent->count && (level.current_poi_stage <= ent->count))
		{
			level.current_poi_stage = ent->count;
		}
	}
	else if (ent->count)
	{
		if (level.current_poi_stage <= ent->count)
		{
			level.current_poi_stage = ent->count;
		}
		else
		{
			return; /* not part of our current stage */
		}
	}

	/* a dummy POI isn't a place */
	if (!strcmp(ent->classname, "target_poi") && (ent->spawnflags & SPAWNFLAG_POI_DUMMY) &&
		!(ent->spawnflags & SPAWNFLAG_POI_DYNAMIC))
	{
		return;
	}

	level.valid_poi = true;
	VectorCopy(ent->s.origin, level.current_poi);
	level.current_poi_image = ent->noise_index;
	level.current_dynamic_poi = NULL;

	if (!strcmp(ent->classname, "target_poi") && (ent->spawnflags & SPAWNFLAG_POI_DYNAMIC))
	{
		edict_t *m;

		/* the dummy stays, so the path picks from its team each time */
		for (m = ent->teammaster; m; m = m->teamchain)
		{
			if (m->spawnflags & SPAWNFLAG_POI_DUMMY)
			{
				level.current_dynamic_poi = m;
				break;
			}
		}

		if (!level.current_dynamic_poi)
		{
			gi.dprintf("can't activate poi for %s; need DUMMY in chain\n", ent->classname);
		}
	}
}

void
target_poi_setup(edict_t *self)
{
	edict_t *m;

	if (!self->team || !self->teammaster)
	{
		return;
	}

	/* copy dynamic/nearest over to all teammates */
	if (self->spawnflags & (SPAWNFLAG_POI_NEAREST | SPAWNFLAG_POI_DYNAMIC))
	{
		for (m = self->teammaster; m; m = m->teamchain)
		{
			m->spawnflags |= self->spawnflags & (SPAWNFLAG_POI_NEAREST | SPAWNFLAG_POI_DYNAMIC);
		}
	}
}

void
SP_target_poi(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return;
	}

	self->noise_index = gi.imageindex(st.image ? st.image : "friend");
	self->use = target_poi_use;
	self->svflags |= SVF_NOCLIENT;
	self->think = target_poi_setup;
	self->nextthink = level.time + FRAMETIME;
}

void
info_nav_lock_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	edict_t *door = NULL;

	if (!self)
	{
		return;
	}

	while ((door = G_Find(door, FOFS(targetname), self->target)) != NULL)
	{
		if (!door->classname || strncmp(door->classname, "func_door", 9))
		{
			gi.dprintf("%s at %s: %s isn't a door\n", self->classname, vtos(self->s.origin), door->classname);
			continue;
		}

		door->flags ^= FL_LOCKED;

		/* optech2: the engine's monster navigation reads it from svflags */
		if (door->flags & FL_LOCKED)
		{
			door->svflags |= SVF_LOCKED_DOOR;
		}
		else
		{
			door->svflags &= ~SVF_LOCKED_DOOR;
		}
	}
}

/*
 * QUAKED info_nav_lock (1.0 1.0 0.0) (-16 -16 0) (16 16 32)
 * optech2: from the re-release. When fired, switches the doors it targets
 * between locked and unlocked for navigation (the re-release's bots treat a
 * locked door as closed, and so does our monster navigation: paths avoid a
 * locked door). A func_door with a targetname starts locked.
 *
 * "targetname" its name
 * "target"     the doors
 */
void
SP_info_nav_lock(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->targetname)
	{
		gi.dprintf("%s at %s: no targetname\n", self->classname, vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	if (!self->target)
	{
		gi.dprintf("%s at %s: no target\n", self->classname, vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	self->svflags |= SVF_NOCLIENT;
	self->use = info_nav_lock_use;
}

/*
 * QUAKED misc_spawn_zone (1 .5 0) (-32 -32 -32) (32 32 32) START_OFF
 *
 * optech2: a box volume that spawns monsters, placed in the in-game editor
 * with no compile. The box is its "mins" and "maxs" keys around its origin.
 *
 * "monsters"  classnames to pick from, separated by ; (or commas or spaces) (default monster_soldier)
 * "count"     how many of its monsters can be alive at once (default 3)
 * "total"     how many it spawns in all; 0 (default): no end
 * "wait"      seconds between spawns (default 5)
 * "target"    fired once its total has spawned and every one of them is dead
 * "targetname" using it turns it on and off
 *
 * START_OFF: it waits to be used before it spawns anything.
 */
#define SPAWN_ZONE_START_OFF 1

/* its monsters alive now */
static int
spawn_zone_alive(const edict_t *self)
{
	int alive = 0;

	for (int i = (int)maxclients->value + 1; i < globals.num_edicts; i++)
	{
		const edict_t *other = &g_edicts[i];

		if (other->inuse && other->spawn_zone == self && other->health > 0 && !other->deadflag)
		{
			alive++;
		}
	}

	return alive;
}

/* one of its classnames, at random */
static void
spawn_zone_pick(const edict_t *self, char *classname, size_t size)
{
	const char *list = (self->zone_monsters && self->zone_monsters[0]) ? self->zone_monsters : "monster_soldier";
	const char *separators = ",; \t";
	int choices = 0;
	const char *at;

	for (at = list; *at;)
	{
		at += strspn(at, separators);

		if (*at)
		{
			choices++;
			at += strcspn(at, separators);
		}
	}

	int wanted = (choices > 0) ? (randk() % choices) : 0;

	for (at = list; *at;)
	{
		at += strspn(at, separators);
		size_t length = strcspn(at, separators);

		if (length > 0 && wanted-- == 0)
		{
			length = (length < size - 1) ? length : size - 1;
			memcpy(classname, at, length);
			classname[length] = '\0';
			return;
		}

		at += length;
	}

	Q_strlcpy(classname, "monster_soldier", size);
}

/* a monster of the zone, standing on the floor somewhere in the box where
   it fits; false if no free spot turned up */
static qboolean
spawn_zone_spawn(edict_t *self)
{
	char classname[64];
	edict_t *monster = G_Spawn();

	spawn_zone_pick(self, classname, sizeof(classname));
	monster->classname = G_CopyString(classname, TAG_LEVEL);
	VectorCopy(self->s.origin, monster->s.origin);
	monster->s.angles[YAW] = (float)(randk() % 360);
	memset(&st, 0, sizeof(st)); /* no keys left over from the last entity the map spawned */
	ED_CallSpawn(monster);

	if (!monster->inuse || !(monster->svflags & SVF_MONSTER))
	{
		gi.dprintf("misc_spawn_zone at %s: %s isn't a monster\n", vtos(self->s.origin), classname);

		if (monster->inuse)
		{
			G_FreeEdict(monster);
		}

		return false;
	}

	for (int attempt = 0; attempt < 12; attempt++)
	{
		vec3_t top, bottom;
		trace_t trace;

		top[0] = self->s.origin[0] + self->mins[0] + frandk() * (self->maxs[0] - self->mins[0]);
		top[1] = self->s.origin[1] + self->mins[1] + frandk() * (self->maxs[1] - self->mins[1]);
		top[2] = self->s.origin[2] + self->maxs[2] - monster->maxs[2];
		VectorCopy(top, bottom);
		bottom[2] = self->s.origin[2] + self->mins[2] - monster->mins[2];

		if (bottom[2] > top[2])
		{
			bottom[2] = top[2]; /* the box is lower than the monster: stand on its floor */
		}

		trace = gi.trace(top, monster->mins, monster->maxs, bottom, monster, MASK_MONSTERSOLID);

		/* in a wall, or on a player's or monster's head */
		if (trace.startsolid || trace.allsolid || (trace.fraction < 1.0f && trace.ent && trace.ent != g_edicts))
		{
			continue;
		}

		VectorCopy(trace.endpos, monster->s.origin);
		VectorCopy(trace.endpos, monster->s.old_origin);
		monster->spawn_zone = self;
		monster->s.event = EV_PLAYER_TELEPORT; /* the teleport flash */
		gi.linkentity(monster);
		return true;
	}

	G_FreeEdict(monster);
	return false;
}

void
spawn_zone_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	const int alive = spawn_zone_alive(self);
	const qboolean all_spawned = (self->zone_total > 0 && self->zone_spawned >= self->zone_total);

	if (all_spawned)
	{
		if (alive == 0)
		{
			G_UseTargets(self, self->activator ? self->activator : self);
			return; /* cleared: it stops */
		}

		self->nextthink = level.time + 0.5f;
		return;
	}

	if (alive < self->count && spawn_zone_spawn(self))
	{
		self->zone_spawned++;
		self->nextthink = level.time + self->wait;
		return;
	}

	self->nextthink = level.time + 0.5f; /* full, or no room this time */
}

void
spawn_zone_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	self->activator = activator;

	if (self->nextthink > 0)
	{
		self->nextthink = 0; /* on: off */
		return;
	}

	self->nextthink = level.time + FRAMETIME;
}

void
SP_misc_spawn_zone(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return;
	}

	G_SetTriggerShape(self);
	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NONE;
	self->svflags |= SVF_NOCLIENT;

	if (self->count <= 0)
	{
		self->count = 3;
	}

	if (self->wait <= 0)
	{
		self->wait = 5;
	}

	self->think = spawn_zone_think;
	self->use = spawn_zone_use;
	self->nextthink = (self->spawnflags & SPAWN_ZONE_START_OFF) ? 0 : level.time + 1.0f;
	gi.linkentity(self);
}
