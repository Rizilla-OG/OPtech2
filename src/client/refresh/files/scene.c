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
 * optech2: the scene a frame draws, copied into the renderer's own memory
 * (M3, the multi-threaded renderer, step 1). The client's refdef_t points
 * at its arrays of entities, lights, particles, light styles and area bits,
 * which it rewrites every frame; once the renderer draws on its own thread,
 * it must never read them. R_CopyScene makes a self-contained copy: the
 * refdef and every array it points to, with the entities' joint names in
 * a string pool, so nothing in it points back into the client.
 *
 * =======================================================================
 */

#include "../ref_shared.h"

#define SCENE_JOINT_NAME 64 /* an animation layer's joint name, at most */

typedef struct
{
	refdef_t refdef;
	entity_t entities[MAX_ENTITIES];
	dlight_t dlights[MAX_DLIGHTS];
	particle_t particles[MAX_PARTICLES];
	lightstyle_t lightstyles[MAX_LIGHTSTYLES];
	byte areabits[MAX_MAP_AREAS / 8];
	char joint_names[MAX_ENTITIES][SCENE_JOINT_NAME];
} r_scene_t;

/* one copy for now; the threaded renderer will fill one while it draws the other */
static r_scene_t r_scene;

static int
R_SceneCount(int count, int most)
{
	return (count < 0) ? 0 : (count > most) ? most
											: count;
}

/* a copy of the scene that points only into renderer memory */
const refdef_t *
R_CopyScene(const refdef_t *fd)
{
	r_scene_t *scene = &r_scene;

	scene->refdef = *fd;

	scene->refdef.num_entities = R_SceneCount(fd->num_entities, MAX_ENTITIES);
	scene->refdef.num_dlights = R_SceneCount(fd->num_dlights, MAX_DLIGHTS);
	scene->refdef.num_particles = R_SceneCount(fd->num_particles, MAX_PARTICLES);

	if (fd->entities && scene->refdef.num_entities)
	{
		memcpy(scene->entities, fd->entities, sizeof(entity_t) * scene->refdef.num_entities);

		int i;

		for (i = 0; i < scene->refdef.num_entities; i++)
		{
			entity_t *entity = &scene->entities[i];

			if (entity->layer_joint)
			{
				Q_strlcpy(scene->joint_names[i], entity->layer_joint, SCENE_JOINT_NAME);
				entity->layer_joint = scene->joint_names[i];
			}
		}
	}

	scene->refdef.entities = scene->entities;

	if (fd->dlights && scene->refdef.num_dlights)
	{
		memcpy(scene->dlights, fd->dlights, sizeof(dlight_t) * scene->refdef.num_dlights);
	}

	scene->refdef.dlights = scene->dlights;

	if (fd->particles && scene->refdef.num_particles)
	{
		memcpy(scene->particles, fd->particles, sizeof(particle_t) * scene->refdef.num_particles);
	}

	scene->refdef.particles = scene->particles;

	if (fd->lightstyles)
	{
		memcpy(scene->lightstyles, fd->lightstyles, sizeof(scene->lightstyles));
		scene->refdef.lightstyles = scene->lightstyles;
	}

	if (fd->areabits)
	{
		memcpy(scene->areabits, fd->areabits, sizeof(scene->areabits));
		scene->refdef.areabits = scene->areabits;
	}

	return &scene->refdef;
}
