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
 * optech2: the in-game editor, drawn with Dear ImGui (imgui/, MIT). Our
 * own backend, no ImGui backends: SDL3 events go to ImGui through
 * Editor_HandleEvent, and ImGui's triangles go to the renderer through
 * R_UITexture / R_DrawUITriangles (renderers without them: the editor
 * says so and stays closed).
 *
 * C++ only because ImGui is; the client sees the C functions in editor.h.
 * The client headers aren't C++-clean, so what it needs is declared below.
 *
 * =======================================================================
 */

#include "imgui/imgui.h"

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "editor.h"
#include "entity_defs.h"
#include "map_loop.h"

extern "C" {
void Com_Printf(const char *fmt, ...);
void Cmd_AddCommand(const char *cmd_name, void (*function)(void));
void Cmd_RemoveCommand(const char *cmd_name);
int Cmd_Argc(void);
char *Cmd_Argv(int arg);
int R_HasUIDrawing(void);
int R_UITexture(int texture, int width, int height, const unsigned char *rgba);
void R_DrawUITriangles(int texture, const void *vertices, int num_vertices, const unsigned short *indices,
	int num_indices, int clip_x, int clip_y, int clip_w, int clip_h);
void Editor_ScreenInfo(int *width, int *height, float *frame_seconds); /* cl_screen.c */
int V_ProjectToScreen(const float *origin, float *x, float *y);
void *Cvar_Set(const char *var_name, const char *value);
float Cvar_VariableValue(const char *var_name);
const char *CM_EntityString(int *size);
int FS_LoadFile(const char *path, void **buffer);
void FS_FreeFile(void *buffer);
const char *FS_Gamedir(void);
void FS_CreatePath(const char *path);
void Cbuf_AddText(const char *text);
const char *Cvar_VariableString(const char *var_name);
int Edits_Bake(const char *mapname, const char *loaded, int loaded_size); /* common/edits.c */
int SV_LiveEditAvailable(void); /* server/sv_game.c, live editing */
int SV_LiveSpawnedEntity(int map_index);
int SV_LiveSpawnEntity(const char *entity_text, int replace, int map_index);
void SV_LiveRemoveEntity(int edict);
int SV_LiveLevelCount(void);
unsigned CM_MapChecksum(void);
int CM_ModelBounds(int model, float *mins, float *maxs);
float CM_NavTrace(const float *start, const float *end, const float *mins, const float *maxs, int contents_mask,
	float *endpos); /* common/collision.c: world-only box trace */
}

/* the renderer's vertex is ImGui's own */
static_assert(sizeof(ImDrawVert) == 20, "ImDrawVert must match refui_vertex_t");
static_assert(sizeof(ImDrawIdx) == 2, "ImDrawIdx must be 16 bit");

namespace
{
	/* M_PI isn't in every C++ library's headers (MinGW, MSVC without _USE_MATH_DEFINES) */
	constexpr float editor_pi = 3.14159265358979323846f;

	bool editor_open;
	bool editor_ready; /* the ImGui context exists */

	/* the camera */
	bool camera_set, looking;
	float camera_origin[3], camera_angles[3];
	bool move_keys[8]; /* forward back left right up down fast */
	enum { MOVE_FORWARD, MOVE_BACK, MOVE_LEFT, MOVE_RIGHT, MOVE_UP, MOVE_DOWN, MOVE_FAST };
	float was_paused;

	bool show_demo;
	ImGuiStyle base_style; /* the style at scale 1 */
	float current_scale;

	/* sizes follow the screen: 1x at 720 pixels high, 2x at 1440 */
	void UpdateScale(int height)
	{
		float scale = (height > 720) ? (float)height / 720.0f : 1.0f;

		if (scale == current_scale)
		{
			return;
		}

		ImGuiStyle &style = ImGui::GetStyle();
		style = base_style;
		style.ScaleAllSizes(scale);
		style.FontScaleDpi = scale;
		current_scale = scale;
	}

	void ToggleEditor(void)
	{
		if (!editor_open && !R_HasUIDrawing())
		{
			Com_Printf("The editor needs the Vulkan or OpenGL 3 renderer (vid_renderer vk or gl3).\n");
			return;
		}

		editor_open = !editor_open;

		/* single player stops while the editor is open, as it was before after */
		if (editor_open)
		{
			was_paused = Cvar_VariableValue("paused");
			Cvar_Set("paused", "1");
			camera_set = false; /* it starts where the player looks */
			looking = false;
			std::fill(std::begin(move_keys), std::end(move_keys), false);
		}
		else if (!was_paused)
		{
			Cvar_Set("paused", "0");
		}
	}

	/* ---- the map's entities, as the map file has them (the document) ---- */

	/* which kinds of markers are drawn (the Show checkboxes) */
	enum MarkerKind { KIND_MONSTER, KIND_ITEM, KIND_START, KIND_LIGHT, KIND_TRIGGER, KIND_BRUSH, KIND_OTHER, KIND_COUNT };
	const char *kind_names[KIND_COUNT] = {"Monsters", "Items", "Player starts", "Lights", "Triggers", "Brush entities", "Other"};
	bool show_kind[KIND_COUNT] = {true, true, true, true, false, false, true};
	float show_distance = 1024.0f;

	struct MapEntity
	{
		std::vector<std::pair<std::string, std::string>> keys;
		std::string classname;
		float mins[3] = {0, 0, 0}, maxs[3] = {0, 0, 0}; /* its marker box, in the world */
		unsigned int color = 0; /* ImGui colour of its marker */
		int kind = 0;
		int original = -1; /* its number in the map file; -1: added in the editor */
		int uid = 0; /* stays the same through edits, undo and redo (live editing) */
		int spawn_index = -1; /* its place in the entity text the running level spawned from; -1: not spawned from it */
	};

	struct Snapshot
	{
		std::vector<MapEntity> entities;
		int selected = -1;
		std::vector<int> selection;
	};

	std::vector<Snapshot> undo_stack, redo_stack;
	bool unsaved; /* the document differs from the edits file */
	char status_text[160]; /* the last save / reload message */
	enum { GIZMO_NONE = -1, GIZMO_X, GIZMO_Y, GIZMO_Z, GIZMO_TURN, GIZMO_FACE = 10 /* 10 to 15: a box volume's faces */ };
	int gizmo_hover = GIZMO_NONE, gizmo_drag = GIZMO_NONE;

	std::vector<MapEntity> original_entities; /* the map file's, as compiled */
	std::vector<MapEntity> map_entities; /* the document: the map with its edits */
	unsigned map_checksum;
	bool map_loaded;
	int selected = -1, hovered = -1;
	/* every picked entity, in the order picked (the gizmo, Delete, Copy and
	   the nudge keys act on all of them); selected is the last one picked */
	std::vector<int> selection;
	int grid_size = 8; /* moves snap to it; [ and ] halve and double it */
	char filter[64];

	bool IsSelected(int index)
	{
		return std::find(selection.begin(), selection.end(), index) != selection.end();
	}

	/* pick one entity, or none (-1) */
	void SelectOnly(int index)
	{
		selected = index;
		selection.clear();

		if (index >= 0)
		{
			selection.push_back(index);
		}
	}

	/* Ctrl+click: add it to the picked ones, or take it out */
	void ToggleSelected(int index)
	{
		if (index < 0)
		{
			return;
		}

		auto found = std::find(selection.begin(), selection.end(), index);

		if (found != selection.end())
		{
			selection.erase(found);
			selected = selection.empty() ? -1 : selection.back();
		}
		else
		{
			selection.push_back(index);
			selected = index;
		}
	}

	/* add without taking out (find, select all, editor_select_add) */
	void AddToSelection(int index)
	{
		if (index >= 0 && !IsSelected(index))
		{
			selection.push_back(index);
		}

		selected = (index >= 0) ? index : selected;
	}

	const char *KeyValue(const MapEntity &ent, const char *key)
	{
		auto found = std::find_if(ent.keys.begin(), ent.keys.end(),
			[key](const std::pair<std::string, std::string> &pair) { return pair.first == key; });

		return (found != ent.keys.end()) ? found->second.c_str() : nullptr;
	}

	/* where and how big its marker is: brush entities their model's bounds,
	   point entities a box by kind */
	void PlaceMarker(MapEntity &ent)
	{
		const char *model = KeyValue(ent, "model");
		const char *origin_text = KeyValue(ent, "origin");
		float origin[3] = {0, 0, 0}, half[3] = {8, 8, 8}, low = -8, high = 8;
		const std::string &name = ent.classname;

		if (origin_text)
		{
			sscanf(origin_text, "%f %f %f", &origin[0], &origin[1], &origin[2]);
		}

		/* a box volume: a trigger with no brushes, its "mins" and "maxs" around the origin */
		const char *box_mins = KeyValue(ent, "mins"), *box_maxs = KeyValue(ent, "maxs");
		float low_corner[3], high_corner[3];

		if (!(model && model[0] == '*') && box_mins && box_maxs &&
			sscanf(box_mins, "%f %f %f", &low_corner[0], &low_corner[1], &low_corner[2]) == 3 &&
			sscanf(box_maxs, "%f %f %f", &high_corner[0], &high_corner[1], &high_corner[2]) == 3)
		{
			for (int n = 0; n < 3; n++)
			{
				ent.mins[n] = origin[n] + low_corner[n];
				ent.maxs[n] = origin[n] + high_corner[n];
			}

			ent.kind = (name.compare(0, 8, "trigger_") == 0) ? KIND_TRIGGER : KIND_OTHER;
			ent.color = IM_COL32(60, 220, 220, 255);
			return;
		}

		if (model && model[0] == '*' && CM_ModelBounds(atoi(model + 1), ent.mins, ent.maxs))
		{
			for (int n = 0; n < 3; n++)
			{
				ent.mins[n] += origin[n];
				ent.maxs[n] += origin[n];
			}

			ent.kind = (name.compare(0, 8, "trigger_") == 0) ? KIND_TRIGGER : KIND_BRUSH;
			ent.color = (ent.kind == KIND_TRIGGER) ? IM_COL32(60, 220, 220, 255) : IM_COL32(200, 140, 255, 255);
			return;
		}

		ent.color = IM_COL32(170, 170, 170, 255);
		ent.kind = KIND_OTHER;

		if (name.compare(0, 8, "monster_") == 0)
		{
			ent.kind = KIND_MONSTER;
			half[0] = half[1] = 16;
			low = -24;
			high = 32;
			ent.color = IM_COL32(255, 70, 70, 255);
		}
		else if (name.compare(0, 5, "item_") == 0 || name.compare(0, 7, "weapon_") == 0 ||
				 name.compare(0, 5, "ammo_") == 0 || name.compare(0, 4, "key_") == 0)
		{
			half[0] = half[1] = 15;
			low = -15;
			high = 15;
			ent.kind = KIND_ITEM;
			ent.color = IM_COL32(80, 230, 80, 255);
		}
		else if (name.compare(0, 11, "info_player") == 0)
		{
			half[0] = half[1] = 16;
			low = -24;
			high = 32;
			ent.kind = KIND_START;
			ent.color = IM_COL32(80, 140, 255, 255);
		}
		else if (name == "light" || name.compare(0, 6, "light_") == 0)
		{
			ent.kind = KIND_LIGHT;
			ent.color = IM_COL32(255, 230, 90, 255);
		}

		for (int n = 0; n < 2; n++)
		{
			ent.mins[n] = origin[n] - half[n];
			ent.maxs[n] = origin[n] + half[n];
		}

		ent.mins[2] = origin[2] + low;
		ent.maxs[2] = origin[2] + high;

		/* the definitions' size and colour, where they give one */
		const entity_defs::Class *entity_class = entity_defs::Find(name);

		if (entity_class && entity_class->has_size)
		{
			for (int n = 0; n < 3; n++)
			{
				ent.mins[n] = origin[n] + entity_class->mins[n];
				ent.maxs[n] = origin[n] + entity_class->maxs[n];
			}
		}

		if (entity_class && entity_class->has_color && ent.kind == KIND_OTHER)
		{
			ent.color = IM_COL32((int)(entity_class->color[0] * 255), (int)(entity_class->color[1] * 255),
				(int)(entity_class->color[2] * 255), 255);
		}
	}

	int next_uid = 1;

	int NewUid(void)
	{
		return next_uid++;
	}

	/* blocks of quoted key / value pairs in braces (map entity text, edit files) */
	std::vector<MapEntity> ParseEntities(const char *text, size_t size)
	{
		std::vector<MapEntity> list;
		const char *at = text, *end = text + size;
		MapEntity current;
		bool inside = false, have_key = false;
		std::string token, key;

		while (at < end && *at)
		{
			if (at[0] == '/' && at + 1 < end && at[1] == '/')
			{
				while (at < end && *at && *at != '\n')
				{
					at++;
				}
			}
			else if (*at == '{')
			{
				current = MapEntity();
				inside = true;
				have_key = false;
				at++;
			}
			else if (*at == '}')
			{
				if (inside)
				{
					const char *classname = KeyValue(current, "classname");

					current.classname = classname ? classname : "";
					list.push_back(current);
				}

				inside = false;
				at++;
			}
			else if (*at == '"')
			{
				const char *close = static_cast<const char *>(memchr(at + 1, '"', end - at - 1));

				if (!close)
				{
					break;
				}

				token.assign(at + 1, close - at - 1);
				at = close + 1;

				if (!have_key)
				{
					key = token;
					have_key = true;
				}
				else
				{
					current.keys.emplace_back(key, token);
					have_key = false;
				}
			}
			else
			{
				at++;
			}
		}

		return list;
	}

	void SetKey(MapEntity &ent, const std::string &key, const std::string &value)
	{
		auto found = std::find_if(ent.keys.begin(), ent.keys.end(),
			[&key](const std::pair<std::string, std::string> &pair) { return pair.first == key; });

		if (found != ent.keys.end())
		{
			found->second = value;
		}
		else
		{
			ent.keys.emplace_back(key, value);
		}
	}

	void RemoveKey(MapEntity &ent, const std::string &key)
	{
		for (size_t i = 0; i < ent.keys.size(); i++)
		{
			if (ent.keys[i].first == key)
			{
				ent.keys.erase(ent.keys.begin() + i);
				return;
			}
		}
	}

	bool SamePlace(const char *a, const char *b)
	{
		float pa[3] = {0, 0, 0}, pb[3] = {0, 0, 0};

		if (!a || !b)
		{
			return !a && !b;
		}

		sscanf(a, "%f %f %f", &pa[0], &pa[1], &pa[2]);
		sscanf(b, "%f %f %f", &pb[0], &pb[1], &pb[2]);
		return fabsf(pa[0] - pb[0]) < 1 && fabsf(pa[1] - pb[1]) < 1 && fabsf(pa[2] - pb[2]) < 1;
	}

	std::string MapName(void)
	{
		const char *name = Cvar_VariableString("mapname");

		return name ? name : "";
	}

	/* the map with maps/<map>.edits applied, the way the server does it
	   (common/edits.c): the document the editor changes */
	std::vector<MapEntity> BuildFromEditsFile(void)
	{
		std::vector<MapEntity> list;

		std::string path = "maps/" + MapName() + ".edits";
		void *buffer = nullptr;
		int length = FS_LoadFile(path.c_str(), &buffer);

		list = original_entities;

		for (size_t i = 0; i < list.size(); i++)
		{
			list[i].original = (int)i;
		}

		if (length <= 0 || !buffer)
		{
			return list;
		}

		std::vector<MapEntity> edits = ParseEntities(static_cast<const char *>(buffer), (size_t)length);
		std::vector<bool> deleted(list.size(), false);

		FS_FreeFile(buffer);

		for (const MapEntity &edit : edits)
		{
			const char *kind = KeyValue(edit, "edit");

			if (!kind)
			{
				continue;
			}

			if (!strcmp(kind, "add"))
			{
				MapEntity added;

				for (const auto &pair : edit.keys)
				{
					if (pair.first != "edit" && pair.first[0] != '-')
					{
						added.keys.push_back(pair);
					}
				}

				added.classname = KeyValue(added, "classname") ? KeyValue(added, "classname") : "";
				added.original = -1;
				list.push_back(added);
				continue;
			}

			/* the entity it's about: by number, else by class and place */
			const char *number = KeyValue(edit, "entity");
			const char *classname = KeyValue(edit, "was_classname") ? KeyValue(edit, "was_classname") :
				KeyValue(edit, "classname");
			const char *was_origin = KeyValue(edit, "was_origin");
			int target = -1;

			if (!classname)
			{
				continue;
			}

			if (number)
			{
				int n = atoi(number);

				if (n >= 0 && n < (int)original_entities.size() && !deleted[n] &&
					original_entities[n].classname == classname &&
					(!was_origin || SamePlace(KeyValue(original_entities[n], "origin"), was_origin)))
				{
					target = n;
				}
			}

			for (int n = 0; target < 0 && was_origin && n < (int)original_entities.size(); n++)
			{
				if (!deleted[n] && original_entities[n].classname == classname &&
					SamePlace(KeyValue(original_entities[n], "origin"), was_origin))
				{
					target = n;
				}
			}

			if (target < 0)
			{
				continue;
			}

			if (!strcmp(kind, "delete"))
			{
				deleted[target] = true;
				continue;
			}

			for (const auto &pair : edit.keys)
			{
				if (pair.first == "edit" || pair.first == "entity" || pair.first == "was_origin" ||
					pair.first == "was_classname")
				{
					continue;
				}

				if (pair.first[0] == '-')
				{
					RemoveKey(list[target], pair.first.substr(1));
				}
				else
				{
					SetKey(list[target], pair.first, pair.second);
				}
			}

			const char *name = KeyValue(list[target], "classname");
			list[target].classname = name ? name : "";
		}

		/* deleted ones leave the document (from the end, so numbers hold) */
		for (int n = (int)deleted.size() - 1; n >= 0; n--)
		{
			if (deleted[n])
			{
				list.erase(list.begin() + n);
			}
		}
	
		return list;
	}

	void ApplyEditsFile(void)
	{
		map_entities = BuildFromEditsFile();

		for (MapEntity &ent : map_entities)
		{
			ent.uid = NewUid();
		}
	}

	void PlaceAllMarkers(void)
	{
		for (MapEntity &ent : map_entities)
		{
			PlaceMarker(ent);
		}
	}

	void LiveLevelCheck(void);
	void LoadMapDocument(void);

	/* the entity text of the map loaded now, read again when the map changes;
	   then, if a level was spawned since, live editing starts from it (before
	   any change is made) */
	void LoadMapEntities(void)
	{
		LoadMapDocument();
		LiveLevelCheck();
	}

	void LoadMapDocument(void)
	{
		int size = 0;
		const char *text = CM_EntityString(&size);
		unsigned checksum = CM_MapChecksum();

		if (map_loaded && checksum == map_checksum)
		{
			return;
		}

		original_entities = (text && size > 0) ? ParseEntities(text, (size_t)size) : std::vector<MapEntity>();
		SelectOnly(-1);
		hovered = -1;
		gizmo_drag = GIZMO_NONE;
		undo_stack.clear();
		redo_stack.clear();
		unsaved = false;
		status_text[0] = '\0';
		map_checksum = checksum;
		map_loaded = true;
		entity_defs::Load();
		ApplyEditsFile();
		PlaceAllMarkers();
	}

	/* ---- live editing: the running level follows the document ---- */

	bool live_edit = true; /* the Live checkbox */
	std::vector<MapEntity> live_synced; /* the document as the running level has it */
	int live_level = -1; /* SV_LiveLevelCount when live_synced was taken */

	/* entities added in the editor get a place past the map's, so the game
	   finds them the same way as map entities (a cached edict number could
	   go stale: the entity dies, and its slot holds something else) */
	const int live_added_base = 1 << 24;

	int AddedSpawnIndex(int uid)
	{
		return live_added_base + uid;
	}

	/* the edict a document entity is in the running level, -1 if none */
	int LiveEdictOf(const MapEntity &ent)
	{
		return (ent.spawn_index > 0) ? SV_LiveSpawnedEntity(ent.spawn_index) : -1;
	}

	/* key / value text for the game; a quote would end a value early, so
	   it becomes an apostrophe (map files can't hold quotes either) */
	std::string EntityText(const MapEntity &ent)
	{
		std::string text = "{\n";

		for (const auto &pair : ent.keys)
		{
			std::string key = pair.first, value = pair.second;

			std::replace(key.begin(), key.end(), '"', '\'');
			std::replace(value.begin(), value.end(), '"', '\'');
			text += "\"" + key + "\" \"" + value + "\"\n";
		}

		return text + "}\n";
	}

	/* not ready to spawn: a brush model being typed ("*", "*9" past the
	   map's models) would stop the level */
	bool LiveReady(const MapEntity &ent)
	{
		const char *model = KeyValue(ent, "model");
		float mins[3], maxs[3];

		if (!model || model[0] != '*')
		{
			return true;
		}

		return model[1] >= '0' && model[1] <= '9' && CM_ModelBounds(atoi(model + 1), mins, maxs);
	}

	/* a level was spawned (a reload, a load, the map's own start): it came
	   from the saved edits file, not from the document (which may hold
	   unsaved changes). Builds what the level holds, matched to the document
	   (map entities by their map number, added ones in order); the next sync
	   sends the document's differences */
	void LiveLevelChanged(void)
	{
		std::vector<MapEntity> spawned = BuildFromEditsFile();
		std::vector<bool> matched(map_entities.size(), false);
		size_t next_added = 0;

		for (size_t i = 0; i < spawned.size(); i++)
		{
			MapEntity &level_ent = spawned[i];
			int found = -1;

			level_ent.spawn_index = (int)i;

			if (level_ent.original >= 0)
			{
				for (size_t d = 0; d < map_entities.size() && found < 0; d++)
				{
					if (!matched[d] && map_entities[d].original == level_ent.original)
					{
						found = (int)d;
					}
				}
			}
			else
			{
				for (; next_added < map_entities.size() && found < 0; next_added++)
				{
					if (!matched[next_added] && map_entities[next_added].original < 0)
					{
						found = (int)next_added;
					}
				}
			}

			if (found >= 0)
			{
				matched[found] = true;
				level_ent.uid = map_entities[found].uid;
				map_entities[found].spawn_index = (int)i;
			}
			else
			{
				level_ent.uid = NewUid(); /* the document deleted it: the sync removes it */
			}
		}

		/* the document's own additions, not in the level yet */
		for (size_t d = 0; d < map_entities.size(); d++)
		{
			if (!matched[d])
			{
				map_entities[d].spawn_index = AddedSpawnIndex(map_entities[d].uid);
			}
		}

		/* snapshots: by uid where the document has it, map entities by number */
		auto renumber = [this_spawned = &spawned](std::vector<Snapshot> &stack) {
			for (Snapshot &snapshot : stack)
			{
				for (MapEntity &ent : snapshot.entities)
				{
					auto found = std::find_if(this_spawned->begin(), this_spawned->end(),
						[&ent](const MapEntity &level_ent) {
							return level_ent.uid == ent.uid || (ent.original >= 0 && level_ent.original == ent.original);
						});

					ent.spawn_index = (found != this_spawned->end()) ? found->spawn_index : AddedSpawnIndex(ent.uid);
				}
			}
		};

		renumber(undo_stack);
		renumber(redo_stack);
		live_synced = spawned;
		live_level = SV_LiveLevelCount();
	}

	void LiveLevelCheck(void)
	{
		if (SV_LiveEditAvailable() && live_level != SV_LiveLevelCount())
		{
			LiveLevelChanged();
		}
	}

	/* once a frame: what changed in the document since the last sync is
	   removed, spawned or respawned in the running level. Typing waits until
	   the field is left, and an entity that isn't ready waits for its next
	   change */
	void SyncLive(void)
	{
		if (!SV_LiveEditAvailable())
		{
			return;
		}

		LiveLevelCheck();

		if (!live_edit || (ImGui::GetCurrentContext() && ImGui::GetIO().WantTextInput))
		{
			return;
		}

		auto find_uid = [](const std::vector<MapEntity> &list, int uid) -> const MapEntity * {
			auto found = std::find_if(list.begin(), list.end(), [uid](const MapEntity &ent) { return ent.uid == uid; });

			return (found != list.end()) ? &*found : nullptr;
		};

		std::vector<MapEntity> next_synced;

		/* deleted */
		for (const MapEntity &was : live_synced)
		{
			if (!find_uid(map_entities, was.uid) && was.classname != "worldspawn")
			{
				SV_LiveRemoveEntity(LiveEdictOf(was));
			}
		}

		/* added, or changed */
		for (const MapEntity &now : map_entities)
		{
			const MapEntity *was = find_uid(live_synced, now.uid);

			if (now.classname == "worldspawn" || (was && was->keys == now.keys))
			{
				next_synced.push_back(was ? *was : now); /* the world's keys need a reload */
				continue;
			}

			if (!LiveReady(now))
			{
				if (was)
				{
					next_synced.push_back(*was); /* waits for its next change */
				}

				continue;
			}

			SV_LiveSpawnEntity(EntityText(now).c_str(), was ? LiveEdictOf(*was) : -1, now.spawn_index);
			next_synced.push_back(now);
		}

		live_synced = next_synced;
	}

	/* ---- the camera ---- */


	void AngleVectorsF(const float *angles, float *forward, float *right, float *up)
	{
		const float yaw = angles[1] * editor_pi / 180.0f, pitch = angles[0] * editor_pi / 180.0f;
		const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);

		forward[0] = cp * cy;
		forward[1] = cp * sy;
		forward[2] = -sp;
		right[0] = sy;
		right[1] = -cy;
		right[2] = 0;
		up[0] = sp * cy;
		up[1] = sp * sy;
		up[2] = cp;
	}

	/* ---- picking ---- */

	/* the world ray through screen pixel (x, y) of the last drawn view */
	void ScreenRay(float x, float y, float *start, float *direction)
	{
		float angles[3], rect[4], fov[2], forward[3], right[3], up[3];

		Editor_ViewInfo(start, angles, rect, fov);
		AngleVectorsF(angles, forward, right, up);

		const float nx = ((x - rect[0]) / rect[2]) * 2.0f - 1.0f;
		const float ny = 1.0f - ((y - rect[1]) / rect[3]) * 2.0f;
		const float tx = tanf(fov[0] * editor_pi / 360.0f), ty = tanf(fov[1] * editor_pi / 360.0f);
		float length = 0;

		for (int n = 0; n < 3; n++)
		{
			direction[n] = forward[n] + right[n] * nx * tx + up[n] * ny * ty;
			length += direction[n] * direction[n];
		}

		length = sqrtf(length);

		for (int n = 0; n < 3; n++)
		{
			direction[n] /= length;
		}
	}

	/* distance along the ray to the box, or -1 if it misses */
	float RayBox(const float *start, const float *direction, const float *mins, const float *maxs)
	{
		float near_t = 0.0f, far_t = 1.0e9f;

		for (int n = 0; n < 3; n++)
		{
			if (fabsf(direction[n]) < 1.0e-6f)
			{
				if (start[n] < mins[n] || start[n] > maxs[n])
				{
					return -1.0f;
				}

				continue;
			}

			float t1 = (mins[n] - start[n]) / direction[n], t2 = (maxs[n] - start[n]) / direction[n];

			if (t1 > t2)
			{
				std::swap(t1, t2);
			}

			near_t = std::max(near_t, t1);
			far_t = std::min(far_t, t2);

			if (near_t > far_t)
			{
				return -1.0f;
			}
		}

		return near_t;
	}

	/* the nearest marker under screen pixel (x, y), -1 for none; brush
	   entities lose to point entities inside them */
	int PickAt(float x, float y)
	{
		float start[3], direction[3];
		int best = -1;
		float best_distance = 1.0e9f;

		ScreenRay(x, y, start, direction);

		for (int i = 0; i < (int)map_entities.size(); i++)
		{
			const MapEntity &ent = map_entities[i];
			float distance = RayBox(start, direction, ent.mins, ent.maxs);

			if (distance < 0)
			{
				continue;
			}

			if (KeyValue(ent, "model") && KeyValue(ent, "model")[0] == '*')
			{
				distance += 64.0f; /* a point entity inside a brush entity wins */
			}

			if (distance < best_distance && distance < 4096.0f)
			{
				best = i;
				best_distance = distance;
			}
		}

		return best;
	}

	/* ---- changing the document: undo, saving to maps/<map>.edits ---- */

	const size_t undo_limit = 200;

	/* before every change: the document as it was */
	void PushUndo(void)
	{
		undo_stack.push_back({map_entities, selected, selection});

		if (undo_stack.size() > undo_limit)
		{
			undo_stack.erase(undo_stack.begin());
		}

		redo_stack.clear();
		unsaved = true;
	}

	void Undo(void)
	{
		if (undo_stack.empty())
		{
			return;
		}

		redo_stack.push_back({map_entities, selected, selection});
		map_entities = undo_stack.back().entities;
		selected = undo_stack.back().selected;
		selection = undo_stack.back().selection;
		undo_stack.pop_back();
		unsaved = true;
	}

	void Redo(void)
	{
		if (redo_stack.empty())
		{
			return;
		}

		undo_stack.push_back({map_entities, selected, selection});
		map_entities = redo_stack.back().entities;
		selected = redo_stack.back().selected;
		selection = redo_stack.back().selection;
		redo_stack.pop_back();
		unsaved = true;
	}

	void VectorCopyF(const float *from, float *to)
	{
		to[0] = from[0];
		to[1] = from[1];
		to[2] = from[2];
	}

	/* "x y z" with whole numbers kept whole */
	std::string VectorText(const float *v)
	{
		char text[96];

		snprintf(text, sizeof(text), "%g %g %g", v[0], v[1], v[2]);
		return text;
	}

	bool ReadVector(const MapEntity &ent, const char *key, float *v)
	{
		const char *text = KeyValue(ent, key);

		v[0] = v[1] = v[2] = 0;
		return text && sscanf(text, "%f %f %f", &v[0], &v[1], &v[2]) == 3;
	}

	/* a key changed: classname and the marker follow */
	void KeyChanged(MapEntity &ent)
	{
		const char *name = KeyValue(ent, "classname");

		ent.classname = name ? name : "";
		PlaceMarker(ent);
	}

	void AppendPair(std::string &out, const std::string &key, const std::string &value)
	{
		out += "\"" + key + "\" \"" + value + "\"\n";
	}

	/* the edits file for the document: the differences from the map */
	std::string EditsText(int *count)
	{
		std::string out = "// OpenTech2 editor changes to maps/" + MapName() + ".bsp, applied when it loads.\n"
			"// Bake or export them with editor_bake / editor_export (mods/EDITOR.md).\n";
		std::vector<int> document_of(original_entities.size(), -1);

		*count = 0;

		for (size_t d = 0; d < map_entities.size(); d++)
		{
			int original = map_entities[d].original;

			if (original >= 0 && original < (int)original_entities.size())
			{
				document_of[original] = (int)d;
			}
		}

		for (size_t i = 0; i < original_entities.size(); i++)
		{
			const MapEntity &was = original_entities[i];
			const char *was_origin = KeyValue(was, "origin");
			std::string block;

			if (document_of[i] < 0)
			{
				block = "\"edit\" \"delete\"\n";
			}
			else
			{
				const MapEntity &now = map_entities[document_of[i]];

				for (const auto &pair : now.keys)
				{
					const char *old_value = KeyValue(was, pair.first.c_str());

					if (!old_value || pair.second != old_value)
					{
						AppendPair(block, pair.first, pair.second);
					}
				}

				for (const auto &pair : was.keys)
				{
					if (!KeyValue(now, pair.first.c_str()))
					{
						AppendPair(block, "-" + pair.first, "");
					}
				}

				if (block.empty())
				{
					continue;
				}

				block = "\"edit\" \"change\"\n" + block;
			}

			std::string head = "{\n" + block.substr(0, block.find('\n') + 1);

			AppendPair(head, "entity", std::to_string(i));
			AppendPair(head, "was_classname", was.classname);

			if (was_origin)
			{
				AppendPair(head, "was_origin", was_origin);
			}

			out += head + block.substr(block.find('\n') + 1) + "}\n";
			(*count)++;
		}

		for (const MapEntity &ent : map_entities)
		{
			if (ent.original < 0)
			{
				out += "{\n\"edit\" \"add\"\n";

				for (const auto &pair : ent.keys)
				{
					AppendPair(out, pair.first, pair.second);
				}

				out += "}\n";
				(*count)++;
			}
		}

		return out;
	}

	std::string EditsPath(void)
	{
		return std::string(FS_Gamedir()) + "/maps/" + MapName() + ".edits";
	}

	/* writes maps/<map>.edits in the user's game folder (none: removed) */
	bool SaveEdits(void)
	{
		int count = 0;
		std::string text = EditsText(&count);
		std::string path = EditsPath();

		if (MapName().empty())
		{
			return false;
		}

		if (count == 0)
		{
			remove(path.c_str());
			snprintf(status_text, sizeof(status_text), "No changes: %s removed.", path.c_str());
			unsaved = false;
			return true;
		}

		FS_CreatePath(path.c_str());
		FILE *file = fopen(path.c_str(), "wb");

		if (!file)
		{
			snprintf(status_text, sizeof(status_text), "Can't write %s", path.c_str());
			return false;
		}

		fwrite(text.data(), 1, text.size(), file);
		fclose(file);
		snprintf(status_text, sizeof(status_text), "Saved %d change%s to %s", count, (count == 1) ? "" : "s",
			path.c_str());
		Com_Printf("%s\n", status_text);
		unsaved = false;
		return true;
	}

	/* saves, then loads the level again so the game spawns the changes; the
	   editor and its camera stay */
	void SaveAndReload(void)
	{
		if (SaveEdits())
		{
			Cbuf_AddText(("map " + MapName() + "\n").c_str());
		}
	}

	bool IsBrushEntity(const MapEntity &ent)
	{
		const char *model = KeyValue(ent, "model");

		return (model && model[0] == '*') || ent.classname == "worldspawn";
	}

	/* the picked entities the move tools can change (never the world) */
	std::vector<int> MovableSelection(void)
	{
		std::vector<int> list;

		std::copy_if(selection.begin(), selection.end(), std::back_inserter(list), [](int index) {
			return index >= 0 && index < (int)map_entities.size() && map_entities[index].classname != "worldspawn";
		});

		return list;
	}

	void DeleteSelected(void)
	{
		std::vector<int> doomed = MovableSelection();

		if (doomed.empty())
		{
			return;
		}

		PushUndo();
		std::sort(doomed.rbegin(), doomed.rend()); /* from the back, so the numbers stay right */

		for (int index : doomed)
		{
			map_entities.erase(map_entities.begin() + index);
		}

		SelectOnly(-1);
	}

	/* copies of the picked point entities, moved by offset on x, and they get
	   picked (brush entities can't be copied: their brushes are in the map).
	   with_undo false: the caller took the undo step (a copy-drag) */
	bool CopySelection(float offset, bool with_undo)
	{
		std::vector<int> sources;
		bool skipped_brush = false;

		for (int index : MovableSelection())
		{
			if (IsBrushEntity(map_entities[index]))
			{
				skipped_brush = true;
			}
			else
			{
				sources.push_back(index);
			}
		}

		if (skipped_brush)
		{
			snprintf(status_text, sizeof(status_text), "Brush entities can't be copied (their brushes are in the map).");
		}

		if (sources.empty())
		{
			return false;
		}

		if (with_undo)
		{
			PushUndo();
		}

		std::vector<int> copies;

		for (int index : sources)
		{
			MapEntity copy = map_entities[index];
			float origin[3];

			ReadVector(copy, "origin", origin);
			origin[0] += offset;
			SetKey(copy, "origin", VectorText(origin));
			copy.original = -1;
			copy.uid = NewUid();
			copy.spawn_index = AddedSpawnIndex(copy.uid);
			KeyChanged(copy);
			map_entities.push_back(copy);
			copies.push_back((int)map_entities.size() - 1);
		}

		selection = copies;
		selected = copies.back();
		return true;
	}

	/* Ctrl+D and the Copy button: one grid step over (16 at least, so it shows) */
	void DuplicateSelected(void)
	{
		CopySelection((float)std::max(grid_size, 16), true);
	}

	/* the nudge keys and editor_nudge: every picked entity moves by delta */
	void MoveSelection(const float *delta)
	{
		std::vector<int> movers = MovableSelection();

		if (movers.empty())
		{
			return;
		}

		PushUndo();

		for (int index : movers)
		{
			MapEntity &ent = map_entities[index];
			float origin[3];

			ReadVector(ent, "origin", origin);

			for (int n = 0; n < 3; n++)
			{
				origin[n] += delta[n];
			}

			SetKey(ent, "origin", VectorText(origin));
			KeyChanged(ent);
		}
	}

	const int world_solid = 1 | 2; /* CONTENTS_SOLID | CONTENTS_WINDOW: what stops a drop or a placement */

	/* the marker box around the entity's origin (point entities) */
	void MarkerBoxAround(const MapEntity &ent, float *mins, float *maxs)
	{
		float origin[3];

		ReadVector(ent, "origin", origin);

		for (int n = 0; n < 3; n++)
		{
			mins[n] = ent.mins[n] - origin[n];
			maxs[n] = ent.maxs[n] - origin[n];
		}
	}

	/* End and editor_drop: the picked point entities fall until their box
	   stands on the world (whole units, just above the floor) */
	void DropSelected(void)
	{
		const std::vector<int> movers = MovableSelection();
		std::vector<int> droppers;

		std::copy_if(movers.begin(), movers.end(), std::back_inserter(droppers),
			[](int index) { return !IsBrushEntity(map_entities[index]); });

		if (droppers.empty())
		{
			return;
		}

		PushUndo();

		for (int index : droppers)
		{
			MapEntity &ent = map_entities[index];
			float origin[3], mins[3], maxs[3], bottom[3], landed[3];

			ReadVector(ent, "origin", origin);
			MarkerBoxAround(ent, mins, maxs);
			VectorCopyF(origin, bottom);
			bottom[2] -= 4096.0f;

			float fraction = CM_NavTrace(origin, bottom, mins, maxs, world_solid, landed);

			if (fraction < 0.0f || fraction >= 1.0f)
			{
				continue; /* starts in a wall, or nothing below */
			}

			origin[2] = roundf(landed[2]); /* the trace stops a hair above the floor */
			SetKey(ent, "origin", VectorText(origin));
			KeyChanged(ent);
		}
	}

	/* a targetname no entity has yet: t1, t2, ... (as TrenchBroom names them) */
	std::string FreeTargetName(void)
	{
		for (int number = 1;; number++)
		{
			std::string name = "t" + std::to_string(number);
			bool used = false;

			for (const MapEntity &ent : map_entities)
			{
				const char *other = KeyValue(ent, "targetname");
				used = used || (other && name == other);
			}

			if (!used)
			{
				return name;
			}
		}
	}

	/* the picked entities trigger the one at index: their target is its
	   targetname (it gets a new one if it has none) */
	void LinkSelectionTo(int index)
	{
		if (index < 0 || index >= (int)map_entities.size() || selection.empty())
		{
			return;
		}

		PushUndo();
		const char *existing = KeyValue(map_entities[index], "targetname");
		std::string name = (existing && existing[0]) ? existing : FreeTargetName();

		SetKey(map_entities[index], "targetname", name);
		KeyChanged(map_entities[index]);

		for (int linker : selection)
		{
			if (linker != index && linker >= 0 && linker < (int)map_entities.size())
			{
				SetKey(map_entities[linker], "target", name);
				KeyChanged(map_entities[linker]);
			}
		}

		snprintf(status_text, sizeof(status_text), "Linked: target \"%s\".", name.c_str());
	}

	/* a brush class added in the editor gets a box volume instead of brushes:
	   the triggers, classes whose definitions are brush classes, and the box
	   volume point classes (misc_spawn_zone and the other "_zone"s) */
	bool WantsBox(const char *classname)
	{
		const entity_defs::Class *entity_class = entity_defs::Find(classname);
		const size_t length = strlen(classname);

		if (length > 5 && strcmp(classname + length - 5, "_zone") == 0)
		{
			return true;
		}

		if (entity_class)
		{
			return entity_class->kind == entity_defs::Class::SOLID;
		}

		return strncmp(classname, "trigger_", 8) == 0;
	}

	/* a new entity of a class at origin, picked */
	void AddEntityAt(const char *classname, const float *origin)
	{
		PushUndo();
		MapEntity ent;

		ent.keys.emplace_back("classname", classname);
		ent.keys.emplace_back("origin", VectorText(origin));

		if (WantsBox(classname))
		{
			ent.keys.emplace_back("mins", "-32 -32 -32");
			ent.keys.emplace_back("maxs", "32 32 32");
		}

		ent.original = -1;
		ent.uid = NewUid();
		ent.spawn_index = AddedSpawnIndex(ent.uid);
		KeyChanged(ent);
		map_entities.push_back(ent);
		SelectOnly((int)map_entities.size() - 1);
	}

	float SnapToGrid(float value)
	{
		return roundf(value / (float)grid_size) * (float)grid_size;
	}

	/* a new entity of a class, 128 units ahead of the camera on the grid */
	void AddEntity(const char *classname)
	{
		float forward[3], right[3], up[3], origin[3];

		if (!classname[0])
		{
			return;
		}

		AngleVectorsF(camera_angles, forward, right, up);

		for (int n = 0; n < 3; n++)
		{
			origin[n] = SnapToGrid(camera_origin[n] + forward[n] * 128.0f);
		}

		AddEntityAt(classname, origin);
	}

	/* click to place: the class's box flies along the ray through the
	   pointer until it touches the world, snaps to the grid where that
	   fits, and drops to the floor */
	void PlaceAtScreen(const char *classname, float x, float y)
	{
		float start[3], direction[3], end[3], hit[3], mins[3], maxs[3];

		if (!classname[0])
		{
			return;
		}

		ScreenRay(x, y, start, direction);

		for (int n = 0; n < 3; n++)
		{
			end[n] = start[n] + direction[n] * 8192.0f;
		}

		/* the class's box: a throwaway entity at the world's middle */
		MapEntity probe;
		probe.keys.emplace_back("classname", classname);
		probe.keys.emplace_back("origin", "0 0 0");
		KeyChanged(probe);
		MarkerBoxAround(probe, mins, maxs);

		float fraction = CM_NavTrace(start, end, mins, maxs, world_solid, hit);

		if (fraction < 0.0f)
		{
			const float point[3] = {0, 0, 0};

			/* the camera is too close to a wall for the box: a point ray */
			fraction = CM_NavTrace(start, end, point, point, world_solid, hit);
		}

		if (fraction < 0.0f || fraction >= 1.0f)
		{
			snprintf(status_text, sizeof(status_text), "Nothing under the pointer to place it on.");
			return;
		}

		/* on the grid, unless that's inside a wall */
		const float snapped[3] = {SnapToGrid(hit[0]), SnapToGrid(hit[1]), hit[2]};

		if (CM_NavTrace(snapped, snapped, mins, maxs, world_solid, nullptr) >= 0.0f)
		{
			VectorCopyF(snapped, hit);
		}

		hit[2] = roundf(hit[2]);
		AddEntityAt(classname, hit);

		const size_t steps = undo_stack.size();

		DropSelected();

		if (undo_stack.size() > steps)
		{
			undo_stack.pop_back(); /* placing and dropping are one undo step */
		}
	}

	/* ---- drawing over the view ---- */

	void DrawBox(ImDrawList *draw, const float *mins, const float *maxs, unsigned int color, float thickness)
	{
		/* a box around the camera would only draw lines through the view */
		if (camera_origin[0] > mins[0] - 8 && camera_origin[0] < maxs[0] + 8 && camera_origin[1] > mins[1] - 8 &&
			camera_origin[1] < maxs[1] + 8 && camera_origin[2] > mins[2] - 8 && camera_origin[2] < maxs[2] + 8)
		{
			return;
		}

		float corners[8][3];
		float screen[8][2];
		bool seen[8];
		static const int edges[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7}, {7, 6}, {6, 4},
			{0, 4}, {1, 5}, {2, 6}, {3, 7}};

		float forward[3], right[3], up[3];

		AngleVectorsF(camera_angles, forward, right, up);

		for (int c = 0; c < 8; c++)
		{
			float depth = 0;

			corners[c][0] = (c & 1) ? maxs[0] : mins[0];
			corners[c][1] = (c & 2) ? maxs[1] : mins[1];
			corners[c][2] = (c & 4) ? maxs[2] : mins[2];

			for (int n = 0; n < 3; n++)
			{
				depth += (corners[c][n] - camera_origin[n]) * forward[n];
			}

			/* corners right at or behind the camera would land anywhere on screen */
			seen[c] = depth > 8.0f && V_ProjectToScreen(corners[c], &screen[c][0], &screen[c][1]) != 0;
		}

		for (int e = 0; e < 12; e++)
		{
			const int a = edges[e][0], b = edges[e][1];

			if (seen[a] && seen[b])
			{
				draw->AddLine(ImVec2(screen[a][0], screen[a][1]), ImVec2(screen[b][0], screen[b][1]), color, thickness);
			}
		}
	}

	void DrawMarkers(void)
	{
		ImDrawList *draw = ImGui::GetBackgroundDrawList();
		const float scale = (current_scale > 0) ? current_scale : 1.0f;

		for (int i = 0; i < (int)map_entities.size(); i++)
		{
			const MapEntity &ent = map_entities[i];
			float middle[3], dist = 0;

			for (int n = 0; n < 3; n++)
			{
				middle[n] = 0.5f * (ent.mins[n] + ent.maxs[n]);
				dist += (middle[n] - camera_origin[n]) * (middle[n] - camera_origin[n]);
			}

			/* nearby ones of the kinds shown, and the picked one always */
			if (!IsSelected(i) && (dist > show_distance * show_distance || !show_kind[ent.kind] ||
									 ent.classname == "worldspawn"))
			{
				continue;
			}

			unsigned int color = ent.color;
			float thickness = 1.0f * scale;

			if (IsSelected(i))
			{
				color = IM_COL32(255, 255, 255, 255);
				thickness = ((i == selected) ? 2.5f : 2.0f) * scale;
			}
			else if (i == hovered)
			{
				thickness = 2.0f * scale;
			}
			else
			{
				color = (color & 0x00ffffff) | 0xa0000000; /* the rest a little see-through */
			}

			DrawBox(draw, ent.mins, ent.maxs, color, thickness);
		}
	}

	/* keys that name another entity's targetname */
	const char *link_keys[] = {"target", "killtarget", "pathtarget", "combattarget", "deathtarget", "healthtarget",
		"itemtarget"};
	bool show_all_links; /* the Show "Links" checkbox: every shown entity's, not just the picked ones' */

	void MarkerMiddle(const MapEntity &ent, float *middle)
	{
		for (int n = 0; n < 3; n++)
		{
			middle[n] = 0.5f * (ent.mins[n] + ent.maxs[n]);
		}
	}

	/* a line from what triggers to what it triggers, with a dot at the end
	   that gets triggered: yellow out of the picked ones, cyan into them */
	void DrawLink(ImDrawList *draw, const MapEntity &from, const MapEntity &to, unsigned int color)
	{
		const float scale = (current_scale > 0) ? current_scale : 1.0f;
		float a[3], b[3], screen_a[2], screen_b[2];

		MarkerMiddle(from, a);
		MarkerMiddle(to, b);

		if (!V_ProjectToScreen(a, &screen_a[0], &screen_a[1]) || !V_ProjectToScreen(b, &screen_b[0], &screen_b[1]))
		{
			return;
		}

		draw->AddLine(ImVec2(screen_a[0], screen_a[1]), ImVec2(screen_b[0], screen_b[1]), color, 1.5f * scale);
		draw->AddCircleFilled(ImVec2(screen_b[0], screen_b[1]), 4.0f * scale, color);
	}

	bool NearCamera(const MapEntity &ent)
	{
		float middle[3], dist = 0;

		MarkerMiddle(ent, middle);

		for (int n = 0; n < 3; n++)
		{
			dist += (middle[n] - camera_origin[n]) * (middle[n] - camera_origin[n]);
		}

		return dist <= show_distance * show_distance;
	}

	void DrawLinks(void)
	{
		ImDrawList *draw = ImGui::GetBackgroundDrawList();
		std::vector<std::pair<std::string, int>> named; /* targetname, entity */

		for (int i = 0; i < (int)map_entities.size(); i++)
		{
			const char *name = KeyValue(map_entities[i], "targetname");

			if (name && name[0])
			{
				named.emplace_back(name, i);
			}
		}

		for (int i = 0; i < (int)map_entities.size(); i++)
		{
			const MapEntity &ent = map_entities[i];
			const bool picked = IsSelected(i);

			for (const char *key : link_keys)
			{
				const char *value = KeyValue(ent, key);

				if (!value || !value[0])
				{
					continue;
				}

				for (const auto &pair : named)
				{
					if (pair.first != value)
					{
						continue;
					}

					if (picked)
					{
						DrawLink(draw, ent, map_entities[pair.second], IM_COL32(255, 220, 60, 230));
					}
					else if (IsSelected(pair.second))
					{
						DrawLink(draw, ent, map_entities[pair.second], IM_COL32(60, 220, 255, 230));
					}
					else if (show_all_links && show_kind[ent.kind] && NearCamera(ent))
					{
						DrawLink(draw, ent, map_entities[pair.second], IM_COL32(200, 200, 200, 110));
					}
				}
			}
		}
	}

	/* ---- the gizmo: arrows move the picked entity along an axis, the ring
	   turns it (its "angle") ---- */

	float drag_start_mouse[2], drag_start_origin[3], drag_start_angle, drag_start_turn;
	struct DragStart
	{
		int index;
		float origin[3];
		float angle;
	};
	std::vector<DragStart> drag_starts; /* every picked entity where the drag began */
	Snapshot drag_snapshot; /* the document before the drag, for undo */
	bool drag_changed;
	float gizmo_center[2], gizmo_ends[3][2], gizmo_ring; /* on screen, this frame */
	float gizmo_length; /* an arrow's length in world units, this frame */
	bool gizmo_shown;

	/* where the gizmo sits: a point entity's origin, a brush entity's middle */
	void GizmoAnchor(const MapEntity &ent, float *anchor)
	{
		const char *model = KeyValue(ent, "model");

		if (model && model[0] == '*')
		{
			for (int n = 0; n < 3; n++)
			{
				anchor[n] = 0.5f * (ent.mins[n] + ent.maxs[n]);
			}
		}
		else
		{
			ReadVector(ent, "origin", anchor);
		}
	}

	float SegmentDistance(const float *p, const float *a, const float *b)
	{
		const float ab[2] = {b[0] - a[0], b[1] - a[1]};
		float length = ab[0] * ab[0] + ab[1] * ab[1];
		float t = (length > 0) ? ((p[0] - a[0]) * ab[0] + (p[1] - a[1]) * ab[1]) / length : 0;

		t = std::clamp(t, 0.0f, 1.0f);
		return hypotf(p[0] - (a[0] + ab[0] * t), p[1] - (a[1] + ab[1] * t));
	}

	/* projects the gizmo for this frame; false when it can't be drawn */
	bool PlaceGizmo(void)
	{
		gizmo_shown = false;

		if (selected < 0 || selected >= (int)map_entities.size() || map_entities[selected].classname == "worldspawn")
		{
			return false;
		}

		float anchor[3], forward[3], right[3], up[3], depth = 0;

		GizmoAnchor(map_entities[selected], anchor);
		AngleVectorsF(camera_angles, forward, right, up);

		for (int n = 0; n < 3; n++)
		{
			depth += (anchor[n] - camera_origin[n]) * forward[n];
		}

		if (depth < 16.0f || !V_ProjectToScreen(anchor, &gizmo_center[0], &gizmo_center[1]))
		{
			return false;
		}

		gizmo_length = depth * 0.18f; /* about the same size on screen at any distance */

		for (int axis = 0; axis < 3; axis++)
		{
			float end[3] = {anchor[0], anchor[1], anchor[2]};

			end[axis] += gizmo_length;

			if (!V_ProjectToScreen(end, &gizmo_ends[axis][0], &gizmo_ends[axis][1]))
			{
				return false;
			}
		}

		const float scale = (current_scale > 0) ? current_scale : 1.0f;

		gizmo_ring = 40.0f * scale;
		gizmo_shown = true;
		return true;
	}

	/* ---- a box volume's face handles: drag one to move that face ---- */

	bool faces_shown;
	float face_screen[6][2], face_axis_end[6][2]; /* a face's handle, and a point along its axis, on screen */
	float face_length[6]; /* world units from face_screen to face_axis_end */
	float face_start_mins[3], face_start_maxs[3], face_origin[3]; /* the box when the drag began */

	bool ReadBox(const MapEntity &ent, float *mins, float *maxs)
	{
		const char *model = KeyValue(ent, "model");

		return !(model && model[0] == '*') && ReadVector(ent, "mins", mins) && ReadVector(ent, "maxs", maxs);
	}

	/* the handles show when one box volume is picked */
	void PlaceFaceHandles(void)
	{
		float mins[3], maxs[3], origin[3], forward[3], right[3], up[3];

		faces_shown = false;

		if (selection.size() != 1 || selected < 0 || selected >= (int)map_entities.size() ||
			!ReadBox(map_entities[selected], mins, maxs))
		{
			return;
		}

		ReadVector(map_entities[selected], "origin", origin);
		AngleVectorsF(camera_angles, forward, right, up);

		for (int face = 0; face < 6; face++)
		{
			const int axis = face / 2;
			float center[3], ahead[3], depth = 0;

			for (int n = 0; n < 3; n++)
			{
				center[n] = origin[n] + 0.5f * (mins[n] + maxs[n]);
			}

			center[axis] = origin[axis] + ((face & 1) ? maxs[axis] : mins[axis]);

			for (int n = 0; n < 3; n++)
			{
				depth += (center[n] - camera_origin[n]) * forward[n];
			}

			face_length[face] = std::max(depth, 64.0f) * 0.1f;
			VectorCopyF(center, ahead);
			ahead[axis] += face_length[face];

			if (depth < 8.0f || !V_ProjectToScreen(center, &face_screen[face][0], &face_screen[face][1]) ||
				!V_ProjectToScreen(ahead, &face_axis_end[face][0], &face_axis_end[face][1]))
			{
				face_screen[face][0] = face_screen[face][1] = -1.0e6f; /* behind the camera: can't be hit */
			}
		}

		faces_shown = true;
	}

	int FaceHit(float x, float y)
	{
		const float scale = (current_scale > 0) ? current_scale : 1.0f;
		int best = GIZMO_NONE;
		float best_distance = 9.0f * scale;

		if (!faces_shown)
		{
			return GIZMO_NONE;
		}

		for (int face = 0; face < 6; face++)
		{
			float distance = hypotf(x - face_screen[face][0], y - face_screen[face][1]);

			if (distance < best_distance)
			{
				best = GIZMO_FACE + face;
				best_distance = distance;
			}
		}

		return best;
	}

	void StartFaceDrag(int part, float x, float y)
	{
		gizmo_drag = part;
		drag_start_mouse[0] = x;
		drag_start_mouse[1] = y;
		drag_snapshot = {map_entities, selected, selection};
		drag_changed = false;
		drag_starts.clear();
		ReadBox(map_entities[selected], face_start_mins, face_start_maxs);
		ReadVector(map_entities[selected], "origin", face_origin);
	}

	/* the face follows the mouse along its axis, its world position on the
	   grid (Ctrl: whole units); a box never gets thinner than 1 unit */
	void UpdateFaceDrag(float x, float y, bool free_move)
	{
		const int face = gizmo_drag - GIZMO_FACE, axis = face / 2;
		const bool high_side = (face & 1) != 0;
		const float screen_axis[2] = {face_axis_end[face][0] - face_screen[face][0], face_axis_end[face][1] - face_screen[face][1]};
		const float pixels = hypotf(screen_axis[0], screen_axis[1]);

		if (selected < 0 || selected >= (int)map_entities.size() || pixels < 2.0f)
		{
			return; /* gone, or the face looks straight at the camera */
		}

		float along = ((x - drag_start_mouse[0]) * screen_axis[0] + (y - drag_start_mouse[1]) * screen_axis[1]) / pixels;
		float mins[3], maxs[3];

		VectorCopyF(face_start_mins, mins);
		VectorCopyF(face_start_maxs, maxs);

		float world = face_origin[axis] + (high_side ? maxs[axis] : mins[axis]) + along * face_length[face] / pixels;

		world = free_move ? roundf(world) : SnapToGrid(world);

		if (high_side)
		{
			maxs[axis] = std::max(world - face_origin[axis], mins[axis] + 1.0f);
		}
		else
		{
			mins[axis] = std::min(world - face_origin[axis], maxs[axis] - 1.0f);
		}

		MapEntity &ent = map_entities[selected];
		const std::string mins_text = VectorText(mins), maxs_text = VectorText(maxs);

		if (mins_text != KeyValue(ent, "mins") || maxs_text != KeyValue(ent, "maxs"))
		{
			SetKey(ent, "mins", mins_text);
			SetKey(ent, "maxs", maxs_text);
			KeyChanged(ent);
			drag_changed = true;
		}
	}

	void DrawFaceHandles(void)
	{
		static const unsigned int axis_colors[3] = {IM_COL32(240, 60, 60, 255), IM_COL32(60, 220, 60, 255),
			IM_COL32(70, 120, 255, 255)};
		const float scale = (current_scale > 0) ? current_scale : 1.0f;
		ImDrawList *draw = ImGui::GetBackgroundDrawList();
		const int active = (gizmo_drag != GIZMO_NONE) ? gizmo_drag : gizmo_hover;

		if (!faces_shown)
		{
			return;
		}

		for (int face = 0; face < 6; face++)
		{
			const float half = ((active == GIZMO_FACE + face) ? 7.0f : 5.0f) * scale;
			const ImVec2 middle(face_screen[face][0], face_screen[face][1]);
			const unsigned int color = (active == GIZMO_FACE + face) ? IM_COL32(255, 230, 60, 255) : axis_colors[face / 2];

			draw->AddRectFilled(ImVec2(middle.x - half, middle.y - half), ImVec2(middle.x + half, middle.y + half), color);
			draw->AddRect(ImVec2(middle.x - half, middle.y - half), ImVec2(middle.x + half, middle.y + half),
				IM_COL32(0, 0, 0, 200), 0.0f, 0, 1.0f * scale);
		}
	}

	int GizmoHit(float x, float y)
	{
		const int face = FaceHit(x, y);

		if (face != GIZMO_NONE)
		{
			return face; /* the face handles sit over the arrows */
		}

		const float scale = (current_scale > 0) ? current_scale : 1.0f;
		const float mouse[2] = {x, y};
		int best = GIZMO_NONE;
		float best_distance = 8.0f * scale;

		if (!gizmo_shown)
		{
			return GIZMO_NONE;
		}

		for (int axis = 0; axis < 3; axis++)
		{
			float distance = SegmentDistance(mouse, gizmo_center, gizmo_ends[axis]);

			if (distance < best_distance)
			{
				best = axis;
				best_distance = distance;
			}
		}

		float ring_distance = fabsf(hypotf(x - gizmo_center[0], y - gizmo_center[1]) - gizmo_ring);

		if (best == GIZMO_NONE && ring_distance < 6.0f * scale)
		{
			best = GIZMO_TURN;
		}

		return best;
	}

	/* copy: Shift was held, the picked entities are copied and the copies
	   dragged (one undo step for both) */
	void StartDrag(int part, float x, float y, bool copy)
	{
		if (part >= GIZMO_FACE)
		{
			StartFaceDrag(part, x, y);
			return;
		}

		drag_snapshot = {map_entities, selected, selection};
		drag_changed = false;

		if (copy && CopySelection(0.0f, false))
		{
			drag_changed = true; /* the copies are a change even if they don't move */
		}

		const MapEntity &ent = map_entities[selected];
		const char *angle = KeyValue(ent, "angle");

		gizmo_drag = part;
		drag_start_mouse[0] = x;
		drag_start_mouse[1] = y;
		ReadVector(ent, "origin", drag_start_origin);
		drag_start_angle = angle ? (float)atof(angle) : 0.0f;
		drag_start_turn = atan2f(y - gizmo_center[1], x - gizmo_center[0]);
		drag_starts.clear();

		for (int index : MovableSelection())
		{
			const char *its_angle = KeyValue(map_entities[index], "angle");
			DragStart start;

			start.index = index;
			ReadVector(map_entities[index], "origin", start.origin);
			start.angle = its_angle ? (float)atof(its_angle) : 0.0f;
			drag_starts.push_back(start);
		}
	}

	/* one picked entity during a drag: moved by the primary's change */
	void DragOne(const DragStart &start, const float *move, float turn)
	{
		MapEntity &ent = map_entities[start.index];

		if (gizmo_drag == GIZMO_TURN)
		{
			float angle = fmodf(fmodf(start.angle + turn, 360.0f) + 360.0f, 360.0f);
			char text[32];

			snprintf(text, sizeof(text), "%g", roundf(angle * 100.0f) / 100.0f);

			if (!KeyValue(ent, "angle") || strcmp(KeyValue(ent, "angle"), text))
			{
				SetKey(ent, "angle", text);
				KeyChanged(ent);
				drag_changed = true;
			}

			return;
		}

		const float origin[3] = {start.origin[0] + move[0], start.origin[1] + move[1], start.origin[2] + move[2]};
		std::string text = VectorText(origin);

		if (!KeyValue(ent, "origin") || text != KeyValue(ent, "origin"))
		{
			SetKey(ent, "origin", text);
			KeyChanged(ent);
			drag_changed = true;
		}
	}

	/* while the left button is held: the entity follows the mouse. 8 unit
	   and 15 degree steps; Ctrl moves freely */
	/* while the left button is held: the picked entities follow the mouse,
	   on grid steps and 15 degree turns; Ctrl moves freely */
	void UpdateDrag(float x, float y, bool free_move)
	{
		if (gizmo_drag >= GIZMO_FACE)
		{
			UpdateFaceDrag(x, y, free_move);
			return;
		}

		if (selected < 0 || selected >= (int)map_entities.size() || drag_starts.empty())
		{
			gizmo_drag = GIZMO_NONE;
			return;
		}

		float move[3] = {0, 0, 0}, turn = 0;

		if (gizmo_drag == GIZMO_TURN)
		{
			float turned = atan2f(y - gizmo_center[1], x - gizmo_center[0]) - drag_start_turn;
			/* screen y points down: dragging the ring counter-clockwise turns left */
			float angle = drag_start_angle - turned * 180.0f / editor_pi;

			angle = free_move ? roundf(angle) : roundf(angle / 15.0f) * 15.0f;
			turn = angle - drag_start_angle;
		}
		else
		{
			/* how far the mouse went along the arrow, in world units */
			const float screen_axis[2] = {gizmo_ends[gizmo_drag][0] - gizmo_center[0],
				gizmo_ends[gizmo_drag][1] - gizmo_center[1]};
			float pixels = hypotf(screen_axis[0], screen_axis[1]);

			if (pixels < 2.0f)
			{
				return; /* the arrow points at the camera */
			}

			float along = ((x - drag_start_mouse[0]) * screen_axis[0] + (y - drag_start_mouse[1]) * screen_axis[1]) / pixels;
			float target = drag_start_origin[gizmo_drag] + along * gizmo_length / pixels;

			target = free_move ? roundf(target) : SnapToGrid(target);
			move[gizmo_drag] = target - drag_start_origin[gizmo_drag];
		}

		for (const DragStart &start : drag_starts)
		{
			DragOne(start, move, turn);
		}
	}

	void EndDrag(void)
	{
		if (drag_changed)
		{
			undo_stack.push_back(drag_snapshot);
			redo_stack.clear();
			unsaved = true;
		}

		gizmo_drag = GIZMO_NONE;
	}

	void DrawGizmo(void)
	{
		static const unsigned int axis_colors[3] = {IM_COL32(240, 60, 60, 255), IM_COL32(60, 220, 60, 255),
			IM_COL32(70, 120, 255, 255)};
		const unsigned int highlight = IM_COL32(255, 230, 60, 255);
		const float scale = (current_scale > 0) ? current_scale : 1.0f;
		ImDrawList *draw = ImGui::GetBackgroundDrawList();

		if (!gizmo_shown)
		{
			return;
		}

		const int active = (gizmo_drag != GIZMO_NONE) ? gizmo_drag : gizmo_hover;
		ImVec2 center(gizmo_center[0], gizmo_center[1]);

		draw->AddCircle(center, gizmo_ring, (active == GIZMO_TURN) ? highlight : IM_COL32(230, 230, 230, 200), 48,
			((active == GIZMO_TURN) ? 3.0f : 1.5f) * scale);

		for (int axis = 0; axis < 3; axis++)
		{
			ImVec2 end(gizmo_ends[axis][0], gizmo_ends[axis][1]);
			unsigned int color = (active == axis) ? highlight : axis_colors[axis];
			float dx = end.x - center.x, dy = end.y - center.y, length = hypotf(dx, dy);

			draw->AddLine(center, end, color, 3.0f * scale);

			if (length > 1.0f)
			{
				/* the arrow head */
				float ux = dx / length, uy = dy / length, head = 12.0f * scale;
				ImVec2 tip(end.x + ux * head, end.y + uy * head);
				ImVec2 left(end.x - uy * head * 0.5f, end.y + ux * head * 0.5f);
				ImVec2 right_side(end.x + uy * head * 0.5f, end.y - ux * head * 0.5f);

				draw->AddTriangleFilled(tip, left, right_side, color);
			}
		}

		draw->AddCircleFilled(center, 4.0f * scale, IM_COL32(255, 255, 255, 255));
	}

	/* what a left click in the view does */
	enum { CLICK_PICK, CLICK_PLACE, CLICK_LINK };
	int click_mode = CLICK_PICK;

	/* F: the camera flies back to look at the picked ones from where it looks now */
	void FocusSelection(void)
	{
		float mins[3] = {1e9f, 1e9f, 1e9f}, maxs[3] = {-1e9f, -1e9f, -1e9f};
		float forward[3], right[3], up[3], size = 0;

		if (selection.empty())
		{
			return;
		}

		for (int index : selection)
		{
			if (index < 0 || index >= (int)map_entities.size() || map_entities[index].classname == "worldspawn")
			{
				continue;
			}

			for (int n = 0; n < 3; n++)
			{
				mins[n] = std::min(mins[n], map_entities[index].mins[n]);
				maxs[n] = std::max(maxs[n], map_entities[index].maxs[n]);
			}
		}

		if (mins[0] > maxs[0])
		{
			return; /* only the world was picked */
		}

		for (int n = 0; n < 3; n++)
		{
			size = std::max(size, maxs[n] - mins[n]);
		}

		AngleVectorsF(camera_angles, forward, right, up);
		const float distance = std::max(96.0f, size * 1.5f + 64.0f);

		for (int n = 0; n < 3; n++)
		{
			camera_origin[n] = 0.5f * (mins[n] + maxs[n]) - forward[n] * distance;
		}
	}

	/* arrow keys: along the world axis closest to where the camera looks
	   (up/down) or to its right (left/right); Page Up/Down: up and down */
	void NudgeKeys(void)
	{
		float forward[3], right[3], up[3];
		float delta[3] = {0, 0, 0};
		const float step = (float)grid_size;

		AngleVectorsF(camera_angles, forward, right, up);

		const int ahead_axis = (fabsf(forward[0]) >= fabsf(forward[1])) ? 0 : 1;
		const float ahead_sign = (forward[ahead_axis] >= 0) ? 1.0f : -1.0f;
		const int side_axis = 1 - ahead_axis;
		const float side_sign = (right[side_axis] >= 0) ? 1.0f : -1.0f;

		if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
		{
			delta[ahead_axis] = step * ahead_sign;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
		{
			delta[ahead_axis] = -step * ahead_sign;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
		{
			delta[side_axis] = step * side_sign;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
		{
			delta[side_axis] = -step * side_sign;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_PageUp))
		{
			delta[2] = step;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_PageDown))
		{
			delta[2] = -step;
		}
		else
		{
			return;
		}

		MoveSelection(delta);
	}

	/* the Entities list's find: words in the box must all match the class or
	   any key's value; "key=text" matches that key only */
	bool MatchesFind(const MapEntity &ent, const char *find)
	{
		std::string words = find;
		size_t at = 0;

		while (at < words.size())
		{
			size_t space = words.find(' ', at);
			std::string word = words.substr(at, (space == std::string::npos) ? std::string::npos : space - at);

			at = (space == std::string::npos) ? words.size() : space + 1;

			if (word.empty())
			{
				continue;
			}

			size_t equals = word.find('=');
			bool matched = false;

			for (const auto &pair : ent.keys)
			{
				if (equals != std::string::npos)
				{
					matched = matched || (pair.first == word.substr(0, equals) &&
						pair.second.find(word.substr(equals + 1)) != std::string::npos);
				}
				else
				{
					matched = matched || pair.second.find(word) != std::string::npos;
				}
			}

			if (!matched)
			{
				return false;
			}
		}

		return true;
	}

	/* ---- windows ---- */

	void EntityListWindow(void)
	{
		const float scale = (current_scale > 0) ? current_scale : 1.0f;

		ImGui::SetNextWindowPos(ImVec2(20 * scale, 370 * scale), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(300 * scale, 420 * scale), ImGuiCond_FirstUseEver);

		if (ImGui::Begin("Entities"))
		{
			ImGui::Text("%d in the map, %d picked", (int)map_entities.size(), (int)selection.size());
			ImGui::SetNextItemWidth(-1);
			ImGui::InputTextWithHint("##filter", "find: class, any value, or key=value", filter, sizeof(filter));
			ImGui::SetItemTooltip("Words must all match. \"target=t1\" finds what triggers t1,\n"
				"\"monster spawnflags=2\" monsters with that flag.");

			if (ImGui::Button("Pick all found"))
			{
				SelectOnly(-1);

				for (int i = 0; i < (int)map_entities.size(); i++)
				{
					if (MatchesFind(map_entities[i], filter) && map_entities[i].classname != "worldspawn")
					{
						AddToSelection(i);
					}
				}
			}

			ImGui::SetItemTooltip("Click picks one, Ctrl+click adds or takes out, Shift+click picks a run.\n"
				"Double-click flies the camera to it.");

			if (ImGui::BeginChild("list"))
			{
				for (int i = 0; i < (int)map_entities.size(); i++)
				{
					const MapEntity &ent = map_entities[i];

					if (filter[0] && !MatchesFind(ent, filter))
					{
						continue;
					}

					const char *name = KeyValue(ent, "targetname");
					char label[160];

					if (name && name[0])
					{
						snprintf(label, sizeof(label), "%4d  %s  (%s)", i, ent.classname.c_str(), name);
					}
					else
					{
						snprintf(label, sizeof(label), "%4d  %s", i, ent.classname.c_str());
					}

					if (ImGui::Selectable(label, IsSelected(i), ImGuiSelectableFlags_AllowDoubleClick))
					{
						const ImGuiIO &io = ImGui::GetIO();

						if (io.KeyCtrl)
						{
							ToggleSelected(i);
						}
						else if (io.KeyShift && selected >= 0)
						{
							const int from = std::min(selected, i), to = std::max(selected, i);

							for (int run = from; run <= to; run++)
							{
								if (!filter[0] || MatchesFind(map_entities[run], filter))
								{
									AddToSelection(run);
								}
							}

							selected = i;
						}
						else
						{
							SelectOnly(i);
						}

						if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
						{
							FocusSelection();
						}
					}
				}
			}

			ImGui::EndChild();
		}

		ImGui::End();
	}

	char new_key[64], new_value[256], new_class[64] = "monster_soldier";
	Snapshot text_edit_snapshot; /* the document when a value field was clicked into */

	/* ---- typed key editing (entity_defs: the FGD's key types) ---- */

	/* the undo step for a widget that changes the value while it's held
	   (text, colour drags): taken when it's clicked into, kept when let go */
	void ContinuousUndo(void)
	{
		if (ImGui::IsItemActivated())
		{
			text_edit_snapshot = {map_entities, selected, selection};
		}

		if (ImGui::IsItemDeactivatedAfterEdit())
		{
			undo_stack.push_back(text_edit_snapshot);
			redo_stack.clear();
			unsaved = true;
		}
	}

	/* every targetname in the document, sorted, once each */
	std::vector<std::string> TargetNames(void)
	{
		std::vector<std::string> names;

		for (const MapEntity &ent : map_entities)
		{
			const char *name = KeyValue(ent, "targetname");

			if (name && name[0])
			{
				names.emplace_back(name);
			}
		}

		std::sort(names.begin(), names.end());
		names.erase(std::unique(names.begin(), names.end()), names.end());
		return names;
	}

	/* hover help for a key: its label, help text, type and default */
	void KeyTooltip(const std::string &name, const entity_defs::Key *def)
	{
		if (!ImGui::BeginItemTooltip())
		{
			return;
		}

		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0f);
		ImGui::TextUnformatted(name.c_str());

		if (def)
		{
			if (!def->label.empty())
			{
				ImGui::TextUnformatted(def->label.c_str());
			}

			if (!def->description.empty())
			{
				ImGui::TextDisabled("%s", def->description.c_str());
			}

			ImGui::TextDisabled("type: %s%s%s", def->type_name.c_str(), def->default_value.empty() ? "" : ", default: ",
				def->default_value.c_str());
		}
		else
		{
			ImGui::TextDisabled("not in the entity definitions (plain text)");
		}

		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}

	void SetValue(MapEntity &ent, std::string &value, const std::string &changed_value, bool undo_step)
	{
		if (value == changed_value)
		{
			return;
		}

		if (undo_step)
		{
			PushUndo();
		}

		value = changed_value;
		KeyChanged(ent);
	}

	/* the classname: a searchable list of the defined classes */
	void ClassWidget(MapEntity &ent, std::string &value)
	{
		static char search[64];
		const bool brush = KeyValue(ent, "model") && KeyValue(ent, "model")[0] == '*';

		ImGui::SetNextItemWidth(-1);

		if (!ImGui::BeginCombo("##class", value.c_str(), ImGuiComboFlags_HeightLarge))
		{
			return;
		}

		if (ImGui::IsWindowAppearing())
		{
			search[0] = '\0';
			ImGui::SetKeyboardFocusHere();
		}

		ImGui::SetNextItemWidth(-1);
		ImGui::InputTextWithHint("##search", "search", search, sizeof(search));

		for (const entity_defs::Class *entity_class : entity_defs::Classes())
		{
			/* brush entities change to brush classes, point to point */
			if ((entity_class->kind == entity_defs::Class::SOLID) != brush)
			{
				continue;
			}

			if (search[0] && entity_class->name.find(search) == std::string::npos &&
				entity_class->description.find(search) == std::string::npos)
			{
				continue;
			}

			if (ImGui::Selectable(entity_class->name.c_str(), entity_class->name == value))
			{
				SetValue(ent, value, entity_class->name, true);
			}

			if (!entity_class->description.empty())
			{
				ImGui::SetItemTooltip("%s", entity_class->description.c_str());
			}
		}

		ImGui::EndCombo();
	}

	/* a choice as shown: its label, with the value in front when they differ
	   ("5  Mythic"; "Pistol" once, not "Pistol  Pistol"); an empty value shows
	   just the label */
	std::string ChoiceText(const entity_defs::Choice &choice)
	{
		if (choice.label.empty() || choice.label == choice.value)
		{
			return choice.value.empty() ? "(empty)" : choice.value;
		}

		return choice.value.empty() ? choice.label : choice.value + "  " + choice.label;
	}

	void ChoicesWidget(MapEntity &ent, std::string &value, const entity_defs::Key &def)
	{
		std::string preview = value;

		for (const entity_defs::Choice &choice : def.choices)
		{
			if (choice.value == value)
			{
				preview = ChoiceText(choice);
			}
		}

		ImGui::SetNextItemWidth(-1);

		if (ImGui::BeginCombo("##choices", preview.c_str()))
		{
			for (const entity_defs::Choice &choice : def.choices)
			{
				std::string label = ChoiceText(choice);

				if (ImGui::Selectable(label.c_str(), choice.value == value))
				{
					SetValue(ent, value, choice.value, true);
				}
			}

			ImGui::EndCombo();
		}
	}

	/* spawnflags: the number, and a named checkbox per bit */
	void FlagsWidget(MapEntity &ent, std::string &value, const entity_defs::Key &def)
	{
		long bits = strtol(value.c_str(), nullptr, 10);
		char text[32];

		snprintf(text, sizeof(text), "%s", value.c_str());
		ImGui::SetNextItemWidth(-1);

		if (ImGui::InputText("##bits", text, sizeof(text), ImGuiInputTextFlags_CharsDecimal))
		{
			value = text;
			KeyChanged(ent);
		}

		ContinuousUndo();

		for (const entity_defs::Flag &flag : def.flags)
		{
			bool on = (bits & flag.bit) != 0;
			char label[160];

			snprintf(label, sizeof(label), "%s##%d", flag.label.c_str(), flag.bit);

			if (ImGui::Checkbox(label, &on))
			{
				long changed = on ? (bits | flag.bit) : (bits & ~(long)flag.bit);

				SetValue(ent, value, std::to_string(changed), true);
			}

			ImGui::SetItemTooltip("%d%s%s", flag.bit, flag.description.empty() ? "" : ": ", flag.description.c_str());
		}
	}

	void ColorWidget(MapEntity &ent, std::string &value, bool is_255)
	{
		float color[3] = {1, 1, 1};
		float extra = 0;
		const int count = sscanf(value.c_str(), "%f %f %f %f", &color[0], &color[1], &color[2], &extra);
		const float scale = is_255 ? 255.0f : 1.0f;

		std::transform(std::begin(color), std::end(color), std::begin(color),
			[scale](float channel) { return channel / scale; });

		ImGui::SetNextItemWidth(-1);

		if (ImGui::ColorEdit3("##color", color, ImGuiColorEditFlags_Float))
		{
			char text[96];

			if (count == 4)
			{
				/* light colours may carry a fourth number (brightness): kept */
				snprintf(text, sizeof(text), "%g %g %g %g", color[0] * scale, color[1] * scale, color[2] * scale, extra);
			}
			else
			{
				snprintf(text, sizeof(text), "%g %g %g", color[0] * scale, color[1] * scale, color[2] * scale);
			}

			value = text;
			KeyChanged(ent);
		}

		ContinuousUndo();
	}

	/* target, killtarget, ...: type a name, or pick one the map has */
	void TargetWidget(MapEntity &ent, std::string &value)
	{
		char text[256];
		const float button = ImGui::GetFrameHeight();

		snprintf(text, sizeof(text), "%s", value.c_str());
		ImGui::SetNextItemWidth(-button - ImGui::GetStyle().ItemInnerSpacing.x);

		if (ImGui::InputText("##target", text, sizeof(text)))
		{
			value = text;
			KeyChanged(ent);
		}

		ContinuousUndo();
		ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);

		if (ImGui::BeginCombo("##names", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft))
		{
			for (const std::string &name : TargetNames())
			{
				if (ImGui::Selectable(name.c_str(), name == value))
				{
					SetValue(ent, value, name, true);
				}
			}

			ImGui::EndCombo();
		}
	}

	/* the value cell of one key, by the key's type */
	void ValueWidget(MapEntity &ent, const std::string &key, std::string &value, const entity_defs::Class *entity_class)
	{
		const entity_defs::Key *def = entity_defs::FindKey(entity_class, key);

		if (key == "classname" && !entity_defs::Classes().empty())
		{
			ClassWidget(ent, value);
			return;
		}

		if (def && def->type == entity_defs::KEY_CHOICES && !def->choices.empty())
		{
			ChoicesWidget(ent, value, *def);
			return;
		}

		if (def && def->type == entity_defs::KEY_FLAGS)
		{
			FlagsWidget(ent, value, *def);
			return;
		}

		if (def && (def->type == entity_defs::KEY_COLOR || def->type == entity_defs::KEY_COLOR255))
		{
			ColorWidget(ent, value, def->type == entity_defs::KEY_COLOR255);
			return;
		}

		if ((def && def->type == entity_defs::KEY_TARGET) || key == "target" || key == "killtarget" ||
			key == "pathtarget" || key == "combattarget")
		{
			TargetWidget(ent, value);
			return;
		}

		char text[512];
		ImGuiInputTextFlags flags = 0;

		if (def && def->type == entity_defs::KEY_INTEGER)
		{
			flags = ImGuiInputTextFlags_CharsDecimal;
		}
		else if (def && def->type == entity_defs::KEY_FLOAT)
		{
			flags = ImGuiInputTextFlags_CharsScientific;
		}

		snprintf(text, sizeof(text), "%s", value.c_str());
		ImGui::SetNextItemWidth(-1);

		/* typing changes it live; one undo step per field visit */
		if (ImGui::InputText("##value", text, sizeof(text), flags))
		{
			value = text;
			KeyChanged(ent);
		}

		ContinuousUndo();
	}

	/* the class's keys the entity doesn't have yet, to add with a click */
	void AddKeyFromDefs(const entity_defs::Class *entity_class)
	{
		if (!entity_class || selected < 0)
		{
			return;
		}

		ImGui::SetNextItemWidth(-1);

		if (!ImGui::BeginCombo("##defkeys", "Add a key this class has...", ImGuiComboFlags_HeightLarge))
		{
			return;
		}

		for (const entity_defs::Key &key : entity_class->keys)
		{
			if (key.name == "classname" || KeyValue(map_entities[selected], key.name.c_str()))
			{
				continue;
			}

			std::string label = key.name + (key.label.empty() ? "" : "  (" + key.label + ")");

			if (ImGui::Selectable(label.c_str()))
			{
				std::string value = key.default_value;

				if (value.empty())
				{
					value = (key.type == entity_defs::KEY_INTEGER || key.type == entity_defs::KEY_FLOAT ||
								key.type == entity_defs::KEY_FLAGS) ? "0" :
						(key.type == entity_defs::KEY_COLOR) ? "1 1 1" :
						(key.type == entity_defs::KEY_COLOR255) ? "255 255 255" :
						(!key.choices.empty()) ? key.choices[0].value : "";
				}

				PushUndo();
				SetKey(map_entities[selected], key.name, value);
				KeyChanged(map_entities[selected]);
			}

			if (!key.description.empty())
			{
				ImGui::SetItemTooltip("%s", key.description.c_str());
			}
		}

		ImGui::EndCombo();
	}

	void InspectorWindow(void)
	{
		const float scale = (current_scale > 0) ? current_scale : 1.0f;
		int width, height;
		float seconds;

		Editor_ScreenInfo(&width, &height, &seconds);
		ImGui::SetNextWindowPos(ImVec2(width - 380 * scale, 20 * scale), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(360 * scale, 420 * scale), ImGuiCond_FirstUseEver);

		if (ImGui::Begin("Entity"))
		{
			if (selected < 0 || selected >= (int)map_entities.size())
			{
				ImGui::TextUnformatted("Click a box in the view, or one in the list.");
			}
			else
			{
				MapEntity &ent = map_entities[selected];
				int remove_key = -1;

				if (ent.original >= 0)
				{
					ImGui::Text("#%d  %s  (map #%d)", selected, ent.classname.c_str(), ent.original);
				}
				else
				{
					ImGui::Text("#%d  %s  (added)", selected, ent.classname.c_str());
				}

				if (selection.size() > 1)
				{
					ImGui::Text("+%d more picked", (int)selection.size() - 1);
					ImGui::SetItemTooltip("Delete, Copy, Drop and moves act on every picked one.");
				}

				ImGui::BeginDisabled(ent.classname == "worldspawn");

				if (ImGui::Button("Delete"))
				{
					DeleteSelected();
					ImGui::EndDisabled();
					ImGui::End();
					return;
				}

				ImGui::EndDisabled();

				ImGui::SameLine();

				if (ImGui::Button("Copy"))
				{
					DuplicateSelected();
					ImGui::End();
					return;
				}

				ImGui::SameLine();

				if (ImGui::Button("Drop"))
				{
					DropSelected();
				}

				ImGui::SetItemTooltip("Drops the picked ones to the floor (End).");
				ImGui::SameLine();

				if (ImGui::Button("Focus"))
				{
					FocusSelection();
				}

				ImGui::SetItemTooltip("Flies the camera to the picked ones (F).");
				ImGui::SameLine();

				if (ImGui::Button((click_mode == CLICK_LINK) ? "Linking..." : "Link"))
				{
					click_mode = (click_mode == CLICK_LINK) ? CLICK_PICK : CLICK_LINK;
				}

				ImGui::SetItemTooltip("Then click the entity the picked ones should trigger (L):\n"
					"their target becomes its targetname (made up if it has none).");

				ImGui::Separator();

				if (ImGui::BeginTable("keys", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV))
				{
					ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthStretch, 0.35f);
					ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 0.65f);
					ImGui::TableSetupColumn("x", ImGuiTableColumnFlags_WidthFixed);

					const entity_defs::Class *entity_class = entity_defs::Find(ent.classname);

					for (int k = 0; k < (int)ent.keys.size(); k++)
					{
						auto &pair = ent.keys[k];
						const entity_defs::Key *def = entity_defs::FindKey(entity_class, pair.first);

						ImGui::PushID(k);
						ImGui::TableNextRow();
						ImGui::TableSetColumnIndex(0);
						ImGui::AlignTextToFramePadding();

						ImGui::TextUnformatted(pair.first.c_str());

						KeyTooltip(pair.first, def);
						ImGui::TableSetColumnIndex(1);
						ValueWidget(ent, pair.first, pair.second, entity_class);

						/* the widget may have changed the class: the rest of the
						   keys this frame go by the old definitions, fine */
						ImGui::TableSetColumnIndex(2);

						if (pair.first != "classname" && ImGui::SmallButton("x"))
						{
							remove_key = k;
						}

						ImGui::PopID();
					}

					ImGui::EndTable();
				}

				AddKeyFromDefs(entity_defs::Find(map_entities[selected].classname));

				if (remove_key >= 0)
				{
					PushUndo();
					map_entities[selected].keys.erase(map_entities[selected].keys.begin() + remove_key);
					KeyChanged(map_entities[selected]);
				}

				ImGui::SeparatorText("Add a key");
				ImGui::SetNextItemWidth(110 * scale);
				ImGui::InputTextWithHint("##newkey", "key", new_key, sizeof(new_key));
				ImGui::SameLine();
				ImGui::SetNextItemWidth(150 * scale);
				ImGui::InputTextWithHint("##newvalue", "value", new_value, sizeof(new_value));
				ImGui::SameLine();

				if (ImGui::Button("Add") && new_key[0])
				{
					PushUndo();
					SetKey(map_entities[selected], new_key, new_value);
					KeyChanged(map_entities[selected]);
					new_key[0] = new_value[0] = '\0';
				}
			}

			ImGui::SeparatorText("New entity");
			ImGui::SetNextItemWidth(200 * scale);
			ImGui::InputTextWithHint("##newclass", "classname", new_class, sizeof(new_class));
			ImGui::SameLine();

			if (ImGui::Button("Place ahead"))
			{
				AddEntity(new_class);
			}

			ImGui::SameLine();

			if (ImGui::Button((click_mode == CLICK_PLACE) ? "Click in the view..." : "Click to place"))
			{
				click_mode = (click_mode == CLICK_PLACE) ? CLICK_PICK : CLICK_PLACE;
			}

			ImGui::SetItemTooltip("Then click where it goes (P): it lands on the floor there.\n"
				"Hold Shift while clicking to place more; Esc stops.");
		}

		ImGui::End();
	}

	/* console: editor_select <number>, picks a map entity by its number */
	void SelectCommand(void)
	{
		if (Cmd_Argc() < 2)
		{
			Com_Printf("editor_select <entity number or classname>\n");
			return;
		}

		LoadMapEntities();
		const char *wanted = Cmd_Argv(1);

		/* a number, or the first entity of a class */
		if (wanted[0] >= '0' && wanted[0] <= '9')
		{
			int number = atoi(wanted);
			SelectOnly((number >= 0 && number < (int)map_entities.size()) ? number : -1);
			return;
		}

		SelectOnly(-1);

		for (int i = 0; i < (int)map_entities.size() && selected < 0; i++)
		{
			if (map_entities[i].classname == wanted)
			{
				SelectOnly(i);
			}
		}

		if (selected < 0)
		{
			Com_Printf("editor_select: no %s in the map\n", wanted);
		}
	}

	/* ---- baking and exporting ---- */

	/* the map file changed: the level loads again, and the server and
	   renderer read the file again instead of reusing the copy they hold */
	void ReloadFresh(void)
	{
		std::string flush = Cvar_VariableString("flushmap");

		Cbuf_AddText(("set flushmap 1\nmap " + MapName() + "\nset flushmap \"" + flush + "\"\n").c_str());
		map_loaded = false;
	}

	/* editor_bake: saves, writes the edits into the user's copy of the map
	   (common/edits.c), and loads it */
	void BakeCommand(void)
	{
		LoadMapEntities();

		if (!SaveEdits())
		{
			return;
		}

		int loaded_size = 0;
		const char *loaded = CM_EntityString(&loaded_size); /* as the level loaded them, .ent overrides included */

		if (Edits_Bake(MapName().c_str(), loaded, loaded_size))
		{
			snprintf(status_text, sizeof(status_text), "Baked into maps/%s.bsp in the game folder.", MapName().c_str());
			ReloadFresh();
		}
	}

	/* a .map source file's entities: their keys, and the rest (brushes,
	   patches) as text */
	struct SourceEntity
	{
		MapEntity keys;
		std::string brushes;
	};

	std::vector<SourceEntity> ParseMapSource(const std::string &text)
	{
		std::vector<SourceEntity> list;
		size_t at = 0;

		while (at < text.size())
		{
			/* comments */
			if (text.compare(at, 2, "//") == 0)
			{
				at = text.find('\n', at);
				at = (at == std::string::npos) ? text.size() : at;
				continue;
			}

			if (text[at] != '{')
			{
				at++;
				continue;
			}

			SourceEntity ent;
			int depth = 1;
			size_t brush_start = 0;

			at++;

			while (at < text.size() && depth > 0)
			{
				char c = text[at];

				if (depth == 1 && c == '"')
				{
					size_t key_end = text.find('"', at + 1);
					size_t value_start = (key_end == std::string::npos) ? key_end : text.find('"', key_end + 1);
					size_t value_end = (value_start == std::string::npos) ? value_start : text.find('"', value_start + 1);

					if (value_end == std::string::npos)
					{
						at = text.size();
						break;
					}

					ent.keys.keys.emplace_back(text.substr(at + 1, key_end - at - 1),
						text.substr(value_start + 1, value_end - value_start - 1));
					at = value_end + 1;
					continue;
				}

				if (c == '"' && depth > 1)
				{
					/* a quoted string in a brush (texture names in some formats) */
					size_t close = text.find('"', at + 1);

					at = (close == std::string::npos) ? text.size() : close + 1;
					continue;
				}

				if (c == '{')
				{
					if (depth == 1)
					{
						brush_start = at;
					}

					depth++;
				}
				else if (c == '}')
				{
					depth--;

					if (depth == 1)
					{
						ent.brushes += text.substr(brush_start, at + 1 - brush_start) + "\n";
					}
				}

				at++;
			}

			const char *classname = KeyValue(ent.keys, "classname");
			ent.keys.classname = classname ? classname : "";
			list.push_back(ent);
		}

		return list;
	}

	bool WriteText(const std::string &path, const std::string &text)
	{
		FS_CreatePath(path.c_str());
		FILE *file = fopen(path.c_str(), "wb");

		if (!file)
		{
			return false;
		}

		bool ok = fwrite(text.data(), 1, text.size(), file) == text.size();
		fclose(file);
		return ok;
	}

	/* editor_export: the document as an entity file, maps/<map>.ent (the
	   engine loads it in place of the map's entities, like a bake);
	   editor_export <source.map>: the changes merged into the map's source,
	   written next to it as <name>_edited.map. A compiled entity is found in
	   the source by its class and place in order (compilers keep the order;
	   func_group and the like are left out), checked by origin */
	void ExportCommand(void)
	{
		LoadMapEntities();

		if (MapName().empty())
		{
			Com_Printf("editor_export: no map loaded\n");
			return;
		}

		if (Cmd_Argc() < 2)
		{
			std::string text, path = std::string(FS_Gamedir()) + "/maps/" + MapName() + ".ent";

			for (const MapEntity &ent : map_entities)
			{
				text += "{\n";

				for (const auto &pair : ent.keys)
				{
					AppendPair(text, pair.first, pair.second);
				}

				text += "}\n";
			}

			if (WriteText(path, text))
			{
				/* the engine loads maps/<map>.ent in place of the map's own
				   entities: the edits are in it now, and would apply twice */
				std::string edits = EditsPath();

				remove((edits + ".baked").c_str());
				rename(edits.c_str(), (edits + ".baked").c_str());
				snprintf(status_text, sizeof(status_text), "Exported %d entities to %s", (int)map_entities.size(),
					path.c_str());
				Com_Printf("%s (loaded in place of the map's entities; the edits file is now .edits.baked)\n",
					status_text);
				ReloadFresh();
			}
			else
			{
				Com_Printf("editor_export: can't write %s\n", path.c_str());
			}

			return;
		}

		std::string source_path = Cmd_Argv(1);
		FILE *file = fopen(source_path.c_str(), "rb");

		if (!file)
		{
			Com_Printf("editor_export: can't read %s\n", source_path.c_str());
			return;
		}

		std::string source_text;
		char chunk[65536];
		size_t got;

		while ((got = fread(chunk, 1, sizeof(chunk), file)) > 0)
		{
			source_text.append(chunk, got);
		}

		fclose(file);

		std::vector<SourceEntity> source = ParseMapSource(source_text);
		std::vector<int> source_of(original_entities.size(), -1);
		std::vector<bool> taken(source.size(), false);
		int unmatched = 0;

		/* the compiled entities, matched to the source in order by class */
		for (size_t i = 0; i < original_entities.size(); i++)
		{
			const MapEntity &compiled = original_entities[i];
			const char *origin = KeyValue(compiled, "origin");
			int found = -1;

			for (size_t s = 0; s < source.size() && found < 0; s++)
			{
				if (!taken[s] && source[s].keys.classname == compiled.classname &&
					(!origin || SamePlace(KeyValue(source[s].keys, "origin"), origin)))
				{
					found = (int)s;
				}
			}

			if (found >= 0)
			{
				taken[found] = true;
				source_of[i] = found;
			}
		}

		/* the document's keys onto the matched source entities */
		std::vector<bool> keep(source.size(), true);
		std::vector<int> document_of(original_entities.size(), -1);

		for (size_t d = 0; d < map_entities.size(); d++)
		{
			if (map_entities[d].original >= 0)
			{
				document_of[map_entities[d].original] = (int)d;
			}
		}

		for (size_t i = 0; i < original_entities.size(); i++)
		{
			if (source_of[i] < 0)
			{
				/* only a problem when it was changed */
				if (document_of[i] < 0 || map_entities[document_of[i]].keys != original_entities[i].keys)
				{
					unmatched++;
				}

				continue;
			}

			SourceEntity &target = source[source_of[i]];

			if (document_of[i] < 0)
			{
				keep[source_of[i]] = false;
				continue;
			}

			/* only what changed from the compiled map goes in: the source keeps
			   its own keys otherwise (compiler keys, a brush entity's brushes
			   instead of its "*n" model) */
			const MapEntity &was = original_entities[i];
			const MapEntity &now = map_entities[document_of[i]];

			for (const auto &pair : now.keys)
			{
				const char *old_value = KeyValue(was, pair.first.c_str());

				if ((!old_value || pair.second != old_value) && pair.first != "model")
				{
					SetKey(target.keys, pair.first, pair.second);
				}
			}

			for (const auto &pair : was.keys)
			{
				if (!KeyValue(now, pair.first.c_str()) && pair.first != "model")
				{
					RemoveKey(target.keys, pair.first);
				}
			}
		}

		std::string out = "// " + source_path + " with the OpenTech2 editor's changes to maps/" + MapName() + ".bsp\n";

		for (size_t s = 0; s < source.size(); s++)
		{
			if (!keep[s])
			{
				continue;
			}

			out += "{\n";

			for (const auto &pair : source[s].keys.keys)
			{
				AppendPair(out, pair.first, pair.second);
			}

			out += source[s].brushes + "}\n";
		}

		for (const MapEntity &ent : map_entities)
		{
			if (ent.original < 0)
			{
				out += "{\n";

				for (const auto &pair : ent.keys)
				{
					AppendPair(out, pair.first, pair.second);
				}

				out += "}\n";
			}
		}

		std::string out_path = source_path;
		size_t dot = out_path.rfind('.');

		out_path = ((dot == std::string::npos) ? out_path : out_path.substr(0, dot)) + "_edited.map";

		if (!WriteText(out_path, out))
		{
			Com_Printf("editor_export: can't write %s\n", out_path.c_str());
			return;
		}

		snprintf(status_text, sizeof(status_text), "Exported to %s", out_path.c_str());
		Com_Printf("%s\n", status_text);

		if (unmatched)
		{
			Com_Printf("%d changed entities weren't found in the source; their changes aren't in it.\n", unmatched);
		}
	}

	/* console, for scripts and tests: editor_set <key> <value> on the picked
	   entity ("" removes the key), editor_delete, editor_undo, editor_redo,
	   editor_save, editor_reload */
	void SetCommand(void)
	{
		LoadMapEntities();

		if (Cmd_Argc() < 3 || selected < 0 || selected >= (int)map_entities.size())
		{
			Com_Printf("editor_set <key> <value>, on the entity editor_select picked\n");
			return;
		}

		PushUndo();

		if (Cmd_Argv(2)[0])
		{
			SetKey(map_entities[selected], Cmd_Argv(1), Cmd_Argv(2));
		}
		else
		{
			RemoveKey(map_entities[selected], Cmd_Argv(1));
		}

		KeyChanged(map_entities[selected]);

		SyncLive();
	}

	/* editor_add <classname> [x y z]: a new entity there (else ahead of the
	   camera), picked */
	void AddCommand(void)
	{
		LoadMapEntities();

		if (Cmd_Argc() < 2)
		{
			Com_Printf("editor_add <classname> [x y z]\n");
			return;
		}

		AddEntity(Cmd_Argv(1));

		if (Cmd_Argc() >= 5)
		{
			const float origin[3] = {(float)atof(Cmd_Argv(2)), (float)atof(Cmd_Argv(3)), (float)atof(Cmd_Argv(4))};

			SetKey(map_entities[selected], "origin", VectorText(origin));
			KeyChanged(map_entities[selected]);
		}

		SyncLive();
	}

	/* editor_select_add <number or classname>: picks more (every one of a class) */
	void SelectAddCommand(void)
	{
		if (Cmd_Argc() < 2)
		{
			Com_Printf("editor_select_add <entity number or classname>\n");
			return;
		}

		LoadMapEntities();
		const char *wanted = Cmd_Argv(1);

		if (wanted[0] >= '0' && wanted[0] <= '9')
		{
			int number = atoi(wanted);

			if (number >= 0 && number < (int)map_entities.size())
			{
				AddToSelection(number);
			}

			return;
		}

		for (int i = 0; i < (int)map_entities.size(); i++)
		{
			if (map_entities[i].classname == wanted)
			{
				AddToSelection(i);
			}
		}
	}

	/* editor_nudge <x> <y> <z>: moves every picked entity */
	void NudgeCommand(void)
	{
		if (Cmd_Argc() < 4)
		{
			Com_Printf("editor_nudge <x> <y> <z>, moves the picked entities\n");
			return;
		}

		LoadMapEntities();
		const float delta[3] = {(float)atof(Cmd_Argv(1)), (float)atof(Cmd_Argv(2)), (float)atof(Cmd_Argv(3))};

		MoveSelection(delta);
		SyncLive();
	}

	/* editor_link <number>: the picked entities trigger that one */
	void LinkCommand(void)
	{
		if (Cmd_Argc() < 2)
		{
			Com_Printf("editor_link <entity number>, the picked entities target it\n");
			return;
		}

		LoadMapEntities();
		LinkSelectionTo(atoi(Cmd_Argv(1)));
		SyncLive();
	}

	/* editor_grid [size]: shows or sets the grid */
	void GridCommand(void)
	{
		if (Cmd_Argc() >= 2)
		{
			grid_size = std::clamp(atoi(Cmd_Argv(1)), 1, 256);
		}

		Com_Printf("editor grid: %d units\n", grid_size);
	}

	/* editor_picked: prints the picked entities (tests, scripts) */
	void PickedCommand(void)
	{
		LoadMapEntities();

		for (int index : selection)
		{
			if (index >= 0 && index < (int)map_entities.size())
			{
				const char *origin = KeyValue(map_entities[index], "origin");
				const char *target = KeyValue(map_entities[index], "target");
				const char *name = KeyValue(map_entities[index], "targetname");

				Com_Printf("EDITOR-PICKED %d %s origin=\"%s\" target=\"%s\" targetname=\"%s\"\n", index,
					map_entities[index].classname.c_str(), origin ? origin : "", target ? target : "",
					name ? name : "");
			}
		}
	}

	/* editor_camera <x> <y> <z> [pitch yaw]: puts the editor camera there (scripts, screenshots) */
	void CameraCommand(void)
	{
		if (Cmd_Argc() < 4)
		{
			Com_Printf("editor_camera <x> <y> <z> [pitch yaw]\n");
			return;
		}

		for (int n = 0; n < 3; n++)
		{
			camera_origin[n] = (float)atof(Cmd_Argv(1 + n));
		}

		if (Cmd_Argc() >= 6)
		{
			camera_angles[0] = std::clamp((float)atof(Cmd_Argv(4)), -89.0f, 89.0f);
			camera_angles[1] = (float)atof(Cmd_Argv(5));
			camera_angles[2] = 0;
		}

		camera_set = true;
	}

	void FocusCommand(void) { LoadMapEntities(); FocusSelection(); camera_set = true; }
	void CopyCommand(void) { LoadMapEntities(); DuplicateSelected(); SyncLive(); }
	void DropCommand(void) { LoadMapEntities(); DropSelected(); SyncLive(); }
	void DeleteCommand(void) { LoadMapEntities(); DeleteSelected(); SyncLive(); }
	void UndoCommand(void) { Undo(); SyncLive(); }
	void RedoCommand(void) { Redo(); SyncLive(); }
	void SaveCommand(void) { LoadMapEntities(); SaveEdits(); }
	void ReloadCommand(void) { LoadMapEntities(); SaveAndReload(); }

	/* ImGui wants a texture made or changed: upload it whole */
	void UpdateTextures(const ImDrawData *draw_data)
	{
		if (!draw_data->Textures)
		{
			return;
		}

		for (ImTextureData *tex : *draw_data->Textures)
		{
			if (tex->Status == ImTextureStatus_WantCreate || tex->Status == ImTextureStatus_WantUpdates)
			{
				int handle = R_UITexture(static_cast<int>(tex->TexID), tex->Width, tex->Height,
					static_cast<const unsigned char *>(tex->GetPixels()));

				tex->SetTexID((ImTextureID)(intptr_t)handle);
				tex->SetStatus(ImTextureStatus_OK);
			}
			else if (tex->Status == ImTextureStatus_WantDestroy && tex->UnusedFrames > 0)
			{
				/* the renderer keeps it until it restarts */
				tex->SetTexID(ImTextureID_Invalid);
				tex->SetStatus(ImTextureStatus_Destroyed);
			}
		}
	}

	void Render(const ImDrawData *draw_data)
	{
		UpdateTextures(draw_data);

		for (const ImDrawList *list : draw_data->CmdLists)
		{
			for (const ImDrawCmd &cmd : list->CmdBuffer)
			{
				if (cmd.UserCallback || !cmd.ElemCount)
				{
					continue;
				}

				const ImVec2 &origin = draw_data->DisplayPos;
				int x = (int)(cmd.ClipRect.x - origin.x), y = (int)(cmd.ClipRect.y - origin.y);
				int w = (int)(cmd.ClipRect.z - cmd.ClipRect.x), h = (int)(cmd.ClipRect.w - cmd.ClipRect.y);

				R_DrawUITriangles((int)(intptr_t)cmd.GetTexID(), list->VtxBuffer.Data + cmd.VtxOffset,
					list->VtxBuffer.Size - (int)cmd.VtxOffset, list->IdxBuffer.Data + cmd.IdxOffset,
					(int)cmd.ElemCount, x, y, w, h);
			}
		}
	}

#ifdef USE_SDL3
	ImGuiKey KeyFromSDL(SDL_Keycode key)
	{
		if (key >= SDLK_A && key <= SDLK_Z)
		{
			return (ImGuiKey)(ImGuiKey_A + (key - SDLK_A));
		}

		if (key >= SDLK_0 && key <= SDLK_9)
		{
			return (ImGuiKey)(ImGuiKey_0 + (key - SDLK_0));
		}

		switch (key)
		{
			case SDLK_TAB: return ImGuiKey_Tab;
			case SDLK_LEFT: return ImGuiKey_LeftArrow;
			case SDLK_RIGHT: return ImGuiKey_RightArrow;
			case SDLK_UP: return ImGuiKey_UpArrow;
			case SDLK_DOWN: return ImGuiKey_DownArrow;
			case SDLK_PAGEUP: return ImGuiKey_PageUp;
			case SDLK_PAGEDOWN: return ImGuiKey_PageDown;
			case SDLK_HOME: return ImGuiKey_Home;
			case SDLK_END: return ImGuiKey_End;
			case SDLK_INSERT: return ImGuiKey_Insert;
			case SDLK_DELETE: return ImGuiKey_Delete;
			case SDLK_BACKSPACE: return ImGuiKey_Backspace;
			case SDLK_SPACE: return ImGuiKey_Space;
			case SDLK_RETURN: return ImGuiKey_Enter;
			case SDLK_KP_ENTER: return ImGuiKey_KeypadEnter;
			case SDLK_ESCAPE: return ImGuiKey_Escape;
			case SDLK_LCTRL: return ImGuiKey_LeftCtrl;
			case SDLK_RCTRL: return ImGuiKey_RightCtrl;
			case SDLK_LSHIFT: return ImGuiKey_LeftShift;
			case SDLK_RSHIFT: return ImGuiKey_RightShift;
			case SDLK_LALT: return ImGuiKey_LeftAlt;
			case SDLK_RALT: return ImGuiKey_RightAlt;
			case SDLK_MINUS: return ImGuiKey_Minus;
			case SDLK_EQUALS: return ImGuiKey_Equal;
			case SDLK_PERIOD: return ImGuiKey_Period;
			case SDLK_COMMA: return ImGuiKey_Comma;
			case SDLK_SLASH: return ImGuiKey_Slash;
			case SDLK_SEMICOLON: return ImGuiKey_Semicolon;
			case SDLK_LEFTBRACKET: return ImGuiKey_LeftBracket;
			case SDLK_RIGHTBRACKET: return ImGuiKey_RightBracket;
			default: return ImGuiKey_None;
		}
	}

	/* window coordinates to the drawable's pixels (high DPI screens) */
	float PixelScale(SDL_WindowID id)
	{
		SDL_Window *window = SDL_GetWindowFromID(id);
		int w = 0, pw = 0, h = 0, ph = 0;

		if (!window || !SDL_GetWindowSize(window, &w, &h) || !SDL_GetWindowSizeInPixels(window, &pw, &ph) || !w)
		{
			return 1.0f;
		}

		return (float)pw / (float)w;
	}
#endif
}

extern "C" void
Editor_Init(void)
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO &io = ImGui::GetIO();
	io.IniFilename = nullptr; /* window layout isn't saved for now */
	io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
	io.BackendPlatformName = "opentech2";
	io.BackendRendererName = "opentech2";
	ImGui::StyleColorsDark();
	ImGui::GetStyle().WindowRounding = 4.0f;
	base_style = ImGui::GetStyle();
	current_scale = 0.0f;
	editor_ready = true;

	Cmd_AddCommand("editor", ToggleEditor);
	Cmd_AddCommand("editor_select", SelectCommand);
	Cmd_AddCommand("editor_set", SetCommand);
	Cmd_AddCommand("editor_select_add", SelectAddCommand);
	Cmd_AddCommand("editor_nudge", NudgeCommand);
	Cmd_AddCommand("editor_link", LinkCommand);
	Cmd_AddCommand("editor_grid", GridCommand);
	Cmd_AddCommand("editor_picked", PickedCommand);
	Cmd_AddCommand("editor_copy", CopyCommand);
	Cmd_AddCommand("editor_camera", CameraCommand);
	Cmd_AddCommand("editor_focus", FocusCommand);
	Cmd_AddCommand("editor_drop", DropCommand);
	Cmd_AddCommand("editor_delete", DeleteCommand);
	Cmd_AddCommand("editor_add", AddCommand);
	Cmd_AddCommand("editor_undo", UndoCommand);
	Cmd_AddCommand("editor_redo", RedoCommand);
	Cmd_AddCommand("editor_save", SaveCommand);
	Cmd_AddCommand("editor_reload", ReloadCommand);
	Cmd_AddCommand("editor_bake", BakeCommand);
	Cmd_AddCommand("editor_export", ExportCommand);
	MapLoop_Init(); /* the TrenchBroom loop */
}

extern "C" void
Editor_Shutdown(void)
{
	if (!editor_ready)
	{
		return;
	}

	MapLoop_Shutdown(); /* the TrenchBroom loop */
	Cmd_RemoveCommand("editor");
	Cmd_RemoveCommand("editor_select");
	Cmd_RemoveCommand("editor_select_add");
	Cmd_RemoveCommand("editor_nudge");
	Cmd_RemoveCommand("editor_link");
	Cmd_RemoveCommand("editor_grid");
	Cmd_RemoveCommand("editor_picked");
	Cmd_RemoveCommand("editor_copy");
	Cmd_RemoveCommand("editor_camera");
	Cmd_RemoveCommand("editor_focus");
	Cmd_RemoveCommand("editor_drop");
	Cmd_RemoveCommand("editor_set");
	Cmd_RemoveCommand("editor_delete");
	Cmd_RemoveCommand("editor_add");
	Cmd_RemoveCommand("editor_undo");
	Cmd_RemoveCommand("editor_redo");
	Cmd_RemoveCommand("editor_save");
	Cmd_RemoveCommand("editor_reload");
	Cmd_RemoveCommand("editor_bake");
	Cmd_RemoveCommand("editor_export");
	ImGui::DestroyContext();
	editor_ready = false;
	editor_open = false;
}

extern "C" int
Editor_Active(void)
{
	return editor_ready && editor_open;
}

extern "C" void
Editor_RendererRestarted(void)
{
	if (!editor_ready)
	{
		return;
	}

	/* every texture ImGui has must be made again in the new renderer */
	for (ImTextureData *tex : ImGui::GetPlatformIO().Textures)
	{
		if (tex->Status != ImTextureStatus_Destroyed)
		{
			tex->SetTexID(ImTextureID_Invalid);
			tex->SetStatus(ImTextureStatus_WantCreate);
		}
	}

	if (editor_open && !R_HasUIDrawing())
	{
		editor_open = false;
		Com_Printf("The editor closed: this renderer can't draw it.\n");
	}
}

extern "C" int
Editor_HandleEvent(const void *sdl_event)
{
#ifdef USE_SDL3
	const SDL_Event *event = (const SDL_Event *)sdl_event;

	if (!editor_ready || !event)
	{
		return false;
	}

	/* F8 (unbound in both stock configs; F10 is quit) opens and closes it, whatever else is going on */
	if (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_F8 && !event->key.repeat)
	{
		ToggleEditor();
		return true;
	}

	if (!editor_open)
	{
		return false;
	}

	ImGuiIO &io = ImGui::GetIO();

	switch (event->type)
	{
		case SDL_EVENT_MOUSE_MOTION:
		{
			/* right button held: the camera looks around */
			if (looking)
			{
				camera_angles[1] -= event->motion.xrel * 0.15f;
				camera_angles[0] = std::clamp(camera_angles[0] + event->motion.yrel * 0.15f, -89.0f, 89.0f);
				return true;
			}

			float scale = PixelScale(event->motion.windowID);

			io.AddMousePosEvent(event->motion.x * scale, event->motion.y * scale);
			return true;
		}

		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
		{
			const bool down = (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
			int button = (event->button.button == SDL_BUTTON_LEFT) ? 0 :
				(event->button.button == SDL_BUTTON_RIGHT) ? 1 :
				(event->button.button == SDL_BUTTON_MIDDLE) ? 2 : -1;

			/* the right button in the view (not over a window) looks around */
			if (button == 1 && (looking || !io.WantCaptureMouse))
			{
				looking = down;

				if (!down)
				{
					std::fill(std::begin(move_keys), std::end(move_keys), false);
				}

				return true;
			}

			/* the left button in the view picks what's under the pointer */
			if (button == 0 && down && !io.WantCaptureMouse)
			{
				float scale = PixelScale(event->button.windowID);
				float x = event->button.x * scale, y = event->button.y * scale;
				int part = GizmoHit(x, y);

				if (click_mode == CLICK_PLACE)
				{
					PlaceAtScreen(new_class, x, y);
					click_mode = io.KeyShift ? CLICK_PLACE : CLICK_PICK; /* Shift: keep placing */
				}
				else if (click_mode == CLICK_LINK)
				{
					LinkSelectionTo(PickAt(x, y));
					click_mode = CLICK_PICK;
				}
				else if (part != GIZMO_NONE)
				{
					StartDrag(part, x, y, io.KeyShift);
				}
				else if (io.KeyCtrl)
				{
					ToggleSelected(PickAt(x, y));
				}
				else
				{
					SelectOnly(PickAt(x, y));
				}
			}

			if (button == 0 && !down && gizmo_drag != GIZMO_NONE)
			{
				EndDrag();
			}

			if (button >= 0)
			{
				io.AddMouseButtonEvent(button, down);
			}

			return true;
		}

		case SDL_EVENT_MOUSE_WHEEL:
			io.AddMouseWheelEvent(event->wheel.x, event->wheel.y);
			return true;

		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
		{
			bool down = (event->type == SDL_EVENT_KEY_DOWN);
			ImGuiKey key = KeyFromSDL(event->key.key);

			/* flying: WASD, Space up, C down, Shift fast; while looking around,
			   or when no text field has the keyboard */
			if (looking || !io.WantCaptureKeyboard || !down)
			{
				int move = -1;

				switch (event->key.key)
				{
					case SDLK_W: move = MOVE_FORWARD; break;
					case SDLK_S: move = MOVE_BACK; break;
					case SDLK_A: move = MOVE_LEFT; break;
					case SDLK_D: move = MOVE_RIGHT; break;
					case SDLK_SPACE: move = MOVE_UP; break;
					case SDLK_C: move = MOVE_DOWN; break;
					case SDLK_LSHIFT: case SDLK_RSHIFT: move = MOVE_FAST; break;
					default: break;
				}

				if (move >= 0)
				{
					move_keys[move] = down;

					if (looking)
					{
						return true; /* ImGui doesn't hear flying keys */
					}
				}
			}

			io.AddKeyEvent(ImGuiMod_Ctrl, (event->key.mod & SDL_KMOD_CTRL) != 0);
			io.AddKeyEvent(ImGuiMod_Shift, (event->key.mod & SDL_KMOD_SHIFT) != 0);
			io.AddKeyEvent(ImGuiMod_Alt, (event->key.mod & SDL_KMOD_ALT) != 0);

			if (key != ImGuiKey_None)
			{
				io.AddKeyEvent(key, down);
			}

			/* the console key still works while the editor is open */
			return !(event->key.scancode == SDL_SCANCODE_GRAVE);
		}

		case SDL_EVENT_TEXT_INPUT:
			io.AddInputCharactersUTF8(event->text.text);
			return true;

		default:
			return false;
	}
#else
	(void)sdl_event;
	return false;
#endif
}

extern "C" int
Editor_WantsMouseGrab(void)
{
	return Editor_Active() && looking;
}

extern "C" void
Editor_Camera(float *origin, float *angles)
{
	int width, height;
	float seconds;

	if (!camera_set)
	{
		memcpy(camera_origin, origin, sizeof(camera_origin));
		memcpy(camera_angles, angles, sizeof(camera_angles));
		camera_angles[2] = 0;
		camera_set = true;
	}

	Editor_ScreenInfo(&width, &height, &seconds);
	seconds = std::min(seconds, 0.1f);

	/* fly: 400 units a second, 1200 with Shift */
	float forward[3], right[3], up[3];
	const float speed = (move_keys[MOVE_FAST] ? 1200.0f : 400.0f) * seconds;

	AngleVectorsF(camera_angles, forward, right, up);

	for (int n = 0; n < 3; n++)
	{
		camera_origin[n] += forward[n] * speed * ((move_keys[MOVE_FORWARD] ? 1 : 0) - (move_keys[MOVE_BACK] ? 1 : 0));
		camera_origin[n] += right[n] * speed * ((move_keys[MOVE_RIGHT] ? 1 : 0) - (move_keys[MOVE_LEFT] ? 1 : 0));
	}

	camera_origin[2] += speed * ((move_keys[MOVE_UP] ? 1 : 0) - (move_keys[MOVE_DOWN] ? 1 : 0));

	memcpy(origin, camera_origin, sizeof(camera_origin));
	memcpy(angles, camera_angles, sizeof(camera_angles));
}

extern "C" void
Editor_Draw(void)
{
	int width, height;
	float frame_seconds;

	MapLoop_Frame(); /* the TrenchBroom loop runs with the editor closed too */

	if (!Editor_Active())
	{
		return;
	}

	Editor_ScreenInfo(&width, &height, &frame_seconds);

	ImGuiIO &io = ImGui::GetIO();
	io.DisplaySize = ImVec2((float)width, (float)height);
	io.DeltaTime = (frame_seconds > 0.0f) ? frame_seconds : 1.0f / 60.0f;
	UpdateScale(height);

	ImGui::NewFrame();

	ImGui::SetNextWindowPos(ImVec2(20 * current_scale, 20 * current_scale), ImGuiCond_FirstUseEver);

	LoadMapEntities();
	SyncLive();
	PlaceGizmo();
	PlaceFaceHandles();

	if (gizmo_drag != GIZMO_NONE)
	{
		UpdateDrag(io.MousePos.x, io.MousePos.y, io.KeyCtrl);
		PlaceGizmo();
		PlaceFaceHandles();
	}

	gizmo_hover = (!io.WantCaptureMouse && !looking && gizmo_drag == GIZMO_NONE) ?
		GizmoHit(io.MousePos.x, io.MousePos.y) : GIZMO_NONE;
	hovered = (!io.WantCaptureMouse && !looking && gizmo_hover == GIZMO_NONE && gizmo_drag == GIZMO_NONE) ?
		PickAt(io.MousePos.x, io.MousePos.y) : -1;
	DrawMarkers();
	DrawLinks();
	DrawGizmo();
	DrawFaceHandles();

	/* shortcuts, when no text field has the keyboard */
	if (!io.WantTextInput && gizmo_drag == GIZMO_NONE)
	{
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z))
		{
			Undo();
		}
		else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y) ||
				 ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z))
		{
			Redo();
		}
		else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
		{
			SaveEdits();
		}
		else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D))
		{
			DuplicateSelected();
		}
		else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_A))
		{
			SelectOnly(-1);

			for (int i = 0; i < (int)map_entities.size(); i++)
			{
				if (show_kind[map_entities[i].kind] && map_entities[i].classname != "worldspawn")
				{
					AddToSelection(i);
				}
			}
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_Delete, false))
		{
			DeleteSelected();
		}
		else if (!io.KeyCtrl && !looking)
		{
			if (ImGui::IsKeyPressed(ImGuiKey_F, false))
			{
				FocusSelection();
			}
			else if (ImGui::IsKeyPressed(ImGuiKey_End, false))
			{
				DropSelected();
			}
			else if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket, false))
			{
				grid_size = std::max(1, grid_size / 2);
			}
			else if (ImGui::IsKeyPressed(ImGuiKey_RightBracket, false))
			{
				grid_size = std::min(256, grid_size * 2);
			}
			else if (ImGui::IsKeyPressed(ImGuiKey_L, false))
			{
				click_mode = (click_mode == CLICK_LINK) ? CLICK_PICK : CLICK_LINK;
			}
			else if (ImGui::IsKeyPressed(ImGuiKey_P, false))
			{
				click_mode = (click_mode == CLICK_PLACE) ? CLICK_PICK : CLICK_PLACE;
			}
			else if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			{
				if (click_mode != CLICK_PICK)
				{
					click_mode = CLICK_PICK;
				}
				else
				{
					SelectOnly(-1);
				}
			}
			else
			{
				NudgeKeys();
			}
		}
	}

	ImGui::SetNextWindowSize(ImVec2(460 * current_scale, 330 * current_scale), ImGuiCond_FirstUseEver);

	if (ImGui::Begin("OpenTech2 editor"))
	{
		ImGui::TextUnformatted("F8 closes the editor. Hold the right mouse button");
		ImGui::TextUnformatted("to look; WASD flies, Space up, C down, Shift fast.");
		ImGui::TextUnformatted("Click a box to pick it; drag the arrows to move it");
		ImGui::TextUnformatted("(grid steps, Ctrl: free, Shift: copy), the ring to turn it.");
		ImGui::TextUnformatted("Ctrl+click picks more. Arrows/PgUp/PgDn nudge, F focus,");
		ImGui::TextUnformatted("End drop, L link, P place, [ ] grid, Esc unpick.");
		ImGui::Text("%.0f frames a second", io.Framerate);
		ImGui::SeparatorText("Changes");

		if (SV_LiveEditAvailable())
		{
			ImGui::Checkbox("Live", &live_edit);
			ImGui::SetItemTooltip("Changes happen in the running level as you make them.\n"
				"Off: only the boxes change until you save and reload.");
			ImGui::SameLine();
		}
		ImGui::BeginDisabled(undo_stack.empty());

		if (ImGui::Button("Undo"))
		{
			Undo();
		}

		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(redo_stack.empty());

		if (ImGui::Button("Redo"))
		{
			Redo();
		}

		ImGui::EndDisabled();
		ImGui::SameLine();

		if (ImGui::Button("Save"))
		{
			SaveEdits();
		}

		ImGui::SameLine();

		if (ImGui::Button("Save and reload the level"))
		{
			SaveAndReload();
		}

		if (ImGui::Button("Bake into the map"))
		{
			BakeCommand();
		}

		ImGui::SameLine();

		if (ImGui::Button("Export entities"))
		{
			Cbuf_AddText("editor_export\n");
		}

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Writes maps/<map>.ent, which loads in place of the map's entities.\n"
				"To merge the changes into the map's source: editor_export <path to .map>");
		}

		ImGui::TextUnformatted(unsaved ? "Unsaved changes (Ctrl+S saves)." : (status_text[0] ? status_text : "No changes."));
		ImGui::SeparatorText("TrenchBroom loop");

		if (MapLoop_Source()[0])
		{
			ImGui::BeginDisabled(MapLoop_Compiling() != 0);

			if (ImGui::Button("Compile now"))
			{
				Cbuf_AddText("editor_compile\n");
			}

			ImGui::SameLine();

			if (ImGui::Button("Full compile"))
			{
				Cbuf_AddText("editor_compile full\n");
			}

			ImGui::EndDisabled();
			ImGui::SetItemTooltip("qbsp, vis and light at release quality (slower).\n"
				"Saving the .map runs a fast compile by itself.");
		}

		ImGui::TextWrapped("%s", MapLoop_Status()[0] ? MapLoop_Status() :
			"No .map found for this level: editor_source <path to .map>");
		ImGui::Checkbox("Show the ImGui demo window", &show_demo);
		ImGui::SeparatorText("Show");

		for (int kind = 0; kind < KIND_COUNT; kind++)
		{
			ImGui::Checkbox(kind_names[kind], &show_kind[kind]);

			if (kind % 3 != 2 && kind != KIND_COUNT - 1)
			{
				ImGui::SameLine();
			}
		}

		ImGui::Checkbox("Links", &show_all_links);
		ImGui::SetItemTooltip("Lines from every shown entity to what it triggers.\n"
			"The picked ones' links always show: yellow out, cyan in.");
		ImGui::SliderFloat("Distance", &show_distance, 256.0f, 4096.0f, "%.0f units");
		ImGui::SetNextItemWidth(120 * current_scale);

		if (ImGui::InputInt("Grid", &grid_size, 0, 0))
		{
			grid_size = std::clamp(grid_size, 1, 256);
		}

		ImGui::SetItemTooltip("Moves snap to it. [ halves it, ] doubles it.");

		if (click_mode != CLICK_PICK)
		{
			ImGui::TextColored(ImVec4(1, 0.85f, 0.25f, 1), (click_mode == CLICK_PLACE) ?
				"Click in the view to place %s (Esc stops)." : "Click what the picked ones should trigger (Esc stops).",
				new_class);
		}
	}

	ImGui::End();

	EntityListWindow();
	InspectorWindow();

	if (show_demo)
	{
		ImGui::ShowDemoWindow(&show_demo);
	}

	ImGui::Render();
	Render(ImGui::GetDrawData());
}
