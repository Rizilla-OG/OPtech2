/*
 * Copyright (C) 2026 OpenTech2 contributors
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
 * =======================================================================
 *
 * optech2: the re-release menu look, for every menu (data pages and the
 * stock C menus alike), drawn from the menu's widgets in OpenTech2's "ops
 * terminal" style (M3): a top bar naming the page (from its banner or title)
 * with its tabs, a navy panel of rows 14 units high (the selected one lit
 * and outlined, with a prompt), labels left and amber values right, sliders
 * as rows of blocks, fields as boxes, section labels as "// NAME", an info
 * box beside the rows (the help line and the cvar), and a bottom bar with the
 * keys and the renderer, size and frame rate. All in the menus' own font
 * (Share Tech Mono). A page too tall for the room is drawn smaller.
 *
 * The mouse works it: a pointer follows the mouse while a menu is open
 * (hidden again by a key or the gamepad), hovering selects, a click picks
 * (a choice steps to its next option, wrapping; a click on a slider's bar
 * sets that value), the right button goes back, the wheel moves.
 *
 * On when ui_menustyle is 1, or -1 (the default) on the re-release's data.
 */

#include "../header/client.h"
#include "header/qmenu.h"

#define STYLE_ROW_UNITS 14 /* optech2: a row's height in menu units (classic: 10) */
#define STYLE_PADDING_UNITS 10
#define STYLE_WIDTH_UNITS 380
#define STYLE_SLIDER_UNITS 110
#define STYLE_SLIDER_SEGMENTS 12
#define STYLE_INFO_UNITS 220 /* optech2: the info box beside the rows */
#define STYLE_GAP_UNITS 16
#define STYLE_TOPBAR_UNITS 24
#define STYLE_HINTBAR_UNITS 16
#define STYLE_MAX_TABS 9

/* optech2: the "ops terminal" look in OpenTech2's colours (its site's): deep
   navy panels, cyan accent, amber values, grey lines */
static const float style_panel[4] = {0.051f, 0.067f, 0.090f, 0.92f}; /* #0d1117 */
static const float style_bar_back[4] = {0.051f, 0.067f, 0.090f, 0.97f};
static const float style_line[4] = {0.165f, 0.192f, 0.235f, 1.0f}; /* #2a313c */
static const float style_edge[4] = {0.200f, 0.710f, 0.788f, 1.0f}; /* #33b5c9 */
static const float style_bar[4] = {0.200f, 0.710f, 0.788f, 0.14f};
static const float style_slider_back[4] = {0.165f, 0.192f, 0.235f, 1.0f};
static const float style_slider_fill[4] = {0.200f, 0.710f, 0.788f, 1.0f};
static const float style_slider_dim[4] = {0.290f, 0.325f, 0.380f, 1.0f};
static const float style_field_back[4] = {1.0f, 1.0f, 1.0f, 0.06f};
static const float style_label[3] = {0.902f, 0.902f, 0.902f}; /* #e6e6e6 */
static const float style_selected[3] = {1.0f, 1.0f, 1.0f};
static const float style_value[3] = {0.949f, 0.718f, 0.020f}; /* #f2b705 */
static const float style_header[3] = {0.200f, 0.710f, 0.788f};
static const float style_dim[3] = {0.290f, 0.325f, 0.380f}; /* #4a5361 */
static const float style_status[3] = {0.788f, 0.820f, 0.851f}; /* #c9d1d9 */
static const float style_muted[3] = {0.604f, 0.643f, 0.698f}; /* #9aa4b2 */
static const float style_hint[3] = {0.420f, 0.463f, 0.522f}; /* #6b7685 */
static const float style_dark[3] = {0.051f, 0.067f, 0.090f};

/* optech2: the top bar's title this frame (a banner's name or a data page's title) */
static char style_title[64];

/* optech2: where the top bar's tabs were drawn (pixels), for the mouse */
static int style_tab_count, style_tab_left[STYLE_MAX_TABS], style_tab_right[STYLE_MAX_TABS], style_topbar_height;

/* optech2: frames a second, for the bottom bar's readout */
static int style_fps_frames, style_fps_start, style_fps, style_fps_last_draw;

/* optech2: the menu pointer, moved by the mouse while a menu is open */
static float style_pointer_x, style_pointer_y;
static qboolean style_pointer_shown; /* optech2: moved since the last keyboard or gamepad key */
static qboolean style_pointer_moved; /* optech2: hover picks the row under it at the next draw */

/* optech2: the row an owner-drawn item is in, for Menu_StyledValue */
static int style_value_right, style_value_y;
static float style_value_scale;

qboolean
Menu_Styled(void)
{
	return DataMenu_Styled();
}

/* optech2: text in a colour at pixel x, y */
static void
Style_Text(int x, int y, float scale, const float *color, const char *text)
{
	vec3_t rgb = {color[0], color[1], color[2]};

	Draw_StringScaledCol(x, y, scale, rgb, text);
}

static int
Style_TextWidth(float scale, const char *text)
{
	return (int)(Draw_StringWidth(text) * scale);
}

/* optech2: an owner-drawn item's value, right-aligned in its row (key bindings) */
void
Menu_StyledValue(const char *text)
{
	Style_Text(style_value_right - Style_TextWidth(style_value_scale, text), style_value_y,
		style_value_scale, style_value, text);
}

/* optech2: can the cursor stop on it */
static qboolean
Style_Selectable(const menucommon_s *item)
{
	return (item->type != MTYPE_SEPARATOR) && !(item->flags & (QMF_INACTIVE | QMF_HIDDEN));
}

/* optech2: a label as shown: its localization, leading spaces dropped */
static const char *
Style_Label(const menucommon_s *item)
{
	const char *label = SV_LocalizationUIMessage(item->alttext, item->name ? item->name : "");

	while (*label == ' ')
	{
		label++;
	}

	return label;
}

/* optech2: a choice's shown value (only its first line) */
static void
Style_ChoiceValue(const menulist_s *list, char *out, size_t size)
{
	int count = 0;
	char *newline;

	if (list->itemnames)
	{
		while (list->itemnames[count])
		{
			count++;
		}
	}

	if (!count || (list->curvalue < 0) || (list->curvalue >= count))
	{
		Q_strlcpy(out, "", size);
		return;
	}

	Q_strlcpy(out, list->itemnames[list->curvalue], size);
	newline = strchr(out, '\n');

	if (newline)
	{
		*newline = '\0';
	}

	/* optech2: a stock list's "[Vulkan    ]" is shown as its name */
	if (out[0] == '[')
	{
		size_t length = strlen(out);

		if ((length > 1) && (out[length - 1] == ']'))
		{
			out[length - 1] = '\0';
		}

		memmove(out, out + 1, strlen(out));

		for (length = strlen(out); (length > 0) && (out[length - 1] == ' '); length--)
		{
			out[length - 1] = '\0';
		}
	}
}

/* optech2: the slider bar's left edge and width in a row ending at right */
static void
Style_SliderBar(float scale, int right, int *bar_x, int *bar_width)
{
	*bar_width = (int)(STYLE_SLIDER_UNITS * scale);
	*bar_x = right - (int)(5 * Draw_CharAdvance() * scale) - (int)(6 * scale) - *bar_width;
}

/* optech2: is the item a value with no label of its own (a heading above names it) */
static qboolean
Style_Unnamed(const menucommon_s *item)
{
	return ((item->type == MTYPE_SPINCONTROL) || (item->type == MTYPE_LIST) || (item->type == MTYPE_SLIDER) ||
			   (item->type == MTYPE_FIELD)) &&
		   (!item->name || !item->name[0]);
}

/* optech2: the top bar's title this frame */
void
Menu_StyledTitle(const char *title)
{
	Q_strlcpy(style_title, title ? title : "", sizeof(style_title));
}

/* optech2: a banner picture's name as the top bar's title: "m_banner_load_game"
   reads LOAD GAME (the stock player setup banner's name is misspelt) */
void
Menu_StyledBanner(const char *banner)
{
	const char *name = banner;
	char title[64];
	int i;

	if (!Q_strncasecmp(name, "m_banner_", 9))
	{
		name += 9;
	}

	if (!Q_stricmp(name, "plauer_setup"))
	{
		name = "player_setup";
	}

	Q_strlcpy(title, name, sizeof(title));

	for (i = 0; title[i]; i++)
	{
		title[i] = (title[i] == '_') ? ' ' : title[i];
	}

	Menu_StyledTitle(title);
}

/* optech2: text in capitals (only ASCII changes, so UTF-8 stays whole) */
static void
Style_Upper(char *out, const char *text, size_t size)
{
	size_t i;

	Q_strlcpy(out, text, size);

	for (i = 0; out[i]; i++)
	{
		if ((unsigned char)out[i] < 128)
		{
			out[i] = (char)toupper((unsigned char)out[i]);
		}
	}
}

/* optech2: a one pixel (or more) outline */
static void
Style_Outline(int x, int y, int width, int height, int thickness, const float *color)
{
	Draw_FillColor(x, y, width, thickness, color);
	Draw_FillColor(x, y + height - thickness, width, thickness, color);
	Draw_FillColor(x, y, thickness, height, color);
	Draw_FillColor(x + width - thickness, y, thickness, height, color);
}

/* optech2: text wrapped at spaces to a width, at most max_lines lines; the
   height used, in pixels */
static int
Style_WrapText(int x, int y, int width, float scale, const float *color, const char *text, int max_lines)
{
	char line[256];
	const int line_height = (int)(12 * scale);
	int lines = 0;

	if (!text)
	{
		return 0;
	}

	while (*text && (lines < max_lines))
	{
		size_t length = 0, fits = 0;

		/* the longest run of whole words that fits */
		while (text[length])
		{
			size_t next = length;

			while (text[next] == ' ')
			{
				next++;
			}

			while (text[next] && (text[next] != ' '))
			{
				next++;
			}

			if (next >= sizeof(line))
			{
				break;
			}

			memcpy(line, text, next);
			line[next] = '\0';

			if ((Style_TextWidth(scale, line) > width) && fits)
			{
				break;
			}

			fits = next;
			length = next;
		}

		if (!fits)
		{
			fits = Q_min(strlen(text), sizeof(line) - 1);
		}

		memcpy(line, text, fits);
		line[fits] = '\0';
		Style_Text(x, y + lines * line_height, scale, color, line);
		lines++;
		text += fits;

		while (*text == ' ')
		{
			text++;
		}
	}

	return lines * line_height;
}

/* optech2: the label of a tab ("label=page;..."), false past the last */
static qboolean
Style_TabLabel(const char *tabs, int index, char *out, size_t size)
{
	int i;

	for (i = 0; tabs && *tabs; i++)
	{
		const char *end = strchr(tabs, ';');
		const char *equals = strchr(tabs, '=');
		const char *label_end;

		if (!end)
		{
			end = tabs + strlen(tabs);
		}

		label_end = (equals && (equals < end)) ? equals : end;

		if (i == index)
		{
			size_t length = Q_min((size_t)(label_end - tabs), size - 1);

			memcpy(out, tabs, length);
			out[length] = '\0';
			return true;
		}

		tabs = *end ? end + 1 : end;
	}

	return false;
}

/* optech2: is this page the tab's (the part after '=') */
static qboolean
Style_TabIsPage(const char *tabs, int index, const char *page)
{
	int i;

	for (i = 0; tabs && *tabs; i++)
	{
		const char *end = strchr(tabs, ';');
		const char *equals = strchr(tabs, '=');

		if (!end)
		{
			end = tabs + strlen(tabs);
		}

		if (i == index)
		{
			const char *name = (equals && (equals < end)) ? equals + 1 : tabs;

			return page && ((size_t)(end - name) == strlen(page)) && !Q_strncasecmp(name, page, end - name);
		}

		tabs = *end ? end + 1 : end;
	}

	return false;
}

/* optech2: the top bar: "OT2 :: TITLE", then the page's tabs */
static void
Style_DrawTopBar(const menuframework_s *menu, float menu_scale)
{
	const int height = (int)(STYLE_TOPBAR_UNITS * menu_scale);
	const int line = Q_max(1, (int)(menu_scale * 0.5f));
	const float title_scale = menu_scale * 1.25f;
	char title[96], upper[64], label[64];
	int x = (int)(16 * menu_scale), i;

	style_topbar_height = height;
	style_tab_count = 0;
	Draw_FillColor(0, 0, viddef.width, height, style_bar_back);
	Draw_FillColor(0, height - line, viddef.width, line, style_edge);

	Style_Upper(upper, style_title[0] ? style_title : "menu", sizeof(upper));
	Com_sprintf(title, sizeof(title), "OT2 :: %s", upper);
	Style_Text(x, (height - (int)(8 * title_scale)) / 2, title_scale, style_header, title);
	x += Style_TextWidth(title_scale, title) + (int)(24 * menu_scale);

	for (i = 0; menu->style_tabs && (i < STYLE_MAX_TABS) && Style_TabLabel(menu->style_tabs, i, label, sizeof(label)); i++)
	{
		const qboolean current = Style_TabIsPage(menu->style_tabs, i, menu->style_page);
		const int pad = (int)(9 * menu_scale);
		char text[80];
		int width;

		Style_Upper(upper, label, sizeof(upper));
		Com_sprintf(text, sizeof(text), "[%d] %s", i + 1, upper);
		width = Style_TextWidth(menu_scale, text) + 2 * pad;

		if (current)
		{
			Draw_FillColor(x, 0, width, height - line, style_slider_fill);
		}

		Style_Text(x + pad, (height - (int)(8 * menu_scale)) / 2, menu_scale, current ? style_dark : style_muted, text);
		style_tab_left[i] = x;
		style_tab_right[i] = x + width;
		style_tab_count = i + 1;
		x += width;
	}
}

/* optech2: the bottom bar: the keys, and the renderer, size and frame rate */
static void
Style_DrawHintBar(const menuframework_s *menu, float menu_scale)
{
	const int height = (int)(STYLE_HINTBAR_UNITS * menu_scale);
	const int top = viddef.height - height;
	const int line = Q_max(1, (int)(menu_scale * 0.5f));
	const float scale = menu_scale * 0.9f;
	const int text_y = top + (height - (int)(8 * scale)) / 2;
	const char *renderer = Cvar_VariableString("vid_renderer");
	char readout[96];

	/* frames a second, counted over half a second; a menu just opened starts
	   counting again (shown as "--" until there's a number) */
	if (cls.realtime - style_fps_last_draw > 250)
	{
		style_fps = 0;
		style_fps_frames = 0;
		style_fps_start = cls.realtime;
	}

	style_fps_last_draw = cls.realtime;
	style_fps_frames++;

	if (cls.realtime - style_fps_start >= 500)
	{
		style_fps = (cls.realtime > style_fps_start) ? style_fps_frames * 1000 / (cls.realtime - style_fps_start) : 0;
		style_fps_frames = 0;
		style_fps_start = cls.realtime;
	}

	Draw_FillColor(0, top, viddef.width, height, style_bar_back);
	Draw_FillColor(0, top, viddef.width, line, style_line);
	Style_Text((int)(16 * menu_scale), text_y, scale, style_hint,
		menu->style_tabs ? "\xe2\x86\x91\xe2\x86\x93 move   \xe2\x86\x90\xe2\x86\x92 change   ENTER select   TAB page   ESC back"
						 : "\xe2\x86\x91\xe2\x86\x93 move   \xe2\x86\x90\xe2\x86\x92 change   ENTER select   ESC back");

	Com_sprintf(readout, sizeof(readout), style_fps ? "%s \xc2\xb7 %dx%d \xc2\xb7 %d FPS" : "%s \xc2\xb7 %dx%d \xc2\xb7 -- FPS",
		!Q_stricmp(renderer, "vk") ? "VULKAN" : !Q_stricmp(renderer, "gl3") ? "OPENGL 3"
											: !Q_stricmp(renderer, "soft")	? "SOFTWARE"
																			: "RENDERER",
		viddef.width, viddef.height, style_fps);
	Style_Text(viddef.width - (int)(16 * menu_scale) - Style_TextWidth(scale, readout), text_y, scale, style_header, readout);
}

/* optech2: the info box: the selected item's name, its help, its cvar */
static void
Style_DrawInfo(int x, int y, int width, int height, float scale, const menucommon_s *item, const char *status)
{
	const int line = Q_max(1, (int)(scale * 0.5f));
	const int padding = (int)(8 * scale);
	const int header_height = (int)(16 * scale);
	char upper[64], header[96];
	int text_y = y + header_height + padding;

	Draw_FillColor(x, y, width, height, style_panel);
	Style_Outline(x, y, width, height, line, style_line);
	Draw_FillColor(x, y + header_height, width, line, style_line);

	Style_Upper(upper, item ? Style_Label(item) : "", sizeof(upper));
	Com_sprintf(header, sizeof(header), upper[0] ? "// INFO \xc2\xb7 %s" : "// INFO", upper);
	Style_Text(x + padding, y + (header_height - (int)(8 * scale)) / 2, scale, style_header, header);

	if (status && status[0])
	{
		text_y += Style_WrapText(x + padding, text_y, width - 2 * padding, scale, style_status, status, 8);
	}

	/* the setting behind it, when it's a real one (not a menu's pending copy) */
	if (item)
	{
		const char *cvar = item->cvar_name;

		if (!cvar && (item->type == MTYPE_SLIDER))
		{
			cvar = ((const menuslider_s *)item)->cvar;
		}

		if (cvar && cvar[0] && Q_strncasecmp(cvar, "ui_", 3))
		{
			char name[64], shown[96];
			size_t length = strcspn(cvar, " ");

			length = Q_min(length, sizeof(name) - 1);
			memcpy(name, cvar, length);
			name[length] = '\0';
			Com_sprintf(shown, sizeof(shown), "cvar .... %s", name);
			Style_Text(x + padding, Q_max(text_y + padding, y + height - padding - (int)(8 * scale)), scale,
				style_muted, shown);
		}
	}
}

void
Menu_DrawStyled(menuframework_s *menu)
{
	float menu_scale = SCR_GetMenuScale();
	/* optech2: each item's row in units from the panel's top, -1 = not drawn */
	float row_units[MAXMENUITEMS];
	/* optech2: the label shown: a heading directly above an unnamed value names it */
	const char *labels[MAXMENUITEMS];
	float units = 0, panel_units, scale;
	int previous_y = 0, i;
	qboolean any = false, half_gap = false, info_box;
	int area_top, area_bottom, panel_top, padding, row_height, text_offset, width, content_height, panel_height, x;
	int info_width, gap, line;
	const menucommon_s *selected_item;
	const char *status = NULL;

	/* optech2: rows one after another; a blank line or a wider classic gap
	   becomes half a row; bitmaps (pictures, player setup's skin icon) are
	   left out */
	for (i = 0; i < menu->nitems; i++)
	{
		row_units[i] = -1;
		labels[i] = NULL;
	}

	for (i = 0; i < menu->nitems; i++)
	{
		const menucommon_s *item = (const menucommon_s *)menu->items[i];

		if ((item->flags & QMF_HIDDEN) || (item->type == MTYPE_BITMAP))
		{
			continue;
		}

		if ((item->type == MTYPE_SEPARATOR) && (!item->name || !item->name[0]))
		{
			half_gap = any;
			continue;
		}

		if ((item->type == MTYPE_SEPARATOR) && (i + 1 < menu->nitems) &&
			Style_Unnamed((const menucommon_s *)menu->items[i + 1]) &&
			(((const menucommon_s *)menu->items[i + 1])->y - item->y <= 10))
		{
			labels[i + 1] = Style_Label(item); /* optech2: drawn on the value's row */
			continue;
		}

		if (any)
		{
			units += STYLE_ROW_UNITS;

			if (half_gap || (item->y - previous_y > 10))
			{
				units += STYLE_ROW_UNITS / 2;
			}
		}

		row_units[i] = units;
		previous_y = item->y;
		half_gap = false;
		any = true;
	}

	if (!any)
	{
		style_title[0] = '\0';
		return;
	}

	Draw_SetFont(1); /* optech2: the menus' own font */
	Style_DrawTopBar(menu, menu_scale);
	Style_DrawHintBar(menu, menu_scale);

	/* optech2: the panel hangs under the top bar; the info box takes the
	   status line beside it when there's room (not beside a picture) */
	area_top = style_topbar_height + (int)(20 * menu_scale);
	area_bottom = viddef.height - (int)((STYLE_HINTBAR_UNITS + 12) * menu_scale);
	info_box = !menu->style_right &&
			   ((STYLE_WIDTH_UNITS + STYLE_GAP_UNITS + STYLE_INFO_UNITS + 2 * STYLE_PADDING_UNITS) * menu_scale <= viddef.width);
	panel_units = units + STYLE_ROW_UNITS + 2 * STYLE_PADDING_UNITS + (info_box ? 0 : STYLE_ROW_UNITS);
	/* optech2: a page too tall for the room is drawn smaller */
	scale = Q_min(menu_scale, (area_bottom - area_top) / panel_units);
	padding = (int)(STYLE_PADDING_UNITS * scale);
	row_height = (int)(STYLE_ROW_UNITS * scale);
	text_offset = (row_height - (int)(8 * scale)) / 2;
	width = (int)(STYLE_WIDTH_UNITS * scale);
	info_width = info_box ? (int)(STYLE_INFO_UNITS * scale) : 0;
	gap = info_box ? (int)(STYLE_GAP_UNITS * scale) : 0;
	line = Q_max(1, (int)(scale * 0.5f));

	if (width > viddef.width - 2 * padding)
	{
		width = viddef.width - 2 * padding;
	}

	content_height = (int)((units + STYLE_ROW_UNITS) * scale);
	panel_height = content_height + 2 * padding + (info_box ? 0 : row_height);
	panel_top = area_top + padding;
	x = (viddef.width - width - gap - info_width) / 2;

	if (menu->style_right)
	{
		/* optech2: room for a picture beside the panel (player setup's model) */
		int right = viddef.width / 2 + (int)(menu->style_right * scale);

		width = Q_min(width, right - padding);
		x = right - width;
	}

	Draw_FillColor(x, area_top, width, panel_height, style_panel);
	Style_Outline(x, area_top, width, panel_height, line, style_line);

	menu->style_x = x;
	menu->style_width = width;
	menu->style_row_height = row_height;
	menu->style_scale = scale;

	for (i = 0; i < menu->nitems; i++)
	{
		menu->style_row_top[i] = (row_units[i] < 0) ? -1 : panel_top + (int)(row_units[i] * scale);
	}

	/* optech2: the mouse moved: the row under the pointer becomes the selected one */
	if (style_pointer_moved)
	{
		style_pointer_moved = false;

		for (i = 0; i < menu->nitems; i++)
		{
			if (Style_Selectable((const menucommon_s *)menu->items[i]) && (menu->style_row_top[i] >= 0) &&
				(style_pointer_x >= x) && (style_pointer_x < x + width) &&
				(style_pointer_y >= menu->style_row_top[i]) &&
				(style_pointer_y < menu->style_row_top[i] + row_height))
			{
				menu->cursor = i;
			}
		}
	}

	for (i = 0; i < menu->nitems; i++)
	{
		menucommon_s *item = (menucommon_s *)menu->items[i];
		int top = menu->style_row_top[i];
		int text_y = top + text_offset;
		int right = x + width - padding;
		qboolean selected = (i == menu->cursor);
		/* optech2: disabled (or inactive) rows go dark; grayed ones (the key bindings' labels) stay readable */
		qboolean dimmed = (item->flags & (QMF_INACTIVE | QMF_DISABLED)) != 0;
		const float *text_color = selected ? style_selected : style_label;
		const float *value_color = dimmed ? style_dim : (selected ? style_selected : style_value);
		const char *label;

		if (top < 0)
		{
			continue; /* optech2: hidden, a bitmap, a blank line, or a heading drawn on its value's row */
		}

		if (dimmed)
		{
			text_color = style_dim;
		}
		else if ((item->flags & QMF_GRAYED) && !selected)
		{
			text_color = style_muted;
		}

		if (item->type == MTYPE_SEPARATOR)
		{
			if (item->name && item->name[0])
			{
				char upper[64], heading[80];

				Style_Upper(upper, Style_Label(item), sizeof(upper));
				Com_sprintf(heading, sizeof(heading), "// %s", upper);
				Style_Text(x + padding, text_y, scale, style_header, heading);
			}

			continue;
		}

		label = labels[i] ? labels[i] : Style_Label(item);

		if (selected)
		{
			char shown[96];

			/* optech2: a lit, outlined row, a prompt and a blinking cursor */
			Draw_FillColor(x + line, top, width - 2 * line, row_height, style_bar);
			Style_Outline(x + line, top, width - 2 * line, row_height, line, style_edge);
			Style_Text(x + padding / 3, text_y, scale, style_header, ">");
			Com_sprintf(shown, sizeof(shown), "%s%s", label,
				(!dimmed && (item->type != MTYPE_FIELD) && ((cls.realtime / 400) & 1)) ? "_" : "");
			Style_Text(x + padding, text_y, scale, text_color, shown);
		}
		else
		{
			Style_Text(x + padding, text_y, scale, text_color, label);
		}

		switch (item->type)
		{
			case MTYPE_SPINCONTROL:
			case MTYPE_LIST:
			{
				char value[96], shown[104];

				Style_ChoiceValue((const menulist_s *)item, value, sizeof(value));
				Com_sprintf(shown, sizeof(shown), (selected && !dimmed) ? "[ %s ]" : "%s", value);
				Style_Text(right - Style_TextWidth(scale, shown), text_y, scale, value_color, shown);
				break;
			}

			case MTYPE_SLIDER:
			{
				const menuslider_s *slider = (const menuslider_s *)item;
				float value = slider->cvar ? Cvar_VariableValue(slider->cvar) : 0;
				float range = slider->maxvalue - slider->minvalue;
				float fraction;
				int bar_x, bar_width, bar_height = (int)(6 * scale), segment;
				int segment_gap = Q_max(1, (int)(2 * scale)), segment_width, lit;
				char text[32];

				if (slider->abs && (value < 0))
				{
					value = -value;
				}

				fraction = (range != 0) ? Q_clamp((value - slider->minvalue) / range, 0.0f, 1.0f) : 0;
				Style_SliderBar(scale, right, &bar_x, &bar_width);
				segment_width = (bar_width - (STYLE_SLIDER_SEGMENTS - 1) * segment_gap) / STYLE_SLIDER_SEGMENTS;
				lit = (int)(fraction * STYLE_SLIDER_SEGMENTS + 0.5f);

				/* optech2: a row of blocks, lit up to the value */
				for (segment = 0; segment < STYLE_SLIDER_SEGMENTS; segment++)
				{
					const float *color = (segment < lit) ? (dimmed ? style_slider_dim : style_slider_fill) : style_slider_back;

					Draw_FillColor(bar_x + segment * (segment_width + segment_gap), top + (row_height - bar_height) / 2,
						segment_width, bar_height, color);
				}

				Com_sprintf(text, sizeof(text), slider->printformat ? slider->printformat : "%.1f", value);
				Style_Text(right - Style_TextWidth(scale, text), text_y, scale, value_color, text);
				break;
			}

			case MTYPE_FIELD:
			{
				const menufield_s *field = (const menufield_s *)item;
				int field_width = (int)((field->visible_length + 1) * Draw_CharAdvance() * scale);
				char text[96];

				Draw_FillColor(right - field_width - (int)(2 * scale), top + (int)scale, field_width + (int)(4 * scale),
					row_height - 2 * (int)scale, style_field_back);
				Style_Outline(right - field_width - (int)(2 * scale), top + (int)scale, field_width + (int)(4 * scale),
					row_height - 2 * (int)scale, line, selected ? style_edge : style_line);
				Com_sprintf(text, sizeof(text), "%s%s", field->buffer,
					(selected && ((cls.realtime / 250) & 1)) ? "_" : "");
				Style_Text(right - field_width, text_y, scale, style_value, text);
				break;
			}

			case MTYPE_ACTION:
				if (item->ownerdraw)
				{
					/* optech2: its own value (a key binding) in the value column */
					style_value_right = right;
					style_value_y = text_y;
					style_value_scale = scale;
					item->ownerdraw(item);
				}
				else if (item->flags & QMF_SUBMENU)
				{
					Style_Text(right - Style_TextWidth(scale, "->"), text_y, scale, style_header, "->");
				}

				break;
		}
	}

	/* optech2: the status line: the selected item's, else the menu's */
	selected_item = Menu_ItemAtCursor(menu);

	if (selected_item && selected_item->statusbarfunc)
	{
		selected_item->statusbarfunc((void *)selected_item);
		status = menu->statusbar;
	}
	else if (selected_item && selected_item->statusbar)
	{
		status = selected_item->statusbar;
	}
	else
	{
		status = menu->statusbar;
	}

	if (info_box)
	{
		Style_DrawInfo(x + width + gap, area_top, info_width, Q_max(panel_height, (int)(140 * scale)), scale,
			(selected_item && (selected_item->type != MTYPE_SEPARATOR)) ? selected_item : NULL, status);
	}
	else if (status && status[0])
	{
		Style_Text(x + (width - Style_TextWidth(scale, status)) / 2,
			panel_top + content_height + padding / 2 + text_offset, scale, style_status, status);
	}

	/* optech2: the pointer, while the mouse is in use */
	if (style_pointer_shown)
	{
		static const float pointer_edge[4] = {0.0f, 0.0f, 0.0f, 1.0f};
		static const float pointer_fill[4] = {0.200f, 0.710f, 0.788f, 1.0f};
		int size = (int)(6 * menu_scale);

		Draw_FillColor((int)style_pointer_x - 1, (int)style_pointer_y - 1, size + 2, size + 2, pointer_edge);
		Draw_FillColor((int)style_pointer_x, (int)style_pointer_y, size, size, pointer_fill);
	}

	style_title[0] = '\0';
	Draw_SetFont(0);
}

/* optech2: the row under the menu pointer, -1 if none */
static int
Style_RowAtPointer(const menuframework_s *menu)
{
	int i;

	if ((style_pointer_x < menu->style_x) || (style_pointer_x >= menu->style_x + menu->style_width))
	{
		return -1;
	}

	for (i = 0; i < menu->nitems; i++)
	{
		if (Style_Selectable((const menucommon_s *)menu->items[i]) && (menu->style_row_top[i] >= 0) &&
			(style_pointer_y >= menu->style_row_top[i]) &&
			(style_pointer_y < menu->style_row_top[i] + menu->style_row_height))
		{
			return i;
		}
	}

	return -1;
}

/*
 * optech2: the mouse on a styled menu. Returns true when it took the key
 * (*sound_name set to what to play, or NULL); for K_MOUSE2 and the wheel it
 * hands back the key to use instead in *replacement.
 */
qboolean
Menu_StyledMouse(menuframework_s *menu, int key, int *replacement, const char **sound_name)
{
	*sound_name = NULL;
	*replacement = key;

	if (!Menu_Styled())
	{
		return false;
	}

	switch (key)
	{
		case K_MOUSE2:
			*replacement = K_ESCAPE;
			return false;

		case K_MWHEELUP:
			*replacement = K_UPARROW;
			return false;

		case K_MWHEELDOWN:
			*replacement = K_DOWNARROW;
			return false;

		case K_MOUSE3:
		case K_MOUSE4:
		case K_MOUSE5:
			return true;

		case K_MOUSE1:
		{
			int row = Style_RowAtPointer(menu);
			menucommon_s *item;

			/* optech2: a tab in the top bar */
			if ((style_pointer_y < style_topbar_height) && menu->style_tab)
			{
				int tab;

				for (tab = 0; tab < style_tab_count; tab++)
				{
					if ((style_pointer_x >= style_tab_left[tab]) && (style_pointer_x < style_tab_right[tab]))
					{
						menu->style_tab(menu, tab);
						*sound_name = menu_move_sound;
						return true;
					}
				}

				return true;
			}

			if (row < 0)
			{
				return true;
			}

			menu->cursor = row;
			item = (menucommon_s *)menu->items[row];

			/* optech2: a spin control steps (and wraps); a list box is selected as ENTER */
			if (item->type == MTYPE_SPINCONTROL)
			{
				menulist_s *list = (menulist_s *)item;

				if (!Menu_SlideItem(menu, 1) && list->itemnames && list->itemnames[0])
				{
					list->curvalue = 0; /* optech2: wrap to the first option */

					if (item->callback)
					{
						item->callback(item);
					}
				}

				*sound_name = menu_move_sound;
				return true;
			}

			if (item->type == MTYPE_SLIDER)
			{
				menuslider_s *slider = (menuslider_s *)item;
				int right = menu->style_x + menu->style_width - (int)(STYLE_PADDING_UNITS * menu->style_scale);
				int bar_x, bar_width;
				float step = slider->slidestep ? slider->slidestep : 0.1f;
				float fraction, value;

				Style_SliderBar(menu->style_scale, right, &bar_x, &bar_width);
				fraction = (style_pointer_x - bar_x) / (float)bar_width;

				if (!slider->cvar || (fraction < -0.05f) || (fraction > 1.05f))
				{
					return true; /* optech2: on the label: nothing */
				}

				value = slider->minvalue + Q_clamp(fraction, 0.0f, 1.0f) * (slider->maxvalue - slider->minvalue);
				value = slider->minvalue + step * (int)((value - slider->minvalue) / step + 0.5f);
				value = Q_clamp(value, slider->minvalue, slider->maxvalue);

				if (slider->abs && (Cvar_VariableValue(slider->cvar) < 0))
				{
					value = -value;
				}

				Cvar_SetValue(slider->cvar, value);

				if (item->callback)
				{
					item->callback(item);
				}

				*sound_name = menu_move_sound;
				return true;
			}

			if (item->type == MTYPE_FIELD)
			{
				return true; /* optech2: selected, ready to type */
			}

			*replacement = K_ENTER;
			return false;
		}

		default:
			style_pointer_shown = false; /* optech2: keyboard or gamepad: the pointer goes */
			return false;
	}
}

/* optech2: the mouse moved while a menu is open (input/sdl2.c, sdl3.c) */
void
Menu_MouseMove(float dx, float dy)
{
	if (!style_pointer_shown)
	{
		style_pointer_shown = true;

		if ((style_pointer_x <= 0) && (style_pointer_y <= 0))
		{
			style_pointer_x = viddef.width / 2.0f;
			style_pointer_y = viddef.height / 2.0f;
		}
	}

	style_pointer_x = Q_clamp(style_pointer_x + dx, 0.0f, (float)(viddef.width - 1));
	style_pointer_y = Q_clamp(style_pointer_y + dy, 0.0f, (float)(viddef.height - 1));
	style_pointer_moved = true;
}

/* optech2: puts the pointer at x, y (pixels), as if the mouse moved there */
void
Menu_SetPointer(float x, float y)
{
	style_pointer_shown = true;
	style_pointer_x = x;
	style_pointer_y = y;
	style_pointer_moved = true;
}
