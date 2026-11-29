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

#include <cstdint>
#include <cstring>

#include "editor.h"

extern "C" {
void Com_Printf(const char *fmt, ...);
void Cmd_AddCommand(const char *cmd_name, void (*function)(void));
void Cmd_RemoveCommand(const char *cmd_name);
int R_HasUIDrawing(void);
int R_UITexture(int texture, int width, int height, const unsigned char *rgba);
void R_DrawUITriangles(int texture, const void *vertices, int num_vertices, const unsigned short *indices,
	int num_indices, int clip_x, int clip_y, int clip_w, int clip_h);
void Editor_ScreenInfo(int *width, int *height, float *frame_seconds); /* cl_screen.c */
}

/* the renderer's vertex is ImGui's own */
static_assert(sizeof(ImDrawVert) == 20, "ImDrawVert must match refui_vertex_t");
static_assert(sizeof(ImDrawIdx) == 2, "ImDrawIdx must be 16 bit");

namespace
{
	bool editor_open;
	bool editor_ready; /* the ImGui context exists */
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
}

extern "C" void
Editor_Shutdown(void)
{
	if (!editor_ready)
	{
		return;
	}

	Cmd_RemoveCommand("editor");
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
			float scale = PixelScale(event->motion.windowID);

			io.AddMousePosEvent(event->motion.x * scale, event->motion.y * scale);
			return true;
		}

		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
		{
			int button = (event->button.button == SDL_BUTTON_LEFT) ? 0 :
				(event->button.button == SDL_BUTTON_RIGHT) ? 1 :
				(event->button.button == SDL_BUTTON_MIDDLE) ? 2 : -1;

			if (button >= 0)
			{
				io.AddMouseButtonEvent(button, event->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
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
	ImGui::SetNextWindowSize(ImVec2(360 * current_scale, 160 * current_scale), ImGuiCond_FirstUseEver);

	if (ImGui::Begin("OpenTech2 editor"))
	{
		ImGui::TextUnformatted("F10 closes the editor.");
		ImGui::Text("%.0f frames a second", io.Framerate);
		ImGui::Checkbox("Show the ImGui demo window", &show_demo);
	}

	ImGui::End();

	if (show_demo)
	{
		ImGui::ShowDemoWindow(&show_demo);
	}

	ImGui::Render();
	Render(ImGui::GetDrawData());
}
