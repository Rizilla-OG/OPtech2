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

/* Chthon (e1m7) isn't in yet: taking the rune wakes him, and his death
   opens the way out. Until he is, his stand-in opens it a few seconds after
   he's woken. */
void
q1_boss_think(edict_t *self)
{
	if (self)
	{
		G_UseTargets(self, self->activator);
		G_FreeEdict(self);
	}
}

void
q1_boss_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	self->activator = activator;
	self->use = NULL;
	self->think = q1_boss_think;
	self->nextthink = level.time + 3;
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

	self->solid = SOLID_NOT;
	self->movetype = MOVETYPE_NONE;
	self->svflags |= SVF_NOCLIENT;
	self->use = q1_boss_use;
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
