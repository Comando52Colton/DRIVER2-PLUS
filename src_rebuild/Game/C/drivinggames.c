#include "driver2.h"
#include "drivinggames.h"
#include "scores.h"
#include "mission.h"
#include "cutscene.h"
#include "main.h"
#include "system.h"
#include "draw.h"
#include "cars.h"
#include "players.h"
#include "cosmetic.h"
#include "bcollide.h"
#include "camera.h"
#include "convert.h"
#include "gamesnd.h"
#include "map.h"
#include "sound.h"
#include "glaunch.h"
#include "civ_ai.h"
#include "cop_ai.h"
#include "debris.h"

#ifdef CUTSCENE_RECORDER
#include "civ_ai.h"
#include "cop_ai.h"
#include "dr2roads.h"
#include "pres.h"
#include "state.h"
#include "../utils/ini.h"
#endif

#include "ASM/rndrasm.h"

struct TRAILBLAZER_DATA
{
	int x, z;
	short y, rot;
};

struct SMASHED_CONE
{
	VECTOR position;
	VECTOR velocity;
	short rot_speed;
	char cone;
	u_char active : 7;
	u_char side : 1;
};

MODEL* gTrailblazerConeModel; 
SMASHED_CONE smashed_cones[MAX_SMASHED_CONES];

TRAILBLAZER_DATA *gTrailblazerData;
int gTrailblazerConeCount;
int gTrailblazerConeIndex;
static int gTrailblazerPrevConeDelay = 0;

static int wrongside[2][MAX_SMASHED_CONES];
static int current_smashed_cone = 0;

#ifdef CUTSCENE_RECORDER

// [A] Trail recorder for Trailblazer / Gate Race. Drive to lay out 100 cones.
int gTrailRecNumber = 0;		// TRAIL.<number> being recorded, 0 = off

static TRAILBLAZER_DATA gTrailRecData[100];
static int gTrailRecCount = 0;
static int gTrailRecBaseMission = 0;
static int gTrailRecGates = 0;
static int gTrailRecSpacing = 5000;
static int gTrailRecFirstSpacing = 1000;	// start position to first cone
static int gTrailRecLastRot = 0;
static int gTrailRecTraffic = 0;
static int gTrailRecHasStart = 0;
static int gTrailRecSaved = 0;
static VECTOR gTrailRecLast;

void InitTrailRecorder(char* configFilename)
{
	ini_t* config = ini_load(configFilename);

	if (!config)
	{
		printError("Unable to open '%s'!\n", configFilename);
		return;
	}

	ini_sget(config, "settings", "mission", "%d", &gTrailRecNumber);
	gTrailRecBaseMission = gTrailRecNumber;
	ini_sget(config, "settings", "baseMission", "%d", &gTrailRecBaseMission);
	ini_sget(config, "settings", "gates", "%d", &gTrailRecGates);
	ini_sget(config, "settings", "spacing", "%d", &gTrailRecSpacing);
	ini_sget(config, "settings", "firstSpacing", "%d", &gTrailRecFirstSpacing);
	ini_sget(config, "settings", "traffic", "%d", &gTrailRecTraffic);
	ini_free(config);

	if (gTrailRecNumber <= 0)
	{
		printError("'%s' needs a mission number in [settings]!\n", configFilename);
		return;
	}

	gCurrentMissionNumber = gTrailRecBaseMission;
	GameType = GAME_TAKEADRIVE;
	CameraCnt = 0;

	SetState(STATE_GAMELAUNCH);
}

// called while the mission loads: no timer, cops or (optionally) traffic
void TrailRec_SetupMission(void)
{
	if (!gTrailRecNumber)
		return;

	Mission.timer[0].flags = Mission.timer[1].flags = 0;
	maxCopCars = 0;
	CopsAllowed = 0;
	gPlayerImmune = 1;

	if (!gTrailRecTraffic)
		maxCivCars = 0;

	PlayerStartInfo[0]->type = 1;	// always start in the car
}

static void TrailRec_Save(void)
{
	char filename[64];
	FILE* fp;

	_mkdir("TRAILS_REC");
	sprintf(filename, "TRAILS_REC/TRAIL.%d", gTrailRecNumber);

	fp = fopen(filename, "wb");

	if (!fp)
	{
		printError("Unable to write '%s'!\n", filename);
		return;
	}

	gTrailRecSaved = fwrite(gTrailRecData, sizeof(gTrailRecData), 1, fp) == 1;
	fclose(fp);

	if (gTrailRecSaved)
		printInfo("Trail saved to '%s'\n", filename);
}

static void TrailRec_Step(void)
{
	CAR_DATA* cp;
	TRAILBLAZER_DATA* tbd;
	VECTOR pos;
	int dx, dz, dist, turn;

	if (gTrailRecCount >= 100 || player[0].playerType != PLAYER_TYPE_CAR)
		return;

	cp = &car_data[player[0].playerCarId];

	pos.vx = cp->hd.where.t[0];
	pos.vy = cp->hd.where.t[1];
	pos.vz = cp->hd.where.t[2];

	if (!gTrailRecHasStart)
	{
		gTrailRecLast = pos;
		gTrailRecLastRot = cp->hd.direction & 4095;
		gTrailRecHasStart = 1;
		return;
	}

	dx = pos.vx - gTrailRecLast.vx;
	dz = pos.vz - gTrailRecLast.vz;

	if (gTrailRecCount == 0)
	{
		dist = gTrailRecFirstSpacing;
	}
	else
	{
		dist = gTrailRecSpacing;

		// the original trails bunch cones up through corners
		turn = ABS((((cp->hd.direction - gTrailRecLastRot) + 2048) & 4095) - 2048);

		if (turn >= 512)		// 45 degrees or more
			dist = dist * 11 / 20;
		else if (turn >= 228)	// 20 degrees or more
			dist = dist * 4 / 5;
	}

	// 64 bit so respawns or huge spacing values can't overflow
	if ((long long)dx * dx + (long long)dz * dz < (long long)dist * dist)
		return;

	tbd = &gTrailRecData[gTrailRecCount++];
	tbd->x = pos.vx;
	tbd->z = pos.vz;
	tbd->y = -MapHeight(&pos);	// cone heights are stored "down positive"
	tbd->rot = cp->hd.direction & 4095;

	gTrailRecLast = pos;
	gTrailRecLastRot = tbd->rot;

	if (gTrailRecCount == 100)
		TrailRec_Save();
}

void TrailRec_Draw(void)
{
	char text[64];

	if (!gTrailRecNumber)
		return;

	SetTextColour(128, 128, 128);

	if (gTrailRecSaved)
		sprintf(text, "Saved TRAIL.%d", gTrailRecNumber);
	else if (gTrailRecCount == 100)
		sprintf(text, "Save failed!");
	else
		sprintf(text, "Cones: %d of 100", gTrailRecCount);

	PrintString(text, 5, 205);
}

#endif // CUTSCENE_RECORDER

void TrailRec_Reset(void)
{
#ifdef CUTSCENE_RECORDER
	gTrailRecNumber = 0;
#endif
}

// [A] Carnage, after the Driver 1 game of the same name
#define CARNAGE_MAX_SCORE	999999

int gCarnageScore = 0;

struct CARNAGE_VALUE
{
	const char* name;	// part of the smashable model name
	int value;
};

// values are Driver 1's, except NEWS and DRINKS which it doesn't have
static const CARNAGE_VALUE gCarnageValues[] = {
	{ "CONE", 100 }, { "BOX", 50 }, { "BIN", 200 }, { "BARRIER", 250 }, { "FENCE", 250 },
	{ "PHONE", 300 }, { "SIGN", 200 }, { "TABLE", 250 }, { "CHAIR", 150 }, { "PARKING", 500 },
	{ "BARREL", 300 }, { "BENCH", 700 }, { "UMBRELLA", 175 }, { "NEWS", 400 }, { "DRINKS", 1000 },
};

static void Carnage_AddScore(int value)
{
	// nothing counts once the game is over
	if (GameType != GAME_CARNAGE || Mission.gameover_delay != -1)
		return;

	gCarnageScore = MIN(gCarnageScore + value, CARNAGE_MAX_SCORE);
}

// called while the mission loads, so any mission file plays by Carnage rules
void Carnage_SetupMission(void)
{
	if (GameType != GAME_CARNAGE)
		return;

	Mission.timer[0].flags = TIMER_FLAG_ACTIVE | TIMER_FLAG_COMPLETE_ON_OUT;
}

// damage done to a car. Same scoring as Driver 1: $100 for every 120 points
void Carnage_CarDamage(CAR_DATA* cp, int amount)
{
	if (cp->controlType != CONTROL_TYPE_CIV_AI || (cp->controlFlags & CONTROL_FLAG_COP))
		return;

	Carnage_AddScore(100 * (amount / 120));
}

void Carnage_SmashObject(int modelIdx)
{
	SMASHABLE_OBJECT* sip;
	int i;

	for (sip = smashable; sip->name != NULL; sip++)
	{
		if (sip->modelIdx != modelIdx)
			continue;

		for (i = 0; i < numberOf(gCarnageValues); i++)
		{
			if (strstr(sip->name, gCarnageValues[i].name))
			{
				Carnage_AddScore(gCarnageValues[i].value);
				return;
			}
		}
	}
}

// [D] [T]
void InitDrivingGames(void)
{
	char filename[64];
	int i;
	int j;

	if (NewLevel)
		gTrailblazerData = NULL;
	
	gPlayerScore.time = 0;
	gPlayerScore.items = 0;
	gPlayerScore.P2time = 0;
	gPlayerScore.P2items = 0;

	if (GameType == GAME_GATERACE || GameType == GAME_TRAILBLAZER) 
	{
		gTrailblazerConeCount = 0;
		gTrailblazerConeIndex = 0;

		if(NewLevel)
		{
			gTrailblazerData = (TRAILBLAZER_DATA*)D_MALLOC(sizeof(TRAILBLAZER_DATA) * 100); // [A] use malloc

			sprintf(filename, "TRAILS\\TRAIL.%d", gCurrentMissionNumber);

			if (FileExists(filename) != 0)
				Loadfile(filename, (char*)gTrailblazerData);
		}
	}

	for (i = 0; i < 2; i++)
	{
		for (j = 0; j < MAX_SMASHED_CONES; j++)
            wrongside[i][j] = 0;
    }

	for (i = 0; i < MAX_SMASHED_CONES; i++)
	{
		smashed_cones[i].cone = -1;
		smashed_cones[i].active = 0;
		smashed_cones[i].side = 0;
		smashed_cones[i].rot_speed = 0;
    }

    current_smashed_cone = 0;
    gTrailblazerPrevConeDelay = 0;
	gCarnageScore = 0;

#ifdef CUTSCENE_RECORDER
	if (gTrailRecNumber)
	{
		// also runs on restart, which starts the recording over
		ClearMem((char*)gTrailRecData, sizeof(gTrailRecData));
		gTrailblazerData = gTrailRecData;
		gTrailblazerConeIndex = 0;
		gTrailRecCount = 0;
		gTrailRecHasStart = 0;
		gTrailRecSaved = 0;
	}
#endif
}


// [D] [T]
int CarConeCollision(VECTOR *pPos, int car)
{
	int model;
	CDATA2D cd[2];
	CAR_DATA* cp1;
	
	cd[0].x.vx = pPos->vx;
	cd[0].x.vz = pPos->vz;
	cd[0].length[0] = 40;
	cd[0].length[1] = 40;
	cd[0].theta = pPos->pad;

	cp1 = &car_data[car];

	if (cp1->controlType == CONTROL_TYPE_NONE) 
		return 0;

	model = cp1->ap.model;

	cd[1].x.vx = cp1->hd.where.t[0];
	cd[1].length[0] = car_cosmetics[model].colBox.vz;
	cd[1].length[1] = car_cosmetics[model].colBox.vx;

	cd[1].theta = cp1->hd.direction;
	cd[1].x.vz = cp1->hd.where.t[2];

	return bcollided2d(cd);
}

void GetConePos(int cone, VECTOR* pos, int side);

// [D] [T]
void SetSmashedCone(int cone, VECTOR *velocity, int player, int side)
{
	int chan;
	TRAILBLAZER_DATA *tbd;
	SMASHED_CONE *sc;

	sc = smashed_cones + current_smashed_cone;
	current_smashed_cone++;

	if (current_smashed_cone > MAX_SMASHED_CONES-1)
		current_smashed_cone = 0;
	
	sc->rot_speed = 256;
	sc->side = side;
	sc->cone = cone;

	GetConePos(cone, &sc->position, side);

	sc->velocity.vx = velocity->vx >> 10;
	sc->velocity.vz = velocity->vz >> 10;

	if (sc->velocity.vx < 0)
		sc->velocity.vy = velocity->vx;
	else 
		sc->velocity.vy = -velocity->vx;

	if (sc->velocity.vz < 0)
		sc->velocity.vy += velocity->vz;
	else
		sc->velocity.vy -= velocity->vz;
	
	sc->velocity.vy /= 2;

	if ((rand() & 1) == 0)
		sc->rot_speed = -sc->velocity.vy;
	else
		sc->rot_speed = sc->velocity.vy;

	if (sc->velocity.vy < -67)
		sc->velocity.vy = -67;

	chan = GetFreeChannel();

	if (chan != -1) 
	{
		if (NumPlayers > 1 && NoPlayerControl == 0) 
			SetPlayerOwnsChannel(chan, player);

		tbd = &gTrailblazerData[cone];
		Start3DSoundVolPitch(chan, SOUND_BANK_SFX, 1, tbd->x, tbd->y, tbd->z, -2000, 800);
	}
}


// [D] [T]
void MoveSmashedCones(void)
{
	TRAILBLAZER_DATA *tbd;
	SMASHED_CONE *sc;
	int i;

	if (gTrailblazerData == NULL)
		return;

	sc = smashed_cones;

	for (i = 0;  i < MAX_SMASHED_CONES; i++)
	{
		if (sc->cone != -1) 
		{
			tbd = &gTrailblazerData[sc->cone];

			if (sc->position.vy < 50 - MainPlayer.pos[1])
			{
				sc->position.vx += sc->velocity.vx;
				sc->position.vy += sc->velocity.vy;
				sc->position.vz += sc->velocity.vz;

				sc->velocity.vy += 10;
				sc->active++;

			}
			else
			{
				sc->cone = -1;
				sc->active = 0;
			}
		}
		
		sc++;
	}
}

// [D] [T]
void DrawCone(VECTOR *position, int cone)
{
	MATRIX matrix;
	VECTOR pos;

	if (gTrailblazerData == NULL)
		return;

	if (PositionVisible(position) == 0 || FrustrumCheck(position, gTrailblazerConeModel->bounding_sphere) == -1)
		return;
	
	InitMatrix(matrix);
	_RotMatrixY(&matrix, gTrailblazerData[cone].rot);

	pos.vx = position->vx - camera_position.vx;
	pos.vy = position->vy - camera_position.vy;
	pos.vz = position->vz - camera_position.vz;

	gte_SetRotMatrix(&inv_camera_matrix);

	_MatrixRotate(&pos);
	RenderModel(gTrailblazerConeModel, &matrix, &pos, 0, 0, 0, 0);
}

// [D] [T]
void DrawSmashedCone(SMASHED_CONE *sc)
{
	MATRIX object_matrix;
	VECTOR pos;

	if (FrustrumCheck(&sc->position, gTrailblazerConeModel->bounding_sphere) == -1)
		return;

	InitMatrix(object_matrix);

	RotMatrixY(sc->rot_speed * sc->active * 3 & 4095, &object_matrix);
	RotMatrixZ(sc->rot_speed * sc->active & 4095, &object_matrix);

	pos.vx = sc->position.vx - camera_position.vx;
	pos.vy = sc->position.vy - camera_position.vy;
	pos.vz = sc->position.vz - camera_position.vz;

	Apply_Inv_CameraMatrix(&pos);
	SetRotMatrix(&object_matrix);

	gte_SetTransVector(&pos);

	SetFrustrumMatrix();
	PlotMDL_less_than_128(gTrailblazerConeModel);
}

// [D] [T]
void GetConePos(int cone, VECTOR *pos, int side)
{
	TRAILBLAZER_DATA *tbd;
	int x, z;
	int radius;

	tbd = &gTrailblazerData[cone];

	if (side == -1)
	{
		pos->vx = tbd->x;
		pos->vy = tbd->y;
		pos->vz = tbd->z;
		pos->pad = tbd->rot;	// [A] store cone rotation
	}
	else 
	{
		radius = cone * -4 + 600;

		x = radius * RCOS(tbd->rot);
		z = -radius * RSIN(tbd->rot);

		if (side == 0) 
		{
			pos->vx = tbd->x - FIXED(x);
			pos->vy = tbd->y;
			pos->vz = tbd->z - FIXED(z);
		}
		else 
		{
			pos->vx = tbd->x + FIXED(x);
			pos->vy = tbd->y;
			pos->vz = tbd->z + FIXED(z);
		}

		pos->pad = tbd->rot;	// [A] store cone rotation
	}
}

// [D] [T]
void DrawSmashedCones(void)
{
	SMASHED_CONE* sc;
	int i;

	VECTOR wpos;

	if (gTrailblazerData == NULL)
		return;

	for (i = 0; i < MAX_SMASHED_CONES; i++)
	{
		sc = &smashed_cones[i];

		if (sc->active)
		{
			if (GameType == GAME_GATERACE)
			{
				DrawSmashedCone(sc);
			}
			else
			{
				DrawSmashedCone(sc);
			}
		}
	}
}

// [D] [T]
void HandleDrivingGames(void)
{
	char playerCarId;
	TRAILBLAZER_DATA* tbd;
	int id;
	VECTOR vel;
	VECTOR pos1;
	VECTOR pos2;
	int i, j, k;
	int side;
	int cone;

	if (gTrailblazerPrevConeDelay > 0)
		gTrailblazerPrevConeDelay--;

#ifdef CUTSCENE_RECORDER
	if (gTrailRecNumber)
	{
		TrailRec_Step();
		return;
	}
#endif

	if (gTrailblazerData)
	{
		if (GameType == GAME_GATERACE)
		{
			MoveSmashedCones();

			for (id = 0; id < NumPlayers; id++)
			{
				playerCarId = player[id].playerCarId;

				for (i = 0; i < MAX_SMASHED_CONES; i++)
				{
					cone = gTrailblazerConeIndex + i;

					if (cone < 100)
					{
						GetConePos(cone, &pos1, 0);
						GetConePos(cone, &pos2, 1);

						side = 0;

						if (CarConeCollision(&pos1, playerCarId))
							side = 1;
						else if (CarConeCollision(&pos2, playerCarId))
							side = 2;

						if (side == 0)
						{
							int sn, cs;
							int dx, dz;
							int radius;

							tbd = &gTrailblazerData[cone];
							
							radius = (600 - (gTrailblazerConeIndex * 400 + i) / 100) * 4096;

							sn = RSIN(tbd->rot);
							cs = RCOS(tbd->rot);

							dx = player[id].pos[0] - tbd->x;
							dz = player[id].pos[2] - tbd->z;

							if (dx * sn + dz * cs < 1)
							{
								wrongside[id][i] = 1;
								continue;
							}

							if (wrongside[id][i] == 0)
								continue;

							wrongside[id][i] = 0;

							if (ABS(dx * cs - dz * sn) < radius)
							{
								gTrailblazerConeCount++;

								Mission.timer[id].count += 3000;

								if (id == 0)
									gPlayerScore.items++;
								else
									gPlayerScore.P2items++;

								gTrailblazerConeIndex += i + 1;
								gTrailblazerPrevConeDelay = 10;
							}

							// reset side
							for (j = 0; j < 2; j++)
							{
								for (k = 0; k < MAX_SMASHED_CONES; k++)
									wrongside[j][k] = 0;
							}
						}
						else
						{
							vel.vx = FIXED(car_data[playerCarId].st.n.linearVelocity[0]);
							vel.vy = -17;
							vel.vz = FIXED(car_data[playerCarId].st.n.linearVelocity[2]);

							SetSmashedCone(cone, &vel, id, side - 1);
							gTrailblazerConeIndex += i + 1;

							Mission.timer[id].count -= 3000;
							SetPlayerMessage(id, G_LTXT(GTXT_Minus1second), 2, 1);
						}
					}
				}
			}

			if (gTrailblazerConeIndex == 100)
				MissionTargets[NumPlayers - 1].s.target_flags |= TARGET_FLAG_COMPLETED_ALLP;
		}
		else if (GameType == GAME_TRAILBLAZER)
		{
			MoveSmashedCones();

			for (id = 0; id < NumPlayers; id++)
			{
				playerCarId = player[id].playerCarId;

				for (i = 0; i < MAX_SMASHED_CONES; i++)
				{
					cone = gTrailblazerConeIndex + i;

					if (cone < 100)
					{
						GetConePos(cone, &pos1, -1);

						if (CarConeCollision(&pos1, playerCarId))
						{
							Mission.timer[id].count += 3000;

							vel.vx = FIXED(car_data[playerCarId].st.n.linearVelocity[0]);
							vel.vy = -17;
							vel.vz = FIXED(car_data[playerCarId].st.n.linearVelocity[2]);

							SetSmashedCone(cone, &vel, id, -1);

							gTrailblazerConeCount++;
							gTrailblazerConeIndex += i + 1;

							if (id == 0)
								gPlayerScore.items++;
							else
								gPlayerScore.P2items++;
						}
					}
				}
			}

			if (gTrailblazerConeIndex == 100)
				MissionTargets[NumPlayers - 1].s.target_flags |= TARGET_FLAG_COMPLETED_ALLP;
		}
	}

	if (Mission.timer[0].count < 0)
		Mission.timer[0].count = 0;

	if (Mission.timer[1].count < 0)
		Mission.timer[1].count = 0;

	gPlayerScore.time = Mission.timer[0].count;

	if (GameType == GAME_CARNAGE)
		gPlayerScore.time = gCarnageScore;	// [A] the high score is the damage
	gPlayerScore.P2time = Mission.timer[1].count;
}

// [D] [T]
void DrawDrivingGames(void)
{
	int cone;
	int i;
	VECTOR wpos;

#ifdef CUTSCENE_RECORDER
	if (gTrailRecNumber && gTrailblazerConeModel != NULL)
	{
		SetFrustrumMatrix();

		for (i = 0; i < gTrailRecCount; i++)
		{
			if (gTrailRecGates)
			{
				GetConePos(i, &wpos, 0);
				DrawCone(&wpos, i);
				GetConePos(i, &wpos, 1);
				DrawCone(&wpos, i);
			}
			else
			{
				GetConePos(i, &wpos, -1);
				DrawCone(&wpos, i);
			}
		}

		return;
	}
#endif

	if (GameType != GAME_GATERACE && GameType != GAME_TRAILBLAZER ||
		gTrailblazerConeModel == NULL || gTrailblazerData == NULL)
		return;

	SetFrustrumMatrix();

	if (gTrailblazerConeIndex < 100)
	{
		for (i = 0; i < MAX_SMASHED_CONES; i++)
		{
			cone = gTrailblazerConeIndex + i;

			if (gTrailblazerPrevConeDelay)
				cone -= 1;

			if (GameType == GAME_GATERACE)
			{
				GetConePos(cone, &wpos, 0);
				DrawCone(&wpos, cone);

				GetConePos(cone, &wpos, 1);
				DrawCone(&wpos, cone);
			}
			else
			{
				GetConePos(cone, &wpos, -1);
				DrawCone(&wpos, cone);
			}
		}
	}

	DrawSmashedCones();
}



