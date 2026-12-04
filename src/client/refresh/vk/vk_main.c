/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (C) 2018-2019 Krzysztof Kondrak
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
 * Refresher setup and main part of the frame generation
 *
 * =======================================================================
 */

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#else
#include <SDL2/SDL.h>
#endif

#include "header/local.h"

#define REF_VERSION "OpenTech2 Vulkan Refresher (based on vkQuake2 v1.4.3)"

// world rendered and ready to render 2d elements
static qboolean world_rendered;
static qboolean drawing_view_target; /* optech2: an offscreen view (vk_viewtarget.c) is being drawn */
/* optech2: SMAA's result for the postprocess pass this frame, NULL: none */
static const VkDescriptorSet *world_smaa_view = NULL;
static const VkDescriptorSet *world_motion_view = NULL; /* optech2: r_motionvectors 2 shows them */
// RP_WORLD starts before this frame's refdef is known, so whether the warp
// pass has anything to do is decided from the previous frame
static qboolean world_warp_wanted;
static qboolean RE_IsHighDPIaware = false;

refimport_t ri;

static size_t r_time1;
model_t *r_worldmodel;

vkconfig_t vk_config;
vkstate_t vk_state;

image_t *r_notexture; // use for bad textures
image_t *r_particletexture; // little dot for particles
image_t *r_squaretexture; // rectangle for particles
int c_brush_polys, c_alias_polys;
static float v_blend[4]; // final blending color

//
// view origin
//
vec3_t vup;
vec3_t vpn;
vec3_t vright;
vec3_t r_origin;

float r_projection_matrix[16];
/* optech2: TAA's camera jitter: this frame's shift in normalized device
   coordinates, last frame's, and whether projections take it now */
float r_jitterNdc[2];
float r_previousJitterNdc[2];
qboolean r_jitterOn;
float r_jitterPixels[2]; /* optech2: FSR 3 */
static qboolean world_fsr3; /* optech2: FSR 3 made the world image full size this frame */
float r_view_matrix[16];
float r_viewproj_matrix[16];
// correction matrix for perspective in Vulkan
static float r_vulkan_correction[16] = {1.f, 0.f, 0.f, 0.f,
	0.f, -1.f, 0.f, 0.f,
	0.f, 0.f, .5f, 0.f,
	0.f, 0.f, .5f, 1.f};
//
// screen size info
//

cvar_t *vk_overbrightbits;
cvar_t *vk_picmip;
cvar_t *vk_finish;
#if defined(__APPLE__)
cvar_t *vk_molten_fastmath;
cvar_t *vk_molten_metalbuffers;
#endif
cvar_t *vk_pixel_size;
cvar_t *vk_directrender;
cvar_t *r_hdr; /* optech2: the world drawn in 16-bit float colour (vid_restart) */
cvar_t *r_framegen; /* optech2: AMD FSR 3 frame generation (Vulkan, vid_restart) */
static cvar_t *vk_particle_size;
static cvar_t *vk_particle_att_a;
static cvar_t *vk_particle_att_b;
static cvar_t *vk_particle_att_c;
static cvar_t *vk_particle_min_size;
static cvar_t *vk_particle_max_size;
static cvar_t *vk_custom_particles;
cvar_t *vk_postprocess;
cvar_t *vk_texturemode;
cvar_t *vk_lmaptexturemode;
cvar_t *vk_mip_nearfilter;
cvar_t *vk_sampleshading;
cvar_t *vk_device_idx;
static cvar_t *vk_underwater;

#if defined(__APPLE__)
PFN_vkGetPhysicalDeviceMetalFeaturesMVK qvkGetPhysicalDeviceMetalFeaturesMVK;
PFN_vkGetMoltenVKConfigurationMVK qvkGetMoltenVKConfigurationMVK;
PFN_vkSetMoltenVKConfigurationMVK qvkSetMoltenVKConfigurationMVK;
#endif

void
R_RotateForEntity(const entity_t *e, float *mvMatrix)
{
	Mat_Rotate(mvMatrix, -e->angles[2], 1.f, 0.f, 0.f);
	Mat_Rotate(mvMatrix, -e->angles[0], 0.f, 1.f, 0.f);
	Mat_Rotate(mvMatrix, e->angles[1], 0.f, 0.f, 1.f);
	Mat_Translate(mvMatrix, e->origin[0], e->origin[1], e->origin[2]);
}

static void
R_DrawSpriteModel(entity_t *currententity, const model_t *currentmodel)
{
	float alpha = 1.0F;
	vec3_t point, scale;
	const dsprframe_t *frame;
	float *up, *right;
	dsprite_t *psprite;
	image_t *skin = NULL;
	vec3_t spriteQuad[4];
	qvkpipeline_t *pipeline;

	VectorCopy(currententity->scale, scale);

	/* don't even bother culling, because it's just
	   a single polygon without a surface cache */
	psprite = (dsprite_t *)currentmodel->extradata;

	currententity->frame %= psprite->numframes;
	frame = &psprite->frames[currententity->frame];

	/* normal sprite */
	up = vup;
	right = vright;

	if (currententity->flags & RF_TRANSLUCENT)
	{
		alpha = currententity->alpha;
	}

	VectorMA(currententity->origin, -frame->origin_y * scale[0], up, point);
	VectorMA(point, -frame->origin_x * scale[1], right, spriteQuad[0]);
	VectorMA(currententity->origin, (frame->height - frame->origin_y) * scale[0], up, point);
	VectorMA(point, -frame->origin_x * scale[1], right, spriteQuad[1]);
	VectorMA(currententity->origin, (frame->height - frame->origin_y) * scale[0], up, point);
	VectorMA(point, (frame->width - frame->origin_x) * scale[1], right, spriteQuad[2]);
	VectorMA(currententity->origin, -frame->origin_y * scale[0], up, point);
	VectorMA(point, (frame->width - frame->origin_x) * scale[1], right, spriteQuad[3]);

	float quadVerts[] = {spriteQuad[0][0], spriteQuad[0][1], spriteQuad[0][2], 0.f, 1.f,
		spriteQuad[1][0], spriteQuad[1][1], spriteQuad[1][2], 0.f, 0.f,
		spriteQuad[2][0], spriteQuad[2][1], spriteQuad[2][2], 1.f, 0.f,
		spriteQuad[0][0], spriteQuad[0][1], spriteQuad[0][2], 0.f, 1.f,
		spriteQuad[2][0], spriteQuad[2][1], spriteQuad[2][2], 1.f, 0.f,
		spriteQuad[3][0], spriteQuad[3][1], spriteQuad[3][2], 1.f, 1.f};

	/* Handle RF_FLARE: additive blend */
	if (currententity->flags & RF_FLARE)
	{
		pipeline = &vk_drawSpriteFlaresPipeline;
	}
	else
	{
		pipeline = &vk_drawSpritePipeline;
	}

	vkCmdPushConstants(vk_activeCmdbuffer, pipeline->layout,
		VK_SHADER_STAGE_VERTEX_BIT, sizeof(r_viewproj_matrix), sizeof(alpha), &alpha);
	QVk_BindPipeline(pipeline);

	VkBuffer vbo;
	VkDeviceSize vboOffset;
	uint8_t *vertData = QVk_GetVertexBuffer(sizeof(quadVerts), &vbo, &vboOffset);
	memcpy(vertData, quadVerts, sizeof(quadVerts));

	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);

	float gamma = 2.1F - vid_gamma->value;

	vkCmdPushConstants(vk_activeCmdbuffer, vk_drawTexQuadPipeline[vk_state.current_renderpass].layout,
		VK_SHADER_STAGE_FRAGMENT_BIT, PUSH_CONSTANT_VERTEX_SIZE * sizeof(float), sizeof(gamma), &gamma);

	if (currententity->frame < currentmodel->numskins)
	{
		skin = currentmodel->skins[currententity->frame];
	}

	if (!skin)
	{
		skin = r_notexture;
	}

	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawSpritePipeline.layout, 0, 1,
		&skin->vk_texture.descriptorSet, 0, NULL);
	vkCmdDraw(vk_activeCmdbuffer, 6, 1, 0, 0);
	vk_num3Ddraws++;
}

static void
R_DrawNullModel(entity_t *currententity)
{
	vec3_t shadelight;
	int i, j;

	if (currententity->flags & RF_FULLBRIGHT || !r_worldmodel || !r_worldmodel->lightdata)
	{
		shadelight[0] = shadelight[1] = shadelight[2] = 1.0F;
	}
	else
	{
		R_LightPoint(r_worldmodel, currententity,
			currententity->origin, shadelight, lightspot);
	}

	float model[16];
	Mat_Identity(model);
	R_RotateForEntity(currententity, model);

	vec3_t verts[24];
	verts[0][0] = 0.f;
	verts[0][1] = 0.f;
	verts[0][2] = -16.f;
	verts[1][0] = shadelight[0];
	verts[1][1] = shadelight[1];
	verts[1][2] = shadelight[2];

	for (i = 2, j = 0; i < 12; i += 2, j++)
	{
		verts[i][0] = 16 * cos(j * M_PI / 2);
		verts[i][1] = 16 * sin(j * M_PI / 2);
		verts[i][2] = 0.f;
		verts[i + 1][0] = shadelight[0];
		verts[i + 1][1] = shadelight[1];
		verts[i + 1][2] = shadelight[2];
	}

	verts[12][0] = 0.f;
	verts[12][1] = 0.f;
	verts[12][2] = 16.f;
	verts[13][0] = shadelight[0];
	verts[13][1] = shadelight[1];
	verts[13][2] = shadelight[2];

	for (i = 23, j = 4; i > 13; i -= 2, j--)
	{
		verts[i - 1][0] = 16 * cos(j * M_PI / 2);
		verts[i - 1][1] = 16 * sin(j * M_PI / 2);
		verts[i - 1][2] = 0.f;
		verts[i][0] = shadelight[0];
		verts[i][1] = shadelight[1];
		verts[i][2] = shadelight[2];
	}

	VkBuffer vbo, *buffer;
	VkDeviceSize vboOffset, dstOffset;
	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *vertData = QVk_GetVertexBuffer(sizeof(verts), &vbo, &vboOffset);
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(model), &uboOffset, &uboDescriptorSet);
	memcpy(vertData, verts, sizeof(verts));
	memcpy(uboData, model, sizeof(model));

	Mesh_IndexesRealloc(24);
	R_GenFanIndexes(vertIdxData, 0, 4);
	R_GenFanIndexes(vertIdxData + 4 * 3, 6, 10);
	buffer = UpdateIndexBuffer(vertIdxData, 24 * sizeof(uint16_t), &dstOffset);

	QVk_BindPipeline(&vk_drawNullModelPipeline);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawNullModelPipeline.layout, 0, 1, &uboDescriptorSet, 1, &uboOffset);
	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *buffer, dstOffset, VK_INDEX_TYPE_UINT16);
	vkCmdDrawIndexed(vk_activeCmdbuffer, 24, 1, 0, 0, 0);
	vk_num3Ddraws++;
}

static void
R_DrawEntitiesOnList(void)
{
	qboolean translucent_entities = false;
	int i;

	if (!r_drawentities->value)
	{
		return;
	}

	/* draw non-transparent first */
	/* optech2: the frontend's solid entities (scale fixed, out-of-view alias models culled) */
	translucent_entities = r_view.num_translucent > 0;

	for (i = 0; i < r_view.num_solid; i++)
	{
		entity_t *currententity = r_view.solid[i];

		if (currententity->flags & RF_BEAM)
		{
			R_DrawBeam(currententity);
		}
		else
		{
			const model_t *currentmodel = currententity->model;

			if (!currentmodel)
			{
				R_DrawNullModel(currententity);
				continue;
			}

			switch (currentmodel->type)
			{
				case mod_alias:
					R_DrawAliasModel(currententity, currentmodel);
					break;
				case mod_brush:
					R_DrawBrushModel(currententity, currentmodel);
					break;
				case mod_sprite:
					R_DrawSpriteModel(currententity, currentmodel);
					break;
				default:
					Com_Printf("%s: Bad modeltype %d\n",
						__func__, currentmodel->type);
					break;
			}
		}
	}

	if (!translucent_entities)
	{
		return;
	}

	/* draw transparent entities
	   we could sort these if it ever
	   becomes a problem... */

	/* optech2: the frontend's translucent entities */
	for (i = 0; i < r_view.num_translucent; i++)
	{
		entity_t *currententity = r_view.translucent[i];

		if (currententity->flags & RF_BEAM)
		{
			R_DrawBeam(currententity);
		}
		else
		{
			const model_t *currentmodel = currententity->model;

			if (!currentmodel)
			{
				R_DrawNullModel(currententity);
				continue;
			}

			switch (currentmodel->type)
			{
				case mod_alias:
					R_DrawAliasModel(currententity, currentmodel);
					break;
				case mod_brush:
					R_DrawBrushModel(currententity, currentmodel);
					break;
				case mod_sprite:
					R_DrawSpriteModel(currententity, currentmodel);
					break;
				default:
					Com_Printf("%s: Bad modeltype %d\n",
						__func__, currentmodel->type);
					return;
			}
		}
	}
}

typedef struct
{
	float x, y, z, r, g, b, a, u, v;
} vk_pvertex;

typedef struct
{
	const particle_t *particles;
	vk_pvertex *visibleParticles;
	vec3_t up;
	vec3_t right;
} vk_particle_job_t;

static void
Vk_DrawParticles_Worker(size_t start, size_t end, void *user)
{
	const vk_particle_job_t *job = (const vk_particle_job_t *)user;
	vk_pvertex *currentvertex;
	size_t i;

	i = start;
	currentvertex = &job->visibleParticles[i * 3];

	for (; i < end; i++)
	{
		const particle_t *p = &job->particles[i];
		YQ2_ALIGNAS_TYPE(unsigned)
		byte color[4];
		float scale;

		scale = (p->origin[0] - r_origin[0]) * vpn[0] +
				(p->origin[1] - r_origin[1]) * vpn[1] +
				(p->origin[2] - r_origin[2]) * vpn[2];

		if (scale < 20)
		{
			scale = 1;
		}
		else
		{
			scale = 1 + scale * 0.004;
		}

		*(int *)color = p->color;

		float r = color[0] / 255.f;
		float g = color[1] / 255.f;
		float b = color[2] / 255.f;

		currentvertex->x = p->origin[0];
		currentvertex->y = p->origin[1];
		currentvertex->z = p->origin[2];
		currentvertex->r = r;
		currentvertex->g = g;
		currentvertex->b = b;
		currentvertex->a = p->alpha;
		currentvertex->u = 0.0625;
		currentvertex->v = 0.0625;
		currentvertex++;

		currentvertex->x = p->origin[0] + job->up[0] * scale;
		currentvertex->y = p->origin[1] + job->up[1] * scale;
		currentvertex->z = p->origin[2] + job->up[2] * scale;
		currentvertex->r = r;
		currentvertex->g = g;
		currentvertex->b = b;
		currentvertex->a = p->alpha;
		currentvertex->u = 1.0625;
		currentvertex->v = 0.0625;
		currentvertex++;

		currentvertex->x = p->origin[0] + job->right[0] * scale;
		currentvertex->y = p->origin[1] + job->right[1] * scale;
		currentvertex->z = p->origin[2] + job->right[2] * scale;
		currentvertex->r = r;
		currentvertex->g = g;
		currentvertex->b = b;
		currentvertex->a = p->alpha;
		currentvertex->u = 0.0625;
		currentvertex->v = 1.0625;
		currentvertex++;
	}
}

static void
Vk_DrawParticles(int num_particles, const particle_t particles[])
{
	const vk_pvertex *currentvertex;
	vec3_t up, right;

	if (!num_particles)
	{
		return;
	}

	VectorScale(vup, 1.5, up);
	VectorScale(vright, 1.5, right);

	static vk_pvertex visibleParticles[MAX_PARTICLES * 3];

	if (num_particles > MAX_PARTICLES)
	{
		num_particles = MAX_PARTICLES;
	}

	vk_particle_job_t job;
	job.particles = particles;
	job.visibleParticles = visibleParticles;
	VectorCopy(up, job.up);
	VectorCopy(right, job.right);

	R_ParallelTasks(num_particles, 1024, Vk_DrawParticles_Worker, &job, __func__);

	currentvertex = visibleParticles + num_particles * 3;

	QVk_BindPipeline(&vk_drawParticlesPipeline);

	VkBuffer vbo;
	VkDeviceSize vboOffset;
	uint8_t *vertData = QVk_GetVertexBuffer((currentvertex - visibleParticles) * sizeof(vk_pvertex), &vbo, &vboOffset);
	memcpy(vertData, &visibleParticles, (currentvertex - visibleParticles) * sizeof(vk_pvertex));

	float gamma = 2.1F - vid_gamma->value;

	vkCmdPushConstants(vk_activeCmdbuffer, vk_drawTexQuadPipeline[vk_state.current_renderpass].layout,
		VK_SHADER_STAGE_FRAGMENT_BIT, PUSH_CONSTANT_VERTEX_SIZE * sizeof(float), sizeof(gamma), &gamma);

	if (vk_custom_particles->value == 2)
	{
		vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
			vk_drawParticlesPipeline.layout, 0, 1,
			&r_squaretexture->vk_texture.descriptorSet, 0, NULL);
	}
	else
	{
		vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
			vk_drawParticlesPipeline.layout, 0, 1,
			&r_particletexture->vk_texture.descriptorSet, 0, NULL);
	}

	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdDraw(vk_activeCmdbuffer, (currentvertex - visibleParticles), 1, 0, 0);
	vk_num3Ddraws++;
}

/* optech2: cel shading outline width in screen pixels, 0 when off or when the
   depth buffer can't be read (multisampling) */
static float cel_znear = 4.0f, cel_zfar = 4096.0f;

static float
R_CelOutline(void)
{
	/* optech2: on when any lines are: silhouettes or corners */
	if (!r_celshading->value || ((r_cel_outline->value <= 0.0f) && (r_cel_creases->value <= 0.0f)) ||
		!QVk_DepthReadable())
	{
		return 0.0f;
	}

	return 1.0f;
}

/* optech2: how many window pixels one world pixel covers: vk_pixel_size (the
   retro look) and r_renderscale (draw smaller, upscale with FSR 1) together.
   Below 1 the world is drawn bigger than the screen (r_renderscale above 1,
   as far as the world images were made for) and averaged down. */
static float
R_PixelSize(void)
{
	const float pixel = (vk_pixel_size->value < 1.0f) ? 1.0f : vk_pixel_size->value;
	float scale = r_renderscale->value;

	if ((scale > 1.0f) && (vk_worldExtent.width > vk_swapchain.extent.width))
	{
		return (float)vk_swapchain.extent.width / (float)vk_worldExtent.width;
	}

	scale = (scale < 0.25f) ? 0.25f : (scale > 1.0f) ? 1.0f
													 : scale;
	return pixel / scale;
}

/* optech2: r_sharpen (0 off .. 1 strongest) as FSR's RCAS sharpness in stops
   (0 is the most, each stop halves it), negative when off */
static float
R_SharpenStops(void)
{
	const float sharpen = r_sharpen->value;

	if (sharpen <= 0.0f)
	{
		return -1.0f;
	}

	return (sharpen >= 1.0f) ? 0.0f : (1.0f - sharpen) * 2.0f;
}

static void
R_DrawParticles(void)
{
	if (vk_custom_particles->value == 1)
	{
		int i;
		byte color[4];
		const particle_t *p;

		if (!r_newrefdef.num_particles)
			return;

		typedef struct
		{
			float x, y, z, r, g, b, a;
		} ppoint;

		struct
		{
			float particleSize;
			float particleScale;
			float minPointSize;
			float maxPointSize;
			float att_a;
			float att_b;
			float att_c;
		} particleUbo;

		// Particle size needs to be scaled down proportionally to vk_pixel_size.
		const float divisor = R_PixelSize();
		particleUbo.particleSize = vk_particle_size->value / divisor;
		particleUbo.particleScale = vid.width * ri.Cvar_Get("viewsize", "100", CVAR_ARCHIVE)->value / 102400;
		particleUbo.minPointSize = vk_particle_min_size->value;
		particleUbo.maxPointSize = vk_particle_max_size->value;
		particleUbo.att_a = vk_particle_att_a->value;
		particleUbo.att_b = vk_particle_att_b->value;
		particleUbo.att_c = vk_particle_att_c->value;

		QVk_BindPipeline(&vk_drawPointParticlesPipeline);

		VkBuffer vbo;
		VkDeviceSize vboOffset;
		uint32_t uboOffset;
		VkDescriptorSet uboDescriptorSet;
		ppoint *vertData = (ppoint *)QVk_GetVertexBuffer(sizeof(ppoint) * r_newrefdef.num_particles, &vbo, &vboOffset);
		uint8_t *uboData = QVk_GetUniformBuffer(sizeof(particleUbo), &uboOffset, &uboDescriptorSet);

		for (i = 0, p = r_newrefdef.particles; i < r_newrefdef.num_particles; i++, p++)
		{
			*(int *)color = p->color;

			float r = color[0] / 255.f;
			float g = color[1] / 255.f;
			float b = color[2] / 255.f;

			vertData[i].x = p->origin[0];
			vertData[i].y = p->origin[1];
			vertData[i].z = p->origin[2];
			vertData[i].r = r;
			vertData[i].g = g;
			vertData[i].b = b;
			vertData[i].a = p->alpha;
		}

		memcpy(uboData, &particleUbo, sizeof(particleUbo));
		vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_drawPointParticlesPipeline.layout, 0, 1, &uboDescriptorSet, 1, &uboOffset);
		vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
		vkCmdDraw(vk_activeCmdbuffer, r_newrefdef.num_particles, 1, 0, 0);
		vk_num3Ddraws++;
	}
	else
	{
		Vk_DrawParticles(r_newrefdef.num_particles, r_newrefdef.particles);
	}
}

static void
R_PolyBlend(void)
{
	if (!r_polyblend->value)
	{
		return;
	}

	if (!v_blend[3])
	{
		return;
	}

	QVk_DrawColorRect(
		0.f, 0.f, 1.0f, 1.0f,
		v_blend[0], v_blend[1], v_blend[2], v_blend[3],
		RP_WORLD);
}

static void
R_SetupFrame(void)
{
	r_framecount++;

	/* build the transformation matrix for the given view angles */
	VectorCopy(r_newrefdef.vieworg, r_origin);

	AngleVectors(r_newrefdef.viewangles, vpn, vright, vup);

	/* optech2: the view clusters and leaves are the frontend's (main thread) */

	R_CombineBlendWithFog(v_blend, true);

	if (r_speeds->value)
	{
		c_brush_polys = 0;
		c_alias_polys = 0;
		r_time1 = SDL_GetTicks();
	}

	/* clear out the portion of the screen that the NOWORLDMODEL defines
	   unlike OpenGL, draw a rectangle in proper location - it's easier to do in Vulkan */
	if (r_newrefdef.rdflags & RDF_NOWORLDMODEL)
	{
		QVk_DrawColorRect(
			(float)r_newrefdef.x / vid.width,
			(float)r_newrefdef.y / vid.height,
			(float)r_newrefdef.width / vid.width,
			(float)r_newrefdef.height / vid.height,
			.3f, .3f, .3f, 1.f, RP_UI);
	}
}

void
Mat_Identity(float *matrix)
{
	matrix[0] = 1.f;
	matrix[1] = 0.f;
	matrix[2] = 0.f;
	matrix[3] = 0.f;
	matrix[4] = 0.f;
	matrix[5] = 1.f;
	matrix[6] = 0.f;
	matrix[7] = 0.f;
	matrix[8] = 0.f;
	matrix[9] = 0.f;
	matrix[10] = 1.f;
	matrix[11] = 0.f;
	matrix[12] = 0.f;
	matrix[13] = 0.f;
	matrix[14] = 0.f;
	matrix[15] = 1.f;
}

void
Mat_Mul(const float *m1, const float *m2, float *res)
{
	const float mul[16] = {m1[0] * m2[0] + m1[1] * m2[4] + m1[2] * m2[8] + m1[3] * m2[12],
		m1[0] * m2[1] + m1[1] * m2[5] + m1[2] * m2[9] + m1[3] * m2[13],
		m1[0] * m2[2] + m1[1] * m2[6] + m1[2] * m2[10] + m1[3] * m2[14],
		m1[0] * m2[3] + m1[1] * m2[7] + m1[2] * m2[11] + m1[3] * m2[15],
		m1[4] * m2[0] + m1[5] * m2[4] + m1[6] * m2[8] + m1[7] * m2[12],
		m1[4] * m2[1] + m1[5] * m2[5] + m1[6] * m2[9] + m1[7] * m2[13],
		m1[4] * m2[2] + m1[5] * m2[6] + m1[6] * m2[10] + m1[7] * m2[14],
		m1[4] * m2[3] + m1[5] * m2[7] + m1[6] * m2[11] + m1[7] * m2[15],
		m1[8] * m2[0] + m1[9] * m2[4] + m1[10] * m2[8] + m1[11] * m2[12],
		m1[8] * m2[1] + m1[9] * m2[5] + m1[10] * m2[9] + m1[11] * m2[13],
		m1[8] * m2[2] + m1[9] * m2[6] + m1[10] * m2[10] + m1[11] * m2[14],
		m1[8] * m2[3] + m1[9] * m2[7] + m1[10] * m2[11] + m1[11] * m2[15],
		m1[12] * m2[0] + m1[13] * m2[4] + m1[14] * m2[8] + m1[15] * m2[12],
		m1[12] * m2[1] + m1[13] * m2[5] + m1[14] * m2[9] + m1[15] * m2[13],
		m1[12] * m2[2] + m1[13] * m2[6] + m1[14] * m2[10] + m1[15] * m2[14],
		m1[12] * m2[3] + m1[13] * m2[7] + m1[14] * m2[11] + m1[15] * m2[15]};

	memcpy(res, mul, sizeof(float) * 16);
}

void
Mat_Translate(float *matrix, float x, float y, float z)
{
	const float t[16] = {1.f, 0.f, 0.f, 0.f,
		0.f, 1.f, 0.f, 0.f,
		0.f, 0.f, 1.f, 0.f,
		x, y, z, 1.f};

	Mat_Mul(matrix, t, matrix);
}

void
Mat_Rotate(float *matrix, float deg, float x, float y, float z)
{
	double c = cos(deg * M_PI / 180.0);
	double s = sin(deg * M_PI / 180.0);
	double cd = 1.0 - c;
	vec3_t r = {x, y, z};
	VectorNormalize(r);

	const float rot[16] = {(double)r[0] * r[0] * cd + c, (double)r[1] * r[0] * cd + r[2] * s, (double)r[0] * r[2] * cd - r[1] * s, 0.f,
		(double)r[0] * r[1] * cd - r[2] * s, (double)r[1] * r[1] * cd + c, (double)r[1] * r[2] * cd + r[0] * s, 0.f,
		(double)r[0] * r[2] * cd + r[1] * s, (double)r[1] * r[2] * cd - r[0] * s, (double)r[2] * r[2] * cd + c, 0.f,
		0.f, 0.f, 0.f, 1.f};

	Mat_Mul(matrix, rot, matrix);
}

void
Mat_Scale(float *matrix, float x, float y, float z)
{
	const float s[16] = {x, 0.f, 0.f, 0.f,
		0.f, y, 0.f, 0.f,
		0.f, 0.f, z, 0.f,
		0.f, 0.f, 0.f, 1.f};

	Mat_Mul(matrix, s, matrix);
}

void
Mat_Perspective(float *matrix, const float *correction_matrix, float fovy, float aspect,
	float zNear, float zFar)
{
	float xmin, xmax, ymin, ymax;

	ymax = zNear * tan(fovy * M_PI / 360.0);
	ymin = -ymax;

	xmin = ymin * aspect;
	xmax = ymax * aspect;

	xmin += -(2 * vk_state.camera_separation) / zNear;
	xmax += -(2 * vk_state.camera_separation) / zNear;

	float proj[16];
	memset(proj, 0, sizeof(float) * 16);
	proj[0] = 2.f * zNear / (xmax - xmin);
	proj[2] = (xmax + xmin) / (xmax - xmin);
	proj[5] = 2.f * zNear / (ymax - ymin);
	proj[6] = (ymax + ymin) / (ymax - ymin);
	proj[10] = -(zFar + zNear) / (zFar - zNear);
	proj[11] = -1.f;
	proj[14] = -2.f * zFar * zNear / (zFar - zNear);

	// Convert projection matrix to Vulkan coordinate system (https://matthewwellings.com/blog/the-new-vulkan-coordinate-system/)
	Mat_Mul(proj, correction_matrix, matrix);

	/* optech2: TAA's sub-pixel shift of the world view (every projection
	   drawn in it, the view weapon's too): clip x and y move by w times it */
	if (r_jitterOn)
	{
		const float shift[16] = {1.f, 0.f, 0.f, 0.f,
			0.f, 1.f, 0.f, 0.f,
			0.f, 0.f, 1.f, 0.f,
			r_jitterNdc[0], r_jitterNdc[1], 0.f, 1.f};

		Mat_Mul(matrix, shift, matrix);
	}
}

void
Mat_Ortho(float *matrix, float left, float right, float bottom, float top,
	float zNear, float zFar)
{
	float proj[16];
	memset(proj, 0, sizeof(float) * 16);
	proj[0] = 2.f / (right - left);
	proj[3] = (right + left) / (right - left);
	proj[5] = 2.f / (top - bottom);
	proj[7] = (top + bottom) / (top - bottom);
	proj[10] = -2.f / (zFar - zNear);
	proj[11] = -(zFar + zNear) / (zFar - zNear);
	proj[15] = 1.f;

	// Convert projection matrix to Vulkan coordinate system (https://matthewwellings.com/blog/the-new-vulkan-coordinate-system/)
	Mat_Mul(proj, r_vulkan_correction, matrix);
}

/*
=============
R_SetupVulkan
=============
*/
static void
R_SetupVulkan(void)
{
	float r_proj_aspect;
	float r_proj_fovx;
	float r_proj_fovy;
	int x, x2, y2, y, w, h;
	float dist = R_GetFarValue(r_worldmodel);
	const float zNear = R_GetNearValue();

	/* Render old elements before change viewport */
	QVk_Draw2DCallsRender();

	/* set up viewport */
	x = floor(r_newrefdef.x * vid.width / (float)vid.width);
	x2 = ceil((r_newrefdef.x + r_newrefdef.width) * vid.width / (float)vid.width);
	y = floor(vid.height - r_newrefdef.y * vid.height / (float)vid.height);
	y2 = ceil(vid.height - (r_newrefdef.y + r_newrefdef.height) * vid.height / (float)vid.height);

	w = x2 - x;
	h = y - y2;

	VkViewport viewport = {
		.x = x,
		.y = vid.height - h - y2,
		.width = w,
		.height = h,
		.minDepth = 0.f,
		.maxDepth = 1.f,
	};

	// When rendering the world, reduce viewport size proportionally to vk_pixel_size.
	if ((vk_state.current_renderpass == RP_WORLD) && !drawing_view_target) /* optech2: an offscreen view is at its own size */
	{
		const float divisor = R_PixelSize();
		viewport.x /= divisor;
		viewport.y /= divisor;
		viewport.width /= divisor;
		viewport.height /= divisor;
	}

	vkCmdSetViewport(vk_activeCmdbuffer, 0, 1, &viewport);

	/* optech2: TAA shifts the world view by a different sub-pixel amount each
	   frame (Halton 2, 3: 8 spots spread over the pixel) */
	r_jitterOn = false;

	if (!(r_newrefdef.rdflags & RDF_NOWORLDMODEL) && (vk_state.current_renderpass == RP_WORLD) && !drawing_view_target)
	{
		r_previousJitterNdc[0] = r_jitterNdc[0];
		r_previousJitterNdc[1] = r_jitterNdc[1];
		r_jitterNdc[0] = r_jitterNdc[1] = 0.0f;
		r_jitterPixels[0] = r_jitterPixels[1] = 0.0f;

		if (QVk_Fsr3Active() && (viewport.width > 0) && (viewport.height > 0))
		{
			/* optech2: FSR 3's own sequence */
			QVk_Fsr3Jitter(viewport.width, viewport.height, r_jitterNdc, r_jitterPixels);
			r_jitterOn = true;
		}
		else if (QVk_TaaActive() && (viewport.width > 0) && (viewport.height > 0))
		{
			static const float halton[8][2] = {{0.5f, 0.333333f}, {0.25f, 0.666667f}, {0.75f, 0.111111f},
				{0.125f, 0.444444f}, {0.625f, 0.777778f}, {0.375f, 0.222222f}, {0.875f, 0.555556f},
				{0.0625f, 0.888889f}};
			static unsigned jitterIndex;
			const float *spot = halton[jitterIndex++ & 7];

			/* a shift of -0.5..0.5 pixels; 2 / size of them in NDC */
			r_jitterNdc[0] = (spot[0] - 0.5f) * 2.0f / viewport.width;
			r_jitterNdc[1] = (spot[1] - 0.5f) * 2.0f / viewport.height;
			r_jitterOn = true;
		}
	}

	// set up projection matrix
	r_proj_fovx = r_newrefdef.fov_x;
	r_proj_fovy = r_newrefdef.fov_y;
	r_proj_aspect = (float)r_newrefdef.width / r_newrefdef.height;
	Mat_Perspective(r_projection_matrix, r_vulkan_correction, r_proj_fovy, r_proj_aspect, zNear, dist);
	cel_znear = zNear; /* optech2: the cel outline pass turns depth back into distance */
	cel_zfar = dist;

	R_SetFrustum(vup, vpn, vright, r_origin, r_proj_fovx, r_proj_fovy);
	/* compute view-space clip planes and indexes for software-style culling */
	R_TransformFrustum(r_origin, vright, vup, vpn);

	// set up view matrix
	Mat_Identity(r_view_matrix);
	// put Z going up
	Mat_Translate(r_view_matrix, -r_newrefdef.vieworg[0], -r_newrefdef.vieworg[1], -r_newrefdef.vieworg[2]);
	Mat_Rotate(r_view_matrix, -r_newrefdef.viewangles[1], 0.f, 0.f, 1.f);
	Mat_Rotate(r_view_matrix, -r_newrefdef.viewangles[0], 0.f, 1.f, 0.f);
	Mat_Rotate(r_view_matrix, -r_newrefdef.viewangles[2], 1.f, 0.f, 0.f);
	Mat_Rotate(r_view_matrix, 90.f, 0.f, 0.f, 1.f);
	Mat_Rotate(r_view_matrix, -90.f, 1.f, 0.f, 0.f);

	// precalculate view-projection matrix
	Mat_Mul(r_view_matrix, r_projection_matrix, r_viewproj_matrix);

	/* optech2: the world view's camera, for its motion vectors */
	if (!(r_newrefdef.rdflags & RDF_NOWORLDMODEL) && (vk_state.current_renderpass == RP_WORLD) && !drawing_view_target)
	{
		QVk_MotionSetView(r_viewproj_matrix, &viewport);
	}
	// view-projection matrix will always be stored as the first push constant item, so set no offset
	vkCmdPushConstants(vk_activeCmdbuffer, vk_drawTexQuadPipeline[vk_state.current_renderpass].layout,
		VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(r_viewproj_matrix), r_viewproj_matrix);
}

static void
R_Flash(void)
{
	R_PolyBlend();
}

static const char *
R_GetSpeedString(void)
{
	static char stbuf[256] = {0};
	int ms, num3D, num2D;
	size_t r_time2;

	// by saving those values into a variable and setting them to 0 afterwards,
	// r_speeds can include its own drawcalls (from previous frame)
	num3D = vk_num3Ddraws;
	num2D = vk_num2Ddraws;
	vk_num3Ddraws = 0;
	vk_num2Ddraws = 0;

	r_time2 = SDL_GetTicks();

	ms = r_time2 - r_time1;

	snprintf(stbuf, sizeof(stbuf),
		"%5i ms %4i nodes %4i wpoly %4i epoly %4i tex %2i 3D draw %3i 2D draw",
		ms, r_currentkey, c_brush_polys, c_alias_polys, c_visible_textures,
		num3D, num2D);

	return stbuf;
}

/*
================
RE_RenderView

r_newrefdef must be set before the first call
================
*/
static void
RE_RenderView(const refdef_t *fd)
{
	if (r_norefresh->value)
	{
		return;
	}

	/* optech2: a self-contained copy: nothing in it points into the client
	   (step 1 of the multi-threaded renderer) */
	const double stats_start = R_FrameStatsNow();
	double stats_copied, stats_built;

	r_newrefdef = *R_CopyScene(fd);
	stats_copied = R_FrameStatsNow();

	if (!r_worldmodel && !(r_newrefdef.rdflags & RDF_NOWORLDMODEL))
	{
		Com_Error(ERR_DROP, "%s: NULL worldmodel", __func__);
		return;
	}

	if (r_speeds->value)
	{
		c_brush_polys = 0;
		c_alias_polys = 0;
		r_time1 = SDL_GetTicks();
	}

	VkRect2D scissor = {
		.offset = {r_newrefdef.x, r_newrefdef.y},
		.extent = {r_newrefdef.width, r_newrefdef.height}};

	// When rendering the world, scale down scissor proportionally to vk_pixel_size.
	if ((vk_state.current_renderpass == RP_WORLD) && !drawing_view_target)
	{
		const float divisor = R_PixelSize();
		scissor.offset.x = (int32_t)floorf(scissor.offset.x / divisor);
		scissor.offset.y = (int32_t)floorf(scissor.offset.y / divisor);
		scissor.extent.width = (uint32_t)ceilf(scissor.extent.width / divisor);
		scissor.extent.height = (uint32_t)ceilf(scissor.extent.height / divisor);
	}

	vkCmdSetScissor(vk_activeCmdbuffer, 0, 1, &scissor);

	RI_PushDlights();
	/* key for leafs/nodes */
	r_currentkey = 0;

	/* added for compatibility sake with OpenGL implementation - don't use it! */
	if (vk_finish->value)
	{
		QVk_DeviceWaitIdle();
	}

	R_SetupFrame();

	R_SetupVulkan();

	R_FrontendUseView(r_worldmodel, &r_newrefdef); /* optech2: what the frame draws (the frontend's) */
	if (!(r_newrefdef.rdflags & RDF_NOWORLDMODEL) && !drawing_view_target)
	{
		QVk_MotionSetEntities(r_view.solid, r_view.num_solid); /* optech2: and its motion vectors */
	}
	stats_built = R_FrameStatsNow();

	R_DrawWorld();

	R_DrawEntitiesOnList();

	R_RenderDlights();

	R_DrawParticles();

	R_DrawAlphaSurfaces();

	R_Flash();

	R_FrameStatsView(stats_start, stats_copied, stats_built, R_FrameStatsNow());
}

qboolean
RE_EndWorldRenderpass(void)
{
	float dummy[PUSH_CONSTANT_VERTEX_SIZE] = {0};

	// still some issues?
	if (!vk_frameStarted)
	{
		// we can't start 2d rendering
		return false;
	}

	// 3d world has alredy rendered and 2d already initialized
	if (world_rendered)
	{
		return true;
	}

	world_rendered = true;

	float underwaterTime;
	if (vk_underwater->value)
	{
		underwaterTime = (r_newrefdef.rdflags & RDF_UNDERWATER) ? r_newrefdef.time : 0.f;
	}
	else
	{
		underwaterTime = 0.f;
	};

	// let the next frame know whether the warp pass will have work to do
	world_warp_wanted = (underwaterTime > 0.f);

	/* optech2: draw what's queued for the world pass (the damage and item flash) before it ends;
	   it was drawn later, in the UI pass, with a world pass pipeline (validation error) */
	QVk_Draw2DCallsRender();

	// finish rendering world view to offsceen buffer
	vkCmdEndRenderPass(vk_activeCmdbuffer);

	/* optech2: motion vectors from the world just drawn, then TAA on it
	   (before the warp pass, FSR 1 and SMAA, which take TAA's result) */
	if (QVk_MotionActive()) /* optech2: with MSAA, a depth they can read */
		QVk_DepthResolveRun();
	world_motion_view = QVk_MotionRun();
	world_fsr3 = QVk_Fsr3Run(cel_znear, cel_zfar, r_newrefdef.fov_y); /* optech2: FSR 3 upscales instead */

	if (!world_fsr3)
	{
		QVk_TaaRun();
	}

	r_jitterOn = false;

	if (vk_skipWorldWarp)
	{
		// nothing to warp and nothing to upscale, the pass would copy
		// vk_colorbuffer to vk_colorbufferWarp pixel for pixel; the
		// postprocess step reads vk_colorbuffer directly instead

		/* optech2: SMAA on the world image (not when it went straight to the screen) */
		world_smaa_view = (QVk_SmaaActive() && !vk_worldDirectRender) ? QVk_SmaaRun(&vk_colorbuffer) : NULL;

		// start drawing UI
		QVk_BeginRenderpass(RP_UI);

		return true;
	}

	// apply postprocessing effects to offscreen buffer:
	//	* underwater view warp if the player is submerged in liquid
	//	* restore world view to the full screen size when vk_pixel_size is >1.0
	QVk_BeginRenderpass(RP_WORLD_WARP);
	float pushConsts[] =
		{
			underwaterTime,
			viewsize->value / 100.0f,
			vid.width,
			vid.height,
			vk_viewport.x,
			vk_viewport.y,
			world_fsr3 ? 1.0f : R_PixelSize(), /* optech2: FSR 3 made it full size already */
			r_newrefdef.x,
			r_newrefdef.y,
			r_newrefdef.width,
			r_newrefdef.height,
			/* optech2: AMD FSR 1 for a world drawn smaller */
			(r_upscaler->value && (R_PixelSize() > 1.0f) && !world_fsr3) ? 1.0f : 0.0f,
			/* optech2: cel shading outline width (0: off), the projection's near and far;
			   not on FSR 3's upscaled world (the depth is still the smaller one) */
			(world_fsr3 && (R_PixelSize() > 1.0f)) ? 0.0f : R_CelOutline(),
			cel_znear,
			cel_zfar,
	};
	vkCmdPushConstants(vk_activeCmdbuffer, vk_worldWarpPipeline.layout,
		VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(dummy), dummy);
	vkCmdPushConstants(vk_activeCmdbuffer, vk_worldWarpPipeline.layout,
		VK_SHADER_STAGE_FRAGMENT_BIT, PUSH_CONSTANT_VERTEX_SIZE * sizeof(float), sizeof(pushConsts), pushConsts);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_worldWarpPipeline.layout, 0, 1, &vk_colorbuffer.descriptorSet, 0, NULL);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_worldWarpPipeline.layout, 1, 1, &vk_depthDescriptorSet, 0, NULL); /* optech2 */
	/* optech2: cel shading's line style */
	{
		float style[12];
		uint32_t uboOffset;
		VkDescriptorSet uboDescriptorSet;
		uint8_t *uboData = QVk_GetUniformBuffer(sizeof(style), &uboOffset, &uboDescriptorSet);

		R_CelStyle(&r_newrefdef, style);
		memcpy(uboData, style, sizeof(style));
		vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_worldWarpPipeline.layout, 2, 1,
			&uboDescriptorSet, 1, &uboOffset);
	}
	QVk_BindPipeline(&vk_worldWarpPipeline);
	// Restore full viewport for future steps.
	vkCmdSetViewport(vk_activeCmdbuffer, 0u, 1u, &vk_viewport);
	vkCmdSetScissor(vk_activeCmdbuffer, 0u, 1u, &vk_scissor);
	vkCmdDraw(vk_activeCmdbuffer, 3, 1, 0, 0);
	vk_num2Ddraws++;
	vkCmdEndRenderPass(vk_activeCmdbuffer);

	/* optech2: SMAA after the warp, FSR and the cel outlines */
	world_smaa_view = QVk_SmaaActive() ? QVk_SmaaRun(&vk_colorbufferWarp) : NULL;

	// start drawing UI
	QVk_BeginRenderpass(RP_UI);

	return true;
}

static void
R_SetVulkan2D(const VkViewport *viewport, const VkRect2D *scissor)
{
	// player configuration screen renders a model using the UI renderpass, so skip finishing RP_WORLD twice
	if (!(r_newrefdef.rdflags & RDF_NOWORLDMODEL))
		if (!RE_EndWorldRenderpass())
			// buffers is not initialized
			return;

	vkCmdSetViewport(vk_activeCmdbuffer, 0, 1, viewport);
	vkCmdSetScissor(vk_activeCmdbuffer, 0, 1, scissor);

	// first, blit offscreen color buffer with warped/postprocessed world view
	// skip this step if we're in player config screen since it uses RP_UI and draws directly to swapchain
	// and when the world was drawn into the swapchain image already
	if (!(r_newrefdef.rdflags & RDF_NOWORLDMODEL) && !vk_worldDirectRender)
	{
		// the shader also reads the screen size and offset, and the warp
		// pass that used to leave them behind in the push constants does
		// not always run
		float pushConsts[] = {
			vk_postprocess->value,
			(2.1 - vid_gamma->value),
			vid.width,
			vid.height,
			vk_viewport.x,
			vk_viewport.y,
			R_SharpenStops(), /* optech2: AMD contrast adaptive sharpening, negative: off */
		};
		/* optech2: the motion image (r_motionvectors 2) is world size, bigger than
		   the screen at r_renderscale > 1; the others were brought to screen size */
		if (world_motion_view)
		{
			const float scaleX = (float)vk_worldExtent.width / vk_swapchain.extent.width;
			const float scaleY = (float)vk_worldExtent.height / vk_swapchain.extent.height;

			pushConsts[2] *= scaleX;
			pushConsts[3] *= scaleY;
			pushConsts[4] *= scaleX;
			pushConsts[5] *= scaleY;
		}

		vkCmdPushConstants(vk_activeCmdbuffer, vk_postprocessPipeline.layout,
			VK_SHADER_STAGE_FRAGMENT_BIT, PUSH_CONSTANT_VERTEX_SIZE * sizeof(float), sizeof(pushConsts), pushConsts);
		const VkDescriptorSet *worldView = world_motion_view ? world_motion_view : /* optech2 */
											   world_smaa_view ? world_smaa_view
										   : vk_skipWorldWarp  ? &vk_colorbuffer.descriptorSet
															   : &vk_colorbufferWarp.descriptorSet;

		vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_postprocessPipeline.layout, 0, 1, worldView, 0, NULL);
		QVk_BindPipeline(&vk_postprocessPipeline);
		vkCmdDraw(vk_activeCmdbuffer, 3, 1, 0, 0);
		vk_num2Ddraws++;

		/* optech2: FSR 3 frame generation gets the finished view without the
		   HUD: the UI pass stops here for a copy, then goes on over it */
		if (QVk_Fsr3HudlessWanted())
		{
			vkCmdEndRenderPass(vk_activeCmdbuffer);
			QVk_Fsr3HudlessCopy(vk_swapchain.images[vk_imageIndex]);
			QVk_ResumeUiRenderpass();
		}
	}
}

static void
R_SetLightLevel(const entity_t *currententity)
{
	vec3_t shadelight = {0};

	if (r_newrefdef.rdflags & RDF_NOWORLDMODEL)
	{
		return;
	}

	/* save off light value for server to look at */
	R_LightPoint(r_worldmodel, currententity,
		r_newrefdef.vieworg, shadelight, lightspot);

	/* pick the greatest component, which should be the
	 * same as the mono value returned by software */
	if (shadelight[0] > shadelight[1])
	{
		if (shadelight[0] > shadelight[2])
		{
			R_StoreLightLevel(150 * shadelight[0]);
		}
		else
		{
			R_StoreLightLevel(150 * shadelight[2]);
		}
	}
	else
	{
		if (shadelight[1] > shadelight[2])
		{
			R_StoreLightLevel(150 * shadelight[1]);
		}
		else
		{
			R_StoreLightLevel(150 * shadelight[2]);
		}
	}
}

/* optech2: the frontend, on the main thread (refexport FrontendFrame) */
static int
RE_FrontendFrame(const refdef_t *fd)
{
	return R_FrontendFrame(r_worldmodel, fd);
}

/* optech2: a view drawn into offscreen target fd->view_target instead of the
   screen. It has to come before the frame's main view: the world pass (still
   empty then) is ended, the view drawn with the world's pass on the target's
   images, and the world pass begun again. */
static void
R_RenderViewTarget(const refdef_t *fd)
{
	refdef_t view = *fd;

	if ((vk_state.current_renderpass != RP_WORLD) || world_rendered || (fd->rdflags & RDF_NOWORLDMODEL))
	{
		return;
	}

	view.x = view.y = 0; /* the target's own pixels, from its corner */
	view.blend[3] = 0.0f; /* the screen blend (damage, underwater) is the main view's */

	QVk_Draw2DCallsRender();
	vkCmdEndRenderPass(vk_activeCmdbuffer);

	if (QVk_ViewTargetBegin(fd->view_target, fd->width, fd->height))
	{
		vkCmdSetDepthBias(vk_activeCmdbuffer, 0.0f, 0.0f, 0.0f);
		drawing_view_target = true;
		RE_RenderView(&view);
		QVk_Draw2DCallsRender();
		drawing_view_target = false;
		vkCmdEndRenderPass(vk_activeCmdbuffer);
	}

	QVk_BeginRenderpass(RP_WORLD);
	vkCmdSetDepthBias(vk_activeCmdbuffer, 0.0f, 0.0f, 0.0f);
}

static void
RE_RenderFrame(const refdef_t *fd)
{
	if (!vk_frameStarted)
	{
		return;
	}

	if (fd->view_target > 0) /* optech2: an offscreen view */
	{
		R_RenderViewTarget(fd);
		return;
	}

	RE_RenderView(fd);
	R_SetLightLevel(NULL);
	R_SetVulkan2D(&vk_viewport, &vk_scissor);
}

static void
R_Register(void)
{
	/* Init default value */
	R_InitTemporaryLMBuffer();
	R_InitCvar();

	vk_overbrightbits = ri.Cvar_Get("vk_overbrightbits", "1.0", CVAR_ARCHIVE);
	vk_picmip = ri.Cvar_Get("vk_picmip", "0", 0);
	vk_finish = ri.Cvar_Get("vk_finish", "0", CVAR_ARCHIVE);
	vk_pixel_size = ri.Cvar_Get("vk_pixel_size", "1", CVAR_ARCHIVE);
	vk_particle_size = ri.Cvar_Get("vk_particle_size", "40", CVAR_ARCHIVE);
	vk_particle_att_a = ri.Cvar_Get("vk_particle_att_a", "0.01", CVAR_ARCHIVE);
	vk_particle_att_b = ri.Cvar_Get("vk_particle_att_b", "0.0", CVAR_ARCHIVE);
	vk_particle_att_c = ri.Cvar_Get("vk_particle_att_c", "0.01", CVAR_ARCHIVE);
	vk_particle_min_size = ri.Cvar_Get("vk_particle_min_size", "2", CVAR_ARCHIVE);
	vk_particle_max_size = ri.Cvar_Get("vk_particle_max_size", "40", CVAR_ARCHIVE);
	vk_custom_particles = ri.Cvar_Get("vk_custom_particles", "1", CVAR_ARCHIVE);
	vk_postprocess = ri.Cvar_Get("vk_postprocess", "1", CVAR_ARCHIVE);
	vk_directrender = ri.Cvar_Get("vk_directrender", "1", CVAR_ARCHIVE);
	r_hdr = ri.Cvar_Get("r_hdr", "1", CVAR_ARCHIVE); /* optech2 */
	r_framegen = ri.Cvar_Get("r_framegen", "0", CVAR_ARCHIVE); /* optech2 */
	vk_texturemode = ri.Cvar_Get("vk_texturemode", "VK_MIPMAP_LINEAR", CVAR_ARCHIVE);
	vk_lmaptexturemode = ri.Cvar_Get("vk_lmaptexturemode", "VK_MIPMAP_LINEAR", CVAR_ARCHIVE);
	vk_mip_nearfilter = ri.Cvar_Get("vk_mip_nearfilter", "0", CVAR_ARCHIVE);
	vk_sampleshading = ri.Cvar_Get("vk_sampleshading", "1", CVAR_ARCHIVE);
	vk_device_idx = ri.Cvar_Get("vk_device", "-1", CVAR_ARCHIVE);
#if defined(__APPLE__)
	vk_molten_fastmath = ri.Cvar_Get("vk_molten_fastmath", "0", CVAR_ARCHIVE);
	vk_molten_metalbuffers = ri.Cvar_Get("vk_molten_metalbuffer", "0", CVAR_ARCHIVE);
#endif
	vk_underwater = ri.Cvar_Get("vk_underwater", "1", CVAR_ARCHIVE);

	ri.Cmd_AddCommand("vk_strings", Vk_Strings_f);
	ri.Cmd_AddCommand("vk_mem", Vk_Mem_f);
	ri.Cmd_AddCommand("imagelist", Vk_ImageList_f);
	ri.Cmd_AddCommand("screenshot", Vk_ScreenShot_f);
	ri.Cmd_AddCommand("vk_screenshot_capture", Vk_ScreenShotCapture);
	ri.Cmd_AddCommand("modellist", Mod_Modellist_f);
}

/*
 * Changes the video mode
 */
static int
Vkimp_SetMode(int *pwidth, int *pheight, int mode, int fullscreen)
{
	Com_Printf("Setting mode %d:", mode);

	/* mode -1 is not in the vid mode table - so we keep the values in pwidth
	   and pheight and don't even try to look up the mode info */
	if ((mode >= 0) && !ri.Vid_GetModeInfo(pwidth, pheight, mode))
	{
		Com_Printf(" invalid mode\n");
		return rserr_invalid_mode;
	}

	/* We trying to get resolution from desktop */
	if (mode == -2)
	{
		if (!ri.GLimp_GetDesktopMode(pwidth, pheight))
		{
			Com_Printf(" can't detect mode\n");
			return rserr_invalid_mode;
		}
	}

	Com_Printf(" %dx%d (vid_fullscreen %i)\n", *pwidth, *pheight, fullscreen);

	if (!ri.GLimp_InitGraphics(fullscreen, pwidth, pheight))
	{
		return rserr_invalid_mode;
	}

	return rserr_ok;
}

static qboolean
R_SetMode(void)
{
	rserr_t err;
	int fullscreen;

	r_mode->modified = false;
	r_vsync->modified = false;

	fullscreen = (int)vid_fullscreen->value;
	vid_gamma->modified = false;

	r_msaa_samples->modified = false;
	r_hdr->modified = false; /* optech2 */
	r_framegen->modified = false; /* optech2 */
	r_clear->modified = false;
	r_validation->modified = false;
	vk_mip_nearfilter->modified = false;
	vk_sampleshading->modified = false;
	vk_device_idx->modified = false;
	vk_picmip->modified = false;
	vk_overbrightbits->modified = false;
	// refresh texture samplers
	vk_texturemode->modified = true;
	vk_lmaptexturemode->modified = true;

	/* a bit hackish approach to enable custom resolutions:
	   Glimp_SetMode needs these values set for mode -1 */
	vid.width = r_customwidth->value;
	vid.height = r_customheight->value;

	if ((err = Vkimp_SetMode((int *)&vid.width, (int *)&vid.height, r_mode->value, fullscreen)) == rserr_ok)
	{
		vk_state.prev_mode = r_mode->value;
	}
	else
	{
		if (err == rserr_invalid_mode)
		{
			ri.Cvar_SetValue("r_mode", vk_state.prev_mode);
			r_mode->modified = false;
			Com_Printf("%s() - invalid mode\n", __func__);
		}

		// try setting it back to something safe
		if (Vkimp_SetMode((int *)&vid.width, (int *)&vid.height, vk_state.prev_mode, false) != rserr_ok)
		{
			Com_Printf("%s() - could not revert to safe mode\n", __func__);
			return false;
		}
	}
	return true;
}

/*
===============
RE_Init
===============
*/
static qboolean
RE_Init(void)
{
	Com_Printf("Refresh: " REF_VERSION "\n");
	Com_Printf("Platform: " YQ2OSTYPE "\n");
	Com_Printf("Architecture: " YQ2ARCH "\n");
	Com_Printf("Build date: " BUILD_DATE "\n\n");

	R_Register();

	// set our "safe" modes
	vk_state.prev_mode = 4;
	// set video mode/screen resolution
	if (!R_SetMode())
	{
		Com_Printf("%s() - could not R_SetMode()\n", __func__);
		return false;
	}

	ri.Vid_MenuInit();

	// print device information during startup
	Vk_Strings_f();

	Com_Printf("Successfully initialized Vulkan!\n");

	return true;
}

/*
** RE_ShutdownContext
**
** This routine does all OS specific shutdown procedures for the Vulkan
** subsystem.
**
*/
static void
RE_ShutdownContext(void)
{
	// Shutdown Vulkan subsystem
	QVk_WaitAndShutdownAll();
}

static void
RE_Shutdown(void)
{
	ri.Cmd_RemoveCommand("modellist");
	ri.Cmd_RemoveCommand("screenshot");
	ri.Cmd_RemoveCommand("vk_screenshot_capture");
	ri.Cmd_RemoveCommand("imagelist");
	ri.Cmd_RemoveCommand("vk_strings");
	ri.Cmd_RemoveCommand("vk_mem");

	QVk_WaitAndShutdownAll();

	LM_FreeLightmapBuffers();
	R_FreeTemporaryLMBuffer();
	R_FrontendShutdown(); /* optech2: its view lists (GL3 frees them too) */
	R_ParallelTasksShutdown(); /* optech2: the worker pool, before the library goes */
}

static void
RE_BeginFrame(float camera_separation)
{
	// world has not rendered yet
	world_rendered = false;

	/* VK hasn't been initialized yet. I'm pretty sure that
	   we can't get here without having called QVk_Init(),
	   but better save than sorry. */
	if (!vk_initialized)
	{
		vk_frameStarted = false;
		return;
	}

	/* optech2: r_renderscale went across 1 or changed above it: the world
	   images are made again at their new size */
	{
		const VkExtent2D wanted = QVk_WantedWorldExtent();

		if ((wanted.width != vk_worldExtent.width) || (wanted.height != vk_worldExtent.height))
		{
			vk_recreateSwapchainNeeded = true;
		}
	}

	if (vk_recreateSwapchainNeeded)
	{
		if (QVk_RecreateSwapchain() != true)
		{
			vk_frameStarted = false;
			return;
		}
	}

	/*
	 * if Com_Error() had been issued mid-frame, we might end up here without
	 * properly submitting the image, so call QVk_EndFrame to be safe
	 */
	QVk_EndFrame(true);

	/*
	** change modes if necessary
	*/
	if (vk_texturemode->modified || vk_lmaptexturemode->modified ||
		r_nolerp_list->modified || r_2D_unfiltered->modified ||
		r_lerp_list->modified || r_videos_unfiltered->modified ||
		r_anisotropic->modified)
	{
		if (vk_texturemode->modified || r_anisotropic->modified ||
			r_nolerp_list->modified || r_2D_unfiltered->modified)
		{
			Vk_TextureMode(vk_texturemode->string);
			vk_texturemode->modified = false;
		}

		if (vk_lmaptexturemode->modified || r_anisotropic->modified)
		{
			Vk_LmapTextureMode(vk_lmaptexturemode->string);
			vk_lmaptexturemode->modified = false;
		}

		r_anisotropic->modified = false;
		r_nolerp_list->modified = false;
		r_lerp_list->modified = false;
		r_2D_unfiltered->modified = false;
		r_videos_unfiltered->modified = false;
	}

	world_smaa_view = NULL; /* optech2: set again when SMAA runs this frame */
	world_motion_view = NULL;
	world_fsr3 = false;

	if (QVk_BeginFrame(&vk_viewport, &vk_scissor) == VK_SUCCESS)
	{
		// with nothing to warp and nothing to upscale the warp pass is a
		// plain full screen copy, so leave it out of the frame entirely
		vk_skipWorldWarp = !world_warp_wanted &&
						   R_PixelSize() == 1.0f && /* optech2: a bigger world is averaged down there too */
						   (R_CelOutline() <= 0.0f) && /* optech2: outlines are drawn in the warp pass */
						   vk_viewport.x == 0.f && vk_viewport.y == 0.f;

		// and with no offscreen work left at all the world can go straight
		// into the swapchain image, dropping the last full screen copy.
		// A reduced viewsize draws the world into part of the screen and
		// leaves the rest holding whatever the offscreen buffer still had,
		// which the swapchain images cannot reproduce, so it keeps the old
		// path as well.
		vk_worldDirectRender = vk_skipWorldWarp &&
							   vk_directrender->value &&
							   (R_SharpenStops() < 0.0f) && /* optech2: sharpening runs in the postprocess pass */
							   !QVk_SmaaActive() && /* optech2: so does SMAA, before it */
							   !QVk_MotionShowing() && /* optech2: shown in the world's place */
							   !QVk_TaaActive() && /* optech2: TAA works on the world image */
							   !QVk_Fsr3Active() && /* and FSR 3 */
							   viewsize->value >= 100.0f &&
							   !QVk_WorldIsMultisampled() &&
							   !QVk_WorldIsHdr(); /* optech2: the swapchain image isn't float */

		QVk_BeginRenderpass(RP_WORLD);
		vkCmdSetDepthBias(vk_activeCmdbuffer, 0.0f, 0.0f, 0.0f);
	}
}

/*
=====================
RE_EndFrame
=====================
*/
static void
RE_EndFrame(void)
{
	if (r_speeds->value)
	{
		const char *msg;
		float factor;

		/* like SCR_GetConsoleScale() */
		factor = Q_min((float)vid.width / 640, (float)vid.height / 240);
		if (factor < 1)
		{
			factor = 1;
		}

		msg = R_GetSpeedString();
		RE_Draw_StringScaled(0, 8 * factor, factor, true, msg);
		Com_DPrintf("%s\n", msg);
		QVk_Draw2DCallsRender();
	}

	QVk_EndFrame(false); /* optech2: takes a pending screenshot before its present */

	// world has not rendered yet
	world_rendered = false;
}

unsigned r_rawpalette[256];

static void
RE_SetPalette(const byte *palette)
{
	int i;

	byte *rp = (byte *)r_rawpalette;

	if (palette)
	{
		for (i = 0; i < 256; i++)
		{
			rp[i * 4 + 0] = palette[i * 3 + 0];
			rp[i * 4 + 1] = palette[i * 3 + 1];
			rp[i * 4 + 2] = palette[i * 3 + 2];
			rp[i * 4 + 3] = 0xff;
		}
	}
	else
	{
		for (i = 0; i < 256; i++)
		{
			rp[i * 4 + 0] = d_8to24table[i] & 0xff;
			rp[i * 4 + 1] = (d_8to24table[i] >> 8) & 0xff;
			rp[i * 4 + 2] = (d_8to24table[i] >> 16) & 0xff;
			rp[i * 4 + 3] = 0xff;
		}
	}
}

void
R_DrawBeam(entity_t *currententity)
{
#define NUM_BEAM_SEGS 6

	int i;
	float r, g, b;

	vec3_t perpvec;
	vec3_t direction, normalized_direction;
	vec3_t start_points[NUM_BEAM_SEGS], end_points[NUM_BEAM_SEGS];
	vec3_t oldorigin, origin;

	VectorCopy(currententity->oldorigin, oldorigin);
	VectorCopy(currententity->origin, origin);

	normalized_direction[0] = direction[0] = oldorigin[0] - origin[0];
	normalized_direction[1] = direction[1] = oldorigin[1] - origin[1];
	normalized_direction[2] = direction[2] = oldorigin[2] - origin[2];

	if (VectorNormalize(normalized_direction) == 0)
	{
		return;
	}

	PerpendicularVector(perpvec, normalized_direction);
	VectorScale(perpvec, currententity->frame / 2, perpvec);

	for (i = 0; i < 6; i++)
	{
		RotatePointAroundVector(start_points[i], normalized_direction, perpvec, (360.0 / NUM_BEAM_SEGS) * i);
		VectorAdd(start_points[i], origin, start_points[i]);
		VectorAdd(start_points[i], direction, end_points[i]);
	}

	r = (d_8to24table[currententity->skinnum & 0xFF]) & 0xFF;
	g = (d_8to24table[currententity->skinnum & 0xFF] >> 8) & 0xFF;
	b = (d_8to24table[currententity->skinnum & 0xFF] >> 16) & 0xFF;

	r *= 1 / 255.0F;
	g *= 1 / 255.0F;
	b *= 1 / 255.0F;

	float color[4] = {r, g, b, currententity->alpha};

	QVk_BindPipeline(&vk_drawBeamPipeline);
	VkBuffer vbo;
	VkDeviceSize vboOffset;
	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	float (*beamvertex)[3] = (float (*)[3])QVk_GetVertexBuffer(
		sizeof(float[3]) * NUM_BEAM_SEGS * 4, &vbo, &vboOffset);
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(color), &uboOffset, &uboDescriptorSet);

	for (i = 0; i < NUM_BEAM_SEGS; i++)
	{
		int idx = i * 4;
		beamvertex[idx][0] = start_points[i][0];
		beamvertex[idx][1] = start_points[i][1];
		beamvertex[idx][2] = start_points[i][2];

		beamvertex[idx + 1][0] = end_points[i][0];
		beamvertex[idx + 1][1] = end_points[i][1];
		beamvertex[idx + 1][2] = end_points[i][2];

		beamvertex[idx + 2][0] = start_points[(i + 1) % NUM_BEAM_SEGS][0];
		beamvertex[idx + 2][1] = start_points[(i + 1) % NUM_BEAM_SEGS][1];
		beamvertex[idx + 2][2] = start_points[(i + 1) % NUM_BEAM_SEGS][2];

		beamvertex[idx + 3][0] = end_points[(i + 1) % NUM_BEAM_SEGS][0];
		beamvertex[idx + 3][1] = end_points[(i + 1) % NUM_BEAM_SEGS][1];
		beamvertex[idx + 3][2] = end_points[(i + 1) % NUM_BEAM_SEGS][2];
	}

	memcpy(uboData, color, sizeof(color));

	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_drawBeamPipeline.layout, 0, 1, &uboDescriptorSet, 1, &uboOffset);
	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdDraw(vk_activeCmdbuffer, NUM_BEAM_SEGS * 4, 1, 0, 0);
	vk_num3Ddraws++;
}

//===================================================================

static int
RE_InitContext(void *win)
{
	char title[40] = {0};

	SDL_Window *window = (SDL_Window *)win;

	if (window == NULL)
	{
		Com_Printf("%s() must not be called with NULL argument!", __func__);
		return false;
	}

	/* Window title - set here so we can display renderer name in it */
	snprintf(title, sizeof(title), "OpenTech2 - Vulkan Render");
	SDL_SetWindowTitle(window, title);
	// window is ready, initialize Vulkan now
	QVk_SetWindow(window);

#if SDL_VERSION_ATLEAST(2, 26, 0)
	// Figure out if we are high dpi aware.
	int flags = SDL_GetWindowFlags(window);
#ifdef USE_SDL3
	RE_IsHighDPIaware = (flags & SDL_WINDOW_HIGH_PIXEL_DENSITY) ? true : false;
#else
	RE_IsHighDPIaware = (flags & SDL_WINDOW_ALLOW_HIGHDPI) ? true : false;
#endif
	if (RE_IsHighDPIaware)
	{
		Com_Printf("%s() - HighDPI is enabled\n", __func__);
	}
#endif

	if (!QVk_Init())
	{
		Com_Printf("%s() - could not initialize Vulkan!\n", __func__);
		return false;
	}

	QVk_PostInit();

	return true;
}

qboolean
Vkimp_CreateSurface(SDL_Window *window)
{
#ifdef USE_SDL3
	if (!SDL_Vulkan_CreateSurface(window, vk_instance, NULL, &vk_surface))
#else
	if (!SDL_Vulkan_CreateSurface(window, vk_instance, &vk_surface))
#endif
	{
		Com_Printf("%s() SDL_Vulkan_CreateSurface failed: %s",
			__func__, SDL_GetError());
		return false;
	}

	/* This is totaly obscure: For some strange reasons the renderer
	   maintains two(!) repesentations of the resolution. One comes
	   from the client and is saved in r_newrefdef. The other one
	   is determined here and saved in vid. Several calculations take
	   both representations into account.

	   The values will always be the same. The GLimp_InitGraphics()
	   call above communicates the requested resolution to the client
	   where it ends up in the vid subsystem and the vid system writes
	   it into r_newrefdef.

	   We can't avoid the client roundtrip, because we can get the
	   real size of the drawable (which can differ from the resolution
	   due to high dpi awareness) only after the render context was
	   created by GLimp_InitGraphics() and need to communicate it
	   somehow to the client. So we just overwrite the values saved
	   in vid with a call to RI_GetDrawableSize(), just like the
	   client does. This makes sure that both values are the same
	   and everything is okay.

	   We also need to take the special case fullscreen window into
	   account. With the fullscreen windows we cannot use the
	   drawable size, it would scale all cases to the size of the
	   window. Instead use the drawable size when the user wants
	   native resolution (the fullscreen window fills the screen)
	   and use the requested resolution in all other cases. */
	if (RE_IsHighDPIaware)
	{
		if (vid_fullscreen->value != 2)
		{
			QVk_GetDrawableSize(&vid.width, &vid.height);
		}
		else
		{
			if (r_mode->value == -2)
			{
				/* User requested native resolution. */
				QVk_GetDrawableSize(&vid.width, &vid.height);
			}
		}
	}

	return true;
}

/* optech2: the client reads input for the next frame now */
static void
RE_LatencyMarker(void)
{
	QVk_AntiLag(false);
}

/* optech2: Vulkan has no context to move between threads; the render thread
   is the only one calling it between syncs */
static void
RE_SetThreadCurrent(qboolean bind)
{
	(void)bind;
}

static qboolean
RE_IsVsyncActive(void)
{
	/* optech2: whether the present mode actually picked waits for the display
	   (r_vsync 0 or 3 can land on FIFO where the driver lacks their modes) */
	return vk_present_waits;
}

static int
RE_PrepareForWindow(void)
{
#ifdef USE_SDL3
	/* optech2: SDL3 returns true on success (SDL2 returned 0), so this
	   printed "failed" on every start */
	if (!SDL_Vulkan_LoadLibrary(NULL))
#else
	if (SDL_Vulkan_LoadLibrary(NULL))
#endif
	{
		Com_Printf("%s() Loader import failed: %s\n", __func__, SDL_GetError());
	}

#ifdef USE_SDL3
	volkInitializeCustom((void *)SDL_Vulkan_GetVkGetInstanceProcAddr());
#else
	volkInitializeCustom(SDL_Vulkan_GetVkGetInstanceProcAddr());
#endif

#if defined(__APPLE__)
	void *molten = dlopen("libMoltenVK.dylib", RTLD_LOCAL | RTLD_NOW);
	if (!molten)
	{
		return -1;
	}

	qvkGetPhysicalDeviceMetalFeaturesMVK =
		(PFN_vkGetPhysicalDeviceMetalFeaturesMVK)dlsym(molten, "vkGetPhysicalDeviceMetalFeaturesMVK");
	qvkGetMoltenVKConfigurationMVK =
		(PFN_vkGetMoltenVKConfigurationMVK)dlsym(molten, "vkGetMoltenVKConfigurationMVK");
	qvkSetMoltenVKConfigurationMVK =
		(PFN_vkSetMoltenVKConfigurationMVK)dlsym(molten, "vkSetMoltenVKConfigurationMVK");
#endif

	return SDL_WINDOW_VULKAN;
}

static int
RE_GetSDLVersion(void)
{
#ifdef USE_SDL3
	int version = SDL_GetVersion();
	return SDL_VERSIONNUM_MAJOR(version);
#else
	SDL_version ver;
	SDL_VERSION(&ver);
	return ver.major;
#endif
}

/*
===============
GetRefAPI
===============
*/
Q2_DLL_EXPORTED refexport_t
GetRefAPI(refimport_t imp)
{
	refexport_t refexport = {0};

	ri = imp;

	refexport.api_version = API_VERSION;
	refexport.framework_version = RE_GetSDLVersion();

	refexport.BeginRegistration = RE_BeginRegistration;
	refexport.RegisterModel = RE_RegisterModel;
	refexport.RegisterSkin = RE_RegisterSkin;
	refexport.DrawFindPic = RE_Draw_FindPic;
	refexport.SetSky = RE_SetSky;
	refexport.EndRegistration = RE_EndRegistration;

	refexport.RenderFrame = RE_RenderFrame;

	refexport.DrawGetPicSize = RE_Draw_GetPicSize;
	refexport.DrawPicScaled = RE_Draw_PicScaled;
	refexport.DrawStretchPic = RE_Draw_StretchPic;
	refexport.DrawCharScaled = RE_Draw_CharScaled;
	refexport.DrawStringScaled = RE_Draw_StringScaled;
	refexport.DrawTileClear = RE_Draw_TileClear;
	refexport.DrawFill = RE_Draw_Fill;
	refexport.DrawFadeScreen = RE_Draw_FadeScreen;
	refexport.DrawFillColor = RE_Draw_FillColor;
	refexport.DrawCharAdvance = R_FontAdvanceFace; /* optech2: files/font.c */
	refexport.DrawStringWidth = R_FontStringWidthFace;
	refexport.DrawSetFont = R_FontSetFace;
	refexport.DrawStringScaledCol = RE_Draw_StringScaledCol;

	refexport.DrawStretchRaw = RE_Draw_StretchRaw;
	refexport.UITexture = RE_UITexture; /* optech2: the editor's tool UI */
	refexport.DrawUITriangles = RE_DrawUITriangles;

	refexport.DrawPicScaledCol = RE_Draw_PicScaledCol;

	refexport.Init = RE_Init;
	refexport.IsVSyncActive = RE_IsVsyncActive;
	refexport.LatencyMarker = RE_LatencyMarker; /* optech2: Anti-Lag 2 */
	refexport.SetThreadCurrent = RE_SetThreadCurrent; /* optech2: the render thread */
	refexport.FrontendFrame = RE_FrontendFrame; /* optech2: the frontend, on the main thread */
	refexport.LowLatencyActive = QVk_AntiLagActive;
	refexport.Shutdown = RE_Shutdown;
	refexport.InitContext = RE_InitContext;
	refexport.GetDrawableSize = QVk_GetDrawableSize;
	refexport.ShutdownContext = RE_ShutdownContext;
	refexport.PrepareForWindow = RE_PrepareForWindow;

	refexport.SetPalette = RE_SetPalette;
	refexport.BeginFrame = RE_BeginFrame;
	refexport.EndWorldRenderpass = RE_EndWorldRenderpass;
	refexport.EndFrame = RE_EndFrame;

	// Tell the client that we're unsing the
	// new renderer restart API.
	ri.Vid_RequestRestart(RESTART_NO);

	Swap_Init();

	return refexport;
}
