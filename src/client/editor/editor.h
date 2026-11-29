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
 * optech2: the in-game editor (editor.cpp, Dear ImGui). The C side of the
 * client sees only these functions.
 *
 * =======================================================================
 */

#ifndef CLIENT_EDITOR_H
#define CLIENT_EDITOR_H

#ifdef __cplusplus
extern "C"
{
#endif

	/* once, after the client's commands and cvars */
	void Editor_Init(void);
	void Editor_Shutdown(void);

	/* the editor is open (it takes the mouse and keyboard) */
	int Editor_Active(void);

	/* an SDL event (SDL_Event *); true if the editor used it and the game
	   shouldn't see it. F10 opens and closes the editor */
	int Editor_HandleEvent(const void *sdl_event);

	/* draws the editor over everything, each frame it's open */
	void Editor_Draw(void);

	/* the renderer was restarted: textures must be uploaded again */
	void Editor_RendererRestarted(void);

	/* cl_screen.c, for the editor: the screen's size in pixels and the last
	   frame's length */
	void Editor_ScreenInfo(int *width, int *height, float *frame_seconds);

#ifdef __cplusplus
}
#endif

#endif
