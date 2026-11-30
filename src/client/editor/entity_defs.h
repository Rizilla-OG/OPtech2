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
 * optech2: entity definitions for the editor, read from FGD files (the
 * format TrenchBroom and other map editors use): every fgd/<name>.fgd in
 * the game folders in play. They say which classes exist and, for each,
 * its keys: type (text, number, choices, flags, colour, target), label,
 * default and help text. C++ only (the editor's).
 *
 * =======================================================================
 */

#ifndef CLIENT_EDITOR_ENTITY_DEFS_H
#define CLIENT_EDITOR_ENTITY_DEFS_H

#include <string>
#include <vector>

namespace entity_defs
{
/* one choice of a "choices" key */
struct Choice
{
	std::string value;
	std::string label;
};

/* one bit of a "flags" key (spawnflags) */
struct Flag
{
	int bit = 0;
	std::string label;
	bool on_by_default = false;
	std::string description;
};

/* the kinds of keys, from the FGD's type names */
enum KeyType
{
	KEY_TEXT, /* string, and anything not known */
	KEY_INTEGER,
	KEY_FLOAT,
	KEY_CHOICES,
	KEY_FLAGS,
	KEY_COLOR, /* "color", "color1": three numbers 0 to 1 */
	KEY_COLOR255, /* "color255": three numbers 0 to 255 */
	KEY_VECTOR,
	KEY_TARGET, /* target_destination: another entity's targetname */
	KEY_TARGETNAME /* target_source: this entity's own name */
};

struct Key
{
	std::string name;
	KeyType type = KEY_TEXT;
	std::string type_name; /* as written in the file */
	std::string label;
	std::string default_value;
	std::string description;
	std::vector<Choice> choices;
	std::vector<Flag> flags;
};

struct Class
{
	std::string name;
	enum
	{
		POINT,
		SOLID,
		BASE
	} kind = POINT;
	std::string description;
	std::vector<std::string> bases;
	std::vector<Key> keys; /* its own, then (after Resolve) those of its bases */
	bool has_size = false;
	float mins[3] = {-8, -8, -8}, maxs[3] = {8, 8, 8};
	bool has_color = false;
	float color[3] = {1, 1, 1}; /* 0 to 1 */
	std::string file; /* the FGD it came from */
};

/* reads every fgd/<name>.fgd in the game folders (again, if the folders
   changed); a class in a folder higher up the stack replaces one lower */
void Load(void);

/* the class, with the keys of its bases merged in (its own win); NULL
   when no FGD has it */
const Class *Find(const std::string &classname);

/* a key of the class (or of its bases); NULL if none */
const Key *FindKey(const Class *entity_class, const std::string &key);

/* every point and solid class, sorted by name */
const std::vector<const Class *> &Classes(void);

/* how many FGD files and classes were read, for the editor's window */
int FileCount(void);
int ClassCount(void);
} // namespace entity_defs

#endif
