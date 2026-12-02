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
 * optech2: GPU model animation. The CPU used to lerp (or skin) every vertex
 * of every model each frame (R_LerpVerts), light it and build a fresh vertex
 * list; in a crowd that was about half the frame. Now each model's frames,
 * and for skinned models (MD5, IQM) its weights, go to the GPU once, the
 * first time it is drawn, in one storage buffer; the vertex shader
 * (model_gpu.vert) reads its vertex from there. Per draw the CPU only fills
 * a uniform block, plus the joints' matrices for a skinned model (a few
 * dozen joints, not thousands of vertices).
 *
 * The CPU path stays for what this doesn't cover: r_gpumodels 0, a model
 * whose data doesn't fit, more joints than one uniform block holds, and
 * models that cast a stencil shadow (r_shadows reuses the CPU vertices).
 *
 * =======================================================================
 */

#include "header/local.h"

/* the joints one uniform block holds: 3 rows of 4 floats each, 4 KB */
#define GPUMODEL_MAX_JOINTS 85
#define GPUMODEL_MAX_SETS 4096

typedef struct
{
	float st[2];
	uint32_t index; /* the model's vertex (xyz index) */
} gpumodel_vertex_t;

typedef struct
{
	qvkbuffer_t vertices;
	qvkbuffer_t indices;
	qvkbuffer_t data;
	VkDescriptorSet descriptorSet;
	int num_meshes;
	uint32_t *firstIndex;
	uint32_t *indexCount;
	uint32_t vertsBase; /* first word of the per-vertex weight ranges */
	uint32_t weightsBase; /* first word of the weights */
	qboolean usable;
} gpumodel_t;

/* model.vert's block plus the animation (model_gpu.vert, std140) */
typedef struct
{
	float model[16];
	int textured;
	int pad[3];
	float fx[4];
	float fxColor[4];
	float viewOrigin[4];
	float fxShape[4]; /* optech2: a mod's effect tuning (effects.txt) */
	float move[4];
	float frontv[4];
	float backv[4];
	float entScale[4];
	float shadelight[4];
	float shadevector[4];
	float shell[4];
	float shellCenter[4];
	int anim[4];
	int skin[4];
} gpumodel_ubo_t;

VkDescriptorSetLayout vk_gpuModelDescSetLayout = VK_NULL_HANDLE;
static VkDescriptorPool gpumodel_pool = VK_NULL_HANDLE;
static cvar_t *r_gpumodels;
/* no GPU model drawn since the last wait for the device: freeing more needs no new wait
   (a map change frees hundreds at once) */
static qboolean gpumodel_idle;

void
Vk_GpuModel_Init(void)
{
	VkDescriptorSetLayoutBinding binding = {
		.binding = 0,
		.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		.descriptorCount = 1,
		.stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
		.pImmutableSamplers = NULL};
	VkDescriptorSetLayoutCreateInfo layoutInfo = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
		.bindingCount = 1,
		.pBindings = &binding};
	VkDescriptorPoolSize poolSize = {
		.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		.descriptorCount = GPUMODEL_MAX_SETS};
	VkDescriptorPoolCreateInfo poolInfo = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
		.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
		.maxSets = GPUMODEL_MAX_SETS,
		.poolSizeCount = 1,
		.pPoolSizes = &poolSize};

	r_gpumodels = ri.Cvar_Get("r_gpumodels", "1", CVAR_ARCHIVE);

	VK_VERIFY(vkCreateDescriptorSetLayout(vk_device.logical, &layoutInfo, NULL, &vk_gpuModelDescSetLayout));
	VK_VERIFY(vkCreateDescriptorPool(vk_device.logical, &poolInfo, NULL, &gpumodel_pool));
}

void
Vk_GpuModel_Shutdown(void)
{
	if (gpumodel_pool != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorPool(vk_device.logical, gpumodel_pool, NULL);
		gpumodel_pool = VK_NULL_HANDLE;
	}

	if (vk_gpuModelDescSetLayout != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorSetLayout(vk_device.logical, vk_gpuModelDescSetLayout, NULL);
		vk_gpuModelDescSetLayout = VK_NULL_HANDLE;
	}
}

/* a model's GPU copy goes with the model (map changes, renderer restarts) */
void
Vk_GpuModel_Free(model_t *mod)
{
	gpumodel_t *gpu = (gpumodel_t *)mod->gpumodel;

	if (!gpu)
	{
		return;
	}

	if (gpu->usable)
	{
		/* frames in flight may still draw it */
		if (!gpumodel_idle)
		{
			vkDeviceWaitIdle(vk_device.logical);
			gpumodel_idle = true;
		}

		vkFreeDescriptorSets(vk_device.logical, gpumodel_pool, 1, &gpu->descriptorSet);
		QVk_FreeBuffer(&gpu->vertices);
		QVk_FreeBuffer(&gpu->indices);
		QVk_FreeBuffer(&gpu->data);
	}

	free(gpu->firstIndex);
	free(gpu->indexCount);
	free(gpu);
	mod->gpumodel = NULL;
}

/* a growing array */
static qboolean
GpuModel_Reserve(void **array, size_t *capacity, size_t needed, size_t item)
{
	void *grown;

	if (needed <= *capacity)
	{
		return true;
	}

	*capacity = Q_max(needed, *capacity * 2);
	grown = realloc(*array, *capacity * item);

	if (!grown)
	{
		return false;
	}

	*array = grown;
	return true;
}

/* the model's draw lists (strips and fans, per mesh) as one vertex list and
   triangle lists, in the order the CPU path draws them */
static qboolean
GpuModel_BuildGeometry(const dmdx_t *hdr, gpumodel_t *gpu)
{
	const int *glcmds = (const int *)((const byte *)hdr + hdr->ofs_glcmds);
	const dmdxmesh_t *meshes = (const dmdxmesh_t *)((const byte *)hdr + hdr->ofs_meshes);
	gpumodel_vertex_t *verts = NULL;
	uint32_t *indexes = NULL;
	size_t num_verts = 0, verts_capacity = 0, num_indexes = 0, indexes_capacity = 0;
	qboolean ok = true;
	int m;

	gpu->num_meshes = hdr->num_meshes;
	gpu->firstIndex = calloc(Q_max(hdr->num_meshes, 1), sizeof(uint32_t));
	gpu->indexCount = calloc(Q_max(hdr->num_meshes, 1), sizeof(uint32_t));

	if (!gpu->firstIndex || !gpu->indexCount)
	{
		return false;
	}

	for (m = 0; ok && (m < hdr->num_meshes); m++)
	{
		const int *order = glcmds + meshes[m].ofs_glcmds;
		const int *order_end = glcmds + Q_min(hdr->num_glcmds, meshes[m].ofs_glcmds + meshes[m].num_glcmds);

		gpu->firstIndex[m] = (uint32_t)num_indexes;

		while (ok)
		{
			int count = *order++, k;
			qboolean fan;
			uint32_t first;

			if (!count || (order >= order_end))
			{
				break;
			}

			fan = count < 0;
			count = abs(count);
			first = (uint32_t)num_verts;

			if (!GpuModel_Reserve((void **)&verts, &verts_capacity, num_verts + count, sizeof(*verts)) ||
				!GpuModel_Reserve((void **)&indexes, &indexes_capacity, num_indexes + (count - 2) * 3,
					sizeof(*indexes)))
			{
				ok = false;
				break;
			}

			for (k = 0; k < count; k++, order += 3)
			{
				int index_xyz = order[2];

				verts[num_verts].st[0] = Q_ReadFloat(order + 0);
				verts[num_verts].st[1] = Q_ReadFloat(order + 1);
				verts[num_verts].index = ((index_xyz >= 0) && (index_xyz < hdr->num_xyz)) ? (uint32_t)index_xyz : 0;
				num_verts++;
			}

			/* as R_GenFanIndexes / R_GenStripIndexes */
			for (k = 0; k < count - 2; k++)
			{
				uint32_t *tri = indexes + num_indexes;

				if (fan)
				{
					tri[0] = first;
					tri[1] = first + k + 1;
					tri[2] = first + k + 2;
				}
				else if (k & 1)
				{
					tri[0] = first + k + 1;
					tri[1] = first + k;
					tri[2] = first + k + 2;
				}
				else
				{
					tri[0] = first + k;
					tri[1] = first + k + 1;
					tri[2] = first + k + 2;
				}

				num_indexes += 3;
			}
		}

		gpu->indexCount[m] = (uint32_t)num_indexes - gpu->firstIndex[m];
	}

	if (ok && num_verts && num_indexes)
	{
		QVk_CreateVertexBuffer(verts, num_verts * sizeof(*verts), &gpu->vertices, 0, 0);
		QVk_CreateIndexBuffer(indexes, num_indexes * sizeof(*indexes), &gpu->indices, 0, 0);
	}
	else
	{
		ok = false;
	}

	free(verts);
	free(indexes);
	return ok;
}

/* frames (3 words per vertex), the weight ranges and weights, in one buffer */
static qboolean
GpuModel_BuildData(const dmdx_t *hdr, gpumodel_t *gpu)
{
	const size_t frame_words = (size_t)hdr->num_xyz * 3;
	const qboolean weighted = (hdr->ofs_baseframe_joints != 0) && (hdr->num_weights > 0) &&
							  (hdr->ofs_mesh_verteces != 0);
	size_t words = frame_words * hdr->num_frames, i;
	uint32_t *data;
	int f;

	gpu->vertsBase = (uint32_t)words;

	if (weighted)
	{
		words += (size_t)hdr->num_xyz * 2;
		gpu->weightsBase = (uint32_t)words;
		words += (size_t)hdr->num_weights * 5;
	}

	if (!words || (words * 4 > vk_device.properties.limits.maxStorageBufferRange) || (words > 0x3fffffff))
	{
		return false;
	}

	data = malloc(words * 4);

	if (!data)
	{
		return false;
	}

	for (f = 0; f < hdr->num_frames; f++)
	{
		const daliasxframe_t *frame = (const daliasxframe_t *)((const byte *)hdr + hdr->ofs_frames +
															   f * hdr->framesize);
		uint32_t *out = data + frame_words * f;

		for (i = 0; i < (size_t)hdr->num_xyz; i++, out += 3)
		{
			const dxtrivertx_t *v = &frame->verts[i];

			out[0] = (uint32_t)v->v[0] | ((uint32_t)v->v[1] << 16);
			out[1] = (uint32_t)v->v[2] | ((uint32_t)(byte)v->normal[0] << 16) | ((uint32_t)(byte)v->normal[1] << 24);
			out[2] = (uint32_t)(byte)v->normal[2];
		}
	}

	if (weighted)
	{
		const dmdx_vertex_t *mesh_verts = (const dmdx_vertex_t *)((const byte *)hdr + hdr->ofs_mesh_verteces);
		const dmdx_weight_t *weights = (const dmdx_weight_t *)((const byte *)hdr + hdr->ofs_weights);
		uint32_t *out = data + gpu->vertsBase;

		for (i = 0; i < (size_t)hdr->num_xyz; i++)
		{
			int start = mesh_verts[i].start, count = mesh_verts[i].count;

			/* a range outside the weights skins to nothing, as the CPU path skips it */
			if ((start < 0) || (count < 0) || (start + count > hdr->num_weights))
			{
				start = count = 0;
			}

			out[i * 2] = (uint32_t)start;
			out[i * 2 + 1] = (uint32_t)count;
		}

		out = data + gpu->weightsBase;

		for (i = 0; i < (size_t)hdr->num_weights; i++, out += 5)
		{
			out[0] = (uint32_t)weights[i].joint;
			memcpy(out + 1, &weights[i].bias, 4);
			memcpy(out + 2, weights[i].pos, 12);
		}
	}

	{
		qvkbufferopts_t opts = {
			.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
			.reqMemFlags = 0,
			.prefMemFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		};

		QVk_CreateStagedBuffer(data, words * 4, &gpu->data, opts);
	}

	free(data);
	return true;
}

static qboolean
GpuModel_BuildSet(gpumodel_t *gpu)
{
	VkDescriptorSetAllocateInfo allocInfo = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
		.descriptorPool = gpumodel_pool,
		.descriptorSetCount = 1,
		.pSetLayouts = &vk_gpuModelDescSetLayout};
	VkDescriptorBufferInfo bufferInfo = {
		.buffer = gpu->data.resource.buffer,
		.offset = 0,
		.range = VK_WHOLE_SIZE};
	VkWriteDescriptorSet write = {
		.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
		.dstBinding = 0,
		.descriptorCount = 1,
		.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		.pBufferInfo = &bufferInfo};

	if (vkAllocateDescriptorSets(vk_device.logical, &allocInfo, &gpu->descriptorSet) != VK_SUCCESS)
	{
		return false;
	}

	write.dstSet = gpu->descriptorSet;
	vkUpdateDescriptorSets(vk_device.logical, 1, &write, 0, NULL);
	return true;
}

/* the model's GPU copy, built on its first draw; NULL: draw it on the CPU */
static gpumodel_t *
GpuModel_Get(model_t *mod, const dmdx_t *hdr)
{
	gpumodel_t *gpu = (gpumodel_t *)mod->gpumodel;

	if (gpu)
	{
		return gpu->usable ? gpu : NULL;
	}

	gpu = calloc(1, sizeof(*gpu));

	if (!gpu)
	{
		return NULL;
	}

	mod->gpumodel = gpu;

	if (!GpuModel_BuildGeometry(hdr, gpu))
	{
		return NULL;
	}

	if (!GpuModel_BuildData(hdr, gpu))
	{
		QVk_FreeBuffer(&gpu->vertices);
		QVk_FreeBuffer(&gpu->indices);
		return NULL;
	}

	if (!GpuModel_BuildSet(gpu))
	{
		QVk_FreeBuffer(&gpu->vertices);
		QVk_FreeBuffer(&gpu->indices);
		QVk_FreeBuffer(&gpu->data);
		return NULL;
	}

	gpu->usable = true;
	return gpu;
}

/* the animation part of the uniform block (model_gpu.vert, model_motion.vert):
   the lerp move, both frames' shares, the entity's scale, where its frames start */
static void
GpuModel_FillPose(const entity_t *entity, const dmdx_t *hdr, qboolean skinned,
	float *move, float *frontv, float *backv, float *entScale, int *anim)
{
	const float backlerp = entity->backlerp;
	const float frontlerp = 1.0f - backlerp;
	const int frameNumber = ((entity->frame >= 0) && (entity->frame < hdr->num_frames)) ? entity->frame : 0;
	const int oldframeNumber = ((entity->oldframe >= 0) && (entity->oldframe < hdr->num_frames)) ? entity->oldframe : 0;
	const daliasxframe_t *frame = (const daliasxframe_t *)((const byte *)hdr + hdr->ofs_frames + frameNumber * hdr->framesize);
	const daliasxframe_t *oldframe = (const daliasxframe_t *)((const byte *)hdr + hdr->ofs_frames + oldframeNumber * hdr->framesize);
	vec3_t delta, vectors[3];

	/* the delta back to the previous origin, times backlerp (as Vk_DrawAliasFrameLerp) */
	VectorSubtract(entity->oldorigin, entity->origin, delta);
	AngleVectors(entity->angles, vectors[0], vectors[1], vectors[2]);
	move[0] = DotProduct(delta, vectors[0]) * backlerp;
	move[1] = -DotProduct(delta, vectors[1]) * backlerp;
	move[2] = DotProduct(delta, vectors[2]) * backlerp;

	if (!skinned)
	{
		int i;

		for (i = 0; i < 3; i++)
		{
			move[i] += backlerp * oldframe->translate[i] + frontlerp * frame->translate[i];
			frontv[i] = frontlerp * frame->scale[i];
			backv[i] = backlerp * oldframe->scale[i];
		}
	}

	VectorCopy(entity->scale, entScale);
	anim[0] = (int)((size_t)frameNumber * hdr->num_xyz * 3);
	anim[1] = (int)((size_t)oldframeNumber * hdr->num_xyz * 3);
	anim[2] = skinned ? 1 : 0;
	anim[3] = hdr->num_joints;
}

/* a skinned model's joints for the shader: per joint rot 3x3 rows then pos,
   to three rows of (rot row, pos); false when there are none */
static qboolean
GpuModel_BoneRows(const dmdx_t *hdr, const entity_t *entity, float *rows)
{
	/* frames in range (a remembered pose can be from another model that
	   lived at the same address) */
	const int frame = ((entity->frame >= 0) && (entity->frame < hdr->num_frames)) ? entity->frame : 0;
	const int oldframe = ((entity->oldframe >= 0) && (entity->oldframe < hdr->num_frames)) ? entity->oldframe : 0;
	const float *bones = R_SkeletalBones(hdr, frame, oldframe, 1.0f - entity->backlerp, entity->backlerp, entity);
	int i;

	if (!bones)
	{
		return false;
	}

	for (i = 0; i < hdr->num_joints; i++)
	{
		const float *bone = bones + i * 12;
		float *row = rows + i * 12;

		row[0] = bone[0];
		row[1] = bone[1];
		row[2] = bone[2];
		row[3] = bone[9];
		row[4] = bone[3];
		row[5] = bone[4];
		row[6] = bone[5];
		row[7] = bone[10];
		row[8] = bone[6];
		row[9] = bone[7];
		row[10] = bone[8];
		row[11] = bone[11];
	}

	return true;
}

/* draws the entity's model with GPU animation; false: use the CPU path */
qboolean
Vk_GpuModel_Draw(entity_t *entity, model_t *mod, const dmdx_t *hdr, image_t *skin,
	const float *modelMatrix, int textured, const float *fx, const float *fxColor, const float *fxShape,
	const float *shadelight, const float *shadevector, int leftHandOffset, int translucentIdx)
{
	const qboolean colorOnly = 0 != (entity->flags &
										(RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE | RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM));
	const qboolean skinned = R_ModelSkinned(hdr, colorOnly);
	const daliasxframe_t *frame;
	gpumodel_ubo_t ubo;
	gpumodel_t *gpu;
	uint32_t uboOffset, bonesOffset;
	VkDescriptorSet uboSet, bonesSet;
	VkDeviceSize zero = 0;
	int i;

	if (!r_gpumodels || !r_gpumodels->value || (skinned && (hdr->num_joints > GPUMODEL_MAX_JOINTS)))
	{
		return false;
	}

	/* a stencil shadow is built from the CPU's vertices */
	if (r_shadows->value && !(entity->flags & (RF_TRANSLUCENT | RF_WEAPONMODEL)))
	{
		return false;
	}

	gpu = GpuModel_Get(mod, hdr);

	if (!gpu)
	{
		return false;
	}

	gpumodel_idle = false;
	frame = (const daliasxframe_t *)((const byte *)hdr + hdr->ofs_frames + entity->frame * hdr->framesize);

	memset(&ubo, 0, sizeof(ubo));
	ubo.pad[0] = ubo.pad[1] = ubo.pad[2] = 0; /* std140: the vec4s start on 16 bytes */
	memcpy(ubo.model, modelMatrix, sizeof(ubo.model));
	ubo.textured = textured;
	memcpy(ubo.fx, fx, sizeof(ubo.fx));
	memcpy(ubo.fxColor, fxColor, sizeof(ubo.fxColor));
	memcpy(ubo.fxShape, fxShape, sizeof(ubo.fxShape));
	VectorCopy(r_origin, ubo.viewOrigin);
	ubo.viewOrigin[3] = 1.0f;

	GpuModel_FillPose(entity, hdr, skinned, ubo.move, ubo.frontv, ubo.backv, ubo.entScale, ubo.anim);
	VectorCopy(shadelight, ubo.shadelight);
	ubo.shadelight[3] = (entity->flags & RF_TRANSLUCENT) ? entity->alpha : 1.0f;
	VectorCopy(shadevector, ubo.shadevector);
	ubo.shadevector[3] = (entity->flags & (RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE)) ? 1.0f : 0.0f;

	if (colorOnly)
	{
		/* the shell's shape, from the current frame as the CPU path does */
		R_ShellShape((entity->flags & RF_WEAPONMODEL) ? 2 : 1, hdr->num_xyz, frame->verts, ubo.move,
			ubo.frontv, ubo.backv, entity->scale, &ubo.shell[0], &ubo.shell[1], ubo.shellCenter);
		ubo.shell[2] = 1.0f;
	}

	ubo.skin[0] = (int)gpu->vertsBase;
	ubo.skin[1] = (int)gpu->weightsBase;

	memcpy(QVk_GetUniformBuffer(sizeof(ubo), &uboOffset, &uboSet), &ubo, sizeof(ubo));

	if (skinned)
	{
		float rows[GPUMODEL_MAX_JOINTS * 12] = {0};

		if (!GpuModel_BoneRows(hdr, entity, rows))
		{
			return false;
		}

		memcpy(QVk_GetUniformBuffer(hdr->num_joints * 48, &bonesOffset, &bonesSet), rows, hdr->num_joints * 48);
	}
	else
	{
		/* the shader doesn't read the joints: any block will do */
		bonesOffset = uboOffset;
		bonesSet = uboSet;
	}

	{
		/* player configuration screen model is using the UI renderpass */
		const int pidx = (r_newrefdef.rdflags & RDF_NOWORLDMODEL) ? RP_UI : RP_WORLD;
		qvkpipeline_t *pipelines[2][2] = {
			{&vk_drawGpuModelPipeline[pidx], &vk_drawGpuLefthandModelPipeline},
			{&vk_drawGpuNoDepthModelPipeline, &vk_drawGpuLefthandModelPipeline}};
		qvkpipeline_t *pipeline = pipelines[translucentIdx][leftHandOffset];
		const VkDescriptorSet sets[] = {skin->vk_texture.descriptorSet, uboSet, gpu->descriptorSet, bonesSet};
		const uint32_t offsets[] = {uboOffset, bonesOffset};

		QVk_BindPipeline(pipeline);
		vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
			pipeline->layout, 0, 4, sets, 2, offsets);
	}

	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &gpu->vertices.resource.buffer, &zero);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, gpu->indices.resource.buffer, 0, VK_INDEX_TYPE_UINT32);

	/* each mesh the entity shows (rr_mesh hides some) */
	for (i = 0; i < gpu->num_meshes; i++)
	{
		if ((entity->rr_mesh & (1 << i)) || !gpu->indexCount[i])
		{
			continue;
		}

		vkCmdDrawIndexed(vk_activeCmdbuffer, gpu->indexCount[i], 1, gpu->firstIndex[i], 0, 0);
		vk_num3Ddraws++;
	}

	return true;
}

/* optech2: motion vectors (vk_motion.c): model_motion.vert's block */
typedef struct
{
	float model[16];
	float prevModel[16];
	float viewProj[16];
	float prevViewProj[16];
	float move[4];
	float frontv[4];
	float backv[4];
	float entScale[4];
	float prevMove[4];
	float prevFrontv[4];
	float prevBackv[4];
	float prevEntScale[4];
	int anim[4];
	int prevAnim[4];
	int skin[4];
	float params[4];
	float jitter[4]; /* TAA's camera shift: this frame's, the frame before's */
} gpumodel_motion_ubo_t;

/* a model's motion vectors into the motion pass: placed with this frame's
   pose, model and camera matrices, and with the frame before's (previous).
   params: 8 floats, the block's params then its jitter.
   False when its data can't go on the GPU (then only the camera's show) */
qboolean
Vk_GpuModel_DrawMotion(const entity_t *entity, const entity_t *previous, model_t *mod,
	const float *model, const float *prevModel, const float *viewproj, const float *prevViewproj,
	const float *params, qvkpipeline_t *pipeline)
{
	const dmdx_t *hdr = (const dmdx_t *)mod->extradata;
	const qboolean skinned = R_ModelSkinned(hdr, false);
	gpumodel_motion_ubo_t ubo;
	gpumodel_t *gpu;
	uint32_t offsets[3];
	VkDescriptorSet sets[4];
	VkDeviceSize zero = 0;
	int i;

	if (skinned && (hdr->num_joints > GPUMODEL_MAX_JOINTS))
	{
		return false;
	}

	gpu = GpuModel_Get(mod, hdr);

	if (!gpu)
	{
		return false;
	}

	gpumodel_idle = false;
	memset(&ubo, 0, sizeof(ubo));
	memcpy(ubo.model, model, sizeof(ubo.model));
	memcpy(ubo.prevModel, prevModel, sizeof(ubo.prevModel));
	memcpy(ubo.viewProj, viewproj, sizeof(ubo.viewProj));
	memcpy(ubo.prevViewProj, prevViewproj, sizeof(ubo.prevViewProj));
	GpuModel_FillPose(entity, hdr, skinned, ubo.move, ubo.frontv, ubo.backv, ubo.entScale, ubo.anim);
	GpuModel_FillPose(previous, hdr, skinned, ubo.prevMove, ubo.prevFrontv, ubo.prevBackv, ubo.prevEntScale,
		ubo.prevAnim);
	ubo.skin[0] = (int)gpu->vertsBase;
	ubo.skin[1] = (int)gpu->weightsBase;
	memcpy(ubo.params, params, sizeof(ubo.params));
	memcpy(ubo.jitter, params + 4, sizeof(ubo.jitter)); /* the jitter follows the params */

	memcpy(QVk_GetUniformBuffer(sizeof(ubo), &offsets[0], &sets[0]), &ubo, sizeof(ubo));
	sets[1] = gpu->descriptorSet;

	if (skinned)
	{
		float rows[GPUMODEL_MAX_JOINTS * 12] = {0};

		if (!GpuModel_BoneRows(hdr, entity, rows))
		{
			return false;
		}

		memcpy(QVk_GetUniformBuffer(hdr->num_joints * 48, &offsets[1], &sets[2]), rows, hdr->num_joints * 48);

		if (!GpuModel_BoneRows(hdr, previous, rows))
		{
			return false;
		}

		memcpy(QVk_GetUniformBuffer(hdr->num_joints * 48, &offsets[2], &sets[3]), rows, hdr->num_joints * 48);
	}
	else
	{
		/* the shader doesn't read the joints: any block will do */
		offsets[1] = offsets[2] = offsets[0];
		sets[2] = sets[3] = sets[0];
	}

	QVk_BindPipeline(pipeline);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->layout, 0, 4, sets, 3,
		offsets);
	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &gpu->vertices.resource.buffer, &zero);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, gpu->indices.resource.buffer, 0, VK_INDEX_TYPE_UINT32);

	for (i = 0; i < gpu->num_meshes; i++)
	{
		if ((entity->rr_mesh & (1 << i)) || !gpu->indexCount[i])
		{
			continue;
		}

		vkCmdDrawIndexed(vk_activeCmdbuffer, gpu->indexCount[i], 1, gpu->firstIndex[i], 0, 0);
	}

	return true;
}
