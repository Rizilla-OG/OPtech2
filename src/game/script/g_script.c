/*
 * Copyright (C) 2026 OpenTech2 contributors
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
 * =======================================================================
 *
 * optech2: gameplay scripts in sandboxed Lua 5.4.
 *
 * Each folder in the search path stack runs its own script,
 * scripts/<folder>.lua: baseq2 first, then the fs_mods folders in order,
 * then the game folder. So two mods' scripts load side by side, and a
 * script runs in the same order its folder's files override.
 *
 * Scripts get string, table, math, utf8 and coroutine, and the base
 * library without file access (no dofile, loadfile, require, or binary
 * chunks). No io, os, package or debug. Each call is cut off after
 * SCRIPT_MAX_INSTRUCTIONS, and all scripts share SCRIPT_MAX_MEMORY. An
 * error in a handler is printed and the game carries on.
 *
 * The API, in the global table "game":
 *   game.on(event, function)    run function on event (see below)
 *   game.time()                 level time in seconds
 *   game.map()                  map name
 *   game.cvar(name)             a cvar's value, as a string ("" if unset)
 *   game.bprint(text)           print to everyone
 *   game.cprint(player, text)   print to one player
 *   game.centerprint(player, text)
 *   game.name(player)           player name
 *   game.health(player)         health
 *   game.set_health(player, n)
 *   game.give(player, item, n)  add n (default 1) of an item by its
 *                               pickup name, e.g. "Shells"
 *   game.count(player, item)    how many of an item the player has
 *   game.weapon(player)         pickup name of the weapon in hand ("" if none)
 *   game.use(player, item)      use an item the player has, like the "use"
 *                               command: a weapon is switched to; true if
 *                               it was used
 *   game.position(player)       x, y, z of the player's feet
 *   game.yaw(player)            which way the player looks, in degrees
 *                               (0 = +x, 90 = +y)
 *   game.state(name)            a table kept across levels and in save
 *                               games (numbers, strings, booleans and
 *                               tables of them); one per name
 *   game.spawn(classname, x, y, z)
 *                               spawn an item or monster there; true if it
 *                               spawned
 *   game.after(seconds, function)
 *                               run function once, that much level time
 *                               later (forgotten at a level change)
 *   game.monsters()             entity numbers of every living monster
 *   game.entity(number)         a table about an entity (classname, health,
 *                               max_health, x, y, z, yaw, frame, player,
 *                               monster, alive, enemy), nil if not in use
 *   game.damage(number, n)      hurt a player or monster, as lava does
 *   game.remove(number)         take a monster or item out of the level
 *   game.command(name, function)
 *                               a console command for players: function
 *                               gets the player and the rest of the line
 * Players are numbers, 1 to maxclients; every entity has a number too (the
 * players' are theirs).
 *
 * Events:
 *   level_start(map)            after the level's entities spawned
 *   player_spawn(player)        a player (re)spawned
 *   item_pickup(player, item)   before a pickup (item is its pickup name,
 *                               e.g. "Health"); return false to refuse it.
 *                               Asked on every touch, also for items
 *                               the player can't take (full ammo):
 *                               don't count pickups here.
 *   item_taken(player, item)    after the player took an item
 *   player_damage(player, damage, attacker)
 *                               before a player takes damage; attacker is
 *                               "player" or a classname. Return a number
 *                               to change the damage (0 for none)
 *   monster_damage(monster, damage, player, number)
 *                               before a monster takes damage; monster is
 *                               its classname, player the attacker's
 *                               number (0 if not a player). Return a
 *                               number to change the damage
 *   player_death(player, attacker)
 *   monster_death(monster, player, x, y, z, number)
 *                               where it died
 *   monster_spawn(monster, number)
 *                               a monster spawned during the level
 * The monster events end with its entity number.
 *
 * print() goes to the server console.
 */

#include <ctype.h>
#include <stdarg.h>
#include "../header/local.h"
#include "../lua/lua.h"
#include "../lua/lauxlib.h"
#include "../lua/lualib.h"

#define SCRIPT_MAX_MEMORY (64 * 1024 * 1024)
#define SCRIPT_MAX_INSTRUCTIONS 10000000
#define SCRIPT_HOOK_STEP 10000
#define SCRIPT_MAX_FOLDERS 20

static const char *script_events[] = {"level_start", "player_spawn", "item_pickup", "item_taken",
	"player_damage", "monster_damage", "player_death", "monster_death", "monster_spawn",
	"zone_enter", "zone_leave" /* optech2: trigger_lua */};

#define SCRIPT_MAX_TIMERS 1024 /* optech2: game.after calls waiting at once */
#define SCRIPT_MAX_COMMANDS 64 /* optech2: game.command names */
#define SCRIPT_EVENT_COUNT (int)(sizeof(script_events) / sizeof(script_events[0]))

static lua_State *script_state;
static size_t script_memory_used;
static int script_instructions_left;
/* optech2: from a new level's start until its scripts run, events are not
   sent (the old level's scripts are still loaded) */
static qboolean script_level_loading;

/* ---- sandbox ---- */

static void *
Script_Alloc(void *ud, void *ptr, size_t old_size, size_t new_size)
{
	(void)ud;

	if (!ptr)
	{
		old_size = 0; /* old_size is the object type when ptr is NULL */
	}

	if (new_size == 0)
	{
		free(ptr);
		script_memory_used -= old_size;
		return NULL;
	}

	if (new_size > old_size && script_memory_used + (new_size - old_size) > SCRIPT_MAX_MEMORY)
	{
		return NULL; /* Lua raises "not enough memory" */
	}

	/* optech2: realloc into a new pointer: on failure Lua keeps the old block */
	{
		void *grown = realloc(ptr, new_size);

		if (!grown)
		{
			return NULL;
		}

		ptr = grown;
	}

	script_memory_used += new_size;
	script_memory_used -= old_size;

	return ptr;
}

static void
Script_CountHook(lua_State *L, lua_Debug *ar)
{
	(void)ar;
	script_instructions_left -= SCRIPT_HOOK_STEP;

	if (script_instructions_left <= 0)
	{
		luaL_error(L, "script ran too long (endless loop?)");
	}
}

/* print(...) to the server console */
static int
Script_Print(lua_State *L)
{
	char line[1024];
	size_t used = 0;
	int count = lua_gettop(L), i;

	line[0] = '\0';

	for (i = 1; i <= count; i++)
	{
		const char *text = luaL_tolstring(L, i, NULL);

		Com_sprintf(line + used, sizeof(line) - used, "%s%s", i > 1 ? " " : "", text);
		used = strlen(line);
		lua_pop(L, 1);

		if (used >= sizeof(line) - 1)
		{
			break;
		}
	}

	gi.dprintf("%s\n", line);
	return 0;
}

/* load(text [, name]): text chunks only, run in the script environment */
static int
Script_Load(lua_State *L)
{
	size_t length;
	const char *text = luaL_checklstring(L, 1, &length);
	const char *name = luaL_optstring(L, 2, "=(load)");

	if (luaL_loadbufferx(L, text, length, name, "t") != LUA_OK)
	{
		luaL_pushfail(L);
		lua_insert(L, -2);
		return 2; /* nil, message */
	}

	return 1;
}

static void
Script_OpenLibraries(lua_State *L)
{
	static const luaL_Reg libraries[] = {
		{LUA_GNAME, luaopen_base},
		{LUA_COLIBNAME, luaopen_coroutine},
		{LUA_TABLIBNAME, luaopen_table},
		{LUA_STRLIBNAME, luaopen_string},
		{LUA_MATHLIBNAME, luaopen_math},
		{LUA_UTF8LIBNAME, luaopen_utf8},
		{NULL, NULL}};
	static const char *removed[] = {"dofile", "loadfile", "require", NULL};
	const luaL_Reg *library;
	int i;

	for (library = libraries; library->func; library++)
	{
		luaL_requiref(L, library->name, library->func, 1);
		lua_pop(L, 1);
	}

	for (i = 0; removed[i]; i++)
	{
		lua_pushnil(L);
		lua_setglobal(L, removed[i]);
	}

	lua_pushcfunction(L, Script_Print);
	lua_setglobal(L, "print");
	lua_pushcfunction(L, Script_Load);
	lua_setglobal(L, "load");
}

/* ---- the game API ---- */

static edict_t *
Script_CheckPlayer(lua_State *L, int arg)
{
	lua_Integer number = luaL_checkinteger(L, arg);
	edict_t *player;

	if (number < 1 || number > game.maxclients)
	{
		luaL_argerror(L, arg, "no such player");
	}

	player = g_edicts + number;

	if (!player->inuse || !player->client)
	{
		luaL_argerror(L, arg, "player not in the game");
	}

	return player;
}

static int
Script_On(lua_State *L)
{
	const char *event = luaL_checkstring(L, 1);
	int i;

	luaL_checktype(L, 2, LUA_TFUNCTION);

	for (i = 0; i < SCRIPT_EVENT_COUNT; i++)
	{
		if (!strcmp(event, script_events[i]))
		{
			break;
		}
	}

	if (i == SCRIPT_EVENT_COUNT)
	{
		return luaL_argerror(L, 1, "unknown event");
	}

	/* registry[event] is a list of handlers, run in the order added */
	lua_getfield(L, LUA_REGISTRYINDEX, event);
	lua_pushvalue(L, 2);
	lua_rawseti(L, -2, luaL_len(L, -2) + 1);
	return 0;
}

static int
Script_Time(lua_State *L)
{
	lua_pushnumber(L, level.time);
	return 1;
}

static int
Script_Map(lua_State *L)
{
	lua_pushstring(L, level.mapname);
	return 1;
}

static int
Script_Cvar(lua_State *L)
{
	const cvar_t *var = gi.cvar(luaL_checkstring(L, 1), NULL, 0);

	lua_pushstring(L, var ? var->string : "");
	return 1;
}

static int
Script_BPrint(lua_State *L)
{
	gi.bprintf(PRINT_HIGH, "%s\n", luaL_checkstring(L, 1));
	return 0;
}

static int
Script_CPrint(lua_State *L)
{
	edict_t *player = Script_CheckPlayer(L, 1);

	gi.cprintf(player, PRINT_HIGH, "%s\n", luaL_checkstring(L, 2));
	return 0;
}

static int
Script_CenterPrint(lua_State *L)
{
	edict_t *player = Script_CheckPlayer(L, 1);

	gi.centerprintf(player, "%s", luaL_checkstring(L, 2));
	return 0;
}

static int
Script_Name(lua_State *L)
{
	lua_pushstring(L, Script_CheckPlayer(L, 1)->client->pers.netname);
	return 1;
}

static int
Script_Health(lua_State *L)
{
	lua_pushinteger(L, Script_CheckPlayer(L, 1)->health);
	return 1;
}

static int
Script_SetHealth(lua_State *L)
{
	edict_t *player = Script_CheckPlayer(L, 1);
	lua_Integer health = luaL_checkinteger(L, 2);

	if (player->health > 0) /* the living only: no raising the dead */
	{
		player->health = (int)Q_clamp(health, 1, 10000);
	}

	return 0;
}

/* optech2: game.achievement(player, id): the player earns it (their
   client keeps it and shows a popup) */
static int
Script_Achievement(lua_State *L)
{
	edict_t *player = Script_CheckPlayer(L, 1);
	const char *id = luaL_checkstring(L, 2);

	G_GiveAchievement(player, id);
	return 0;
}

static int
Script_Give(lua_State *L)
{
	edict_t *player = Script_CheckPlayer(L, 1);
	const gitem_t *item = FindItem(luaL_checkstring(L, 2));
	lua_Integer count = luaL_optinteger(L, 3, 1);
	int index;

	if (!item)
	{
		return luaL_argerror(L, 2, "no such item");
	}

	index = ITEM_INDEX(item);
	player->client->pers.inventory[index] = (int)Q_clamp(player->client->pers.inventory[index] + count, 0, 999);
	return 0;
}

static int
Script_Count(lua_State *L)
{
	edict_t *player = Script_CheckPlayer(L, 1);
	const gitem_t *item = FindItem(luaL_checkstring(L, 2));

	if (!item)
	{
		return luaL_argerror(L, 2, "no such item");
	}

	lua_pushinteger(L, player->client->pers.inventory[ITEM_INDEX(item)]);
	return 1;
}

static int
Script_Weapon(lua_State *L)
{
	const gitem_t *weapon = Script_CheckPlayer(L, 1)->client->pers.weapon;

	lua_pushstring(L, (weapon && weapon->pickup_name) ? weapon->pickup_name : "");
	return 1;
}

static int
Script_Use(lua_State *L)
{
	edict_t *player = Script_CheckPlayer(L, 1);
	const gitem_t *item = FindItem(luaL_checkstring(L, 2));

	if (!item)
	{
		return luaL_argerror(L, 2, "no such item");
	}

	if (!item->use || !player->client->pers.inventory[ITEM_INDEX(item)] || player->health < 1)
	{
		lua_pushboolean(L, false);
		return 1;
	}

	item->use(player, item);
	lua_pushboolean(L, true);
	return 1;
}

/* game.state(name): registry.state[name], created empty */
static int
Script_State(lua_State *L)
{
	const char *name = luaL_checkstring(L, 1);

	lua_getfield(L, LUA_REGISTRYINDEX, "state");

	if (lua_getfield(L, -1, name) != LUA_TTABLE)
	{
		lua_pop(L, 1);
		lua_newtable(L);
		lua_pushvalue(L, -1);
		lua_setfield(L, -3, name);
	}

	return 1;
}

static int
Script_Position(lua_State *L)
{
	const edict_t *player = Script_CheckPlayer(L, 1);

	lua_pushnumber(L, player->s.origin[0]);
	lua_pushnumber(L, player->s.origin[1]);
	lua_pushnumber(L, player->s.origin[2] + player->mins[2]);
	return 3;
}

static int
Script_Yaw(lua_State *L)
{
	lua_pushnumber(L, Script_CheckPlayer(L, 1)->client->v_angle[YAW]);
	return 1;
}

static int
Script_Spawn(lua_State *L)
{
	const char *classname = luaL_checkstring(L, 1);
	edict_t *ent;

	if (strlen(classname) >= MAX_QPATH)
	{
		return luaL_argerror(L, 1, "too long");
	}

	ent = G_Spawn();
	ent->classname = G_CopyString(classname, TAG_LEVEL);
	ent->s.origin[0] = (float)luaL_checknumber(L, 2);
	ent->s.origin[1] = (float)luaL_checknumber(L, 3);
	ent->s.origin[2] = (float)luaL_checknumber(L, 4);

	/* optech2: map keys, as a table of key = value ({model = "...", mass = 50}) */
	memset(&st, 0, sizeof(st));

	if (lua_istable(L, 5))
	{
		lua_pushnil(L);

		while (lua_next(L, 5))
		{
			if ((lua_type(L, -2) == LUA_TSTRING) && (lua_type(L, -1) == LUA_TSTRING || lua_type(L, -1) == LUA_TNUMBER))
			{
				const char *key = lua_tostring(L, -2);

				if (strcmp(key, "classname") && strcmp(key, "origin"))
				{
					lua_pushvalue(L, -1); /* tostring on a copy: lua_next needs the key unchanged */
					G_SetSpawnKey(ent, key, lua_tostring(L, -1));
					lua_pop(L, 1);
				}
			}

			lua_pop(L, 1);
		}
	}

	ed_spawn_failed = NULL;
	ED_CallSpawn(ent);
	memset(&st, 0, sizeof(st)); /* optech2: its keys don't carry over to later spawns */

	/* optech2: an unknown classname leaves an edict nobody uses: free it
	   (only this one: a helper it spawned may have failed instead) */
	if (ent->inuse && (ed_spawn_failed == ent))
	{
		G_FreeEdict(ent);
	}

	if (ent->inuse)
	{
		gi.linkentity(ent);
	}

	lua_pushboolean(L, ent->inuse);
	return 1;
}

/* optech2: an entity a script may look at: any in use but the world */
static edict_t *
Script_CheckEntity(lua_State *L, int arg)
{
	lua_Integer number = luaL_checkinteger(L, arg);
	edict_t *ent;

	if (number < 1 || number >= globals.num_edicts)
	{
		luaL_argerror(L, arg, "no such entity");
	}

	ent = g_edicts + number;

	if (!ent->inuse)
	{
		luaL_argerror(L, arg, "entity not in use");
	}

	return ent;
}

/* a living monster */
static qboolean
Script_IsLiveMonster(const edict_t *ent)
{
	return ent->inuse && (ent->svflags & SVF_MONSTER) && !(ent->svflags & SVF_DEADMONSTER) && (ent->health > 0);
}

/* game.after(seconds, function): runs it once, that much level time later */
static int
Script_After(lua_State *L)
{
	lua_Number delay = luaL_checknumber(L, 1);
	lua_Integer count;

	luaL_checktype(L, 2, LUA_TFUNCTION);

	if (delay < 0)
	{
		delay = 0;
	}

	lua_getfield(L, LUA_REGISTRYINDEX, "timers");
	count = luaL_len(L, -1);

	if (count >= SCRIPT_MAX_TIMERS)
	{
		return luaL_error(L, "more than %d game.after calls waiting", SCRIPT_MAX_TIMERS);
	}

	/* timers[n] = {when, function} */
	lua_createtable(L, 2, 0);
	lua_pushnumber(L, level.time + delay);
	lua_rawseti(L, -2, 1);
	lua_pushvalue(L, 2);
	lua_rawseti(L, -2, 2);
	lua_rawseti(L, -2, count + 1);
	return 0;
}

/* game.monsters(): the entity numbers of every living monster */
static int
Script_Monsters(lua_State *L)
{
	int i, count = 0;

	lua_newtable(L);

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		if (Script_IsLiveMonster(&g_edicts[i]))
		{
			lua_pushinteger(L, i);
			lua_rawseti(L, -2, ++count);
		}
	}

	return 1;
}

/* game.entity(number): a table describing it, or nil if it isn't in use */
static int
Script_Entity(lua_State *L)
{
	lua_Integer number = luaL_checkinteger(L, 1);
	const edict_t *ent;

	if (number < 1 || number >= globals.num_edicts || !g_edicts[number].inuse)
	{
		lua_pushnil(L);
		return 1;
	}

	ent = &g_edicts[number];
	lua_newtable(L);
	lua_pushstring(L, ent->classname ? ent->classname : "");
	lua_setfield(L, -2, "classname");
	lua_pushinteger(L, ent->health);
	lua_setfield(L, -2, "health");
	lua_pushinteger(L, ent->max_health);
	lua_setfield(L, -2, "max_health");
	lua_pushnumber(L, ent->s.origin[0]);
	lua_setfield(L, -2, "x");
	lua_pushnumber(L, ent->s.origin[1]);
	lua_setfield(L, -2, "y");
	lua_pushnumber(L, ent->s.origin[2] + ent->mins[2]); /* feet, as game.position */
	lua_setfield(L, -2, "z");
	lua_pushnumber(L, ent->s.angles[YAW]);
	lua_setfield(L, -2, "yaw");
	lua_pushinteger(L, ent->s.frame);
	lua_setfield(L, -2, "frame");
	lua_pushboolean(L, ent->client != NULL);
	lua_setfield(L, -2, "player");
	lua_pushboolean(L, (ent->svflags & SVF_MONSTER) != 0);
	lua_setfield(L, -2, "monster");

	/* optech2: a monster's power armor ("none", "screen" or "shield") and its cells */
	if (ent->svflags & SVF_MONSTER)
	{
		lua_pushstring(L, (ent->monsterinfo.power_armor_type == POWER_ARMOR_SCREEN) ? "screen" : (ent->monsterinfo.power_armor_type == POWER_ARMOR_SHIELD) ? "shield"
																																						   : "none");
		lua_setfield(L, -2, "power_armor");
		lua_pushinteger(L, ent->monsterinfo.power_armor_power);
		lua_setfield(L, -2, "power_armor_power");
	}
	lua_pushboolean(L, ent->client ? (ent->health > 0) : Script_IsLiveMonster(ent));
	lua_setfield(L, -2, "alive");
	lua_pushinteger(L, (ent->enemy && ent->enemy->inuse) ? (lua_Integer)(ent->enemy - g_edicts) : 0);
	lua_setfield(L, -2, "enemy");
	lua_pushboolean(L, ent->movetype == MOVETYPE_PHYSICS);
	lua_setfield(L, -2, "physics");
	lua_pushnumber(L, VectorLength(ent->velocity));
	lua_setfield(L, -2, "speed");
	return 1;
}

/* game.damage(number, amount): hurts a player or monster, as the world does
   (lava, falling); the usual armor, god mode and damage events apply */
static int
Script_DamageEntity(lua_State *L)
{
	edict_t *ent = Script_CheckEntity(L, 1);
	lua_Integer amount = luaL_checkinteger(L, 2);

	if (!ent->takedamage)
	{
		return luaL_argerror(L, 1, "can't be damaged");
	}

	if (amount < 1 || amount > 100000)
	{
		return luaL_argerror(L, 2, "needs 1 to 100000");
	}

	T_Damage(ent, world, world, vec3_origin, ent->s.origin, vec3_origin, (int)amount, 0, DAMAGE_NO_KNOCKBACK,
		MOD_TRIGGER_HURT);
	return 0;
}

/* game.remove(number): takes a monster or item out of the level */
static int
Script_Remove(lua_State *L)
{
	edict_t *ent = Script_CheckEntity(L, 1);

	if (ent->client || !(ent->svflags & SVF_MONSTER || ent->item))
	{
		return luaL_argerror(L, 1, "only monsters and items can be removed");
	}

	G_FreeEdict(ent);
	return 0;
}

/* game.find(classname): the entity numbers of every entity of that class */
static int
Script_Find(lua_State *L)
{
	const char *classname = luaL_checkstring(L, 1);
	int i, count = 0;

	lua_newtable(L);

	for (i = 1; i < globals.num_edicts; i++)
	{
		const edict_t *ent = &g_edicts[i];

		if (ent->inuse && ent->classname && !Q_stricmp(ent->classname, classname))
		{
			lua_pushinteger(L, i);
			lua_rawseti(L, -2, ++count);
		}
	}

	return 1;
}

/* game.set_layer(number, frame, weight): a skeletal model's second
   animation (frame of its model, weight 0 to 1; 0 turns it off). Which
   joints it moves comes from the model's .anim file. */
static int
Script_SetLayer(lua_State *L)
{
	edict_t *ent = Script_CheckEntity(L, 1);
	lua_Integer frame = luaL_checkinteger(L, 2);
	lua_Number weight = luaL_optnumber(L, 3, 1.0);

	if (frame < 0 || frame > 32767)
	{
		return luaL_argerror(L, 2, "needs 0 to 32767");
	}

	ent->net.layer_frame = (short)frame;
	ent->net.layer_weight = (byte)Q_clamp(weight * 100.0 + 0.5, 0.0, 100.0);
	return 0;
}

/* game.set_frame(number, frame): an entity's animation frame */
static int
Script_SetFrame(lua_State *L)
{
	edict_t *ent = Script_CheckEntity(L, 1);
	lua_Integer frame = luaL_checkinteger(L, 2);

	if (frame < 0 || frame > 32767)
	{
		return luaL_argerror(L, 2, "needs 0 to 32767");
	}

	ent->s.frame = (int)frame;
	return 0;
}

/* game.command(name, function): a console command for players; the
   function gets the player and the rest of the line */
static int
Script_AddCommand(lua_State *L)
{
	const char *name = luaL_checkstring(L, 1);
	char lowered[32];
	const char *letter;
	int count = 0;

	luaL_checktype(L, 2, LUA_TFUNCTION);

	if (!name[0] || strlen(name) >= 32)
	{
		return luaL_argerror(L, 1, "needs 1 to 31 letters");
	}

	for (letter = name; *letter; letter++)
	{
		if (!isalnum((unsigned char)*letter) && (*letter != '_'))
		{
			return luaL_argerror(L, 1, "only letters, digits and _");
		}
	}

	Q_strlcpy(lowered, name, sizeof(lowered));
	Q_strlwr(lowered);
	lua_getfield(L, LUA_REGISTRYINDEX, "commands");
	lua_pushnil(L);

	while (lua_next(L, -2))
	{
		count++;
		lua_pop(L, 1);
	}

	lua_getfield(L, -1, lowered);

	if (lua_isnil(L, -1) && (count >= SCRIPT_MAX_COMMANDS))
	{
		return luaL_error(L, "more than %d script commands", SCRIPT_MAX_COMMANDS);
	}

	lua_pop(L, 1);

	/* registry.commands[lower case name] = function */
	lua_pushstring(L, lowered);
	lua_pushvalue(L, 2);
	lua_settable(L, -3);
	return 0;
}

static void
Script_OpenGameAPI(lua_State *L)
{
	static const luaL_Reg functions[] = {
		{"on", Script_On},
		{"time", Script_Time},
		{"map", Script_Map},
		{"cvar", Script_Cvar},
		{"bprint", Script_BPrint},
		{"cprint", Script_CPrint},
		{"centerprint", Script_CenterPrint},
		{"name", Script_Name},
		{"health", Script_Health},
		{"set_health", Script_SetHealth},
		{"give", Script_Give},
		{"achievement", Script_Achievement},
		{"count", Script_Count},
		{"weapon", Script_Weapon},
		{"use", Script_Use},
		{"spawn", Script_Spawn},
		{"position", Script_Position},
		{"state", Script_State},
		{"yaw", Script_Yaw},
		{"after", Script_After},
		{"monsters", Script_Monsters},
		{"entity", Script_Entity},
		{"damage", Script_DamageEntity},
		{"remove", Script_Remove},
		{"command", Script_AddCommand},
		{"find", Script_Find},
		{"set_layer", Script_SetLayer},
		{"set_frame", Script_SetFrame},
		{NULL, NULL}};
	int i;

	luaL_newlib(L, functions);
	lua_setglobal(L, "game");

	for (i = 0; i < SCRIPT_EVENT_COUNT; i++)
	{
		lua_newtable(L);
		lua_setfield(L, LUA_REGISTRYINDEX, script_events[i]);
	}

	lua_newtable(L);
	lua_setfield(L, LUA_REGISTRYINDEX, "timers");
	lua_newtable(L);
	lua_setfield(L, LUA_REGISTRYINDEX, "commands");
}

/* ---- running scripts ---- */

/* calls the function under its arguments on the stack; leaves its result */
static qboolean
Script_Call(int argument_count, const char *what)
{
	int result;

	script_instructions_left = SCRIPT_MAX_INSTRUCTIONS;
	lua_sethook(script_state, Script_CountHook, LUA_MASKCOUNT, SCRIPT_HOOK_STEP);
	result = lua_pcall(script_state, argument_count, 1, 0);
	lua_sethook(script_state, NULL, 0, 0);

	if (result != LUA_OK)
	{
		gi.dprintf("script error in %s: %s\n", what, lua_tostring(script_state, -1));
		return false;
	}

	return true;
}

static void
Script_RunFile(const char *folder)
{
	char name[MAX_QPATH + 16];
	char chunk_name[MAX_QPATH + 20];
	void *buffer;
	int length;

	G_ModFolderFile(name, sizeof(name), "scripts/", folder, ".lua");
	length = gi.LoadFile(name, &buffer);

	if (length <= 0 || !buffer)
	{
		return;
	}

	Com_sprintf(chunk_name, sizeof(chunk_name), "@%s", name);

	if (luaL_loadbufferx(script_state, buffer, length, chunk_name, "t") != LUA_OK)
	{
		gi.dprintf("script error in %s: %s\n", name, lua_tostring(script_state, -1));
		lua_pop(script_state, 1);
	}
	else if (Script_Call(0, name))
	{
		gi.dprintf("Script loaded: %s\n", name);
		lua_pop(script_state, 1);
	}
	else
	{
		lua_pop(script_state, 1);
	}

	gi.FreeFile(buffer);
}

/*
 * The game.state tables as text: a Lua table constructor, written by this
 * function (run in the sandbox, so it can't be changed by scripts) and
 * read back with no environment, so a save can hold only plain values.
 * Functions and other values are left out; tables deeper than 32 or seen
 * twice are written as {}.
 */
static const char *script_serializer =
	"local seen, depth = {}, 0\n"
	"local function value(v)\n"
	"  local t = type(v)\n"
	"  if t == 'string' then return string.format('%q', v) end\n"
	"  if t == 'boolean' then return tostring(v) end\n"
	"  if t == 'number' then\n"
	"    if math.type(v) == 'integer' then return string.format('%d', v) end\n"
	"    if v ~= v or v == math.huge or v == -math.huge then return nil end\n"
	"    return string.format('%.17g', v)\n"
	"  end\n"
	"  if t ~= 'table' or seen[v] or depth >= 32 then return t == 'table' and '{}' or nil end\n"
	"  seen[v] = true; depth = depth + 1\n"
	"  local parts = {}\n"
	"  for k, x in pairs(v) do\n"
	"    local key, text = value(k), value(x)\n"
	"    if key and text and type(k) ~= 'table' then parts[#parts + 1] = '[' .. key .. ']=' .. text end\n"
	"  end\n"
	"  depth = depth - 1; seen[v] = nil\n"
	"  return '{' .. table.concat(parts, ',') .. '}'\n"
	"end\n"
	"return value(...)\n";

#define SCRIPT_MAX_STATE (1024 * 1024)

/* the live game.state tables into game.script_state */
void
Script_SaveState(void)
{
	const char *text;
	size_t length;

	if (!script_state)
	{
		return;
	}

	if (luaL_loadbufferx(script_state, script_serializer, strlen(script_serializer), "=state", "t") != LUA_OK)
	{
		gi.dprintf("scripts: state writer: %s\n", lua_tostring(script_state, -1));
		lua_pop(script_state, 1);
		return;
	}

	lua_getfield(script_state, LUA_REGISTRYINDEX, "state");

	if (!Script_Call(1, "saving game.state"))
	{
		lua_pop(script_state, 1);
		return;
	}

	text = lua_tolstring(script_state, -1, &length);

	if (!text || length > SCRIPT_MAX_STATE)
	{
		gi.dprintf("scripts: game.state is over %d KB; not saved\n", SCRIPT_MAX_STATE / 1024);
	}
	else
	{
		if (game.script_state)
		{
			gi.TagFree(game.script_state);
		}

		game.script_state = G_CopyString(text, TAG_GAME);
	}

	lua_pop(script_state, 1);
}

/* game.script_state back into the registry's state table */
static void
Script_RestoreState(void)
{
	char *chunk;
	size_t length;

	lua_newtable(script_state);
	lua_setfield(script_state, LUA_REGISTRYINDEX, "state");

	if (!game.script_state || !game.script_state[0])
	{
		return;
	}

	length = strlen(game.script_state) + 8;
	chunk = malloc(length);

	if (!chunk)
	{
		return;
	}

	Com_sprintf(chunk, length, "return %s", game.script_state);

	/* no environment: a table constructor of plain values is all it can be */
	if (luaL_loadbufferx(script_state, chunk, strlen(chunk), "=saved state", "t") == LUA_OK)
	{
		lua_newtable(script_state);
		lua_setupvalue(script_state, -2, 1); /* _ENV */

		if (Script_Call(0, "loading game.state") && lua_istable(script_state, -1))
		{
			lua_setfield(script_state, LUA_REGISTRYINDEX, "state");
		}
		else
		{
			lua_pop(script_state, 1);
		}
	}
	else
	{
		gi.dprintf("scripts: saved game.state unreadable: %s\n", lua_tostring(script_state, -1));
		lua_pop(script_state, 1);
	}

	free(chunk);
}

void
Script_Init(void)
{
	char folders[SCRIPT_MAX_FOLDERS][MAX_QPATH];
	int count, i;

	/* the running scripts' game.state tables, kept across the restart (when
	   loading a save, the game library restarted first: nothing's running,
	   and the save's tables are already in game.script_state) */
	Script_SaveState();
	Script_Shutdown();

	script_memory_used = 0;
	script_state = lua_newstate(Script_Alloc, NULL);

	if (!script_state)
	{
		gi.dprintf("scripts: couldn't start Lua\n");
		return;
	}

	Script_OpenLibraries(script_state);
	Script_OpenGameAPI(script_state);
	Script_RestoreState();

	count = G_ModFolders(folders, SCRIPT_MAX_FOLDERS);

	for (i = 0; i < count; i++)
	{
		Script_RunFile(folders[i]);
	}
}

void
Script_Shutdown(void)
{
	if (script_state)
	{
		lua_close(script_state);
		script_state = NULL;
	}
}

/*
 * runs every handler of event with arguments described by types, one
 * character each: 'i' an integer, 's' a string, 'n' a number (double).
 * Returns false if any handler returned false; a handler's number result
 * goes to *number_result, if given (the last one wins).
 */
static qboolean
Script_FireV(const char *event, double *number_result, const char *types, ...)
{
	qboolean allowed = true;
	lua_Integer count, i;

	if (!script_state || script_level_loading)
	{
		return true;
	}

	lua_getfield(script_state, LUA_REGISTRYINDEX, event);
	count = luaL_len(script_state, -1);

	for (i = 1; i <= count; i++)
	{
		const char *type;
		va_list arguments;

		lua_rawgeti(script_state, -1, i);
		va_start(arguments, types);

		for (type = types; *type; type++)
		{
			switch (*type)
			{
				case 'i':
					lua_pushinteger(script_state, va_arg(arguments, int));
					break;
				case 's':
					lua_pushstring(script_state, va_arg(arguments, const char *));
					break;
				default:
					lua_pushnumber(script_state, va_arg(arguments, double));
					break;
			}
		}

		va_end(arguments);

		if (Script_Call((int)strlen(types), event))
		{
			if (lua_isboolean(script_state, -1) && !lua_toboolean(script_state, -1))
			{
				allowed = false;
			}
			else if (number_result && lua_type(script_state, -1) == LUA_TNUMBER)
			{
				*number_result = lua_tonumber(script_state, -1);
			}
		}

		lua_pop(script_state, 1);
	}

	lua_pop(script_state, 1);
	return allowed;
}

static qboolean
Script_Fire(const char *event, int player, const char *text)
{
	if (player > 0 && text)
	{
		return Script_FireV(event, NULL, "is", player, text);
	}
	else if (player > 0)
	{
		return Script_FireV(event, NULL, "i", player);
	}

	return Script_FireV(event, NULL, text ? "s" : "", text);
}

/* who did it: a player's number, else 0 */
static int
Script_PlayerNumber(const edict_t *ent)
{
	return (ent && ent->client) ? (int)(ent - g_edicts) : 0;
}

/* what did it: "player" for players, else the classname ("worldspawn"
   for falling, lava, ...) */
static const char *
Script_AttackerName(const edict_t *ent)
{
	if (!ent)
	{
		return "";
	}

	return ent->client ? "player" : (ent->classname ? ent->classname : "");
}

static int
Script_Damage(double result, int damage)
{
	if (result != (double)damage)
	{
		damage = (int)Q_clamp(result, 0.0, 100000.0);
	}

	return damage;
}

int
Script_PlayerDamage(const edict_t *player, const edict_t *attacker, int damage)
{
	double result = damage;

	Script_FireV("player_damage", &result, "iis", (int)(player - g_edicts), damage, Script_AttackerName(attacker));
	return Script_Damage(result, damage);
}

int
Script_MonsterDamage(const edict_t *monster, const edict_t *attacker, int damage)
{
	double result = damage;

	Script_FireV("monster_damage", &result, "siii", monster->classname ? monster->classname : "", damage,
		Script_PlayerNumber(attacker), (int)(monster - g_edicts));
	return Script_Damage(result, damage);
}

void
Script_PlayerDeath(const edict_t *player, const edict_t *attacker)
{
	Script_FireV("player_death", NULL, "is", (int)(player - g_edicts), Script_AttackerName(attacker));
}

void
Script_MonsterDeath(const edict_t *monster, const edict_t *attacker)
{
	Script_FireV("monster_death", NULL, "sinnni", monster->classname ? monster->classname : "",
		Script_PlayerNumber(attacker), (double)monster->s.origin[0], (double)monster->s.origin[1],
		(double)monster->s.origin[2], (int)(monster - g_edicts));
}

/* optech2: a monster spawned while the level runs (the map's own are
   there before scripts start: game.monsters() lists them) */
void
Script_MonsterSpawn(const edict_t *monster)
{
	Script_FireV("monster_spawn", NULL, "si", monster->classname ? monster->classname : "",
		(int)(monster - g_edicts));
}

/* optech2: trigger_lua, a player went into or out of a zone: (zone name, player number) */
static const char *
Script_ZoneName(const edict_t *zone)
{
	if (zone->zone_name && zone->zone_name[0])
	{
		return zone->zone_name;
	}

	return zone->targetname ? zone->targetname : "";
}

void
Script_ZoneEnter(const edict_t *zone, const edict_t *player)
{
	Script_FireV("zone_enter", NULL, "si", Script_ZoneName(zone), (int)(player - g_edicts));
}

void
Script_ZoneLeave(const edict_t *zone, const edict_t *player)
{
	Script_FireV("zone_leave", NULL, "si", Script_ZoneName(zone), (int)(player - g_edicts));
}

/* optech2: every server frame: runs the game.after functions that are due */
void
Script_RunFrame(void)
{
	lua_Integer count, i;
	int due_count = 0;

	if (!script_state)
	{
		return;
	}

	lua_getfield(script_state, LUA_REGISTRYINDEX, "timers");
	count = luaL_len(script_state, -1);

	if (!count)
	{
		lua_pop(script_state, 1);
		return;
	}

	/* take the due ones out first: a function may add new timers */
	lua_newtable(script_state); /* due */
	lua_newtable(script_state); /* waiting */

	for (i = 1; i <= count; i++)
	{
		lua_Number when;

		lua_rawgeti(script_state, -3, i);
		lua_rawgeti(script_state, -1, 1);
		when = lua_tonumber(script_state, -1);
		lua_pop(script_state, 1);

		if (when <= level.time + 0.001)
		{
			lua_rawgeti(script_state, -1, 2);
			lua_rawseti(script_state, -4, ++due_count);
			lua_pop(script_state, 1);
		}
		else
		{
			lua_rawseti(script_state, -2, luaL_len(script_state, -2) + 1);
		}
	}

	lua_setfield(script_state, LUA_REGISTRYINDEX, "timers");

	for (i = 1; i <= due_count; i++)
	{
		lua_rawgeti(script_state, -1, i);

		Script_Call(0, "game.after");
		lua_pop(script_state, 1);
	}

	lua_pop(script_state, 2);
}

/* optech2: a player's command a script added with game.command; false if
   no script has it */
qboolean
Script_ClientCommand(const edict_t *ent, const char *command)
{
	char lowered[32];
	qboolean found;

	if (!script_state || !command || !command[0] || (strlen(command) >= sizeof(lowered)))
	{
		return false;
	}

	Q_strlcpy(lowered, command, sizeof(lowered));
	Q_strlwr(lowered);
	lua_getfield(script_state, LUA_REGISTRYINDEX, "commands");
	lua_getfield(script_state, -1, lowered);
	found = lua_isfunction(script_state, -1);

	if (found)
	{
		lua_pushinteger(script_state, (lua_Integer)(ent - g_edicts));
		lua_pushstring(script_state, gi.args());
		Script_Call(2, command);
	}

	lua_pop(script_state, 2);
	return found;
}

/* set from reading a save's game until its level is read: the map's own
   spawn in between isn't a level start */
static qboolean script_loading_save;

void
Script_LoadingSave(qboolean loading)
{
	script_loading_save = loading;
}

void
Script_LevelLoading(void)
{
	script_level_loading = true;
}

void
Script_LevelStart(void)
{
	script_level_loading = false;

	if (!script_loading_save)
	{
		Script_Fire("level_start", 0, level.mapname);
	}
}

void
Script_PlayerSpawn(const edict_t *player)
{
	Script_Fire("player_spawn", (int)(player - g_edicts), NULL);
}

qboolean
Script_ItemPickup(const edict_t *player, const gitem_t *item)
{
	return Script_Fire("item_pickup", (int)(player - g_edicts), item->pickup_name);
}

void
Script_ItemTaken(const edict_t *player, const gitem_t *item)
{
	Script_Fire("item_taken", (int)(player - g_edicts), item->pickup_name);
}

/* "lua <code>": run a line of Lua (cheat, for testing scripts) */
void
Script_Command(edict_t *ent)
{
	if (!script_state)
	{
		gi.cprintf(ent, PRINT_HIGH, "scripts aren't running\n");
		return;
	}

	if (luaL_loadbufferx(script_state, gi.args(), strlen(gi.args()), "=(console)", "t") != LUA_OK)
	{
		gi.cprintf(ent, PRINT_HIGH, "%s\n", lua_tostring(script_state, -1));
		lua_pop(script_state, 1);
		return;
	}

	Script_Call(0, "console");
	lua_pop(script_state, 1);
}
