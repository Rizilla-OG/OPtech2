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
 * optech2: the shared frontend (M3, the multi-threaded renderer). Once a
 * frame, after the view is set up and the leaves marked, it works out what
 * the frame draws, in one renderer-neutral list both backends read:
 *
 *  - the world: its visible surfaces from the BSP walk, sorted into opaque,
 *    translucent and sky, in the walk's order;
 *  - the entities: scale fixed, alias models outside the view culled, split
 *    into solid and translucent, in the scene's order.
 *
 * Vulkan and OpenGL 3 used to do this each in their own way; they now build
 * their texture chains and draw from these lists, so both see the same frame
 * and the frontend can later run on the main thread (and as jobs) while a
 * backend draws on its own thread. Only what this frame draws is listed,
 * never anything that scales with the map's size.
 *
 * =======================================================================
 */

#include "../ref_shared.h"

r_view_t r_view;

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

/* the BSP walk's callback: each visible surface into its list */
static void
R_FrontendFace(entity_t *currententity, msurface_t *surf, int clipflags)
{
	const int flags = surf->texinfo->flags;

	if (flags & SURF_SKY)
	{
		R_ViewPush((void ***)&r_view.sky, &r_view.num_sky, &r_view.max_sky, surf);
	}
	else if (flags & SURF_TRANSPARENT)
	{
		R_ViewPush((void ***)&r_view.alpha, &r_view.num_alpha, &r_view.max_alpha, surf);
	}
	else if (!(flags & SURF_NODRAW))
	{
		R_ViewPush((void ***)&r_view.opaque, &r_view.num_opaque, &r_view.max_opaque, surf);
	}
}

/* the world's visible surfaces; the leaves are marked and the frustum set */
static void
R_FrontendWorld(model_t *worldmodel, const refdef_t *refdef)
{
	r_view.num_opaque = 0;
	r_view.num_alpha = 0;
	r_view.num_sky = 0;
	r_view.world_drawn = false;

	if (!worldmodel || !r_drawworld->value || (refdef->rdflags & RDF_NOWORLDMODEL))
	{
		return;
	}

	/* auto cycle the world frame for texture animation */
	memset(&r_view.worldentity, 0, sizeof(r_view.worldentity));
	r_view.worldentity.frame = (int)(refdef->time * 2);
	r_view.worldentity.model = worldmodel;
	VectorCopy(refdef->vieworg, r_view.worldentity.origin);

	R_RecursiveWorldNode(&r_view.worldentity, worldmodel->nodes, ALIAS_XY_CLIP_MASK, R_FrontendFace);
	r_view.world_drawn = true;
}

/* the scene's entities that are drawn, solid and translucent apart */
static void
R_FrontendEntities(refdef_t *refdef)
{
	int i;

	r_view.num_solid = 0;
	r_view.num_translucent = 0;

	if (!r_drawentities->value)
	{
		return;
	}

	for (i = 0; i < refdef->num_entities; i++)
	{
		entity_t *entity = &refdef->entities[i];
		const model_t *model = entity->model;
		int j;

		for (j = 0; j < 3; j++)
		{
			/* fix scale */
			if (!entity->scale[j])
			{
				entity->scale[j] = 1.0f;
			}
		}

		/* an alias model out of view is not drawn (the view weapon always is) */
		if (!(entity->flags & RF_BEAM) && model && (model->type == mod_alias) &&
			!(entity->flags & RF_WEAPONMODEL))
		{
			vec3_t bbox[8];

			if (R_CullAliasModel(model, bbox, entity))
			{
				continue;
			}
		}

		if (entity->flags & (RF_TRANSLUCENT | RF_FLARE))
		{
			R_ViewPush((void ***)&r_view.translucent, &r_view.num_translucent, &r_view.max_translucent,
				entity);
		}
		else
		{
			R_ViewPush((void ***)&r_view.solid, &r_view.num_solid, &r_view.max_solid, entity);
		}
	}
}

/* what this frame draws: after the view setup and R_MarkLeaves */
void
R_FrontendBuildView(model_t *worldmodel, refdef_t *refdef)
{
	R_FrontendWorld(worldmodel, refdef);
	R_FrontendEntities(refdef);
}

void
R_FrontendShutdown(void)
{
	free(r_view.opaque);
	free(r_view.alpha);
	free(r_view.sky);
	free(r_view.solid);
	free(r_view.translucent);
	memset(&r_view, 0, sizeof(r_view));
}
