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
 * optech2: the TrenchBroom loop (map_loop.cpp): the level's .map file is
 * compiled in the background when it's saved, and the level loads again.
 *
 * =======================================================================
 */

#ifndef CLIENT_EDITOR_MAP_LOOP_H
#define CLIENT_EDITOR_MAP_LOOP_H

#ifdef __cplusplus
extern "C"
{
#endif

	void MapLoop_Init(void); /* commands and cvars, with the editor's */
	void MapLoop_Shutdown(void);
	void MapLoop_Frame(void); /* every client frame: the file watch and the running compile */

	const char *MapLoop_Status(void); /* one line for the editor window ("" nothing to say) */
	const char *MapLoop_Source(void); /* the watched .map ("" none) */
	int MapLoop_Compiling(void);

#ifdef __cplusplus
}
#endif

#endif
