/*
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
 * optech2: additions a game library offers the engine beyond the game and
 * client game APIs. The library exports
 *
 *   void *OPtech2_GetExtension(const char *name);
 *
 * which returns the extension's struct for a name it knows, or NULL. Each
 * struct starts with its version; the engine checks it before use.
 *
 * =======================================================================
 */

#ifndef COMMON_OPTECH2_EXT_H
#define COMMON_OPTECH2_EXT_H

#include "shared.h"
#include "optech2_path.h"

typedef void *(*OPtech2_GetExtension_t)(const char *name);

/* the game's player movement, used for client prediction so it matches
   the server's movement in that game */
#define OPTECH2_EXT_PMOVE "optech2_pmove"
#define OPTECH2_PMOVE_EXT_VERSION 1

typedef struct
{
	int version; /* OPTECH2_PMOVE_EXT_VERSION */
	int pmove_size; /* sizeof(pmove_t) the game was built with */
	void (*PmoveEx)(pmove_t *pmove, int *origin);
} optech2_pmove_ext_t;

/*
 * Net fields: the game library adds its own fields to every entity's state.
 * Each names a field of the game's edict_t (offset from the edict's start);
 * the engine reads it as each snapshot is built and sends it like the stock
 * fields (deltas, baselines, demos), on our protocol only. Clients read them
 * by name (optech2_fx_import_t NetFieldIndex / EntityNetField). At most
 * OPTECH2_MAX_NETFIELDS fields; small integers cost the least on the wire.
 */
#define OPTECH2_EXT_NETFIELDS "optech2_netfields"
#define OPTECH2_NETFIELDS_EXT_VERSION 1

typedef enum
{
	OPTECH2_NETFIELD_INT8 = 1,
	OPTECH2_NETFIELD_UINT8,
	OPTECH2_NETFIELD_INT16,
	OPTECH2_NETFIELD_UINT16,
	OPTECH2_NETFIELD_INT32,
	OPTECH2_NETFIELD_UINT32,
	OPTECH2_NETFIELD_FLOAT,
	OPTECH2_NETFIELD_NUM_TYPES
} optech2_netfield_type_t;

typedef struct
{
	const char *name; /* up to 31 characters */
	int type; /* optech2_netfield_type_t */
	int offset; /* in the game's edict_t, offsetof(edict_t, ...) */
} optech2_netfield_t;

typedef struct
{
	int version; /* OPTECH2_NETFIELDS_EXT_VERSION */
	int num_fields;
	const optech2_netfield_t *fields;
} optech2_netfields_ext_t;

/* a field's value: i for the integer types, u for UINT32, f for FLOAT */
typedef union
{
	int i;
	unsigned u;
	float f;
} optech2_netvalue_t;

/*
 * Client effects: the game library draws effects the server sends as
 * temporary entities (svc_temp_entity). The engine offers it the calls in
 * optech2_fx_import_t; the library returns optech2_fx_ext_t. A temp entity
 * goes to the library first, so it can add its own types and replace stock
 * ones; types it doesn't handle get the engine's built-in effects.
 */
#define OPTECH2_EXT_FX "optech2_fx"
#define OPTECH2_FX_EXT_VERSION 13 /* optech2: 6 adds ClearModels, 7 AddEntityModels, 8 AddViewWeapon + AddShadowLight, 9 net fields, 10 EntityCount + EntityBox + ProjectToScreen, 11 animation layer in optech2_entity_t, 12 effect shader in optech2_entity_t, 13 WorldVisible */

struct sfx_s;
struct model_s;
struct image_s;

/* a particle: same layout as the engine's cparticle_t. The engine moves it
   (vel, accel) and fades it (alphavel per second) until alpha reaches 0. */
typedef struct optech2_particle_s
{
	struct optech2_particle_s *next; /* engine's list, don't touch */
	float time; /* when it was made (Time()) */
	vec3_t org;
	vec3_t vel;
	vec3_t accel;
	unsigned color; /* 0xAABBGGRR */
	float alpha;
	float alphavel;
} optech2_particle_t;

/* a dynamic light: same layout as the engine's cdlight_t */
typedef struct
{
	int key; /* so entities can reuse the same light */
	vec3_t color;
	vec3_t origin;
	float radius;
	float die; /* Time() in msec when it goes out */
	float decay; /* radius dropped per second */
	float minlight;
} optech2_dlight_t;

/* a model to draw this frame: same layout as the engine's entity_t */
typedef struct
{
	struct model_s *model;
	float angles[3];
	float origin[3]; /* also RF_BEAM's "from" */
	int frame; /* also RF_BEAM's diameter */
	float oldorigin[3]; /* also RF_BEAM's "to" */
	int oldframe;
	float backlerp; /* 0.0 = current, 1.0 = old */
	int skinnum; /* also RF_BEAM's palette index */
	vec3_t scale;
	unsigned rr_mesh;
	int lightstyle;
	float alpha; /* with RF_TRANSLUCENT */
	unsigned color;
	struct image_s *skin; /* NULL: the model's own */
	int flags; /* RF_* */
	/* optech2 (fx extension 11): a second animation for skeletal models,
	   layer_weight 0 = none; layer_joint NULL = the whole body, else that
	   joint and the ones below it */
	int layer_frame, layer_oldframe;
	float layer_backlerp;
	float layer_weight;
	const char *layer_joint;
	/* version 12: an effect shader on the model (entity_t's fx: 0 none, 1 frozen,
	   2 burning, 3 shock, 4 dissolve, 5 hologram, 6 ghost; amount and colour 0 to 1) */
	int fx;
	float fx_amount;
	float fx_color[3];
} optech2_entity_t;

/* an entity with effect flags, for its trail and flying light */
typedef struct
{
	int number;
	unsigned int effects; /* EF_* */
	int renderfx; /* RF_* */
	int frame;
	vec3_t oldorigin; /* where it was drawn the frame before */
	vec3_t origin; /* in/out: where it is drawn now */
	vec3_t angles;
	int trailcount; /* in/out: diminishing trails (gibs, grenades) */
	int fly_stoptime; /* in/out: EF_FLIES */
} optech2_fx_entity_t;

/* an entity from the server, to draw this frame (AddEntityModels). The
   engine has interpolated it already: origin, oldorigin, angles, oldframe
   and backlerp are ready to draw; the rest is its state as sent. */
typedef struct
{
	int number;
	int modelindex, modelindex2, modelindex3, modelindex4;
	int skinnum;
	int frame;
	unsigned int effects; /* EF_* */
	unsigned int rr_effects; /* the re-release's EF_* (flashlight, hologram) */
	int renderfx; /* RF_* */
	float alpha; /* the re-release's s.alpha, 0 = not set */
	vec3_t scale;
	unsigned rr_mesh;
	vec3_t state_angles; /* its angles as sent this frame (spinning lights) */
	int oldframe;
	float backlerp;
	vec3_t origin; /* in/out: where it is drawn; trails and sounds follow */
	vec3_t oldorigin;
	vec3_t angles; /* interpolated */
	qboolean trails; /* out: add its trail and flying light afterwards */
} optech2_fx_entity_model_t;

/* optech2: a re-release shadow light (RF_CASTSHADOW entity + CS_SHADOWLIGHTS
   configstring), to light this frame (AddShadowLight). Renderers have no
   shadow maps yet, so it is drawn as a dynamic light faded by distance. */
typedef struct
{
	int number; /* optech2: its entity */
	vec3_t origin;
	int color; /* optech2: bytes R, G, B in memory order; -1 = white */
	float radius;
	int resolution;
	float intensity;
	float fade_start, fade_end;
	float style_white; /* optech2: its light style's brightness now, 1 with none */
	float coneangle; /* optech2: a spot light if non-zero */
	vec3_t conedirection;
} optech2_fx_shadow_light_t;

/* optech2: our own view weapon, to draw this frame (AddViewWeapon). The engine has
   interpolated it: origin, angles, frame, oldframe and backlerp are ready
   to draw. */
typedef struct
{
	int gunindex; /* optech2: configstring CS_MODELS index of the weapon model, 0 = none */
	struct model_s *model; /* optech2: the model to draw: gunindex's, or the gun_model command's */
	int frame, oldframe;
	float backlerp;
	vec3_t origin; /* optech2: view origin plus the gun offset */
	vec3_t angles;
	float fov; /* optech2: the player state's, before the aspect fix (wide angle: > 90) */
	unsigned int player_effects; /* optech2: EF_* of our player's entity (powerup shells) */
	int player_renderfx; /* optech2: RF_* of our player's entity */
} optech2_fx_view_weapon_t;

/* the client state effects need, for the frame being drawn */
typedef struct
{
	int time; /* client time, msec */
	int servertime; /* time of the current server frame, msec */
	float lerpfrac; /* between the previous and the current server frame */
	int playernum; /* our player's entity number - 1 */
	vec3_t vieworg, v_forward, v_right, v_up;
	vec3_t gunorigin; /* view origin plus the gun offset, for beams from our weapon */
} optech2_fx_state_t;

typedef struct
{
	int version; /* OPTECH2_FX_EXT_VERSION */

	void (*Printf)(const char *fmt, ...);
	void (*Error)(const char *fmt, ...); /* drops to the console */

	/* the rest of the current temp entity message, after its type byte */
	int (*ReadByte)(void);
	int (*ReadShort)(void);
	int (*ReadLong)(void);
	float (*ReadFloat)(void);
	void (*ReadPos)(vec3_t pos); /* a position as the server wrote it (gi.WritePosition) */
	void (*ReadDir)(vec3_t dir); /* a direction (gi.WriteDir) */

	/* client time in msec, and a random number (0..INT_MAX) */
	int (*Time)(void);
	int (*Rand)(void); /* the engine's randk(), not the game's: effects must not move the game's random numbers */

	/* effects. AllocParticle is NULL when the particle list is full;
	   AllocDlight never is (it reuses the oldest light) */
	optech2_particle_t *(*AllocParticle)(void);
	optech2_dlight_t *(*AllocDlight)(int key);

	struct sfx_s *(*RegisterSound)(const char *name);
	void (*StartSound)(const vec3_t origin, int entnum, int channel, struct sfx_s *sfx,
		float volume, float attenuation, float timeofs);

	/* the world only (no entities) */
	trace_t (*Trace)(const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int contentmask);

	void (*GetState)(optech2_fx_state_t *state);
	/* an entity's current position and angles; false: not known */
	qboolean (*EntityState)(int entnum, vec3_t origin, vec3_t angles);
	float (*CvarValue)(const char *name);
	unsigned (*PaletteColor)(byte index); /* the game palette as 0xAABBGGRR */

	struct model_s *(*RegisterModel)(const char *name);
	void (*RegisterPic)(const char *name); /* precache only */
	void (*AddEntity)(const optech2_entity_t *ent); /* this frame only */
	void (*AddLight)(const vec3_t org, float intensity, float r, float g, float b); /* this frame only */

	/* a random step sound for this surface material ("clank", "ladder"...)
	   from player/steps/; NULL when the material has none */
	struct sfx_s *(*FootstepSfx)(const char *material);

	/* version 7: drawing entities (AddEntityModels) */
	struct model_s *(*ModelForIndex)(int index); /* the model of configstring CS_MODELS + index */
	const char *(*ModelName)(int index); /* its name, "" if none */
	qboolean (*ModelBounds)(const char *name, vec3_t mins, vec3_t maxs);
	/* a player's model and skin from its skinnum (client number in the low
	   byte); disguise: the spy skin of its model, if it has one */
	void (*PlayerModel)(int skinnum, qboolean disguise, struct model_s **model, struct image_s **skin);
	/* a player's weapon model: client number in the low byte of skinnum,
	   weapon in the next (cl_vwep off or unknown: the default one) */
	struct model_s *(*PlayerWeaponModel)(int skinnum);
	const char *(*CvarString)(const char *name);

	/* version 9: the server game's net fields (OPTECH2_EXT_NETFIELDS) as the
	   server sent them. NetFieldIndex: the field's index, -1 if the server
	   has none of that name (or uses another protocol). EntityNetField: the
	   field's value in the entity's current and previous state (prev may be
	   NULL); false if the entity or field isn't known */
	int (*NetFieldIndex)(const char *name);
	qboolean (*EntityNetField)(int entnum, int field, optech2_netvalue_t *current, optech2_netvalue_t *prev);

	/* optech2: version 10, for the HUD drawing over entities (health bars).
	   EntityCount: entity numbers below it may be known. EntityBox: an
	   entity in the current server frame, where it is drawn and its box
	   (none for brush models: false). ProjectToScreen: where a world point
	   shows on screen, in pixels; false behind the view */
	int (*EntityCount)(void);
	qboolean (*EntityBox)(int entnum, vec3_t origin, vec3_t mins, vec3_t maxs);
	qboolean (*ProjectToScreen)(const vec3_t point, float *x, float *y);

	/* optech2: version 11. LoadFile: a file of the game's search path
	   (packs and mod folders); its length, -1 if missing. FreeFile frees
	   what it gave */
	int (*LoadFile)(const char *path, void **buffer);
	void (*FreeFile)(void *buffer);

	/* optech2: version 13: true when no map geometry is between the two points
	   (a monster's bar shows only when it can be seen) */
	qboolean (*WorldVisible)(const vec3_t from, const vec3_t to);
} optech2_fx_import_t;

typedef struct
{
	int version; /* OPTECH2_FX_EXT_VERSION */

	/* once, after the library is opened */
	void (*Init)(const optech2_fx_import_t *import);

	/* a temp entity of this type arrived; read its data and return true,
	   or read nothing and return false to leave it to the engine */
	qboolean (*ParseTempEntity)(int type);

	/* a muzzle flash message arrived: kind 1 = svc_muzzleflash (players),
	   2 = svc_muzzleflash2, 3 = svc_muzzleflash3 (monsters). Read it and
	   return true, or read nothing and return false to leave it to the
	   engine */
	qboolean (*ParseMuzzleFlash)(int kind);

	/* an entity with effect flags is drawn this frame: add its trail and
	   flying light and return true, or return false to leave them to the
	   engine */
	qboolean (*EntityTrails)(optech2_fx_entity_t *ent);

	/* an entity's event (EV_FOOTSTEP, EV_ITEM_RESPAWN...) arrived: play it
	   and return true, or return false to leave it to the engine */
	qboolean (*EntityEvent)(int number, int event, const vec3_t origin);

	/* register models and sounds; at each level load, and again after
	   snd_restart (sounds registered before are gone then) */
	void (*RegisterMedia)(void);

	/* add this frame's effects (explosions, beams, lasers...) */
	void (*AddFrameEffects)(void);

	/* forget all effects (level change, disconnect) */
	void (*ClearEffects)(void);

	/* the renderer is going away (vid_restart): drop every model pointer
	   effects hold; they are registered again with RegisterMedia */
	void (*ClearModels)(void);

	/* version 7: draw an entity's models (and shells, linked models, its
	   own lights) and return true; set ent->trails to have its trail
	   added after. Return false to leave the entity to the engine. */
	qboolean (*AddEntityModels)(optech2_fx_entity_model_t *ent);

	/* optech2: version 8: draw our view weapon (and its powerup shell) and return
	   true, or return false to leave it to the engine */
	qboolean (*AddViewWeapon)(const optech2_fx_view_weapon_t *gun);

	/* optech2: version 8: light a shadow light and return true, or return
	   false to leave it to the engine */
	qboolean (*AddShadowLight)(const optech2_fx_shadow_light_t *light);
} optech2_fx_ext_t;

/*
 * Server: engine services for the game library. When the game library is
 * loaded, the server asks it for this extension and hands it the import
 * table; a game library without it just doesn't get them.
 */
#define OPTECH2_EXT_SERVER "optech2_server"
#define OPTECH2_SERVER_EXT_VERSION 7 /* optech2: 3 adds LocalSound, 4 rigid body physics, 5 ModelBounds, 6 WorldText, 7 Explosion */

typedef struct
{
	int version; /* OPTECH2_SERVER_EXT_VERSION */

	/* the re-release's GetPathToGoal: a walking path on the map's navigation
	   mesh (optech2_path.h); true unless the return code is an error */
	int (*GetPathToGoal)(const optech2_path_request_t *request, optech2_path_info_t *info);

	/* the same for a monster of this half width (16 for the player) and
	   height: the engine keeps a mesh for each of a few sizes and uses the
	   smallest the monster fits */
	int (*GetPathToGoalSized)(const optech2_path_request_t *request, optech2_path_info_t *info, float agent_radius,
		float agent_height);

	/* a sound only this player hears, at full volume wherever they are
	   (the re-release's local_sound for its own player) */
	void (*LocalSound)(struct edict_s *player, int soundindex, float volume);

	/* version 4: rigid bodies (Jolt Physics; common/header/physics.h has
	   the details). The engine steps them each server frame before the
	   game's frame, with every player and monster pushing them. Units are
	   Quake units, angles an alias model's (pitch, yaw, roll) in degrees.
	   PhysAddBox: a loose box half_size each way from origin; its body
	   number, 0 if none could be made. PhysGetState: false once the body
	   is gone (a new map, a save loaded: numbers are never reused) */
	int (*PhysAddBox)(const float *origin, const float *angles, const float *half_size, float mass,
		const float *velocity, const float *angular_velocity, float bounce, float friction);
	void (*PhysRemove)(int body);
	int (*PhysGetState)(int body, float *origin, float *angles, float *velocity, int *asleep);
	void (*PhysImpulse)(int body, const float *point, const float *impulse);
	void (*PhysRadialPush)(const float *center, float radius, float strength);
	int (*PhysBodyCount)(void);

	/* version 5: an alias model's bounds (its first frame), loaded if it isn't
	   yet; false for a model the engine can't read. For sizing a rigid body
	   to its model */
	int (*ModelBounds)(const char *name, float *mins, float *maxs);

	/* version 6: text floating at a point in the world (damage numbers,
	   pickups, names, status), drawn by clients on our protocol: style is
	   a name from the built-in styles or worldtext.txt (damage, damage_crit,
	   damage_fire, pickup, status...). player: a client number (0-based)
	   for one player only, -1 for everyone who can see the spot */
	void (*WorldText)(int player, const float *origin, const char *text, const char *style);

	/* version 7: an explosion in a colour (element blasts): type is the
	   temp entity it would be (TE_ROCKET_EXPLOSION, TE_GRENADE_EXPLOSION,
	   TE_EXPLOSION1_NP...), giving its sound and model; color 0xRRGGBB (0:
	   fire's own), scale its size (1 normal). Sent to everyone who can hear
	   it; clients on other protocols get the plain temp entity */
	void (*Explosion)(const float *origin, int type, int color, float scale);
} optech2_server_import_t;

/* The import only grows at its end: a game built for an older version gets
   the table with its own version number (and the fields it knows). */
typedef struct
{
	int version; /* OPTECH2_SERVER_EXT_VERSION, or an older one */
	void (*SetImport)(const optech2_server_import_t *import); /* NULL when the game unloads */
} optech2_server_ext_t;

/*
 * optech2: live editing. The in-game editor changes the running level
 * through the game library: it finds the entity a map entity spawned as,
 * spawns or respawns one from its keys, and removes one. Map entities are
 * numbered by their place in the entity text the level spawned from (after
 * the map's edits file), starting at 0 for the world.
 */
#define OPTECH2_EXT_EDIT "optech2_edit"
#define OPTECH2_EDIT_EXT_VERSION 1

typedef struct
{
	int version; /* OPTECH2_EDIT_EXT_VERSION */

	/* the edict number map entity map_index spawned as, -1 if none is left
	   (inhibited, freed, killed and removed) */
	int (*SpawnedEntity)(int map_index);

	/* spawns an entity from key / value text ({ "classname" "..." ... }),
	   first freeing edict replace (-1: none); map_index is remembered for
	   SpawnedEntity (-1: an entity the editor added). Returns the new edict
	   number, -1 when it didn't spawn (unknown class, not in this skill). */
	int (*SpawnEntity)(const char *entity_text, int replace, int map_index);

	/* frees an edict the editor deleted (never the world or a player) */
	void (*RemoveEntity)(int edict);
} optech2_edit_ext_t;

#endif
