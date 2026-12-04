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
 * optech2: rigid body physics with Jolt Physics (jolt/, MIT license); the
 * engine sees the C functions in header/physics.h.
 *
 * Units: Jolt is tuned for metres (its contact margins are centimetres),
 * so Quake units are divided by 32 on the way in (a player is 1.75 m
 * tall) and multiplied on the way out. Quake's z is up, and so is the
 * gravity here (sv_gravity, scaled the same way).
 *
 * Layers: the world (static), loose bodies (gibs, debris) and movers
 * (players and monsters, kinematic boxes moved each frame). Bodies hit
 * the world, each other and movers; movers hit only bodies.
 *
 * =======================================================================
 */

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/STLAlignedAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <thread>
#include <unordered_map>
#include <vector>

#include "../header/physics.h"

extern "C"
{
	void Com_Printf(const char *fmt, ...);
	float Cvar_VariableValue(const char *var_name);
	int CM_ForEachSolidTriangle(int contents_mask, void (*emit)(const float *a, const float *b, const float *c, void *user),
		void *user);
	int CM_ForEachModelTriangle(int model, const float *offset, int contents_mask,
		void (*emit)(const float *a, const float *b, const float *c, void *user), void *user);
	float CM_NavTrace(const float *start, const float *end, const float *mins, const float *maxs, int contents_mask,
		float *endpos);
}

/* the contents that stop bodies: solid and windows (as MASK_SOLID) */
#define PHYS_SOLID_CONTENTS (1 | 2)

#define PHYS_MAX_BODIES 4096
#define PHYS_METRES_PER_UNIT (1.0f / 32.0f)

using namespace JPH;

namespace
{
namespace Layers
{
constexpr ObjectLayer WORLD = 0;
constexpr ObjectLayer LOOSE = 1;
constexpr ObjectLayer MOVER = 2;
constexpr ObjectLayer COUNT = 3;
} // namespace Layers

namespace BroadLayers
{
constexpr BroadPhaseLayer WORLD(0);
constexpr BroadPhaseLayer MOVING(1);
constexpr uint COUNT = 2;
} // namespace BroadLayers

class BroadPhaseLayers final : public BroadPhaseLayerInterface
{
  public:
	uint GetNumBroadPhaseLayers() const override
	{
		return BroadLayers::COUNT;
	}

	BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer layer) const override
	{
		return (layer == Layers::WORLD) ? BroadLayers::WORLD : BroadLayers::MOVING;
	}

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
	const char *GetBroadPhaseLayerName(BroadPhaseLayer layer) const override
	{
		return (layer == BroadLayers::WORLD) ? "world" : "moving";
	}
#endif
};

/* which object layers meet */
bool
LayersCollide(ObjectLayer a, ObjectLayer b)
{
	if (a == Layers::LOOSE || b == Layers::LOOSE)
	{
		return true; /* loose bodies hit everything */
	}

	return false; /* the world and movers never touch each other */
}

class ObjectVsBroadPhase final : public ObjectVsBroadPhaseLayerFilter
{
  public:
	bool ShouldCollide(ObjectLayer layer, BroadPhaseLayer broad) const override
	{
		if (layer == Layers::LOOSE)
		{
			return true;
		}

		/* the world and movers only look for loose bodies, which are
		   in the moving broad phase layer */
		return broad == BroadLayers::MOVING;
	}
};

class ObjectPairs final : public ObjectLayerPairFilter
{
  public:
	bool ShouldCollide(ObjectLayer a, ObjectLayer b) const override
	{
		return LayersCollide(a, b);
	}
};

struct Mover
{
	BodyID body;
	Vec3 half_size;
	Vec3 target; /* its middle at the end of this step (metres) */
	bool teleport = true; /* it jumped there (a teleporter, a respawn): placed, not swept */
	bool seen = true; /* set again since the last step */
	Quat rotation = Quat::sIdentity(); /* pushers turn (rotating doors) */
	int model = 0; /* pushers: the inline model */
};

bool initialized;
TempAllocatorImpl *temp_allocator;
JobSystemThreadPool *job_system;
BroadPhaseLayers broad_phase_layers;
ObjectVsBroadPhase object_vs_broad_phase;
ObjectPairs object_pairs;
PhysicsSystem *physics;
bool world_loaded;
std::vector<BodyID> world_bodies;
std::unordered_map<int, BodyID> bodies; /* body number -> Jolt body */
/* optech2: a map of values that hold Jolt's 16-byte vectors. 32-bit MinGW's
   malloc gives only 8-byte alignment while the C++ library counts on 16, so a
   plain map's entries were misaligned there (a crash on the first mover) */
template <typename T>
using AlignedMap = std::unordered_map<int, T, std::hash<int>, std::equal_to<int>,
	STLAlignedAllocator<std::pair<const int, T>, JPH_VECTOR_ALIGNMENT>>;

AlignedMap<Vec3> last_places; /* body number -> its middle after the last step (Quake units) */
AlignedMap<Mover> movers; /* entity number -> mover */
AlignedMap<Mover> pushers; /* entity number -> brush entity */
std::unordered_map<int, RefConst<Shape>> model_shapes; /* inline model -> its mesh (nullptr: none) */
int next_body_number = 1;

void
JoltTrace(const char *format, ...)
{
	char text[1024];
	va_list arguments;

	va_start(arguments, format);
	vsnprintf(text, sizeof(text), format, arguments);
	va_end(arguments);
	Com_Printf("Jolt: %s\n", text);
}

#ifdef JPH_ENABLE_ASSERTS
bool
JoltAssert(const char *expression, const char *message, const char *file, uint line)
{
	Com_Printf("Jolt assert %s:%u: %s %s\n", file, line, expression, message ? message : "");
	return false; /* don't break into a debugger */
}
#endif

Vec3
ToJolt(const float *quake)
{
	return Vec3(quake[0], quake[1], quake[2]) * PHYS_METRES_PER_UNIT;
}

void
FromJolt(Vec3Arg jolt, float *quake)
{
	quake[0] = jolt.GetX() / PHYS_METRES_PER_UNIT;
	quake[1] = jolt.GetY() / PHYS_METRES_PER_UNIT;
	quake[2] = jolt.GetZ() / PHYS_METRES_PER_UNIT;
}

constexpr float RadiansPerDegree = 3.14159265358979323846f / 180.0f;

/* an alias model's angles as drawn (yaw about z, then pitch about y with
   positive nose down, then roll about x the other way round) */
Quat
AnglesToQuat(const float *angles)
{
	if (!angles)
	{
		return Quat::sIdentity();
	}

	return Quat::sRotation(Vec3::sAxisZ(), angles[1] * RadiansPerDegree) *
		   Quat::sRotation(Vec3::sAxisY(), angles[0] * RadiansPerDegree) *
		   Quat::sRotation(Vec3::sAxisX(), -angles[2] * RadiansPerDegree);
}

/* a brush model's angles as drawn and clipped (yaw about z, pitch about y
   with positive nose up, roll the other way round) */
Quat
BrushAnglesToQuat(const float *angles)
{
	return Quat::sRotation(Vec3::sAxisZ(), angles[1] * RadiansPerDegree) *
		   Quat::sRotation(Vec3::sAxisY(), -angles[0] * RadiansPerDegree) *
		   Quat::sRotation(Vec3::sAxisX(), -angles[2] * RadiansPerDegree);
}

void
QuatToAngles(QuatArg rotation, float *angles)
{
	Mat44 matrix = Mat44::sRotation(rotation);
	Vec3 forward = matrix.GetAxisX(), left = matrix.GetAxisY(), up = matrix.GetAxisZ();
	float pitch = std::asin(std::clamp(-forward.GetZ(), -1.0f, 1.0f));

	angles[0] = pitch / RadiansPerDegree;
	angles[1] = std::atan2(forward.GetY(), forward.GetX()) / RadiansPerDegree;
	angles[2] = -std::atan2(left.GetZ(), up.GetZ()) / RadiansPerDegree;
}

void
CollectTriangle(const float *a, const float *b, const float *c, void *user)
{
	TriangleList *triangles = static_cast<TriangleList *>(user);
	Vec3 ja = ToJolt(a), jb = ToJolt(b), jc = ToJolt(c);

	triangles->push_back(Triangle(Float3(ja.GetX(), ja.GetY(), ja.GetZ()), Float3(jb.GetX(), jb.GetY(), jb.GetZ()),
		Float3(jc.GetX(), jc.GetY(), jc.GetZ())));
}

void
RemoveBodyID(BodyID id)
{
	BodyInterface &body_interface = physics->GetBodyInterface();

	body_interface.RemoveBody(id);
	body_interface.DestroyBody(id);
}

void
UpdateGravity(void)
{
	float gravity = Cvar_VariableValue("sv_gravity");

	physics->SetGravity(Vec3(0, 0, -(gravity > 0 ? gravity : 800.0f) * PHYS_METRES_PER_UNIT));
}
} // namespace

extern "C" void
Phys_Init(void)
{
	unsigned threads;

	if (initialized)
	{
		return;
	}

	RegisterDefaultAllocator();
	Trace = JoltTrace;
#ifdef JPH_ENABLE_ASSERTS
	AssertFailed = JoltAssert;
#endif
	Factory::sInstance = new Factory();
	RegisterTypes();

	temp_allocator = new TempAllocatorImpl(16 * 1024 * 1024);
	threads = std::thread::hardware_concurrency();
	threads = (threads > 1) ? std::min(threads - 1, 4u) : 1;
	job_system = new JobSystemThreadPool(cMaxPhysicsJobs, cMaxPhysicsBarriers, (int)threads);

	physics = new PhysicsSystem();
	physics->Init(PHYS_MAX_BODIES + 512, 0, PHYS_MAX_BODIES * 2, PHYS_MAX_BODIES * 2, broad_phase_layers,
		object_vs_broad_phase, object_pairs);
	initialized = true;
}

extern "C" void
Phys_ClearWorld(void)
{
	if (!initialized)
	{
		return;
	}

	for (const auto &entry : bodies)
	{
		RemoveBodyID(entry.second);
	}

	for (const auto &entry : movers)
	{
		RemoveBodyID(entry.second.body);
	}

	for (const auto &entry : pushers)
	{
		RemoveBodyID(entry.second.body);
	}

	for (BodyID id : world_bodies)
	{
		RemoveBodyID(id);
	}

	bodies.clear();
	last_places.clear();
	movers.clear();
	pushers.clear();
	model_shapes.clear();
	world_bodies.clear();
	world_loaded = false;
}

extern "C" void
Phys_Shutdown(void)
{
	if (!initialized)
	{
		return;
	}

	Phys_ClearWorld();
	delete physics;
	delete job_system;
	delete temp_allocator;
	physics = nullptr;
	job_system = nullptr;
	temp_allocator = nullptr;
	UnregisterTypes();
	delete Factory::sInstance;
	Factory::sInstance = nullptr;
	initialized = false;
}

extern "C" void
Phys_LoadMap(void)
{
	TriangleList triangles;

	Phys_Init();
	Phys_ClearWorld();

	CM_ForEachSolidTriangle(PHYS_SOLID_CONTENTS, CollectTriangle, &triangles);

	if (triangles.empty())
	{
		return;
	}

	MeshShapeSettings mesh(triangles);
	ShapeSettings::ShapeResult result = mesh.Create();

	if (result.HasError())
	{
		Com_Printf("Physics: the map's shape failed: %s\n", result.GetError().c_str());
		return;
	}

	BodyCreationSettings settings(result.Get(), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static,
		Layers::WORLD);
	settings.mFriction = 0.8f;
	BodyID id = physics->GetBodyInterface().CreateAndAddBody(settings, EActivation::DontActivate);

	if (id.IsInvalid())
	{
		return;
	}

	world_bodies.push_back(id);
	physics->OptimizeBroadPhase();
	world_loaded = true;
	Com_Printf("Physics: %d world triangles\n", (int)triangles.size());
}

extern "C" void
Phys_Step(float seconds)
{
	if (!initialized || !world_loaded || seconds <= 0)
	{
		return;
	}

	/* movers and pushers that weren't set again this frame are gone */
	for (auto *list : {&movers, &pushers})
	{
		for (auto it = list->begin(); it != list->end();)
		{
			if (!it->second.seen)
			{
				RemoveBodyID(it->second.body);
				it = list->erase(it);
			}
			else
			{
				it->second.seen = false;
				++it;
			}
		}
	}

	if (bodies.empty())
	{
		return; /* nothing loose: nothing to simulate */
	}

	/* each mover goes to where its entity is now: swept over the step, so
	   what's in its way is pushed at its speed; placed when it jumped */
	BodyInterface &body_interface = physics->GetBodyInterface();

	for (auto *list : {&movers, &pushers})
	{
		for (auto &entry : *list)
		{
			Mover &mover = entry.second;

			if (mover.teleport)
			{
				body_interface.SetPositionAndRotation(mover.body, RVec3(mover.target), mover.rotation,
					EActivation::Activate);
				body_interface.SetLinearVelocity(mover.body, Vec3::sZero());
				body_interface.SetAngularVelocity(mover.body, Vec3::sZero());
				mover.teleport = false;
			}
			else
			{
				body_interface.MoveKinematic(mover.body, RVec3(mover.target), mover.rotation, seconds);
			}
		}
	}

	UpdateGravity();
	physics->Update(seconds, 1, temp_allocator, job_system);

	/* a small fast body can slip through the world's mesh (pushed into a
	   floor from above, its triangles only stop it from the front): the
	   line from where it was to where it is now must not cross a solid
	   brush. If it does, it goes back to just before the brush, bouncing
	   off softly. Traced with Quake's own collision, which has no gaps */
	for (const auto &entry : bodies)
	{
		BodyID id = entry.second;

		if (!body_interface.IsActive(id))
		{
			continue;
		}

		Vec3 now = Vec3(body_interface.GetCenterOfMassPosition(id)) / PHYS_METRES_PER_UNIT;
		auto last = last_places.find(entry.first);

		if (last != last_places.end())
		{
			static const float zero[3] = {0, 0, 0};
			const float from[3] = {last->second.GetX(), last->second.GetY(), last->second.GetZ()};
			const float to[3] = {now.GetX(), now.GetY(), now.GetZ()};
			float stop[3];
			float fraction = CM_NavTrace(from, to, zero, zero, PHYS_SOLID_CONTENTS, stop);

			if ((fraction >= 0.0f) && (fraction < 1.0f))
			{
				Vec3 back = last->second + (now - last->second) * std::max(0.0f, fraction - 0.05f);

				body_interface.SetPosition(id, RVec3(back * PHYS_METRES_PER_UNIT), EActivation::Activate);
				body_interface.SetLinearVelocity(id, body_interface.GetLinearVelocity(id) * -0.3f);
				now = back;
			}
		}

		last_places[entry.first] = now;
	}
}

extern "C" int
Phys_AddBox(const float *origin, const float *angles, const float *half_size, float mass, const float *velocity,
	const float *angular_velocity, float bounce, float friction)
{
	if (!initialized || !world_loaded || !origin || !half_size || (int)bodies.size() >= PHYS_MAX_BODIES)
	{
		return 0;
	}

	Vec3 half = ToJolt(half_size);
	half = Vec3::sMax(half, Vec3::sReplicate(0.02f));
	float radius = std::min(0.05f, 0.5f * half.ReduceMin());
	BodyCreationSettings settings(new BoxShape(half, radius), RVec3(ToJolt(origin)), AnglesToQuat(angles),
		EMotionType::Dynamic, Layers::LOOSE);

	settings.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
	settings.mMassPropertiesOverride.mMass = (mass > 0) ? mass * 0.1f : 1.0f; /* Quake mass 50 is a 5 kg gib */
	settings.mRestitution = std::clamp(bounce, 0.0f, 1.0f);
	settings.mFriction = std::clamp(friction, 0.0f, 2.0f);
	settings.mMotionQuality = EMotionQuality::LinearCast; /* small and fast: don't tunnel through floors */
	settings.mLinearDamping = 0.05f;
	settings.mAngularDamping = 0.1f;

	if (velocity)
	{
		settings.mLinearVelocity = ToJolt(velocity);
	}

	if (angular_velocity)
	{
		/* Quake's avelocity is degrees per second about pitch, yaw, roll */
		settings.mAngularVelocity = Vec3(-angular_velocity[2], angular_velocity[0], angular_velocity[1]) *
									RadiansPerDegree;
	}

	BodyID id = physics->GetBodyInterface().CreateAndAddBody(settings, EActivation::Activate);

	if (id.IsInvalid())
	{
		return 0;
	}

	int number = next_body_number++;
	bodies[number] = id;
	return number;
}

extern "C" void
Phys_Remove(int body)
{
	auto it = bodies.find(body);

	if (!initialized || it == bodies.end())
	{
		return;
	}

	RemoveBodyID(it->second);
	last_places.erase(body);
	bodies.erase(it);
}

extern "C" int
Phys_GetState(int body, float *origin, float *angles, float *velocity, int *asleep)
{
	auto it = bodies.find(body);

	if (!initialized || it == bodies.end())
	{
		return 0;
	}

	BodyInterface &body_interface = physics->GetBodyInterface();
	RVec3 position;
	Quat rotation;

	body_interface.GetPositionAndRotation(it->second, position, rotation);

	if (origin)
	{
		FromJolt(Vec3(position), origin);
	}

	if (angles)
	{
		QuatToAngles(rotation, angles);
	}

	if (velocity)
	{
		FromJolt(body_interface.GetLinearVelocity(it->second), velocity);
	}

	if (asleep)
	{
		*asleep = !body_interface.IsActive(it->second);
	}

	return 1;
}

extern "C" void
Phys_Impulse(int body, const float *point, const float *impulse)
{
	auto it = bodies.find(body);

	if (!initialized || it == bodies.end() || !impulse)
	{
		return;
	}

	BodyInterface &body_interface = physics->GetBodyInterface();
	Vec3 push = ToJolt(impulse) * 0.1f; /* the same mass scale as Phys_AddBox */

	body_interface.ActivateBody(it->second);

	if (point)
	{
		body_interface.AddImpulse(it->second, push, RVec3(ToJolt(point)));
	}
	else
	{
		body_interface.AddImpulse(it->second, push);
	}
}

extern "C" void
Phys_RadialPush(const float *center, float radius, float strength)
{
	if (!initialized || !center || radius <= 0)
	{
		return;
	}

	BodyInterface &body_interface = physics->GetBodyInterface();
	Vec3 middle = ToJolt(center);
	float reach = radius * PHYS_METRES_PER_UNIT;

	for (auto &entry : bodies)
	{
		Vec3 offset = Vec3(body_interface.GetCenterOfMassPosition(entry.second)) - middle;
		float distance = offset.Length();

		if (distance >= reach)
		{
			continue;
		}

		Vec3 direction = (distance > 1.0e-3f) ? offset / distance : Vec3::sAxisZ();
		/* optech2: at most 600 units a second (900 threw gibs across rooms) */
		float speed = std::min(strength * (1.0f - distance / reach), 600.0f) * PHYS_METRES_PER_UNIT;
		float inverse_mass = 0.5f;

		/* heavier things move less: the speed is for a gib (2 kg), scaled
		   by the square root of the mass ratio so a barrel still hops */
		{
			BodyLockRead lock(physics->GetBodyLockInterface(), entry.second);

			if (lock.Succeeded() && lock.GetBody().GetMotionProperties())
			{
				inverse_mass = lock.GetBody().GetMotionProperties()->GetInverseMass();
			}
		}

		speed *= std::min(1.0f, std::sqrt(2.0f * inverse_mass));

		/* never down (something a little below the blast would be driven
		   into the floor), and a little up so things hop instead of slide */
		direction.SetZ(std::max(direction.GetZ(), 0.0f) + 0.2f);
		direction = direction.Normalized();
		body_interface.ActivateBody(entry.second); /* a sleeping body ignores velocity */
		body_interface.AddLinearVelocity(entry.second, direction * speed);
		body_interface.SetAngularVelocity(entry.second, body_interface.GetAngularVelocity(entry.second) +
															Vec3(direction.GetY(), -direction.GetX(), 0) * speed * 0.25f); /* a tumble, not a spin */
	}
}

extern "C" void
Phys_SetMover(int key, const float *origin, const float *mins, const float *maxs, const float *velocity)
{
	if (!initialized || !world_loaded || !origin || !mins || !maxs)
	{
		return;
	}

	float middle[3], half[3];

	for (int n = 0; n < 3; n++)
	{
		middle[n] = origin[n] + 0.5f * (mins[n] + maxs[n]);
		half[n] = 0.5f * (maxs[n] - mins[n]);
	}

	Vec3 half_size = Vec3::sMax(ToJolt(half), Vec3::sReplicate(0.05f));
	BodyInterface &body_interface = physics->GetBodyInterface();
	auto it = movers.find(key);

	/* a new mover, or one that changed size (crouching): make its box again */
	if (it != movers.end() && !it->second.half_size.IsClose(half_size, 1.0e-6f))
	{
		RemoveBodyID(it->second.body);
		movers.erase(it);
		it = movers.end();
	}

	if (it == movers.end())
	{
		BodyCreationSettings settings(new BoxShape(half_size, std::min(0.05f, 0.5f * half_size.ReduceMin())),
			RVec3(ToJolt(middle)), Quat::sIdentity(), EMotionType::Kinematic, Layers::MOVER);
		BodyID id = body_interface.CreateAndAddBody(settings, EActivation::Activate);

		if (id.IsInvalid())
		{
			return;
		}

		movers[key] = {id, half_size, ToJolt(middle), true, true};
		return;
	}

	it->second.seen = true;

	/* more than 64 units since the last frame: it jumped */
	Vec3 target = ToJolt(middle);
	it->second.teleport = (target - it->second.target).Length() > 64.0f * PHYS_METRES_PER_UNIT;
	it->second.target = target;
	(void)velocity;
}

/* an inline model's brushes as a mesh, once per map */
static RefConst<Shape>
ModelShape(int model)
{
	auto it = model_shapes.find(model);

	if (it != model_shapes.end())
	{
		return it->second;
	}

	TriangleList triangles;
	RefConst<Shape> shape;

	CM_ForEachModelTriangle(model, nullptr, PHYS_SOLID_CONTENTS, CollectTriangle, &triangles);

	if (!triangles.empty())
	{
		MeshShapeSettings mesh(triangles);
		ShapeSettings::ShapeResult result = mesh.Create();

		if (!result.HasError())
		{
			shape = result.Get();
		}
	}

	model_shapes[model] = shape;
	return shape;
}

extern "C" void
Phys_SetPusher(int key, int model, const float *origin, const float *angles)
{
	if (!initialized || !world_loaded || !origin || model <= 0)
	{
		return;
	}

	static const float no_angles[3] = {0, 0, 0};
	Vec3 target = ToJolt(origin);
	Quat rotation = BrushAnglesToQuat(angles ? angles : no_angles);
	auto it = pushers.find(key);

	/* the entity now has another model (a slot reused): start over */
	if (it != pushers.end() && it->second.model != model)
	{
		RemoveBodyID(it->second.body);
		pushers.erase(it);
		it = pushers.end();
	}

	if (it == pushers.end())
	{
		RefConst<Shape> shape = ModelShape(model);

		if (!shape)
		{
			return;
		}

		/* a mesh can't be dynamic, but it can be kinematic: moved by its
		   entity, it pushes what's in its way and carries what's on it */
		BodyCreationSettings settings(shape, RVec3(target), rotation, EMotionType::Kinematic, Layers::MOVER);
		BodyID id = physics->GetBodyInterface().CreateAndAddBody(settings, EActivation::Activate);

		if (id.IsInvalid())
		{
			return;
		}

		Mover pusher;
		pusher.body = id;
		pusher.half_size = Vec3::sZero();
		pusher.target = target;
		pusher.rotation = rotation;
		pusher.model = model;
		pusher.teleport = false;
		pusher.seen = true;
		pushers[key] = pusher;
		return;
	}

	it->second.seen = true;
	it->second.teleport = it->second.teleport || (target - it->second.target).Length() > 64.0f * PHYS_METRES_PER_UNIT;
	it->second.target = target;
	it->second.rotation = rotation;
}

extern "C" int
Phys_BodyCount(void)
{
	return (int)bodies.size();
}

extern "C" void
Phys_PrintInfo(void)
{
	if (!initialized || !world_loaded)
	{
		Com_Printf("Physics: no map loaded\n");
		return;
	}

	BodyInterface &body_interface = physics->GetBodyInterface();
	int awake = (int)std::count_if(bodies.begin(), bodies.end(),
		[&body_interface](const auto &entry)
		{ return body_interface.IsActive(entry.second); });

	Com_Printf("Physics: %d loose bodies (%d awake), %d players and monsters, %d doors, lifts and other brush "
			   "entities, %d brush models built\n",
		(int)bodies.size(), awake, (int)movers.size(), (int)pushers.size(),
		(int)model_shapes.size());
}
