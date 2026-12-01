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
 * Mesh logic
 *
 * =======================================================================
 */

#include "../ref_shared.h"
#include "../../../common/models/mesh.h"

#define MAX_BONES 64

typedef struct
{
	float rot[9];
	vec3_t pos;
} skeletal_bone_t;

static vec4_t *lerpbuff = NULL;
static size_t lerpbuffnum = 0;
static skeletal_bone_t *bonesbuff = NULL;
static size_t bonesbuffnum = 0;
float r_byteNormalScale[256];

vec4_t *
R_VertBufferRealloc(size_t num)
{
	void *ptr;

	if (num < lerpbuffnum)
	{
		return lerpbuff;
	}

	lerpbuffnum = ROUNDUP(num * 2, 32);
	ptr = realloc(lerpbuff, lerpbuffnum * sizeof(vec4_t));
	YQ2_COM_CHECK_OOM(ptr, "realloc()", lerpbuffnum * sizeof(vec4_t))
	if (!ptr)
	{
		return NULL;
	}

	lerpbuff = ptr;

	return lerpbuff;
}

static skeletal_bone_t *
R_BonesBufferRealloc(size_t num)
{
	void *ptr;

	if (num < bonesbuffnum)
	{
		return bonesbuff;
	}

	bonesbuffnum = ROUNDUP(num * 2, 32);
	ptr = realloc(bonesbuff, bonesbuffnum * sizeof(skeletal_bone_t));
	YQ2_COM_CHECK_OOM(ptr, "realloc()", bonesbuffnum * sizeof(skeletal_bone_t))
	if (!ptr)
	{
		return NULL;
	}

	bonesbuff = ptr;

	return bonesbuff;
}

void
R_VertBufferInit(void)
{
	int i;

	for (i = 0; i < 256; i++)
	{
		r_byteNormalScale[i] = (float)((signed char)i) / 127.f;
	}

	lerpbuff = NULL;
	lerpbuffnum = 0;
	R_VertBufferRealloc(MAX_VERTS);

	bonesbuff = NULL;
	bonesbuffnum = 0;
	R_BonesBufferRealloc(MAX_BONES);
}

void
R_VertBufferFree(void)
{
	if (lerpbuff)
	{
		free(lerpbuff);
		lerpbuff = NULL;
	}
	lerpbuffnum = 0;

	if (bonesbuff)
	{
		free(bonesbuff);
		bonesbuff = NULL;
	}
	bonesbuffnum = 0;
}

typedef struct
{
	qboolean powerUpEffect;
	float shell_push; /* optech2: how far a color shell stands off the model */
	float shell_grow; /* optech2: and how much it grows from its center (small models) */
	vec3_t shell_center;
	const dxtrivertx_t *v;
	const dxtrivertx_t *ov;
	float *lerp;
	const float *move;
	const float *frontv;
	const float *backv;
	const float *scale;
} static_verts_job_t;

static void
R_StaticVerts_Worker(size_t start, size_t end, void *user)
{
	const static_verts_job_t *job = (const static_verts_job_t *)user;
	size_t i;
	const dxtrivertx_t *v = job->v + start;
	const dxtrivertx_t *ov = job->ov + start;
	float *lerp = job->lerp + start * 4;

	if (job->powerUpEffect)
	{
		for (i = start; i < end; i++, v++, ov++, lerp += 4)
		{
			int n;

			for (n = 0; n < 3; n++)
			{
				float normal;

				normal = r_byteNormalScale[(unsigned char)v->normal[n]];

				lerp[n] = job->shell_center[n] +
						  (job->scale[n] * (job->move[n] + ov->v[n] * job->backv[n] + v->v[n] * job->frontv[n]) -
							  job->shell_center[n]) *
							  job->shell_grow +
						  normal * job->shell_push;
			}
		}
	}
	else
	{
		for (i = start; i < end; i++, v++, ov++, lerp += 4)
		{
			int n;

			for (n = 0; n < 3; n++)
			{
				lerp[n] = job->scale[n] * (job->move[n] + ov->v[n] * job->backv[n] + v->v[n] * job->frontv[n]);
			}
		}
	}
}

/* optech2: a powerup shell's shape: how far it stands off the model (push,
   along the normals), and for small items how much it grows from their
   center. powerUpEffect 1: a shell; 2: the view weapon's (a thin rim). Shared
   by the CPU path below and the renderers' GPU model shaders. */
void
R_ShellShape(int powerUpEffect, int nverts, const dxtrivertx_t *v, const float move[3],
	const float frontv[3], const float backv[3], const float *scale,
	float *push, float *grow, float center[3])
{
	*push = POWERSUIT_SCALE;
	*grow = 1.0f;
	VectorClear(center);

	/* optech2: a shell stands 4 units off the model, the size of a
	   player; small items (the re-release's gold cash on armor shards) get a
	   tighter one, or two plates float off a flat card with nothing between */
	/* powerUpEffect 2: the view weapon's shell; it is close to the camera,
	   growing it pushed it through the view */
	/* optech2: the view weapon sits a few units from the eye (1 unit is
	   ~50 pixels there), so the full 4 unit push blew its shell up into big
	   plates across the view; a thin rim like the re-release's instead */
	if (powerUpEffect == 2)
	{
		*push = 0.15f;
	}
	else if (powerUpEffect == 1)
	{
		unsigned short low[3] = {65535, 65535, 65535}, high[3] = {0, 0, 0};
		float extent = 0;
		int i, n;

		for (i = 0; i < nverts; i++)
		{
			for (n = 0; n < 3; n++)
			{
				low[n] = v[i].v[n] < low[n] ? v[i].v[n] : low[n];
				high[n] = v[i].v[n] > high[n] ? v[i].v[n] : high[n];
			}
		}

		for (n = 0; n < 3; n++)
		{
			float size = (high[n] - low[n]) * (frontv[n] + backv[n]) * (scale ? scale[n] : 1.0f);

			extent = size > extent ? size : extent;
		}

		/* full push from 48 units up (players, monsters); smaller ones also
		   grow from their center by about the push each side, as normals on
		   a flat card point sideways and leave its edges uncovered */
		if (extent < 48.0f)
		{
			extent = extent > 6.0f ? extent : 6.0f;
			*push = POWERSUIT_SCALE * extent / 48.0f;
			*grow = 1.0f + 2.0f * *push / extent;

			for (n = 0; n < 3; n++)
			{
				center[n] = (scale ? scale[n] : 1.0f) *
							(move[n] + (low[n] + high[n]) * 0.5f * (frontv[n] + backv[n]));
			}
		}
	}
}

static void
R_StaticVerts(qboolean powerUpEffect, int nverts,
	const dxtrivertx_t *v, const dxtrivertx_t *ov,
	float *lerp, const float move[3],
	const float frontv[3], const float backv[3], const float *scale)
{
	static_verts_job_t job;

	if (nverts <= 0)
	{
		return;
	}

	job.powerUpEffect = powerUpEffect;
	job.v = v;
	job.ov = ov;
	job.lerp = lerp;
	job.move = move;
	job.frontv = frontv;
	job.backv = backv;
	job.scale = scale;
	R_ShellShape(powerUpEffect, nverts, v, move, frontv, backv, scale, &job.shell_push, &job.shell_grow,
		job.shell_center);

	R_ParallelTasks(nverts, 2048, R_StaticVerts_Worker, &job, __func__);
}

/* quaternion slerp for bone interpolation; assumes unit quaternions */
static void
BoneSlerp(const vec4_t qa, const vec4_t qb, float t, vec4_t out)
{
	float cosom, sclp, sclq;
	vec4_t q;
	int i;

	cosom = qa[0]*qb[0] + qa[1]*qb[1] + qa[2]*qb[2] + qa[3]*qb[3];

	if (cosom < 0.0f)
	{
		cosom = -cosom;
		for (i = 0; i < 4; i++)
		{
			q[i] = -qb[i];
		}
	}
	else
	{
		for (i = 0; i < 4; i++)
		{
			q[i] = qb[i];
		}
	}

	if ((1.0f - cosom) > 0.00001f)
	{
		float omega = acosf(cosom);
		float sinom = sinf(omega);
		sclp = sinf((1.0f - t) * omega) / sinom;
		sclq = sinf(t * omega) / sinom;
	}
	else
	{
		sclp = 1.0f - t;
		sclq = t;
	}

	for (i = 0; i < 4; i++)
	{
		out[i] = sclp * qa[i] + sclq * q[i];
	}
}

typedef struct
{
	int num_joints;
	int num_weights;
	const dmdx_vertex_t *mesh_verteces;
	const dmdx_weight_t *weights;
	const skeletal_bone_t *bonematrix;
	float *lerp;
	const float *move;
	const float *scale;
} skeletal_verts_job_t;

static void
R_SkeletalVerts_Worker(size_t start, size_t end, void *user)
{
	const skeletal_verts_job_t *job = (const skeletal_verts_job_t *)user;
	size_t i;
	float *lerp = job->lerp + start * 4;
	const dmdx_vertex_t *mesh_verteces = job->mesh_verteces;
	const dmdx_weight_t *weights = job->weights;
	const skeletal_bone_t *bonematrix = job->bonematrix;
	int num_joints = job->num_joints;
	int num_weights = job->num_weights;
	const float *scale = job->scale;
	const float *move = job->move;

	for (i = start; i < end; i++, lerp += 4)
	{
		const dmdx_vertex_t *bind = &mesh_verteces[i];
		vec3_t result = { 0.0f, 0.0f, 0.0f };
		int k, count = bind->count;

		if (bind->start < 0 || count < 0 || bind->start > num_weights - count)
		{
			count = 0;
		}

		for (k = 0; k < count; k++)
		{
			const dmdx_weight_t *weight;
			const skeletal_bone_t *joint;
			const float *j_rot, *w_pos;

			weight = &weights[bind->start + k];

			if (weight->joint < 0 || weight->joint >= num_joints)
			{
				break;
			}

			joint = bonematrix + weight->joint;
			j_rot = joint->rot;
			w_pos = weight->pos;

			/* The sum of all weight->bias should be 1.0 */
			result[0] += (joint->pos[0] + j_rot[0] * w_pos[0] + j_rot[1] * w_pos[1] + j_rot[2] * w_pos[2]) * weight->bias;
			result[1] += (joint->pos[1] + j_rot[3] * w_pos[0] + j_rot[4] * w_pos[1] + j_rot[5] * w_pos[2]) * weight->bias;
			result[2] += (joint->pos[2] + j_rot[6] * w_pos[0] + j_rot[7] * w_pos[1] + j_rot[8] * w_pos[2]) * weight->bias;
		}

		lerp[0] = scale[0] * (result[0] + move[0]);
		lerp[1] = scale[1] * (result[1] + move[1]);
		lerp[2] = scale[2] * (result[2] + move[2]);
	}
}

/* optech2: a bone's place and turn, in model space */
typedef struct
{
	vec3_t pos;
	quat_t orient;
} skeletal_pose_t;

static skeletal_pose_t *posebuff;
static size_t posebuffnum;

/* room for count poses (three per joint: the animation, the layer, the result) */
static skeletal_pose_t *
R_PoseBufferRealloc(size_t count)
{
	void *ptr;

	if (count <= posebuffnum)
	{
		return posebuff;
	}

	ptr = realloc(posebuff, ROUNDUP(count * 2, 32) * sizeof(skeletal_pose_t));
	YQ2_COM_CHECK_OOM(ptr, "realloc()", ROUNDUP(count * 2, 32) * sizeof(skeletal_pose_t))

	if (!ptr)
	{
		return NULL;
	}

	posebuff = ptr;
	posebuffnum = ROUNDUP(count * 2, 32);
	return posebuff;
}

/* out = a then b (Hamilton product, xyzw) */
static void
Quat_Multiply(const quat_t a, const quat_t b, quat_t out)
{
	quat_t result;

	result[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
	result[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
	result[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
	result[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
	memcpy(out, result, sizeof(quat_t));
}

static void
Quat_Conjugate(const quat_t q, quat_t out)
{
	out[0] = -q[0];
	out[1] = -q[1];
	out[2] = -q[2];
	out[3] = q[3];
}

/* the pose of every joint between two frames */
static void
R_SkeletalPose(const dmdx_t *pheader, int frame, int oldframe, float frontlerp, float backlerp,
	skeletal_pose_t *out)
{
	const dmdx_baseframe_joint_t *poses, *old_poses;
	int i;

	poses = (const dmdx_baseframe_joint_t *)((const byte *)pheader + pheader->ofs_baseframe_joints) + frame * pheader->num_joints;
	old_poses = (const dmdx_baseframe_joint_t *)((const byte *)pheader + pheader->ofs_baseframe_joints) + oldframe * pheader->num_joints;

	for (i = 0; i < pheader->num_joints; i++)
	{
		int n;

		for (n = 0; n < 3; n++)
		{
			out[i].pos[n] = old_poses[i].pos[n] * backlerp + poses[i].pos[n] * frontlerp;
		}

		BoneSlerp(old_poses[i].orient, poses[i].orient, frontlerp, out[i].orient);
		Quat_normalize(out[i].orient);
	}
}

/* a joint's pose relative to its parent's (the parent's own, if root) */
static void
R_LocalPose(const skeletal_pose_t *world, int joint, int parent, skeletal_pose_t *out)
{
	quat_t inverse;
	vec3_t offset;

	if (parent < 0)
	{
		*out = world[joint];
		return;
	}

	Quat_Conjugate(world[parent].orient, inverse);
	Quat_Multiply(inverse, world[joint].orient, out->orient);
	VectorSubtract(world[joint].pos, world[parent].pos, offset);
	Quat_rotatePoint(inverse, offset, out->pos);
}

/*
 * optech2: mixes the entity's layer animation into pose (its animation).
 * With no layer_joint every joint moves weight of the way to the layer's
 * pose. With one, only that joint and the joints below it do, and they
 * blend relative to their parents, so the upper body of a shooting
 * animation sits on the legs of a running one.
 */
static void
R_SkeletalLayer(const dmdx_t *pheader, const entity_t *entity, skeletal_pose_t *pose,
	skeletal_pose_t *layer, skeletal_pose_t *result)
{
	const dmdx_joint_t *joints = (const dmdx_joint_t *)((const byte *)pheader + pheader->ofs_joints);
	int num_joints = pheader->num_joints, i, top = -1;
	float weight = Q_clamp(entity->layer_weight, 0.0f, 1.0f);
	qboolean ordered = true;

	R_SkeletalPose(pheader, entity->layer_frame, entity->layer_oldframe, 1.0f - entity->layer_backlerp,
		entity->layer_backlerp, layer);

	if (entity->layer_joint && entity->layer_joint[0] && pheader->ofs_joints)
	{
		for (i = 0; i < num_joints; i++)
		{
			if (!Q_stricmp(joints[i].name, entity->layer_joint))
			{
				top = i;
			}

			if (joints[i].parent >= i)
			{
				ordered = false; /* the blend below needs parents first */
			}
		}

		if (top < 0)
		{
			return; /* no such joint: the animation alone */
		}
	}

	/* which joints the layer moves: the top one and every joint below it */
	{
		static qboolean *moved;
		static int moved_count;

		if (moved_count < num_joints)
		{
			qboolean *bigger = realloc(moved, num_joints * sizeof(qboolean));

			if (!bigger)
			{
				return;
			}

			moved = bigger;
			moved_count = num_joints;
		}

		for (i = 0; i < num_joints; i++)
		{
			int parent = pheader->ofs_joints ? joints[i].parent : -1;

			moved[i] = (top < 0) || (i == top) || ((parent >= 0) && (parent < i) && moved[parent]);
		}

		if (top < 0 || !ordered)
		{
			/* the whole body, or a skeleton listed out of order: blend each
			   moved joint's model space pose */
			for (i = 0; i < num_joints; i++)
			{
				if (moved[i])
				{
					int n;

					for (n = 0; n < 3; n++)
					{
						pose[i].pos[n] += (layer[i].pos[n] - pose[i].pos[n]) * weight;
					}

					BoneSlerp(pose[i].orient, layer[i].orient, weight, pose[i].orient);
					Quat_normalize(pose[i].orient);
				}
			}

			return;
		}

		/* blend relative to the parents, then build model space again from
		   the root down */
		for (i = 0; i < num_joints; i++)
		{
			int parent = joints[i].parent;
			skeletal_pose_t local, layer_local;

			R_LocalPose(pose, i, parent, &local);

			if (moved[i])
			{
				R_LocalPose(layer, i, parent, &layer_local);

				/* the top joint keeps its place on the body: only its turn blends */
				if (i != top)
				{
					int n;

					for (n = 0; n < 3; n++)
					{
						local.pos[n] += (layer_local.pos[n] - local.pos[n]) * weight;
					}
				}

				BoneSlerp(local.orient, layer_local.orient, weight, local.orient);
				Quat_normalize(local.orient);
			}

			if (parent < 0)
			{
				result[i] = local;
			}
			else
			{
				vec3_t offset;

				Quat_Multiply(result[parent].orient, local.orient, result[i].orient);
				Quat_normalize(result[i].orient);
				Quat_rotatePoint(result[parent].orient, local.pos, offset);
				VectorAdd(result[parent].pos, offset, result[i].pos);
			}
		}

		memcpy(pose, result, num_joints * sizeof(skeletal_pose_t));
	}
}

/* optech2: each joint's model-space matrix this frame (rot 3x3 rows, then
   pos), the animation layer mixed in; NULL on no memory. The GPU skinning
   path (the renderers' model shaders) takes these; R_SkeletalVerts skins on
   the CPU with them. */
const float *
R_SkeletalBones(const dmdx_t *pheader, int frame, int oldframe, float frontlerp,
	float backlerp, const entity_t *entity)
{
	int num_joints, i;
	skeletal_bone_t *bonematrix;
	skeletal_pose_t *pose;

	num_joints = pheader->num_joints;
	bonematrix = R_BonesBufferRealloc(num_joints);
	pose = R_PoseBufferRealloc(num_joints * 3);

	if (!bonematrix || !pose)
	{
		return NULL;
	}

	/* lerp/slerp each bone */
	R_SkeletalPose(pheader, frame, oldframe, frontlerp, backlerp, pose);

	/* optech2: a second animation mixed in (frames checked here: the
	   renderers only check frame and oldframe) */
	if (entity && (entity->layer_weight > 0.0f) &&
		(entity->layer_frame >= 0) && (entity->layer_frame < pheader->num_frames) &&
		(entity->layer_oldframe >= 0) && (entity->layer_oldframe < pheader->num_frames))
	{
		R_SkeletalLayer(pheader, entity, pose, pose + num_joints, pose + num_joints * 2);
	}

	/* each bone's world-space matrix */
	for (i = 0; i < num_joints; i++)
	{
		VectorCopy(pose[i].pos, bonematrix[i].pos);
		Quat_toMat3(pose[i].orient, bonematrix[i].rot);
	}

	return (const float *)bonematrix;
}

static void
R_SkeletalVerts(const dmdx_t *pheader, int frame, int oldframe, float frontlerp,
	float backlerp, float *lerp, const float move[3], const float *scale, const entity_t *entity)
{
	int num_joints, num_verts, num_weights;
	const dmdx_vertex_t *mesh_verteces;
	const dmdx_weight_t *weights;
	const skeletal_bone_t *bonematrix;
	skeletal_verts_job_t job;

	if (pheader->num_xyz <= 0)
	{
		return;
	}

	bonematrix = (const skeletal_bone_t *)R_SkeletalBones(pheader, frame, oldframe, frontlerp, backlerp, entity);

	if (!bonematrix)
	{
		return;
	}

	num_joints = pheader->num_joints;
	weights = (const dmdx_weight_t *)((const byte *)pheader + pheader->ofs_weights);
	mesh_verteces = (const dmdx_vertex_t *)((const byte *)pheader + pheader->ofs_mesh_verteces);
	num_weights = pheader->num_weights;
	num_verts = pheader->num_xyz;

	/* skin each vertex using parallel tasks */
	job.num_joints = num_joints;
	job.num_weights = num_weights;
	job.mesh_verteces = mesh_verteces;
	job.weights = weights;
	job.bonematrix = bonematrix;
	job.lerp = lerp;
	job.move = move;
	job.scale = scale;

	R_ParallelTasks(num_verts, 1024, R_SkeletalVerts_Worker, &job, __func__);
}

/* optech2: this model is skinned from its joints (else its frames are lerped) */
qboolean
R_ModelSkinned(const dmdx_t *paliashdr, qboolean colorOnly)
{
	return r_skeletalanimation->value && !colorOnly &&
		   paliashdr->ofs_baseframe_joints != 0 && paliashdr->num_weights > 0;
}

void
R_LerpVerts(const dmdx_t *paliashdr, int frame, int oldframe, float frontlerp,
	float backlerp, float *lerp, const float base_move[3], const float *scale,
	qboolean colorOnly, const entity_t *entity)
{
	if (R_ModelSkinned(paliashdr, colorOnly))
	{
		R_SkeletalVerts(paliashdr, frame, oldframe, frontlerp, backlerp, lerp, base_move, scale, entity);
	}
	else
	{
		const daliasxframe_t *oldframep, *framep;
		vec3_t frontv, backv, move;
		size_t i;

		VectorCopy(base_move, move);

		framep = (daliasxframe_t *)((byte *)paliashdr + paliashdr->ofs_frames
								+ frame * paliashdr->framesize);

		oldframep = (daliasxframe_t *)((byte *)paliashdr + paliashdr->ofs_frames
								+ oldframe * paliashdr->framesize);

		for (i = 0; i < 3; i++)
		{
			move[i] += backlerp * oldframep->translate[i] + frontlerp * framep->translate[i];

			frontv[i] = frontlerp * framep->scale[i];
			backv[i] = backlerp * oldframep->scale[i];
		}

		R_StaticVerts(colorOnly, paliashdr->num_xyz, framep->verts, oldframep->verts, lerp,
			move, frontv, backv, scale);
	}
}

void
R_GenFanIndexes(unsigned short *data, unsigned from, unsigned to)
{
	int i;

	/* fill the index buffer so that we can emulate triangle fans via triangle lists */
	for (i = from; i < to; i++)
	{
		*data++ = from;
		*data++ = i + 1;
		*data++ = i + 2;
	}
}

void
R_GenStripIndexes(unsigned short *data, unsigned from, unsigned to)
{
	size_t i;

	/* fill the index buffer so that we can emulate triangle strips via triangle lists */
	for (i = from + 2; i < to + 1; i += 2)
	{
		/* add two triangles at once, because the vertex order is different
		 * for odd vs even triangles */
		*data =  i - 2;
		data ++;
		*data =  i - 1;
		data ++;
		*data =  i;
		data ++;
		*data = i + 1;
		data ++;
		*data =  i;
		data ++;
		*data =  i - 1;
		data ++;
	}

	if (i < to + 2)
	{
		/* add remaining triangle, if any */
		*data =  i - 2;
		data ++;
		*data =  i - 1;
		data ++;
		*data =  i;
	}
}
