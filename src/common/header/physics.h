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
 * optech2: rigid body physics (common/physics/physics.cpp, Jolt Physics).
 * Hybrid: players and monsters keep Quake II's box movement; the physics
 * world holds loose things (gibs, debris) that tumble, bounce and settle
 * on the map's solid brushes, pushed by explosions and shoved by players
 * and monsters (each one is a moving box in it, a "mover").
 *
 * Positions, sizes and speeds are in Quake units, angles in degrees as
 * entity_state_t angles of an alias model (pitch, yaw, roll).
 *
 * =======================================================================
 */

#ifndef COMMON_PHYSICS_H
#define COMMON_PHYSICS_H

#ifdef __cplusplus
extern "C"
{
#endif

	/* once at startup / shutdown */
	void Phys_Init(void);
	void Phys_Shutdown(void);

	/* a new map: empties the world and builds its solid brushes (after
	   CM_LoadMap); Phys_ClearWorld drops everything */
	void Phys_LoadMap(void);
	void Phys_ClearWorld(void);

	/* advances the world by seconds (one server frame) */
	void Phys_Step(float seconds);

	/* a loose box: half_size each way from its middle, which is at origin.
	   Returns its body number, 0 if it couldn't be made (the world is full,
	   or no map). Numbers are never used twice in a run of the engine, so a
	   number from a level or a save that's gone just isn't found. */
	int Phys_AddBox(const float *origin, const float *angles, const float *half_size, float mass,
		const float *velocity, const float *angular_velocity, float bounce, float friction);
	void Phys_Remove(int body);

	/* where a body is now; false if there's no such body */
	int Phys_GetState(int body, float *origin, float *angles, float *velocity, int *asleep);

	/* a push: impulse (mass times speed, Quake units) at point (NULL: its
	   middle) */
	void Phys_Impulse(int body, const float *point, const float *impulse);

	/* pushes every body within radius of center outwards, by strength (a speed
	   change in units per second) at the center, fading to 0 at radius */
	void Phys_RadialPush(const float *center, float radius, float strength);

	/* a player or monster: a box that moves bodies out of its way. key is
	   its entity number; Phys_SetMover makes it the first time. Movers not
	   set again for a frame are removed by Phys_Step. */
	void Phys_SetMover(int key, const float *origin, const float *mins, const float *maxs, const float *velocity);

	/* a brush entity (door, lift, train, rotating thing): its inline model
   ("*n" has model n) as a solid that moves to origin and angles each
   frame, pushing and carrying bodies. Like movers, ones not set again for
   a frame are removed by Phys_Step. */
	void Phys_SetPusher(int key, int model, const float *origin, const float *angles);

	int Phys_BodyCount(void);

	/* console "physics": what's in the world */
	void Phys_PrintInfo(void);

#ifdef __cplusplus
}
#endif

#endif
