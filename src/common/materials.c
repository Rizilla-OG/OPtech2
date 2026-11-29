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
 * optech2: surface materials. Every folder of the search path stack can
 * have defs/<folder>.materials, read lowest first (baseq2, the fs_mods
 * folders, the game folder), in blocks like map entities:
 *
 *   {
 *   "name" "clank"
 *   "footsteps" "player/steps/clank"
 *   "textures" "e1u1/grate* e1u1/floor1_3"
 *   }
 *
 * A texture gets its material from the last block whose patterns match
 * it, else from the re-release's textures/<texture>.mat file. The map
 * loader puts the name in each surface (csurface_t material), so step
 * sounds and the game's traces read it. mods/MATERIALS.md documents it.
 *
 * =======================================================================
 */

#include "header/common.h"
#include "header/glob.h"

#define MAX_MATERIALS 256
#define MAX_MATERIAL_PATTERNS 2048
#define MAX_MATERIAL_FOLDERS 18 /* baseq2, 16 fs_mods folders, the game folder */
#define MATERIAL_NAME_LEN 16 /* csurface_t material */

typedef struct
{
	char name[MATERIAL_NAME_LEN];
	char footsteps[MAX_QPATH]; /* sound path prefix, versions 1-8 after it */
	char file[MAX_QPATH]; /* where it was last defined, for the listing */
} material_t;

typedef struct
{
	char pattern[MAX_QPATH];
	int material; /* index into materials */
} material_pattern_t;

static material_t materials[MAX_MATERIALS];
static int material_count;
static material_pattern_t patterns[MAX_MATERIAL_PATTERNS];
static int pattern_count;
static qboolean materials_loaded;

/* the material of this name, or NULL */
static material_t *
Mat_Find(const char *name)
{
	int i;

	for (i = 0; i < material_count; i++)
	{
		if (!Q_stricmp(materials[i].name, name))
		{
			return &materials[i];
		}
	}

	return NULL;
}

/* the folders of the search path stack, lowest first, each once (as the
   game library's G_ModFolders) */
static int
Mat_Folders(char folders[][MAX_QPATH], int max_folders)
{
	char list[MAX_OSPATH];
	const char *names[MAX_MATERIAL_FOLDERS];
	char *cursor;
	int name_count = 0, count = 0, i, j;

	names[name_count++] = BASEDIRNAME;
	Q_strlcpy(list, Cvar_VariableString("fs_mods"), sizeof(list));
	cursor = list;

	while (*cursor && (name_count < MAX_MATERIAL_FOLDERS - 1))
	{
		cursor += strspn(cursor, " ,;");

		if (!*cursor)
		{
			break;
		}

		names[name_count++] = cursor;
		cursor += strcspn(cursor, " ,;");

		if (*cursor)
		{
			*cursor++ = '\0';
		}
	}

	names[name_count++] = Cvar_VariableString("game");

	for (i = 0; (i < name_count) && (count < max_folders); i++)
	{
		qboolean repeated = false;

		if (!names[i][0] || strstr(names[i], "..") || strchr(names[i], '/') || strchr(names[i], '\\') ||
			(strlen(names[i]) >= MAX_QPATH))
		{
			continue;
		}

		for (j = 0; j < count; j++)
		{
			if (!Q_stricmp(folders[j], names[i]))
			{
				repeated = true;
			}
		}

		if (!repeated)
		{
			Q_strlcpy(folders[count++], names[i], MAX_QPATH);
		}
	}

	return count;
}

/* one block's keys, already read into key/value pairs */
static void
Mat_AddBlock(const char *file, int line, char keys[][MAX_QPATH], const char values[][MAX_TOKEN_CHARS], int pair_count)
{
	const char *name = NULL, *footsteps = NULL, *textures = NULL;
	material_t *material;
	int i;

	for (i = 0; i < pair_count; i++)
	{
		if (!Q_stricmp(keys[i], "name"))
		{
			name = values[i];
		}
		else if (!Q_stricmp(keys[i], "footsteps"))
		{
			footsteps = values[i];
		}
		else if (!Q_stricmp(keys[i], "textures"))
		{
			textures = values[i];
		}
		else
		{
			Com_Printf("%s, block at line %d: unknown key \"%s\", skipped\n", file, line, keys[i]);
		}
	}

	if (!name || !name[0])
	{
		Com_Printf("%s, block at line %d: no \"name\", block skipped\n", file, line);
		return;
	}

	if (strlen(name) >= MATERIAL_NAME_LEN)
	{
		Com_Printf("%s, block at line %d: name \"%s\" is longer than %d letters, block skipped\n", file, line, name,
			MATERIAL_NAME_LEN - 1);
		return;
	}

	/* a name given again changes that material (a mod over baseq2) */
	material = Mat_Find(name);

	if (!material)
	{
		if (material_count >= MAX_MATERIALS)
		{
			Com_Printf("%s, block at line %d: more than %d materials, \"%s\" skipped\n", file, line, MAX_MATERIALS,
				name);
			return;
		}

		material = &materials[material_count++];
		memset(material, 0, sizeof(*material));
		Q_strlcpy(material->name, name, sizeof(material->name));
		Com_sprintf(material->footsteps, sizeof(material->footsteps), "player/steps/%s", name);
	}

	Q_strlcpy(material->file, file, sizeof(material->file));

	if (footsteps)
	{
		Q_strlcpy(material->footsteps, footsteps, sizeof(material->footsteps));
	}

	if (textures)
	{
		char list[MAX_TOKEN_CHARS];
		char *cursor = list;

		Q_strlcpy(list, textures, sizeof(list));

		while (*cursor)
		{
			const char *pattern;

			cursor += strspn(cursor, " \t");

			if (!*cursor)
			{
				break;
			}

			pattern = cursor;
			cursor += strcspn(cursor, " \t");

			if (*cursor)
			{
				*cursor++ = '\0';
			}

			if (pattern_count >= MAX_MATERIAL_PATTERNS)
			{
				Com_Printf("%s: more than %d texture patterns, the rest skipped\n", file, MAX_MATERIAL_PATTERNS);
				break;
			}

			Q_strlcpy(patterns[pattern_count].pattern, pattern, sizeof(patterns[pattern_count].pattern));
			Q_strlwr(patterns[pattern_count].pattern);
			patterns[pattern_count].material = (int)(material - materials);
			pattern_count++;
		}
	}
}

#define MAX_MATERIAL_PAIRS 16

/* reads one .materials file; mistakes are printed and skipped */
static void
Mat_ReadFile(const char *path, char *text)
{
	static char keys[MAX_MATERIAL_PAIRS][MAX_QPATH];
	static char values[MAX_MATERIAL_PAIRS][MAX_TOKEN_CHARS];
	char *cursor = text;

	while (1)
	{
		const char *token = COM_Parse(&cursor);
		int pair_count = 0;
		int line = 1;
		const char *at;

		if (!cursor)
		{
			break;
		}

		/* the block's line, for messages */
		for (at = text; at < cursor; at++)
		{
			line += (*at == '\n');
		}

		if (strcmp(token, "{"))
		{
			Com_Printf("%s, line %d: expected \"{\", found \"%s\"; the rest of the file skipped\n", path, line, token);
			return;
		}

		while (1)
		{
			token = COM_Parse(&cursor);

			if (!cursor)
			{
				Com_Printf("%s, block at line %d: no closing \"}\"; the rest of the file skipped\n", path, line);
				return;
			}

			if (!strcmp(token, "}"))
			{
				break;
			}

			if (pair_count < MAX_MATERIAL_PAIRS)
			{
				Q_strlcpy(keys[pair_count], token, sizeof(keys[pair_count]));
			}

			token = COM_Parse(&cursor);

			if (!cursor || !strcmp(token, "}"))
			{
				Com_Printf("%s, block at line %d: key without a value; the rest of the file skipped\n", path, line);
				return;
			}

			if (pair_count < MAX_MATERIAL_PAIRS)
			{
				Q_strlcpy(values[pair_count], token, sizeof(values[pair_count]));
				pair_count++;
			}
		}

		Mat_AddBlock(path, line, keys, values, pair_count);
	}
}

/*
 * Reads every folder's defs/<folder>.materials, lowest first. Runs before
 * each map load (the files may have changed, and the mod stack too).
 */
void
Mat_Load(void)
{
	char folders[MAX_MATERIAL_FOLDERS][MAX_QPATH];
	int folder_count, i;

	material_count = 0;
	pattern_count = 0;
	materials_loaded = true;

	folder_count = Mat_Folders(folders, MAX_MATERIAL_FOLDERS);

	for (i = 0; i < folder_count; i++)
	{
		char path[MAX_QPATH];
		char *buffer;
		char *text;
		int length;

		Com_sprintf(path, sizeof(path), "defs/%s.materials", folders[i]);
		length = FS_LoadFile(path, (void **)&buffer);

		if (length <= 0)
		{
			continue;
		}

		/* COM_Parse wants a terminated string */
		text = Z_Malloc(length + 1);
		memcpy(text, buffer, length);
		text[length] = '\0';
		FS_FreeFile(buffer);

		Mat_ReadFile(path, text);
		Z_Free(text);
	}
}

/*
 * The material of a texture: the last pattern that matches it, else
 * current (the .mat file's, or ""). The answer is written to material
 * (MATERIAL_NAME_LEN bytes).
 */
void
Mat_TextureMaterial(const char *texture, char *material)
{
	char lowered[MAX_QPATH];
	int i;

	if (!materials_loaded)
	{
		Mat_Load();
	}

	if (!texture || !texture[0] || !pattern_count)
	{
		return;
	}

	Q_strlcpy(lowered, texture, sizeof(lowered));
	Q_strlwr(lowered);

	for (i = pattern_count - 1; i >= 0; i--)
	{
		if (glob_match(patterns[i].pattern, lowered))
		{
			Q_strlcpy(material, materials[patterns[i].material].name, MATERIAL_NAME_LEN);
			return;
		}
	}
}

/* the sound path prefix for a material's footsteps ("player/steps/clank"):
   the file's, or player/steps/<name> for one no file defines */
const char *
Mat_FootstepPrefix(const char *name)
{
	static char fallback[MAX_QPATH];
	const material_t *material;

	if (!materials_loaded)
	{
		Mat_Load();
	}

	material = Mat_Find(name);

	if (material)
	{
		return material->footsteps;
	}

	Com_sprintf(fallback, sizeof(fallback), "player/steps/%s", name);
	return fallback;
}

/* console: materials, every material and how many patterns name it */
static void
Mat_List_f(void)
{
	int i;

	if (!materials_loaded)
	{
		Mat_Load();
	}

	Com_Printf("%d materials, %d texture patterns:\n", material_count, pattern_count);

	for (i = 0; i < material_count; i++)
	{
		int j, uses = 0;

		for (j = 0; j < pattern_count; j++)
		{
			uses += (patterns[j].material == i);
		}

		Com_Printf("  %-15s footsteps %-28s %3d patterns  (%s)\n", materials[i].name, materials[i].footsteps, uses,
			materials[i].file);
	}
}

void
Mat_Init(void)
{
	Cmd_AddCommand("materials", Mat_List_f);
}
