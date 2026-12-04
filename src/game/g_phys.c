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
 * Quake IIs legendary physic engine.
 *
 * =======================================================================
 */

#include "header/local.h"

#define STOP_EPSILON 0.1
#define MAX_CLIP_PLANES 5
#define FRICTION 6
#define WATERFRICTION 1

static void SV_Physics_NewToss(edict_t *ent);

/*
 * pushmove objects do not obey gravity, and do not interact with each other or
 * trigger fields, but block normal movement and push normal objects when they move.
 *
 * onground is set for toss objects when they come to a complete rest. it is set for
 * steping or walking objects
 *
 *  - doors, plats, etc are SOLID_BSP, and MOVETYPE_PUSH
 *  - bonus items are SOLID_TRIGGER touch, and MOVETYPE_TOSS
 *  - corpses are SOLID_NOT and MOVETYPE_TOSS
 *  - crates are SOLID_BBOX and MOVETYPE_TOSS
 *  - walking monsters are SOLID_SLIDEBOX and MOVETYPE_STEP
 *  - flying/floating monsters are SOLID_SLIDEBOX and MOVETYPE_FLY
 *  - solid_edge items only clip against bsp models.
 *
 */

static edict_t *
SV_TestEntityPosition(edict_t *ent)
{
	trace_t trace;
	int mask;

	if (!ent)
	{
		return NULL;
	}

	/* dead bodies are supposed to not be solid so lets
	   ensure they only collide with BSP during pushmoves
	*/
	if (ent->clipmask && !(ent->svflags & SVF_DEADMONSTER))
	{
		mask = ent->clipmask;
	}
	else
	{
		mask = MASK_SOLID;
	}

	trace = gi.trace(ent->s.origin, ent->mins, ent->maxs,
		ent->s.origin, ent, mask);

	if (trace.startsolid)
	{
		return g_edicts;
	}

	return NULL;
}

static void
SV_CheckVelocity(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (VectorLengthSquared(ent->velocity) > sv_maxvelocity->value * sv_maxvelocity->value)
	{
		VectorNormalize(ent->velocity);
		VectorScale(ent->velocity, sv_maxvelocity->value, ent->velocity);
	}
}

/*
 * Runs thinking code for
 * this frame if necessary
 */
static qboolean
SV_RunThink(edict_t *ent)
{
	float thinktime;

	if (!ent)
	{
		return false;
	}

	thinktime = ent->nextthink;

	if (thinktime <= 0)
	{
		return true;
	}

	if (thinktime > level.time + 0.001)
	{
		return true;
	}

	ent->nextthink = 0;

	if (ent->think)
	{
		ent->think(ent);
	}

	return false;
}

/*
 * Two entities have touched, so
 * run their touch functions
 */
static void
SV_Impact(edict_t *e1, trace_t *trace)
{
	edict_t *e2;

	if (!e1 || !trace)
	{
		return;
	}

	e2 = trace->ent;

	if (e1->touch && (e1->solid != SOLID_NOT))
	{
		e1->touch(e1, e2, &trace->plane, trace->surface);
	}

	if (e2->touch && (e2->solid != SOLID_NOT))
	{
		e2->touch(e2, e1, NULL, NULL);
	}
}

/*
 * Slide off of the impacting object
 * returns the blocked flags:
 *  1 = floor
 *  2 = step / wall
 */
static int
ClipVelocity(vec3_t in, vec3_t normal, vec3_t out, float overbounce)
{
	float backoff;
	int i, blocked;

	blocked = 0;

	if (normal[2] > 0)
	{
		blocked |= 1; /* floor */
	}

	if (!normal[2])
	{
		blocked |= 2; /* step */
	}

	backoff = DotProduct(in, normal) * overbounce;

	for (i = 0; i < 3; i++)
	{
		float change;

		change = normal[i] * backoff;
		out[i] = in[i] - change;

		if ((out[i] > -STOP_EPSILON) && (out[i] < STOP_EPSILON))
		{
			out[i] = 0;
		}
	}

	return blocked;
}

/*
 * The basic solid body movement clip
 * that slides along multiple planes
 * Returns the clipflags if the velocity
 * was modified (hit something solid)
 *
 * 1 = floor
 * 2 = wall / step
 * 4 = dead stop
 */
static int
SV_FlyMove(edict_t *ent, float time, int mask)
{
	edict_t *hit;
	int bumpcount, numbumps;
	vec3_t dir;
	int numplanes;
	vec3_t planes[MAX_CLIP_PLANES];
	vec3_t primal_velocity, original_velocity, new_velocity;
	int i, j;
	trace_t trace;
	vec3_t end;
	float time_left;
	int blocked;

	if (!ent)
	{
		return 0;
	}

	numbumps = 4;

	blocked = 0;
	VectorCopy(ent->velocity, original_velocity);
	VectorCopy(ent->velocity, primal_velocity);
	numplanes = 0;

	time_left = time;

	ent->groundentity = NULL;

	for (bumpcount = 0; bumpcount < numbumps; bumpcount++)
	{
		for (i = 0; i < 3; i++)
		{
			end[i] = ent->s.origin[i] + time_left * ent->velocity[i];
		}

		trace = gi.trace(ent->s.origin, ent->mins, ent->maxs, end, ent, mask);

		if (trace.allsolid)
		{
			/* entity is trapped in another solid
			   (optech2, from the re-release: treat what we hit as ground
			   so velocity does not build up while stuck) */
			if (trace.ent)
			{
				ent->groundentity = trace.ent;
				ent->groundentity_linkcount = trace.ent->linkcount;
			}

			VectorCopy(vec3_origin, ent->velocity);
			VectorCopy(vec3_origin, ent->avelocity);
			return 3;
		}

		if (trace.fraction > 0)
		{
			/* actually covered some distance */
			VectorCopy(trace.endpos, ent->s.origin);
			VectorCopy(ent->velocity, original_velocity);
			numplanes = 0;
		}

		if (trace.fraction == 1)
		{
			break; /* moved the entire distance */
		}

		hit = trace.ent;

		if (trace.plane.normal[2] > 0.7)
		{
			blocked |= 1; /* floor */

			if (hit->solid == SOLID_BSP)
			{
				ent->groundentity = hit;
				ent->groundentity_linkcount = hit->linkcount;
			}
		}

		if (!trace.plane.normal[2])
		{
			blocked |= 2; /* step */
		}

		/* run the impact function */
		SV_Impact(ent, &trace);

		if (!ent->inuse)
		{
			break; /* removed by the impact function */
		}

		time_left -= time_left * trace.fraction;

		/* cliped to another plane */
		if (numplanes >= MAX_CLIP_PLANES)
		{
			/* this shouldn't really happen */
			VectorCopy(vec3_origin, ent->velocity);
			return 3;
		}

		VectorCopy(trace.plane.normal, planes[numplanes]);
		numplanes++;

		/* modify original_velocity so it
		   parallels all of the clip planes */
		for (i = 0; i < numplanes; i++)
		{
			ClipVelocity(original_velocity, planes[i], new_velocity, 1);

			for (j = 0; j < numplanes; j++)
			{
				if ((j != i) && !VectorCompare(planes[i], planes[j]))
				{
					if (DotProduct(new_velocity, planes[j]) < 0)
					{
						break; /* not ok */
					}
				}
			}

			if (j == numplanes)
			{
				break;
			}
		}

		if (i != numplanes)
		{
			/* go along this plane */
			VectorCopy(new_velocity, ent->velocity);
		}
		else
		{
			float d;

			/* go along the crease */
			if (numplanes != 2)
			{
				VectorCopy(vec3_origin, ent->velocity);
				return 7;
			}

			CrossProduct(planes[0], planes[1], dir);
			d = DotProduct(dir, ent->velocity);
			VectorScale(dir, d, ent->velocity);
		}

		/* if original velocity is against the original
		   velocity, stop dead to avoid tiny occilations
		   in sloping corners */
		if (DotProduct(ent->velocity, primal_velocity) <= 0)
		{
			VectorCopy(vec3_origin, ent->velocity);
			return blocked;
		}
	}

	return blocked;
}

void
SV_AddGravity(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (ent->gravityVector[2] > 0)
	{
		VectorMA(ent->velocity, ent->gravity * sv_gravity->value * level.ticktime,
			ent->gravityVector, ent->velocity);
	}
	else
	{
		ent->velocity[2] -= ent->gravity * sv_gravity->value * level.ticktime;
	}
}

/*
 * Returns the actual bounding box of a bmodel.
 * This is a big improvement over what q2 normally
 * does with rotating bmodels - q2 sets absmin,
 * absmax to a cube that will completely contain
 * the bmodel at *any* rotation on *any* axis, whether
 * the bmodel can actually rotate to that angle or not.
 * This leads to a lot of false block tests in SV_Push
 * if another bmodel is in the vicinity.
 */
static void
RealBoundingBox(edict_t *ent, vec3_t mins, vec3_t maxs)
{
	vec3_t forward, left, up, f1, l1, u1;
	vec3_t p[8];
	int i, j, k;

	if (!ent)
	{
		return;
	}

	for (k = 0; k < 2; k++)
	{
		int k4;

		k4 = k * 4;

		if (k)
		{
			p[k4][2] = ent->maxs[2];
		}
		else
		{
			p[k4][2] = ent->mins[2];
		}

		p[k4 + 1][2] = p[k4][2];
		p[k4 + 2][2] = p[k4][2];
		p[k4 + 3][2] = p[k4][2];

		for (j = 0; j < 2; j++)
		{
			int j2;

			j2 = j * 2;

			if (j)
			{
				p[j2 + k4][1] = ent->maxs[1];
			}
			else
			{
				p[j2 + k4][1] = ent->mins[1];
			}

			p[j2 + k4 + 1][1] = p[j2 + k4][1];

			for (i = 0; i < 2; i++)
			{
				if (i)
				{
					p[i + j2 + k4][0] = ent->maxs[0];
				}
				else
				{
					p[i + j2 + k4][0] = ent->mins[0];
				}
			}
		}
	}

	AngleVectors(ent->s.angles, forward, left, up);

	for (i = 0; i < 8; i++)
	{
		VectorScale(forward, p[i][0], f1);
		VectorScale(left, -p[i][1], l1);
		VectorScale(up, p[i][2], u1);
		VectorAdd(ent->s.origin, f1, p[i]);
		VectorAdd(p[i], l1, p[i]);
		VectorAdd(p[i], u1, p[i]);
	}

	VectorCopy(p[0], mins);
	VectorCopy(p[0], maxs);

	for (i = 1; i < 8; i++)
	{
		if (mins[0] > p[i][0])
		{
			mins[0] = p[i][0];
		}

		if (mins[1] > p[i][1])
		{
			mins[1] = p[i][1];
		}

		if (mins[2] > p[i][2])
		{
			mins[2] = p[i][2];
		}

		if (maxs[0] < p[i][0])
		{
			maxs[0] = p[i][0];
		}

		if (maxs[1] < p[i][1])
		{
			maxs[1] = p[i][1];
		}

		if (maxs[2] < p[i][2])
		{
			maxs[2] = p[i][2];
		}
	}
}

/* ================================================================== */

/* PUSHMOVE */

/*
 * Does not change the entities velocity at all
 */
static trace_t
SV_PushEntity(edict_t *ent, vec3_t push)
{
	trace_t trace;
	vec3_t start;
	vec3_t end;
	int mask;

	VectorCopy(ent->s.origin, start);
	VectorAdd(start, push, end);

retry:

	if (ent->clipmask)
	{
		mask = ent->clipmask;
	}
	else
	{
		mask = MASK_SOLID;
	}

	trace = gi.trace(start, ent->mins, ent->maxs, end, ent, mask);

	/* startsolid treats different-content volumes
	   as continuous, like the bbox of a monster/player
	   and the floor of an elevator. So do another trace
	   that only collides with BSP so that we make a best
	   effort to keep these entities inside non-solid space
	*/
	if (trace.startsolid && (mask & ~MASK_SOLID))
	{
		trace = gi.trace(start, ent->mins, ent->maxs, end, ent, MASK_SOLID);
	}

	VectorCopy(trace.endpos, ent->s.origin);
	gi.linkentity(ent);

	/* Push slightly away from non-horizontal surfaces,
	   prevent origin stuck in the plane which causes
	   the entity to be rendered in full black. */
	if (trace.plane.type != 2)
	{
		/* Limit the fix to gibs, debris and dead monsters.
		   Everything else may break existing maps. Items
		   may slide to unreachable locations, monsters may
		   get stuck, etc. */
		if (((strncmp(ent->classname, "monster_", 8) == 0) && ent->health < 1) ||
			(strcmp(ent->classname, "debris") == 0) || (ent->s.effects & EF_GIB))
		{
			VectorAdd(ent->s.origin, trace.plane.normal, ent->s.origin);
		}
	}

	if (trace.fraction != 1.0)
	{
		SV_Impact(ent, &trace);

		/* if the pushed entity went away
		   and the pusher is still there */
		if (!trace.ent->inuse && ent->inuse)
		{
			/* move the pusher back and try again */
			VectorCopy(start, ent->s.origin);
			gi.linkentity(ent);
			goto retry;
		}
	}

	ent->gravity = 1.0;

	if (ent->inuse)
	{
		G_TouchTriggers(ent);
	}

	return trace;
}

/*
 * Pushed API
 */
typedef struct
{
	edict_t *ent;
	vec3_t origin;
	vec3_t angles;
	float deltayaw;
} pushed_t;

static pushed_t pushed[MAX_EDICTS], *pushed_p;

static void
Pushed_Init(void)
{
	pushed_p = pushed;
}

static qboolean
Pushed_Append(edict_t *e)
{
	if (pushed_p >= ARREND(pushed))
	{
		return false;
	}

	pushed_p->ent = e;
	VectorCopy(e->s.origin, pushed_p->origin);
	VectorCopy(e->s.angles, pushed_p->angles);

	if (e->client)
	{
		pushed_p->deltayaw = e->client->ps.pmove.delta_angles[YAW];
	}

	pushed_p++;

	return true;
}

static void
Pushed_Pop(void)
{
	if (pushed_p > pushed)
	{
		pushed_p--;
	}
}

static void
Pushed_Undo(void)
{
	pushed_t *p;

	/* go backwards, so if the same entity was pushed
	   twice, it goes back to the original position */
	for (p = pushed_p - 1; p >= pushed; p--)
	{
		VectorCopy(p->origin, p->ent->s.origin);
		VectorCopy(p->angles, p->ent->s.angles);

		if (p->ent->client)
		{
			p->ent->client->ps.pmove.delta_angles[YAW] = p->deltayaw;
		}

		gi.linkentity(p->ent);
	}

	pushed_p = pushed;
}

static void
Pushed_TouchTriggers(void)
{
	pushed_t *p;

	for (p = pushed_p - 1; p >= pushed; p--)
	{
		G_TouchTriggers(p->ent);
	}
}

/* optech2: entities SV_Push may touch, from the area tree */
static edict_t *push_candidates[MAX_EDICTS];

static int
SV_PushCandidateCompare(const void *a, const void *b)
{
	const edict_t *first = *(edict_t *const *)a;
	const edict_t *second = *(edict_t *const *)b;

	return (int)(first - second);
}

/*
 * optech2: collects the solid and trigger entities whose boxes touch the
 * pusher's final box grown by its move (riders that stood on it before the
 * move are inside that). Not linked = not in the old loop either. Sorted by
 * entity number, so pushes and blocks happen in the same order as before.
 */
static int
SV_PushCandidates(edict_t *pusher, const vec3_t move, const vec3_t realmins,
	const vec3_t realmaxs)
{
	vec3_t mins, maxs;
	int i, count;

	for (i = 0; i < 3; i++)
	{
		float reach = (float)fabs(move[i]) + 2;

		mins[i] = realmins[i] - reach;
		maxs[i] = realmaxs[i] + reach;
	}

	count = gi.BoxEdicts(mins, maxs, push_candidates, MAX_EDICTS, AREA_SOLID);
	count += gi.BoxEdicts(mins, maxs, push_candidates + count,
		MAX_EDICTS - count, AREA_TRIGGERS);

	qsort(push_candidates, count, sizeof(push_candidates[0]),
		SV_PushCandidateCompare);

	return count;
}

/*
 * Objects need to be moved back on a failed push,
 * otherwise riders would continue to slide.
 */
static edict_t *
SV_Push(edict_t *pusher, vec3_t move, vec3_t amove)
{
	int i, candidate, candidate_count;
	edict_t *check;
	vec3_t org, forward, right, up;
	vec3_t realmins, realmaxs;

	if (!pusher)
	{
		return NULL;
	}

	/* clamp the move to 1/8 units, so the position will
	   be accurate for client side prediction */
	for (i = 0; i < 3; i++)
	{
		float temp;
		temp = move[i] * 8.0;

		if (temp > 0.0)
		{
			temp += 0.5;
		}
		else
		{
			temp -= 0.5;
		}

		move[i] = 0.125 * (int)temp;
	}

	/* we need this for pushing things later */
	VectorSubtract(vec3_origin, amove, org);
	AngleVectors(org, forward, right, up);

	if (!Pushed_Append(pusher))
	{
		return NULL;
	}

	VectorAdd(pusher->s.origin, move, pusher->s.origin);
	VectorAdd(pusher->s.angles, amove, pusher->s.angles);
	gi.linkentity(pusher);

	/* Create a real bounding box for
	   rotating brush models. */
	RealBoundingBox(pusher, realmins, realmaxs);

	/* optech2: only look at entities the area tree has near the move, not
	   every entity (500 pushers x 4000 entities was most of a frame) */
	candidate_count = SV_PushCandidates(pusher, move, realmins, realmaxs);

	/* see if any solid entities
	   are inside the final position */
	for (candidate = 0; candidate < candidate_count; candidate++)
	{
		check = push_candidates[candidate];

		if (!check->inuse)
		{
			continue;
		}

		/* optech2: rigid bodies are pushed by the physics world, which has
		   doors and lifts in it too; they never block a door */
		if ((check->movetype == MOVETYPE_PUSH) ||
			(check->movetype == MOVETYPE_STOP) ||
			(check->movetype == MOVETYPE_NONE) ||
			(check->movetype == MOVETYPE_NOCLIP) ||
			(check->movetype == MOVETYPE_PHYSICS))
		{
			continue;
		}

		if (!check->area.prev)
		{
			continue; /* not linked in anywhere */
		}

		/* if the entity is standing on the pusher,
		   it will definitely be moved */
		if (check->groundentity != pusher)
		{
			/* see if the ent needs to be tested */
			if ((check->absmin[0] >= realmaxs[0]) ||
				(check->absmin[1] >= realmaxs[1]) ||
				(check->absmin[2] >= realmaxs[2]) ||
				(check->absmax[0] <= realmins[0]) ||
				(check->absmax[1] <= realmins[1]) ||
				(check->absmax[2] <= realmins[2]))
			{
				continue;
			}

			/* see if the ent's bbox is inside
			   the pusher's final position */
			if (!SV_TestEntityPosition(check))
			{
				continue;
			}
		}

		if ((pusher->movetype == MOVETYPE_PUSH) ||
			(check->groundentity == pusher))
		{
			vec3_t org2, move2;

			if (!Pushed_Append(check))
			{
				continue;
			}

			/* try moving the contacted entity */
			VectorAdd(check->s.origin, move, check->s.origin);

			if (check->client)
			{
				check->client->ps.pmove.delta_angles[YAW] += amove[YAW];
			}

			/* figure movement due to the pusher's amove */
			VectorSubtract(check->s.origin, pusher->s.origin, org);
			org2[0] = DotProduct(org, forward);
			org2[1] = -DotProduct(org, right);

			/* Quirk for blocking Elevators when
			   running under amd64. This is most
			   likey  caused by a too high float
			   precision. -_-  */
			if (((pusher->s.number == 285) &&
					(Q_strcasecmp(level.mapname, "xcompnd2") == 0)) ||
				((pusher->s.number == 520) &&
					(Q_strcasecmp(level.mapname, "xsewer2") == 0)))
			{
				org2[2] = DotProduct(org, up) + 2;
			}
			else
			{
				org2[2] = DotProduct(org, up);
			}

			VectorSubtract(org2, org, move2);
			VectorAdd(check->s.origin, move2, check->s.origin);

			/* may have pushed them off an edge */
			if (check->groundentity != pusher)
			{
				check->groundentity = NULL;
			}

			if (!SV_TestEntityPosition(check))
			{
				gi.linkentity(check);
				continue;
			}

			/* if it is ok to leave in the old position, do it
			   this is only relevent for riding entities, not
			   pushed */
			VectorSubtract(check->s.origin, move, check->s.origin);

			if (!SV_TestEntityPosition(check))
			{
				Pushed_Pop();
				continue;
			}
		}

		Pushed_Undo();

		return check;
	}

	Pushed_TouchTriggers();

	return NULL;
}

/*
 * Bmodel objects don't interact with each
 * other, but push all box objects
 */
static void
SV_Physics_Pusher(edict_t *ent)
{
	edict_t *part, *obstacle;

	if (!ent)
	{
		return;
	}

	/* if not a team captain, so movement
	   will be handled elsewhere */
	if (ent->flags & FL_TEAMSLAVE)
	{
		return;
	}

	Pushed_Init();
	obstacle = NULL;

	/* make sure all team slaves can move before commiting
	   any moves or calling any think functions if the move
	   is blocked, all moved objects will be backed out */
	for (part = ent; part; part = part->teamchain)
	{
		vec3_t move, amove;

		if (VectorCompare(part->velocity, vec3_origin) &&
			VectorCompare(part->avelocity, vec3_origin))
		{
			continue;
		}

		vec3_t wantedMove;

		/* optech2: SV_Push rounds moves to 1/8 unit. At high tick rates
		   that loses distance every frame (doors stopped 3 units short at
		   60 Hz), so carry the rounded-off part into the next push. */
		VectorScale(part->velocity, level.ticktime, wantedMove);
		VectorAdd(wantedMove, part->push_remainder, wantedMove);
		VectorCopy(wantedMove, move);
		VectorScale(part->avelocity, level.ticktime, amove);

		obstacle = SV_Push(part, move, amove);
		if (obstacle)
		{
			break;
		}

		VectorSubtract(wantedMove, move, part->push_remainder); /* move now holds the rounded push */
	}

	if (part) /* move failed */
	{
		edict_t *mv;

		for (mv = ent; mv; mv = mv->teamchain)
		{
			if (mv->nextthink > 0)
			{
				mv->nextthink += level.ticktime;
			}
		}

		if (part->blocked)
		{
			part->blocked(part, obstacle);
		}
	}
	else
	{
		for (part = ent; part; part = part->teamchain)
		{
			/* prevent entities that are on trains that have gone away from thinking! */
			if (part->inuse)
			{
				SV_RunThink(part);
			}
		}
	}
}

/* ================================================================== */

/*
 * optech2: rigid bodies. The engine's physics world (Jolt) moves the body;
 * the entity follows it: place, turn and speed, then thinks as usual.
 */

/* gives ent a box body (half_size each way) that starts where it is, at
   its velocity and turn speed; false (it keeps its movetype) when physics
   is off or the engine has none */
qboolean
G_PhysicsBody(edict_t *ent, float half_size, float mass, float bounce)
{
	vec3_t half;
	int body;

	if (!ent || !g_physics || !g_physics->value || !gi_optech2 || !gi_optech2->PhysAddBox)
	{
		return false;
	}

	VectorSet(half, half_size, half_size, half_size);
	body = gi_optech2->PhysAddBox(ent->s.origin, ent->s.angles, half, mass, ent->velocity, ent->avelocity,
		bounce, 0.8f);

	if (!body)
	{
		return false;
	}

	G_PhysicsRemove(ent); /* a body it had before (a head thrown twice) */
	ent->phys_body = body;
	ent->movetype = MOVETYPE_PHYSICS;
	return true;
}

/* optech2: v turned by an alias model's angles, as drawn (yaw about z, pitch
   about y with positive nose down, roll about x the other way round) */
static void
G_PhysicsRotate(const vec3_t angles, const vec3_t in, vec3_t out)
{
	float yaw = angles[YAW] * (M_PI / 180.0f), pitch = angles[PITCH] * (M_PI / 180.0f);
	float roll = -angles[ROLL] * (M_PI / 180.0f);
	float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch), cr = cosf(roll), sr = sinf(roll);
	vec3_t a, b;

	/* roll about x */
	a[0] = in[0];
	a[1] = cr * in[1] - sr * in[2];
	a[2] = sr * in[1] + cr * in[2];
	/* pitch about y */
	b[0] = cp * a[0] + sp * a[2];
	b[1] = a[1];
	b[2] = -sp * a[0] + cp * a[2];
	/* yaw about z */
	out[0] = cy * b[0] - sy * b[1];
	out[1] = sy * b[0] + cy * b[1];
	out[2] = b[2];
}

/*
 * optech2: a solid prop (an exploding barrel, misc_physics_prop): a body
 * the size of its mins/maxs, whose middle may be off its origin (a barrel's
 * origin is at its foot). Players and monsters collide with its bbox, which
 * grows to fit the box as it turns. Its mass is ent->mass.
 */
qboolean
G_PhysicsProp(edict_t *ent, float bounce)
{
	vec3_t middle;
	int body, n;

	if (!ent || !g_physics || !g_physics->value || !gi_optech2 || !gi_optech2->PhysAddBox)
	{
		return false;
	}

	for (n = 0; n < 3; n++)
	{
		ent->phys_half[n] = 0.5f * (ent->maxs[n] - ent->mins[n]);
		ent->phys_offset[n] = 0.5f * (ent->maxs[n] + ent->mins[n]);
	}

	G_PhysicsRotate(ent->s.angles, ent->phys_offset, middle);
	VectorAdd(ent->s.origin, middle, middle);
	body = gi_optech2->PhysAddBox(middle, ent->s.angles, ent->phys_half, ent->mass > 0 ? (float)ent->mass : 100.0f,
		ent->velocity, ent->avelocity, bounce, 0.8f);

	if (!body)
	{
		return false;
	}

	G_PhysicsRemove(ent);
	ent->phys_body = body;
	ent->phys_solid = true;
	ent->movetype = MOVETYPE_PHYSICS;
	return true;
}

/* optech2: a push on a rigid body, as a change of speed for a body of mass
   20 (a gib); heavier ones change less (by the square root of the mass
   ratio, so a 400 barrel still moves) */
void
G_PhysicsPush(edict_t *ent, const vec3_t point, const vec3_t direction, float speed)
{
	vec3_t push;
	float mass;

	if (!ent || !ent->phys_body || !gi_optech2 || !gi_optech2->PhysImpulse)
	{
		return;
	}

	mass = (ent->mass > 0) ? (float)ent->mass : 20.0f;
	VectorNormalize2(direction, push);
	VectorScale(push, speed * sqrtf(20.0f * mass), push); /* mass times the speed change */
	gi_optech2->PhysImpulse(ent->phys_body, point, push);
}

/* optech2: a player or monster walking into a prop shoves it the way they
   go, at their speed scaled down by its weight (a barrel, 400, goes at
   half a player's 200; a light crate as fast as they walk) */
void
physics_prop_touch(edict_t *self, edict_t *other, const cplane_t *plane, const csurface_t *surf)
{
	vec3_t direction, speed_now;
	float wanted, along, push_mass;

	if (!self || !other || !self->phys_body || !(other->client || (other->svflags & SVF_MONSTER)) ||
		!gi_optech2 || !gi_optech2->PhysGetState)
	{
		return;
	}

	/* the way from them to it, flat */
	VectorSubtract(self->s.origin, other->s.origin, direction);
	direction[2] = 0;

	if (VectorNormalize(direction) < 0.001f)
	{
		return;
	}

	/* they must be going towards it. Quake's movement has already stopped
	   a player against it (their speed into it is 0 by now), so a player
	   facing it pushes at walking pace */
	wanted = DotProduct(other->velocity, direction);

	if (other->client)
	{
		vec3_t forward;

		AngleVectors(other->client->v_angle, forward, NULL, NULL);
		forward[2] = 0;
		VectorNormalize(forward);

		if (DotProduct(forward, direction) < 0.3f)
		{
			return;
		}

		wanted = Q_max(wanted, 160.0f);
	}
	else if (wanted < 20)
	{
		return;
	}

	push_mass = (other->mass > 0) ? (float)other->mass : 200.0f;
	wanted *= Q_min(1.0f, push_mass / (self->mass > 0 ? (float)self->mass : 100.0f));

	/* only what it lacks of that speed: touches come every frame */
	gi_optech2->PhysGetState(self->phys_body, NULL, NULL, speed_now, NULL);
	along = DotProduct(speed_now, direction);

	if (along >= wanted)
	{
		return;
	}

	/* G_PhysicsPush's speed is for a gib: undo its mass scaling */
	G_PhysicsPush(self, NULL, direction, (wanted - along) * sqrtf((self->mass > 0 ? (float)self->mass : 100.0f) / 20.0f));
}

/*
 * optech2: an item (a weapon, ammo, health, armour, a powerup, a key) as a
 * loose rigid body the size of its model: it tumbles when dropped, lies on
 * its widest face, and shots and blasts knock it about. It stays a trigger:
 * players still walk over it to take it (SV_Physics_Rigid keeps the touch box
 * over the model as it lies). still: a map item settling where it was placed.
 * CTF flags and techs keep their own movement (their return rules expect it).
 */
qboolean
G_PhysicsItem(edict_t *ent, qboolean still)
{
	vec3_t mins, maxs, middle;
	int body, n;

	if (!ent || !ent->item || !g_physics || !g_physics->value || !g_physics_items || !g_physics_items->value ||
		!gi_optech2 || !gi_optech2->PhysAddBox)
	{
		return false;
	}

	/* optech2: keys and power cubes stay put too: knocked into lava or a pit,
	   the level couldn't be finished */
	if (ent->item->flags & (IT_FLAG | IT_TECH | IT_KEY))
	{
		return false;
	}

	VectorSet(mins, -8, -8, -8);
	VectorSet(maxs, 8, 8, 8);

	if (ent->s.modelindex)
	{
		gi.GetModelInfo(ent->s.modelindex, NULL, mins, maxs);
	}

	for (n = 0; n < 3; n++)
	{
		/* thin things (a data disc) still need some thickness to rest on */
		ent->phys_half[n] = Q_max(0.5f * (maxs[n] - mins[n]), 1.5f);
		ent->phys_offset[n] = 0.5f * (maxs[n] + mins[n]);
	}

	if (still)
	{
		VectorClear(ent->velocity);
		VectorClear(ent->avelocity);
	}
	else
	{
		VectorSet(ent->avelocity, crandk() * 300, crandk() * 400, crandk() * 300);
	}

	G_PhysicsRotate(ent->s.angles, ent->phys_offset, middle);
	VectorAdd(ent->s.origin, middle, middle);

	/* a model mostly below its origin, near the floor, would start inside it
	   and fall through: start at the surface instead */
	if (gi.pointcontents(middle) & MASK_SOLID)
	{
		trace_t tr = gi.trace(ent->s.origin, NULL, NULL, middle, ent, MASK_SOLID);
		vec3_t back;

		VectorSubtract(ent->s.origin, middle, back);
		VectorNormalize(back);
		VectorAdd(tr.endpos, back, middle);
	}

	if (ent->mass <= 0)
	{
		ent->mass = 25; /* G_PhysicsPush's scale; light enough for a bullet to flick */
	}

	body = gi_optech2->PhysAddBox(middle, ent->s.angles, ent->phys_half, (float)ent->mass,
		ent->velocity, ent->avelocity, 0.25f, 0.8f);

	if (!body)
	{
		return false;
	}

	G_PhysicsRemove(ent);
	ent->phys_body = body;
	ent->phys_solid = false;
	ent->movetype = MOVETYPE_PHYSICS;
	ent->s.effects &= ~(EF_ROTATE | EF_BOB); /* it lies as it lands */
	return true;
}

/*
 * optech2: a bullet from start to end shoves the loose items on its path,
 * at the point it passes nearest each one's middle, so they spin as well.
 * Items are triggers, so shots go through them: they're found with
 * BoxEdicts along the path, a chunk at a time to keep each box small.
 * (Solid props and gibs that take damage get their push in T_Damage.)
 */
void
G_PhysicsShotPush(const vec3_t start, const vec3_t end, float speed)
{
	enum
	{
		MAX_LIST = 64,
		MAX_SHOVED = 16
	};
	const float chunk = 512, pad = 32;
	edict_t *list[MAX_LIST], *shoved[MAX_SHOVED];
	int num_shoved = 0;
	vec3_t dir;
	float length, from;

	if (!g_physics || !g_physics->value || !g_physics_items || !g_physics_items->value || !gi_optech2 ||
		!gi_optech2->PhysImpulse || !gi_optech2->PhysBodyCount || !gi_optech2->PhysBodyCount())
	{
		return;
	}

	VectorSubtract(end, start, dir);
	length = VectorNormalize(dir);

	if (length < 1)
	{
		return;
	}

	for (from = 0; (from < length) && (num_shoved < MAX_SHOVED); from += chunk)
	{
		vec3_t a, b, mins, maxs;
		int count, i, n;

		VectorMA(start, from, dir, a);
		VectorMA(start, Q_min(length, from + chunk), dir, b);

		for (i = 0; i < 3; i++)
		{
			mins[i] = Q_min(a[i], b[i]) - pad;
			maxs[i] = Q_max(a[i], b[i]) + pad;
		}

		count = gi.BoxEdicts(mins, maxs, list, MAX_LIST, AREA_TRIGGERS);

		for (n = 0; (n < count) && (num_shoved < MAX_SHOVED); n++)
		{
			edict_t *e = list[n];
			vec3_t middle, nearest, offset, miss;
			float along;
			int k;

			if (!e->inuse || !e->item || (e->movetype != MOVETYPE_PHYSICS) || !e->phys_body)
			{
				continue;
			}

			for (k = 0; k < num_shoved; k++)
			{
				if (shoved[k] == e)
				{
					break;
				}
			}

			if (k < num_shoved)
			{
				continue; /* already shoved from the last chunk */
			}

			G_PhysicsRotate(e->s.angles, e->phys_offset, offset);
			VectorAdd(e->s.origin, offset, middle);
			VectorSubtract(middle, start, miss);
			along = Q_max(0, Q_min(DotProduct(miss, dir), length));
			VectorMA(start, along, dir, nearest);
			VectorSubtract(middle, nearest, miss);

			if (VectorLength(miss) > VectorLength(e->phys_half))
			{
				continue; /* the box was a near miss */
			}

			G_PhysicsPush(e, nearest, dir, speed);
			shoved[num_shoved++] = e;
		}
	}
}

/* its body leaves the physics world (the entity is freed, or stops being one) */
void
G_PhysicsRemove(edict_t *ent)
{
	if (!ent || !ent->phys_body)
	{
		return;
	}

	if (gi_optech2 && gi_optech2->PhysRemove)
	{
		gi_optech2->PhysRemove(ent->phys_body);
	}

	ent->phys_body = 0;
}

/* an explosion: bodies near it fly off (strength: units per second at its middle) */
void
G_PhysicsRadialPush(const vec3_t center, float radius, float strength)
{
	if (gi_optech2 && gi_optech2->PhysRadialPush && gi_optech2->PhysBodyCount && gi_optech2->PhysBodyCount())
	{
		gi_optech2->PhysRadialPush(center, radius, strength);
	}
}

/* an organic gib's splat when it first lands hard (gib_touch's job for a
   tossed one) */
static void
SV_Physics_RigidLanding(edict_t *ent, const vec3_t old_velocity)
{
	vec3_t change;

	if (ent->touch != gib_touch)
	{
		return;
	}

	VectorSubtract(ent->velocity, old_velocity, change);

	if ((VectorLength(change) < 150) || (old_velocity[2] > -100))
	{
		return;
	}

	ent->touch = NULL;
	gi.sound(ent, CHAN_VOICE, gi.soundindex("misc/fhit3.wav"), 1, ATTN_NORM, 0);

	if (ent->s.modelindex == sm_meat_index)
	{
		ent->s.frame++;
		ent->think = gib_think;
		ent->nextthink = level.time + FRAMETIME;
	}
}

static void
SV_Physics_Rigid(edict_t *ent)
{
	vec3_t old_velocity, middle, offset;
	int asleep = 0;

	if (!ent)
	{
		return;
	}

	VectorCopy(ent->velocity, old_velocity);

	if (!gi_optech2 || !gi_optech2->PhysGetState ||
		!gi_optech2->PhysGetState(ent->phys_body, middle, ent->s.angles, ent->velocity, &asleep))
	{
		/* its body is gone (a save was loaded, or physics turned off):
		   a new one where it lies, or the stock movement */
		ent->phys_body = 0;
		VectorClear(ent->avelocity);
		VectorClear(ent->velocity);

		if (ent->phys_solid)
		{
			/* the box it was made with, back in its own turn */
			VectorSubtract(ent->phys_offset, ent->phys_half, ent->mins);
			VectorAdd(ent->phys_offset, ent->phys_half, ent->maxs);

			if (!G_PhysicsProp(ent, 0.2f))
			{
				ent->phys_solid = false;
				ent->movetype = MOVETYPE_STEP;
				VectorClear(ent->s.angles);
				gi.linkentity(ent);
			}
		}
		else if (ent->item)
		{
			/* optech2: an item: its model's box again, where it lies */
			if (!G_PhysicsItem(ent, true))
			{
				ent->movetype = MOVETYPE_TOSS;
			}
		}
		else if (!G_PhysicsBody(ent, 4, 20, 0.2f))
		{
			ent->movetype = MOVETYPE_BOUNCE;
		}

		SV_RunThink(ent);
		return;
	}

	/* its origin, from the box's middle */
	G_PhysicsRotate(ent->s.angles, ent->phys_offset, offset);
	VectorSubtract(middle, offset, ent->s.origin);

	/* a solid prop: its bbox fits the turned box (players and monsters
	   collide with boxes that don't turn) */
	if (ent->phys_solid && !asleep)
	{
		int i;

		for (i = 0; i < 3; i++)
		{
			vec3_t axis = {0, 0, 0}, turned;
			float reach = 0;
			int j;

			for (j = 0; j < 3; j++)
			{
				VectorClear(axis);
				axis[j] = ent->phys_half[j];
				G_PhysicsRotate(ent->s.angles, axis, turned);
				reach += fabsf(turned[i]);
			}

			ent->mins[i] = offset[i] - reach;
			ent->maxs[i] = offset[i] + reach;
		}
	}

	/* optech2: a loose item's touch box covers the model as it lies (a long
	   gun flat on the floor sticks out of the stock box), never smaller than
	   the stock box (so small items aren't grabbed from farther than before),
	   and reaches as high as a hovering item's did, so walking onto any part of
	   it picks it up */
	if (ent->item && !ent->phys_solid && (ent->solid == SOLID_TRIGGER) && !asleep)
	{
		const float margin = 12; /* height only: a bobbing item rose this much */
		vec3_t reach = {0, 0, 0};
		int i, j;

		for (j = 0; j < 3; j++)
		{
			vec3_t axis = {0, 0, 0}, turned;

			axis[j] = ent->phys_half[j];
			G_PhysicsRotate(ent->s.angles, axis, turned);

			for (i = 0; i < 3; i++)
			{
				reach[i] += fabsf(turned[i]);
			}
		}

		for (i = 0; i < 2; i++)
		{
			ent->mins[i] = offset[i] - Q_max(reach[i], 15);
			ent->maxs[i] = offset[i] + Q_max(reach[i], 15);
		}

		ent->mins[2] = offset[2] - reach[2] - 4;
		ent->maxs[2] = offset[2] + Q_max(reach[2] + margin, 24);
	}

	/* optech2: knocked 256 units (bounces and all, within 5 seconds) by a
	   player's explosion: the OpenTech2-only Ragdoll Physics achievement */
	if (ent->phys_launcher)
	{
		vec3_t moved;

		VectorSubtract(ent->s.origin, ent->phys_launch_origin, moved);
		ent->phys_launch_distance += VectorLength(moved);
		VectorCopy(ent->s.origin, ent->phys_launch_origin);

		if (ent->phys_launcher->inuse && ent->phys_launcher->client && (ent->phys_launch_distance >= 256))
		{
			G_GiveAchievement(ent->phys_launcher, "OT2_RAGDOLL_PHYSICS");
			ent->phys_launcher = NULL;
		}
		else if (level.time - ent->phys_launch_time > 5.0f)
		{
			ent->phys_launcher = NULL;
		}
	}

	/* out of the map (it slipped through a gap in the world): gone. Outside a
	   sealed map is solid (tested at the body's middle: its origin may sit on the
	   floor); past the far limit is out whatever the map (no fixed
	   +-4096 box: big maps reach further, and their items must stay) */
	if ((gi.pointcontents(middle) & CONTENTS_SOLID) || (fabsf(ent->s.origin[0]) > 65536) ||
		(fabsf(ent->s.origin[1]) > 65536) || (fabsf(ent->s.origin[2]) > 65536))
	{
		G_FreeEdict(ent);
		return;
	}

	if (!asleep)
	{
		gi.linkentity(ent);
		SV_Physics_RigidLanding(ent, old_velocity);
	}

	SV_RunThink(ent);
}

/*
 * Non moving objects can only think
 */
static void
SV_Physics_None(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	SV_RunThink(ent);
}

/*
 * A moving object that doesn't obey physics
 */
static void
SV_Physics_Noclip(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	if (!SV_RunThink(ent))
	{
		return;
	}

	VectorMA(ent->s.angles, level.ticktime, ent->avelocity, ent->s.angles);
	VectorMA(ent->s.origin, level.ticktime, ent->velocity, ent->s.origin);

	gi.linkentity(ent);
}

/* ================================================================== */

/* TOSS / BOUNCE */

/*
 * Toss, bounce, and fly movement.
 * When onground, do nothing.
 */
static void
SV_Physics_Toss(edict_t *ent)
{
	trace_t trace;
	vec3_t move;
	edict_t *slave;
	qboolean wasinwater;
	qboolean isinwater;
	vec3_t old_origin;

	if (!ent)
	{
		return;
	}

	SV_RunThink(ent);

	/* entities are very often freed during thinking */
	if (!ent->inuse)
	{
		return;
	}

	/* if not a team captain, so movement
	   will be handled elsewhere */
	if (ent->flags & FL_TEAMSLAVE)
	{
		return;
	}

	if (ent->velocity[2] > 0)
	{
		ent->groundentity = NULL;
	}

	/* check for the groundentity going away */
	if (ent->groundentity)
	{
		if (!ent->groundentity->inuse)
		{
			ent->groundentity = NULL;
		}
	}

	/* if onground, return without moving */
	if (ent->groundentity && (ent->gravity > 0.0))
	{
		return;
	}

	VectorCopy(ent->s.origin, old_origin);

	SV_CheckVelocity(ent);

	/* add gravity */
	if ((ent->movetype != MOVETYPE_FLY) &&
		(ent->movetype != MOVETYPE_FLYMISSILE) && (ent->movetype != MOVETYPE_WALLBOUNCE))
	{
		SV_AddGravity(ent);
	}

	/* move angles */
	VectorMA(ent->s.angles, level.ticktime, ent->avelocity, ent->s.angles);

	/* move origin */
	VectorScale(ent->velocity, level.ticktime, move);
	trace = SV_PushEntity(ent, move);

	if (!ent->inuse)
	{
		return;
	}

	if (trace.fraction < 1)
	{
		float backoff;

		if (ent->movetype == MOVETYPE_WALLBOUNCE)
		{
			backoff = 2.0;
		}
		else if (ent->movetype == MOVETYPE_BOUNCE)
		{
			backoff = 1.5;
		}
		else
		{
			backoff = 1;
		}

		ClipVelocity(ent->velocity, trace.plane.normal, ent->velocity, backoff);

		if (ent->movetype == MOVETYPE_WALLBOUNCE)
		{
			vectoangles(ent->velocity, ent->s.angles);
		}

		/* stop if on ground */
		if ((trace.plane.normal[2] > 0.7) &&
			(ent->movetype != MOVETYPE_WALLBOUNCE))
		{
			if ((ent->velocity[2] < 60) || (ent->movetype != MOVETYPE_BOUNCE))
			{
				ent->groundentity = trace.ent;
				ent->groundentity_linkcount = trace.ent->linkcount;
				VectorCopy(vec3_origin, ent->velocity);
				VectorCopy(vec3_origin, ent->avelocity);
			}
		}
	}

	/* check for water transition */
	wasinwater = (ent->watertype & MASK_WATER);
	ent->watertype = gi.pointcontents(ent->s.origin);
	isinwater = ent->watertype & MASK_WATER;

	if (isinwater)
	{
		ent->waterlevel = WATER_FEET;
	}
	else
	{
		ent->waterlevel = WATER_NONE;
	}

	/* Don't do the sounds for the camera */
	if (Q_stricmp(ent->classname, "chasecam"))
	{
		if (!wasinwater && isinwater)
		{
			/* don't play splash sound for entities already in water on level start */
			if (level.framenum > 3)
			{
				gi.positioned_sound(old_origin, g_edicts, CHAN_AUTO,
					gi.soundindex("misc/h2ohit1.wav"), 1, 1, 0);
			}
		}
		else if (wasinwater && !isinwater)
		{
			gi.positioned_sound(ent->s.origin, g_edicts, CHAN_AUTO,
				gi.soundindex("misc/h2ohit1.wav"), 1, 1, 0);
		}
	}

	/* move teamslaves */
	for (slave = ent->teamchain; slave; slave = slave->teamchain)
	{
		VectorCopy(ent->s.origin, slave->s.origin);
		gi.linkentity(slave);
	}
}

/* ================================================================== */

/* STEPPING MOVEMENT */

/*
 * Monsters freefall when they don't have a ground
 * entity, otherwise all movement is done with
 * discrete steps.
 *
 * This is also used for objects that have become
 * still on the ground, but  will fall if the floor
 * is pulled out from under them.
 */
static void
SV_AddRotationalFriction(edict_t *ent)
{
	int n;
	float adjustment;

	if (!ent)
	{
		return;
	}

	VectorMA(ent->s.angles, level.ticktime, ent->avelocity, ent->s.angles);
	adjustment = level.ticktime * sv_stopspeed->value * FRICTION;

	for (n = 0; n < 3; n++)
	{
		if (ent->avelocity[n] > 0)
		{
			ent->avelocity[n] -= adjustment;

			if (ent->avelocity[n] < 0)
			{
				ent->avelocity[n] = 0;
			}
		}
		else
		{
			ent->avelocity[n] += adjustment;

			if (ent->avelocity[n] > 0)
			{
				ent->avelocity[n] = 0;
			}
		}
	}
}

static void
SV_Physics_Step(edict_t *ent)
{
	qboolean wasonground;
	qboolean hitsound = false;
	float speed, newspeed, control;
	float friction;
	const edict_t *groundentity;
	vec3_t oldorig;

	if (!ent)
	{
		return;
	}

	/* airborn monsters should always check for ground */
	if (!ent->groundentity)
	{
		M_CheckGround(ent);
	}

	groundentity = ent->groundentity;

	SV_CheckVelocity(ent);

	if (groundentity)
	{
		wasonground = true;
	}
	else
	{
		wasonground = false;
	}

	if (ent->avelocity[0] || ent->avelocity[1] || ent->avelocity[2])
	{
		SV_AddRotationalFriction(ent);
	}

	/* add gravity except:
		- flying monsters
		- swimming monsters who are in the water */
	if (!wasonground)
	{
		if (!(ent->flags & FL_FLY))
		{
			if (!((ent->flags & FL_SWIM) && (ent->waterlevel > WATER_WAIST)))
			{
				if (ent->velocity[2] < sv_gravity->value * -0.1)
				{
					hitsound = true;
				}

				if (ent->waterlevel == WATER_NONE)
				{
					SV_AddGravity(ent);
				}
			}
		}
	}

	/* friction for flying monsters that have been given vertical velocity */
	if ((ent->flags & FL_FLY) && (ent->velocity[2] != 0))
	{
		speed = fabs(ent->velocity[2]);
		control = speed < sv_stopspeed->value ? sv_stopspeed->value : speed;
		friction = FRICTION / 3;
		newspeed = speed - (level.ticktime * control * friction);

		if (newspeed < 0)
		{
			newspeed = 0;
		}

		newspeed /= speed;
		ent->velocity[2] *= newspeed;
	}

	/* friction for flying monsters that have been given vertical velocity */
	if ((ent->flags & FL_SWIM) && (ent->velocity[2] != 0))
	{
		speed = fabs(ent->velocity[2]);
		control = speed < sv_stopspeed->value ? sv_stopspeed->value : speed;
		newspeed = speed - (level.ticktime * control * WATERFRICTION * ent->waterlevel);

		if (newspeed < 0)
		{
			newspeed = 0;
		}

		newspeed /= speed;
		ent->velocity[2] *= newspeed;
	}

	if (ent->velocity[2] || ent->velocity[1] || ent->velocity[0])
	{
		int mask;

		/* apply friction: let dead monsters who
		   aren't completely onground slide */
		if ((wasonground) || (ent->flags & (FL_SWIM | FL_FLY)))
		{
			if (!((ent->health <= 0.0) && !M_CheckBottom(ent)))
			{
				float *vel;

				vel = ent->velocity;
				speed = sqrt(vel[0] * vel[0] + vel[1] * vel[1]);

				if (speed)
				{
					friction = FRICTION;

					control = speed < sv_stopspeed->value ? sv_stopspeed->value : speed;
					newspeed = speed - level.ticktime * control * friction;

					if (newspeed < 0)
					{
						newspeed = 0;
					}

					newspeed /= speed;

					vel[0] *= newspeed;
					vel[1] *= newspeed;
				}
			}
		}

		if (ent->svflags & SVF_MONSTER)
		{
			mask = MASK_MONSTERSOLID;
		}
		else
		{
			mask = MASK_SOLID;
		}

		VectorCopy(ent->s.origin, oldorig);
		SV_FlyMove(ent, level.ticktime, mask);

		/* Evil hack to work around dead parasites (and maybe other monster)
		   falling through the worldmodel into the void. We copy the current
		   origin (see above) and after the SV_FlyMove() was performend we
		   checl if we're stuck in the world model. If yes we're undoing the
		   move. */
		if (!VectorCompare(ent->s.origin, oldorig))
		{
			trace_t tr;

			tr = gi.trace(ent->s.origin, ent->mins, ent->maxs, ent->s.origin, ent, mask);

			if (tr.startsolid)
			{
				VectorCopy(oldorig, ent->s.origin);
			}
		}

		gi.linkentity(ent);
		ent->gravity = 1.0;

		/*
		 * [Paril-KEX] this is something N64 does to avoid doors opening
		 * at the start of a level, which triggers some monsters to spawn.
		 */
		if (!level.is_n64 || level.time > level.ticktime)
		{
			G_TouchTriggers(ent);
		}

		if (!ent->inuse)
		{
			return;
		}

		if (ent->groundentity)
		{
			if (!wasonground)
			{
				if (hitsound)
				{
					gi.sound(ent, 0, gi.soundindex("world/land.wav"), 1, 1, 0);
				}
			}
		}
	}

	if (!ent->inuse) /* g_touchtrigger free problem */
	{
		return;
	}

	/* optech2: a monster on upside-down gravity (a stalker on the ceiling)
	   knocked off it falls down instead of floating up forever (re-release) */
	if ((ent->svflags & SVF_MONSTER) && (ent->gravityVector[2] > 0) &&
		wasonground && !ent->groundentity)
	{
		ent->gravityVector[2] = -1;
		ent->s.angles[ROLL] += 180.0f;

		if (ent->s.angles[ROLL] > 360.0f)
		{
			ent->s.angles[ROLL] -= 360.0f;
		}
	}

	SV_RunThink(ent);
}

/* ================================================================== */
static void
G_RunBmodelAnimation(edict_t *ent)
{
	int speed, style, start, end;
	bmodel_anim_t *anim;
	qboolean nowrap;

	anim = &ent->bmodel_anim;

	if (anim->currently_alternate != anim->alternate)
	{
		anim->currently_alternate = anim->alternate;
		anim->next_tick = 0;
	}

	if (level.time < anim->next_tick)
	{
		return;
	}

	if (anim->alternate)
	{
		speed = anim->alt_speed;
		style = anim->alt_style;
		start = anim->alt_start;
		end = anim->alt_end;
		nowrap = anim->alt_nowrap;
	}
	else
	{
		speed = anim->speed;
		style = anim->style;
		start = anim->start;
		end = anim->end;
		nowrap = anim->nowrap;
	}

	anim->next_tick = level.time + (float)speed / 1000.0;

	switch (style)
	{
		case BMODEL_ANIM_FORWARDS:
			if (end >= start)
			{
				ent->s.frame++;
			}
			else
			{
				ent->s.frame--;
			}
			break;
		case BMODEL_ANIM_BACKWARDS:
			if (end >= start)
			{
				ent->s.frame--;
			}
			else
			{
				ent->s.frame++;
			}
			break;
		case BMODEL_ANIM_RANDOM:
			ent->s.frame = start + randk() % (end + 1 - start);
			break;
	}

	if (nowrap)
	{
		if (end >= start)
		{
			ent->s.frame = Q_clamp(ent->s.frame, start, end);
		}
		else
		{
			ent->s.frame = Q_clamp(ent->s.frame, end, start);
		}
	}
	else
	{
		if (ent->s.frame < start)
		{
			ent->s.frame = end;
		}
		else if (ent->s.frame > end)
		{
			ent->s.frame = start;
		}
	}
}

void
G_RunEntity(edict_t *ent)
{
	vec3_t previous_origin;
	qboolean saved_origin;

	if (!ent)
	{
		return;
	}

	if (ent->movetype == MOVETYPE_STEP)
	{
		VectorCopy(ent->s.origin, previous_origin);
		saved_origin = true;
	}
	else
	{
		saved_origin = false;
	}

	if (ent->prethink)
	{
		ent->prethink(ent);
	}

	/* bmodel animation stuff runs first, so custom entities
	 * can override them */
	if (ent->bmodel_anim.enabled)
	{
		G_RunBmodelAnimation(ent);
	}

	switch ((int)ent->movetype)
	{
		// JABot[start]
		case MOVETYPE_WALK:
			SV_RunThink(ent);
			break;
		//[end]
		case MOVETYPE_PUSH:
		case MOVETYPE_STOP:
			SV_Physics_Pusher(ent);
			break;
		case MOVETYPE_NONE:
			SV_Physics_None(ent);
			break;
		case MOVETYPE_NOCLIP:
			SV_Physics_Noclip(ent);
			break;
		case MOVETYPE_STEP:
			SV_Physics_Step(ent);
			break;
		case MOVETYPE_TOSS:
		case MOVETYPE_BOUNCE:
		case MOVETYPE_FLY:
		case MOVETYPE_FLYMISSILE:
		case MOVETYPE_WALLBOUNCE:
			SV_Physics_Toss(ent);
			break;
		case MOVETYPE_NEWTOSS:
			SV_Physics_NewToss(ent);
			break;
		case MOVETYPE_PHYSICS:
			SV_Physics_Rigid(ent);
			break;
		default:
			gi.dprintf("%s:%d has bad movetype: %d\n",
				ent->classname, ent->s.number, ent->movetype);
			ent->movetype = MOVETYPE_NONE;
			SV_Physics_None(ent);
			break;
	}

	/* if we moved, check and fix origin if needed */
	/* also check inuse since entities are very often freed while thinking */
	if (saved_origin && ent->inuse && !VectorCompare(ent->s.origin, previous_origin))
	{
		trace_t trace;

		trace = gi.trace(ent->s.origin, ent->mins, ent->maxs,
			previous_origin, ent, MASK_MONSTERSOLID);

		if (trace.allsolid || trace.startsolid)
		{
			VectorCopy(previous_origin, ent->s.origin);
		}
	}
}

/*
 * Toss, bounce, and fly movement. When on ground and
 * no velocity, do nothing. With velocity, slide.
 */
static void
SV_Physics_NewToss(edict_t *ent)
{
	trace_t trace;
	vec3_t move;
	edict_t *slave;
	qboolean wasinwater;
	qboolean isinwater;
	float speed, newspeed;
	vec3_t old_origin;

	if (!ent)
	{
		return;
	}

	/* regular thinking */
	SV_RunThink(ent);

	/* if not a team captain, so movement will be handled elsewhere */
	if (ent->flags & FL_TEAMSLAVE)
	{
		return;
	}

	/* find out what we're sitting on. */
	VectorCopy(ent->s.origin, move);
	move[2] -= 0.25;
	trace = gi.trace(ent->s.origin, ent->mins, ent->maxs,
		move, ent, ent->clipmask);

	if (ent->groundentity && ent->groundentity->inuse)
	{
		ent->groundentity = trace.ent;
	}
	else
	{
		ent->groundentity = NULL;
	}

	/* if we're sitting on something flat and have no velocity of our own, return. */
	if (ent->groundentity && (trace.plane.normal[2] == 1.0) &&
		!ent->velocity[0] && !ent->velocity[1] && !ent->velocity[2])
	{
		return;
	}

	/* store the old origin */
	VectorCopy(ent->s.origin, old_origin);

	SV_CheckVelocity(ent);

	/* add gravity */
	SV_AddGravity(ent);

	if (ent->avelocity[0] || ent->avelocity[1] || ent->avelocity[2])
	{
		SV_AddRotationalFriction(ent);
	}

	/* add friction */
	speed = VectorLength(ent->velocity);

	if (ent->waterlevel) /* friction for water movement */
	{
		newspeed = speed - (WATERFRICTION * 6 * ent->waterlevel);

		if (newspeed < 0)
		{
			newspeed = 0;
		}

		newspeed /= speed;
		VectorScale(ent->velocity, newspeed, ent->velocity);
	}
	else if (!ent->groundentity) /* friction for air movement */
	{
		newspeed = speed - ((FRICTION));

		if (newspeed < 0)
		{
			newspeed = 0;
		}

		newspeed /= speed;
		VectorScale(ent->velocity, newspeed, ent->velocity);
	}
	else /* use ground friction */
	{
		newspeed = speed - (FRICTION * 6);

		if (newspeed < 0)
		{
			newspeed = 0;
		}

		newspeed /= speed;
		VectorScale(ent->velocity, newspeed, ent->velocity);
	}

	SV_FlyMove(ent, level.ticktime, ent->clipmask);
	gi.linkentity(ent);

	G_TouchTriggers(ent);

	/* check for water transition */
	wasinwater = (ent->watertype & MASK_WATER);
	ent->watertype = gi.pointcontents(ent->s.origin);
	isinwater = ent->watertype & MASK_WATER;

	if (isinwater)
	{
		ent->waterlevel = WATER_FEET;
	}
	else
	{
		ent->waterlevel = WATER_NONE;
	}

	if (!wasinwater && isinwater)
	{
		gi.positioned_sound(old_origin, g_edicts, CHAN_AUTO, gi.soundindex("misc/h2ohit1.wav"), 1, 1, 0);
	}
	else if (wasinwater && !isinwater)
	{
		gi.positioned_sound(ent->s.origin, g_edicts, CHAN_AUTO, gi.soundindex("misc/h2ohit1.wav"), 1, 1, 0);
	}

	/* move teamslaves */
	for (slave = ent->teamchain; slave; slave = slave->teamchain)
	{
		VectorCopy(ent->s.origin, slave->s.origin);
		gi.linkentity(slave);
	}
}
