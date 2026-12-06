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
 * Surface generation and drawing
 *
 * =======================================================================
 */

#include <assert.h>

#include "header/local.h"

int c_visible_textures;
static unsigned R_SurfaceLightmap(msurface_t *surf); /* optech2 */
static vec3_t modelorg; /* relative to viewpoint */
msurface_t *r_alpha_surfaces;

static void
R_DrawPoly(const msurface_t *fa, image_t *texture, const float *color)
{
	VkBuffer vbo;
	VkDeviceSize vboOffset;
	float sscroll, tscroll;
	const mpoly_t *p;

	p = fa->polys;

	R_FlowingScroll(&r_newrefdef, fa->texinfo->flags, &sscroll, &tscroll);

	uint8_t *vertData = QVk_GetVertexBuffer(sizeof(mvtx_t) * p->numverts, &vbo, &vboOffset);
	memcpy(vertData, p->verts, sizeof(mvtx_t) * p->numverts);

	if (sscroll || tscroll)
	{
		mvtx_t *verts = (mvtx_t *)vertData;
		int i;

		for (i = 0; i < p->numverts; i++)
		{
			verts[i].texCoord[0] += sscroll;
			verts[i].texCoord[1] += tscroll;
		}
	}

	QVk_BindPipeline(&vk_drawPolyPipeline);

	VkDeviceSize dstOffset;
	VkBuffer *buffer;
	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(float) * 4, &uboOffset, &uboDescriptorSet);
	memcpy(uboData, color, sizeof(float) * 4);

	VkDescriptorSet descriptorSets[] = {
		texture->vk_texture.descriptorSet,
		uboDescriptorSet};

	float gamma = 2.1F - vid_gamma->value;

	vkCmdPushConstants(vk_activeCmdbuffer, vk_drawTexQuadPipeline[vk_state.current_renderpass].layout,
		VK_SHADER_STAGE_FRAGMENT_BIT, PUSH_CONSTANT_VERTEX_SIZE * sizeof(float), sizeof(gamma), &gamma);

	Mesh_IndexesRealloc((p->numverts - 2) * 3);
	R_GenFanIndexes(vertIdxData, 0, p->numverts - 2);
	buffer = UpdateIndexBuffer(vertIdxData, (p->numverts - 2) * 3 * sizeof(uint16_t), &dstOffset);

	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawPolyPipeline.layout, 0, 2, descriptorSets, 1, &uboOffset);
	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *buffer, dstOffset, VK_INDEX_TYPE_UINT16);
	vkCmdDrawIndexed(vk_activeCmdbuffer, (p->numverts - 2) * 3, 1, 0, 0, 0);
	vk_num3Ddraws++;
}

#define LINE_VTX_COUNT (256 * 6)

static void
R_DrawTriangleOutlines(void)
{
	VkDeviceSize vboOffset;
	VkBuffer vbo;
	const msurface_t *surf;
	size_t i, curr_vtx;

	if (!r_showtris->value)
	{
		return;
	}

	vec3_t color = {1.f, 1.f, 1.f};

	typedef struct
	{
		vec3_t v;
		vec3_t color;
	} triVert_t;

	static triVert_t triVert[LINE_VTX_COUNT];

	QVk_BindPipeline(&vk_showTrisPipeline);
	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(r_viewproj_matrix), &uboOffset, &uboDescriptorSet);
	memcpy(uboData, r_viewproj_matrix, sizeof(r_viewproj_matrix));
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_showTrisPipeline.layout, 0, 1, &uboDescriptorSet, 1, &uboOffset);

	curr_vtx = 0;
	/* optech2: the surfaces this view draws (the frontend's lists), not every
	   surface of the map with a frame mark */
	for (i = 0; i < (size_t)(r_view.num_opaque + r_view.num_alpha + r_view.num_sky); i++)
	{
		const mpoly_t *p;

		surf = R_ViewSurface(i);
		p = surf->polys;
		for (; p; p = p->chain)
		{
			size_t j;

			for (j = 2; j < p->numverts; j++)
			{
				if (curr_vtx > (LINE_VTX_COUNT - 6))
				{
					uint8_t *vertData;

					vertData = QVk_GetVertexBuffer(sizeof(triVert_t) * curr_vtx, &vbo, &vboOffset);
					memcpy(vertData, triVert, sizeof(triVert_t) * curr_vtx);

					vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
					vkCmdDraw(vk_activeCmdbuffer, curr_vtx, 1, 0, 0);
					vk_num3Ddraws++;
					curr_vtx = 0;
				}

				VectorCopy(p->verts[0].pos, triVert[curr_vtx + 0].v);
				memcpy(triVert[curr_vtx + 0].color, color, sizeof(color));
				VectorCopy(p->verts[j - 1].pos, triVert[curr_vtx + 1].v);
				memcpy(triVert[curr_vtx + 1].color, color, sizeof(color));

				VectorCopy(p->verts[j - 1].pos, triVert[curr_vtx + 2].v);
				memcpy(triVert[curr_vtx + 2].color, color, sizeof(color));
				VectorCopy(p->verts[j].pos, triVert[curr_vtx + 3].v);
				memcpy(triVert[curr_vtx + 3].color, color, sizeof(color));

				VectorCopy(p->verts[j].pos, triVert[curr_vtx + 4].v);
				memcpy(triVert[curr_vtx + 4].color, color, sizeof(color));
				VectorCopy(p->verts[0].pos, triVert[curr_vtx + 5].v);
				memcpy(triVert[curr_vtx + 5].color, color, sizeof(color));

				curr_vtx += 6;
			}
		}
	}

	if (curr_vtx > 0)
	{
		uint8_t *vertData;

		vertData = QVk_GetVertexBuffer(sizeof(triVert_t) * curr_vtx, &vbo, &vboOffset);
		memcpy(vertData, triVert, sizeof(triVert_t) * curr_vtx);

		vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
		vkCmdDraw(vk_activeCmdbuffer, curr_vtx, 1, 0, 0);
		vk_num3Ddraws++;
	}
}

static void
R_RenderBrushPoly(msurface_t *fa, const float *modelMatrix, float alpha,
	const entity_t *currententity)
{
	vec4_t color = {1.f, 1.f, 1.f, alpha};
	qboolean is_dynamic = false;
	image_t *image;
	size_t maps;

	c_brush_polys++;

	image = R_TextureAnimation(currententity, fa->texinfo);

	if (fa->flags & SURF_DRAWTURB)
	{
		color[0] = color[1] = color[2] = vk_state.inverse_intensity;
		color[3] = 1.f;
		// warp texture, no lightmaps
		EmitWaterPolys(fa, image, modelMatrix, color, alpha == 1.f);
		return;
	}

	//======
	// PGM
	R_DrawPoly(fa, image, color);
	// PGM
	//======

	/* check for lightmap modification */
	for (maps = 0; maps < MAXLIGHTMAPS && fa->styles[maps] != 255; maps++)
	{
		if (r_newrefdef.lightstyles[fa->styles[maps]].white !=
			fa->cached_light[maps])
		{
			goto dynamic;
		}
	}

	/* dynamic this frame or dynamic previously */
	if (fa->dlightframe == r_framecount)
	{
	dynamic:

		if (r_dynamic->value)
		{
			if (!(fa->texinfo->flags &
					(SURF_SKY | SURF_TRANSPARENT | SURF_WARP)))
			{
				is_dynamic = true;
			}
		}
	}

	if (is_dynamic)
	{
		if (maps < MAXLIGHTMAPS &&
			((fa->styles[maps] >= 32) ||
				(fa->styles[maps] == 0)) &&
			(fa->dlightframe != r_framecount))
		{
			int smax, tmax, size;
			byte *temp;

			smax = (fa->extents[0] >> fa->lmshift) + 1;
			tmax = (fa->extents[1] >> fa->lmshift) + 1;

			size = smax * tmax * LIGHTMAP_BYTES;
			temp = R_GetTemporaryLMBuffer(size);

			R_BuildLightMap(fa, temp, smax * 4,
				&r_newrefdef, r_modulate->value, NULL, NULL);
			R_SetCacheState(fa, &r_newrefdef);

			QVk_UpdateTextureData(&vk_state.lightmap_textures[fa->lightmaptexturenum],
				(byte *)temp, fa->light_s, fa->light_t, smax, tmax);

			fa->lightmapchain = r_lms.lightmap_surfaces[fa->lightmaptexturenum];
			r_lms.lightmap_surfaces[fa->lightmaptexturenum] = fa;
		}
		else
		{
			fa->lightmapchain = r_lms.lightmap_surfaces[0];
			r_lms.lightmap_surfaces[0] = fa;
		}
	}
	else
	{
		fa->lightmapchain = r_lms.lightmap_surfaces[fa->lightmaptexturenum];
		r_lms.lightmap_surfaces[fa->lightmaptexturenum] = fa;
	}
}

/*
 * Draw water surfaces and windows.
 * The BSP tree is waled front to back, so unwinding the chain
 * of alpha_surfaces will draw back to front, giving proper ordering.
 */
void
R_DrawAlphaSurfaces(void)
{
	msurface_t *s;
	float intens;

	// the textures are prescaled up for a better lighting range,
	// so scale it back down
	intens = vk_state.inverse_intensity;
	vec4_t color = {intens, intens, intens, 1.f};

	for (s = r_alpha_surfaces; s; s = s->texturechain)
	{
		c_brush_polys++;

		if (s->texinfo->flags & SURF_TRANS33)
		{
			color[3] = 0.33f;
		}
		else if (s->texinfo->flags & SURF_TRANS66)
		{
			color[3] = 0.66f;
		}

		if (s->flags & SURF_DRAWTURB)
		{
			EmitWaterPolys(s, s->texinfo->image, NULL, color, false);
		}
		else
		{
			R_DrawPoly(s, s->texinfo->image, color);
		}
	}

	r_alpha_surfaces = NULL;
}

/*
 * Tag the surface vertices with the dynamic lights reaching this surface, the
 * lightmapped surface shader applies them per fragment.
 */
static void
SetLightFlags(const msurface_t *surf)
{
	unsigned int lightFlags = 0;
	mpoly_t *p;

	if (r_dynamic->value && surf->dlightframe == r_framecount)
	{
		lightFlags = surf->dlightbits[0]; // optech2: Vulkan reads only the first 32 lights
	}

	for (p = surf->polys; p; p = p->chain)
	{
		int i;

		for (i = 0; i < p->numverts; i++)
		{
			p->verts[i].lightFlags[0] = lightFlags;
		}
	}
}

/*
 * Brush model surfaces are marked against the model's own frame counter, so
 * let the shader consider every light and sort it out by distance.
 */
static void
SetAllLightFlags(const msurface_t *surf)
{
	unsigned int lightFlags = r_dynamic->value ? 0xffffffff : 0;
	mpoly_t *p;

	for (p = surf->polys; p; p = p->chain)
	{
		int i;

		for (i = 0; i < p->numverts; i++)
		{
			p->verts[i].lightFlags[0] = lightFlags;
		}
	}
}

static void
FlushLmChainBatch(int *pos_vect, int *index_pos)
{
	VkDeviceSize vboOffset, dstOffset;
	VkBuffer vbo, *buffer;
	uint8_t *vertData;
	int count = *pos_vect, indexes = *index_pos;

	if (count <= 0)
	{
		return;
	}

	vertData = QVk_GetVertexBuffer(sizeof(mvtx_t) * count, &vbo, &vboOffset);
	memcpy(vertData, verts_buffer, sizeof(mvtx_t) * count);

	buffer = UpdateIndexBuffer(vertIdxData, indexes * sizeof(uint16_t), &dstOffset);

	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *buffer, dstOffset, VK_INDEX_TYPE_UINT16);
	vkCmdDrawIndexed(vk_activeCmdbuffer, indexes, 1, 0, 0, 0);
	vk_num3Ddraws++;

	*pos_vect = 0;
	*index_pos = 0;
}

/*
 * optech2 (M3): the world's surfaces in one static GPU vertex buffer.
 *
 * Built once per map (on the first frame that draws it): every world surface's
 * polygon vertices, in order, in device-local memory. Each frame the world
 * then only sends 32-bit indices for what it draws, instead of copying every
 * visible vertex into the per-frame buffer (megabytes a frame on big maps, read
 * by the GPU from host memory). Its vertices carry "every dynamic light" flags:
 * the shader already drops lights that are out of reach of a fragment, the way
 * brush models are lit, so lights never rewrite vertices. Scrolling (flowing)
 * surfaces keep the per-frame path, their texture coordinates move.
 */
static qvkbuffer_t vk_worldStaticVbo;
static qboolean vk_worldStaticBuilt;
static qboolean AddStaticSurface(const msurface_t *surf, int *index_count);

/* optech2 (M3): a surface whose texture moves each frame (R_FlowingScroll
   returns -64, a whole number of tiles, for still ones too, so ask the flags) */
static qboolean
SurfaceScrolls(const msurface_t *surf)
{
	return (surf->texinfo->flags & (SURF_FLOWING | SURF_N64_SCROLL_X | SURF_N64_SCROLL_Y)) != 0;
}

/* a world (or inline brush model) surface that is in the built static buffer */
static qboolean
StaticSurfaceReady(const msurface_t *surf)
{
	return vk_worldStaticBuilt && r_worldmodel && (surf >= r_worldmodel->surfaces) &&
		   (surf < r_worldmodel->surfaces + r_worldmodel->numsurfaces) && (surf->static_first_vertex >= 0);
}

/* a surface's polygons: water is cut into many, linked by next; others have
   one (chain links the rest of a lightmap chain) */
static const mpoly_t *
StaticNextPoly(const msurface_t *surf, const mpoly_t *p)
{
	return (surf->flags & SURF_DRAWTURB) ? p->next : NULL;
}
static uint32_t *vk_worldIndices;
static int vk_worldIndicesMax;

void
R_FreeStaticWorld(void)
{
	if (!vk_worldStaticBuilt)
	{
		return;
	}

	/* frames in flight may still read it */
	if (vk_device.logical != VK_NULL_HANDLE)
	{
		QVk_DeviceWaitIdle();
	}

	QVk_FreeBuffer(&vk_worldStaticVbo);
	memset(&vk_worldStaticVbo, 0, sizeof(vk_worldStaticVbo));
	vk_worldStaticBuilt = false;
	free(vk_worldIndices);
	vk_worldIndices = NULL;
	vk_worldIndicesMax = 0;
}

static void
R_BuildStaticWorld(void)
{
	int i, total = 0, at = 0, world_surfaces;
	mvtx_t *vertices;

	if (vk_worldStaticBuilt || !r_worldmodel)
	{
		return;
	}

	/* the first surfaces belong to the world itself, the rest to its brush models */
	world_surfaces = (r_worldmodel->numsubmodels > 0) ? r_worldmodel->submodels[0].firstmodelsurface + r_worldmodel->submodels[0].nummodelsurfaces : r_worldmodel->numsurfaces;

	for (i = 0; i < r_worldmodel->numsurfaces; i++)
	{
		msurface_t *surf = &r_worldmodel->surfaces[i];
		const mpoly_t *p;

		surf->static_first_vertex = -1;

		if (!surf->polys)
		{
			continue;
		}

		for (p = surf->polys; p; p = StaticNextPoly(surf, p))
		{
			total += p->numverts;
		}
	}

	if (!total)
	{
		return;
	}

	vertices = malloc(sizeof(mvtx_t) * total);
	YQ2_COM_CHECK_OOM(vertices, "malloc()", sizeof(mvtx_t) * total)
	if (!vertices)
	{
		return;
	}

	for (i = 0; i < r_worldmodel->numsurfaces; i++)
	{
		msurface_t *surf = &r_worldmodel->surfaces[i];
		const mpoly_t *p;

		if (!surf->polys)
		{
			continue;
		}

		surf->static_first_vertex = at;

		for (p = surf->polys; p; p = StaticNextPoly(surf, p))
		{
			int j;

			memcpy(vertices + at, p->verts, sizeof(mvtx_t) * p->numverts);

			for (j = 0; j < p->numverts; j++)
			{
				/* the world's own surfaces: no dynamic light (a lit one takes the
				   per-frame path with its exact light bits); brush model surfaces:
				   every light, sorted out by distance in the shader, as before */
				memset(vertices[at + j].lightFlags, (i >= world_surfaces) ? 0xff : 0,
					sizeof(vertices[at + j].lightFlags));

				if (surf->flags & SURF_DRAWTURB)
				{
					/* the warp shaders take texture coordinates in 64 unit tiles */
					vertices[at + j].texCoord[0] /= 64.f;
					vertices[at + j].texCoord[1] /= 64.f;
				}
			}

			at += p->numverts;
		}
	}

	QVk_CreateVertexBuffer(vertices, sizeof(mvtx_t) * total, &vk_worldStaticVbo,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
	QVk_DebugSetObjectName((uint64_t)vk_worldStaticVbo.resource.buffer, VK_OBJECT_TYPE_BUFFER,
		"Buffer: static world vertices");
	free(vertices);
	vk_worldStaticBuilt = true;
	R_Printf(PRINT_DEVELOPER, "Static world buffer: %d vertices, %d kB\n", total,
		(int)(sizeof(mvtx_t) * total / 1024));
}

/* draws what the static world batch holds and empties it */
static void
FlushStaticBatch(int *index_count)
{
	VkDeviceSize index_offset, vertex_offset = 0;
	VkBuffer *index_buffer;

	if (*index_count <= 0)
	{
		return;
	}

	index_buffer = UpdateIndexBuffer((const uint16_t *)vk_worldIndices,
		sizeof(uint32_t) * (*index_count), &index_offset);
	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vk_worldStaticVbo.resource.buffer, &vertex_offset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *index_buffer, index_offset, VK_INDEX_TYPE_UINT32);
	vkCmdDrawIndexed(vk_activeCmdbuffer, *index_count, 1, 0, 0, 0);
	vk_num3Ddraws++;
	*index_count = 0;
}

/* draws one world surface straight from the static buffer, with whatever
   pipeline and descriptors are bound (the water path); false when it isn't in it */
qboolean
R_DrawStaticSurface(const msurface_t *surf)
{
	int count = 0;

	if (!AddStaticSurface(surf, &count))
	{
		return false;
	}

	FlushStaticBatch(&count);
	return true;
}

/* adds a surface's triangles (fans of its polygons) to the static world batch */
static qboolean
AddStaticSurface(const msurface_t *surf, int *index_count)
{
	const mpoly_t *p;
	int base = surf->static_first_vertex, needed = 0;

	if (!StaticSurfaceReady(surf))
	{
		return false;
	}

	for (p = surf->polys; p; p = StaticNextPoly(surf, p))
	{
		needed += (p->numverts - 2) * 3;
	}

	if (*index_count + needed > vk_worldIndicesMax)
	{
		int grown = Q_max(vk_worldIndicesMax * 2, *index_count + needed + 4096);
		uint32_t *bigger = realloc(vk_worldIndices, sizeof(uint32_t) * grown);

		YQ2_COM_CHECK_OOM(bigger, "realloc()", sizeof(uint32_t) * grown)
		if (!bigger)
		{
			return false;
		}

		vk_worldIndices = bigger;
		vk_worldIndicesMax = grown;
	}

	for (p = surf->polys; p; p = StaticNextPoly(surf, p))
	{
		int j;

		for (j = 1; j < p->numverts - 1; j++)
		{
			vk_worldIndices[(*index_count)++] = base;
			vk_worldIndices[(*index_count)++] = base + j;
			vk_worldIndices[(*index_count)++] = base + j + 1;
		}

		base += p->numverts;
	}

	return true;
}

/*
   ================
   DrawLightmappedChains

   Render lightmapped world surfaces batched by texture and lightmap.
   Called after BSP traversal chains surfaces to image->texturechain.
   ================
*/
static void
DrawLightmappedChains(const entity_t *currententity)
{
	int i;
	msurface_t *s;
	image_t *image;

	struct
	{
		float model[16];
		float viewLightmaps;
		uint32_t numDynLights;
	} lmapPolyUbo;

	R_BuildStaticWorld(); /* optech2 (M3): once per map */

	lmapPolyUbo.viewLightmaps = r_lightmap->value ? 1.f : 0.f;
	lmapPolyUbo.numDynLights = vk_dlightCount;
	Mat_Identity(lmapPolyUbo.model);

	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(lmapPolyUbo),
		&uboOffset, &uboDescriptorSet);
	memcpy(uboData, &lmapPolyUbo, sizeof(lmapPolyUbo));

	QVk_BindPipeline(&vk_drawPolyLmapPipeline);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawPolyLmapPipeline.layout, 1, 1, &uboDescriptorSet, 1, &uboOffset);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawPolyLmapPipeline.layout, 3, 1, &vk_dlightUboDescriptorSet,
		1, &vk_dlightUboOffset);

	c_visible_textures = 0;

	for (i = 0, image = vktextures; i < numvktextures; i++, image++)
	{
		if (!image->registration_sequence || !image->texturechain)
		{
			continue;
		}

		c_visible_textures++;

		VkDescriptorSet lastLmDs = VK_NULL_HANDLE;
		int pos_vect = 0, index_pos = 0;
		int static_count = 0; /* optech2: indices into the static world buffer */
		unsigned int lastLmtex = ~0u;

		for (s = image->texturechain; s; s = s->texturechain)
		{
			unsigned lmtex;
			float sscroll, tscroll;
			const mpoly_t *p;

			if (s->flags & SURF_DRAWTURB)
			{
				continue;
			}

			if (!s->polys)
			{
				continue;
			}

			/* optech2: a changed light style rebuilds its lightmap first (shared
			   with the other paths) */
			lmtex = R_SurfaceLightmap(s);

			/* lightmap changed — flush current batch and rebind */
			if (lmtex != lastLmtex)
			{
				/* flush previous batch */
				FlushLmChainBatch(&pos_vect, &index_pos);
				FlushStaticBatch(&static_count);

				lastLmtex = lmtex;
				lastLmDs = vk_state.lightmap_textures[lmtex].descriptorSet;

				VkDescriptorSet descriptorSets[] = {
					image->vk_texture.descriptorSet,
					uboDescriptorSet,
					lastLmDs};

				vkCmdBindDescriptorSets(vk_activeCmdbuffer,
					VK_PIPELINE_BIND_POINT_GRAPHICS,
					vk_drawPolyLmapPipeline.layout,
					0, 3, descriptorSets, 1, &uboOffset);
			}

			/* accumulate geometry into batch */
			R_FlowingScroll(&r_newrefdef, s->texinfo->flags,
				&sscroll, &tscroll);

			/* optech2 (M3): a still surface draws from the static world buffer */
			/* optech2: dynamic lights too: the shader works out which reach it */
			if (!SurfaceScrolls(s) && AddStaticSurface(s, &static_count))
			{
				c_brush_polys++;
				continue;
			}

			SetLightFlags(s);

			for (p = s->polys; p; p = p->chain)
			{
				const int nv = p->numverts;

				if (pos_vect + nv > UINT16_MAX)
				{
					FlushLmChainBatch(&pos_vect, &index_pos);
				}

				if (Mesh_VertsRealloc(pos_vect + nv))
				{
					Com_Error(ERR_FATAL, "%s: can't allocate memory",
						__func__);
					return;
				}

				if (Mesh_IndexesRealloc(index_pos + (nv - 2) * 3))
				{
					Com_Error(ERR_FATAL, "%s: can't allocate memory",
						__func__);
					return;
				}

				memcpy(verts_buffer + pos_vect, p->verts,
					sizeof(mvtx_t) * nv);

				if (sscroll || tscroll)
				{
					for (int j = 0; j < nv; j++)
					{
						verts_buffer[pos_vect + j].texCoord[0] += sscroll;
						verts_buffer[pos_vect + j].texCoord[1] += tscroll;
					}
				}

				R_GenFanIndexes(vertIdxData + index_pos,
					pos_vect, nv - 2 + pos_vect);
				pos_vect += nv;
				index_pos += (nv - 2) * 3;
			}

			c_brush_polys++;
		}

		/* flush final batch for this texture */
		FlushLmChainBatch(&pos_vect, &index_pos);
		FlushStaticBatch(&static_count);
	}
}

/*
   ================
   DrawTextureChains

   Draw world surfaces (mostly solid with alpha == 1.f)
   ================
*/
static void
DrawTextureChains(const entity_t *currententity)
{
	int i;
	msurface_t *s;
	image_t *image;

	for (i = 0, image = vktextures; i < numvktextures; i++, image++)
	{
		if (!image->registration_sequence)
		{
			continue;
		}

		s = image->texturechain;
		if (!s)
		{
			continue;
		}

		for (; s; s = s->texturechain)
		{
			if (s->flags & SURF_DRAWTURB)
			{
				R_RenderBrushPoly(s, NULL, 1.f, currententity);
			}
		}

		image->texturechain = NULL;
	}
}

/* optech2: the surface's copy on the dynamic lightmap page was built with
   today's style values */
static qboolean
R_DynamicLightmapCurrent(const msurface_t *surf)
{
	int n;

	if (!surf->dyn_built || (surf->dyn_modulate != r_modulate->value))
	{
		return false;
	}

	for (n = 0; n < MAXLIGHTMAPS && surf->styles[n] != 255; n++)
	{
		if (r_newrefdef.lightstyles[surf->styles[n]].white != surf->dyn_cached_light[n])
		{
			return false;
		}
	}

	return true;
}

/* optech2 (M3): the lightmap page a surface draws with this frame; a light
   style that changed since its lightmap was built rebuilds it first */
static unsigned
R_SurfaceLightmap(msurface_t *surf)
{
	int map;
	qboolean is_dynamic = false;
	unsigned lmtex = surf->lightmaptexturenum;

	/* check for a light style that changed since the lightmap was built,
	   dynamic lights are applied by the shader */
	for (map = 0; map < MAXLIGHTMAPS && surf->styles[map] != 255; map++)
	{
		if (r_newrefdef.lightstyles[surf->styles[map]].white != surf->cached_light[map])
		{
			if (r_dynamic->value &&
				!(surf->texinfo->flags & (SURF_SKY | SURF_TRANSPARENT | SURF_WARP)))
			{
				is_dynamic = true;
			}

			break;
		}
	}

	if (is_dynamic)
	{
		const qboolean onDynamicPage = !(map < MAXLIGHTMAPS && (surf->styles[map] >= 32 || surf->styles[map] == 0));
		int smax, tmax, size, dlightframe;
		byte *temp;

		/* optech2: an animated style (flicker, pulse: 1-31) draws from the
		   surface's own spot on the dynamic page; it used to be rebuilt and
		   uploaded every frame, though styles change only 10 times a second.
		   Rebuild it only when a style's value has changed since. */
		if (onDynamicPage && R_DynamicLightmapCurrent(surf))
		{
			return surf->lightmaptexturenum + DYNLIGHTMAP_OFFSET;
		}

		smax = (surf->extents[0] >> surf->lmshift) + 1;
		tmax = (surf->extents[1] >> surf->lmshift) + 1;

		size = smax * tmax * LIGHTMAP_BYTES;
		temp = R_GetTemporaryLMBuffer(size);

		/* R_BuildLightMap bakes the dynamic lights of a marked surface in,
		   which the shader already applies */
		dlightframe = surf->dlightframe;
		surf->dlightframe = -1;
		R_BuildLightMap(surf, temp, smax * 4,
			&r_newrefdef, r_modulate->value, NULL, NULL);
		surf->dlightframe = dlightframe;

		if (!onDynamicPage)
		{
			R_SetCacheState(surf, &r_newrefdef);

			lmtex = surf->lightmaptexturenum;
		}
		else
		{
			int n;

			for (n = 0; n < MAXLIGHTMAPS && surf->styles[n] != 255; n++)
			{
				surf->dyn_cached_light[n] = r_newrefdef.lightstyles[surf->styles[n]].white;
			}

			surf->dyn_modulate = r_modulate->value;
			surf->dyn_built = true;
			lmtex = surf->lightmaptexturenum + DYNLIGHTMAP_OFFSET;
		}

		QVk_UpdateTextureData(&vk_state.lightmap_textures[lmtex],
			(byte *)temp, surf->light_s, surf->light_t, smax, tmax);
	}

	return lmtex;
}

static void
Vk_RenderLightmappedPoly(msurface_t *surf, float alpha,
	const entity_t *currententity, VkDescriptorSet *uboDescriptorSet,
	const uint32_t *uboOffset)
{
	image_t *image = R_TextureAnimation(currententity, surf->texinfo);
	unsigned lmtex;
	const mpoly_t *p;

	lmtex = R_SurfaceLightmap(surf); /* optech2: light styles, shared with the batched path */

	VkDeviceSize vboOffset, dstOffset;
	VkBuffer vbo, *buffer;
	uint8_t *vertData;
	float sscroll, tscroll;
	int pos_vect = 0, index_pos = 0, total_verts = 0;

	c_brush_polys++;

	//==========
	// PGM
	R_FlowingScroll(&r_newrefdef, surf->texinfo->flags, &sscroll, &tscroll);

	for (p = surf->polys; p; p = p->chain)
		total_verts += p->numverts;
	vertData = QVk_GetVertexBuffer(sizeof(mvtx_t) * total_verts, &vbo, &vboOffset);
	mvtx_t *verts = (mvtx_t *)vertData;

	for (p = surf->polys; p; p = p->chain)
	{
		const int nv = p->numverts;
		if (Mesh_IndexesRealloc(index_pos + (nv - 2) * 3))
		{
			Com_Error(ERR_FATAL, "%s: can't allocate memory", __func__);
			return;
		}

		memcpy(verts + pos_vect, p->verts, sizeof(mvtx_t) * nv);

		if (sscroll || tscroll)
		{
			int i;

			for (i = 0; i < nv; i++)
			{
				verts[pos_vect + i].texCoord[0] += sscroll;
				verts[pos_vect + i].texCoord[1] += tscroll;
			}
		}

		R_GenFanIndexes(vertIdxData + index_pos,
			pos_vect, nv - 2 + pos_vect);
		pos_vect += nv;
		index_pos += (nv - 2) * 3;
	}

	QVk_BindPipeline(&vk_drawPolyLmapPipeline);

	VkDescriptorSet descriptorSets[] = {
		image->vk_texture.descriptorSet,
		*uboDescriptorSet,
		vk_state.lightmap_textures[lmtex].descriptorSet,
		vk_dlightUboDescriptorSet};
	uint32_t dynamicOffsets[] = {*uboOffset, vk_dlightUboOffset};

	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawPolyLmapPipeline.layout, 0, ARRLEN(descriptorSets), descriptorSets,
		ARRLEN(dynamicOffsets), dynamicOffsets);

	buffer = UpdateIndexBuffer(vertIdxData, index_pos * sizeof(uint16_t), &dstOffset);

	vkCmdBindVertexBuffers(vk_activeCmdbuffer, 0, 1, &vbo, &vboOffset);
	vkCmdBindIndexBuffer(vk_activeCmdbuffer, *buffer, dstOffset, VK_INDEX_TYPE_UINT16);
	vkCmdDrawIndexed(vk_activeCmdbuffer, index_pos, 1, 0, 0, 0);
	vk_num3Ddraws++;
	// PGM
	//==========
}

/*
 * optech2 (M3): a brush model's still surfaces, drawn in batches: sorted by
 * texture and lightmap page, one descriptor bind and one draw from the static
 * world buffer per batch, instead of a vertex copy, a bind and a draw for every
 * surface (most of the driver's time on maps with many doors, lifts and walls).
 */
typedef struct
{
	msurface_t *surf;
	const image_t *image;
	unsigned lmtex;
} bmodel_entry_t;

static bmodel_entry_t *bmodel_queue;
static int bmodel_queued, bmodel_queue_max;

static qboolean
QueueBModelSurface(msurface_t *surf)
{
	if (bmodel_queued == bmodel_queue_max)
	{
		int grown = bmodel_queue_max ? bmodel_queue_max * 2 : 256;
		bmodel_entry_t *bigger = realloc(bmodel_queue, sizeof(bmodel_entry_t) * grown);

		if (!bigger)
		{
			return false;
		}

		bmodel_queue = bigger;
		bmodel_queue_max = grown;
	}

	bmodel_queue[bmodel_queued++].surf = surf;
	return true;
}

static int
CompareBModelEntries(const void *a, const void *b)
{
	const bmodel_entry_t *first = a, *second = b;

	if (first->image != second->image)
	{
		return (first->image < second->image) ? -1 : 1;
	}

	return (first->lmtex < second->lmtex) ? -1 : (first->lmtex > second->lmtex);
}

static void
DrawQueuedBModelSurfaces(const entity_t *currententity, const VkDescriptorSet *uboDescriptorSet,
	const uint32_t *uboOffset)
{
	int i, count = 0;
	const image_t *bound_image = NULL;
	unsigned bound_lmtex = ~0u;

	if (!bmodel_queued)
	{
		return;
	}

	for (i = 0; i < bmodel_queued; i++)
	{
		bmodel_queue[i].image = R_TextureAnimation(currententity, bmodel_queue[i].surf->texinfo);
		bmodel_queue[i].lmtex = R_SurfaceLightmap(bmodel_queue[i].surf);
		c_brush_polys++;
	}

	qsort(bmodel_queue, bmodel_queued, sizeof(bmodel_entry_t), CompareBModelEntries);
	QVk_BindPipeline(&vk_drawPolyLmapPipeline);

	for (i = 0; i < bmodel_queued; i++)
	{
		const bmodel_entry_t *entry = &bmodel_queue[i];

		if ((entry->image != bound_image) || (entry->lmtex != bound_lmtex))
		{
			VkDescriptorSet descriptorSets[] = {
				entry->image->vk_texture.descriptorSet,
				*uboDescriptorSet,
				vk_state.lightmap_textures[entry->lmtex].descriptorSet,
				vk_dlightUboDescriptorSet};
			uint32_t dynamicOffsets[] = {*uboOffset, vk_dlightUboOffset};

			FlushStaticBatch(&count);
			vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
				vk_drawPolyLmapPipeline.layout, 0, ARRLEN(descriptorSets), descriptorSets,
				ARRLEN(dynamicOffsets), dynamicOffsets);
			bound_image = entry->image;
			bound_lmtex = entry->lmtex;
		}

		AddStaticSurface(entry->surf, &count);
	}

	FlushStaticBatch(&count);
	bmodel_queued = 0;
}

static void
R_DrawInlineBModel(const entity_t *currententity, const model_t *currentmodel,
	const float *modelMatrix)
{
	msurface_t *psurf;
	size_t i;
	float alpha = 1.f;

	R_BuildStaticWorld(); /* optech2 (M3): if a brush model draws before the world */

	/* calculate dynamic lighting for bmodel */
	if (!r_flashblend->value)
	{
		R_PushDlights(&r_newrefdef, currentmodel->nodes + currentmodel->firstnode,
			r_dlightframecount, currentmodel->surfaces);
	}

	psurf = &currentmodel->surfaces[currentmodel->firstmodelsurface];

	if (currententity->flags & RF_TRANSLUCENT)
	{
		alpha = .25f;
	}

	struct
	{
		float model[16];
		float viewLightmaps;
		uint32_t numDynLights;
	} lmapPolyUbo;

	lmapPolyUbo.viewLightmaps = r_lightmap->value ? 1.f : 0.f;
	lmapPolyUbo.numDynLights = vk_dlightCount;

	if (modelMatrix)
	{
		memcpy(lmapPolyUbo.model, modelMatrix, sizeof(float) * 16);
	}
	else
	{
		Mat_Identity(lmapPolyUbo.model);
	}

	uint32_t uboOffset;
	VkDescriptorSet uboDescriptorSet;
	uint8_t *uboData = QVk_GetUniformBuffer(sizeof(lmapPolyUbo), &uboOffset, &uboDescriptorSet);
	memcpy(uboData, &lmapPolyUbo, sizeof(lmapPolyUbo));
	if (r_zfix->value)
		vkCmdSetDepthBias(vk_activeCmdbuffer, 1.0f, 0.0f, 0.05f);
	QVk_BindPipeline(&vk_drawPolyLmapPipeline);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk_drawPolyLmapPipeline.layout, 1, 1, &uboDescriptorSet, 1, &uboOffset);

	/* draw texture */
	for (i = 0; i < currentmodel->nummodelsurfaces; i++, psurf++)
	{
		const cplane_t *pplane;
		float dot;

		/* optech2: no-draw faces stay hidden on brush entities too (the
		   world skips them; Quake 1 triggers are drawn otherwise) */
		if (psurf->texinfo->flags & SURF_NODRAW)
		{
			continue;
		}

		/* find which side of the node we are on */
		pplane = psurf->plane;

		dot = DotProduct(modelorg, pplane->normal) - pplane->dist;

		/* draw the polygon */
		if (((psurf->flags & SURF_PLANEBACK) && (dot < -BACKFACE_EPSILON)) ||
			(!(psurf->flags & SURF_PLANEBACK) && (dot > BACKFACE_EPSILON)))
		{
			if (psurf->texinfo->flags & SURF_TRANSPARENT)
			{
				/* add to the translucent chain */
				psurf->texturechain = r_alpha_surfaces;
				r_alpha_surfaces = psurf;
			}
			else if (!(psurf->flags & SURF_DRAWTURB) && !r_showtris->value)
			{
				/* optech2 (M3): still surfaces are batched below */
				if (!SurfaceScrolls(psurf) && StaticSurfaceReady(psurf) && QueueBModelSurface(psurf))
				{
					continue;
				}

				SetAllLightFlags(psurf);
				Vk_RenderLightmappedPoly(psurf, alpha, currententity,
					&uboDescriptorSet, &uboOffset);
			}
			else
			{
				R_RenderBrushPoly(psurf, modelMatrix, alpha, currententity);
			}
		}
	}
	DrawQueuedBModelSurfaces(currententity, &uboDescriptorSet, &uboOffset);

	if (r_zfix->value)
	{
		vkCmdSetDepthBias(vk_activeCmdbuffer, 0.0f, 0.0f, 0.0f);
	}
}

void
R_DrawBrushModel(entity_t *currententity, const model_t *currentmodel)
{
	vec3_t mins, maxs;
	qboolean rotated;
	float model[16];

	if (currentmodel->nummodelsurfaces == 0)
	{
		return;
	}

	if (currententity->angles[0] || currententity->angles[1] || currententity->angles[2])
	{
		int i;

		rotated = true;

		for (i = 0; i < 3; i++)
		{
			mins[i] = currententity->origin[i] - currentmodel->radius;
			maxs[i] = currententity->origin[i] + currentmodel->radius;
		}
	}
	else
	{
		rotated = false;
		VectorAdd(currententity->origin, currentmodel->mins, mins);
		VectorAdd(currententity->origin, currentmodel->maxs, maxs);
	}

	if (r_cull->value && R_CullBox(mins, maxs))
	{
		return;
	}

	memset(r_lms.lightmap_surfaces, 0, sizeof(r_lms.lightmap_surfaces));

	VectorSubtract(r_newrefdef.vieworg, currententity->origin, modelorg);

	if (rotated)
	{
		vec3_t temp;
		vec3_t forward, right, up;

		VectorCopy(modelorg, temp);
		AngleVectors(currententity->angles, forward, right, up);
		modelorg[0] = DotProduct(temp, forward);
		modelorg[1] = -DotProduct(temp, right);
		modelorg[2] = DotProduct(temp, up);
	}

	Mat_Identity(model);

	currententity->angles[0] = -currententity->angles[0]; // stupid quake bug
	currententity->angles[2] = -currententity->angles[2]; // stupid quake bug
	R_RotateForEntity(currententity, model);
	currententity->angles[0] = -currententity->angles[0]; // stupid quake bug
	currententity->angles[2] = -currententity->angles[2]; // stupid quake bug

	R_DrawInlineBModel(currententity, currentmodel, model);
}

void
R_DrawWorld(void)
{
	entity_t ent;
	int i;

	if ((!r_drawworld->value) || (r_newrefdef.rdflags & RDF_NOWORLDMODEL))
	{
		return;
	}

	VectorCopy(r_newrefdef.vieworg, modelorg);

	/* optech2: the frontend walked the world (r_view); chain its surfaces as
	   the walk did, in the same order */
	if (!r_view.world_drawn)
	{
		return;
	}

	ent = r_view.worldentity;

	memset(r_lms.lightmap_surfaces, 0, sizeof(r_lms.lightmap_surfaces));

	RE_ClearSkyBox();

	for (i = 0; i < r_view.num_sky; i++)
	{
		RE_AddSkySurface(r_view.sky[i]);
	}

	for (i = 0; i < r_view.num_alpha; i++)
	{
		msurface_t *surf = r_view.alpha[i];

		surf->texturechain = r_alpha_surfaces;
		r_alpha_surfaces = surf;
	}

	for (i = 0; i < r_view.num_opaque; i++)
	{
		msurface_t *surf = r_view.opaque[i];
		image_t *image = R_TextureAnimation(&ent, surf->texinfo);

		surf->texturechain = image->texturechain;
		image->texturechain = surf;
	}

	/*
	** theoretically nothing should happen in the next two functions
	** if multitexture is enabled - in practice, this code renders non-transparent liquids!
	*/
	DrawLightmappedChains(&ent);
	DrawTextureChains(&ent);
	R_DrawSkyBox();
	R_DrawTriangleOutlines();
}

/* optech2: motion vectors (vk_motion.c): a brush model's model matrix as
   R_DrawBrushModel makes it */
void
R_BrushMotionTransform(const entity_t *entity, float *model)
{
	entity_t rotated = *entity;

	rotated.angles[0] = -rotated.angles[0]; /* as R_DrawBrushModel */
	rotated.angles[2] = -rotated.angles[2];
	Mat_Identity(model);
	R_RotateForEntity(&rotated, model);
}

/* its solid surfaces from the static world buffer, with whatever pipeline and
   descriptors are bound; false when that buffer isn't there */
qboolean
R_DrawBrushModelMotion(const model_t *currentmodel)
{
	const msurface_t *psurf;
	int i, count = 0;

	if (!vk_worldStaticBuilt)
	{
		return false;
	}

	psurf = &currentmodel->surfaces[currentmodel->firstmodelsurface];

	for (i = 0; i < currentmodel->nummodelsurfaces; i++, psurf++)
	{
		if (psurf->texinfo->flags & (SURF_SKY | SURF_NODRAW | SURF_TRANSPARENT))
		{
			continue;
		}

		AddStaticSurface(psurf, &count);
	}

	FlushStaticBatch(&count);
	return true;
}
