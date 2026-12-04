/*
 * Copyright (C) 2025 atsb / Id Software, Inc.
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
 * Multithreaded workers based on SDL
 *
 * =======================================================================
 */

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#else
#include <SDL2/SDL.h>
#endif

#include "header/common.h"

#ifndef R_MAX_THREADS
#define R_MAX_THREADS 8
#endif

typedef struct
{
	size_t row_start;
	size_t row_end;
	void (*fn)(size_t start, size_t end, void *user);
	void *user;
} rowjob_t;

static int threads_num = -1;

static unsigned
R_NumHWThreads(void)
{
	unsigned u;
	int n;

	if (threads_num > 0)
	{
		return threads_num;
	}

#ifdef USE_SDL3
	n = SDL_GetNumLogicalCPUCores();
#else
	n = SDL_GetCPUCount();
#endif

	u = (n > 0) ? (unsigned)n : 1u;
	if (u > R_MAX_THREADS)
	{
		u = R_MAX_THREADS;
	}

	threads_num = u;

	return u;
}

/* optech2: a pool of workers made once and kept, instead of new threads
   for every call (skinned models and particles call this every frame, and a
   thread cost about as much to make as the work it was given). The caller
   takes the first share itself; the workers sleep on their own semaphore
   until handed a share, and signal one shared semaphore when done. A call
   made while the pool is busy (from inside a job) runs inline. Each renderer
   library has its own pool, stopped by R_ParallelTasksShutdown before it is
   unloaded. */
#ifdef USE_SDL3
typedef SDL_Semaphore pool_sem_t;
#define POOL_SEM_WAIT(s) SDL_WaitSemaphore(s)
#define POOL_SEM_POST(s) SDL_SignalSemaphore(s)
#else
typedef SDL_sem pool_sem_t;
#define POOL_SEM_WAIT(s) SDL_SemWait(s)
#define POOL_SEM_POST(s) SDL_SemPost(s)
#endif

/* optech2: the busy flag with the compiler's atomics, not SDL's: the same
   ordering, but a thread sanitizer sees it (SDL's are in an uninstrumented
   library, so every share handed over looked like a race). A renderer's
   main-thread frontend and its render thread can both ask for the pool; the
   one that finds it busy runs its work inline */
typedef int pool_atomic_t;
#define POOL_CAS(a, old, new) Q_AtomicCompareAndSwapInt(a, old, new)
#define POOL_SET(a, v) Q_AtomicStoreInt(a, v)

static SDL_Thread *pool_threads[R_MAX_THREADS];
static pool_sem_t *pool_start[R_MAX_THREADS];
static pool_sem_t *pool_done;
static rowjob_t pool_jobs[R_MAX_THREADS];
static int pool_workers = -1; /* -1: not made yet, 0: none (run inline) */
static volatile int pool_quit;
static pool_atomic_t pool_busy;

static int
R_PoolWorker(void *p)
{
	const int index = (int)(size_t)p;

	for (;;)
	{
		POOL_SEM_WAIT(pool_start[index]);

		if (pool_quit)
		{
			break;
		}

		pool_jobs[index].fn(pool_jobs[index].row_start, pool_jobs[index].row_end, pool_jobs[index].user);
		POOL_SEM_POST(pool_done);
	}

	return 0;
}

/* the workers: one fewer than the hardware threads (the caller is one) */
static void
R_PoolStart(void)
{
	const int wanted = (int)R_NumHWThreads() - 1;
	int i;

	pool_workers = 0;
	pool_quit = 0;
	pool_done = SDL_CreateSemaphore(0);

	if (!pool_done)
	{
		return;
	}

	for (i = 0; i < wanted; i++)
	{
		char name[32];

		pool_start[i] = SDL_CreateSemaphore(0);

		if (!pool_start[i])
		{
			break;
		}

		Com_sprintf(name, sizeof(name), "render_worker_%d", i);
		pool_threads[i] = SDL_CreateThread(R_PoolWorker, name, (void *)(size_t)i);

		if (!pool_threads[i])
		{
			SDL_DestroySemaphore(pool_start[i]);
			pool_start[i] = NULL;
			break;
		}

		pool_workers++;
	}
}

/* optech2: stops the workers (a renderer calls it before it is unloaded) */
void
R_ParallelTasksShutdown(void)
{
	int i;

	if (pool_workers < 0)
	{
		return;
	}

	pool_quit = 1;

	for (i = 0; i < pool_workers; i++)
	{
		POOL_SEM_POST(pool_start[i]);
	}

	for (i = 0; i < pool_workers; i++)
	{
		SDL_WaitThread(pool_threads[i], NULL);
		SDL_DestroySemaphore(pool_start[i]);
		pool_threads[i] = NULL;
		pool_start[i] = NULL;
	}

	if (pool_done)
	{
		SDL_DestroySemaphore(pool_done);
		pool_done = NULL;
	}

	pool_workers = -1;
	POOL_SET(&pool_busy, 0);
}

void
R_ParallelTasks(size_t rows, size_t min_rows_per_task,
	void (*fn)(size_t, size_t, void *), void *user, const char *func_name)
{
	size_t chunk, t, jobcount, threads;

	(void)func_name;

	/* small, or the pool already busy (a call from inside a job, or the other
	   of the main and render threads using it): inline */
	if ((rows <= min_rows_per_task) || !POOL_CAS(&pool_busy, 0, 1))
	{
		fn(0, rows, user);
		return;
	}

	/* optech2: made by the caller holding the pool, so the main thread's
	   frontend and the render thread can't both make it */
	if (pool_workers < 0)
	{
		R_PoolStart();
	}

	threads = (size_t)pool_workers + 1;

	if (threads <= 1)
	{
		POOL_SET(&pool_busy, 0);
		fn(0, rows, user);
		return;
	}

	if ((threads * min_rows_per_task) > rows)
	{
		threads = rows / min_rows_per_task + 1;
	}

	chunk = (rows + threads - 1) / threads;
	jobcount = 0;

	/* shares 1.. to the workers, the first to this thread */
	for (t = 1; t < threads; ++t)
	{
		const size_t start = t * chunk;
		const size_t end = (start + chunk > rows) ? rows : start + chunk;

		if (start >= rows)
		{
			break;
		}

		pool_jobs[jobcount].row_start = start;
		pool_jobs[jobcount].row_end = end;
		pool_jobs[jobcount].fn = fn;
		pool_jobs[jobcount].user = user;
		POOL_SEM_POST(pool_start[jobcount]);
		++jobcount;
	}

	fn(0, (chunk < rows) ? chunk : rows, user);

	for (t = 0; t < jobcount; ++t)
	{
		POOL_SEM_WAIT(pool_done);
	}

	POOL_SET(&pool_busy, 0);
}
