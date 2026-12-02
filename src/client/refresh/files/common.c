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
 * Refresh common initialization code
 *
 * =======================================================================
 */

#include "../ref_shared.h"

/* common r_* settings */
cvar_t *r_2D_unfiltered;
cvar_t *r_anisotropic;
cvar_t *r_clear;
cvar_t *r_cull;
cvar_t *r_customheight;
cvar_t *r_customwidth;
cvar_t *r_drawentities;
cvar_t *r_drawworld;
cvar_t *r_dynamic;
cvar_t *r_farsee;
cvar_t *r_fixsurfsky;
cvar_t *r_flashblend;
cvar_t *r_fullbright;
cvar_t *r_gunfov;
cvar_t *r_lefthand;
cvar_t *r_lerp_list;
cvar_t *r_lerpmodels;
cvar_t *r_lightlevel; // FIXME: This is a HACK to get the client's light level
cvar_t *r_lightmap;
cvar_t *r_lockpvs;
cvar_t *r_mode;
cvar_t *r_modulate;
cvar_t *r_msaa_samples;
cvar_t *r_nolerp_list;
cvar_t *r_norefresh;
cvar_t *r_novis;
cvar_t *r_palettedtextures;
cvar_t *r_polyblend;
cvar_t *r_retexturing;
cvar_t *r_scale8bittextures;
cvar_t *r_scale32bittextures;
cvar_t *r_skeletalanimation;
cvar_t *r_shadows;
cvar_t *r_showtris;
cvar_t *r_speeds;
cvar_t *r_ttffont;
cvar_t *r_validation;
cvar_t *r_videos_unfiltered;
cvar_t *r_vsync;
cvar_t *r_renderscale;
cvar_t *r_upscaler;
cvar_t *r_sharpen;
cvar_t *r_smaa; /* optech2 */
cvar_t *r_motionvectors; /* optech2 */
cvar_t *r_taa; /* optech2 */
cvar_t *r_cel_creases; /* optech2: cel shading's hand-drawn line work */
cvar_t *r_cel_wobble;
cvar_t *r_cel_ink;
cvar_t *r_celshading;
cvar_t *r_cel_outline;
cvar_t *r_cel_bands;
cvar_t *vid_fullscreen;
cvar_t *vid_gamma;
cvar_t *viewsize;
cvar_t *r_zfix;
static cvar_t *r_znear;

#define MAXPRINTMSG 4096

/*
 * this is only here so the functions in shared source files
 * (shared.c, rand.c, flash.c, mem.c/hunk.c) can link
 */
void
R_Printf(int level, const char *msg, ...)
{
	va_list argptr;
	va_start(argptr, msg);
	ri.Com_VPrintf(level, msg, argptr);
	va_end(argptr);
}

void
Sys_Error(const char *error, ...)
{
	va_list argptr;
	char text[MAXPRINTMSG];

	va_start(argptr, error);
	vsnprintf(text, sizeof(text), error, argptr);
	va_end(argptr);

	ri.Sys_Error(ERR_FATAL, "%s", text);
}

void
Com_Printf(const char *msg, ...)
{
	va_list argptr;
	va_start(argptr, msg);
	ri.Com_VPrintf(PRINT_ALL, msg, argptr);
	va_end(argptr);
}

void
Com_DPrintf(const char *fmt, ...)
{
	va_list argptr;
	va_start(argptr, fmt);
	ri.Com_VPrintf(PRINT_DEVELOPER, fmt, argptr);
	va_end(argptr);
}

void
Com_Error(int code, const char *fmt, ...)
{
	va_list argptr;
	char text[MAXPRINTMSG];

	va_start(argptr, fmt);
	vsnprintf(text, sizeof(text), fmt, argptr);
	va_end(argptr);

	ri.Sys_Error(code, "%s", text);
}

/* shared variables */
refdef_t r_newrefdef;
viddef_t vid;

static void
R_GetHeightFog(float *color)
{
	float factor;

	color[3] = 0;
	if (r_newrefdef.fog.hf_start_dist < r_newrefdef.fog.hf_end_dist)
	{
		if (r_newrefdef.vieworg[2] >= r_newrefdef.fog.hf_end_dist ||
			r_newrefdef.vieworg[2] <= r_newrefdef.fog.hf_start_dist)
		{
			return;
		}
	}
	else
	{
		if (r_newrefdef.vieworg[2] <= r_newrefdef.fog.hf_end_dist ||
			r_newrefdef.vieworg[2] >= r_newrefdef.fog.hf_start_dist)
		{
			color[3] = 0;
			return;
		}
	}

	factor = (r_newrefdef.vieworg[2] - r_newrefdef.fog.hf_start_dist) /
			 (r_newrefdef.fog.hf_end_dist - r_newrefdef.fog.hf_start_dist);

	factor = Q_clamp(factor, 0.0f, 1.0f);
	factor = pow(factor, r_newrefdef.fog.hf_falloff);
	color[0] = Q_lerp(r_newrefdef.fog.hf_start_r / 255.0f,
		r_newrefdef.fog.hf_end_r / 255.0f, factor);
	color[1] = Q_lerp(r_newrefdef.fog.hf_start_g / 255.0f,
		r_newrefdef.fog.hf_end_g / 255.0f, factor);
	color[2] = Q_lerp(r_newrefdef.fog.hf_start_b / 255.0f,
		r_newrefdef.fog.hf_end_b / 255.0f, factor);
	color[3] = r_newrefdef.fog.hf_density * factor;
}

static void
R_CombineBlends(const float *add, float *v_blend)
{
	if (add[3])
	{
		int i;

		v_blend[3] += add[3];
		for (i = 0; i < 3; i++)
		{
			v_blend[i] += add[i] * add[3];
		}
	}
}

void
R_CombineBlendWithFog(float *v_blend, qboolean native_fog)
{
	float hf_color[4];
	int i;

	for (i = 0; i < 4; i++)
	{
		v_blend[i] = 0;
	}

	/* blend */
	R_CombineBlends(r_newrefdef.blend, v_blend);

	/* fog */
	if (!native_fog && r_newrefdef.fog.density)
	{
		float fog_density;

		fog_density = r_newrefdef.fog.density * 10;

		v_blend[3] += fog_density;

		v_blend[0] += (r_newrefdef.fog.red / 255.0) * fog_density;
		v_blend[1] += (r_newrefdef.fog.green / 255.0) * fog_density;
		v_blend[2] += (r_newrefdef.fog.blue / 255.0) * fog_density;
	}

	/* height fog */
	R_GetHeightFog(hf_color);
	R_CombineBlends(hf_color, v_blend);

	if (v_blend[3])
	{
		for (i = 0; i < 3; i++)
		{
			v_blend[i] /= v_blend[3];
		}
	}

	for (i = 0; i < 4; i++)
	{
		if (v_blend[i] > 1.0)
		{
			v_blend[i] = 1.0;
		}
	}
}

void
R_InitCvar(void)
{
	r_lefthand = ri.Cvar_Get("hand", "0", CVAR_USERINFO | CVAR_ARCHIVE);
	r_norefresh = ri.Cvar_Get("r_norefresh", "0", 0);
	r_fullbright = ri.Cvar_Get("r_fullbright", "0", 0);
	r_drawentities = ri.Cvar_Get("r_drawentities", "1", 0);
	r_drawworld = ri.Cvar_Get("r_drawworld", "1", 0);
	r_novis = ri.Cvar_Get("r_novis", "0", 0);
	r_cull = ri.Cvar_Get("r_cull", "1", 0);
	r_lerpmodels = ri.Cvar_Get("r_lerpmodels", "1", 0);
	r_speeds = ri.Cvar_Get("r_speeds", "0", 0);
	r_lightlevel = ri.Cvar_Get("r_lightlevel", "0", 0);
	r_mode = ri.Cvar_Get("r_mode", "-2", CVAR_ARCHIVE);
	/* optech2: 0 off (tearing, lowest latency), 1 on, 2 adaptive (tears only when
	   late), 3 mailbox (Vulkan: no tearing, not capped). On by default. */
	r_vsync = ri.Cvar_Get("r_vsync", "1", CVAR_ARCHIVE);
	/* optech2: the 3D view drawn at this fraction of the window (0.25 to 1), then
	   upscaled: r_upscaler 0 nearest (pixelated), 1 AMD FSR 1. r_sharpen: AMD
	   contrast adaptive sharpening, 0 off to 1 strongest. */
	r_renderscale = ri.Cvar_Get("r_renderscale", "1", CVAR_ARCHIVE);
	r_upscaler = ri.Cvar_Get("r_upscaler", "1", CVAR_ARCHIVE);
	r_sharpen = ri.Cvar_Get("r_sharpen", "0", CVAR_ARCHIVE);
	/* optech2: SMAA, edge smoothing on the finished image (cel outlines too) */
	r_smaa = ri.Cvar_Get("r_smaa", "1", CVAR_ARCHIVE);
	r_motionvectors = ri.Cvar_Get("r_motionvectors", "0", 0);
	r_taa = ri.Cvar_Get("r_taa", "0", CVAR_ARCHIVE);
	ri.Cvar_Get("r_taa_available", "0", 0); /* optech2: the Vulkan renderer says when it can */
	/* optech2: cel shading: dark outlines where the depth jumps or bends (models
	   and world), models lit in r_cel_bands flat steps; r_cel_outline is the
	   line width in pixels */
	r_celshading = ri.Cvar_Get("r_celshading", "0", CVAR_ARCHIVE);
	r_cel_outline = ri.Cvar_Get("r_cel_outline", "1.5", CVAR_ARCHIVE);
	r_cel_bands = ri.Cvar_Get("r_cel_bands", "3", CVAR_ARCHIVE);
	/* optech2: the line work, each part off on its own: r_cel_creases the corner
	   lines' width (0: outlines only), r_cel_wobble how far lines waver like a
	   pen stroke (0: straight), r_cel_ink their colour (hex "2a1a10" or "r g b", 0 to 1) */
	r_cel_creases = ri.Cvar_Get("r_cel_creases", "1", CVAR_ARCHIVE);
	r_cel_wobble = ri.Cvar_Get("r_cel_wobble", "0", CVAR_ARCHIVE);
	r_cel_ink = ri.Cvar_Get("r_cel_ink", "000000", CVAR_ARCHIVE);
	r_gunfov = ri.Cvar_Get("r_gunfov", "80", CVAR_ARCHIVE);
	r_farsee = ri.Cvar_Get("r_farsee", "0", CVAR_LATCH | CVAR_ARCHIVE);
	r_customwidth = ri.Cvar_Get("r_customwidth", "1024", CVAR_ARCHIVE);
	r_customheight = ri.Cvar_Get("r_customheight", "768", CVAR_ARCHIVE);
	r_validation = ri.Cvar_Get("r_validation", "0", CVAR_ARCHIVE);
	r_palettedtextures = ri.Cvar_Get("r_palettedtextures", "0", CVAR_ARCHIVE);
	r_flashblend = ri.Cvar_Get("r_flashblend", "0", 0);
	r_clear = ri.Cvar_Get("r_clear", "0", CVAR_ARCHIVE);
	r_lockpvs = ri.Cvar_Get("r_lockpvs", "0", 0);
	r_polyblend = ri.Cvar_Get("r_polyblend", "1", 0);
	r_modulate = ri.Cvar_Get("r_modulate", "1", CVAR_ARCHIVE);
	r_shadows = ri.Cvar_Get("r_shadows", "0", CVAR_ARCHIVE);
	r_dynamic = ri.Cvar_Get("r_dynamic", "1", 0);
	r_msaa_samples = ri.Cvar_Get("r_msaa_samples", "4", CVAR_ARCHIVE); /* optech2: 4x, as the high preset */
	r_showtris = ri.Cvar_Get("r_showtris", "0", 0);
	r_lightmap = ri.Cvar_Get("r_lightmap", "0", 0);
	r_retexturing = ri.Cvar_Get("r_retexturing", "1", CVAR_ARCHIVE);
	r_scale8bittextures = ri.Cvar_Get("r_scale8bittextures", "0", CVAR_ARCHIVE);
	r_scale32bittextures = ri.Cvar_Get("r_scale32bittextures", "0", CVAR_ARCHIVE);
	r_skeletalanimation = ri.Cvar_Get("r_skeletalanimation", "1", CVAR_ARCHIVE);
	/* optech2: 16x by default (the high preset): sharper floors at an angle, almost free */
	r_anisotropic = ri.Cvar_Get("r_anisotropic", "16", CVAR_ARCHIVE);
	/* don't bilerp characters and crosshairs */
	r_nolerp_list = ri.Cvar_Get("r_nolerp_list", DEFAULT_NOLERP_LIST, CVAR_ARCHIVE);
	/* textures that should always be filtered, even if r_2D_unfiltered or an unfiltered gl mode is used */
	r_lerp_list = ri.Cvar_Get("r_lerp_list", "", CVAR_ARCHIVE);
	/* don't bilerp any 2D elements */
	r_2D_unfiltered = ri.Cvar_Get("r_2D_unfiltered", "0", CVAR_ARCHIVE);
	/* don't bilerp videos */
	r_videos_unfiltered = ri.Cvar_Get("r_videos_unfiltered", "0", CVAR_ARCHIVE);
	r_fixsurfsky = ri.Cvar_Get("r_fixsurfsky", "0", CVAR_ARCHIVE);
	/* font should looks good with 8 pixels size */
	r_ttffont = ri.Cvar_Get("r_ttffont", "Hack-Regular", CVAR_ARCHIVE); /* optech2: shipped in baseq2/fonts; "" = the bitmap font */
	vid_fullscreen = ri.Cvar_Get("vid_fullscreen", "2", CVAR_ARCHIVE); /* optech2: borderless by default */
	vid_gamma = ri.Cvar_Get("vid_gamma", "1.0", CVAR_ARCHIVE);
	viewsize = ri.Cvar_Get("viewsize", "100", CVAR_ARCHIVE);
	r_znear = ri.Cvar_Get("r_znear", "4", CVAR_ARCHIVE);
	r_zfix = ri.Cvar_Get("r_zfix", "0", 0);

	/* clamp r_msaa_samples to accepted range so that video menu doesn't crash on us */
	if (r_msaa_samples->value < 0)
	{
		ri.Cvar_Set("r_msaa_samples", "0");
	}
}

float
R_GetFarValue(const model_t *r_worldmodel)
{
	float dist = 4096.0f;

	if (r_worldmodel)
	{
		dist = r_worldmodel->radius;
	}

	if (r_farsee->value)
	{
		dist *= 2.0;
	}

	return Q_max(4096.0f, dist);
}

float
R_GetNearValue(void)
{
	return Q_max(r_znear->value, 0.1f);
}

/* optech2: cel shading's line style, for the outline passes of both
   renderers (12 floats, three vec4s):
	 0-2  the ink colour, 3 unused (1)
	 4    silhouette width, 5 corner width, 6 wobble, 7 the wobble's wavelength
		  (all screen pixels; a width of 0 leaves those lines out)
	 8-9  how far the view has turned, in screen pixels (y down), so the
		  wobble's pattern turns with the world instead of sliding over it */
void
R_CelStyle(const refdef_t *fd, float style[12])
{
	float ink[3] = {0, 0, 0};
	float focal;
	int i;

	/* "r g b" (0 to 1), or hex "2a1a10" (with or without '#') */
	if (r_cel_ink)
	{
		const char *text = (r_cel_ink->string[0] == '#') ? r_cel_ink->string + 1 : r_cel_ink->string;
		unsigned hex;

		if ((strlen(text) == 6) && (strspn(text, "0123456789abcdefABCDEF") == 6) && (sscanf(text, "%x", &hex) == 1))
		{
			ink[0] = ((hex >> 16) & 255) / 255.0f;
			ink[1] = ((hex >> 8) & 255) / 255.0f;
			ink[2] = (hex & 255) / 255.0f;
		}
		else if (sscanf(text, "%f %f %f", &ink[0], &ink[1], &ink[2]) != 3)
		{
			ink[0] = ink[1] = ink[2] = 0;
		}
	}

	for (i = 0; i < 3; i++)
	{
		style[i] = Q_clamp(ink[i], 0.0f, 1.0f);
	}

	style[3] = 1.0f;
	style[4] = Q_max(r_cel_outline ? r_cel_outline->value : 0.0f, 0.0f);
	style[5] = Q_max(r_cel_creases ? r_cel_creases->value : 0.0f, 0.0f);
	style[6] = Q_max(r_cel_wobble ? r_cel_wobble->value : 0.0f, 0.0f);
	style[7] = Q_max(fd ? fd->height / 40.0f : 18.0f, 8.0f);

	/* turning right (yaw down) moves the world left on screen; looking down
	   (pitch up) moves it up: the pattern's origin follows */
	focal = (fd && (fd->fov_x > 1.0f)) ? (fd->width * 0.5f) / (float)tan(fd->fov_x * 0.5f * M_PI / 180.0f) : 0.0f;
	style[8] = fd ? -fd->viewangles[YAW] * (float)(M_PI / 180.0) * focal : 0.0f;
	style[9] = fd ? fd->viewangles[PITCH] * (float)(M_PI / 180.0) * focal : 0.0f;
	style[10] = style[11] = 0.0f;
}
