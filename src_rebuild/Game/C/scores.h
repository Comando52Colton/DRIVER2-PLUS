#ifndef SCORES_H
#define SCORES_H

extern SCORE_TABLES ScoreTables;
extern EXTRA_SCORE_TABLES ExtraScoreTables;	// [A]
extern EXTRA_TRAIL_TABLES ExtraTrailTables;	// [A]

extern CARNAGE_TABLES CarnageTables;	// [A]

extern SCORE_ENTRY* GetGateRaceTable(int level, int area);
extern SCORE_ENTRY* GetTrailblazerTable(int level, int area);
extern PLAYER_SCORE gPlayerScore;

extern void InitialiseScoreTables(); // 0x00074EC0

extern int OnScoreTable(SCORE_ENTRY **tablept); // 0x0007503C

// [A] Getaway and Checkpoint have 4 areas per city, area 2 and 3 are stored in ExtraScoreTables
extern SCORE_ENTRY* GetGetawayTable(int level, int area);
extern SCORE_ENTRY* GetCheckpointTable(int level, int area);

extern void AddScoreToTable(SCORE_ENTRY *table, int entry); // 0x000751F8
extern void ResetTable(SCORE_ENTRY *table); // 0x000753D8


#endif
