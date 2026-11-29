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
 * optech2: how an entity from the server is drawn, moved here from the
 * engine's CL_AddPacketEntities (cl_entities.c): its animation frame,
 * powerup shells, translucency, rotation, bobbing, linked models (vwep,
 * modelindex2-4), the power screen, flares, beams and lights of its own.
 * The engine still networks and interpolates it (origin, angles, frames);
 * the effects extension hands it here with AddEntityModels.
 *
 * =======================================================================
 */

#include "fx_local.h"

#define DLIGHT_CUTOFF 64 /* as the renderers (vid/header/ref.h) */

/* the engine's BigLong: the int's bytes read as big-endian (colours in
   skinnum). The shared BigLong calls a pointer only Swap_Init sets, and
   the game library never runs it */
static int
FX_BigLong(int value)
{
	unsigned char bytes[4];

	memcpy(bytes, &value, sizeof(bytes));
	return (int)(((unsigned)bytes[0] << 24) | ((unsigned)bytes[1] << 16) |
				 ((unsigned)bytes[2] << 8) | (unsigned)bytes[3]);
}

/* as the engine's Mod_RadiusFromBounds */
static float
FX_RadiusFromBounds(const vec3_t mins, const vec3_t maxs)
{
	vec3_t corner;
	int i;

	for (i = 0; i < 3; i++)
	{
		corner[i] = (fabsf(mins[i]) > fabsf(maxs[i])) ? fabsf(mins[i]) : fabsf(maxs[i]);
	}

	return VectorLength(corner);
}

/* an entity that is ours to look through: lights only */
static void
FX_ViewerEntityLights(const entity_t *ent, unsigned int effects)
{
	if (effects & EF_FLAG1)
	{
		V_AddLight(ent->origin, 225, 1.0f, 0.1f, 0.1f);
	}
	else if (effects & EF_FLAG2)
	{
		V_AddLight(ent->origin, 225, 0.1f, 0.1f, 1.0f);
	}
	else if (effects & EF_TAGTRAIL)
	{
		V_AddLight(ent->origin, 225, 1.0f, 1.0f, 0.0f);
	}
	else if (effects & EF_TRACKERTRAIL)
	{
		V_AddLight(ent->origin, 225, -1.0f, -1.0f, -1.0f);
	}
}

/* the re-release's flashlight: a row of lights to where the beam hits */
static void
FX_Flashlight(const entity_t *ent)
{
	vec3_t forward, end, diff, pos;
	vec3_t mins = {-1, -1, -1}, maxs = {1, 1, 1};
	trace_t trace;
	int len, i;
	float step;

	AngleVectors(ent->angles, forward, NULL, NULL);
	VectorMA(ent->origin, 256, forward, end);
	trace = fxi->Trace(ent->origin, mins, maxs, end, MASK_SHOT);

	/* step back a little, to light the nearest surfaces */
	VectorSubtract(trace.endpos, ent->origin, diff);
	len = VectorNormalize(diff);
	step = (float)len / 16.0f;

	for (i = 0; i < 3; i++)
	{
		diff[i] *= step;
	}

	/* at most 16 lights in a row */
	if (len > 16)
	{
		len = 16;
	}

	VectorCopy(trace.endpos, pos);

	for (i = 0; i < len; i++)
	{
		V_AddLight(pos, 128 * (len - i) / len + 64, 1, 1, 1);
		VectorSubtract(pos, diff, pos);
	}
}

/* the combinations of powerup shells that look bad (Ground Zero's rules) */
static int
FX_ShellColors(int renderfx)
{
	if (strcmp(fxi->CvarString("game"), "rogue") != 0)
	{
		return renderfx;
	}

	/* ditch the half damage shell if any of red, blue or double is on */
	if ((renderfx & RF_SHELL_HALF_DAM) && (renderfx & (RF_SHELL_RED | RF_SHELL_BLUE | RF_SHELL_DOUBLE)))
	{
		renderfx &= ~RF_SHELL_HALF_DAM;
	}

	if (renderfx & RF_SHELL_DOUBLE)
	{
		/* lose the yellow shell if we have a red, blue or green one */
		if (renderfx & (RF_SHELL_RED | RF_SHELL_BLUE | RF_SHELL_GREEN))
		{
			renderfx &= ~RF_SHELL_DOUBLE;
		}

		if (renderfx & RF_SHELL_RED)
		{
			/* red turns purple: add blue */
			renderfx |= RF_SHELL_BLUE;
		}
		else if (renderfx & RF_SHELL_BLUE)
		{
			/* blue turns cyan (flashing green); green if it's on already */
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

	return renderfx;
}

/* a flare (re-release misc_flare): fades with distance, drawn additive */
static void
FX_AddFlare(const optech2_fx_entity_model_t *info, entity_t *ent)
{
	float fade_start = info->modelindex2;
	float fade_end = info->modelindex3;
	float distance;
	vec3_t to_view;

	VectorSubtract(cl.refdef.vieworg, ent->origin, to_view);
	distance = VectorLength(to_view);

	if (distance < fade_start)
	{
		return;
	}

	if (distance > fade_end)
	{
		ent->alpha = 1;
	}
	else
	{
		ent->alpha = (distance - fade_start) / (fade_end - fade_start);
	}

	ent->model = NULL;

	if ((info->renderfx & RF_CUSTOMSKIN) && ((unsigned)info->modelindex < MAX_MODELS))
	{
		ent->model = fxi->ModelForIndex(info->modelindex);
	}

	if (!ent->model)
	{
		ent->model = R_RegisterModel("misc/flare.tga");
	}

	ent->flags = info->renderfx | RF_TRANSLUCENT;
	ent->color = FX_BigLong(info->skinnum) & 0xFFFFFFFF;
	VectorCopy(info->scale, ent->scale);
	V_AddEntity(ent);
}

/* a light with no model (RF_CUSTOM_LIGHT): colour in skinnum, size in frame */
static void
FX_AddCustomLight(const optech2_fx_entity_model_t *info, const entity_t *ent)
{
	int color = info->skinnum ? FX_BigLong(info->skinnum) : -1;

	/* unsigned bytes, or channels over 127 went negative */
	V_AddLight(ent->origin, DLIGHT_CUTOFF + info->frame,
		((unsigned char *)&color)[0] / 255.0f,
		((unsigned char *)&color)[1] / 255.0f,
		((unsigned char *)&color)[2] / 255.0f);
}

/*
 * optech2: the game's "light" net field: radius / 8 in the top byte, then
 * red, green, blue (g_extension.c NetLight). Flickers a little, as a
 * flame. Servers without the field add nothing.
 */
static void
FX_AddNetLight(int number, const vec3_t origin)
{
	static int light_field = -1, checked_time = -1;
	optech2_netvalue_t value;
	unsigned int packed;
	float radius;

	/* field indexes change with the server; look again each second */
	if ((checked_time < 0) || (cl.time - checked_time > 1000) || (cl.time < checked_time))
	{
		light_field = (fxi->version >= 9) ? fxi->NetFieldIndex("light") : -1;
		checked_time = cl.time;
	}

	if ((light_field < 0) || !fxi->EntityNetField(number, light_field, &value, NULL) || !value.i)
	{
		return;
	}

	packed = (unsigned int)value.i;
	radius = 8.0f * (packed >> 24);
	radius *= 0.9f + 0.1f * (fxi->Rand() % 1000) / 1000.0f;
	V_AddLight(origin, radius, ((packed >> 16) & 255) / 255.0f, ((packed >> 8) & 255) / 255.0f,
		(packed & 255) / 255.0f);
}

/* optech2: what a skeletal model's .anim file says, per model index */
#define FX_MAX_ANIM_EVENTS 32 /* per model */

typedef enum
{
	FX_ANIM_SOUND, /* a sound file */
	FX_ANIM_FOOTSTEP /* the step sound of the floor under it */
} fx_anim_event_kind_t;

/* something that happens when a model shows a frame */
typedef struct
{
	int frame;
	fx_anim_event_kind_t kind;
	struct sfx_s *sound;
	char text[MAX_QPATH]; /* for cl_showanimevents */
} fx_anim_event_t;

typedef struct
{
	qboolean read; /* looked for this level */
	char layer_joint[64]; /* the joint the layer animation starts at; "" = whole body */
	int event_count;
	fx_anim_event_t events[FX_MAX_ANIM_EVENTS];
} fx_model_anim_t;

static const fx_model_anim_t *FX_ModelAnim(int modelindex);

/* the frames each entity showed last, for frame events (-1: not seen yet) */
static int fx_last_frame[MAX_EDICTS];
static int fx_last_layer_frame[MAX_EDICTS];

static fx_model_anim_t fx_model_anims[MAX_MODELS];

/* a new level: model indexes mean other models now */
void
FX_ClearModelAnims(void)
{
	memset(fx_model_anims, 0, sizeof(fx_model_anims));
	memset(fx_last_frame, -1, sizeof(fx_last_frame));
	memset(fx_last_layer_frame, -1, sizeof(fx_last_layer_frame));
}

/* "event" "<frame> sound <file>" or "<frame> footstep" */
static void
FX_ParseAnimEvent(const char *path, fx_model_anim_t *anim, const char *value)
{
	fx_anim_event_t *event;
	char kind[16], argument[MAX_QPATH];
	int frame, fields;

	kind[0] = argument[0] = '\0';
	fields = sscanf(value, "%d %15s %63s", &frame, kind, argument);

	if ((fields < 2) || (frame < 0))
	{
		fxi->Printf("%s: event \"%s\" needs a frame number and what happens\n", path, value);
		return;
	}

	if (anim->event_count >= FX_MAX_ANIM_EVENTS)
	{
		fxi->Printf("%s: more than %d events, \"%s\" left out\n", path, FX_MAX_ANIM_EVENTS, value);
		return;
	}

	event = &anim->events[anim->event_count];
	event->frame = frame;
	Q_strlcpy(event->text, value, sizeof(event->text));

	if (!Q_stricmp(kind, "sound") && argument[0])
	{
		event->kind = FX_ANIM_SOUND;
		event->sound = fxi->RegisterSound(argument);
	}
	else if (!Q_stricmp(kind, "footstep"))
	{
		event->kind = FX_ANIM_FOOTSTEP;
		event->sound = NULL;
	}
	else
	{
		fxi->Printf("%s: event \"%s\": the kinds are \"sound <file>\" and \"footstep\"\n", path, value);
		return;
	}

	anim->event_count++;
}

/* optech2: the events of a frame the entity just reached */
static void
FX_AnimEvents(const fx_model_anim_t *anim, int number, int frame, const vec3_t origin)
{
	int i;

	for (i = 0; i < anim->event_count; i++)
	{
		const fx_anim_event_t *event = &anim->events[i];

		if (event->frame != frame)
		{
			continue;
		}

		if (fxi->CvarValue("cl_showanimevents"))
		{
			fxi->Printf("anim event: entity %d frame %d: %s\n", number, frame, event->text);
		}

		if (event->kind == FX_ANIM_FOOTSTEP)
		{
			FX_Footstep(number, origin);
		}
		else if (event->sound)
		{
			S_StartSound(NULL, number, CHAN_AUTO, event->sound, 1, ATTN_NORM, 0);
		}
	}
}

/* optech2: an entity's frame events, when its frame (or its layer's) changes */
static void
FX_EntityAnimEvents(const entity_t *ent, int number, int modelindex)
{
	const fx_model_anim_t *anim;
	int layer_frame = (ent->layer_weight > 0.0f) ? ent->layer_frame : -1;

	if ((number <= 0) || (number >= MAX_EDICTS))
	{
		return;
	}

	if ((fx_last_frame[number] == ent->frame) && (fx_last_layer_frame[number] == layer_frame))
	{
		return;
	}

	anim = FX_ModelAnim(modelindex);

	/* first seen this level: its frame is where it starts, not a new one */
	if (anim && anim->event_count && (fx_last_frame[number] >= 0))
	{
		if (fx_last_frame[number] != ent->frame)
		{
			FX_AnimEvents(anim, number, ent->frame, ent->origin);
		}

		if ((layer_frame >= 0) && (fx_last_layer_frame[number] != layer_frame))
		{
			FX_AnimEvents(anim, number, layer_frame, ent->origin);
		}
	}

	fx_last_frame[number] = ent->frame;
	fx_last_layer_frame[number] = layer_frame;
}

/* reads models/<name>.anim (the model's name with .anim for its
   extension): blocks of "key" "value" pairs, like map entities */
static const fx_model_anim_t *
FX_ModelAnim(int modelindex)
{
	fx_model_anim_t *anim;
	char path[MAX_QPATH];
	const char *name;
	char *dot, *buffer, *text, *cursor;
	int length;

	if ((modelindex <= 0) || (modelindex >= MAX_MODELS))
	{
		return NULL;
	}

	anim = &fx_model_anims[modelindex];

	if (anim->read)
	{
		return anim;
	}

	anim->read = true;
	name = fxi->ModelName(modelindex);

	if (!name || !name[0] || (name[0] == '*') || (strlen(name) >= sizeof(path) - 5))
	{
		return anim;
	}

	Q_strlcpy(path, name, sizeof(path));
	dot = strrchr(path, '.');

	if (!dot || strchr(dot, '/'))
	{
		return anim;
	}

	Q_strlcpy(dot, ".anim", sizeof(path) - (dot - path));
	length = fxi->LoadFile(path, (void **)&buffer);

	if ((length <= 0) || !buffer)
	{
		return anim;
	}

	text = malloc(length + 1);

	if (!text)
	{
		fxi->FreeFile(buffer);
		return anim;
	}

	memcpy(text, buffer, length);
	text[length] = '\0';
	fxi->FreeFile(buffer);
	cursor = text;

	while (1)
	{
		char key[64];
		const char *token = COM_Parse(&cursor);

		if (!cursor)
		{
			break;
		}

		if (!strcmp(token, "{") || !strcmp(token, "}"))
		{
			continue;
		}

		Q_strlcpy(key, token, sizeof(key));
		token = COM_Parse(&cursor);

		if (!cursor)
		{
			fxi->Printf("%s: \"%s\" has no value\n", path, key);
			break;
		}

		if (!Q_stricmp(key, "layer_joint"))
		{
			Q_strlcpy(anim->layer_joint, token, sizeof(anim->layer_joint));
		}
		else if (!Q_stricmp(key, "event"))
		{
			FX_ParseAnimEvent(path, anim, token);
		}
		else
		{
			fxi->Printf("%s: unknown key \"%s\"\n", path, key);
		}
	}

	free(text);
	return anim;
}

/* optech2: a skeletal model's second animation, from the game's
   layer_frame / layer_weight net fields and the model's .anim file */
static void
FX_AddLayer(entity_t *ent, int number, int modelindex)
{
	static int frame_field = -1, weight_field = -1, checked_time = -1;
	optech2_netvalue_t frame, oldframe, weight, oldweight;
	const fx_model_anim_t *anim;
	float lerp;

	/* field indexes change with the server; look again each second */
	if ((checked_time < 0) || (cl.time - checked_time > 1000) || (cl.time < checked_time))
	{
		frame_field = fxi->NetFieldIndex("layer_frame");
		weight_field = fxi->NetFieldIndex("layer_weight");
		checked_time = cl.time;
	}

	if ((frame_field < 0) || (weight_field < 0) ||
		!fxi->EntityNetField(number, weight_field, &weight, &oldweight) ||
		!fxi->EntityNetField(number, frame_field, &frame, &oldframe) ||
		(!weight.i && !oldweight.i))
	{
		return;
	}

	anim = FX_ModelAnim(modelindex);
	lerp = 1.0f - ent->backlerp;
	ent->layer_frame = frame.i;
	ent->layer_oldframe = oldweight.i ? oldframe.i : frame.i; /* just turned on: no old frame */
	ent->layer_backlerp = ent->backlerp;
	ent->layer_weight = (oldweight.i + (weight.i - oldweight.i) * lerp) / 100.0f;
	ent->layer_joint = (anim && anim->layer_joint[0]) ? anim->layer_joint : NULL;
}

qboolean
FX_AddEntityModels(optech2_fx_entity_model_t *info)
{
	unsigned int effects = info->effects;
	int renderfx = info->renderfx;
	float autorotate, autobob;
	int autoanim;
	entity_t ent = {0};

	FX_RefreshState();
	FX_AddNetLight(info->number, info->origin);

	autorotate = anglemod(cl.time * 0.1f); /* bonus items rotate at a fixed rate */
	autoanim = 2 * cl.time / 1000; /* brush models can auto animate their frames */
	autobob = 5 * sinf(cl.time / 400.0f);

	ent.rr_mesh = info->rr_mesh;
	ent.oldframe = info->oldframe;
	ent.backlerp = info->backlerp;
	VectorCopy(info->origin, ent.origin);
	VectorCopy(info->oldorigin, ent.oldorigin);
	info->trails = false;

	/* frame */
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
		ent.frame = info->frame;
	}

	/* powerups show as shells */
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

	/* a beam has no model to put a shell around (q2arpg's elemental
	   tracers come with one; drawn, it filled the view) */
	if (renderfx & RF_BEAM)
	{
		effects &= ~EF_COLOR_SHELL;
		renderfx &= ~(RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE |
					  RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM);
	}

	if (effects & EF_BOB)
	{
		ent.origin[2] += autobob;
		ent.oldorigin[2] += autobob;
	}

	VectorCopy(ent.origin, info->origin);

	if (renderfx & RF_FLARE)
	{
		FX_AddFlare(info, &ent);
		return true;
	}

	if (renderfx & RF_CUSTOM_LIGHT)
	{
		FX_AddCustomLight(info, &ent);
		return true;
	}

	if (renderfx & RF_BEAM)
	{
		/* a beam starting at our own eye (a re-release game's hitscan
		   tracer starts where the shot does, just under the view) comes
		   out of the view weapon's muzzle instead */
		vec3_t from_eye;

		VectorSubtract(ent.origin, cl.refdef.vieworg, from_eye);

		if (VectorLength(from_eye) < 16.0f)
		{
			float hand = fxi->CvarValue("hand");
			float side = (hand == 1) ? -7.0f : (hand == 2) ? 0.0f
														   : 7.0f;

			VectorMA(cl.refdef.vieworg, 16.0f, cl.v_forward, ent.origin);
			VectorMA(ent.origin, side, cl.v_right, ent.origin);
			VectorMA(ent.origin, -8.0f, cl.v_up, ent.origin);
			VectorCopy(ent.origin, info->origin); /* optech2: the engine gets the muzzle start */
		}

		ent.alpha = Q_clamp(fxi->CvarValue("cl_laseralpha"), 0.0f, 1.0f);

		/* the four beam colors are encoded in 32 bits of skinnum (hack) */
		ent.skinnum = (info->skinnum >> ((randk() % 4) * 8)) & 0xff;
		ent.model = NULL;
	}
	else
	{
		if (info->modelindex == CUSTOM_PLAYER_MODEL)
		{
			/* the player's own model and skin */
			ent.skinnum = 0;
			fxi->PlayerModel(info->skinnum, (renderfx & RF_USE_DISGUISE) != 0, &ent.model, &ent.skin);
		}
		else
		{
			ent.skinnum = info->skinnum;
			ent.skin = NULL;
			ent.model = fxi->ModelForIndex(info->modelindex);
		}

		VectorCopy(info->scale, ent.scale);
	}

	/* only used for the black hole model right now */
	if ((renderfx & RF_TRANSLUCENT) && !(renderfx & RF_BEAM))
	{
		ent.alpha = 0.70f;
	}

	/* render effects (fullbright, translucent...) go on the shell, if any */
	ent.flags = (effects & EF_COLOR_SHELL) ? 0 : renderfx;

	/* angles */
	if (effects & EF_ROTATE)
	{
		/* some bonus items auto-rotate */
		ent.angles[0] = 0;
		ent.angles[1] = autorotate;
		ent.angles[2] = 0;
	}
	else if (effects & EF_SPINNINGLIGHTS)
	{
		vec3_t forward, start;

		ent.angles[0] = 0;
		ent.angles[1] = anglemod((float)(cl.time / 2)) + info->state_angles[1];
		ent.angles[2] = 180;

		AngleVectors(ent.angles, forward, NULL, NULL);
		VectorMA(ent.origin, 64, forward, start);
		V_AddLight(start, 100, 1, 0, 0);
	}
	else
	{
		VectorCopy(info->angles, ent.angles);
	}

	VectorCopy(ent.angles, info->angles);

	if (info->rr_effects & EF_FLASHLIGHT)
	{
		FX_Flashlight(&ent);
	}

	/* our own player: lights only, the view is inside it */
	if (info->number == cl.playernum + 1)
	{
		FX_ViewerEntityLights(&ent, effects);
		return true;
	}

	/* invisible */
	if (!info->modelindex)
	{
		return true;
	}

	if (effects & EF_BFG)
	{
		ent.flags |= RF_TRANSLUCENT;
		ent.alpha = 0.30f;
	}

	/* its own alpha (re-release s.alpha: fades, teleports out); 0 = not set */
	if ((info->alpha > 0) && (info->alpha < 1))
	{
		ent.flags |= RF_TRANSLUCENT;
		ent.alpha = info->alpha;
	}

	if (info->rr_effects & EF_HOLOGRAM)
	{
		ent.flags |= RF_TRANSLUCENT;
		ent.alpha = info->alpha;
	}

	if (effects & EF_PLASMA)
	{
		ent.flags |= RF_TRANSLUCENT;
		ent.alpha = 0.6f;
	}

	if (effects & EF_SPHERETRANS)
	{
		ent.flags |= RF_TRANSLUCENT;
		ent.alpha = (effects & EF_TRACKERTRAIL) ? 0.6f : 0.3f;
	}

	FX_AddLayer(&ent, info->number, info->modelindex);
	FX_EntityAnimEvents(&ent, info->number, info->modelindex);
	V_AddEntity(&ent);

	/* a colour shell is a second copy of the model */
	if (effects & EF_COLOR_SHELL)
	{
		ent.flags = FX_ShellColors(renderfx) | RF_TRANSLUCENT;
		ent.alpha = 0.30f;
		V_AddEntity(&ent);
	}

	ent.skin = NULL; /* never a custom skin on the linked models */
	ent.skinnum = 0;
	ent.flags = 0;
	ent.alpha = 0;

	/* linked models */
	if (info->modelindex2)
	{
		if (info->modelindex2 == CUSTOM_PLAYER_MODEL)
		{
			ent.model = fxi->PlayerWeaponModel(info->skinnum);
		}
		else
		{
			ent.model = fxi->ModelForIndex(info->modelindex2);
		}

		/* the defender sphere's shell is see-through */
		if (!Q_strcasecmp(fxi->ModelName(info->modelindex2), "models/items/shell/tris.md2"))
		{
			ent.alpha = 0.32f;
			ent.flags = RF_TRANSLUCENT;
		}

		V_AddEntity(&ent);

		ent.flags = 0;
		ent.alpha = 0;
	}

	if (info->modelindex3)
	{
		ent.model = fxi->ModelForIndex(info->modelindex3);
		V_AddEntity(&ent);
	}

	if (info->modelindex4)
	{
		ent.model = fxi->ModelForIndex(info->modelindex4);
		V_AddEntity(&ent);
	}

	if (effects & EF_POWERSCREEN)
	{
		ent.model = CL_PowerScreenModel();
		ent.oldframe = 0;
		ent.frame = 0;
		ent.flags |= (RF_TRANSLUCENT | RF_SHELL_GREEN);
		ent.alpha = 0.30f;
		V_AddEntity(&ent);
	}

	if (info->rr_effects & EF_HOLOGRAM)
	{
		float radius = 10.0f;
		vec3_t mins, maxs;

		if (fxi->ModelBounds(fxi->ModelName(info->modelindex), mins, maxs))
		{
			radius = FX_RadiusFromBounds(mins, maxs);
		}

		radius *= (info->scale[0] + info->scale[1] + info->scale[2]) / 3.0f;
		CL_HologramParticles(ent.origin, radius);
	}

	info->trails = true;
	return true;
}

/*
 * optech2: our own view weapon (effects extension version 8). The engine
 * hands it interpolated; cl_gun and wide angle views decide whether it is
 * drawn, and our powerups put their shell on it, as the re-release does
 * (team colour shells, EF_COLOR_SHELL, stay off the gun).
 */
qboolean
FX_AddViewWeapon(const optech2_fx_view_weapon_t *gun)
{
	float gun_setting = fxi->CvarValue("cl_gun"); /* optech2: 0 off, 1 not in wide angle views, 2 always */
	unsigned int effects = gun->player_effects;
	int shell = 0; /* optech2: RF_SHELL_* of our powerups */
	entity_t ent = {0};

	if (!gun_setting)
	{
		return true;
	}

	/* optech2: don't draw it in a wide angle view unless forced */
	if ((gun->fov > 90) && (gun_setting < 2))
	{
		return true;
	}

	if (!gun->model)
	{
		return true;
	}

	ent.model = gun->model;
	ent.frame = gun->frame;
	ent.oldframe = gun->oldframe;
	ent.backlerp = gun->backlerp;
	VectorCopy(gun->origin, ent.origin);
	VectorCopy(gun->origin, ent.oldorigin); /* optech2: don't lerp at all */
	VectorCopy(gun->angles, ent.angles);
	ent.flags = RF_MINLIGHT | RF_DEPTHHACK | RF_WEAPONMODEL;
	V_AddEntity(&ent);

	/* optech2: powerup shells, the same colours as on our player model */
	if (effects & EF_PENT)
	{
		shell |= RF_SHELL_RED;
	}

	if (effects & EF_QUAD)
	{
		shell |= RF_SHELL_BLUE;
	}

	if (effects & EF_DOUBLE)
	{
		shell |= RF_SHELL_DOUBLE;
	}

	if (effects & EF_HALF_DAMAGE)
	{
		shell |= RF_SHELL_HALF_DAM;
	}

	if (shell)
	{
		ent.flags = FX_ShellColors(shell) | RF_TRANSLUCENT | RF_DEPTHHACK | RF_WEAPONMODEL;
		/* optech2: the re-release tints the whole gun strongly, much
		   more than the faint 0.3 shell on models out in the world */
		ent.alpha = 1.0f;
		V_AddEntity(&ent);
	}

	return true;
}

/* optech2: smoothstep as GLSL has it */
static float
FX_SmoothStep(float edge0, float edge1, float x)
{
	float t = Q_clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);

	return t * t * (3.0f - 2.0f * t);
}

/* optech2: how much of a shadow light shows from the view, by its fade
   distances (the re-release's rules, as the engine had them) */
static float
FX_ShadowLightFade(float fade_start, float fade_end, const vec3_t light_origin)
{
	float dist_to_light, frac_to_end, min_frag_dist;
	vec3_t diff;

	if ((fade_start <= 1.0f) && (fade_end <= 1.0f))
	{
		return 1.0f;
	}
	else if (fade_start > fade_end)
	{
		return 1.0f;
	}

	VectorSubtract(cl.refdef.vieworg, light_origin, diff);
	dist_to_light = VectorLengthSquared(diff);
	frac_to_end = Q_clamp(dist_to_light / fade_end, 0.0f, 1.0f);
	min_frag_dist = fade_start / fade_end;

	if (min_frag_dist > 1.0f)
	{
		return 1.0f;
	}
	else if (min_frag_dist <= 0)
	{
		return frac_to_end;
	}

	return 1.0f - FX_SmoothStep(min_frag_dist, 1.0f, frac_to_end);
}

/*
 * optech2: a re-release shadow light (effects extension version 8). No
 * renderer has shadow maps yet, so it lights as a dynamic light, faded by
 * the distance from the view. Radius, cone and resolution wait for them.
 */
qboolean
FX_AddShadowLight(const optech2_fx_shadow_light_t *light)
{
	unsigned int color = (unsigned int)light->color;
	float fade;

	FX_RefreshState();

	fade = FX_ShadowLightFade(light->fade_start, light->fade_end, light->origin);

	if (fade <= 0.0f)
	{
		return true;
	}

	/* optech2: color bytes in memory order, as the engine read them */
	V_AddLight(light->origin, light->intensity * fade * light->style_white,
		(color & 0xff) / 255.f, ((color >> 8) & 0xff) / 255.f, ((color >> 16) & 0xff) / 255.f);

	return true;
}
