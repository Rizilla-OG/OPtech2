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
 * The models file format
 *
 * =======================================================================
 */

#include "header/common.h"
#include "header/cmodel.h"
#include "header/flags.h"

/*
 * Convert Other games flags to Quake 2 flags
 */
static int
Mod_LoadConvertFlags(int flags, const int *convert)
{
	int sflags = 0;
	int i;

	if (!convert)
	{
		return flags;
	}

	for (i = 0; i < 32; i++)
	{
		if (flags & (1U << i)) /* optech2: 1U, 1 << 31 overflows */
		{
			sflags |= convert[i];
		}
	}

	return sflags;
}

/*
 * Convert other games flags to Quake 2 surface flags
 */
static int
Mod_LoadSurfConvertFlags(int flags, maptype_t maptype)
{
	const int *convert;

	switch (maptype)
	{
		case map_quake1:
			/* fall through */
		case map_hexen2:
			/* fall through */
		case map_halflife1:
			return flags == 1 ? SURF_WARP : 0;
		case map_heretic2:
			convert = heretic2_flags;
			break;
		case map_daikatana:
			convert = daikatana_flags;
			break;
		case map_kingpin:
			convert = kingpin_flags;
			break;
		case map_anachronox:
			convert = anachronox_flags;
			break;
		case map_sin:
			convert = sin_flags;
			break;
		case map_quake2:
			convert = quake2_flags;
			break;
		case map_quake3:
			convert = quake3_flags;
			break;
		default:
			convert = NULL;
			break;
	}

	return Mod_LoadConvertFlags(flags, convert);
}

/*
 * Convert other games flags to Quake 2 material name
 */
static void
Mod_LoadMaterialConvertFlags(int flags, maptype_t maptype, char *value)
{
	const char **material = NULL;
	int i;

	if (maptype == map_heretic2)
	{
		const char *surface_materials[] = {
			"gravel",
			"metal",
			"stone",
			"wood",
		};

		flags = (flags >> 24) & 0x3;

		strcpy(value, surface_materials[flags]);
		return;
	}
	else if (maptype == map_sin)
	{
		const char *surface_materials[] = {
			"",
			"wood",
			"metal",
			"stone",
			"concrete",
			"dirt",
			"flesh",
			"grill",
			"glass",
			"fabric",
			"monitor",
			"gravel",
			"vegetation",
			"paper",
			"dust",
			"water",
		};

		flags = (flags >> 27) & 0xf;

		strcpy(value, surface_materials[flags]);
		return;
	}

	switch (maptype)
	{
		case map_anachronox:
			material = anachronox_material;
			break;
		case map_daikatana:
			material = daikatana_material;
			break;
		case map_kingpin:
			material = kingpin_material;
			break;
		default:
			break;
	}

	if (!material)
	{
		return;
	}

	for (i = 0; i < 32; i++)
	{
		if ((flags & (1U << i)) && material[i]) /* optech2: 1U, 1 << 31 overflows */
		{
			strcpy(value, material[i]);
			return;
		}
	}
}

/*
 * Convert Quake 1 games flags to Quake 2 content flags
 */
static int
ModLoadContentQuake1(int flags)
{
	switch (flags)
	{
		case CONTENTS_Q1_EMPTY:
			return 0;
		case CONTENTS_Q1_SOLID:
			return CONTENTS_SOLID;
		case CONTENTS_Q1_WATER:
			return CONTENTS_WATER;
		case CONTENTS_Q1_SLIME:
			return CONTENTS_SLIME;
		case CONTENTS_Q1_LAVA:
			return CONTENTS_LAVA;
		case CONTENTS_Q1_SKY:
			return 0;
		case CONTENTS_Q1_CLIP:
			return CONTENTS_SOLID;
		case CONTENTS_Q1_ORIGIN:
			return CONTENTS_ORIGIN;
		case CONTENTS_Q1_CURRENT_0:
			return CONTENTS_CURRENT_0;
		case CONTENTS_Q1_CURRENT_90:
			return CONTENTS_CURRENT_90;
		case CONTENTS_Q1_CURRENT_180:
			return CONTENTS_CURRENT_180;
		case CONTENTS_Q1_CURRENT_270:
			return CONTENTS_CURRENT_270;
		case CONTENTS_Q1_CURRENT_UP:
			return CONTENTS_CURRENT_UP;
		case CONTENTS_Q1_CURRENT_DOWN:
			return CONTENTS_CURRENT_DOWN;
		case CONTENTS_HL_TRANSLUCENT:
			return CONTENTS_TRANSLUCENT;
		case CONTENTS_HL_LADDER:
			return CONTENTS_LADDER;
		/* Ignored:
		 * CONTENTS_HL_FLYFIELD,
		 * CONTENTS_HL_GRAVITY_FLYFIELD,
		 * CONTENTS_HL_FOG. */
		default:
			return 0;
	}
}

/*
 * Convert other games flags to Quake 2 content flags
 */
static int
Mod_LoadContentConvertFlags(int flags, maptype_t maptype)
{
	const int *convert;

	switch (maptype)
	{
		case map_quake1:
			/* fall through */
		case map_hexen2:
			/* fall through */
		case map_halflife1:
			return ModLoadContentQuake1(flags);
		case map_quake2:
			convert = quake2_contents_flags;
			break;
		case map_quake3:
			convert = quake3_contents_flags;
			break;
		case map_heretic2:
			convert = heretic2_contents_flags;
			break;
		case map_daikatana:
			convert = daikatana_contents_flags;
			break;
		case map_kingpin:
			convert = kingpin_contents_flags;
			break;
		case map_anachronox:
			convert = anachronox_contents_flags;
			break;
		case map_sin:
			convert = sin_contents_flags;
			break;
		default:
			convert = NULL;
			break;
	}

	return Mod_LoadConvertFlags(flags, convert);
}

static void
Mod_Load2QBSP_IBSP_Copy(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	memcpy(outbuf + outheader->lumps[outlumppos].fileofs,
		inbuf + lumps[inlumppos].fileofs,
		lumps[inlumppos].filelen);
}

static void
Mod_Load2QBSP_IBSP_CopyLong(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const int *in;
	int *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (int *)(inbuf + lumps[inlumppos].fileofs);
	out = (int *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		*out = LittleLong(*in);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_PLANES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dplane_t *in;
	dplane_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dplane_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dplane_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->normal[j] = LittleFloat(in->normal[j]);
		}

		out->dist = LittleFloat(in->dist);
		out->type = LittleLong(in->type);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP46_PLANES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dq3plane_t *in;
	dplane_t *out;
	int i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq3plane_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dplane_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->normal[j] = LittleFloat(in->normal[j]);
		}

		out->dist = LittleFloat(in->dist);
		out->type = PLANE_ANYZ; /* calculate distance each time */

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_VERTEXES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dvertex_t *in;
	dvertex_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dvertex_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dvertex_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->point[j] = LittleFloat(in->point[j]);
		}

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_NODES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	dqnode_t *out;
	const dnode_t *in;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dnode_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqnode_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleShort(in->mins[j]);
			out->maxs[j] = LittleShort(in->maxs[j]);
		}

		out->planenum = LittleLong(in->planenum) & 0xFFFFFFFF;
		out->firstface = LittleShort(in->firstface) & 0xFFFF;
		out->numfaces = LittleShort(in->numfaces) & 0xFFFF;

		for (j = 0; j < 2; j++)
		{
			out->children[j] = LittleLong(in->children[j]);
		}

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_QBSP_NODES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dqnode_t *in;
	dqnode_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dqnode_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqnode_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleFloat(in->mins[j]);
			out->maxs[j] = LittleFloat(in->maxs[j]);
		}

		out->planenum = LittleLong(in->planenum) & 0xFFFFFFFF;
		out->firstface = LittleLong(in->firstface) & 0xFFFFFFFF;
		out->numfaces = LittleLong(in->numfaces) & 0xFFFFFFFF;

		for (j = 0; j < 2; j++)
		{
			out->children[j] = LittleLong(in->children[j]);
		}

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP46_NODES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dq3node_t *in;
	dqnode_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq3node_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqnode_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleFloat(in->mins[j]);
			out->maxs[j] = LittleFloat(in->maxs[j]);
		}

		out->planenum = LittleLong(in->planenum) & 0xFFFFFFFF;
		out->firstface = 0;
		out->numfaces = 0;

		for (j = 0; j < 2; j++)
		{
			out->children[j] = LittleLong(in->children[j]);
		}

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_MATERIALS_TEXINFO(xtexinfo_t *out, size_t count)
{
	/* optech2: each texture's material once: a big map names the same few
	   hundred textures in tens of thousands of texinfos, and every load of
	   textures/<name>.mat searched every game folder (most have none). The
	   table holds the first texinfo with each name; later ones copy it. */
	enum
	{
		MATERIAL_SEEN_SIZE = 8192
	}; /* a power of two */
	static int first[MATERIAL_SEEN_SIZE]; /* texinfo index + 1, 0 = empty */
	static qboolean has_file[MATERIAL_SEEN_SIZE]; /* that texinfo's texture has a .mat */
	xtexinfo_t *start = out;
	int seen = 0;
	size_t i;

	memset(first, 0, sizeof(first));
	memset(has_file, 0, sizeof(has_file));

	for (i = 0; i < count; i++)
	{
		if (out->texture[0])
		{
			unsigned hash = 2166136261u, slot;
			const char *c;
			qboolean copied = false;

			for (c = out->texture; *c; c++)
			{
				hash = (hash ^ (unsigned char)*c) * 16777619u;
			}

			for (slot = hash & (MATERIAL_SEEN_SIZE - 1); first[slot]; slot = (slot + 1) & (MATERIAL_SEEN_SIZE - 1))
			{
				const xtexinfo_t *earlier = start + (first[slot] - 1);

				if (!strcmp(earlier->texture, out->texture))
				{
					/* its .mat (if any) is the earlier one's, already read; the
					   texture patterns below give the same result again */
					if (has_file[slot])
					{
						memcpy(out->material, earlier->material, sizeof(out->material));
					}

					copied = true;
					break;
				}
			}

			if (!copied)
			{
				char material_path[80];
				byte *raw;
				int len;

				snprintf(material_path, sizeof(material_path), "textures/%s.mat", out->texture);

				/* load the file */
				len = FS_LoadFile(material_path, (void **)&raw);
				if (len > 0)
				{
					int j;

					j = Q_min(sizeof(out->material) - 1, len);
					memcpy(out->material, raw, j);
					out->material[j] = 0;

					FS_FreeFile(raw);
				}

				if (seen < MATERIAL_SEEN_SIZE * 3 / 4)
				{
					first[slot] = (int)i + 1;
					has_file[slot] = (len > 0);
					seen++;
				}
			}

			/* optech2: a material file's texture patterns win */
			Mat_TextureMaterial(out->texture, out->material);
		}

		out++;
	}
}

/*
 * Only bspx maps in ReRelease has SURF_NODRAW correctly set,
 * other maps could by set flag by mistake or some custom unknown logic
 */
static void
Mod_Load2QBSP_TEXINFO_NOBSPX(byte *outbuf, dheader_t *outheader)
{
	xtexinfo_t *out;
	size_t i, count;

	count = outheader->lumps[LUMP_TEXINFO].filelen / sizeof(xtexinfo_t);
	out = (xtexinfo_t *)(outbuf + outheader->lumps[LUMP_TEXINFO].fileofs);
	for (i = 0; i < count; i++)
	{
		out->flags &= ~SURF_NODRAW;
		out++;
	}
}

static void
Mod_Load2QBSP_IBSP_TEXINFO(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const texinfo_t *in;
	xtexinfo_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (texinfo_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (xtexinfo_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j, inflags;

		for (j = 0; j < 4; j++)
		{
			out->vecs[0][j] = LittleFloat(in->vecs[0][j]);
			out->vecs[1][j] = LittleFloat(in->vecs[1][j]);
		}

		inflags = LittleLong(in->flags);
		out->flags = Mod_LoadSurfConvertFlags(inflags, maptype);
		out->nexttexinfo = LittleLong(in->nexttexinfo);
		memset(out->material, 0, sizeof(out->material));
		Mod_LoadMaterialConvertFlags(inflags, maptype, out->material);
		Q_strlcpy(out->texture, in->texture,
			Q_min(sizeof(out->texture), sizeof(in->texture)));

		/* Fix backslashes */
		Q_replacebackslash(out->texture);

		out++;
		in++;
	}

	Mod_Load2QBSP_MATERIALS_TEXINFO(
		(xtexinfo_t *)(outbuf + outheader->lumps[outlumppos].fileofs), count);
}

static void
Mod_Load2QBSP_IBSP_XTEXINFO(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const xtexinfo_t *in;
	xtexinfo_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (xtexinfo_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (xtexinfo_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j, inflags;

		for (j = 0; j < 4; j++)
		{
			out->vecs[0][j] = LittleFloat(in->vecs[0][j]);
			out->vecs[1][j] = LittleFloat(in->vecs[1][j]);
		}

		inflags = LittleLong(in->flags);
		out->flags = Mod_LoadSurfConvertFlags(inflags, maptype);
		out->nexttexinfo = LittleLong(in->nexttexinfo);
		Q_strlcpy(out->material, in->material,
			Q_min(sizeof(out->material), sizeof(in->material)));
		Q_strlcpy(out->texture, in->texture,
			Q_min(sizeof(out->texture), sizeof(in->texture)));

		/* Fix backslashes */
		Q_replacebackslash(out->texture);

		out++;
		in++;
	}

	Mod_Load2QBSP_MATERIALS_TEXINFO(
		(xtexinfo_t *)(outbuf + outheader->lumps[outlumppos].fileofs), count);
}

static void
Mod_Load2QBSP_IBSP46_TEXINFO(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dshader_t *in;
	xtexinfo_t *out;
	int i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dshader_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (xtexinfo_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		memset(out->vecs, 0, sizeof(out->vecs));

		out->flags = Mod_LoadSurfConvertFlags(LittleLong(in->surface_flags), maptype);
		out->nexttexinfo = -1;
		Q_strlcpy(out->texture, in->shader,
			Q_min(sizeof(out->texture), sizeof(in->shader)));

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_FACES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const dface_t *in;
	dqface_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dface_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqface_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->planenum = LittleShort(in->planenum) & 0xFFFF;
		out->side = LittleShort(in->side) & 0xFFFF;
		out->firstedge = LittleLong(in->firstedge) & 0xFFFFFFFF;
		out->numedges = LittleShort(in->numedges) & 0xFFFF;
		out->texinfo = LittleShort(in->texinfo);
		memcpy(out->styles, in->styles, Q_min(sizeof(out->styles), sizeof(in->styles)));
		out->lightofs = LittleLong(in->lightofs);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_QBSP_FACES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const dqface_t *in;
	dqface_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dqface_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqface_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->planenum = LittleLong(in->planenum) & 0xFFFFFFFF;
		out->side = LittleLong(in->side) & 0xFFFFFFFF;
		out->firstedge = LittleLong(in->firstedge) & 0xFFFFFFFF;
		out->numedges = LittleLong(in->numedges) & 0xFFFFFFFF;
		out->texinfo = LittleLong(in->texinfo);
		memcpy(out->styles, in->styles, Q_min(sizeof(out->styles), sizeof(in->styles)));
		out->lightofs = LittleLong(in->lightofs);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_LEAFS(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const dleaf_t *in;
	dqleaf_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dleaf_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqleaf_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleShort(in->mins[j]);
			out->maxs[j] = LittleShort(in->maxs[j]);
		}

		out->contents = Mod_LoadContentConvertFlags(LittleLong(in->contents), maptype);
		out->cluster = LittleShort(in->cluster);
		out->area = LittleShort(in->area);

		/* make unsigned long from signed short */
		out->firstleafface = LittleShort(in->firstleafface) & 0xFFFF;
		out->numleaffaces = LittleShort(in->numleaffaces) & 0xFFFF;
		out->firstleafbrush = LittleShort(in->firstleafbrush) & 0xFFFF;
		out->numleafbrushes = LittleShort(in->numleafbrushes) & 0xFFFF;

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_QBSP_LEAFS(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const dqleaf_t *in;
	dqleaf_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dqleaf_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqleaf_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleFloat(in->mins[j]);
			out->maxs[j] = LittleFloat(in->maxs[j]);
		}

		out->contents = Mod_LoadContentConvertFlags(LittleLong(in->contents), maptype);
		out->cluster = LittleLong(in->cluster);
		out->area = LittleLong(in->area);

		/* make unsigned long */
		out->firstleafface = LittleLong(in->firstleafface) & 0xFFFFFFFF;
		out->numleaffaces = LittleLong(in->numleaffaces) & 0xFFFFFFFF;
		out->firstleafbrush = LittleLong(in->firstleafbrush) & 0xFFFFFFFF;
		out->numleafbrushes = LittleLong(in->numleafbrushes) & 0xFFFFFFFF;

		out++;
		in++;
	}
}

#define BSP46_PATCH_STEPS 4
#define BSP46_LIGHTMAP_SIZE (128 * 128 * 3)
#define BSP46_TEXCOORD_SCALE 64.0f

static qboolean
Mod_Load2QBSP_IBSP46_SurfaceIsPatch(const dq3surface_t *surface)
{
	return LittleLong(surface->type) == 2;
}

static size_t
Mod_Load2QBSP_IBSP46_PatchCellCount(const dq3surface_t *surface)
{
	int width, height;

	if (!Mod_Load2QBSP_IBSP46_SurfaceIsPatch(surface))
	{
		return 0;
	}

	width = LittleLong(surface->patch_width);
	height = LittleLong(surface->patch_height);
	if ((width < 3) || (height < 3) || !(width & 1) || !(height & 1))
	{
		return 0;
	}

	return (size_t)((width - 1) / 2) * ((height - 1) / 2);
}

static size_t
Mod_Load2QBSP_IBSP46_SurfaceVertexCount(const dq3surface_t *surface)
{
	return Mod_Load2QBSP_IBSP46_PatchCellCount(surface) *
		   (BSP46_PATCH_STEPS + 1) * (BSP46_PATCH_STEPS + 1);
}

static int
Mod_Load2QBSP_IBSP46_Lightofs(const dq3surface_t *surface, const lump_t *lumps)
{
	int lightmapnum, numlightmaps;

	if (lumps[LUMP_BSP46_LIGHTMAPS].filelen % BSP46_LIGHTMAP_SIZE)
	{
		return -1;
	}

	lightmapnum = LittleLong(surface->lightmapnum);
	if (lightmapnum < 0)
	{
		return -1;
	}

	numlightmaps = lumps[LUMP_BSP46_LIGHTMAPS].filelen / BSP46_LIGHTMAP_SIZE;
	if (lightmapnum >= numlightmaps)
	{
		return -1;
	}

	return lightmapnum * BSP46_LIGHTMAP_SIZE;
}

static qboolean
Mod_Load2QBSP_IBSP46_SolveTexVec(const vec3_t p0, const vec3_t p1,
	const vec3_t p2, float tc0, float tc1, float tc2, float out[4])
{
	double a[3][4];
	vec3_t dp1, dp2, normal;
	int i, j;

	VectorSubtract(p1, p0, dp1);
	VectorSubtract(p2, p0, dp2);
	CrossProduct(dp1, dp2, normal);
	if (VectorNormalize(normal) == 0.0f)
	{
		return false;
	}

	for (i = 0; i < 3; i++)
	{
		a[0][i] = dp1[i];
		a[1][i] = dp2[i];
		a[2][i] = normal[i];
	}

	a[0][3] = (double)(tc1 - tc0) * BSP46_TEXCOORD_SCALE; /* optech2: in double, a[] is double */
	a[1][3] = (double)(tc2 - tc0) * BSP46_TEXCOORD_SCALE;
	a[2][3] = 0.0;

	for (i = 0; i < 3; i++)
	{
		int pivot = i;
		for (j = i + 1; j < 3; j++)
		{
			if (fabs(a[j][i]) > fabs(a[pivot][i]))
			{
				pivot = j;
			}
		}

		if (fabs(a[pivot][i]) < 0.0001)
		{
			return false;
		}

		if (pivot != i)
		{
			for (j = i; j < 4; j++)
			{
				double tmp;

				tmp = a[i][j];
				a[i][j] = a[pivot][j];
				a[pivot][j] = tmp;
			}
		}

		for (j = i + 1; j < 3; j++)
		{
			double scale;
			int k;

			scale = a[j][i] / a[i][i];
			for (k = i; k < 4; k++)
			{
				a[j][k] -= a[i][k] * scale;
			}
		}
	}

	for (i = 2; i >= 0; i--)
	{
		double value;

		value = a[i][3];
		for (j = i + 1; j < 3; j++)
		{
			value -= a[i][j] * out[j];
		}

		out[i] = value / a[i][i];
	}

	out[3] = tc0 * BSP46_TEXCOORD_SCALE - DotProduct(out, p0);
	return true;
}

static size_t
Mod_Load2QBSP_IBSP46_SurfaceTriangleCount(const dq3surface_t *surface)
{
	int type, numindexes, numverts;

	type = LittleLong(surface->type);
	if (type == 2)
	{
		return Mod_Load2QBSP_IBSP46_PatchCellCount(surface) *
			   BSP46_PATCH_STEPS * BSP46_PATCH_STEPS * 2;
	}

	if ((type != 1) && (type != 3))
	{
		return 0;
	}

	numindexes = LittleLong(surface->numindexes);
	if (numindexes >= 3)
	{
		return numindexes / 3;
	}

	numverts = LittleLong(surface->numverts);
	if (numverts >= 3)
	{
		return numverts - 2;
	}

	return 0;
}

static size_t
Mod_Load2QBSP_IBSP46_TotalVertexes(const byte *inbuf, const lump_t *lumps)
{
	const dq3surface_t *surfaces;
	size_t i, count, vertexes;

	if (lumps[LUMP_BSP46_SURFACES].filelen % sizeof(dq3surface_t))
	{
		return 0;
	}

	count = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(dq3surface_t);
	surfaces = (dq3surface_t *)(inbuf + lumps[LUMP_BSP46_SURFACES].fileofs);

	vertexes = 0;
	for (i = 0; i < count; i++)
	{
		vertexes += Mod_Load2QBSP_IBSP46_SurfaceVertexCount(&surfaces[i]);
	}

	return vertexes;
}

static size_t
Mod_Load2QBSP_IBSP46_SurfaceFirstFace(const dq3surface_t *surfaces, int surface_index)
{
	size_t firstface;
	int i;

	firstface = 0;
	for (i = 0; i < surface_index; i++)
	{
		firstface += Mod_Load2QBSP_IBSP46_SurfaceTriangleCount(&surfaces[i]);
	}

	return firstface;
}

static size_t
Mod_Load2QBSP_IBSP46_TotalFaces(const byte *inbuf, const lump_t *lumps)
{
	const dq3surface_t *surfaces;
	size_t i, count, faces;

	if (lumps[LUMP_BSP46_SURFACES].filelen % sizeof(dq3surface_t))
	{
		return 0;
	}

	count = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(dq3surface_t);
	surfaces = (dq3surface_t *)(inbuf + lumps[LUMP_BSP46_SURFACES].fileofs);

	faces = 0;
	for (i = 0; i < count; i++)
	{
		faces += Mod_Load2QBSP_IBSP46_SurfaceTriangleCount(&surfaces[i]);
	}

	return faces;
}

static size_t
Mod_Load2QBSP_IBSP46_TotalLeafFaces(const byte *inbuf, const lump_t *lumps)
{
	const dq3surface_t *surfaces;
	const dq3leaf_t *leafs;
	const int *leafsurfaces;
	size_t total;
	int i, j, count_leafs, count_leafsurfaces, count_surfaces;

	if ((lumps[LUMP_BSP46_SURFACES].filelen % sizeof(dq3surface_t)) ||
		(lumps[LUMP_BSP46_LEAFS].filelen % sizeof(dq3leaf_t)) ||
		(lumps[LUMP_BSP46_LEAFSURFACES].filelen % sizeof(int)))
	{
		return 0;
	}

	count_surfaces = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(dq3surface_t);
	count_leafs = lumps[LUMP_BSP46_LEAFS].filelen / sizeof(dq3leaf_t);
	count_leafsurfaces = lumps[LUMP_BSP46_LEAFSURFACES].filelen / sizeof(int);
	surfaces = (dq3surface_t *)(inbuf + lumps[LUMP_BSP46_SURFACES].fileofs);
	leafs = (dq3leaf_t *)(inbuf + lumps[LUMP_BSP46_LEAFS].fileofs);
	leafsurfaces = (int *)(inbuf + lumps[LUMP_BSP46_LEAFSURFACES].fileofs);

	total = 0;
	for (i = 0; i < count_leafs; i++)
	{
		int firstleafface, numleaffaces;

		firstleafface = LittleLong(leafs[i].firstleafface);
		numleaffaces = LittleLong(leafs[i].numleaffaces);
		if ((firstleafface < 0) || (numleaffaces < 0) ||
			((firstleafface + numleaffaces) > count_leafsurfaces))
		{
			continue;
		}

		for (j = 0; j < numleaffaces; j++)
		{
			int surface_index;

			surface_index = LittleLong(leafsurfaces[firstleafface + j]);
			if ((surface_index < 0) || (surface_index >= count_surfaces))
			{
				continue;
			}

			total += Mod_Load2QBSP_IBSP46_SurfaceTriangleCount(&surfaces[surface_index]);
		}
	}

	return total;
}

static void
Mod_Load2QBSP_IBSP46_LEAFS(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	int i, count, count_leafbrush, count_brush, count_shader, count_leafsurface;
	const int *in_leafsurface;
	const int *in_leafbrush;
	const dq3brush_t *in_brush;
	const dshader_t *in_shader;
	const dq3surface_t *in_surface;
	const dq3leaf_t *in;
	dqleaf_t *out;
	int count_surface;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq3leaf_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqleaf_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	count_leafbrush = lumps[LUMP_BSP46_LEAFBRUSHES].filelen / sizeof(int);
	in_leafbrush = (int *)(inbuf + lumps[LUMP_BSP46_LEAFBRUSHES].fileofs);
	count_leafsurface = lumps[LUMP_BSP46_LEAFSURFACES].filelen / sizeof(int);
	in_leafsurface = (int *)(inbuf + lumps[LUMP_BSP46_LEAFSURFACES].fileofs);

	count_brush = lumps[LUMP_BSP46_BRUSHES].filelen / sizeof(dq3brush_t);
	in_brush = (dq3brush_t *)(inbuf + lumps[LUMP_BSP46_BRUSHES].fileofs);

	count_shader = lumps[LUMP_BSP46_SHADERS].filelen / sizeof(dshader_t);
	in_shader = (dshader_t *)(inbuf + lumps[LUMP_BSP46_SHADERS].fileofs);
	count_surface = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(dq3surface_t);
	in_surface = (dq3surface_t *)(inbuf + lumps[LUMP_BSP46_SURFACES].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;
		int firstleafface, numleaffaces, face_index;
		int firstleafbrush, numleafbrushes, leafbrush_index;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleLong(in->mins[j]);
			out->maxs[j] = LittleLong(in->maxs[j]);
		}

		out->cluster = LittleLong(in->cluster);
		out->area = LittleLong(in->area);

		firstleafface = LittleLong(in->firstleafface);
		numleaffaces = LittleLong(in->numleaffaces);
		if ((firstleafface < 0) || (numleaffaces < 0) ||
			((firstleafface + numleaffaces) > count_leafsurface))
		{
			Com_Error(ERR_DROP, "%s: Incorrect leafface range %d + %d > %d",
				__func__, firstleafface, numleaffaces, count_leafsurface);
			return;
		}

		out->firstleafface = 0;
		for (j = 0; j < i; j++)
		{
			int prev_first, prev_count, k;

			prev_first = LittleLong(((const dq3leaf_t *)(inbuf +
														 lumps[inlumppos].fileofs))[j]
					.firstleafface);
			prev_count = LittleLong(((const dq3leaf_t *)(inbuf +
														 lumps[inlumppos].fileofs))[j]
					.numleaffaces);
			if ((prev_first < 0) || (prev_count < 0) ||
				((prev_first + prev_count) > count_leafsurface))
			{
				Com_Error(ERR_DROP, "%s: Incorrect leafface range %d + %d > %d",
					__func__, prev_first, prev_count, count_leafsurface);
				return;
			}

			for (k = 0; k < prev_count; k++)
			{
				face_index = LittleLong(in_leafsurface[prev_first + k]);
				if ((face_index < 0) || (face_index >= count_surface))
				{
					Com_Error(ERR_DROP, "%s: Incorrect leafface index %d",
						__func__, face_index);
					return;
				}

				out->firstleafface +=
					Mod_Load2QBSP_IBSP46_SurfaceTriangleCount(&in_surface[face_index]);
			}
		}

		out->numleaffaces = 0;
		for (j = 0; j < numleaffaces; j++)
		{
			face_index = LittleLong(in_leafsurface[firstleafface + j]);
			if ((face_index < 0) || (face_index >= count_surface))
			{
				Com_Error(ERR_DROP, "%s: Incorrect leafface index %d",
					__func__, face_index);
				return;
			}

			out->numleaffaces +=
				Mod_Load2QBSP_IBSP46_SurfaceTriangleCount(&in_surface[face_index]);
		}

		out->firstleafbrush = LittleLong(in->firstleafbrush) & 0xFFFFFFFF;
		out->numleafbrushes = LittleLong(in->numleafbrushes) & 0xFFFFFFFF;
		out->contents = 0;

		/* get content flags */
		firstleafbrush = LittleLong(in->firstleafbrush);
		numleafbrushes = LittleLong(in->numleafbrushes);
		if ((firstleafbrush < 0) || (numleafbrushes < 0) ||
			((firstleafbrush + numleafbrushes) > count_leafbrush))
		{
			Com_Error(ERR_DROP, "%s: Incorrect brushleaf range %d + %d > %d",
				__func__, firstleafbrush, numleafbrushes, count_leafbrush);
			return;
		}

		for (leafbrush_index = 0; leafbrush_index < numleafbrushes; leafbrush_index++)
		{
			int brushleaf_index = firstleafbrush + leafbrush_index;
			int brush_index = LittleLong(in_leafbrush[brushleaf_index]);
			int shader_index;

			if ((brush_index < 0) || (brush_index >= count_brush))
			{
				Com_Error(ERR_DROP, "%s: Incorrect brush index %d > %d",
					__func__, brush_index, count_brush);
				return;
			}

			shader_index = LittleLong(in_brush[brush_index].shader_index) & 0xFFFFFFFF;
			if (shader_index >= count_shader)
			{
				Com_Error(ERR_DROP, "%s: Incorrect shader index %d > %d",
					__func__, shader_index, count_shader);
				return;
			}

			out->contents |= Mod_LoadContentConvertFlags(
				LittleLong(in_shader[shader_index].content_flags), maptype);
		}

		if (!(out->contents & (CONTENTS_SOLID | CONTENTS_LAVA | CONTENTS_SLIME |
								  CONTENTS_WATER | CONTENTS_MIST)))
		{
			out->contents = 0;
		}

		if ((i == 0) && !out->contents)
		{
			out->contents = CONTENTS_SOLID;
		}

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_LEAFFACES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const short *in;
	int *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (short *)(inbuf + lumps[inlumppos].fileofs);
	out = (int *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		*out = LittleShort(*in) & 0xFFFF;

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_QBSP_LEAFFACES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const int *in;
	int *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (int *)(inbuf + lumps[inlumppos].fileofs);
	out = (int *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		*out = LittleLong(*in) & 0xFFFFFFFF;

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_LEAFBRUSHES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const short *in;
	int *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (short *)(inbuf + lumps[inlumppos].fileofs);
	out = (int *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		*out = LittleShort(*in);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_EDGES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dedge_t *in;
	dqedge_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dedge_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqedge_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->v[0] = (unsigned short)LittleShort(in->v[0]);
		out->v[1] = (unsigned short)LittleShort(in->v[1]);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_QBSP_EDGES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dqedge_t *in;
	dqedge_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dqedge_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqedge_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->v[0] = (unsigned int)LittleLong(in->v[0]);
		out->v[1] = (unsigned int)LittleLong(in->v[1]);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP46_VERTEXES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const q3drawvert_t *in;
	size_t i, count;
	dvertex_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (q3drawvert_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dvertex_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->point[j] = LittleFloat(in->xyz[j]);
		}

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_MODELS(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dmodel_t *in;
	dmodel_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dmodel_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dmodel_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleFloat(in->mins[j]);
			out->maxs[j] = LittleFloat(in->maxs[j]);
			out->origin[j] = LittleFloat(in->origin[j]);
		}

		out->headnode = LittleLong(in->headnode);
		out->firstface = LittleLong(in->firstface);
		out->numfaces = LittleLong(in->numfaces);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP46_MODELS(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const dq3surface_t *surfaces;
	const dq3model_t *in;
	dmodel_t *out;
	int count_surfaces;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq3model_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dmodel_t *)(outbuf + outheader->lumps[outlumppos].fileofs);
	count_surfaces = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(dq3surface_t);
	surfaces = (dq3surface_t *)(inbuf + lumps[LUMP_BSP46_SURFACES].fileofs);

	for (i = 0; i < count; i++)
	{
		int j, firstface, numfaces;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleFloat(in->mins[j]);
			out->maxs[j] = LittleFloat(in->maxs[j]);
			out->origin[j] = (out->mins[j] + out->maxs[j]);
		}

		firstface = LittleLong(in->firstface);
		numfaces = LittleLong(in->numfaces);
		if ((firstface < 0) || (numfaces < 0) ||
			((firstface + numfaces) > count_surfaces))
		{
			Com_Error(ERR_DROP, "%s: Incorrect BSP46 model face range %d + %d > %d",
				__func__, firstface, numfaces, count_surfaces);
			return;
		}

		out->headnode = 0;
		out->firstface = Mod_Load2QBSP_IBSP46_SurfaceFirstFace(surfaces, firstface);
		out->numfaces = Mod_Load2QBSP_IBSP46_SurfaceFirstFace(surfaces,
							firstface + numfaces) -
						out->firstface;

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_BRUSHES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dbrush_t *in;
	dbrush_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dbrush_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dbrush_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->firstside = LittleLong(in->firstside) & 0xFFFFFFFF;
		out->numsides = LittleLong(in->numsides) & 0xFFFFFFFF;
		out->contents = Mod_LoadContentConvertFlags(LittleLong(in->contents), maptype);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP46_BRUSHES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dshader_t *in_shader;
	const dq3brush_t *in;
	dbrush_t *out;
	int count_shader;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq3brush_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dbrush_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	count_shader = lumps[LUMP_BSP46_SHADERS].filelen / sizeof(dshader_t);
	in_shader = (dshader_t *)(inbuf + lumps[LUMP_BSP46_SHADERS].fileofs);

	for (i = 0; i < count; i++)
	{
		unsigned shader_index;

		out->firstside = LittleLong(in->firstside) & 0xFFFFFFFF;
		out->numsides = LittleLong(in->numsides) & 0xFFFFFFFF;
		out->contents = 0;

		/* get content flags */
		shader_index = LittleLong(in->shader_index) & 0xFFFFFFFF;
		if (shader_index >= count_shader)
		{
			Com_Error(ERR_DROP, "%s: Incorrect shader index %d > %d",
				__func__, shader_index, count_shader);
			return;
		}

		out->contents = Mod_LoadContentConvertFlags(
			LittleLong(in_shader[shader_index].content_flags), maptype);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_BRUSHSIDES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dbrushside_t *in;
	dqbrushside_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dbrushside_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqbrushside_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->planenum = LittleShort(in->planenum) & 0xFFFF;
		out->texinfo = LittleShort(in->texinfo);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_QBSP_BRUSHSIDES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dqbrushside_t *in;
	dqbrushside_t *out;
	size_t i, count;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dqbrushside_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqbrushside_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->planenum = LittleLong(in->planenum) & 0xFFFFFFFF;
		out->texinfo = LittleLong(in->texinfo);

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP_AREAS(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const darea_t *in;
	size_t i, count;
	darea_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (darea_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (darea_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->numareaportals = LittleLong(in->numareaportals);
		out->firstareaportal = LittleLong(in->firstareaportal);

		out++;
		in++;
	}
}

static size_t
Mod_Load2QBSP_AREAS_AdditionalSize(const lump_t *lumps)
{
	size_t result_size;

	/* Quake 1/Quake 3 does not have any areas, marks as single area */
	result_size = (sizeof(darea_t) + 3) & ~3;
	result_size += (sizeof(dareaportal_t) + 3) & ~3;

	return result_size;
}

static size_t
Mod_Load2QBSP_IBSP46_AdditionalSize(const byte *inbuf, const lump_t *lumps)
{
	size_t result_size, face_count, leafface_count, vertex_count, surface_count;

	face_count = Mod_Load2QBSP_IBSP46_TotalFaces(inbuf, lumps);
	leafface_count = Mod_Load2QBSP_IBSP46_TotalLeafFaces(inbuf, lumps);
	vertex_count = Mod_Load2QBSP_IBSP46_TotalVertexes(inbuf, lumps);
	surface_count = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(dq3surface_t);

	result_size = surface_count * sizeof(xtexinfo_t);
	result_size += lumps[LUMP_BSP46_LIGHTMAPS].filelen;
	result_size += vertex_count * sizeof(dvertex_t);
	result_size += face_count * sizeof(dqface_t);
	result_size += (face_count * 3 + 1) * sizeof(dqedge_t);
	result_size += face_count * 3 * sizeof(int);
	result_size += leafface_count * sizeof(int);

	return result_size;
}

static size_t
Mod_Load2QBSP_AREAS_SetLumps(size_t ofs, const lump_t *lumps, lump_t *outlumps)
{
	/* Areas */
	outlumps[LUMP_AREAS].fileofs = ofs;
	outlumps[LUMP_AREAS].filelen =
		(sizeof(darea_t) + 3) & ~3;
	ofs += outlumps[LUMP_AREAS].filelen;

	/* Areas Portals */
	outlumps[LUMP_AREAPORTALS].fileofs = ofs;
	outlumps[LUMP_AREAPORTALS].filelen =
		(sizeof(dareaportal_t) + 3) & ~3;
	ofs += outlumps[LUMP_AREAPORTALS].filelen;

	return ofs;
}

static size_t
Mod_Load2QBSP_IBSP46_SetLumps(size_t ofs, const byte *inbuf,
	const lump_t *lumps, lump_t *outlumps)
{
	size_t face_count, leafface_count, vertex_count, surface_count;
	int i;

	face_count = Mod_Load2QBSP_IBSP46_TotalFaces(inbuf, lumps);
	leafface_count = Mod_Load2QBSP_IBSP46_TotalLeafFaces(inbuf, lumps);
	vertex_count = Mod_Load2QBSP_IBSP46_TotalVertexes(inbuf, lumps);
	surface_count = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(dq3surface_t);

	outlumps[LUMP_TEXINFO].filelen += surface_count * sizeof(xtexinfo_t);
	outlumps[LUMP_VERTEXES].filelen += vertex_count * sizeof(dvertex_t);
	outlumps[LUMP_LIGHTING].filelen = lumps[LUMP_BSP46_LIGHTMAPS].filelen;
	outlumps[LUMP_FACES].filelen = face_count * sizeof(dqface_t);
	outlumps[LUMP_EDGES].filelen = (face_count * 3 + 1) * sizeof(dqedge_t);
	outlumps[LUMP_SURFEDGES].filelen = face_count * 3 * sizeof(int);
	outlumps[LUMP_LEAFFACES].filelen = leafface_count * sizeof(int);

	ofs = sizeof(dheader_t);
	for (i = 0; i < HEADER_LUMPS; i++)
	{
		if (outlumps[i].filelen)
		{
			outlumps[i].fileofs = ofs;
			ofs += outlumps[i].filelen;
		}
	}

	return ofs;
}

static void
Mod_Load2QBSP_AREAS_Fix(const char *name, maptype_t maptype, const lump_t *lumps,
	const dheader_t *outheader, const byte *inbuf, byte *outbuf)
{
	size_t size;
	byte *out;

	/* Areas */
	size = outheader->lumps[LUMP_AREAS].filelen;
	out = (byte *)(outbuf + outheader->lumps[LUMP_AREAS].fileofs);
	memset(out, 0, size);

	/* Areas Portals */
	size = outheader->lumps[LUMP_AREAPORTALS].filelen;
	out = (byte *)(outbuf + outheader->lumps[LUMP_AREAPORTALS].fileofs);
	memset(out, 0, size);
}

static void
Mod_Load2QBSP_IBSP46_EvalPatchPoint(const q3drawvert_t *drawverts,
	int firstvert, int width, int cell_x, int cell_y, int step_x, int step_y,
	dvertex_t *out)
{
	float bu[3], bv[3], u, v;
	int i, j, k;

	u = (float)step_x / BSP46_PATCH_STEPS;
	v = (float)step_y / BSP46_PATCH_STEPS;
	bu[0] = (1.0f - u) * (1.0f - u);
	bu[1] = 2.0f * u * (1.0f - u);
	bu[2] = u * u;
	bv[0] = (1.0f - v) * (1.0f - v);
	bv[1] = 2.0f * v * (1.0f - v);
	bv[2] = v * v;

	VectorClear(out->point);
	for (i = 0; i < 3; i++)
	{
		for (j = 0; j < 3; j++)
		{
			const q3drawvert_t *vert;
			float weight;

			vert = &drawverts[firstvert + (cell_y * 2 + j) * width + cell_x * 2 + i];
			weight = bu[i] * bv[j];
			for (k = 0; k < 3; k++)
			{
				out->point[k] += LittleFloat(vert->xyz[k]) * weight;
			}
		}
	}
}

static void
Mod_Load2QBSP_IBSP46_SurfaceTexinfo(xtexinfo_t *out, const xtexinfo_t *shader,
	const dq3surface_t *surface, const q3drawvert_t *drawverts,
	const int *drawindexes, int count_vertexes, int count_indexes)
{
	int i, firstvert, firstindex, numindexes, type, width;
	int verts[3];
	vec3_t points[3];
	float svec[4], tvec[4];

	memcpy(out, shader, sizeof(*out));
	out->nexttexinfo = -1;

	firstvert = LittleLong(surface->firstvert);
	firstindex = LittleLong(surface->firstindex);
	numindexes = LittleLong(surface->numindexes);
	type = LittleLong(surface->type);
	width = LittleLong(surface->patch_width);

	if ((type != 2) && (numindexes >= 3) &&
		(firstindex >= 0) && ((firstindex + 2) < count_indexes))
	{
		for (i = 0; i < 3; i++)
		{
			verts[i] = firstvert + LittleLong(drawindexes[firstindex + i]);
		}
	}
	else if ((type == 2) && (width >= 3))
	{
		verts[0] = firstvert;
		verts[1] = firstvert + 1;
		verts[2] = firstvert + width;
	}
	else
	{
		verts[0] = firstvert;
		verts[1] = firstvert + 1;
		verts[2] = firstvert + 2;
	}

	for (i = 0; i < 3; i++)
	{
		int j;

		if ((verts[i] < 0) || (verts[i] >= count_vertexes))
		{
			memset(out->vecs, 0, sizeof(out->vecs));
			out->vecs[0][0] = 1.0f;
			out->vecs[1][1] = 1.0f;
			return;
		}

		for (j = 0; j < 3; j++)
		{
			points[i][j] = LittleFloat(drawverts[verts[i]].xyz[j]);
		}
	}

	if (!Mod_Load2QBSP_IBSP46_SolveTexVec(points[0], points[1], points[2],
			LittleFloat(drawverts[verts[0]].st[0]),
			LittleFloat(drawverts[verts[1]].st[0]),
			LittleFloat(drawverts[verts[2]].st[0]), svec) ||
		!Mod_Load2QBSP_IBSP46_SolveTexVec(points[0], points[1], points[2],
			LittleFloat(drawverts[verts[0]].st[1]),
			LittleFloat(drawverts[verts[1]].st[1]),
			LittleFloat(drawverts[verts[2]].st[1]), tvec))
	{
		memset(out->vecs, 0, sizeof(out->vecs));
		out->vecs[0][0] = 1.0f;
		out->vecs[1][1] = 1.0f;
		return;
	}

	for (i = 0; i < 4; i++)
	{
		out->vecs[0][i] = svec[i];
		out->vecs[1][i] = tvec[i];
	}
}

static void
Mod_Load2QBSP_IBSP46_Fix(const char *name, maptype_t maptype, const lump_t *lumps,
	const dheader_t *outheader, const byte *inbuf, byte *outbuf)
{
	const dq3surface_t *surfaces;
	const q3drawvert_t *drawverts;
	const dq3leaf_t *leafs;
	const int *drawindexes, *leafsurfaces;
	dvertex_t *out_vertexes;
	xtexinfo_t *out_texinfo;
	dqface_t *out_faces;
	dqedge_t *out_edges;
	int *out_surfedges, *out_leaffaces;
	size_t out_face, out_leafface, out_vertex;
	int i, count_surfaces, count_vertexes, count_indexes;
	int count_leafs, count_leafsurfaces, count_shaders;

	if ((lumps[LUMP_BSP46_SURFACES].filelen % sizeof(dq3surface_t)) ||
		(lumps[LUMP_BSP46_DRAWVERTS].filelen % sizeof(q3drawvert_t)) ||
		(lumps[LUMP_BSP46_DRAWINDEXES].filelen % sizeof(int)) ||
		(lumps[LUMP_BSP46_LEAFS].filelen % sizeof(dq3leaf_t)) ||
		(lumps[LUMP_BSP46_LEAFSURFACES].filelen % sizeof(int)) ||
		(lumps[LUMP_BSP46_LIGHTMAPS].filelen % BSP46_LIGHTMAP_SIZE) ||
		(lumps[LUMP_BSP46_SHADERS].filelen % sizeof(dshader_t)))
	{
		Com_Error(ERR_DROP, "%s: Map %s has incorrect BSP46 lump sizes",
			__func__, name);
		return;
	}

	count_surfaces = lumps[LUMP_BSP46_SURFACES].filelen / sizeof(dq3surface_t);
	count_vertexes = lumps[LUMP_BSP46_DRAWVERTS].filelen / sizeof(q3drawvert_t);
	count_indexes = lumps[LUMP_BSP46_DRAWINDEXES].filelen / sizeof(int);
	count_leafs = lumps[LUMP_BSP46_LEAFS].filelen / sizeof(dq3leaf_t);
	count_leafsurfaces = lumps[LUMP_BSP46_LEAFSURFACES].filelen / sizeof(int);
	count_shaders = lumps[LUMP_BSP46_SHADERS].filelen / sizeof(dshader_t);

	surfaces = (dq3surface_t *)(inbuf + lumps[LUMP_BSP46_SURFACES].fileofs);
	drawverts = (q3drawvert_t *)(inbuf + lumps[LUMP_BSP46_DRAWVERTS].fileofs);
	drawindexes = (int *)(inbuf + lumps[LUMP_BSP46_DRAWINDEXES].fileofs);
	leafs = (dq3leaf_t *)(inbuf + lumps[LUMP_BSP46_LEAFS].fileofs);
	leafsurfaces = (int *)(inbuf + lumps[LUMP_BSP46_LEAFSURFACES].fileofs);

	out_vertexes = (dvertex_t *)(outbuf + outheader->lumps[LUMP_VERTEXES].fileofs);
	out_texinfo = (xtexinfo_t *)(outbuf + outheader->lumps[LUMP_TEXINFO].fileofs);
	out_faces = (dqface_t *)(outbuf + outheader->lumps[LUMP_FACES].fileofs);
	out_edges = (dqedge_t *)(outbuf + outheader->lumps[LUMP_EDGES].fileofs);
	out_surfedges = (int *)(outbuf + outheader->lumps[LUMP_SURFEDGES].fileofs);
	out_leaffaces = (int *)(outbuf + outheader->lumps[LUMP_LEAFFACES].fileofs);
	memcpy(outbuf + outheader->lumps[LUMP_LIGHTING].fileofs,
		inbuf + lumps[LUMP_BSP46_LIGHTMAPS].fileofs,
		lumps[LUMP_BSP46_LIGHTMAPS].filelen);
	for (i = 0; i < count_surfaces; i++)
	{
		int texinfo;

		texinfo = LittleLong(surfaces[i].texinfo);
		if ((texinfo < 0) || (texinfo >= count_shaders))
		{
			Com_Error(ERR_DROP, "%s: Map %s has incorrect BSP46 surface texinfo %d",
				__func__, name, texinfo);
			return;
		}

		Mod_Load2QBSP_IBSP46_SurfaceTexinfo(&out_texinfo[count_shaders + i],
			&out_texinfo[texinfo], &surfaces[i], drawverts, drawindexes,
			count_vertexes, count_indexes);
	}

	memset(out_edges, 0, sizeof(*out_edges));
	out_face = 0;
	out_vertex = count_vertexes;
	for (i = 0; i < count_surfaces; i++)
	{
		const dq3surface_t *surface;
		size_t num_tris, tri;
		int firstvert, numverts, firstindex, numindexes, texinfo, type;
		int lightofs;

		surface = &surfaces[i];
		num_tris = Mod_Load2QBSP_IBSP46_SurfaceTriangleCount(surface);
		if (!num_tris)
		{
			continue;
		}

		firstvert = LittleLong(surface->firstvert);
		numverts = LittleLong(surface->numverts);
		firstindex = LittleLong(surface->firstindex);
		numindexes = LittleLong(surface->numindexes);
		texinfo = count_shaders + i;
		type = LittleLong(surface->type);
		lightofs = Mod_Load2QBSP_IBSP46_Lightofs(surface, lumps);

		if ((firstvert < 0) || (numverts < 0) ||
			((firstvert + numverts) > count_vertexes) ||
			(texinfo < 0) ||
			(texinfo >= (int)(outheader->lumps[LUMP_TEXINFO].filelen / sizeof(xtexinfo_t))))
		{
			Com_Error(ERR_DROP, "%s: Map %s has incorrect BSP46 surface %d",
				__func__, name, i);
			return;
		}

		if (type == 2)
		{
			int width, height, cell_x, cell_y, step_x, step_y;

			width = LittleLong(surface->patch_width);
			height = LittleLong(surface->patch_height);
			if ((width < 3) || (height < 3) || !(width & 1) || !(height & 1) ||
				(width * height > numverts))
			{
				Com_Error(ERR_DROP, "%s: Map %s has incorrect BSP46 patch surface %d",
					__func__, name, i);
				return;
			}

			for (cell_y = 0; cell_y < (height - 1) / 2; cell_y++)
			{
				for (cell_x = 0; cell_x < (width - 1) / 2; cell_x++)
				{
					size_t base_vertex = out_vertex;
					for (step_y = 0; step_y <= BSP46_PATCH_STEPS; step_y++)
					{
						for (step_x = 0; step_x <= BSP46_PATCH_STEPS; step_x++, out_vertex++)
						{
							Mod_Load2QBSP_IBSP46_EvalPatchPoint(drawverts, firstvert,
								width, cell_x, cell_y, step_x, step_y,
								&out_vertexes[out_vertex]);
						}
					}

					for (step_y = 0; step_y < BSP46_PATCH_STEPS; step_y++)
					{
						for (step_x = 0; step_x < BSP46_PATCH_STEPS; step_x++)
						{
							int patch_verts[4];
							int tri_verts[2][3];
							int tri_index;

							patch_verts[0] = base_vertex + step_y * (BSP46_PATCH_STEPS + 1) + step_x;
							patch_verts[1] = patch_verts[0] + 1;
							patch_verts[2] = patch_verts[0] + BSP46_PATCH_STEPS + 1;
							patch_verts[3] = patch_verts[2] + 1;

							tri_verts[0][0] = patch_verts[0];
							tri_verts[0][1] = patch_verts[2];
							tri_verts[0][2] = patch_verts[1];
							tri_verts[1][0] = patch_verts[1];
							tri_verts[1][1] = patch_verts[2];
							tri_verts[1][2] = patch_verts[3];

							for (tri_index = 0; tri_index < 2; tri_index++, out_face++)
							{
								size_t edge_index, surfedge_index;

								edge_index = out_face * 3 + 1;
								surfedge_index = out_face * 3;

								out_edges[edge_index + 0].v[0] = tri_verts[tri_index][0];
								out_edges[edge_index + 0].v[1] = tri_verts[tri_index][1];
								out_edges[edge_index + 1].v[0] = tri_verts[tri_index][1];
								out_edges[edge_index + 1].v[1] = tri_verts[tri_index][2];
								out_edges[edge_index + 2].v[0] = tri_verts[tri_index][2];
								out_edges[edge_index + 2].v[1] = tri_verts[tri_index][0];

								out_surfedges[surfedge_index + 0] = edge_index + 0;
								out_surfedges[surfedge_index + 1] = edge_index + 1;
								out_surfedges[surfedge_index + 2] = edge_index + 2;

								out_faces[out_face].planenum = 0;
								out_faces[out_face].side = 0;
								out_faces[out_face].firstedge = surfedge_index;
								out_faces[out_face].numedges = 3;
								out_faces[out_face].texinfo = texinfo;
								memset(out_faces[out_face].styles, 255,
									sizeof(out_faces[out_face].styles));
								out_faces[out_face].styles[0] = 0;
								out_faces[out_face].lightofs = lightofs;
							}
						}
					}
				}
			}

			continue;
		}

		if (numindexes >= 3 &&
			((firstindex < 0) || ((firstindex + (int)(num_tris * 3)) > count_indexes)))
		{
			Com_Error(ERR_DROP, "%s: Map %s has incorrect BSP46 indexes for surface %d",
				__func__, name, i);
			return;
		}

		for (tri = 0; tri < num_tris; tri++, out_face++)
		{
			int j, verts[3];
			size_t edge_index, surfedge_index;

			if (numindexes >= 3)
			{
				for (j = 0; j < 3; j++)
				{
					verts[j] = firstvert + LittleLong(drawindexes[firstindex + tri * 3 + j]);
				}
			}
			else
			{
				verts[0] = firstvert;
				verts[1] = firstvert + tri + 1;
				verts[2] = firstvert + tri + 2;
			}

			for (j = 0; j < 3; j++)
			{
				if ((verts[j] < 0) || (verts[j] >= count_vertexes))
				{
					Com_Error(ERR_DROP, "%s: Map %s has incorrect BSP46 vertex %d",
						__func__, name, verts[j]);
					return;
				}
			}

			edge_index = out_face * 3 + 1;
			surfedge_index = out_face * 3;

			out_edges[edge_index + 0].v[0] = verts[0];
			out_edges[edge_index + 0].v[1] = verts[1];
			out_edges[edge_index + 1].v[0] = verts[1];
			out_edges[edge_index + 1].v[1] = verts[2];
			out_edges[edge_index + 2].v[0] = verts[2];
			out_edges[edge_index + 2].v[1] = verts[0];

			out_surfedges[surfedge_index + 0] = edge_index + 0;
			out_surfedges[surfedge_index + 1] = edge_index + 1;
			out_surfedges[surfedge_index + 2] = edge_index + 2;

			out_faces[out_face].planenum = 0;
			out_faces[out_face].side = 0;
			out_faces[out_face].firstedge = surfedge_index;
			out_faces[out_face].numedges = 3;
			out_faces[out_face].texinfo = texinfo;
			memset(out_faces[out_face].styles, 255, sizeof(out_faces[out_face].styles));
			out_faces[out_face].styles[0] = 0;
			out_faces[out_face].lightofs = lightofs;
		}
	}

	out_leafface = 0;
	for (i = 0; i < count_leafs; i++)
	{
		int j, firstleafface, numleaffaces;

		firstleafface = LittleLong(leafs[i].firstleafface);
		numleaffaces = LittleLong(leafs[i].numleaffaces);
		if ((firstleafface < 0) || (numleaffaces < 0) ||
			((firstleafface + numleaffaces) > count_leafsurfaces))
		{
			Com_Error(ERR_DROP, "%s: Map %s has incorrect BSP46 leaffaces",
				__func__, name);
			return;
		}

		for (j = 0; j < numleaffaces; j++)
		{
			int surface_index;
			size_t firstface, num_tris, tri;

			surface_index = LittleLong(leafsurfaces[firstleafface + j]);
			if ((surface_index < 0) || (surface_index >= count_surfaces))
			{
				Com_Error(ERR_DROP, "%s: Map %s has incorrect BSP46 surface index %d",
					__func__, name, surface_index);
				return;
			}

			firstface = Mod_Load2QBSP_IBSP46_SurfaceFirstFace(surfaces, surface_index);
			num_tris = Mod_Load2QBSP_IBSP46_SurfaceTriangleCount(&surfaces[surface_index]);
			for (tri = 0; tri < num_tris; tri++, out_leafface++)
			{
				out_leaffaces[out_leafface] = firstface + tri;
			}
		}
	}

	{
		dqnode_t *out_nodes;
		int count_nodes;

		count_nodes = outheader->lumps[LUMP_NODES].filelen / sizeof(dqnode_t);
		out_nodes = (dqnode_t *)(outbuf + outheader->lumps[LUMP_NODES].fileofs);
		for (i = 0; i < count_nodes; i++)
		{
			out_nodes[i].firstface = 0;
			out_nodes[i].numfaces = 0;
		}

		if (count_nodes > 0)
		{
			out_nodes[0].numfaces = outheader->lumps[LUMP_FACES].filelen / sizeof(dqface_t);
		}
	}
}

typedef void (*funcrule_t)(byte *outbuf, dheader_t *outheader, const byte *inbuf,
	const lump_t *lumps, const size_t size, maptype_t maptype,
	int outlumppos, int inlumppos);

typedef struct
{
	int pos; /* Lump position in relation to Q2 in final size */
	size_t size;
	funcrule_t func;
} rule_t;

/* Quake 1 based games */

/* Quake 2 based games */
static const rule_t idq2bsplumps[HEADER_LUMPS] = {
	{LUMP_ENTITIES, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_PLANES, sizeof(dplane_t), Mod_Load2QBSP_IBSP_PLANES},
	{LUMP_VERTEXES, sizeof(dvertex_t), Mod_Load2QBSP_IBSP_VERTEXES},
	{LUMP_VISIBILITY, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_NODES, sizeof(dnode_t), Mod_Load2QBSP_IBSP_NODES},
	{LUMP_TEXINFO, sizeof(texinfo_t), Mod_Load2QBSP_IBSP_TEXINFO},
	{LUMP_FACES, sizeof(dface_t), Mod_Load2QBSP_IBSP_FACES},
	{LUMP_LIGHTING, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_LEAFS, sizeof(dleaf_t), Mod_Load2QBSP_IBSP_LEAFS},
	{LUMP_LEAFFACES, sizeof(short), Mod_Load2QBSP_IBSP_LEAFFACES},
	{LUMP_LEAFBRUSHES, sizeof(short), Mod_Load2QBSP_IBSP_LEAFBRUSHES},
	{LUMP_EDGES, sizeof(dedge_t), Mod_Load2QBSP_IBSP_EDGES},
	{LUMP_SURFEDGES, sizeof(int), Mod_Load2QBSP_IBSP_CopyLong},
	{LUMP_MODELS, sizeof(dmodel_t), Mod_Load2QBSP_IBSP_MODELS},
	{LUMP_BRUSHES, sizeof(dbrush_t), Mod_Load2QBSP_IBSP_BRUSHES},
	{LUMP_BRUSHSIDES, sizeof(dbrushside_t), Mod_Load2QBSP_IBSP_BRUSHSIDES},
	{-1, 0, NULL}, /* LUMP_POP */
	{LUMP_AREAS, sizeof(darea_t), Mod_Load2QBSP_IBSP_AREAS},
	{LUMP_AREAPORTALS, sizeof(dareaportal_t), Mod_Load2QBSP_IBSP_Copy},
};

static const rule_t qbsplumps[HEADER_LUMPS] = {
	{LUMP_ENTITIES, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_PLANES, sizeof(dplane_t), Mod_Load2QBSP_IBSP_PLANES},
	{LUMP_VERTEXES, sizeof(dvertex_t), Mod_Load2QBSP_IBSP_VERTEXES},
	{LUMP_VISIBILITY, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_NODES, sizeof(dqnode_t), Mod_Load2QBSP_QBSP_NODES},
	{LUMP_TEXINFO, sizeof(texinfo_t), Mod_Load2QBSP_IBSP_TEXINFO},
	{LUMP_FACES, sizeof(dqface_t), Mod_Load2QBSP_QBSP_FACES},
	{LUMP_LIGHTING, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_LEAFS, sizeof(dqleaf_t), Mod_Load2QBSP_QBSP_LEAFS},
	{LUMP_LEAFFACES, sizeof(int), Mod_Load2QBSP_QBSP_LEAFFACES},
	{LUMP_LEAFBRUSHES, sizeof(int), Mod_Load2QBSP_IBSP_CopyLong},
	{LUMP_EDGES, sizeof(dqedge_t), Mod_Load2QBSP_QBSP_EDGES},
	{LUMP_SURFEDGES, sizeof(int), Mod_Load2QBSP_IBSP_CopyLong},
	{LUMP_MODELS, sizeof(dmodel_t), Mod_Load2QBSP_IBSP_MODELS},
	{LUMP_BRUSHES, sizeof(dbrush_t), Mod_Load2QBSP_IBSP_BRUSHES},
	{LUMP_BRUSHSIDES, sizeof(dqbrushside_t), Mod_Load2QBSP_QBSP_BRUSHSIDES},
	{-1, 0, NULL}, /* LUMP_POP */
	{LUMP_AREAS, sizeof(darea_t), Mod_Load2QBSP_IBSP_AREAS},
	{LUMP_AREAPORTALS, sizeof(dareaportal_t), Mod_Load2QBSP_IBSP_Copy},
};

/* Quake 3 based games */
static const rule_t idq3bsplumps[HEADER_Q3LUMPS] = {
	{LUMP_ENTITIES, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_TEXINFO, sizeof(dshader_t), Mod_Load2QBSP_IBSP46_TEXINFO},
	{LUMP_PLANES, sizeof(dq3plane_t), Mod_Load2QBSP_IBSP46_PLANES},
	{LUMP_NODES, sizeof(dq3node_t), Mod_Load2QBSP_IBSP46_NODES},
	{LUMP_LEAFS, sizeof(dq3leaf_t), Mod_Load2QBSP_IBSP46_LEAFS},
	{-1, 0, NULL}, /* LUMP_BSP46_LEAFSURFACES */
	{LUMP_LEAFBRUSHES, sizeof(int), Mod_Load2QBSP_IBSP_CopyLong},
	{LUMP_MODELS, sizeof(dq3model_t), Mod_Load2QBSP_IBSP46_MODELS},
	{LUMP_BRUSHES, sizeof(dq3brush_t), Mod_Load2QBSP_IBSP46_BRUSHES},
	{LUMP_BRUSHSIDES, sizeof(dqbrushside_t), Mod_Load2QBSP_QBSP_BRUSHSIDES},
	{LUMP_VERTEXES, sizeof(q3drawvert_t), Mod_Load2QBSP_IBSP46_VERTEXES},
	{-1, 0, NULL}, /* LUMP_BSP46_DRAWINDEXES */
	{-1, 0, NULL}, /* LUMP_BSP46_FOGS */
	{-1, 0, NULL}, /* LUMP_BSP46_SURFACES */
	{-1, 0, NULL}, /* LUMP_BSP46_LIGHTMAPS */
	{-1, 0, NULL}, /* LUMP_BSP46_LIGHTGRID */
	{-1, 0, NULL}, /* LUMP_BSP46_VISIBILITY */
};

/* custom format with extended texture name */
static const rule_t xbsplumps[HEADER_LUMPS] = {
	{LUMP_ENTITIES, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_PLANES, sizeof(dplane_t), Mod_Load2QBSP_IBSP_PLANES},
	{LUMP_VERTEXES, sizeof(dvertex_t), Mod_Load2QBSP_IBSP_VERTEXES},
	{LUMP_VISIBILITY, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_NODES, sizeof(dqnode_t), Mod_Load2QBSP_QBSP_NODES},
	{LUMP_TEXINFO, sizeof(xtexinfo_t), Mod_Load2QBSP_IBSP_XTEXINFO},
	{LUMP_FACES, sizeof(dqface_t), Mod_Load2QBSP_QBSP_FACES},
	{LUMP_LIGHTING, sizeof(char), Mod_Load2QBSP_IBSP_Copy},
	{LUMP_LEAFS, sizeof(dqleaf_t), Mod_Load2QBSP_QBSP_LEAFS},
	{LUMP_LEAFFACES, sizeof(int), Mod_Load2QBSP_QBSP_LEAFFACES},
	{LUMP_LEAFBRUSHES, sizeof(int), Mod_Load2QBSP_IBSP_CopyLong},
	{LUMP_EDGES, sizeof(dqedge_t), Mod_Load2QBSP_QBSP_EDGES},
	{LUMP_SURFEDGES, sizeof(int), Mod_Load2QBSP_IBSP_CopyLong},
	{LUMP_MODELS, sizeof(dmodel_t), Mod_Load2QBSP_IBSP_MODELS},
	{LUMP_BRUSHES, sizeof(dbrush_t), Mod_Load2QBSP_IBSP_BRUSHES},
	{LUMP_BRUSHSIDES, sizeof(dqbrushside_t), Mod_Load2QBSP_QBSP_BRUSHSIDES},
	{-1, 0, NULL}, /* LUMP_POP */
	{LUMP_AREAS, sizeof(darea_t), Mod_Load2QBSP_IBSP_AREAS},
	{LUMP_AREAPORTALS, sizeof(dareaportal_t), Mod_Load2QBSP_IBSP_Copy},
};

/* keep it same as xbsplumps size */
static const char *lump_names[HEADER_LUMPS] = {
	"ENTITIES",
	"PLANES",
	"VERTEXES",
	"VISIBILITY",
	"NODES",
	"TEXINFO",
	"FACES",
	"LIGHTING",
	"LEAFS",
	"LEAFFACES",
	"LEAFBRUSHES",
	"EDGES",
	"SURFEDGES",
	"MODELS",
	"BRUSHES",
	"BRUSHSIDES",
	"POP",
	"AREAS",
	"AREAPORTALS"};

static const char *
Mod_MaptypeName(maptype_t maptype)
{
	const char *maptypename;

	switch (maptype)
	{
		case map_quake1:
			maptypename = "Quake";
			break;
		case map_hexen2:
			maptypename = "Hexen II";
			break;
		case map_halflife1:
			maptypename = "Half Life";
			break;
		case map_quake2:
			maptypename = "Quake II";
			break;
		case map_quake2rr:
			maptypename = "Quake II ReRelease";
			break;
		case map_quake3:
			maptypename = "Quake III Arena";
			break;
		case map_heretic2:
			maptypename = "Heretic II";
			break;
		case map_daikatana:
			maptypename = "Daikatana";
			break;
		case map_kingpin:
			maptypename = "Kingpin";
			break;
		case map_anachronox:
			maptypename = "Anachronox";
			break;
		case map_sin:
			maptypename = "SiN";
			break;
		case map_doom:
			maptypename = "Doom";
			break;
		default:
			maptypename = "Unknown";
			break;
	}

	return maptypename;
}

static qboolean
Mod_HasBSPXHeader(const byte *inbuf, const lump_t *lumps, int numlumps, int filesize)
{
	size_t xofs, s;

	/* find end of last lump */
	xofs = 0;
	for (s = 0; s < numlumps; s++)
	{
		xofs = Q_max(xofs,
			(lumps[s].fileofs + lumps[s].filelen + 3) & ~3);
	}

	if (xofs + sizeof(bspx_header_t) < filesize)
	{
		const bspx_header_t *xheader;

		xheader = (bspx_header_t *)(inbuf + xofs);
		if (LittleLong(xheader->ident) == BSPXHEADER)
		{
			return true;
		}
	}

	return false;
}

static int
Mod_Load2QBSP_IBSP_TEXINFO_Flags(const byte *inbuf, const lump_t *lumps,
	size_t rule_size, int inlumppos)
{
	const texinfo_t *in;
	size_t i, count;
	int inflags;

	inflags = 0;
	count = lumps[inlumppos].filelen / rule_size;
	in = (texinfo_t *)(inbuf + lumps[inlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		inflags |= LittleLong(in->flags);
		in++;
	}

	return inflags;
}

/* optech2: Quake 1 maps (BSP29), restored behind cm_quake1maps (off by
   default); the converters below are upstream's, as they were before the
   M0 strip */
static void
Mod_Load2QBSP_IBSP29_NODES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	dqnode_t *out;
	const dq1node_t *in;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq1node_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqnode_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleShort(in->mins[j]);
			out->maxs[j] = LittleShort(in->maxs[j]);
		}

		out->planenum = LittleLong(in->planenum);
		out->firstface = LittleShort(in->firstface) & 0xFFFF;
		out->numfaces = LittleShort(in->numfaces) & 0xFFFF;

		for (j = 0; j < 2; j++)
		{
			out->children[j] = LittleShort(in->children[j]);
		}

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP29_TEXINFO(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	const dq1mipheader_t *miptextures;
	size_t i, count, tex_count, tex_offs;
	const dq1texinfo_t *in;
	xtexinfo_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq1texinfo_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (xtexinfo_t *)(outbuf + outheader->lumps[outlumppos].fileofs);
	tex_count = lumps[LUMP_BSP29_MIPTEX].filelen;
	tex_offs = lumps[LUMP_BSP29_MIPTEX].fileofs;
	miptextures = (dq1mipheader_t *)(inbuf + tex_offs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 4; j++)
		{
			out->vecs[0][j] = LittleFloat(in->vecs[0][j]);
			out->vecs[1][j] = LittleFloat(in->vecs[1][j]);
		}

		out->flags = Mod_LoadSurfConvertFlags(LittleLong(in->animated), maptype);
		out->nexttexinfo = -1;
		snprintf(out->texture, sizeof(out->texture), "#%d", LittleLong(in->texture_id));
		if (in->texture_id < tex_count)
		{
			int texture_offset;

			texture_offset = LittleLong(miptextures->offset[in->texture_id]);
			if (texture_offset > 0)
			{
				const dq1miptex_t *texture;

				texture = (dq1miptex_t *)(inbuf + tex_offs + texture_offset);

				if (!strncmp(texture->name, "sky", 3))
				{
					out->flags = SURF_SKY;
				}
				else if ((maptype == map_quake1 || maptype == map_hexen2) &&
						 texture->name[0] == '*')
				{
					out->flags = SURF_WARP;
				}
				else if ((maptype == map_halflife1) && texture->name[0] == '!')
				{
					out->flags = SURF_WARP;
				}
				else if ((maptype == map_quake1) && !Q_strcasecmp(texture->name, "trigger"))
				{
					/* optech2: Quake 1 trigger brushes keep their faces (its
					   game hides the entity); Quake II hides them by surface */
					out->flags = SURF_NODRAW;
				}
			}
		}

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP29_FACES(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const q1face_t *in;
	dqface_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (q1face_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqface_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		out->planenum = LittleShort(in->planenum);
		out->side = LittleShort(in->side);
		out->firstedge = LittleLong(in->firstedge);
		out->numedges = LittleShort(in->numedges);
		out->texinfo = LittleShort(in->texinfo);
		/* optech2: Quake 1's own light styles (255 = none); all four set to
		   the static one added a face's light up to four times, mostly
		   from the faces stored after it, so maps looked fully lit */
		out->styles[0] = in->typelight;
		out->styles[1] = in->baselight;
		out->styles[2] = in->light[0];
		out->styles[3] = in->light[1];
		out->lightofs = LittleLong(in->lightofs) * 3;

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP29_LIGHTING(byte *outbuf, const dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const byte *in;
	byte *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (byte *)(inbuf + lumps[inlumppos].fileofs);
	out = (byte *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		size_t j;

		for (j = 0; j < 3; j++)
		{
			*out = *in;
			out++;
		}
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP29_LEAFS(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const dq1leaf_t *in;
	dqleaf_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq1leaf_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dqleaf_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleShort(in->mins[j]);
			out->maxs[j] = LittleShort(in->maxs[j]);
		}

		out->contents = Mod_LoadContentConvertFlags(LittleLong(in->type), maptype);
		out->cluster = 0;
		out->area = 0;

		/* make unsigned long from signed short */
		out->firstleafface = LittleShort(in->firstleafface) & 0xFFFF;
		out->numleaffaces = LittleShort(in->numleaffaces) & 0xFFFF;
		out->firstleafbrush = i;
		out->numleafbrushes = 1;

		out++;
		in++;
	}
}

static void
Mod_Load2QBSP_IBSP29_MODELS(byte *outbuf, dheader_t *outheader,
	const byte *inbuf, const lump_t *lumps, size_t rule_size,
	maptype_t maptype, int outlumppos, int inlumppos)
{
	size_t i, count;
	const dq1model_t *in;
	dmodel_t *out;

	count = lumps[inlumppos].filelen / rule_size;
	in = (dq1model_t *)(inbuf + lumps[inlumppos].fileofs);
	out = (dmodel_t *)(outbuf + outheader->lumps[outlumppos].fileofs);

	for (i = 0; i < count; i++)
	{
		int j;

		for (j = 0; j < 3; j++)
		{
			out->mins[j] = LittleFloat(in->mins[j]);
			out->maxs[j] = LittleFloat(in->maxs[j]);
			out->origin[j] = LittleFloat(in->origin[j]);
		}

		out->headnode = LittleLong(in->headnode[0]);
		out->firstface = LittleLong(in->firstface);
		out->numfaces = LittleLong(in->numfaces);

		out++;
		in++;
	}
}

/*
 * optech2: Quake 1 collision. Quake 1 maps have no brushes (their clip hulls
 * did that job), but Quake II's collision traces against brushes. Every leaf
 * that blocks or holds liquid becomes one brush: the convex space the BSP
 * tree cuts out for it, bounded by the planes on its path from the model's
 * head node, each facing out of the leaf (a flipped copy of the plane when
 * the leaf is on its front side; the copies go after the map's own planes).
 * Quake 1 points every solid region at one shared leaf 0, so each of those
 * gets its own copy of leaf 0, holding its own brush. Every brush also gets
 * the six sides of the world's box (a little bigger), so none reaches far
 * past the map (the navigation mesh and physics build from brushes), and
 * those axial sides keep boxes from catching on corners. One walk counts (out
 * pointers NULL) for the sizes, a second one fills the converted map.
 */
#define Q1_BOX_SIDES 6
#define Q1_MAX_TREE_DEPTH 1024

typedef struct
{
	const dq1node_t *nodes;
	size_t numnodes;
	const dq1leaf_t *leafs;
	size_t numleafs;
	size_t numplanes;

	/* totals */
	size_t numbrushes;
	size_t numsides;
	size_t numdupleafs;

	/* the converted map; NULL while counting */
	dqnode_t *outnodes;
	dqleaf_t *outleafs;
	dbrush_t *outbrushes;
	dqbrushside_t *outsides;
	int *outleafbrushes;

	/* outward plane of each node on the current path */
	unsigned int path[Q1_MAX_TREE_DEPTH];
} q1brushes_t;

static int
Mod_Q1BrushContents(int q1contents)
{
	/* the sky is solid to everything in Quake 1 */
	if (q1contents == CONTENTS_Q1_SKY)
	{
		return CONTENTS_SOLID;
	}

	return Mod_LoadContentConvertFlags(q1contents, map_quake1);
}

static void
Mod_Q1AddLeafBrush(q1brushes_t *q1, int nodenum, int side, int leafnum, int depth)
{
	int q1contents, leafindex;
	size_t brush;

	q1contents = LittleLong(q1->leafs[leafnum].type);
	/* (depth: the planes on the path; the box adds Q1_BOX_SIDES) */

	if (q1contents == CONTENTS_Q1_EMPTY || depth <= 0)
	{
		return;
	}

	leafindex = leafnum;

	if (leafnum == 0)
	{
		/* a copy of the shared solid leaf for this spot */
		leafindex = (int)(q1->numleafs + q1->numdupleafs);
		q1->numdupleafs++;

		if (q1->outnodes)
		{
			q1->outleafs[leafindex] = q1->outleafs[0];
			q1->outnodes[nodenum].children[side] = -(leafindex + 1);
		}
	}

	brush = q1->numbrushes++;

	if (q1->outbrushes)
	{
		dqleaf_t *leaf = &q1->outleafs[leafindex];
		int i;

		q1->outbrushes[brush].firstside = (unsigned int)q1->numsides;
		q1->outbrushes[brush].numsides = depth + Q1_BOX_SIDES;
		q1->outbrushes[brush].contents = Mod_Q1BrushContents(q1contents);

		for (i = 0; i < depth; i++)
		{
			q1->outsides[q1->numsides + i].planenum = q1->path[i];
			q1->outsides[q1->numsides + i].texinfo = -1;
		}

		/* the world box's planes come after the flipped copies */
		for (i = 0; i < Q1_BOX_SIDES; i++)
		{
			q1->outsides[q1->numsides + depth + i].planenum =
				(unsigned int)(q1->numplanes * 2 + i);
			q1->outsides[q1->numsides + depth + i].texinfo = -1;
		}

		q1->outleafbrushes[brush] = (int)brush;
		leaf->firstleafbrush = (unsigned int)brush;
		leaf->numleafbrushes = 1;

		/* traces skip leafs whose contents don't match: the sky blocks */
		leaf->contents = q1->outbrushes[brush].contents;
	}

	q1->numsides += depth + Q1_BOX_SIDES;
}

static void
Mod_Q1WalkBrushes(q1brushes_t *q1, int nodenum, int depth)
{
	const dq1node_t *node;
	unsigned int planenum;
	int side;

	if (nodenum < 0 || (size_t)nodenum >= q1->numnodes || depth >= Q1_MAX_TREE_DEPTH)
	{
		return;
	}

	node = &q1->nodes[nodenum];
	planenum = LittleLong(node->planenum);

	for (side = 0; side < 2; side++)
	{
		int child = LittleShort(node->children[side]);

		/* front side (0): the leaf is in front, its wall faces backwards */
		q1->path[depth] = side ? planenum : (unsigned int)(planenum + q1->numplanes);

		if (child >= 0)
		{
			Mod_Q1WalkBrushes(q1, child, depth + 1);
		}
		else if ((size_t)(-1 - child) < q1->numleafs)
		{
			Mod_Q1AddLeafBrush(q1, nodenum, side, -1 - child, depth + 1);
		}
	}
}

/* walks every model's tree: counts, or fills the converted map when the out pointers are set */
static void
Mod_Q1Brushes(q1brushes_t *q1, const byte *inbuf, const lump_t *lumps)
{
	const dq1model_t *models;
	size_t nummodels, i;

	q1->nodes = (const dq1node_t *)(inbuf + lumps[LUMP_BSP29_NODES].fileofs);
	q1->numnodes = lumps[LUMP_BSP29_NODES].filelen / sizeof(dq1node_t);
	q1->leafs = (const dq1leaf_t *)(inbuf + lumps[LUMP_BSP29_LEAFS].fileofs);
	q1->numleafs = lumps[LUMP_BSP29_LEAFS].filelen / sizeof(dq1leaf_t);
	q1->numplanes = lumps[LUMP_BSP29_PLANES].filelen / sizeof(dplane_t);
	q1->numbrushes = q1->numsides = q1->numdupleafs = 0;

	models = (const dq1model_t *)(inbuf + lumps[LUMP_BSP29_MODELS].fileofs);
	nummodels = lumps[LUMP_BSP29_MODELS].filelen / sizeof(dq1model_t);

	for (i = 0; i < nummodels; i++)
	{
		Mod_Q1WalkBrushes(q1, LittleLong(models[i].headnode[0]), 0);
	}
}

static q1brushes_t *
Mod_Q1CountBrushes(const byte *inbuf, const lump_t *lumps)
{
	q1brushes_t *q1 = calloc(1, sizeof(*q1));

	if (q1)
	{
		Mod_Q1Brushes(q1, inbuf, lumps);
	}

	return q1;
}

/*
 * optech2: Quake 1's visibility as Quake II's. Quake 1 keeps one compressed
 * row per leaf (bit k is leaf k + 1, leaf 0 is the solid one); Quake II keeps
 * clusters, each with a row for what it sees (PVS) and what it hears (PHS).
 * Here every leaf but 0 is a cluster (leaf - 1), the PVS rows are Quake 1's
 * own (same compression) and each PHS row is everything the visible clusters
 * see. Without it the whole map sees and hears everything: monsters hear
 * every shot through every wall and try to walk to it.
 */
static size_t
Mod_Q1VisSize(const lump_t *lumps)
{
	size_t numclusters, rowbytes;

	if ((lumps[LUMP_BSP29_VISIBILITY].filelen == 0) ||
		(lumps[LUMP_BSP29_LEAFS].filelen < 2 * sizeof(dq1leaf_t)))
	{
		return 0;
	}

	numclusters = lumps[LUMP_BSP29_LEAFS].filelen / sizeof(dq1leaf_t) - 1;
	rowbytes = (numclusters + 7) / 8;

	/* header, the Quake 1 rows, an all-visible row and the PHS rows
	   (a compressed row is at most twice as long as a plain one) */
	return sizeof(int) + numclusters * sizeof(int) * 2 +
		   lumps[LUMP_BSP29_VISIBILITY].filelen + rowbytes * 2 +
		   numclusters * rowbytes * 2;
}

static void
Mod_Q1DecompressRow(const byte *in, const byte *in_end, byte *out, size_t rowbytes)
{
	size_t outpos = 0;

	while ((outpos < rowbytes) && (in < in_end))
	{
		if (*in)
		{
			out[outpos++] = *in++;
			continue;
		}

		/* a zero byte, then how many zero bytes */
		if (in + 1 >= in_end)
		{
			break;
		}

		{
			size_t zeros = in[1];

			in += 2;

			while (zeros-- && (outpos < rowbytes))
			{
				out[outpos++] = 0;
			}
		}
	}

	/* a short row: the rest is unseen */
	while (outpos < rowbytes)
	{
		out[outpos++] = 0;
	}
}

static size_t
Mod_Q1CompressRow(const byte *in, size_t rowbytes, byte *out)
{
	size_t i = 0, outlen = 0;

	while (i < rowbytes)
	{
		if (in[i])
		{
			out[outlen++] = in[i++];
			continue;
		}

		{
			size_t zeros = 0;

			while ((i < rowbytes) && !in[i] && (zeros < 255))
			{
				zeros++;
				i++;
			}

			out[outlen++] = 0;
			out[outlen++] = (byte)zeros;
		}
	}

	return outlen;
}

static void
Mod_Q1Vis(const byte *inbuf, const lump_t *lumps, byte *outvis, dqleaf_t *outleafs,
	size_t numoutleafs)
{
	const dq1leaf_t *inleafs = (const dq1leaf_t *)(inbuf + lumps[LUMP_BSP29_LEAFS].fileofs);
	const byte *invis = inbuf + lumps[LUMP_BSP29_VISIBILITY].fileofs;
	const byte *invis_end = invis + lumps[LUMP_BSP29_VISIBILITY].filelen;
	size_t numclusters, rowbytes, header, allvisible, phsofs, c, i;
	byte *pvs, *row;
	int *bitofs;

	numclusters = lumps[LUMP_BSP29_LEAFS].filelen / sizeof(dq1leaf_t) - 1;
	rowbytes = (numclusters + 7) / 8;
	header = sizeof(int) + numclusters * sizeof(int) * 2;

	pvs = calloc(numclusters, rowbytes);
	row = calloc(1, rowbytes);

	if (!pvs || !row)
	{
		free(pvs);
		free(row);
		Com_Error(ERR_DROP, "%s: out of memory", __func__);
		return;
	}

	*(int *)outvis = LittleLong((int)numclusters);
	bitofs = (int *)(outvis + sizeof(int));

	/* Quake 1's rows as they are, then one all-visible row */
	memcpy(outvis + header, invis, lumps[LUMP_BSP29_VISIBILITY].filelen);
	allvisible = header + lumps[LUMP_BSP29_VISIBILITY].filelen;
	memset(row, 0xff, rowbytes);
	phsofs = allvisible + Mod_Q1CompressRow(row, rowbytes, outvis + allvisible);

	for (c = 0; c < numclusters; c++)
	{
		int vislist = LittleLong(inleafs[c + 1].vislist);
		byte *thisrow = pvs + c * rowbytes;

		if ((vislist < 0) || (invis + vislist >= invis_end))
		{
			/* no row: sees everything */
			bitofs[c * 2] = LittleLong((int)allvisible);
			memset(thisrow, 0xff, rowbytes);
		}
		else
		{
			bitofs[c * 2] = LittleLong((int)(header + vislist));
			Mod_Q1DecompressRow(invis + vislist, invis_end, thisrow, rowbytes);
		}

		/* a cluster sees itself */
		thisrow[c >> 3] |= 1 << (c & 7);
	}

	/* PHS: what everything this cluster sees can see */
	for (c = 0; c < numclusters; c++)
	{
		const byte *thisrow = pvs + c * rowbytes;

		memcpy(row, thisrow, rowbytes);

		for (i = 0; i < numclusters; i++)
		{
			if ((i != c) && (thisrow[i >> 3] & (1 << (i & 7))))
			{
				const byte *other = pvs + i * rowbytes;
				size_t b;

				for (b = 0; b < rowbytes; b++)
				{
					row[b] |= other[b];
				}
			}
		}

		bitofs[c * 2 + 1] = LittleLong((int)phsofs);
		phsofs += Mod_Q1CompressRow(row, rowbytes, outvis + phsofs);
	}

	/* leaf 0 and its copies are solid: no cluster */
	for (i = 0; i < numoutleafs; i++)
	{
		outleafs[i].cluster = ((i > 0) && (i <= numclusters)) ? (int)(i - 1) : -1;
	}

	free(pvs);
	free(row);
}

/*
 * optech2: Quake 1's area sounds. Each Quake 1 leaf has a level (0-255) for
 * water and sky sounds, and its client played them by the leaf the player
 * stood in. Here they become looping target_speakers added to the map's
 * entities: the leafs are grouped on a grid, each cell gets a speaker at the
 * middle of its loud leafs with the loudest level, and the loudest cells are
 * kept. Quake II mixes looping speakers of one sound into one channel.
 */
#define Q1_AMBIENT_CELL 384
#define Q1_AMBIENT_MIN_LEVEL 32
#define Q1_AMBIENT_MAX_SPEAKERS 128 /* of each sound */
#define Q1_AMBIENT_SOUNDS 2

static const char *const q1_ambient_noises[Q1_AMBIENT_SOUNDS] = {
	"ambience/water1.wav", "ambience/wind2.wav"};

typedef struct
{
	int key; /* sound and grid cell, for sorting */
	int level;
	float origin[3];
	int count;
} q1ambient_t;

static int
Mod_Q1AmbientByKey(const void *a, const void *b)
{
	return ((const q1ambient_t *)a)->key - ((const q1ambient_t *)b)->key;
}

static int
Mod_Q1AmbientByLevel(const void *a, const void *b)
{
	const q1ambient_t *first = a, *second = b;

	if ((first->key >> 24) != (second->key >> 24))
	{
		return (first->key >> 24) - (second->key >> 24);
	}

	return second->level - first->level;
}

/* the map's entities with the speakers added; returns the length with the
   closing 0, and writes only when out is given */
static size_t
Mod_Q1Entities(const byte *inbuf, const lump_t *lumps, char *out)
{
	const dq1leaf_t *leafs = (const dq1leaf_t *)(inbuf + lumps[LUMP_BSP29_LEAFS].fileofs);
	size_t numleafs = lumps[LUMP_BSP29_LEAFS].filelen / sizeof(dq1leaf_t);
	const char *entities = (const char *)(inbuf + lumps[LUMP_BSP29_ENTITIES].fileofs);
	size_t entlen = 0, total, i, numcells = 0, merged = 0;
	q1ambient_t *cells;
	int kept[Q1_AMBIENT_SOUNDS] = {0};

	while ((entlen < lumps[LUMP_BSP29_ENTITIES].filelen) && entities[entlen])
	{
		entlen++;
	}

	/* the worldspawn says it's a Quake 1 map (the game moves players at
	   Quake 1's speeds): the key goes right after its opening brace */
	{
		static const char mark[] = "\n\"optech2_maptype\" \"quake1\"";
		const char *brace = memchr(entities, '{', entlen);
		size_t head = brace ? (size_t)(brace - entities) + 1 : 0;

		if (out)
		{
			memcpy(out, entities, head);

			if (brace)
			{
				memcpy(out + head, mark, sizeof(mark) - 1);
			}

			memcpy(out + head + (brace ? sizeof(mark) - 1 : 0), entities + head, entlen - head);
		}

		total = entlen + (brace ? sizeof(mark) - 1 : 0);
	}

	cells = calloc(numleafs * Q1_AMBIENT_SOUNDS + 1, sizeof(*cells));
	if (!cells)
	{
		if (out)
		{
			out[total] = 0;
		}

		return total + 1;
	}

	/* leaf 0 is the outside */
	for (i = 1; i < numleafs; i++)
	{
		const byte levels[Q1_AMBIENT_SOUNDS] = {leafs[i].sndwater, leafs[i].sndsky};
		int sound, axis, cell[3];

		for (sound = 0; sound < Q1_AMBIENT_SOUNDS; sound++)
		{
			q1ambient_t *entry;

			if (levels[sound] < Q1_AMBIENT_MIN_LEVEL)
			{
				continue;
			}

			entry = &cells[numcells++];

			for (axis = 0; axis < 3; axis++)
			{
				entry->origin[axis] = (LittleShort(leafs[i].mins[axis]) +
										  LittleShort(leafs[i].maxs[axis])) *
									  0.5f;
				cell[axis] = (int)floorf(entry->origin[axis] / Q1_AMBIENT_CELL) + 128;
				cell[axis] = Q_clamp(cell[axis], 0, 255);
			}

			entry->key = (sound << 24) | (cell[0] << 16) | (cell[1] << 8) | cell[2];
			entry->level = levels[sound];
			entry->count = 1;
		}
	}

	/* one entry per cell: the middle of its leafs, the loudest level */
	qsort(cells, numcells, sizeof(*cells), Mod_Q1AmbientByKey);

	for (i = 0; i < numcells; i++)
	{
		if (merged && (cells[merged - 1].key == cells[i].key))
		{
			q1ambient_t *cell = &cells[merged - 1];

			VectorAdd(cell->origin, cells[i].origin, cell->origin);
			cell->level = Q_max(cell->level, cells[i].level);
			cell->count++;
			continue;
		}

		cells[merged++] = cells[i];
	}

	qsort(cells, merged, sizeof(*cells), Mod_Q1AmbientByLevel);

	for (i = 0; i < merged; i++)
	{
		const q1ambient_t *cell = &cells[i];
		int sound = cell->key >> 24;
		char block[256];
		int len;

		if (kept[sound] >= Q1_AMBIENT_MAX_SPEAKERS)
		{
			continue;
		}

		kept[sound]++;

		/* Quake 1 played them at up to 0.3 of full volume */
		len = snprintf(block, sizeof(block),
			"{\n\"classname\" \"target_speaker\"\n\"noise\" \"%s\"\n"
			"\"origin\" \"%.0f %.0f %.0f\"\n\"spawnflags\" \"1\"\n"
			"\"volume\" \"%.2f\"\n\"attenuation\" \"3\"\n}\n",
			q1_ambient_noises[sound],
			cell->origin[0] / cell->count, cell->origin[1] / cell->count,
			cell->origin[2] / cell->count, 0.3f * cell->level / 255.0f);

		if ((len <= 0) || (len >= (int)sizeof(block)))
		{
			continue;
		}

		if (out)
		{
			memcpy(out + total, block, len);
		}

		total += len;
	}

	free(cells);

	if (out)
	{
		out[total] = 0;
	}

	return total + 1;
}

static size_t
Mod_Load2QBSP_IBSP29_AdditionalSize(const byte *inbuf, const lump_t *lumps)
{
	size_t result_size, numplanes, numleafs;
	q1brushes_t *q1;

	/* lights is white only in quake 1, extend to rgb */
	result_size = (lumps[LUMP_BSP29_LIGHTING].filelen * 3 + 3) & ~3;
	result_size += (Mod_Q1Entities(inbuf, lumps, NULL) + 3) & ~3;

	q1 = Mod_Q1CountBrushes(inbuf, lumps);
	if (!q1)
	{
		return result_size;
	}

	numplanes = lumps[LUMP_BSP29_PLANES].filelen / sizeof(dplane_t);
	numleafs = lumps[LUMP_BSP29_LEAFS].filelen / sizeof(dq1leaf_t);

	result_size += ((q1->numbrushes * sizeof(int)) + 3) & ~3;
	result_size += ((q1->numbrushes * sizeof(dbrush_t)) + 3) & ~3;
	result_size += ((q1->numsides * sizeof(dqbrushside_t)) + 3) & ~3;
	/* the planes again, with their flipped copies, and the leafs with the copies of leaf 0 */
	result_size += (((numplanes * 2 + Q1_BOX_SIDES) * sizeof(dplane_t)) + 3) & ~3;
	result_size += (((numleafs + q1->numdupleafs) * sizeof(dqleaf_t)) + 3) & ~3;
	result_size += (Mod_Q1VisSize(lumps) + 3) & ~3;

	free(q1);
	return result_size;
}

static size_t
Mod_Load2QBSP_IBSP29_SetLumps(size_t ofs, const byte *inbuf, const lump_t *lumps,
	lump_t *outlumps)
{
	size_t numplanes, numleafs;
	q1brushes_t *q1;

	/* Lighting, lights is white only in quake 1, extend to rgb */
	outlumps[LUMP_LIGHTING].fileofs = ofs;
	outlumps[LUMP_LIGHTING].filelen =
		(lumps[LUMP_BSP29_LIGHTING].filelen * 3 + 3) & ~3;
	ofs += outlumps[LUMP_LIGHTING].filelen;

	/* optech2: the entities, with the area sounds */
	outlumps[LUMP_ENTITIES].fileofs = ofs;
	outlumps[LUMP_ENTITIES].filelen = Mod_Q1Entities(inbuf, lumps, NULL);
	ofs += (outlumps[LUMP_ENTITIES].filelen + 3) & ~3;

	q1 = Mod_Q1CountBrushes(inbuf, lumps);
	if (!q1)
	{
		return ofs;
	}

	numplanes = lumps[LUMP_BSP29_PLANES].filelen / sizeof(dplane_t);
	numleafs = lumps[LUMP_BSP29_LEAFS].filelen / sizeof(dq1leaf_t);

	outlumps[LUMP_LEAFBRUSHES].fileofs = ofs;
	outlumps[LUMP_LEAFBRUSHES].filelen = q1->numbrushes * sizeof(int);
	ofs += (outlumps[LUMP_LEAFBRUSHES].filelen + 3) & ~3;

	outlumps[LUMP_BRUSHES].fileofs = ofs;
	outlumps[LUMP_BRUSHES].filelen = q1->numbrushes * sizeof(dbrush_t);
	ofs += (outlumps[LUMP_BRUSHES].filelen + 3) & ~3;

	outlumps[LUMP_BRUSHSIDES].fileofs = ofs;
	outlumps[LUMP_BRUSHSIDES].filelen = q1->numsides * sizeof(dqbrushside_t);
	ofs += (outlumps[LUMP_BRUSHSIDES].filelen + 3) & ~3;

	/* moved here, bigger: the lump converters fill the first part */
	outlumps[LUMP_PLANES].fileofs = ofs;
	outlumps[LUMP_PLANES].filelen = (numplanes * 2 + Q1_BOX_SIDES) * sizeof(dplane_t);
	ofs += (outlumps[LUMP_PLANES].filelen + 3) & ~3;

	outlumps[LUMP_LEAFS].fileofs = ofs;
	outlumps[LUMP_LEAFS].filelen = (numleafs + q1->numdupleafs) * sizeof(dqleaf_t);
	ofs += (outlumps[LUMP_LEAFS].filelen + 3) & ~3;

	/* optech2: visibility in Quake II's layout (Mod_Q1Vis) */
	if (Mod_Q1VisSize(lumps))
	{
		outlumps[LUMP_VISIBILITY].fileofs = ofs;
		outlumps[LUMP_VISIBILITY].filelen = Mod_Q1VisSize(lumps);
		ofs += (outlumps[LUMP_VISIBILITY].filelen + 3) & ~3;
	}

	free(q1);
	return ofs;
}

static void
Mod_Load2QBSP_IBSP29_Fix(const char *name, maptype_t maptype, const lump_t *lumps,
	const dheader_t *outheader, const byte *inbuf, byte *outbuf)
{
	int num_texinfo, i, num_leafs;
	dqbrushside_t *out_brushsides;
	xtexinfo_t *out_texinfo;
	dbrush_t *out_brushes;
	int *out_leafbrushes;
	dqleaf_t *out_leafs;

	/* fix textures path */
	num_texinfo = outheader->lumps[LUMP_TEXINFO].filelen / sizeof(xtexinfo_t);
	out_texinfo = (xtexinfo_t *)(outbuf + outheader->lumps[LUMP_TEXINFO].fileofs);
	num_leafs = lumps[LUMP_BSP29_LEAFS].filelen / sizeof(dq1leaf_t);
	out_leafs = (dqleaf_t *)(outbuf + outheader->lumps[LUMP_LEAFS].fileofs);
	out_brushes = (dbrush_t *)(outbuf + outheader->lumps[LUMP_BRUSHES].fileofs);
	out_brushsides = (dqbrushside_t *)(outbuf + outheader->lumps[LUMP_BRUSHSIDES].fileofs);
	out_leafbrushes = (int *)(outbuf + outheader->lumps[LUMP_LEAFBRUSHES].fileofs);

	/* optech2: the entities, with the area sounds */
	Mod_Q1Entities(inbuf, lumps, (char *)(outbuf + outheader->lumps[LUMP_ENTITIES].fileofs));

	for (i = 0; i < num_texinfo; i++)
	{
		char texturename[80];

		snprintf(texturename, sizeof(texturename), "%s%s", name,
			out_texinfo[i].texture);
		Q_strlcpy(out_texinfo[i].texture, texturename, sizeof(out_texinfo[i].texture));
	}

	/* lights is white only in quake 1, extend to rgb */
	Mod_Load2QBSP_IBSP29_LIGHTING(outbuf, outheader, inbuf, lumps, sizeof(char), maptype,
		LUMP_LIGHTING, LUMP_BSP29_LIGHTING);

	/* optech2: real brushes from the BSP tree (see Mod_Q1Brushes) */
	{
		q1brushes_t *q1 = calloc(1, sizeof(*q1));
		dplane_t *planes;
		size_t numplanes, p;

		if (!q1)
		{
			Com_Error(ERR_DROP, "%s: out of memory", __func__);
			return;
		}

		/* flipped copies of the planes after the originals */
		numplanes = lumps[LUMP_BSP29_PLANES].filelen / sizeof(dplane_t);
		planes = (dplane_t *)(outbuf + outheader->lumps[LUMP_PLANES].fileofs);

		for (p = 0; p < numplanes; p++)
		{
			dplane_t *flip = &planes[numplanes + p];

			flip->normal[0] = -planes[p].normal[0];
			flip->normal[1] = -planes[p].normal[1];
			flip->normal[2] = -planes[p].normal[2];
			flip->dist = -planes[p].dist;
			/* a negative axial normal is not PLANE_X/Y/Z */
			flip->type = (planes[p].type < 3) ? planes[p].type + 3 : planes[p].type;
		}

		/* the world's box, 8 units bigger: +x, +y, +z at the maxs, then
		   -x, -y, -z at the mins (normals facing out) */
		{
			const dq1model_t *world = (const dq1model_t *)(inbuf + lumps[LUMP_BSP29_MODELS].fileofs);
			dplane_t *box = &planes[numplanes * 2];
			int axis;

			for (axis = 0; axis < 3; axis++)
			{
				memset(&box[axis], 0, sizeof(box[axis]));
				box[axis].normal[axis] = 1;
				box[axis].dist = LittleFloat(world->maxs[axis]) + 8;
				box[axis].type = axis;

				memset(&box[axis + 3], 0, sizeof(box[axis + 3]));
				box[axis + 3].normal[axis] = -1;
				box[axis + 3].dist = -(LittleFloat(world->mins[axis]) - 8);
				box[axis + 3].type = axis + 3;
			}
		}

		/* no leaf has a brush until the walk gives it one */
		for (i = 0; i < num_leafs; i++)
		{
			out_leafs[i].firstleafbrush = 0;
			out_leafs[i].numleafbrushes = 0;
		}

		q1->outnodes = (dqnode_t *)(outbuf + outheader->lumps[LUMP_NODES].fileofs);
		q1->outleafs = out_leafs;
		q1->outbrushes = out_brushes;
		q1->outsides = out_brushsides;
		q1->outleafbrushes = out_leafbrushes;
		Mod_Q1Brushes(q1, inbuf, lumps);

		if (Mod_Q1VisSize(lumps))
		{
			Mod_Q1Vis(inbuf, lumps, outbuf + outheader->lumps[LUMP_VISIBILITY].fileofs,
				out_leafs, num_leafs + q1->numdupleafs);
		}

		free(q1);
	}
}

/* Quake 1 */
static const rule_t idq1bsplumps[HEADER_LUMPS] = {
	{-1, 0, NULL}, /* optech2: entities, with the area sounds added (Mod_Q1Entities) */
	{LUMP_PLANES, sizeof(dplane_t), Mod_Load2QBSP_IBSP_PLANES},
	{-1, 0, NULL}, /* Wall Textures */
	{LUMP_VERTEXES, sizeof(dvertex_t), Mod_Load2QBSP_IBSP_VERTEXES},
	{-1, 0, NULL}, /* Visability has different structure */
	{LUMP_NODES, sizeof(dq1node_t), Mod_Load2QBSP_IBSP29_NODES},
	{LUMP_TEXINFO, sizeof(dq1texinfo_t), Mod_Load2QBSP_IBSP29_TEXINFO},
	{LUMP_FACES, sizeof(q1face_t), Mod_Load2QBSP_IBSP29_FACES},
	{-1, 0, NULL}, /* LIGHTING has different structure */
	{-1, 0, NULL}, /* clipnode_t */
	{LUMP_LEAFS, sizeof(dq1leaf_t), Mod_Load2QBSP_IBSP29_LEAFS},
	{LUMP_LEAFFACES, sizeof(short), Mod_Load2QBSP_IBSP_LEAFFACES},
	{LUMP_EDGES, sizeof(dedge_t), Mod_Load2QBSP_IBSP_EDGES},
	{LUMP_SURFEDGES, sizeof(int), Mod_Load2QBSP_IBSP_CopyLong},
	{LUMP_MODELS, sizeof(dq1model_t), Mod_Load2QBSP_IBSP29_MODELS},
};

static maptype_t
Mod_LoadGetRules(int ident, int version, const byte *inbuf, const lump_t *lumps,
	size_t filesize, const rule_t **rules, int *numlumps, int *numrules)
{
	/*
	 * numlumps is count lumps in format,
	 * numrules is what could checked and converted
	 *
	 * optech2: only Quake 2 (IBSP 38, extended QBSP/XBSP) and Quake 3 (IBSP 46)
	 * maps are accepted; other games' formats were removed.
	 */
	if (ident == IDBSPHEADER)
	{
		if (version == BSPVERSION)
		{
			int flags;

			*rules = idq2bsplumps;
			*numrules = *numlumps = HEADER_LUMPS;

			if (Mod_HasBSPXHeader(inbuf, lumps, *numlumps, filesize))
			{
				return map_quake2rr;
			}

			flags = Mod_Load2QBSP_IBSP_TEXINFO_Flags(inbuf, lumps,
				idq2bsplumps[LUMP_TEXINFO].size, LUMP_TEXINFO);

			/* used only quake2 flags */
			if (!(flags & ~QUAKE2_ALLFLAGS))
			{
				return map_quake2;
			}

			return map_quake2rr;
		}
		else if (version == BSPQ1VERSION)
		{
			/* optech2: Quake 1 maps only when asked for (cm_quake1maps 1);
			   Hexen 2 and Half-Life stay out */
			static const cvar_t *cm_quake1maps;

			if (!cm_quake1maps)
			{
				cm_quake1maps = Cvar_Get("cm_quake1maps", "0", CVAR_ARCHIVE);
			}

			if (!cm_quake1maps->value)
			{
				Com_Printf("Quake 1 map: set cm_quake1maps 1 to load it\n");
				*rules = NULL;
				*numrules = *numlumps = 0;
				return map_quake2rr;
			}

			if (lumps[LUMP_BSP29_MODELS].filelen % sizeof(dq1model_t) != 0)
			{
				*rules = NULL;
				*numrules = *numlumps = 0;
				return map_quake2rr;
			}

			*numrules = *numlumps = HEADER_Q1LUMPS;
			*rules = idq1bsplumps;
			return map_quake1;
		}
		else if (version == BSPQ3VERSION)
		{
			*rules = idq3bsplumps;
			*numrules = *numlumps = HEADER_Q3LUMPS;
			return map_quake3;
		}
	}
	else if (ident == QBSPHEADER && version == BSPVERSION)
	{
		if (lumps[LUMP_TEXINFO].filelen % sizeof(texinfo_t) == 0)
		{
			*rules = qbsplumps;
		}
		else
		{
			*rules = xbsplumps;
		}

		*numrules = *numlumps = HEADER_LUMPS;
		return map_quake2rr;
	}

	*rules = NULL;
	*numrules = *numlumps = 0; // optech2: unknown format, was left uninitialized
	return map_quake2rr;
}

static size_t
Mod_Load2QBSPValidateRules(const char *name, const rule_t *rules, size_t numrules,
	lump_t *lumps, int ident, int version, size_t filesize, maptype_t maptype)
{
	qboolean error = false;
	size_t result_size;

	result_size = sizeof(dheader_t);

	if (rules)
	{
		int s;

		for (s = 0; s < numrules; s++)
		{
			if (rules[s].size)
			{
				if (lumps[s].filelen % rules[s].size)
				{
					Com_Printf("%s: Map %s lump #%d: incorrect size %d / " YQ2_COM_PRIdS "\n",
						__func__, name, s, lumps[s].filelen, rules[s].size);
					error = true;
				}

				if ((lumps[s].fileofs + lumps[s].filelen) > filesize)
				{
					Com_Printf("%s: Map %s lump #%d: incorrect size %d or offset %d\n",
						__func__, name, s, lumps[s].fileofs, lumps[s].filelen);
					error = true;
				}

				if (rules[s].pos >= HEADER_LUMPS)
				{
					Com_Printf("%s: Map %s lump #%d: incorrect lump id #%d\n",
						__func__, name, s, rules[s].pos);
					error = true;
				}

				else if (rules[s].pos >= 0)
				{
					result_size += (xbsplumps[rules[s].pos].size * lumps[s].filelen / rules[s].size);

					Com_DPrintf("%s: #%s Lump: " YQ2_COM_PRIdS " elmenents\n",
						__func__, lump_names[rules[s].pos], lumps[s].filelen / rules[s].size);
				}
			}
		}
	}

	Com_Printf("Map %s %c%c%c%c with version %d (%s): " YQ2_COM_PRIdS " bytes\n",
		name,
		(ident >> 0) & 0xFF,
		(ident >> 8) & 0xFF,
		(ident >> 16) & 0xFF,
		(ident >> 24) & 0xFF,
		version, Mod_MaptypeName(maptype),
		rules ? result_size : filesize);

	if (error || !rules)
	{
		Com_Error(ERR_DROP, "%s: Map %s has incorrect lumps",
			__func__, name);
		return 0;
	}

	return result_size;
}

static size_t
Mod_Load2QBSPSizeByRules(const rule_t *rules, size_t numrules, dheader_t *outheader, lump_t *lumps)
{
	size_t ofs;
	int s;

	ofs = sizeof(dheader_t);

	/* mark offsets for all lumps */
	for (s = 0; s < numrules; s++)
	{
		if (rules[s].size && (rules[s].pos >= 0))
		{
			size_t pos;

			pos = rules[s].pos;
			outheader->lumps[pos].fileofs = ofs;
			outheader->lumps[pos].filelen = (xbsplumps[pos].size * lumps[s].filelen / rules[s].size);
			ofs += outheader->lumps[pos].filelen;
		}
	}

	return ofs;
}

byte *
Mod_Load2QBSP(const char *name, byte *inbuf, size_t filesize, size_t *out_len,
	maptype_t *maptype)
{
	/* max lump count * lumps + ident + version */
	int lumpsmem[64];
	const rule_t *rules = NULL;
	size_t result_size;
	dheader_t *outheader;
	lump_t *lumps;
	int s, numlumps, numrules;
	byte *outbuf;
	maptype_t detected_maptype;
	qboolean bspx_map = false;
	int ident, version;
	int *inlumps;
	size_t ofs, xofs;

	ident = LittleLong(((int *)inbuf)[0]);
	version = LittleLong(((int *)inbuf)[1]);
	inlumps = (int *)inbuf + 2; /* skip ident + version */

	/* optech2: a Quake 1 map has no ident, only the version */
	if (ident == BSPQ1VERSION)
	{
		version = ident;
		ident = IDBSPHEADER;
		inlumps = (int *)inbuf + 1;
	}

	for (s = 0; s < sizeof(lumpsmem) / sizeof(int); s++)
	{
		lumpsmem[s] = LittleLong(((int *)inlumps)[s]);
	}
	lumps = (lump_t *)&lumpsmem;

	detected_maptype = Mod_LoadGetRules(ident, version, inbuf, lumps, filesize,
		&rules, &numlumps, &numrules);
	if (detected_maptype != map_quake2rr)
	{
		/* Use detected maptype only if for sure know */
		*maptype = detected_maptype;
	}

	result_size = Mod_Load2QBSPValidateRules(name, rules, numrules, lumps,
		ident, version, filesize, *maptype);

	/* find end of last lump */
	xofs = 0;
	for (s = 0; s < numlumps; s++)
	{
		xofs = Q_max(xofs,
			(lumps[s].fileofs + lumps[s].filelen + 3) & ~3);
	}

	if (xofs + sizeof(bspx_header_t) < filesize)
	{
		const bspx_header_t *xheader;

		xheader = (bspx_header_t *)(inbuf + xofs);
		if (LittleLong(xheader->ident) == BSPXHEADER)
		{
			result_size += (filesize - xofs);
			result_size += 4;
			bspx_map = true;
		}
		else
		{
			/* Have some other data at the end of file, just skip it */
			xofs = filesize;
		}
	}

	if (detected_maptype == map_quake1)
	{
		result_size += Mod_Load2QBSP_IBSP29_AdditionalSize(inbuf, lumps);
		result_size += Mod_Load2QBSP_AREAS_AdditionalSize(lumps);
	}

	if (detected_maptype == map_quake3)
	{
		result_size += Mod_Load2QBSP_AREAS_AdditionalSize(lumps);
		result_size += Mod_Load2QBSP_IBSP46_AdditionalSize(inbuf, lumps);
	}

	outbuf = malloc(result_size);
	if (!outbuf)
	{
		Com_Error(ERR_DROP, "%s: Map %s is huge",
			__func__, name);
		return NULL;
	}

	outheader = (dheader_t *)outbuf;
	memset(outheader, 0, sizeof(dheader_t));
	outheader->ident = QBSPHEADER;
	outheader->version = BSPVERSION;

	ofs = Mod_Load2QBSPSizeByRules(rules, numrules, outheader, lumps);

	if (detected_maptype == map_quake1)
	{
		ofs = Mod_Load2QBSP_IBSP29_SetLumps(ofs, inbuf, lumps, outheader->lumps);
		ofs = Mod_Load2QBSP_AREAS_SetLumps(ofs, lumps, outheader->lumps);
	}

	if (detected_maptype == map_quake3)
	{
		ofs = Mod_Load2QBSP_IBSP46_SetLumps(ofs, inbuf, lumps, outheader->lumps);
		ofs = Mod_Load2QBSP_AREAS_SetLumps(ofs, lumps, outheader->lumps);
	}

	if (filesize > xofs)
	{
		bspx_header_t *bspx_header;
		bspx_lump_t *lump;
		int numbspxlumps, i;

		ofs = ((ofs + 3) & ~3);
		bspx_header = (bspx_header_t *)(outbuf + ofs);

		/* copy BSPX */
		memcpy(bspx_header, inbuf + xofs, (filesize - xofs));

		/* fix positions */
		numbspxlumps = LittleLong(bspx_header->numlumps);
		if ((numbspxlumps * sizeof(*lump)) >= (filesize - xofs))
		{
			Com_Error(ERR_DROP, "%s: Map %s has incorrect bspx lumps",
				__func__, name);
			return NULL;
		}

		lump = (bspx_lump_t *)(bspx_header + 1);
		for (i = 0; i < numbspxlumps; i++, lump++)
		{
			size_t fileofs;

			/* move fileofs to correct place */
			fileofs = LittleLong(lump->fileofs);
			fileofs += (ofs - xofs);
			lump->fileofs = LittleLong(fileofs);
		}
	}

	/* convert lumps to QBSP for all lumps */
	for (s = 0; s < numrules; s++)
	{
		if (!rules[s].size)
		{
			continue;
		}

		if (!rules[s].func)
		{
			Com_Error(ERR_DROP, "%s: Map %s does not have convert function for %d",
				__func__, name, s);
			return NULL;
		}

		rules[s].func(outbuf, outheader, inbuf, lumps, rules[s].size, *maptype,
			rules[s].pos, s);
	}

	/* optech2: Quake 1 maps set no-draw themselves (trigger faces) */
	if (!bspx_map && (*maptype != map_quake1))
	{
		Mod_Load2QBSP_TEXINFO_NOBSPX(outbuf, outheader);
	}

	if (detected_maptype == map_quake1)
	{
		Mod_Load2QBSP_AREAS_Fix(name, *maptype, lumps, outheader, inbuf, outbuf);
		Mod_Load2QBSP_IBSP29_Fix(name, *maptype, lumps, outheader, inbuf, outbuf);
	}

	if (detected_maptype == map_quake3)
	{
		Mod_Load2QBSP_AREAS_Fix(name, *maptype, lumps, outheader, inbuf, outbuf);
		Mod_Load2QBSP_IBSP46_Fix(name, *maptype, lumps, outheader, inbuf, outbuf);
	}

	*out_len = result_size;
	return outbuf;
}
