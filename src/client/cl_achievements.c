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
 * optech2: achievements. Each game and mod folder defines its own in
 * defs/<folder>.achievements (blocks of "key" "value" pairs: "id", "name",
 * "description", "hidden"). The server unlocks one by sending its id
 * (svc_achievement: target_achievement in a map, a game library, a Lua
 * script's game.achievement); the client keeps what it earned in
 * achievements.txt in the user's game folder, shows a popup, and the
 * Achievements menu page lists them.
 *
 * =======================================================================
 */

#include "header/client.h"

#define ACH_MAX 256
#define ACH_POPUP_MS 6000
#define ACH_POPUP_QUEUE 8

typedef struct
{
	char id[64];
	char name[96];
	char description[256];
	qboolean hidden; /* its name and description show only once it's earned */
	qboolean unlocked;
	long long unlocked_at; /* seconds since 1970 (0: not earned) */
} achievement_t;

static achievement_t achievements[ACH_MAX];
static int achievement_count;
static char achievements_folder[MAX_OSPATH]; /* the game folder they were loaded for */

static int popup_queue[ACH_POPUP_QUEUE]; /* achievement indexes waiting to show */
static int popup_count;
static int popup_started; /* cls.realtime the first in the queue started showing */

static achievement_t *
Ach_Find(const char *id)
{
	int i;

	for (i = 0; i < achievement_count; i++)
	{
		if (!Q_stricmp(achievements[i].id, id))
		{
			return &achievements[i];
		}
	}

	return NULL;
}

/* one defs file's blocks: a known id has its listed fields changed, a new id is added */
static void
Ach_ParseDefs(char *text, const char *file)
{
	char *data = text;

	while (1)
	{
		achievement_t entry = {0};
		qboolean has_name = false, has_description = false, has_hidden = false;
		const char *token = COM_Parse(&data);
		achievement_t *target;

		if (!data)
		{
			break;
		}

		if (token[0] != '{')
		{
			Com_Printf("%s: expected '{', found \"%s\"\n", file, token);
			return;
		}

		while (1)
		{
			char key[64];

			token = COM_Parse(&data);

			if (!data)
			{
				Com_Printf("%s: missing '}'\n", file);
				return;
			}

			if (token[0] == '}')
			{
				break;
			}

			Q_strlcpy(key, token, sizeof(key));
			token = COM_Parse(&data);

			if (!data)
			{
				Com_Printf("%s: missing '}'\n", file);
				return;
			}

			if (!Q_stricmp(key, "id"))
			{
				Q_strlcpy(entry.id, token, sizeof(entry.id));
			}
			else if (!Q_stricmp(key, "name"))
			{
				Q_strlcpy(entry.name, token, sizeof(entry.name));
				has_name = true;
			}
			else if (!Q_stricmp(key, "description"))
			{
				Q_strlcpy(entry.description, token, sizeof(entry.description));
				has_description = true;
			}
			else if (!Q_stricmp(key, "hidden"))
			{
				entry.hidden = atoi(token) != 0;
				has_hidden = true;
			}
			else
			{
				Com_Printf("%s: unknown key \"%s\"\n", file, key);
			}
		}

		if (!entry.id[0])
		{
			Com_Printf("%s: an achievement without an \"id\"\n", file);
			continue;
		}

		target = Ach_Find(entry.id);

		if (!target)
		{
			if (achievement_count >= ACH_MAX)
			{
				Com_Printf("%s: more than %d achievements, %s left out\n", file, ACH_MAX, entry.id);
				continue;
			}

			target = &achievements[achievement_count++];
			*target = entry;

			if (!has_name)
			{
				Q_strlcpy(target->name, entry.id, sizeof(target->name));
			}

			continue;
		}

		if (has_name)
		{
			Q_strlcpy(target->name, entry.name, sizeof(target->name));
		}

		if (has_description)
		{
			Q_strlcpy(target->description, entry.description, sizeof(target->description));
		}

		if (has_hidden)
		{
			target->hidden = entry.hidden;
		}
	}
}

static const char *
Ach_SaveFile(void)
{
	static char path[MAX_OSPATH];

	Com_sprintf(path, sizeof(path), "%s/achievements.txt", FS_Gamedir());
	return path;
}

/* achievements.txt: "<id> <seconds since 1970>" a line */
static void
Ach_LoadEarned(void)
{
	FILE *file = Q_fopen(Ach_SaveFile(), "r");
	char line[256];

	if (!file)
	{
		return;
	}

	while (fgets(line, sizeof(line), file))
	{
		char id[64];
		long long when = 0;
		achievement_t *achievement;

		if (sscanf(line, "%63s %lld", id, &when) < 1)
		{
			continue;
		}

		achievement = Ach_Find(id);

		if (!achievement)
		{
			/* earned in a mod that isn't loaded now: kept in the file all the same */
			if (achievement_count >= ACH_MAX)
			{
				continue;
			}

			achievement = &achievements[achievement_count++];
			memset(achievement, 0, sizeof(*achievement));
			Q_strlcpy(achievement->id, id, sizeof(achievement->id));
			Q_strlcpy(achievement->name, id, sizeof(achievement->name));
			achievement->hidden = true;
		}

		achievement->unlocked = true;
		achievement->unlocked_at = when;
	}

	fclose(file);
}

static void
Ach_SaveEarned(void)
{
	FILE *file;
	int i;

	FS_CreatePath(Ach_SaveFile());
	file = Q_fopen(Ach_SaveFile(), "w");

	if (!file)
	{
		Com_Printf("Couldn't write %s\n", Ach_SaveFile());
		return;
	}

	for (i = 0; i < achievement_count; i++)
	{
		if (achievements[i].unlocked)
		{
			fprintf(file, "%s %lld\n", achievements[i].id, achievements[i].unlocked_at);
		}
	}

	fclose(file);
}

/* the definitions of every folder in the stack, and what this player earned;
   again when the game folder changes */
void
CL_Achievements_Load(void)
{
	const char *folder, *done[32];
	int done_count = 0, total;

	achievement_count = 0;
	popup_count = 0;
	Q_strlcpy(achievements_folder, FS_Gamedir(), sizeof(achievements_folder));

	/* lowest folder first, so a later one's changes win: FS_NextPath gives the
	   highest first, so collect, then read backwards */
	for (folder = FS_NextPath(NULL); folder && done_count < 32; folder = FS_NextPath(folder))
	{
		done[done_count++] = folder;
	}

	total = done_count;

	while (done_count-- > 0)
	{
		const char *name = strrchr(done[done_count], '/');
		char path[MAX_QPATH], *text;
		int length, k;
		qboolean seen = false;

		name = name ? name + 1 : done[done_count];

		/* the same folder name in the data and in the user folder: read once */
		for (k = done_count + 1; k < total && !seen; k++)
		{
			const char *other = strrchr(done[k], '/');

			seen = !Q_stricmp(other ? other + 1 : done[k], name);
		}

		if (seen)
		{
			continue;
		}

		Com_sprintf(path, sizeof(path), "defs/%s.achievements", name);
		length = FS_LoadFile(path, (void **)&text);

		if (length > 0 && text)
		{
			char *copy = malloc(length + 1);

			if (copy)
			{
				memcpy(copy, text, length);
				copy[length] = '\0';
				Ach_ParseDefs(copy, path);
				free(copy);
			}

			FS_FreeFile(text);
		}
	}

	Ach_LoadEarned();
}

static void
Ach_CheckFolder(void)
{
	if (strcmp(achievements_folder, FS_Gamedir()) != 0)
	{
		CL_Achievements_Load();
	}
}

/* the server (a map, the game, a script) gave this player an achievement */
void
CL_Achievements_Unlock(const char *id)
{
	achievement_t *achievement;

	Ach_CheckFolder();

	if (!id || !id[0])
	{
		return;
	}

	achievement = Ach_Find(id);

	if (!achievement)
	{
		Com_DPrintf("Achievement %s isn't defined in any defs/<folder>.achievements\n", id);

		if (achievement_count >= ACH_MAX)
		{
			return;
		}

		/* earned all the same, shown by its id */
		achievement = &achievements[achievement_count++];
		memset(achievement, 0, sizeof(*achievement));
		Q_strlcpy(achievement->id, id, sizeof(achievement->id));
		Q_strlcpy(achievement->name, id, sizeof(achievement->name));
	}

	if (achievement->unlocked)
	{
		return; /* earned before */
	}

	achievement->unlocked = true;
	achievement->unlocked_at = (long long)time(NULL);
	Ach_SaveEarned();
	Com_Printf("Achievement unlocked: %s\n", achievement->name);

	if (popup_count < ACH_POPUP_QUEUE)
	{
		if (!popup_count)
		{
			popup_started = cls.realtime;
		}

		popup_queue[popup_count++] = (int)(achievement - achievements);
	}

	S_StartLocalSound("misc/secret.wav");
}

/* the popup: top middle of the screen, a panel with the name and description */
void
CL_Achievements_Draw(void)
{
	static const float panel[4] = {0.06f, 0.06f, 0.06f, 0.85f};
	static const float edge[4] = {0.95f, 0.65f, 0.2f, 1.0f};
	static const vec3_t gold = {1.0f, 0.78f, 0.3f};
	const achievement_t *achievement;
	float scale;
	int width, height, x, y, elapsed, slide;
	float text_width;

	if (!popup_count || cls.state != ca_active)
	{
		return;
	}

	elapsed = cls.realtime - popup_started;

	if (elapsed > ACH_POPUP_MS)
	{
		memmove(popup_queue, popup_queue + 1, (popup_count - 1) * sizeof(popup_queue[0]));
		popup_count--;
		popup_started = cls.realtime;

		if (!popup_count)
		{
			return;
		}

		elapsed = 0;
	}

	achievement = &achievements[popup_queue[0]];
	scale = SCR_GetHUDScale();
	text_width = Draw_StringWidth(achievement->name);

	if (Draw_StringWidth(achievement->description) > text_width)
	{
		text_width = Draw_StringWidth(achievement->description);
	}

	if (Draw_StringWidth("Achievement unlocked") > text_width)
	{
		text_width = Draw_StringWidth("Achievement unlocked");
	}

	width = (int)((text_width + 16) * scale);
	height = (int)(44 * scale);
	x = (viddef.width - width) / 2;

	/* slides in and out over a quarter of a second */
	slide = (elapsed < 250) ? (250 - elapsed) : (elapsed > ACH_POPUP_MS - 250) ? (elapsed - (ACH_POPUP_MS - 250))
																			   : 0;
	y = (int)(8 * scale) - (height + (int)(8 * scale)) * slide / 250;

	Draw_FillColor(x, y, width, height, panel);
	Draw_FillColor(x, y + height - (int)(2 * scale), width, (int)(2 * scale), edge);
	Draw_StringScaledCol(x + (int)(8 * scale), y + (int)(5 * scale), scale, gold, "Achievement unlocked");
	Draw_StringScaled(x + (int)(8 * scale), y + (int)(17 * scale), scale, false, achievement->name);

	if (achievement->description[0])
	{
		Draw_StringScaledCol(x + (int)(8 * scale), y + (int)(29 * scale), scale, (vec3_t){0.75f, 0.75f, 0.75f},
			achievement->description);
	}
}

/* for the Achievements menu page */
int
CL_Achievements_Count(void)
{
	Ach_CheckFolder();
	return achievement_count;
}

qboolean
CL_Achievements_Get(int index, const char **id, const char **name, const char **description, qboolean *hidden,
	qboolean *unlocked, long long *unlocked_at)
{
	const achievement_t *achievement;

	if (index < 0 || index >= achievement_count)
	{
		return false;
	}

	achievement = &achievements[index];
	*id = achievement->id;
	*name = achievement->name;
	*description = achievement->description;
	*hidden = achievement->hidden;
	*unlocked = achievement->unlocked;
	*unlocked_at = achievement->unlocked_at;
	return true;
}

/* achievements: lists them and what's earned */
static void
Ach_List_f(void)
{
	int i, earned = 0;

	Ach_CheckFolder();

	for (i = 0; i < achievement_count; i++)
	{
		const achievement_t *achievement = &achievements[i];

		earned += achievement->unlocked;
		Com_Printf("%s %-24s %s%s%s\n", achievement->unlocked ? "[x]" : "[ ]", achievement->id,
			(achievement->hidden && !achievement->unlocked) ? "(hidden)" : achievement->name,
			(achievement->hidden && !achievement->unlocked) ? "" : ": ",
			(achievement->hidden && !achievement->unlocked) ? "" : achievement->description);
	}

	Com_Printf("%d of %d earned (%s)\n", earned, achievement_count, Ach_SaveFile());
}

/* achievement_unlock <id>: for testing a mod's achievements (cheats or developer) */
static void
Ach_Unlock_f(void)
{
	if (Cmd_Argc() < 2)
	{
		Com_Printf("usage: achievement_unlock <id>   (needs cheats 1 or developer 1)\n");
		return;
	}

	if (!Cvar_VariableValue("cheats") && !Cvar_VariableValue("developer"))
	{
		Com_Printf("achievement_unlock needs cheats 1 or developer 1\n");
		return;
	}

	CL_Achievements_Unlock(Cmd_Argv(1));
}

/* achievement_reset [id]: forgets one earned achievement, or all of them */
static void
Ach_Reset_f(void)
{
	int i;

	Ach_CheckFolder();

	for (i = 0; i < achievement_count; i++)
	{
		if (Cmd_Argc() < 2 || !Q_stricmp(achievements[i].id, Cmd_Argv(1)))
		{
			achievements[i].unlocked = false;
			achievements[i].unlocked_at = 0;
		}
	}

	Ach_SaveEarned();
	Com_Printf("%s forgotten\n", (Cmd_Argc() < 2) ? "Every achievement" : Cmd_Argv(1));
}

void
CL_Achievements_Init(void)
{
	Cmd_AddCommand("achievements", Ach_List_f);
	Cmd_AddCommand("achievement_unlock", Ach_Unlock_f);
	Cmd_AddCommand("achievement_reset", Ach_Reset_f);
	CL_Achievements_Load();
}
