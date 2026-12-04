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
 * Jump in into the game.so and support functions.
 *
 * =======================================================================
 */

#include "header/local.h"

game_locals_t game;
level_locals_t level;
game_import_t gi;
game_export_t globals;
spawn_temp_t st;

int sm_meat_index;
int snd_fry;
int meansOfDeath;

edict_t *g_edicts;

cvar_t *deathmatch;
cvar_t *coop;
cvar_t *coop_baseq2; /* treat spawnflags according to baseq2 rules */
cvar_t *coop_pickup_weapons;
cvar_t *coop_elevator_delay;
cvar_t *dmflags;
cvar_t *skill;
cvar_t *fraglimit;
cvar_t *timelimit;
cvar_t *capturelimit;
cvar_t *instantweap;
cvar_t *password;
cvar_t *spectator_password;
cvar_t *needpass;
cvar_t *maxclients;
cvar_t *maxspectators;
cvar_t *maxentities;
cvar_t *g_select_empty;
cvar_t *dedicated;
cvar_t *g_footsteps;
cvar_t *g_monsterfootsteps;
cvar_t *g_fix_triggered;
cvar_t *g_commanderbody_nogod;

cvar_t *filterban;

cvar_t *sv_maxvelocity;
cvar_t *sv_gravity;
cvar_t *sv_tickrate; /* optech2 */
cvar_t *g_damagelog; /* optech2 */
cvar_t *g_monster_nav; /* optech2 */
cvar_t *g_physics; /* optech2 */
cvar_t *g_physics_push; /* optech2 */
cvar_t *g_physics_items; /* optech2 */
cvar_t *g_skip_cameras; /* optech2 */
cvar_t *g_classic_balance; /* optech2 */
cvar_t *g_coop_squad_respawn; /* optech2 */
cvar_t *g_coop_enable_lives; /* optech2 */
cvar_t *g_coop_num_lives; /* optech2 */
cvar_t *g_monster_freeze; /* optech2 */
cvar_t *g_fx_test; /* optech2 */

cvar_t *sv_rollspeed;
cvar_t *sv_rollangle;
cvar_t *gun_x;
cvar_t *gun_y;
cvar_t *gun_z;

cvar_t *run_pitch;
cvar_t *run_roll;
cvar_t *bob_up;
cvar_t *bob_pitch;
cvar_t *bob_roll;

cvar_t *sv_cheats;

cvar_t *flood_msgs;
cvar_t *flood_persecond;
cvar_t *flood_waitdelay;

cvar_t *sv_maplist;
cvar_t *sv_stopspeed;

cvar_t *gib_on;
cvar_t *g_showlogic;
cvar_t *gamerules;
cvar_t *huntercam;
cvar_t *strong_mines;
cvar_t *randomrespawn;

cvar_t *g_disruptor;

cvar_t *aimfix;
cvar_t *g_machinegun_norecoil;
cvar_t *g_quick_weap;
cvar_t *g_swap_speed;
cvar_t *g_itemsbobeffect;
cvar_t *g_thirdperson;
cvar_t *g_start_items;
cvar_t *ai_model_scale;
cvar_t *g_game;

static void G_RunFrame(void);

/* =================================================================== */

static void
ShutdownGame(void)
{
	gi.dprintf("==== ShutdownGame ====\n");

	Script_Shutdown(); /* optech2 */

	gi.FreeTags(TAG_LEVEL);
	gi.FreeTags(TAG_GAME);
	SpawnFree();
}

/*
 * Returns a pointer to the structure
 * with all entry points and global
 * variables
 */
Q2_DLL_EXPORTED game_export_t *
GetGameAPI(const game_import_t *import)
{
	gi = *import;

	globals.apiversion = GAME_API_VERSION;
	globals.Init = InitGame;
	globals.Shutdown = ShutdownGame;
	globals.SpawnEntities = SpawnEntities;

	globals.WriteGame = WriteGame;
	globals.ReadGame = ReadGame;
	globals.WriteLevel = WriteLevel;
	globals.ReadLevel = ReadLevel;

	globals.ClientThink = ClientThink;
	globals.ClientConnect = ClientConnect;
	globals.ClientUserinfoChanged = ClientUserinfoChanged;
	globals.ClientDisconnect = ClientDisconnect;
	globals.ClientBegin = ClientBegin;
	globals.ClientCommand = ClientCommand;

	globals.RunFrame = G_RunFrame;

	globals.ServerCommand = ServerCommand;

	globals.edict_size = sizeof(edict_t);

	/* Initalize the PRNG */
	randk_seed();

	return &globals;
}

/*
 * this is only here so the functions
 * in shared source files can link
 */
void
Sys_Error(const char *error, ...)
{
	va_list argptr;
	char text[1024];

	va_start(argptr, error);
	vsnprintf(text, sizeof(text), error, argptr);
	va_end(argptr);

	gi.error("%s", text);
}

void
Com_Printf(const char *msg, ...)
{
	va_list argptr;
	char text[1024];

	va_start(argptr, msg);
	vsnprintf(text, sizeof(text), msg, argptr);
	va_end(argptr);

	gi.dprintf("%s", text);
}

/* ====================================================================== */

static void
ClientEndServerFrames(void)
{
	int i;

	/* calc the player views now that all
	   pushing and damage has been added */
	for (i = 0; i < maxclients->value; i++)
	{
		edict_t *ent;

		ent = g_edicts + 1 + i;

		if (!ent->inuse || !ent->client)
		{
			continue;
		}

		ClientEndServerFrame(ent);
	}
}

/*
 * Returns the created target changelevel
 */
static const edict_t *
CreateTargetChangeLevel(char *map)
{
	edict_t *ent;

	if (!map)
	{
		return NULL;
	}

	ent = G_Spawn();
	ent->classname = "target_changelevel";
	Com_sprintf(level.nextmap, sizeof(level.nextmap), "%s", map);
	ent->map = level.nextmap;
	return ent;
}

/*
 * The timelimit or fraglimit has been exceeded
 */
void
EndDMLevel(void)
{
	char *s, *t, *f;
	char *strtok_state; // optech2: for Q_strtok_r
	static const char *seps = " ,\n\r";

	/* stay on same level flag */
	if ((int)dmflags->value & DF_SAME_LEVEL)
	{
		BeginIntermission(CreateTargetChangeLevel(level.mapname));
		return;
	}

	if (*level.forcemap)
	{
		BeginIntermission(CreateTargetChangeLevel(level.forcemap));
		return;
	}

	/* see if it's in the map list */
	if (*sv_maplist->string)
	{
		s = strdup(sv_maplist->string);
		f = NULL;
		t = Q_strtok_r(s, seps, &strtok_state);

		while (t != NULL)
		{
			if (Q_stricmp(t, level.mapname) == 0)
			{
				/* it's in the list, go to the next one */
				t = Q_strtok_r(NULL, seps, &strtok_state);

				if (t == NULL) /* end of list, go to first one */
				{
					if (f == NULL) /* there isn't a first one, same level */
					{
						BeginIntermission(CreateTargetChangeLevel(level.mapname));
					}
					else
					{
						BeginIntermission(CreateTargetChangeLevel(f));
					}
				}
				else
				{
					BeginIntermission(CreateTargetChangeLevel(t));
				}

				free(s);
				return;
			}

			if (!f)
			{
				f = t;
			}

			t = Q_strtok_r(NULL, seps, &strtok_state);
		}

		free(s);
	}

	if (level.nextmap[0]) /* go to a specific map */
	{
		BeginIntermission(CreateTargetChangeLevel(level.nextmap));
	}
	else /* search for a changelevel */
	{
		const edict_t *ent;

		ent = G_Find(NULL, FOFS(classname), "target_changelevel");

		if (!ent)
		{
			/* the map designer didn't include a changelevel,
			   so create a fake ent that goes back to the same
			   level */
			BeginIntermission(CreateTargetChangeLevel(level.mapname));
			return;
		}

		BeginIntermission(ent);
	}
}

static void
CheckNeedPass(void)
{
	/* if password or spectator_password has
	   changed, update needpass as needed */
	if (password->modified || spectator_password->modified)
	{
		int need;

		password->modified = spectator_password->modified = false;

		need = 0;

		if (*password->string && Q_stricmp(password->string, "none"))
		{
			need |= 1;
		}

		if (*spectator_password->string &&
			Q_stricmp(spectator_password->string, "none"))
		{
			need |= 2;
		}

		gi.cvar_set("needpass", va("%d", need));
	}
}

static void
CheckDMRules(void)
{
	if (level.intermissiontime)
	{
		return;
	}

	if (!deathmatch->value)
	{
		return;
	}

	if (gamerules && gamerules->value && DMGame.CheckDMRules)
	{
		if (DMGame.CheckDMRules())
		{
			return;
		}
	}

	if (ctf->value && CTFCheckRules())
	{
		EndDMLevel();
		return;
	}

	if (CTFInMatch())
	{
		return; /* no checking in match mode */
	}

	if (timelimit->value)
	{
		if (level.time >= timelimit->value * 60)
		{
			gi.bprintf(PRINT_HIGH, "Timelimit hit.\n");
			EndDMLevel();
			return;
		}
	}

	if (fraglimit->value)
	{
		int i;

		for (i = 0; i < maxclients->value; i++)
		{
			const gclient_t *cl;

			cl = game.clients + i;

			if (!g_edicts[i + 1].inuse)
			{
				continue;
			}

			if (cl->resp.score >= fraglimit->value)
			{
				gi.bprintf(PRINT_HIGH, "Fraglimit hit.\n");
				EndDMLevel();
				return;
			}
		}
	}
}

static void
ExitLevel(void)
{
	int i;
	edict_t *ent;
	char command[256];

	level.exitintermission = 0;
	level.intermissiontime = 0;

	if (CTFNextMap())
	{
		return;
	}

	// JABot[start] (Disconnect all bots before changing map)
	BOT_RemoveBot("all");
	//[end]

	/* optech2: no next map (an intermission left early): stay instead of
	   asking the server for "maps/(null).bsp" */
	if (!level.changemap)
	{
		gi.dprintf("ExitLevel: no next map set, staying on this level\n");
		return;
	}

	/* optech2: a new unit starts its end of unit screen afresh */
	if (level.intermission_eou)
	{
		memset(game.level_entries, 0, sizeof(game.level_entries));

		/* and coop players get all their lives back, as the re-release */
		if (coop->value && g_coop_enable_lives->value)
		{
			for (i = 0; i < game.maxclients; i++)
			{
				game.clients[i].pers.lives = (int)g_coop_num_lives->value + 1;
				game.clients[i].resp.coop_respawn.lives = game.clients[i].pers.lives;
			}
		}
	}

	Com_sprintf(command, sizeof(command), "gamemap \"%s\"\n", level.changemap);
	gi.AddCommandString(command);
	level.changemap = NULL;
	level.exitintermission = 0;
	level.intermissiontime = 0;
	ClientEndServerFrames();

	/* clear some things before going to next level */
	for (i = 0; i < maxclients->value; i++)
	{
		ent = g_edicts + 1 + i;

		if (!ent->inuse)
		{
			continue;
		}

		if (ent->health > ent->max_health)
		{
			ent->health = ent->max_health;
		}
	}

	debristhisframe = 0;
	gibsthisframe = 0;
}

/*
 * Advances the world by 0.1 seconds
 */
static void
G_RunFrame(void)
{
	int i;
	edict_t *ent;

	/* optech2: advance by one server frame (1 / sv_tickrate). The tick is
	   recomputed from level.time, so a save made at another rate still loads.
	   level.framenum stays a 10 Hz counter; level.thinkframe marks the
	   frames where it advanced, for code that must keep its 10 Hz pace. */
	{
		int tick;
		int thinkFrameNumber;

		/* same clamp as the server; 10 Hz when its extension didn't
		   connect (the server then runs us at 10 Hz) */
		level.tickrate = gi_optech2 ? Q_clamp((int)sv_tickrate->value, 10, 120) : 10;
		level.ticktime = 1.0f / level.tickrate;
		tick = (int)(level.time * level.tickrate + 0.5f) + 1;
		level.time = (float)((double)tick / level.tickrate);
		thinkFrameNumber = (int)(level.time * 10 + 0.001f);
		level.thinkframe = (thinkFrameNumber != level.framenum);
		level.framenum = thinkFrameNumber;
	}

	gibsthisframe = 0;
	debristhisframe = 0;

	/* choose a client for monsters to target this frame */
	AI_SetSightClient();

	/* optech2: coop, everyone dead: the level starts over */
	if ((level.coop_level_restart_time > 0) && (level.time > level.coop_level_restart_time))
	{
		level.coop_level_restart_time = 0;
		gi.AddCommandString("restart_level\n");
	}

	/* optech2: why each dead coop player waits */
	if (coop->value && (g_coop_enable_lives->value || g_coop_squad_respawn->value))
	{
		qboolean any_out_of_lives = false;

		for (i = 1; i <= game.maxclients; i++)
		{
			const edict_t *player = &g_edicts[i];

			if (player->inuse && player->client && (player->health <= 0) && (player->client->pers.lives <= 0) &&
				g_coop_enable_lives->value)
			{
				any_out_of_lives = true;
			}
		}

		for (i = 1; i <= game.maxclients; i++)
		{
			gclient_t *client = g_edicts[i].client;

			if (!g_edicts[i].inuse || !client)
			{
				continue;
			}

			if (client->respawn_time >= level.time)
			{
				client->coop_respawn_state = COOP_RESPAWN_WAITING;
			}
			else if (g_coop_enable_lives->value && (g_edicts[i].health <= 0) && (client->pers.lives <= 0))
			{
				client->coop_respawn_state = COOP_RESPAWN_NO_LIVES;
			}
			else if (any_out_of_lives)
			{
				client->coop_respawn_state = COOP_RESPAWN_NO_LIVES;
			}
			else if ((g_edicts[i].health > 0) && !client->resp.spectator)
			{
				client->coop_respawn_state = COOP_RESPAWN_NONE;
			}
		}
	}

	/* optech2: time spent in this level, for the end of unit screen */
	if (level.level_entry && !level.intermissiontime && g_edicts[1].inuse && g_edicts[1].client &&
		g_edicts[1].client->pers.connected)
	{
		game.level_entries[level.level_entry - 1].time += 1.0f / level.tickrate;
	}

	/* exit intermissions */
	if (level.exitintermission)
	{
		/* optech2: re-release target_changelevel flag 32 (Quake II 64):
		   fade to black over 1.3 s, then change the level */
		if (level.intermission_fade)
		{
			if (!level.intermission_fade_time)
			{
				level.intermission_fade_time = level.time + 1.3f;
			}

			if (level.time < level.intermission_fade_time)
			{
				float alpha = 1.0f - (level.intermission_fade_time - level.time - 0.3f);

				alpha = (alpha < 0) ? 0 : ((alpha > 1) ? 1 : alpha);

				for (i = 0; i < maxclients->value; i++)
				{
					gclient_t *client = &game.clients[i];

					client->ps.blend[0] = client->ps.blend[1] = client->ps.blend[2] = 0;
					client->ps.blend[3] = alpha;
				}

				return;
			}

			level.intermission_fade = 0;
		}

		ExitLevel();
		return;
	}

	/* treat each object in turn
	   even the world gets a chance
	   to think */
	ent = &g_edicts[0];

	for (i = 0; i < globals.num_edicts; i++, ent++)
	{
		if (!ent->inuse)
		{
			continue;
		}

		level.current_entity = ent;

		/* optech2: a beam's old_origin is its far end, set by hand (as the
		   re-release does): copying origin over it squashed a moving beam to
		   nothing */
		if (!(ent->s.renderfx & RF_BEAM))
		{
			VectorCopy(ent->s.origin, ent->s.old_origin);
		}

		/* if the ground entity moved, make sure we are still on it */
		if ((ent->groundentity) &&
			(ent->groundentity->linkcount != ent->groundentity_linkcount))
		{
			ent->groundentity = NULL;

			if (!(ent->flags & (FL_SWIM | FL_FLY)) &&
				(ent->svflags & SVF_MONSTER))
			{
				M_CheckGround(ent);
			}
		}

		if ((i > 0) && (i <= maxclients->value))
		{
			/* optech2: runs every server frame; weapons inside keep their 0.1 s pace */
			ClientBeginServerFrame(ent);

			// JABot[start]
			if (!ent->ai)
				//[end]
				continue;
		}

		G_RunEntity(ent);
	}

	/* optech2: what clients see of each entity beyond its stock state */
	ent = &g_edicts[0];

	for (i = 0; i < globals.num_edicts; i++, ent++)
	{
		if (ent->inuse)
		{
			G_UpdateNetFields(ent);
		}
	}

	Script_RunFrame(); /* optech2: game.after functions that are due */

	/* see if it is time to end a deathmatch */
	CheckDMRules();

	/* see if needpass needs updated */
	CheckNeedPass();

	/* build the playerstate_t structures for all players */
	ClientEndServerFrames();

	// JABot[start]
	AITools_Frame(); // give think time to AI debug tools
	//[end]
}
