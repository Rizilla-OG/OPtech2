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
 * optech2: the TrenchBroom loop. The game watches the .map file of the level
 * being played; when it's saved (in TrenchBroom or any editor), ericw-tools
 * compile it in the background (qbsp, vis, light, one process after another)
 * into the user's game folder, and the level loads again with the player
 * back where they stood. Fast compiles by default; editor_compile full for
 * release quality.
 *
 * =======================================================================
 */

#include "map_loop.h"

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#endif

#include <sys/stat.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
void Com_Printf(const char *fmt, ...);
void Cmd_AddCommand(const char *cmd_name, void (*function)(void));
void Cmd_RemoveCommand(const char *cmd_name);
int Cmd_Argc(void);
char *Cmd_Argv(int arg);
void Cbuf_AddText(const char *text);
const char *Cvar_VariableString(const char *var_name);
void *Cvar_Get(const char *var_name, const char *value, int flags);
float Cvar_VariableValue(const char *var_name);
const char *FS_Gamedir(void);
const char *FS_NextPath(const char *prevPath);
void FS_CreatePath(const char *path);
unsigned CM_MapChecksum(void);
int MapLoop_PlayerView(float *origin, float *angles); /* cl_view.c */
extern char datadir[];
}

namespace
{
	const int cvar_archive = 1; /* CVAR_ARCHIVE */

	/* the steps of a compile */
	enum Step { STEP_IDLE, STEP_QBSP, STEP_VIS, STEP_LIGHT };
	const char *step_names[] = {"", "qbsp", "vis", "light"};

	std::string watched_map; /* the level whose source is watched ("" none) */
	std::string source_path; /* its .map file ("" none found) */
	long long source_time; /* the source's last change seen (ns) */
	double next_check; /* seconds: when to look at the file again */

	Step step = STEP_IDLE;
	bool full_compile; /* this compile: vis and light at release quality */
	bool compile_again; /* the source changed during a compile */
	double step_started, compile_started;
	std::string work_bsp, log_path;
	char status_line[256] = "";

#ifdef USE_SDL3
	SDL_Process *running;
#endif

	/* after the compiled level loads: put the player back */
	bool restore_pending;
	unsigned restore_old_checksum;
	double restore_loaded_at; /* when the new level turned up (0: not yet) */
	float restore_origin[3], restore_angles[3];

	double Seconds(void)
	{
#ifdef USE_SDL3
		return (double)SDL_GetTicksNS() / 1.0e9;
#else
		return 0;
#endif
	}

	bool FileExists(const std::string &path)
	{
		FILE *file = fopen(path.c_str(), "rb");

		if (file)
		{
			fclose(file);
		}

		return file != nullptr;
	}

	long long FileTime(const std::string &path)
	{
#ifdef USE_SDL3
		SDL_PathInfo info;

		if (!path.empty() && SDL_GetPathInfo(path.c_str(), &info))
		{
			return (long long)info.modify_time;
		}
#else
		struct stat info;

		if (!path.empty() && stat(path.c_str(), &info) == 0)
		{
			return (long long)info.st_mtime * 1000000000LL; /* whole seconds */
		}
#endif
		return 0;
	}

	bool CopyFile(const std::string &from, const std::string &to)
	{
		FILE *in = fopen(from.c_str(), "rb");

		if (!in)
		{
			return false;
		}

		FILE *out = fopen(to.c_str(), "wb");

		if (!out)
		{
			fclose(in);
			return false;
		}

		std::vector<char> buffer(1 << 16);
		size_t got;
		bool ok = true;

		while ((got = fread(buffer.data(), 1, buffer.size(), in)) > 0)
		{
			ok = ok && fwrite(buffer.data(), 1, got, out) == got;
		}

		fclose(in);
		ok = (fclose(out) == 0) && ok;
		return ok;
	}

	/* the remembered sources: "<map> <path>" lines in the user's game folder */
	std::string SourcesFile(void)
	{
		return std::string(FS_Gamedir()) + "/editor_sources.txt";
	}

	std::string RememberedSource(const std::string &map)
	{
		FILE *file = fopen(SourcesFile().c_str(), "r");
		char line[1024];
		std::string found;

		if (!file)
		{
			return found;
		}

		while (fgets(line, sizeof(line), file))
		{
			std::string text = line;

			while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
			{
				text.pop_back();
			}

			size_t space = text.find(' ');

			if (space != std::string::npos && text.compare(0, space, map) == 0 && space == map.size())
			{
				found = text.substr(space + 1);
			}
		}

		fclose(file);
		return found;
	}

	void RememberSource(const std::string &map, const std::string &path)
	{
		std::vector<std::string> lines;
		FILE *file = fopen(SourcesFile().c_str(), "r");
		char line[1024];

		if (file)
		{
			while (fgets(line, sizeof(line), file))
			{
				std::string text = line;

				while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
				{
					text.pop_back();
				}

				if (!text.empty() && text.compare(0, map.size() + 1, map + " ") != 0)
				{
					lines.push_back(text);
				}
			}

			fclose(file);
		}

		lines.push_back(map + " " + path);
		file = fopen(SourcesFile().c_str(), "w");

		if (file)
		{
			for (const std::string &text : lines)
			{
				fprintf(file, "%s\n", text.c_str());
			}

			fclose(file);
		}
	}

	/* the level's .map: remembered, else maps/<map>.map or mapsrc/<map>.map
	   in a game folder (the user's first, then the data's) */
	std::string FindSource(const std::string &map)
	{
		std::string remembered = RememberedSource(map);

		if (!remembered.empty() && FileExists(remembered))
		{
			return remembered;
		}

		for (const char *folder = FS_NextPath(nullptr); folder; folder = FS_NextPath(folder))
		{
			for (const char *sub : {"maps", "mapsrc"})
			{
				std::string path = std::string(folder) + "/" + sub + "/" + map + ".map";

				if (FileExists(path))
				{
					return path;
				}
			}
		}

		return "";
	}

	/* ericw-tools: editor_tools, else beside the executable, else the source
	   tree's build/tools/ericw-tools (from tools/get_ericw_tools.py) */
	std::string ToolPath(const char *tool)
	{
#ifdef _WIN32
		const std::string program = std::string(tool) + ".exe";
#else
		const std::string program = tool;
#endif
		std::vector<std::string> folders;
		const char *setting = Cvar_VariableString("editor_tools");

		if (setting && setting[0])
		{
			folders.push_back(setting);
		}

#ifdef USE_SDL3
		const char *base = SDL_GetBasePath();

		if (base)
		{
			folders.push_back(std::string(base) + "ericw-tools");
			folders.push_back(std::string(base) + "../tools/ericw-tools");
		}
#endif

		for (const std::string &folder : folders)
		{
			std::string path = folder + "/" + program;

			if (FileExists(path))
			{
				return path;
			}
		}

		return "";
	}

	std::string GameFolder(const std::string &game)
	{
		return std::string(datadir) + "/" + game;
	}

	void SetStatus(const char *text)
	{
		snprintf(status_line, sizeof(status_line), "%s", text);
		Com_Printf("TrenchBroom loop: %s\n", text);
	}

	void StopRunning(void)
	{
#ifdef USE_SDL3
		if (running)
		{
			SDL_KillProcess(running, true);
			SDL_DestroyProcess(running);
			running = nullptr;
		}
#endif
		step = STEP_IDLE;
	}

	/* one tool, in the background, its output appended to the log */
	bool StartStep(Step next)
	{
		const std::string tool = ToolPath(step_names[next]);

		if (tool.empty())
		{
			SetStatus("ericw-tools not found: set editor_tools to their folder");
			step = STEP_IDLE;
			return false;
		}

		const char *game = Cvar_VariableString("game");
		const std::string base_folder = GameFolder("baseq2");
		std::string game_folder = (game && game[0]) ? GameFolder(game) : base_folder;

		if (FileTime(game_folder) == 0)
		{
			game_folder = base_folder; /* a mod only in the user's folder: its textures come from the base game */
		}
		std::vector<std::string> arguments = {tool};

		if (next == STEP_QBSP)
		{
			arguments.insert(arguments.end(), {"-qbism", "-subdivide", "240"});
		}
		else if (next == STEP_VIS && !full_compile)
		{
			arguments.push_back("-fast");
		}
		else if (next == STEP_LIGHT && full_compile)
		{
			arguments.push_back("-extra");
		}

		arguments.insert(arguments.end(), {"-basedir", base_folder, "-gamedir", game_folder});

		if (next == STEP_QBSP)
		{
			arguments.push_back(source_path);
		}

		arguments.push_back(work_bsp);

#ifdef USE_SDL3
		std::vector<const char *> argv;

		for (const std::string &argument : arguments)
		{
			argv.push_back(argument.c_str());
		}

		argv.push_back(nullptr);

		SDL_IOStream *log = SDL_IOFromFile(log_path.c_str(), "ab");
		SDL_PropertiesID properties = SDL_CreateProperties();

		SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)argv.data());
		SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);

		if (log)
		{
			SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_REDIRECT);
			SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_POINTER, log);
			SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
		}
		else
		{
			SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
		}

		running = SDL_CreateProcessWithProperties(properties);
		SDL_DestroyProperties(properties);

		if (log)
		{
			SDL_CloseIO(log); /* the process has its own copy */
		}

		if (!running)
		{
			char text[256];

			snprintf(text, sizeof(text), "couldn't start %s: %s", step_names[next], SDL_GetError());
			SetStatus(text);
			step = STEP_IDLE;
			return false;
		}

		step = next;
		step_started = Seconds();
		snprintf(status_line, sizeof(status_line), "compiling: %s...", step_names[next]);
		return true;
#else
		SetStatus("needs an SDL 3 build");
		return false;
#endif
	}

	void StartCompile(bool full)
	{
		if (watched_map.empty() || source_path.empty())
		{
			SetStatus("no .map for this level (editor_source <path to .map>)");
			return;
		}

		if (step != STEP_IDLE)
		{
			compile_again = true; /* after this one */
			return;
		}

		const std::string folder = std::string(FS_Gamedir()) + "/maps/compile/";

		FS_CreatePath(folder.c_str());
		work_bsp = folder + watched_map + ".bsp";
		log_path = folder + watched_map + ".log";
		remove(work_bsp.c_str());
		remove(log_path.c_str());
		full_compile = full;
		compile_again = false;
		compile_started = Seconds();
		Com_Printf("TrenchBroom loop: %s compile of %s\n", full ? "full" : "fast", source_path.c_str());
		StartStep(STEP_QBSP);
	}

	/* the compile is done: the map goes to the user's game folder and the
	   level loads again, the player put back afterwards */
	void FinishCompile(void)
	{
		const std::string target = std::string(FS_Gamedir()) + "/maps/" + watched_map + ".bsp";
		char text[256];

		if (!CopyFile(work_bsp, target))
		{
			snprintf(text, sizeof(text), "couldn't write %s", target.c_str());
			SetStatus(text);
			return;
		}

		snprintf(text, sizeof(text), "%s compile done in %.2f s, reloading", full_compile ? "full" : "fast",
			Seconds() - compile_started);
		SetStatus(text);

		restore_pending = MapLoop_PlayerView(restore_origin, restore_angles) != 0;
		restore_loaded_at = 0;
		restore_old_checksum = CM_MapChecksum();

		const std::string flush = Cvar_VariableString("flushmap");

		Cbuf_AddText(("set flushmap 1\nmap " + watched_map + "\nset flushmap \"" + flush + "\"\n").c_str());
	}

	/* a running tool: done yet? */
	void PollStep(void)
	{
#ifdef USE_SDL3
		int exit_code = 0;

		if (!running || !SDL_WaitProcess(running, false, &exit_code))
		{
			return;
		}

		SDL_DestroyProcess(running);
		running = nullptr;

		if (exit_code != 0)
		{
			char text[512];

			snprintf(text, sizeof(text), "%s failed (exit %d), see %s", step_names[step], exit_code, log_path.c_str());
			SetStatus(text);
			step = STEP_IDLE;
			return;
		}

		if (step == STEP_QBSP)
		{
			StartStep(STEP_VIS);
		}
		else if (step == STEP_VIS)
		{
			StartStep(STEP_LIGHT);
		}
		else
		{
			step = STEP_IDLE;

			if (compile_again)
			{
				StartCompile(full_compile); /* saved again meanwhile: that one counts */
			}
			else
			{
				FinishCompile();
			}
		}
#endif
	}

	/* the level changed: watch its source */
	void LevelCheck(void)
	{
		const char *map = Cvar_VariableString("mapname");
		const std::string current = map ? map : "";

		if (current == watched_map)
		{
			return;
		}

		watched_map = current;
		source_path = current.empty() ? "" : FindSource(current);
		source_time = FileTime(source_path);

		if (!source_path.empty())
		{
			snprintf(status_line, sizeof(status_line), "watching %s", source_path.c_str());
		}
		else
		{
			status_line[0] = '\0';
		}
	}

	void SourceCommand(void)
	{
		LevelCheck();

		if (Cmd_Argc() < 2)
		{
			Com_Printf("editor_source <path to .map>: the source of %s, compiled when it's saved\n",
				watched_map.empty() ? "the level" : watched_map.c_str());
			Com_Printf("now: %s\n", source_path.empty() ? "none" : source_path.c_str());
			return;
		}

		if (watched_map.empty())
		{
			Com_Printf("editor_source: load a level first\n");
			return;
		}

		std::string path = Cmd_Argv(1);

		if (!FileExists(path))
		{
			Com_Printf("editor_source: no file %s\n", path.c_str());
			return;
		}

		RememberSource(watched_map, path);
		source_path = path;
		source_time = FileTime(path);
		snprintf(status_line, sizeof(status_line), "watching %s", path.c_str());
		Com_Printf("TrenchBroom loop: watching %s for %s\n", path.c_str(), watched_map.c_str());
	}

	void CompileCommand(void)
	{
		LevelCheck();
		StartCompile(Cmd_Argc() >= 2 && strcmp(Cmd_Argv(1), "full") == 0);
	}
} // namespace

extern "C" void
MapLoop_Init(void)
{
	Cvar_Get("editor_watch", "1", cvar_archive);
	Cvar_Get("editor_tools", "", cvar_archive);
	Cmd_AddCommand("editor_source", SourceCommand);
	Cmd_AddCommand("editor_compile", CompileCommand);
}

extern "C" void
MapLoop_Shutdown(void)
{
	StopRunning();
	Cmd_RemoveCommand("editor_source");
	Cmd_RemoveCommand("editor_compile");
}

extern "C" void
MapLoop_Frame(void)
{
	const double now = Seconds();

	if (step != STEP_IDLE)
	{
		PollStep();
	}

	/* the compiled level loaded: the player goes back where they stood */
	if (restore_pending && CM_MapChecksum() != restore_old_checksum)
	{
		float origin[3], angles[3];

		if (restore_loaded_at == 0)
		{
			restore_loaded_at = now; /* the client joins a moment later */
		}

		if (now - restore_loaded_at > 1.0 && MapLoop_PlayerView(origin, angles))
		{
			char text[160];

			snprintf(text, sizeof(text), "teleport %.0f %.0f %.0f %.0f %.0f 0\n", restore_origin[0], restore_origin[1],
				restore_origin[2], restore_angles[0], restore_angles[1]);
			Cbuf_AddText(text);
			restore_pending = false;

			std::string line = status_line;
			const size_t reloading = line.find("reloading");

			if (reloading != std::string::npos)
			{
				snprintf(status_line, sizeof(status_line), "%sreloaded", line.substr(0, reloading).c_str());
			}
		}
	}

	if (now < next_check)
	{
		return;
	}

	next_check = now + 0.5;
	LevelCheck();

	if (source_path.empty() || Cvar_VariableValue("editor_watch") == 0)
	{
		return;
	}

	const long long time = FileTime(source_path);

	if (time != 0 && time != source_time)
	{
		source_time = time;
		StartCompile(false);
	}
}

extern "C" const char *
MapLoop_Status(void)
{
	return status_line;
}

extern "C" const char *
MapLoop_Source(void)
{
	return source_path.c_str();
}

extern "C" int
MapLoop_Compiling(void)
{
	return step != STEP_IDLE;
}
