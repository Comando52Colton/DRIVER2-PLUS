#include "driver2.h"
#include "scores.h"
#include "glaunch.h"
#include "mission.h"
#include "loadsave.h"

SCORE_TABLES ScoreTables;
EXTRA_SCORE_TABLES ExtraScoreTables;	// [A]
EXTRA_TRAIL_TABLES ExtraTrailTables;	// [A]
CARNAGE_TABLES CarnageTables;	// [A]
PLAYER_SCORE gPlayerScore;

// [D] [T]
void InitialiseScoreTables(void)
{
	int i, j;

	for (i = 0; i < 4; i++)
	{
		for (j = 0; j < 2; j++)
			ResetTable(ScoreTables.GetawayTable[i][j]);

		for (j = 0; j < 2; j++)
			ResetTable(ScoreTables.CheckpointTable[i][j]);

		for (j = 0; j < 2; j++)
			ResetTable(ScoreTables.TrailblazerTable[i][j]);

		for (j = 0; j < 2; j++)
			ResetTable(ScoreTables.GateRaceTable[i][j]);

		ResetTable(ScoreTables.SurvivalTable[i][0]);
		ResetTable(CarnageTables.CarnageTable[i]);

		// [A] areas 2-3 of Getaway and Checkpoint
		for (j = 0; j < 2; j++)
		{
			ResetTable(ExtraScoreTables.GetawayTable[i][j]);
			ResetTable(ExtraScoreTables.CheckpointTable[i][j]);
			ResetTable(ExtraTrailTables.GateRaceTable[i][j]);
			ResetTable(ExtraTrailTables.TrailblazerTable[i][j]);
		}
	}

	gPlayerScore.time = 0;
	gPlayerScore.P2time = 0;
	gPlayerScore.items = 0;
	gPlayerScore.P2items = 0;

	strcpy(gPlayerScore.name, "Mr.X");
}


// [D] [T]
void AddScoreToTable(SCORE_ENTRY *table, int entry)
{
	int i;

	i = 3;
	table = table + 4;
	while (entry <= i)
	{
		*table = table[-1];
		table--;
		i--;
	}

	table->time = gPlayerScore.time;
	table->items = gPlayerScore.items;

	strcpy(table->name, gPlayerScore.name);

#ifndef PSX
	SaveCurrentProfile(1);
#endif
}

// [D] [T]
int CheckGetawayPlacing(SCORE_ENTRY *table)
{
	int i;

	i = 0;
	while (gPlayerScore.time == -1 || table->time != -1 && table->time <= gPlayerScore.time) 
	{
		i++;
		table++;

		if (i > 4)
			return -1;
	}

	return i;
}

// [D] [T]
int CheckTrailblazerPlacing(SCORE_ENTRY *table)
{
	int i;

	i = 0;

	do {
		if (gPlayerScore.items == -1) 
		{
			if (gPlayerScore.time != -1) 
			{
				if (table->time == -1) 
					return i;

				if (table->time < gPlayerScore.time)
					return i;

			}
		}
		else if (table->items == -1 || table->items < gPlayerScore.items)
		{
			return i;
		}

		i++;
		table++;

		if (i > 4)
			return -1;

	} while (true);
}

// [D] [T]
int CheckCheckpointPlacing(SCORE_ENTRY *table)
{
	int i;

	i = 0;
	while (gPlayerScore.time == -1 || table->time != -1 && table->time <= gPlayerScore.time) 
	{
		i++;
		table++;

		if (i > 4)
			return -1;
	}
	return i;
}

// [D] [T]
int CheckSurvivalPlacing(SCORE_ENTRY *table)
{
	int i;

	i = 0;
	while (gPlayerScore.time == -1 || table->time != -1 && gPlayerScore.time <= table->time) 
	{
		i++;
		table++;
		if (i > 4) 
			return -1;
	}
	return i;
}

// [A] the most damage first
static int CheckCarnagePlacing(SCORE_ENTRY *table)
{
	int i;

	if (gPlayerScore.time <= 0)
		return -1;

	for (i = 0; i < 5; i++)
	{
		if (table[i].time == -1 || gPlayerScore.time > table[i].time)
			return i;
	}

	return -1;
}

// [D] [T]
int OnScoreTable(SCORE_ENTRY **tablept)
{
	int position;
	SCORE_ENTRY *table;

	// [A] Getaway and Checkpoint have 4 areas per city, all other games only have 2.
	// Anything else (e.g. extra multiplayer areas) has no table.
	if (gSubGameNumber < 0 || (gSubGameNumber > 1 && (gSubGameNumber > 3 || (GameType != GAME_GETAWAY && GameType != GAME_CHECKPOINT &&
		GameType != GAME_GATERACE && GameType != GAME_TRAILBLAZER))))
		return -1;

	switch (GameType)
	{
	case GAME_GETAWAY:
		table = GetGetawayTable(GameLevel, gSubGameNumber);
		position = CheckGetawayPlacing(table);
		break;
	case GAME_GATERACE:
		table = GetGateRaceTable(GameLevel, gSubGameNumber);
		position = CheckTrailblazerPlacing(table);
		break;
	case GAME_CHECKPOINT:
		table = GetCheckpointTable(GameLevel, gSubGameNumber);
		position = CheckCheckpointPlacing(table);
		break;
	case GAME_TRAILBLAZER:
		table = GetTrailblazerTable(GameLevel, gSubGameNumber);
		position = CheckTrailblazerPlacing(table);
		break;
	case GAME_CARNAGE:
		table = CarnageTables.CarnageTable[GameLevel];
		position = CheckCarnagePlacing(table);
		break;
	case GAME_SURVIVAL:
		table = ScoreTables.SurvivalTable[GameLevel][gSubGameNumber];
		position = CheckSurvivalPlacing(table);
		break;
	default:
		return -1;
	}

	if (tablept != NULL)
		*tablept = table;

	return position;
}

// [A] returns the Getaway table of an area (0-1 in ScoreTables, 2-3 in ExtraScoreTables), or NULL if there is none
SCORE_ENTRY* GetGetawayTable(int level, int area)
{
	if (level < 0 || level > 3 || area < 0 || area > 3)
		return NULL;

	return (area < 2) ? ScoreTables.GetawayTable[level][area] : ExtraScoreTables.GetawayTable[level][area - 2];
}

// [A] same for Checkpoint
SCORE_ENTRY* GetCheckpointTable(int level, int area)
{
	if (level < 0 || level > 3 || area < 0 || area > 3)
		return NULL;

	return (area < 2) ? ScoreTables.CheckpointTable[level][area] : ExtraScoreTables.CheckpointTable[level][area - 2];
}

// [A] same for Gate Race
SCORE_ENTRY* GetGateRaceTable(int level, int area)
{
	if (level < 0 || level > 3 || area < 0 || area > 3)
		return NULL;

	return (area < 2) ? ScoreTables.GateRaceTable[level][area] : ExtraTrailTables.GateRaceTable[level][area - 2];
}

// [A] same for Trailblazer
SCORE_ENTRY* GetTrailblazerTable(int level, int area)
{
	if (level < 0 || level > 3 || area < 0 || area > 3)
		return NULL;

	return (area < 2) ? ScoreTables.TrailblazerTable[level][area] : ExtraTrailTables.TrailblazerTable[level][area - 2];
}

// [D] [T]
void ResetTable(SCORE_ENTRY *table)
{
	int i;

	i = 0;
	while (i < 5)
	{
		table->time = -1;
		table->items = -1;
		strcpy(table->name, "-");
		table++;
		i++;
	}
}





