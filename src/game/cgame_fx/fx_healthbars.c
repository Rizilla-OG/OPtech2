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
 * optech2: monster health bars (fx_healthbars.h). Reads the server game's
 * health / max_health net fields; a server without them (another game,
 * another protocol) has no bars.
 *
 * =======================================================================
 */

#include "fx_local.h"
#include "fx_healthbars.h"

#define HEALTHBAR_RANGE 2048.0f /* optech2: no bar farther than this */
#define HEALTHBAR_FADE 512.0f /* optech2: the last stretch of the range fades out */
#define HEALTHBAR_LIFT 8.0f /* optech2: units above the top of the monster's box */
#define HEALTHBAR_TRAIL_DELAY 400 /* optech2: msec the damage chunk holds before it drains */
#define HEALTHBAR_TRAIL_SPEED 0.8f /* optech2: of the full bar per second */
#define HEALTHBAR_TRACKED 4096 /* optech2: entity numbers with a damage trail */

/* optech2: the damage trail of each entity number */
typedef struct
{
	float shown; /* the trail's end, health fraction */
	float last_fraction;
	int hurt_time; /* client msec of the last drop */
	int seen_time; /* client msec it last had a bar; stale trails restart */
} healthbar_trail_t;

static healthbar_trail_t trails[HEALTHBAR_TRACKED];
static int health_field = -1, max_health_field = -1;
static int fields_checked_time = -1;

/* the damage chunk: holds, then drains down to the health */
static float
HealthBar_Trail(int entnum, float fraction, int now)
{
	healthbar_trail_t *trail;

	if (entnum >= HEALTHBAR_TRACKED)
	{
		return fraction;
	}

	trail = &trails[entnum];

	/* new to us (or back after a while, or the number was reused): no trail */
	if ((now - trail->seen_time > 1000) || (now < trail->seen_time) || (fraction > trail->last_fraction))
	{
		trail->shown = fraction;
		trail->hurt_time = now;
	}
	else if (fraction < trail->last_fraction)
	{
		trail->hurt_time = now;
	}

	trail->last_fraction = fraction;

	if ((now - trail->seen_time > 0) && (now - trail->hurt_time > HEALTHBAR_TRAIL_DELAY))
	{
		float drain = HEALTHBAR_TRAIL_SPEED * (now - trail->seen_time) / 1000.0f;
		trail->shown -= drain;
	}

	trail->seen_time = now;

	if (trail->shown < fraction)
	{
		trail->shown = fraction;
	}

	return trail->shown;
}

int
FX_HealthBars(fx_healthbar_t *bars, int max_bars, int mode)
{
	optech2_fx_state_t state;
	optech2_netvalue_t health, max_health;
	vec3_t origin, mins, maxs, top, side, delta;
	float x, y, side_x, side_y, distance, fraction;
	int entnum, count, entity_count, i, j;
	trace_t trace;
	float distances[FX_MAX_HEALTHBARS];

	if (max_bars > FX_MAX_HEALTHBARS)
	{
		max_bars = FX_MAX_HEALTHBARS;
	}

	if (!fxi || (fxi->version < 10) || (mode <= 0) || (max_bars <= 0))
	{
		return 0;
	}

	fxi->GetState(&state);

	/* field indexes change with the server; look them up again each second */
	if ((fields_checked_time < 0) || (state.time - fields_checked_time > 1000) || (state.time < fields_checked_time))
	{
		health_field = fxi->NetFieldIndex("health");
		max_health_field = fxi->NetFieldIndex("max_health");
		fields_checked_time = state.time;
	}

	if ((health_field < 0) || (max_health_field < 0))
	{
		return 0;
	}

	count = 0;
	entity_count = fxi->EntityCount();

	for (entnum = 1; entnum < entity_count; entnum++)
	{
		if (!fxi->EntityNetField(entnum, max_health_field, &max_health, NULL) || (max_health.i <= 0) ||
			!fxi->EntityNetField(entnum, health_field, &health, NULL) || (health.i <= 0))
		{
			continue;
		}

		if ((mode == 1) && (health.i >= max_health.i))
		{
			continue;
		}

		if (!fxi->EntityBox(entnum, origin, mins, maxs))
		{
			continue;
		}

		VectorCopy(origin, top);
		top[2] += maxs[2] + HEALTHBAR_LIFT;
		VectorSubtract(top, state.vieworg, delta);
		distance = VectorLength(delta);

		if (distance > HEALTHBAR_RANGE)
		{
			continue;
		}

		/* only bars the player could see: nothing of the world in between */
		trace = fxi->Trace(state.vieworg, vec3_origin, vec3_origin, top, MASK_OPAQUE);

		if (trace.fraction < 1.0f)
		{
			continue;
		}

		VectorMA(top, maxs[0], state.v_right, side);

		if (!fxi->ProjectToScreen(top, &x, &y) || !fxi->ProjectToScreen(side, &side_x, &side_y))
		{
			continue;
		}

		fraction = (float)health.i / (float)max_health.i;

		if (fraction > 1.0f)
		{
			fraction = 1.0f;
		}

		if (count == max_bars)
		{
			break;
		}

		bars[count].x = x;
		bars[count].y = y;
		bars[count].width = 2.0f * (side_x - x);
		bars[count].fraction = fraction;
		bars[count].trail_fraction = HealthBar_Trail(entnum, fraction, state.time);
		bars[count].alpha = (distance < HEALTHBAR_RANGE - HEALTHBAR_FADE) ? 1.0f : (HEALTHBAR_RANGE - distance) / HEALTHBAR_FADE;
		distances[count] = distance;
		count++;
	}

	/* farthest first, so nearer bars draw over them */
	for (i = 1; i < count; i++)
	{
		fx_healthbar_t bar = bars[i];
		float bar_distance = distances[i];

		for (j = i; (j > 0) && (distances[j - 1] < bar_distance); j--)
		{
			bars[j] = bars[j - 1];
			distances[j] = distances[j - 1];
		}

		bars[j] = bar;
		distances[j] = bar_distance;
	}

	return count;
}
