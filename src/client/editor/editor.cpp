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
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "editor.h"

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
unsigned CM_MapChecksum(void);
int CM_ModelBounds(int model, float *mins, float *maxs);
}

/* the renderer's vertex is ImGui's own */
static_assert(sizeof(ImDrawVert) == 20, "ImDrawVert must match refui_vertex_t");
static_assert(sizeof(ImDrawIdx) == 2, "ImDrawIdx must be 16 bit");

namespace
{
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
			Com_Printf("The editor needs the GL3 or GL4 renderer for now (vid_renderer gl3).\n");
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
	};

	std::vector<MapEntity> map_entities;
	unsigned map_checksum;
	bool map_loaded;
	int selected = -1, hovered = -1;
	char filter[64];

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
	}

	/* the entity text of the map loaded now, read again when the map changes */
	void LoadMapEntities(void)
	{
		int size = 0;
		const char *text = CM_EntityString(&size);
		unsigned checksum = CM_MapChecksum();

		if (map_loaded && checksum == map_checksum)
		{
			return;
		}

		map_entities.clear();
		selected = hovered = -1;
		map_checksum = checksum;
		map_loaded = true;

		if (!text || size <= 0)
		{
			return;
		}

		const char *at = text, *end = text + size;
		MapEntity current;
		bool inside = false;
		std::string token, key;
		bool have_key = false;

		/* quoted strings inside { } blocks: key, value, key, value... */
		while (at < end && *at)
		{
			if (*at == '{')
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
					PlaceMarker(current);
					map_entities.push_back(current);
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
	}

	/* ---- the camera ---- */


	void AngleVectorsF(const float *angles, float *forward, float *right, float *up)
	{
		const float yaw = angles[1] * (float)M_PI / 180.0f, pitch = angles[0] * (float)M_PI / 180.0f;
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
		const float tx = tanf(fov[0] * (float)M_PI / 360.0f), ty = tanf(fov[1] * (float)M_PI / 360.0f);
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
			if (i != selected && (dist > show_distance * show_distance || !show_kind[ent.kind] ||
									 ent.classname == "worldspawn"))
			{
				continue;
			}

			unsigned int color = ent.color;
			float thickness = 1.0f * scale;

			if (i == selected)
			{
				color = IM_COL32(255, 255, 255, 255);
				thickness = 2.5f * scale;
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

	/* ---- windows ---- */

	void EntityListWindow(void)
	{
		const float scale = (current_scale > 0) ? current_scale : 1.0f;

		ImGui::SetNextWindowPos(ImVec2(20 * scale, 300 * scale), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(300 * scale, 420 * scale), ImGuiCond_FirstUseEver);

		if (ImGui::Begin("Entities"))
		{
			ImGui::Text("%d in the map", (int)map_entities.size());
			ImGui::InputTextWithHint("##filter", "filter by class", filter, sizeof(filter));

			if (ImGui::BeginChild("list"))
			{
				for (int i = 0; i < (int)map_entities.size(); i++)
				{
					const MapEntity &ent = map_entities[i];

					if (filter[0] && ent.classname.find(filter) == std::string::npos)
					{
						continue;
					}

					char label[96];
					snprintf(label, sizeof(label), "%4d  %s", i, ent.classname.c_str());

					if (ImGui::Selectable(label, i == selected))
					{
						selected = i;
					}
				}
			}

			ImGui::EndChild();
		}

		ImGui::End();
	}

	void InspectorWindow(void)
	{
		const float scale = (current_scale > 0) ? current_scale : 1.0f;
		int width, height;
		float seconds;

		Editor_ScreenInfo(&width, &height, &seconds);
		ImGui::SetNextWindowPos(ImVec2(width - 340 * scale, 20 * scale), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(320 * scale, 360 * scale), ImGuiCond_FirstUseEver);

		if (ImGui::Begin("Entity"))
		{
			if (selected < 0 || selected >= (int)map_entities.size())
			{
				ImGui::TextUnformatted("Click a box in the view, or one in the list.");
			}
			else
			{
				const MapEntity &ent = map_entities[selected];

				ImGui::Text("#%d  %s", selected, ent.classname.c_str());
				ImGui::Separator();

				if (ImGui::BeginTable("keys", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV))
				{
					for (const auto &pair : ent.keys)
					{
						ImGui::TableNextRow();
						ImGui::TableSetColumnIndex(0);
						ImGui::TextUnformatted(pair.first.c_str());
						ImGui::TableSetColumnIndex(1);
						ImGui::TextUnformatted(pair.second.c_str());
					}

					ImGui::EndTable();
				}
			}
		}

		ImGui::End();
	}

	/* console: editor_select <number>, picks a map entity by its number */
	void SelectCommand(void)
	{
		if (Cmd_Argc() < 2)
		{
			Com_Printf("editor_select <entity number>\n");
			return;
		}

		LoadMapEntities();
		int number = atoi(Cmd_Argv(1));
		selected = (number >= 0 && number < (int)map_entities.size()) ? number : -1;
	}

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
}

extern "C" void
Editor_Shutdown(void)
{
	if (!editor_ready)
	{
		return;
	}

	Cmd_RemoveCommand("editor");
	Cmd_RemoveCommand("editor_select");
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

	/* F10 opens and closes it, whatever else is going on */
	if (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_F10 && !event->key.repeat)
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

				selected = PickAt(event->button.x * scale, event->button.y * scale);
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
	ImGui::SetNextWindowSize(ImVec2(440 * current_scale, 260 * current_scale), ImGuiCond_FirstUseEver);

	LoadMapEntities();
	hovered = (!io.WantCaptureMouse && !looking) ? PickAt(io.MousePos.x, io.MousePos.y) : -1;
	DrawMarkers();

	if (ImGui::Begin("OpenTech2 editor"))
	{
		ImGui::TextUnformatted("F10 closes the editor. Hold the right mouse button");
		ImGui::TextUnformatted("to look; WASD flies, Space up, C down, Shift fast.");
		ImGui::TextUnformatted("Click a box to pick it.");
		ImGui::Text("%.0f frames a second", io.Framerate);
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

		ImGui::SliderFloat("Distance", &show_distance, 256.0f, 4096.0f, "%.0f units");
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
