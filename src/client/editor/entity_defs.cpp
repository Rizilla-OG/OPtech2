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
 * optech2: the FGD reader for the editor's entity definitions (see
 * entity_defs.h). FGD in short:
 *
 *   @include "other.fgd"
 *   @baseclass = Targetable [ targetname(target_source) : "Name" ]
 *   @PointClass base(Targetable) size(-16 -16 -24, 16 16 32) color(255 0 0)
 *       = monster_soldier : "Soldier" [
 *       spawnflags(flags) = [ 1 : "Ambush" : 0 ]
 *       sounds(choices) : "Sound" : 0 = [ 0 : "Quiet" 1 : "Loud" ]
 *       health(integer) : "Health" : 20 : "How much it takes"
 *   ]
 *
 * Strings may be joined with + over several lines. Class settings the
 * editor doesn't use (model, studio, iconsprite, ...) are skipped.
 *
 * =======================================================================
 */

#include "entity_defs.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>

extern "C" {
void Com_Printf(const char *fmt, ...);
void Com_DPrintf(const char *fmt, ...);
int FS_LoadFile(const char *path, void **buffer);
void FS_FreeFile(void *buffer);
const char *FS_Gamedir(void);

/* common/filesystem.c's file list (strlist_t in shared.h) */
typedef struct
{
	char **data;
	int num;
	int cap; /* cppcheck-suppress unusedStructMember ; matches shared.h's layout */
} editor_strlist_t;
editor_strlist_t FS_ListFiles2(const char *findname, unsigned musthave, unsigned canthave);
void StrList_Free(editor_strlist_t *list);
}

namespace entity_defs
{
	namespace
	{
		std::map<std::string, Class> classes; /* as read, by lower-case name */
		std::map<std::string, Class> resolved; /* with their bases merged in */
		std::vector<const Class *> sorted_classes;
		int file_count;
		std::string loaded_for; /* the game folder they were read for */

		std::string Lower(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(),
				[](unsigned char c) { return (char)tolower(c); });
			return text;
		}

		/* ---- reading the text ---- */

		struct Token
		{
			enum { END, WORD, STRING, PUNCT } kind = END;
			std::string text;
		};

		class Reader
		{
		public:
			Reader(const char *text, size_t size, const std::string &name) : file(name), at(text), end(text + size) {}

			Token Peek(void)
			{
				const char *saved = at;
				Token token = Next();
				at = saved;
				return token;
			}

			Token Next(void)
			{
				Token token;

				SkipSpace();

				if (at >= end)
				{
					return token;
				}

				if (*at == '"')
				{
					token.kind = Token::STRING;
					token.text = ReadString();

					/* "joined" + "strings" */
					for (;;)
					{
						const char *saved = at;

						SkipSpace();

						if (at < end && *at == '+')
						{
							at++;
							SkipSpace();

							if (at < end && *at == '"')
							{
								token.text += ReadString();
								continue;
							}
						}

						at = saved;
						break;
					}

					return token;
				}

				if (strchr("@=:[](),{}", *at))
				{
					token.kind = Token::PUNCT;
					token.text.assign(at, 1);
					at++;
					return token;
				}

				token.kind = Token::WORD;

				while (at < end && !isspace((unsigned char)*at) && !strchr("@=:[](),{}\"", *at))
				{
					token.text += *at++;
				}

				return token;
			}

			bool Accept(const char *punct)
			{
				Token token = Peek();

				if (token.kind == Token::PUNCT && token.text == punct)
				{
					Next();
					return true;
				}

				return false;
			}

			/* skips a ( ... ) or [ ... ] or { ... } with what's nested in it */
			void SkipGroup(const char *open, const char *close)
			{
				int depth = 0;

				for (;;)
				{
					Token token = Next();

					if (token.kind == Token::END)
					{
						return;
					}

					if (token.kind == Token::PUNCT && token.text == open)
					{
						depth++;
					}
					else if (token.kind == Token::PUNCT && token.text == close && --depth <= 0)
					{
						return;
					}
				}
			}

			const std::string file;

		private:
			const char *at, *end;

			void SkipSpace(void)
			{
				for (;;)
				{
					while (at < end && isspace((unsigned char)*at))
					{
						at++;
					}

					if (at + 1 < end && at[0] == '/' && at[1] == '/')
					{
						while (at < end && *at != '\n')
						{
							at++;
						}

						continue;
					}

					break;
				}
			}

			std::string ReadString(void)
			{
				std::string text;

				at++; /* the opening quote */

				while (at < end && *at != '"')
				{
					text += *at++;
				}

				if (at < end)
				{
					at++;
				}

				return text;
			}
		};

		KeyType TypeFromName(const std::string &type)
		{
			const std::string name = Lower(type);

			if (name == "integer") return KEY_INTEGER;
			if (name == "float") return KEY_FLOAT;
			if (name == "choices") return KEY_CHOICES;
			if (name == "flags") return KEY_FLAGS;
			if (name == "color" || name == "color1") return KEY_COLOR;
			if (name == "color255") return KEY_COLOR255;
			if (name == "vector") return KEY_VECTOR;
			if (name == "target_destination") return KEY_TARGET;
			if (name == "target_source") return KEY_TARGETNAME;
			return KEY_TEXT;
		}

		/* "-16 -16 -24, 16 16 32" or "16" (a cube) */
		void ReadSize(Reader &reader, Class &entity_class)
		{
			std::vector<float> numbers;

			reader.Next(); /* ( */

			for (;;)
			{
				Token token = reader.Next();

				if (token.kind == Token::END || (token.kind == Token::PUNCT && token.text == ")"))
				{
					break;
				}

				if (token.kind == Token::WORD)
				{
					numbers.push_back((float)atof(token.text.c_str()));
				}
			}

			if (numbers.size() == 6)
			{
				for (int n = 0; n < 3; n++)
				{
					entity_class.mins[n] = numbers[n];
					entity_class.maxs[n] = numbers[n + 3];
				}

				entity_class.has_size = true;
			}
			else if (numbers.size() == 3)
			{
				for (int n = 0; n < 3; n++)
				{
					entity_class.mins[n] = -numbers[n] * 0.5f;
					entity_class.maxs[n] = numbers[n] * 0.5f;
				}

				entity_class.has_size = true;
			}
		}

		void ReadColor(Reader &reader, Class &entity_class)
		{
			std::vector<float> numbers;

			reader.Next(); /* ( */

			for (;;)
			{
				Token token = reader.Next();

				if (token.kind == Token::END || (token.kind == Token::PUNCT && token.text == ")"))
				{
					break;
				}

				if (token.kind == Token::WORD)
				{
					numbers.push_back((float)atof(token.text.c_str()));
				}
			}

			if (numbers.size() == 3)
			{
				/* 0-255 in FGDs; some write 0-1 */
				const float scale = (numbers[0] > 1 || numbers[1] > 1 || numbers[2] > 1) ? 1.0f / 255.0f : 1.0f;

				for (int n = 0; n < 3; n++)
				{
					entity_class.color[n] = numbers[n] * scale;
				}

				entity_class.has_color = true;
			}
		}

		/* name(type) [readonly] [: "label"] [: default] [: "help"] [= [ ... ]] */
		bool ReadKey(Reader &reader, Key &key)
		{
			Token name = reader.Next();

			if (name.kind != Token::WORD || !reader.Accept("("))
			{
				return false;
			}

			key.name = name.text;
			key.type_name = reader.Next().text;
			key.type = TypeFromName(key.type_name);
			reader.Accept(")");

			/* modifiers some FGDs have */
			while (reader.Peek().kind == Token::WORD && Lower(reader.Peek().text) == "readonly")
			{
				reader.Next();
			}

			/* up to three ":"-separated parts, any of them may be empty */
			for (int part = 0; part < 3 && reader.Accept(":"); part++)
			{
				Token value = reader.Peek();

				if (value.kind == Token::PUNCT)
				{
					continue; /* empty */
				}

				reader.Next();

				if (part == 0)
				{
					key.label = value.text;
				}
				else if (part == 1)
				{
					key.default_value = value.text;
				}
				else
				{
					key.description = value.text;
				}
			}

			if (reader.Accept("="))
			{
				if (!reader.Accept("["))
				{
					return true;
				}

				for (;;)
				{
					Token value = reader.Next();

					if (value.kind == Token::END || (value.kind == Token::PUNCT && value.text == "]"))
					{
						break;
					}

					if (!reader.Accept(":"))
					{
						continue;
					}

					Token label = reader.Next();

					if (key.type == KEY_FLAGS)
					{
						Flag flag;

						flag.bit = atoi(value.text.c_str());
						flag.label = label.text;

						if (reader.Accept(":"))
						{
							flag.on_by_default = atoi(reader.Next().text.c_str()) != 0;

							if (reader.Accept(":"))
							{
								flag.description = reader.Next().text;
							}
						}

						key.flags.push_back(flag);
					}
					else
					{
						key.choices.push_back({value.text, label.text});

						if (reader.Accept(":"))
						{
							reader.Next(); /* help text for the choice */
						}
					}
				}

				/* a "choices" key in disguise ("integer" with a list) */
				if (key.type != KEY_FLAGS && !key.choices.empty())
				{
					key.type = KEY_CHOICES;
				}
			}

			return true;
		}

		void ReadFile(const std::string &path, int depth);

		void ReadClass(Reader &reader, const std::string &kind_word)
		{
			Class entity_class;
			const std::string kind = Lower(kind_word);

			entity_class.kind = (kind == "baseclass") ? Class::BASE : (kind == "solidclass") ? Class::SOLID : Class::POINT;
			entity_class.file = reader.file;

			/* settings before the "=" */
			for (;;)
			{
				Token token = reader.Peek();

				if (token.kind == Token::END || (token.kind == Token::PUNCT && token.text == "="))
				{
					break;
				}

				reader.Next();

				if (token.kind != Token::WORD)
				{
					continue;
				}

				const std::string setting = Lower(token.text);

				if (reader.Peek().kind != Token::PUNCT || reader.Peek().text != "(")
				{
					continue;
				}

				if (setting == "base")
				{
					reader.Next();

					for (;;)
					{
						Token base = reader.Next();

						if (base.kind == Token::END || (base.kind == Token::PUNCT && base.text == ")"))
						{
							break;
						}

						if (base.kind == Token::WORD)
						{
							entity_class.bases.push_back(base.text);
						}
					}
				}
				else if (setting == "size")
				{
					ReadSize(reader, entity_class);
				}
				else if (setting == "color")
				{
					ReadColor(reader, entity_class);
				}
				else
				{
					reader.SkipGroup("(", ")"); /* model, studio, iconsprite, ... */
				}
			}

			if (!reader.Accept("="))
			{
				return;
			}

			entity_class.name = reader.Next().text;

			if (reader.Accept(":"))
			{
				entity_class.description = reader.Next().text;
			}

			if (reader.Accept("["))
			{
				for (;;)
				{
					Token token = reader.Peek();

					if (token.kind == Token::END)
					{
						break;
					}

					if (token.kind == Token::PUNCT && token.text == "]")
					{
						reader.Next();
						break;
					}

					Key key;

					if (ReadKey(reader, key))
					{
						/* the same key twice: the later one wins */
						auto same = std::find_if(entity_class.keys.begin(), entity_class.keys.end(),
							[&key](const Key &other) { return other.name == key.name; });

						if (same != entity_class.keys.end())
						{
							*same = key;
						}
						else
						{
							entity_class.keys.push_back(key);
						}
					}
					else
					{
						reader.Next(); /* something this reader doesn't know; step over it */
					}
				}
			}

			if (!entity_class.name.empty())
			{
				classes[Lower(entity_class.name)] = entity_class;
			}
		}

		void ReadText(const char *text, size_t size, const std::string &path, int depth)
		{
			Reader reader(text, size, path);

			for (;;)
			{
				Token token = reader.Next();

				if (token.kind == Token::END)
				{
					break;
				}

				if (token.kind != Token::PUNCT || token.text != "@")
				{
					continue;
				}

				Token word = reader.Next();
				const std::string what = Lower(word.text);

				if (what == "include")
				{
					/* relative to the including file's folder */
					std::string name = reader.Next().text;
					size_t slash = path.rfind('/');

					ReadFile(((slash == std::string::npos) ? "" : path.substr(0, slash + 1)) + name, depth + 1);
				}
				else if (what == "baseclass" || what == "pointclass" || what == "solidclass")
				{
					ReadClass(reader, word.text);
				}
				else
				{
					/* @mapsize, @materialexclusion, @autovisgroup, ...: skipped */
					Token next = reader.Peek();

					if (next.kind == Token::PUNCT && next.text == "(")
					{
						reader.SkipGroup("(", ")");
					}
					else if (next.kind == Token::PUNCT && next.text == "[")
					{
						reader.SkipGroup("[", "]");
					}
				}
			}
		}

		void ReadFile(const std::string &path, int depth)
		{
			void *buffer = nullptr;
			int length;

			if (depth > 8)
			{
				return; /* includes going round in a circle */
			}

			length = FS_LoadFile(path.c_str(), &buffer);

			if (length <= 0 || !buffer)
			{
				Com_Printf("Entity definitions: can't read %s\n", path.c_str());
				return;
			}

			ReadText(static_cast<const char *>(buffer), (size_t)length, path, depth);
			FS_FreeFile(buffer);
			file_count++;
		}

		/* its keys, then its bases' (depth first, in order), each key once */
		void Merge(const Class &entity_class, Class &out, int depth)
		{
			for (const Key &key : entity_class.keys)
			{
				if (std::none_of(out.keys.begin(), out.keys.end(), [&key](const Key &other) { return other.name == key.name; }))
				{
					out.keys.push_back(key);
				}
				else if (key.type == KEY_FLAGS)
				{
					/* spawnflags from several bases add up */
					for (Key &other : out.keys)
					{
						if (other.name == key.name)
						{
							for (const Flag &flag : key.flags)
							{
								if (std::none_of(other.flags.begin(), other.flags.end(),
										[&flag](const Flag &f) { return f.bit == flag.bit; }))
								{
									other.flags.push_back(flag);
								}
							}
						}
					}
				}
			}

			if (depth > 16)
			{
				return;
			}

			for (const std::string &base_name : entity_class.bases)
			{
				auto base = classes.find(Lower(base_name));

				if (base == classes.end())
				{
					continue;
				}

				if (!out.has_size && base->second.has_size)
				{
					out.has_size = true;
					std::copy(std::begin(base->second.mins), std::end(base->second.mins), std::begin(out.mins));
					std::copy(std::begin(base->second.maxs), std::end(base->second.maxs), std::begin(out.maxs));
				}

				if (!out.has_color && base->second.has_color)
				{
					out.has_color = true;
					std::copy(std::begin(base->second.color), std::end(base->second.color), std::begin(out.color));
				}

				Merge(base->second, out, depth + 1);
			}
		}
	}

	namespace
	{
		/* fgd/<name>.fgd in every game folder and pack, the highest folder first */
		void FileListFgd(std::vector<std::string> &names)
		{
			const unsigned subdirectory = 0x08; /* SFF_SUBDIR */
			editor_strlist_t list = FS_ListFiles2("fgd/*.fgd", 0, subdirectory);

			for (int i = 0; i < list.num; i++)
			{
				names.emplace_back(list.data[i]);
			}

			StrList_Free(&list);
		}
	}

	void Load(void)
	{
		std::string game = FS_Gamedir() ? FS_Gamedir() : "";

		if (game == loaded_for && !classes.empty())
		{
			return;
		}

		classes.clear();
		resolved.clear();
		sorted_classes.clear();
		file_count = 0;
		loaded_for = game;

		std::vector<std::string> names;
		FileListFgd(names);

		/* lowest folder first: a class in a higher one replaces it */
		for (auto name = names.rbegin(); name != names.rend(); ++name)
		{
			ReadFile(*name, 0);
		}

		for (const auto &entry : classes)
		{
			if (entry.second.kind == Class::BASE)
			{
				continue;
			}

			Class merged = entry.second;

			merged.keys.clear();
			Merge(entry.second, merged, 0);
			resolved[entry.first] = merged;
		}

		std::transform(resolved.begin(), resolved.end(), std::back_inserter(sorted_classes),
			[](const std::pair<const std::string, Class> &entry) { return &entry.second; });

		Com_Printf("Entity definitions: %d classes from %d FGD file%s\n", (int)resolved.size(), file_count,
			(file_count == 1) ? "" : "s");
	}

	const Class *Find(const std::string &classname)
	{
		auto found = resolved.find(Lower(classname));

		return (found != resolved.end()) ? &found->second : nullptr;
	}

	const Key *FindKey(const Class *entity_class, const std::string &key)
	{
		if (!entity_class)
		{
			return nullptr;
		}

		auto found = std::find_if(entity_class->keys.begin(), entity_class->keys.end(),
			[&key](const Key &other) { return other.name == key; });

		return (found != entity_class->keys.end()) ? &*found : nullptr;
	}

	const std::vector<const Class *> &Classes(void)
	{
		return sorted_classes;
	}

	int FileCount(void)
	{
		return file_count;
	}

	int ClassCount(void)
	{
		return (int)resolved.size();
	}
}
