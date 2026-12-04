/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (C) 2016-2017 Daniel Gibson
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
 * Drawing of all images that are not textures
 *
 * =======================================================================
 */

#include "header/local.h"
#include "../files/stb_truetype.h"
#include "../files/DG_dynarr.h"
#include "header/fsr1_glsl.h" /* optech2: AMD FidelityFX FSR 1, MIT licence */

unsigned d_8to24table[256];

gl3image_t *draw_chars = NULL;
GLint oldViewPort[4];
static qboolean draw_chars_has_alt;

static GLuint vbo2D = 0, ebo2D = 0, vao2D = 0, vao2Dcolor = 0; // vao2D is for textured rendering, vao2Dcolor for color-only

int gl3_num3Ddraws = 0, gl3_num2Ddraws = 0, gl3_numBufferVtxData = 0, gl3_numBufferUniforms = 0;

typedef struct gl3_drawVert2D_s
{
	float x, y, s, t;
} gl3_drawVert2D;

DA_TYPEDEF(gl3_drawVert2D, Vtx2DArray_t);
DA_TYPEDEF(GLushort, UShortArray_t);
// dynamic arrays to batch all consecutive 2D draws with same texture to reduce drawcalls
static Vtx2DArray_t vtxBuf = {0};
static UShortArray_t idxBuf = {0};
static GLuint lastBatchTexture = 0;

void
GL3_Draw_InitLocal(void)
{
	R_FontInit((loadimage_t)GL3_LoadPic); /* optech2: scalable Unicode text (files/font.c) */

	draw_chars = R_LoadConsoleChars((findimage_t)GL3_FindImage);
	/* Heretic 2 uses more than 128 symbols in image */
	draw_chars_has_alt = (draw_chars && (strcmp(draw_chars->name, "pics/misc/conchars.m8") &&
											strcmp(draw_chars->name, "pics/misc/conchars.m32")));

	// set up attribute layout for 2D textured rendering
	glGenVertexArrays(1, &vao2D);
	glBindVertexArray(vao2D);

	glGenBuffers(1, &vbo2D);
	GL3_BindVBO(vbo2D);
	glGenBuffers(1, &ebo2D);

	GL3_UseProgram(gl3state.si2D.shaderProgram);

	glEnableVertexAttribArray(GL3_ATTRIB_POSITION);
	// Note: the glVertexAttribPointer() configuration is stored in the VAO, not the shader or sth
	//       (that's why I use one VAO per 2D shader)
	qglVertexAttribPointer(GL3_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), 0);

	glEnableVertexAttribArray(GL3_ATTRIB_TEXCOORD);
	qglVertexAttribPointer(GL3_ATTRIB_TEXCOORD, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), 2 * sizeof(float));

	// set up attribute layout for 2D flat color rendering

	glGenVertexArrays(1, &vao2Dcolor);
	glBindVertexArray(vao2Dcolor);

	GL3_BindVBO(vbo2D); // yes, both VAOs share the same VBO

	GL3_UseProgram(gl3state.si2Dcolor.shaderProgram);

	glEnableVertexAttribArray(GL3_ATTRIB_POSITION);
	qglVertexAttribPointer(GL3_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), 0);

	GL3_BindVAO(0);
}

void
GL3_Draw_ShutdownLocal(void)
{
	glDeleteBuffers(1, &ebo2D);
	ebo2D = 0;
	glDeleteBuffers(1, &vbo2D);
	vbo2D = 0;
	glDeleteVertexArrays(1, &vao2D);
	vao2D = 0;
	glDeleteVertexArrays(1, &vao2Dcolor);
	vao2Dcolor = 0;

	da_free(vtxBuf);
	da_free(idxBuf);

	R_FontShutdown();
}

static qboolean batch_tinted; /* optech2: see GL3_Draw_StringScaledCol */

void
GL3_DrawCurrent2Dbatch()
{
	int numVtx = da_count(vtxBuf);

	if (numVtx == 0)
	{
		return;
	}

	/* optech2: tinted text (GL3_Draw_StringScaledCol) goes through the
	   tinting shader */
	GL3_UseProgram(batch_tinted ? gl3state.si2Dtinted.shaderProgram : gl3state.si2D.shaderProgram);
	GL3_Bind(lastBatchTexture);

	GL3_BindVAO(vao2D);

	// Note: while vao2D "remembers" its vbo for drawing, binding the vao does *not*
	//       implicitly bind the vbo, so I need to explicitly bind it before glBufferData()
	GL3_BindVBO(vbo2D);
	glBufferData(GL_ARRAY_BUFFER, sizeof(gl3_drawVert2D) * numVtx, vtxBuf.p, GL_STREAM_DRAW);

	GL3_BindEBO(ebo2D);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, da_count(idxBuf) * sizeof(GLushort), idxBuf.p, GL_STREAM_DRAW);
	glDrawElements(GL_TRIANGLES, da_count(idxBuf), GL_UNSIGNED_SHORT, NULL);

	++gl3_numBufferVtxData;
	++gl3_num2Ddraws;

	lastBatchTexture = 0;
	da_clear(vtxBuf);
	da_clear(idxBuf);
}

static void
drawTexturedRectangle(GLuint texNum, float x, float y, float w, float h,
	float sl, float tl, float sh, float th)
{
	/*
	 *  x,y+h      x+w,y+h
	 * sl,th--------sh,th
	 *  |             |
	 *  |             |
	 *  |             |
	 * sl,tl--------sh,tl
	 *  x,y        x+w,y
	 */

	if ((lastBatchTexture != 0 && texNum != lastBatchTexture) || da_count(vtxBuf) + 4 > UINT16_MAX)
	{
		GL3_DrawCurrent2Dbatch();
	}

	lastBatchTexture = texNum;

	GLushort firstIdx = da_count(vtxBuf);

	gl3_drawVert2D *addVtx = da_addn_uninit(vtxBuf, 4);
	//                            X,   Y,   S,  T
	addVtx[0] = (gl3_drawVert2D){x, y + h, sl, th};
	addVtx[1] = (gl3_drawVert2D){x, y, sl, tl};
	addVtx[2] = (gl3_drawVert2D){x + w, y + h, sh, th};
	addVtx[3] = (gl3_drawVert2D){x + w, y, sh, tl};

	GLushort *addIdx = da_addn_uninit(idxBuf, 6);
	addIdx[0] = firstIdx; // first triangle of rectangle
	addIdx[1] = firstIdx + 1;
	addIdx[2] = firstIdx + 2;
	addIdx[3] = firstIdx + 1; // second triangle
	addIdx[4] = firstIdx + 3;
	addIdx[5] = firstIdx + 2;
}

// bind the texture before calling this
static void
drawTexturedRectangleNow(float x, float y, float w, float h,
	float sl, float tl, float sh, float th)
{
	/*
	 *  x,y+h      x+w,y+h
	 * sl,th--------sh,th
	 *  |             |
	 *  |             |
	 *  |             |
	 * sl,tl--------sh,tl
	 *  x,y        x+w,y
	 */

	// in case some batched 2D draws are outstanding, draw them now
	// to preserve draw order
	GL3_DrawCurrent2Dbatch();

	gl3_drawVert2D vBuf[4] = {
		//    X,   Y,   S,  T
		{x, y + h, sl, th},
		{x, y, sl, tl},
		{x + w, y + h, sh, th},
		{x + w, y, sh, tl}};

	GL3_BindVAO(vao2D);

	// Note: while vao2D "remembers" its vbo for drawing, binding the vao does *not*
	//       implicitly bind the vbo, so I need to explicitly bind it before glBufferData()
	GL3_BindVBO(vbo2D);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vBuf), vBuf, GL_STREAM_DRAW);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	++gl3_numBufferVtxData;
	++gl3_num2Ddraws;

	// glMultiDrawArrays(mode, first, count, drawcount) ??
}

/*
 * Draws one 8*8 graphics character with 0 being transparent.
 * It can be clipped to the top of the screen to allow the console to be
 * smoothly scrolled off.
 */
void
GL3_Draw_CharScaled(int x, int y, int num, float scale)
{
	int row, col;
	float frow, fcol, size, scaledSize;

	num &= 255;

	if ((num & 127) == 32)
	{
		return; /* space */
	}

	/* optech2: with a TrueType font, its letters, digits and signs (the
	   bitmap font keeps the special characters) */
	if (R_FontActive() && (num & 127) > 32 && (num & 127) < 127)
	{
		const char text[2] = {(char)(num & 127), '\0'};

		GL3_Draw_StringScaled(x, y, scale, (num & 128) != 0, text);
		return;
	}

	if (y <= -8)
	{
		return; /* totally off screen */
	}

	row = num >> 4;
	col = num & 15;

	frow = row * 0.0625;
	fcol = col * 0.0625;
	size = 0.0625;

	scaledSize = 8 * scale;

	if (draw_chars->scrap)
	{
		GL3_Scrap_Upload();
	}

	drawTexturedRectangle(draw_chars->texnum, x, y, scaledSize, scaledSize,
		draw_chars->sl + fcol * (draw_chars->sh - draw_chars->sl),
		draw_chars->tl + frow * (draw_chars->th - draw_chars->tl),
		draw_chars->sl + (fcol + size) * (draw_chars->sh - draw_chars->sl),
		draw_chars->tl + (frow + size) * (draw_chars->th - draw_chars->tl));
}

/* optech2: one glyph of the scalable font, its box at the pen */
static void
GL3_Draw_Glyph(float x, float y, float scale, const r_fontglyph_t *glyph)
{
	const gl3image_t *page = (const gl3image_t *)glyph->image;
	float s0 = glyph->s0, t0 = glyph->t0, s1 = glyph->s1, t1 = glyph->t1;

	if (glyph->x1 <= glyph->x0)
	{
		return; /* a space */
	}

	if (page->scrap)
	{
		/* the page is packed in the scrap atlas: map into its part */
		s0 = page->sl + glyph->s0 * (page->sh - page->sl);
		s1 = page->sl + glyph->s1 * (page->sh - page->sl);
		t0 = page->tl + glyph->t0 * (page->th - page->tl);
		t1 = page->tl + glyph->t1 * (page->th - page->tl);
	}

	drawTexturedRectangle(page->texnum, x + glyph->x0 * scale, y + glyph->y0 * scale,
		(glyph->x1 - glyph->x0) * scale, (glyph->y1 - glyph->y0) * scale, s0, t0, s1, t1);
}

void
GL3_Draw_StringScaled(int start_x, int y, float scale, qboolean alt, const char *message)
{
	/* optech2: UTF-8 text in the scalable font, glyphs made at the size they're
	   drawn at; bytes that aren't UTF-8 are Quake's own glyphs. The pen moves by
	   each glyph's width, kept in a float so fractional widths don't round off */
	const float column = R_FontActive() ? R_FontAdvance() : 8.0f;
	float x = start_x;

	while (*message)
	{
		unsigned value = R_NextTextCode(&message);
		qboolean value_alt = alt;
		r_fontglyph_t glyph;

		if (value & R_FONT_LEGACY)
		{
			/* the high bit is Quake's alternate (green) text */
			value &= 255;
			value_alt = alt ^ ((value & 128) != 0);

			if (!R_FontActive() || (value & 127) <= 32 || (value & 127) >= 127)
			{
				GL3_Draw_CharScaled((int)x, y, value ^ (alt ? 128 : 0), scale);
				x += column * scale;
				continue;
			}

			value &= 127;
		}

		if (R_FontGlyph(value, scale, value_alt, &glyph))
		{
			GL3_Draw_Glyph(x, (float)y, scale, &glyph);
			x += glyph.advance * scale;
		}
		else if (value != ' ' && value < 128)
		{
			/* no font has it, or Quake's own glyphs 1-31 (bars, arrows): the bitmap font */
			int xor = (value_alt && draw_chars_has_alt) ? 0x80 : 0;

			GL3_Draw_CharScaled((int)x, y, value ^ xor, scale);
			x += column * scale;
		}
		else
		{
			x += column * scale; /* a character no font has */
		}
	}
}

/* optech2: a string in a color, through the tinting shader */
void
GL3_Draw_StringScaledCol(int x, int y, float scale, const vec3_t color, const char *message)
{
	GL3_DrawCurrent2Dbatch();

	gl3state.uniCommonData.color = HMM_Vec4(color[0], color[1], color[2], 1.0f);
	GL3_UpdateUBOCommon();
	batch_tinted = true;

	GL3_Draw_StringScaled(x, y, scale, false, message);
	GL3_DrawCurrent2Dbatch();

	batch_tinted = false;
	gl3state.uniCommonData.color = HMM_Vec4(1, 1, 1, 1);
	GL3_UpdateUBOCommon();
}

gl3image_t *
GL3_Draw_FindPic(const char *name)
{
	return R_FindPic(name, (findimage_t)GL3_FindImage);
}

void
GL3_Draw_GetPicSize(int *w, int *h, const char *pic)
{
	const gl3image_t *gl;

	gl = R_FindPic(pic, (findimage_t)GL3_FindImage);

	if (!gl)
	{
		*w = *h = -1;
		return;
	}

	*w = gl->width;
	*h = gl->height;
}

void
GL3_Draw_StretchPic(int x, int y, int w, int h, const char *pic)
{
	const gl3image_t *gl;

	gl = R_FindPic(pic, (findimage_t)GL3_FindImage);

	if (!gl)
	{
		if (!R_PicIgnored(pic))
		{
			Com_Printf("%s(): Can't find pic: %s\n", __func__, pic);
		}
		return;
	}

	if (gl->scrap)
	{
		/* Upload any pending scrap textures before rendering 2D elements */
		GL3_Scrap_Upload();
	}

	drawTexturedRectangle(gl->texnum, x, y, w, h, gl->sl, gl->tl, gl->sh, gl->th);
}

void
GL3_Draw_PicScaled(int x, int y, const char *pic, float factor, const char *alttext)
{
	const gl3image_t *gl;

	gl = R_FindPic(pic, (findimage_t)GL3_FindImage);
	if (!gl)
	{
		if (alttext && alttext[0])
		{
			/* Show alttext if provided */
			GL3_Draw_StringScaled(x, y, factor, false, alttext);
			return;
		}

		if (!R_PicIgnored(pic))
		{
			Com_Printf("%s(): Can't find pic: %s\n", __func__, pic);
		}
		return;
	}

	if (gl->scrap)
	{
		/* Upload any pending scrap textures before rendering 2D elements */
		GL3_Scrap_Upload();
	}

	drawTexturedRectangle(gl->texnum, x, y, gl->width * factor, gl->height * factor,
		gl->sl, gl->tl, gl->sh, gl->th);
}

void
GL3_Draw_PicScaledCol(int x, int y, const char *pic, float factor, const vec3_t color,
	const char *alttext)
{
	const gl3image_t *gl;

	gl = R_FindPic(pic, (findimage_t)GL3_FindImage);
	if (!gl)
	{
		if (alttext && alttext[0])
		{
			/* Show alttext if provided */
			GL3_Draw_StringScaled(x, y, factor, false, alttext);
			return;
		}

		if (!R_PicIgnored(pic))
		{
			Com_Printf("%s(): Can't find pic: %s\n", __func__, pic);
		}
		return;
	}

	if (gl->scrap)
	{
		/* Upload any pending scrap textures before rendering 2D elements */
		GL3_Scrap_Upload();
	}

	gl3state.uniCommonData.color = HMM_Vec4(color[0], color[1], color[2], 1.0f);
	GL3_UpdateUBOCommon();

	GL3_UseProgram(gl3state.si2Dtinted.shaderProgram);
	GL3_Bind(gl->texnum);

	// NOTE: this function (and this shader) are only used for the crosshair
	//       so use the simple immediate (unbatched) draw function
	drawTexturedRectangleNow(x, y, gl->width * factor, gl->height * factor, gl->sl, gl->tl, gl->sh, gl->th);

	gl3state.uniCommonData.color = HMM_Vec4(1, 1, 1, 1);
	GL3_UpdateUBOCommon();
}

/*
 * This repeats a 64*64 tile graphic to fill
 * the screen around a sized down
 * refresh window.
 */
void
GL3_Draw_TileClear(int x, int y, int w, int h, const char *pic)
{
	const gl3image_t *image;
	int x2;

	if (w <= 0 || h <= 0)
	{
		return;
	}

	image = R_FindPic(pic, (findimage_t)GL3_FindImage);
	if (!image)
	{
		if (!R_PicIgnored(pic))
		{
			Com_Printf("%s(): Can't find pic: %s\n", __func__, pic);
		}
		return;
	}

	if (image->scrap)
	{
		/* Upload any pending scrap textures before rendering 2D elements */
		GL3_Scrap_Upload();
	}

	for (x2 = 0; x2 < w; x2 += image->width)
	{
		int tile_w, y2;
		float tile_sh;

		tile_w = (x2 + image->width > w) ? (w - x2) : image->width;
		tile_sh = image->sl +
				  (image->sh - image->sl) * ((float)tile_w / image->width);

		for (y2 = 0; y2 < h; y2 += image->height)
		{
			float tile_th;
			int tile_h;

			tile_h = (y2 + image->height > h) ? (h - y2) : image->height;
			tile_th = image->tl +
					  (image->th - image->tl) * ((float)tile_h / image->height);

			drawTexturedRectangle(image->texnum, x + x2, y + y2,
				tile_w,
				tile_h,
				image->sl, image->tl,
				tile_sh, tile_th);
		}
	}
}

/* draw a fullscreen quad using the existing vao2D/vbo2D */
static void
GL3_DrawFullscreenQuadFromArray(const GLfloat fsQuad[16])
{
	GL3_BindVAO(vao2D);
	GL3_BindVBO(vbo2D);
	glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat) * 16, fsQuad, GL_STREAM_DRAW);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	GL3_BindVAO(0);
}

/*
 * Apply a simple bloom effect
 *
 * Returns: GLuint of the composite bloom texture.
 * Caller must delete the returned texture when done.
 */
static GLuint
GL3_ApplyBloomPass(GLuint sceneTex, int w, int h)
{
	GLint locTex, locDir;

	int downscale = 2;
	int bw = (w / downscale) > 0 ? (w / downscale) : 1;
	int bh = (h / downscale) > 0 ? (h / downscale) : 1;

	/* create FBOs + textures */
	GLuint fboBright = 0, fboPing = 0, fboComp = 0;
	GLuint texBright = 0, texPing = 0, texComp = 0;

	glGenFramebuffers(1, &fboBright);
	glGenFramebuffers(1, &fboPing);
	glGenFramebuffers(1, &fboComp);

	glGenTextures(1, &texBright);
	glGenTextures(1, &texPing);
	glGenTextures(1, &texComp);

	GLenum internalFmt = gl3_tex_solid_format;
	GLenum fmt = GL_RGBA;
	GLenum type = GL_UNSIGNED_BYTE;

	/* texBright */
	GL3_SelectTMU(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texBright);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFmt, bw, bh, 0, fmt, type, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	/* texPing */
	glBindTexture(GL_TEXTURE_2D, texPing);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFmt, bw, bh, 0, fmt, type, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	/* texComp */
	glBindTexture(GL_TEXTURE_2D, texComp);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFmt, w, h, 0, fmt, type, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	/* attach textures to FBOs */
	glBindFramebuffer(GL_FRAMEBUFFER, fboBright);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texBright, 0);

	glBindFramebuffer(GL_FRAMEBUFFER, fboPing);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texPing, 0);

	glBindFramebuffer(GL_FRAMEBUFFER, fboComp);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texComp, 0);

	/* check completeness */
	GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);

	glBindFramebuffer(GL_FRAMEBUFFER, fboBright);
	glBindFramebuffer(GL_FRAMEBUFFER, fboPing);
	glBindFramebuffer(GL_FRAMEBUFFER, fboComp);

	if (status != GL_FRAMEBUFFER_COMPLETE)
	{
		goto fail;
	}

	/* save old viewport */
	glGetIntegerv(GL_VIEWPORT, oldViewPort);

	/* fullscreen quads for downsampled and full sizes (X,Y,S,T) */
	GLfloat fsQuadDown[16] = {
		-1.0f, 1.0f, 0.0f, 1.0f,
		-1.0f, -1.0f, 0.0f, 0.0f,
		1.0f, 1.0f, 1.0f, 1.0f,
		1.0f, -1.0f, 1.0f, 0.0f};
	GLfloat fsQuadFull[16] = {
		0.0f, (GLfloat)h, 0.0f, 0.0f, // Bottom-Left of Screen -> Bottom-Left of Texture
		0.0f, 0.0f, 0.0f, 1.0f, // Top-Left of Screen    -> Top-Left of Texture
		(GLfloat)w, (GLfloat)h, 1.0f, 0.0f, // Bottom-Right of Screen -> Bottom-Right of Texture
		(GLfloat)w, 0.0f, 1.0f, 1.0f // Top-Right of Screen    -> Top-Right of Texture
	};

	/* Bright pass */
	glBindFramebuffer(GL_FRAMEBUFFER, fboBright);
	glViewport(0, 0, bw, bh);
	glClear(GL_COLOR_BUFFER_BIT);

	GL3_UseProgram(gl3state.si2DbloomBright.shaderProgram);

	GL3_SelectTMU(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, sceneTex);
	locTex = glGetUniformLocation(gl3state.si2DbloomBright.shaderProgram, "tex");

	if (locTex != -1)
	{
		glUniform1i(locTex, 0);
	}

	/* playable default value */
	GLint locThreshold = glGetUniformLocation(gl3state.si2DbloomBright.shaderProgram, "threshold");
	if (locThreshold != -1)
	{
		float threshold = 0.75f;

		glUniform1f(locThreshold, threshold);
	}

	GL3_DrawFullscreenQuadFromArray(fsQuadDown);
	glBindTexture(GL_TEXTURE_2D, 0);

	/* blur pass */
	locTex = glGetUniformLocation(gl3state.si2DbloomBlur.shaderProgram, "tex");
	locDir = glGetUniformLocation(gl3state.si2DbloomBlur.shaderProgram, "dir");

	glBindFramebuffer(GL_FRAMEBUFFER, fboPing);
	glViewport(0, 0, bw, bh);
	glClear(GL_COLOR_BUFFER_BIT);

	GL3_UseProgram(gl3state.si2DbloomBlur.shaderProgram);
	GL3_SelectTMU(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texBright);

	if (locTex != -1)
	{
		glUniform1i(locTex, 0);
	}

	if (locDir != -1)
	{
		glUniform2f(locDir, 1.0f / (float)bw, 0.0f);
	}

	GL3_DrawFullscreenQuadFromArray(fsQuadDown);
	glBindTexture(GL_TEXTURE_2D, 0);

	/* vertical blur */
	glBindFramebuffer(GL_FRAMEBUFFER, fboBright);
	glViewport(0, 0, bw, bh);
	glClear(GL_COLOR_BUFFER_BIT);

	GL3_UseProgram(gl3state.si2DbloomBlur.shaderProgram);
	GL3_SelectTMU(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texPing);

	if (locTex != -1)
	{
		glUniform1i(locTex, 0);
	}

	if (locDir != -1)
	{
		glUniform2f(locDir, 0.0f, 1.0f / (float)bh);
	}

	GL3_DrawFullscreenQuadFromArray(fsQuadDown);
	glBindTexture(GL_TEXTURE_2D, 0);

	/* composite pass*/
	glBindFramebuffer(GL_FRAMEBUFFER, fboComp);
	glViewport(0, 0, w, h);
	glClear(GL_COLOR_BUFFER_BIT);

	/* render base scene */
	glDisable(GL_BLEND);
	GL3_UseProgram(gl3state.si2D.shaderProgram);
	GL3_SelectTMU(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, sceneTex);
	GL3_DrawFullscreenQuadFromArray(fsQuadFull);

	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);

	GL3_UpdateUBOCommon();

	GL3_UseProgram(gl3state.si2Dtinted.shaderProgram);
	GL3_SelectTMU(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texBright);
	GL3_DrawFullscreenQuadFromArray(fsQuadFull);

	/* restore engine blending */
	glDisable(GL_BLEND);
	/* optech2: and the blend function: 2D drawing after it (menu panels, fills) only enables
	   blending and was added on top (ONE, ONE), so translucent panels vanished */
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	gl3state.uniCommonData.color = HMM_Vec4(1.0f, 1.0f, 1.0f, 1.0f);
	GL3_UpdateUBOCommon();

	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(oldViewPort[0], oldViewPort[1], oldViewPort[2], oldViewPort[3]);

	/* cleanup */
	glDeleteFramebuffers(1, &fboBright);
	glDeleteFramebuffers(1, &fboPing);
	glDeleteFramebuffers(1, &fboComp);

	glDeleteTextures(1, &texPing);
	glDeleteTextures(1, &texBright);

	return texComp;

fail:
	if (fboBright)
	{
		glDeleteFramebuffers(1, &fboBright);
	}

	if (fboPing)
	{
		glDeleteFramebuffers(1, &fboPing);
	}

	if (fboComp)
	{
		glDeleteFramebuffers(1, &fboComp);
	}

	if (texBright)
	{
		glDeleteTextures(1, &texBright);
	}

	if (texPing)
	{
		glDeleteTextures(1, &texPing);
	}

	if (texComp)
	{
		glDeleteTextures(1, &texComp);
	}

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return 0;
}

/*
 * optech2: render scale and AMD FidelityFX Super Resolution 1 (M3).
 * The 3D view is drawn into the postprocess FBO at r_renderscale of its size;
 * EASU upscales it into a full size buffer, RCAS sharpens it (r_sharpen) on
 * the way to the screen, adding the screen blend as the postprocess shader did.
 * FSR's GLSL needs GLSL 3.30; without it the old linear stretch is used.
 */
float
GL3_RenderScale(void)
{
	const float scale = r_renderscale->value;

	/* above 1 (up to 2) the view is drawn bigger and filtered down: supersampling */
	return (scale < 0.25f) ? 0.25f : (scale > 2.0f) ? 2.0f
													: scale;
}

static float
GL3_SharpenStops(void)
{
	const float sharpen = r_sharpen->value;

	if (sharpen <= 0.0f)
	{
		return -1.0f;
	}

	return (sharpen >= 1.0f) ? 0.0f : (1.0f - sharpen) * 2.0f;
}

static qboolean
GL3_FsrSupported(void)
{
	return (gl3config.major_version > 3) || ((gl3config.major_version == 3) && (gl3config.minor_version >= 3));
}

qboolean
GL3_WantsScaledView(void)
{
	return (GL3_RenderScale() != 1.0f) || ((GL3_SharpenStops() >= 0.0f) && GL3_FsrSupported());
}

static const char *fsrVertexSrc =
	"out vec2 passTexCoord;\n"
	"void main()\n"
	"{\n"
	"	vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
	"	passTexCoord = p;\n"
	"	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
	"}\n";

static const char *fsrEasuHead =
	"#define A_GPU 1\n#define A_GLSL 1\n";
static const char *fsrEasuGlue =
	"#define FSR_EASU_F 1\n"
	"uniform sampler2D tex;\n"
	"uniform vec2 inputSize;\n"
	"uniform vec2 outputSize;\n"
	"out vec4 outColor;\n"
	"vec4 GatherChannel(vec2 p, int channel)\n"
	"{\n"
	"	ivec2 size = textureSize(tex, 0);\n"
	"	ivec2 base = clamp(ivec2(floor(p * vec2(size) - 0.5)), ivec2(0), size - ivec2(2));\n"
	"	return vec4(texelFetch(tex, base + ivec2(0, 1), 0)[channel], texelFetch(tex, base + ivec2(1, 1), 0)[channel],\n"
	"		texelFetch(tex, base + ivec2(1, 0), 0)[channel], texelFetch(tex, base, 0)[channel]);\n"
	"}\n"
	"AF4 FsrEasuRF(AF2 p) { return GatherChannel(p, 0); }\n"
	"AF4 FsrEasuGF(AF2 p) { return GatherChannel(p, 1); }\n"
	"AF4 FsrEasuBF(AF2 p) { return GatherChannel(p, 2); }\n";
static const char *fsrEasuMain =
	"void main()\n"
	"{\n"
	"	AU4 con0, con1, con2, con3;\n"
	"	AF3 color;\n"
	"	FsrEasuCon(con0, con1, con2, con3, inputSize.x, inputSize.y, inputSize.x, inputSize.y, outputSize.x, outputSize.y);\n"
	"	FsrEasuF(color, AU2(gl_FragCoord.xy), con0, con1, con2, con3);\n"
	"	outColor = vec4(color, 1.0);\n"
	"}\n";
static const char *fsrRcasGlue =
	"#define FSR_RCAS_F 1\n"
	"uniform sampler2D tex;\n"
	"uniform float sharpenStops;\n"
	"uniform vec2 origin;\n"
	"uniform vec4 v_blend;\n"
	"out vec4 outColor;\n"
	"AF4 FsrRcasLoadF(ASU2 p) { return texelFetch(tex, clamp(ivec2(p), ivec2(0), textureSize(tex, 0) - ivec2(1)), 0); }\n"
	"void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b) {}\n";
static const char *fsrRcasMain =
	"void main()\n"
	"{\n"
	"	AU4 con;\n"
	"	AF3 color;\n"
	"	FsrRcasCon(con, sharpenStops);\n"
	"	FsrRcasF(color.r, color.g, color.b, AU2(gl_FragCoord.xy - origin), con);\n"
	"	color = v_blend.a * v_blend.rgb + (1.0 - v_blend.a) * color;\n"
	"	outColor = vec4(color, 1.0);\n"
	"}\n";

/* a program from the shared vertex shader and FSR around the given glue and main */
static GLuint
GL3_FsrProgram(const char *glue, const char *mainSrc)
{
	size_t size = strlen(fsrEasuHead) + strlen(gl3_fsr1_ffx_a) + strlen(glue) + strlen(gl3_fsr1_ffx_fsr1) +
				  strlen(mainSrc) + 1;
	char *fragment = malloc(size);
	GLuint shaders[2], program;
	GLint linked = 0;

	if (!fragment)
	{
		return 0;
	}

	snprintf(fragment, size, "%s%s%s%s%s", fsrEasuHead, gl3_fsr1_ffx_a, glue, gl3_fsr1_ffx_fsr1, mainSrc);
	shaders[0] = glCreateShader(GL_VERTEX_SHADER);
	shaders[1] = glCreateShader(GL_FRAGMENT_SHADER);

	{
		/* the driver's own GLSL version (as the other shaders); FSR packs halves
		   (packHalf2x16, GLSL 4.20), which older 3.3+ drivers have as an extension */
		const qboolean packing = (gl3config.major_version > 4) ||
								 ((gl3config.major_version == 4) && (gl3config.minor_version >= 2));
		char version[96];
		const char *vertexSources[2] = {version, fsrVertexSrc};
		const char *fragmentSources[2] = {version, fragment};

		snprintf(version, sizeof(version), "%s%s",
			glshader_version(gl3config.major_version, gl3config.minor_version),
			packing ? "" : "#extension GL_ARB_shading_language_packing : enable\n");
		GLint ok;

		glShaderSource(shaders[0], 2, vertexSources, NULL);
		glCompileShader(shaders[0]);
		glShaderSource(shaders[1], 2, fragmentSources, NULL);
		glCompileShader(shaders[1]);
		glGetShaderiv(shaders[1], GL_COMPILE_STATUS, &ok);

		if (!ok)
		{
			char log[1024];

			glGetShaderInfoLog(shaders[1], sizeof(log), NULL, log);
			Com_Printf("GL3: FSR 1 shader failed: %s\n", log);
		}
	}

	free(fragment);
	program = glCreateProgram();
	glAttachShader(program, shaders[0]);
	glAttachShader(program, shaders[1]);
	glLinkProgram(program);
	glDeleteShader(shaders[0]);
	glDeleteShader(shaders[1]);
	glGetProgramiv(program, GL_LINK_STATUS, &linked);

	if (!linked)
	{
		glDeleteProgram(program);
		return 0;
	}

	return program;
}

/* builds FSR's programs once; false when this GL can't run them */
static qboolean
GL3_FsrReady(void)
{
	if (!gl3state.fsrTried)
	{
		gl3state.fsrTried = true;

		if (GL3_FsrSupported())
		{
			gl3state.fsrEasuProgram = GL3_FsrProgram(fsrEasuGlue, fsrEasuMain);
			gl3state.fsrRcasProgram = GL3_FsrProgram(fsrRcasGlue, fsrRcasMain);
			glGenVertexArrays(1, &gl3state.fsrVAO);
		}

		if (!gl3state.fsrEasuProgram || !gl3state.fsrRcasProgram)
		{
			Com_Printf("GL3: AMD FSR 1 unavailable (needs OpenGL 3.3), using a plain stretch\n");
		}
	}

	return gl3state.fsrEasuProgram && gl3state.fsrRcasProgram;
}

void
GL3_ShutdownFsr(void)
{
	if (gl3state.fsrEasuProgram)
	{
		glDeleteProgram(gl3state.fsrEasuProgram);
	}

	if (gl3state.fsrRcasProgram)
	{
		glDeleteProgram(gl3state.fsrRcasProgram);
	}

	if (gl3state.fsrVAO)
	{
		glDeleteVertexArrays(1, &gl3state.fsrVAO);
	}

	if (gl3state.fsrOutlineProgram)
	{
		glDeleteProgram(gl3state.fsrOutlineProgram);
		gl3state.fsrOutlineProgram = 0;
	}

	if (gl3state.fsrFBO)
	{
		glDeleteFramebuffers(1, &gl3state.fsrFBO);
	}

	if (gl3state.fsrTex)
	{
		glDeleteTextures(1, &gl3state.fsrTex);
	}

	gl3state.fsrEasuProgram = gl3state.fsrRcasProgram = gl3state.fsrVAO = 0;
	gl3state.fsrFBO = gl3state.fsrTex = 0;
	gl3state.fsrTexWidth = gl3state.fsrTexHeight = 0;
	gl3state.fsrTried = false;
}

/* draws a full viewport triangle with the bound FSR program, leaving the
   tracked GL state as the 2D code expects it */
static void
GL3_FsrDraw(GLuint program)
{
	GL3_UseProgram(program);
	GL3_BindVAO(gl3state.fsrVAO);
	glDisable(GL_BLEND);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glEnable(GL_BLEND);
}

/* EASU: sceneTex (inW x inH) upscaled into the full size buffer (w x h) */
static qboolean
GL3_FsrEasu(GLuint sceneTex, int inW, int inH, int w, int h)
{
	if (!gl3state.fsrFBO)
	{
		glGenFramebuffers(1, &gl3state.fsrFBO);
		glGenTextures(1, &gl3state.fsrTex);
	}

	glBindFramebuffer(GL_FRAMEBUFFER, gl3state.fsrFBO);

	if ((gl3state.fsrTexWidth != w) || (gl3state.fsrTexHeight != h))
	{
		GL3_Bind(gl3state.fsrTex);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gl3state.fsrTex, 0);

		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			gl3state.fsrTexWidth = gl3state.fsrTexHeight = 0;
			return false;
		}

		gl3state.fsrTexWidth = w;
		gl3state.fsrTexHeight = h;
	}

	glViewport(0, 0, w, h);
	GL3_Bind(sceneTex);
	GL3_UseProgram(gl3state.fsrEasuProgram);
	glUniform2f(glGetUniformLocation(gl3state.fsrEasuProgram, "inputSize"), (float)inW, (float)inH);
	glUniform2f(glGetUniformLocation(gl3state.fsrEasuProgram, "outputSize"), (float)w, (float)h);
	GL3_FsrDraw(gl3state.fsrEasuProgram);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, vid.width, vid.height);
	return true;
}

/* RCAS: tex (w x h) sharpened onto the screen at x, y (2D coordinates) */
static void
GL3_FsrRcas(GLuint tex, int x, int y, int w, int h, const float v_blend[4])
{
	const int screenY = vid.height - (y + h); /* GL counts from the bottom */

	glViewport(x, screenY, w, h);
	GL3_Bind(tex);
	GL3_UseProgram(gl3state.fsrRcasProgram);
	glUniform1f(glGetUniformLocation(gl3state.fsrRcasProgram, "sharpenStops"), GL3_SharpenStops());
	glUniform2f(glGetUniformLocation(gl3state.fsrRcasProgram, "origin"), (float)x, (float)screenY);
	glUniform4fv(glGetUniformLocation(gl3state.fsrRcasProgram, "v_blend"), 1, v_blend);
	GL3_FsrDraw(gl3state.fsrRcasProgram);
	glViewport(0, 0, vid.width, vid.height);
}

/* optech2: cel shading outlines on OpenGL 3, blended over the world once it
   is on screen, in the ink colour. Silhouettes: 1/distance bends hard (it
   changes linearly across a flat surface, so its second difference is zero
   there). Corners: the slope of 1/distance differs on either side, which a
   flat surface never does from any angle. A wobble samples the edges a
   little off, by noise that turns with the view (R_CelStyle). */
static const char *celOutlineSrc =
	"uniform sampler2D depthTex;\n"
	"uniform vec2 origin;\n"
	"uniform vec2 toScene;\n"
	"uniform vec2 targetToScreen;\n" /* optech2: target pixels to screen pixels (drawn into the scene image: below 1 at 2x) */
	"uniform float zNear;\n"
	"uniform float zFar;\n"
	"uniform vec4 ink;\n"
	"uniform vec4 widths;\n"
	"uniform vec4 anchor;\n"
	"out vec4 outColor;\n"
	"float InverseDistance(ivec2 p)\n"
	"{\n"
	"	ivec2 size = textureSize(depthTex, 0);\n"
	"	float d = texelFetch(depthTex, clamp(p, ivec2(0), size - ivec2(1)), 0).r;\n"
	"	float ndc = d * 2.0 - 1.0;\n"
	"	return (zFar + zNear - ndc * (zFar - zNear)) / (2.0 * zNear * zFar);\n"
	"}\n"
	"float CelHash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }\n"
	"float CelNoise(vec2 p)\n"
	"{\n"
	"	vec2 cell = floor(p), f = fract(p);\n"
	"	f = f * f * (3.0 - 2.0 * f);\n"
	"	return mix(mix(CelHash(cell), CelHash(cell + vec2(1.0, 0.0)), f.x),\n"
	"		mix(CelHash(cell + vec2(0.0, 1.0)), CelHash(cell + vec2(1.0, 1.0)), f.x), f.y);\n"
	"}\n"
	"float CelCorner(ivec2 p, int r, float c, out float bend)\n"
	"{\n"
	"	float left = InverseDistance(p - ivec2(r, 0)), right = InverseDistance(p + ivec2(r, 0));\n"
	"	float down = InverseDistance(p - ivec2(0, r)), up = InverseDistance(p + ivec2(0, r));\n"
	"	float flatSlope = 0.002 * c * float(r);\n"
	"	float across = abs((right - c) - (c - left)) / (abs(right - c) + abs(c - left) + flatSlope);\n"
	"	float upDown = abs((up - c) - (c - down)) / (abs(up - c) + abs(c - down) + flatSlope);\n"
	"	bend = abs(left + right + up + down - 4.0 * c) / max(c, 1e-6);\n"
	"	return max(across, upDown);\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	vec2 screen = (gl_FragCoord.xy - origin) * targetToScreen;\n"
	"	float lines = 0.0, bend;\n"
	"	if (widths.z > 0.0)\n"
	"	{\n"
	"		vec2 q = (screen + anchor.xy) / widths.w;\n"
	"		screen += (vec2(CelNoise(q), CelNoise(q + vec2(37.2, 11.7))) * 2.0 - 1.0) * widths.z;\n"
	"	}\n"
	"	ivec2 p = ivec2(screen * toScene);\n"
	"	float c = InverseDistance(p);\n"
	"	if (widths.x > 0.0)\n"
	"	{\n"
	"		float corner = CelCorner(p, max(1, int(round(widths.x * toScene.x))), c, bend);\n"
	"		lines = smoothstep(0.35, 0.6, corner) * smoothstep(0.04, 0.12, bend);\n"
	"	}\n"
	"	if (widths.y > 0.0)\n"
	"	{\n"
	"		lines = max(lines, smoothstep(0.35, 0.6, CelCorner(p, max(1, int(round(widths.y * toScene.x))), c, bend)));\n"
	"	}\n"
	"	outColor = vec4(ink.rgb, lines);\n"
	"}\n";

float
GL3_CelOutlineWidth(void)
{
	/* optech2: on when any lines are: silhouettes or corners */
	return (r_celshading->value && ((r_cel_outline->value > 0.0f) || (r_cel_creases->value > 0.0f))) ? 1.0f : 0.0f;
}

static GLuint
GL3_CelProgram(void)
{
	const char *version = glshader_version(gl3config.major_version, gl3config.minor_version);
	const char *vertexSources[2] = {version, fsrVertexSrc};
	const char *fragmentSources[2] = {version, celOutlineSrc};
	GLuint vertex = glCreateShader(GL_VERTEX_SHADER), fragment = glCreateShader(GL_FRAGMENT_SHADER);
	GLuint program;
	GLint linked = 0;

	glShaderSource(vertex, 2, vertexSources, NULL);
	glCompileShader(vertex);
	glShaderSource(fragment, 2, fragmentSources, NULL);
	glCompileShader(fragment);
	program = glCreateProgram();
	glAttachShader(program, vertex);
	glAttachShader(program, fragment);
	glLinkProgram(program);
	glDeleteShader(vertex);
	glDeleteShader(fragment);
	glGetProgramiv(program, GL_LINK_STATUS, &linked);

	if (!linked)
	{
		Com_Printf("GL3: the cel shading outline shader failed\n");
		glDeleteProgram(program);
		return 0;
	}

	return program;
}

/* the outlines over the view at x, y (2D coordinates), read from the FBO's
   depth (sceneW x sceneH, the render scale). intoScene: drawn into the FBO's
   colour instead (before SMAA smooths it), at scene size */
static void
GL3_DrawCelOutline(int x, int y, int w, int h, int sceneW, int sceneH, qboolean intoScene)
{
	const float width = GL3_CelOutlineWidth();
	const int screenY = intoScene ? 0 : vid.height - (y + h);
	const int targetX = intoScene ? 0 : x;
	const int targetW = intoScene ? sceneW : w;
	const int targetH = intoScene ? sceneH : h;
	GLuint program;

	if ((width <= 0.0f) || !gl3state.ppFBdepthTex || (r_newrefdef.rdflags & RDF_NOWORLDMODEL))
	{
		return;
	}

	if (!gl3state.fsrOutlineProgram)
	{
		gl3state.fsrOutlineProgram = GL3_CelProgram();

		if (!gl3state.fsrOutlineProgram)
		{
			return;
		}
	}

	if (!gl3state.fsrVAO)
	{
		glGenVertexArrays(1, &gl3state.fsrVAO);
	}

	program = gl3state.fsrOutlineProgram;
	if (intoScene)
	{
		/* the depth can't stay attached while it is read */
		glBindFramebuffer(GL_FRAMEBUFFER, gl3state.ppFBO);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
	}

	glViewport(targetX, screenY, targetW, targetH);
	GL3_Bind(gl3state.ppFBdepthTex);
	GL3_UseProgram(program);
	glUniform2f(glGetUniformLocation(program, "origin"), (float)targetX, (float)screenY);
	glUniform2f(glGetUniformLocation(program, "toScene"), (float)sceneW / w, (float)sceneH / h);
	glUniform2f(glGetUniformLocation(program, "targetToScreen"), (float)w / targetW, (float)h / targetH);
	glUniform1f(glGetUniformLocation(program, "zNear"), R_GetNearValue());
	glUniform1f(glGetUniformLocation(program, "zFar"), R_GetFarValue(r_worldmodel));
	{
		float style[12];

		R_CelStyle(&r_newrefdef, style);
		style[9] = -style[9]; /* GL counts screen rows from the bottom */
		glUniform4fv(glGetUniformLocation(program, "ink"), 1, &style[0]);
		glUniform4fv(glGetUniformLocation(program, "widths"), 1, &style[4]);
		glUniform4fv(glGetUniformLocation(program, "anchor"), 1, &style[8]);
	}
	GL3_BindVAO(gl3state.fsrVAO);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	if (intoScene)
	{
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, gl3state.ppFBdepthTex, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	glViewport(0, 0, vid.width, vid.height);
}

void
GL3_DrawFrameBufferObject(int x, int y, int w, int h, GLuint fboTexture, const float v_blend[4])
{
	GLuint finalTex = fboTexture;
	GLuint sceneTex;
	/* optech2: the FBO may hold a smaller view (r_renderscale) */
	const int sceneW = (gl3state.ppFBtexWidth > 0) ? gl3state.ppFBtexWidth : w;
	const int sceneH = (gl3state.ppFBtexHeight > 0) ? gl3state.ppFBtexHeight : h;
	qboolean scaled = (sceneW != w) || (sceneH != h);
	const qboolean bigger = (sceneW > w) || (sceneH > h); /* optech2: r_renderscale above 1 */
	/* optech2: with SMAA the outlines go into the scene first, so SMAA smooths them too */
	const qboolean outlineFirst = GL3_SmaaWanted();

	if (outlineFirst)
	{
		GL3_DrawCelOutline(x, y, w, h, sceneW, sceneH, true);
	}

	if (r_bloom && r_bloom->value)
	{
		GLuint bloom = GL3_ApplyBloomPass(fboTexture, sceneW, sceneH);
		if (bloom != 0)
		{
			finalTex = bloom;
		}
	}

	qboolean underwater = (r_newrefdef.rdflags & RDF_UNDERWATER) != 0;
	sceneTex = finalTex;

	/* optech2: AMD FSR 1 upscale and sharpening (not underwater: the warp moves every pixel) */
	const qboolean fsr = !underwater && GL3_FsrReady();
	qboolean smoothed = false;

	if (fsr && scaled && !bigger && r_upscaler->value && GL3_FsrEasu(sceneTex, sceneW, sceneH, w, h))
	{
		sceneTex = gl3state.fsrTex;
		scaled = false;
	}

	/* optech2: SMAA on the scene as it will be shown (after the upscale, before sharpening) */
	if (GL3_SmaaWanted())
	{
		const GLuint smaaTex = GL3_SmaaApply(sceneTex, scaled ? sceneW : w, scaled ? sceneH : h);

		smoothed = (smaaTex != sceneTex);
		sceneTex = smaaTex;
	}

	if (fsr)
	{
		if (!scaled && (GL3_SharpenStops() >= 0.0f))
		{
			GL3_FsrRcas(sceneTex, x, y, w, h, v_blend);

			if (!outlineFirst)
			{
				GL3_DrawCelOutline(x, y, w, h, sceneW, sceneH, false); /* optech2 */
			}

			if (finalTex != fboTexture)
			{
				glDeleteTextures(1, &finalTex);
			}

			return;
		}
	}

	gl3ShaderInfo_t *shader = underwater ? &gl3state.si2DpostProcessWater
										 : &gl3state.si2DpostProcess;

	/* select shader and bind scene texture */
	GL3_UseProgram(shader->shaderProgram);
	GL3_Bind(sceneTex);

	/* optech2: r_upscaler 0 stretches a smaller view with nearest pixels (the retro look);
	   a bigger one is filtered down linearly (at 2x: the average of each 2x2) */
	if ((sceneTex == fboTexture) || smoothed)
	{
		const GLint filter = (scaled && !bigger && !r_upscaler->value) ? GL_NEAREST : GL_LINEAR;

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
	}

	/* set shader uniforms if present */
	if (underwater && shader->uniLmScalesOrTime != -1)
	{
		glUniform1f(shader->uniLmScalesOrTime, r_newrefdef.time);
	}

	if (shader->uniVblend != -1)
	{
		glUniform4fv(shader->uniVblend, 1, v_blend);
	}

	drawTexturedRectangleNow(x, y, w, h, 0, 1, 1, 0);

	if (!outlineFirst)
	{
		GL3_DrawCelOutline(x, y, w, h, sceneW, sceneH, false); /* optech2 */
	}

	if (finalTex != fboTexture)
	{
		glDeleteTextures(1, &finalTex);
	}
}

/*
 * Fills a box of pixels with a single color
 */
void
GL3_Draw_Fill(int x, int y, int w, int h, int c)
{
	union
	{
		unsigned c;
		byte v[4];
	} color;
	size_t i;

	if ((unsigned)c > 255)
	{
		Com_Error(ERR_FATAL, "%s: bad color", __func__);
		return;
	}

	color.c = d_8to24table[c];

	// in case some batched 2D draws are outstanding, draw them now
	// to preserve draw order
	GL3_DrawCurrent2Dbatch();

	GLfloat vBuf[8] = {
		//  X,   Y
		x, y + h,
		x, y,
		x + w, y + h,
		x + w, y};

	for (i = 0; i < 3; ++i)
	{
		gl3state.uniCommonData.color.Elements[i] = color.v[i] * (1.0f / 255.0f);
	}

	gl3state.uniCommonData.color.A = 1.0f;

	GL3_UpdateUBOCommon();

	GL3_UseProgram(gl3state.si2Dcolor.shaderProgram);
	GL3_BindVAO(vao2Dcolor);

	GL3_BindVBO(vbo2D);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vBuf), vBuf, GL_STREAM_DRAW);

	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

	++gl3_numBufferVtxData;
	++gl3_num2Ddraws;
}

// in GL1 this is called R_Flash() (which just calls R_PolyBlend())
// now implemented in 2D mode and called after SetGL2D() because
// it's pretty similar to GL3_Draw_FadeScreen()
void
GL3_Draw_Flash(const float color[4], float x, float y, float w, float h)
{
	size_t i = 0;

	if (r_polyblend->value == 0)
	{
		return;
	}

	// in case some batched 2D draws are outstanding, draw them now
	// to preserve draw order
	GL3_DrawCurrent2Dbatch();

	GLfloat vBuf[8] = {
		//  X,   Y
		x, y + h,
		x, y,
		x + w, y + h,
		x + w, y};

	glEnable(GL_BLEND);

	for (i = 0; i < 4; ++i)
	{
		gl3state.uniCommonData.color.Elements[i] = color[i];
	}

	GL3_UpdateUBOCommon();

	GL3_UseProgram(gl3state.si2Dcolor.shaderProgram);

	GL3_BindVAO(vao2Dcolor);

	GL3_BindVBO(vbo2D);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vBuf), vBuf, GL_STREAM_DRAW);

	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

	++gl3_numBufferVtxData;
	++gl3_num2Ddraws;

	glDisable(GL_BLEND);
}

void
GL3_Draw_FadeScreen(void)
{
	float color[4] = {0, 0, 0, 0.6f};
	GL3_Draw_Flash(color, 0, 0, vid.width, vid.height);
}

/* optech2: a rectangle in a color, blended by its alpha */
void
GL3_Draw_FillColor(int x, int y, int w, int h, const float *rgba)
{
	GL3_Draw_Flash(rgba, x, y, w, h);
}

void
GL3_Draw_StretchRaw(int x, int y, int w, int h, int cols, int rows, const byte *data, int bits)
{
	GL3_Bind(0);

	static unsigned image32[320 * 240]; /* was 256 * 256, but we want a bit more space */

	unsigned *img = image32;

	if (bits == 32)
	{
		img = (unsigned *)data;
	}
	else
	{
		size_t i;

		if (cols * rows > 320 * 240)
		{
			/* in case there is a bigger video after all,
			 * malloc enough space to hold the frame */
			img = (unsigned *)malloc((size_t)cols * rows * sizeof(*img));
		}

		for (i = 0; i < rows; ++i)
		{
			size_t j, rowOffset;

			rowOffset = i * cols;

			for (j = 0; j < cols; ++j)
			{
				byte palIdx = data[rowOffset + j];
				img[rowOffset + j] = gl3_rawpalette[palIdx];
			}
		}
	}

	GL3_UseProgram(gl3state.si2D.shaderProgram);

	GLuint glTex;
	glGenTextures(1, &glTex);
	GL3_SelectTMU(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, glTex);

	glTexImage2D(GL_TEXTURE_2D, 0, gl3_tex_solid_format,
		cols, rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);

	if (img != image32 && img != (unsigned *)data)
	{
		free(img);
	}

	// Note: gl_filter_min could be GL_*_MIPMAP_* so we can't use it for min filter here (=> no mipmaps)
	//       but gl_filter_max (either GL_LINEAR or GL_NEAREST) should do the trick.
	GLint filter = (r_videos_unfiltered->value == 0) ? gl_filter_max : GL_NEAREST;
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);

	// NOTE: this is only used for videos and only called once per frame (or not at all)
	drawTexturedRectangleNow(x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f);

	glDeleteTextures(1, &glTex);

	GL3_Bind(0);
}

/*
 * Called at the end of the frame, after 2D (UI) rendering is done.
 * Does some internal housekeeping, then swaps the buffers
 * and shows the next frame.
 */
void
GL3_EndFrame(void)
{
	GL3_DrawCurrent2Dbatch();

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
		GL3_Draw_StringScaled(0, 8 * factor, factor, true, msg);
		Com_DPrintf("%s\n", msg);
		GL3_DrawCurrent2Dbatch();
	}

	GL3_CapturePendingScreenShot(); // optech2: must run before the swap
	GL3_SwapWindow();
}

/* optech2: the tool UI (the editor, Dear ImGui) */
static GLuint vaoUI, vboUI, eboUI;

int
GL3_UITexture(int texture, int width, int height, const byte *rgba)
{
	GLuint tex = (GLuint)texture;

	/* optech2: no picture frees the texture (the UI let go of it) */
	if (!rgba)
	{
		if (tex)
		{
			GL3_DrawCurrent2Dbatch();
			GL3_Bind(0);
			glDeleteTextures(1, &tex);
		}

		return 0;
	}

	if ((width <= 0) || (height <= 0))
	{
		return 0;
	}

	GL3_DrawCurrent2Dbatch();

	if (!tex)
	{
		glGenTextures(1, &tex);
	}

	GL3_Bind(tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	return (int)tex;
}

void
GL3_DrawUITriangles(int texture, const refui_vertex_t *vertices, int num_vertices, const unsigned short *indices,
	int num_indices, int clip_x, int clip_y, int clip_w, int clip_h)
{
	if (!vertices || !indices || (num_vertices <= 0) || (num_indices <= 0) || (clip_w <= 0) || (clip_h <= 0))
	{
		return;
	}

	GL3_DrawCurrent2Dbatch();

	if (!vaoUI)
	{
		glGenVertexArrays(1, &vaoUI);
		glBindVertexArray(vaoUI);
		glGenBuffers(1, &vboUI);
		glGenBuffers(1, &eboUI);
		GL3_BindVBO(vboUI);
		glEnableVertexAttribArray(GL3_ATTRIB_POSITION);
		qglVertexAttribPointer(GL3_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, sizeof(refui_vertex_t), 0);
		glEnableVertexAttribArray(GL3_ATTRIB_TEXCOORD);
		qglVertexAttribPointer(GL3_ATTRIB_TEXCOORD, 2, GL_FLOAT, GL_FALSE, sizeof(refui_vertex_t),
			offsetof(refui_vertex_t, uv));
		glEnableVertexAttribArray(GL3_ATTRIB_COLOR);
		qglVertexAttribPointer(GL3_ATTRIB_COLOR, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(refui_vertex_t),
			offsetof(refui_vertex_t, color));
	}

	GL3_UseProgram(gl3state.si2Dui.shaderProgram);
	GL3_Bind((GLuint)texture);
	GL3_BindVAO(vaoUI);
	GL3_BindVBO(vboUI);
	glBufferData(GL_ARRAY_BUFFER, sizeof(refui_vertex_t) * num_vertices, vertices, GL_STREAM_DRAW);
	GL3_BindEBO(eboUI);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(unsigned short) * num_indices, indices, GL_STREAM_DRAW);

	{
		/* the blend state the rest of the 2D drawing expects comes back after */
		GLboolean blend = glIsEnabled(GL_BLEND);
		GLint blend_src, blend_dst;

		glGetIntegerv(GL_BLEND_SRC_ALPHA, &blend_src);
		glGetIntegerv(GL_BLEND_DST_ALPHA, &blend_dst);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glEnable(GL_SCISSOR_TEST);
		/* GL's scissor counts from the bottom of the window */
		glScissor(clip_x, vid.height - (clip_y + clip_h), clip_w, clip_h);
		glDrawElements(GL_TRIANGLES, num_indices, GL_UNSIGNED_SHORT, NULL);
		glDisable(GL_SCISSOR_TEST);
		glBlendFunc((GLenum)blend_src, (GLenum)blend_dst);

		if (!blend)
		{
			glDisable(GL_BLEND);
		}
	}
}
