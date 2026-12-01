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
 * optech2: world-space text (M3): damage numbers, pickups, names, status,
 * floating at a point in the world. The game library sends one with the
 * server extension's WorldText (svc_worldtext, our protocol only): a point,
 * a style name and the text. Here it rises, pops and goes by its style, is
 * drawn outlined over the view (under the HUD), and hides behind walls when
 * its style says so.
 *
 * Styles are built in (default, damage, damage_crit, damage_fire,
 * damage_shock, damage_corrosive, damage_cryo, damage_explosive,
 * damage_shield, pickup, status); a game or mod adds or changes them in
 * worldtext.txt, a line each:
 *
 *   // name  red green blue  size  rise  life  pop  walls  spread
 *   damage_crit  1 0.85 0.2  1.4  36  1.0  0.8  1  12
 *
 * colour 0 to 1; size the text's scale; rise how far it floats up (units);
 * life seconds; pop how much bigger it starts (0: none); walls 1 hidden
 * behind walls, 0 seen through them; spread how far apart in units numbers
 * at the same spot land.
 *
 * =======================================================================
 */

#include "header/client.h"

#define WORLDTEXT_MAX 64
#define WORLDTEXT_MAX_STYLES 32

typedef struct
{
	char name[32];
	float color[3];
	float size;
	float rise;
	float life;
	float pop;
	qboolean walls;
	float spread;
} worldtext_style_t;

typedef struct
{
	qboolean active;
	int start; /* cl.time */
	vec3_t origin;
	int style;
	char text[48];
} worldtext_t;

static const worldtext_style_t worldtext_builtin[] = {
	{"default", {1.0f, 1.0f, 1.0f}, 1.0f, 24, 1.2f, 0.0f, true, 8},
	{"damage", {1.0f, 1.0f, 1.0f}, 1.0f, 32, 0.9f, 0.3f, true, 10},
	{"damage_crit", {1.0f, 0.85f, 0.2f}, 1.4f, 36, 1.0f, 0.8f, true, 12},
	{"damage_fire", {1.0f, 0.5f, 0.15f}, 1.0f, 32, 0.9f, 0.3f, true, 10},
	{"damage_shock", {0.45f, 0.7f, 1.0f}, 1.0f, 32, 0.9f, 0.3f, true, 10},
	{"damage_corrosive", {0.5f, 1.0f, 0.3f}, 1.0f, 32, 0.9f, 0.3f, true, 10},
	{"damage_cryo", {0.6f, 0.9f, 1.0f}, 1.0f, 32, 0.9f, 0.3f, true, 10},
	{"damage_explosive", {1.0f, 0.85f, 0.35f}, 1.0f, 32, 0.9f, 0.3f, true, 10},
	{"damage_shield", {0.4f, 0.7f, 1.0f}, 0.9f, 28, 0.8f, 0.2f, true, 10},
	{"pickup", {0.5f, 1.0f, 0.5f}, 1.1f, 40, 1.6f, 0.4f, false, 0},
	{"status", {1.0f, 0.6f, 0.2f}, 1.0f, 16, 1.2f, 0.3f, true, 4},
};

static worldtext_style_t worldtext_styles[WORLDTEXT_MAX_STYLES];
static int worldtext_style_count;
static qboolean worldtext_styles_loaded;
static worldtext_t worldtexts[WORLDTEXT_MAX];
static int worldtext_serial; /* tells numbers at the same spot apart */

/* the built-in styles, then worldtext.txt's (same name: replaced) */
static void
CL_WorldText_LoadStyles(void)
{
	char *buffer, *line, *next;
	int length;

	worldtext_styles_loaded = true;
	worldtext_style_count = (int)(sizeof(worldtext_builtin) / sizeof(worldtext_builtin[0]));
	memcpy(worldtext_styles, worldtext_builtin, sizeof(worldtext_builtin));

	length = FS_LoadFile("worldtext.txt", (void **)&buffer);

	if (length <= 0 || !buffer)
	{
		return;
	}

	{
		char *text = Z_Malloc(length + 1);

		memcpy(text, buffer, length);
		text[length] = '\0';
		FS_FreeFile(buffer);

		for (line = text; line && *line; line = next)
		{
			worldtext_style_t style = {0};
			int walls = 1, i;

			next = strchr(line, '\n');

			if (next)
			{
				*next++ = '\0';
			}

			if (strstr(line, "//"))
			{
				*strstr(line, "//") = '\0';
			}

			if (sscanf(line, "%31s %f %f %f %f %f %f %f %d %f", style.name, &style.color[0], &style.color[1],
					&style.color[2], &style.size, &style.rise, &style.life, &style.pop, &walls, &style.spread) < 8)
			{
				continue;
			}

			style.walls = (walls != 0);
			style.size = Q_clamp(style.size, 0.2f, 6.0f);
			style.life = Q_clamp(style.life, 0.1f, 10.0f);

			for (i = 0; i < worldtext_style_count; i++)
			{
				if (!Q_stricmp(worldtext_styles[i].name, style.name))
				{
					break;
				}
			}

			if (i < WORLDTEXT_MAX_STYLES)
			{
				worldtext_styles[i] = style;
				worldtext_style_count = Q_max(worldtext_style_count, i + 1);
			}
		}

		Z_Free(text);
	}
}

static int
CL_WorldText_Style(const char *name)
{
	int i;

	if (!worldtext_styles_loaded)
	{
		CL_WorldText_LoadStyles();
	}

	for (i = 0; i < worldtext_style_count; i++)
	{
		if (!Q_stricmp(worldtext_styles[i].name, name))
		{
			return i;
		}
	}

	return 0; /* default */
}

/* a new level, a disconnect: no text left, styles read again (another mod) */
void
CL_WorldText_Clear(void)
{
	memset(worldtexts, 0, sizeof(worldtexts));
	worldtext_styles_loaded = false;
}

/* svc_worldtext: [pos] [string style] [string text] */
void
CL_ParseWorldText(void)
{
	char style[64], text[64];
	vec3_t origin;
	worldtext_t *slot = &worldtexts[0];
	int i;

	MSG_ReadPos(&net_message, origin, cls.serverProtocol);
	Q_strlcpy(style, MSG_ReadString(&net_message), sizeof(style));
	Q_strlcpy(text, MSG_ReadString(&net_message), sizeof(text));

	/* a free slot, else the oldest */
	for (i = 0; i < WORLDTEXT_MAX; i++)
	{
		if (!worldtexts[i].active)
		{
			slot = &worldtexts[i];
			break;
		}

		if (worldtexts[i].start < slot->start)
		{
			slot = &worldtexts[i];
		}
	}

	slot->active = true;
	slot->start = cl.time;
	slot->style = CL_WorldText_Style(style);
	Q_strlcpy(slot->text, text, sizeof(slot->text));
	VectorCopy(origin, slot->origin);

	/* spread numbers that land on the same spot a little apart, sideways and up */
	{
		const float spread = worldtext_styles[slot->style].spread;
		const int serial = worldtext_serial++;

		slot->origin[0] += spread * (((serial * 37) % 21) - 10) / 10.0f;
		slot->origin[1] += spread * (((serial * 53) % 21) - 10) / 10.0f;
		slot->origin[2] += spread * (((serial * 29) % 11)) / 10.0f;
	}
}

/* over the view, under the HUD */
void
CL_WorldText_Draw(void)
{
	static const vec3_t black = {0, 0, 0};
	const float hud_scale = SCR_GetHUDScale();
	int i;

	for (i = 0; i < WORLDTEXT_MAX; i++)
	{
		worldtext_t *wt = &worldtexts[i];
		const worldtext_style_t *style;
		float age, life, scale, x, y, distance;
		vec3_t where, delta;
		int width, height, outline;

		if (!wt->active)
		{
			continue;
		}

		style = &worldtext_styles[wt->style];
		age = (cl.time - wt->start) / 1000.0f;
		life = age / style->life;

		if ((life < 0) || (life >= 1.0f))
		{
			wt->active = false;
			continue;
		}

		VectorCopy(wt->origin, where);
		where[2] += style->rise * life;
		VectorSubtract(where, cl.refdef.vieworg, delta);
		distance = VectorLength(delta);

		if (!V_ProjectToScreen(where, &x, &y))
		{
			continue;
		}

		/* behind a wall: hidden, if the style says so */
		if (style->walls)
		{
			trace_t trace = CM_BoxTrace(cl.refdef.vieworg, where, vec3_origin, vec3_origin, 0, MASK_SOLID);

			if (trace.fraction < 1.0f)
			{
				continue;
			}
		}

		/* nearer is bigger, within limits; a pop at the start, a shrink at the end */
		scale = style->size * hud_scale * Q_clamp(320.0f / Q_max(distance, 1.0f), 0.6f, 1.4f);

		if ((style->pop > 0) && (age < 0.12f))
		{
			scale *= 1.0f + style->pop * (1.0f - age / 0.12f);
		}

		if (life > 0.75f)
		{
			scale *= 1.0f - (life - 0.75f) / 0.25f * 0.6f;
		}

		width = (int)(Draw_StringWidth(wt->text) * scale);
		height = (int)(8 * scale);
		x -= width / 2.0f;
		y -= height / 2.0f;
		outline = Q_max(1, (int)(scale * 0.75f));

		/* an outline, so it reads on any background */
		Draw_StringScaledCol((int)x - outline, (int)y, scale, black, wt->text);
		Draw_StringScaledCol((int)x + outline, (int)y, scale, black, wt->text);
		Draw_StringScaledCol((int)x, (int)y - outline, scale, black, wt->text);
		Draw_StringScaledCol((int)x, (int)y + outline, scale, black, wt->text);
		Draw_StringScaledCol((int)x, (int)y, scale, style->color, wt->text);
	}
}
