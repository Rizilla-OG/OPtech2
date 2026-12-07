/*
 * optech2: the few Windows calls AMD's FSR 3 frame generation swapchain
 * (src/backends/vk/FrameInterpolationSwapchain/) uses, for Linux: critical
 * sections, events, threads and the performance counter, on pthreads and
 * CLOCK_MONOTONIC. Windows builds (MinGW too) include <windows.h> instead.
 * Same MIT licence as AMD's code (LICENSE.txt).
 */

#ifndef OPTECH2_FFX_WIN32_COMPAT_H
#define OPTECH2_FFX_WIN32_COMPAT_H

#ifdef _WIN32
#include <windows.h>
#else

#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

typedef uint32_t DWORD;
typedef uint64_t UINT64;
typedef int BOOL;
typedef void *LPVOID;
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);

#define WINAPI
#define TRUE 1
#define FALSE 0
#define INFINITE 0xFFFFFFFFu
#define TEXT(text) text
#define THREAD_PRIORITY_HIGHEST 2

typedef union
{
	int64_t QuadPart;
} LARGE_INTEGER;

/* the counter in nanoseconds */
static inline BOOL QueryPerformanceCounter(LARGE_INTEGER *counter)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	counter->QuadPart = (int64_t)now.tv_sec * 1000000000 + now.tv_nsec;
	return TRUE;
}

static inline BOOL QueryPerformanceFrequency(LARGE_INTEGER *frequency)
{
	frequency->QuadPart = 1000000000;
	return TRUE;
}

/* a Windows critical section can be entered again by the thread holding it */
typedef pthread_mutex_t CRITICAL_SECTION;

static inline void InitializeCriticalSection(CRITICAL_SECTION *section)
{
	pthread_mutexattr_t attributes;

	pthread_mutexattr_init(&attributes);
	pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(section, &attributes);
	pthread_mutexattr_destroy(&attributes);
}

static inline void EnterCriticalSection(CRITICAL_SECTION *section)
{
	pthread_mutex_lock(section);
}

static inline void LeaveCriticalSection(CRITICAL_SECTION *section)
{
	pthread_mutex_unlock(section);
}

static inline void DeleteCriticalSection(CRITICAL_SECTION *section)
{
	pthread_mutex_destroy(section);
}

/* a HANDLE is an event or a thread */
typedef struct optech2_win32_handle
{
	int is_thread;
	/* event */
	pthread_mutex_t lock;
	pthread_cond_t signalled_changed;
	int signalled;
	int manual_reset;
	/* thread */
	pthread_t thread;
	LPTHREAD_START_ROUTINE routine;
	LPVOID parameter;
	int joined;
} *HANDLE;

static inline HANDLE CreateEvent(void *security, BOOL manualReset, BOOL initialState, const char *name)
{
	HANDLE event = (HANDLE)calloc(1, sizeof(*event));

	(void)security;
	(void)name;

	if (!event)
	{
		return NULL;
	}

	pthread_mutex_init(&event->lock, NULL);
	pthread_cond_init(&event->signalled_changed, NULL);
	event->signalled = initialState ? 1 : 0;
	event->manual_reset = manualReset ? 1 : 0;
	return event;
}

static inline BOOL SetEvent(HANDLE event)
{
	pthread_mutex_lock(&event->lock);
	event->signalled = 1;
	pthread_cond_broadcast(&event->signalled_changed);
	pthread_mutex_unlock(&event->lock);
	return TRUE;
}

static inline BOOL ResetEvent(HANDLE event)
{
	pthread_mutex_lock(&event->lock);
	event->signalled = 0;
	pthread_mutex_unlock(&event->lock);
	return TRUE;
}

static inline void *optech2_win32_thread_start(void *parameter)
{
	HANDLE thread = (HANDLE)parameter;

	thread->routine(thread->parameter);
	return NULL;
}

static inline HANDLE CreateThread(void *security, size_t stackSize, LPTHREAD_START_ROUTINE routine, LPVOID parameter,
	DWORD flags, DWORD *threadId)
{
	HANDLE thread = (HANDLE)calloc(1, sizeof(*thread));

	(void)security;
	(void)stackSize;
	(void)flags;

	if (!thread)
	{
		return NULL;
	}

	thread->is_thread = 1;
	thread->routine = routine;
	thread->parameter = parameter;

	if (pthread_create(&thread->thread, NULL, optech2_win32_thread_start, thread) != 0)
	{
		free(thread);
		return NULL;
	}

	if (threadId)
	{
		*threadId = 0;
	}

	return thread;
}

/* priorities need privileges on Linux: the threads keep the normal one */
static inline BOOL SetThreadPriority(HANDLE thread, int priority)
{
	(void)thread;
	(void)priority;
	return TRUE;
}

static inline long SetThreadDescription(HANDLE thread, const wchar_t *description)
{
	(void)thread;
	(void)description;
#ifndef __APPLE__ /* optech2: macOS only names the calling thread (one argument) */
	pthread_setname_np(thread->thread, "FSR3 framegen");
#endif
	return 0;
}

/* only INFINITE waits are used */
static inline DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds)
{
	(void)milliseconds;

	if (handle->is_thread)
	{
		if (!handle->joined)
		{
			pthread_join(handle->thread, NULL);
			handle->joined = 1;
		}

		return 0;
	}

	pthread_mutex_lock(&handle->lock);

	while (!handle->signalled)
	{
		pthread_cond_wait(&handle->signalled_changed, &handle->lock);
	}

	if (!handle->manual_reset)
	{
		handle->signalled = 0;
	}

	pthread_mutex_unlock(&handle->lock);
	return 0;
}

static inline BOOL CloseHandle(HANDLE handle)
{
	if (handle->is_thread)
	{
		if (!handle->joined)
		{
			pthread_detach(handle->thread);
		}
	}
	else
	{
		pthread_cond_destroy(&handle->signalled_changed);
		pthread_mutex_destroy(&handle->lock);
	}

	free(handle);
	return TRUE;
}

#endif /* _WIN32 */

#endif /* OPTECH2_FFX_WIN32_COMPAT_H */
