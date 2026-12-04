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
 * optech2: the shared frontend (M3, the multi-threaded renderer). For each 3D
 * view it works out what the view draws, in one renderer-neutral list both
 * backends read:
 *
 *  - the world: its visible surfaces from the BSP walk, sorted into opaque,
 *    translucent and sky, in the walk's order;
 *  - the entities: scale fixed, alias models outside the view culled, split
 *    into solid and translucent, in the scene's order.
 *
 * It runs on the main thread (FrontendFrame, called as the client hands over
 * a view), while the render thread draws the frame before: the Doom 3 BFG
 * split. So it keeps state of its own, apart from the backend's: its own
 * frustum and clip planes, its own frame count for the surfaces it marks, and
 * a ring of view slots it writes into. A view's number travels with the frame
 * in the command list (refdef_t.frontend_view); the backend draws from that
 * slot. Entities are listed by index, as the backend draws from its own copy
 * of the scene. A view without a number (or a slot written over) is built by
 * the backend itself, as before. Entity culling runs as jobs on every core.
 *
 * Only what a view draws is listed, never anything that scales with the
 * map's size.
 *
 * =======================================================================
 */

#include "../ref_shared.h"

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#else
#include <SDL2/SDL.h>
#endif

/* views in flight: the frame being built, the one the render thread draws and
   some to spare for more than one view a frame (the menu's player model) */
#define FRONTEND_VIEW_SLOTS 32

/* the frontend's view of the world: its own culling state */
typedef struct
{
	vec3_t origin, forward, right, up;
	cplane_t frustum[4]; /* frustum planes, for boxes */
	clipplane_t clip[4]; /* view-space clip planes, for the walk's trivial accept */
	int clip_indexes[4][6];
	const byte *areabits;
	int framecount; /* marks the surfaces this view's leaves see */
} r_frontend_cull_t;

/* one view's lists; the world's surfaces as pointers (map data), the
   entities as indices into the view's entity list */
typedef struct
{
	int sequence; /* the view number it holds, 0 = none */
	qboolean world_drawn;
	msurface_t **opaque, **alpha, **sky;
	int num_opaque, max_opaque, num_alpha, max_alpha, num_sky, max_sky;
	int *solid, *translucent;
	int num_solid, max_solid, num_translucent, max_translucent;
	byte *culled; /* per entity, filled by the culling jobs */
	int max_culled;
} r_frontend_slot_t;

r_view_t r_view;

static r_frontend_slot_t frontend_slots[FRONTEND_VIEW_SLOTS + 1]; /* the last: the backend's own */
static int frontend_sequence;
static int frontend_framecount = 0x40000000; /* apart from r_framecount, which the backend counts */

/* add to a growing list of pointers */
static void
R_ViewPush(void ***list, int *count, int *capacity, void *item)
{
	if (*count >= *capacity)
	{
		const int grown = (*capacity > 0) ? (*capacity * 2) : 1024;
		void **resized = realloc(*list, grown * sizeof(void *));

		if (!resized)
		{
			Com_Error(ERR_FATAL, "%s: can't allocate %d entries", __func__, grown);
			return;
		}

		*list = resized;
		*capacity = grown;
	}

	(*list)[(*count)++] = item;
}

/* add to a growing list of entity indices */
static void
R_ViewPushIndex(int **list, int *count, int *capacity, int item)
{
	if (*count >= *capacity)
	{
		const int grown = (*capacity > 0) ? (*capacity * 2) : 256;
		int *resized = realloc(*list, grown * sizeof(int));

		if (!resized)
		{
			Com_Error(ERR_FATAL, "%s: can't allocate %d entries", __func__, grown);
			return;
		}

		*list = resized;
		*capacity = grown;
	}

	(*list)[(*count)++] = item;
}

/* the screen's edges as view-space clip planes, with the index tables for the
   fast box tests (as R_TransformFrustum, into the frontend's own state) */
static void
R_FrontendClipPlanes(r_frontend_cull_t *cull, float fov_x, float fov_y)
{
	const float horizontal = 2 * tan(fov_x / 360 * M_PI);
	const float vertical = 2 * tan(fov_y / 360 * M_PI);
	vec3_t edges[4];
	int i;

	/* left, right, top and bottom, at Z = 1.0 (as SetupScreenEdge) */
	VectorSet(edges[0], -1.0 / (XCENTERING * horizontal), 0, 1);
	VectorSet(edges[1], 1.0 / ((1.0 - XCENTERING) * horizontal), 0, 1);
	VectorSet(edges[2], 0, -1.0 / (YCENTERING * vertical), 1);
	VectorSet(edges[3], 0, 1.0 / ((1.0 - YCENTERING) * vertical), 1);

	for (i = 0; i < 4; i++)
	{
		vec3_t v;
		int j;

		VectorNormalize(edges[i]);

		v[0] = edges[i][2];
		v[1] = -edges[i][0];
		v[2] = edges[i][1];

		for (j = 0; j < 3; j++)
		{
			cull->clip[i].normal[j] = v[1] * cull->right[j] + v[2] * cull->up[j] + v[0] * cull->forward[j];
		}

		cull->clip[i].dist = DotProduct(cull->origin, cull->clip[i].normal);

		for (j = 0; j < 3; j++)
		{
			if (cull->clip[i].normal[j] < 0)
			{
				cull->clip_indexes[i][j] = j;
				cull->clip_indexes[i][j + 3] = j + 3;
			}
			else
			{
				cull->clip_indexes[i][j] = j + 3;
				cull->clip_indexes[i][j + 3] = j;
			}
		}
	}
}

static qboolean
R_FrontendCullBox(const r_frontend_cull_t *cull, const float *mins, const float *maxs)
{
	int i;

	for (i = 0; i < 4; i++)
	{
		if (BOX_ON_PLANE_SIDE(mins, maxs, &cull->frustum[i]) == 2)
		{
			return true;
		}
	}

	return false;
}

/* a visible surface into its list */
static void
R_FrontendFace(r_frontend_slot_t *slot, msurface_t *surf)
{
	const int flags = surf->texinfo->flags;

	if (flags & SURF_SKY)
	{
		R_ViewPush((void ***)&slot->sky, &slot->num_sky, &slot->max_sky, surf);
	}
	else if (flags & SURF_TRANSPARENT)
	{
		R_ViewPush((void ***)&slot->alpha, &slot->num_alpha, &slot->max_alpha, surf);
	}
	else if (!(flags & SURF_NODRAW))
	{
		R_ViewPush((void ***)&slot->opaque, &slot->num_opaque, &slot->max_opaque, surf);
	}
}

/* the BSP walk, front to back (as R_RecursiveWorldNode, on the frontend's state) */
static void
R_FrontendWalk(r_frontend_slot_t *slot, const r_frontend_cull_t *cull, const model_t *world, mnode_t *node,
	int clipflags)
{
	int c, side, sidebit;
	msurface_t *surf;
	const cplane_t *plane;
	float dot;

	if (node->contents == CONTENTS_SOLID)
	{
		return; /* solid */
	}

	if (node->visframe != r_visframecount)
	{
		return;
	}

	if (r_cull->value && R_FrontendCullBox(cull, node->minmaxs, node->minmaxs + 3))
	{
		return;
	}

	/* cull the clipping planes if not trivial accept */
	if (clipflags)
	{
		int i;

		for (i = 0; i < 4; i++)
		{
			const int *pindex = cull->clip_indexes[i];
			vec3_t rejectpt, acceptpt;
			float d;

			if (!(clipflags & (1 << i)))
			{
				continue; /* don't need to clip against it */
			}

			rejectpt[0] = node->minmaxs[pindex[0]];
			rejectpt[1] = node->minmaxs[pindex[1]];
			rejectpt[2] = node->minmaxs[pindex[2]];

			d = DotProduct(rejectpt, cull->clip[i].normal) - cull->clip[i].dist;

			if (d <= 0)
			{
				return;
			}

			acceptpt[0] = node->minmaxs[pindex[3 + 0]];
			acceptpt[1] = node->minmaxs[pindex[3 + 1]];
			acceptpt[2] = node->minmaxs[pindex[3 + 2]];

			d = DotProduct(acceptpt, cull->clip[i].normal) - cull->clip[i].dist;

			if (d >= 0)
			{
				clipflags &= ~(1 << i); /* node is entirely on screen */
			}
		}
	}

	/* if a leaf node, mark its surfaces */
	if (node->contents != CONTENTS_NODE)
	{
		mleaf_t *pleaf = (mleaf_t *)node;
		msurface_t **mark;

		/* check for door connected areas */
		if (!R_AreaVisible(cull->areabits, pleaf))
		{
			return; /* not visible */
		}

		mark = pleaf->firstmarksurface;
		c = pleaf->nummarksurfaces;

		if (c)
		{
			do
			{
				(*mark)->visframe = cull->framecount;
				mark++;
			} while (--c);
		}

		return;
	}

	/* node is just a decision point, so go down the apropriate
	   sides find which side of the node we are on */
	plane = node->plane;

	switch (plane->type)
	{
		case PLANE_X:
			dot = cull->origin[0] - plane->dist;
			break;
		case PLANE_Y:
			dot = cull->origin[1] - plane->dist;
			break;
		case PLANE_Z:
			dot = cull->origin[2] - plane->dist;
			break;
		default:
			dot = DotProduct(cull->origin, plane->normal) - plane->dist;
			break;
	}

	if (dot >= 0)
	{
		side = 0;
		sidebit = 0;
	}
	else
	{
		side = 1;
		sidebit = SURF_PLANEBACK;
	}

	/* recurse down the children, front side first */
	R_FrontendWalk(slot, cull, world, node->children[side], clipflags);

	if ((node->numsurfaces + node->firstsurface) > world->numsurfaces)
	{
		return; /* a broken node (R_RecursiveWorldNode says so) */
	}

	for (c = node->numsurfaces, surf = world->surfaces + node->firstsurface; c; c--, surf++)
	{
		if (surf->visframe != cull->framecount)
		{
			continue;
		}

		if ((surf->flags & SURF_PLANEBACK) != sidebit)
		{
			continue; /* wrong side */
		}

		R_FrontendFace(slot, surf);
	}

	/* recurse down the back side */
	R_FrontendWalk(slot, cull, world, node->children[!side], clipflags);
}

/* the world's visible surfaces */
static void
R_FrontendWorld(r_frontend_slot_t *slot, const r_frontend_cull_t *cull, model_t *worldmodel,
	const refdef_t *refdef)
{
	slot->num_opaque = 0;
	slot->num_alpha = 0;
	slot->num_sky = 0;
	slot->world_drawn = false;

	if (!worldmodel || !r_drawworld->value || (refdef->rdflags & RDF_NOWORLDMODEL))
	{
		return;
	}

	R_FrontendWalk(slot, cull, worldmodel, worldmodel->nodes, ALIAS_XY_CLIP_MASK);
	slot->world_drawn = true;
}

/* the culling jobs: an alias model out of view is left out (the view weapon never) */
typedef struct
{
	const refdef_t *refdef;
	const r_frontend_cull_t *cull;
	byte *culled;
} r_frontend_cull_job_t;

static void
R_FrontendCullJob(size_t start, size_t end, void *user)
{
	const r_frontend_cull_job_t *job = user;
	size_t i;

	for (i = start; i < end; i++)
	{
		entity_t *entity = &job->refdef->entities[i];
		const model_t *model = entity->model;

		job->culled[i] = (!(entity->flags & RF_BEAM) && model && (model->type == mod_alias) &&
						  !(entity->flags & RF_WEAPONMODEL) && R_CullAliasModelPlanes(job->cull->frustum, model, entity));
	}
}

/* frames outside a model's, set to 0 with a note (before the jobs: they don't print) */
static void
R_FrontendCheckAlias(entity_t *entity)
{
	const model_t *model = entity->model;
	const dmdx_t *header;

	if ((entity->flags & RF_BEAM) || !model || (model->type != mod_alias))
	{
		return;
	}

	header = (const dmdx_t *)model->extradata;

	if (!header)
	{
		Com_Printf("%s %s: Model is not fully loaded\n", __func__, model->name);
		return;
	}

	if ((entity->frame >= header->num_frames) || (entity->frame < 0))
	{
		Com_DPrintf("%s %s: no such frame %d\n", __func__, model->name, entity->frame);
		entity->frame = 0;
	}

	if ((entity->oldframe >= header->num_frames) || (entity->oldframe < 0))
	{
		Com_DPrintf("%s %s: no such oldframe %d\n", __func__, model->name, entity->oldframe);
		entity->oldframe = 0;
	}
}

/* the view's drawn entities, solid and translucent apart */
static void
R_FrontendEntities(r_frontend_slot_t *slot, const r_frontend_cull_t *cull, const refdef_t *refdef)
{
	r_frontend_cull_job_t job;
	int i;

	slot->num_solid = 0;
	slot->num_translucent = 0;

	if (!r_drawentities->value || (refdef->num_entities <= 0) || !refdef->entities)
	{
		return;
	}

	if (refdef->num_entities > slot->max_culled)
	{
		byte *resized = realloc(slot->culled, refdef->num_entities);

		if (!resized)
		{
			Com_Error(ERR_FATAL, "%s: can't allocate %d entries", __func__, refdef->num_entities);
			return;
		}

		slot->culled = resized;
		slot->max_culled = refdef->num_entities;
	}

	for (i = 0; i < refdef->num_entities; i++)
	{
		entity_t *entity = &refdef->entities[i];
		int j;

		for (j = 0; j < 3; j++)
		{
			/* fix scale */
			if (!entity->scale[j])
			{
				entity->scale[j] = 1.0f;
			}
		}

		R_FrontendCheckAlias(entity);
	}

	job.refdef = refdef;
	job.cull = cull;
	job.culled = slot->culled;
	R_ParallelTasks(refdef->num_entities, 64, R_FrontendCullJob, &job, __func__);

	for (i = 0; i < refdef->num_entities; i++)
	{
		if (slot->culled[i])
		{
			continue;
		}

		/* optech2: the gun in your hands belongs to the screen's view only */
		if ((refdef->view_target > 0) && (refdef->entities[i].flags & RF_WEAPONMODEL))
		{
			continue;
		}

		if (refdef->entities[i].flags & (RF_TRANSLUCENT | RF_FLARE))
		{
			R_ViewPushIndex(&slot->translucent, &slot->num_translucent, &slot->max_translucent, i);
		}
		else
		{
			R_ViewPushIndex(&slot->solid, &slot->num_solid, &slot->max_solid, i);
		}
	}
}

/* builds a view into a slot: clusters, leaves, culling state, lists */
static void
R_FrontendBuild(r_frontend_slot_t *slot, model_t *worldmodel, const refdef_t *refdef)
{
	r_frontend_cull_t cull;
	const qboolean world = worldmodel && !(refdef->rdflags & RDF_NOWORLDMODEL);

	VectorCopy(refdef->vieworg, cull.origin);
	AngleVectors(refdef->viewangles, cull.forward, cull.right, cull.up);
	R_FrustumPlanes(cull.frustum, cull.up, cull.forward, cull.right, cull.origin, refdef->fov_x, refdef->fov_y);
	R_FrontendClipPlanes(&cull, refdef->fov_x, refdef->fov_y);
	cull.areabits = refdef->areabits;
	cull.framecount = ++frontend_framecount;

	if (world)
	{
		R_SetClustersFlags(worldmodel, cull.origin, refdef->rdflags);
		R_MarkLeaves(worldmodel);
	}

	R_FrontendWorld(slot, &cull, worldmodel, refdef);
	R_FrontendEntities(slot, &cull, refdef);
}

/* the main thread's call (refexport FrontendFrame): builds the view the client
   hands over; returns its number for the command list (0: not built) */
/* optech2: building a view writes shared state (the visframe counters and the
   node and leaf marks, frontend_framecount): the main thread's frontend and
   the render thread's rebuild of a view that was written over must take turns */
static int frontend_build_lock;

static void
R_FrontendLockedBuild(r_frontend_slot_t *slot, model_t *worldmodel, const refdef_t *refdef)
{
	while (!Q_AtomicCompareAndSwapInt(&frontend_build_lock, 0, 1))
	{
		/* only when the render thread rebuilds a view, which is rare */
	}

	R_FrontendBuild(slot, worldmodel, refdef);
	Q_AtomicStoreInt(&frontend_build_lock, 0);
}

int
R_FrontendFrame(model_t *worldmodel, const refdef_t *refdef)
{
	r_frontend_slot_t *slot;

	if (!refdef)
	{
		return 0;
	}

	if (++frontend_sequence <= 0)
	{
		frontend_sequence = 1;
	}

	slot = &frontend_slots[frontend_sequence % FRONTEND_VIEW_SLOTS];
	slot->sequence = 0; /* not usable while it's rewritten */
	R_FrontendLockedBuild(slot, worldmodel, refdef);
	slot->sequence = frontend_sequence;

	return frontend_sequence;
}

/* the backend's side, once a view, after its own view setup: the frontend's
   lists into r_view (built here if the frontend didn't, as before) */
void
R_FrontendUseView(model_t *worldmodel, refdef_t *refdef)
{
	const r_frontend_slot_t *slot = NULL;
	int i;

	if (refdef->frontend_view > 0)
	{
		slot = &frontend_slots[refdef->frontend_view % FRONTEND_VIEW_SLOTS];

		if (slot->sequence != refdef->frontend_view)
		{
			static qboolean warned;

			if (!warned)
			{
				R_Printf(PRINT_ALL, "%s: view %d was written over; built again\n", __func__,
					refdef->frontend_view);
				warned = true;
			}

			slot = NULL;
		}
	}

	if (!slot)
	{
		r_frontend_slot_t *own = &frontend_slots[FRONTEND_VIEW_SLOTS];

		R_FrontendLockedBuild(own, worldmodel, refdef);
		slot = own;
	}

	/* auto cycle the world frame for texture animation */
	memset(&r_view.worldentity, 0, sizeof(r_view.worldentity));
	r_view.worldentity.frame = (int)(refdef->time * 2);
	r_view.worldentity.model = worldmodel;
	VectorCopy(refdef->vieworg, r_view.worldentity.origin);

	r_view.world_drawn = slot->world_drawn;
	r_view.opaque = slot->opaque;
	r_view.num_opaque = slot->num_opaque;
	r_view.alpha = slot->alpha;
	r_view.num_alpha = slot->num_alpha;
	r_view.sky = slot->sky;
	r_view.num_sky = slot->num_sky;

	/* the entities, from this view's own copy of the scene */
	r_view.num_solid = 0;
	r_view.num_translucent = 0;

	for (i = 0; i < slot->num_solid; i++)
	{
		if (slot->solid[i] < refdef->num_entities)
		{
			R_ViewPush((void ***)&r_view.solid, &r_view.num_solid, &r_view.max_solid,
				&refdef->entities[slot->solid[i]]);
		}
	}

	for (i = 0; i < slot->num_translucent; i++)
	{
		if (slot->translucent[i] < refdef->num_entities)
		{
			R_ViewPush((void ***)&r_view.translucent, &r_view.num_translucent, &r_view.max_translucent,
				&refdef->entities[slot->translucent[i]]);
		}
	}
}

void
R_FrontendShutdown(void)
{
	int i;

	for (i = 0; i <= FRONTEND_VIEW_SLOTS; i++)
	{
		r_frontend_slot_t *slot = &frontend_slots[i];

		free(slot->opaque);
		free(slot->alpha);
		free(slot->sky);
		free(slot->solid);
		free(slot->translucent);
		free(slot->culled);
	}

	memset(frontend_slots, 0, sizeof(frontend_slots));
	free(r_view.solid);
	free(r_view.translucent);
	memset(&r_view, 0, sizeof(r_view));
}

/* optech2: r_framestats 1: where a 3D view's time goes, averaged and printed
   every 2 seconds: the scene copy, the frontend (lights, view setup, leaves,
   the draw lists) and the drawing. Measured to plan the frontend's jobs */
static cvar_t *r_framestats;
static double framestats_copy, framestats_frontend, framestats_draw;
static int framestats_views;
static Uint64 framestats_since;

double
R_FrameStatsNow(void)
{
	return (double)SDL_GetPerformanceCounter() * 1000000.0 / (double)SDL_GetPerformanceFrequency();
}

void
R_FrameStatsView(double start, double copied, double built, double drawn)
{
	Uint64 now;

	if (!r_framestats)
	{
		r_framestats = ri.Cvar_Get("r_framestats", "0", 0);
	}

	if (!r_framestats->value)
	{
		framestats_views = 0;
		return;
	}

	framestats_copy += copied - start;
	framestats_frontend += built - copied;
	framestats_draw += drawn - built;
	framestats_views++;

	now = SDL_GetTicks();

	if (!framestats_since)
	{
		framestats_since = now;
	}

	if (now - framestats_since >= 2000)
	{
		R_Printf(PRINT_ALL, "framestats view (us): copy %.1f, frontend %.1f, draw %.1f (%d views)\n",
			framestats_copy / framestats_views, framestats_frontend / framestats_views,
			framestats_draw / framestats_views, framestats_views);
		framestats_copy = framestats_frontend = framestats_draw = 0;
		framestats_views = 0;
		framestats_since = now;
	}
}
