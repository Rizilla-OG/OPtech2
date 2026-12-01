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
 * optech2: GPU model animation on OpenGL 3, as vk_gpumodel.c does on Vulkan.
 * Each model's frames go to the GPU once, the first time it is drawn, in a
 * texture buffer (OpenGL 3.2 has no storage buffers), its skinning weights
 * in a second one; the vertex shader reads its vertex from there and blends
 * the frames or skins it with the joints' matrices, which the CPU sends per
 * draw in a uniform block. The CPU no longer lerps, skins and lights every
 * vertex each frame, or uploads them.
 *
 * The CPU path stays for r_gpumodels 0, models too big for the driver's
 * texture buffers and models with more joints than the uniform block holds.
 *
 * =======================================================================
 */

#include "header/local.h"

#define GPUMODEL_MAX_JOINTS 85
/* binding point and texture units of our own, past what the renderer uses */
#define GPUMODEL_UBO_BINDING 7
#define GPUMODEL_WORDS_UNIT 6
#define GPUMODEL_WEIGHTS_UNIT 7

typedef struct
{
	float st[2];
	GLuint index; /* the model's vertex (xyz index) */
} gpumodel_vertex_t;

typedef struct
{
	GLuint vao, vbo, ebo;
	GLuint wordsBuffer, wordsTexture;
	GLuint weightsBuffer, weightsTexture;
	int num_meshes;
	GLuint *firstIndex;
	GLuint *indexCount;
	GLint vertsBase; /* first word of the per-vertex weight ranges */
	GLint jointsBase; /* first word of the weights' joints */
	qboolean usable;
} gpumodel_t;

/* the uniform block uniAnim (std140) */
typedef struct
{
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
	float rows[GPUMODEL_MAX_JOINTS * 3][4];
} gpumodel_anim_t;

#define GPUMODEL_HEADER_SIZE offsetof(gpumodel_anim_t, rows)

/* the vertex shader; it follows vertexCommon3D (its attributes and uni3D).
   lightFlags carries the model's vertex number (an integer attribute). */
static const char *gpuModelVertexSrc =
	"// optech2: GPU model animation (gl3_gpumodel.c)\n"
	"uniform usamplerBuffer modelWords; // frames (3 words per vertex), the vertices' weight ranges, the weights' joints\n"
	"uniform samplerBuffer modelWeights; // per weight: x, y, z, bias\n"
	"layout (std140) uniform uniAnim\n"
	"{\n"
	"	vec4 animMove;\n"
	"	vec4 animFrontv;\n"
	"	vec4 animBackv;\n"
	"	vec4 animScale;\n"
	"	vec4 animShadelight;\n"
	"	vec4 animShadevector;\n"
	"	vec4 animShell;\n"
	"	vec4 animShellCenter;\n"
	"	ivec4 animFrames; // x: the frame's first word, y: the old frame's, z: 1 when skinned, w: joints\n"
	"	ivec4 animSkin; // x: the weight ranges' first word, y: the joints'\n"
	"	vec4 animRows[255];\n"
	"};\n"
	"out vec4 passColor;\n"
	"out vec3 passWorldPos;\n"
	"uint Word(int at) { return texelFetch(modelWords, at).r; }\n"
	"vec3 FramePosition(int base, int vertex)\n"
	"{\n"
	"	uint a = Word(base + vertex * 3), b = Word(base + vertex * 3 + 1);\n"
	"	return vec3(float(a & 0xffffu), float(a >> 16), float(b & 0xffffu));\n"
	"}\n"
	"vec3 FrameNormal(int base, int vertex)\n"
	"{\n"
	"	int b = int(Word(base + vertex * 3 + 1)), c = int(Word(base + vertex * 3 + 2));\n"
	"	return vec3(float((b << 8) >> 24), float(b >> 24), float((c << 24) >> 24)) / 127.0;\n"
	"}\n"
	"vec3 Skinned(int vertex)\n"
	"{\n"
	"	int start = int(Word(animSkin.x + vertex * 2)), count = int(Word(animSkin.x + vertex * 2 + 1));\n"
	"	vec3 result = vec3(0.0);\n"
	"	for (int k = 0; k < count; k++)\n"
	"	{\n"
	"		int joint = int(Word(animSkin.y + start + k));\n"
	"		if (joint < 0 || joint >= animFrames.w) break;\n"
	"		vec4 w = texelFetch(modelWeights, start + k);\n"
	"		int r = joint * 3;\n"
	"		result += w.w * vec3(dot(animRows[r].xyz, w.xyz) + animRows[r].w,\n"
	"			dot(animRows[r + 1].xyz, w.xyz) + animRows[r + 1].w,\n"
	"			dot(animRows[r + 2].xyz, w.xyz) + animRows[r + 2].w);\n"
	"	}\n"
	"	return result;\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	int vertex = int(lightFlags.x);\n"
	"	vec3 norm = FrameNormal(animFrames.x, vertex);\n"
	"	vec3 pos;\n"
	"	if (animFrames.z != 0)\n"
	"		pos = animScale.xyz * (Skinned(vertex) + animMove.xyz);\n"
	"	else\n"
	"		pos = animScale.xyz * (animMove.xyz + FramePosition(animFrames.y, vertex) * animBackv.xyz +\n"
	"			FramePosition(animFrames.x, vertex) * animFrontv.xyz);\n"
	"	if (animShell.z > 0.5)\n"
	"		pos = animShellCenter.xyz + (pos - animShellCenter.xyz) * animShell.y + norm * animShell.x;\n"
	"	float l = (animShadevector.w > 0.5) ? 1.0 : dot(norm, animShadevector.xyz) + 1.0;\n"
	"	passColor = vec4(l * animShadelight.rgb, animShadelight.a) * overbrightbits;\n"
	"	passTexCoord = texCoord;\n"
	"	vec4 world = transModel * vec4(pos, 1.0);\n"
	"	passWorldPos = world.xyz;\n"
	"	gl_Position = transProjView * world;\n"
	"}\n";

static cvar_t *r_gpumodels;
static GLuint gpumodel_ubo;
static GLint gpumodel_max_texels;
static gl3ShaderInfo_t gpumodel_textured, gpumodel_color;

/* after initShader3D made the program: its own block and samplers */
static qboolean
GpuModel_SetupProgram(gl3ShaderInfo_t *info)
{
	GLuint block;

	if (!info->shaderProgram)
	{
		return false;
	}

	block = glGetUniformBlockIndex(info->shaderProgram, "uniAnim");

	if (block == GL_INVALID_INDEX)
	{
		return false;
	}

	glUniformBlockBinding(info->shaderProgram, block, GPUMODEL_UBO_BINDING);
	GL3_UseProgram(info->shaderProgram);
	glUniform1i(glGetUniformLocation(info->shaderProgram, "modelWords"), GPUMODEL_WORDS_UNIT);
	glUniform1i(glGetUniformLocation(info->shaderProgram, "modelWeights"), GPUMODEL_WEIGHTS_UNIT);
	return true;
}

/* the textured and the flat-colour programs, made with the renderer's
   others; without them models draw on the CPU */
void
GL3_GpuModel_InitShaders(qboolean (*initShader3D)(gl3ShaderInfo_t *, const char *, const char *),
	const char *texturedFragment, const char *colorFragment)
{
	GL3_GpuModel_ShutdownShaders();

	r_gpumodels = ri.Cvar_Get("r_gpumodels", "1", CVAR_ARCHIVE);
	glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &gpumodel_max_texels);

	if (!initShader3D(&gpumodel_textured, gpuModelVertexSrc, texturedFragment) ||
		!GpuModel_SetupProgram(&gpumodel_textured) ||
		!initShader3D(&gpumodel_color, gpuModelVertexSrc, colorFragment) ||
		!GpuModel_SetupProgram(&gpumodel_color))
	{
		Com_Printf("GPU model animation unavailable, models animate on the CPU\n");
		GL3_GpuModel_ShutdownShaders();
		return;
	}

	if (!gpumodel_ubo)
	{
		glGenBuffers(1, &gpumodel_ubo);
		glBindBuffer(GL_UNIFORM_BUFFER, gpumodel_ubo);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(gpumodel_anim_t), NULL, GL_DYNAMIC_DRAW);
		glBindBufferBase(GL_UNIFORM_BUFFER, GPUMODEL_UBO_BINDING, gpumodel_ubo);
		gl3state.currentUBO = gpumodel_ubo;
	}

	GL3_UseProgram(0);
}

void
GL3_GpuModel_ShutdownShaders(void)
{
	const gl3ShaderInfo_t zero = {0};

	if (gpumodel_textured.shaderProgram)
	{
		glDeleteProgram(gpumodel_textured.shaderProgram);
	}

	if (gpumodel_color.shaderProgram)
	{
		glDeleteProgram(gpumodel_color.shaderProgram);
	}

	gpumodel_textured = zero;
	gpumodel_color = zero;
}

void
GL3_GpuModel_Shutdown(void)
{
	GL3_GpuModel_ShutdownShaders();

	if (gpumodel_ubo)
	{
		glDeleteBuffers(1, &gpumodel_ubo);
		gpumodel_ubo = 0;
	}
}

void
GL3_GpuModel_Free(model_t *mod)
{
	gpumodel_t *gpu = (gpumodel_t *)mod->gpumodel;

	if (!gpu)
	{
		return;
	}

	if (gpu->vao)
	{
		if (gl3state.currentVAO == gpu->vao)
		{
			GL3_BindVAO(0);
		}

		glDeleteVertexArrays(1, &gpu->vao);
	}

	if (gpu->vbo || gpu->ebo)
	{
		const GLuint buffers[2] = {gpu->vbo, gpu->ebo};

		if ((gl3state.currentVBO == gpu->vbo) || (gl3state.currentEBO == gpu->ebo))
		{
			gl3state.currentVBO = 0;
			gl3state.currentEBO = 0;
		}

		glDeleteBuffers(2, buffers);
	}

	if (gpu->wordsTexture)
	{
		glDeleteTextures(1, &gpu->wordsTexture);
	}

	if (gpu->weightsTexture)
	{
		glDeleteTextures(1, &gpu->weightsTexture);
	}

	if (gpu->wordsBuffer)
	{
		glDeleteBuffers(1, &gpu->wordsBuffer);
	}

	if (gpu->weightsBuffer)
	{
		glDeleteBuffers(1, &gpu->weightsBuffer);
	}

	free(gpu->firstIndex);
	free(gpu->indexCount);
	free(gpu);
	mod->gpumodel = NULL;
}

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

/* the draw lists (strips and fans, per mesh) as one vertex list and
   triangle lists, in the order the CPU path draws them */
static qboolean
GpuModel_BuildGeometry(const dmdx_t *hdr, gpumodel_t *gpu)
{
	const int *glcmds = (const int *)((const byte *)hdr + hdr->ofs_glcmds);
	const dmdxmesh_t *meshes = (const dmdxmesh_t *)((const byte *)hdr + hdr->ofs_meshes);
	gpumodel_vertex_t *verts = NULL;
	GLuint *indexes = NULL;
	size_t num_verts = 0, verts_capacity = 0, num_indexes = 0, indexes_capacity = 0;
	qboolean ok = true;
	int m;

	gpu->num_meshes = hdr->num_meshes;
	gpu->firstIndex = calloc(Q_max(hdr->num_meshes, 1), sizeof(GLuint));
	gpu->indexCount = calloc(Q_max(hdr->num_meshes, 1), sizeof(GLuint));

	if (!gpu->firstIndex || !gpu->indexCount)
	{
		return false;
	}

	for (m = 0; ok && (m < hdr->num_meshes); m++)
	{
		const int *order = glcmds + meshes[m].ofs_glcmds;
		const int *order_end = glcmds + Q_min(hdr->num_glcmds, meshes[m].ofs_glcmds + meshes[m].num_glcmds);

		gpu->firstIndex[m] = (GLuint)num_indexes;

		while (ok)
		{
			int count = *order++, k;
			qboolean fan;
			GLuint first;

			if (!count || (order >= order_end))
			{
				break;
			}

			fan = count < 0;
			count = abs(count);
			first = (GLuint)num_verts;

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
				verts[num_verts].index = ((index_xyz >= 0) && (index_xyz < hdr->num_xyz)) ? (GLuint)index_xyz : 0;
				num_verts++;
			}

			/* as R_GenFanIndexes / R_GenStripIndexes */
			for (k = 0; k < count - 2; k++)
			{
				GLuint *tri = indexes + num_indexes;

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

		gpu->indexCount[m] = (GLuint)num_indexes - gpu->firstIndex[m];
	}

	if (ok && num_verts && num_indexes)
	{
		glGenVertexArrays(1, &gpu->vao);
		GL3_BindVAO(gpu->vao);

		glGenBuffers(1, &gpu->vbo);
		GL3_BindVBO(gpu->vbo);
		glBufferData(GL_ARRAY_BUFFER, num_verts * sizeof(*verts), verts, GL_STATIC_DRAW);

		glEnableVertexAttribArray(GL3_ATTRIB_TEXCOORD);
		glVertexAttribPointer(GL3_ATTRIB_TEXCOORD, 2, GL_FLOAT, GL_FALSE, sizeof(*verts), 0);
		glEnableVertexAttribArray(GL3_ATTRIB_LIGHTFLAGS);
		glVertexAttribIPointer(GL3_ATTRIB_LIGHTFLAGS, 1, GL_UNSIGNED_INT, sizeof(*verts),
			(const void *)offsetof(gpumodel_vertex_t, index));

		/* the element buffer belongs to this vertex array */
		glGenBuffers(1, &gpu->ebo);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu->ebo);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, num_indexes * sizeof(*indexes), indexes, GL_STATIC_DRAW);
		gl3state.currentEBO = gpu->ebo;
	}
	else
	{
		ok = false;
	}

	free(verts);
	free(indexes);
	return ok;
}

/* a texture buffer of the given format filled with data */
static void
GpuModel_TextureBuffer(GLenum format, const void *data, size_t size, GLuint *buffer, GLuint *texture)
{
	glGenBuffers(1, buffer);
	glBindBuffer(GL_TEXTURE_BUFFER, *buffer);
	glBufferData(GL_TEXTURE_BUFFER, size, data, GL_STATIC_DRAW);
	glBindBuffer(GL_TEXTURE_BUFFER, 0);

	glGenTextures(1, texture);
	GL3_SelectTMU(GL_TEXTURE0 + GPUMODEL_WORDS_UNIT);
	glBindTexture(GL_TEXTURE_BUFFER, *texture);
	glTexBuffer(GL_TEXTURE_BUFFER, format, *buffer);
	GL3_SelectTMU(GL_TEXTURE0);
}

/* frames (3 words per vertex), the weight ranges and joints in one buffer;
   the weights' places and biases in another */
static qboolean
GpuModel_BuildData(const dmdx_t *hdr, gpumodel_t *gpu)
{
	const size_t frame_words = (size_t)hdr->num_xyz * 3;
	const qboolean weighted = (hdr->ofs_baseframe_joints != 0) && (hdr->num_weights > 0) &&
							  (hdr->ofs_mesh_verteces != 0);
	size_t words = frame_words * hdr->num_frames, i;
	GLuint *data;
	int f;

	gpu->vertsBase = (GLint)words;

	if (weighted)
	{
		words += (size_t)hdr->num_xyz * 2;
		gpu->jointsBase = (GLint)words;
		words += (size_t)hdr->num_weights;
	}

	if (!words || (words > (size_t)gpumodel_max_texels) || (weighted && ((size_t)hdr->num_weights > (size_t)gpumodel_max_texels)))
	{
		return false;
	}

	data = malloc(words * sizeof(GLuint));

	if (!data)
	{
		return false;
	}

	for (f = 0; f < hdr->num_frames; f++)
	{
		const daliasxframe_t *frame = (const daliasxframe_t *)((const byte *)hdr + hdr->ofs_frames +
															   f * hdr->framesize);
		GLuint *out = data + frame_words * f;

		for (i = 0; i < (size_t)hdr->num_xyz; i++, out += 3)
		{
			const dxtrivertx_t *v = &frame->verts[i];

			out[0] = (GLuint)v->v[0] | ((GLuint)v->v[1] << 16);
			out[1] = (GLuint)v->v[2] | ((GLuint)(byte)v->normal[0] << 16) | ((GLuint)(byte)v->normal[1] << 24);
			out[2] = (GLuint)(byte)v->normal[2];
		}
	}

	if (weighted)
	{
		const dmdx_vertex_t *mesh_verts = (const dmdx_vertex_t *)((const byte *)hdr + hdr->ofs_mesh_verteces);
		const dmdx_weight_t *weights = (const dmdx_weight_t *)((const byte *)hdr + hdr->ofs_weights);
		GLuint *ranges = data + gpu->vertsBase, *joints = data + gpu->jointsBase;
		float *places = malloc((size_t)hdr->num_weights * 4 * sizeof(float));

		if (!places)
		{
			free(data);
			return false;
		}

		for (i = 0; i < (size_t)hdr->num_xyz; i++)
		{
			int start = mesh_verts[i].start, count = mesh_verts[i].count;

			/* a range outside the weights skins to nothing, as the CPU path skips it */
			if ((start < 0) || (count < 0) || (start + count > hdr->num_weights))
			{
				start = count = 0;
			}

			ranges[i * 2] = (GLuint)start;
			ranges[i * 2 + 1] = (GLuint)count;
		}

		for (i = 0; i < (size_t)hdr->num_weights; i++)
		{
			joints[i] = (GLuint)weights[i].joint;
			places[i * 4 + 0] = weights[i].pos[0];
			places[i * 4 + 1] = weights[i].pos[1];
			places[i * 4 + 2] = weights[i].pos[2];
			places[i * 4 + 3] = weights[i].bias;
		}

		GpuModel_TextureBuffer(GL_RGBA32F, places, (size_t)hdr->num_weights * 4 * sizeof(float),
			&gpu->weightsBuffer, &gpu->weightsTexture);
		free(places);
	}

	GpuModel_TextureBuffer(GL_R32UI, data, words * sizeof(GLuint), &gpu->wordsBuffer, &gpu->wordsTexture);
	free(data);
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
	gpu->usable = GpuModel_BuildGeometry(hdr, gpu) && GpuModel_BuildData(hdr, gpu);

	return gpu->usable ? gpu : NULL;
}

/* draws the entity's model animated on the GPU; false: use the CPU path.
   The caller has set uni3D (the model's matrix, its effect) as for the CPU path. */
qboolean
GL3_GpuModel_Draw(entity_t *entity, const dmdx_t *hdr, const float *shadelight, const float *shadevector,
	float alpha, qboolean colorOnly, const float *move)
{
	const qboolean skinned = R_ModelSkinned(hdr, colorOnly);
	const daliasxframe_t *frame, *oldframe;
	const float backlerp = entity->backlerp, frontlerp = 1.0f - entity->backlerp;
	gpumodel_anim_t anim;
	size_t size = GPUMODEL_HEADER_SIZE;
	gpumodel_t *gpu;
	int i;

	if (!r_gpumodels || !r_gpumodels->value || !gpumodel_textured.shaderProgram ||
		(skinned && (hdr->num_joints > GPUMODEL_MAX_JOINTS)))
	{
		return false;
	}

	gpu = GpuModel_Get(entity->model, hdr);

	if (!gpu)
	{
		return false;
	}

	frame = (const daliasxframe_t *)((const byte *)hdr + hdr->ofs_frames + entity->frame * hdr->framesize);
	oldframe = (const daliasxframe_t *)((const byte *)hdr + hdr->ofs_frames + entity->oldframe * hdr->framesize);

	memset(&anim, 0, GPUMODEL_HEADER_SIZE);
	VectorCopy(move, anim.move);

	if (!skinned)
	{
		for (i = 0; i < 3; i++)
		{
			anim.move[i] += backlerp * oldframe->translate[i] + frontlerp * frame->translate[i];
			anim.frontv[i] = frontlerp * frame->scale[i];
			anim.backv[i] = backlerp * oldframe->scale[i];
		}
	}

	VectorCopy(entity->scale, anim.entScale);
	VectorCopy(shadelight, anim.shadelight);
	anim.shadelight[3] = alpha;
	VectorCopy(shadevector, anim.shadevector);
	anim.shadevector[3] = colorOnly ? 1.0f : 0.0f;

	if (colorOnly)
	{
		/* the shell's shape, from the current frame as the CPU path does */
		R_ShellShape((entity->flags & RF_WEAPONMODEL) ? 2 : 1, hdr->num_xyz, frame->verts, anim.move,
			anim.frontv, anim.backv, entity->scale, &anim.shell[0], &anim.shell[1], anim.shellCenter);
		anim.shell[2] = 1.0f;
	}

	anim.anim[0] = (int)((size_t)entity->frame * hdr->num_xyz * 3);
	anim.anim[1] = (int)((size_t)entity->oldframe * hdr->num_xyz * 3);
	anim.anim[2] = skinned ? 1 : 0;
	anim.anim[3] = hdr->num_joints;
	anim.skin[0] = gpu->vertsBase;
	anim.skin[1] = gpu->jointsBase;

	if (skinned)
	{
		/* per joint: rot 3x3 rows then pos, to three rows of (rot row, pos) */
		const float *bones = R_SkeletalBones(hdr, entity->frame, entity->oldframe, frontlerp, backlerp, entity);

		if (!bones)
		{
			return false;
		}

		for (i = 0; i < hdr->num_joints; i++)
		{
			const float *bone = bones + i * 12;
			float *row = anim.rows[i * 3];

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

		size += (size_t)hdr->num_joints * 48;
	}

	if (gl3state.currentUBO != gpumodel_ubo)
	{
		gl3state.currentUBO = gpumodel_ubo;
		glBindBuffer(GL_UNIFORM_BUFFER, gpumodel_ubo);
	}

	/* optech2: a new store for each model (orphaning): the draw before still reads
	   the old one, and writing into it made the driver wait for the GPU every
	   model (a re-release crowd on OpenGL 3 spent most of its frame there) */
	glBufferData(GL_UNIFORM_BUFFER, sizeof(gpumodel_anim_t), NULL, GL_STREAM_DRAW);
	glBufferSubData(GL_UNIFORM_BUFFER, 0, size, &anim);

	GL3_UseProgram(colorOnly ? gpumodel_color.shaderProgram : gpumodel_textured.shaderProgram);

	GL3_SelectTMU(GL_TEXTURE0 + GPUMODEL_WORDS_UNIT);
	glBindTexture(GL_TEXTURE_BUFFER, gpu->wordsTexture);

	if (gpu->weightsTexture)
	{
		GL3_SelectTMU(GL_TEXTURE0 + GPUMODEL_WEIGHTS_UNIT);
		glBindTexture(GL_TEXTURE_BUFFER, gpu->weightsTexture);
	}

	GL3_SelectTMU(GL_TEXTURE0);
	GL3_BindVAO(gpu->vao);

	/* each mesh the entity shows (rr_mesh hides some) */
	for (i = 0; i < gpu->num_meshes; i++)
	{
		if ((entity->rr_mesh & (1 << i)) || !gpu->indexCount[i])
		{
			continue;
		}

		glDrawElements(GL_TRIANGLES, gpu->indexCount[i], GL_UNSIGNED_INT,
			(const void *)((size_t)gpu->firstIndex[i] * sizeof(GLuint)));
	}

	return true;
}
