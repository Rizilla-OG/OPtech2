/*
 * Copyright (C) 1997-2001 Id Software, Inc.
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
 * optech2: additions this game library offers the engine beyond the game
 * and client game APIs (src/common/header/optech2_ext.h): its own player
 * movement (src/common/shared/pmove.c, compiled into this library), so the
 * client predicts with the same code the server moves players with, and its
 * client effects (src/game/cgame_fx/).
 *
 * =======================================================================
 */

#include <limits.h>
#include <stddef.h>

#include "header/local.h"
#include "../common/header/optech2_ext.h"

extern const optech2_fx_ext_t fx_extension; /* cgame_fx/fx_main.c */

static const optech2_pmove_ext_t pmove_extension = {
	OPTECH2_PMOVE_EXT_VERSION,
	sizeof(pmove_t),
	PmoveEx
};

/* the engine's services (paths, ...): set when the game library is loaded
   by an engine that has them, NULL otherwise */
const optech2_server_import_t *gi_optech2;

static void
Server_SetImport(const optech2_server_import_t *import)
{
	gi_optech2 = (import && import->version == OPTECH2_SERVER_EXT_VERSION) ? import : NULL;
}

/* optech2: live editing for the in-game editor (g_spawn.c) */
static const optech2_edit_ext_t edit_extension = {
	OPTECH2_EDIT_EXT_VERSION,
	G_LiveSpawnedEntity,
	G_LiveSpawnEntity,
	G_LiveRemoveEntity,
};

static const optech2_server_ext_t server_extension = {
	OPTECH2_SERVER_EXT_VERSION,
	Server_SetImport,
};

/* net fields: our edict's own state for clients (optech2_ext.h) */
static const optech2_netfield_t netfields[] = {
	{"health", OPTECH2_NETFIELD_INT16, offsetof(edict_t, net.health)},
	{"max_health", OPTECH2_NETFIELD_INT16, offsetof(edict_t, net.max_health)},
	{"light", OPTECH2_NETFIELD_INT32, offsetof(edict_t, net.light)},
	{"layer_frame", OPTECH2_NETFIELD_INT16, offsetof(edict_t, net.layer_frame)},
	{"layer_weight", OPTECH2_NETFIELD_UINT8, offsetof(edict_t, net.layer_weight)},
	{"fx", OPTECH2_NETFIELD_INT32, offsetof(edict_t, net.fx)},
	{"fx_color", OPTECH2_NETFIELD_INT32, offsetof(edict_t, net.fx_color)},
};

static const optech2_netfields_ext_t netfields_extension = {
	OPTECH2_NETFIELDS_EXT_VERSION,
	sizeof(netfields) / sizeof(netfields[0]),
	netfields};

static short
NetFieldShort(int value)
{
	return (value < 0) ? 0 : ((value > SHRT_MAX) ? SHRT_MAX : value);
}

/* a light for edict_net_t: radius / 8 in the top byte (8..2040 units),
   then red, green and blue a byte each; fx_entities.c reads it back */
int
NetLight(int radius, float red, float green, float blue)
{
	int steps = radius / 8;

	steps = (steps < 1) ? 1 : ((steps > 255) ? 255 : steps);

	return (int)(((unsigned)steps << 24) |
				 ((unsigned)(Q_clamp(red, 0, 1) * 255) << 16) |
				 ((unsigned)(Q_clamp(green, 0, 1) * 255) << 8) |
				 (unsigned)(Q_clamp(blue, 0, 1) * 255));
}

/* each frame, after the entities ran */
void
G_UpdateNetFields(edict_t *ent)
{
	if ((ent->svflags & SVF_MONSTER) && !(ent->svflags & SVF_DEADMONSTER) && ent->max_health)
	{
		ent->net.health = NetFieldShort(ent->health);
		ent->net.max_health = NetFieldShort(ent->max_health);

		/* optech2: g_fx_test "<effect> <amount>" puts an effect shader on every live
		   monster; nothing else here sets fx, so it's off whenever the cvar is */
		ent->net.fx = 0;

		if (g_fx_test && g_fx_test->string[0])
		{
			int effect = 0, walls = 0;
			float amount = 1.0f;

			/* "<effect>,<amount>,<through walls>" (the console keeps one word: g_fx_test 4,0.5) */
			if (sscanf(g_fx_test->string, "%d%*[ ,]%f%*[ ,]%d", &effect, &amount, &walls) >= 1)
			{
				ent->net.fx = (effect & 255) | ((int)(Q_clamp(amount, 0.0f, 1.0f) * 255.0f) << 8) | (walls ? (1 << 16) : 0);
			}
		}
	}
	else
	{
		ent->net.health = 0;
		ent->net.max_health = 0;
		ent->net.fx = 0; /* optech2: corpses and others don't keep a test effect */
	}
}

/*
 * OPtech2 additions the game library offers the engine, by name; NULL for
 * names it doesn't know. Exported next to GetGameAPI and GetCGameAPI.
 */
Q2_DLL_EXPORTED void *
OPtech2_GetExtension(const char *name)
{
	if (name && !strcmp(name, OPTECH2_EXT_PMOVE))
	{
		return (void *)&pmove_extension;
	}

	if (name && !strcmp(name, OPTECH2_EXT_FX))
	{
		return (void *)&fx_extension;
	}

	if (name && !strcmp(name, OPTECH2_EXT_SERVER))
	{
		return (void *)&server_extension;
	}

	if (name && !strcmp(name, OPTECH2_EXT_NETFIELDS))
	{
		return (void *)&netfields_extension;
	}

	if (name && !strcmp(name, OPTECH2_EXT_EDIT))
	{
		return (void *)&edit_extension;
	}

	return NULL;
}
