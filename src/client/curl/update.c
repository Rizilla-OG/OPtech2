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
 * optech2: the update check. A few seconds after start, one request asks
 * GitHub for OpenTech2's releases (nothing is sent but the request itself;
 * the user agent is just "OpenTech2"). If one newer than this build is out,
 * the console says so and the main menu shows an "Update available" line
 * that opens its page. It runs in the frame loop without blocking, and only
 * when the build names its release (OPTECH2_RELEASE in common.h; "" turns it
 * off), and not when OPTECH2_NO_UPDATE_CHECK is set (the test suite sets it).
 *
 * cl_update_check 0 turns it off. cl_update_previews: 1 tells about
 * previews too, 0 only full releases, -1 (the default) follows the build:
 * previews for a preview, not for a full release (so a preview's setting
 * doesn't stick to the full release that follows). cl_update_found / cl_update_version
 * hold the answer (for the menu); update_open opens the release page.
 *
 * =======================================================================
 */

#ifdef USE_CURL

#include <ctype.h>
#include "../header/client.h"
#include "header/qcurl.h"

#define UPDATE_URL "https://api.github.com/repos/Rizilla-OG/OPtech2/releases?per_page=30"
#define UPDATE_PAGE "https://github.com/Rizilla-OG/OPtech2/releases/tag/"
#define UPDATE_MAX_REPLY (512 * 1024)
#define UPDATE_DELAY_MS 5000

static cvar_t *cl_update_check;
static cvar_t *cl_update_previews;

static CURLM *update_multi;
static CURL *update_curl;
static char *update_reply;
static size_t update_reply_size;
static qboolean update_done;
static char update_tag[64];

static size_t
Update_Receive(char *data, size_t size, size_t count, void *unused)
{
	const size_t length = size * count;
	char *grown;

	if (update_reply_size + length > UPDATE_MAX_REPLY)
	{
		return 0; /* too big: not GitHub's list, stop */
	}

	grown = realloc(update_reply, update_reply_size + length + 1);

	if (!grown)
	{
		return 0;
	}

	update_reply = grown;
	memcpy(update_reply + update_reply_size, data, length);
	update_reply_size += length;
	update_reply[update_reply_size] = '\0';

	return length;
}

/* the string value after "key": in one release's JSON, between from and end */
static qboolean
Update_FindString(const char *from, const char *end, const char *key, char *out, size_t out_size)
{
	char pattern[64];
	const char *at, *close;
	size_t length;

	Com_sprintf(pattern, sizeof(pattern), "\"%s\"", key);
	at = strstr(from, pattern);

	if (!at || (end && (at > end)))
	{
		return false;
	}

	at = strchr(at + strlen(pattern), '"');

	if (!at || (end && (at > end)))
	{
		return false;
	}

	close = strchr(at + 1, '"');

	if (!close)
	{
		return false;
	}

	length = Q_min((size_t)(close - at - 1), out_size - 1);
	memcpy(out, at + 1, length);
	out[length] = '\0';

	return true;
}

/* true when "key": true comes in this release's JSON */
static qboolean
Update_FindTrue(const char *from, const char *end, const char *key)
{
	char pattern[64];
	const char *at;

	Com_sprintf(pattern, sizeof(pattern), "\"%s\":", key);
	at = strstr(from, pattern);

	if (!at || (end && (at > end)))
	{
		return false;
	}

	at += strlen(pattern);

	while (*at == ' ')
	{
		at++;
	}

	return !strncmp(at, "true", 4);
}

/* a release tag's place in line: m2-preview-7 < m2 < m3-preview-1 < m3 <
   m3.5-preview-1... (milestone, then previews before the full release);
   false for a tag that isn't one of ours */
static qboolean
Update_TagOrder(const char *tag, int *major, int *minor, int *preview)
{
	char *end;
	const char *rest;

	if ((tag[0] != 'm') || !isdigit((unsigned char)tag[1]))
	{
		return false;
	}

	/* whole numbers each side of the dot: m3.10 comes after m3.9, in any locale */
	*major = (int)strtol(tag + 1, &end, 10);
	*minor = 0;

	if ((end[0] == '.') && isdigit((unsigned char)end[1]))
	{
		*minor = (int)strtol(end + 1, &end, 10);
	}

	rest = end;

	if (!rest[0])
	{
		*preview = 1000000; /* the full release comes after all its previews */
		return true;
	}

	if (strncmp(rest, "-preview-", 9) != 0)
	{
		return false;
	}

	*preview = atoi(rest + 9);
	return *preview > 0;
}

/* true when tag is a newer release than this build */
static qboolean
Update_IsNewer(const char *tag)
{
	int ours_major, ours_minor, ours_preview, their_major, their_minor, their_preview;

	if (!Update_TagOrder(OPTECH2_RELEASE, &ours_major, &ours_minor, &ours_preview) ||
		!Update_TagOrder(tag, &their_major, &their_minor, &their_preview))
	{
		return false;
	}

	if (their_major != ours_major)
	{
		return their_major > ours_major;
	}

	if (their_minor != ours_minor)
	{
		return their_minor > ours_minor;
	}

	return their_preview > ours_preview;
}

/* the list comes newest first: the first release that counts (no drafts;
   previews only with cl_update_previews) is the newest one, and it's an
   update when it comes after this build's release */
static void
Update_Parse(void)
{
	const char *at = update_reply;
	/* -1 follows the build: previews for a preview build */
	const qboolean previews = (cl_update_previews->value >= 0) ? (cl_update_previews->value != 0) : (strstr(OPTECH2_RELEASE, "preview") != NULL);

	while (at && (at = strstr(at, "\"tag_name\"")) != NULL)
	{
		const char *next = strstr(at + 10, "\"tag_name\"");
		/* a release's fields sit around its tag_name: look from the last
		   release's end (this tag) to the next tag */
		char tag[64];

		if (!Update_FindString(at, next, "tag_name", tag, sizeof(tag)))
		{
			break;
		}

		if (!Update_FindTrue(at, next, "draft") && (previews || !Update_FindTrue(at, next, "prerelease")))
		{
			if (Update_IsNewer(tag))
			{
				Q_strlcpy(update_tag, tag, sizeof(update_tag));
				Cvar_ForceSet("cl_update_version", tag);
				Cvar_ForceSet("cl_update_found", "1");
				Com_Printf("%s %s is out (you have %s): %s%s\nupdate_open opens the page.\n",
					ENGINE_NAME, tag, OPTECH2_RELEASE, UPDATE_PAGE, tag);
			}
			else
			{
				Com_DPrintf("update check: up to date (newest %s)\n", tag);
			}

			return;
		}

		at = next;
	}
}

static void
Update_Finish(void)
{
	if (update_curl)
	{
		if (update_multi)
		{
			qcurl_multi_remove_handle(update_multi, update_curl);
		}

		qcurl_easy_cleanup(update_curl);
		update_curl = NULL;
	}

	if (update_multi)
	{
		qcurl_multi_cleanup(update_multi);
		update_multi = NULL;
	}

	free(update_reply);
	update_reply = NULL;
	update_reply_size = 0;
	update_done = true;
}

static void
Update_Start(void)
{
	if (!qcurlInitialized && !qcurlInit())
	{
		update_done = true; /* no libcurl: no check */
		return;
	}

	update_multi = qcurl_multi_init();
	update_curl = qcurl_easy_init();

	if (!update_multi || !update_curl)
	{
		Update_Finish();
		return;
	}

	qcurl_easy_setopt(update_curl, CURLOPT_URL, UPDATE_URL);
	qcurl_easy_setopt(update_curl, CURLOPT_USERAGENT, ENGINE_NAME);
	qcurl_easy_setopt(update_curl, CURLOPT_WRITEFUNCTION, Update_Receive);
	qcurl_easy_setopt(update_curl, CURLOPT_FOLLOWLOCATION, 1L);
	qcurl_easy_setopt(update_curl, CURLOPT_CONNECTTIMEOUT, 10L);
	qcurl_easy_setopt(update_curl, CURLOPT_TIMEOUT, 20L);
	qcurl_easy_setopt(update_curl, CURLOPT_ENCODING, "");
	qcurl_multi_add_handle(update_multi, update_curl);
}

/* every frame: starts the check once, then lets it run */
void
CL_Update_Frame(void)
{
	int running = 0, queued = 0;
	CURLMsg *message;

	if (update_done || !OPTECH2_RELEASE[0] || !cl_update_check)
	{
		return;
	}

	/* optech2: automated runs (the test suite) never ask GitHub: dozens of
	   starts would only use up the address's request limit */
	if (getenv("OPTECH2_NO_UPDATE_CHECK"))
	{
		update_done = true;
		return;
	}

	if (!update_multi)
	{
		if (!cl_update_check->value)
		{
			update_done = true;
			return;
		}

		if (cls.realtime < UPDATE_DELAY_MS)
		{
			return;
		}

		Update_Start();

		if (!update_multi)
		{
			return;
		}
	}

	qcurl_multi_perform(update_multi, &running);

	while ((message = qcurl_multi_info_read(update_multi, &queued)) != NULL)
	{
		if (message->msg == CURLMSG_DONE)
		{
			long status = 0;

			qcurl_easy_getinfo(update_curl, CURLINFO_RESPONSE_CODE, &status);

			if ((message->data.result == CURLE_OK) && (status == 200) && update_reply)
			{
				Update_Parse();
			}
			else
			{
				Com_DPrintf("update check: no list from GitHub (HTTP %ld)\n", status);
			}

			Update_Finish();
			return;
		}
	}
}

/* update_open: the newest release's page in the browser */
static void
Update_Open_f(void)
{
	char url[256];

	Com_sprintf(url, sizeof(url), "%s%s", UPDATE_PAGE, update_tag[0] ? update_tag : OPTECH2_RELEASE);

	if (!GLimp_OpenURL(url))
	{
		Com_Printf("Open %s in your browser.\n", url);
	}
}

void
CL_Update_Init(void)
{
	cl_update_check = Cvar_Get("cl_update_check", "1", CVAR_ARCHIVE);
	cl_update_previews = Cvar_Get("cl_update_previews", "-1", CVAR_ARCHIVE);

	/* optech2: m3-preview-1 defaulted this to 1 and saved it, so every config
	   from it says 1 whether the player chose it or not; once, set such a 1
	   back to -1 (follow the build). cl_update_migrated remembers it's done. */
	if (!Cvar_Get("cl_update_migrated", "0", CVAR_ARCHIVE)->value)
	{
		if (cl_update_previews->value == 1)
		{
			Cvar_Set("cl_update_previews", "-1");
		}

		Cvar_Set("cl_update_migrated", "1");
	}
	Cvar_Get("cl_update_found", "0", CVAR_NOSET);
	Cvar_Get("cl_update_version", "", CVAR_NOSET);
	Cmd_AddCommand("update_open", Update_Open_f);
}

void
CL_Update_Shutdown(void)
{
	if (update_multi || update_curl)
	{
		Update_Finish();
	}
}

#endif /* USE_CURL */
