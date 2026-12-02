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
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * =======================================================================
 *
 * Platform independent initialization, main loop and frame handling.
 *
 * =======================================================================
 */

#include "header/common.h"
#include <setjmp.h>

cvar_t *developer;
cvar_t *modder;
cvar_t *timescale;
cvar_t *fixedtime;
cvar_t *cl_maxfps;
cvar_t *dedicated;

extern cvar_t *color_terminal;
extern cvar_t *logfile_active;
extern jmp_buf abortframe; /* an ERR_DROP occured, exit the entire frame */

#ifndef DEDICATED_ONLY
FILE *log_stats_file;
cvar_t *busywait;
cvar_t *cl_async;
cvar_t *cl_timedemo;
cvar_t *vid_maxfps;
cvar_t *vid_vrr; /* optech2: the display is FreeSync / G-Sync (variable refresh) */
cvar_t *vid_maxfps_background; /* optech2: frame rate while the window has no focus, 0: no limit */
qboolean frame_window_focused = true;
/* optech2: how long until the next render frame is due, for the pacer */
static long long frame_render_wait_us;
cvar_t *host_speeds;
cvar_t *cl_perf; /* optech2: performance overlay (cl_stats.c) */
cvar_t *log_stats;
cvar_t *showtrace;
#endif

// Forward declarations
#ifndef DEDICATED_ONLY
float GLimp_GetRefreshRate(void);
qboolean R_IsVSyncActive(void);
#endif

/* host_speeds times */
/* optech2: microseconds (were milliseconds, too coarse to measure) */
long long time_before_game;
long long time_after_game;
long long time_before_ref;
long long time_after_ref;

// Used in the network- and input paths.
int curtime;
qboolean sv_paused_at_load; /* optech2: set by SV_Loadgame_f, taken by the client when it connects */

#ifndef DEDICATED_ONLY
void Key_Init(void);
void Key_Shutdown(void);
void SCR_EndLoadingPlaque(void);
void SCR_BeginSplash(const char *then_command); /* optech2: the startup splash (cl_screen.c) */
#endif

// Is the game portable?
qboolean is_portable;

// Game given by user
char userGivenGame[MAX_QPATH];

// Game should quit next frame.
// Hack for the signal handlers.
qboolean quitnextframe;

#ifndef DEDICATED_ONLY
#ifdef SDL_CPUPauseInstruction
#define Sys_CpuPause() SDL_CPUPauseInstruction()
#else
static YQ2_ATTR_INLINE void
Sys_CpuPause(void)
{
#if defined(__GNUC__)
#if (__i386 || __x86_64__)
	asm volatile("pause");
#elif defined(__aarch64__) || (defined(__ARM_ARCH) && __ARM_ARCH >= 7) || defined(__ARM_ARCH_6K__)
	asm volatile("yield");
#elif defined(__powerpc__) || defined(__powerpc64__)
	asm volatile("or 27,27,27");
#elif defined(__riscv) && __riscv_xlen == 64
	asm volatile(".insn i 0x0F, 0, x0, x0, 0x010");
#endif
#elif defined(_MSC_VER)
#if defined(_M_IX86) || defined(_M_X64)
	_mm_pause();
#elif defined(_M_ARM) || defined(_M_ARM64)
	__yield();
#endif
#endif
}
#endif
#endif

static void Qcommon_Frame(int usec);

// ----

static void
Qcommon_Buildstring(void)
{
	int i;
	size_t verLen;
	const char *versionString;

	versionString = va(ENGINE_NAME " v%s (based on Yamagi Quake II Remaster %s)", OPTECH2_VERSION, YQ2VERSION);
	verLen = strlen(versionString);

	printf("\n%s\n", versionString);

	for (i = 0; i < verLen; ++i)
	{
		printf("=");
	}

	printf("\n");

#ifndef DEDICATED_ONLY
	printf("Client build options:\n");

#ifdef USE_CURL
	printf(" + cURL HTTP downloads\n");
#else
	printf(" - cURL HTTP downloads\n");
#endif

#ifdef USE_OPENAL
	printf(" + OpenAL audio\n");
#else
	printf(" - OpenAL audio\n");
#endif

#ifdef SYSTEMWIDE
	printf(" + Systemwide installation\n");
#else
	printf(" - Systemwide installation\n");
#endif

#ifdef AVMEDIADECODE
	printf(" + AVcodec decode\n");
#else
	printf(" - AVcodec decode\n");
#endif
#endif

#ifdef USE_XDG
	printf(" + XDG directory support\n");
#else
	printf(" - XDG directory support\n");
#endif

	printf("Platform: %s\n", YQ2OSTYPE);
	printf("Architecture: %s\n", YQ2ARCH);
}

#ifndef DEDICATED_ONLY
/* optech2: how much a nap overshoots here (microseconds), learned as it runs:
   the pacer sleeps until about this far before the frame, then spins. A
   fixed 2 ms spun up to 2 ms of every frame (about a third of a core at
   144 Hz); Linux naps overshoot far less. Starts careful, follows the worst
   recent overshoot and lets it fade slowly. */
static long long pacer_overshoot_us = 1500;

static long long
Qcommon_PacerMargin(void)
{
	const long long margin = pacer_overshoot_us + 100;

	return (margin < 150) ? 150 : (margin > 2000) ? 2000
												  : margin;
}

static void
Qcommon_PacerNap(long long nap_us)
{
	const long long before = Sys_Microseconds();
	long long over;

	Sys_Nanosleep((int)(nap_us * 1000));
	over = Sys_Microseconds() - before - nap_us;
	over = (over < 0) ? 0 : over;

	/* the worst one counts at once; a good run lowers it a little each time */
	if (over > pacer_overshoot_us)
	{
		pacer_overshoot_us = over;
	}
	else
	{
		pacer_overshoot_us -= (pacer_overshoot_us - over) / 64;
	}
}
#endif

static void
Qcommon_Mainloop(void)
{
	long long newtime;
	long long oldtime = Sys_Microseconds();
	/* optech2: engine clock in microseconds. It follows the real clock,
	   except with fixedtime set: then each pass moves it on exactly
	   fixedtime, so the game runs the same way every time (and as fast
	   as the machine can). curtime, delay and network timers use it. */
	long long engine_clock = (fixedtime->value > 0) ? 0 : oldtime;
	long long step;

	/* The mainloop. The legend. */
	while (1)
	{
#ifndef DEDICATED_ONLY
		if (!cl_timedemo->value)
		{
			/* optech2: the frame pacer. While the next render frame is
			   further away than a nap can overshoot (Qcommon_PacerMargin),
			   sleep (at most 1 ms at a time: the local server steps on its
			   own 1 ms clock); closer than that, spin for precision as before.
			   The old loop spun all the time, burning a CPU core even with a
			   frame cap. */
			const long long margin = Qcommon_PacerMargin();

			if (frame_render_wait_us > margin)
			{
				const long long nap = frame_render_wait_us - margin;

				Qcommon_PacerNap((nap > 1000) ? 1000 : nap);
			}
			// Throttle the game a little bit.
			else if (busywait->value)
			{
				long long spintime = Sys_Microseconds();

				while (1)
				{
					/* Give the CPU a hint that this is a very tight
					   spinloop. One PAUSE instruction each loop is
					   enough to reduce power consumption and head
					   dispersion a lot, it's 95°C against 67°C on
					   a Kaby Lake laptop. */
					Sys_CpuPause();

					if (Sys_Microseconds() - spintime >= 5)
					{
						break;
					}
				}
			}
			else
			{
				Sys_Nanosleep(5000);
			}
		}
#else
		Sys_Nanosleep(850000);
#endif

		newtime = Sys_Microseconds();
		step = (fixedtime->value > 0) ? (long long)fixedtime->value : (newtime - oldtime);
		engine_clock += step;

		// Save global time for network- and input code.
		curtime = (int)(engine_clock / 1000ll);

		Qcommon_Frame(step);
		oldtime = newtime;
	}
}

void
Qcommon_ExecConfigs(qboolean gameStartUp)
{
	Cbuf_AddText("exec default.cfg\n");
	/* optech2: our defaults after default.cfg: op2.cfg (was yq2.cfg, which a game
	   folder without op2.cfg still gets) */
	Cbuf_AddText((FS_LoadFile("op2.cfg", NULL) > 0) ? "exec op2.cfg\n" : "exec yq2.cfg\n");
	Cbuf_AddText("exec config.cfg\n");
	Cbuf_AddText("exec autoexec.cfg\n");

	if (gameStartUp)
	{
		/* Process cmd arguments only startup. */
		Cbuf_AddEarlyCommands(true);
	}

	Cbuf_Execute();
}

static qboolean
checkForHelp(int argc, char **argv)
{
	const char *helpArgs[] = {"--help", "-h", "-help", "-?", "/?"};
	const int numHelpArgs = ARRLEN(helpArgs);

	for (int i = 1; i < argc; ++i)
	{
		const char *arg = argv[i];

		for (int h = 0; h < numHelpArgs; ++h)
		{
			if (Q_stricmp(arg, helpArgs[h]) == 0)
			{
				printf(ENGINE_NAME " v%s (based on Yamagi Quake II Remaster %s)\n", OPTECH2_VERSION, YQ2VERSION);
				printf("Most interesting commandline arguments:\n");
				printf("-h or --help: Show this help\n");
				printf("-cfgdir <path>\n");
				printf("  set the name of your config directory\n");
				printf("-datadir <path>\n");
				printf("  set path to your Quake2 game data (the directory baseq2/ is in)\n");
				printf("-portable\n");
				printf("  Write (savegames, configs, ...) in the binary directory\n");
				printf("+exec <config>\n");
				printf("  execute the given config (mainly relevant for dedicated servers)\n");
				printf("+set <cvarname> <value>\n");
				printf("  Set the given cvar to the given value, e.g. +set vid_fullscreen 0\n");

				printf("\nSome interesting cvars:\n");
				printf("+set game <gamename>\n");
				printf("  start the given addon/mod, e.g. +set game xatrix\n");
#ifndef DEDICATED_ONLY
				printf("+set vid_fullscreen <0 or 1>\n");
				printf("  start game in windowed (0) or desktop fullscreen (1)\n");
				printf("  or classic fullscreen (2) mode\n");
				printf("+set r_mode <modenumber>\n");
				printf("  start game in resolution belonging to <modenumber>,\n");
				printf("  use -1 for custom resolutions:\n");
				printf("+set r_customwidth <size in pixels>\n");
				printf("+set r_customheight <size in pixels>\n");
				printf("  if r_mode is set to -1, these cvars allow you to specify the\n");
				printf("  width/height of your custom resolution\n");
				printf("+set vid_renderer <renderer>\n");
				printf("  Selects the render backend. Currently available:\n");
				printf("    'gl3'  (the OpenGL 3.2 renderer),\n");
				printf("    'vk'   (the Vulkan renderer)\n");
#endif // DEDICATED_ONLY
				printf("\nSee https://github.com/Rizilla-OG/OPtech2/wiki/Console-Variables\nfor every cvar\n"); /* optech2: our wiki */

				return true;
			}
		}
	}

	return false;
}

void
Qcommon_Init(int argc, char **argv)
{
	// Jump point used in emergency situations.
	if (YQ2_SETJMP(abortframe))
	{
		Sys_Error("Error during initialization");
	}

	if (checkForHelp(argc, argv))
	{
		// ok, --help or similar commandline option was given
		// and info was printed, exit the game now
		exit(1);
	}

	// Print the build and version string
	Qcommon_Buildstring();

	// Seed PRNG
	randk_seed();

	// Initialize zone malloc().
	Z_Init();

	// Start early subsystems.
	COM_InitArgv(argc, argv);
	Swap_Init();
	Cbuf_Init();
	Cmd_Init();
	Cvar_Init();

#ifndef DEDICATED_ONLY
	Key_Init();
#endif

	/* we need to add the early commands twice, because
	   a basedir or cddir needs to be set before execing
	   config files, but we want other parms to override
	   the settings of the config files */
	Cbuf_AddEarlyCommands(false);
	Cbuf_Execute();
	/* Set default maptype  */
	Cvar_Get("maptype", "0", CVAR_ARCHIVE);

	// remember the initial game name that might have been set on commandline
	{
		const cvar_t *gameCvar;
		const char *game = "";

		gameCvar = Cvar_Get("game", "", CVAR_LATCH | CVAR_SERVERINFO);

		if (gameCvar->string && gameCvar->string[0])
		{
			game = gameCvar->string;
		}

		Q_strlcpy(userGivenGame, game, sizeof(userGivenGame));
	}

	// The filesystems needs to be initialized after the cvars.
	FS_InitFilesystem();
	Mat_Init(); /* optech2: surface materials */
	Mod_AliasesInit();
	CM_ModInit();

	// Add and execute configuration files.
	Qcommon_ExecConfigs(true);

	// optech2: crash reports (crashtest command)
	Crash_Init();

	// Zone malloc statistics.
	Cmd_AddCommand("z_stats", Z_Stats_f);

	// cvars

	cl_maxfps = Cvar_Get("cl_maxfps", "-1", CVAR_ARCHIVE);

	developer = Cvar_Get("developer", "0", 0);
	fixedtime = Cvar_Get("fixedtime", "0", 0);

	color_terminal = Cvar_Get("colorterminal", "1", CVAR_ARCHIVE);
	logfile_active = Cvar_Get("logfile", "1", CVAR_ARCHIVE);
	modder = Cvar_Get("modder", "0", 0);
	timescale = Cvar_Get("timescale", "1", 0);

	const char *s;
	s = va("%s %s %s %s", YQ2VERSION, YQ2ARCH, BUILD_DATE, YQ2OSTYPE);
	Cvar_Get("version", s, CVAR_SERVERINFO | CVAR_NOSET);

#ifndef DEDICATED_ONLY
	busywait = Cvar_Get("busywait", "1", CVAR_ARCHIVE);
	cl_async = Cvar_Get("cl_async", "1", CVAR_ARCHIVE);
	cl_timedemo = Cvar_Get("timedemo", "0", 0);
	dedicated = Cvar_Get("dedicated", "0", CVAR_NOSET);
	/* optech2: 0 = automatic (a few frames under the refresh rate on a variable
	   refresh display, the refresh rate with vsync, else 300) */
	vid_maxfps = Cvar_Get("vid_maxfps", "0", CVAR_ARCHIVE);
	vid_vrr = Cvar_Get("vid_vrr", "0", CVAR_ARCHIVE);
	vid_maxfps_background = Cvar_Get("vid_maxfps_background", "30", CVAR_ARCHIVE);
	host_speeds = Cvar_Get("host_speeds", "0", 0);
	cl_perf = Cvar_Get("cl_perf", "0", CVAR_ARCHIVE); /* optech2: performance overlay */
	log_stats = Cvar_Get("log_stats", "0", 0);
	showtrace = Cvar_Get("showtrace", "0", 0);
#else
	dedicated = Cvar_Get("dedicated", "1", CVAR_NOSET);
#endif

	// We can't use the clients "quit" command when running dedicated.
	if (dedicated->value)
	{
		Cmd_AddCommand("quit", Com_Quit);
	}

	// Start late subsystem.
	Sys_Init();
	NET_Init();
	Netchan_Init();
	SV_Init();
	SV_LocalizationInit();
#ifndef DEDICATED_ONLY
	CL_Init();
#endif

	// Everythings up, let's add + cmds from command line.
	if (!Cbuf_AddLateCommands())
	{
		if (!dedicated->value)
		{
			// Start demo loop...
#ifndef DEDICATED_ONLY
			SCR_BeginSplash("d1\n"); /* optech2: after the splash */
#else
			Cbuf_AddText("d1\n");
#endif
		}
		else
		{
			// ...or dedicated server.
			Cbuf_AddText("dedicated_start\n");
		}

		Cbuf_Execute();
	}
#ifndef DEDICATED_ONLY
	else
	{
		/* the user asked for something explicit
		   so drop the loading plaque */
		SCR_EndLoadingPlaque();
	}
#endif

	Com_Printf("==== OpenTech2 Initialized ====\n\n");
	Com_Printf("*************************************\n\n");

	/* optech2: the logo (doc/LOGO.md), last thing at startup */
	{
		static const char *logo[] = {
			"            ,\n",
			"            |`-.__\n",
			"            / ' _/\n",
			"           ****` \n",
			"          /    } OpenTech2\n",
			"         /  \\ /  RARG\n",
			"     \\ /`   \\\\\\  Run Ava Run Games\n",
			"      `\\    /_\\\\ (2026)\n",
			"       `~~~~~``~`\n",
		};

		for (size_t i = 0; i < sizeof(logo) / sizeof(logo[0]); i++)
		{
			Com_Printf("%s", logo[i]);
		}

		Com_Printf("\n");
	}

	// Call the main loop
	Qcommon_Mainloop();
}

#ifndef DEDICATED_ONLY
static void
Qcommon_Frame(int usec)
{
	// Used for the dedicated server console.
	char *s;

	// Statistics.
	long long time_before = 0;
	long long time_between = 0;

	// Target packetframerate.
	float pfps;

	// Target renderframerate.
	float rfps;

	// Time since last packetframe in microsec.
	static int packetdelta = 1000000;

	// Time since last renderframe in microsec.
	static int renderdelta = 1000000;

	// Accumulated time since last client run.
	static int clienttimedelta = 0;

	// Accumulated time since last server run.
	static int servertimedelta = 0;

	/* A packetframe runs the server and the client,
	   but not the renderer. The minimal interval of
	   packetframes is about 10.000 microsec. If run
	   more often the movement prediction in pmove.c
	   breaks. That's the Q2 variant if the famous
	   125hz bug. */
	qboolean packetframe = true;

	/* A rendererframe runs the renderer, but not the
	   client or the server. The minimal interval is
	   about 1000 microseconds. */
	qboolean renderframe = true;

	/* Tells the client to shutdown.
	   Used by the signal handlers. */
	if (quitnextframe)
	{
		Cbuf_AddText("quit");
	}

	/* In case of ERR_DROP we're jumping here. Don't know
	   if that's really save but it seems to work. So leave
	   it alone. */
	if (YQ2_SETJMP(abortframe))
	{
		return;
	}

	if (log_stats->modified)
	{
		log_stats->modified = false;

		if (log_stats->value)
		{
			if (log_stats_file)
			{
				fclose(log_stats_file);
				log_stats_file = 0;
			}

			log_stats_file = Q_fopen("stats.log", "w");

			if (log_stats_file)
			{
				fprintf(log_stats_file, "entities,dlights,parts,frame time\n");
			}
		}
		else
		{
			if (log_stats_file)
			{
				fclose(log_stats_file);
				log_stats_file = 0;
			}
		}
	}

	// Timing debug crap. Just for historical reasons.
	if (fixedtime->value)
	{
		usec = (int)fixedtime->value;
	}
	else if (timescale->value)
	{
		usec *= timescale->value;
	}

	if (showtrace->value)
	{
		extern int c_traces, c_brush_traces;
		extern int c_pointcontents;

		Com_Printf("%4i traces  %4i points\n", c_traces, c_pointcontents);
		c_traces = 0;
		c_brush_traces = 0;
		c_pointcontents = 0;
	}

	/* We can render 1000 frames at maximum, because the minimum
	   frametime of the client is 1 millisecond. And of course we
	   need to render something, the framerate can never be less
	   then 1. optech2: vid_maxfps is 0 (automatic: the display's
	   rate) or between 1 and 999; below 0 means automatic. */
	if (vid_maxfps->value > 999)
	{
		Cvar_SetValue("vid_maxfps", 999);
	}
	else if (vid_maxfps->value < 0)
	{
		Cvar_SetValue("vid_maxfps", 0);
	}
	else if ((vid_maxfps->value > 0) && (vid_maxfps->value < 1))
	{
		Cvar_SetValue("vid_maxfps", 1);
	}

	if (cl_maxfps->value > 250)
	{
		Cvar_SetValue("cl_maxfps", 250);
	}

	// Calculate target and renderframerate.
	if (vid_maxfps->value == 0)
	{
		/* optech2: automatic frame rate. On a variable refresh display
		   (FreeSync, G-Sync) a few frames under its refresh rate keeps
		   every frame inside its range: no tearing, no vsync wait. With
		   vsync the refresh rate, else the old default of 300. */
		float refreshrate = GLimp_GetRefreshRate();

		if (vid_vrr->value && (refreshrate > 30))
		{
			rfps = refreshrate - ((refreshrate > 100) ? 3 : 2);
		}
		else if (R_IsVSyncActive() && (refreshrate > 0)) /* a display with no refresh rate (headless) can't pace */
		{
			rfps = refreshrate * 1.2f; /* vsync throttles; start a bit early (see below) */
		}
		else
		{
			rfps = 300;
		}

		pfps = (cl_maxfps->value > rfps) ? rfps : cl_maxfps->value;
	}
	else if (R_IsVSyncActive() && (GLimp_GetRefreshRate() > 0)) /* optech2: headless displays report none */
	{
		float refreshrate = GLimp_GetRefreshRate();

		// using refreshRate - 2, because targeting a value slightly below the
		// (possibly not 100% correctly reported) refreshRate would introduce jittering, so only
		// use vid_maxfps if it looks like the user really means it to be different from refreshRate
		if (vid_maxfps->value < refreshrate - 2)
		{
			rfps = vid_maxfps->value;
			// we can't have more packet frames than render frames, so limit pfps to rfps
			pfps = (cl_maxfps->value > rfps) ? rfps : cl_maxfps->value;
		}
		else // target refresh rate, not vid_maxfps
		{
			/* if vsync is active, we increase the target framerate a bit for two reasons
			   1. On Windows, GLimp_GetFrefreshRate() (or the SDL counterpart, or even
				  the underlying WinAPI function) often returns a too small value,
				  like 58 or 59 when it's really 59.95 and thus (as integer) should be 60
			   2. vsync will throttle us to refreshrate anyway, so there is no harm
				  in starting the frame *a bit* earlier, instead of risking starting
				  it too late */
			rfps = refreshrate * 1.2f;
			// we can't have more packet frames than render frames, so limit pfps to rfps
			// but in this case use tolerance for comparison and assign rfps with tolerance
			pfps = (cl_maxfps->value < refreshrate - 2) ? cl_maxfps->value : rfps;
		}
	}
	else
	{
		rfps = vid_maxfps->value;
		// we can't have more packet frames than render frames, so limit pfps to rfps
		pfps = (cl_maxfps->value > rfps) ? rfps : cl_maxfps->value;
	}

	/* optech2: an unfocused window doesn't need many frames */
	if (!frame_window_focused && (vid_maxfps_background->value > 0) && (rfps > vid_maxfps_background->value))
	{
		rfps = vid_maxfps_background->value;
		pfps = (pfps > rfps) ? rfps : pfps;
	}

	// cl_maxfps <= 0 means: automatically choose a packet framerate that should work
	// well with the render framerate, which is the case if rfps is a multiple of pfps
	if (cl_maxfps->value <= 0.0f && cl_async->value != 0.0f)
	{
		// packet framerates between about 45 and 90 should be ok,
		// with other values the game (esp. movement/clipping) can become glitchy
		// as pfps must be <= rfps, for rfps < 90 just use that as pfps
		if (rfps < 90.0f)
		{
			pfps = rfps;
		}
		else
		{
			/* we want an integer divider, so every div-th renderframe is a packetframe.
			   this formula gives nice dividers that keep pfps as close as possible
			   to 60 (which seems to be ideal):
			   - for < 150 rfps div will be 2, so pfps will be between 45 and ~75
				 => exactly every second renderframe we also run a packetframe
			   - for < 210 rfps div will be 3, so pfps will be between 50 and ~70
				 => exactly every third renderframe we also run a packetframe
			   - etc, the higher the rfps, the closer the pfps-range will be to 60
				 (and you probably get the very best results by running at a
				  render framerate that's a multiple of 60) */
			float div = round(rfps / 60);
			pfps = rfps / div;
		}
	}

	// Calculate timings.
	packetdelta += usec;
	renderdelta += usec;
	/* optech2: game time slows while a weapon or powerup wheel is open
	   (single player); drawing and input keep their pace */
	{
		const float slow = CL_Wheel_TimeScale();

		clienttimedelta += (slow < 1) ? (int)(usec * slow) : usec;
		servertimedelta += (slow < 1) ? (int)(usec * slow) : usec;
	}

	if (!cl_timedemo->value)
	{
		if (cl_async->value)
		{
			// Render frames.
			if (renderdelta < (1000000.0f / rfps))
			{
				renderframe = false;
			}

			// Network frames.
			float packettargetdelta = 1000000.0f / pfps;
			// "packetdelta + renderdelta/2 >= packettargetdelta" if now we're
			// closer to when we want to run the next packetframe than we'd
			// (probably) be after the next render frame
			// also, we only run packetframes together with renderframes,
			// because we must have at least one render frame between two packet frames
			// TODO: does it make sense to use the average renderdelta of the last X frames
			//       instead of just the last renderdelta?
			if (!renderframe || packetdelta + renderdelta / 2 < packettargetdelta)
			{
				packetframe = false;
			}
		}
		else
		{
			// Cap frames at target framerate.
			if (renderdelta < (1000000.0f / rfps))
			{
				renderframe = false;
				packetframe = false;
			}
		}
	}

	// Dedicated server terminal console.
	do
	{
		s = Sys_ConsoleInput();

		if (s)
		{
			Cbuf_AddText(va("%s\n", s));
		}
	} while (s);

	Cbuf_Execute();

	/* optech2: frame part times for host_speeds and the cl_perf overlay */
	qboolean measure_speeds = (host_speeds->value || cl_perf->value);

	if (measure_speeds)
	{
		/* optech2: clear stamps from earlier passes, or a pass that ran no
		   game or render frame reported the old times again */
		time_before_game = time_after_game = 0;
		time_before_ref = time_after_ref = 0;
		time_before = Sys_Microseconds();
	}

	// Run the serverframe.
	/* optech2: step the local server on its own clock, not only on client
	   packet frames. With vsync on a 144 Hz monitor packet frames came at
	   ~48 per second, so a 60 Hz server lost frames (game time ran ~6% slow,
	   monsters stuttered). SV_Frame returns early when no frame is due.
	   It counts whole milliseconds, so the remainder is carried. */
	if (servertimedelta >= 1000)
	{
		SV_Frame(servertimedelta);
		servertimedelta %= 1000;
	}

	if (measure_speeds)
	{
		time_between = Sys_Microseconds();
	}

	// Run the client frame.
	if (packetframe || renderframe)
	{
		CL_Frame(packetdelta, renderdelta, clienttimedelta, packetframe, renderframe);
		clienttimedelta = 0;
	}

	if (measure_speeds)
	{
		long long all, sv, gm, cl, rf;
		long long time_after;

		time_after = Sys_Microseconds();
		all = time_after - time_before;
		sv = time_between - time_before;
		cl = time_after - time_between;
		gm = time_after_game - time_before_game;
		rf = time_after_ref - time_before_ref;
		sv -= gm;
		cl -= rf;
		/* optech2: milliseconds with two decimals, only for passes that
		   ran a game or render frame (the loop spins in between) */
		if (host_speeds->value && ((gm > 0) || (rf > 0)))
		{
			Com_Printf("all:%6.2f sv:%6.2f gm:%6.2f cl:%6.2f rf:%6.2f\n",
				all / 1000.0, sv / 1000.0, gm / 1000.0, cl / 1000.0,
				rf / 1000.0);
		}

		if (cl_perf->value)
		{
			SCR_StatsAccumulate(sv, gm, cl, rf, time_after);
		}
	}

	// Reset deltas and mark frame.
	if (packetframe)
	{
		packetdelta = 0;
	}

	if (renderframe)
	{
		renderdelta = 0;
	}

	/* optech2: when the next render frame is due, for the pacer */
	frame_render_wait_us = (cl_timedemo->value || (rfps <= 0)) ? 0 : (long long)(1000000.0f / rfps) - renderdelta;
}
#else
static void
Qcommon_Frame(int usec)
{
	// For the dedicated server terminal console.
	char *s;

	// Target packetframerate.
	int pfps;

	// Time since last packetframe in microsec.
	static int packetdelta = 1000000;

	// Accumulated time since last server run.
	static int servertimedelta = 0;

	/* A packetframe runs the server and the client,
	   but not the renderer. The minimal interval of
	   packetframes is about 10.000 microsec. If run
	   more often the movement prediction in pmove.c
	   breaks. That's the Q2 variant if the famous
	   125hz bug. */
	qboolean packetframe = true;

	/* Tells the client to shutdown.
	   Used by the signal handlers. */
	if (quitnextframe)
	{
		Cbuf_AddText("quit");
	}

	/* In case of ERR_DROP we're jumping here. Don't know
	   if that' really save but it seems to work. So leave
	   it alone. */
	if (YQ2_SETJMP(abortframe))
	{
		return;
	}

	// Timing debug crap. Just for historical reasons.
	if (fixedtime->value)
	{
		usec = (int)fixedtime->value;
	}
	else if (timescale->value)
	{
		usec *= timescale->value;
	}

	// Target framerate.
	pfps = (int)cl_maxfps->value;

	// Calculate timings.
	packetdelta += usec;
	servertimedelta += usec;

	// Network frame time.
	if (packetdelta < (1000000.0f / pfps))
	{
		packetframe = false;
	}

	// Dedicated server terminal console.
	do
	{
		s = Sys_ConsoleInput();

		if (s)
		{
			Cbuf_AddText(va("%s\n", s));
		}
	} while (s);

	Cbuf_Execute();

	// Run the serverframe.
	if (packetframe)
	{
		SV_Frame(servertimedelta);
		servertimedelta %= 1000; /* optech2: SV_Frame counts whole milliseconds, keep the rest */

		// Reset deltas if necessary.
		packetdelta = 0;
	}
}
#endif

void
Qcommon_Shutdown(void)
{
	CM_ModFreeAll();
	Mod_AliasesFreeAll();
	SV_LocalizationFree();
	FS_ShutdownFilesystem();
	Cvar_Fini();

#ifndef DEDICATED_ONLY
	Key_Shutdown();
#endif

	Cmd_Shutdown();
}
