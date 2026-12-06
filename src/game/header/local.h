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
 * Main header file for the game module.
 *
 * =======================================================================
 */

#ifndef GAME_LOCAL_H
#define GAME_LOCAL_H

#include "../../common/header/shared.h"

/* define GAME_INCLUDE so that game.h does not define the
   short, server-visible gclient_t and edict_t structures,
   because we define the full size ones in this file */
#define GAME_INCLUDE
#include "game.h"

/* the "gameversion" client command will print this plus compile date */
#define GAMEVERSION "baseq2"

/* player box */
#define PLAYER_MINS {-16, -16, -24}
#define PLAYER_MAXS {16, 16, 32}

/* world model */
#define MODELINDEX_WORLD 1

/* protocol bytes that can be directly added to messages */
#define svc_muzzleflash 1
#define svc_muzzleflash2 2
#define svc_temp_entity 3
#define svc_layout 4
#define svc_inventory 5
#define svc_stufftext 11
#define svc_fog 27
#define svc_poi 30 /* optech2: point of interest (objective, ping) */
#define svc_help_path 31 /* optech2: one point of the compass trail */
#define svc_achievement 33

/* ================================================================== */

/* view pitching times */
#define DAMAGE_TIME 0.5
#define FALL_TIME 0.3

/* these are set with checkboxes on each entity in the map editor */

/* edict->spawnflags */
#define SPAWNFLAG_NOT_EASY 0x00000100
#define SPAWNFLAG_NOT_MEDIUM 0x00000200
#define SPAWNFLAG_NOT_HARD 0x00000400
#define SPAWNFLAG_NOT_DEATHMATCH 0x00000800
#define SPAWNFLAG_NOT_COOP 0x00001000
#define SPAWNFLAG_COOP_ONLY 0x00004000

/* edict->flags */
#define FL_FLY 0x00000001
#define FL_SWIM 0x00000002 /* implied immunity to drowining */
#define FL_IMMUNE_LASER 0x00000004
#define FL_INWATER 0x00000008
#define FL_GODMODE 0x00000010
#define FL_NOTARGET 0x00000020
#define FL_IMMUNE_SLIME 0x00000040
#define FL_IMMUNE_LAVA 0x00000080
#define FL_PARTIALGROUND 0x00000100 /* not all corners are valid */
#define FL_WATERJUMP 0x00000200 /* player jumping out of water */
#define FL_TEAMSLAVE 0x00000400 /* not the first on the team */
#define FL_NO_KNOCKBACK 0x00000800
#define FL_POWER_ARMOR 0x00001000 /* power armor (if any) is active */
#define FL_COOP_TAKEN 0x00002000 /* Another client has already taken it */
#define FL_RESPAWN 0x80000000 /* used for item respawning */

#define FL_MECHANICAL 0x00002000 /* entity is mechanical, use sparks not blood */
#define FL_SAM_RAIMI 0x00004000 /* entity is in sam raimi cam mode */
#define FL_DISGUISED 0x00008000 /* entity is in disguise, monsters will not recognize. */
#define FL_NOGIB 0x00010000 /* player has been vaporized by a nuke, drop no gibs */
#define FL_FLASHLIGHT 0x00020000 /* enable flashlight */
#define FL_DODGE 0x00040000 /* optech2: a projectile monsters try to dodge (re-release) */
#define MAX_HEALTH_BARS 2 /* optech2: re-release boss health bars (target_healthbar) */
#define FL_LOCKED 0x00080000 /* optech2: locked for navigation (re-release info_nav_lock toggles it) */

/* optech2: the think and animation step. Monsters, weapons and player
   animation still advance in 0.1 s steps; physics uses level.ticktime. */
#define FRAMETIME 0.1

/* optech2: re-release target_changelevel spawnflags */
#define SPAWNFLAG_CHANGELEVEL_NO_END_OF_UNIT 16 /* no end-of-unit screen */
/* optech2: re-release "hackflags" (Quake II 64) */
#define HACKFLAG_ATTACK_PLAYER 1 /* monster: always after the player, seen anywhere; not counted */
#define HACKFLAG_TELEPORT_OUT 2 /* camera path stop: the camera's stand-in player fades out (teleports) */
#define HACKFLAG_END_CUTSCENE 4 /* monster: walks in the end scene, ignores players, gone at its path's end */
#define HACKFLAG_END_OF_UNIT 128 /* camera: show the end of unit message as it starts */
#define HACKFLAG_SKIPPABLE 64 /* re-release target_camera: any button ends the scene after 2 s */
#define SPAWNFLAG_CHANGELEVEL_FADE_OUT 32 /* fade to black before leaving (Quake II 64) */
#define SPAWNFLAG_CHANGELEVEL_IMMEDIATE_LEAVE 64 /* with 16: leave at once */

/* memory tags to allow dynamic memory to be cleaned up */
#define TAG_GAME 765 /* clear when unloading the dll */
#define TAG_LEVEL 766 /* clear when loading a new level */

#define MELEE_DISTANCE 80
#define BODY_QUEUE_SIZE 8
#define STEPSIZE 18

typedef enum
{
	DAMAGE_NO,
	DAMAGE_YES, /* will take damage if hit */
	DAMAGE_AIM /* auto targeting recognizes this */
} damage_t;

typedef enum
{
	WEAPON_READY,
	WEAPON_ACTIVATING,
	WEAPON_DROPPING,
	WEAPON_FIRING
} weaponstate_t;

typedef enum
{
	AMMO_BULLETS,
	AMMO_SHELLS,
	AMMO_ROCKETS,
	AMMO_GRENADES,
	AMMO_CELLS,
	AMMO_SLUGS,
	AMMO_MAGSLUG,
	AMMO_TRAP,
	AMMO_FLECHETTES,
	AMMO_TESLA,
	AMMO_PROX,
	AMMO_DISRUPTOR
} ammo_t;

/* Maximum debris / gibs per frame */
#define MAX_GIBS 20
#define MAX_DEBRIS 20

/* deadflag */
#define DEAD_NO 0
#define DEAD_DYING 1
#define DEAD_DEAD 2
#define DEAD_RESPAWNABLE 3

/* range */
#define RANGE_MELEE 0
#define RANGE_NEAR 1
#define RANGE_MID 2
#define RANGE_FAR 3

/* gib types */
typedef enum
{
	GIB_NONE,
	GIB_ORGANIC,
	GIB_METALLIC,
	GIB_STONE,
	GIB_GREYSTONE,
	GIB_CLOTH,
	GIB_POTTERY,
	GIB_GLASS,
	GIB_LEAF,
	GIB_WOOD,
	GIB_BROWNSTONE,
	GIB_INSECT,
} gibtype_t;

/* monster ai flags */
#define AI_STAND_GROUND 0x00000001
#define AI_TEMP_STAND_GROUND 0x00000002
#define AI_SOUND_TARGET 0x00000004
#define AI_LOST_SIGHT 0x00000008
#define AI_PURSUIT_LAST_SEEN 0x00000010
#define AI_PURSUE_NEXT 0x00000020
#define AI_PURSUE_TEMP 0x00000040
#define AI_HOLD_FRAME 0x00000080
#define AI_GOOD_GUY 0x00000100
#define AI_BRUTAL 0x00000200
#define AI_NOSTEP 0x00000400
#define AI_DUCKED 0x00000800
#define AI_COMBAT_POINT 0x00001000
#define AI_MEDIC 0x00002000
#define AI_RESURRECTING 0x00004000
#define AI_IGNORE_PAIN 0x00008000

/* ROGUE */
#define AI_WALK_WALLS 0x00008000
#define AI_MANUAL_STEERING 0x00010000
#define AI_TARGET_ANGER 0x00020000
#define AI_DODGING 0x00040000
#define AI_CHARGING 0x00080000
#define AI_HINT_PATH 0x00100000
#define AI_IGNORE_SHOTS 0x00200000
#define AI_DO_NOT_COUNT 0x00400000 /* set for healed monsters */
#define AI_SPAWNED_CARRIER 0x00800000 /* both do_not_count and spawned are set for spawned monsters */
#define AI_SPAWNED_MEDIC_C 0x01000000 /* both do_not_count and spawned are set for spawned monsters */
#define AI_SPAWNED_WIDOW 0x02000000 /* both do_not_count and spawned are set for spawned monsters */
#define AI_SPAWNED_MASK 0x03800000 /* mask to catch all three flavors of spawned */
#define AI_BLOCKED 0x04000000 /* used by blocked_checkattack: set to say I'm attacking while blocked */
/* (prevents run-attacks) */
/* monster attack state */
#define AS_STRAIGHT 1
#define AS_SLIDING 2
#define AS_MELEE 3
#define AS_MISSILE 4
#define AS_BLIND 5

/* armor types */
#define ARMOR_NONE 0
#define ARMOR_JACKET 1
#define ARMOR_COMBAT 2
#define ARMOR_BODY 3
#define ARMOR_SHARD 4

/* power armor types */
#define POWER_ARMOR_NONE 0
#define POWER_ARMOR_SCREEN 1
#define POWER_ARMOR_SHIELD 2

/* handedness values */
#define RIGHT_HANDED 0
#define LEFT_HANDED 1
#define CENTER_HANDED 2

/* game.serverflags values */
#define SFL_CROSS_TRIGGER_1 0x00000001
#define SFL_CROSS_TRIGGER_2 0x00000002
#define SFL_CROSS_TRIGGER_3 0x00000004
#define SFL_CROSS_TRIGGER_4 0x00000008
#define SFL_CROSS_TRIGGER_5 0x00000010
#define SFL_CROSS_TRIGGER_6 0x00000020
#define SFL_CROSS_TRIGGER_7 0x00000040
#define SFL_CROSS_TRIGGER_8 0x00000080
#define SFL_CROSS_TRIGGER_MASK 0x000000ff

/* noise types for PlayerNoise */
#define PNOISE_SELF 0
#define PNOISE_WEAPON 1
#define PNOISE_IMPACT 2

/* edict->movetype values */
typedef enum
{
	MOVETYPE_NONE, /* never moves */
	MOVETYPE_NOCLIP, /* origin and angles change with no interaction */
	MOVETYPE_PUSH, /* no clip to world, push on box contact */
	MOVETYPE_STOP, /* no clip to world, stops on box contact */

	MOVETYPE_WALK, /* gravity */
	MOVETYPE_STEP, /* gravity, special edge handling */
	MOVETYPE_FLY,
	MOVETYPE_TOSS, /* gravity */
	MOVETYPE_FLYMISSILE, /* extra size to monsters */
	MOVETYPE_BOUNCE, /* added this (the comma at the end of line) */
	MOVETYPE_WALLBOUNCE,
	MOVETYPE_NEWTOSS, /* for deathball */
	MOVETYPE_PHYSICS /* optech2: a rigid body in the engine's physics world (phys_body) */
} movetype_t;

typedef struct
{
	int base_count;
	int max_count;
	float normal_protection;
	float energy_protection;
	int armor;
} gitem_armor_t;

/* gitem_t->flags */
#define IT_WEAPON 0x00000001 /* use makes active weapon */
#define IT_AMMO 0x00000002
#define IT_ARMOR 0x00000004
#define IT_STAY_COOP 0x00000008
#define IT_KEY 0x00000010
#define IT_POWERUP 0x00000020
#define IT_MELEE 0x00000040
#define IT_NOT_GIVEABLE 0x00000080 /* item can not be given */
#define IT_INSTANT_USE 0x000000100 /* item is insta-used on pickup if dmflag is set */
#define IT_TECH 0x000000200 /* CTF */

/* gitem_t->weapmodel for weapons indicates model index */
#define IT_HEALTH 0x000000400 /* JABot */
#define IT_FLAG 0x000000800 /* JABot */

/* gitem_t->weapmodel for weapons indicates model index,
 * update MAX_CLIENTWEAPONMODELS on client side if changed */
typedef enum
{
	WEAP_NONE,
	WEAP_BLASTER,
	WEAP_SHOTGUN,
	WEAP_SUPERSHOTGUN,
	WEAP_MACHINEGUN,
	WEAP_CHAINGUN,
	WEAP_GRENADES,
	WEAP_GRENADELAUNCHER,
	WEAP_ROCKETLAUNCHER,
	WEAP_HYPERBLASTER,
	WEAP_RAILGUN,
	WEAP_BFG,
	WEAP_PHALANX,
	WEAP_BOOMER,
	WEAP_DISRUPTOR,
	WEAP_ETFRIFLE,
	WEAP_PLASMA,
	WEAP_PROXLAUNCH,
	WEAP_CHAINFIST,
	WEAP_GRAPPLE,
	WEAP_FLAREGUN,
	WEAP_BETA_DISRUPTOR,
	WEAP_TOTAL
} weapmodel_t;

/* optech2: a weapon's numbers from its item definition (g_defs.c); a
   field is used only when its WDEF_ bit is in "set", else the stock value */
#define WDEF_DAMAGE 0x01
#define WDEF_KICK 0x02
#define WDEF_PELLETS 0x04
#define WDEF_SPEED 0x08
#define WDEF_SPREAD_H 0x10
#define WDEF_SPREAD_V 0x20
#define WDEF_RADIUS_DAMAGE 0x40
#define WDEF_DAMAGE_RADIUS 0x80
#define WDEF_FIRE_RATE 0x100 /* optech2: firing frames' pace, in percent */

typedef struct
{
	int set;
	int damage;
	int kick;
	int pellets;
	int speed;
	int spread_h;
	int spread_v;
	int radius_damage;
	int damage_radius;
	int fire_rate; /* percent of the stock pace while firing, 10 to 400 */
} weapon_def_t;

typedef struct gitem_s
{
	const char *classname; /* spawning name */
	qboolean (*pickup)(struct edict_s *ent, struct edict_s *other);
	void (*use)(struct edict_s *ent, const struct gitem_s *item);
	void (*drop)(struct edict_s *ent, const struct gitem_s *item);
	void (*weaponthink)(struct edict_s *ent);
	const char *pickup_sound;
	const char *world_model;
	int world_model_flags;
	const char *view_model;

	/* client side info */
	const char *icon;
	const char *pickup_name; /* for printing on pickup */
	int count_width; /* number of digits to display by icon */

	int quantity; /* for ammo how much, for weapons how much is used per shot */
	const char *ammo; /* for weapons */
	int flags; /* IT_* flags */

	weapmodel_t weapmodel; /* weapon model index (for weapons) */

	void *info;
	int tag;

	const char *precaches; /* string of all models, sounds, and images this item will use */

	const char *gives; /* optech2: ammo pickups add to this item instead (its pickup name) */
	weapon_def_t weapon; /* optech2: weapon numbers from the item definition */
	int weapon_wheel_index; /* optech2: slot on the weapon wheel (CS_WHEEL_WEAPONS), -1 for none */
	int ammo_wheel_index; /* optech2: slot in the wheel's ammo table (CS_WHEEL_AMMO), -1 for none */
	int powerup_wheel_index; /* optech2: slot on the powerup wheel (CS_WHEEL_POWERUPS), -1 for none */
} gitem_t;

/* this structure is left intact through an entire game
   it should be initialized at dll load time, and read/written to
   the server.ssv file for savegames */
/* optech2: one level of the unit, for the re-release's end of unit screen */
#define MAX_LEVELS_PER_UNIT 8

typedef struct
{
	char map_name[MAX_QPATH]; /* bsp name */
	char pretty_name[MAX_QPATH]; /* "" until visited */
	int total_secrets;
	int found_secrets;
	int total_monsters;
	int killed_monsters;
	float time; /* seconds spent there */
	int visit_order;
} level_entry_t;

typedef struct
{
	char helpmessage1[512];
	char helpmessage2[512];
	int helpchanged; /* flash F1 icon if non 0, play sound */
	/* and increment only if 1, 2, or 3 */

	gclient_t *clients; /* [maxclients] */

	/* can't store spawnpoint in level, because
	   it would get overwritten by the savegame
	   restore */
	char spawnpoint[512]; /* needed for coop respawns */

	/* store latched cvars here that we want to get at often */
	int maxclients;
	int maxentities;

	/* cross level triggers */
	int serverflags;
	int cross_unit_flags;

	qboolean autosaved;

	char *script_state; /* optech2: Lua scripts' game.state tables, as text (script/g_script.c) */

	level_entry_t level_entries[MAX_LEVELS_PER_UNIT]; /* optech2: this unit's levels */
} game_locals_t;

/* this structure is cleared as each map is entered
   it is read/written to the level.sav file for savegames */
typedef struct
{
	int framenum; /* optech2: 10 Hz counter (level.time * 10), not server frames: timers and blinks count in it */
	float time; /* optech2: advances by ticktime each server frame */
	float ticktime; /* optech2: one server frame in seconds (1 / sv_tickrate) */
	int tickrate; /* optech2: server frames per second */
	qboolean thinkframe; /* optech2: true on the server frames where framenum advanced (every 0.1 s) */

	char level_name[MAX_QPATH]; /* the descriptive name (Outer Base, etc) */
	char mapname[MAX_QPATH]; /* the server name (base1, etc) */
	char nextmap[MAX_QPATH]; /* go here when fraglimit is hit */
	char forcemap[MAX_QPATH]; /* go here */

	/* intermission state */
	float intermissiontime; /* time the intermission was started */
	const char *changemap;
	int exitintermission;
	int intermission_fade; /* optech2: fade to black before the level changes (not saved) */
	float intermission_fade_time; /* when the fade ends and the level changes */
	vec3_t intermission_origin;
	vec3_t intermission_angle;

	/* optech2: re-release points of interest (target_poi, the compass) */
	int level_entry; /* optech2: this level's game.level_entries index + 1; 0 none */
	float coop_level_restart_time; /* optech2: everyone died in coop: restart then */
	qboolean intermission_eou; /* optech2: leaving the unit */
	qboolean showeou; /* optech2: the end of unit screen is up */

	qboolean valid_poi;
	vec3_t current_poi;
	int current_poi_image;
	int current_poi_stage;
	edict_t *current_dynamic_poi;

	edict_t *sight_client; /* changed once each frame for coop games */

	edict_t *sight_entity;
	int sight_entity_framenum;
	edict_t *sound_entity;
	int sound_entity_framenum;
	edict_t *sound2_entity;
	int sound2_entity_framenum;

	int pic_health;

	int total_secrets;
	int found_secrets;

	int total_goals;
	int found_goals;

	int total_monsters;
	int killed_monsters;

	edict_t *current_entity; /* entity running from G_RunFrame */
	int body_que; /* dead bodies */

	int power_cubes; /* ugly necessity for coop */
	int shadow_light_count; /* number of shadow lights in level */

	edict_t *disguise_violator;
	int disguise_violation_framenum;

	char *start_items; /* level start items */
	char *achievement; /* optech2: the re-release's worldspawn "achievement", given at the end of the unit */
	float next_auto_save; /* target_autosave */

	qboolean is_n64;
	qboolean story_active;

	/* optech2: re-release worldspawn keys */
	qboolean instantitems; /* "instantitems": powerups are used when picked up (always on the N64 maps) */
	qboolean hub_map; /* "hub_map": a unit's hub level */
	qboolean no_grapple; /* "no_grapple": CTF players don't get the grapple */
	qboolean quake1; /* optech2: a Quake 1 map (worldspawn "optech2_maptype" "quake1", set by the map loader) */

	/* optech2: the re-release's boss health bars on the HUD (target_healthbar) */
	edict_t *health_bar_entities[MAX_HEALTH_BARS];
} level_locals_t;

/* shadow light data structures */
typedef enum
{
	SHADOW_LIGHT_POINT = 0,
	SHADOW_LIGHT_CONE = 1
} shadow_light_type_t;

typedef struct
{
	int lighttype; /* shadow_light_type_t */
	float radius;
	int resolution;
	float intensity;
	float fade_start;
	float fade_end;
	int lightstyle;
	float coneangle;
	float conedirection[3];
} shadow_light_data_t;

/* shadow light helpers */
void setup_shadow_lights(void);
void G_LoadShadowLights(void);

/* pausetime */
#define HOLD_FOREVER 100000000

/* spawn_temp_t is only used to hold entity field values that
   can be set from the editor, but aren't actualy present
   in edict_t during gameplay */
typedef struct
{
	/* world vars */
	char *sky;
	float skyrotate;
	int skyautorotate;
	vec3_t skyaxis;
	char *nextmap;
	char *music;

	int lip;
	int distance;
	int height;
	char *noise;
	float pausetime;
	char *item;
	char *gravity;
	char *start_items;

	float minyaw;
	float maxyaw;
	float minpitch;
	float maxpitch;

	/* RR22/RR23 */
	char *achievement;

	/* misc_flare */
	float radius;
	float fade_start_dist;
	float fade_end_dist;
	char *image;
	unsigned rgba;
	char *goals;
	int effects;
	int renderfx;

	/* shadow/light specific spawn fields */
	float sl_radius; /* shadow map resolution */
	int sl_resolution; /* shadow map resolution */
	float sl_intensity; /* shadow light intensity */
	float sl_fade_start; /* start fade distance */
	float sl_fade_end; /* end fade distance */
	int sl_lightstyle; /* index to bind lightstyle */
	float sl_coneangle; /* _cone key for spotlights */
	char *sl_lightstyletarget; /* target used to bind a lightstyle */

	/* Addional fields for models */
	vec3_t scale;
	float health_multiplier;

	int weight; // JABot

	/* optech2: the re-release's mover sound overrides ("" or "0": silent) */
	char *noise_start;
	char *noise_middle;
	char *noise_end;

	/* optech2: box volumes, a trigger with no brushes: its box around the origin */
	vec3_t box_mins;
	vec3_t box_maxs;

	/* optech2: re-release keys; the *_set flags say the map gave them (0 is a real value) */
	int power_armor_type; /* monsters: 0 none, 1 power screen, 2 power shield */
	int power_armor_power;
	int monster_slots; /* medic commander, carrier: how much they may summon */
	char *reinforcements;
	int loop_count; /* worldspawn: music loop count */
	int instantitems;
	char *optech2_maptype; /* optech2: "quake1" on converted Quake 1 maps */
	float t_width, t_length; /* optech2: Quake 1 func_door_secret move distances */
	int hub_map;
	int no_grapple;
	qboolean power_armor_type_set;
	qboolean power_armor_power_set;
	qboolean monster_slots_set;
	qboolean loop_count_set;
} spawn_temp_t;

typedef struct
{
	/* fixed data */
	vec3_t start_origin;
	vec3_t start_angles;
	vec3_t end_origin;
	vec3_t end_angles;

	int sound_start;
	int sound_middle;
	int sound_end;

	float accel;
	float speed;
	float decel;
	float distance;

	float wait;

	/* state data */
	int state;
	vec3_t dir;
	float current_speed;
	float move_speed;
	float next_speed;
	float remaining_distance;
	float decel_distance;
	void (*endfunc)(edict_t *);
} moveinfo_t;

typedef struct
{
	void (*aifunc)(edict_t *self, float dist);
	float dist;
	void (*thinkfunc)(edict_t *self);
} mframe_t;

typedef struct
{
	int firstframe;
	int lastframe;
	mframe_t *frame;
	void (*endfunc)(edict_t *self);
} mmove_t;

/* optech2: most monsters a medic commander summons at once (the re-release's reinforcements) */
#define MAX_REINFORCEMENTS 5

typedef struct
{
	mmove_t *currentmove;
	unsigned int aiflags; /* unsigned, since we're close to the max */
	int nextframe;
	float scale;
	int dead_frame;

	void (*stand)(edict_t *self);
	void (*idle)(edict_t *self);
	void (*search)(edict_t *self);
	void (*walk)(edict_t *self);
	void (*run)(edict_t *self);
	void (*dodge)(edict_t *self, edict_t *other, float eta, trace_t *tr, qboolean gravity); /* optech2: gravity: a lobbed projectile */
	void (*attack)(edict_t *self);
	void (*melee)(edict_t *self);
	void (*sight)(edict_t *self, edict_t *other);
	qboolean (*checkattack)(edict_t *self);

	/* dynamic actions */
	const char *action;
	float walk_dist;
	float run_dist;
	/* frames cache */
	int firstframe;
	int numframes;

	float pausetime;
	float attack_finished;

	vec3_t saved_goal;
	float search_time;
	float trail_time;
	vec3_t last_sighting;
	int attack_state;
	int lefty;
	float idle_time;
	int linkcount;

	int power_armor_type;
	int power_armor_power;

	qboolean (*blocked)(edict_t *self, float dist);
	float last_hint_time; /* last time the monster checked for hintpaths. */
	edict_t *goal_hint; /* which hint_path we're trying to get to */
	int medicTries;
	edict_t *badMedic1, *badMedic2; /* these medics have declared this monster "unhealable" */
	edict_t *healer; /* this is who is healing this monster */
	void (*duck)(edict_t *self, float eta);
	void (*unduck)(edict_t *self);
	void (*sidestep)(edict_t *self);
	float base_height;
	float next_duck_time;
	float duck_wait_time;
	float dodge_time; /* optech2: no new dodge before this (re-release) */
	float melee_debounce_time; /* optech2: no new melee before this (re-release) */
	edict_t *last_player_enemy;
	qboolean blindfire; /* will the monster blindfire? */
	float blind_fire_delay;
	vec3_t blind_fire_target;

	/* used by the spawners to not spawn too much and keep track of #s of monsters spawned */
	int monster_slots;
	int monster_used;
	edict_t *commander;

	/* optech2: the re-release's "reinforcements" key ("classname strength;..."), NULL: the classic
	   choice; and the summon picked from it (list indexes and their boxes, between frames) */
	char *reinforcements;
	int num_chosen_reinforcements;
	int chosen_reinforcements[MAX_REINFORCEMENTS];
	vec3_t chosen_reinforcement_mins[MAX_REINFORCEMENTS];
	vec3_t chosen_reinforcement_maxs[MAX_REINFORCEMENTS];

	/* powerup timers, used by widow, our friend */
	float quad_framenum;
	float invincible_framenum;
	float double_framenum;

	/* optech2: high tick rates (as in the re-release). Monsters think every
	   server frame and move/turn a share of each 0.1 s step, while animation
	   frames, frame actions, attack checks and random direction changes keep
	   their 0.1 s pace. */
	float next_move_time; /* when the next animation frame is due */
	float checkattack_time; /* when the next attack check may run */
	float random_change_time; /* when the next random direction roll may run */
	float bad_move_time; /* optech2 (re-release): no straight-line chasing until this time */

	/* optech2: following the navigation mesh (monster/misc/move.c, M_NavStep) */
	float nav_retry_time; /* when to ask for a path again */
	vec3_t nav_move_point; /* the path's next corner */
	qboolean nav_has_point; /* nav_move_point is valid */
	int nav_link_type; /* optech2: how to get to nav_move_point (OPTECH2_PATH_LINK_) */
	float nav_lift_wait_end; /* optech2: when to stop waiting for a lift (0: not waiting) */
	float nav_jump_time; /* optech2: when it last jumped a path's barrier jump or leap */
	qboolean nav_leaping; /* optech2: its next jump is a path's leap, to nav_leap_target */
	vec3_t nav_leap_target; /* optech2: where the leap lands (feet) */

	/* optech2: copied from its definition at spawn (g_defs.c), so the
	   per-frame code needn't look it up; defs_set holds the MDEF_ bits */
	int defs_set;
	int speed_percent;
	int aggression;
	float pain_delay;
} monsterinfo_t;

/* this determines how long to wait after a duck to duck again.
   this needs to be longer than the time after the monster_duck_up
   in all of the animation sequences */
#define DUCK_INTERVAL 0.5

extern game_locals_t game;
extern level_locals_t level;
extern game_import_t gi;
extern game_export_t globals;
extern spawn_temp_t st;

extern int sm_meat_index;
extern int snd_fry;

extern int debristhisframe;
extern int gibsthisframe;
void gib_think(edict_t *self); /* g_misc.c */
void physics_prop_touch(edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf); /* g_phys.c */
void gib_touch(edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf); /* g_misc.c */
qboolean G_PhysicsBody(edict_t *ent, float half_size, float mass, float bounce); /* optech2: g_phys.c */
qboolean G_PhysicsProp(edict_t *ent, float bounce); /* optech2: g_phys.c, a solid box from its mins/maxs */
void G_PhysicsPush(edict_t *ent, const vec3_t point, const vec3_t direction, float speed); /* optech2: g_phys.c */
void G_PhysicsRemove(edict_t *ent); /* optech2: g_phys.c */
void G_PhysicsRadialPush(const vec3_t center, float radius, float strength); /* optech2: g_phys.c */
qboolean G_PhysicsItem(edict_t *ent, qboolean still); /* optech2: g_phys.c, an item as a loose body the size of its model */
void G_PhysicsShotPush(const vec3_t start, const vec3_t end, float speed); /* optech2: g_phys.c, a bullet shoves loose items on its path */
void M_WorldEffects(edict_t *ent);

/* means of death */
#define MOD_UNKNOWN 0
#define MOD_BLASTER 1
#define MOD_SHOTGUN 2
#define MOD_SSHOTGUN 3
#define MOD_MACHINEGUN 4
#define MOD_CHAINGUN 5
#define MOD_GRENADE 6
#define MOD_G_SPLASH 7
#define MOD_ROCKET 8
#define MOD_R_SPLASH 9
#define MOD_HYPERBLASTER 10
#define MOD_RAILGUN 11
#define MOD_BFG_LASER 12
#define MOD_BFG_BLAST 13
#define MOD_BFG_EFFECT 14
#define MOD_HANDGRENADE 15
#define MOD_HG_SPLASH 16
#define MOD_WATER 17
#define MOD_SLIME 18
#define MOD_LAVA 19
#define MOD_CRUSH 20
#define MOD_TELEFRAG 21
#define MOD_FALLING 22
#define MOD_SUICIDE 23
#define MOD_HELD_GRENADE 24
#define MOD_EXPLOSIVE 25
#define MOD_BARREL 26
#define MOD_BOMB 27
#define MOD_EXIT 28
#define MOD_SPLASH 29
#define MOD_TARGET_LASER 30
#define MOD_TRIGGER_HURT 31
#define MOD_HIT 32
#define MOD_TARGET_BLASTER 33
#define MOD_RIPPER 34
#define MOD_PHALANX 35
#define MOD_BRAINTENTACLE 36
#define MOD_BLASTOFF 37
#define MOD_GEKK 38
#define MOD_TRAP 39
#define MOD_GRAPPLE 40
#define MOD_CHAINFIST 41
#define MOD_DISINTEGRATOR 42
#define MOD_ETF_RIFLE 43
#define MOD_BLASTER2 44
#define MOD_HEATBEAM 45
#define MOD_TESLA 46
#define MOD_PROX 47
#define MOD_NUKE 48
#define MOD_VENGEANCE_SPHERE 49
#define MOD_HUNTER_SPHERE 50
#define MOD_DEFENDER_SPHERE 51
#define MOD_TRACKER 52
#define MOD_DBALL_CRUSH 53
#define MOD_DOPPLE_EXPLODE 54
#define MOD_DOPPLE_VENGEANCE 55
#define MOD_DOPPLE_HUNTER 56
#define MOD_PLASMA_RIFLE 57
#define MOD_PLASMA_PISTOL 58
#define MOD_FRIENDLY_FIRE 0x8000000

/* Easier handling of AI skill levels */
#define SKILL_EASY 0
#define SKILL_MEDIUM 1
#define SKILL_HARD 2
#define SKILL_HARDPLUS 3

extern int meansOfDeath;
extern edict_t *g_edicts;

#define FOFS(x) (size_t)&(((edict_t *)NULL)->x)
#define STOFS(x) (size_t)&(((spawn_temp_t *)NULL)->x)
#define LLOFS(x) (size_t)&(((level_locals_t *)NULL)->x)
#define CLOFS(x) (size_t)&(((gclient_t *)NULL)->x)

#define random() ((randk() & 0x7fff) / ((float)0x7fff))
#define crandom() (2.0 * (random() - 0.5))

extern cvar_t *maxentities;
extern cvar_t *deathmatch;
extern cvar_t *coop;
extern cvar_t *coop_baseq2; /* treat spawnflags according to baseq2 rules */
extern cvar_t *coop_elevator_delay;
extern cvar_t *coop_pickup_weapons;
extern cvar_t *dmflags;
extern cvar_t *skill;
extern cvar_t *fraglimit;
extern cvar_t *timelimit;
extern cvar_t *capturelimit;
extern cvar_t *instantweap;
extern cvar_t *password;
extern cvar_t *spectator_password;
extern cvar_t *needpass;
extern cvar_t *g_select_empty;
extern cvar_t *dedicated;
extern cvar_t *g_footsteps;
extern cvar_t *g_monsterfootsteps;
extern cvar_t *g_fix_triggered;
extern cvar_t *g_commanderbody_nogod;

extern cvar_t *filterban;

extern cvar_t *sv_gravity;
extern cvar_t *sv_tickrate; /* optech2: server frames per second, set by the server */
extern cvar_t *g_damagelog; /* optech2: print every hit, for tests */
extern cvar_t *g_monster_freeze; /* optech2: 1 = monsters stand still (they still take damage); for tests */
extern cvar_t *g_fx_test; /* optech2: "<effect> <amount 0-1>" on every live monster; for tests and trying the effects */
extern cvar_t *g_coop_squad_respawn; /* optech2: dead coop players come back near a teammate */
extern cvar_t *g_coop_enable_lives; /* optech2: coop players have lives */
extern cvar_t *g_coop_num_lives;
extern cvar_t *g_classic_balance; /* optech2: 1 = the 1997 numbers instead of the re-release's */
extern cvar_t *g_skip_cameras; /* optech2: 1 = every camera scene can be skipped (a key after 2 s) */
extern cvar_t *g_physics; /* optech2: 1 = gibs and debris are rigid bodies (when the engine has physics) */
extern cvar_t *g_physics_push; /* optech2: how hard shots and blasts throw rigid bodies (1 = normal) */
extern cvar_t *g_physics_items; /* optech2: 1 = items (weapons, ammo, health, armour...) are rigid bodies too */
extern cvar_t *g_monster_nav; /* optech2: 0 = monsters chase the stock way, without paths; 2 = and log ledge drops; 3 = and draw paths */
extern cvar_t *sv_maxvelocity;

extern cvar_t *gun_x, *gun_y, *gun_z;
extern cvar_t *sv_rollspeed;
extern cvar_t *sv_rollangle;

extern cvar_t *run_pitch;
extern cvar_t *run_roll;
extern cvar_t *bob_up;
extern cvar_t *bob_pitch;
extern cvar_t *bob_roll;

extern cvar_t *sv_cheats;
extern cvar_t *maxclients;
extern cvar_t *maxspectators;

extern cvar_t *flood_msgs;
extern cvar_t *flood_persecond;
extern cvar_t *flood_waitdelay;

extern cvar_t *sv_maplist;

extern cvar_t *sv_stopspeed;

extern cvar_t *g_showlogic;
extern cvar_t *gamerules;
extern cvar_t *huntercam;
extern cvar_t *strong_mines;
extern cvar_t *randomrespawn;

extern cvar_t *g_disruptor;

extern cvar_t *aimfix;
extern cvar_t *g_machinegun_norecoil;
extern cvar_t *g_quick_weap;
extern cvar_t *g_swap_speed;
extern cvar_t *g_itemsbobeffect;
extern cvar_t *g_thirdperson;
extern cvar_t *g_start_items;
extern cvar_t *ai_model_scale;
extern cvar_t *g_game;

/* this is for the count of monsters */
#define ENT_SLOTS_LEFT                \
	(ent->monsterinfo.monster_slots - \
		ent->monsterinfo.monster_used)
#define SELF_SLOTS_LEFT                \
	(self->monsterinfo.monster_slots - \
		self->monsterinfo.monster_used)

#define world (&g_edicts[0])

/* item spawnflags */
#define SPAWNFLAG_ITEM_TRIGGER_SPAWN 0x00000001
#define SPAWNFLAG_ITEM_NO_TOUCH 0x00000002
#define SPAWNFLAG_ITEM_TOSS_SPAWN 0x00000004 /* optech2: re-release, thrown out when triggered */
#define ITEM_TRIGGER_SPAWN SPAWNFLAG_ITEM_TRIGGER_SPAWN
#define ITEM_NO_TOUCH SPAWNFLAG_ITEM_NO_TOUCH
/* 6 bits reserved for editor flags */
/* 8 bits used as power cube id bits for coop games */
#define DROPPED_ITEM 0x00010000
#define DROPPED_PLAYER_ITEM 0x00020000
#define ITEM_TARGETS_USED 0x00040000

/* fields are needed for spawning from the entity
   string and saving / loading games */
#define FFL_NOSPAWN 1

typedef enum
{
	F_INT,
	F_FLOAT,
	F_LSTRING, /* string on disk, pointer in memory, TAG_LEVEL */
	F_VECTOR,
	F_ANGLEHACK,
	F_EDICT, /* index on disk, pointer in memory */
	F_ITEM, /* index on disk, pointer in memory */
	F_FUNCTION,
	F_MMOVE,
	F_IGNORE,
	F_RGBA,
	F_LRAWSTRING, /* raw string on disk, pointer in memory, TAG_LEVEL */
	F_GRAWSTRING, /* raw string on disk, pointer in memory, TAG_GAME */
	F_SCALE,
} fieldtype_t;

typedef struct
{
	const char *name;
	size_t ofs;
	fieldtype_t type;
	int flags;
	short save_ver;
} field_t;

const field_t *FindSpawnfield(const char *key);
const field_t *FindSpawntempField(const char *key);

extern gitem_t itemlist[];
extern size_t itemlist_len;

/* player/client.c */
void ClientBegin(edict_t *ent);
void ClientDisconnect(edict_t *ent);
void ClientUserinfoChanged(edict_t *ent, char *userinfo);
qboolean ClientConnect(edict_t *ent, char *userinfo);
void ClientThink(edict_t *ent, usercmd_t *ucmd);
edict_t *SP_GetSpawnPoint(void);

/* g_cmds.c */
qboolean CheckFlood(edict_t *ent);
void Cmd_Help_f(edict_t *ent);
void ClientCommand(edict_t *ent);

/* g_items.c */
void droptofloor(edict_t *ent);
void FixEntityPosition(const vec3_t ent_mins, const vec3_t ent_maxs, const edict_t *passedict,
	vec3_t ent_origin, int contentmask);
void PrecacheItem(const gitem_t *it);
void InitItems(void);
qboolean ItemHasValidModel(const gitem_t *item);
int NetLight(int radius, float red, float green, float blue); /* optech2: an edict_net_t light value */
void SetItemNames(void);
void G_SetSpawnKey(edict_t *ent, const char *key, const char *value); /* optech2: g_spawn.c */
extern edict_t *ed_spawn_failed; /* optech2: the last entity that found no spawn function */
void Compass_Update(edict_t *ent, qboolean first); /* optech2 */
void G_SetLevelEntry(void); /* optech2 */
qboolean G_CoopRespawn(edict_t *ent); /* optech2 */
qboolean G_SquadRespawnSpot(vec3_t origin, vec3_t angles); /* optech2 */
void G_UpdateLevelEntry(void); /* optech2 */
void G_EndOfUnitMessage(void); /* optech2 */
void P_SendLevelPOI(edict_t *ent); /* optech2 */
void target_poi_use(edict_t *ent, edict_t *other, edict_t *activator); /* optech2 */
gitem_t *FindItem(const char *pickup_name);

/* optech2: the engine's services (g_extension.c): paths for monsters; NULL
   with an engine that doesn't have them */
#include "../../common/header/optech2_ext.h"
extern const optech2_server_import_t *gi_optech2;

/* optech2: data-driven definitions (g_defs.c) */
int G_ModFolders(char folders[][MAX_QPATH], int max_folders);
void G_ModFolderFile(char *out, size_t size, const char *prefix, const char *folder, const char *suffix);
int Defs_LoadItems(int item_count);

#define MDEF_HEALTH 0x01
#define MDEF_GIB_HEALTH 0x02
#define MDEF_MASS 0x04
#define MDEF_SKIN 0x08
#define MDEF_SCALE 0x10
#define MDEF_DAMAGE_PERCENT 0x20
#define MDEF_DROP_HEIGHT 0x40 /* optech2 */
#define MDEF_SPEED_PERCENT 0x80 /* optech2 */
#define MDEF_AGGRESSION 0x100 /* optech2 */
#define MDEF_PAIN_DELAY 0x200 /* optech2 */

typedef struct
{
	char classname[MAX_QPATH];
	char base[MAX_QPATH]; /* a new monster: spawns as this one */
	int set; /* MDEF_ bits */
	int health;
	int gib_health;
	int mass;
	int skin;
	float scale;
	int damage_percent;
	int drop_height; /* optech2: how far it drops off a ledge on a path (0 = never) */
	int speed_percent; /* optech2: animation and movement pace, 10 to 400 */
	int aggression; /* optech2: ranged attack chance, in percent of stock */
	float pain_delay; /* optech2: seconds between pain reactions */
} monster_def_t;

void Defs_LoadMonsters(void);
const monster_def_t *Defs_FindMonster(const char *classname);
void Defs_ApplyMonster(edict_t *ent, const monster_def_t *def);
int Defs_MonsterDamage(const edict_t *attacker, int damage);
float Defs_MonsterFrameTime(const edict_t *self);
float Defs_AttackChance(const edict_t *self, float chance);
void Defs_AfterPain(edict_t *self, float debounce_before);

/* optech2: Lua gameplay scripts (script/g_script.c) */
void Script_Init(void);
void Script_SaveState(void);
void Script_Shutdown(void);
void Script_LevelStart(void);
void Script_LevelLoading(void);
void Script_LoadingSave(qboolean loading);
void Script_PlayerSpawn(const edict_t *player);
qboolean Script_ItemPickup(const edict_t *player, const gitem_t *item);
void Script_ItemTaken(const edict_t *player, const gitem_t *item);
int Script_PlayerDamage(const edict_t *player, const edict_t *attacker, int damage);
int Script_MonsterDamage(const edict_t *monster, const edict_t *attacker, int damage);
void Script_PlayerDeath(const edict_t *player, const edict_t *attacker);
void Script_MonsterDeath(const edict_t *monster, const edict_t *attacker);
void Script_Command(edict_t *ent);
void Script_MonsterSpawn(const edict_t *monster);
void Script_ZoneEnter(const edict_t *zone, const edict_t *player); /* optech2: trigger_lua */
void Script_ZoneLeave(const edict_t *zone, const edict_t *player);
void Script_RunFrame(void);
qboolean Script_ClientCommand(const edict_t *ent, const char *command);
gitem_t *FindItemByClassname(const char *classname);

#define ITEM_INDEX(x) ((x) - itemlist)

edict_t *Drop_Item(edict_t *ent, const gitem_t *item);
void G_SetHealthBarStats(edict_t *player); /* optech2: g_target.c, target_healthbar */
void G_GiveAchievement(edict_t *player, const char *id); /* optech2: g_target.c; NULL player: everyone */
int G_LiveSpawnedEntity(int map_index); /* optech2: g_spawn.c, live editing */
int G_LiveSpawnEntity(const char *entity_text, int replace, int map_index);
void G_LiveRemoveEntity(int number);
void SetRespawn(edict_t *ent, float delay);
void ChangeWeapon(edict_t *ent);
int FirstPersonWeaponModel(const gitem_t *weapon);
int FirstPersonWeaponIcon(const gitem_t *weapon);
void SpawnItem(edict_t *ent, gitem_t *item);
void Think_Weapon(edict_t *ent);
int ArmorIndex(const edict_t *ent);
int PowerArmorType(const edict_t *ent);
gitem_t *GetItemByIndex(int index);
int GetWeaponAmmoIndex(const gitem_t *weap);
qboolean Add_Ammo(edict_t *ent, const gitem_t *item, int count);
void Touch_Item(edict_t *ent, edict_t *other, const cplane_t *plane,
	const csurface_t *surf);
void Use_Quad(edict_t *ent, const gitem_t *item);
void Use_QuadFire(edict_t *ent, const gitem_t *item);

/* g_utils.c */
qboolean KillBox(edict_t *ent);
void G_ProjectSource(const vec3_t point, const vec3_t distance, const vec3_t forward,
	const vec3_t right, vec3_t result);
edict_t *G_Find(edict_t *from, int fieldofs, const char *match);
edict_t *findradius(edict_t *from, const vec3_t org, float rad);
edict_t *G_PickTarget(const char *targetname);
void G_UseTargets(edict_t *ent, edict_t *activator);
void G_SetMovedir(vec3_t angles, vec3_t movedir);
void G_SetTriggerShape(edict_t *self); /* optech2: brushes or a box volume */

void G_InitEdict(edict_t *e);
edict_t *G_SpawnOptional(void);
edict_t *G_Spawn(void);
void G_FreeEdict(edict_t *ed);

void G_TouchTriggers(edict_t *ent);
void G_TouchSolids(edict_t *ent);

char *G_CopyString(const char *in, unsigned short tag);

const float *tv(float x, float y, float z);
const char *vtos(const vec3_t v);
void get_normal_vector(const cplane_t *p, vec3_t normal);

float vectoyaw(vec3_t vec);
void vectoangles(const vec3_t value, vec3_t angles);

void G_ProjectSource2(const vec3_t point, const vec3_t distance, const vec3_t forward,
	const vec3_t right, const vec3_t up, vec3_t result);
float vectoyaw2(vec3_t vec);
void vectoangles2(vec3_t value, vec3_t angles);

/* g_combat.c */
qboolean OnSameTeam(const edict_t *ent1, const edict_t *ent2);
qboolean CanDamage(edict_t *targ, edict_t *inflictor);
qboolean CheckTeamDamage(const edict_t *targ, const edict_t *attacker);
void T_Damage(edict_t *targ, edict_t *inflictor, edict_t *attacker,
	vec3_t dir, vec3_t point, const vec3_t normal, int damage,
	int knockback, int dflags, int mod);
void T_RadiusDamage(edict_t *inflictor, edict_t *attacker,
	float damage, const edict_t *ignore, float radius,
	int mod);
void T_RadiusNukeDamage(edict_t *inflictor, edict_t *attacker, float damage,
	edict_t *ignore, float radius, int mod);
void cleanupHealTarget(edict_t *ent);

/* damage flags */
#define DAMAGE_RADIUS 0x00000001 /* damage was indirect */
#define DAMAGE_NO_ARMOR 0x00000002 /* armour does not protect from this damage */
#define DAMAGE_ENERGY 0x00000004 /* damage is from an energy based weapon */
#define DAMAGE_NO_KNOCKBACK 0x00000008 /* do not affect velocity, just view angles */
#define DAMAGE_BULLET 0x00000010 /* damage is from a bullet (used for ricochets) */
#define DAMAGE_NO_PROTECTION 0x00000020 /* armor, shields, invulnerability, and godmode have no effect */
#define DAMAGE_DESTROY_ARMOR 0x00000040 /* damage is done to armor and health. */
#define DAMAGE_NO_REG_ARMOR 0x00000080 /* damage skips regular armor */
#define DAMAGE_NO_POWER_ARMOR 0x00000100 /* damage skips power armor */

#define DEFAULT_BULLET_HSPREAD 300
#define DEFAULT_BULLET_VSPREAD 500
#define DEFAULT_SHOTGUN_HSPREAD 1000
#define DEFAULT_SHOTGUN_VSPREAD 500
#define DEFAULT_DEATHMATCH_SHOTGUN_COUNT 12
#define DEFAULT_SHOTGUN_COUNT 12
#define DEFAULT_SSHOTGUN_COUNT 20

/* g_monster.c */
#define SPAWNFLAG_MONSTER_AMBUSH 0x00000001
#define SPAWNFLAG_MONSTER_TRIGGER_SPAWN 0x00000002
#define SPAWNFLAG_MONSTER_FUBAR 0x00000004
#define SPAWNFLAG_MONSTER_DEAD 0x00010000
#define SPAWNFLAG_MONSTER_SUPER_STEP 0x00020000
#define SPAWNFLAG_MONSTER_NO_DROP 0x00040000
#define SPAWNFLAG_MONSTER_SCENIC 0x00080000

#define SPAWNFLAG_FIXBOT_FIXIT 4
#define SPAWNFLAG_FIXBOT_TAKEOFF 8
#define SPAWNFLAG_FIXBOT_LANDING 16
#define SPAWNFLAG_FIXBOT_WORKING 32

void monster_fire_bullet(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int kick, int hspread, int vspread, int flashtype);
void monster_fire_shotgun(edict_t *self, vec3_t start, vec3_t aimdir,
	int damage, int kick, int hspread, int vspread, int count,
	int flashtype);
void monster_fire_blaster(edict_t *self, const vec3_t start, const vec3_t dir,
	int damage, int speed, int flashtype, int effect);
void monster_fire_grenade(edict_t *self, vec3_t start, vec3_t aimdir,
	int damage, int speed, int flashtype);
void monster_fire_rocket(edict_t *self, vec3_t start, vec3_t dir,
	int damage, int speed, int flashtype);
void monster_fire_railgun(edict_t *self, vec3_t start, vec3_t aimdir,
	int damage, int kick, int flashtype);
void monster_fire_bfg(edict_t *self, vec3_t start, vec3_t aimdir,
	int damage, int speed, int kick, float damage_radius,
	int flashtype);
qboolean guncmdr_model_ok(edict_t *self); /* optech2: guncmdr.c */
void SP_monster_guncmdr_rerelease(edict_t *self); /* optech2: guncmdr.c */
void monster_muzzleflash2(const edict_t *self, const vec3_t start, int flashtype); /* optech2 */
void monster_fire_ionripper(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, int flashtype, int effect);
void monster_fire_heat(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, int flashtype);
void monster_fire_heatbeam(edict_t *self, vec3_t start, vec3_t dir, vec3_t offset,
	int damage, int kick, int flashtype);
void monster_dabeam(edict_t *self);
void monster_fire_blueblaster(edict_t *self, const vec3_t start, const vec3_t aimdir, int damage,
	int speed, int flashtype, int effect);

void M_droptofloor(edict_t *ent);
void monster_dynamic_action(edict_t *self, const char *action, int select);
void monster_dynamic_run(edict_t *self);
void monster_dynamic_walk(edict_t *self);
void monster_dynamic_idle(edict_t *self);
void monster_dynamic_stand(edict_t *self);
void monster_dynamic_search(edict_t *self);
void monster_dynamic_setinfo(edict_t *self);
void monster_dynamic_melee(edict_t *self);
void monster_dynamic_damage(edict_t *self);
void monster_dynamic_dodge(edict_t *self, edict_t *attacker, float eta,
	trace_t *trace /* unused */, qboolean gravity);
void monster_dynamic_die(edict_t *self, edict_t *inflictor, edict_t *attacker,
	int damage, const vec3_t point);
void monster_dynamic_die_noanim(edict_t *self, edict_t *inflictor, edict_t *attacker,
	int damage, const vec3_t point);
void monster_dynamic_dead(edict_t *self);
void monster_dynamic_attack(edict_t *self);
void monster_dynamic_pain(edict_t *self, edict_t *other /* unused */,
	float kick /* unused */, int damage);
void monster_dynamic_pain_noanim(edict_t *self, edict_t *other /* unused */,
	float kick /* unused */, int damage);
void monster_dynamic_sight(edict_t *self, edict_t *other /* unused */);
void monster_think(edict_t *self);
void monster_sync_scale_mins_maxs(edict_t *self);
void walkmonster_start(edict_t *self);
void swimmonster_start(edict_t *self);
void flymonster_start(edict_t *self);
void AttackFinished(edict_t *self, float time);
void monster_death_use(edict_t *self);
void M_CatagorizePosition(edict_t *ent);
qboolean M_CheckAttack(edict_t *self);
void M_FlyCheck(edict_t *self);
void M_CheckGround(edict_t *ent);
void M_FliesOff(edict_t *self);
void M_FliesOn(edict_t *self);
void M_SetEffects(edict_t *ent);
void object_think(edict_t *self);
void object_spawn(edict_t *self);
void M_ProjectFlashSource(const edict_t *self, const vec3_t offset, const vec3_t forward,
	const vec3_t right, vec3_t result);
qboolean M_CheckClearShot(edict_t *self, const vec3_t offset, vec3_t start); /* optech2 */

void monster_fire_blaster2(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, int flashtype, int effect);
void monster_fire_tracker(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, edict_t *enemy, int flashtype);
void stationarymonster_start(edict_t *self);
void monster_done_dodge(edict_t *self);

/* g_misc.c */
void ThrowHead(edict_t *self, const char *gibname, int damage, gibtype_t type);
void ThrowClientHead(edict_t *self, int damage);
edict_t *ThrowGib(edict_t *self, const char *gibname, int damage, gibtype_t type);
void BecomeExplosion1(edict_t *self);
void ThrowHeadACID(edict_t *self, const char *gibname, int damage, gibtype_t type);
void ThrowGibACID(edict_t *self, const char *gibname, int damage, gibtype_t type);
void barrel_delay(edict_t *self, edict_t *inflictor, edict_t *attacker, int damage, const vec3_t point);
void SP_misc_teleporter_dest(edict_t *ent);
void barrel_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
	const csurface_t *surf /*unused */);
void ClipGibVelocity(edict_t *ent);

/* g_ai.c */
void AI_SetSightClient(void);

void ai_stand(edict_t *self, float dist);
void ai_move(edict_t *self, float dist);
void ai_walk(edict_t *self, float dist);
void ai_turn(edict_t *self, float dist);
void ai_run(edict_t *self, float dist);
void ai_charge(edict_t *self, float dist);
int ai_range(edict_t *self, edict_t *other);

void FoundTarget(edict_t *self);
qboolean FindTarget(edict_t *self);
qboolean infront(edict_t *self, edict_t *other);
qboolean visible(const edict_t *self, const edict_t *other);
qboolean FacingIdeal(const edict_t *self);
void HuntTarget(edict_t *self);
qboolean ai_checkattack(edict_t *self);

/* g_weapon.c */
void ThrowDebris(edict_t *self, char *modelname, float speed, vec3_t origin);
qboolean fire_hit(edict_t *self, vec3_t aim, int damage, int kick);
void fire_bullet(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	int kick, int hspread, int vspread, int mod);
void fire_pistol_bolt(edict_t *self, vec3_t start, vec3_t dir, int damage, int speed);
void fire_shotgun(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	int kick, int hspread, int vspread, int count, int mod);
void fire_blaster(edict_t *self, const vec3_t start, const vec3_t aimdir, int damage,
	int speed, int effect, qboolean hyper);
void fire_grenade(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	int speed, float timer, float damage_radius, qboolean monster);
void fire_grenade2(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	int speed, float timer, float damage_radius, qboolean held);
void fire_rocket(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, float damage_radius, int radius_damage);
void fire_rail(edict_t *self, vec3_t start, vec3_t aimdir, int damage, int kick);
void fire_bfg(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, float damage_radius);
void fire_ionripper(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, int effect);
void fire_heat(edict_t *self, vec3_t start, vec3_t dir, int damage, int speed,
	float damage_radius, int radius_damage);
void fire_heatbeam(edict_t *self, vec3_t start, vec3_t aimdir, vec3_t offset,
	int damage, int kick, qboolean monster);
void fire_blueblaster(edict_t *self, const vec3_t start, const vec3_t aimdir, int damage,
	int speed, int effect);
void fire_plasma(edict_t *self, vec3_t start, vec3_t dir, int damage, int speed,
	float damage_radius, int radius_damage);
void fire_trap(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	int speed, float timer, float damage_radius, qboolean held);
void fire_flaregun(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	int speed, float timer, float damage_radius);
void fire_deatom(edict_t *self, const vec3_t start, vec3_t aimdir, int damage,
	int speed);
void fire_plasma_bolt(edict_t *self, const vec3_t start, const vec3_t aimdir, int damage,
	int speed, int plasma_type);
void fire_hellfury_projectile(edict_t *self, const vec3_t start, const vec3_t aimdir, int damage,
	int speed, float damage_radius, int radius_damage);
void detpack_detonate(edict_t *self);
edict_t *fire_detpack(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	float damage_radius, float speed, float timer);
void fire_proximity_mine(edict_t *self, vec3_t start, vec3_t aimdir, int speed);
void fire_dod(edict_t *self, vec3_t start, vec3_t dir);
qboolean fire_iredlaser(edict_t *self, vec3_t start, vec3_t dir, float timer,
	float damage, float damage_radius, qboolean quad);
void Grenade_Explode(edict_t *ent);

/* g_target.c */
#define SPAWNFLAG_LASER_BLUE 0x0008
#define SPAWNFLAG_LASER_FAT 0x0040
#define SPAWNFLAG_LASER_GREEN 0x0004
#define SPAWNFLAG_LASER_LIGHTNING 0x10000
#define SPAWNFLAG_LASER_ON 0x0001
#define SPAWNFLAG_LASER_ORANGE 0x0020
#define SPAWNFLAG_LASER_RED 0x0002
#define SPAWNFLAG_LASER_STOPWINDOW 0x0080
#define SPAWNFLAG_LASER_YELLOW 0x0010
#define SPAWNFLAG_LASER_ZAP 0x80000000
#define SPAWNFLAG_TRAIN_START_ON 1
#define SPAWNFLAG_PATH_CORNER_TELEPORT 1
void target_laser_start(edict_t *self);

/* g_trigger.c */
void hurt_touch(edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf);

/* g_ptrail.c */
void PlayerTrail_Init(void);
void PlayerTrail_Add(vec3_t spot);
edict_t *PlayerTrail_PickFirst(const edict_t *self);
edict_t *PlayerTrail_PickNext(const edict_t *self);
edict_t *PlayerTrail_LastSpot(void);

/* g_client.c */
void respawn(edict_t *self);
void BeginIntermission(const edict_t *targ);
void PutClientInServer(edict_t *ent);
void InitClientPersistant(edict_t *ent);
void InitClientResp(gclient_t *client);
void InitBodyQue(void);
void ClientBeginServerFrame(edict_t *ent);

/* g_player.c */
void player_pain(edict_t *self, edict_t *other, float kick, int damage);
void player_die(edict_t *self, edict_t *inflictor, edict_t *attacker,
	int damage, const vec3_t point);

/* g_svcmds.c */
void ServerCommand(void);
qboolean SV_FilterPacket(const char *from);

/* p_view.c */
void G_SetClientFrame(edict_t *ent, float speed);
void ClientEndServerFrame(edict_t *ent);
void G_ScreenFader_Reset(void);
void G_ScreenFader_Remove(edict_t *ent);
void G_ScreenFader_Relink(void);

/* p_hud.c */
void MoveClientToIntermission(edict_t *ent);
void G_SetStats(edict_t *ent);
void G_SetSpectatorStats(edict_t *ent);
void G_CheckChaseStats(const edict_t *ent);
void ValidateSelectedItem(gclient_t *cl);
void DeathmatchScoreboardMessage(edict_t *ent, edict_t *killer);
void HelpComputerMessage(edict_t *ent);
void InventoryMessage(edict_t *ent);

/* g_func.c */
void Move_Calc(edict_t *ent, vec3_t dest, void (*func)(edict_t *));

/* g_pweapon.c */
void PlayerNoise(edict_t *who, vec3_t where, int type);
void P_ProjectSource(const edict_t *ent, const vec3_t distance,
	vec3_t forward, const vec3_t right, vec3_t result);
void Weapon_Generic(edict_t *ent, int FRAME_ACTIVATE_LAST, int FRAME_FIRE_LAST,
	int FRAME_IDLE_LAST, int FRAME_DEACTIVATE_LAST, const int *pause_frames,
	const int *fire_frames, void (*fire)(edict_t *ent));
qboolean Pickup_Weapon(edict_t *ent, edict_t *other);
void Use_Weapon(edict_t *ent, const gitem_t *item);
void Use_Weapon2(edict_t *ent, const gitem_t *item);
void Drop_Weapon(edict_t *ent, const gitem_t *item);
void Weapon_DynamicWeapon(edict_t *ent);
void Weapon_Blaster(edict_t *ent);
void Weapon_Shotgun(edict_t *ent);
void Weapon_SuperShotgun(edict_t *ent);
void Weapon_Machinegun(edict_t *ent);
void Weapon_Chaingun(edict_t *ent);
void Weapon_HyperBlaster(edict_t *ent);
void Weapon_RocketLauncher(edict_t *ent);
void Weapon_Grenade(edict_t *ent);
void Weapon_GrenadeLauncher(edict_t *ent);
void Weapon_Railgun(edict_t *ent);
void Weapon_BFG(edict_t *ent);
void Weapon_ChainFist(edict_t *ent);
void Weapon_Disintegrator(edict_t *ent);
void Weapon_Beta_Disintegrator(edict_t *ent);
void Weapon_ETF_Rifle(edict_t *ent);
void Weapon_Heatbeam(edict_t *ent);
void Weapon_Prox(edict_t *ent);
void Weapon_Tesla(edict_t *ent);
void Weapon_ProxLauncher(edict_t *ent);
void Weapon_Ionripper(edict_t *ent);
void Weapon_Phalanx(edict_t *ent);
void Weapon_Trap(edict_t *ent);
void Weapon_FlareGun(edict_t *ent);
byte P_DamageModifier(const edict_t *ent);

/* m_move.c */
qboolean M_CheckBottom(edict_t *ent);
qboolean M_walkmove(edict_t *ent, float yaw, float dist);
qboolean ai_check_move(edict_t *self, float dist); /* optech2 */
int M_ModelNumFrames(edict_t *self); /* optech2 */
void M_MoveToGoal(edict_t *ent, float dist);
void M_ChangeYaw(edict_t *ent);
void M_SetAnimGroupFrame(edict_t *self, const char *name, qboolean fixpos);
void M_SetAnimGroupFrameValues(edict_t *self, const char *name,
	int *ofs_frames, int *num_frames, int select);
void M_SetAnimGroupMMove(edict_t *self, mmove_t *mmove, const mmove_t *mmove_base,
	const char *name, int select);
void M_SetAnimGroupMMoveOffset(edict_t *self, mmove_t *mmove, const mmove_t *mmove_base,
	const char *name, int select, int offset);
void M_SetStandMinMax(edict_t *ent, float *mins, float *maxs);

/* g_phys.c */
void G_RunEntity(edict_t *ent);
void G_UpdateNetFields(edict_t *ent); /* optech2 */
void SV_AddGravity(edict_t *ent);

/* g_main.c */
void SaveClientData(void);
void EndDMLevel(void);

/* g_chase.c */
void UpdateChaseCam(edict_t *ent);
void ChaseNext(edict_t *ent);
void ChasePrev(edict_t *ent);
void GetChaseTarget(edict_t *ent);

/* savegame */
void InitGame(void);
void ReadLevel(const char *filename);
void WriteLevel(const char *filename);
void ReadGame(const char *filename);
void WriteGame(const char *filename, qboolean autosave);
void SpawnEntities(const char *mapname, char *entities, const char *spawnpoint);
void ReinitGameEntities(int ent_cnt);

void fire_flechette(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, int kick);
void fire_prox(edict_t *self, vec3_t start, vec3_t aimdir, int damage_multiplier,
	int speed);
void fire_nuke(edict_t *self, vec3_t start, vec3_t aimdir, int speed);
void fire_flame(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	int speed);
void fire_burst(edict_t *self, vec3_t start, vec3_t aimdir, int damage,
	int speed);
void fire_maintain(edict_t *, edict_t *, vec3_t start, vec3_t aimdir,
	int damage, int speed);
void fire_incendiary_grenade(edict_t *self, vec3_t start, vec3_t aimdir,
	int damage, int speed, float timer, float damage_radius);
void fire_player_melee(edict_t *self, vec3_t start, vec3_t aim, int reach,
	int damage, int kick, int quiet, int mod);
void fire_tesla(edict_t *self, vec3_t start, vec3_t aimdir, int damage_multiplier,
	int speed);
void fire_blaster2(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, int effect, qboolean hyper);
void fire_tracker(edict_t *self, vec3_t start, vec3_t dir, int damage,
	int speed, edict_t *enemy);

/* g_newai.c */
qboolean blind_rocket_ok(edict_t *self, vec3_t start, vec3_t right, vec3_t target, float ofs,
	vec3_t dir);
qboolean blocked_checkplat(edict_t *self, float dist);
qboolean blocked_checkjump(edict_t *self, float dist, float maxDown, float maxUp);
qboolean monster_on_nav_jump(const edict_t *self); /* optech2 */
float monster_jump_target_z(const edict_t *self); /* optech2 */
qboolean monster_nav_leap_velocity(edict_t *self); /* optech2 */
qboolean monster_on_nav_teleport(const edict_t *self); /* optech2 */
void monster_nav_teleport(edict_t *self, const edict_t *dest); /* optech2 */
qboolean monsterlost_checkhint(edict_t *self);
qboolean inback(edict_t *self, edict_t *other);
float realrange(edict_t *self, edict_t *other);
edict_t *SpawnBadArea(vec3_t mins, vec3_t maxs, float lifespan, edict_t *owner);
edict_t *CheckForBadArea(edict_t *ent);
qboolean MarkTeslaArea(const edict_t *self, edict_t *tesla);
void InitHintPaths(void);
void PredictAim(edict_t *target, vec3_t start, float bolt_speed, qboolean eye_height,
	float offset, vec3_t aimdir, vec3_t aimpoint);
qboolean below(edict_t *self, edict_t *other);
void drawbbox(edict_t *self);
void M_MonsterDodge(edict_t *self, edict_t *attacker, float eta, trace_t *tr, qboolean gravity);
void monster_duck_down(edict_t *self);
qboolean M_CalculatePitchToFire(const edict_t *self, const vec3_t target, const vec3_t start, vec3_t aim,
	float speed, float time_remaining, qboolean mortar, qboolean destroy_on_touch); /* optech2 */
void monster_duck_hold(edict_t *self);
void monster_duck_up(edict_t *self);
qboolean has_valid_enemy(const edict_t *self);
void TargetTesla(edict_t *self, edict_t *tesla);
void hintpath_stop(edict_t *self);
edict_t *PickCoopTarget(const edict_t *self);
int CountPlayers(void);
void monster_jump_start(edict_t *self);
qboolean monster_jump_finished(const edict_t *self);
qboolean face_wall(edict_t *self);

/* optech2: the re-release's "reinforcements" key ("classname strength;...") */
typedef struct
{
	char classname[MAX_QPATH];
	int strength;
} reinforcement_t;

int M_ParseReinforcements(const char *list, reinforcement_t *out, int max_count);
void M_PrecacheReinforcements(const char *list);
void M_SetupReinforcementKeys(edict_t *self);
int M_PickReinforcements(edict_t *self, int max_picks);

/* g_sphere.c */
void Defender_Launch(edict_t *self);
void Vengeance_Launch(edict_t *self);
void Hunter_Launch(edict_t *self);

/* g_newdm.c */
void InitGameRules(void);
edict_t *DoRandomRespawn(edict_t *ent);
void PrecacheForRandomRespawn(void);
qboolean Tag_PickupToken(edict_t *ent, edict_t *other);
void Tag_DropToken(edict_t *ent, const gitem_t *item);
void Tag_PlayerDeath(edict_t *targ, edict_t *inflictor, edict_t *attacker);
void fire_doppleganger(edict_t *ent, vec3_t start, vec3_t aimdir);

/* g_spawn.c */
gitem_t *GetDynamicItems(int *count);
void ED_CallSpawn(edict_t *ent);
void DynamicResetSpawnModels(edict_t *self);
char *ED_NewString(const char *string, qboolean raw, unsigned short tag);
void SpawnInit(void);
void SpawnFree(void);
void P_ToggleFlashlight(edict_t *ent, qboolean state);
void P_SetAnimGroup(edict_t *ent, const char *animname,
	int firstframe, int lastframe, int select);
void DetermineBBox(const char *classname, vec3_t mins, vec3_t maxs); /* optech2: now shared */
edict_t *CreateFlyMonster(vec3_t origin, vec3_t angles, vec3_t mins,
	vec3_t maxs, const char *classname);
edict_t *CreateGroundMonster(vec3_t origin, vec3_t angles, vec3_t entMins,
	vec3_t entMaxs, const char *classname, int height);
qboolean FindSpawnPoint(vec3_t startpoint, const vec3_t mins, const vec3_t maxs,
	vec3_t spawnpoint, float maxMoveUp);
qboolean CheckSpawnPoint(const vec3_t origin, const vec3_t mins, const vec3_t maxs);
qboolean CheckGroundSpawnPoint(const vec3_t origin, const vec3_t entMins, const vec3_t entMaxs,
	float height, float gravity);
void SpawnGrow_Spawn(const vec3_t startpos, int size);
void Widowlegs_Spawn(const vec3_t startpos, vec3_t angles);
void ThrowSmallStuff(edict_t *self, const vec3_t point);
void ThrowWidowGibSized(edict_t *self, char *gibname, int damage, gibtype_t type,
	const vec3_t startpos, int hitsound, qboolean fade);
void spawngrow_think(edict_t *self);

/* p_client.c */
void RemoveAttackingPainDaemons(edict_t *self);
void ForceFogTransition(edict_t *ent, qboolean instant);
void LookAtKiller(edict_t *self, edict_t *inflictor, edict_t *attacker);
edict_t *SelectRandomDeathmatchSpawnPoint(void);
edict_t *SelectFarthestDeathmatchSpawnPoint(void);
float PlayersRangeFromSpot(edict_t *spot);

/* widow.c */
void WidowPowerups(edict_t *self);
void WidowCalcSlots(edict_t *self);
void widow_start_spawn(edict_t *self);

/* boss31 */
void MakronToss(edict_t *self);
void MakronPrecache(void);

/* boss3 */
void Use_Boss3(edict_t *ent, edict_t *other, edict_t *activator);

/* boss5 */
void BossExplode2(edict_t *self);

/* supertank.c */
void BossExplode(edict_t *self);

/* ============================================================================ */

#include "ai.h" //JABot

/* client_t->anim_priority */
#define ANIM_BASIC 0 /* stand / run */
#define ANIM_WAVE 1
#define ANIM_JUMP 2
#define ANIM_PAIN 3
#define ANIM_ATTACK 4
#define ANIM_DEATH 5
#define ANIM_REVERSE 6

/* height fog data values */
typedef struct
{
	// r g b dist
	float start[4];
	float end[4];
	float falloff;
	float density;
} height_fog_t;

/* client data that stays across multiple level loads */
typedef struct
{
	char userinfo[MAX_INFO_STRING];
	char netname[16];
	int hand;

	qboolean connected; /* a loadgame will leave valid entities that
						   just don't have a connection yet */

	/* values saved and restored from
	   edicts when changing levels */
	int health;
	int max_health;
	int savedFlags;

	int selected_item;
	int inventory[MAX_ITEMS];

	/* ammo capacities */
	int max_bullets;
	int max_shells;
	int max_rockets;
	int max_grenades;
	int max_cells;
	int max_slugs;
	int max_magslug;
	int max_trap;

	const gitem_t *weapon;
	const gitem_t *lastweapon;

	int power_cubes; /* used for tracking the cubes in coop games */
	int score; /* for calculating total unit score in coop games */

	int game_helpchanged;
	int helpchanged;

	qboolean spectator; /* client is a spectator */
	int chasetoggle; /* Chasetoggle */

	int max_tesla;
	int max_prox;
	int max_mines;
	int max_flechettes;
	int max_rounds;

	/* [Paril-KEX] fog that we want to achieve; density rgb skyfogfactor */
	float wanted_fog[5];
	height_fog_t wanted_heightfog;
	/* relative time value, copied from last touched trigger */
	float fog_transition_time;
	int lives; /* optech2: coop lives left (g_coop_enable_lives) */
} client_persistant_t;

/* client data that stays across deathmatch respawns */
typedef struct
{
	client_persistant_t coop_respawn; /* what to set client->pers to on a respawn */
	int enterframe; /* level.framenum the client entered the game */
	int score; /* frags, etc */
	int ctf_team; /* CTF team */
	int ctf_state;
	float ctf_lasthurtcarrier;
	float ctf_lastreturnedflag;
	float ctf_flagsince;
	float ctf_lastfraggedcarrier;
	qboolean id_state;
	float lastidtime;
	qboolean voted; /* for elections */
	qboolean ready;
	qboolean admin;
	struct ghost_s *ghost; /* for ghost codes */
	vec3_t cmd_angles; /* angles sent over in the last command */
	int game_helpchanged;
	int helpchanged;
	qboolean spectator; /* client is a spectator */
} client_respawn_t;

/*
 * CTF menu
 */
typedef struct pmenuhnd_s
{
	struct pmenu_s *entries;
	int cur;
	int num;
	void *arg;
} pmenuhnd_t;

/* this structure is cleared on each
   PutClientInServer(), except for 'client->pers' */
struct gclient_s
{
	/* known to server */
	player_state_t ps; /* communicated by server to clients */
	int ping;

	/* private to game */
	short ps_rrstats[MAX_XSTATS]; /* fast status bar updates */
	client_persistant_t pers;
	client_respawn_t resp;
	pmove_state_t old_pmove; /* for detecting out-of-pmove changes */

	qboolean showscores; /* set layout stat */
	qboolean inmenu; /* in menu */
	pmenuhnd_t *menu; /* current menu */
	qboolean showinventory; /* set layout stat */
	qboolean showhelp;
	qboolean showradar;
	qboolean showhelpicon;

	int ammo_index;

	int hit_marker_damage; /* optech2: what this player's hits did since the last frame went out */

	/* optech2: the compass trail being sent (re-release) */
	vec3_t help_poi_location;
	int help_poi_image;
	qboolean help_draw_points;
	int help_draw_index;
	int help_draw_count;
	float help_draw_time;
	int buttons;
	int oldbuttons;
	int latched_buttons;

	qboolean weapon_thunk;
	float weapon_think_time; /* optech2: when the weapon's next 0.1 s animation frame is due */
	float weapon_fire_finished; /* optech2: weapon busy until this time; after it a press fires at once */

	const gitem_t *newweapon;

	/* sum up damage over an entire frame, so
	   shotgun blasts give a single big kick */
	int damage_armor; /* damage absorbed by armor */
	int damage_parmor; /* damage absorbed by power armor */
	int damage_blood; /* damage taken out of health */
	int damage_knockback; /* impact damage */
	vec3_t damage_from; /* origin for vector calculation */

	float killer_yaw; /* when dead, look at killer */

	weaponstate_t weaponstate;
	vec3_t kick_angles; /* weapon kicks */
	vec3_t kick_origin;
	float v_dmg_roll, v_dmg_pitch, v_dmg_time; /* damage kicks */
	float fall_time, fall_value; /* for view drop on fall */
	float damage_alpha;
	float bonus_alpha;
	vec3_t damage_blend;
	vec3_t v_angle; /* aiming direction */
	float bobtime; /* so off-ground doesn't change it */
	vec3_t oldviewangles;
	vec3_t gun_sway; /* optech2: view turn over 0.1 s, smoothed across server frames, for gun sway */
	vec3_t oldvelocity;

	float next_drown_time;
	int old_waterlevel;
	int breather_sound;

	int machinegun_shots; /* for weapon raising */

	/* animation vars */
	int anim_end;
	int anim_priority;
	qboolean anim_duck;
	qboolean anim_run;

	/* powerup timers */
	float quad_framenum;
	float invincible_framenum;
	float invisible_framenum;
	float breather_framenum;
	float enviro_framenum;

	qboolean grenade_blew_up;
	float grenade_time;
	float quadfire_framenum;
	qboolean trap_blew_up;
	float trap_time;

	int silencer_shots;
	int weapon_sound;

	float pickup_msg_time;

	float flood_locktill; /* locked from talking */
	float flood_when[10]; /* when messages were said */
	int flood_whenhead; /* head pointer for when said */

	float respawn_time; /* can respawn when time > this */
	int coop_respawn_state; /* optech2: why a dead coop player waits (COOP_RESPAWN_) */
	float last_damage_time; /* optech2: hurt recently until this (coop squad respawn) */
	float last_firing_time; /* optech2: fired recently until this (coop squad respawn) */

	edict_t *chase_target; /* player we are chasing */
	qboolean update_chase; /* need to update chase info? */

	void *ctf_grapple; /* entity of grapple */
	int ctf_grapplestate; /* true if pulling */
	float ctf_grapplereleasetime; /* time of grapple release */
	float ctf_regentime; /* regen tech */
	float ctf_techsndtime;
	float ctf_lasttechmsg;
	float menutime; /* time to update menu */
	qboolean menudirty;

	float double_framenum;
	float ir_framenum;
	float nuke_framenum;
	float tracker_pain_framenum;

	edict_t *owned_sphere; /* this points to the player's sphere */

	/* Third person view */
	int chasetoggle;
	edict_t *chasecam;
	edict_t *oldplayer;
	int use;
	int zoom;
	int delayedstart;

	/* sync fog */
	float fog[5];
	height_fog_t heightfog;

	/* ReRelease landmark */
	const char *landmark_name;

	/* optech2: the re-release's free fall: one landing without damage
	   (trigger_safe_fall), and quiet landings until landmark_noise_time */
	qboolean landmark_free_fall;
	float landmark_noise_time;

	/* optech2: the "no crouching" hint on Quake 64 maps: how often it was
	   earned (shown every third try, 4 times at most) and when it may come again */
	int n64_crouch_warn_times;
	float n64_crouch_warning;
};

typedef struct
{
	vec3_t color;
	float density;
	float sky_factor;

	vec3_t color_off;
	float density_off;
	float sky_factor_off;
	/* Kingpin */
	vec3_t altcolor;
	float altdensity;
	/* Anachronox */
	char *afog;
} edictfog_t;

typedef struct
{
	float falloff;
	float density;
	vec3_t start_color;
	float start_dist;
	vec3_t end_color;
	float end_dist;

	float falloff_off;
	float density_off;
	vec3_t start_color_off;
	float start_dist_off;
	vec3_t end_color_off;
	float end_dist_off;
} edicthfog_t;

typedef enum
{
	BMODEL_ANIM_FORWARDS,
	BMODEL_ANIM_BACKWARDS,
	BMODEL_ANIM_RANDOM
} bmodel_animstyle_t;

typedef struct
{
	/* range, inclusive */
	int start, end;
	bmodel_animstyle_t style;
	int speed; /* in milliseconds */
	qboolean nowrap;

	int alt_start, alt_end;
	bmodel_animstyle_t alt_style;
	int alt_speed; /* in milliseconds */
	qboolean alt_nowrap;

	/* game-only */
	bool enabled;
	bool alternate, currently_alternate;
	float next_tick;
} bmodel_anim_t;

/* optech2: an entity's net fields (g_extension.c) */
typedef struct
{
	short health; /* monsters: health, 0 when dead */
	short max_health;
	int light; /* a light clients add on it: NetLight() color and radius, 0 none */
	short layer_frame; /* skeletal models: a second animation's frame (with layer_weight) */
	byte layer_weight; /* how much of it shows, in percent; 0 = none */
	int fx; /* an effect shader on its model: bits 0-7 the effect (1 frozen, 2 burning, 3 shock,
			   4 dissolve, 5 hologram, 6 ghost), 8-15 the amount (0-255); 0 = none */
	int fx_color; /* the effect's colour, 0xRRGGBB; 0 = the effect's own */
} edict_net_t;

struct edict_s
{
	entity_state_t s;
	struct gclient_s *client; /* NULL if not a player the server expects the first part
								 of gclient_s to be a player_state_t but the rest of it is
								 opaque */

	qboolean inuse;
	int linkcount;

	link_t area; /* linked to a division node or leaf */

	int num_clusters; /* if -1, use headnode instead */
	int clusternums[MAX_ENT_CLUSTERS];
	int headnode; /* unused if num_clusters != -1 */
	int areanum, areanum2;

	/* ================================ */

	int svflags;
	vec3_t mins, maxs;
	vec3_t absmin, absmax, size;
	solid_t solid;
	int clipmask;
	edict_t *owner;

	/* Additional state from ReRelease */
	entity_rrstate_t rrs;

	/* DO NOT MODIFY ANYTHING ABOVE THIS, THE SERVER */
	/* EXPECTS THE FIELDS IN THAT ORDER! */

	/* ================================ */

	int movetype;
	int flags;

	char *model;
	float freetime; /* sv.time when the object was freed */

	/* only used locally in game, not by server */
	char *message;
	const char *classname;
	int spawnflags;

	float timestamp;

	float angle; /* set in qe3, -1 = up, -2 = down */
	char *target;
	const char *targetname;
	char *killtarget;
	char *team;
	char *pathtarget;
	char *deathtarget;
	char *healthtarget; /* optech2: re-release, fired as it takes damage (trigger_health_relay) */
	/* optech2: misc_spawn_zone, a box volume that spawns monsters */
	char *zone_monsters; /* the zone's classnames to pick from */
	int zone_total; /* monsters it spawns in all; 0: no end */
	int zone_spawned; /* spawned so far */
	edict_t *spawn_zone; /* a monster: the zone that spawned it */
	char *zone_name; /* optech2: trigger_lua, the name its Lua events carry */
	unsigned int zone_inside; /* optech2: trigger_lua, a bit for each player inside it */
	int map_index; /* optech2: its place in the level's entity text + 1 (0: not from the map), for live editing */
	char *combattarget;
	char *itemtarget; /* extra target string used by dynamic lights */
	edict_t *target_ent;

	float speed, accel, decel;
	vec3_t movedir;
	vec3_t pos1, pos2;

	vec3_t velocity;
	vec3_t avelocity;
	vec3_t push_remainder; /* optech2: part of the last push lost to 1/8 unit rounding, added to the next one */
	int mass;
	float air_finished;
	float gravity; /* per entity gravity multiplier (1.0 is normal) */
	/* use for lowgrav artifact, flares */

	edict_t *goalentity;
	edict_t *movetarget;
	float yaw_speed;
	float ideal_yaw;

	float nextthink;
	void (*prethink)(edict_t *ent);
	void (*think)(edict_t *self);
	void (*blocked)(edict_t *self, edict_t *other);
	void (*touch)(edict_t *self, edict_t *other, const cplane_t *plane,
		const csurface_t *surf);
	void (*use)(edict_t *self, edict_t *other, edict_t *activator);
	void (*pain)(edict_t *self, edict_t *other, float kick, int damage);
	void (*die)(edict_t *self, edict_t *inflictor, edict_t *attacker,
		int damage, const vec3_t point);

	float touch_debounce_time; /* now also used by fixbots for timeouts when getting stuck */
	float pain_debounce_time;
	float damage_debounce_time;
	float fly_sound_debounce_time; /* now also used by insane marines to store pain sound timeout */
	/* and by fixbots for storing object_repair timeout when getting stuck */
	float last_move_time;

	int health;
	int max_health;
	int gib_health;
	int deadflag;

	int phys_body; /* optech2: MOVETYPE_PHYSICS: its body in the engine's physics world */
	vec3_t phys_half; /* optech2: its box, half each way (misc_physics_prop: its "size" key, full size) */
	vec3_t phys_offset; /* optech2: the box's middle from its origin, in its own turn */
	qboolean phys_solid; /* optech2: players and monsters collide with it (props): its bbox follows the box */
	edict_t *phys_launcher; /* optech2: the player whose explosion last threw this prop (Ragdoll Physics) */
	vec3_t phys_launch_origin; /* where it was last frame, since it was thrown */
	float phys_launch_distance; /* how far it has travelled since */
	float phys_launch_time; /* level.time it was thrown */

	float duration;
	vec3_t rotate;
	vec3_t speeds; /* Oblivion: func_rotate_train */

	float show_hostile;
	float powerarmor_time;

	const char *map; /* target_changelevel */

	int viewheight; /* height above origin where eyesight is determined */
	int takedamage;
	int dmg; /* base damage */
	int dmg_range; /* additional damage range */
	vec3_t damage_aim; /* aim for dynamic animation damage */
	gibtype_t gib; /* default gib type */
	const char *gibtype; /* gib value from level entity */
	int radius_dmg;
	float dmg_radius;
	int sounds; /* now also used for player death sound aggregation */
	int count;

	edict_t *chain;
	edict_t *enemy;
	edict_t *oldenemy;
	edict_t *activator;
	edict_t *groundentity;
	int groundentity_linkcount;
	edict_t *teamchain;
	edict_t *teammaster;

	edict_t *mynoise; /* can go in client only */
	edict_t *mynoise2;

	int noise_index;
	int noise_index2;
	float volume;
	float attenuation;

	/* timing variables */
	float wait;
	float delay; /* before firing targets */
	float random;

	float last_sound_time;

	int watertype;
	int waterlevel;

	vec3_t move_origin;
	vec3_t move_angles;

	/* move this to clientinfo? */
	int light_level;

	int style; /* also used as areaportal number */

	const gitem_t *item; /* for bonus items */

	/* common data blocks */
	moveinfo_t moveinfo;
	monsterinfo_t monsterinfo;

	int orders;

	int plat2flags;
	int crosslevel_flags; /* optech2: trigger_relay only fires with these unit flags set (re-release) */
	vec3_t offset;
	vec3_t gravityVector;
	edict_t *bad_area;
	edict_t *hint_chain;
	edict_t *monster_hint_chain;
	edict_t *target_hint_chain;
	int hint_chain_id;
	float lastMoveTime;

	/* Original entity structure, for fiture reparse custom fields */
	const char *ent_str;

	/* Fog stuff */
	edictfog_t fog;
	edicthfog_t heightfog;

	/* Custom On/Off light */
	const char *style_on;
	const char *style_off;

	/* brush model animation */
	bmodel_anim_t bmodel_anim;

	/* Third person view */
	int chasedist1;
	int chasedist2;

	/* jabot */
	ai_handle_t *ai;
	/* AI_CategorizePosition */
	qboolean is_swim;
	qboolean is_step;
	qboolean is_ladder;
	qboolean was_swim;
	qboolean was_step;
	qboolean was_falling;
	int last_node;
	float last_update;

	int hackflags; /* optech2: re-release "hackflags" key (Quake II 64 cameras, monsters) */

	/* optech2: net fields, sent to clients with the entity's state
	   (g_extension.c lists them); set each frame by G_UpdateNetFields */
	edict_net_t net;
};

#define SPHERE_DEFENDER 0x0001
#define SPHERE_HUNTER 0x0002
#define SPHERE_VENGEANCE 0x0004
#define SPHERE_DOPPLEGANGER 0x0100

#define SPHERE_TYPE 0x00FF
#define SPHERE_FLAGS 0xFF00

/* deathmatch games */
#define RDM_TAG 2
#define RDM_DEATHBALL 3

typedef struct dm_game_rs
{
	void (*GameInit)(void);
	void (*PostInitSetup)(void);
	void (*ClientBegin)(edict_t *ent);
	void (*SelectSpawnPoint)(const edict_t *ent, vec3_t origin, vec3_t angles);
	void (*PlayerDeath)(edict_t *targ, edict_t *inflictor, edict_t *attacker);
	void (*Score)(edict_t *attacker, const edict_t *victim, int scoreChange);
	void (*PlayerEffects)(edict_t *ent);
	void (*DogTag)(const edict_t *ent, edict_t *killer, char **pic);
	void (*PlayerDisconnect)(edict_t *ent);
	int (*ChangeDamage)(const edict_t *targ, const edict_t *attacker, int damage, int mod);
	int (*ChangeKnockback)(const edict_t *targ, const edict_t *attacker, int knockback, int mod);
	int (*CheckDMRules)(void);
} dm_game_rt;

extern dm_game_rt DMGame;

void Tag_GameInit(void);
void Tag_PostInitSetup(void);
void Tag_Score(edict_t *attacker, const edict_t *victim, int scoreChange);
void Tag_PlayerEffects(edict_t *ent);
void Tag_DogTag(const edict_t *ent, edict_t *killer, char **pic);
void Tag_PlayerDisconnect(edict_t *self);
int Tag_ChangeDamage(const edict_t *targ, const edict_t *attacker, int damage, int mod);

void DBall_GameInit(void);
void DBall_ClientBegin(edict_t *ent);
void DBall_SelectSpawnPoint(const edict_t *ent, vec3_t origin, vec3_t angles);
int DBall_ChangeKnockback(const edict_t *targ, const edict_t *attacker, int knockback, int mod);
int DBall_ChangeDamage(const edict_t *targ, const edict_t *attacker, int damage, int mod);
void DBall_PostInitSetup(void);
int DBall_CheckDMRules(void);

/*
 * CTF Menu
 */
enum
{
	PMENU_ALIGN_LEFT,
	PMENU_ALIGN_CENTER,
	PMENU_ALIGN_RIGHT
};

typedef void (*SelectFunc_t)(edict_t *ent, pmenuhnd_t *hnd);

typedef struct pmenu_s
{
	char *text;
	int align;
	SelectFunc_t SelectFunc;
} pmenu_t;

pmenuhnd_t *PMenu_Open(edict_t *ent,
	pmenu_t *entries,
	int cur,
	int num,
	void *arg);
void PMenu_Close(edict_t *ent);
void PMenu_UpdateEntry(pmenu_t *entry,
	const char *text,
	int align,
	SelectFunc_t SelectFunc);
void PMenu_Do_Update(edict_t *ent);
void PMenu_Update(edict_t *ent);
void PMenu_Next(edict_t *ent);
void PMenu_Prev(edict_t *ent);
void PMenu_Select(edict_t *ent);

/*
 * CTF specific stuff.
 */

#define CTF_VERSION 1.52
#define CTF_VSTRING2(x) #x
#define CTF_VSTRING(x) CTF_VSTRING2(x)
#define CTF_STRING_VERSION CTF_VSTRING(CTF_VERSION)

#define STAT_CTF_TEAM1_PIC 18
#define STAT_CTF_TEAM1_CAPS 19
#define STAT_CTF_TEAM2_PIC 20
#define STAT_CTF_TEAM2_CAPS 21
#define STAT_CTF_FLAG_PIC 22
#define STAT_CTF_JOINED_TEAM1_PIC 23
#define STAT_CTF_JOINED_TEAM2_PIC 24
#define STAT_CTF_TEAM1_HEADER 25
#define STAT_CTF_TEAM2_HEADER 26
#define STAT_CTF_TECH 27
#define STAT_CTF_ID_VIEW 28
#define STAT_CTF_MATCH 29
#define STAT_CTF_ID_VIEW_COLOR 30
#define STAT_CTF_TEAMINFO 31

/* optech2: weapon and powerup wheel stats, laid out as the re-release
   client game reads them (ammo counts packed 9 bits each, powerup
   counts 2 bits each) */
#define STAT_WEAPONS_OWNED_1 32
#define STAT_WEAPONS_OWNED_2 33
#define STAT_AMMO_INFO_START 34
#define NUM_AMMO_STATS 7
#define STAT_POWERUP_INFO_START 41
#define NUM_POWERUP_STATS 3
#define STAT_ACTIVE_WHEEL_WEAPON 47
#define STAT_HIT_MARKER 50 /* damage the player landed this frame (hit markers) */
#define STAT_HEALTH_BARS 52 /* optech2: re-release boss health bars, a byte each: 7 bits health, 1 bit shown */
#define CONFIG_N64_PHYSICS (CS_GENERAL + 265) /* optech2: "1" = Quake 64 movement (re-release bg_local.h) */
#define CONFIG_HEALTH_BAR_NAME (CS_GENERAL + 266) /* re-release bg_local.h: after the coop respawn strings and N64 physics */
#define STAT_COOP_RESPAWN 48 /* why a dead coop player waits: a configstring */
#define STAT_LIVES 49 /* coop lives + 1, 0 = not shown */

/* optech2: the re-release's coop respawn states, and where their texts go
   (CONFIG_COOP_RESPAWN_STRING: CS_GENERAL + 259, then one per state) */
#define COOP_RESPAWN_NONE 0
#define COOP_RESPAWN_IN_COMBAT 1
#define COOP_RESPAWN_BAD_AREA 2
#define COOP_RESPAWN_BLOCKED 3
#define COOP_RESPAWN_WAITING 4
#define COOP_RESPAWN_NO_LIVES 5
#define CONFIG_COOP_RESPAWN_STRING (CS_GENERAL + 259)
#define COOP_DAMAGE_RESPAWN_TIME 2.0f
#define COOP_DAMAGE_FIRING_TIME 2.5f
#define WHEEL_AMMO_MAX 12 /* ammo counts that fit the ammo stats */
#define WHEEL_POWERUP_MAX 23 /* powerup counts that fit the powerup stats */
#define AMMO_VALUE_INFINITE 511

#define CONFIG_CTF_MATCH (CS_AIRACCEL - 1)
#define CONFIG_CTF_TEAMINFO (CS_AIRACCEL - 2)

typedef enum
{
	CTF_NOTEAM,
	CTF_TEAM1,
	CTF_TEAM2
} ctfteam_t;

typedef enum
{
	CTF_GRAPPLE_STATE_FLY,
	CTF_GRAPPLE_STATE_PULL,
	CTF_GRAPPLE_STATE_HANG
} ctfgrapplestate_t;

typedef struct ghost_s
{
	char netname[16];
	int number;

	/* stats */
	int deaths;
	int kills;
	int caps;
	int basedef;
	int carrierdef;

	int code; /* ghost code */
	int team; /* team */
	int score; /* frags at time of disconnect */
	edict_t *ent;
} ghost_t;

extern cvar_t *ctf;
extern char *ctf_statusbar;

#define CTF_TEAM1_SKIN "ctf_r"
#define CTF_TEAM2_SKIN "ctf_b"

#define DF_CTF_FORCEJOIN 131072
#define DF_ARMOR_PROTECT 262144
#define DF_CTF_NO_TECH 524288

#define CTF_CAPTURE_BONUS 15 /* what you get for capture */
#define CTF_TEAM_BONUS 10 /* what your team gets for capture */
#define CTF_RECOVERY_BONUS 1 /* what you get for recovery */
#define CTF_FLAG_BONUS 0 /* what you get for picking up enemy flag */
#define CTF_FRAG_CARRIER_BONUS 2 /* what you get for fragging enemy flag carrier */
#define CTF_FLAG_RETURN_TIME 40 /* seconds until auto return */

#define CTF_CARRIER_DANGER_PROTECT_BONUS 2 /* bonus for fraggin someone who has recently hurt your flag carrier */
#define CTF_CARRIER_PROTECT_BONUS 1 /* bonus for fraggin someone while either you or your target are near your flag carrier */
#define CTF_FLAG_DEFENSE_BONUS 1 /* bonus for fraggin someone while either you or your target are near your flag */
#define CTF_RETURN_FLAG_ASSIST_BONUS 1 /* awarded for returning a flag that causes a capture to happen almost immediately */
#define CTF_FRAG_CARRIER_ASSIST_BONUS 2 /* award for fragging a flag carrier if a capture happens almost immediately */

#define CTF_TARGET_PROTECT_RADIUS 400 /* the radius around an object being defended where a target will be worth extra frags */
#define CTF_ATTACKER_PROTECT_RADIUS 400 /* the radius around an object being defended where an attacker will get extra frags when making kills */

#define CTF_CARRIER_DANGER_PROTECT_TIMEOUT 8
#define CTF_FRAG_CARRIER_ASSIST_TIMEOUT 10
#define CTF_RETURN_FLAG_ASSIST_TIMEOUT 10

#define CTF_AUTO_FLAG_RETURN_TIMEOUT 30 /* number of seconds before dropped flag auto-returns */

#define CTF_TECH_TIMEOUT 60 /* seconds before techs spawn again */

#define CTF_GRAPPLE_SPEED 650 /* speed of grapple in flight */
#define CTF_GRAPPLE_PULL_SPEED 650 /* speed player is pulled at */

void CTFInit(void);
void CTFSpawn(void);
void CTFPrecache(void);

void SP_info_player_team1(edict_t *self);
void SP_info_player_team2(edict_t *self);

char *CTFTeamName(int team);
char *CTFOtherTeamName(int team);
void CTFAssignSkin(edict_t *ent, const char *s);
void CTFAssignTeam(gclient_t *who);
edict_t *SelectCTFSpawnPoint(const edict_t *ent);
qboolean CTFPickup_Flag(edict_t *ent, edict_t *other);
void CTFDrop_Flag(edict_t *ent, const gitem_t *item);
void CTFEffects(edict_t *player);
void CTFCalcScores(void);
void SetCTFStats(edict_t *ent);
void CTFDeadDropFlag(edict_t *self);
void CTFScoreboardMessage(edict_t *ent, edict_t *killer);
void CTFTeam_f(edict_t *ent);
void CTFID_f(edict_t *ent);
void CTFSay_Team(edict_t *who, char *msg);
void CTFFlagSetup(edict_t *ent);
void CTFResetFlag(int ctf_team);
void CTFFragBonuses(edict_t *targ, edict_t *inflictor, edict_t *attacker);
void CTFCheckHurtCarrier(const edict_t *targ, edict_t *attacker);

/* GRAPPLE */
void CTFWeapon_Grapple(edict_t *ent);
void CTFPlayerResetGrapple(edict_t *ent);
void CTFGrapplePull(edict_t *self);
void CTFResetGrapple(edict_t *self);

/* TECH */
const gitem_t *CTFWhat_Tech(const edict_t *ent);
qboolean CTFPickup_Tech(edict_t *ent, edict_t *other);
void CTFDrop_Tech(edict_t *ent, const gitem_t *item);
void CTFDeadDropTech(edict_t *ent);
void CTFSetupTechSpawn(void);
int CTFApplyResistance(edict_t *ent, int dmg);
int CTFApplyStrength(const edict_t *ent, int dmg);
qboolean CTFApplyStrengthSound(edict_t *ent);
qboolean CTFApplyHaste(const edict_t *ent);
void CTFApplyHasteSound(edict_t *ent);
void CTFApplyRegeneration(edict_t *ent);
qboolean CTFHasRegeneration(const edict_t *ent);
void CTFRespawnTech(edict_t *ent);
void CTFResetTech(void);

void CTFOpenJoinMenu(edict_t *ent);
qboolean CTFStartClient(edict_t *ent);
void CTFVoteYes(edict_t *ent);
void CTFVoteNo(edict_t *ent);
void CTFReady(edict_t *ent);
void CTFNotReady(edict_t *ent);
qboolean CTFNextMap(void);
qboolean CTFMatchSetup(void);
qboolean CTFMatchOn(void);
void CTFGhost(edict_t *ent);
void CTFAdmin(edict_t *ent);
qboolean CTFInMatch(void);
void CTFStats(edict_t *ent);
void CTFWarp(edict_t *ent);
void CTFBoot(edict_t *ent);
void CTFPlayerList(edict_t *ent);

qboolean CTFCheckRules(void);

void SP_misc_ctf_banner(edict_t *ent);
void SP_misc_ctf_small_banner(edict_t *ent);

void Cmd_Chasecam_Check(edict_t *ent);
void ChasecamStart(edict_t *ent);
void ChasecamRemove(edict_t *ent);
void CheckChasecam_Viewent(edict_t *ent);
void ChasecamTrack(edict_t *ent);

void CTFObserver(edict_t *ent);

void SP_trigger_teleport(edict_t *self);
void SP_info_teleport_destination(edict_t *self);

void CTFSetPowerUpEffect(edict_t *ent, int def);

edict_t *Sphere_Spawn(edict_t *owner, int spawnflags);
qboolean Pickup_Adrenaline(edict_t *ent, edict_t *other);
qboolean Pickup_Armor(edict_t *ent, edict_t *other);
qboolean Pickup_Doppleganger(edict_t *ent, edict_t *other);
qboolean Pickup_Health(edict_t *ent, edict_t *other);
qboolean Pickup_Nuke(edict_t *ent, edict_t *other);
qboolean Pickup_PowerArmor(edict_t *ent, edict_t *other);
qboolean Pickup_Sphere(edict_t *ent, edict_t *other);

void CopyToBodyQue(edict_t *ent);
void Use_Plat(edict_t *ent, edict_t *other, edict_t *activator);
void SelectSpawnPoint(const edict_t *ent, vec3_t origin, vec3_t angles);

/* platforms states */
#define STATE_TOP 0
#define STATE_BOTTOM 1
#define STATE_UP 2
#define STATE_DOWN 3
void plat_go_up(edict_t *ent); /* optech2: monsters ride lifts */
void plat_go_down(edict_t *ent);

/*
 * Uncomment for check that exported functions declarations are same as in
 * implementation. (-Wmissing-prototypes )
 *
 */
#if DEBUG
#include "../savegame/savegame.h"
#include "../savegame/tables/gamefunc_decs.h"
#include "../savegame/tables/spawnfunc_decs.h"
#endif

#endif /* GAME_LOCAL_H */
