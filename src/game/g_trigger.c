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
 * Trigger.
 *
 * =======================================================================
 */

#include "header/local.h"

#define SPAWNFLAG_TRIGGER_MONSTER 0x01
#define SPAWNFLAG_TRIGGER_NOT_PLAYER 0x02
#define SPAWNFLAG_TRIGGER_TRIGGERED 0x04
#define SPAWNFLAG_TRIGGER_TOGGLE 0x08
#define SPAWNFLAG_COUNTER_NOMESSAGE 0x01
#define SPAWNFLAG_PUSH_ONCE 0x01
#define SPAWNFLAG_PUSH_PLUS 0x02
#define SPAWNFLAG_PUSH_SILENT 0x04
#define SPAWNFLAG_PUSH_START_OFF 0x08
#define SPAWNFLAG_PUSH_CLIP 0x10
#define SPAWNFLAG_HURT_START_OFF 1
#define SPAWNFLAG_HURT_TOGGLE 2
#define SPAWNFLAG_HURT_SILENT 4
#define SPAWNFLAG_HURT_NO_PROTECTION 8
#define SPAWNFLAG_HURT_SLOW 16
#define SPAWNFLAG_GRAVITY_TOGGLE 1
#define SPAWNFLAG_GRAVITY_START_OFF 2
#define SPAWNFLAG_GRAVITY_CLIPPED 4
#define SPAWNFLAG_MONSTERJUMP_TOGGLE 1
#define SPAWNFLAG_MONSTERJUMP_START_OFF 2
#define SPAWNFLAG_MONSTERJUMP_CLIPPED 4
#define TRIGGER_MONSTER SPAWNFLAG_TRIGGER_MONSTER
#define TRIGGER_NOT_PLAYER SPAWNFLAG_TRIGGER_NOT_PLAYER
#define TRIGGER_TRIGGERED SPAWNFLAG_TRIGGER_TRIGGERED
#define TRIGGER_TOGGLE SPAWNFLAG_TRIGGER_TOGGLE
#define PUSH_ONCE SPAWNFLAG_PUSH_ONCE
#define PUSH_START_OFF SPAWNFLAG_PUSH_START_OFF
#define PUSH_SILENT SPAWNFLAG_PUSH_SILENT

static int windsound;

void trigger_push_active(edict_t *self);
void Q1_Trigger_Killed(edict_t *self, edict_t *inflictor, edict_t *attacker,
	int damage, const vec3_t point);

static void
InitTrigger(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!VectorCompare(self->s.angles, vec3_origin))
	{
		G_SetMovedir(self->s.angles, self->movedir);
	}

	self->solid = SOLID_TRIGGER;
	self->movetype = MOVETYPE_NONE;
	G_SetTriggerShape(self);
	self->svflags = SVF_NOCLIENT;
}

/* optech2: a trigger's shape: its brush model, or a box volume (the "mins"
   and "maxs" keys around its origin, placed in the in-game editor with no
   compile) */
void
G_SetTriggerShape(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->model && self->model[0])
	{
		gi.setmodel(self, self->model);
		return;
	}

	if (st.box_maxs[0] > st.box_mins[0] && st.box_maxs[1] > st.box_mins[1] && st.box_maxs[2] > st.box_mins[2])
	{
		VectorCopy(st.box_mins, self->mins);
		VectorCopy(st.box_maxs, self->maxs);
		return;
	}

	gi.dprintf("%s at %s has no brushes and no box (mins/maxs keys)\n", self->classname, vtos(self->s.origin));
	VectorSet(self->mins, -8, -8, -8);
	VectorSet(self->maxs, 8, 8, 8);
}

/*
 * The wait time has passed, so
 * set back up for another activation
 */
void
multi_wait(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->nextthink = 0;

	/* optech2: a shootable Quake 1 trigger can be shot again */
	if (ent->die == Q1_Trigger_Killed)
	{
		ent->health = ent->max_health;
		ent->takedamage = DAMAGE_YES;
	}
}

/*
 * The trigger was just activated
 * ent->activator should be set to
 * the activator so it can be held
 * through a delay so wait for the
 * delay time before firing
 */
static void
multi_trigger(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (ent->nextthink)
	{
		return; /* already been triggered */
	}

	G_UseTargets(ent, ent->activator);

	if (ent->wait > 0)
	{
		ent->think = multi_wait;
		ent->nextthink = level.time + ent->wait;
	}
	else
	{
		/* we can't just remove (self) here,
		   because this is a touch function
		   called while looping through area
		   links... */
		ent->touch = NULL;
		ent->nextthink = level.time + FRAMETIME;
		ent->think = G_FreeEdict;
	}
}

/* optech2: a Quake 1 trigger with "health" fires when shot */
void
Q1_Trigger_Killed(edict_t *self, edict_t *inflictor /* unused */, edict_t *attacker,
	int damage /* unused */, const vec3_t point /* unused */)
{
	if (!self)
	{
		return;
	}

	self->takedamage = DAMAGE_NO;
	self->activator = attacker;
	multi_trigger(self);
}

void
Use_Multi(edict_t *ent, edict_t *other /* unused */, edict_t *activator)
{
	if (!ent || !activator)
	{
		return;
	}

	if (ent->spawnflags & SPAWNFLAG_TRIGGER_TOGGLE)
	{
		if (ent->solid == SOLID_TRIGGER)
		{
			ent->solid = SOLID_NOT;
		}
		else
		{
			ent->solid = SOLID_TRIGGER;
		}

		gi.linkentity(ent);
	}
	else
	{
		ent->activator = activator;
		multi_trigger(ent);
	}
}

void
Touch_Multi(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	if (other->client)
	{
		if (self->spawnflags & SPAWNFLAG_TRIGGER_NOT_PLAYER)
		{
			return;
		}
	}
	else if (other->svflags & SVF_MONSTER)
	{
		if (!(self->spawnflags & SPAWNFLAG_TRIGGER_MONSTER))
		{
			return;
		}
	}
	else
	{
		return;
	}

	if (!VectorCompare(self->movedir, vec3_origin))
	{
		vec3_t forward;

		AngleVectors(other->s.angles, forward, NULL, NULL);

		if (_DotProduct(forward, self->movedir) < 0)
		{
			return;
		}
	}

	self->activator = other;
	multi_trigger(self);
}

/*
 * QUAKED trigger_multiple (.5 .5 .5) ? MONSTER NOT_PLAYER TRIGGERED TOGGLE
 * Variable sized repeatable trigger.  Must be targeted at one or more
 * entities. If "delay" is set, the trigger waits some time after
 * activating before firing.
 *
 * "wait" : Seconds between triggerings. (.2 default)
 *
 * TOGGLE - using this trigger will activate/deactivate it. trigger will begin inactive.
 *
 * sounds
 * 1)	secret
 * 2)	beep beep
 * 3)	large switch
 * 4)
 *
 * set "message" to text string
 */
void
trigger_enable(edict_t *self, edict_t *other /* unused */,
	edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_TRIGGER;
	self->use = Use_Multi;
	gi.linkentity(self);
}

void
SP_trigger_multiple(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (ent->sounds == 1)
	{
		ent->noise_index = gi.soundindex("misc/secret.wav");
	}
	else if (ent->sounds == 2)
	{
		ent->noise_index = gi.soundindex("misc/talk.wav");
	}
	else if (ent->sounds == 3)
	{
		ent->noise_index = gi.soundindex("misc/trigger1.wav");
	}

	if (!ent->wait)
	{
		ent->wait = 0.2;
	}

	ent->touch = Touch_Multi;
	ent->movetype = MOVETYPE_NONE;
	ent->svflags |= SVF_NOCLIENT;

	if (ent->spawnflags & (SPAWNFLAG_TRIGGER_TRIGGERED | SPAWNFLAG_TRIGGER_TOGGLE))
	{
		ent->solid = SOLID_NOT;
		ent->use = trigger_enable;
	}
	else
	{
		ent->solid = SOLID_TRIGGER;
		ent->use = Use_Multi;
	}

	if (!VectorCompare(ent->s.angles, vec3_origin))
	{
		G_SetMovedir(ent->s.angles, ent->movedir);
	}

	/* optech2: Quake 1's flag 1 is "no touch": fired only by its targetname
	   (Quake II's 1 lets monsters touch it) */
	if (level.quake1 && (ent->spawnflags & SPAWNFLAG_TRIGGER_MONSTER))
	{
		ent->spawnflags &= ~SPAWNFLAG_TRIGGER_MONSTER;
		ent->solid = SOLID_NOT;
		ent->use = Use_Multi;
	}

	/* optech2: Quake 1's "health" makes it a shootable trigger: solid so
	   shots hit it, no touch */
	if (level.quake1 && (ent->health > 0))
	{
		ent->max_health = ent->health;
		ent->takedamage = DAMAGE_YES;
		ent->die = Q1_Trigger_Killed;
		ent->touch = NULL;
		ent->solid = SOLID_BSP;
		ent->movetype = MOVETYPE_PUSH; /* damage sees a brush entity's box */
		ent->use = Use_Multi;
	}

	G_SetTriggerShape(ent); /* optech2: brushes or a box volume */
	gi.linkentity(ent);
}

/*
 * QUAKED trigger_once (.5 .5 .5) ? x x TRIGGERED
 *
 * Triggers once, then removes itself.
 *
 * You must set the key "target" to the name of another
 * object in the level that has a matching "targetname".
 *
 * If TRIGGERED, this trigger must be triggered before it is live.
 *
 * sounds
 *  1) secret
 *  2) beep beep
 *  3) large switch
 *
 * "message" string to be displayed when triggered
 */

void
SP_trigger_once(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	/* optech2: Quake 1's flag 1 is "no touch" (SP_trigger_multiple) */
	if (level.quake1)
	{
		ent->wait = -1;
		SP_trigger_multiple(ent);
		return;
	}

	/* make old maps work because I
	   messed up on flag assignments here
	   triggered was on bit 1 when it
	   should have been on bit 4 */
	if (ent->spawnflags & SPAWNFLAG_TRIGGER_MONSTER)
	{
		vec3_t v;

		VectorMA(ent->mins, 0.5, ent->size, v);
		ent->spawnflags &= ~SPAWNFLAG_TRIGGER_MONSTER;
		ent->spawnflags |= SPAWNFLAG_TRIGGER_TRIGGERED;
		gi.dprintf("fixed TRIGGERED flag on %s at %s\n", ent->classname, vtos(v));
	}

	ent->wait = -1;
	SP_trigger_multiple(ent);
}

/*
 * QUAKED trigger_relay (.5 .5 .5) (-8 -8 -8) (8 8 8)
 * This fixed size trigger cannot be touched,
 * it can only be fired by other events.
 * "crosslevel_flags" only fires once all these unit flags are set (optech2: from the re-release)
 */
void
trigger_relay_use(edict_t *self, edict_t *other /* unused */,
	edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	/* optech2: the re-release's "crosslevel_flags": only fires once every one of
	   these unit flags (target_crosslevel_trigger) is set */
	if (self->crosslevel_flags &&
		(self->crosslevel_flags != (game.serverflags & SFL_CROSS_TRIGGER_MASK & self->crosslevel_flags)))
	{
		return;
	}

	G_UseTargets(self, activator);
}

void
SP_trigger_relay(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->use = trigger_relay_use;
}

/*
 * ==============================================================================
 *
 * trigger_key
 *
 * ==============================================================================
 */

/*
 * QUAKED trigger_key (.5 .5 .5) (-8 -8 -8) (8 8 8)
 * A relay trigger that only fires its targets if player
 * has the proper key. Use "item" to specify the required key,
 * for example "key_data_cd"
 */
void
trigger_key_use(edict_t *self, edict_t *other /* unused */,
	edict_t *activator)
{
	int index;

	if (!self || !activator)
	{
		return;
	}

	if (!self->item)
	{
		return;
	}

	if (!activator->client)
	{
		return;
	}

	index = ITEM_INDEX(self->item);

	if (!activator->client->pers.inventory[index])
	{
		if (level.time < self->touch_debounce_time)
		{
			return;
		}

		self->touch_debounce_time = level.time + 5.0;
		gi.centerprintf(activator, "You need the %s", self->item->pickup_name);
		gi.sound(activator, CHAN_AUTO, gi.soundindex("misc/keytry.wav"), 1, ATTN_NORM, 0);
		return;
	}

	gi.sound(activator, CHAN_AUTO, gi.soundindex("misc/keyuse.wav"), 1, ATTN_NORM, 0);

	if (coop->value)
	{
		int player;
		edict_t *ent;

		if (strcmp(self->item->classname, "key_power_cube") == 0)
		{
			int cube;

			for (cube = 0; cube < 8; cube++)
			{
				if (activator->client->pers.power_cubes & (1 << cube))
				{
					break;
				}
			}

			for (player = 1; player <= game.maxclients; player++)
			{
				ent = &g_edicts[player];

				if (!ent->inuse)
				{
					continue;
				}

				if (!ent->client)
				{
					continue;
				}

				if (ent->client->pers.power_cubes & (1 << cube))
				{
					ent->client->pers.inventory[index]--;
					ent->client->pers.power_cubes &= ~(1 << cube);
				}
			}
		}
		else
		{
			for (player = 1; player <= game.maxclients; player++)
			{
				ent = &g_edicts[player];

				if (!ent->inuse)
				{
					continue;
				}

				if (!ent->client)
				{
					continue;
				}

				ent->client->pers.inventory[index] = 0;
			}
		}
	}
	else
	{
		activator->client->pers.inventory[index]--;
	}

	G_UseTargets(self, activator);

	self->use = NULL;
}

void
SP_trigger_key(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!st.item)
	{
		gi.dprintf("no key item for trigger_key at %s\n", vtos(self->s.origin));
		return;
	}

	self->item = FindItemByClassname(st.item);

	if (!self->item)
	{
		gi.dprintf("item %s not found for trigger_key at %s\n", st.item,
			vtos(self->s.origin));
		return;
	}

	if (!self->target)
	{
		gi.dprintf("%s at %s has no target\n", self->classname,
			vtos(self->s.origin));
		return;
	}

	gi.soundindex("misc/keytry.wav");
	gi.soundindex("misc/keyuse.wav");

	self->use = trigger_key_use;
}

/*
 * ==============================================================================
 *
 * trigger_counter
 *
 * ==============================================================================
 */

/*
 * QUAKED trigger_counter (.5 .5 .5) ? nomessage
 *
 * Acts as an intermediary for an action that takes multiple inputs.
 *
 * If nomessage is not set, it will print "1 more.. " etc when
 * triggered and "sequence complete" when finished.
 *
 * After the counter has been triggered "count" times (default 2),
 * it will fire all of it's targets and remove itself.
 */

void
trigger_counter_use(edict_t *self, edict_t *other /* unused */,
	edict_t *activator)
{
	if (!self || !activator)
	{
		return;
	}

	if (self->count == 0)
	{
		return;
	}

	self->count--;

	if (self->count)
	{
		if (!(self->spawnflags & SPAWNFLAG_COUNTER_NOMESSAGE))
		{
			gi.centerprintf(activator, "%i more to go...", self->count);
			gi.sound(activator, CHAN_AUTO, gi.soundindex("misc/talk1.wav"), 1, ATTN_NORM, 0);
		}

		return;
	}

	if (!(self->spawnflags & SPAWNFLAG_COUNTER_NOMESSAGE))
	{
		gi.centerprintf(activator, "Sequence completed!");
		gi.sound(activator, CHAN_AUTO, gi.soundindex("misc/talk1.wav"), 1, ATTN_NORM, 0);
	}

	self->activator = activator;
	multi_trigger(self);
}

void
SP_trigger_counter(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->wait = -1;

	if (!self->count)
	{
		self->count = 2;
	}

	self->use = trigger_counter_use;
}

/*
 * ==============================================================================
 *
 * trigger_always
 *
 * ==============================================================================
 */

/*
 * QUAKED trigger_always (.5 .5 .5) (-8 -8 -8) (8 8 8)
 *
 * This trigger will always fire. It is activated by the world.
 */
void
SP_trigger_always(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	/* we must have some delay to make
	   sure our use targets are present */
	if (ent->delay < 0.2)
	{
		ent->delay = 0.2;
	}

	G_UseTargets(ent, ent);
}

/*
 * ==============================================================================
 *
 * trigger_push
 *
 * ==============================================================================
 */

void
trigger_push_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	if (strcmp(other->classname, "grenade") == 0)
	{
		VectorScale(self->movedir, self->speed * 10, other->velocity);
	}
	else if (other->health > 0)
	{
		VectorScale(self->movedir, self->speed * 10, other->velocity);

		if (other->client)
		{
			/* don't take falling damage
			   immediately from this */
			VectorCopy(other->velocity, other->client->oldvelocity);

			if (!(self->spawnflags & SPAWNFLAG_PUSH_SILENT) &&
				(other->fly_sound_debounce_time < level.time))
			{
				other->fly_sound_debounce_time = level.time + 1.5;
				gi.sound(other, CHAN_AUTO, windsound, 1, ATTN_NORM, 0);
			}
		}
	}

	if (self->spawnflags & SPAWNFLAG_PUSH_ONCE)
	{
		G_FreeEdict(self);
	}
}

/*
 * QUAKED trigger_push (.5 .5 .5) ? PUSH_ONCE
 * Pushes the player
 *
 * "speed"		defaults to 1000
 */
static void
trigger_effect(edict_t *self)
{
	vec3_t origin;
	vec3_t size;
	int i;

	if (!self)
	{
		return;
	}

	VectorScale(self->size, 0.5, size);
	VectorAdd(self->absmin, size, origin);

	for (i = 0; i < 10; i++)
	{
		origin[2] += (self->speed * 0.01) * (i + random());
		gi.WriteByte(svc_temp_entity);
		gi.WriteByte(TE_TUNNEL_SPARKS);
		gi.WriteByte(1);
		gi.WritePosition(origin);
		gi.WriteDir(vec3_origin);
		gi.WriteByte(0x74 + (randk() & 7));
		gi.multicast(self->s.origin, MULTICAST_PVS);
	}
}

void
trigger_push_inactive(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->delay > level.time)
	{
		self->nextthink = level.time + 0.1;
	}
	else
	{
		self->touch = trigger_push_touch;
		self->think = trigger_push_active;
		self->nextthink = level.time + 0.1;
		self->delay = self->nextthink + self->wait;
	}
}

void
trigger_push_active(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->delay > level.time)
	{
		self->nextthink = level.time + 0.1;
		trigger_effect(self);
	}
	else
	{
		self->touch = NULL;
		self->think = trigger_push_inactive;
		self->nextthink = level.time + 0.1;
		self->delay = self->nextthink + self->wait;
	}
}

void
trigger_push_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->solid == SOLID_NOT)
	{
		self->solid = SOLID_TRIGGER;
	}
	else
	{
		self->solid = SOLID_NOT;
	}

	gi.linkentity(self);
}

/*
 * QUAKED trigger_push (.5 .5 .5) ? PUSH_ONCE START_OFF SILENT
 * Pushes the player
 * "speed"		defaults to 1000
 *
 * If targeted, it will toggle on and off when used.
 *
 * START_OFF - toggled trigger_push begins in off setting
 * SILENT - doesn't make wind noise
 */
void
SP_trigger_push(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);
	windsound = gi.soundindex("misc/windfly.wav");
	self->touch = trigger_push_touch;

	if (!self->speed)
	{
		self->speed = 1000;
	}

	if (self->spawnflags & SPAWNFLAG_PUSH_START_OFF)
	{
		if (!self->wait)
		{
			self->wait = 10;
		}

		self->think = trigger_push_active;
		self->nextthink = level.time + 0.1;
		self->delay = self->nextthink + self->wait;
	}

	if (self->targetname) /* toggleable */
	{
		self->use = trigger_push_use;

		if (self->spawnflags & SPAWNFLAG_PUSH_START_OFF)
		{
			self->solid = SOLID_NOT;
		}
	}
	else if (self->spawnflags & SPAWNFLAG_PUSH_START_OFF)
	{
		gi.dprintf("trigger_push is START_OFF but not targeted.\n");
		self->svflags = 0;
		self->touch = NULL;
		self->solid = SOLID_BSP;
		self->movetype = MOVETYPE_PUSH;
	}

	gi.linkentity(self);
}

/*
 * ==============================================================================
 *
 * trigger_hurt
 *
 * ==============================================================================
 */

/*
 * QUAKED trigger_hurt (.5 .5 .5) ? START_OFF TOGGLE SILENT NO_PROTECTION SLOW
 *
 * Any entity that touches this will be hurt.
 *
 * It does dmg points of damage each server frame
 *
 * SILENT			supresses playing the sound
 * SLOW			changes the damage rate to once per second
 * NO_PROTECTION	*nothing* stops the damage
 *
 * "dmg"			default 5 (whole numbers only)
 *
 */
void
hurt_use(edict_t *self, edict_t *other /* unused */,
	edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->solid == SOLID_NOT)
	{
		int i, num;
		edict_t *touch[MAX_EDICTS], *hurtme;

		self->solid = SOLID_TRIGGER;
		num = gi.BoxEdicts(self->absmin, self->absmax,
			touch, MAX_EDICTS, AREA_SOLID);

		/* Check for idle monsters in
		   trigger hurt */
		for (i = 0; i < num; i++)
		{
			hurtme = touch[i];
			hurt_touch(self, hurtme, NULL, NULL);
		}
	}
	else
	{
		self->solid = SOLID_NOT;
	}

	gi.linkentity(self);

	if (!(self->spawnflags & SPAWNFLAG_HURT_TOGGLE))
	{
		self->use = NULL;
	}
}

void
hurt_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	int dflags;

	if (!self || !other)
	{
		return;
	}

	if (!other->takedamage)
	{
		return;
	}

	if (self->timestamp > level.time)
	{
		return;
	}

	if (self->spawnflags & SPAWNFLAG_HURT_SLOW)
	{
		self->timestamp = level.time + 1;
	}
	else
	{
		self->timestamp = level.time + FRAMETIME;
	}

	if (!(self->spawnflags & SPAWNFLAG_HURT_SILENT))
	{
		if ((level.framenum % 10) == 0)
		{
			gi.sound(other, CHAN_AUTO, self->noise_index, 1, ATTN_NORM, 0);
		}
	}

	if (self->spawnflags & SPAWNFLAG_HURT_NO_PROTECTION)
	{
		dflags = DAMAGE_NO_PROTECTION;
	}
	else
	{
		dflags = 0;
	}

	T_Damage(other, self, self, vec3_origin, other->s.origin, vec3_origin,
		self->dmg, self->dmg, dflags, MOD_TRIGGER_HURT);
}

void
SP_trigger_hurt(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);

	self->noise_index = gi.soundindex("world/electro.wav");
	self->touch = hurt_touch;

	if (!self->dmg)
	{
		self->dmg = 5;
	}

	if (self->spawnflags & SPAWNFLAG_HURT_START_OFF)
	{
		self->solid = SOLID_NOT;
	}
	else
	{
		self->solid = SOLID_TRIGGER;
	}

	if (self->spawnflags & SPAWNFLAG_HURT_TOGGLE)
	{
		self->use = hurt_use;
	}

	gi.linkentity(self);
}

/*
 * ==============================================================================
 *
 * trigger_gravity
 *
 * ==============================================================================
 */

void
trigger_gravity_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->solid == SOLID_NOT)
	{
		self->solid = SOLID_TRIGGER;
	}
	else
	{
		self->solid = SOLID_NOT;
	}

	gi.linkentity(self);
}

/*
 * QUAKED trigger_gravity (.5 .5 .5) ?
 * Changes the touching entites gravity to
 * the value of "gravity".  1.0 is standard
 * gravity for the level.
 */
void
trigger_gravity_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	other->gravity = self->gravity;
}

/*
 * QUAKED trigger_gravity (.5 .5 .5) ? TOGGLE START_OFF
 * Changes the touching entites gravity to
 * the value of "gravity".  1.0 is standard
 * gravity for the level.
 *
 * TOGGLE - trigger_gravity can be turned on and off
 * START_OFF - trigger_gravity starts turned off (implies TOGGLE)
 */
void
SP_trigger_gravity(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (st.gravity == 0)
	{
		gi.dprintf("trigger_gravity without gravity set at %s\n",
			vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	InitTrigger(self);
	self->gravity = (int)strtol(st.gravity, (char **)NULL, 10);

	if (self->spawnflags & SPAWNFLAG_GRAVITY_TOGGLE) /* TOGGLE */
	{
		self->use = trigger_gravity_use;
	}

	if (self->spawnflags & SPAWNFLAG_GRAVITY_START_OFF) /* START_OFF */
	{
		self->use = trigger_gravity_use;
		self->solid = SOLID_NOT;
	}

	self->touch = trigger_gravity_touch;
	gi.linkentity(self);
}

/*
 * ==============================================================================
 *
 * trigger_monsterjump
 *
 * ==============================================================================
 */

/*
 * QUAKED trigger_monsterjump (.5 .5 .5) ?
 * Walking monsters that touch this will jump in the direction of the trigger's angle
 *
 * "speed"  default to 200, the speed thrown forward
 * "height" default to 200, the speed thrown upwards
 */

void
trigger_monsterjump_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self || !other)
	{
		return;
	}

	if (other->flags & (FL_FLY | FL_SWIM))
	{
		return;
	}

	if (other->svflags & SVF_DEADMONSTER)
	{
		return;
	}

	if (!(other->svflags & SVF_MONSTER))
	{
		return;
	}

	/* set XY even if not on ground, so the jump will clear lips */
	other->velocity[0] = self->movedir[0] * self->speed;
	other->velocity[1] = self->movedir[1] * self->speed;

	if (!other->groundentity)
	{
		return;
	}

	other->groundentity = NULL;
	other->velocity[2] = self->movedir[2];
}

void
SP_trigger_monsterjump(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->speed)
	{
		self->speed = 200;
	}

	if (!st.height)
	{
		st.height = 200;
	}

	if (self->s.angles[YAW] == 0)
	{
		self->s.angles[YAW] = 360;
	}

	InitTrigger(self);
	self->touch = trigger_monsterjump_touch;
	self->movedir[2] = st.height;
}

/* QUAKED trigger_flashlight (.5 .5 .5) ?
 * Players moving against this trigger will have their flashlight turned on or off.
 * "style" default to 0, set to 1 to always turn flashlight on, 2 to always turn off,
 *      otherwise "angles" are used to control on/off state
 */

#define SPAWNFLAG_FLASHLIGHT_CLIPPED 1

void
trigger_flashlight_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!other->client)
	{
		return;
	}

	if (self->style == 1)
	{
		P_ToggleFlashlight(other, true);
	}
	else if (self->style == 2)
	{
		P_ToggleFlashlight(other, false);
	}
	else if (VectorLength(other->velocity) > 6)
	{
		vec3_t forward;

		VectorNormalize2(other->velocity, forward);

		P_ToggleFlashlight(other, _DotProduct(forward, self->movedir) > 0);
	}
}

void
SP_trigger_flashlight(edict_t *self)
{
	if (self->s.angles[YAW] == 0)
	{
		self->s.angles[YAW] = 360;
	}

	InitTrigger(self);
	self->touch = trigger_flashlight_touch;
	self->movedir[2] = (float)st.height;

	gi.linkentity(self);
}

/*
 * QUAKED trigger_fog (.5 .5 .5) ? AFFECT_FOG AFFECT_HEIGHTFOG INSTANTANEOUS FORCE BLEND
 *
 * Players moving against this trigger will have their fog settings changed.
 * Fog/heightfog will be adjusted if the spawnflags are set. Instantaneous
 * ignores any delays. Force causes it to ignore movement dir and always use
 * the "on" values. Blend causes it to change towards how far you are into the trigger
 * with respect to angles.
 * "target" can target an info_notnull to pull the keys below from.
 * "delay" default to 0.5; time in seconds a change in fog will occur over
 * "wait" default to 0.0; time in seconds before a re-trigger can be executed
 *
 * "fog_density"; density value of fog, 0-1
 * "fog_color"; color value of fog, 3d vector with values between 0-1 (r g b)
 * "fog_density_off"; transition density value of fog, 0-1
 * "fog_color_off"; transition color value of fog, 3d vector with values between 0-1 (r g b)
 * "fog_sky_factor"; sky factor value of fog, 0-1
 * "fog_sky_factor_off"; transition sky factor value of fog, 0-1
 *
 * "heightfog_falloff"; falloff value of heightfog, 0-1
 * "heightfog_density"; density value of heightfog, 0-1
 * "heightfog_start_color"; the start color for the fog (r g b, 0-1)
 * "heightfog_start_dist"; the start distance for the fog (units)
 * "heightfog_end_color"; the start color for the fog (r g b, 0-1)
 * "heightfog_end_dist"; the end distance for the fog (units)
 *
 * "heightfog_falloff_off"; transition falloff value of heightfog, 0-1
 * "heightfog_density_off"; transition density value of heightfog, 0-1
 * "heightfog_start_color_off"; transition the start color for the fog (r g b, 0-1)
 * "heightfog_start_dist_off"; transition the start distance for the fog (units)
 * "heightfog_end_color_off"; transition the start color for the fog (r g b, 0-1)
 * "heightfog_end_dist_off"; transition the end distance for the fog (units)
 */

#define SPAWNFLAG_FOG_AFFECT_FOG 1
#define SPAWNFLAG_FOG_AFFECT_HEIGHTFOG 2
#define SPAWNFLAG_FOG_INSTANTANEOUS 4
#define SPAWNFLAG_FOG_FORCE 8
#define SPAWNFLAG_FOG_BLEND 16

void
trigger_fog_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */, const csurface_t *surf /* unused */)
{
	edict_t *fog_value_storage;

	if (!other->client)
	{
		return;
	}

	if (self->timestamp > level.time)
	{
		return;
	}

	self->timestamp = level.time + self->wait;

	fog_value_storage = self;

	if (self->movetarget)
	{
		fog_value_storage = self->movetarget;
	}

	if (self->spawnflags & SPAWNFLAG_FOG_INSTANTANEOUS)
	{
		other->client->pers.fog_transition_time = 0;
	}
	else
	{
		other->client->pers.fog_transition_time = fog_value_storage->delay;
	}

	if (self->spawnflags & SPAWNFLAG_FOG_BLEND)
	{
		vec3_t center, half_size, start, end, player_dist,
			player_dist_diff, start_end;
		float dist;
		int i;

		VectorAdd(self->absmin, self->absmax, center);
		VectorScale(center, 0.5, center);
		VectorAdd(self->size, other->size, half_size);
		VectorScale(half_size, 0.5, half_size);

		VectorScale(self->movedir, -1.0, start);
		VectorScale(self->movedir, 1.0, end);
		for (i = 0; i < 3; i++)
		{
			start[i] *= half_size[i];
			end[i] *= half_size[i];
		}

		VectorSubtract(other->s.origin, center, player_dist);
		for (i = 0; i < 3; i++)
		{
			player_dist[i] *= fabs(self->movedir[i]);
		}

		VectorSubtract(player_dist, start, player_dist_diff);
		dist = VectorLength(player_dist_diff);
		VectorSubtract(start, end, start_end);
		dist /= VectorLength(start_end);
		dist = Q_clamp(dist, 0.f, 1.f);

		if (self->spawnflags & SPAWNFLAG_FOG_AFFECT_FOG)
		{
			other->client->pers.wanted_fog[0] = Q_lerp(
				fog_value_storage->fog.density_off, fog_value_storage->fog.density, dist);
			other->client->pers.wanted_fog[1] = Q_lerp(
				fog_value_storage->fog.color_off[0], fog_value_storage->fog.color[0], dist);
			other->client->pers.wanted_fog[2] = Q_lerp(
				fog_value_storage->fog.color_off[1], fog_value_storage->fog.color[1], dist);
			other->client->pers.wanted_fog[3] = Q_lerp(
				fog_value_storage->fog.color_off[2], fog_value_storage->fog.color[2], dist);
			other->client->pers.wanted_fog[4] = Q_lerp(
				fog_value_storage->fog.sky_factor_off, fog_value_storage->fog.sky_factor, dist);
		}

		if (self->spawnflags & SPAWNFLAG_FOG_AFFECT_HEIGHTFOG)
		{
			VectorLerp(
				fog_value_storage->heightfog.start_color_off,
				fog_value_storage->heightfog.start_color,
				dist,
				other->client->pers.wanted_heightfog.start);

			VectorLerp(
				fog_value_storage->heightfog.end_color_off,
				fog_value_storage->heightfog.end_color,
				dist,
				other->client->pers.wanted_heightfog.end);

			other->client->pers.wanted_heightfog.start[3] = Q_lerp(
				fog_value_storage->heightfog.start_dist_off,
				fog_value_storage->heightfog.start_dist, dist);
			other->client->pers.wanted_heightfog.end[3] = Q_lerp(
				fog_value_storage->heightfog.end_dist_off,
				fog_value_storage->heightfog.end_dist, dist);
			other->client->pers.wanted_heightfog.falloff = Q_lerp(
				fog_value_storage->heightfog.falloff_off,
				fog_value_storage->heightfog.falloff, dist);
			other->client->pers.wanted_heightfog.density = Q_lerp(
				fog_value_storage->heightfog.density_off,
				fog_value_storage->heightfog.density, dist);
		}

		return;
	}

	bool use_on = true;

	if (!(self->spawnflags & SPAWNFLAG_FOG_FORCE))
	{
		float len;
		vec3_t forward;

		VectorCopy(other->velocity, forward);
		len = VectorNormalize(forward);

		// not moving enough to trip; this is so we don't trip
		// the wrong direction when on an elevator, etc.
		if (len <= 0.0001f)
		{
			return;
		}

		use_on = _DotProduct(forward, self->movedir) > 0;
	}

	if (self->spawnflags & SPAWNFLAG_FOG_AFFECT_FOG)
	{
		if (use_on)
		{
			int i;
			other->client->pers.wanted_fog[0] = fog_value_storage->fog.density;
			other->client->pers.wanted_fog[4] = fog_value_storage->fog.sky_factor;
			for (i = 0; i < 3; i++)
			{
				other->client->pers.wanted_fog[i + 1] = fog_value_storage->fog.color[i];
			}
		}
		else
		{
			int i;

			other->client->pers.wanted_fog[0] = fog_value_storage->fog.density_off;
			other->client->pers.wanted_fog[4] = fog_value_storage->fog.sky_factor_off;
			for (i = 0; i < 3; i++)
			{
				other->client->pers.wanted_fog[i + 1] = fog_value_storage->fog.color_off[i];
			}
		}
	}

	if (self->spawnflags & SPAWNFLAG_FOG_AFFECT_HEIGHTFOG)
	{
		if (use_on)
		{
			/* start */
			VectorCopy(
				fog_value_storage->heightfog.start_color,
				other->client->pers.wanted_heightfog.start);
			other->client->pers.wanted_heightfog.start[3] =
				fog_value_storage->heightfog.start_dist;
			/* end */
			VectorCopy(
				fog_value_storage->heightfog.end_color,
				other->client->pers.wanted_heightfog.end);
			other->client->pers.wanted_heightfog.end[3] =
				fog_value_storage->heightfog.end_dist;

			/* falloff, density */
			other->client->pers.wanted_heightfog.falloff =
				fog_value_storage->heightfog.falloff;
			other->client->pers.wanted_heightfog.density =
				fog_value_storage->heightfog.density;
		}
		else
		{
			/* start */
			VectorCopy(
				fog_value_storage->heightfog.start_color_off,
				other->client->pers.wanted_heightfog.start);
			other->client->pers.wanted_heightfog.start[3] =
				fog_value_storage->heightfog.start_dist_off;
			/* end */
			VectorCopy(
				fog_value_storage->heightfog.end_color_off,
				other->client->pers.wanted_heightfog.end);
			other->client->pers.wanted_heightfog.end[3] =
				fog_value_storage->heightfog.end_dist_off;

			/* falloff, density */
			other->client->pers.wanted_heightfog.falloff =
				fog_value_storage->heightfog.falloff_off;
			other->client->pers.wanted_heightfog.density =
				fog_value_storage->heightfog.density_off;
		}
	}
}

void
SP_trigger_fog(edict_t *self)
{
	if (self->s.angles[YAW] == 0)
	{
		self->s.angles[YAW] = 360;
	}

	InitTrigger(self);

	if (!(self->spawnflags & (SPAWNFLAG_FOG_AFFECT_FOG | SPAWNFLAG_FOG_AFFECT_HEIGHTFOG)))
	{
		Com_Printf("WARNING: %s with no fog spawnflags set\n", self->classname);
	}

	if (self->target)
	{
		self->movetarget = G_PickTarget(self->target);

		if (self->movetarget)
		{
			if (!self->movetarget->delay)
			{
				self->movetarget->delay = 0.5f;
			}
		}
	}

	if (!self->delay)
	{
		self->delay = 0.5f;
	}

	self->touch = trigger_fog_touch;
}

/*
 * QUAKED trigger_fogdensity (.5 .5 .5) ?
 * Heretic 2: Sets r_fog_density
 *
 * target: Fog density (.01 - .0001)
 */
void
trigger_fogdensity_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	float density;
	int i;

	if (!self || !other || !other->client)
	{
		return;
	}

	density = (float)strtod(self->target, (char **)NULL) * 10;
	other->client->pers.wanted_fog[0] = density;
	other->client->pers.wanted_fog[4] = 1.0;
	for (i = 0; i < 3; i++)
	{
		other->client->pers.wanted_fog[i + 1] = 0.75;
	}
}

void
SP_trigger_fogdensity(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);
	self->touch = trigger_fogdensity_touch;
}

/*
 * QUAKED choose_cdtrack (.5 .5 .5) ?
 * Heretic 2: Sets CD track
 *
 * style: CD Track Id
 */
void
choose_cdtrack_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self)
	{
		return;
	}

	gi.configstring(CS_CDTRACK, va("%i", self->style));
}

void
SP_choose_cdtrack(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);
	self->touch = choose_cdtrack_touch;
}

/*
 * QUAKED trigger_mission_give (.5 .5 .5) ?
 * Heretic 2: Gives mission objectives
 *
 * message: "Message (index in strings.txt)"
 */
void
trigger_mission_give_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	const char *message;

	if (!self)
	{
		return;
	}

	message = gi.LocalizationMessage(self->message, NULL);

	if (strncmp(message, game.helpmessage1, sizeof(game.helpmessage1)) &&
		strncmp(message, game.helpmessage2, sizeof(game.helpmessage2)))
	{
		if (!game.helpmessage1[0])
		{
			Q_strlcpy(game.helpmessage1, message, sizeof(game.helpmessage1));
		}
		else
		{
			Q_strlcpy(game.helpmessage2, message, sizeof(game.helpmessage2));
		}

		gi.centerprintf(other, message);
	}

	G_UseTargets(self, self);
}

void
SP_trigger_mission_give(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);
	self->touch = trigger_mission_give_touch;
}

/*
 * QUAKED trigger_mission_take (.5 .5 .5) ?
 * Heretic 2: Removes mission objectives
 *
 * spawnflags:
 *  16: Take objective 1
 *  32: Take objective 2
 */
void
trigger_mission_take_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (!self)
	{
		return;
	}

	if (self->spawnflags & 16)
	{
		game.helpmessage1[0] = 0;
	}

	if (self->spawnflags & 32)
	{
		game.helpmessage2[0] = 0;
	}

	G_UseTargets(self, self);
}

void
SP_trigger_mission_take(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);
	self->touch = trigger_mission_take_touch;
}

/*
 * QUAKED misc_update_spawner (.5 .5 .5) ?
 *
 * Heretic 2: Updates level spawn point to trigger's position. Relevant for
 * teleport spell.
 *
 * Replaced spawn points to map submodel position.
 */
void
misc_update_spawner_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	edict_t *spot = NULL;

	if (!self || !other || !other->client)
	{
		return;
	}

	spot = SP_GetSpawnPoint();

	if (spot)
	{
		int i;

		/* copy trigger position and angles to spawn point */
		for (i = 0; i < 3; i++)
		{
			spot->s.origin[i] = (self->mins[i] + self->maxs[i]) / 2;
		}

		VectorCopy(self->s.angles, spot->s.angles);
	}

	G_FreeEdict(self);
}

void
SP_misc_update_spawner(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);
	self->touch = misc_update_spawner_touch;
}

/*
 * ==============================================================================
 *
 * optech2: the re-release's trigger_coop_relay, trigger_health_relay and
 * trigger_safe_fall (Quake II PSX and other re-release maps use them)
 *
 * ==============================================================================
 */

#define SPAWNFLAG_COOP_RELAY_AUTO_FIRE 1

/* a player that doesn't count toward "everyone is here": dead, flying
   about in noclip, a spectator, or not in a player body */
static qboolean
trigger_coop_relay_skip(const edict_t *player)
{
	return (player->health <= 0 || player->deadflag || player->movetype == MOVETYPE_NOCLIP ||
			player->client->resp.spectator || player->s.modelindex != 255);
}

static qboolean
trigger_coop_relay_inside(const edict_t *self, const edict_t *player)
{
	int n;

	for (n = 0; n < 3; n++)
	{
		if (player->absmin[n] > self->absmax[n] || player->absmax[n] < self->absmin[n])
		{
			return false;
		}
	}

	return true;
}

/* true when every counted player is inside; tells the ones outside to come
   (message2), at most every 5 seconds */
static qboolean
trigger_coop_relay_everyone_here(edict_t *self)
{
	qboolean everyone = true;
	int i;

	if (!coop->value)
	{
		return true; /* single player: a plain trigger_relay */
	}

	for (i = 1; i <= game.maxclients; i++)
	{
		edict_t *player = &g_edicts[i];

		if (!player->inuse || !player->client || trigger_coop_relay_skip(player))
		{
			continue;
		}

		if (trigger_coop_relay_inside(self, player))
		{
			continue;
		}

		if (self->timestamp < level.time && self->map)
		{
			gi.centerprintf(player, "%s", self->map);
		}

		everyone = false;
	}

	return everyone;
}

void
trigger_coop_relay_use(edict_t *self, edict_t *other /* unused */, edict_t *activator)
{
	const char *message;

	if (!self)
	{
		return;
	}

	if (!trigger_coop_relay_everyone_here(self))
	{
		if (self->timestamp < level.time && activator && activator->client && self->message)
		{
			gi.centerprintf(activator, "%s", self->message);
		}

		self->timestamp = level.time + 5;
		return;
	}

	/* fire without printing its own message */
	message = self->message;
	self->message = NULL;
	G_UseTargets(self, activator);
	self->message = (char *)message;
}

/* AUTO_FIRE: fires (once) when every player is inside */
void
trigger_coop_relay_think(edict_t *self)
{
	int counted = 0, inside = 0, i;

	if (!self)
	{
		return;
	}

	for (i = 1; i <= game.maxclients; i++)
	{
		const edict_t *player = &g_edicts[i];

		if (!player->inuse || !player->client || trigger_coop_relay_skip(player))
		{
			continue;
		}

		counted++;

		if (trigger_coop_relay_inside(self, player))
		{
			inside++;
		}
	}

	if (counted && inside == counted)
	{
		const char *message = self->message;

		self->message = NULL;
		G_UseTargets(self, &g_edicts[1]);
		self->message = (char *)message;
		G_FreeEdict(self);
		return;
	}

	if (inside && self->timestamp < level.time)
	{
		for (i = 1; i <= game.maxclients; i++)
		{
			edict_t *player = &g_edicts[i];

			if (!player->inuse || !player->client || trigger_coop_relay_skip(player))
			{
				continue;
			}

			gi.centerprintf(player, "%s", trigger_coop_relay_inside(self, player) ? self->message : self->map);
		}

		self->timestamp = level.time + 5;
	}

	self->nextthink = level.time + self->wait;
}

/*
 * QUAKED trigger_coop_relay (.5 .5 .5) ? AUTO_FIRE
 * Like a trigger_relay, but in co-op every player must be inside its box
 * for it to fire; otherwise a message is printed. In single player it
 * fires like a trigger_relay.
 *
 * AUTO_FIRE - checks every "wait" seconds instead of waiting to be fired,
 *             fires once everyone is in, then removes itself.
 *
 * "message"  printed to the player who fired it when not everyone is inside
 * "message2" printed to the players who aren't inside
 * "wait"     seconds between checks for AUTO_FIRE (1 default)
 */
void
SP_trigger_coop_relay(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (self->targetname && (self->spawnflags & SPAWNFLAG_COOP_RELAY_AUTO_FIRE))
	{
		gi.dprintf("%s at %s: targetname and AUTO_FIRE don't go together\n", self->classname,
			vtos(self->s.origin));
	}

	InitTrigger(self);

	if (!self->message)
	{
		self->message = "Waiting for all players.";
	}

	if (!self->map)
	{
		self->map = "The other players are waiting for you.";
	}

	if (!self->wait)
	{
		self->wait = 1;
	}

	if (self->spawnflags & SPAWNFLAG_COOP_RELAY_AUTO_FIRE)
	{
		self->think = trigger_coop_relay_think;
		self->nextthink = level.time + self->wait;
	}
	else
	{
		self->use = trigger_coop_relay_use;
	}

	self->svflags |= SVF_NOCLIENT;
	gi.linkentity(self);
}

void
trigger_health_relay_use(edict_t *self, edict_t *other, edict_t *activator)
{
	float health_left;

	if (!self || !other || other->max_health <= 0)
	{
		return;
	}

	health_left = (float)other->health / (float)other->max_health;

	if (health_left < 0)
	{
		health_left = 0;
	}

	/* "speed" is the share of health it waits for */
	if (health_left > self->speed)
	{
		return;
	}

	G_UseTargets(self, activator);
	G_FreeEdict(self);
}

/*
 * QUAKED trigger_health_relay (1.0 1.0 0.0) (-8 -8 -8) (8 8 8)
 * A relay that fires once a monster pointing at it (its "healthtarget")
 * is down to a share of its health, then removes itself.
 *
 * "targetname" the name the monster's "healthtarget" uses
 * "speed"      the share of health left to fire at, 0 to 1 (0.5 = half)
 */
void
SP_trigger_health_relay(edict_t *self)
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

	if (self->speed < 0 || self->speed > 100)
	{
		gi.dprintf("%s at %s: \"speed\" (share of health) must be 0 to 1\n", self->classname,
			vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	self->svflags |= SVF_NOCLIENT;
	self->use = trigger_health_relay_use;
}

void
trigger_safe_fall_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /* unused */)
{
	if (other && other->client && !other->groundentity)
	{
		other->client->landmark_free_fall = true;
	}
}

/*
 * QUAKED trigger_safe_fall (.5 .5 .5) ?
 * A player who touches this while already in the air takes no damage on
 * their next landing (from the re-release's Quake II PSX).
 */
void
SP_trigger_safe_fall(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);
	self->touch = trigger_safe_fall_touch;
	self->svflags |= SVF_NOCLIENT;
	self->solid = SOLID_TRIGGER;
	gi.linkentity(self);
}

/*
 * QUAKED trigger_lua (.5 .5 1) ? START_OFF
 *
 * optech2: a zone for Lua scripts: when a player goes in, scripts get a
 * "zone_enter" event, and "zone_leave" when they come out, die or leave the
 * game, each with the zone's name and the player's number:
 * game.on("zone_enter", function(zone, player) ... end).
 * Brushes, or a box volume (its "mins" and "maxs" keys) placed in the
 * in-game editor with no compile.
 *
 * "zone"       the name the events carry (default: its targetname)
 * "targetname" using it turns it on and off
 *
 * START_OFF: it does nothing until it's used.
 */
#define TRIGGER_LUA_START_OFF 1

static qboolean
trigger_lua_overlaps(const edict_t *zone, const edict_t *other)
{
	for (int n = 0; n < 3; n++)
	{
		if (other->absmin[n] > zone->absmax[n] || other->absmax[n] < zone->absmin[n])
		{
			return false;
		}
	}

	return true;
}

void
trigger_lua_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */, const csurface_t *surf /* unused */)
{
	if (!self || !other || !other->client || other->health <= 0)
	{
		return;
	}

	const unsigned int bit = 1u << ((other - g_edicts - 1) & 31);

	if (!(self->zone_inside & bit))
	{
		self->zone_inside |= bit;
		Script_ZoneEnter(self, other);
	}
}

/* who came out: a player not touching it any more, dead, or gone */
void
trigger_lua_think(edict_t *self)
{
	if (!self)
	{
		return;
	}

	for (int player = 0; player < 32 && player < game.maxclients; player++)
	{
		const unsigned int bit = 1u << player;
		const edict_t *client = &g_edicts[player + 1];

		if ((self->zone_inside & bit) &&
			(!client->inuse || !client->client || client->health <= 0 || self->solid == SOLID_NOT ||
				!trigger_lua_overlaps(self, client)))
		{
			self->zone_inside &= ~bit;
			Script_ZoneLeave(self, client);
		}
	}

	self->nextthink = level.time + FRAMETIME;
}

void
trigger_lua_use(edict_t *self, edict_t *other /* unused */, edict_t *activator /* unused */)
{
	if (!self)
	{
		return;
	}

	self->solid = (self->solid == SOLID_NOT) ? SOLID_TRIGGER : SOLID_NOT;
	gi.linkentity(self);
}

void
SP_trigger_lua(edict_t *self)
{
	if (!self)
	{
		return;
	}

	InitTrigger(self);
	self->touch = trigger_lua_touch;
	self->think = trigger_lua_think;
	self->nextthink = level.time + FRAMETIME;
	self->zone_inside = 0u;

	if (self->targetname)
	{
		self->use = trigger_lua_use;
	}

	if (self->spawnflags & TRIGGER_LUA_START_OFF)
	{
		self->solid = SOLID_NOT;
	}

	gi.linkentity(self);
}
