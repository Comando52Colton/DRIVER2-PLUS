#ifndef DRIVINGGAMES_H
#define DRIVINGGAMES_H

extern MODEL* gTrailblazerConeModel;

extern void TrailRec_Reset(void);

#ifdef CUTSCENE_RECORDER
extern int gTrailRecNumber;

extern void InitTrailRecorder(char* configFilename);
extern void TrailRec_SetupMission(void);
extern void TrailRec_Draw(void);
#endif

extern void InitDrivingGames(); // 0x0004310C
extern void HandleDrivingGames(); // 0x0004326C
extern void DrawDrivingGames(); // 0x000438DC

extern void MoveSmashedCones(); // 0x00043CE0
extern void DrawSmashedCones(); // 0x00044168


#endif
