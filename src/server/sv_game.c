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
 * Interface between the server and the game module.
 *
 * =======================================================================
 */

#include <stddef.h> /* optech2: offsetof */
#include "header/server.h"
#include "../common/header/optech2_ext.h" /* optech2 */
#include "../common/header/nav.h" /* optech2 */
#include "../common/header/physics.h" /* optech2 */
#include <limits.h>

#ifndef DEDICATED_ONLY
void SCR_DebugGraph(float value, int color);
#endif

game_export_t *ge;

/*
 * Sends the contents of the mutlicast buffer to a single client
 */
static void
PF_Unicast(const edict_t *ent, qboolean reliable)
{
	int p;
	client_t *client;

	if (!ent)
	{
		return;
	}

	p = NUM_FOR_EDICT(ent);

	if ((p < 1) || (p > maxclients->value))
	{
		return;
	}

	client = svs.clients + (p - 1);

	if (client->state <= cs_zombie)
	{
		SZ_Clear(&sv.multicast);
		return;
	}

	if (reliable)
	{
		SZ_Write(&client->netchan.message, sv.multicast.data,
			sv.multicast.cursize);
	}
	else
	{
		SZ_Write(&client->datagram, sv.multicast.data, sv.multicast.cursize);
	}

	SZ_Clear(&sv.multicast);
}

/*
 * Debug print to server console
 */
static void
PF_dprintf(const char *fmt, ...)
{
	char msg[1024];
	va_list argptr;

	va_start(argptr, fmt);
	vsnprintf(msg, sizeof(msg), fmt, argptr);
	va_end(argptr);

	Com_Printf("%s", msg);
}

/*
 * Print to a single client
 */
static void
PF_cprintf(const edict_t *ent, int level, const char *fmt, ...)
{
	char msg[1024];
	va_list argptr;
	int n;

	n = 0;

	if (ent)
	{
		n = NUM_FOR_EDICT(ent);

		if ((n < 1) || (n > maxclients->value))
		{
			Com_Error(ERR_DROP, "cprintf to a non-client");
			return;
		}
	}

	va_start(argptr, fmt);
	vsnprintf(msg, sizeof(msg), fmt, argptr);
	va_end(argptr);

	if (ent)
	{
		SV_ClientPrintf(svs.clients + (n - 1), level, "%s", msg);
	}
	else
	{
		Com_Printf("%s", msg);
	}
}

/*
 * centerprint to a single client
 */
static void
PF_centerprintf(const edict_t *ent, const char *fmt, ...)
{
	char msg[1024];
	va_list argptr;
	int n;

	n = NUM_FOR_EDICT(ent);

	if ((n < 1) || (n > maxclients->value))
	{
		return;
	}

	va_start(argptr, fmt);
	vsnprintf(msg, sizeof(msg), fmt, argptr);
	va_end(argptr);

	MSG_WriteByte(&sv.multicast, svc_centerprint);
	MSG_WriteString(&sv.multicast, msg);
	PF_Unicast(ent, true);
}

/*
 * Abort the server with a game error
 */
YQ2_ATTR_NORETURN_FUNCPTR static void
PF_error(const char *fmt, ...)
{
	char msg[1024];
	va_list argptr;

	va_start(argptr, fmt);
	vsnprintf(msg, sizeof(msg), fmt, argptr);
	va_end(argptr);

	Com_Error(ERR_DROP, "Game Error: %s", msg);
}

/*
 * Also sets mins and maxs for inline bmodels
 */
static void
PF_setmodel(edict_t *ent, const char *name)
{
	int i;

	if (!name)
	{
		Com_Printf("%s: Name is NULL\n", __func__);
		return;
	}

	i = SV_ModelIndex(name);

	ent->s.modelindex = i;

	/* if it is an inline model, get
	   the size information for it */
	if (name[0] == '*')
	{
		cmodel_t *mod;

		mod = CM_InlineModel(name);
		VectorCopy(mod->mins, ent->mins);
		VectorCopy(mod->maxs, ent->maxs);
		SV_LinkEdict(ent);
	}
}

/* Direct set value for config string, index in library range */
static void
PF_Configstring(int index, const char *val)
{
	int internal_index;
	size_t len;
	char *cs;

	internal_index = P_ConvertConfigStringFrom(index, SV_GetRecomendedProtocol());
	if ((internal_index < 0) || (internal_index >= MAX_CONFIGSTRINGS))
	{
		Com_Printf("%s: bad index %i\n", __func__, internal_index);
		return;
	}

	if (!val)
	{
		val = "";
	}

	len = strlen(val);
	cs = sv.configstrings[internal_index];

	/* statusbar code covers several configstring indices */
	if ((internal_index >= CS_STATUSBAR) && (internal_index < CS_STATUSBAR_END))
	{
		size_t space;

		space = CS_STATUSBAR_SPACE(internal_index);

		if (len >= space)
		{
			Com_Printf("%s: statusbar code too big: " YQ2_COM_PRIdS " > " YQ2_COM_PRIdS "\n",
				__func__, len, space - 1);
			return;
		}

		memcpy(cs, val, len + 1);
	}
	else
	{
		size_t space;

		space = sizeof(sv.configstrings[internal_index]);

		if (len >= space)
		{
			Com_Printf("%s; value too big: " YQ2_COM_PRIdS " > " YQ2_COM_PRIdS "\n",
				__func__, len, space - 1);
			return;
		}

		strcpy(cs, val);
	}

	if (sv.state != ss_loading)
	{
		/* send the update to everyone */
		SZ_Clear(&sv.multicast);
		MSG_WriteChar(&sv.multicast, svc_configstring);
		/* index in protocol range */
		MSG_WriteConfigString(&sv.multicast, index, val);

		SV_Multicast(vec3_origin, MULTICAST_ALL_R);
	}
}

/* Direct get value for config string, index in library range */
static const char *
PF_ConfigStringGet(int index)
{
	index = P_ConvertConfigStringFrom(index, SV_GetRecomendedProtocol());

	if ((index < 0) || (index >= MAX_CONFIGSTRINGS))
	{
		Com_Error(ERR_DROP, "configstring: bad index %i\n", index);
		return NULL;
	}

	/* change the string in sv */
	return sv.configstrings[index];
}

static void
PF_GetModelFrameInfo(int index, int num, float *mins, float *maxs)
{
	if (index < MAX_MODELS)
	{
		if (sv.configstrings[CS_MODELS + index][0] == '*')
		{
			if (maxs && mins)
			{
				cmodel_t *mod;

				mod = CM_InlineModel(sv.configstrings[CS_MODELS + index]);
				VectorCopy(mod->mins, mins);
				VectorCopy(mod->maxs, maxs);
			}
		}
		else
		{
			Mod_GetModelFrameInfo(sv.configstrings[CS_MODELS + index],
				num, mins, maxs);
		}
	}
}

static const dmdxframegroup_t *
PF_GetModelInfo(int index, int *num, float *mins, float *maxs)
{
	if (index < MAX_MODELS)
	{
		if (sv.configstrings[CS_MODELS + index][0] == '*')
		{
			if (maxs && mins)
			{
				cmodel_t *mod;

				mod = CM_InlineModel(sv.configstrings[CS_MODELS + index]);
				VectorCopy(mod->mins, mins);
				VectorCopy(mod->maxs, maxs);
			}
		}
		else
		{
			return Mod_GetModelInfo(sv.configstrings[CS_MODELS + index],
				num, mins, maxs);
		}
	}

	if (num)
	{
		*num = 0;
	}

	return NULL;
}

static void
PF_WriteChar(int c)
{
	MSG_WriteChar(&sv.multicast, c);
}

static void
PF_WriteByte(int c)
{
	MSG_WriteByte(&sv.multicast, c);
}

static void
PF_WriteShort(int c)
{
	MSG_WriteShort(&sv.multicast, c);
}

static void
PF_WriteLong(int c)
{
	MSG_WriteLong(&sv.multicast, c);
}

static void
PF_WriteFloat(float f)
{
	MSG_WriteFloat(&sv.multicast, f);
}

static void
PF_WriteString(const char *s)
{
	MSG_WriteString(&sv.multicast, s);
}

static void
PF_WritePos(const vec3_t pos)
{
	MSG_WritePos(&sv.multicast, pos, SV_GetRecomendedProtocol());
}

static void
PF_WriteDir(const vec3_t dir)
{
	MSG_WriteDir(&sv.multicast, dir);
}

static void
PF_WriteAngle(float f)
{
	MSG_WriteAngle(&sv.multicast, f, SV_GetRecomendedProtocol());
}

/*
 * Also checks portalareas so that doors block sight
 */
qboolean
SV_InPVS(const vec3_t p1, const vec3_t p2) /* optech2: shared with sv_game_rr.c */
{
	int leafnum;
	int cluster;
	int area1, area2;
	const byte *mask;
	size_t mask_size;

	leafnum = CM_PointLeafnum(p1);
	cluster = CM_LeafCluster(leafnum);
	area1 = CM_LeafArea(leafnum);
	mask = CM_ClusterPVS(cluster, &mask_size);

	leafnum = CM_PointLeafnum(p2);
	cluster = CM_LeafCluster(leafnum);
	area2 = CM_LeafArea(leafnum);

	// cluster -1 means "not in a visible leaf" or something like that (void?)
	// so p1 and p2 probably don't "see" each other.
	// either way, we must avoid using a negative index into mask[]!
	if (cluster < 0 || (mask_size <= (cluster >> 3)) ||
		(!(mask[cluster >> 3] & (1 << (cluster & 7)))))
	{
		return false;
	}

	if (!CM_AreasConnected(area1, area2))
	{
		return false; /* a door blocks sight */
	}

	return true;
}

/*
 * Also checks portalareas so that doors block sound
 */
qboolean
SV_InPHS(const vec3_t p1, const vec3_t p2) /* optech2: shared with sv_game_rr.c */
{
	int leafnum;
	int cluster;
	int area1, area2;
	const byte *mask;
	size_t mask_size;

	leafnum = CM_PointLeafnum(p1);
	cluster = CM_LeafCluster(leafnum);
	area1 = CM_LeafArea(leafnum);
	mask = CM_ClusterPHS(cluster, &mask_size);

	leafnum = CM_PointLeafnum(p2);
	cluster = CM_LeafCluster(leafnum);
	area2 = CM_LeafArea(leafnum);

	// cluster -1 means "not in a visible leaf" or something like that (void?)
	// so p1 and p2 probably don't "hear" each other.
	// either way, we must avoid using a negative index into mask[]!
	if (cluster < 0 || (mask_size <= (cluster >> 3)) ||
		(!(mask[cluster >> 3] & (1 << (cluster & 7)))))
	{
		return false; /* more than one bounce away */
	}

	if (!CM_AreasConnected(area1, area2))
	{
		return false; /* a door blocks hearing */
	}

	return true;
}

static qboolean
PF_inPVS(vec3_t p1, vec3_t p2)
{
	return SV_InPVS(p1, p2);
}

static qboolean
PF_inPHS(vec3_t p1, vec3_t p2)
{
	return SV_InPHS(p1, p2);
}

static void
PF_StartSound(const edict_t *entity, int channel, int sound_num,
	float volume, float attenuation, float timeofs)
{
	if (!entity)
	{
		return;
	}

	SV_StartSound(NULL, entity, channel, sound_num,
		volume, attenuation, timeofs);
}

static const char *
PF_LocalizationMessage(const char *message, int *sound_index)
{
	const char *sound = NULL, *localmessage;

	localmessage = SV_LocalizationMessage(message, &sound);

	if (sound_index && sound)
	{
		*sound_index = SV_SoundIndex(sound);
	}

	return localmessage;
}

/* optech2: a sound for one player's ears only, numbered for their protocol */
static void
SV_LocalSound(edict_t *player, int soundindex, float volume)
{
	int number = player ? NUM_FOR_EDICT(player) : 0;
	client_t *client;
	int flags = SND_ATTENUATION; /* attenuation 0: no position, heard everywhere */

	if ((number < 1) || (number > maxclients->value))
	{
		return;
	}

	client = &svs.clients[number - 1];

	if (client->state < cs_spawned)
	{
		return;
	}

	if (volume != 1.0f)
	{
		flags |= SND_VOLUME;
	}

	MSG_WriteByte(&client->datagram, svc_sound);
	MSG_WriteByte(&client->datagram, flags);

	if (IS_QII97_PROTOCOL(client->protocol))
	{
		MSG_WriteByte(&client->datagram, soundindex);
	}
	else
	{
		MSG_WriteShort(&client->datagram, soundindex);
	}

	if (flags & SND_VOLUME)
	{
		MSG_WriteByte(&client->datagram, (int)(Q_clamp(volume, 0.0f, 1.0f) * 255));
	}

	MSG_WriteByte(&client->datagram, 0);
}

/* optech2: server extension 5, a model's bounds for sizing rigid bodies */
static int
SV_ModelBounds(const char *name, float *mins, float *maxs)
{
	if (!name || !name[0] || (name[0] == '*') || !mins || !maxs)
	{
		return 0;
	}

	return Mod_GetFrameBounds(name, 0, mins, maxs); /* its first frame: a spinning item's all-frames box is a cube */
}

/* optech2: a client's eye (origin + view offset), as SV_BuildClientFrame
   finds it for what they see */
static void
SV_ClientEye(const client_t *client, vec3_t eye)
{
	const edict_t *clent = CL_EDICT(client);

	VectorCopy(clent->s.origin, eye);

	if (clent->client)
	{
		VectorAdd(eye, clent->client->ps.viewoffset, eye);
	}
}

/* optech2: server extension 6, floating text for clients on our protocol
   (svc_worldtext): one player (0-based client number), or every one whose
   view can see the spot (-1). A server demo records it too. */
static void
SV_WorldText(int player, const float *origin, const char *text, const char *style)
{
	vec3_t spot;
	int i;

	if (!origin || !text || !text[0])
	{
		return;
	}

	VectorCopy(origin, spot);

	/* optech2: text for one player stays out of the demo, which every viewer sees */
	if (svs.demofile && (player < 0))
	{
		MSG_WriteByte(&svs.demo_multicast, svc_worldtext);
		MSG_WritePos(&svs.demo_multicast, spot, PROTOCOL_VERSION);
		MSG_WriteString(&svs.demo_multicast, style ? style : "");
		MSG_WriteString(&svs.demo_multicast, text);
	}

	for (i = 0; i < maxclients->value; i++)
	{
		client_t *client = &svs.clients[i];

		if ((client->state < cs_spawned) || (client->protocol != PROTOCOL_VERSION) || ((player >= 0) && (i != player)))
		{
			continue;
		}

		if (player < 0)
		{
			vec3_t eye;

			SV_ClientEye(client, eye);

			if (!PF_inPVS(eye, spot))
			{
				continue;
			}
		}

		MSG_WriteByte(&client->datagram, svc_worldtext);
		MSG_WritePos(&client->datagram, spot, client->protocol);
		MSG_WriteString(&client->datagram, style ? style : "");
		MSG_WriteString(&client->datagram, text);
	}
}

/* optech2: the temp entity types that are a position-only explosion (what
   SV_Explosion can send, and send plainly to other protocols) */
static qboolean
SV_ExplosionType(int type)
{
	switch (type)
	{
		case TE_EXPLOSION1:
		case TE_EXPLOSION1_BIG:
		case TE_EXPLOSION1_NP:
		case TE_EXPLOSION1_NL:
		case TE_EXPLOSION2:
		case TE_EXPLOSION2_NL:
		case TE_ROCKET_EXPLOSION:
		case TE_ROCKET_EXPLOSION_WATER:
		case TE_GRENADE_EXPLOSION:
		case TE_GRENADE_EXPLOSION_WATER:
		case TE_PLASMA_EXPLOSION:
			return true;

		default:
			return false;
	}
}

/* optech2: server extension 7, a coloured explosion: svc_explosion to
   clients on our protocol that can hear it, the plain temp entity to the
   rest. A server demo records it too. */
static void
SV_Explosion(const float *origin, int type, int color, float scale)
{
	vec3_t spot;
	const int scale_byte = (int)Q_clamp(scale * 32.0f, 1.0f, 255.0f);
	int i;

	if (!origin || !SV_ExplosionType(type))
	{
		return;
	}

	VectorCopy(origin, spot);

	if (svs.demofile)
	{
		MSG_WriteByte(&svs.demo_multicast, svc_explosion);
		MSG_WriteByte(&svs.demo_multicast, type);
		MSG_WritePos(&svs.demo_multicast, spot, PROTOCOL_VERSION);
		MSG_WriteLong(&svs.demo_multicast, color);
		MSG_WriteByte(&svs.demo_multicast, scale_byte);
	}

	for (i = 0; i < maxclients->value; i++)
	{
		client_t *client = &svs.clients[i];
		vec3_t ear;

		if (client->state < cs_spawned)
		{
			continue;
		}

		SV_ClientEye(client, ear);

		if (!PF_inPHS(ear, spot))
		{
			continue;
		}

		if (client->protocol == PROTOCOL_VERSION)
		{
			MSG_WriteByte(&client->datagram, svc_explosion);
			MSG_WriteByte(&client->datagram, type);
			MSG_WritePos(&client->datagram, spot, client->protocol);
			MSG_WriteLong(&client->datagram, color);
			MSG_WriteByte(&client->datagram, scale_byte);
		}
		else
		{
			MSG_WriteByte(&client->datagram, svc_temp_entity);
			MSG_WriteByte(&client->datagram, type);
			MSG_WritePos(&client->datagram, spot, client->protocol);
		}
	}
}

/* optech2: engine services for our game library (optech2_ext.h) */
static const optech2_server_import_t sv_optech2_import = {
	OPTECH2_SERVER_EXT_VERSION,
	Nav_GetPathToGoal,
	Nav_GetPathToGoalSized,
	SV_LocalSound,
	Phys_AddBox,
	Phys_Remove,
	Phys_GetState,
	Phys_Impulse,
	Phys_RadialPush,
	Phys_BodyCount,
	SV_ModelBounds,
	SV_WorldText,
	SV_Explosion,
};

/* optech2: the import as a game built for an older version expects it (the
   table grows at its end, so its fields come first) */
static optech2_server_import_t sv_optech2_import_for_game;

static const optech2_server_ext_t *sv_optech2_ext;
static const optech2_edit_ext_t *sv_edit_ext; /* optech2: live editing, NULL if the game hasn't it */

static void
SV_ConnectGameExtensions(void)
{
	OPtech2_GetExtension_t get_extension = (OPtech2_GetExtension_t)Sys_GetGameProc("OPtech2_GetExtension");
	const optech2_server_ext_t *ext = get_extension ? get_extension(OPTECH2_EXT_SERVER) : NULL;
	const optech2_edit_ext_t *edit = get_extension ? get_extension(OPTECH2_EXT_EDIT) : NULL;

	sv_optech2_ext = NULL;
	sv_edit_ext = NULL;

	if (edit && (edit->version == OPTECH2_EDIT_EXT_VERSION) && edit->SpawnedEntity && edit->SpawnEntity &&
		edit->RemoveEntity)
	{
		sv_edit_ext = edit;
	}

	if (ext && (ext->version >= 5) && (ext->version <= OPTECH2_SERVER_EXT_VERSION) && ext->SetImport)
	{
		sv_optech2_ext = ext;
		sv_optech2_import_for_game = sv_optech2_import;
		sv_optech2_import_for_game.version = ext->version;
		ext->SetImport(&sv_optech2_import_for_game);
		Com_DPrintf("game library: optech2_server extension connected\n");
	}
}

/* optech2: the game library's net fields (optech2_ext.h), checked against
   its edict size; sv_num_netfields is 0 for games without them */
typedef struct
{
	char name[32];
	int type;
	int offset;
} sv_netfield_t;

static sv_netfield_t sv_netfields[OPTECH2_MAX_NETFIELDS];
static int sv_num_netfields;

static int
SV_NetFieldSize(int type)
{
	switch (type)
	{
		case OPTECH2_NETFIELD_INT8:
		case OPTECH2_NETFIELD_UINT8:
			return 1;
		case OPTECH2_NETFIELD_INT16:
		case OPTECH2_NETFIELD_UINT16:
			return 2;
		case OPTECH2_NETFIELD_INT32:
		case OPTECH2_NETFIELD_UINT32:
		case OPTECH2_NETFIELD_FLOAT:
			return 4;
		default:
			return 0;
	}
}

/* after the game's Init, when its edict size is known */
static void
SV_ConnectNetFields(void)
{
	OPtech2_GetExtension_t get_extension = (OPtech2_GetExtension_t)Sys_GetGameProc("OPtech2_GetExtension");
	const optech2_netfields_ext_t *ext = get_extension ? get_extension(OPTECH2_EXT_NETFIELDS) : NULL;
	int i, j;

	sv_num_netfields = 0;

	/* optech2: a re-release game's fields are in its own edicts (not our shadows) */
	const int known_size = sv_rerelease_game ? SV_RR_EdictKnownSize() : (int)sizeof(edict_t);
	const int edict_size = sv_rerelease_game ? SV_RR_EdictSize() : ge->edict_size;

	if (!ext)
	{
		return;
	}

	if (ext->version != OPTECH2_NETFIELDS_EXT_VERSION)
	{
		Com_Printf("game library: net fields version %d, the engine needs %d; no net fields\n",
			ext->version, OPTECH2_NETFIELDS_EXT_VERSION);
		return;
	}

	if ((ext->num_fields < 0) || (ext->num_fields > OPTECH2_MAX_NETFIELDS) || (ext->num_fields && !ext->fields))
	{
		Com_Printf("game library: %d net fields, at most %d; no net fields\n", ext->num_fields,
			OPTECH2_MAX_NETFIELDS);
		return;
	}

	for (i = 0; i < ext->num_fields; i++)
	{
		const optech2_netfield_t *field = &ext->fields[i];
		int size = SV_NetFieldSize(field->type);

		if (!field->name || !field->name[0] || (strlen(field->name) >= sizeof(sv_netfields[0].name)) || !size ||
			(field->offset < known_size) || (field->offset + size > edict_size))
		{
			Com_Printf("game library: net field %d (%s) is bad; no net fields\n", i,
				field->name ? field->name : "no name");
			return;
		}

		for (j = 0; j < i; j++)
		{
			if (!strcmp(sv_netfields[j].name, field->name))
			{
				Com_Printf("game library: net field %s twice; no net fields\n", field->name);
				return;
			}
		}

		Q_strlcpy(sv_netfields[i].name, field->name, sizeof(sv_netfields[i].name));
		sv_netfields[i].type = field->type;
		sv_netfields[i].offset = field->offset;
	}

	sv_num_netfields = ext->num_fields;
	Com_DPrintf("game library: %d net fields\n", sv_num_netfields);
}

/* an entity's net field values for its state; zeroes past the game's fields */
void
SV_GetNetFields(const edict_t *svent, int *values)
{
	/* optech2: a re-release game's own edict of this number, not its shadow */
	const byte *base = sv_rerelease_game ? SV_RR_EdictBytes(NUM_FOR_EDICT(svent)) : (const byte *)svent;
	int i;

	memset(values, 0, OPTECH2_MAX_NETFIELDS * sizeof(int));

	if (!base)
	{
		return;
	}

	for (i = 0; i < sv_num_netfields; i++)
	{
		const byte *where = base + sv_netfields[i].offset;

		switch (sv_netfields[i].type)
		{
			case OPTECH2_NETFIELD_INT8:
				values[i] = *(const signed char *)where;
				break;
			case OPTECH2_NETFIELD_UINT8:
				values[i] = *where;
				break;
			case OPTECH2_NETFIELD_INT16:
			{
				short value;
				memcpy(&value, where, sizeof(value));
				values[i] = value;
				break;
			}
			case OPTECH2_NETFIELD_UINT16:
			{
				unsigned short value;
				memcpy(&value, where, sizeof(value));
				values[i] = value;
				break;
			}
			default: /* 32 bits; floats as their bits */
				memcpy(&values[i], where, sizeof(int));
				break;
		}
	}
}

/* the field list for a client (svc_netfields), after the serverdata; our
   protocol only, and only when the game has fields */
void
SV_WriteNetFields(sizebuf_t *msg, int protocol)
{
	int i;

	if ((protocol != PROTOCOL_VERSION) || !sv_num_netfields)
	{
		return;
	}

	MSG_WriteByte(msg, svc_netfields);
	MSG_WriteByte(msg, sv_num_netfields);

	for (i = 0; i < sv_num_netfields; i++)
	{
		MSG_WriteByte(msg, sv_netfields[i].type);
		MSG_WriteString(msg, sv_netfields[i].name);
	}
}

/* optech2: the loaded game runs at sv_tickrate: our own game library (its
   extension) and re-release ones (they read gi.tick_rate). Classic game
   libraries count 0.1 s per frame and would run that many times too fast. */
qboolean
SV_GameRunsAtTickrate(void)
{
	if (!ge || (ge->apiversion == GAME_API_R97_VERSION))
	{
		return false;
	}

	return (sv_optech2_ext != NULL) || sv_rerelease_game;
}

/*
 * Called when either the entire server is being killed, or
 * it is changing to a different game directory.
 */
void
SV_ShutdownGameProgs(void)
{
	if (!ge)
	{
		return;
	}

	ge->Shutdown();

	if (sv_optech2_ext)
	{
		sv_optech2_ext->SetImport(NULL); /* optech2 */
		sv_optech2_ext = NULL;
	}

	sv_edit_ext = NULL; /* optech2 */

	sv_num_netfields = 0; /* optech2 */
	Sys_UnloadGame();
	ge = NULL;
}

/*
 * Init the game subsystem for a new map
 */
static void *
GI_TagMalloc(int size, int tag)
{
	if (size < 0)
	{
		Com_Error(ERR_FATAL, "%s: size < 0: %i\n",
			__func__, size);
		return NULL;
	}

	if ((tag > USHRT_MAX) || (tag < 0))
	{
		Com_Printf("%s: tag outside [0, 65535]: %i\n",
			__func__, tag);

		tag = 0;
	}

	return Z_TagMalloc(size, (unsigned short)tag);
}

static void
GI_FreeTags(int tag)
{
	if ((tag > USHRT_MAX) || (tag <= 0))
	{
		Com_Printf("%s: tag outside [1, 65535]: %i\n",
			__func__, tag);

		return;
	}

	Z_FreeTags((unsigned short)tag);
}

/*
 * optech2: player movement for game libraries that call the engine's copy.
 * pmove_t gained airaccelerate at its end; libraries built against the
 * older header (the mission packs, third-party mods) allocate a pmove_t
 * without it. Their part is copied into a full one, airaccelerate is set
 * as the server announces it (CS_AIRACCEL), and the results copied back,
 * so the engine never reads past the caller's struct.
 */
#define PMOVE_OLD_SIZE offsetof(pmove_t, airaccelerate)

static void
PF_PmoveFull(pmove_t *caller_pmove, int *origin)
{
	pmove_t pm;

	memcpy(&pm, caller_pmove, PMOVE_OLD_SIZE);
	pm.airaccelerate = (float)atof(sv.configstrings[CS_AIRACCEL]);
	pm.n64_physics = false;

	if (origin)
	{
		PmoveEx(&pm, origin);
	}
	else
	{
		Pmove(&pm);
	}

	memcpy(caller_pmove, &pm, PMOVE_OLD_SIZE);
}

static void
PF_Pmove(pmove_t *pmove)
{
	PF_PmoveFull(pmove, NULL);
}

static void
PF_PmoveEx(pmove_t *pmove, int *origin)
{
	PF_PmoveFull(pmove, origin);
}

void
SV_InitGameProgs(void)
{
	game_import_t import;

	/* unload anything we have now */
	if (ge)
	{
		SV_ShutdownGameProgs();
	}

	Com_Printf("-------- game initialization -------\n");

	/* load a new game dll */
	import.multicast = SV_Multicast;
	import.unicast = PF_Unicast;
	import.bprintf = SV_BroadcastPrintf;
	import.dprintf = PF_dprintf;
	import.cprintf = PF_cprintf;
	import.centerprintf = PF_centerprintf;
	import.error = PF_error;

	import.linkentity = SV_LinkEdict;
	import.unlinkentity = SV_UnlinkEdict;
	import.BoxEdicts = SV_AreaEdicts;
	import.trace = SV_Trace;
	import.pointcontents = SV_PointContents;
	import.setmodel = PF_setmodel;
	import.inPVS = PF_inPVS;
	import.inPHS = PF_inPHS;
	import.Pmove = PF_Pmove;

	import.modelindex = SV_ModelIndex;
	import.soundindex = SV_SoundIndex;
	import.imageindex = SV_ImageIndex;

	import.configstring = PF_Configstring;
	import.sound = PF_StartSound;
	import.positioned_sound = SV_StartSound;

	import.WriteChar = PF_WriteChar;
	import.WriteByte = PF_WriteByte;
	import.WriteShort = PF_WriteShort;
	import.WriteLong = PF_WriteLong;
	import.WriteFloat = PF_WriteFloat;
	import.WriteString = PF_WriteString;
	import.WritePosition = PF_WritePos;
	import.WriteDir = PF_WriteDir;
	import.WriteAngle = PF_WriteAngle;

	import.TagMalloc = GI_TagMalloc;
	import.TagFree = Z_Free;
	import.FreeTags = GI_FreeTags;

	import.cvar = Cvar_Get;
	import.cvar_set = Cvar_Set;
	import.cvar_forceset = Cvar_ForceSet;

	import.argc = Cmd_Argc;
	import.argv = Cmd_Argv;
	import.args = Cmd_Args;
	import.AddCommandString = Cbuf_AddText;

#ifndef DEDICATED_ONLY
	import.DebugGraph = SCR_DebugGraph;
#endif

	import.SetAreaPortalState = CM_SetAreaPortalState;
	import.AreasConnected = CM_AreasConnected;

	/* Extension to classic Quake2 API */
	import.LoadFile = FS_LoadFile;
	import.FreeFile = FS_FreeFile;
	import.Gamedir = FS_Gamedir;
	import.CreatePath = FS_CreatePath;
	import.GetConfigString = PF_ConfigStringGet;
	import.GetModelInfo = PF_GetModelInfo;
	import.GetModelFrameInfo = PF_GetModelFrameInfo;
	import.PmoveEx = PF_PmoveEx;
	import.LocalizationMessage = PF_LocalizationMessage;
	import.LocalizationUIMessage = SV_LocalizationUIMessage;
	import.TagRealloc = Z_TagRealloc;

	{
		qboolean rerelease;
		void *api;

		/* optech2: game libraries that write files by relative path (q2arpg's q2rpg/loot_stats.csv)
		   write them in the user folder, never where the game was started (the Steam install):
		   the working directory is the user folder, as play-q2arpg.sh did */
		{
			char user_dir[MAX_OSPATH];
			char *slash;

			Q_strlcpy(user_dir, FS_Gamedir(), sizeof(user_dir));
			slash = strrchr(user_dir, '/');

			if (slash && (slash != user_dir))
			{
				*slash = '\0';

				if (!Sys_SetWorkDir(user_dir))
				{
					Com_DPrintf("Couldn't change to %s\n", user_dir);
				}
			}
		}

		/* optech2: a folder may have a re-release game library (game API 2023) instead */
		api = Sys_GetGameAPI(&import, SV_RR_GameImport(), &rerelease);
		ge = rerelease ? SV_RR_Connect(api) : (game_export_t *)api;

		if (!ge && rerelease)
		{
			Sys_UnloadGame();
		}
	}

	if (!ge)
	{
		Com_Error(ERR_DROP, "failed to load game DLL");
		return;
	}

	SV_ConnectGameExtensions(); /* optech2 */

	if (ge->apiversion != GAME_API_VERSION &&
		ge->apiversion != GAME_API_R97_VERSION)
	{
		int version;

		version = ge->apiversion;
		Sys_UnloadGame();
		ge = NULL;

		Com_Error(ERR_DROP, "game is version %i, not %i",
			version, GAME_API_VERSION);
		return;
	}

	ge->Init();
	SV_ConnectNetFields(); /* optech2 */

	Com_Printf("------------------------------------\n\n");
}

/*
 * optech2: live editing for the in-game editor (client/editor). Only while
 * this machine runs the level (single player, or the host) and the game
 * library offers it.
 */
qboolean
SV_LiveEditAvailable(void)
{
	return sv_edit_ext && (sv.state == ss_game) && ge;
}

int
SV_LiveSpawnedEntity(int map_index)
{
	return SV_LiveEditAvailable() ? sv_edit_ext->SpawnedEntity(map_index) : -1;
}

int
SV_LiveSpawnEntity(const char *entity_text, int replace, int map_index)
{
	return SV_LiveEditAvailable() ? sv_edit_ext->SpawnEntity(entity_text, replace, map_index) : -1;
}

void
SV_LiveRemoveEntity(int edict)
{
	if (SV_LiveEditAvailable())
	{
		sv_edit_ext->RemoveEntity(edict);
	}
}

/* optech2: changes each time a level is spawned, so the editor knows its
   live entity numbers are stale */
int
SV_LiveLevelCount(void)
{
	return svs.spawncount;
}
