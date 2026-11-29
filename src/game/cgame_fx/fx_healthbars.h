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
 * optech2: monster health bars, from the game's health and max_health net
 * fields. fx_healthbars.c finds the bars (C, the effects calls); the HUD
 * (rerelease/cg_screen.cpp, C++) draws them. Plain types only, so both
 * languages read this header.
 *
 * =======================================================================
 */

#ifndef GAME_CGAME_FX_HEALTHBARS_H
#define GAME_CGAME_FX_HEALTHBARS_H

#define FX_MAX_HEALTHBARS 64

typedef struct
{
	float x, y; /* optech2: the bar's bottom middle, screen pixels */
	float width; /* optech2: the monster's width there, pixels (the HUD clamps it) */
	float fraction; /* optech2: health / max_health now, 0..1 */
	float trail_fraction; /* optech2: the recent damage still shown, >= fraction */
	float alpha; /* optech2: fades out at the end of the range */
} fx_healthbar_t;

#ifdef __cplusplus
extern "C"
{
#endif

	/* optech2: the bars to draw this frame, nearest last; mode = cl_healthbars
	   (1: hurt monsters only, 2: every monster) */
	int FX_HealthBars(fx_healthbar_t *bars, int max_bars, int mode);

#ifdef __cplusplus
}
#endif

#endif
