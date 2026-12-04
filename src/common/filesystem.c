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
 * The Quake II file system, implements generic file system operations
 * as well as the .pak file format and support for .pk3 files.
 *
 * =======================================================================
 */

#ifndef _MSC_VER
#include <libgen.h>
#endif

#include "header/common.h"
#include "header/glob.h"

#ifdef USE_SYSTEM_MINIZIP
#include <minizip/unzip.h>
#else
#include "unzip/unzip.h"
#endif

#include "../client/sound/header/vorbis.h"

#define MAX_HANDLES 512
#define MAX_FILENAME 128
#define MAX_PAKS 100

#ifdef SYSTEMWIDE
#ifndef SYSTEMDIR
#define SYSTEMDIR "/usr/share/games/quake2"
#endif
#endif

typedef enum
{
	PAK_MODE_Q2,
	PAK_MODE_DK,
	PAK_MODE_DAT,
} fsPackCompress_t;

typedef struct
{
	char name[MAX_FILENAME];
	fsMode_t mode;
	FILE *file; /* Only one will be used. */
	unzFile *zip; /* (file or zip) */
	int compressed_size; /* Should be zero for original PAK files */
	fsPackCompress_t format;
} fsHandle_t;

typedef struct fsLink_s
{
	char *from;
	char *to;
	int length;
	struct fsLink_s *next;
} fsLink_t;

typedef struct
{
	char name[MAX_FILENAME];
	size_t size;
	size_t offset; /* Ignored in PK3 files. */
	size_t compressed_size; /* Should be zero for original PAK files */
	fsPackCompress_t format;
} fsPackFile_t;

typedef struct
{
	char name[MAX_OSPATH];
	size_t numFiles;
	FILE *pak;
	unzFile *pk3;
	qboolean isProtectedPak;
	fsPackFile_t *files;
} fsPack_t;

typedef struct fsSearchPath_s
{
	char path[MAX_OSPATH]; /* Only one used. */
	fsPack_t *pack; /* (path or pack) */
	struct fsSearchPath_s *next;
} fsSearchPath_t;

typedef enum
{
	PAK,
	PK3
} fsPackFormat_t;

typedef struct
{
	char *suffix;
	fsPackFormat_t format;
} fsPackTypes_t;

fsHandle_t fs_handles[MAX_HANDLES];
fsLink_t *fs_links = NULL;
fsSearchPath_t *fs_searchPaths = NULL;
fsSearchPath_t *fs_baseSearchPaths = NULL;

/* Pack formats / suffixes. */
fsPackTypes_t fs_packtypes[] = {
	// optech2: Quake 1/Half-Life WAD, Anachronox DAT and SiN packs removed
	{"pak", PAK},
	{"pk2", PK3},
	{"pk3", PK3},
	{"pkz", PK3},
	{"zip", PK3}};

char datadir[MAX_OSPATH];
char fs_gamedir[MAX_OSPATH];
qboolean file_from_protected_pak;

cvar_t *fs_basedir;
cvar_t *fs_cddir;
cvar_t *fs_gamedirvar;
cvar_t *fs_mods; /* optech2: mod folders stacked under the game folder */
static char fs_basegamedir[MAX_OSPATH]; /* optech2: where baseq2 writes (the user's folder) */
cvar_t *fs_debug;

fsHandle_t *FS_GetFileByHandle(fileHandle_t f);

// --------

// Raw search path, the actual search
// bath is build from this one.
typedef struct fsRawPath_s
{
	char path[MAX_OSPATH];
	qboolean create;
	struct fsRawPath_s *next;
} fsRawPath_t;

fsRawPath_t *fs_rawPath;

// --------

#if _WIN32
/*
 * We need some trickery to make minizip Unicode compatible...
 */

#include <windows.h>

#ifdef USE_SYSTEM_MINIZIP
#include <minizip/ioapi.h>
#else
#include "unzip/ioapi.h"
#endif

zlib_filefunc_def zlib_file_api;

static voidpf ZCALLBACK
fopen_file_func_utf(voidpf opaque, const char *filename, int mode)
{
	FILE *file = NULL;
	WCHAR *mode_fopen = NULL;
	WCHAR wfilename[MAX_OSPATH * 2];

	if ((mode & ZLIB_FILEFUNC_MODE_READWRITEFILTER) == ZLIB_FILEFUNC_MODE_READ)
	{
		mode_fopen = L"rb";
	}
	else if (mode & ZLIB_FILEFUNC_MODE_EXISTING)
	{
		mode_fopen = L"r+b";
	}
	else if (mode & ZLIB_FILEFUNC_MODE_CREATE)
	{
		mode_fopen = L"wb";
	}

	if (!((filename == NULL) || (mode_fopen == NULL)))
	{
		MultiByteToWideChar(CP_UTF8, 0, filename, -1, wfilename, ARRLEN(wfilename));
		file = _wfopen((const wchar_t *)wfilename, mode_fopen);
	}

	return file;
}
#endif

// --------

/*
 * All of Quake's data access is through a hierchal file system, but the
 * contents of the file system can be transparently merged from several
 * sources.
 *
 * The "base directory" is the path to the directory holding the quake.exe and
 * all game directories.  The sys_* files pass this to host_init in
 * quakeparms_t->basedir.  This can be overridden with the "-basedir" command
 * line parm to allow code debugging in a different directory.  The base
 * directory is only used during filesystem initialization.
 *
 * The "game directory" is the first tree on the search path and directory that
 * all generated files (savegames, screenshots, demos, config files) will be
 * saved to.  This can be overridden with the "-game" command line parameter.
 * The game directory can never be changed while quake is executing.  This is
 * a precacution against having a malicious server instruct clients to write
 * files over areas they shouldn't.
 *
 */

static int
FS_FileLength(FILE *f)
{
	int pos; /* Current position. */
	int end; /* End of file. */

	pos = ftell(f);
	if (pos < 0)
	{
		Com_Printf("%s: refusing to ftell\n", __func__);
		return -1;
	}

	if (fseek(f, 0, SEEK_END))
	{
		Com_Printf("%s: seek failed", __func__);
		return -1;
	}

	end = ftell(f);

	if (fseek(f, pos, SEEK_SET))
	{
		Com_Printf("%s: seek failed", __func__);
		return -1;
	}

	return end;
}

/*
 * Creates any directories needed to store the given filename.
 */
void
FS_CreatePath(const char *path)
{
	char *cur; /* Current '/'. */
	const char *old; /* Old '/'. */
	char dir_path[MAX_OSPATH];

	FS_DPrintf("%s(%s)\n", __func__, path);

	if (strstr(path, "..") != NULL)
	{
		Com_Printf("WARNING: refusing to create relative path '%s'.\n", path);
		return;
	}

	Q_strlcpy(dir_path, path, sizeof(dir_path));

	old = cur = dir_path;

	while (cur != NULL)
	{
		if ((cur - old) > 1)
		{
			*cur = '\0';
			Sys_Mkdir(dir_path);
			*cur = '/';
		}

		old = cur;
		cur = strchr(cur + 1, '/');
	}
}

void
FS_DPrintf(const char *format, ...)
{
	char msg[1024];
	va_list argPtr;

	if (fs_debug->value != 1)
	{
		return;
	}

	va_start(argPtr, format);
	vsnprintf(msg, sizeof(msg), format, argPtr);
	va_end(argPtr);

	Com_Printf("%s", msg);
}

const char *
FS_Gamedir(void)
{
	return fs_gamedir;
}

/*
 * Finds a free fileHandle_t.
 */
static fsHandle_t *
FS_HandleForFile(const char *path, fileHandle_t *f)
{
	int i;
	fsHandle_t *handle;

	handle = fs_handles;

	for (i = 0; i < MAX_HANDLES; i++, handle++)
	{
		if ((handle->file == NULL) && (handle->zip == NULL))
		{
			Q_strlcpy(handle->name, path, sizeof(handle->name));
			*f = i + 1;
			return handle;
		}
	}

	/* Failed. */
	Com_Error(ERR_DROP, "%s: none free", __func__);

	return NULL;
}

/*
 * Returns a fsHandle_t * for the given fileHandle_t.
 */
fsHandle_t *
FS_GetFileByHandle(fileHandle_t f)
{
	if ((f < 0) || (f > MAX_HANDLES))
	{
		Com_Error(ERR_DROP, "%s: out of range", __func__);
		return NULL;
	}

	if (f == 0)
	{
		f++;
	}

	return &fs_handles[f - 1];
}

/*
 * Other dll's can't just call fclose() on files returned by FS_FOpenFile.
 */
void
FS_FCloseFile(fileHandle_t f)
{
	fsHandle_t *handle;

	handle = FS_GetFileByHandle(f);

	if (handle->file)
	{
		fclose(handle->file);
	}
	else if (handle->zip)
	{
		unzCloseCurrentFile(handle->zip);
		unzClose(handle->zip);
	}

	memset(handle, 0, sizeof(*handle));
}

static int
FS_SortPackCompare(const void *p1, const void *p2)
{
	const fsPackFile_t *file1, *file2;

	file1 = (fsPackFile_t *)p1;
	file2 = (fsPackFile_t *)p2;
	return Q_stricmp(file1->name, file2->name);
}

static void
FS_SortPack(fsPack_t *pak)
{
	qsort(pak->files, pak->numFiles, sizeof(fsPackFile_t), FS_SortPackCompare);
}

static int
FS_PackQuickSearch(const fsPack_t *pak, const char *name)
{
	int start, end;

	start = 0;
	end = pak->numFiles - 1;

	while (start <= end)
	{
		int i, res;

		i = start + (end - start) / 2;

		res = Q_stricmp(pak->files[i].name, name);
		if (res == 0)
		{
			return i;
		}
		else if (res < 0)
		{
			start = i + 1;
		}
		else
		{
			end = i - 1;
		}
	}

	return -1;
}

/* optech2: while a map loads, each loose folder's listing is read once and
   kept, so a file that isn't there (every image tries png, tga, jpg and its
   own type in every folder: tens of thousands of failed opens on a big map)
   is answered without asking the system. Cleared when loading ends, so files
   written later (saves, configs, downloads) are always found. */
typedef struct fsDirListing_s
{
	char *dir;
	char **names; /* lowercase, sorted; none when the folder doesn't exist */
	int count;
	struct fsDirListing_s *next;
} fsDirListing_t;

#define FS_DIR_LISTING_BUCKETS 256
static fsDirListing_t *fs_dirListings[FS_DIR_LISTING_BUCKETS];
static qboolean fs_dirListingsOn;

static int
FS_CompareNames(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static unsigned
FS_HashDir(const char *dir)
{
	unsigned hash = 2166136261u;

	while (*dir)
	{
		hash = (hash ^ (unsigned char)*dir++) * 16777619u;
	}

	return hash % FS_DIR_LISTING_BUCKETS;
}

static const fsDirListing_t *
FS_DirListing(const char *dir)
{
	const unsigned bucket = FS_HashDir(dir);
	fsDirListing_t *listing;
	char pattern[MAX_OSPATH];
	strlist_t files;
	int i;

	for (listing = fs_dirListings[bucket]; listing; listing = listing->next)
	{
		if (!strcmp(listing->dir, dir))
		{
			return listing;
		}
	}

	listing = calloc(1, sizeof(*listing));

	if (!listing)
	{
		return NULL;
	}

	listing->dir = strdup(dir);
	Com_sprintf(pattern, sizeof(pattern), "%s/*", dir);
	files = FS_ListFiles(pattern, 0, 0);

	if (files.num > 0)
	{
		listing->names = malloc(files.num * sizeof(char *));
	}

	for (i = 0; listing->names && (i < files.num); i++)
	{
		const char *base = files.data[i];
		const char *slash = strrchr(base, '/');
		const char *backslash = strrchr(base, '\\');

		if (backslash > slash)
		{
			slash = backslash;
		}

		listing->names[listing->count] = strdup(slash ? slash + 1 : base);

		if (listing->names[listing->count])
		{
			Q_strlwr(listing->names[listing->count]);
			listing->count++;
		}
	}

	StrList_Free(&files);
	qsort(listing->names, listing->count, sizeof(char *), FS_CompareNames);
	listing->next = fs_dirListings[bucket];
	fs_dirListings[bucket] = listing;

	return listing;
}

/* false only when the folder listing says the file can't be there */
static qboolean
FS_LooseMayExist(const char *searchPath, const char *name)
{
	char dir[MAX_OSPATH], file[MAX_OSPATH];
	const char *key = file;
	const char *slash = strrchr(name, '/');
	const fsDirListing_t *listing;

	/* a name with backslashes (Windows opens those as folders): not split here,
	   so just open it */
	if (!fs_dirListingsOn || strchr(name, '\\'))
	{
		return true;
	}

	if (slash)
	{
		Com_sprintf(dir, sizeof(dir), "%s/%.*s", searchPath, (int)(slash - name), name);
		Q_strlcpy(file, slash + 1, sizeof(file));
	}
	else
	{
		Q_strlcpy(dir, searchPath, sizeof(dir));
		Q_strlcpy(file, name, sizeof(file));
	}

	Q_strlwr(file);

	/* the folder as asked for, then all lowercase (as the open tries) */
	listing = FS_DirListing(dir);

	if (!listing || (listing->count && bsearch(&key, listing->names, listing->count, sizeof(char *), FS_CompareNames)))
	{
		return true;
	}

	Q_strlwr(dir + strlen(searchPath));
	listing = FS_DirListing(dir);

	return !listing || (listing->count && bsearch(&key, listing->names, listing->count, sizeof(char *), FS_CompareNames));
}

/* optech2: start keeping folder listings (a map load) */
void
FS_BeginLoadCache(void)
{
	FS_EndLoadCache();
	fs_dirListingsOn = true;
}

/* optech2: forget them (loading ended) */
void
FS_EndLoadCache(void)
{
	int bucket, i;

	for (bucket = 0; bucket < FS_DIR_LISTING_BUCKETS; bucket++)
	{
		while (fs_dirListings[bucket])
		{
			fsDirListing_t *listing = fs_dirListings[bucket];

			fs_dirListings[bucket] = listing->next;

			for (i = 0; i < listing->count; i++)
			{
				free(listing->names[i]);
			}

			free(listing->names);
			free(listing->dir);
			free(listing);
		}
	}

	fs_dirListingsOn = false;
}

/*
 * Finds the file in the search path. Returns filesize and an open FILE *. Used
 * for streaming data out of either a pak file or a seperate file.
 */
int
FS_FOpenFile(const char *rawname, fileHandle_t *f, qboolean gamedir_only)
{
	char path[MAX_OSPATH], lwrName[MAX_OSPATH];
	fsHandle_t *handle;
	fsPack_t *pack;
	fsSearchPath_t *search;
	int input, output;

	*f = 0;

	// Remove self references and empty dirs from the requested path.
	// ZIPs and PAKs don't support them, but they may be hardcoded in
	// some custom maps or models.
	char name[MAX_OSPATH] = {0};
	size_t namelen = strlen(rawname);
	if (namelen > sizeof(name) - 1)
	{
		Com_Printf("%s: used unexpectly long name: %s\n", __func__, rawname);
		return -1;
	}

	for (input = 0, output = 0; input < namelen; input++)
	{
		// Remove self reference.
		if (rawname[input] == '.')
		{
			if (output > 0)
			{
				// Inside the path.
				if (name[output - 1] == '/' && rawname[input + 1] == '/')
				{
					input++;
					continue;
				}
			}
			else
			{
				// At the beginning. Note: This is save because the Quake II
				// VFS doesn't have a current working dir. Paths are always
				// absolute.
				if (rawname[input + 1] == '/')
				{
					continue;
				}
			}
		}

		// Empty dir.
		if (rawname[input] == '/')
		{
			if (rawname[input + 1] == '/')
			{
				continue;
			}
		}

		// Paths starting with a /. I'm not sure if this is
		// a problem. It shouldn't hurt to remove the leading
		// slash, though.
		if (rawname[input] == '/' && output == 0)
		{
			continue;
		}

		name[output] = rawname[input];
		output++;
	}

	file_from_protected_pak = false;
	handle = FS_HandleForFile(name, f);
	Q_strlcpy(handle->name, name, sizeof(handle->name));
	handle->mode = FS_READ;

	/* Search through the path, one element at a time. */
	for (search = fs_searchPaths; search; search = search->next)
	{
		if (gamedir_only)
		{
			if (strstr(search->path, FS_Gamedir()) == NULL)
			{
				continue;
			}
		}

		// Evil hack for maps.lst and players/
		// TODO: A flag to ignore paks would be better
		if ((strcmp(fs_gamedirvar->string, "") == 0) && search->pack)
		{
			if ((!strcmp(name, "maps.lst")) || (!strncmp(name, "players/", 8)))
			{
				if (FS_FileInGamedir(name))
				{
					continue;
				}
			}
		}

		/* Search inside a pack file. */
		if (search->pack)
		{
			int i;

			pack = search->pack;
			i = FS_PackQuickSearch(pack, handle->name);

			if (i >= 0)
			{
				/* Found it! */
				if (fs_debug->value)
				{
					Com_Printf("%s: '%s' (found in '%s').\n",
						__func__, handle->name, pack->name);
				}

				// save the name with *correct case* in the handle
				// (relevant for savegames, when starting map with wrong case but it's still found
				//  because it's from pak, but save/bla/MAPname.sav/sv2 will have wrong case and can't be found then)
				Q_strlcpy(handle->name, pack->files[i].name, sizeof(handle->name));
				handle->compressed_size = 0;
				handle->format = PAK_MODE_Q2;

				if (pack->pak)
				{
					/* PAK and DAT */
					if (pack->isProtectedPak)
					{
						file_from_protected_pak = true;
					}

					handle->file = Q_fopen(pack->name, "rb");

					if (handle->file)
					{
						handle->compressed_size = pack->files[i].compressed_size;
						handle->format = pack->files[i].format;
						if (fseek(handle->file, pack->files[i].offset, SEEK_SET))
						{
							Com_Printf("%s: '%s' seek failed", __func__, handle->name);
							return 0;
						}

						return pack->files[i].size;
					}
				}
				else if (pack->pk3)
				{
					/* PK3 */
					if (pack->isProtectedPak)
					{
						file_from_protected_pak = true;
					}

#ifdef _WIN32
					handle->zip = unzOpen2(pack->name, &zlib_file_api);
#else
					handle->zip = unzOpen(pack->name);
#endif

					if (handle->zip)
					{
						if (unzLocateFile(handle->zip, handle->name, 2) == UNZ_OK)
						{
							if (unzOpenCurrentFile(handle->zip) == UNZ_OK)
							{
								return pack->files[i].size;
							}
						}

						unzClose(handle->zip);
					}
				}

				Com_Error(ERR_FATAL, "Couldn't reopen '%s'", pack->name);
				return 0;
			}
		}
		else
		{
			/* Search in a directory tree. */
			if (!FS_LooseMayExist(search->path, handle->name)) /* optech2 */
			{
				continue;
			}

			Com_sprintf(path, sizeof(path), "%s/%s", search->path, handle->name);

			handle->file = Q_fopen(path, "rb");

			if (!handle->file)
			{
				Com_sprintf(lwrName, sizeof(lwrName), "%s", handle->name);
				Q_strlwr(lwrName);
				Com_sprintf(path, sizeof(path), "%s/%s", search->path, lwrName);
				handle->file = Q_fopen(path, "rb");
			}

			if (handle->file)
			{
				if (fs_debug->value)
				{
					Com_Printf("%s: '%s' (found in '%s').\n",
						__func__, handle->name, search->path);
				}

				return FS_FileLength(handle->file);
			}
		}
	}
	if (fs_debug->value)
	{
		Com_Printf("%s: couldn't find '%s'.\n", __func__, handle->name);
	}

	/* Couldn't open, so free the handle. */
	memset(handle, 0, sizeof(*handle));
	*f = 0;
	return -1;
}

static int
FS_DecompressFile(void *buffer, int size, const fsHandle_t *handle)
{
	if (handle->compressed_size)
	{
		unsigned long uncompressed_size;
		byte *compressed_buffer;

		compressed_buffer = malloc(handle->compressed_size);
		uncompressed_size = size;
		if (!compressed_buffer)
		{
			Com_Error(ERR_FATAL, "%s: can't allocate space for '%s'",
				__func__, handle->name);
			return 0;
		}

		memcpy(compressed_buffer, buffer, handle->compressed_size);

		if (handle->format == PAK_MODE_DAT)
		{
			int status;

			status = uncompress(buffer, &uncompressed_size, compressed_buffer,
				handle->compressed_size);

			free(compressed_buffer);

			if (status != MZ_OK)
			{
				Com_Error(ERR_FATAL, "%s: can't decompress file '%s'",
					__func__, handle->name);
				return 0;
			}
		}
		else if (handle->format == PAK_MODE_DK)
		{
			int read = 0;
			int written = 0;

			while ((read < handle->compressed_size) && (written < size))
			{
				byte x;

				x = compressed_buffer[read];
				++read;

				/* x + 1 bytes of uncompressed data */
				if (x < 64)
				{
					if ((written + x + 1) > size)
					{
						free(compressed_buffer);
						Com_Error(ERR_FATAL, "%s: can't decompress file '%s'",
							__func__, handle->name);
						return 0;
					}

					memmove((byte *)buffer + written, compressed_buffer + read, x + 1);

					read += x + 1;
					written += x + 1;
				}
				/* x - 62 zeros */
				else if (x < 128)
				{
					if ((written + x - 62) > size)
					{
						free(compressed_buffer);
						Com_Error(ERR_FATAL, "%s: can't decompress file '%s'",
							__func__, handle->name);
						return 0;
					}

					memset((byte *)buffer + written, 0, x - 62);

					written += x - 62;
				}
				/* x - 126 times the next byte */
				else if (x < 192)
				{
					if ((written + x - 126) > size)
					{
						free(compressed_buffer);
						Com_Error(ERR_FATAL, "%s: can't decompress file '%s'",
							__func__, handle->name);
						return 0;
					}

					memset((byte *)buffer + written, compressed_buffer[read], x - 126);

					++read;
					written += x - 126;
				}
				/* Reference previously uncompressed data */
				else if (x < 254)
				{
					if ((written + x - 190) > size)
					{
						free(compressed_buffer);
						Com_Error(ERR_FATAL, "%s: can't decompress file '%s'",
							__func__, handle->name);
						return 0;
					}

					memmove((byte *)buffer + written, ((byte *)buffer + written) - ((int)compressed_buffer[read] + 2), x - 190);

					++read;
					written += x - 190;
				}
				/* Terminate */
				else if (x == 255)
				{
					break;
				}
			}

			free(compressed_buffer);
		}
		else
		{
			free(compressed_buffer);
			Com_Error(ERR_FATAL, "%s: unknown compression format '%s'",
				__func__, handle->name);
			return 0;
		}
	}

	return size;
}

/*
 * Properly handles partial reads.
 */
int
FS_Read(void *buffer, int size, fileHandle_t f)
{
	qboolean tried = false; /* Tried to read from a CD. */
	byte *buf, *compressed_buf; /* Buffer. */
	int r; /* Number of bytes read. */
	int remaining; /* Remaining bytes. */
	fsHandle_t *handle; /* File handle. */

	handle = FS_GetFileByHandle(f);

	buf = (byte *)buffer;
	compressed_buf = (byte *)buffer;

	/* Read. */
	if (handle->compressed_size)
	{
		remaining = handle->compressed_size;
		if (size < handle->compressed_size)
		{
			/* compressed chunk bigger than provided buffer */
			compressed_buf = malloc(handle->compressed_size);
			if (!compressed_buf)
			{
				Com_Error(ERR_DROP, "%s: can't allocate compressed buffer\n",
					__func__);
				return 0;
			}

			memset(compressed_buf, 0, handle->compressed_size);
			buf = compressed_buf;
		}
	}
	else
	{
		remaining = size;
	}

	while (remaining)
	{
		if (handle->file)
		{
			r = fread(buf, 1, remaining, handle->file);
		}
		else if (handle->zip)
		{
			r = unzReadCurrentFile(handle->zip, buf, remaining);
		}
		else
		{
			if (buffer != compressed_buf)
			{
				free(compressed_buf);
			}
			return 0;
		}

		if (r == 0)
		{
			if (!tried)
			{
				/* Might tried to read from a CD. */
				tried = true;
			}
			else
			{
				if (buffer != compressed_buf)
				{
					free(compressed_buf);
				}

				/* Already tried once. */
				Com_Error(ERR_FATAL, "%s: 0 bytes read from '%s'",
					__func__, handle->name);
				return size - remaining;
			}
		}
		else if (r == -1)
		{
			if (buffer != compressed_buf)
			{
				free(compressed_buf);
			}

			Com_Error(ERR_FATAL, "%s: -1 bytes read from '%s'",
				__func__, handle->name);
			return 0;
		}

		remaining -= r;
		buf += r;
	}

	remaining = FS_DecompressFile(compressed_buf, size, handle);
	if (buffer != compressed_buf)
	{
		memcpy(buffer, compressed_buf, size);
		free(compressed_buf);
	}
	return remaining;
}

/*
 * Properly handles partial reads of size up to count times. No error if it
 * can't read.
 */
int
FS_FRead(void *buffer, int size, int count, fileHandle_t f)
{
	qboolean tried = false; /* Tried to read from a CD. */
	byte *buf, *compressed_buf; /* Buffer. */
	int loops; /* Loop indicator. */
	int r; /* Number of bytes read. */
	int remaining; /* Remaining bytes. */
	fsHandle_t *handle; /* File handle. */

	handle = FS_GetFileByHandle(f);

	/* Read. */
	loops = count;
	buf = (byte *)buffer;
	compressed_buf = (byte *)buffer;

	if (handle->compressed_size && size < handle->compressed_size)
	{
		/* compressed chunk bigger than provided buffer */
		compressed_buf = malloc(handle->compressed_size);
		if (!compressed_buf)
		{
			Com_Error(ERR_DROP, "%s: can't allocate compressed buffer\n",
				__func__);
			return 0;
		}

		buf = compressed_buf;
	}

	while (loops)
	{
		/* Read in chunks. */
		if (handle->compressed_size)
		{
			remaining = handle->compressed_size;
		}
		else
		{
			remaining = size;
		}

		while (remaining)
		{
			if (handle->file)
			{
				r = fread(buf, 1, remaining, handle->file);
			}
			else if (handle->zip)
			{
				r = unzReadCurrentFile(handle->zip, buf, remaining);
			}
			else
			{
				if (buffer != compressed_buf)
				{
					free(compressed_buf);
				}
				return 0;
			}

			if (r == 0)
			{
				if (!tried)
				{
					/* Might tried to read from a CD. */
					tried = true;
				}
				else
				{
					if (buffer != compressed_buf)
					{
						memcpy(buffer, compressed_buf, size - remaining);
						free(compressed_buf);
					}

					/* Already tried once. */
					return size - remaining;
				}
			}
			else if (r == -1)
			{
				if (buffer != compressed_buf)
				{
					free(compressed_buf);
				}

				Com_Error(ERR_FATAL,
					"%s: -1 bytes read from '%s'",
					__func__, handle->name);
				return 0;
			}

			remaining -= r;
			buf += r;
		}

		loops--;
	}

	remaining = FS_DecompressFile(compressed_buf, size, handle);
	if (buffer != compressed_buf)
	{
		memcpy(buffer, compressed_buf, size);
		free(compressed_buf);
	}
	return remaining;
}

/*
 * Filename is reletive to the quake search path
 * A null buffer will just return the file length
 * pad adds bytes at the end of the buffer
 * The buffer must be freed by the caller with FS_FreeFile
 */
int
FS_LoadFile2(const char *path, void **buffer, int pad)
{
	fileHandle_t f;
	int size;

	size = FS_FOpenFile(path, &f, false);

	if (size <= 0)
	{
		if (!size)
		{
			FS_FCloseFile(f);
		}

		if (buffer)
		{
			*buffer = NULL;
		}

		return size;
	}

	if (buffer)
	{
		*buffer = Z_Malloc(size + (pad < 0 ? 0 : pad));
		FS_Read(*buffer, size, f);
	}

	FS_FCloseFile(f);

	return size;
}

int
FS_LoadFile(const char *path, void **buffer)
{
	return FS_LoadFile2(path, buffer, 1); /* safety null byte */
}

void
FS_FreeFile(void *buffer)
{
	if (buffer == NULL)
	{
		FS_DPrintf("FS_FreeFile: NULL buffer.\n");
		return;
	}

	Z_Free(buffer);
}

static fsRawPath_t *
FS_FreeRawPaths(fsRawPath_t *start, const fsRawPath_t *end)
{
	fsRawPath_t *cur = start;
	fsRawPath_t *next;

	while (cur != end)
	{
		next = cur->next;
		Z_Free(cur);
		cur = next;
	}

	return cur;
}

static fsSearchPath_t *
FS_FreeSearchPaths(fsSearchPath_t *start, const fsSearchPath_t *end)
{
	fsSearchPath_t *cur = start;
	fsSearchPath_t *next;

	while (cur != end)
	{
		if (cur->pack)
		{
			if (cur->pack->pak)
			{
				fclose(cur->pack->pak);
			}

			if (cur->pack->pk3)
			{
				unzClose(cur->pack->pk3);
			}

			Z_Free(cur->pack->files);
			Z_Free(cur->pack);
		}

		next = cur->next;
		Z_Free(cur);
		cur = next;
	}

	return cur;
}

/*
 * Takes an explicit (not game tree related) path to a pak file.
 *
 * Loads the header and directory, adding the files at the beginning of the
 * list so they override previous pack files.
 */
static fsPack_t *
FS_LoadPAKQ2(dpackheader_t *header, FILE *handle, const char *packPath)
{
	int i; /* Loop counter. */
	size_t numFiles; /* Number of files in PAK. */
	fsPackFile_t *files; /* List of files in PAK. */
	fsPack_t *pack; /* PAK file. */
	dpackfile_t *info = NULL; /* PAK info. */

	numFiles = header->dirlen / sizeof(*info);

	if (numFiles == 0)
	{
		fclose(handle);
		Com_Error(ERR_FATAL, "%s: '%s' is too short.",
			__func__, packPath);
		return NULL;
	}

	info = malloc(header->dirlen);
	if (!info)
	{
		fclose(handle);
		Com_Error(ERR_FATAL, "%s: '%s' is to big for read %d",
			__func__, packPath, header->dirlen);
		return NULL;
	}

	files = Z_Malloc(numFiles * sizeof(fsPackFile_t));

	if (fseek(handle, header->dirofs, SEEK_SET))
	{
		free(info);
		Z_Free(files);
		Com_Error(ERR_FATAL, "%s: '%s' seek failed", __func__, packPath);
		return NULL;
	}

	if (fread(info, header->dirlen, 1, handle) != 1)
	{
		free(info);
		Z_Free(files);
		Com_Error(ERR_FATAL, "%s: '%s' is too short", __func__, packPath);
		return NULL;
	}

	/* Parse the directory. */
	for (i = 0; i < numFiles; i++)
	{
		/* files.name: 128, info.name: 56 */
		memcpy(files[i].name, info[i].name, sizeof(info[i].name));
		files[i].name[sizeof(info[i].name)] = 0;
		files[i].offset = LittleLong(info[i].filepos);
		files[i].size = LittleLong(info[i].filelen);
		files[i].compressed_size = 0;
		files[i].format = PAK_MODE_Q2;
	}
	free(info);

	pack = Z_Malloc(sizeof(fsPack_t));
	Q_strlcpy(pack->name, packPath, sizeof(pack->name));
	pack->pak = handle;
	pack->pk3 = NULL;
	pack->numFiles = numFiles;
	pack->files = files;

	Com_Printf("Added packfile '%s' (" YQ2_COM_PRIdS " files).\n",
		pack->name, numFiles);

	return pack;
}

/*
 * Takes an explicit (not game tree related) path to a pak file.
 *
 * Loads the header and directory, adding the files at the beginning of the
 * list so they override previous pack files.
 */
static fsPack_t *
FS_LoadPAK(const char *packPath)
{
	FILE *handle; /* File handle. */
	dpackheader_t header; /* PAK file header. */

	handle = Q_fopen(packPath, "rb");

	if (handle == NULL)
	{
		return NULL;
	}

	if (fread(&header, sizeof(dpackheader_t), 1, handle) != 1)
	{
		fclose(handle);
		Com_Error(ERR_FATAL, "%s: '%s' too short file",
			__func__, packPath);
		return NULL;
	}

	if (LittleLong(header.ident) != IDPAKHEADER)
	{
		fclose(handle);
		Com_Error(ERR_FATAL, "%s: '%s' is not a pack file",
			__func__, packPath);
		return NULL;
	}

	header.dirofs = LittleLong(header.dirofs);
	header.dirlen = LittleLong(header.dirlen);

	if ((header.dirlen <= 0) || (header.dirofs < 0))
	{
		fclose(handle);
		Com_Error(ERR_FATAL, "%s: '%s' is too short.",
			__func__, packPath);
		return NULL;
	}

	if ((header.dirlen % sizeof(dpackfile_t)) == 0)
	{
		return FS_LoadPAKQ2(&header, handle, packPath);
	}

	fclose(handle);

	Com_Printf("WARNING: skipped unsupported '%s' PAK format.\n",
		packPath);

	return NULL;
}

/*
 * Takes an explicit (not game tree related) path to a pack file.
 *
 * Loads the header and directory, adding the files at the beginning of the list
 * so they override previous pack files.
 */
static fsPack_t *
FS_LoadPK3(const char *packPath)
{
	int i = 0; /* Loop counter. */
	size_t numFiles; /* Number of files in PK3. */
	int status; /* Error indicator. */
	fsPackFile_t *files; /* List of files in PK3. */
	fsPack_t *pack; /* PK3 file. */
	unzFile *handle; /* Zip file handle. */
	unz_file_info info; /* Zip file info. */
	unz_global_info global; /* Zip file global info. */

#ifdef _WIN32
	handle = unzOpen2(packPath, &zlib_file_api);
#else
	handle = unzOpen(packPath);
#endif

	if (handle == NULL)
	{
		return NULL;
	}

	if (unzGetGlobalInfo(handle, &global) != UNZ_OK)
	{
		unzClose(handle);
		Com_Error(ERR_FATAL, "%s: '%s' is not a pack file", __func__, packPath);
		return NULL;
	}

	if (global.number_entry == 0) /* optech2: unsigned */
	{
		unzClose(handle);
		Com_Error(ERR_FATAL, "%s: '%s' has " YQ2_COM_PRIdS " files",
			__func__, packPath, global.number_entry);
		return NULL;
	}

	numFiles = global.number_entry;
	files = Z_Malloc(numFiles * sizeof(fsPackFile_t));

	/* Parse the directory. */
	status = unzGoToFirstFile(handle);

	while (status == UNZ_OK && i < numFiles)
	{
		char fileName[MAX_FILENAME] = {0}; /* File name. */

		unzGetCurrentFileInfo(handle, &info, fileName, sizeof(fileName),
			NULL, 0, NULL, 0);
		Q_strlcpy(files[i].name, fileName, sizeof(files[i].name));
		files[i].offset = -1; /* Not used in ZIP files */
		files[i].size = info.uncompressed_size;
		i++;
		status = unzGoToNextFile(handle);
	}

	pack = Z_Malloc(sizeof(fsPack_t));
	Q_strlcpy(pack->name, packPath, sizeof(pack->name));
	pack->pak = NULL;
	pack->pk3 = handle;
	pack->numFiles = numFiles;
	pack->files = files;

	Com_Printf("Added packfile '%s' (" YQ2_COM_PRIdS " files).\n",
		pack->name, numFiles);

	return pack;
}

/*
 * Allows enumerating all of the directories in the search path.
 */
const char *
FS_NextPath(const char *prevPath)
{
	const fsSearchPath_t *search;
	const char *prev;

	if (prevPath == NULL)
	{
		return fs_gamedir;
	}

	prev = fs_gamedir;

	for (search = fs_searchPaths; search; search = search->next)
	{
		if (search->pack != NULL)
		{
			continue;
		}

		if (prevPath == prev)
		{
			return search->path;
		}

		prev = search->path;
	}

	return NULL;
}

static void
FS_Path_f(void)
{
	int i;
	int totalFiles = 0;
	fsSearchPath_t *search;
	fsHandle_t *handle;
	fsLink_t *link;

	Com_Printf("Current search path:\n");

	for (search = fs_searchPaths; search; search = search->next)
	{
		if (search->pack != NULL)
		{
			Com_Printf("%s (" YQ2_COM_PRIdS " files)\n", search->pack->name,
				search->pack->numFiles);
			totalFiles += search->pack->numFiles;
		}
		else
		{
			Com_Printf("%s\n", search->path);
		}
	}

	Com_Printf("\n");

	Com_Printf("Raw search paths:\n");
	for (fsRawPath_t *raw = fs_rawPath; raw != NULL; raw = raw->next)
	{
		Com_Printf("%s\n", raw->path);
	}

	Com_Printf("\n");

	for (i = 0, handle = fs_handles; i < MAX_HANDLES; i++, handle++)
	{
		if ((handle->file != NULL) || (handle->zip != NULL))
		{
			Com_Printf("Handle %i: '%s'.\n", i + 1, handle->name);
		}
	}

	for (i = 0, link = fs_links; link; i++, link = link->next)
	{
		Com_Printf("Link %i: '%s' -> '%s'.\n", i, link->from, link->to);
	}

	Com_Printf("----------------------\n");

	Com_Printf("%i files in PAK/PK2/PK3/ZIP files.\n", totalFiles);
}

/*
 * Creates a filelink_t.
 */
static void
FS_Link_f(void)
{
	fsLink_t *l, **prev;

	if (Cmd_Argc() != 3)
	{
		Com_Printf("USAGE: link <from> <to>\n");
		return;
	}

	/* See if the link already exists. */
	prev = &fs_links;

	for (l = fs_links; l != NULL; l = l->next)
	{
		if (strcmp(l->from, Cmd_Argv(1)) == 0)
		{
			Z_Free(l->to);

			if (strlen(Cmd_Argv(2)) == 0)
			{
				/* Delete it. */
				*prev = l->next;
				Z_Free(l->from);
				Z_Free(l);
				return;
			}

			l->to = CopyString(Cmd_Argv(2));
			return;
		}

		prev = &l->next;
	}

	/* Create a new link. */
	l = Z_Malloc(sizeof(*l));
	l->next = fs_links;
	fs_links = l;
	l->from = CopyString(Cmd_Argv(1));
	l->length = strlen(l->from);
	l->to = CopyString(Cmd_Argv(2));
}

/*
 * Create a list of files that match a criteria.
 */
strlist_t
FS_ListFiles(const char *findname,
	unsigned musthave, unsigned canthave)
{
	strlist_t list;
	const char *s;

	StrList_Init(&list, 0);

	s = Sys_FindFirst(findname, musthave, canthave);

	while (s)
	{
		if (s[strlen(s) - 1] != '.')
		{
			StrList_Append(&list, s);
		}

		s = Sys_FindNext(musthave, canthave);
	}

	Sys_FindClose();

	return list;
}

/*
 * Compare file attributes (musthave and canthave) in packed files. If
 * "output" is not NULL, "size" is greater than zero and the file matches the
 * attributes then a copy of the matching string will be placed there (with
 * SFF_SUBDIR it changes).
 */
static qboolean
ComparePackFiles(const char *findname, const char *name, unsigned musthave,
	unsigned canthave, char *output, int size)
{
	qboolean retval;
	char *ptr;
	char buffer[MAX_OSPATH];

	Q_strlcpy(buffer, name, sizeof(buffer));

	if ((canthave & SFF_SUBDIR) && (name[strlen(name) - 1] == '/'))
	{
		return false;
	}

	if (musthave & SFF_SUBDIR)
	{
		if ((ptr = strrchr(buffer, '/')) != NULL)
		{
			*ptr = '\0';
		}
		else
		{
			return false;
		}
	}

	if ((musthave & SFF_HIDDEN) || (canthave & SFF_HIDDEN))
	{
		if ((ptr = strrchr(buffer, '/')) == NULL)
		{
			ptr = buffer;
		}

		if (((musthave & SFF_HIDDEN) && (ptr[1] != '.')) ||
			((canthave & SFF_HIDDEN) && (ptr[1] == '.')))
		{
			return false;
		}
	}

	if (canthave & SFF_RDONLY)
	{
		return false;
	}

	retval = glob_match((char *)findname, buffer);

	if (retval && (output != NULL))
	{
		Q_strlcpy(output, buffer, size);
	}

	return retval;
}

/*
 * Create a list of files that match a criteria.
 * Searchs are relative to the game directory and use all the search paths
 * including .pak and .pk3 files.
 */
strlist_t
FS_ListFiles2(const char *findname,
	unsigned musthave, unsigned canthave)
{
	strlist_t list;
	fsSearchPath_t *search;

	StrList_Init(&list, 0);

	for (search = fs_searchPaths; search != NULL; search = search->next)
	{
		strlist_t tmplist;
		char path[MAX_OSPATH];
		size_t splen;
		int i;

		if (search->pack)
		{
			if (canthave & SFF_INPACK)
			{
				continue;
			}

			for (i = 0; i < search->pack->numFiles; i++)
			{
				if (ComparePackFiles(findname, search->pack->files[i].name,
						musthave, canthave, path, sizeof(path)))
				{
					if (!StrList_Contains(&list, path))
					{
						StrList_Append(&list, path);
					}
				}
			}
		}

		if ((musthave & SFF_INPACK) ||
			(*search->path == '\0'))
		{
			continue;
		}

		/* files from host filesystem */
		Com_sprintf(path, sizeof(path), "%s/%s", search->path, findname);
		tmplist = FS_ListFiles(path, musthave, canthave);

		splen = strlen(search->path);

		for (i = 0; i < tmplist.num; i++)
		{
			const char *s = tmplist.data[i] + splen + 1;

			if (!StrList_Contains(&list, s))
			{
				StrList_Append(&list, s);
			}
		}

		StrList_Free(&tmplist);
	}

	return list;
}

/*
 * Comparator for mod sorting
 */
static int
Q_sort_modcmp(const void *p1, const void *p2)
{
	static const char *first_mods[] = {BASEDIRNAME, "xatrix", "rogue", "ctf"};
	static const unsigned short int first_mods_qty = ARRLEN(first_mods);

	const char *s1 = *(char *const *)p1;
	const char *s2 = *(char *const *)p2;

	for (unsigned short int i = 0; i < first_mods_qty; i++)
	{
		if (!Q_stricmp(first_mods[i], s1))
		{
			return -1;
		}
		if (!Q_stricmp(first_mods[i], s2))
		{
			return 1;
		}
	}
	return Q_stricmp(s1, s2);
}

/*
 * Combs all Raw search paths to find game dirs containing PAK/PK2/PK3 files.
 * Returns an alphabetized array of unique relative dir names.
 */
static qboolean
HasValidPack(const char *dir)
{
	const fsPackTypes_t *pkt;

	// iterate over supported pack types, but ignore ZIP files (they cause false positives)
	for (pkt = fs_packtypes; pkt < ARREND(fs_packtypes); pkt++)
	{
		strlist_t packs;
		char findnamepattern[MAX_OSPATH];
		int npacks;

		if (!strcmp("zip", pkt->suffix))
		{
			continue;
		}

		Com_sprintf(findnamepattern, sizeof(findnamepattern), "%s/*.%s",
			dir, pkt->suffix);

		packs = FS_ListFiles(findnamepattern, 0, 0);
		npacks = packs.num;
		StrList_Free(&packs);

		if (npacks)
		{
			return true;
		}
	}

	/* optech2: a folder with a game library this build can load is a mod too (q2arpg ships no pak) */
	{
#if defined(_WIN32)
		static const char *libraries[] = {"game.dll", "game_x64.dll", NULL};
#elif defined(__APPLE__)
		static const char *libraries[] = {"game.dylib", "game_x64.dylib", NULL};
#else
		static const char *libraries[] = {"game.so", "game_x64.so", NULL};
#endif
		int i;

		for (i = 0; libraries[i]; i++)
		{
			char library[MAX_OSPATH];

			Com_sprintf(library, sizeof(library), "%s/%s", dir, libraries[i]);

			if (Sys_IsFile(library))
			{
				return true;
			}
		}
	}

	return false;
}

strlist_t
FS_ListMods(void)
{
	strlist_t list;

	StrList_Init(&list, 0);

	for (fsRawPath_t *search = fs_rawPath; search; search = search->next)
	{
		strlist_t dirchildren;
		const char *path;
		char searchpath[MAX_OSPATH];
		size_t splen;
		int i;

		splen = strlen(search->path);
		if (!splen)
		{
			continue;
		}

		// make sure this Raw path ends with a '/' otherwise FS_ListFiles will open its parent dir
		if (search->path[splen - 1] != '/')
		{
			Com_sprintf(searchpath, sizeof(searchpath), "%s/*", search->path);
			path = searchpath;
		}
		else
		{
			path = search->path;
		}

		dirchildren = FS_ListFiles(path, 0, 0);

		// iterate over the children of this Raw path
		for (i = 0; i < dirchildren.num; i++) // optech2: no 32-mod cap, the list grows
		{
			const char *modname;

			if (!HasValidPack(dirchildren.data[i]))
			{
				continue;
			}

			modname = strrchr(dirchildren.data[i], '/');
			if (!modname)
			{
				continue;
			}

			modname++;

			if (!StrList_Contains(&list, modname))
			{
				StrList_Append(&list, modname);
			}
		}

		StrList_Free(&dirchildren);
	}

	if (list.num > 1)
	{
		qsort(list.data, list.num, sizeof(char *), Q_sort_modcmp);
	}

	return list;
}

/*
 * Directory listing.
 */
static void
FS_Dir_f(void)
{
	const char *path, *wildcard;

	wildcard = (Cmd_Argc() > 1) ? Cmd_Argv(1) : "*.*";

	for (path = FS_NextPath(NULL); path; path = FS_NextPath(path))
	{
		strlist_t dirs;
		char findname[MAX_OSPATH];
		int i;

		Com_sprintf(findname, sizeof(findname), "%s/%s", path, wildcard);

		Com_Printf("Directory of '%s'.\n", findname);
		Com_Printf("----\n");

		dirs = FS_ListFiles(findname, 0, 0);

		for (i = 0; i < dirs.num; i++)
		{
			const char *lastsep;

			lastsep = strrchr(dirs.data[i], '/');

			Com_Printf("%s\n",
				lastsep ? lastsep + 1 : dirs.data[i]);
		}

		StrList_Free(&dirs);

		Com_Printf("\n");
	}
}

// --------

/*
 * This function returns true if a real file (e.g. not something
 * in a pak, something in the file system itself) exists in the
 * current gamedir.
 */
qboolean
FS_FileInGamedir(const char *file)
{
	const char *path;

	/* now run through the search paths */
	path = NULL;

	while (1)
	{
		char name[MAX_OSPATH];
		FILE *fd;

		path = FS_NextPath(path);

		if (!path)
		{
			return false; /* couldn't find one anywhere */
		}

		Com_sprintf(name, MAX_OSPATH, "%s/%s", path, file);

		if ((fd = Q_fopen(name, "rb")) != NULL)
		{
			fclose(fd);
			return true;
		}
	}

	return false;
}

/*
 * This function loads the given .pak / .pk3 File from the
 * fs_gamedir. There's no need to load from other dirs since
 * fs_gamedir is the only dir written to at runtime.
 */
qboolean
FS_AddPAKFromGamedir(const char *pak)
{
	char path[MAX_OSPATH];

	Com_sprintf(path, sizeof(path), "%s/%s", fs_gamedir, pak);

	// Check of the file really exists.
	FILE *fd;

	if ((fd = Q_fopen(path, "rb")) == NULL)
	{
		assert(fd && "FS_AddPAKfromGamedir() called with nonexisting file");
		;
	}
	else
	{
		fclose(fd);
	}

	// Depending on filetype we must load it as .pak or .pk3.
	for (int i = 0; i < ARRLEN(fs_packtypes); i++)
	{
		// Not the current filetype, next one please.
		if (strncmp(pak + strlen(pak) - strlen(fs_packtypes[i].suffix), fs_packtypes[i].suffix, strlen(fs_packtypes[i].suffix)))
		{
			continue;
		}

		fsPack_t *pakfile = NULL;

		switch (fs_packtypes[i].format)
		{
			case PAK:
				pakfile = FS_LoadPAK(path);
				break;
			case PK3:
				pakfile = FS_LoadPK3(path);
				break;
		}

		if (pakfile == NULL)
		{
			// Couldn't load it.
			return false;
		}
		else
		{
			fsSearchPath_t *search;

			FS_SortPack(pakfile);

			// Add it.
			search = Z_Malloc(sizeof(fsSearchPath_t));
			search->pack = pakfile;
			search->next = fs_searchPaths;
			fs_searchPaths = search;

			return true;
		}
	}

	// Apparently we didn't load anything.
	return false;
}

const char *
FS_GetNextRawPath(const char *lastRawPath)
{
	assert(fs_rawPath != NULL && "Don't call this if before FS_InitFilesystem()");

	if (lastRawPath == NULL)
	{
		return fs_rawPath->path;
	}

	for (fsRawPath_t *rp = fs_rawPath; rp != NULL; rp = rp->next)
	{
		if (rp->path == lastRawPath)
		{
			return (rp->next != NULL) ? rp->next->path : NULL;
		}
	}

	return NULL;
}

#ifdef _MSC_VER // looks like MSVC/the Windows CRT doesn't have basename()
// returns the last part of the given pathname, after last (back)slash
// if the last character is a (back)slash, it's removed (set to '\0')
static char *
basename(char *n)
{
	size_t l = strlen(n);
	while (n[l - 1] == '\\' || n[l - 1] == '/') // cut off trailing (back)slashes, if any
	{
		--l;
		n[l] = '\0';
	}
	char *r1 = strrchr(n, '\\');
	char *r2 = strrchr(n, '/');
	if (r1 != NULL)
		return (r2 == NULL || r1 > r2) ? (r1 + 1) : (r2 + 1);
	return (r2 != NULL) ? (r2 + 1) : n;
}
#endif // _MSC_VER

static qboolean fs_rerelease_data; /* optech2: the re-release's Q2Game.kpf was found */

/* optech2: running on the re-release's data (its Q2Game.kpf is mounted) */
qboolean
FS_RereleaseData(void)
{
	return fs_rerelease_data;
}

static void
FS_AddKPFpack(void)
{
	fsPack_t *pack = NULL;
	fsSearchPath_t *search;

	char kpf_path[MAX_OSPATH];

	/* remaster additional files; optech2: from the data dir (-datadir),
	   not the working directory, so its localization/ is found */
	Com_sprintf(kpf_path, sizeof(kpf_path), "%s/Q2Game.kpf", datadir);
	pack = FS_LoadPK3(kpf_path);

	if (!pack)
	{
		pack = FS_LoadPK3("Q2Game.kpf");
	}

	fs_rerelease_data = (pack != NULL); /* optech2 */

	if (pack)
	{
		pack->isProtectedPak = true;

		FS_SortPack(pack);

		search = Z_Malloc(sizeof(fsSearchPath_t));
		search->pack = pack;
		search->next = fs_searchPaths;
		fs_searchPaths = search;
	}
}

static void
FS_AddDirToSearchPath(char *dir, qboolean create)
{
	char path[MAX_OSPATH];
	int i, j, k;
	fsPack_t *pack = NULL;
	fsSearchPath_t *search;
	size_t len = strlen(dir);

	// The directory must not end with an /. It would
	// f*ck up the logic in other parts of the game...
	if (dir[len - 1] == '/' || dir[len - 1] == '\\')
	{
		dir[len - 1] = '\0';
	}

	// Set the current directory as game directory. This
	// is somewhat fragile since the game directory MUST
	// be the last directory added to the search path.
	Q_strlcpy(fs_gamedir, dir, sizeof(fs_gamedir));

	if (create)
	{
		FS_CreatePath(fs_gamedir);
	}

	// Add the directory itself.
	search = Z_Malloc(sizeof(fsSearchPath_t));
	Q_strlcpy(search->path, dir, sizeof(search->path));
	search->next = fs_searchPaths;
	fs_searchPaths = search;

	// Numbered paks contain the official game data, they
	// need to be added first and are marked protected.
	// Files from protected paks are never offered for
	// download.
	for (i = 0; i < ARRLEN(fs_packtypes); i++)
	{
		for (j = 0; j < MAX_PAKS; j++)
		{
			Com_sprintf(path, sizeof(path), "%s/pak%d.%s", dir, j, fs_packtypes[i].suffix);

			switch (fs_packtypes[i].format)
			{
				case PAK:
					pack = FS_LoadPAK(path);

					if (pack)
					{
						pack->isProtectedPak = true;
					}

					break;
				case PK3:
					pack = FS_LoadPK3(path);

					if (pack)
					{
						pack->isProtectedPak = false;
					}

					break;
			}

			if (pack == NULL)
			{
				continue;
			}

			FS_SortPack(pack);

			search = Z_Malloc(sizeof(fsSearchPath_t));
			search->pack = pack;
			search->next = fs_searchPaths;
			fs_searchPaths = search;
		}
	}

	// All other pak files are added after the numbered paks.
	// They aren't sorted in any way, but added in the same
	// sequence as they're returned by FS_ListFiles. This is
	// fragile and file system dependend. We cannot change
	// this, since it might break existing installations.
	for (i = 0; i < ARRLEN(fs_packtypes); i++)
	{
		strlist_t list;

		Com_sprintf(path, sizeof(path), "%s/*.%s", dir, fs_packtypes[i].suffix);

		list = FS_ListFiles(path, 0, 0);

		for (j = 0; j < list.num; j++)
		{
			// Sort out numbered paks. This is as inefficient as
			// it can be, but it doesn't matter. This is done only
			// once at client or game startup.
			qboolean nextpak = false;

			for (k = 0; k < MAX_PAKS; k++)
			{
				// basename() may alter the given string.
				// We need to work around that...
				char *tmp = strdup(list.data[j]);
				const char *file = basename(tmp);

				Com_sprintf(path, sizeof(path), "pak%d.%s", k, fs_packtypes[i].suffix);

				if (Q_strcasecmp(path, file) == 0)
				{
					nextpak = true;
					free(tmp);
					break;
				}

				free(tmp);
			}

			if (nextpak)
			{
				continue;
			}

			switch (fs_packtypes[i].format)
			{
				case PAK:
					pack = FS_LoadPAK(list.data[j]);
					break;
				case PK3:
					pack = FS_LoadPK3(list.data[j]);
					break;
			}

			if (pack == NULL)
			{
				continue;
			}

			FS_SortPack(pack);

			pack->isProtectedPak = false;

			search = Z_Malloc(sizeof(fsSearchPath_t));
			search->pack = pack;
			search->next = fs_searchPaths;
			fs_searchPaths = search;
		}

		StrList_Free(&list);
	}
}

static void
FS_BuildGenericSearchPath(void)
{
	// We may not use the va() function from shared.c
	// since its buffersize is 1024 while most OS have
	// a maximum path size of 4096...
	char path[MAX_OSPATH];

	fsRawPath_t *search = fs_rawPath;

	while (search != NULL)
	{
		Com_sprintf(path, sizeof(path), "%s/%s", search->path, BASEDIRNAME);
		FS_AddDirToSearchPath(path, search->create);

		search = search->next;
	}

	// Until here we've added the generic directories to the
	// search path. Save the current head node so we can
	// distinguish generic and specialized directories.
	fs_baseSearchPaths = fs_searchPaths;

	// optech2: the writable baseq2 folder, for going back to baseq2 later
	Q_strlcpy(fs_basegamedir, fs_gamedir, sizeof(fs_basegamedir));

	// We need to create the game directory.
	Sys_Mkdir(fs_gamedir);

	// We need to create the screenshot directory since the
	// render dll doesn't link the filesystem stuff.
	Com_sprintf(path, sizeof(path), "%s/scrnshot", fs_gamedir);
	Sys_Mkdir(path);
}

// filesystem.c is used by the client and the server,
// it includes common.h only. Not the client not the
// server header. The game reset logic messes with
// client state, so we need some forwar declarations
// here.
#ifndef DEDICATED_ONLY
// Variables
extern qboolean menu_startdemoloop;

#endif

/*
 * optech2: a folder name for the search path, not a path ("hires", not
 * "../hires" or "/home/x/hires").
 */
static qboolean
FS_IsSingleFolderName(const char *dir)
{
	return dir[0] != '\0' && strcmp(dir, ".") && !strstr(dir, "..") && !strstr(dir, "/") && !strstr(dir, "\\") &&
		   !strstr(dir, ":");
}

#define FS_MAX_MOD_LAYERS 16

/*
 * optech2: adds the folders listed in fs_mods ("hires testmod": space,
 * comma or semicolon separated, lowest first) above baseq2 and below the
 * game folder, in every raw path. A later folder's files override an
 * earlier one's; the game library comes from the highest folder that has
 * one. Folders that are baseq2, the game folder or listed twice are skipped.
 */
static void
FS_AddModLayers(const char *gamedir)
{
	char list[MAX_OSPATH];
	char added[FS_MAX_MOD_LAYERS][MAX_QPATH];
	char path[MAX_OSPATH];
	char *folder, *cursor;
	int added_count = 0, i;
	fsRawPath_t *search;

	if (!fs_mods || fs_mods->string[0] == '\0')
	{
		return;
	}

	Q_strlcpy(list, fs_mods->string, sizeof(list));
	cursor = list;

	while (*cursor)
	{
		qboolean duplicate = false;

		/* next name, ended by a space, comma or semicolon (strtok_r isn't on MSVC) */
		cursor += strspn(cursor, " ,;");

		if (*cursor == '\0')
		{
			break;
		}

		folder = cursor;
		cursor += strcspn(cursor, " ,;");

		if (*cursor)
		{
			*cursor++ = '\0';
		}

		if (!FS_IsSingleFolderName(folder) || strlen(folder) >= MAX_QPATH)
		{
			Com_Printf("fs_mods: skipping \"%s\", it should be a folder name, not a path\n", folder);
			continue;
		}

		for (i = 0; i < added_count; i++)
		{
			if (!Q_stricmp(added[i], folder))
			{
				duplicate = true;
			}
		}

		if (duplicate || !Q_stricmp(folder, BASEDIRNAME) || !Q_stricmp(folder, gamedir))
		{
			continue;
		}

		if (added_count == FS_MAX_MOD_LAYERS)
		{
			Com_Printf("fs_mods: more than %d folders, skipping \"%s\" and the rest\n", FS_MAX_MOD_LAYERS, folder);
			break;
		}

		Q_strlcpy(added[added_count++], folder, sizeof(added[0]));

		for (search = fs_rawPath; search != NULL; search = search->next)
		{
			Com_sprintf(path, sizeof(path), "%s/%s", search->path, folder);
			/* create = false: only read from a mod folder; writes go to the game folder */
			FS_AddDirToSearchPath(path, false);
		}

		Com_Printf("Mod folder %d: %s\n", added_count, folder);
	}
}

void
FS_BuildGameSpecificSearchPath(const char *dir)
{
	// We may not use the va() function from shared.c
	// since its buffersize is 1024 while most OS have
	// a maximum path size of 4096...
	char path[MAX_OSPATH] = {0};
	int i;
	fsRawPath_t *search;

#ifndef DEDICATED_ONLY
	// Write the config. Otherwise changes made by the
	// current mod are lost.
	CL_WriteConfiguration();
#endif

	// empty string means baseq2
	if (dir[0] == '\0')
	{
		dir = BASEDIRNAME;
	}

	// This is against PEBCAK. The user may give us paths like
	// xatrix/ or even /home/stupid/quake2/xatrix.
	if (!strcmp(dir, ".") || strstr(dir, "..") || strstr(dir, "/") || strstr(dir, "\\"))
	{
		Com_Printf("Gamedir should be a single filename, not a path.\n");
		return;
	}

	// We may already have specialised directories in our search
	// path. This can happen if the server changes the mod. Let's
	// remove them.
	fs_searchPaths = FS_FreeSearchPaths(fs_searchPaths, fs_baseSearchPaths);

	/* Close open files for game dir. */
	for (i = 0; i < MAX_HANDLES; i++)
	{
		if (strstr(fs_handles[i].name, dir) && ((fs_handles[i].file != NULL) || (fs_handles[i].zip != NULL)))
		{
			FS_FCloseFile(i);
		}
	}

	// Enforce a renderer and sound backend restart to
	// purge all internal caches. This is rather hacky
	// but Quake II doesn't have a better mechanism...
	if ((dedicated != NULL) && (dedicated->value != 1))
	{
		Cbuf_AddText("vid_restart\nsnd_restart\n");
	}

	// optech2: the fs_mods folders go between baseq2 and the game folder
	FS_AddModLayers(dir);

	// The game was reset to baseq2. Nothing to do here.
	if (Q_stricmp(dir, BASEDIRNAME) == 0)
	{
		Cvar_FullSet("gamedir", "", CVAR_SERVERINFO | CVAR_NOSET);
		Cvar_FullSet("game", "", CVAR_LATCH | CVAR_SERVERINFO);

		// optech2: back to the baseq2 folder the generic search path
		// wrote to (the user's folder). fs_rawPath's first entry is the
		// data dir, not the user's folder, and the mod folders added
		// above changed fs_gamedir.
		Q_strlcpy(fs_gamedir, fs_basegamedir, sizeof(fs_gamedir));
	}
	else
	{
		Cvar_FullSet("gamedir", dir, CVAR_SERVERINFO | CVAR_NOSET);
		search = fs_rawPath;

		while (search != NULL)
		{
			Com_sprintf(path, sizeof(path), "%s/%s", search->path, dir);
			FS_AddDirToSearchPath(path, search->create);

			search = search->next;
		}
	}

	// Create the game directory.
	Sys_Mkdir(fs_gamedir);

	// We need to create the screenshot directory since the
	// render dll doesn't link the filesystem stuff.
	Com_sprintf(path, sizeof(path), "%s/scrnshot", fs_gamedir);
	Sys_Mkdir(path);

	// the gamedir has changed, so read in the corresponding configs
	Qcommon_ExecConfigs(false);

#ifndef DEDICATED_ONLY
	// This function is called whenever the game cvar changes =>
	// the player wants to switch to another mod. In that case the
	// list of music tracks needs to be loaded again (=> tracks
	// are possibly from the new mod dir)
	OGG_InitTrackList();

	// ...and the current list of maps in the "start network server" menu is
	// cleared so that it will be re-initialized when the menu is accessed
	CleanCachedMapsList();

	// Start the demoloop, if requested. This is kind of hacky: Normaly the
	// demo loop would be started by the menu, after changeing the 'game'
	// cvar. However, the demo loop is implemented by aliases. Since the
	// game isn't changed right after the cvar is set (but when the control
	// flow enters this function) the aliases evaulate to the wrong game.
	// Work around that by injection the demo loop into the command buffer
	// here, right after the game was changed. Do it only when the game was
	// changed though the menu, otherwise we might break into the demo loop
	// after we've received a latched cvar from the server.
	if (menu_startdemoloop)
	{
		Cbuf_AddText("d1\n");
		menu_startdemoloop = false;
	}
#endif
}

// returns the filename used to open f, but (if opened from pack) in correct case
// returns NULL if f is no valid handle
const char *
FS_GetFilenameForHandle(fileHandle_t f)
{
	const fsHandle_t *fsh = FS_GetFileByHandle(f);

	if (fsh)
	{
		return fsh->name;
	}

	return NULL;
}

// --------

static void
FS_AddDirToRawPath(const char *rawdir, qboolean create, qboolean required)
{
	char dir[MAX_OSPATH] = {0};

	// Get the realpath.
	if (!Sys_Realpath(rawdir, dir, sizeof(dir)))
	{
		if (required)
		{
			Com_Error(ERR_FATAL, "Couldn't add required directory %s to search path\n", rawdir);
		}

		return;
	}

	// Convert backslashes to forward slashes.
	Q_replacebackslash(dir);

	// Make sure that the dir doesn't end with a slash.
	for (size_t s = strlen(dir) - 1; s > 0; s--)
	{
		if (dir[s] == '/')
		{
			dir[s] = '\0';
		}
		else
		{
			break;
		}
	}

	// Bail out if the dir was already added.
	for (const fsRawPath_t *search = fs_rawPath; search; search = search->next)
	{
		if (strcmp(search->path, dir) == 0)
		{
			return;
		}
	}

	// Add the directory.
	fsRawPath_t *search = Z_Malloc(sizeof(fsRawPath_t));
	Q_strlcpy(search->path, dir, sizeof(search->path));
	search->create = create;
	search->next = fs_rawPath;
	fs_rawPath = search;
}

static void
FS_BuildRawPath(void)
{
	// Add homedir, MUST be the last dir! Required,
	// otherwise the config cannot be written.
	if (!is_portable)
	{
		const char *homedir = Sys_GetHomeDir();

		if (homedir != NULL)
		{
			FS_AddDirToRawPath(homedir, true, true);
		}
	}

	// Add binary dir. Required, because the renderer
	// libraries are loaded from it.
	const char *binarydir = Sys_GetBinaryDir();

	if (binarydir[0] != '\0')
	{
		FS_AddDirToRawPath(binarydir, false, true);
	}

	// Add data dir. Required, when the user gives us
	// a data dir he expects it in a working state.
	FS_AddDirToRawPath(datadir, false, true);

	// Add SYSTEMDIR. Optional, the user may have a
	// binary compiled with SYSTEMWIDE (installed from
	// packages), but no systemwide game data.
#ifdef SYSTEMWIDE
	FS_AddDirToRawPath(SYSTEMDIR, false, false);
#endif

	// The CD must be the last directory of the path,
	// otherwise we cannot be sure that the game won't
	// stream the videos from the CD. Required, if the
	// user sets a CD path, he expects data getting
	// read from the CD.
	if (fs_cddir->string[0] != '\0')
	{
		FS_AddDirToRawPath(fs_cddir->string, false, true);
	}
}

// --------

void
FS_InitFilesystem(void)
{
	// Register FS commands.
	Cmd_AddCommand("path", FS_Path_f);
	Cmd_AddCommand("link", FS_Link_f);
	Cmd_AddCommand("dir", FS_Dir_f);

	// Register cvars
	fs_basedir = Cvar_Get("basedir", ".", CVAR_NOSET);
	fs_cddir = Cvar_Get("cddir", "", CVAR_NOSET);
	fs_gamedirvar = Cvar_Get("game", "", CVAR_LATCH | CVAR_SERVERINFO);
	fs_mods = Cvar_Get("fs_mods", "", CVAR_LATCH | CVAR_SERVERINFO); /* optech2 */
	fs_debug = Cvar_Get("fs_debug", "0", 0);

	// Deprecation warning, can be removed at a later time.
	if (strcmp(fs_basedir->string, ".") != 0)
	{
		Com_Printf("+set basedir is deprecated, use -datadir instead\n");
		Q_strlcpy(datadir, fs_basedir->string, sizeof(datadir));
	}
	else if (strlen(datadir) == 0)
	{
		strcpy(datadir, ".");
	}

#ifdef _WIN32
	// setup minizip for Unicode compatibility
	fill_fopen_filefunc(&zlib_file_api);
	zlib_file_api.zopen_file = fopen_file_func_utf;
#endif

	// Build search path
	FS_BuildRawPath();
	FS_AddKPFpack();
	FS_BuildGenericSearchPath();

	if (fs_gamedirvar->string[0] != '\0' || fs_mods->string[0] != '\0') /* optech2: or stacked mods */
	{
		FS_BuildGameSpecificSearchPath(fs_gamedirvar->string);
	}
#ifndef DEDICATED_ONLY
	else
	{
		// no mod, but we still need to get the list of OGG tracks for background music
		OGG_InitTrackList();
	}
#endif

	// Debug output
	Com_Printf("Using '%s' for writing.\n", fs_gamedir);
}

void
FS_ShutdownFilesystem(void)
{
	fs_searchPaths = FS_FreeSearchPaths(fs_searchPaths, NULL);
	fs_rawPath = FS_FreeRawPaths(fs_rawPath, NULL);

	fs_baseSearchPaths = NULL;
}
