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
 * optech2: the render command list (M3, the multi-threaded renderer). The
 * client never draws directly: every frame call (begin, the 3D view, the
 * world pass's end, the palette, the font) and every 2D draw (pictures, text,
 * fills, the console, the HUD, the menus, cinematic frames and the editor's
 * triangles) is written here as a command, with its own copy of whatever it
 * points at. R_EndFrame then plays the list to the renderer in order and ends
 * the frame. The list owns all it needs, so it can be handed to the render
 * thread (vid/rthread.c) while the client fills the other one.
 *
 * Questions (picture sizes, text widths) and resource work (registration,
 * editor textures) still go to the renderer at once.
 *
 * =======================================================================
 */

#include "../header/client.h"

enum
{
	RCMD_BEGIN_FRAME,
	RCMD_RENDER_FRAME,
	RCMD_END_WORLD_PASS,
	RCMD_SET_PALETTE,
	RCMD_SET_FONT,
	RCMD_FILL_COLOR,
	RCMD_STRETCH_PIC,
	RCMD_PIC_SCALED,
	RCMD_PIC_SCALED_COL,
	RCMD_CHAR_SCALED,
	RCMD_STRING_SCALED,
	RCMD_STRING_SCALED_COL,
	RCMD_UI_TRIANGLES,
	RCMD_TILE_CLEAR,
	RCMD_FILL,
	RCMD_FADE_SCREEN,
	RCMD_STRETCH_RAW
};

/* every command starts with this; its data follows, then its copies */
typedef struct
{
	int type;
	int size; /* the whole command, header included, a multiple of 16 */
} rcmd_header_t;

/* offsets to copies inside the same command; 0 = none */
typedef struct
{
	rcmd_header_t header;
	int x, y, w, h;
	int number; /* a character, a palette color, a font face, bits, a texture */
	int cols, rows;
	int num_vertices, num_indices;
	int clip[4];
	float factor;
	float color[4];
	qboolean flag;
	int text; /* a picture's name or a message */
	int alttext;
	int data; /* raw pixels, a palette, vertices */
	int indices;
} rcmd_draw_t;

typedef struct
{
	rcmd_header_t header;
	refdef_t refdef; /* its pointers are set when played */
	int areabits, lightstyles, entities, dlights, particles;
} rcmd_frame_t;

/* optech2: two lists (M3 step 4): the client writes one while the render
   thread plays the other */
struct rcmd_list_s
{
	byte *buffer;
	size_t used;
	size_t capacity;
};

static rcmd_list_t cmdlists[2];
static rcmd_list_t *recording = &cmdlists[0];

#define RCMD_ALIGN(n) (((n) + 15) & ~(size_t)15)

/* room for a command of this size; returns its offset in the buffer */
static size_t
RCmd_Reserve(size_t size)
{
	const size_t offset = recording->used;

	size = RCMD_ALIGN(size);

	if (recording->used + size > recording->capacity)
	{
		size_t grown = recording->capacity ? recording->capacity : (256 * 1024);
		byte *resized;

		while (recording->used + size > grown)
		{
			grown *= 2;
		}

		resized = realloc(recording->buffer, grown);
		YQ2_COM_CHECK_OOM(resized, "realloc()", grown)
		if (!resized)
		{
			return 0;
		}

		recording->buffer = resized;
		recording->capacity = grown;
	}

	recording->used += size;
	return offset;
}

/* a copy of size bytes, put after the command at command_offset; returns
   the copy's offset from the command's start, 0 for nothing */
static int
RCmd_Copy(size_t command_offset, const void *source, size_t size)
{
	size_t offset;

	if (!source || !size)
	{
		return 0;
	}

	offset = RCmd_Reserve(size);
	memcpy(recording->buffer + offset, source, size);
	((rcmd_header_t *)(recording->buffer + command_offset))->size = (int)(recording->used - command_offset);

	return (int)(offset - command_offset);
}

static int
RCmd_CopyString(size_t command_offset, const char *text)
{
	return text ? RCmd_Copy(command_offset, text, strlen(text) + 1) : 0;
}

/* a new draw command, zeroed; returns its offset */
static size_t
RCmd_NewDraw(int type)
{
	const size_t offset = RCmd_Reserve(sizeof(rcmd_draw_t));
	rcmd_draw_t *command = (rcmd_draw_t *)(recording->buffer + offset);

	memset(command, 0, sizeof(*command));
	command->header.type = type;
	command->header.size = (int)RCMD_ALIGN(sizeof(rcmd_draw_t));

	return offset;
}

#define RCMD_DRAW(offset) ((rcmd_draw_t *)(recording->buffer + (offset)))

static void
RCmd_Rect(int type, int x, int y, int w, int h, int number)
{
	const size_t offset = RCmd_NewDraw(type);
	rcmd_draw_t *command = RCMD_DRAW(offset);

	command->x = x;
	command->y = y;
	command->w = w;
	command->h = h;
	command->number = number;
}

void
RCmd_BeginFrame(float camera_separation)
{
	const size_t offset = RCmd_NewDraw(RCMD_BEGIN_FRAME);

	RCMD_DRAW(offset)->factor = camera_separation;
}

void
RCmd_RenderFrame(const refdef_t *refdef)
{
	const size_t offset = RCmd_Reserve(sizeof(rcmd_frame_t));
	rcmd_frame_t *command = (rcmd_frame_t *)(recording->buffer + offset);
	int areabits, lightstyles, entities, dlights, particles;

	memset(command, 0, sizeof(*command));
	command->header.type = RCMD_RENDER_FRAME;
	command->header.size = (int)RCMD_ALIGN(sizeof(rcmd_frame_t));
	command->refdef = *refdef;

	/* the copies may move the buffer: keep their offsets, set them after */
	areabits = RCmd_Copy(offset, refdef->areabits, MAX_MAP_AREAS / 8);
	lightstyles = RCmd_Copy(offset, refdef->lightstyles, sizeof(lightstyle_t) * MAX_LIGHTSTYLES);
	entities = RCmd_Copy(offset, refdef->entities, sizeof(entity_t) * Q_max(refdef->num_entities, 0));
	dlights = RCmd_Copy(offset, refdef->dlights, sizeof(dlight_t) * Q_max(refdef->num_dlights, 0));
	particles = RCmd_Copy(offset, refdef->particles, sizeof(particle_t) * Q_max(refdef->num_particles, 0));

	/* optech2: an entity's layer_joint points into the client game's memory,
	   which a level change can clear before the render thread plays this: copy
	   the names too, keeping their offsets in the pointer until played */
	for (int i = 0; entities && (i < refdef->num_entities); i++)
	{
		if (refdef->entities[i].layer_joint)
		{
			const int joint = RCmd_CopyString(offset, refdef->entities[i].layer_joint);
			entity_t *copied = (entity_t *)(recording->buffer + offset + entities);

			copied[i].layer_joint = (const char *)(intptr_t)joint;
		}
	}

	command = (rcmd_frame_t *)(recording->buffer + offset);
	command->areabits = areabits;
	command->lightstyles = lightstyles;
	command->entities = entities;
	command->dlights = dlights;
	command->particles = particles;
}

void
RCmd_EndWorldRenderpass(void)
{
	RCmd_NewDraw(RCMD_END_WORLD_PASS);
}

void
RCmd_SetPalette(const unsigned char *palette)
{
	const size_t offset = RCmd_NewDraw(RCMD_SET_PALETTE);
	const int data = RCmd_Copy(offset, palette, 768);

	RCMD_DRAW(offset)->data = data;
}

void
RCmd_SetFont(int face)
{
	RCmd_Rect(RCMD_SET_FONT, 0, 0, 0, 0, face);
}

void
RCmd_FillColor(int x, int y, int w, int h, const float *rgba)
{
	const size_t offset = RCmd_NewDraw(RCMD_FILL_COLOR);
	rcmd_draw_t *command = RCMD_DRAW(offset);

	command->x = x;
	command->y = y;
	command->w = w;
	command->h = h;
	memcpy(command->color, rgba, sizeof(command->color));
}

void
RCmd_StretchPic(int x, int y, int w, int h, const char *name)
{
	const size_t offset = RCmd_NewDraw(RCMD_STRETCH_PIC);
	int text;

	RCMD_DRAW(offset)->x = x;
	RCMD_DRAW(offset)->y = y;
	RCMD_DRAW(offset)->w = w;
	RCMD_DRAW(offset)->h = h;
	text = RCmd_CopyString(offset, name);
	RCMD_DRAW(offset)->text = text;
}

/* color NULL: the plain call */
void
RCmd_PicScaled(int x, int y, const char *pic, float factor, const float *color, const char *alttext)
{
	const size_t offset = RCmd_NewDraw(color ? RCMD_PIC_SCALED_COL : RCMD_PIC_SCALED);
	int text, alt;

	RCMD_DRAW(offset)->x = x;
	RCMD_DRAW(offset)->y = y;
	RCMD_DRAW(offset)->factor = factor;
	if (color)
	{
		VectorCopy(color, RCMD_DRAW(offset)->color);
	}
	text = RCmd_CopyString(offset, pic);
	alt = RCmd_CopyString(offset, alttext);
	RCMD_DRAW(offset)->text = text;
	RCMD_DRAW(offset)->alttext = alt;
}

void
RCmd_CharScaled(int x, int y, int num, float scale)
{
	const size_t offset = RCmd_NewDraw(RCMD_CHAR_SCALED);

	RCMD_DRAW(offset)->x = x;
	RCMD_DRAW(offset)->y = y;
	RCMD_DRAW(offset)->number = num;
	RCMD_DRAW(offset)->factor = scale;
}

/* color NULL: the plain call, alt its second character set */
void
RCmd_StringScaled(int x, int y, float scale, qboolean alt, const float *color, const char *message)
{
	const size_t offset = RCmd_NewDraw(color ? RCMD_STRING_SCALED_COL : RCMD_STRING_SCALED);
	int text;

	RCMD_DRAW(offset)->x = x;
	RCMD_DRAW(offset)->y = y;
	RCMD_DRAW(offset)->factor = scale;
	RCMD_DRAW(offset)->flag = alt;
	if (color)
	{
		VectorCopy(color, RCMD_DRAW(offset)->color);
	}
	text = RCmd_CopyString(offset, message);
	RCMD_DRAW(offset)->text = text;
}

void
RCmd_UITriangles(int texture, const refui_vertex_t *vertices, int num_vertices, const unsigned short *indices,
	int num_indices, int clip_x, int clip_y, int clip_w, int clip_h)
{
	const size_t offset = RCmd_NewDraw(RCMD_UI_TRIANGLES);
	int vertex_copy, index_copy;
	rcmd_draw_t *command = RCMD_DRAW(offset);

	command->number = texture;
	command->num_vertices = num_vertices;
	command->num_indices = num_indices;
	command->clip[0] = clip_x;
	command->clip[1] = clip_y;
	command->clip[2] = clip_w;
	command->clip[3] = clip_h;

	vertex_copy = RCmd_Copy(offset, vertices, sizeof(refui_vertex_t) * Q_max(num_vertices, 0));
	index_copy = RCmd_Copy(offset, indices, sizeof(unsigned short) * Q_max(num_indices, 0));
	RCMD_DRAW(offset)->data = vertex_copy;
	RCMD_DRAW(offset)->indices = index_copy;
}

void
RCmd_TileClear(int x, int y, int w, int h, const char *name)
{
	const size_t offset = RCmd_NewDraw(RCMD_TILE_CLEAR);
	int text;

	RCMD_DRAW(offset)->x = x;
	RCMD_DRAW(offset)->y = y;
	RCMD_DRAW(offset)->w = w;
	RCMD_DRAW(offset)->h = h;
	text = RCmd_CopyString(offset, name);
	RCMD_DRAW(offset)->text = text;
}

void
RCmd_Fill(int x, int y, int w, int h, int c)
{
	RCmd_Rect(RCMD_FILL, x, y, w, h, c);
}

void
RCmd_FadeScreen(void)
{
	RCmd_NewDraw(RCMD_FADE_SCREEN);
}

/* a cinematic frame: 8 bit palette indices or 32 bit pixels */
void
RCmd_StretchRaw(int x, int y, int w, int h, int cols, int rows, const byte *data, int bits)
{
	const size_t offset = RCmd_NewDraw(RCMD_STRETCH_RAW);
	const size_t bytes_per_pixel = (bits == 32) ? 4 : 1;

	RCMD_DRAW(offset)->x = x;
	RCMD_DRAW(offset)->y = y;
	RCMD_DRAW(offset)->w = w;
	RCMD_DRAW(offset)->h = h;
	RCMD_DRAW(offset)->cols = cols;
	RCMD_DRAW(offset)->rows = rows;
	RCMD_DRAW(offset)->number = bits;

	if ((cols > 0) && (rows > 0))
	{
		const int pixels = RCmd_Copy(offset, data, (size_t)cols * rows * bytes_per_pixel);
		RCMD_DRAW(offset)->data = pixels;
	}
}

/* a pointer to a copy in a command, NULL for none */
#define RCMD_AT(command, copy_offset) ((copy_offset) ? ((byte *)(command) + (copy_offset)) : NULL)

static void
RCmd_PlayFrame(rcmd_frame_t *command)
{
	refdef_t *refdef = &command->refdef;

	refdef->areabits = RCMD_AT(command, command->areabits);
	refdef->lightstyles = (lightstyle_t *)RCMD_AT(command, command->lightstyles);
	refdef->entities = (entity_t *)RCMD_AT(command, command->entities);
	refdef->dlights = (dlight_t *)RCMD_AT(command, command->dlights);
	refdef->particles = (particle_t *)RCMD_AT(command, command->particles);

	/* optech2: the joint names copied with the frame */
	for (int i = 0; refdef->entities && (i < refdef->num_entities); i++)
	{
		if (refdef->entities[i].layer_joint)
		{
			refdef->entities[i].layer_joint = (const char *)RCMD_AT(command, (int)(intptr_t)refdef->entities[i].layer_joint);
		}
	}

	re.RenderFrame(refdef);
}

static void
RCmd_PlayDraw(const rcmd_draw_t *command)
{
	const char *text = (const char *)RCMD_AT(command, command->text);
	const char *alttext = (const char *)RCMD_AT(command, command->alttext);
	const byte *data = RCMD_AT(command, command->data);

	switch (command->header.type)
	{
		case RCMD_BEGIN_FRAME:
			re.BeginFrame(command->factor);
			break;
		case RCMD_END_WORLD_PASS:
			re.EndWorldRenderpass();
			break;
		case RCMD_SET_PALETTE:
			re.SetPalette(data);
			break;
		case RCMD_SET_FONT:
			if (re.DrawSetFont)
			{
				re.DrawSetFont(command->number);
			}
			break;
		case RCMD_FILL_COLOR:
			if (re.DrawFillColor)
			{
				re.DrawFillColor(command->x, command->y, command->w, command->h, command->color);
			}
			break;
		case RCMD_STRETCH_PIC:
			re.DrawStretchPic(command->x, command->y, command->w, command->h, text);
			break;
		case RCMD_PIC_SCALED:
			re.DrawPicScaled(command->x, command->y, text, command->factor, alttext);
			break;
		case RCMD_PIC_SCALED_COL:
			if (re.DrawPicScaledCol)
			{
				re.DrawPicScaledCol(command->x, command->y, text, command->factor, command->color, alttext);
			}
			else
			{
				re.DrawPicScaled(command->x, command->y, text, command->factor, alttext);
			}
			break;
		case RCMD_CHAR_SCALED:
			re.DrawCharScaled(command->x, command->y, command->number, command->factor);
			break;
		case RCMD_STRING_SCALED:
			re.DrawStringScaled(command->x, command->y, command->factor, command->flag, text);
			break;
		case RCMD_STRING_SCALED_COL:
			if (re.DrawStringScaledCol)
			{
				re.DrawStringScaledCol(command->x, command->y, command->factor, command->color, text);
			}
			else
			{
				re.DrawStringScaled(command->x, command->y, command->factor, false, text);
			}
			break;
		case RCMD_UI_TRIANGLES:
			if (re.DrawUITriangles)
			{
				re.DrawUITriangles(command->number, (const refui_vertex_t *)data, command->num_vertices,
					(const unsigned short *)RCMD_AT(command, command->indices), command->num_indices,
					command->clip[0], command->clip[1], command->clip[2], command->clip[3]);
			}
			break;
		case RCMD_TILE_CLEAR:
			re.DrawTileClear(command->x, command->y, command->w, command->h, text);
			break;
		case RCMD_FILL:
			re.DrawFill(command->x, command->y, command->w, command->h, command->number);
			break;
		case RCMD_FADE_SCREEN:
			re.DrawFadeScreen();
			break;
		case RCMD_STRETCH_RAW:
			re.DrawStretchRaw(command->x, command->y, command->w, command->h, command->cols, command->rows, data,
				command->number);
			break;
		default:
			break;
	}
}

/* play a list to the renderer, in order, and empty it */
void
RCmd_PlayList(rcmd_list_t *list)
{
	size_t offset = 0;

	while (offset < list->used)
	{
		rcmd_header_t *header = (rcmd_header_t *)(list->buffer + offset);

		if (header->type == RCMD_RENDER_FRAME)
		{
			RCmd_PlayFrame((rcmd_frame_t *)header);
		}
		else
		{
			RCmd_PlayDraw((const rcmd_draw_t *)header);
		}

		offset += header->size;
	}

	list->used = 0;
}

/* play the list being written, on this thread */
void
RCmd_Play(void)
{
	RCmd_PlayList(recording);
}

/* the list written so far, to play elsewhere; writing goes on in the other
   one, which must be played (empty) by then */
rcmd_list_t *
RCmd_Detach(void)
{
	rcmd_list_t *written = recording;

	recording = (recording == &cmdlists[0]) ? &cmdlists[1] : &cmdlists[0];
	recording->used = 0;
	return written;
}

/* drop what was written (the renderer is going away) */
void
RCmd_Clear(void)
{
	cmdlists[0].used = 0;
	cmdlists[1].used = 0;
}

/* optech2: an error (Com_Error longjmps out of the frame) left the list being
   written half done: drop it, so the next frame doesn't go on after it. Only
   that list: the other may be playing on the render thread. */
void
RCmd_DropRecording(void)
{
	recording->used = 0;
}

void
RCmd_Shutdown(void)
{
	int i;

	for (i = 0; i < 2; i++)
	{
		free(cmdlists[i].buffer);
		memset(&cmdlists[i], 0, sizeof(cmdlists[i]));
	}

	recording = &cmdlists[0];
}
