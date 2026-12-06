/*
 * Copyright (C) 2026 Rizilla-OG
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
 * optech2: Quake 1 map entities, for Quake 1 maps played with Quake II
 * gameplay (the engine loads them with cm_quake1maps 1). Items and monsters
 * with other names are mapped by data (defs/<folder>.items and .monsters);
 * these are the ones that need code: level changes, secrets, fake walls,
 * spike traps, ambient sounds, runes and the start map's gates.
 *
 * =======================================================================
 */

#include "header/local.h"

/* from g_trigger.c, g_target.c, g_misc.c and player/client.c */
void Touch_Multi(edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf);
void SP_trigger_once(edict_t *ent);
void SP_target_changelevel(edict_t *ent);
void SP_info_player_intermission(edict_t *self);
void SP_func_wall(edict_t *self);
void SP_misc_explobox(edict_t *self);
void rocket_touch(edict_t *ent, edict_t *other, const cplane_t *plane, const csurface_t *surf);

#define Q1_SPIKESHOOTER_SUPERSPIKE 1
#define Q1_SPIKESHOOTER_LASER 2

#define Q1_ITEM_WEAPON_SHOTGUN 1
#define Q1_ITEM_WEAPON_ROCKET 2
#define Q1_ITEM_WEAPON_SPIKES 4
#define Q1_ITEM_WEAPON_BIG 8

/* a trigger brush, as g_trigger.c sets one up */
static void
Q1_InitTrigger(edict_t *self)
{
	if (!VectorCompare(self->s.angles, vec3_origin))
	{
		G_SetMovedir(self->s.angles, self->movedir);
	}

	self->solid = SOLID_TRIGGER;
	self->movetype = MOVETYPE_NONE;
	G_SetTriggerShape(self);
	self->svflags = SVF_NOCLIENT;
}

/* a looping sound where the entity sits */
static void
Q1_AmbientSound(edict_t *self, const char *sound)
{
	self->s.sound = gi.soundindex(sound);
	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NONE;
	self->svflags |= SVF_NOCLIENT;
	gi.linkentity(self);
}

void
SP_ambient_drip(edict_t *self)
{
	if (self)
	{
		Q1_AmbientSound(self, "ambience/drip1.wav");
	}
}

void
SP_ambient_drone(edict_t *self)
{
	if (self)
	{
		Q1_AmbientSound(self, "ambience/drone6.wav");
	}
}

void
SP_ambient_comp_hum(edict_t *self)
{
	if (self)
	{
		Q1_AmbientSound(self, "ambience/comp1.wav");
	}
}

void
SP_ambient_swamp1(edict_t *self)
{
	if (self)
	{
		Q1_AmbientSound(self, "ambience/swamp1.wav");
	}
}

void
SP_ambient_swamp2(edict_t *self)
{
	if (self)
	{
		Q1_AmbientSound(self, "ambience/swamp2.wav");
	}
}

void
SP_ambient_suck_wind(edict_t *self)
{
	if (self)
	{
		Q1_AmbientSound(self, "ambience/suck1.wav");
	}
}

/* the lights themselves are baked into the map; these only hum */
void
SP_light_fluoro(edict_t *self)
{
	if (self)
	{
		Q1_AmbientSound(self, "ambience/fl_hum1.wav");
	}
}

void
SP_light_fluorospark(edict_t *self)
{
	if (self)
	{
		Q1_AmbientSound(self, "ambience/buzz1.wav");
	}
}

/* a glowing ball sprite */
void
SP_light_globe(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NONE;
	self->s.modelindex = gi.modelindex("progs/s_light.spr");
	self->s.renderfx |= RF_FULLBRIGHT;
	gi.linkentity(self);
}

/* a wall you can walk through */
void
SP_func_illusionary(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.setmodel(self, self->model);
	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NONE;
	gi.linkentity(self);
}

/* the level's end: Quake II's camera point for the end of unit screen */
void
SP_info_intermission(edict_t *self)
{
	if (self)
	{
		SP_info_player_intermission(self);
	}
}

/* Quake 1's level exit is a trigger brush with the next map in "map"; here it
   uses a target_changelevel it makes for itself */
void
q1_changelevel_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self || !other || !other->client || (other->health <= 0) || !self->target_ent)
	{
		return;
	}

	if (self->target_ent->use)
	{
		self->target_ent->use(self->target_ent, self, other);
	}

	self->touch = NULL;
}

void
SP_trigger_changelevel(edict_t *self)
{
	edict_t *changelevel;

	if (!self)
	{
		return;
	}

	if (!self->map)
	{
		gi.dprintf("trigger_changelevel with no map at %s\n", vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	Q1_InitTrigger(self);

	changelevel = G_Spawn();
	changelevel->classname = "target_changelevel";
	changelevel->map = self->map;
	VectorCopy(self->s.origin, changelevel->s.origin);
	SP_target_changelevel(changelevel);

	self->target_ent = changelevel;
	self->touch = q1_changelevel_touch;
	gi.linkentity(self);
}

/* a trigger_once that counts as a found secret */
void
q1_secret_touch(edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf)
{
	if (!self || !other || !other->client)
	{
		return;
	}

	if (!self->count)
	{
		self->count = 1;
		level.found_secrets++;

		gi.centerprintf(other, "%s", self->message ? self->message : "You found a secret area!");
		gi.sound(other, CHAN_AUTO, gi.soundindex("misc/secret.wav"), 1, ATTN_NORM, 0);
	}

	self->message = NULL; /* printed above, not again by the trigger */
	Touch_Multi(self, other, plane, surf);
}

void
SP_trigger_secret(edict_t *self)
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

	SP_trigger_once(self);
	self->touch = q1_secret_touch;
	level.total_secrets++;
}

/* sets the skill level when touched (the start map's skill halls) */
void
q1_setskill_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (self && other && other->client && self->message)
	{
		gi.cvar_forceset("skill", self->message);
	}
}

void
SP_trigger_setskill(edict_t *self)
{
	if (!self)
	{
		return;
	}

	Q1_InitTrigger(self);
	self->touch = q1_setskill_touch;
	gi.linkentity(self);
}

/* the full game is always there: a plain trigger_once */
void
SP_trigger_onlyregistered(edict_t *self)
{
	if (self)
	{
		self->message = NULL;
		SP_trigger_once(self);
	}
}

/* fires a spike (here a blaster bolt) each time it's used */
void
q1_spikeshooter_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->spawnflags & Q1_SPIKESHOOTER_LASER)
	{
		gi.sound(self, CHAN_VOICE, gi.soundindex("enforcer/enfire.wav"), 1, ATTN_NORM, 0);
		fire_blaster(self, self->s.origin, self->movedir, 15, 600, EF_BLASTER, false);
	}
	else
	{
		gi.sound(self, CHAN_VOICE, gi.soundindex("weapons/spike2.wav"), 1, ATTN_NORM, 0);
		fire_blaster(self, self->s.origin, self->movedir,
			(self->spawnflags & Q1_SPIKESHOOTER_SUPERSPIKE) ? 15 : 9, 500, EF_HYPERBLASTER, true);
	}
}

void
SP_trap_spikeshooter(edict_t *self)
{
	if (!self)
	{
		return;
	}

	G_SetMovedir(self->s.angles, self->movedir);
	self->use = q1_spikeshooter_use;
	self->svflags |= SVF_NOCLIENT;
	gi.linkentity(self);
}

/* the old ammo entity: spawnflags pick the kind, 8 the big box */
void
SP_item_weapon(edict_t *self)
{
	const char *classname;
	gitem_t *item;

	if (!self)
	{
		return;
	}

	if (self->spawnflags & Q1_ITEM_WEAPON_ROCKET)
	{
		classname = "ammo_rockets";
	}
	else if (self->spawnflags & Q1_ITEM_WEAPON_SPIKES)
	{
		classname = "ammo_bullets";
	}
	else
	{
		classname = "ammo_shells";
	}

	item = FindItemByClassname(classname);
	self->spawnflags = 0;

	if (!item)
	{
		G_FreeEdict(self);
		return;
	}

	self->classname = item->classname;
	SpawnItem(self, item);
}

/* Quake 1's runes are bits 1, 2, 4 and 8 of its server flags, one per
   episode, kept from map to map and cleared by a new game. Quake II's
   game.serverflags does the same with its cross-level bits (saved too). */
#define Q1_RUNES (SFL_CROSS_TRIGGER_1 | SFL_CROSS_TRIGGER_2 | SFL_CROSS_TRIGGER_3 | SFL_CROSS_TRIGGER_4)

/* the start map: the gate to the end is a wall until all four runes */
void
SP_func_bossgate(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if ((game.serverflags & Q1_RUNES) == Q1_RUNES)
	{
		G_FreeEdict(self);
		return;
	}

	SP_func_wall(self);
}

/* the start map: a wall across an episode's way in once its rune is held,
   so a finished episode can't be played again */
void
SP_func_episodegate(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!(game.serverflags & self->spawnflags & Q1_RUNES))
	{
		G_FreeEdict(self);
		return;
	}

	SP_func_wall(self);
}

/* back on the start map after an episode: start at this spot instead
   (the map's info_player_start comes first in the map, so it's renamed) */
void
SP_info_player_start2(edict_t *self)
{
	edict_t *start = NULL;

	if (!self)
	{
		return;
	}

	if (!(game.serverflags & Q1_RUNES))
	{
		G_FreeEdict(self);
		return;
	}

	while ((start = G_Find(start, FOFS(classname), "info_player_start")) != NULL)
	{
		if (!start->targetname)
		{
			start->targetname = "q1_start1";
		}
	}

	self->classname = "info_player_start";
	self->targetname = NULL;
}

/* a rune: its spawnflags say which episode */
void
q1_sigil_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self || !other || !other->client || (other->health <= 0))
	{
		return;
	}

	game.serverflags |= self->spawnflags & Q1_RUNES;

	gi.centerprintf(other, "You got the rune!");
	gi.sound(other, CHAN_ITEM, gi.soundindex("misc/runekey.wav"), 1, ATTN_NORM, 0);

	/* a flash as for any pickup */
	other->client->bonus_alpha = 0.25;

	self->touch = NULL;
	self->solid = SOLID_NOT;
	self->s.modelindex = 0;
	gi.linkentity(self);

	G_UseTargets(self, other);
	G_FreeEdict(self);
}

void
SP_item_sigil(edict_t *self)
{
	static const char *const models[] = {
		"progs/end1.mdl", "progs/end2.mdl", "progs/end3.mdl", "progs/end4.mdl"};
	int rune;

	if (!self)
	{
		return;
	}

	self->spawnflags &= Q1_RUNES;

	if (!self->spawnflags)
	{
		gi.dprintf("item_sigil with no episode at %s\n", vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	/* its model: the lowest episode it gives */
	for (rune = 0; !(self->spawnflags & (1 << rune)); rune++)
	{
	}

	self->s.modelindex = gi.modelindex(models[rune]);
	self->s.effects |= EF_ROTATE;
	self->solid = SOLID_TRIGGER;
	self->movetype = MOVETYPE_NONE;
	VectorSet(self->mins, -16, -16, -24);
	VectorSet(self->maxs, 16, 16, 32);
	self->touch = q1_sigil_touch;
	gi.soundindex("misc/runekey.wav");
	gi.linkentity(self);
}

/*
 * Chthon (e1m7), as in Quake 1: taking the rune wakes him; he rises from the
 * lava and throws lava balls, and nothing hurts him but the map's lightning.
 * Two buttons raise the electrodes (the doors that target "lightning"), a
 * third fires event_lightning: with both up, the bolt hits him. Three hits
 * (one on easy) and he sinks, firing his targets (the way out).
 *
 * His model's frames, in order: rise 17, walk 31, death 9, attack 23,
 * shock a 10, shock b 6, shock c 10. He steps one frame every 0.1 s.
 */
#define Q1_BOSS_RISE 0
#define Q1_BOSS_WALK 17
#define Q1_BOSS_DEATH 48
#define Q1_BOSS_ATTACK 57
#define Q1_BOSS_SHOCKA 80
#define Q1_BOSS_SHOCKB 90
#define Q1_BOSS_SHOCKC 96

#define Q1_BOSS_STATE_RISE 0
#define Q1_BOSS_STATE_IDLE 1
#define Q1_BOSS_STATE_ATTACK 2
#define Q1_BOSS_STATE_SHOCK 3
#define Q1_BOSS_STATE_DEATH 4

static void
Q1_BossFaceEnemy(edict_t *self)
{
	vec3_t toEnemy;

	if (!self->enemy)
	{
		return;
	}

	VectorSubtract(self->enemy->s.origin, self->s.origin, toEnemy);
	self->ideal_yaw = vectoyaw(toEnemy);
	self->yaw_speed = 20;
	M_ChangeYaw(self);
}

/* a lava ball from one of his hands: offset forward, right and up */
static void
Q1_BossThrow(edict_t *self, float forwardOffset, float rightOffset, float upOffset)
{
	vec3_t forward, right, up, start, target, dir;
	edict_t *ball;

	if (!self->enemy)
	{
		return;
	}

	AngleVectors(self->s.angles, forward, right, up);
	VectorMA(self->s.origin, forwardOffset, forward, start);
	VectorMA(start, rightOffset, right, start);
	VectorMA(start, upOffset, up, start);

	/* above easy he leads his target */
	VectorCopy(self->enemy->s.origin, target);

	if (skill->value > 1)
	{
		vec3_t toTarget;
		float travel;

		VectorSubtract(target, start, toTarget);
		travel = VectorLength(toTarget) / 300.0f;

		VectorMA(target, travel, self->enemy->velocity, target);
	}

	VectorSubtract(target, start, dir);
	VectorNormalize(dir);

	gi.sound(self, CHAN_WEAPON, gi.soundindex("boss1/throw.wav"), 1, ATTN_NORM, 0);

	ball = G_Spawn();
	VectorCopy(start, ball->s.origin);
	vectoangles(dir, ball->s.angles);
	VectorScale(dir, 300, ball->velocity);
	VectorSet(ball->avelocity, 200, 100, 300);
	ball->movetype = MOVETYPE_FLYMISSILE;
	ball->clipmask = MASK_SHOT;
	ball->solid = SOLID_BBOX;
	ball->s.effects |= EF_ROCKET;
	ball->s.modelindex = gi.modelindex("progs/lavaball.mdl");
	ball->owner = self;
	ball->touch = rocket_touch;
	ball->nextthink = level.time + 6;
	ball->think = G_FreeEdict;
	ball->dmg = 100;
	ball->radius_dmg = 120;
	ball->dmg_radius = 160;
	ball->classname = "lavaball";
	ball->flags |= FL_DODGE;
	gi.linkentity(ball);
}

static qboolean
Q1_BossEnemyAlive(const edict_t *self)
{
	return self->enemy && self->enemy->inuse && (self->enemy->health > 0);
}

void
q1_boss_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->nextthink = level.time + FRAMETIME;

	switch (self->count)
	{
		case Q1_BOSS_STATE_RISE:
			if (self->s.frame == Q1_BOSS_RISE)
			{
				gi.sound(self, CHAN_WEAPON, gi.soundindex("boss1/out1.wav"), 1, ATTN_NORM, 0);
			}
			else if (self->s.frame == Q1_BOSS_RISE + 1)
			{
				gi.sound(self, CHAN_VOICE, gi.soundindex("boss1/sight1.wav"), 1, ATTN_NORM, 0);
			}

			Q1_BossFaceEnemy(self);

			if (self->s.frame < Q1_BOSS_WALK - 1)
			{
				self->s.frame++;
				return;
			}

			self->count = Q1_BOSS_STATE_ATTACK;
			self->s.frame = Q1_BOSS_ATTACK;
			return;

		case Q1_BOSS_STATE_IDLE:
			if (Q1_BossEnemyAlive(self))
			{
				self->count = Q1_BOSS_STATE_ATTACK;
				self->s.frame = Q1_BOSS_ATTACK;
				return;
			}

			self->s.frame = (self->s.frame + 1 < Q1_BOSS_DEATH) ? self->s.frame + 1 : Q1_BOSS_WALK;
			return;

		case Q1_BOSS_STATE_ATTACK:
			Q1_BossFaceEnemy(self);

			if (self->s.frame == Q1_BOSS_ATTACK + 8)
			{
				Q1_BossThrow(self, 100, 100, 200);
			}
			else if (self->s.frame == Q1_BOSS_ATTACK + 19)
			{
				Q1_BossThrow(self, 100, -100, 200);
			}

			if (self->s.frame < Q1_BOSS_SHOCKA - 1)
			{
				self->s.frame++;
				return;
			}

			if (!Q1_BossEnemyAlive(self))
			{
				self->count = Q1_BOSS_STATE_IDLE;
				self->s.frame = Q1_BOSS_WALK;
				return;
			}

			self->s.frame = Q1_BOSS_ATTACK;
			return;

		case Q1_BOSS_STATE_SHOCK:
			if (self->s.frame < self->style)
			{
				self->s.frame++;
				return;
			}

			if (self->health > 0)
			{
				self->count = Q1_BOSS_STATE_ATTACK;
				self->s.frame = Q1_BOSS_ATTACK;
				return;
			}

			self->count = Q1_BOSS_STATE_DEATH;
			self->s.frame = Q1_BOSS_DEATH;
			gi.sound(self, CHAN_VOICE, gi.soundindex("boss1/death.wav"), 1, ATTN_NORM, 0);
			return;

		case Q1_BOSS_STATE_DEATH:
			if (self->s.frame == Q1_BOSS_DEATH + 8)
			{
				gi.sound(self, CHAN_BODY, gi.soundindex("boss1/out1.wav"), 1, ATTN_NORM, 0);
			}

			if (self->s.frame < Q1_BOSS_ATTACK - 1)
			{
				self->s.frame++;
				return;
			}

			level.killed_monsters++;
			G_UseTargets(self, self->enemy);
			G_FreeEdict(self);
			return;
	}
}

/* the rune wakes him */
void
q1_boss_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	self->use = NULL;
	self->enemy = (activator && activator->client) ? activator : NULL;

	if (!self->enemy)
	{
		self->enemy = G_Find(NULL, FOFS(classname), "player");
	}

	self->s.modelindex = gi.modelindex("progs/boss.mdl");
	self->svflags &= ~SVF_NOCLIENT;
	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_NONE;
	self->takedamage = DAMAGE_NO; /* only the lightning */
	VectorSet(self->mins, -128, -128, -24);
	VectorSet(self->maxs, 128, 128, 256);
	self->s.frame = Q1_BOSS_RISE;
	self->count = Q1_BOSS_STATE_RISE;
	self->think = q1_boss_think;
	self->nextthink = level.time + FRAMETIME;
	gi.linkentity(self);
}

void
SP_monster_boss(edict_t *self)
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

	gi.modelindex("progs/boss.mdl");
	gi.modelindex("progs/lavaball.mdl");
	gi.soundindex("boss1/out1.wav");
	gi.soundindex("boss1/sight1.wav");
	gi.soundindex("boss1/throw.wav");
	gi.soundindex("boss1/pain.wav");
	gi.soundindex("boss1/death.wav");

	self->health = (skill->value == 0) ? 1 : 3;
	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NONE;
	self->svflags |= SVF_NOCLIENT | SVF_MONSTER;
	self->use = q1_boss_use;
	level.total_monsters++;
	gi.linkentity(self);
}

/* event_lightning: with both electrodes in the same place (both up or both
   down), a bolt runs between them for a second; up, it hits Chthon */
void
q1_lightning_think(edict_t *self)
{
	edict_t *first;
	const edict_t *second;
	vec3_t start, end;

	if (!self)
	{
		return;
	}

	first = G_Find(NULL, FOFS(target), "lightning");
	second = first ? G_Find(first, FOFS(target), "lightning") : NULL;

	if (!first || !second || (level.time >= self->timestamp))
	{
		return;
	}

	VectorAdd(first->absmin, first->absmax, start);
	VectorScale(start, 0.5f, start);
	start[2] = first->absmin[2] - 16;
	VectorAdd(second->absmin, second->absmax, end);
	VectorScale(end, 0.5f, end);
	end[2] = second->absmin[2] - 16;

	gi.WriteByte(svc_temp_entity);
	gi.WriteByte(TE_LIGHTNING);
	gi.WriteShort(first - g_edicts);
	gi.WriteShort(second - g_edicts);
	gi.WritePosition(start);
	gi.WritePosition(end);
	gi.multicast(start, MULTICAST_PHS);

	self->nextthink = level.time + FRAMETIME;
}

void
q1_lightning_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	edict_t *first, *boss;
	const edict_t *second;

	if (!self || (self->timestamp >= level.time))
	{
		return;
	}

	first = G_Find(NULL, FOFS(target), "lightning");
	second = first ? G_Find(first, FOFS(target), "lightning") : NULL;

	if (!first || !second)
	{
		return;
	}

	if (((first->moveinfo.state != STATE_TOP) && (first->moveinfo.state != STATE_BOTTOM)) ||
		(first->moveinfo.state != second->moveinfo.state))
	{
		return;
	}

	self->timestamp = level.time + 1;
	gi.sound(self, CHAN_VOICE, gi.soundindex("misc/power.wav"), 1, ATTN_NORM, 0);
	self->think = q1_lightning_think;
	q1_lightning_think(self);

	boss = G_Find(NULL, FOFS(classname), "monster_boss");

	if (!boss || (boss->think != q1_boss_think) || (boss->health <= 0) ||
		(first->moveinfo.state != STATE_TOP))
	{
		return;
	}

	if (activator && activator->client)
	{
		boss->enemy = activator;
	}

	gi.sound(boss, CHAN_VOICE, gi.soundindex("boss1/pain.wav"), 1, ATTN_NORM, 0);
	boss->health--;
	boss->count = Q1_BOSS_STATE_SHOCK;

	if (boss->health >= 2)
	{
		boss->s.frame = Q1_BOSS_SHOCKA;
		boss->style = Q1_BOSS_SHOCKB - 1;
	}
	else if (boss->health == 1)
	{
		boss->s.frame = Q1_BOSS_SHOCKB;
		boss->style = Q1_BOSS_SHOCKC - 1;
	}
	else
	{
		boss->s.frame = Q1_BOSS_SHOCKC;
		boss->style = Q1_BOSS_SHOCKC + 9;
	}
}

void
SP_event_lightning(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.soundindex("misc/power.wav");
	self->svflags |= SVF_NOCLIENT;
	self->use = q1_lightning_use;
}

/*
 * Shub-Niggurath (the end map), as in Quake 1: nothing hurts her but a
 * telefrag (the map teleports you into her). Then the end: her targets
 * fire, a message, and after a while a new game on the start map (the '*'
 * clears the runes).
 */
void
q1_oldone_idle(edict_t *self)
{
	if (self)
	{
		self->s.frame = (self->s.frame + 1) % 46;
		self->nextthink = level.time + FRAMETIME;
	}
}

void
q1_oldone_end(edict_t *self)
{
	edict_t *changelevel;

	if (!self)
	{
		return;
	}

	changelevel = G_Spawn();
	changelevel->classname = "target_changelevel";
	changelevel->map = "*start";
	SP_target_changelevel(changelevel);

	if (changelevel->use)
	{
		changelevel->use(changelevel, self, self->activator);
	}

	G_FreeEdict(self);
}

void
q1_oldone_pain(edict_t *self, edict_t *other /* unused */, float kick /* unused */, int damage /* unused */)
{
	/* only a telefrag gets through: put the health back */
	if (self)
	{
		self->health = self->max_health;
	}
}

void
q1_oldone_die(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker,
	int damage /* unused */, const vec3_t point /* unused */)
{
	int i;

	if (!self)
	{
		return;
	}

	gi.sound(self, CHAN_VOICE, gi.soundindex("boss2/death.wav"), 1, ATTN_NONE, 0);
	gi.sound(self, CHAN_BODY, gi.soundindex("boss2/pop2.wav"), 1, ATTN_NONE, 0);

	for (i = 0; i < 8; i++)
	{
		ThrowGib(self, "models/objects/gibs/sm_meat/tris.md2", 500, GIB_ORGANIC);
	}

	level.killed_monsters++;
	G_UseTargets(self, attacker);

	for (i = 1; i <= game.maxclients; i++)
	{
		const edict_t *client = g_edicts + i;

		if (client->inuse && client->client)
		{
			gi.centerprintf(client, "Congratulations and well done!\n"
									"You have beaten the hideous Shub-Niggurath,\n"
									"and her hundreds of ugly changelings and monsters.");
		}
	}

	self->activator = attacker;
	self->takedamage = DAMAGE_NO;
	self->solid = SOLID_NOT;
	self->svflags |= SVF_NOCLIENT;
	self->die = NULL;
	self->think = q1_oldone_end;
	self->nextthink = level.time + 10;
	gi.linkentity(self);
}

void
SP_monster_oldone(edict_t *self)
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

	gi.soundindex("boss2/death.wav");
	gi.soundindex("boss2/idle.wav");
	gi.soundindex("boss2/sight.wav");
	gi.soundindex("boss2/pop2.wav");

	self->s.modelindex = gi.modelindex("progs/oldone.mdl");
	self->s.sound = gi.soundindex("boss2/idle.wav");
	VectorSet(self->mins, -160, -128, -24);
	VectorSet(self->maxs, 160, 128, 256);
	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_NONE;
	self->svflags |= SVF_MONSTER;
	self->health = self->max_health = 40000;
	self->takedamage = DAMAGE_YES;
	self->pain = q1_oldone_pain;
	self->die = q1_oldone_die;
	self->think = q1_oldone_idle;
	self->nextthink = level.time + FRAMETIME;
	level.total_monsters++;
	gi.linkentity(self);
}

/* misc_fireball: a lava ball leaps out of the lava every few seconds
   ("speed" is how high, 1000 by default) and burns what it hits */
void
q1_fireball_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	if (other->takedamage)
	{
		T_Damage(other, self, self, vec3_origin, self->s.origin, vec3_origin, 20, 0, 0, MOD_LAVA);
	}

	G_FreeEdict(self);
}

void
q1_fireball_fly(edict_t *self)
{
	edict_t *ball;

	if (!self)
	{
		return;
	}

	ball = G_Spawn();
	ball->classname = "fireball";
	ball->solid = SOLID_TRIGGER;
	ball->movetype = MOVETYPE_TOSS;
	ball->s.modelindex = gi.modelindex("progs/lavaball.mdl");
	VectorCopy(self->s.origin, ball->s.origin);
	ball->velocity[0] = crandom() * 50;
	ball->velocity[1] = crandom() * 50;
	ball->velocity[2] = self->speed + random() * 200;
	VectorSet(ball->avelocity, 300, 200, 100);
	ball->touch = q1_fireball_touch;
	ball->think = G_FreeEdict;
	ball->nextthink = level.time + 5;
	gi.linkentity(ball);

	self->nextthink = level.time + 3 + random() * 5;
}

void
SP_misc_fireball(edict_t *self)
{
	if (!self)
	{
		return;
	}

	gi.modelindex("progs/lavaball.mdl");

	if (!self->speed)
	{
		self->speed = 1000;
	}

	self->svflags |= SVF_NOCLIENT;
	self->think = q1_fireball_fly;
	self->nextthink = level.time + random() * 5;
	gi.linkentity(self);
}

/* air_bubbles: bubbles drift up from here, wobbling, until they leave the water */
void
q1_bubble_bob(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!(gi.pointcontents(self->s.origin) & MASK_WATER) || (level.time >= self->timestamp))
	{
		G_FreeEdict(self);
		return;
	}

	self->velocity[0] = crandom() * 10;
	self->velocity[1] = crandom() * 10;
	self->velocity[2] = 15 + random() * 10;
	self->nextthink = level.time + 0.5f;
}

void
q1_bubble_make(edict_t *self)
{
	edict_t *bubble;

	if (!self)
	{
		return;
	}

	bubble = G_Spawn();
	bubble->classname = "bubble";
	bubble->s.modelindex = gi.modelindex("progs/s_bubble.spr");
	VectorCopy(self->s.origin, bubble->s.origin);
	bubble->movetype = MOVETYPE_NOCLIP;
	bubble->solid = SOLID_NOT;
	VectorSet(bubble->velocity, 0, 0, 15);
	bubble->timestamp = level.time + 10;
	bubble->think = q1_bubble_bob;
	bubble->nextthink = level.time + 0.5f;
	gi.linkentity(bubble);

	self->nextthink = level.time + 0.5f + random();
}

void
SP_air_bubbles(edict_t *self)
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

	gi.modelindex("progs/s_bubble.spr");
	self->svflags |= SVF_NOCLIENT;
	self->think = q1_bubble_make;
	self->nextthink = level.time + 1;
	gi.linkentity(self);
}

/* a smaller barrel */
void
SP_misc_explobox2(edict_t *self)
{
	if (self)
	{
		SP_misc_explobox(self);
	}
}

/* things Quake II has no use for: freed quietly so the console stays clean */
void
SP_q1_unused(edict_t *self)
{
	if (self)
	{
		G_FreeEdict(self);
	}
}
