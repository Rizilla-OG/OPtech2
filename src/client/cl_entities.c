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
 * This file implements all static entities at client site.
 *
 * =======================================================================
 */

#include <math.h>
#include "editor/editor.h" /* optech2 */
#include "header/client.h"

extern cvar_t *hand; /* optech2: which side the view weapon is on */
#include "../common/header/cmodel.h"

/* skip lerping the first server frames after client receives it
 * avoids lerping toggled lasers
 * and fixes lerp-spamming with xatrix monster lasers
 * they spawn short-lived lasers repeatedly
 */
#define LASERLERP_NSKIPS 2

/*
 * optech2: how far (0..1) an entity is through its last change.
 * The change happened in the server frame valid at changeTime and is
 * spread over lerpMsec, starting where plain lerp would start (one
 * server frame earlier). With lerpMsec of one server frame this is
 * exactly cl.lerpfrac.
 */
static float
CL_EntityLerpFraction(int changeTime, int lerpMsec)
{
	float startTime = changeTime - 1000.0f / cl.tickrate;
	float fraction;

	if (lerpMsec <= 0)
	{
		return 1.0f;
	}

	fraction = (cl.time - startTime) / lerpMsec;

	return Q_clamp(fraction, 0.0f, 1.0f);
}

/*
 * optech2: the particle trails and flying lights of an entity's effect flags
 * (rocket, blaster, gib, grenade, flies, BFG, flags, tracker...), moved out
 * of CL_AddPacketEntities so the game library can draw them instead.
 */
static void
CL_EntityTrails(centity_t *cent, const entity_xstate_t *s1, unsigned int effects, entity_t *ent)
{
	/* add automatic particle trails */
	if ((effects & ~EF_ROTATE))
	{
		if (effects & EF_ROCKET)
		{
			CL_RocketTrail(cent->lerp_origin, ent->origin, cent);

			if (cl_r1q2_lightstyle->value)
			{
				V_AddLight(ent->origin, 200, 1, 0.23f, 0);
			}
			else
			{
				V_AddLight(ent->origin, 200, 1, 1, 0);
			}
		}

		/* Do not reorder EF_BLASTER and EF_HYPERBLASTER.
		   EF_BLASTER | EF_TRACKER is a special case for
		   EF_BLASTER2 */
		else if (effects & EF_BLASTER)
		{
			if (effects & EF_TRACKER)
			{
				CL_BlasterTrail2(cent->lerp_origin, ent->origin);
				V_AddLight(ent->origin, 200, 0, 1, 0);
			}
			else
			{
				CL_BlasterTrail(cent->lerp_origin, ent->origin);
				V_AddLight(ent->origin, 200, 1, 1, 0);
			}
		}
		else if (effects & EF_HYPERBLASTER)
		{
			if (effects & EF_TRACKER)
			{
				V_AddLight(ent->origin, 200, 0, 1, 0);
			}
			else
			{
				V_AddLight(ent->origin, 200, 1, 1, 0);
			}
		}
		else if (effects & EF_GIB)
		{
			CL_DiminishingTrail(cent->lerp_origin, ent->origin,
				cent, effects);
		}
		else if (effects & EF_GRENADE)
		{
			CL_DiminishingTrail(cent->lerp_origin, ent->origin,
				cent, effects);
		}
		else if (effects & EF_FLIES)
		{
			CL_FlyEffect(cent, ent->origin);
		}
		else if (effects & EF_BFG)
		{
			static const int bfg_lightramp[6] = {300, 400, 600, 300, 150, 75};
			static int bfg_lightramp_max = (int)ARRLEN(bfg_lightramp);
			int i;

			if (effects & EF_ANIM_ALLFAST)
			{
				CL_BfgParticles(ent);
				i = 200;
			}
			else
			{
				if (s1->frame >= 0 && s1->frame < bfg_lightramp_max)
				{
					i = bfg_lightramp[s1->frame];
				}
				else
				{
					i = bfg_lightramp[0];
				}
			}

			V_AddLight(ent->origin, i, 0, 1, 0);
		}
		else if (effects & EF_TRAP)
		{
			int i;

			ent->origin[2] += 32;
			CL_TrapParticles(ent);
			i = (randk() % 100) + 100;
			V_AddLight(ent->origin, i, 1, 0.8f, 0.1f);
		}
		else if (effects & EF_FLAG1)
		{
			CL_FlagTrail(cent->lerp_origin, ent->origin, 0xff0000ff);
			V_AddLight(ent->origin, 225, 1, 0.1f, 0.1f);
		}
		else if (effects & EF_FLAG2)
		{
			CL_FlagTrail(cent->lerp_origin, ent->origin, 0xff7f672f);
			V_AddLight(ent->origin, 225, 0.1f, 0.1f, 1);
		}
		else if (effects & EF_TAGTRAIL)
		{
			CL_TagTrail(cent->lerp_origin, ent->origin, 0xff27ffff);
			V_AddLight(ent->origin, 225, 1.0, 1.0, 0.0);
		}
		else if (effects & EF_TRACKERTRAIL)
		{
			if (effects & EF_TRACKER)
			{
				float intensity;

				intensity = 50 + (500 * ((float)sin(cl.time / 500.0f) + 1.0f));
				V_AddLight(ent->origin, intensity, -1.0, -1.0, -1.0);
			}
			else
			{
				CL_Tracker_Shell(cent->lerp_origin);
				V_AddLight(ent->origin, 155, -1.0, -1.0, -1.0);
			}
		}
		else if (effects & EF_TRACKER)
		{
			CL_TrackerTrail(cent->lerp_origin, ent->origin, 0xff000000);
			V_AddLight(ent->origin, 200, -1, -1, -1);
		}
		else if (effects & EF_IONRIPPER)
		{
			CL_IonripperTrail(cent->lerp_origin, ent->origin);
			V_AddLight(ent->origin, 100, 1, 0.5, 0.5);
		}
		else if (effects & EF_BLUEHYPERBLASTER)
		{
			V_AddLight(ent->origin, 200, 0, 0, 1);
		}
		else if (effects & EF_PLASMA)
		{
			if (effects & EF_ANIM_ALLFAST)
			{
				CL_BlasterTrail(cent->lerp_origin, ent->origin);
			}

			V_AddLight(ent->origin, 130, 1, 0.5, 0.5);
		}
	}
}

/* optech2: a beam with a real model (the re-release parasite's proboscis,
   the shambler's lightning) is that model laid end to end from start to end,
   as the temp entity beams are; laser beams carry the world's model (1) */
static void
CL_AddModelBeam(struct model_s *model, const char *model_name, const vec3_t start, const vec3_t end)
{
	const qboolean lightning = model_name && strstr(model_name, "lightning") != NULL;
	const float model_length = lightning ? 35.0f : 30.0f;
	vec3_t direction, at;
	float distance, pitch, yaw, steps, step;
	entity_t ent;

	VectorSubtract(end, start, direction);
	distance = VectorNormalize(direction);

	if (distance < 1.0f)
	{
		return;
	}

	yaw = (direction[0] || direction[1]) ? (float)(atan2(direction[1], direction[0]) * 180.0 / M_PI) : 0.0f;
	pitch = (float)(atan2(direction[2], sqrt(direction[0] * direction[0] + direction[1] * direction[1])) * -180.0 / M_PI);

	if (yaw < 0)
	{
		yaw += 360;
	}

	if (pitch < 0)
	{
		pitch += 360;
	}

	steps = (float)ceil(distance / model_length);
	step = (steps > 1) ? (distance - model_length) / (steps - 1) : 0;
	VectorCopy(start, at);
	memset(&ent, 0, sizeof(ent));
	ent.model = model;

	while (distance > 0)
	{
		VectorCopy(at, ent.origin);
		ent.angles[0] = lightning ? -pitch : pitch;
		ent.angles[1] = lightning ? yaw + 180.0f : yaw;
		ent.angles[2] = (float)(randk() % 360);
		V_AddEntity(&ent);
		VectorMA(at, step, direction, at);
		distance -= model_length;
	}
}

/* optech2: effects a mod defines (effects.txt in its folder, numbers 32 to
   255): a built-in look with its own colour and tuning, a line each:

	 // number  name  look  red green blue  speed  size  rim  see_through
	 32  plasma_burn  burning  0.3 0.6 1  2  1.5  1.3  0

   look: frozen, burning, shock, dissolve, hologram, ghost, glow, shield,
   shield_break or paint (or its number); the colour (0 to 1) is used when
   the game sends no fx_color; speed, size (of its pattern) and rim (glow at
   the edges) scale the look, 1 as built; see_through 0 to 1 how much of the
   model shows through at full strength (0: the look's own). Read when the
   game folder changes. */
#define FX_RECIPE_FIRST 32
#define FX_RECIPE_LAST 255

typedef struct
{
	qboolean defined;
	char name[32];
	int look;
	float color[3];
	float shape[3];
	float see_through;
} fx_recipe_t;

static fx_recipe_t fx_recipes[FX_RECIPE_LAST + 1];
static char fx_recipes_gamedir[MAX_OSPATH];

static int
CL_FxLookByName(const char *name)
{
	static const char *const looks[] = {"", "frozen", "burning", "shock", "dissolve", "hologram", "ghost", "glow",
		"shield", "shield_break", "paint"};
	int i;

	for (i = 1; i < (int)(sizeof(looks) / sizeof(looks[0])); i++)
	{
		if (!Q_stricmp(name, looks[i]))
		{
			return i;
		}
	}

	i = atoi(name);
	return ((i >= 1) && (i <= 10)) ? i : 0;
}

/* effects.txt, read again when the game folder changes */
static void
CL_FxLoadRecipes(void)
{
	char *buffer, *text, *line, *next;
	int length;

	if (!strcmp(fx_recipes_gamedir, FS_Gamedir()))
	{
		return;
	}

	Q_strlcpy(fx_recipes_gamedir, FS_Gamedir(), sizeof(fx_recipes_gamedir));
	memset(fx_recipes, 0, sizeof(fx_recipes));
	length = FS_LoadFile("effects.txt", (void **)&buffer);

	if ((length <= 0) || !buffer)
	{
		return;
	}

	text = Z_Malloc(length + 1);
	memcpy(text, buffer, length);
	text[length] = '\0';
	FS_FreeFile(buffer);

	for (line = text; line && *line; line = next)
	{
		fx_recipe_t recipe = {0};
		char look[32];
		int number, fields;

		next = strchr(line, '\n');

		if (next)
		{
			*next++ = '\0';
		}

		if (strstr(line, "//"))
		{
			*strstr(line, "//") = '\0';
		}

		fields = sscanf(line, "%d %31s %31s %f %f %f %f %f %f %f", &number, recipe.name, look, &recipe.color[0],
			&recipe.color[1], &recipe.color[2], &recipe.shape[0], &recipe.shape[1], &recipe.shape[2],
			&recipe.see_through);

		if (fields < 6)
		{
			if (fields >= 1)
			{
				/* a line that starts like an effect but isn't one: say so, a blank or comment line is fine */
				Com_Printf("effects.txt: line \"%s\" needs: number name look red green blue [speed size rim "
						   "see_through]\n",
					line);
			}

			continue;
		}

		recipe.look = CL_FxLookByName(look);

		if ((number < FX_RECIPE_FIRST) || (number > FX_RECIPE_LAST) || !recipe.look)
		{
			Com_Printf("effects.txt: \"%s\" needs a number from %d to %d and a known look\n", recipe.name,
				FX_RECIPE_FIRST, FX_RECIPE_LAST);
			continue;
		}

		/* 0 or missing: as built */
		recipe.shape[0] = Q_clamp(recipe.shape[0], 0.0f, 20.0f);
		recipe.shape[1] = Q_clamp(recipe.shape[1], 0.0f, 20.0f);
		recipe.shape[2] = Q_clamp(recipe.shape[2], 0.0f, 20.0f);
		recipe.see_through = Q_clamp(recipe.see_through, 0.0f, 1.0f);
		recipe.defined = true;
		fx_recipes[number] = recipe;
	}

	Z_Free(text);
}

/* optech2: the effect shader a game put on an entity: its "fx" net field
   (bits 0-7 the effect: 1 frozen, 2 burning, 3 shock, 4 dissolve,
   5 hologram, 6 ghost, 7 glow, 8 shield, 9 shield break, 10 paint; bits 8-15 the amount, 0-255; bit 16 seen
   through walls) and "fx_color" (0xRRGGBB; 0: the effect's own colour).
   Hologram and ghost are drawn see-through; seen through walls adds a
   faint glowing copy drawn in front of the world. A server without the
   fields leaves entities as they are. */
void
CL_EntityFx(const entity_xstate_t *s1, entity_t *ent)
{
	static const float own_colors[11][3] = {
		{0.0f, 0.0f, 0.0f}, {0.7f, 0.9f, 1.0f}, {1.0f, 0.45f, 0.1f}, {0.55f, 0.75f, 1.0f},
		{1.0f, 0.5f, 0.1f}, {0.2f, 0.9f, 1.0f}, {0.8f, 0.9f, 1.0f}, {1.0f, 0.95f, 0.7f},
		{0.35f, 0.65f, 1.0f}, {0.6f, 0.85f, 1.0f}, {1.0f, 1.0f, 1.0f}};
	int fx_field = -1, color_field = -1, i, packed, id;
	unsigned color;
	const fx_recipe_t *recipe;

	for (i = 0; i < cl.num_netfields; i++)
	{
		if (!strcmp(cl.netfield_names[i], "fx"))
		{
			fx_field = i;
		}
		else if (!strcmp(cl.netfield_names[i], "fx_color"))
		{
			color_field = i;
		}
	}

	if (fx_field < 0)
	{
		return;
	}

	packed = s1->netfields[fx_field];
	id = packed & 255;
	recipe = NULL;

	/* a mod's own effect (effects.txt): its look, colour and tuning */
	if (id >= FX_RECIPE_FIRST)
	{
		CL_FxLoadRecipes();

		if (!fx_recipes[id].defined)
		{
			return;
		}

		recipe = &fx_recipes[id];
		id = recipe->look;
	}

	if ((id < 1) || (id > 10))
	{
		return;
	}

	ent->fx = id;
	ent->fx_amount = ((packed >> 8) & 255) / 255.0f;
	color = (color_field >= 0) ? (unsigned)s1->netfields[color_field] : 0;

	if (recipe)
	{
		VectorCopy(recipe->shape, ent->fx_shape);
	}
	else
	{
		VectorClear(ent->fx_shape);
	}

	if (color)
	{
		ent->fx_color[0] = ((color >> 16) & 255) / 255.0f;
		ent->fx_color[1] = ((color >> 8) & 255) / 255.0f;
		ent->fx_color[2] = (color & 255) / 255.0f;
	}
	else
	{
		if (recipe)
		{
			VectorCopy(recipe->color, ent->fx_color);
		}
		else
		{
			VectorCopy(own_colors[id], ent->fx_color);
		}
	}

	if ((recipe && (recipe->see_through > 0.0f)) || (id == 5) || (id == 6))
	{
		/* how much of the model stays at full strength: the recipe's, or the look's own */
		const float see_through = (recipe && (recipe->see_through > 0.0f)) ? 1.0f - recipe->see_through : (id == 5) ? 0.55f
																													: 0.45f;

		ent->flags |= RF_TRANSLUCENT;
		ent->alpha = 1.0f - ent->fx_amount * (1.0f - see_through);
	}

	/* shield and shield break: a bubble floating just off the body (drawn as
	   a shell, which the renderers push out along the normals); the body
	   itself stays plain */
	if (((id == 8) || (id == 9)) &&
		!(ent->flags & (RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE | RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM)))
	{
		entity_t bubble = *ent;

		bubble.flags |= RF_SHELL_BLUE | RF_TRANSLUCENT;
		bubble.alpha = 0.75f;
		V_AddEntity(&bubble);

		ent->fx = 0;
		ent->fx_amount = 0.0f;
	}

	/* seen through walls: a faint glowing copy over the world (once: the copy
	   itself goes in without this) */
	if (packed & (1 << 16))
	{
		entity_t xray = *ent;

		xray.flags |= RF_DEPTHHACK | RF_TRANSLUCENT;
		xray.alpha = 0.3f;
		xray.fx = 7;
		xray.fx_amount = 1.0f;
		V_AddEntity(&xray);
	}
}

static void
CL_AddPacketEntities(const frame_t *frame)
{
	static const cvar_t *game = NULL;
	float autorotate, autobob;
	int autoanim;
	int pnum;

	/* To distinguish baseq2, xatrix and rogue. */
	if (game == NULL)
	{
		game = Cvar_Get("game", "", CVAR_LATCH | CVAR_SERVERINFO);
	}

	/* bonus items rotate at a fixed rate */
	autorotate = anglemod(cl.time * 0.1f);

	/* brush models can auto animate their frames */
	autoanim = 2 * cl.time / 1000;
	autobob = 5 * sinf(cl.time / 400.0f);

	for (pnum = 0; pnum < frame->num_entities; pnum++)
	{
		unsigned int effects, renderfx, rr_effects;
		float moveLerp, animLerp; /* optech2: per-entity lerp fractions */
		entity_xstate_t *s1;
		entity_t ent = {0};
		clientinfo_t *ci;
		centity_t *cent;

		s1 = &cl_parse_entities[(frame->parse_entities +
									pnum) &
								(MAX_PARSE_ENTITIES - 1)];

		if ((s1->number < 0) || (s1->number >= cl_numentities))
		{
			continue;
		}

		/* optech2: motion vector ids for its models (numbers past MAX_EDICTS get none) */
		V_MotionEntity((s1->number < MAX_EDICTS) ? s1->number + 1 : 0);

		/* handled elsewhere */
		if (s1->renderfx & RF_CASTSHADOW)
		{
			continue;
		}

		cent = &cl_entities[s1->number];

		effects = s1->effects;
		rr_effects = s1->rr_effects;
		renderfx = s1->renderfx;
		ent.rr_mesh = s1->rr_mesh;

		/* set frame */
		if (effects & EF_ANIM01)
		{
			ent.frame = autoanim & 1;
		}

		else if (effects & EF_ANIM23)
		{
			ent.frame = 2 + (autoanim & 1);
		}

		else if (effects & EF_ANIM_ALL)
		{
			ent.frame = autoanim;
		}

		else if (effects & EF_ANIM_ALLFAST)
		{
			ent.frame = cl.time / 100;
		}

		else
		{
			ent.frame = s1->frame;
		}

		/* quad and pent can do different things on client */
		if (effects & EF_PENT)
		{
			effects &= ~EF_PENT;
			effects |= EF_COLOR_SHELL;
			renderfx |= RF_SHELL_RED;
		}

		if (effects & EF_QUAD)
		{
			effects &= ~EF_QUAD;
			effects |= EF_COLOR_SHELL;
			renderfx |= RF_SHELL_BLUE;
		}

		if (effects & EF_DOUBLE)
		{
			effects &= ~EF_DOUBLE;
			effects |= EF_COLOR_SHELL;
			renderfx |= RF_SHELL_DOUBLE;
		}

		if (effects & EF_HALF_DAMAGE)
		{
			effects &= ~EF_HALF_DAMAGE;
			effects |= EF_COLOR_SHELL;
			renderfx |= RF_SHELL_HALF_DAM;
		}

		/* optech2: a beam has no model to put a shell around (q2arpg's
		   elemental tracers come with one; drawn, it filled the view) */
		if (renderfx & RF_BEAM)
		{
			effects &= ~EF_COLOR_SHELL;
			renderfx &= ~(RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE |
						  RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM);
		}

		/* optech2: each entity has its own lerp fractions, see CL_EntityLerpFraction */
		moveLerp = CL_EntityLerpFraction(cent->move_change_time, cent->move_lerp_msec);
		animLerp = CL_EntityLerpFraction(cent->anim_change_time, cent->anim_lerp_msec);

		ent.oldframe = cent->anim_prev_frame;
		ent.backlerp = 1.0f - animLerp;

		if ((renderfx & RF_BEAM) &&
			(cl.frame.serverframe - cent->serverframe_created) >= LASERLERP_NSKIPS)
		{
			int i;

			for (i = 0; i < 3; i++)
			{
				ent.origin[i] = cent->prev.origin[i] + (moveLerp *
														   (cent->current.origin[i] - cent->prev.origin[i]));
				ent.oldorigin[i] = cent->prev.old_origin[i] + (moveLerp *
																  (cent->current.old_origin[i] - cent->prev.old_origin[i]));
			}
		}
		else if (renderfx & (RF_BEAM | RF_FRAMELERP))
		{
			/* step origin discretely, because the
			   frames do the animation properly */
			VectorCopy(cent->current.origin, ent.origin);
			VectorCopy(cent->current.old_origin, ent.oldorigin);
		}
		else if (renderfx & RF_NO_ORIGIN_LERP)
		{
			/* optech2: the game moved it in one go (a re-release game's
			   teleport or snap): no sliding there */
			VectorCopy(cent->current.origin, ent.origin);
			VectorCopy(cent->current.origin, ent.oldorigin);
		}
		else
		{
			int i;

			/* interpolate origin */
			for (i = 0; i < 3; i++)
			{
				ent.origin[i] = ent.oldorigin[i] = cent->prev.origin[i] + moveLerp *
																			  (cent->current.origin[i] - cent->prev.origin[i]);
			}
		}

		/* optech2: the game library draws the entity's models when it can
		   (shells, translucency, rotation, linked models); it gets the
		   interpolated origin and angles and the state as sent */
		{
			qboolean trails;
			int i;

			for (i = 0; i < 3; i++)
			{
				ent.angles[i] = LerpAngle(cent->prev.angles[i], cent->current.angles[i], moveLerp);
			}

			if (CL_CGame_EntityModels(s1, s1->effects, &ent, &trails))
			{
				if (trails)
				{
					if (!CL_CGame_EntityTrails(cent, s1, effects, &ent))
					{
						CL_EntityTrails(cent, s1, effects, &ent);
					}
				}

				/* optech2: kept current for flares and beams too, as the engine's path does */
				VectorCopy(ent.origin, cent->lerp_origin);

				continue;
			}
		}

		if (effects & EF_BOB)
		{
			ent.origin[2] += autobob;
			ent.oldorigin[2] += autobob;
		}

		if (renderfx & RF_FLARE)
		{
			float fade_start, fade_end, d;
			vec3_t dist;

			fade_start = s1->modelindex2;
			fade_end = s1->modelindex3;
			VectorSubtract(cl.refdef.vieworg, ent.origin, dist);
			d = VectorLength(dist);
			if (d < fade_start)
			{
				continue;
			}

			if (d > fade_end)
			{
				ent.alpha = 1;
			}
			else
			{
				ent.alpha = (d - fade_start) / (fade_end - fade_start);
			}

			ent.model = NULL;
			if (renderfx & RF_CUSTOMSKIN &&
				(unsigned)s1->modelindex < MAX_MODELS)
			{
				ent.model = cl.model_draw[s1->modelindex];
			}

			if (!ent.model)
			{
				ent.model = R_RegisterModel("misc/flare.tga");
			}

			ent.flags = renderfx | RF_TRANSLUCENT;
			ent.color = BigLong(s1->skinnum) & 0xFFFFFFFF;
			VectorCopy(s1->scale, ent.scale);

			V_AddEntity(&ent);
			VectorCopy(ent.origin, cent->lerp_origin);

			continue;
		}

		if (renderfx & RF_CUSTOM_LIGHT)
		{
			int color;

			if (!s1->skinnum)
			{
				color = -1;
			}
			else
			{
				color = BigLong(s1->skinnum);
			}

			/* optech2: unsigned bytes, or channels over 127 went negative */
			V_AddLight(ent.origin, DLIGHT_CUTOFF + s1->frame,
				((unsigned char *)&color)[0] / 255.0f,
				((unsigned char *)&color)[1] / 255.0f,
				((unsigned char *)&color)[2] / 255.0f);

			continue;
		}

		/* optech2: a beam with a model of its own is a chain of it */
		if ((renderfx & RF_BEAM) && (s1->modelindex > 1) && cl.model_draw[s1->modelindex])
		{
			CL_AddModelBeam(cl.model_draw[s1->modelindex], cl.configstrings[CS_MODELS + s1->modelindex],
				ent.origin, ent.oldorigin);
			continue;
		}

		/* tweak the color of beams */
		if (renderfx & RF_BEAM)
		{
			/* optech2: a beam starting at our own eye (a re-release game's
			   hitscan tracer starts where the shot does, just under the
			   view) comes out of the view weapon's muzzle instead */
			{
				vec3_t from_eye;

				VectorSubtract(ent.origin, cl.refdef.vieworg, from_eye);

				if (VectorLength(from_eye) < 16.0f)
				{
					float side = (hand->value == 1) ? -7.0f : (hand->value == 2) ? 0.0f
																				 : 7.0f;

					VectorMA(cl.refdef.vieworg, 16.0f, cl.v_forward, ent.origin);
					VectorMA(ent.origin, side, cl.v_right, ent.origin);
					VectorMA(ent.origin, -8.0f, cl.v_up, ent.origin);
				}
			}

			ent.alpha = Q_clamp(cl_laseralpha->value, 0.0f, 1.0f);

			/* the four beam colors are encoded in 32 bits of skinnum (hack) */
			ent.skinnum = (s1->skinnum >> ((randk() % 4) * 8)) & 0xff;
			ent.model = NULL;
		}
		else
		{
			/* set skin */
			if (s1->modelindex == CUSTOM_PLAYER_MODEL)
			{
				/* use custom player skin */
				ent.skinnum = 0;
				ci = &cl.clientinfo[s1->skinnum & 0xff];
				ent.skin = ci->skin;
				ent.model = ci->model;

				if (!ent.skin || !ent.model)
				{
					ent.skin = cl.baseclientinfo.skin;
					ent.model = cl.baseclientinfo.model;
				}

				if (renderfx & RF_USE_DISGUISE)
				{
					if (ent.skin != NULL)
					{
						if (!strncmp((char *)ent.skin, "players/male", 12))
						{
							ent.skin = R_RegisterSkin("players/male/disguise.pcx");
							ent.model = R_RegisterModel("players/male/tris.md2");
						}
						else if (!strncmp((char *)ent.skin, "players/female", 14))
						{
							ent.skin = R_RegisterSkin("players/female/disguise.pcx");
							ent.model = R_RegisterModel("players/female/tris.md2");
						}
						else if (!strncmp((char *)ent.skin, "players/cyborg", 14))
						{
							ent.skin = R_RegisterSkin("players/cyborg/disguise.pcx");
							ent.model = R_RegisterModel("players/cyborg/tris.md2");
						}
					}
				}
			}
			else
			{
				ent.skinnum = s1->skinnum;
				ent.skin = NULL;
				ent.model = cl.model_draw[s1->modelindex];
			}

			/* store scale */
			VectorCopy(s1->scale, ent.scale);
		}

		/* only used for black hole model right now */
		if (renderfx & RF_TRANSLUCENT && !(renderfx & RF_BEAM))
		{
			ent.alpha = 0.70f;
		}

		/* render effects (fullbright, translucent, etc) */
		if ((effects & EF_COLOR_SHELL))
		{
			ent.flags = 0; /* renderfx go on color shell entity */
		}
		else
		{
			ent.flags = renderfx;
		}

		/* calculate angles */
		if (effects & EF_ROTATE)
		{
			/* some bonus items auto-rotate */
			ent.angles[0] = 0;
			ent.angles[1] = autorotate;
			ent.angles[2] = 0;
		}
		else if (effects & EF_SPINNINGLIGHTS)
		{
			ent.angles[0] = 0;
			ent.angles[1] = anglemod(cl.time / 2) + s1->angles[1];
			ent.angles[2] = 180;
			{
				vec3_t forward;
				vec3_t start;

				AngleVectors(ent.angles, forward, NULL, NULL);
				VectorMA(ent.origin, 64, forward, start);
				V_AddLight(start, 100, 1, 0, 0);
			}
		}
		else
		{
			int i;

			/* interpolate angles */
			for (i = 0; i < 3; i++)
			{
				float a1, a2;

				a1 = cent->current.angles[i];
				a2 = cent->prev.angles[i];
				ent.angles[i] = LerpAngle(a2, a1, moveLerp);
			}
		}

		if (rr_effects & EF_FLASHLIGHT)
		{
			vec3_t forward, start, end, diff, pos;
			vec3_t mins = {-1, -1, -1}, maxs = {1, 1, 1};
			trace_t trace;
			int len = 0, i;
			float step;

			AngleVectors(ent.angles, forward, NULL, NULL);
			VectorMA(ent.origin, 256, forward, end);
			VectorCopy(ent.origin, start);
			/* search light end point */
			trace = CM_BoxTrace(start, end, mins, maxs, 0, MASK_SHOT);
			/* step back little bit, for cover nearest surfaces */
			VectorSubtract(trace.endpos, ent.origin, diff);
			len = VectorNormalize(diff);
			/* get light steps */
			step = (float)len / 16;
			for (i = 0; i < 3; i++)
			{
				diff[i] *= step;
			}

			/* place only 16 lights in row max */
			if (len > 16)
			{
				len = 16;
			}

			VectorCopy(trace.endpos, pos);
			/* Add light trace */
			for (i = 0; i < len; i++)
			{
				/* create light */
				V_AddLight(pos, 128 * (len - i) / len + 64, 1, 1, 1);
				VectorSubtract(pos, diff, pos);
			}
		}

		if (s1->number == cl.playernum + 1)
		{
			ent.flags |= RF_VIEWERMODEL;

			if (effects & EF_FLAG1)
			{
				V_AddLight(ent.origin, 225, 1.0f, 0.1f, 0.1f);
			}

			else if (effects & EF_FLAG2)
			{
				V_AddLight(ent.origin, 225, 0.1f, 0.1f, 1.0f);
			}

			else if (effects & EF_TAGTRAIL)
			{
				V_AddLight(ent.origin, 225, 1.0f, 1.0f, 0.0f);
			}

			else if (effects & EF_TRACKERTRAIL)
			{
				V_AddLight(ent.origin, 225, -1.0f, -1.0f, -1.0f);
			}

			continue;
		}

		/* if set to invisible, skip */
		if (!s1->modelindex)
		{
			continue;
		}

		if (effects & EF_BFG)
		{
			ent.flags |= RF_TRANSLUCENT;
			ent.alpha = 0.30f;
		}

		/* optech2: an entity's own alpha (re-release s.alpha: fades,
		   teleports out); 0 means not set */
		if ((s1->rr_alpha > 0) && (s1->rr_alpha < 1))
		{
			ent.flags |= RF_TRANSLUCENT;
			ent.alpha = s1->rr_alpha;
		}

		if (rr_effects & EF_HOLOGRAM)
		{
			ent.flags |= RF_TRANSLUCENT;
			ent.alpha = s1->rr_alpha;
		}

		if (effects & EF_PLASMA)
		{
			ent.flags |= RF_TRANSLUCENT;
			ent.alpha = 0.6f;
		}

		if (effects & EF_SPHERETRANS)
		{
			ent.flags |= RF_TRANSLUCENT;

			if (effects & EF_TRACKERTRAIL)
			{
				ent.alpha = 0.6f;
			}

			else
			{
				ent.alpha = 0.3f;
			}
		}

		/* optech2: an effect shader the game put on it (its "fx" net field) */
		CL_EntityFx(s1, &ent);

		/* add to refresh list */
		V_AddEntity(&ent);

		/* color shells generate a seperate entity for the main model */
		if (effects & EF_COLOR_SHELL)
		{
			/* all of the solo colors are fine.  we need to catch any of
			   the combinations that look bad (double & half) and turn
			   them into the appropriate color, and make double/quad
			   something special */
			if (renderfx & RF_SHELL_HALF_DAM)
			{
				if (strcmp(game->string, "rogue") == 0)
				{
					/* ditch the half damage shell if any of red, blue, or double are on */
					if (renderfx & (RF_SHELL_RED | RF_SHELL_BLUE | RF_SHELL_DOUBLE))
					{
						renderfx &= ~RF_SHELL_HALF_DAM;
					}
				}
			}

			if (renderfx & RF_SHELL_DOUBLE)
			{
				if (strcmp(game->string, "rogue") == 0)
				{
					/* lose the yellow shell if we have a red, blue, or green shell */
					if (renderfx & (RF_SHELL_RED | RF_SHELL_BLUE | RF_SHELL_GREEN))
					{
						renderfx &= ~RF_SHELL_DOUBLE;
					}

					/* if we have a red shell, turn it to purple by adding blue */
					if (renderfx & RF_SHELL_RED)
					{
						renderfx |= RF_SHELL_BLUE;
					}

					/* if we have a blue shell (and not a red shell),
					   turn it to cyan by adding green */
					else if (renderfx & RF_SHELL_BLUE)
					{
						/* go to green if it's on already,
						   otherwise do cyan (flash green) */
						if (renderfx & RF_SHELL_GREEN)
						{
							renderfx &= ~RF_SHELL_BLUE;
						}

						else
						{
							renderfx |= RF_SHELL_GREEN;
						}
					}
				}
			}

			ent.flags = renderfx | RF_TRANSLUCENT;
			ent.alpha = 0.30f;
			V_AddEntity(&ent);
		}

		ent.skin = NULL; /* never use a custom skin on others */
		ent.skinnum = 0;
		ent.flags = 0;
		ent.alpha = 0;
		ent.fx = 0; /* optech2: linked models get the effect again below */
		ent.fx_amount = 0.0f;

		/* duplicate for linked models */
		if (s1->modelindex2)
		{
			if (s1->modelindex2 == CUSTOM_PLAYER_MODEL)
			{
				int i;

				/* custom weapon */
				ci = &cl.clientinfo[s1->skinnum & 0xff];
				i = (s1->skinnum >> 8); /* 0 is default weapon model */

				if (!cl_vwep->value || (i > MAX_CLIENTWEAPONMODELS - 1))
				{
					i = 0;
				}

				ent.model = ci->weaponmodel[i];

				if (!ent.model)
				{
					if (i != 0)
					{
						ent.model = ci->weaponmodel[0];
					}

					if (!ent.model)
					{
						ent.model = cl.baseclientinfo.weaponmodel[0];
					}
				}
			}
			else
			{
				ent.model = cl.model_draw[s1->modelindex2];
			}

			/* check for the defender sphere shell and make it translucent */
			if (!Q_strcasecmp(cl.configstrings[CS_MODELS + (s1->modelindex2)],
					"models/items/shell/tris.md2"))
			{
				ent.alpha = 0.32f;
				ent.flags = RF_TRANSLUCENT;
			}
			else
			{
				CL_EntityFx(s1, &ent); /* optech2: the weapon wears the body's effect */
			}

			V_AddEntity(&ent);

			ent.flags = 0;
			ent.alpha = 0;
		}

		if (s1->modelindex3)
		{
			ent.model = cl.model_draw[s1->modelindex3];
			CL_EntityFx(s1, &ent); /* optech2: linked models wear the body's effect */
			V_AddEntity(&ent);
			ent.flags = 0;
			ent.alpha = 0;
		}

		if (s1->modelindex4)
		{
			ent.model = cl.model_draw[s1->modelindex4];
			CL_EntityFx(s1, &ent); /* optech2: linked models wear the body's effect */
			V_AddEntity(&ent);
			ent.flags = 0;
			ent.alpha = 0;
		}

		/* optech2: what's drawn next isn't the body (its effect stays off it) */
		ent.fx = 0;
		ent.fx_amount = 0.0f;

		if (effects & EF_POWERSCREEN)
		{
			ent.model = CL_PowerScreenModel();
			ent.oldframe = 0;
			ent.frame = 0;
			ent.flags |= (RF_TRANSLUCENT | RF_SHELL_GREEN);
			ent.alpha = 0.30f;
			V_AddEntity(&ent);
		}

		if (rr_effects & EF_HOLOGRAM)
		{
			const char *modelname;
			float radius = 10.0f;
			vec3_t mins, maxs;

			modelname = cl.configstrings[CS_MODELS + s1->modelindex];
			if (Mod_GetModelInfo(modelname, NULL, mins, maxs))
			{
				radius = Mod_RadiusFromBounds(mins, maxs);
			}

			radius *= (s1->scale[0] + s1->scale[1] + s1->scale[2]) / 3.0;

			CL_HologramParticles(ent.origin, radius);
		}

		/* add automatic particle trails; optech2: the game library's first */
		if (!CL_CGame_EntityTrails(cent, s1, effects, &ent))
		{
			CL_EntityTrails(cent, s1, effects, &ent);
		}

		VectorCopy(ent.origin, cent->lerp_origin);
	}
}

static void
CL_AddViewWeapon(const player_xstate_t *ps, const player_xstate_t *ops)
{
	entity_t gun = {0}; /* view model */
	int i;

	/* optech2: no gun in front of the editor's camera */
	if (Editor_Active())
	{
		return;
	}

	if (gun_model)
	{
		gun.model = gun_model;
	}

	else
	{
		gun.model = cl.model_draw[ps->gunindex];
	}

	/* set up gun position */
	for (i = 0; i < 3; i++)
	{
		gun.origin[i] = cl.refdef.vieworg[i] + ops->gunoffset[i] + cl.lerpfrac * (ps->gunoffset[i] - ops->gunoffset[i]);
		gun.angles[i] = cl.refdef.viewangles[i] + LerpAngle(ops->gunangles[i],
													  ps->gunangles[i], cl.lerpfrac);
	}

	if (gun_frame)
	{
		gun.frame = gun_frame;
		gun.oldframe = gun_frame;
	}
	else
	{
		gun.frame = ps->gunframe;

		if (gun.frame == 0)
		{
			gun.oldframe = 0; /* just changed weapons, don't lerp from old */
		}
		else
		{
			gun.oldframe = cl.gun_prev_frame; /* optech2: was ops->gunframe */
		}
	}

	/* optech2: blend over the time since the previous frame change, not one server frame */
	gun.backlerp = gun_frame ? (1.0f - cl.lerpfrac) : (1.0f - CL_EntityLerpFraction(cl.gun_change_time, cl.gun_lerp_msec));
	VectorCopy(gun.origin, gun.oldorigin); /* don't lerp at all */

	/* optech2: the game library draws it when it can (cl_gun, wide angle
	   views and powerup shells are its call then) */
	if (CL_CGame_ViewWeapon(&gun, ps->gunindex, ps->fov))
	{
		return;
	}

	/* allow the gun to be completely removed */
	if (!cl_gun->value)
	{
		return;
	}

	/* don't draw gun if in wide angle view and drawing not forced */
	if (ps->fov > 90)
	{
		if (cl_gun->value < 2)
		{
			return;
		}
	}

	if (!gun.model)
	{
		return;
	}

	gun.flags = RF_MINLIGHT | RF_DEPTHHACK | RF_WEAPONMODEL;
	V_AddEntity(&gun);
}

/*
 * Adapts a 4:3 aspect FOV to the current aspect (Hor+)
 */
static inline float
AdaptFov(float fov, float w, float h)
{
	static const float pi = M_PI; /* float instead of double */

	if (w <= 0 || h <= 0)
		return fov;

	/*
	 * Formula:
	 *
	 * fov = 2.0 * atan(width / height * 3.0 / 4.0 * tan(fov43 / 2.0))
	 *
	 * The code below is equivalent but precalculates a few values and
	 * converts between degrees and radians when needed.
	 */
	return (atanf(tanf(fov / 360.0f * pi) * (w / h * 0.75f)) / pi * 360.0f);
}

/*
 * Sets cl.refdef view values
 */
void
CL_CalcViewValues(void)
{
	int i;
	float lerp, ifov;
	frame_t *oldframe;
	const frame_t *frame;
	player_xstate_t *ps;
	const player_xstate_t *ops;

	/* find the previous frame to interpolate from */
	ps = &cl.frame.playerstate;
	i = (cl.frame.serverframe - 1) & UPDATE_MASK;
	oldframe = &cl.frames[i];
	frame = &cl.frame;

	if ((oldframe->serverframe != cl.frame.serverframe - 1) || !oldframe->valid)
	{
		oldframe = &cl.frame; /* previous frame was dropped or invalid */
	}

	ops = &oldframe->playerstate;

	/* see if the player entity was teleported this frame */
	if ((abs(oldframe->origin[0] - frame->origin[0]) > 256 * 8) ||
		(abs(oldframe->origin[1] - frame->origin[1]) > 256 * 8) ||
		(abs(oldframe->origin[2] - frame->origin[2]) > 256 * 8))
	{
		ops = ps; /* don't interpolate */
	}

	if (cl_paused->value)
	{
		lerp = 1.0f;
	}
	else
	{
		lerp = cl.lerpfrac;
	}

	/* calculate the origin */
	/* optech2: a frozen player (cut scene camera, intermission) is moved by the
	   server only; prediction would snap to the newest frame, so interpolate */
	if ((cl_predict->value) && !(cl.frame.playerstate.pmove.pm_flags & PMF_NO_PREDICTION) &&
		(cl.frame.playerstate.pmove.pm_type != PM_FREEZE))
	{
		/* use predicted values */
		unsigned delta;
		float backlerp;

		backlerp = 1.0f - lerp;

		for (i = 0; i < 3; i++)
		{
			cl.refdef.vieworg[i] = cl.predicted_origin[i] + ops->viewoffset[i] + cl.lerpfrac * (ps->viewoffset[i] - ops->viewoffset[i]) - backlerp * cl.prediction_error[i];
		}

		/* smooth out stair climbing */
		delta = cls.realtime - cl.predicted_step_time;

		if (delta < 100)
		{
			cl.refdef.vieworg[2] -= cl.predicted_step * (100 - delta) * 0.01;
		}
	}
	else
	{
		/* just use interpolated values */
		for (i = 0; i < 3; i++)
		{
			cl.refdef.vieworg[i] = oldframe->origin[i] * 0.125 +
								   ops->viewoffset[i] + lerp * (frame->origin[i] * 0.125 + ps->viewoffset[i] - (oldframe->origin[i] * 0.125 + ops->viewoffset[i]));
		}
	}

	/* if not running a demo or on a locked frame, add the local angle movement */
	if (cl.frame.playerstate.pmove.pm_type < PM_DEAD)
	{
		/* use predicted values */
		for (i = 0; i < 3; i++)
		{
			cl.refdef.viewangles[i] = cl.predicted_angles[i];
		}
	}
	else
	{
		/* just use interpolated values */
		for (i = 0; i < 3; i++)
		{
			cl.refdef.viewangles[i] = LerpAngle(ops->viewangles[i],
				ps->viewangles[i], lerp);
		}
	}

	if (cl_kickangles->value)
	{
		for (i = 0; i < 3; i++)
		{
			cl.refdef.viewangles[i] += LerpAngle(ops->kick_angles[i],
				ps->kick_angles[i], lerp);
		}
	}

	AngleVectors(cl.refdef.viewangles, cl.v_forward, cl.v_right, cl.v_up);

	/* interpolate field of view */
	ifov = ops->fov + lerp * (ps->fov - ops->fov);
	if (horplus->value)
	{
		cl.refdef.fov_x = AdaptFov(ifov, cl.refdef.width, cl.refdef.height);
	}
	else
	{
		cl.refdef.fov_x = ifov;
	}

	/* don't interpolate blend color */
	for (i = 0; i < 4; i++)
	{
		cl.refdef.blend[i] = ps->blend[i];
	}

	/* add the weapon */
	V_MotionEntity(MOTION_ID_VIEW_WEAPON); /* optech2: motion vector ids */
	CL_AddViewWeapon(ps, ops);
	V_MotionEntity(0);
}

/*
 * Emits all entities, particles, and lights to the refresh
 */
void
CL_AddEntities(void)
{
	if (cls.state != ca_active)
	{
		return;
	}

	if (cl.time > cl.frame.servertime)
	{
		if (cl_showclamp->value)
		{
			Com_Printf("high clamp %i\n", cl.time - cl.frame.servertime);
		}

		cl.time = cl.frame.servertime;
		cl.lerpfrac = 1.0;
	}
	else if (cl.time < cl.frame.servertime - 1000 / cl.tickrate) /* optech2: was 100 */
	{
		if (cl_showclamp->value)
		{
			Com_Printf("low clamp %i\n", cl.frame.servertime - 1000 / cl.tickrate - cl.time);
		}

		cl.time = cl.frame.servertime - 1000 / cl.tickrate;
		cl.lerpfrac = 0;
	}
	else
	{
		/* optech2: fraction of one server frame, was * 0.01 (100 ms frames) */
		cl.lerpfrac = 1.0 - (cl.frame.servertime - cl.time) * (cl.tickrate / 1000.0f);
	}

	if (cl_timedemo->value)
	{
		cl.lerpfrac = 1.0;
	}

	CL_CalcViewValues();
	CL_UpdateUnderwaterSound(cl.refdef.vieworg); /* optech2 */
	CL_AddPacketEntities(&cl.frame);
	V_MotionEntity(0); /* optech2 */
	CL_AddTEnts();
	CL_CGame_AddEffects(); /* optech2: the game library's effects */
	CL_AddParticles();
	CL_AddDLights();
	CL_AddLightStyles();
	CL_AddShadowLights();
	CL_Markers_AddEntities(); /* optech2: the compass trail */
}

/*
 * Called to get the sound spatialization
 */
void
CL_GetEntitySoundVelocity(int ent, vec3_t vel)
{
	centity_t *old;

	if ((ent < 0) || (ent >= cl_numentities))
	{
		VectorClear(vel);
		return;
	}

	old = &cl_entities[ent];

	VectorSubtract(old->current.origin, old->prev.origin, vel);
}

void
CL_GetViewVelocity(vec3_t vel)
{
	// restore value from 12.3 fixed point
	const float scale_factor = 1.0f / 8.0f;

	vel[0] = (float)cl.frame.playerstate.pmove.velocity[0] * scale_factor;
	vel[1] = (float)cl.frame.playerstate.pmove.velocity[1] * scale_factor;
	vel[2] = (float)cl.frame.playerstate.pmove.velocity[2] * scale_factor;
}
