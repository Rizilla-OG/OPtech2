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
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307,
 * USA.
 *
 * =======================================================================
 *
 * The header file for the generic part of the menu system
 *
 * =======================================================================
 */

#ifndef CL_MENU_QMENU_H
#define CL_MENU_QMENU_H

extern const char *menu_in_sound;
extern const char *menu_move_sound;
extern const char *menu_out_sound;

#define RCOLUMN_OFFSET  16
#define LCOLUMN_OFFSET -16

#define MAXMENUITEMS 64

#define MTYPE_SLIDER        0
#define MTYPE_LIST          1
#define MTYPE_ACTION        2
#define MTYPE_SPINCONTROL   3
#define MTYPE_SEPARATOR     4
#define MTYPE_FIELD         5
#define MTYPE_BITMAP        6

#define QMF_LEFT_JUSTIFY        0x00000001
#define QMF_GRAYED              0x00000002
#define QMF_NUMBERSONLY         0x00000004
#define QMF_HIGHLIGHT_IF_FOCUS  0x00000008
#define QMF_INACTIVE            0x00000010
#define QMF_HIDDEN              0x00000020
#define QMF_SUBMENU 0x00000040 /* optech2: opens another menu: the re-release look shows ">" */
#define QMF_DISABLED 0x00000080 /* optech2: shown dimmed and selectable (its status line says why), keys do nothing */

enum {
	KEYS_ALL	= 0,
	KEYS_KEYBOARD_MOUSE,
	KEYS_CONTROLLER,
	KEYS_CONTROLLER_ALT
};

typedef struct _tag_menuframework
{
	int x, y;
	int cursor;

	int nitems;
	void *items[64];

	const char *banner;
	const char *statusbar;

	void (*draw)(struct _tag_menuframework *m);
	const char *(*key)(struct _tag_menuframework *m, int k);
	void (*close)(struct _tag_menuframework *m);
	void (*cursordraw)(struct _tag_menuframework *m);

	/* optech2: where the re-release look drew the rows (pixels), for the mouse */
	int style_x, style_width, style_row_height;
	float style_scale;
	int style_row_top[MAXMENUITEMS];
	/* optech2: not 0: the re-release look's panel ends this many units right
	   of the screen's middle (negative: left of it), for menus with a
	   picture beside them (player setup's model) */
	int style_right;
	/* optech2: tabs in the re-release look's top bar ("label=page;..."), this
	   page's name among them, and what picks one (data pages) */
	const char *style_tabs;
	const char *style_page;
	void (*style_tab)(struct _tag_menuframework *m, int index);
} menuframework_s;

typedef struct
{
	int type;
	const char *name;
	const char *alttext;
	int x, y;
	menuframework_s *parent;
	int cursor_offset;
	int localdata[4];
	unsigned flags;

	const char *statusbar;

	void (*callback)(void *self);
	void (*statusbarfunc)(void *self);
	void (*ownerdraw)(void *self);
	void (*cursordraw)(void *self);
	const char *cvar_name; /* optech2: shown in the re-release look's info box */
} menucommon_s;

typedef struct
{
	menucommon_s    generic;
	char *          focuspic;
	int             width;
	int             height;
} menubitmap_s;

typedef struct
{
	menucommon_s generic;

	char buffer[80];
	int cursor;
	int length;
	int visible_length;
} menufield_s;

typedef struct
{
	menucommon_s generic;

	char *	cvar;
	float	minvalue;
	float	maxvalue;
	float	slidestep;
	char *	printformat;
	qboolean	abs;
} menuslider_s;

typedef struct
{
	menucommon_s generic;

	int curvalue;

	const char **itemnames;
} menulist_s;

typedef struct
{
	menucommon_s generic;
} menuaction_s;

typedef struct
{
	menucommon_s generic;
} menuseparator_s;

void IN_ApplyJoyPreset(void);
qboolean IN_MatchJoyPreset(void);
float CalcFov(float fov_x, float w, float h);

void M_ForceMenuOff(void);
void M_PushMenu(menuframework_s* menu);

void Field_InitState(menufield_s *f, const char *s, int len, int vislen);
void Field_ResetCursor(const menuframework_s *m);
qboolean Field_TextInput(menufield_s *field, const char *text); /* optech2 */
qboolean Field_Key(menufield_s *field, int key);

void Menu_AddItem(menuframework_s *menu, void *item);
void Menu_AdjustCursor(menuframework_s *menu, int dir);
void Menu_Center(menuframework_s *menu);
void Menu_Draw(menuframework_s *menu);
void *Menu_ItemAtCursor(const menuframework_s *m);
qboolean Menu_SelectItem(const menuframework_s *s);
void Menu_SetStatusBar(menuframework_s *menu, const char *string);
qboolean Menu_SlideItem(const menuframework_s *s, int dir);

/* optech2: the re-release look (menustyle.c) */
qboolean Menu_Styled(void);
void Menu_DrawStyled(menuframework_s *menu);
void Menu_StyledValue(const char *text);
void Menu_StyledTitle(const char *title); /* optech2: the top bar's title this frame */
void Menu_StyledBanner(const char *banner); /* optech2: a banner picture's name as that title */
qboolean Menu_StyledMouse(menuframework_s *menu, int key, int *replacement, const char **sound_name);
void Menu_SetPointer(float x, float y);
void M_PopMenu(qboolean silent); /* optech2: data pages reload */
menuframework_s *M_GetTopMenu(void); /* optech2: the menu on top, NULL if none */
qboolean M_MenuOnStack(const menuframework_s *menu);
/* optech2: "bind" items of data pages (menu.c) */
int M_BindScope(const char *name);
void M_BindingPrompt(menuframework_s *m, int scope);
void M_BindingDraw(const void *self, const char *command, int scope);
qboolean M_BindingKey(menuframework_s *m, const char *command, int scope, int key, const char **key_sound);
qboolean M_BindingWaiting(void);
void M_BindingCursorDraw(menuframework_s *menu);
/* optech2: scrolling text (the credits), for data pages with "scroll" */
void M_CreditsStart(const char *file_name);
void M_CreditsDraw(void);
void M_CreditsStop(void);
void M_DrawPopup(void); /* optech2 */
void M_PlayerPreviewDraw(void); /* optech2: data pages' "preview" "player" */ /* optech2: is it open (anywhere in the stack) */

void Menu_DrawCharacter(int cx, int cy, int num);
void Menu_DrawString(int x, int y, const char *string);
void Menu_DrawStringDark(int x, int y, const char *string);
void Menu_DrawStringR2L(int x, int y, const char *string);
void Menu_DrawStringR2LDark(int x, int y, const char *string);

typedef struct
{
	const char *string;
	int endtime;
} menupopup_s;

void Menu_DrawTextBox(int x, int y, int width, int lines);
void Menu_DrawText(int x, int y, const char *str);
void Menu_DrawPopup(int x, int y, const menupopup_s *pup);
void Menu_StartPopup(menupopup_s *pup, const char *string, int lifetime);

#define Menu_PopupActive(pup) ((pup)->string && ((pup)->endtime <= 0 || (pup)->endtime >= cls.realtime))
#define Menu_ClosePopup(pup) (pup)->endtime = cls.realtime - 1

float ClampCvar(float min, float max, float value);

#endif
