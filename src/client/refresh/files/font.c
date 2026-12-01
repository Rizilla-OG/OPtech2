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
 * optech2: scalable Unicode text, shared by every renderer. Glyphs are
 * rasterized on demand with stb_truetype at the exact pixel size they're
 * drawn at, into pages of 64 codepoints (one image each, made once with the
 * renderer's own image loader, so no renderer needs texture updates). A
 * chain of fonts fills in characters: r_ttffont first (Hack, shipped), then
 * r_ttffont_fallback (the re-release's Noto Sans, Japanese and Korean when
 * its data is there). The first font with a character draws it.
 *
 * Two faces share those files: face 0 is that chain, face 1 (the menus)
 * puts r_ttffont_menu (Share Tech Mono, shipped) in front of it. The menus
 * pick their face with DrawSetFont around their drawing.
 *
 * Metrics stay those of the old baked font: at scale 1 a line is 8 units
 * high with the baseline 8 units down, and the em is 12 units, so layouts
 * don't move.
 *
 * =======================================================================
 */

#include "../ref_shared.h"
#include "stb_truetype.h"

#define FONT_MAX_FONTS 8
#define FONT_MAX_PAGES 256
#define FONT_PAGE_BITS 6 /* 64 codepoints a page */
#define FONT_PAGE_GLYPHS (1 << FONT_PAGE_BITS)
#define FONT_PAGE_COLUMNS 8
#define FONT_EM_UNITS 12.0f /* the em, in units at scale 1 */
#define FONT_MAX_CODEPOINT 0x10FFFF
#define FONT_FACES 2 /* optech2: 0 everything, 1 the menus */

typedef struct
{
	byte *data; /* the file, kept loaded */
	stbtt_fontinfo info;
	float scale_per_em_pixel; /* stbtt scale for a 1 pixel em */
	char name[MAX_QPATH];
} font_file_t;

typedef struct
{
	float x0, y0, x1, y1; /* the glyph's box from the pen at the baseline, in pixels */
	float s0, t0, s1, t1; /* where it is in the page, 0..1 */
	float advance; /* pixels */
	qboolean present; /* some font had it */
} font_glyph_t;

typedef struct
{
	int pixel_height; /* the em in pixels */
	int face; /* which chain of fonts drew it */
	unsigned block; /* codepoint >> FONT_PAGE_BITS */
	qboolean alt; /* green (Quake's alternate text) */
	struct image_s *image;
	font_glyph_t glyphs[FONT_PAGE_GLYPHS];
	unsigned last_used;
} font_page_t;

static font_file_t font_files[FONT_MAX_FONTS];
static int font_count;
static font_page_t *font_pages[FONT_MAX_PAGES];
static int font_page_count;
static unsigned font_use_counter;
static loadimage_t font_load_image;
static cvar_t *r_ttffont_fallback;
static cvar_t *r_ttffont_menu;
/* each face: the fonts it tries, in order (indices into font_files), and its
   first font's em per pixel of line height */
static int font_chain[FONT_FACES][FONT_MAX_FONTS];
static int font_chain_count[FONT_FACES];
static float font_em_ratio[FONT_FACES] = {1.0f, 1.0f};
static int font_face; /* the face text is drawn in now */

/* fonts/<name>.ttf, else .otf; its index in font_files if it loaded (once)
   and stb_truetype reads it, else -1 */
static int
R_FontAdd(const char *name)
{
	static const char *extensions[] = {".ttf", ".otf"};
	size_t i;
	int loaded;

	if (!name || !name[0] || font_count >= FONT_MAX_FONTS)
	{
		return -1;
	}

	for (loaded = 0; loaded < font_count; loaded++)
	{
		for (i = 0; i < sizeof(extensions) / sizeof(extensions[0]); i++)
		{
			char path[MAX_QPATH];

			snprintf(path, sizeof(path), "fonts/%s%s", name, extensions[i]);

			if (!strcmp(font_files[loaded].name, path))
			{
				return loaded;
			}
		}
	}

	for (i = 0; i < sizeof(extensions) / sizeof(extensions[0]); i++)
	{
		font_file_t *font = &font_files[font_count];
		char path[MAX_QPATH];
		int size;

		snprintf(path, sizeof(path), "fonts/%s%s", name, extensions[i]);
		size = ri.FS_LoadFile(path, (void **)&font->data);

		if (size <= 0 || !font->data)
		{
			continue;
		}

		if (!stbtt_InitFont(&font->info, font->data, stbtt_GetFontOffsetForIndex(font->data, 0)))
		{
			Com_Printf("%s(): %s isn't a font stb_truetype can read\n", __func__, path);
			ri.FS_FreeFile(font->data);
			font->data = NULL;
			continue;
		}

		font->scale_per_em_pixel = stbtt_ScaleForMappingEmToPixels(&font->info, 1.0f);
		Q_strlcpy(font->name, path, sizeof(font->name));
		return font_count++;
	}

	return -1;
}

/* a loaded font onto the end of a face's chain */
static void
R_FontChain(int face, int index)
{
	if ((index >= 0) && (font_chain_count[face] < FONT_MAX_FONTS))
	{
		font_chain[face][font_chain_count[face]++] = index;
	}
}

static float
R_FontEmRatio(int index)
{
	return stbtt_ScaleForPixelHeight(&font_files[index].info, 1.0f) /
		   stbtt_ScaleForMappingEmToPixels(&font_files[index].info, 1.0f);
}

void
R_FontInit(loadimage_t load_image)
{
	char list[512], *name, *rest;

	R_FontShutdown();
	font_load_image = load_image;

	if (!r_ttffont_fallback)
	{
		r_ttffont_fallback = ri.Cvar_Get("r_ttffont_fallback",
			"NotoSans-Bold;NotoSansJP-Regular;NotoSansKR-Regular", CVAR_ARCHIVE);
		/* optech2: the menus' font, in front of the rest ("": the same as everything) */
		r_ttffont_menu = ri.Cvar_Get("r_ttffont_menu", "ShareTechMono-Regular", CVAR_ARCHIVE);
	}

	if (!r_ttffont->string[0])
	{
		return; /* the bitmap font */
	}

	{
		int first = R_FontAdd(r_ttffont->string);

		if ((first < 0) && strcmp(r_ttffont->string, "Hack-Regular"))
		{
			first = R_FontAdd("Hack-Regular"); /* an old config's font that isn't there: the shipped one */
		}

		R_FontChain(0, first);
	}

	if (!font_count)
	{
		return;
	}

	Q_strlcpy(list, r_ttffont_fallback->string, sizeof(list));

	for (name = list; name && *name; name = rest)
	{
		rest = strchr(name, ';');

		if (rest)
		{
			*rest++ = '\0';
		}

		R_FontChain(0, R_FontAdd(name));
	}

	/* optech2: the menus: their font, then everything's */
	{
		int menu_font = R_FontAdd(r_ttffont_menu->string);
		int i;

		if ((menu_font >= 0) && (menu_font != font_chain[0][0]))
		{
			R_FontChain(1, menu_font);
		}

		for (i = 0; i < font_chain_count[0]; i++)
		{
			R_FontChain(1, font_chain[0][i]);
		}
	}

	font_em_ratio[0] = R_FontEmRatio(font_chain[0][0]);
	font_em_ratio[1] = R_FontEmRatio(font_chain[1][0]);

	Com_Printf("%s(): %s, %d fallback font%s; menus: %s\n", __func__, font_files[font_chain[0][0]].name,
		font_chain_count[0] - 1, (font_chain_count[0] == 2) ? "" : "s", font_files[font_chain[1][0]].name);
}

void
R_FontShutdown(void)
{
	int i;

	for (i = 0; i < font_page_count; i++)
	{
		free(font_pages[i]); /* the images go with the renderer's */
	}

	font_page_count = 0;

	for (i = 0; i < font_count; i++)
	{
		ri.FS_FreeFile(font_files[i].data);
		font_files[i].data = NULL;
	}

	font_count = 0;
	font_chain_count[0] = font_chain_count[1] = 0;
	font_face = 0;
}

/* optech2: the face text is drawn in from now on: 0 everything, 1 the menus */
void
R_FontSetFace(int face)
{
	font_face = (face == 1) ? 1 : 0;
}

qboolean
R_FontActive(void)
{
	/* optech2: a small window draws the bitmap font, which stays readable at any size */
	return font_count > 0 && font_load_image != NULL && vid.height >= FONT_TTF_MIN_HEIGHT;
}

/* the first font of the face that has the codepoint (-1: none) */
static int
R_FontFor(int face, unsigned codepoint)
{
	int i;

	for (i = 0; i < font_chain_count[face]; i++)
	{
		if (stbtt_FindGlyphIndex(&font_files[font_chain[face][i]].info, (int)codepoint))
		{
			return font_chain[face][i];
		}
	}

	return -1;
}

/* rasterizes a page: 64 codepoints at one pixel height, white or green */
static font_page_t *
R_FontMakePage(int face, int pixel_height, unsigned block, qboolean alt)
{
	const int cell = (int)ceilf(pixel_height * 1.6f) + 2;
	const int rows = FONT_PAGE_GLYPHS / FONT_PAGE_COLUMNS;
	int width = 1, height = 1, i;
	byte *mask, *rgba;
	font_page_t *page;
	char name[MAX_QPATH];

	while (width < cell * FONT_PAGE_COLUMNS)
	{
		width <<= 1;
	}

	while (height < cell * rows)
	{
		height <<= 1;
	}

	page = calloc(1, sizeof(*page));
	mask = calloc((size_t)width * height, 1);
	rgba = malloc((size_t)width * height * 4);

	if (!page || !mask || !rgba)
	{
		free(page);
		free(mask);
		free(rgba);
		return NULL;
	}

	page->pixel_height = pixel_height;
	page->face = face;
	page->block = block;
	page->alt = alt;

	for (i = 0; i < FONT_PAGE_GLYPHS; i++)
	{
		const unsigned codepoint = (block << FONT_PAGE_BITS) + i;
		font_glyph_t *glyph = &page->glyphs[i];
		const int which = (codepoint >= 32 && codepoint <= FONT_MAX_CODEPOINT) ? R_FontFor(face, codepoint) : -1;
		int advance, left_bearing, x0, y0, x1, y1, cell_x, cell_y;
		const font_file_t *font;
		float scale;
		int glyph_index;

		if (which < 0)
		{
			continue;
		}

		font = &font_files[which];
		/* every font at the same em size (the first font's, sized by its line
		   height as before), so fallback scripts match the letters around them */
		scale = font->scale_per_em_pixel * pixel_height * font_em_ratio[face];
		glyph_index = stbtt_FindGlyphIndex(&font->info, (int)codepoint);
		stbtt_GetGlyphHMetrics(&font->info, glyph_index, &advance, &left_bearing);
		stbtt_GetGlyphBitmapBox(&font->info, glyph_index, scale, scale, &x0, &y0, &x1, &y1);

		glyph->present = true;
		glyph->advance = advance * scale;

		/* clip a glyph bigger than its cell (a huge symbol) to the cell */
		if (x1 - x0 > cell - 2)
		{
			x1 = x0 + cell - 2;
		}

		if (y1 - y0 > cell - 2)
		{
			y1 = y0 + cell - 2;
		}

		cell_x = (i % FONT_PAGE_COLUMNS) * cell + 1;
		cell_y = (i / FONT_PAGE_COLUMNS) * cell + 1;

		if (x1 > x0 && y1 > y0)
		{
			stbtt_MakeGlyphBitmap(&font->info, mask + (size_t)cell_y * width + cell_x, x1 - x0, y1 - y0, width,
				scale, scale, glyph_index);
		}

		glyph->x0 = (float)x0;
		glyph->y0 = (float)y0;
		glyph->x1 = (float)x1;
		glyph->y1 = (float)y1;
		glyph->s0 = (float)cell_x / width;
		glyph->t0 = (float)cell_y / height;
		glyph->s1 = (float)(cell_x + (x1 - x0)) / width;
		glyph->t1 = (float)(cell_y + (y1 - y0)) / height;
	}

	for (i = 0; i < width * height; i++)
	{
		rgba[i * 4 + 0] = alt ? 0x00 : 0xff;
		rgba[i * 4 + 1] = 0xff;
		rgba[i * 4 + 2] = alt ? 0x00 : 0xff;
		rgba[i * 4 + 3] = mask[i];
	}

	/* not under "pics/conchars": that name is drawn unfiltered, glyphs need smoothing */
	snprintf(name, sizeof(name), "pics/ttf_%d_%d_%x%s", face, pixel_height, block, alt ? "_alt" : "");
	page->image = font_load_image(name, rgba, width, width, height, height, (size_t)width * height /* pixels, as every renderer counts it */, it_pic, 32);

	free(mask);
	free(rgba);
	return page;
}

static font_page_t *
R_FontPage(int face, int pixel_height, unsigned block, qboolean alt)
{
	font_page_t *page;
	int i;

	for (i = 0; i < font_page_count; i++)
	{
		page = font_pages[i];

		if (page->pixel_height == pixel_height && page->face == face && page->block == block && page->alt == alt)
		{
			page->last_used = ++font_use_counter;
			return page;
		}
	}

	if (font_page_count >= FONT_MAX_PAGES)
	{
		return NULL; /* that many sizes and scripts at once: the rest stay blank */
	}

	page = R_FontMakePage(face, pixel_height, block, alt);

	if (!page)
	{
		return NULL;
	}

	page->last_used = ++font_use_counter;
	font_pages[font_page_count++] = page;
	return page;
}

/* the pixel height glyphs are made at for a scale: the em on screen */
static int
R_FontPixelHeight(float scale)
{
	int pixels = (int)(FONT_EM_UNITS * scale + 0.5f);

	return (pixels < 6) ? 6 : (pixels > 256) ? 256
											 : pixels;
}

qboolean
R_FontGlyph(unsigned codepoint, float scale, qboolean alt, r_fontglyph_t *out)
{
	const int pixel_height = R_FontPixelHeight(scale);
	const float units_per_pixel = FONT_EM_UNITS / pixel_height;
	const font_glyph_t *glyph;
	font_page_t *page;

	if (!R_FontActive() || codepoint > FONT_MAX_CODEPOINT)
	{
		return false;
	}

	page = R_FontPage(font_face, pixel_height, codepoint >> FONT_PAGE_BITS, alt);

	if (!page || !page->image)
	{
		return false;
	}

	glyph = &page->glyphs[codepoint & (FONT_PAGE_GLYPHS - 1)];

	if (!glyph->present)
	{
		return false;
	}

	out->image = page->image;
	out->x0 = glyph->x0 * units_per_pixel;
	out->y0 = glyph->y0 * units_per_pixel + 8.0f; /* the baseline is 8 units down */
	out->x1 = glyph->x1 * units_per_pixel;
	out->y1 = glyph->y1 * units_per_pixel + 8.0f;
	out->s0 = glyph->s0;
	out->t0 = glyph->t0;
	out->s1 = glyph->s1;
	out->t1 = glyph->t1;
	out->advance = glyph->advance * units_per_pixel;
	return true;
}

/* optech2: a glyph's advance at scale 1, in units, read from the font files
   alone: the same number a glyph page holds (see R_FontMakePage and
   R_FontGlyph), without making the page. It only reads what R_FontInit set
   up, so the client can ask while the renderer draws. */
static qboolean
R_FontMetricAdvance(int face, unsigned codepoint, float *out)
{
	const int pixel_height = R_FontPixelHeight(1.0f);
	const float units_per_pixel = FONT_EM_UNITS / pixel_height;
	const font_file_t *font;
	int which, glyph_index, advance, left_bearing;
	float scale, glyph_advance;

	if (!R_FontActive() || (codepoint < 32) || (codepoint > FONT_MAX_CODEPOINT))
	{
		return false;
	}

	which = R_FontFor(face, codepoint);

	if (which < 0)
	{
		return false;
	}

	font = &font_files[which];
	scale = font->scale_per_em_pixel * pixel_height * font_em_ratio[face];
	glyph_index = stbtt_FindGlyphIndex(&font->info, (int)codepoint);
	stbtt_GetGlyphHMetrics(&font->info, glyph_index, &advance, &left_bearing);
	glyph_advance = advance * scale;
	*out = glyph_advance * units_per_pixel;
	return true;
}

/* how far apart characters are at scale 1 in a face: the width of "M" (the
   console's column), 8 for the bitmap font */
float
R_FontAdvanceFace(int face)
{
	float advance;

	face = (face == 1) ? 1 : 0;

	if (R_FontMetricAdvance(face, 'M', &advance))
	{
		return advance;
	}

	return 8.0f;
}

/* the same in the face text is drawn in now */
float
R_FontAdvance(void)
{
	return R_FontAdvanceFace(font_face);
}

/* a string's width at scale 1 in a face, in units: each glyph's own width (a
   column for one no font has, or for the bitmap font) */
float
R_FontStringWidthFace(int face, const char *text)
{
	const float column = R_FontActive() ? R_FontAdvanceFace(face) : 8.0f;
	float width = 0;

	face = (face == 1) ? 1 : 0;

	while (text && *text)
	{
		unsigned value = R_NextTextCode(&text);
		float glyph_advance;

		if (value & R_FONT_LEGACY)
		{
			value &= 127;

			if (value <= 32 || value >= 127)
			{
				width += column;
				continue;
			}
		}

		width += R_FontMetricAdvance(face, value, &glyph_advance) ? glyph_advance : column;
	}

	return width;
}

/* the next character of a string: a Unicode codepoint for a valid UTF-8
   sequence, else the byte itself with R_FONT_LEGACY set (Quake's own glyphs:
   green text, the bars and arrows of conchars) */
unsigned
R_NextTextCode(const char **text)
{
	const unsigned char *at = (const unsigned char *)*text;
	unsigned value, size, i;

	if (at[0] < 0x80)
	{
		(*text)++;
		return at[0];
	}

	if (at[0] >= 0xC2 && at[0] <= 0xDF)
	{
		size = 2;
		value = at[0] & 0x1F;
	}
	else if (at[0] >= 0xE0 && at[0] <= 0xEF)
	{
		size = 3;
		value = at[0] & 0x0F;
	}
	else if (at[0] >= 0xF0 && at[0] <= 0xF4)
	{
		size = 4;
		value = at[0] & 0x07;
	}
	else
	{
		(*text)++;
		return R_FONT_LEGACY | at[0];
	}

	for (i = 1; i < size; i++)
	{
		if ((at[i] & 0xC0) != 0x80)
		{
			(*text)++;
			return R_FONT_LEGACY | at[0];
		}

		value = (value << 6) | (at[i] & 0x3F);
	}

	/* overlong forms and surrogates aren't text either */
	if ((size == 3 && (value < 0x800 || (value >= 0xD800 && value <= 0xDFFF))) ||
		(size == 4 && (value < 0x10000 || value > FONT_MAX_CODEPOINT)))
	{
		(*text)++;
		return R_FONT_LEGACY | at[0];
	}

	*text += size;
	return value;
}
