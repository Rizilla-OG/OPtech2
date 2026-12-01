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
 * optech2: SMAA (Enhanced Subpixel Morphological Antialiasing, by Jorge
 * Jimenez et al., MIT licence, stuff/shaders/LICENSE-SMAA.txt) on the
 * world's FBO image, after bloom and FSR's upscale, before sharpening:
 *
 *   1. edges:  luma edges of the scene                -> edges texture
 *   2. weight: blending weights from the edge shapes  -> blend texture
 *              (with SMAA's precomputed area and search textures)
 *   3. blend:  each pixel mixed with its neighbours   -> output texture
 *
 * OpenGL counts texture rows from the bottom; SMAA is written top down.
 * Everything here (scene, edges, look-up textures) is mirrored the same
 * way, so SMAA runs on a consistently flipped image and needs no changes.
 *
 * =======================================================================
 */

#include "header/local.h"
#include "header/smaa_glsl.h"
#include "../files/smaa_areatex.h"
#include "../files/smaa_searchtex.h"

enum
{
	SMAA_PASS_EDGES,
	SMAA_PASS_WEIGHTS,
	SMAA_PASS_BLEND,
	SMAA_PASS_COUNT
};

static GLuint smaa_programs[SMAA_PASS_COUNT];
static GLuint smaa_targets[SMAA_PASS_COUNT];
static GLuint smaa_framebuffer;
static GLuint smaa_vao;
static GLuint smaa_areaTexture, smaa_searchTexture;
static int smaa_width, smaa_height;
static qboolean smaa_tried;

static const char *smaaSetup =
	"#define SMAA_GLSL_3 1\n"
	"#define SMAA_PRESET_HIGH 1\n"
	"#define SMAA_AREATEX_SELECT(sample) sample.rg\n"
	"#define SMAA_SEARCHTEX_SELECT(sample) sample.r\n"
	"uniform vec4 rtMetrics;\n"
	"#define SMAA_RT_METRICS rtMetrics\n";

static const char *smaaVertexMains[SMAA_PASS_COUNT] = {
	/* edges */
	"out vec2 texcoord;\n"
	"out vec4 offset0, offset1, offset2;\n"
	"void main()\n"
	"{\n"
	"	vec4 offsets[3];\n"
	"	texcoord = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
	"	gl_Position = vec4(texcoord * 2.0 - 1.0, 0.0, 1.0);\n"
	"	SMAAEdgeDetectionVS(texcoord, offsets);\n"
	"	offset0 = offsets[0]; offset1 = offsets[1]; offset2 = offsets[2];\n"
	"}\n",
	/* weights */
	"out vec2 texcoord;\n"
	"out vec2 pixcoord;\n"
	"out vec4 offset0, offset1, offset2;\n"
	"void main()\n"
	"{\n"
	"	vec4 offsets[3];\n"
	"	texcoord = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
	"	gl_Position = vec4(texcoord * 2.0 - 1.0, 0.0, 1.0);\n"
	"	SMAABlendingWeightCalculationVS(texcoord, pixcoord, offsets);\n"
	"	offset0 = offsets[0]; offset1 = offsets[1]; offset2 = offsets[2];\n"
	"}\n",
	/* blend */
	"out vec2 texcoord;\n"
	"out vec4 offset0;\n"
	"void main()\n"
	"{\n"
	"	texcoord = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
	"	gl_Position = vec4(texcoord * 2.0 - 1.0, 0.0, 1.0);\n"
	"	SMAANeighborhoodBlendingVS(texcoord, offset0);\n"
	"}\n",
};

static const char *smaaFragmentMains[SMAA_PASS_COUNT] = {
	/* edges */
	"uniform sampler2D colorTex;\n"
	"in vec2 texcoord;\n"
	"in vec4 offset0, offset1, offset2;\n"
	"out vec4 outColor;\n"
	"void main()\n"
	"{\n"
	"	vec4 offsets[3] = vec4[3](offset0, offset1, offset2);\n"
	"	outColor = vec4(SMAALumaEdgeDetectionPS(texcoord, offsets, colorTex), 0.0, 0.0);\n"
	"}\n",
	/* weights */
	"uniform sampler2D edgesTex;\n"
	"uniform sampler2D areaTex;\n"
	"uniform sampler2D searchTex;\n"
	"in vec2 texcoord;\n"
	"in vec2 pixcoord;\n"
	"in vec4 offset0, offset1, offset2;\n"
	"out vec4 outColor;\n"
	"void main()\n"
	"{\n"
	"	vec4 offsets[3] = vec4[3](offset0, offset1, offset2);\n"
	"	outColor = SMAABlendingWeightCalculationPS(texcoord, pixcoord, offsets, edgesTex, areaTex, searchTex, vec4(0.0));\n"
	"}\n",
	/* blend */
	"uniform sampler2D colorTex;\n"
	"uniform sampler2D blendTex;\n"
	"in vec2 texcoord;\n"
	"in vec4 offset0;\n"
	"out vec4 outColor;\n"
	"void main()\n"
	"{\n"
	"	outColor = SMAANeighborhoodBlendingPS(texcoord, offset0, colorTex, blendTex);\n"
	"}\n",
};

/* the samplers each pass reads, in texture unit order */
static const char *smaaSamplers[SMAA_PASS_COUNT][3] = {
	{"colorTex", NULL, NULL},
	{"edgesTex", "areaTex", "searchTex"},
	{"colorTex", "blendTex", NULL},
};

static GLuint
SmaaCompile(GLenum type, const char *version, const char *stageDefine, const char *mainSource)
{
	const char *sources[5] = {version, stageDefine, smaaSetup, gl3_smaa_source, mainSource};
	GLuint shader = glCreateShader(type);
	GLint ok = 0;

	glShaderSource(shader, 5, sources, NULL);
	glCompileShader(shader);
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);

	if (!ok)
	{
		char log[1024];

		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		Com_Printf("GL3: SMAA shader failed: %s\n", log);
		glDeleteShader(shader);
		return 0;
	}

	return shader;
}

static GLuint
SmaaProgram(int pass)
{
	const char *version = glshader_version(gl3config.major_version, gl3config.minor_version);
	GLuint vertex = SmaaCompile(GL_VERTEX_SHADER, version, "#define SMAA_INCLUDE_PS 0\n", smaaVertexMains[pass]);
	GLuint fragment = SmaaCompile(GL_FRAGMENT_SHADER, version, "#define SMAA_INCLUDE_VS 0\n", smaaFragmentMains[pass]);
	GLuint program;
	GLint linked = 0;
	int unit;

	if (!vertex || !fragment)
	{
		if (vertex)
		{
			glDeleteShader(vertex);
		}

		if (fragment)
		{
			glDeleteShader(fragment);
		}

		return 0;
	}

	program = glCreateProgram();
	glAttachShader(program, vertex);
	glAttachShader(program, fragment);
	glBindFragDataLocation(program, 0, "outColor");
	glLinkProgram(program);
	glDeleteShader(vertex);
	glDeleteShader(fragment);
	glGetProgramiv(program, GL_LINK_STATUS, &linked);

	if (!linked)
	{
		glDeleteProgram(program);
		return 0;
	}

	GL3_UseProgram(program);

	for (unit = 0; unit < 3; unit++)
	{
		if (smaaSamplers[pass][unit])
		{
			glUniform1i(glGetUniformLocation(program, smaaSamplers[pass][unit]), unit);
		}
	}

	return program;
}

static GLuint
SmaaLookupTexture(GLint internalFormat, GLenum format, int width, int height, const void *data)
{
	GLuint texture;

	glGenTextures(1, &texture);
	GL3_Bind(texture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, GL_UNSIGNED_BYTE, data);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	return texture;
}

/* builds the programs and look-up textures once; false when they can't be */
static qboolean
SmaaReady(void)
{
	if (!smaa_tried)
	{
		int pass;

		smaa_tried = true;

		for (pass = 0; pass < SMAA_PASS_COUNT; pass++)
		{
			smaa_programs[pass] = SmaaProgram(pass);
		}

		smaa_areaTexture = SmaaLookupTexture(GL_RG8, GL_RG, AREATEX_WIDTH, AREATEX_HEIGHT, areaTexBytes);
		smaa_searchTexture = SmaaLookupTexture(GL_R8, GL_RED, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, searchTexBytes);
		glGenVertexArrays(1, &smaa_vao);
		glGenFramebuffers(1, &smaa_framebuffer);
		glGenTextures(SMAA_PASS_COUNT, smaa_targets);

		if (!smaa_programs[0] || !smaa_programs[1] || !smaa_programs[2])
		{
			Com_Printf("GL3: SMAA is unavailable, it stays off\n");
		}
	}

	return smaa_programs[0] && smaa_programs[1] && smaa_programs[2];
}

/* the targets at the scene's size */
static void
SmaaSizeTargets(int width, int height)
{
	static const GLint formats[SMAA_PASS_COUNT] = {GL_RG8, GL_RGBA8, GL_RGBA8};
	static const GLenum layouts[SMAA_PASS_COUNT] = {GL_RG, GL_RGBA, GL_RGBA};
	int pass;

	if ((smaa_width == width) && (smaa_height == height))
	{
		return;
	}

	for (pass = 0; pass < SMAA_PASS_COUNT; pass++)
	{
		GL3_Bind(smaa_targets[pass]);
		glTexImage2D(GL_TEXTURE_2D, 0, formats[pass], width, height, 0, layouts[pass], GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}

	smaa_width = width;
	smaa_height = height;
}

qboolean
GL3_SmaaWanted(void)
{
	return r_smaa && r_smaa->value;
}

/* SMAA on sceneTex (width x height); gives back the smoothed texture, or
   sceneTex itself when SMAA is off or can't run */
GLuint
GL3_SmaaApply(GLuint sceneTex, int width, int height)
{
	const GLuint passInputs[SMAA_PASS_COUNT][3] = {
		{sceneTex, 0, 0},
		{smaa_targets[SMAA_PASS_EDGES], smaa_areaTexture, smaa_searchTexture},
		{sceneTex, smaa_targets[SMAA_PASS_WEIGHTS], 0},
	};
	int pass;

	if (!GL3_SmaaWanted() || !SmaaReady())
	{
		return sceneTex;
	}

	SmaaSizeTargets(width, height);

	/* the scene is read between pixels */
	GL3_Bind(sceneTex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	glBindFramebuffer(GL_FRAMEBUFFER, smaa_framebuffer);
	glViewport(0, 0, width, height);
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	GL3_BindVAO(smaa_vao);

	for (pass = 0; pass < SMAA_PASS_COUNT; pass++)
	{
		int unit;

		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, smaa_targets[pass], 0);

		if ((pass == 0) && (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE))
		{
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			glEnable(GL_BLEND);
			glViewport(0, 0, vid.width, vid.height);
			return sceneTex;
		}

		glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		GL3_UseProgram(smaa_programs[pass]);
		glUniform4f(glGetUniformLocation(smaa_programs[pass], "rtMetrics"),
			1.0f / width, 1.0f / height, (float)width, (float)height);

		for (unit = 2; unit >= 0; unit--)
		{
			if (passInputs[pass][unit])
			{
				glActiveTexture(GL_TEXTURE0 + unit);
				glBindTexture(GL_TEXTURE_2D, passInputs[pass][unit]);
			}
		}

		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	/* units 1 and 2 held lightmaps and unit 0 a known texture: forget them */
	glActiveTexture(GL_TEXTURE0);
	gl3state.currenttmu = GL_TEXTURE0;
	gl3state.currenttexture = 0;
	gl3state.currentlightmap = -1;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glEnable(GL_BLEND);
	glViewport(0, 0, vid.width, vid.height);
	return smaa_targets[SMAA_PASS_BLEND];
}

void
GL3_ShutdownSmaa(void)
{
	int pass;

	for (pass = 0; pass < SMAA_PASS_COUNT; pass++)
	{
		if (smaa_programs[pass])
		{
			glDeleteProgram(smaa_programs[pass]);
			smaa_programs[pass] = 0;
		}
	}

	if (smaa_tried)
	{
		glDeleteTextures(SMAA_PASS_COUNT, smaa_targets);
		glDeleteTextures(1, &smaa_areaTexture);
		glDeleteTextures(1, &smaa_searchTexture);
		glDeleteFramebuffers(1, &smaa_framebuffer);
		glDeleteVertexArrays(1, &smaa_vao);
	}

	smaa_areaTexture = smaa_searchTexture = smaa_framebuffer = smaa_vao = 0;
	smaa_width = smaa_height = 0;
	smaa_tried = false;
}
