/* optech2: lets AMD's FSR 2 (written for Windows) build with GCC/Clang on Linux
   and MinGW, without changing its sources. Force-included into its .cpp files. */
#pragma once

#ifndef FFX_GCC
#define FFX_GCC 1
#endif

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifdef __cplusplus
#include <codecvt> /* std::wstring_convert (deprecated, still there) */
#include <locale>
#include <string>
#endif

#ifndef _countof
#define _countof(array) (sizeof(array) / sizeof((array)[0]))
#endif

#if defined(__cplusplus) && !defined(_WIN32) /* MinGW has the _s functions */
template <size_t size>
static inline int wcscpy_s(wchar_t (&destination)[size], const wchar_t *source)
{
	wcsncpy(destination, source, size - 1);
	destination[size - 1] = L'\0';
	return 0;
}

static inline int wcstombs_s(size_t *converted, char *destination, size_t destinationSize, const wchar_t *source,
	size_t count)
{
	size_t length = wcstombs(destination, source, (count < destinationSize) ? count : destinationSize - 1);

	if (length == (size_t)-1)
	{
		length = 0;
	}

	destination[(length < destinationSize) ? length : destinationSize - 1] = '\0';

	if (converted)
	{
		*converted = length + 1;
	}

	return 0;
}

/* FSR 3's Vulkan backend: the pointer-and-size forms */
static inline int wcscpy_s(wchar_t *destination, size_t size, const wchar_t *source)
{
	wcsncpy(destination, source, size - 1);
	destination[size - 1] = L'\0';
	return 0;
}

static inline int strcpy_s(char *destination, size_t size, const char *source)
{
	strncpy(destination, source, size - 1);
	destination[size - 1] = '\0';
	return 0;
}

#define sprintf_s snprintf
#define swprintf_s swprintf
#endif

#ifdef __cplusplus
#include <cmath> /* log2 and friends, which MSVC's headers bring in on their own */
#endif
