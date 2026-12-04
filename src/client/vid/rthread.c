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
 * optech2: the render thread (M3, the multi-threaded renderer). The client
 * writes a frame into one command list (vid/cmdlist.c) while this thread
 * plays the other to the renderer and presents it: the game and the client
 * run one frame ahead of the backend (the Doom 3 BFG split).
 *
 *  - R_EndFrame hands the written list over (RThread_Submit); it waits only
 *    if the thread is still on the frame before.
 *  - Every direct renderer call (registration, picture questions, editor
 *    textures, a renderer command, a change to a cvar the renderer reads)
 *    passes R_SyncRenderer, which waits until the thread is idle
 *    (RThread_Sync). OpenGL 3's context goes to whichever thread draws.
 *  - The renderer's calls back into the engine (files, memory, cvars,
 *    commands, screenshots) run on the main thread: the render thread asks
 *    and waits, and the main thread answers whenever it waits on the render
 *    thread. Its prints are queued and printed by the main thread; an error
 *    ends the frame there and is raised again on the main thread.
 *
 * r_threaded 0 plays the lists on the main thread, as before. A renderer
 * without SetThreadCurrent (the software one) and one in its low latency
 * mode (Vulkan with Anti-Lag 2) are never threaded.
 *
 * =======================================================================
 */

#include <setjmp.h>

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#define RThread_Mutex SDL_Mutex
#define RThread_Cond SDL_Condition
#define RThread_CreateCond SDL_CreateCondition
#define RThread_DestroyCond SDL_DestroyCondition
#define RThread_CondWait SDL_WaitCondition
#define RThread_CondBroadcast SDL_BroadcastCondition
#define RThread_Id SDL_ThreadID
#define RThread_CurrentId SDL_GetCurrentThreadID
#else
#include <SDL2/SDL.h>
#define RThread_Mutex SDL_mutex
#define RThread_Cond SDL_cond
#define RThread_CreateCond SDL_CreateCond
#define RThread_DestroyCond SDL_DestroyCond
#define RThread_CondWait SDL_CondWait
#define RThread_CondBroadcast SDL_CondBroadcast
#define RThread_Id SDL_threadID
#define RThread_CurrentId SDL_ThreadID
#endif

#include "../header/client.h"

typedef enum
{
	RTHREAD_IDLE,
	RTHREAD_PLAY, /* play rthread_list and end the frame */
	RTHREAD_RELEASE, /* give the context back */
	RTHREAD_QUIT
} rthread_job_t;

typedef void (*rthread_call_t)(void *args);

static cvar_t *r_threaded;

static SDL_Thread *render_thread;
static RThread_Id render_thread_id;
static RThread_Id main_thread_id; /* optech2: pool workers are neither */
static RThread_Mutex *rthread_lock;
static RThread_Cond *rthread_wake; /* to the thread: a job, or its call answered */
static RThread_Cond *rthread_idle; /* to the main thread: idle, or a call to make */

/* under rthread_lock */
static rthread_job_t rthread_job;
static rcmd_list_t *rthread_list;
static rthread_call_t main_call; /* a call the thread wants made on the main thread */
static void *main_call_args;
static qboolean main_call_done;
static qboolean main_call_failed; /* the call raised an error on the main thread */

/* the main thread's own */
static qboolean main_has_context = true;
static qboolean main_call_running; /* the main thread is inside a call for the thread */

/* the engine's own imports, which the wrapped ones call on the main thread */
static refimport_t engine;

/* the thread's own */
static qboolean thread_has_context;
static jmp_buf rthread_abort;

/* an error the thread hit, raised again on the main thread */
static qboolean rthread_error;
static int rthread_error_code;
static char rthread_error_text[1024];

/* the thread's prints: a level byte, then the text and its 0 */
#define RTHREAD_PRINT_BYTES (64 * 1024)
static char rthread_prints[RTHREAD_PRINT_BYTES];
static size_t rthread_prints_used;
static int rthread_prints_dropped;

static qboolean
RThread_OnRenderThread(void)
{
	return render_thread && (RThread_CurrentId() == render_thread_id);
}

/* optech2: a pool worker running a job (for the main thread's frontend or the
   render thread): neither may call into the engine directly */
static qboolean
RThread_OnWorker(void)
{
	const RThread_Id self = RThread_CurrentId();

	return main_thread_id && (self != main_thread_id) && !(render_thread && (self == render_thread_id));
}

/* ---------------------------------------------------------------------- */
/* the thread */

/* optech2: r_framestats 1: the render thread's time per frame (playing the
   list, then EndFrame: submit and present) and the main thread's wait for it,
   averaged and printed every 2 seconds */
static double stats_play, stats_present, stats_wait, stats_frame;
static int stats_frames;
static Uint64 stats_since, stats_last_end;

static double
RThread_StatsNow(void)
{
	return (double)SDL_GetPerformanceCounter() * 1000000.0 / (double)SDL_GetPerformanceFrequency();
}

static void
RThread_StatsFrame(double wait)
{
	static const cvar_t *r_framestats;
	const Uint64 now = SDL_GetPerformanceCounter();

	if (!r_framestats)
	{
		r_framestats = Cvar_Get("r_framestats", "0", 0);
	}

	if (!r_framestats->value)
	{
		stats_frames = 0;
		stats_play = stats_present = stats_wait = stats_frame = 0;
		stats_last_end = 0;
		return;
	}

	if (stats_last_end)
	{
		stats_frame += (double)(now - stats_last_end) * 1000000.0 / (double)SDL_GetPerformanceFrequency();
		stats_wait += wait;
		stats_frames++;
	}

	stats_last_end = now;

	if (!stats_since)
	{
		stats_since = SDL_GetTicks();
	}

	if (stats_frames && (SDL_GetTicks() - stats_since >= 2000))
	{
		/* the thread's sums are read without the lock: a few frames off at worst */
		Com_Printf("framestats thread (us): frame %.1f, main waits %.1f; render thread plays %.1f, ends %.1f "
				   "(%d frames)\n",
			stats_frame / stats_frames, stats_wait / stats_frames, stats_play / stats_frames,
			stats_present / stats_frames, stats_frames);
		stats_play = stats_present = stats_wait = stats_frame = 0;
		stats_frames = 0;
		stats_since = SDL_GetTicks();
	}
}

static int SDLCALL
RThread_Main(void *unused)
{
	(void)unused;

	SDL_LockMutex(rthread_lock);

	for (;;)
	{
		rthread_job_t job;
		rcmd_list_t *list;

		while (rthread_job == RTHREAD_IDLE)
		{
			RThread_CondWait(rthread_wake, rthread_lock);
		}

		job = rthread_job;
		list = rthread_list;
		SDL_UnlockMutex(rthread_lock);

		if ((job == RTHREAD_RELEASE) || (job == RTHREAD_QUIT))
		{
			if (thread_has_context)
			{
				re.SetThreadCurrent(false);
				thread_has_context = false;
			}
		}
		else if (job == RTHREAD_PLAY)
		{
			if (!thread_has_context)
			{
				re.SetThreadCurrent(true);
				thread_has_context = true;
			}

			if (setjmp(rthread_abort) == 0)
			{
				const double play_start = RThread_StatsNow();
				double played;

				RCmd_PlayList(list);
				played = RThread_StatsNow();
				re.EndFrame();
				stats_play += played - play_start;
				stats_present += RThread_StatsNow() - played;
			}
		}

		SDL_LockMutex(rthread_lock);
		rthread_job = RTHREAD_IDLE;
		RThread_CondBroadcast(rthread_idle);

		if (job == RTHREAD_QUIT)
		{
			break;
		}
	}

	SDL_UnlockMutex(rthread_lock);
	return 0;
}

/* run fn(args) on the main thread: at once there, else ask and wait */
static void
RThread_CallMain(rthread_call_t fn, void *args)
{
	qboolean failed;

	if (RThread_OnWorker())
	{
		Sys_Error("A renderer job called into the engine (%s)", __func__);
	}

	if (!RThread_OnRenderThread())
	{
		fn(args);
		return;
	}

	SDL_LockMutex(rthread_lock);
	main_call = fn;
	main_call_args = args;
	main_call_done = false;
	RThread_CondBroadcast(rthread_idle);

	while (!main_call_done)
	{
		RThread_CondWait(rthread_wake, rthread_lock);
	}

	failed = main_call_failed;
	SDL_UnlockMutex(rthread_lock);

	if (failed)
	{
		/* the main thread has already dealt with the error: just end the frame */
		longjmp(rthread_abort, 1);
	}
}

/* ---------------------------------------------------------------------- */
/* the main thread's side */

static void
RThread_PrintLevel(int level, const char *fmt, ...)
{
	va_list argptr;

	va_start(argptr, fmt);
	Com_VPrintf(level, fmt, argptr);
	va_end(argptr);
}

/* print what the thread queued */
static void
RThread_FlushPrints(void)
{
	static char copy[RTHREAD_PRINT_BYTES];
	size_t used, offset = 0;
	int dropped;

	SDL_LockMutex(rthread_lock);
	used = rthread_prints_used;
	dropped = rthread_prints_dropped;
	memcpy(copy, rthread_prints, used);
	rthread_prints_used = 0;
	rthread_prints_dropped = 0;
	SDL_UnlockMutex(rthread_lock);

	while (offset < used)
	{
		const int level = copy[offset];
		const char *text = copy + offset + 1;

		RThread_PrintLevel(level, "%s", text);
		offset += strlen(text) + 2;
	}

	if (dropped)
	{
		Com_Printf("render thread: %d prints dropped\n", dropped);
	}
}

/* wait until the thread is idle, making the calls it asks for meanwhile */
static void
RThread_WaitIdle(void)
{
	if (!render_thread)
	{
		return;
	}

	SDL_LockMutex(rthread_lock);

	for (;;)
	{
		if (main_call)
		{
			const rthread_call_t fn = main_call;
			void *args = main_call_args;

			main_call = NULL;
			main_call_running = true;
			SDL_UnlockMutex(rthread_lock);

			fn(args);

			SDL_LockMutex(rthread_lock);
			main_call_running = false;
			main_call_failed = false;
			main_call_done = true;
			RThread_CondBroadcast(rthread_wake);
			continue;
		}

		if (rthread_job == RTHREAD_IDLE)
		{
			break;
		}

		RThread_CondWait(rthread_idle, rthread_lock);
	}

	SDL_UnlockMutex(rthread_lock);

	RThread_FlushPrints();

	if (rthread_error)
	{
		rthread_error = false;
		Com_Error(rthread_error_code, "%s", rthread_error_text);
	}
}

static void
RThread_Post(rthread_job_t job, rcmd_list_t *list)
{
	SDL_LockMutex(rthread_lock);
	rthread_job = job;
	rthread_list = list;
	RThread_CondBroadcast(rthread_wake);
	SDL_UnlockMutex(rthread_lock);
}

static qboolean
RThread_Start(void)
{
	if (!rthread_lock)
	{
		rthread_lock = SDL_CreateMutex();
		rthread_wake = RThread_CreateCond();
		rthread_idle = RThread_CreateCond();

		if (!rthread_lock || !rthread_wake || !rthread_idle)
		{
			Com_Printf("render thread: can't make its locks: %s\n", SDL_GetError());
			return false;
		}
	}

	rthread_job = RTHREAD_IDLE;
	main_call = NULL;
	thread_has_context = false;
	render_thread = SDL_CreateThread(RThread_Main, "render", NULL);

	if (!render_thread)
	{
		Com_Printf("render thread: can't start it: %s\n", SDL_GetError());
		return false;
	}

	render_thread_id = SDL_GetThreadID(render_thread);
	Com_DPrintf("render thread started\n");
	return true;
}

/* Com_ErrorHook: an error on the main thread. If it came from inside a call
   the thread asked for, that call never returns: tell the thread, which ends
   its frame. */
static void
RThread_MainError(void)
{
	/* optech2: the frame being written ends here too */
	RCmd_DropRecording();

	if (!render_thread || !main_call_running)
	{
		return;
	}

	SDL_LockMutex(rthread_lock);
	main_call_running = false;
	main_call_failed = true;
	main_call_done = true;
	RThread_CondBroadcast(rthread_wake);
	SDL_UnlockMutex(rthread_lock);
}

/* wait for the thread to be idle, with the context back on the main thread */
void
RThread_Sync(void)
{
	/* inside a call the thread asked for, it is parked in that call and
	   touches nothing: waiting for it would never end */
	if (!render_thread || main_call_running)
	{
		return;
	}

	RThread_WaitIdle();

	if (!main_has_context)
	{
		RThread_Post(RTHREAD_RELEASE, NULL);
		RThread_WaitIdle();
		re.SetThreadCurrent(true);
		main_has_context = true;
	}
}

/* end the thread; the main thread draws again */
void
RThread_Stop(void)
{
	if (!render_thread)
	{
		return;
	}

	RThread_Sync();
	RThread_Post(RTHREAD_QUIT, NULL);
	SDL_WaitThread(render_thread, NULL);
	render_thread = NULL;
	RThread_FlushPrints();
	Com_DPrintf("render thread stopped\n");
}

/* whether this frame should go to the thread */
qboolean
RThread_Wanted(void)
{
	if (!r_threaded || !r_threaded->value || !re.SetThreadCurrent)
	{
		return false;
	}

	/* optech2: the low latency mode (Anti-Lag 2) paces input against
	   present, frame by frame: it runs single threaded */
	return !(re.LowLatencyActive && re.LowLatencyActive());
}

qboolean
RThread_Running(void)
{
	return render_thread != NULL;
}

/* R_EndFrame: play the written frame (on the thread when wanted) */
void
RThread_EndFrame(void)
{
	if (!RThread_Wanted())
	{
		RThread_Stop();
		RCmd_Play();
		re.EndFrame();
		return;
	}

	if (!render_thread && !RThread_Start())
	{
		Cvar_Set("r_threaded", "0");
		RCmd_Play();
		re.EndFrame();
		return;
	}

	/* the frame before is done; this one's list is the thread's */
	{
		const double wait_start = RThread_StatsNow();

		RThread_WaitIdle();
		RThread_StatsFrame(RThread_StatsNow() - wait_start);
	}

	if (main_has_context)
	{
		re.SetThreadCurrent(false);
		main_has_context = false;
	}

	RThread_Post(RTHREAD_PLAY, RCmd_Detach());
}

/* ---------------------------------------------------------------------- */
/* the renderer's calls into the engine (refimport_t), safe on the thread */

static void
RThread_VPrintf(int print_level, const char *fmt, va_list argptr)
{
	char text[4096];
	size_t length;

	/* optech2: with a render thread, prints from a pool worker are queued too
	   (the main thread may be printing at the same time); the main thread prints
	   them when it next waits. Without one, the main thread is waiting on the job */
	if (!render_thread || (!RThread_OnRenderThread() && !RThread_OnWorker()))
	{
		Com_VPrintf(print_level, fmt, argptr);
		return;
	}

	vsnprintf(text, sizeof(text), fmt, argptr);
	length = strlen(text);

	SDL_LockMutex(rthread_lock);

	if (rthread_prints_used + length + 2 <= sizeof(rthread_prints))
	{
		rthread_prints[rthread_prints_used] = (char)print_level;
		memcpy(rthread_prints + rthread_prints_used + 1, text, length + 1);
		rthread_prints_used += length + 2;
	}
	else
	{
		rthread_prints_dropped++;
	}

	SDL_UnlockMutex(rthread_lock);
}

YQ2_ATTR_NORETURN_FUNCPTR static void
RThread_Error(int err_level, const char *fmt, ...)
{
	char text[1024];
	va_list argptr;

	va_start(argptr, fmt);
	vsnprintf(text, sizeof(text), fmt, argptr);
	va_end(argptr);

	/* optech2: a pool worker can't unwind to either thread's frame: fatal */
	if (RThread_OnWorker())
	{
		Sys_Error("%s", text);
	}

	if (!RThread_OnRenderThread())
	{
		Com_Error(err_level, "%s", text);
	}

	/* end the frame here; the main thread raises it when it next waits */
	rthread_error_code = err_level;
	Q_strlcpy(rthread_error_text, text, sizeof(rthread_error_text));
	rthread_error = true;
	longjmp(rthread_abort, 1);
}

typedef struct
{
	const char *name;
	void **buffer;
	size_t size;
	int result;
	void *pointer;
} rthread_file_args_t;

static void
RThread_DoLoadFile(void *p)
{
	rthread_file_args_t *args = p;
	args->result = engine.FS_LoadFile(args->name, args->buffer);
}

static int
RThread_LoadFile(const char *name, void **buffer)
{
	rthread_file_args_t args = {name, buffer, 0, 0, NULL};
	RThread_CallMain(RThread_DoLoadFile, &args);
	return args.result;
}

static void
RThread_DoFreeFile(void *p)
{
	engine.FS_FreeFile(((rthread_file_args_t *)p)->pointer);
}

static void
RThread_FreeFile(void *buffer)
{
	rthread_file_args_t args = {NULL, NULL, 0, 0, buffer};
	RThread_CallMain(RThread_DoFreeFile, &args);
}

static void
RThread_DoAllocFile(void *p)
{
	rthread_file_args_t *args = p;
	args->pointer = engine.FS_AllocFile(args->size);
}

static void *
RThread_AllocFile(size_t size)
{
	rthread_file_args_t args = {NULL, NULL, size, 0, NULL};
	RThread_CallMain(RThread_DoAllocFile, &args);
	return args.pointer;
}

static void
RThread_DoModLoadFile(void *p)
{
	rthread_file_args_t *args = p;
	args->result = engine.Mod_LoadFile(args->name, args->buffer);
}

static int
RThread_ModLoadFile(const char *name, void **buffer)
{
	rthread_file_args_t args = {name, buffer, 0, 0, NULL};
	RThread_CallMain(RThread_DoModLoadFile, &args);
	return args.result;
}

static void
RThread_DoModFreeFile(void *p)
{
	engine.Mod_FreeFile(((rthread_file_args_t *)p)->name);
}

static void
RThread_ModFreeFile(const char *name)
{
	rthread_file_args_t args = {name, NULL, 0, 0, NULL};
	RThread_CallMain(RThread_DoModFreeFile, &args);
}

typedef struct
{
	const char *filename;
	byte **pic, **palette;
	int *width, *height, *bits;
} rthread_image_args_t;

static void
RThread_DoImageDecode(void *p)
{
	rthread_image_args_t *args = p;
	engine.VID_ImageDecode(args->filename, args->pic, args->palette, args->width, args->height, args->bits);
}

static void
RThread_ImageDecode(const char *filename, byte **pic, byte **palette, int *width, int *height, int *bits)
{
	rthread_image_args_t args = {filename, pic, palette, width, height, bits};
	RThread_CallMain(RThread_DoImageDecode, &args);
}

typedef struct
{
	int width, height, comp;
	const void *data;
} rthread_shot_args_t;

static void
RThread_DoWriteScreenshot(void *p)
{
	const rthread_shot_args_t *args = p;
	engine.Vid_WriteScreenshot(args->width, args->height, args->comp, args->data);
}

static void
RThread_WriteScreenshot(int width, int height, int comp, const void *data)
{
	rthread_shot_args_t args = {width, height, comp, data};
	RThread_CallMain(RThread_DoWriteScreenshot, &args);
}

typedef struct
{
	const char *name, *value;
	int flags;
	float number;
	cvar_t *result;
} rthread_cvar_args_t;

/* the cvars the renderer reads; setting one syncs first (RThread_CvarChanging) */
#define RTHREAD_MAX_CVARS 1024
static cvar_t *renderer_cvars[RTHREAD_MAX_CVARS];
static int num_renderer_cvars;

/* on the main thread: the cvar, kept in the renderer's list */
static void
RThread_DoCvarGet(void *p)
{
	rthread_cvar_args_t *args = p;
	cvar_t *var = engine.Cvar_Get(args->name, args->value, args->flags);
	int i;

	args->result = var;

	if (!var)
	{
		return;
	}

	for (i = 0; i < num_renderer_cvars; i++)
	{
		if (renderer_cvars[i] == var)
		{
			return;
		}
	}

	if (num_renderer_cvars < RTHREAD_MAX_CVARS)
	{
		renderer_cvars[num_renderer_cvars++] = var;
	}
}

static cvar_t *
RThread_CvarGet(const char *name, const char *value, int flags)
{
	rthread_cvar_args_t args = {name, value, flags, 0, NULL};

	RThread_CallMain(RThread_DoCvarGet, &args);
	return args.result;
}

static void
RThread_DoCvarSet(void *p)
{
	rthread_cvar_args_t *args = p;
	args->result = engine.Cvar_Set(args->name, args->value);
}

static cvar_t *
RThread_CvarSet(const char *name, const char *value)
{
	rthread_cvar_args_t args = {name, value, 0, 0, NULL};
	RThread_CallMain(RThread_DoCvarSet, &args);
	return args.result;
}

static void
RThread_DoCvarSetValue(void *p)
{
	const rthread_cvar_args_t *args = p;
	engine.Cvar_SetValue(args->name, args->number);
}

static void
RThread_CvarSetValue(const char *name, float value)
{
	rthread_cvar_args_t args = {name, NULL, 0, value, NULL};
	RThread_CallMain(RThread_DoCvarSetValue, &args);
}

/* Cvar_ChangeHook: a cvar is about to change; the renderer's wait for it */
static void
RThread_CvarChanging(const cvar_t *var)
{
	int i;

	if (!render_thread || RThread_OnRenderThread() || main_call_running)
	{
		return;
	}

	for (i = 0; i < num_renderer_cvars; i++)
	{
		if (renderer_cvars[i] == var)
		{
			R_SyncRenderer("cvar change");
			return;
		}
	}
}

/* the renderer's console commands run synced, so they find it idle */
#define RTHREAD_MAX_COMMANDS 128

typedef struct
{
	char name[64];
	void (*function)(void);
} rthread_command_t;

static rthread_command_t renderer_commands[RTHREAD_MAX_COMMANDS];

static void
RThread_Command(void)
{
	const char *name = Cmd_Argv(0);
	int i;

	for (i = 0; i < RTHREAD_MAX_COMMANDS; i++)
	{
		if (renderer_commands[i].function && !Q_stricmp(renderer_commands[i].name, name))
		{
			R_SyncRenderer(renderer_commands[i].name);
			renderer_commands[i].function();
			return;
		}
	}
}

typedef struct
{
	const char *name;
	void (*function)(void);
	int exec_when;
	char *text;
	ref_restart_t restart;
} rthread_command_args_t;

static void
RThread_DoAddCommand(void *p)
{
	const rthread_command_args_t *args = p;
	int i, free_slot = -1;

	for (i = 0; i < RTHREAD_MAX_COMMANDS; i++)
	{
		if (!renderer_commands[i].function)
		{
			if (free_slot < 0)
			{
				free_slot = i;
			}
		}
		else if (!Q_stricmp(renderer_commands[i].name, args->name))
		{
			free_slot = i;
			break;
		}
	}

	if ((free_slot < 0) || (strlen(args->name) >= sizeof(renderer_commands[0].name)))
	{
		/* no room: the command runs unsynced */
		engine.Cmd_AddCommand(args->name, args->function);
		return;
	}

	Q_strlcpy(renderer_commands[free_slot].name, args->name, sizeof(renderer_commands[free_slot].name));
	renderer_commands[free_slot].function = args->function;
	engine.Cmd_AddCommand(args->name, RThread_Command);
}

static void
RThread_AddCommand(const char *name, void (*function)(void))
{
	rthread_command_args_t args = {name, function, 0, NULL, 0};
	RThread_CallMain(RThread_DoAddCommand, &args);
}

static void
RThread_DoRemoveCommand(void *p)
{
	const rthread_command_args_t *args = p;
	int i;

	for (i = 0; i < RTHREAD_MAX_COMMANDS; i++)
	{
		if (renderer_commands[i].function && !Q_stricmp(renderer_commands[i].name, args->name))
		{
			renderer_commands[i].function = NULL;
			renderer_commands[i].name[0] = '\0';
		}
	}

	engine.Cmd_RemoveCommand(args->name);
}

static void
RThread_RemoveCommand(const char *name)
{
	rthread_command_args_t args = {name, NULL, 0, NULL, 0};
	RThread_CallMain(RThread_DoRemoveCommand, &args);
}

static void
RThread_DoExecuteText(void *p)
{
	const rthread_command_args_t *args = p;
	engine.Cmd_ExecuteText(args->exec_when, args->text);
}

static void
RThread_ExecuteText(int exec_when, char *text)
{
	rthread_command_args_t args = {NULL, NULL, exec_when, text, 0};
	RThread_CallMain(RThread_DoExecuteText, &args);
}

static void
RThread_DoRequestRestart(void *p)
{
	engine.Vid_RequestRestart(((const rthread_command_args_t *)p)->restart);
}

static void
RThread_RequestRestart(ref_restart_t restart)
{
	rthread_command_args_t args = {NULL, NULL, 0, NULL, restart};
	RThread_CallMain(RThread_DoRequestRestart, &args);
}

static void
RThread_DoMenuInit(void *p)
{
	(void)p;
	engine.Vid_MenuInit();
}

static void
RThread_MenuInit(void)
{
	RThread_CallMain(RThread_DoMenuInit, NULL);
}

typedef struct
{
	byte **colormap;
	unsigned *table;
	const byte *table24;
	byte **table16;
} rthread_palette_args_t;

static void
RThread_DoGetPalette(void *p)
{
	const rthread_palette_args_t *args = p;
	engine.VID_GetPalette(args->colormap, args->table);
}

static void
RThread_GetPalette(byte **colormap, unsigned *d_8to24table)
{
	rthread_palette_args_t args = {colormap, d_8to24table, NULL, NULL};
	RThread_CallMain(RThread_DoGetPalette, &args);
}

static void
RThread_DoGetPalette24to8(void *p)
{
	const rthread_palette_args_t *args = p;
	engine.VID_GetPalette24to8(args->table24, args->table16);
}

static void
RThread_GetPalette24to8(const byte *d_8to24table, byte **d_16to8table)
{
	rthread_palette_args_t args = {NULL, NULL, d_8to24table, d_16to8table};
	RThread_CallMain(RThread_DoGetPalette24to8, &args);
}

typedef struct
{
	int fullscreen;
	int *width, *height;
	qboolean result;
} rthread_window_args_t;

static void
RThread_DoInitGraphics(void *p)
{
	rthread_window_args_t *args = p;
	args->result = engine.GLimp_InitGraphics(args->fullscreen, args->width, args->height);
}

static qboolean
RThread_InitGraphics(int fullscreen, int *width, int *height)
{
	rthread_window_args_t args = {fullscreen, width, height, false};
	RThread_CallMain(RThread_DoInitGraphics, &args);
	return args.result;
}

static void
RThread_DoGetDesktopMode(void *p)
{
	rthread_window_args_t *args = p;
	args->result = engine.GLimp_GetDesktopMode(args->width, args->height);
}

static qboolean
RThread_GetDesktopMode(int *width, int *height)
{
	rthread_window_args_t args = {0, width, height, false};
	RThread_CallMain(RThread_DoGetDesktopMode, &args);
	return args.result;
}

/* the renderer's imports, made safe to call from the thread; the ones that
   only read (Cmd_Argc/Argv inside a synced command, FS_Gamedir,
   Vid_GetModeInfo) stay as they are */
void
RThread_WrapImports(refimport_t *imports)
{
	engine = *imports;
	num_renderer_cvars = 0;
	memset(renderer_commands, 0, sizeof(renderer_commands));
	Cvar_ChangeHook = RThread_CvarChanging;
	Com_ErrorHook = RThread_MainError;

	imports->Sys_Error = RThread_Error;
	imports->Com_VPrintf = RThread_VPrintf;
	imports->Cmd_AddCommand = RThread_AddCommand;
	imports->Cmd_RemoveCommand = RThread_RemoveCommand;
	imports->Cmd_ExecuteText = RThread_ExecuteText;
	imports->FS_LoadFile = RThread_LoadFile;
	imports->FS_FreeFile = RThread_FreeFile;
	imports->FS_AllocFile = RThread_AllocFile;
	imports->Mod_LoadFile = RThread_ModLoadFile;
	imports->Mod_FreeFile = RThread_ModFreeFile;
	imports->Cvar_Get = RThread_CvarGet;
	imports->Cvar_Set = RThread_CvarSet;
	imports->Cvar_SetValue = RThread_CvarSetValue;
	imports->Vid_MenuInit = RThread_MenuInit;
	imports->Vid_WriteScreenshot = RThread_WriteScreenshot;
	imports->VID_ImageDecode = RThread_ImageDecode;
	imports->VID_GetPalette = RThread_GetPalette;
	imports->VID_GetPalette24to8 = RThread_GetPalette24to8;
	imports->GLimp_InitGraphics = RThread_InitGraphics;
	imports->GLimp_GetDesktopMode = RThread_GetDesktopMode;
	imports->Vid_RequestRestart = RThread_RequestRestart;
}

/* the renderer is going away: forget what it registered */
void
RThread_RendererGone(void)
{
	RThread_Stop();
	main_has_context = true;
	num_renderer_cvars = 0;
	memset(renderer_commands, 0, sizeof(renderer_commands));
}

void
RThread_Init(void)
{
	r_threaded = Cvar_Get("r_threaded", "1", CVAR_ARCHIVE);
	main_thread_id = RThread_CurrentId(); /* optech2 */
}

void
RThread_Shutdown(void)
{
	RThread_Stop();
	Cvar_ChangeHook = NULL;

	if (rthread_lock)
	{
		RThread_DestroyCond(rthread_wake);
		RThread_DestroyCond(rthread_idle);
		SDL_DestroyMutex(rthread_lock);
		rthread_lock = NULL;
		rthread_wake = NULL;
		rthread_idle = NULL;
	}
}
