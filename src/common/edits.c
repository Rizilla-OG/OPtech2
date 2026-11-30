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
 * optech2: map edit files, maps/<map>.edits: changes to a map's entities
 * (the in-game editor writes them), applied to the entity list when the map
 * loads, before the game spawns anything. Blocks like map entities:
 *
 *   {
 *   "edit" "change"               change, delete or add
 *   "entity" "7"                  change / delete: its number in the map
 *   "was_classname" "monster_infantry"  change / delete: its class in the map
 *   "was_origin" "-1824 1288 120"   change / delete: its origin in the map
 *   "origin" "-1800 1300 120"     change / add: keys to set
 *   "-angle" ""                   change: a key to remove
 *   }
 *
 * An entity is found by its number if the class (and origin, if given)
 * still match there, else by class and origin anywhere in the map (the
 * map was rebuilt and the numbers moved); not found: the edit is skipped
 * with a message. mods/EDITOR.md documents it.
 *
 * =======================================================================
 */

#include "header/common.h"

#define EDITS_MAX_KEYS 1024 /* keys per entity; more are dropped with a warning */

typedef struct
{
	char *key;
	char *value;
} edits_pair_t;

typedef struct
{
	edits_pair_t pairs[EDITS_MAX_KEYS];
	int count;
	qboolean deleted;
} edits_entity_t;

/* a growing text buffer */
typedef struct
{
	char *data;
	size_t length, size;
} edits_text_t;

static void
Edits_Append(edits_text_t *text, const char *piece)
{
	size_t add = strlen(piece);

	if (text->length + add + 1 > text->size)
	{
		size_t size = (text->size ? text->size * 2 : 4096);
		char *bigger;

		while (size < text->length + add + 1)
		{
			size *= 2;
		}

		bigger = realloc(text->data, size);

		if (!bigger)
		{
			return;
		}

		text->data = bigger;
		text->size = size;
	}

	memcpy(text->data + text->length, piece, add + 1);
	text->length += add;
}

/* the next quoted string or brace; NULL at the end. Strings point into a
   copy that the caller frees */
static const char *
Edits_Token(char **cursor)
{
	char *at = *cursor;

	while (*at && (*at != '{') && (*at != '}') && (*at != '"'))
	{
		/* comments */
		if ((at[0] == '/') && (at[1] == '/'))
		{
			while (*at && (*at != '\n'))
			{
				at++;
			}

			continue;
		}

		at++;
	}

	if (!*at)
	{
		*cursor = at;
		return NULL;
	}

	if (*at != '"')
	{
		static char brace[2];

		brace[0] = *at;
		brace[1] = '\0';
		*cursor = at + 1;
		return brace;
	}

	{
		char *start = at + 1;
		char *close = strchr(start, '"');

		if (!close)
		{
			*cursor = start + strlen(start);
			return NULL;
		}

		*close = '\0';
		*cursor = close + 1;
		return start;
	}
}

/* parses entity text (map or edits) into blocks; strings point into text */
static edits_entity_t *
Edits_Parse(char *text, int *count)
{
	edits_entity_t *list = NULL;
	int used = 0, size = 0;
	char *cursor = text;
	const char *token;

	*count = 0;

	while ((token = Edits_Token(&cursor)) != NULL)
	{
		edits_entity_t *ent;

		if (strcmp(token, "{"))
		{
			continue;
		}

		if (used == size)
		{
			edits_entity_t *bigger;

			size = size ? size * 2 : 256;
			bigger = realloc(list, size * sizeof(*list));

			if (!bigger)
			{
				break;
			}

			list = bigger;
		}

		ent = &list[used++];
		memset(ent, 0, sizeof(*ent));

		while ((token = Edits_Token(&cursor)) != NULL && strcmp(token, "}"))
		{
			char *key = (char *)token;
			const char *value;

			if (!strcmp(token, "{"))
			{
				break;
			}

			value = Edits_Token(&cursor);

			if (!value || !strcmp(value, "}") || !strcmp(value, "{"))
			{
				break;
			}

			if (ent->count < EDITS_MAX_KEYS)
			{
				ent->pairs[ent->count].key = key;
				ent->pairs[ent->count].value = (char *)value;
				ent->count++;
			}
			else if (ent->count == EDITS_MAX_KEYS)
			{
				Com_Printf("Map edits: an entity has more than %d keys; the rest are left out\n", EDITS_MAX_KEYS);
				ent->count++; /* warn once */
			}
		}
	}

	for (int k = 0; k < used; k++)
	{
		if (list[k].count > EDITS_MAX_KEYS)
		{
			list[k].count = EDITS_MAX_KEYS;
		}
	}

	*count = used;
	return list;
}

static const char *
Edits_Value(const edits_entity_t *ent, const char *key)
{
	int i;

	for (i = 0; i < ent->count; i++)
	{
		if (!strcmp(ent->pairs[i].key, key))
		{
			return ent->pairs[i].value;
		}
	}

	return NULL;
}

/* sets or removes (value NULL) a key; values point into the edits text */
static void
Edits_Set(edits_entity_t *ent, const char *key, char *value)
{
	int i;

	for (i = 0; i < ent->count; i++)
	{
		if (!strcmp(ent->pairs[i].key, key))
		{
			if (value)
			{
				ent->pairs[i].value = value;
			}
			else
			{
				ent->pairs[i] = ent->pairs[--ent->count];
			}

			return;
		}
	}

	if (value && ent->count < EDITS_MAX_KEYS)
	{
		ent->pairs[ent->count].key = (char *)key;
		ent->pairs[ent->count].value = value;
		ent->count++;
	}
}

/* two "x y z" strings name the same place (within a unit) */
static qboolean
Edits_SamePlace(const char *a, const char *b)
{
	vec3_t pa = {0, 0, 0}, pb = {0, 0, 0};

	if (!a || !b)
	{
		return !a && !b;
	}

	sscanf(a, "%f %f %f", &pa[0], &pa[1], &pa[2]);
	sscanf(b, "%f %f %f", &pb[0], &pb[1], &pb[2]);
	return (fabsf(pa[0] - pb[0]) < 1) && (fabsf(pa[1] - pb[1]) < 1) && (fabsf(pa[2] - pb[2]) < 1);
}

/* the map entity an edit is about, -1 if none matches */
static int
Edits_Find(const edits_entity_t *map, int count, const edits_entity_t *edit)
{
	const char *number = Edits_Value(edit, "entity");
	/* its class in the map (an edit may change the class itself) */
	const char *classname = Edits_Value(edit, "was_classname") ? Edits_Value(edit, "was_classname") : Edits_Value(edit, "classname");
	const char *was_origin = Edits_Value(edit, "was_origin");
	int i;

	if (!classname)
	{
		return -1;
	}

	if (number)
	{
		i = (int)strtol(number, NULL, 10);

		if ((i >= 0) && (i < count) && !map[i].deleted && Edits_Value(&map[i], "classname") &&
			!strcmp(Edits_Value(&map[i], "classname"), classname) &&
			(!was_origin || Edits_SamePlace(Edits_Value(&map[i], "origin"), was_origin)))
		{
			return i;
		}
	}

	/* the map changed: the same class at the same place */
	if (was_origin)
	{
		for (i = 0; i < count; i++)
		{
			if (!map[i].deleted && Edits_Value(&map[i], "classname") &&
				!strcmp(Edits_Value(&map[i], "classname"), classname) &&
				Edits_SamePlace(Edits_Value(&map[i], "origin"), was_origin))
			{
				return i;
			}
		}
	}

	return -1;
}

static void
Edits_Write(edits_text_t *out, const edits_entity_t *ent)
{
	int i;

	Edits_Append(out, "{\n");

	for (i = 0; i < ent->count; i++)
	{
		Edits_Append(out, "\"");
		Edits_Append(out, ent->pairs[i].key);
		Edits_Append(out, "\" \"");
		Edits_Append(out, ent->pairs[i].value);
		Edits_Append(out, "\"\n");
	}

	Edits_Append(out, "}\n");
}

/*
 * The map's entity text with maps/<map>.edits applied; NULL when the map
 * has no edits file (use the map's own). Z_Free the result.
 */
char *
Edits_Apply(const char *mapname, const char *entities)
{
	char path[MAX_QPATH];
	char *edits_file, *edits_text, *map_text, *result;
	edits_entity_t *map, *edits;
	edits_entity_t *added = NULL;
	int map_count, edit_count, added_count = 0, applied = 0, skipped = 0, length, i;
	edits_text_t out = {0};

	if (!mapname || !mapname[0] || !entities)
	{
		return NULL;
	}

	Com_sprintf(path, sizeof(path), "maps/%s.edits", mapname);
	length = FS_LoadFile(path, (void **)&edits_file);

	if (length <= 0 || !edits_file)
	{
		return NULL;
	}

	/* both as terminated, writable strings: the parser cuts them up */
	edits_text = Z_Malloc(length + 1);
	memcpy(edits_text, edits_file, length);
	edits_text[length] = '\0';
	FS_FreeFile(edits_file);
	map_text = Z_Malloc(strlen(entities) + 1);
	strcpy(map_text, entities);

	map = Edits_Parse(map_text, &map_count);
	edits = Edits_Parse(edits_text, &edit_count);
	added = edit_count ? calloc(edit_count, sizeof(*added)) : NULL;

	for (i = 0; i < edit_count; i++)
	{
		const edits_entity_t *edit = &edits[i];
		const char *kind = Edits_Value(edit, "edit");
		int target, k;

		if (!kind)
		{
			Com_Printf("%s, edit %d: no \"edit\" key, skipped\n", path, i + 1);
			skipped++;
			continue;
		}

		if (!strcmp(kind, "add"))
		{
			if (!added || !Edits_Value(edit, "classname"))
			{
				skipped++;
				continue;
			}

			for (k = 0; k < edit->count; k++)
			{
				if (strcmp(edit->pairs[k].key, "edit") && edit->pairs[k].key[0] != '-')
				{
					Edits_Set(&added[added_count], edit->pairs[k].key, edit->pairs[k].value);
				}
			}

			added_count++;
			applied++;
			continue;
		}

		target = Edits_Find(map, map_count, edit);

		if (target < 0)
		{
			Com_Printf("%s, edit %d: %s #%s isn't in the map (was it changed?), skipped\n", path, i + 1,
				Edits_Value(edit, "was_classname") ? Edits_Value(edit, "was_classname") : Edits_Value(edit, "classname") ? Edits_Value(edit, "classname")
																														 : "?",
				Edits_Value(edit, "entity") ? Edits_Value(edit, "entity") : "?");
			skipped++;
			continue;
		}

		if (!strcmp(kind, "delete"))
		{
			map[target].deleted = true;
			applied++;
			continue;
		}

		if (strcmp(kind, "change"))
		{
			Com_Printf("%s, edit %d: unknown edit \"%s\", skipped\n", path, i + 1, kind);
			skipped++;
			continue;
		}

		for (k = 0; k < edit->count; k++)
		{
			const char *key = edit->pairs[k].key;

			if (!strcmp(key, "edit") || !strcmp(key, "entity") || !strcmp(key, "was_origin") ||
				!strcmp(key, "was_classname"))
			{
				continue;
			}

			if (key[0] == '-')
			{
				Edits_Set(&map[target], key + 1, NULL);
			}
			else
			{
				Edits_Set(&map[target], key, edit->pairs[k].value);
			}
		}

		applied++;
	}

	for (i = 0; i < map_count; i++)
	{
		if (!map[i].deleted)
		{
			Edits_Write(&out, &map[i]);
		}
	}

	for (i = 0; i < added_count; i++)
	{
		Edits_Write(&out, &added[i]);
	}

	Com_Printf("%s: %d edit%s applied%s\n", path, applied, (applied == 1) ? "" : "s",
		skipped ? va(", %d skipped", skipped) : "");

	result = Z_Malloc(out.length + 1);
	memcpy(result, out.data ? out.data : "", out.length);
	result[out.length] = '\0';

	free(out.data);
	free(map);
	free(edits);
	free(added);
	Z_Free(map_text);
	Z_Free(edits_text);
	return result;
}

/* ---- baking: the edits written into a copy of the map ---- */

static void
Edits_WriteFile(const char *path, const void *data, size_t size, qboolean *ok)
{
	FILE *file;

	FS_CreatePath(path);
	file = Q_fopen(path, "wb");
	*ok = false;

	if (!file)
	{
		return;
	}

	*ok = (fwrite(data, 1, size, file) == size);
	fclose(file);
}

/*
 * maps/<map>.bsp with its edits file applied to the entities, written to
 * (loaded: the entity text the level loaded with, overrides included; NULL:
 * the map's own lump)
 * the user's game folder (where it's loaded before the original); the edits
 * file is renamed .edits.baked (it would be applied twice). The new entity
 * text goes after the map's lumps and before any BSPX data, whose offsets
 * move along. True when done.
 */
qboolean
Edits_Bake(const char *mapname, const char *loaded, int loaded_size)
{
	char path[MAX_QPATH], out_path[MAX_OSPATH], edits_path[MAX_OSPATH], baked_path[MAX_OSPATH];
	byte *map_file, *out;
	const dheader_t *header;
	char *entities, *edited;
	int size, i;
	size_t lumps_end = 0, text_size, out_size, entity_space;
	qboolean ok;

	/* the edits must be in the user's game folder: it's the file set aside
	   afterwards (one elsewhere in the search path would stay active and
	   apply again on top of the baked map) */
	Com_sprintf(edits_path, sizeof(edits_path), "%s/maps/%s.edits", FS_Gamedir(), mapname);
	Com_sprintf(baked_path, sizeof(baked_path), "%s/maps/%s.edits.baked", FS_Gamedir(), mapname);

	{
		FILE *edits_file = Q_fopen(edits_path, "rb");

		if (!edits_file)
		{
			Com_Printf("editor_bake: %s isn't there (save first; an edits file elsewhere can't be baked)\n",
				edits_path);
			return false;
		}

		fclose(edits_file);
	}

	Com_sprintf(path, sizeof(path), "maps/%s.bsp", mapname);
	size = FS_LoadFile(path, (void **)&map_file);

	if (size < (int)sizeof(dheader_t) || !map_file)
	{
		Com_Printf("editor_bake: can't read %s\n", path);
		return false;
	}

	header = (const dheader_t *)map_file;

	for (i = 0; i < HEADER_LUMPS; i++)
	{
		size_t end = ((size_t)LittleLong(header->lumps[i].fileofs) + LittleLong(header->lumps[i].filelen) + 3) & ~(size_t)3;

		lumps_end = (end > lumps_end) ? end : lumps_end;
	}

	if (LittleLong(header->lumps[LUMP_ENTITIES].fileofs) + LittleLong(header->lumps[LUMP_ENTITIES].filelen) > size ||
		lumps_end > (size_t)size)
	{
		Com_Printf("editor_bake: %s looks broken, not baked\n", path);
		FS_FreeFile(map_file);
		return false;
	}

	/* the entities as the level loaded them: a maps/<map>.ent override or
	   the engine's map fixes (<map>@<crc>.ent) included, as the edits were
	   numbered against that text; the map's own lump only if that map isn't
	   the one loaded */
	{
		if (loaded && loaded_size > 0)
		{
			entities = Z_Malloc(loaded_size + 1);
			memcpy(entities, loaded, loaded_size);
			entities[loaded_size] = '\0';
		}
		else
		{
			entities = Z_Malloc(LittleLong(header->lumps[LUMP_ENTITIES].filelen) + 1);
			memcpy(entities, map_file + LittleLong(header->lumps[LUMP_ENTITIES].fileofs),
				LittleLong(header->lumps[LUMP_ENTITIES].filelen));
			entities[LittleLong(header->lumps[LUMP_ENTITIES].filelen)] = '\0';
		}
	}

	edited = Edits_Apply(mapname, entities);
	Z_Free(entities);

	if (!edited)
	{
		Com_Printf("editor_bake: %s has no edits to bake\n", mapname);
		FS_FreeFile(map_file);
		return false;
	}

	/* lumps, then the new entities (with their terminating zero), then the
	   rest (BSPX), shifted */
	text_size = strlen(edited) + 1;
	entity_space = (text_size + 3) & ~(size_t)3;
	out_size = lumps_end + entity_space + (size - lumps_end);
	out = Z_Malloc(out_size); /* zeroed: the padding after the text too */
	memcpy(out, map_file, lumps_end);
	memcpy(out + lumps_end, edited, text_size);
	memcpy(out + lumps_end + entity_space, map_file + lumps_end, size - lumps_end);
	Z_Free(edited);

	{
		dheader_t *out_header = (dheader_t *)out;

		out_header->lumps[LUMP_ENTITIES].fileofs = LittleLong((int)lumps_end);
		/* with its zero, as compilers write it; the lump then ends where the
		   next data starts (the loader takes bytes between the last lump's
		   end, rounded to 4, and the file's end for BSPX data) */
		out_header->lumps[LUMP_ENTITIES].filelen = LittleLong((int)entity_space);
	}

	/* BSPX lumps name absolute places in the file: they moved */
	if ((size_t)size >= lumps_end + sizeof(bspx_header_t))
	{
		bspx_header_t *bspx = (bspx_header_t *)(out + lumps_end + entity_space);

		if (LittleLong(bspx->ident) == BSPXHEADER)
		{
			int count = LittleLong(bspx->numlumps);
			bspx_lump_t *lump = (bspx_lump_t *)(bspx + 1);

			for (i = 0; i < count && (byte *)(lump + i + 1) <= out + out_size; i++)
			{
				lump[i].fileofs = LittleLong(LittleLong(lump[i].fileofs) + (int)entity_space);
			}
		}
	}

	FS_FreeFile(map_file);
	Com_sprintf(out_path, sizeof(out_path), "%s/maps/%s.bsp", FS_Gamedir(), mapname);
	Edits_WriteFile(out_path, out, out_size, &ok);
	Z_Free(out);

	if (!ok)
	{
		Com_Printf("editor_bake: can't write %s\n", out_path);
		return false;
	}

	remove(baked_path);

	if (rename(edits_path, baked_path) != 0)
	{
		/* the edits would apply again on top of the baked map: undo the bake */
		remove(out_path);
		Com_Printf("editor_bake: can't set %s aside, so the map wasn't baked\n", edits_path);
		return false;
	}

	Com_Printf("Baked the edits into %s (the edits file is now %s.edits.baked)\n", out_path, mapname);

	{
		char ent_path[MAX_QPATH];
		void *ent_file = NULL;

		Com_sprintf(ent_path, sizeof(ent_path), "maps/%s.ent", mapname);

		if (FS_LoadFile(ent_path, &ent_file) > 0 && ent_file)
		{
			Com_Printf("Note: %s still replaces this map's entities; delete it to play the baked map's own\n",
				ent_path);
		}

		if (ent_file)
		{
			FS_FreeFile(ent_file);
		}
	}

	return true;
}
