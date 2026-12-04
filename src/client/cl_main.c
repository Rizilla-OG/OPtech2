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
 * This is the clients main loop as well as some miscelangelous utility
 * and support functions
 *
 * =======================================================================
 */

#include <errno.h>
#include "header/client.h"
#include "editor/editor.h" /* optech2 */
#include "../common/header/optech2_ext.h" /* optech2: net field types */
#include "input/header/input.h"

void CL_ForwardToServer_f(void);
void CL_Changing_f(void);
void CL_Reconnect_f(void);
void CL_Connect_f(void);
void CL_Rcon_f(void);
void CL_Packet_f(void);
void CL_CheckForResend(void);

cvar_t *rcon_client_password;
cvar_t *rcon_address;

cvar_t *cl_noskins;
cvar_t *cl_footsteps;
cvar_t *cl_timeout;
cvar_t *cl_predict;
cvar_t *cl_predict_movers; /* optech2 */
cvar_t *cl_showfps;
cvar_t *cl_showspeed;
cvar_t *cl_gun;
cvar_t *cl_add_particles;
cvar_t *cl_add_lights;
cvar_t *cl_add_entities;
cvar_t *cl_add_blend;
cvar_t *cl_kickangles;
cvar_t *cl_laseralpha;
cvar_t *cl_nodownload_list;

cvar_t *cl_shownet;
cvar_t *cl_showmiss;
cvar_t *cl_showclamp;
cvar_t *cl_smoothmovers; /* optech2 */

cvar_t *cl_paused;
cvar_t *cl_loadpaused;
cvar_t *cl_audiopaused;
cvar_t *cl_unpaused_scvis;

cvar_t *cl_lightlevel;
cvar_t *cl_r1q2_lightstyle;
cvar_t *cl_limitsparksounds;

/* userinfo */
cvar_t *name;
cvar_t *skin;
cvar_t *rate;
cvar_t *fov;
cvar_t *horplus;
cvar_t *windowed_mouse;
cvar_t *hand;
cvar_t *gender;
cvar_t *gender_auto;

cvar_t *gl1_stereo;
cvar_t *gl1_stereo_separation;
cvar_t *gl1_stereo_convergence;

cvar_t *cl_vwep;

client_static_t cls;
client_state_t cl;

/* initialize the entities array to at least this many entities */
#define ALLOC_ENTITIES_MIN 32

centity_t *cl_entities;
int cl_numentities;

entity_xstate_t cl_parse_entities[MAX_PARSE_ENTITIES];

/*Evil hack against too many power screen and power
  shield impact sounds. For example if the player
  fires his shotgun onto a Brain. */
int num_power_sounds;

/* Used to communicate if we entered paused mode
   during server connect or if we were already in
   it. */
qboolean paused_at_load;

extern cvar_t *allow_download;
extern cvar_t *allow_download_players;
extern cvar_t *allow_download_models;
extern cvar_t *allow_download_sounds;
extern cvar_t *allow_download_maps;

void
CL_ClearEntities(void)
{
	if (cl_entities)
	{
		Z_Free(cl_entities);
		cl_entities = NULL;
	}

	cl_numentities = 0;
}

centity_t *
CL_AllocEntity(int entnum)
{
	if ((entnum < 0) || (entnum > MAX_CL_ENTNUM))
	{
		return NULL;
	}

	if (entnum >= cl_numentities)
	{
		int nextpow2;

		nextpow2 = (cl_numentities || (entnum >= ALLOC_ENTITIES_MIN)) ? (int)NextPow2gt(entnum) : ALLOC_ENTITIES_MIN;

		cl_entities = Z_Realloc(cl_entities, nextpow2 * sizeof(centity_t));
		cl_numentities = nextpow2;
	}

	return &cl_entities[entnum];
}

/*
 * Returns max clients in the current session
 * Returns 1 if the value is bad (<= 0) or the configstring is blank
 */
int
CL_MaxClients(void)
{
	int i = 0;

	sscanf(cl.configstrings[CS_MAXCLIENTS], " %i ", &i);

	if (i > MAX_CLIENTS)
	{
		return MAX_CLIENTS;
	}

	return i <= 0 ? 1 : i;
}

/*
 * Dumps the current net message, prefixed by the length
 */
void
CL_WriteDemoMessage(void)
{
	int len, swlen;

	/* the first eight bytes are just packet sequencing stuff */
	len = net_message.cursize - 8;
	swlen = LittleLong(len);
	fwrite(&swlen, 4, 1, cls.demofile);
	fwrite(net_message.data + 8, len, 1, cls.demofile);
}

/*
 * stop recording a demo
 */
void
CL_Stop_f(void)
{
	int len;

	if (!cls.demorecording)
	{
		Com_Printf("Not recording a demo.\n");
		return;
	}

	len = -1;

	fwrite(&len, 4, 1, cls.demofile);
	fclose(cls.demofile);
	cls.demofile = NULL;
	cls.demorecording = false;
	Com_Printf("Stopped demo.\n");
}

/*
 * record <demoname>
 * Begins recording a demo from the current position
 */
static void
CL_Record_f(void)
{
	byte buf_data[MAX_MSGLEN];
	char filename[MAX_OSPATH];
	sizebuf_t buf;
	int i, len;

	if (Cmd_Argc() != 2)
	{
		Com_Printf("record <demoname>\n");
		return;
	}

	if (cls.demorecording)
	{
		Com_Printf("Already recording.\n");
		return;
	}

	if (cls.state != ca_active)
	{
		Com_Printf("You must be in a level to record.\n");
		return;
	}

	Com_sprintf(filename, sizeof(filename), "%s/demos/%s.dm2", FS_Gamedir(), Cmd_Argv(1));

	Com_Printf("recording to %s.\n", filename);
	FS_CreatePath(filename);
	cls.demofile = Q_fopen(filename, "wb");

	if (!cls.demofile)
	{
		Com_Printf("ERROR: couldn't open.\n");
		return;
	}

	cls.demorecording = true;

	/* don't start saving messages until a non-delta compressed message is received */
	cls.demowaiting = true;

	/* write out messages to hold the startup information */
	SZ_Init(&buf, buf_data, sizeof(buf_data));

	/* send the serverdata */
	MSG_WriteByte(&buf, svc_serverdata);
	MSG_WriteLong(&buf, cls.serverProtocol);
	MSG_WriteLong(&buf, 0x10000 + cl.servercount);
	MSG_WriteByte(&buf, 1); /* demos are always attract loops */
	if ((cls.serverProtocol == PROTOCOL_RR22_VERSION) || (cls.serverProtocol == PROTOCOL_VERSION)) /* optech2 */
	{
		MSG_WriteByte(&buf, cl.tickrate);
	}

	MSG_WriteString(&buf, cl.gamedir);
	MSG_WriteShort(&buf, cl.playernum);

	MSG_WriteString(&buf, cl.configstrings[CS_NAME]);

	/* optech2: the server game's net fields, as they came */
	if (cl.num_netfields && (cls.serverProtocol == PROTOCOL_VERSION))
	{
		MSG_WriteByte(&buf, svc_netfields);
		MSG_WriteByte(&buf, cl.num_netfields);

		for (i = 0; i < cl.num_netfields; i++)
		{
			MSG_WriteByte(&buf, cl.netfield_types[i]);
			MSG_WriteString(&buf, cl.netfield_names[i]);
		}
	}

	/* configstrings */
	for (i = 0; i < MAX_CONFIGSTRINGS; i++)
	{
		if (cl.configstrings[i][0])
		{
			if (buf.cursize + strlen(cl.configstrings[i]) + 32 > buf.maxsize)
			{
				len = LittleLong(buf.cursize);
				fwrite(&len, 4, 1, cls.demofile);
				fwrite(buf.data, buf.cursize, 1, cls.demofile);
				buf.cursize = 0;
			}

			MSG_WriteByte(&buf, svc_configstring);

			/* i in native server range */
			MSG_WriteConfigString(&buf,
				P_ConvertConfigStringTo(i, PROTOCOL_VERSION),
				cl.configstrings[i]);
		}
	}

	/* baselines */
	for (i = 0; i < cl_numentities; i++)
	{
		const entity_xstate_t *ent;

		ent = &cl_entities[i].baseline;

		if (!ent->modelindex)
		{
			continue;
		}

		if (buf.cursize + 64 > buf.maxsize)
		{
			len = LittleLong(buf.cursize);
			fwrite(&len, 4, 1, cls.demofile);
			fwrite(buf.data, buf.cursize, 1, cls.demofile);
			buf.cursize = 0;
		}

		MSG_WriteByte(&buf, svc_spawnbaseline);

		MSG_WriteDeltaEntity(NULL, &cl_entities[i].baseline,
			&buf, true, true, PROTOCOL_VERSION);
	}

	MSG_WriteByte(&buf, svc_stufftext);

	MSG_WriteString(&buf, "precache\n");

	/* write it to the demo file */
	len = LittleLong(buf.cursize);
	fwrite(&len, 4, 1, cls.demofile);
	fwrite(buf.data, buf.cursize, 1, cls.demofile);
}

/* optech2: setenv <name> <value...> sets an environment variable for this
   process. It no longer prints one back ("setenv <name>"), which let a remote
   rcon user read the machine's environment, and it refuses to run over rcon */
static void
CL_Setenv_f(void)
{
	int argc = Cmd_Argc();
	char value[1000] = "";
	int i;

	if (Com_IsRedirected())
	{
		Com_Printf("setenv: not over rcon\n");
		return;
	}

	/* optech2: a server can put commands in our console (stufftext, even behind
	   an alias), and programs we start later inherit the environment: only with
	   no remote server connected (a local game is fine) */
	if ((cls.state != ca_disconnected) && !Com_ServerState())
	{
		Com_Printf("setenv: not while connected to a remote server\n");
		return;
	}

	if (argc < 3)
	{
		Com_Printf("Usage: setenv <name> <value>\n");
		return;
	}

	for (i = 2; i < argc; i++)
	{
		if (i > 2)
		{
			Q_strlcat(value, " ", sizeof(value));
		}

		Q_strlcat(value, Cmd_Argv(i), sizeof(value));
	}

	/* setenv and _putenv_s copy the strings (putenv kept a pointer to this
	   function's stack buffer, gone once it returned) */
#ifdef _WIN32
	if (_putenv_s(Cmd_Argv(1), value))
#else
	if (setenv(Cmd_Argv(1), value, 1))
#endif
	{
		Com_Printf("setenv: failed: %s\n", strerror(errno));
	}
}

static void
CL_Pause_f(void)
{
	/* never pause in multiplayer */
	if ((Cvar_VariableValue("maxclients") > 1) || !Com_ServerState())
	{
		Cvar_SetValue("paused", 0);
		return;
	}

	Cvar_SetValue("paused", !cl_paused->value);

	if (Cvar_VariableValue("ogg_pausewithgame") == 1 &&
		OGG_Status() == PAUSE && cl_paused->value == 0) /* play music */
	{
		Cbuf_AddText("ogg toggle\n");
	}
	else if (Cvar_VariableValue("ogg_pausewithgame") == 1 &&
			 OGG_Status() == PLAY && cl_paused->value == 1) /* pause music */
	{
		Cbuf_AddText("ogg toggle\n");
	}
}

void
CL_Quit_f(void)
{
	CL_Disconnect();
	Com_Quit();
}

static void
CL_SaveMap_f(void)
{
	char filename[MAX_OSPATH];
	const byte *mapdump;
	unsigned hash;
	FILE *f;
	int len;

	mapdump = CM_GetRawMap(&len);

	if (!mapdump || len < 0)
	{
		Com_Printf("Can't get map content\n");
		return;
	}

	hash = Com_BlockChecksum(mapdump, len);

	Com_sprintf(filename, sizeof(filename), "%s/maps/%d.bsp",
		FS_Gamedir(), hash);

	FS_CreatePath(filename);
	f = Q_fopen(filename, "wb");

	if (!f)
	{
		Com_Printf("%s: Couldn't open %s", __func__, filename);
		return;
	}

	fwrite(mapdump, len, 1, f);
	fclose(f);
	Com_Printf("Map dumped to %s with %d bytes\n", filename, len);
}

void
CL_ClearState(void)
{
	S_StopAllSounds();
	CL_ClearEffects();
	CL_ClearTEnts();
	CL_CGame_ClearEffects(); /* optech2 */
	CL_Markers_Clear(); /* optech2 */
	CL_WorldText_Clear(); /* optech2 */

	/* wipe the entire cl structure */
	memset(&cl, 0, sizeof(cl));
	CL_ClearEntities();

	SZ_Clear(&cls.netchan.message);
}

/*
 * Handle a reply from a ping
 */
void
CL_ParseStatusMessage(void)
{
	char *s;

	s = MSG_ReadString(&net_message);

	Com_Printf("%s\n", s);
	M_AddToServerList(net_from, s);
}

/*
 * Load or download any custom player skins and models
 */
static void
CL_Skins_f(void)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (!cl.configstrings[CS_PLAYERSKINS + i][0])
		{
			continue;
		}

		Com_Printf("client %i: %s\n", i, cl.configstrings[CS_PLAYERSKINS + i]);

		SCR_UpdateScreen();

		IN_Update(); /* pump message loop */

		CL_ParseClientinfo(i);
	}
}

/* This fixes some problems with wrong tagged models and skins */
void
CL_FixUpGender(void)
{

	if (gender_auto->value)
	{
		char sk[80];
		char *p;

		if (gender->modified)
		{
			/* was set directly, don't override the user */
			gender->modified = false;
			return;
		}

		Q_strlcpy(sk, skin->string, sizeof(sk));

		if ((p = strchr(sk, '/')) != NULL)
		{
			*p = 0;
		}

		if ((Q_stricmp(sk, "male") == 0) || (Q_stricmp(sk, "cyborg") == 0))
		{
			Cvar_Set("gender", "male");
		}
		else if ((Q_stricmp(sk, "female") == 0) || (Q_stricmp(sk, "crackhor") == 0))
		{
			Cvar_Set("gender", "female");
		}
		else
		{
			Cvar_Set("gender", "none");
		}

		gender->modified = false;
	}
}

/*
 * optech2: traffic and packet splitting counters of the server connection
 */
static void
CL_Netstats_f(void)
{
	const netchan_t *chan = &cls.netchan;

	Com_Printf("netstats received %d B %d pkt reassembled %d fragdrops %d "
			   "sent %d B %d pkt split %d\n",
		chan->stats_bytes_received, chan->stats_packets_received,
		chan->stats_fragmented_received, chan->stats_fragments_dropped,
		chan->stats_bytes_sent, chan->stats_packets_sent,
		chan->stats_fragmented_sent);
}

/*
 * optech2: how many model and sound configstrings the client got from the
 * server and how many it loaded, with the highest index (for limit tests)
 */
static void
CL_Configcounts_f(void)
{
	int i, models = 0, models_loaded = 0, sounds = 0, sounds_loaded = 0;
	int highest_model = 0, highest_sound = 0;

	for (i = 1; i < MAX_MODELS; i++)
	{
		if (cl.configstrings[CS_MODELS + i][0])
		{
			models++;
			highest_model = i;

			/* '#' names are player weapon models, kept in their own list */
			if (cl.model_draw[i] || (cl.configstrings[CS_MODELS + i][0] == '#'))
			{
				models_loaded++;
			}
		}
	}

	for (i = 1; i < MAX_SOUNDS; i++)
	{
		if (cl.configstrings[CS_SOUNDS + i][0])
		{
			sounds++;
			highest_sound = i;

			if (cl.sound_precache[i])
			{
				sounds_loaded++;
			}
		}
	}

	Com_Printf("configcounts models %d loaded %d highest %d sounds %d "
			   "loaded %d highest %d\n",
		models, models_loaded, highest_model,
		sounds, sounds_loaded, highest_sound);
	/* optech2: a re-release game's 255 means the player's model (tests) */
	Com_Printf("configcounts model255 \"%s\"\n", cl.configstrings[CS_MODELS + 255]);
}

static void
CL_Userinfo_f(void)
{
	Com_Printf("User info settings:\n");
	Info_Print(Cvar_Userinfo());
}

/*
 * Restart the sound subsystem so it can pick up
 * new parameters and flush all sounds
 */
void
CL_Snd_Restart_f(void)
{
	OGG_SaveState();

	S_Shutdown();
	S_Init();

	CL_RegisterSounds();
	CL_CGame_RegisterEffects(); /* optech2: the game library's effect sounds */

	OGG_InitTrackList();
	OGG_RecoverState();
}

int precache_check;
int precache_spawncount;
int precache_tex;
int precache_model_skin;
byte *precache_model;

void
CL_ResetPrecacheCheck(void)
{
	precache_check = CS_MODELS;
	precache_model = 0;
	precache_model_skin = 0;
}

/*
 * The server will send this command right
 * before allowing the client into the server
 */
static void
CL_Precache_f(void)
{
	/* Yet another hack to let old demos work */
	if (Cmd_Argc() < 2)
	{
		unsigned map_checksum; /* for detecting cheater maps */

		CM_LoadMap(cl.configstrings[CS_MODELS + 1], true, &map_checksum);
		CL_RegisterSounds();
		CL_PrepRefresh();
		return;
	}

	precache_check = CS_MODELS;

	precache_spawncount = (int)strtol(Cmd_Argv(1), (char **)NULL, 10);
	precache_model = 0;
	precache_model_skin = 0;

	CL_RequestNextDownload();
}

static void
CL_CurrentMap_f(void)
{
	Com_Printf("%s\n", cl.configstrings[CS_MODELS + 1]);
}

/* optech2: the server game's net fields, and one entity's values */
static void
CL_NetFields_f(void)
{
	static const char *type_names[OPTECH2_NETFIELD_NUM_TYPES] = {
		"?", "int8", "uint8", "int16", "uint16", "int32", "uint32", "float"};
	int entnum = (Cmd_Argc() > 1) ? (int)strtol(Cmd_Argv(1), NULL, 10) : 0;
	int i;

	if (!cl.num_netfields)
	{
		Com_Printf("no net fields from this server\n");
		return;
	}

	/* "all": one line per entity in this frame with a field set */
	if ((Cmd_Argc() > 1) && !strcmp(Cmd_Argv(1), "all"))
	{
		for (entnum = 1; entnum < cl_numentities; entnum++)
		{
			const centity_t *ent = &cl_entities[entnum];
			char line[1024];
			qboolean any = false;

			if (ent->serverframe != cl.frame.serverframe)
			{
				continue;
			}

			Com_sprintf(line, sizeof(line), "netfield entity %d", entnum);

			for (i = 0; i < cl.num_netfields; i++)
			{
				optech2_netvalue_t value;

				value.i = ent->current.netfields[i];
				any |= (value.i != 0);
				Q_strlcat(line, (cl.netfield_types[i] == OPTECH2_NETFIELD_FLOAT) ? va(" %s %g", cl.netfield_names[i], value.f) : va(" %s %d", cl.netfield_names[i], value.i), sizeof(line));
			}

			if (any)
			{
				Com_Printf("%s\n", line);
			}
		}

		return;
	}

	if (entnum && ((entnum < 1) || (entnum >= cl_numentities)))
	{
		Com_Printf("no entity %d\n", entnum);
		return;
	}

	for (i = 0; i < cl.num_netfields; i++)
	{
		int type = cl.netfield_types[i];

		Com_Printf("%2d %-24s %-6s", i, cl.netfield_names[i], type_names[type]);

		if (entnum)
		{
			optech2_netvalue_t value;

			value.i = cl_entities[entnum].current.netfields[i];

			if (type == OPTECH2_NETFIELD_FLOAT)
			{
				Com_Printf(" %g", value.f);
			}
			else if (type == OPTECH2_NETFIELD_UINT32)
			{
				Com_Printf(" %u", value.u);
			}
			else
			{
				Com_Printf(" %d", value.i);
			}
		}

		Com_Printf("\n");
	}
}

static void
CL_InitLocal(void)
{
	cls.state = ca_disconnected;
	cls.serverProtocol = 0;
	cls.realtime = Sys_Milliseconds();

	CL_Wheel_Init(); /* optech2 */
	CL_Achievements_Init(); /* optech2 */

	CL_InitInput();

	/* register our variables */
	cin_force43 = Cvar_Get("cin_force43", "1", CVAR_ARCHIVE);

	cl_add_blend = Cvar_Get("cl_blend", "1", 0);
	cl_add_lights = Cvar_Get("cl_lights", "1", 0);
	cl_add_particles = Cvar_Get("cl_particles", "1", 0);
	cl_add_entities = Cvar_Get("cl_entities", "1", 0);
	cl_kickangles = Cvar_Get("cl_kickangles", "1", 0);
	cl_gun = Cvar_Get("cl_gun", "2", CVAR_ARCHIVE);
	cl_footsteps = Cvar_Get("cl_footsteps", "1", 0);
	cl_noskins = Cvar_Get("cl_noskins", "0", 0);
	cl_predict = Cvar_Get("cl_predict", "1", 0);
	cl_predict_movers = Cvar_Get("cl_predict_movers", "1", 0); /* optech2: carry the player on lifts in prediction */
	cl_showfps = Cvar_Get("cl_showfps", "0", CVAR_ARCHIVE);
	cl_showspeed = Cvar_Get("cl_showspeed", "0", CVAR_ARCHIVE);
	cl_laseralpha = Cvar_Get("cl_laseralpha", "0.3", 0);
	Cvar_Get("cl_explosion_fx", "1", CVAR_ARCHIVE); /* optech2: toon fireball explosions (cl_tempentities.c) */
	cl_nodownload_list = Cvar_Get("cl_nodownload_list", "", CVAR_ARCHIVE);

	cl_upspeed = Cvar_Get("cl_upspeed", "200", 0);
	cl_forwardspeed = Cvar_Get("cl_forwardspeed", "200", 0);
	cl_sidespeed = Cvar_Get("cl_sidespeed", "200", 0);
	cl_yawspeed = Cvar_Get("cl_yawspeed", "140", 0);
	cl_pitchspeed = Cvar_Get("cl_pitchspeed", "150", 0);
	cl_anglespeedkey = Cvar_Get("cl_anglespeedkey", "1.5", 0);

	cl_run = Cvar_Get("cl_run", "0", CVAR_ARCHIVE);

	cl_shownet = Cvar_Get("cl_shownet", "0", 0);
	cl_showmiss = Cvar_Get("cl_showmiss", "0", 0);
	cl_showclamp = Cvar_Get("showclamp", "0", 0);
	/* optech2: spread 0.1 s moves of monsters over 0.1 s at high tick rates */
	cl_smoothmovers = Cvar_Get("cl_smoothmovers", "1", CVAR_ARCHIVE);
	cl_timeout = Cvar_Get("cl_timeout", "120", 0);
	cl_paused = Cvar_Get("paused", "0", 0);
	cl_loadpaused = Cvar_Get("cl_loadpaused", "1", CVAR_ARCHIVE);
	cl_audiopaused = Cvar_Get("cl_audiopaused", "1", CVAR_ARCHIVE);
	cl_unpaused_scvis = Cvar_Get("cl_unpaused_scvis", "1", CVAR_ARCHIVE);

	gl1_stereo = Cvar_Get("gl1_stereo", "0", CVAR_ARCHIVE);
	gl1_stereo_separation = Cvar_Get("gl1_stereo_separation", "1", CVAR_ARCHIVE);
	gl1_stereo_convergence = Cvar_Get("gl1_stereo_convergence", "1.4", CVAR_ARCHIVE);

	rcon_client_password = Cvar_Get("rcon_password", "", 0);
	rcon_address = Cvar_Get("rcon_address", "", 0);

	cl_lightlevel = Cvar_Get("r_lightlevel", "0", 0);
	cl_r1q2_lightstyle = Cvar_Get("cl_r1q2_lightstyle", "1", CVAR_ARCHIVE);
	cl_limitsparksounds = Cvar_Get("cl_limitsparksounds", "0", CVAR_ARCHIVE);

	/* userinfo */
	name = Cvar_Get("name", "unnamed", CVAR_USERINFO | CVAR_ARCHIVE);
	skin = Cvar_Get("skin", "male/grunt", CVAR_USERINFO | CVAR_ARCHIVE);
	rate = Cvar_Get("rate", "50000", CVAR_USERINFO | CVAR_ARCHIVE); /* optech2: was 8000; bytes/s, a 60 Hz fight is ~25 KB/s */
	hand = Cvar_Get("hand", "0", CVAR_USERINFO | CVAR_ARCHIVE);
	fov = Cvar_Get("fov", "90", CVAR_USERINFO | CVAR_ARCHIVE);
	horplus = Cvar_Get("horplus", "1", CVAR_ARCHIVE);
	windowed_mouse = Cvar_Get("windowed_mouse", "1", CVAR_USERINFO | CVAR_ARCHIVE);
	gender = Cvar_Get("gender", "male", CVAR_USERINFO | CVAR_ARCHIVE);
	gender_auto = Cvar_Get("gender_auto", "1", CVAR_ARCHIVE);
	gender->modified = false;

	// USERINFO cvars are special, they just need to be registered
	Cvar_Get("password", "", CVAR_USERINFO);
	Cvar_Get("spectator", "0", CVAR_USERINFO);

	cl_vwep = Cvar_Get("cl_vwep", "1", CVAR_ARCHIVE);

#ifdef USE_CURL
	cl_http_verifypeer = Cvar_Get("cl_http_verifypeer", "1", CVAR_ARCHIVE);
	cl_http_proxy = Cvar_Get("cl_http_proxy", "", CVAR_ARCHIVE);
	cl_http_filelists = Cvar_Get("cl_http_filelists", "1", 0);
	cl_http_downloads = Cvar_Get("cl_http_downloads", "1", CVAR_ARCHIVE);
	cl_http_max_connections = Cvar_Get("cl_http_max_connections", "4", 0);
	cl_http_show_dw_progress = Cvar_Get("cl_http_show_dw_progress", "0", 0);
	cl_http_bw_limit_rate = Cvar_Get("cl_http_bw_limit_rate", "0", 0);
	cl_http_bw_limit_tmout = Cvar_Get("cl_http_bw_limit_tmout", "0", 0);
#endif

	/* register our commands */
	Cmd_AddCommand("cmd", CL_ForwardToServer_f);
	Cmd_AddCommand("pause", CL_Pause_f);
	Cmd_AddCommand("pingservers", CL_PingServers_f);
	Cmd_AddCommand("skins", CL_Skins_f);
	Cmd_AddCommand("netfields", CL_NetFields_f); /* optech2 */

	Cmd_AddCommand("userinfo", CL_Userinfo_f);
	Cmd_AddCommand("cl_netstats", CL_Netstats_f);
	Cmd_AddCommand("cl_configcounts", CL_Configcounts_f);
	Cmd_AddCommand("snd_restart", CL_Snd_Restart_f);

	Cmd_AddCommand("changing", CL_Changing_f);
	Cmd_AddCommand("disconnect", CL_Disconnect_f);
	Cmd_AddCommand("record", CL_Record_f);
	Cmd_AddCommand("stop", CL_Stop_f);

	Cmd_AddCommand("quit", CL_Quit_f);
	Cmd_AddCommand("savemap", CL_SaveMap_f);

	Cmd_AddCommand("connect", CL_Connect_f);
	Cmd_AddCommand("reconnect", CL_Reconnect_f);

	Cmd_AddCommand("rcon", CL_Rcon_f);
	Cmd_AddCommand("packet", CL_Packet_f);

	Cmd_AddCommand("setenv", CL_Setenv_f);

	Cmd_AddCommand("precache", CL_Precache_f);

	Cmd_AddCommand("download", CL_Download_f);

	Cmd_AddCommand("currentmap", CL_CurrentMap_f);

	/* forward to server commands
	 * the only thing this does is allow command completion
	 * to work -- all unknown commands are automatically
	 * forwarded to the server */
	Cmd_AddCommand("wave", NULL);
	Cmd_AddCommand("inven", NULL);
	Cmd_AddCommand("kill", NULL);
	Cmd_AddCommand("use", NULL);
	Cmd_AddCommand("drop", NULL);
	Cmd_AddCommand("say", NULL);
	Cmd_AddCommand("say_team", NULL);
	Cmd_AddCommand("info", NULL);
	Cmd_AddCommand("prog", NULL);
	Cmd_AddCommand("give", NULL);
	Cmd_AddCommand("god", NULL);
	Cmd_AddCommand("notarget", NULL);
	Cmd_AddCommand("noclip", NULL);
	Cmd_AddCommand("invuse", NULL);
	Cmd_AddCommand("invprev", NULL);
	Cmd_AddCommand("invnext", NULL);
	Cmd_AddCommand("invdrop", NULL);
	Cmd_AddCommand("cl_weapnext", NULL);
	Cmd_AddCommand("weapnext", NULL);
	Cmd_AddCommand("cl_weapprev", NULL);
	Cmd_AddCommand("weapprev", NULL);
	Cmd_AddCommand("listentities", NULL);
	Cmd_AddCommand("listitems", NULL);
	Cmd_AddCommand("teleport", NULL);
	Cmd_AddCommand("spawnentity", NULL);
	Cmd_AddCommand("spawnonstart", NULL);
	Cmd_AddCommand("cycleweap", NULL);
}

/*
 * Writes key bindings and archived cvars to config.cfg
 */
void
CL_WriteConfiguration(void)
{
	FILE *f;
	char path[MAX_OSPATH];

	if (cls.state == ca_uninitialized)
	{
		return;
	}

	Com_sprintf(path, sizeof(path), "%s/config.cfg", FS_Gamedir());

	f = Q_fopen(path, "w");

	if (!f)
	{
		Com_Printf("Couldn't write config.cfg.\n");
		return;
	}

	fprintf(f, "// generated by quake, do not modify\n");

	Key_WriteBindings(f);

	fflush(f);
	fclose(f);

	Cvar_WriteVariables(path);
}

typedef struct
{
	char *name;
	char *value;
	cvar_t *var;
} cheatvar_t;

cheatvar_t cheatvars[] = {
	{"timescale", "1"},
	{"timedemo", "0"},
	{"r_drawworld", "1"},
	{"cl_testlights", "0"},
	{"r_fullbright", "0"},
	{"gl_drawflat", "0"},
	{"paused", "0"},
	{"fixedtime", "0"},
	{"sw_draworder", "0"},
	{"r_lightmap", "0"},
	{"gl_saturatelighting", "0"},
	{"cl_kickangles", "1"},
	{"g_footsteps", "1"},
	{"g_machinegun_norecoil", "0"},
	{"g_swap_speed", "1"},
	{NULL, NULL}};

static int numcheatvars;

static void
CL_FixCvarCheats(void)
{
	int i;
	cheatvar_t *var;

	if (!strcmp(cl.configstrings[CS_MAXCLIENTS], "1") ||
		!cl.configstrings[CS_MAXCLIENTS][0])
	{
		return; /* single player can cheat  */
	}

	/* find all the cvars if we haven't done it yet */
	if (!numcheatvars)
	{
		while (cheatvars[numcheatvars].name)
		{
			cheatvars[numcheatvars].var = Cvar_Get(cheatvars[numcheatvars].name,
				cheatvars[numcheatvars].value, 0);
			numcheatvars++;
		}
	}

	/* make sure they are all set to the proper values */
	for (i = 0, var = cheatvars; i < numcheatvars; i++, var++)
	{
		if (strcmp(var->var->string, var->value))
		{
			Cvar_Set(var->name, var->value);
		}
	}
}

static void
CL_UpdateWindowedMouse(void)
{
	if (cls.disable_screen)
	{
		return;
	}

	if (cls.key_dest == key_menu || cls.key_dest == key_console ||
		(cls.key_dest == key_game && (cls.state != ca_active || !cl.refresh_prepped)))
	{
		if (windowed_mouse->value)
		{
			Cvar_SetValue("windowed_mouse", 0);
		}
	}
	else
	{
		if (!windowed_mouse->value)
		{
			Cvar_SetValue("windowed_mouse", 1);
		}
	}
}

void
CL_Frame(int packetdelta, int renderdelta, int timedelta, qboolean packetframe, qboolean renderframe)
{
	static int lasttimecalled;

	// Dedicated?
	if (dedicated->value)
	{
		return;
	}

	// Calculate simulation time.
	cls.nframetime = packetdelta / 1000000.0f;
	cls.rframetime = renderdelta / 1000000.0f;
	cls.realtime = curtime;
	cl.time += timedelta / 1000;

	// Don't extrapolate too far ahead.
	if (cls.nframetime > 0.5f)
	{
		cls.nframetime = 0.5f;
	}

	if (cls.rframetime > 0.5f)
	{
		cls.rframetime = 0.5f;
	}

	// if in the debugger last frame, don't timeout.
	if (timedelta > 5000000)
	{
		cls.netchan.last_received = Sys_Milliseconds();
	}

	// Reset power shield / power screen sound counter.
	num_power_sounds = 0;

	if (!cl_timedemo->value)
	{
		// Don't throttle too much when connecting / loading.
		if ((cls.state == ca_connected) && (packetdelta > 100000))
		{
			packetframe = true;
		}
	}

	// Run HTTP downloads more often while connecting.
#ifdef USE_CURL
	if (cls.state == ca_connected)
	{
		CL_RunHTTPDownloads();
	}

	CL_Update_Frame(); /* optech2: the update check (curl/update.c) */
#endif

	// Update input stuff.
	if (packetframe || renderframe)
	{
		if (renderframe)
		{
			void R_LatencyMarker(void);

			R_LatencyMarker(); /* optech2: Anti-Lag 2 */
		}

		CL_ReadPackets();
		CL_UpdateWindowedMouse();
		IN_Update();
		Cbuf_Execute();
		CL_FixCvarCheats();

		if (cls.state > ca_connecting)
		{
			CL_RefreshCmd();
		}
		else
		{
			CL_RefreshMove();
		}
	}

	if (cls.forcePacket || userinfo_modified)
	{
		packetframe = true;
		cls.forcePacket = false;
	}

	if (packetframe)
	{
		CL_SendCmd();
		CL_CheckForResend();

		// Run HTTP downloads during game.
#ifdef USE_CURL
		CL_RunHTTPDownloads();
#endif
	}

	if (renderframe)
	{
		VID_CheckChanges();
		CL_PredictMovement();

		if (!cl.refresh_prepped && (cls.state == ca_active))
		{
			CL_PrepRefresh();
		}

		/* update the screen */
		if (host_speeds->value || cl_perf->value) /* optech2: also for cl_perf */
		{
			time_before_ref = Sys_Microseconds();
		}

		SCR_UpdateScreen();

		if (host_speeds->value || cl_perf->value) /* optech2: also for cl_perf */
		{
			time_after_ref = Sys_Microseconds();
		}

		/* update audio */
		S_Update(cl.refdef.vieworg, cl.v_forward, cl.v_right, cl.v_up);

		/* advance local effects for next frame */
		CL_RunDLights();
		CL_RunLightStyles();
		SCR_RunCinematic();
		SCR_RunConsole();

		/* Update framecounter */
		cls.framecount++;

		if (log_stats->value)
		{
			if (cls.state == ca_active)
			{
				if (!lasttimecalled)
				{
					lasttimecalled = Sys_Milliseconds();

					if (log_stats_file)
					{
						fprintf(log_stats_file, "0\n");
					}
				}

				else
				{
					int now = Sys_Milliseconds();

					if (log_stats_file)
					{
						fprintf(log_stats_file, "%d\n", now - lasttimecalled);
					}

					lasttimecalled = now;
				}
			}
		}
	}
}

void
CL_Init(void)
{
	if (dedicated->value)
	{
		return; /* nothing running on the client */
	}

	/* all archived variables will now be loaded */
	Con_Init();

	S_Init();

	SCR_Init();

	VID_Init();

	IN_Init();

	V_Init();

	net_message.data = net_message_buffer;

	net_message.maxsize = sizeof(net_message_buffer);

	M_Init();

#ifdef USE_CURL
	CL_InitHTTPDownloads();
	CL_Update_Init(); /* optech2: the update check (curl/update.c) */
#endif

	cls.disable_screen = true; /* don't draw yet */

	CL_InitLocal();
	Editor_Init(); /* optech2: the in-game editor (F10) */

	Cbuf_Execute();

	Key_ReadConsoleHistory();
}

void
CL_Shutdown(void)
{
	static qboolean isdown = false;

	if (isdown)
	{
		printf("recursive shutdown\n");
		return;
	}

	isdown = true;

#ifdef USE_CURL
	CL_Update_Shutdown(); /* optech2 */
	CL_HTTP_Cleanup(true);
#endif

	CL_WriteConfiguration();

	Key_WriteConsoleHistory();

	OGG_Stop();

	Editor_Shutdown(); /* optech2 */

	S_Shutdown();
	IN_Shutdown();
	VID_Shutdown();

	CL_ClearEntities();
	M_Free();
}
