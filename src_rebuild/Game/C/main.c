#include "driver2.h"

#ifndef PSX
#include <math.h>
#endif
#include "main.h"

#include "ASM/rndrasm.h"
#include "ASM/d2mapasm.h"

#include "system.h"
#include "pad.h"
#include "sound.h"
#include "fmvplay.h"
#include "E3stuff.h"
#include "gamesnd.h"
#include "scores.h"
#include "glaunch.h"
#include "loadview.h"
#include "replays.h"
#include "event.h"
#include "mission.h"
#include "cutscene.h"
#include "texture.h"
#include "sky.h"
#include "pres.h"
#include "draw.h"
#include "denting.h"
#include "cosmetic.h"
#include "pedest.h"
#include "spool.h"
#include "map.h"
#include "objanim.h"
#include "handling.h"
#include "drivinggames.h"
#include "bomberman.h"
#include "players.h"
#include "ai.h"
#include "civ_ai.h"
#include "cop_ai.h"
#include "camera.h"
#include "overlay.h"
#include "debris.h"
#include "job_fx.h"
#include "director.h"
#include "convert.h"
#include "tile.h"
#include "overmap.h"
#include "motion_c.h"
#include "dr2roads.h"
#include "models.h"
#include "cars.h"
#include "objcoll.h"
#include "mc_snd.h"
#include "felony.h"
#include "leadai.h"
#include "loadsave.h"
#include "Frontend/FEmain.h"
#include "xaplay.h"
#include "shadow.h"
#include "pause.h"
#include "sysclock.h"
#include "platform.h"
#include "state.h"
#include "cutrecorder.h"

#ifndef PSX
#include <SDL_timer.h>
#include "PsyX/PsyX_render.h"
#endif

int levelstartpos[8][4] = {
	{ 4785, -1024, -223340, 0},
	{ -223276, 2048, -235167, 0},
	{ 230347, -1024, 704030, 0},
	{ 91631, -1024, -347175, 0},

	// what?
	{ 148808, 6163, -112000, 0},
	{ -170000, 6163, 361000, 0},
	{ -10500, -6163, -22144, 0},
	{ -8995, -6163, 63655, 0},
};

XZPAIR gStartPos = { 0 };

enum LevLumpType
{
	// known lumps indexes
	LUMP_MODELS = 1,			// level models
	LUMP_MAP = 2,				// map info

	LUMP_TEXTURENAMES = 5,		// texture name strings

	LUMP_ROADMAP = 7,			// unused lump in Driver 2
	LUMP_ROADS = 8,				// unused lump in Driver 2
	LUMP_JUNCTIONS = 9,			// unused lump in Driver 2
	LUMP_ROADSURF = 10,			// unused lump in Driver 2

	LUMP_MODELNAMES = 12,		// model name strings

	LUMP_ROADBOUNDS = 16,		// unused lump in Driver 2
	LUMP_JUNCBOUNDS = 17,		// unused lump in Driver 2

	LUMP_SUBDIVISION = 20,
	LUMP_LOWDETAILTABLE = 21,	// LOD tables for models
	LUMP_MOTIONCAPTURE = 22,	// motion capture/animation data for peds and Tanner
	LUMP_OVERLAYMAP = 24,		// overlay map
	LUMP_PALLET = 25,			// car palettes
	LUMP_SPOOLINFO = 26,		// level region spooling
	LUMP_CAR_MODELS = 28,		// car models

	LUMP_CHAIR = 33,
	LUMP_TEXTUREINFO = 34,		// texture page info and details (atlases)

	LUMP_LEVELDESC = 35,
	LUMP_LEVELDATA = 36,
	LUMP_LUMPDESC = 37,

	LUMP_STRAIGHTS2 = 40,		// road straights (AI)
	LUMP_CURVES2 = 41,

	LUMP_JUNCTIONS2 = 42,		// previously LUMP_JUNCTIONS2
	LUMP_JUNCTIONS2_NEW = 43,	// Only appear in release Driver2
};

int gStopPadReads = 0;
int gDieWithFade = 0;

int game_over = 0;
int saved_counter = 0;
int saved_leadcar_pos = 0;

int DawnCount = 0;
int current_camera_angle = 2048;

int scr_z = 0;
int FrameCnt = 0;

static int WantPause = 0;
static PAUSEMODE PauseMode = PAUSEMODE_PAUSE;

u_char defaultPlayerModel[2] = { 0 }; // offset 0xAA604
u_char defaultPlayerPalette = 0; // offset 0xAA606

u_int* transparent_buffer;

// system?
int gameinit = 0;
int xa_timeout = 0;

int IconsLoaded = 0;

// OVERLAY
int gLoadedOverlay = 0;

// MOTION_C
int gLoadedMotionCapture = 0;

// DRAWGAME.C ???
int FrAng = 0;
int wetness = 0;

extern SPEECH_QUEUE gSpeechQueue;
extern int gSpecLoadedModel;

// [D] [T]
void InitModelNames(void)
{
	gHubcapModelPtr = FindModelPtrWithName("HUBCAP1");
	gCleanWheelModelPtr = FindModelPtrWithName("CLEANWHEEL");
	gFastWheelModelPtr = FindModelPtrWithName("FASTWHEEL");
	gDamWheelModelPtr = FindModelPtrWithName("DAMWHEEL");
	gPed1HeadModelPtr = FindModelPtrWithName("PEDHEAD1");
	gPed2HeadModelPtr = FindModelPtrWithName("HEAD");
	gPed3HeadModelPtr = FindModelPtrWithName("HEAD");
	gPed4HeadModelPtr = FindModelPtrWithName("HEAD");

	//gBoxModelPtr = FindModelPtrWithName("CRATE");
	//gRotorPtr = FindModelPtrWithName("ROTOR");
	gTrailblazerConeModel = FindModelPtrWithName("GREENCONE");
	gBombModel = FindModelPtrWithName("BOMB");

	MangleWheelModels();
	InitTanner();
	InitAnimatingObjects();
}

int gDemoLevel = 0;

// [D] [T]
void ProcessLumps(char* lump_ptr, int lump_size)
{
	int quit;

	int lump_type;
	int seg_size;
	int* ptr;

	int numLumps = -1;

	quit = 0;
	do {
		lump_type = *(int*)lump_ptr;
		seg_size = *(int*)(lump_ptr + 4);
		ptr = (int*)(lump_ptr + 8);

		if (lump_type == LUMP_LOWDETAILTABLE)
		{
			printInfo("LUMP_LOWDETAILTABLE: size: %d\n", seg_size);
			ProcessLowDetailTable((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_CHAIR)
		{
			printInfo("LUMP_CHAIR: size: %d\n", seg_size);
			ProcessChairLump((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_MOTIONCAPTURE)
		{
			printInfo("LUMP_MOTIONCAPTURE: size: %d\n", seg_size);
			ProcessMotionLump((char*)ptr, seg_size);
			gLoadedMotionCapture = 1;
		}
		else if (lump_type == LUMP_OVERLAYMAP)
		{
			printInfo("LUMP_OVERLAYMAP: size: %d\n", seg_size);
			ProcessOverlayLump((char*)ptr, seg_size);
			gLoadedOverlay = 1;
		}
		else if (lump_type == LUMP_MAP)
		{
			map_lump = (char*)ptr;
		}
		else if (lump_type == LUMP_SPOOLINFO)
		{
			printInfo("LUMP_SPOOLINFO: size: %d\n", seg_size);
			ProcessSpoolInfoLump((char*)ptr, lump_size);
			ProcessMapLump(map_lump, 0);

			// [A] only used in alpha 1.6
			region_buffer_xor = (cells_down >> 5 & 2U | cells_across >> 6 & 1U) << 2;
			sdSelfModifyingCode = sdSelfModifyingCode ^ (sdSelfModifyingCode ^ region_buffer_xor) & 12;
		}
		else if (lump_type == LUMP_CURVES2)
		{
			printInfo("LUMP_CURVES2: size: %d\n", seg_size);
			ProcessCurvesDriver2Lump((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_TEXTURENAMES)
		{
			printInfo("LUMP_TEXTURENAMES: size: %d\n", seg_size);
#ifndef PSX
			// we need to copy texture names
			texturename_buffer = D_MALLOC(seg_size);
			memcpy(texturename_buffer, ptr, seg_size);
#else
			// we need to copy texture names
			texturename_buffer = (char*)ptr;
#endif
		}
		else if (lump_type == LUMP_PALLET)
		{
			printInfo("LUMP_PALLET: size: %d\n", seg_size);
			palette_lump = (char*)ptr;
		}
		else if (lump_type == LUMP_TEXTUREINFO)
		{
			printInfo("LUMP_TEXTUREINFO: size: %d\n", seg_size);
			ProcessTextureInfo((char*)ptr);
		}
		else if (lump_type == LUMP_STRAIGHTS2)
		{
			printInfo("LUMP_STRAIGHTS2: size: %d\n", seg_size);
			ProcessStraightsDriver2Lump((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_JUNCTIONS2_NEW)
		{
			int cnt;

			printInfo("LUMP_JUNCTIONS2_NEW: size: %d\n", seg_size);
			ProcessJunctionsDriver2Lump((char*)ptr, seg_size, 0);

			// put junction flags if any
			cnt = 0;

			while (cnt < NumTempJunctions)
			{
				Driver2JunctionsPtr[cnt].flags = Driver2TempJunctionsPtr[cnt];
				cnt++;
			}

			gDemoLevel = 0; // [A]
		}
		else if (lump_type == LUMP_JUNCTIONS2)
		{
			int cnt;

			printInfo("LUMP_JUNCTIONS2: size: %d\n", seg_size);
			ProcessJunctionsDriver2Lump((char*)ptr, seg_size, 1);

			// put junction flags if any
			cnt = 0;

			while (cnt < NumTempJunctions)
			{
				Driver2JunctionsPtr[cnt].flags = Driver2TempJunctionsPtr[cnt];
				cnt++;
			}

			gDemoLevel = 1; // [A]
			gLoadedMotionCapture = 0;
		}
		else if (lump_type == LUMP_JUNCTIONS)
		{
			printInfo("LUMP_JUNCTIONS: size: %d\n", seg_size);
			ProcessJunctionsLump((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_CAR_MODELS)
		{
			printInfo("LUMP_CAR_MODELS: size: %d\n", seg_size);
			car_models_lump = (char*)ptr;
		}
		else if (lump_type == LUMP_MODELS)
		{
			printInfo("LUMP_MODELS: size: %d\n", seg_size);
			ProcessMDSLump((char*)ptr, seg_size);
			ProcessCarModelLump(car_models_lump, 0);
			
			InitModelNames();

			SetUpEvents(1);
		}
		else if (lump_type == LUMP_ROADMAP)
		{
			printInfo("LUMP_ROADMAP: size: %d\n", seg_size);
			NewProcessRoadMapLump(&roadMapLumpData, (char*)ptr);
		}
		else if (lump_type == LUMP_ROADS)
		{
			printInfo("LUMP_ROADS: size: %d\n", seg_size);
			ProcessRoadsLump((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_ROADBOUNDS)
		{
			printInfo("LUMP_ROADBOUNDS: size: %d\n", seg_size);
			ProcessRoadBoundsLump((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_JUNCBOUNDS)
		{
			printInfo("LUMP_JUNCBOUNDS: size: %d\n", seg_size);
			ProcessJuncBoundsLump((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_SUBDIVISION)
		{
			printInfo("LUMP_SUBDIVISION: size: %d\n", seg_size);
			ProcessSubDivisionLump((char*)ptr, seg_size);
		}
		else if (lump_type == LUMP_ROADSURF)
		{
			printInfo("LUMP_ROADSURF: size: %d\n", seg_size);
		}
		else if (lump_type == LUMP_MODELNAMES)
		{
			printInfo("LUMP_MODELNAMES: size: %d\n", seg_size);
			modelname_buffer = (char*)ptr;
		}
		else if (lump_type == 0xff)
		{
			quit = true;
		}
		else
		{
			printInfo("ERROR - unknown lump type %d\n", lump_type);
			numLumps = lump_type;

			lump_ptr += 4;
			continue;
		}

		lump_ptr = (char*)ptr + ((seg_size + 3) & ~0x3); // aligned to 4-byte boundary

		if (quit)
			return;

		numLumps--;
	} while (numLumps != 0);
}

// [D] [T]
void LoadGameLevel(void)
{
	char* malloc_lump;
	int nsectors;
	int sector;

	seated_pedestrian = NULL;
	LoadCosmetics(GameLevel);

	if (gMultiplayerLevels == 0)
	{
		if (gTimeOfDay == TIME_NIGHT)
			SetCityType(CITYTYPE_NIGHT);
		else
			SetCityType(CITYTYPE_DAY);
	}
	else
	{
		if (gTimeOfDay == TIME_NIGHT)
			SetCityType(CITYTYPE_MULTI_NIGHT);
		else
			SetCityType(CITYTYPE_MULTI_DAY);
	}

	ReportMode(0);

	sector = citylumps[GameLevel][CITYLUMP_DATA1].x / CDSECTOR_SIZE;
	nsectors = citylumps[GameLevel][CITYLUMP_DATA1].y / CDSECTOR_SIZE;

	loadsectors((char*)_primTab1, sector, nsectors);

	sector += nsectors;

	// CITYLUMP_DATA1 - load-time lump
	ProcessLumps((char*)_primTab1 + 8, nsectors * CDSECTOR_SIZE);
	
	// CITYLUMP_TPAGE is right next after DATA1
	LoadPermanentTPages(&sector);

	sector = citylumps[GameLevel][CITYLUMP_DATA2].x / CDSECTOR_SIZE;
	nsectors = citylumps[GameLevel][CITYLUMP_DATA2].y / CDSECTOR_SIZE;

	D_MALLOC_BEGIN();
	malloc_lump = D_MALLOC(nsectors * CDSECTOR_SIZE);
	D_MALLOC_END();

	loadsectors(malloc_lump, sector, nsectors);

	sector += nsectors;
	
	// CITYLUMP_DATA2 - in-memory lump
	ProcessLumps(malloc_lump + 8, (nsectors * CDSECTOR_SIZE));	

	SpoolLumpOffset = citylumps[GameLevel][CITYLUMP_SPOOL].x;

	//Init_Reflection_Mapping();	// [A] I know that this is obsolete and used NOWHERE
	InitDebrisNames();
	InitShadow();
	//InitTextureNames();			// [A] I know that this is obsolete and used NOWHERE
	
#if USE_PC_FILESYSTEM
	extern int gContentOverride;

	//if (gContentOverride)
	//{
		// [A] override textures
		LoadPermanentTPagesFromTIM();
	//}
#endif
	
	ReportMode(1);
}

// [D] [T]
void State_GameInit(void* param)
{
	STREAM_SOURCE* plStart;
	int i, musicType;
	char padid;

	if (NewLevel)
	{
#if USE_CRT_MALLOC
		sys_freeall();
		malloctab = D_MALLOC(0x200000);
#endif // USE_CRT_MALLOC
		
		mallocptr = (char*)malloctab;

		// 4 regions, 1024 packed cell pointers
		D_MALLOC_BEGIN();
		packed_cell_pointers = D_MALLOC(1024 * 4);
		D_MALLOC_END();
	}
	else
	{
		SetPleaseWait(NULL);
	}

	gameinit = 1;

	InitGameVariables();
	InitEvents();
	InitPadRecording();
	InitSpeechQueue(&gSpeechQueue);

	if (NewLevel)
	{
		leadAIRequired = 0;
		leadAILoaded = 0;
		pathAILoaded = 0;
	}

	LoadMission(gCurrentMissionNumber);

	if (gCurrentMissionNumber == 38)
		residentCarModels[SPECIAL_CAR_SLOT] = 9;

	if (GameType == GAME_MISSION)
		SetupFadePolys();

	if (NewLevel)
		ShowLoadingScreen(LoadingScreenNames[GameLevel], 1, 36);

	if (AttractMode)
	{
		TriggerInGameCutscene(0);
		NoPlayerControl = 1;
	}

	ResetSound();

	LockChannel(0);
	LockChannel(1);
	LockChannel(2);

	if (NumPlayers == 2)
	{
		LockChannel(3);
		LockChannel(4);
		LockChannel(5);
#ifdef DEBUG
		printInfo("*---LOCKED P2 CHANS---*\n");
#endif
	}

	if (NewLevel != 0)
	{
		ShowLoading();
		LoadLevelSFX(gCurrentMissionNumber);
	}

	PauseSound();
	ThisMotion = 0;

	// [A] Driver 1 music support
#ifndef PSX
	if (gDriver1Music)
	{
		if (GameType == GAME_TAKEADRIVE)
		{
			if(GameLevel == 0)
				musicType = 0 + (gCurrentMissionNumber & 1);
			else if (GameLevel == 1)
				musicType = 5 + (gCurrentMissionNumber & 1);
			else if (GameLevel == 2)
				musicType = 2 + (gCurrentMissionNumber & 1) * 5;
			else if (GameLevel == 3)
				musicType = 3 + (gCurrentMissionNumber & 1);
		}
		else
		{
			musicType = gCurrentMissionNumber % 8;
		}
	}
	else 
#endif
	if (GameLevel == 1)
	{
		musicType = 1;

		if ((gCurrentMissionNumber & 1U) != 0)
			musicType = 5;
	}
	else if (GameLevel == 0)
	{
		musicType = 2;

		if ((gCurrentMissionNumber & 1U) != 0)
			musicType = 6;
	}
	else if (GameLevel == 2)
	{
		musicType = 0;

		if ((gCurrentMissionNumber & 1U) == 0)
			musicType = 3;
	}
	else if (GameLevel == 3)
	{
		musicType = 4;

		if ((gCurrentMissionNumber & 1U) != 0)
			musicType = 7;
	}

	InitMusic(musicType);

	if (NewLevel == 0)
	{
		if (IconsLoaded == 0)
			ReloadIcons();

		IconsLoaded = 1;
		SetUpEvents(0);
	}
	else
	{
		LoadGameLevel();
		IconsLoaded = 1;
		LoadSky();
		LoadFont(NULL);
	}

	ClearMem((char*)car_data, sizeof(car_data));

	MainPlayer.spoolXZ = (VECTOR*)car_data[0].hd.where.t;
	car_data[0].hd.where.t[0] = PlayerStartInfo[0]->position.vx;
	car_data[0].hd.where.t[2] = PlayerStartInfo[0]->position.vz;

	CalcObjectRotationMatrices();
	InitialiseDenting();

	cameraview = 0;

	if (gLoadedMotionCapture != 0)
		InitPedestrians();

	InitSpooling();
	InitMap();
	InitSpecSpool();

	if (NewLevel == 0 && residentCarModels[SPECIAL_CAR_SLOT] >= 8 &&
		(allowSpecSpooling == 1 || gSpecLoadedModel != residentCarModels[SPECIAL_CAR_SLOT]))
	{
		QuickSpoolSpecial();
	}

	int_garage_door();
	SpoolSYNC();

	InitialiseCarHandling();
	ClearMem((char*)player, sizeof(player));

	InitDrivingGames();
	InitThrownBombs();

	for (i = 0; i < numPlayersToCreate; i++)
	{
		plStart = PlayerStartInfo[i];
		padid = -i;

		gStartOnFoot = (plStart->type == 2);

		if (i < NumPlayers)
			padid = i;

		InitPlayer(&player[i], &car_data[i], plStart->controlType, plStart->rotation, (LONGVECTOR4 *)&plStart->position, plStart->model, plStart->palette, &padid);

		if (!(plStart->type == 2))
		{
			car_data[i].ap.damage[0] = plStart->damage[0];
			car_data[i].ap.damage[1] = plStart->damage[1];
			car_data[i].ap.damage[2] = plStart->damage[2];
			car_data[i].ap.damage[3] = plStart->damage[3];
			car_data[i].ap.damage[4] = plStart->damage[4];
			car_data[i].ap.damage[5] = plStart->damage[5];

			car_data[i].totalDamage = plStart->totaldamage;

			car_data[i].ap.needsDenting = 1;
		}
	}

	if (pathAILoaded)
		InitCops();

	InitCamera(&MainPlayer);

	if (gLoadedOverlay && NoPlayerControl == 0)
	{
		InitOverlays();
		IconsLoaded = 0;
	}

	SetupRain();
	InitExObjects();

	if (NewLevel)
	{
		// alloc pointer list
		// [A] use model_tile_ptrs for this since it is only used for drawing purposes
		coplist = (CELL_OBJECT**)(model_tile_ptrs);
		pcoplist = (PACKED_CELL_OBJECT**)(model_tile_ptrs + 160);
	}

	if (NoPlayerControl == 0)
	{
		if (!_CutRec_IsOn())
			DeleteAllCameras();
	}
	else
	{
		FindNextChange(CameraCnt);
	}

	FrAng = 512;

	if (gWeather == WEATHER_RAIN)
		wetness = 7000;
	else
		wetness = 0;

	if (gTimeOfDay == TIME_DUSK)
	{
		for ( i = 0; i < MAX_CARS; i++)
			lightsOnDelay[i] = (i * 11);
	}

	tracking_car = 1;

	if (NoPlayerControl == 0)
		StoreGameFlags();

	SetReverbState(0);

	for (i = 0; i < 2; i++)
	{
		player[i].horn.request = 0;
		player[i].horn.time = 0;
		player[i].horn.on = 0;
	}

#if defined(DEBUG) || defined(PSX)
	printInfo("malloctab 0x%08x to 0x%08x (%d bytes) (Final: 0x%08x)\n", &malloctab, mallocptr, mallocptr - malloctab, mallocptr);

	if (mallocptr < malloctab + PSX_MALLOC_SIZE)
		printInfo("COOL: Level fits on blue station by %d bytes!\n", malloctab + PSX_MALLOC_SIZE - mallocptr);
	else
		printWarning("WARNING: Level too big to fit on blue station by %d bytes!\n", mallocptr - (malloctab + PSX_MALLOC_SIZE));
#endif

	gShowPlayerDamage = 1;
	InitThunder();
	GetXAData(-1);
	SetXAVolume(0);

	switch (gCurrentMissionNumber)
	{
		case 2:
		case 3:
		case 6:
		case 11:
		case 13:
		case 14:
		case 19:
		case 26:
		case 28:
		case 34:
		case 38:
			FunkUpDaBGMTunez(1);
	}

	xa_timeout = 0;

	//-------------------------
	// GameLoop start part

	if (NewLevel)
	{
#ifdef PSX
		CloseShutters(2, 320, 512);
#else
		CloseShutters(16, 320, 512);
#endif // PSX
	}

	DisableDisplay();
	SetupDrawBuffers();
	EnableDisplay();

	srand(0x1234);

	cameraview = 0;
	FrameCnt = 0;
	NoTextureMemory = 0;
	WantPause = 0;
	gDrawPauseMenus = 0;

	SpoolSYNC();

	if (CurrentGameMode != GAMEMODE_DIRECTOR)
		UnPauseSound();

	StartGameSounds();

	SetMasterVolume(gMasterVolume);
	SetXMVolume(gMusicVolume);

	CloseControllers();
	InitControllers();
	VSync(0);

	for (i = 0; i < 5; i++)
	{
		ReadControllers();
		VSync(0);
	}
	
#ifdef PSX
	inittimer(120);
	Clock_SystemStartUp();
#endif

	// switch to STATE_GAMELOOP
	SetState(STATE_GAMELOOP);

#ifndef PSX
	// set to 30 FPS VSync
	// interpolation presents two frames per tick, so each one gets a single refresh
	extern int gFrameInterpolation;
	PsyX_SetSwapInterval(gFrameInterpolation ? 1 : 2);
	PsyX_EnableSwapInterval(1);
#endif
}

extern short paddp;
extern short padd;
unsigned short controller_bits = 0;

VECTOR lis_pos;

int gLightsOn = 0;
int NightAmbient = 0;

char CameraChanged = 0;
char CamerasSaved = 0;
char paused = 0;

char gRightWayUp = 0;	// cheat

int num_active_cars = 0;
u_int lead_pad = 0;

int numInactiveCars = 0;

VECTOR leadcar_pos;

// [D] [T]
void StepSim(void)
{
	static u_int t0; // offset 0x0
	static char t1; // offset 0x4
	static char t2; // offset 0x5

	char padAcc;
	short* playerFelony;
	int stream;
	CAR_DATA* cp;
	PLAYER* pl;
	int i, j;
	int car;
	int timeOfDay;

	if (M_BIT(gTimeOfDay) & (M_BIT(TIME_DAWN) | M_BIT(TIME_DUSK)))
	{
		DawnCount++;
	}

	SetUpTrafficLightPhase();
	MoveSmashable_object();
	//animate_garage_door();
	StepEvents();
	HandleMission();
	HandleInGameCutscene();
	HandleDrivingGames();

	num_active_cars = 0;

	if (NoPlayerControl && ReplayParameterPtr->RecordingEnd - 2 < CameraCnt)
	{
		ReleaseInGameCutscene();
		pauseflag = 1;
	}

	lead_pad = (u_int)controller_bits;

	playerFelony = GetPlayerFelony(&MainPlayer);

	// control cop roadblocks
	if (*playerFelony <= FELONY_ROADBLOCK_MIN_VALUE || numRoadblockCars != 0)
	{
		if (roadblockCount != 0)
		{
			roadblockCount--;
		}
	}
	else
	{
		if (roadblockCount != 0)
		{
			roadblockCount--;
		}
		else
		{
			if (roadblockCount != 0)
				roadblockCount--;

			if (copsAreInPursuit != 0 && residentCarModels[3] == 0)
				requestRoadblock = 1;

			if (gCurrentMissionNumber == 26 && TargetActive(&MissionTargets[0], 0))
				requestRoadblock = 0;
		}
	}

	// control civcars pingin/pingout
	if (requestStationaryCivCar != 1 && requestRoadblock == 0)
	{
		if (gInGameChaseActive || _CutRec_IsPlaying())
		{
			// it will use ping buffer
			// checks are done internally
			for (i = 0; i < 10; i++)
				PingInCivCar(15900);
		}
		else if (numCivCars < maxCivCars && (NumPlayers == 1 || (NumPlayers == 2 && GameType == GAME_COPSANDROBBERS)))
		{
			// make 5 tries
			for (i = 0; i < 5; i++)
			{
				if (PingInCivCar(15900))
					break;
			}
		}

		SetUpCivCollFlags();
	}
	else
	{
		distFurthestCivCarSq = 0;
	}

	numRoadblockCars = 0;
	numInactiveCars = 0;
	numParkedCars = 0;
	numActiveCops = 0;
	numCopCars = 0;
	numCivCars = 0;

	cp = car_data;

	// count cars
	while (cp < &car_data[MAX_CARS])
	{
		if (cp->controlType == CONTROL_TYPE_CIV_AI)
		{
			numCivCars++;

			if (cp->controlFlags & CONTROL_FLAG_COP)
				numCopCars++;

			if (cp->ai.c.thrustState == CIV_AI_THRUST_STOP && cp->ai.c.ctrlState == CIV_AI_CTRL_PARKED)
				numParkedCars++;

			if (cp->controlFlags & CONTROL_FLAG_COP_SLEEPING)
				numRoadblockCars++;
		}
		else if (cp->controlType == CONTROL_TYPE_PURSUER_AI)
		{
			numCopCars++;

			if (cp->ai.p.dying == 0)
			{
				numActiveCops++;
			}
		}
		else if (cp->controlType == CONTROL_TYPE_NONE)
		{
			numInactiveCars++;
		}

		cp++;
	}

	if (numRoadblockCars != 0)
		roadblockCount = roadblockDelay;

	if (requestStationaryCivCar == 0 && requestRoadblock != 0 && numRoadblockCars == 0 && maxCivCars - numCivCars > 4)
	{
		CreateRoadblock();
	}

	if (gInGameCutsceneActive == 0)
	{
		CheckSpecialSpool();
	}

	// update cars
	cp = car_data;
	while (cp < &car_data[MAX_CARS])
	{
		switch (cp->controlType)
		{
			case CONTROL_TYPE_PLAYER:
				if (*cp->ai.padid >= 0)
				{
					t0 = Pads[*cp->ai.padid].mapped;
					t1 = Pads[*cp->ai.padid].mapanalog[2];
					t2 = Pads[*cp->ai.padid].type & 4;
				}
				else
				{
					// no controller for this car: just hold it still
					t0 = CAR_PAD_HANDBRAKE;
					t1 = 0;
					t2 = 0;
				}

				// [A] handle REDRIVER2 dedicated car exit button
				if(t0 & CAR_PAD_LEAVECAR_DED)
				{
					t0 &= ~CAR_PAD_LEAVECAR_DED;
					t0 |= CAR_PAD_LEAVECAR;
				}

				if (NoPlayerControl == 0)
				{
					if (gStopPadReads)
					{
						t0 = CAR_PAD_BRAKE;

						if (cp->hd.wheel_speed <= 0x9000)
							t0 = CAR_PAD_HANDBRAKE;

						t1 = 0;
						t2 = 1;
					}

					cjpRecord(*cp->ai.padid, &t0, &t1, &t2);
				}
				else
				{
					cjpPlay(*cp->ai.padid, &t0, &t1, &t2);
				}

				ProcessCarPad(cp, t0, t1, t2);
				break;
			case CONTROL_TYPE_CIV_AI:
				CivControl(cp);
				break;
			case CONTROL_TYPE_PURSUER_AI:
				CopControl(cp);
				break;
			case CONTROL_TYPE_LEAD_AI:
				t2 = 0;
				t1 = 0;
				t0 = 0;

				t0 = FreeRoamer(cp);

				if (t0 == 0)
				{
					cp->handbrake = 1;
					cp->wheel_angle = 0;
				}
				else
				{
					ProcessCarPad(cp, t0, t1, t2);
				}

				break;
			case CONTROL_TYPE_CUTSCENE:
				if (!_CutRec_RecordCarPad(cp, &t0, &t1, &t2))
					cjpPlay(-*cp->ai.padid, &t0, &t1, &t2);
			
				ProcessCarPad(cp, t0, t1, t2);
		}

		StepCarPhysics(cp);
		cp++;
	}

	// Update players
	for (i = 0; i < MAX_PLAYERS; i++)
	{
		pl = &player[i];

		if (pl->playerType != PLAYER_TYPE_PEDESTRIAN)
			continue;

		stream = pl->padid;

		if (stream < 0) // Is cutscene stream?
		{
			if (!_CutRec_RecordPad(pl, &t0, &t1, &t2) && cjpPlay(-stream, &t0, &t1, &t2) != 0)
				ProcessTannerPad(pl->pPed, t0, t1, t2);

			continue;
		}

		if (Pads[stream].type == 4)
		{
			padAcc = Pads[stream].mapanalog[3];

			// walk back
			if (padAcc < -64)
			{
				if(padAcc < -100)
					Pads[stream].mapped |= 0x1000;
				else
					Pads[stream].mapped |= 0x1008;
			}
			else if (padAcc > 32)
			{
				stream = pl->padid;
				Pads[stream].mapped |= 0x4000;
			}
		}

		t0 = Pads[stream].mapped;
		t1 = Pads[stream].mapanalog[2];
		t2 = Pads[stream].type & 4;

		// [A] handle REDRIVER2 dedicated car entry button
		if (t0 & TANNER_PAD_ACTION_DED)
		{
			t0 &= ~TANNER_PAD_ACTION_DED;
			t0 |= TANNER_PAD_ACTION;
		}

		if (NoPlayerControl == 0)
		{
			if (gStopPadReads)
			{
				t2 = 0;
				t1 = 0;
				t0 = 0;
			}

			cjpRecord(stream, &t0, &t1, &t2);
		}
		else
		{
			if (cjpPlay(stream, &t0, &t1, &t2) == 0)
				continue;
		}

		ProcessTannerPad(pl->pPed, t0, t1, t2);
	}

	if (requestStationaryCivCar == 1 && (numCivCars < maxCivCars || (PingOutCar(&car_data[furthestCivID]), numCivCars < maxCivCars)))
	{
		requestStationaryCivCar = 0;
	}

	if (!game_over)
	{
		if(pathAILoaded)
			ControlCops();

		if (gLoadedMotionCapture)
			HandlePedestrians();
	}

	GlobalTimeStep();
	UpdatePlayers();
	DoScenaryCollisions();
	CheckPlayerMiscFelonies();

	CameraCnt++;

	pl = player;

	// deal with car horns
	for (i = 0; i < NumPlayers; i++)
	{
		int playerCarId;

		playerCarId = pl->playerCarId;

		if (playerCarId >= 0)
		{
			if (pl->horn.on == 0)
			{
				if (CarHasSiren(car_data[playerCarId].ap.model) == 0 && pl->pPed == NULL)
				{
					stream = i != 0 ? 5 : 2;
					StopChannel(stream);

					pl->horn.request = 0;
					pl->horn.time = 0;
				}
			}
			else
			{
				int spuKeys;

				spuKeys = SPU_KEYCH(i != 0 ? 5 : 2);

				if (SpuGetKeyStatus(spuKeys) == 0)
				{
					if (CarHasSiren(car_data[pl->playerCarId].ap.model) == 0 && pl->pPed == NULL && pl->horn.request == 0)
						pl->horn.request = 1;

					pl->horn.time = 11;
				}

			}

			DealWithHorn(&pl->horn.request, i);
		}
		pl++;
	}

	SoundTasks();

	static int stupid_logic[4];

#if MAX_TYRE_TRACK_PLAYERS > 2
	if (gInGameCutsceneActive != 0)
	{
		for (i = 0; i < 4; i++)
		{
			stupid_logic[i] = player[i + NumPlayers].playerCarId;
		}
	}
	else
#endif
	{
		// "Car Bomb"?
		if (gInGameCutsceneActive != 0 && gCurrentMissionNumber == 23 && gInGameCutsceneID == 0)
			stupid_logic[0] = 2;
		else
			stupid_logic[0] = MainPlayer.playerCarId;

		stupid_logic[1] = SecondPlayer.playerCarId;
		stupid_logic[2] = gThePlayerCar;
		stupid_logic[3] = MainPlayer.targetCarId; // [A]
	}

	for (i = 0; i < 3; i++)
	{
		for (j = i+1; j < 4; j++)
		{
			if (stupid_logic[i] == stupid_logic[j])
				stupid_logic[j] = -1;
		}
	}

	for (car = 0, i = 0; car < 4; car++)
	{
		if (stupid_logic[car] != -1 && SilenceThisCar(car) != -1)
		{
			CheckCarEffects(&car_data[stupid_logic[car]], i);
			SwirlLeaves(&car_data[stupid_logic[car]]);
			
			i++;
		}
	}

	// save car positions
	if (gStopPadReads == 1 && lead_car != 0)
	{
		saved_counter++;

		if (saved_counter > 20 && saved_leadcar_pos == 0)
		{
			leadcar_pos.vx = car_data[lead_car].hd.where.t[0];
			leadcar_pos.vy = car_data[lead_car].hd.where.t[1];
			leadcar_pos.vz = car_data[lead_car].hd.where.t[2];

			saved_leadcar_pos = 1;
		}
	}

	// XA playback timeout
	if (gInGameCutsceneActive == 0 && XAPrepared())
	{
		xa_timeout--;

		if (xa_timeout == 0)
		{
			StopXA();
			UnprepareXA();
			StartSpooling();
		}
	}

	if (gCurrentMissionNumber == 16 && CameraCnt == 1) // [A] Fix player height on the ferry now they are no longer part of the cutscene
		car_data[0].hd.where.t[1] = 60;

	if (gCurrentMissionNumber == 38 && TargetComplete(&MissionTargets[0], 0)) // [A] Damage the Gun mans car to full once taken down so player can't use it on Jones to the Hosptial
		car_data[1].totalDamage = 65535;
}

int ObjectDrawnValue = 0;

int gFrameInterpolation = 0;	// config.ini [render] interpolation
int gInterpPass = 0;			// set while drawing the in-between frame
static int gCameraReady = 0;	// camera for this tick is already placed
static int gTickVBlank = 0;

// [A] checks VSync if can time step
int FilterFrameTime()
{
	// always stay 30 FPS (2 vblanks)
	if (VSync(-1) - gTickVBlank < 2)
		return 0;

	gTickVBlank = VSync(-1);

	return 1;
}

// [D] [T]
void StepGame(void)
{
	int i;
	PLAYER* pl;

	if (CameraCnt == 3 && !pauseflag)
		StartXM(gDriver1Music);

	if (doSpooling)
	{
		CheckValidSpoolData();
		ControlMap();
	}

	if (gTimeOfDay == TIME_NIGHT)
		PreLampStreak();

	if ((padd & 0x2000U) && (padd & 0x8000U))
		padd &= ~0xA000;

	controller_bits = padd;

	for (i = 0; i < NumPlayers; i++)
	{
		pl = &player[i];
		if (pl->horn.time == 0 || pl->horn.on == 0)
			pl->horn.time = 0;
		else
			pl->horn.time--;
	}

	ModifyCamera();

	lis_pos = camera_position;

	// update colours of ambience
	if (gTimeOfDay == TIME_DAWN)
	{
		NightAmbient = (DawnCount >> 7) + 26;
		gLightsOn = (DawnCount < 4000);

		if (NightAmbient > 96)
			NightAmbient = 96;
	}
	else if (gTimeOfDay == TIME_DAY)
	{
		gLightsOn = 0;

		if (gWeather - 1U > 1)
			NightAmbient = 128;
		else
			NightAmbient = 78;
	}
	else if (gTimeOfDay == TIME_DUSK)
	{
		if (DawnCount < 3000)
		{
			gLightsOn = 0;
		}
		else
		{
			gLightsOn = 1;

			for (i = 0; i < MAX_CARS; i++)
			{
				if (lightsOnDelay[i] > 0)
					lightsOnDelay[i]--;
			}
		}

		if (gWeather - 1U < 2)
			NightAmbient = 78 - (DawnCount >> 7);
		else
			NightAmbient = 96 - (DawnCount >> 5);

		if (NightAmbient < 45)
			NightAmbient = 45;
	}
	else if (gTimeOfDay == TIME_NIGHT)
	{
		gLightsOn = 1;
		NightAmbient = 128;
	}

	if (gWeather == WEATHER_RAIN)
	{
		DoLightning();
		DoThunder();
	}

	HandleExplosion();

	combointensity = NightAmbient | NightAmbient << 8 | NightAmbient << 0x10;

	if (NoPlayerControl && AttractMode == 0)
		ShowReplayOptions();

	// process fast forward
	if (FastForward != 0 && CameraCnt < ReplayParameterPtr->RecordingEnd - 1)
	{
		int color;
		color = CameraCnt & 0x1f;

		if (color > 15)
			color = 32 - color;

		SetTextColour((color & 0x1f) << 3, 0, 0);
		PrintStringFeature(G_LTXT(GTXT_Fastforward), 100, 0x1e, 0x1000, 0x1000, 0);
	}

	if (NoPlayerControl == 0)
	{
		if (pad_connected < 1 && FrameCnt > 2 && bMissionTitleFade == 0 && gInGameCutsceneActive == 0)
		{
			pauseflag = 1;
			PauseSound();
		}

		if (NoPlayerControl == 0 && NoTextureMemory != 0)
			NoTextureMemory--;
	}

	CameraChanged = 0;
	old_camera_change = camera_change;

	// do camera changes
	if (gInGameCutsceneActive != 0)
		camera_change = CutsceneCameraChange(CameraCnt);
	else if (pauseflag == 0 && NoPlayerControl != 0)
		camera_change = CheckCameraChange(CameraCnt);
	else
		camera_change = 0;

	// step physics engine
	if (pauseflag)
	{
		if (!NoPlayerControl && !AttractMode && !game_over)
		{
			if (pad_connected < 1)
				EnablePause(PAUSEMODE_PADERROR);
			else
				EnablePause(PAUSEMODE_PAUSE);
		}
		else if(quick_replay && !paused)
		{
			WantPause = 1;
			PauseMode = (PAUSEMODE)gMissionCompletionState;
		}

		paused = 1;
	}
	else
	{
		StepSim();
		UpdatePlayerInformation();

		if (FastForward == 0)
			ColourCycle();

		if (gDieWithFade != 0)
			gDieWithFade++;

		if (paused)
		{
			CamerasSaved = 1;
			paused = 0;
		}
	}

	if (NoPlayerControl && AttractMode == 0)
		ControlReplay();

	// player flip cheat
	if (gRightWayUp)
	{
		TempBuildHandlingMatrix(&car_data[MainPlayer.playerCarId], 0);
		gRightWayUp = 0;
	}

	if (AttractMode && (paddp || ReplayParameterPtr->RecordingEnd <= CameraCnt))
		EndGame(GAMEMODE_QUIT);
}

// [D] [T]
void CheckForPause(void)
{
	int ret;

	if (gDieWithFade == 16 && (quick_replay || !NoPlayerControl))
	{
		PauseMode = PAUSEMODE_GAMEOVER;
		WantPause = 1;

		gDieWithFade = 32;
	}

	// check pads for pause here
	if (AttractMode == 0 && pauseflag == 0)
	{
		if (FrameCnt > 2)
		{
			if (NumPlayers == 1)
			{
				if (paddp == MPAD_START && bMissionTitleFade == 0) // [A] && gInGameCutsceneActive == 0)		// allow pausing during cutscene
				{
					EnablePause(PAUSEMODE_PAUSE);
				}
			}
			else if (paddp == MPAD_START)
			{
				EnablePause(PAUSEMODE_PAUSEP1);
			}
			else if (NumPlayers == 2 && (Pads[1].dirnew & 0x800))
			{
				EnablePause(PAUSEMODE_PAUSEP2);
			}
		}
	}
	
	if (WantPause)
	{
		WantPause = 0;
		pauseflag = 1;

		PauseSound();
		ShowPauseMenu(PauseMode);
	}

	if (gDrawPauseMenus)
	{
		ret = UpdatePauseMenu(PauseMode);

		switch (ret)
		{
		case MENU_QUIT_CONTINUE:
			pauseflag = 0;
			break;
		case MENU_QUIT_QUIT:
			EndGame(GAMEMODE_QUIT);
			break;
		case MENU_QUIT_RESTART:
			EndGame(GAMEMODE_RESTART);
			break;
		case MENU_QUIT_DIRECTOR:
			EndGame(GAMEMODE_DIRECTOR);
			break;
		case MENU_QUIT_QUICKREPLAY:
			EndGame(GAMEMODE_REPLAY);
			break;
		case MENU_QUIT_NEXTMISSION:
			EndGame(GAMEMODE_NEXTMISSION);
			break;
		}

		if (ret != 0 && !game_over)
		{
			UnPauseSound();
		}
	}
}

int gMultiStep = 0;

#ifndef PSX

#define SPEEDUP_STEPS_PER_SECOND	300		// 10 times the normal speed
#define SPEEDUP_MAX_STEPS			9		// in one picture

// [A] Number of game steps for this picture while the speed up key (backspace) is held, 1 if it's not.
// With one step per picture the speed was only as high as the frame rate, so a heavy view was slow.
// Always an odd number: the two screen buffers take turns by the lowest bit of FrameCnt
static int GetSpeedUpSteps(void)
{
	extern int g_skipSwapInterval;	// PsyX: set while the key is held

	static Uint32 lastTime = 0;
	static float stepsDue = 0.0f;

	const Uint32 time = SDL_GetTicks();
	const Uint32 elapsed = time - lastTime;
	lastTime = time;

	// not in the replay editor, it has its own fast forward.
	// The start of the level and the fade to game over wait for an exact step
	if (!g_skipSwapInterval || pauseflag || gDieWithFade || FrameCnt <= 5 || (NoPlayerControl && !AttractMode))
	{
		stepsDue = 0.0f;
		return 1;
	}

	stepsDue = fminf(stepsDue + elapsed * (SPEEDUP_STEPS_PER_SECOND / 1000.0f), (float)SPEEDUP_MAX_STEPS);

	int steps = (int)stepsDue;

	if ((steps & 1) == 0)
		steps--;

	if (steps < 1)
		steps = 1;

	stepsDue = fmaxf(stepsDue - steps, 0.0f);

	return steps;
}

#endif // PSX

// [D] [T]
void State_GameLoop(void* param)
{
	int cnt;

	if (gSkipInGameCutscene)
	{
		StepGame();
		ClearCurrentDrawBuffers();
		return;
	}

	if (!FilterFrameTime())
		return;

	UpdatePadData();
	CheckForPause();

	// moved from StepGame
	if (FrameCnt == 5)
		SetDispMask(1);

#ifdef PSX
	static int lastTime32Hz = 0;

	int curTime = clock_realTime.time32Hz;
	int numFrames = curTime - lastTime32Hz;

	if (FastForward)
		cnt = 7;
	else
		cnt = gMultiStep ? numFrames : 1;

	if (cnt)
		lastTime32Hz = curTime;

	// don't do more than 3 frames in non-fastforward mode
	if (!FastForward && cnt > 3)
		cnt = 0;

	while (--cnt >= 0)
	{
		if(cnt != 0)
			InitCamera(&MainPlayer);

		StepGame();
	}
#else
	const int speedUpSteps = GetSpeedUpSteps();

	cnt = FastForward ? 7 : 1;

	if (speedUpSteps > cnt)
	{
		const int oldFastForward = FastForward;

		// makes the level loading keep up
		FastForward = 1;

		for (cnt = 1; cnt <= speedUpSteps; cnt++)
		{
			StepGame();

			// don't run past these; stop after an odd number of steps
			if ((cnt & 1) && (WantPause || pauseflag || gDieWithFade || game_over))
				break;
		}

		FastForward = oldFastForward;
	}
	else
	{
		while (--cnt >= 0)
			StepGame();
	}
#endif

	_CutRec_Draw();
#ifdef CUTSCENE_RECORDER
	TrailRec_Draw();
#endif
	DrawGame();
	
	if (game_over)
		SetState(STATE_GAMECOMPLETE);

	_CutRec_Step();
}

#ifndef PSX

#define MAX_INTERP_VIEWS 2		// one for each player's part of the screen

struct INTERP_CAMERA
{
	VECTOR position;
	SVECTOR angle;
	MATRIX view, inverse, face;
	int zoom, detailDistance;
	int playerType;		// in a car or on foot
};

struct INTERP_CAR
{
	MATRIX where, draw;
	int model, controlType;
};

struct INTERP_PED
{
	LPPEDESTRIAN ped;
	VECTOR_NOPAD position;
	SVECTOR dir;
};

struct INTERP_STATE
{
	int frame;
	int numViews;
	INTERP_CAMERA camera[MAX_INTERP_VIEWS];
	INTERP_CAR cars[MAX_CARS];
	INTERP_PED peds[MAX_PEDESTRIANS];
	int numPeds;
};

static INTERP_STATE interpPrev = { -1 };
static INTERP_STATE interpCurr = { -1 };

static void Interp_CaptureCamera(INTERP_CAMERA* c, int view)
{
	c->position = camera_position;
	c->angle = camera_angle;
	c->view = camera_matrix;
	c->inverse = inv_camera_matrix;
	c->face = face_camera;
	c->zoom = scr_z;
	c->detailDistance = switch_detail_distance;
	c->playerType = player[view].playerType;
}

// everything that is the same for all players
static void Interp_Capture(INTERP_STATE* s, int numViews)
{
	s->frame = FrameCnt;
	s->numViews = numViews;

	for (int i = 0; i < MAX_CARS; i++)
	{
		s->cars[i].where = car_data[i].hd.where;
		s->cars[i].draw = car_data[i].hd.drawCarMat;
		s->cars[i].model = car_data[i].ap.model;
		s->cars[i].controlType = car_data[i].controlType;
	}

	s->numPeds = 0;

	for (LPPEDESTRIAN ped = pUsedPeds; ped && s->numPeds < MAX_PEDESTRIANS; ped = ped->pNext)
	{
		INTERP_PED* p = &s->peds[s->numPeds++];
		p->ped = ped;
		p->position = ped->position;
		p->dir = ped->dir;
	}
}

// a jump this large is a camera cut or a respawn, not movement
static int Interp_IsJump(int dx, int dy, int dz)
{
	return ABS(dx) > 1500 || ABS(dy) > 1500 || ABS(dz) > 1500;
}

static int Interp_HalfAngle(int a, int b)
{
	return (a + DIFF_ANGLES(a, b) / 2) & 0xfff;
}

static void Interp_HalfMatrix(MATRIX* out, const MATRIX* a, const MATRIX* b)
{
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
			out->m[i][j] = (a->m[i][j] + b->m[i][j]) / 2;

		out->t[i] = a->t[i] + (b->t[i] - a->t[i]) / 2;
	}
}

// the view switched outright, such as looking back
static int Interp_IsCameraCut(const INTERP_CAMERA* a, const INTERP_CAMERA* b)
{
	return Interp_IsJump(b->position.vx - a->position.vx, b->position.vy - a->position.vy, b->position.vz - a->position.vz) ||
		ABS(DIFF_ANGLES(a->angle.vy, b->angle.vy)) >= 512;
}

static void Interp_SetCamera(const INTERP_CAMERA* c)
{
	camera_position = c->position;
	camera_angle = c->angle;
	camera_matrix = c->view;
	inv_camera_matrix = c->inverse;
	face_camera = c->face;

	// each player can have a different zoom
	SetGeomScreen(scr_z = c->zoom);
	switch_detail_distance = c->detailDistance;
}

static void Interp_ApplyCamera(const INTERP_CAMERA* ca, const INTERP_CAMERA* cb)
{
	Interp_SetCamera(cb);

	camera_position.vx = (ca->position.vx + cb->position.vx) / 2;
	camera_position.vy = (ca->position.vy + cb->position.vy) / 2;
	camera_position.vz = (ca->position.vz + cb->position.vz) / 2;

	camera_angle.vx = Interp_HalfAngle(ca->angle.vx, cb->angle.vx);
	camera_angle.vy = Interp_HalfAngle(ca->angle.vy, cb->angle.vy);
	camera_angle.vz = Interp_HalfAngle(ca->angle.vz, cb->angle.vz);

	Interp_HalfMatrix(&camera_matrix, &ca->view, &cb->view);
	Interp_HalfMatrix(&inv_camera_matrix, &ca->inverse, &cb->inverse);
	Interp_HalfMatrix(&face_camera, &ca->face, &cb->face);
}

// move cars and peds half way back towards the previous tick, or all the way with 'hold'
static void Interp_ApplyWorld(const INTERP_STATE* a, const INTERP_STATE* b, int hold)
{
	for (int i = 0; i < MAX_CARS; i++)
	{
		const INTERP_CAR* pa = &a->cars[i];
		const INTERP_CAR* pb = &b->cars[i];

		if (pb->controlType == CONTROL_TYPE_NONE || pa->controlType != pb->controlType || pa->model != pb->model)
			continue;

		if (Interp_IsJump(pb->where.t[0] - pa->where.t[0], pb->where.t[1] - pa->where.t[1], pb->where.t[2] - pa->where.t[2]))
			continue;

		Interp_HalfMatrix(&car_data[i].hd.where, &pa->where, hold ? &pa->where : &pb->where);
		Interp_HalfMatrix(&car_data[i].hd.drawCarMat, &pa->draw, hold ? &pa->draw : &pb->draw);
	}

	for (int i = 0; i < b->numPeds; i++)
	{
		const INTERP_PED* pb = &b->peds[i];

		for (int j = 0; j < a->numPeds; j++)
		{
			const INTERP_PED* pa = &a->peds[j];

			if (pa->ped != pb->ped)
				continue;

			if (!Interp_IsJump(pb->position.vx - pa->position.vx, pb->position.vy - pa->position.vy, pb->position.vz - pa->position.vz))
			{
				const INTERP_PED* to = hold ? pa : pb;

				pb->ped->position.vx = (pa->position.vx + to->position.vx) / 2;
				pb->ped->position.vy = (pa->position.vy + to->position.vy) / 2;
				pb->ped->position.vz = (pa->position.vz + to->position.vz) / 2;
				pb->ped->dir.vy = Interp_HalfAngle(pa->dir.vy, to->dir.vy);
			}
			break;
		}
	}
}

static void Interp_RestoreWorld(const INTERP_STATE* s)
{
	for (int i = 0; i < MAX_CARS; i++)
	{
		car_data[i].hd.where = s->cars[i].where;
		car_data[i].hd.drawCarMat = s->cars[i].draw;
	}

	for (int i = 0; i < s->numPeds; i++)
	{
		s->peds[i].ped->position = s->peds[i].position;
		s->peds[i].ped->dir = s->peds[i].dir;
	}
}

// in event.c
extern void Interp_CaptureEvents(void);
extern void Interp_ApplyEvents(void);
extern void Interp_RestoreEvents(void);

// in system.c: split-screen buffers, one for each player
extern DB* MPlast[2];
extern DB* MPcurrent[2];

extern "C" DISPENV activeDispEnv;
int gDrawingMirror = 0;
int gMirrorAnimateCars = 0;

struct MIRROR_TILT
{
	float pitch, roll;	// 4096 = full turn
	int carId;
	int frame;			// when it was last updated
	int midFrame;		// when the in-between frame was last drawn
};

static MIRROR_TILT mirrorTilt = { 0.0f, 0.0f, -1, -1, -1 };

static float MirrorAngleDiff(float a, float b)
{
	float d = fmodf(a - b + 2048.0f, 4096.0f);

	return d < 0.0f ? d + 2048.0f : d - 2048.0f;
}

// Gets the tilt of the car for the mirror. Small changes are followed slowly so gear changes
// don't shake the view, big ones quickly, and a car that is tipping over is followed exactly
static void UpdateMirrorTilt(const MATRIX* where, int carId, int midFrame, int paused)
{
	const float scale = 4096.0f / 6.2831853f;
	const float fx = where->m[0][2], fy = where->m[1][2], fz = where->m[2][2];
	const float pitch = atan2f(fy, sqrtf(fx * fx + fz * fz)) * scale;
	const float roll = atan2f(-where->m[1][0], where->m[1][1]) * scale;

	if (midFrame)
		mirrorTilt.midFrame = FrameCnt;

	if (mirrorTilt.carId != carId || FrameCnt - mirrorTilt.frame > 1 || FrameCnt < mirrorTilt.frame)
	{
		mirrorTilt.pitch = pitch;
		mirrorTilt.roll = roll;
	}
	else if (!paused)
	{
		const float dPitch = MirrorAngleDiff(pitch, mirrorTilt.pitch);
		const float dRoll = MirrorAngleDiff(roll, mirrorTilt.roll);
		const float change = fmaxf(fabsf(dPitch), fabsf(dRoll));
		const float tipping = (3700 - where->m[1][1]) / 800.0f;		// from 25 to 45 degrees

		float follow = 0.12f + fminf(change / 150.0f, 1.0f) * 0.5f;
		follow = fminf(fmaxf(follow, tipping), 1.0f);	// MIN and MAX are for whole numbers

		// two frames are drawn per step with interpolation, so go half way in each
		if (mirrorTilt.midFrame == FrameCnt)
			follow = 1.0f - sqrtf(1.0f - follow);

		mirrorTilt.pitch += dPitch * follow;
		mirrorTilt.roll += dRoll * follow;
	}

	mirrorTilt.carId = carId;
	mirrorTilt.frame = FrameCnt;
}

// BuildWorldMatrix, but leaning around the direction of view
static void BuildMirrorMatrix(int pitch, int yaw, int roll)
{
	MATRIX view, face;

	InitMatrix(view);
	_RotMatrixY(&view, yaw);
	_RotMatrixX(&view, pitch);
	_RotMatrixZ(&view, roll);

	MulMatrix0(&aspect, &view, &inv_camera_matrix);
	InvertMatrix(&inv_camera_matrix, &camera_matrix);

	InitMatrix(face);
	_RotMatrixY(&face, -yaw);
	MulMatrix0(&inv_camera_matrix, &face, &face_camera);
}

// Rear view mirror: draws the world behind the player's car into a strip at the top of the screen.
// Call after the main view has been sent to PsyX, while 'current' is empty. Leaves it empty.
static void DrawRearViewMirror(void)
{
	const int w = 118, h = 32;			// size in PSX screen units
	const int x = (320 - w) / 2, y = 4;
	const int cameraHeight = 130;
	const int zoom = 128;				// lower is a wider view

	const int carId = player[0].playerCarId;

	if (!gDoRearViewMirror || NumPlayers != 1 || NoPlayerControl || gShowMap ||
		gInGameCutsceneActive || gInGameCutsceneDelay || events.cameraEvent != NULL ||
		carId < 0 || player[0].pPed != NULL)	// Tanner is getting in or out
		return;

	CAR_DATA* cp = &car_data[carId];

	const VECTOR oldPosition = camera_position;
	const SVECTOR oldAngle = camera_angle;
	const MATRIX oldView = camera_matrix;
	const MATRIX oldInverse = inv_camera_matrix;
	const MATRIX oldFace = face_camera;
	const int oldFrAng = FrAng;
	const int oldScrZ = scr_z;
	const int oldDrawnValue = ObjectDrawnValue;
	const int oldPause = pauseflag;
	const int oldInterp = gInterpPass;
	const int oldEventDraw = events.draw;

	// don't advance smoke, animations etc a second time
	pauseflag = 1;
	gInterpPass = 1;
	gDrawingMirror = 1;
	gMirrorAnimateCars = !oldPause && !oldInterp;

	// only the low 12 bits count: the main view uses +0 and +2048, so stay clear of both
	ObjectDrawnValue = FrameCnt + (oldInterp ? 3072 : 1024);

	// fixed to the car, but kept above the road when it's on its roof
	{
		int height = cp->hd.where.t[1] + FIXEDH(cp->hd.where.m[1][1] * cameraHeight);

		if (cp->hd.where.m[1][1] < 2048)
			height = MAX(height, MapHeight((VECTOR*)cp->hd.where.t) + 60);

		camera_position.vx = cp->hd.where.t[0] + FIXEDH(cp->hd.where.m[0][1] * cameraHeight);
		camera_position.vy = -height;
		camera_position.vz = cp->hd.where.t[2] + FIXEDH(cp->hd.where.m[2][1] * cameraHeight);
	}

	// the in-between frame is drawn with the pause flag set too
	UpdateMirrorTilt(&cp->hd.where, carId, oldInterp, oldPause && !oldInterp);

	camera_angle.vx = (int)mirrorTilt.pitch & 4095;
	// take the heading from the matrix, which is interpolated (hd.direction isn't)
	camera_angle.vy = (2048 - ratan2(cp->hd.where.m[0][2], cp->hd.where.m[2][2])) & 4095;	// backwards
	camera_angle.vz = 0;

	SetGeomOffset(x + w / 2, y + h / 2);
	SetGeomScreen(scr_z = zoom);
	FrAng = 400;

	BuildMirrorMatrix(camera_angle.vx, camera_angle.vy, (int)mirrorTilt.roll);
	Set_Inv_CameraMatrix();
	SetCameraVector();

	setupYet = 0;
	SetupDrawMapPSX();

#ifdef DYNAMIC_LIGHTING
	// before the events, so they are lit as well
	AddCarDynamicLights();
#endif

	PrepareMirrorEvents();
	DrawEvents(1);

	Set_Inv_CameraMatrix();
	SetCameraVector();
	setupYet = 0;
	SetupDrawMapPSX();

	DrawEvents(0);

	RestoreMirrorEvents();

	if (Havana3DOcclusion(DrawMapPSX, (int*)&ObjectDrawnValue))
		DrawSkyDome();

	// smoke, sparks and other debris (only drawn, not moved, while pauseflag is set)
	current->ot += 10;
	HandleDebris();
	current->ot -= 10;

	DrawAllExplosions();

	DrawAllTheCars(0);

	if (gLoadedMotionCapture != 0)
		DrawAllPedestrians();

	// fade with the main view: mission start (fadeVal) and falling out of the world
	{
		extern int fadeVal;
		int fade = MIN(gDieWithFade << 4, 255);

		if (bMissionTitleFade && !NoPlayerControl)
			fade = MAX(fade, fadeVal);

		if (fade > 0)
		{
			POLY_F4* poly = (POLY_F4*)current->primptr;

			setPolyF4(poly);
			setSemiTrans(poly, 1);
			setRGB0(poly, fade, fade, fade);
			setXYWH(poly, x, y, w, h);

			addPrim(current->ot, poly);
			current->primptr += sizeof(POLY_F4);

			// drawn first: selects subtractive blending for the poly
			POLY_FT3* null = (POLY_FT3*)current->primptr;

			setPolyFT3(null);
			setXY3(null, -1, -1, -1, -1, -1, -1);
			null->tpage = 0x40;

			addPrim(current->ot, null);
			current->primptr += sizeof(POLY_FT3);
		}
	}

	// clip to the mirror
	DRAWENV env = current->draw;
	// PsyX rounds the clip area down and to the left by a pixel or two,
	// so pull the left and bottom edges in to keep it under the frame
	env.clip.x = activeDispEnv.disp.x + x + 1;
	env.clip.y = activeDispEnv.disp.y + y;
	env.clip.w = w - 1;
	env.clip.h = h - 1;
	env.ofs[0] = activeDispEnv.disp.x;
	env.ofs[1] = activeDispEnv.disp.y;

	// clear the main view's colour and depth inside the mirror
	GR_SetupClipMode(&env.clip, 1);
	GR_Clear(env.clip.x, env.clip.y, env.clip.w, env.clip.h, 0, 0, 0);

	PutDrawEnv(&env);
	DrawOTag((u_long*)(current->ot + OTSIZE - 1));
	ClearCurrentDrawBuffers();

	// otherwise next frame's depth and stencil clear only covers the mirror
	GR_FlipScreenRect(&env.clip);
	GR_SetScissorState(0);

	// the frame is drawn unclipped, over the edges of the mirror
	// one unit wide, like the mini-map's border
	const RECT16 border[4] = { { x, y, w, 1 }, { x, y + h - 1, w, 1 }, { x, y, 1, h }, { x + w - 1, y, 1, h } };

	for (int i = 0; i < 4; i++)
	{
		TILE* tile = (TILE*)current->primptr;

		setTile(tile);
		setRGB0(tile, 80, 80, 80);
		setXY0(tile, border[i].x, border[i].y);
		setWH(tile, border[i].w, border[i].h);

		addPrim(current->ot, tile);
		current->primptr += sizeof(TILE);
	}

	env.clip = activeDispEnv.disp;

	PutDrawEnv(&env);
	DrawOTag((u_long*)(current->ot + OTSIZE - 1));
	ClearCurrentDrawBuffers();

#ifdef DYNAMIC_LIGHTING
	// don't let lights collected for the mirror carry into the next main view
	gNumDlights = 0;
#endif

	// put the main view back
	camera_position = oldPosition;
	camera_angle = oldAngle;
	camera_matrix = oldView;
	inv_camera_matrix = oldInverse;
	face_camera = oldFace;
	FrAng = oldFrAng;
	ObjectDrawnValue = oldDrawnValue;
	pauseflag = oldPause;
	gInterpPass = oldInterp;
	events.draw = oldEventDraw;
	gDrawingMirror = 0;

	SetGeomOffset(320 / 2, SCREEN_H / 2);
	SetGeomScreen(scr_z = oldScrZ);
	Set_Inv_CameraMatrix();
	SetCameraVector();

	setupYet = 0;
	SetupDrawMapPSX();
}

// draws and presents a frame half way between the previous tick and this one
static void Interp_DrawMidFrame(void)
{
	extern int g_skipSwapInterval;	// PsyX: set while the speed up key (backspace) is held

	// while speeding up, the extra frame costs as much time as the real one. It would also
	// lose key presses: drawing the real frame after it clears FastForward before it's used
	if (g_skipSwapInterval)
		return;

	if (!gFrameInterpolation || pauseflag || FastForward || FadingScreen || FrameCnt <= 5)
		return;

	const int numViews = (NumPlayers == 1 || NoPlayerControl) ? 1 : NumPlayers;

	if (numViews > MAX_INTERP_VIEWS)
		return;

	// place each camera exactly once per tick, as without interpolation
	for (int i = 0; i < numViews; i++)
	{
		CurrentPlayerView = i;
		InitCamera(&player[i]);
		Interp_CaptureCamera(&interpCurr.camera[i], i);
	}

	gCameraReady = 1;

	Interp_Capture(&interpCurr, numViews);
	Interp_CaptureEvents();

	const int canBlend = interpPrev.frame == FrameCnt - 1 && interpPrev.numViews == numViews;
	int isCut[MAX_INTERP_VIEWS];
	int numCuts = 0;

	for (int i = 0; i < numViews; i++)
	{
		isCut[i] = canBlend && Interp_IsCameraCut(&interpPrev.camera[i], &interpCurr.camera[i]);
		numCuts += isCut[i];

		// on the tick the player gets in or out of a car the new camera hasn't
		// settled yet, so keep the old view for this one tick
		if (isCut[i] && interpCurr.camera[i].playerType != interpPrev.camera[i].playerType)
		{
			const int playerType = interpCurr.camera[i].playerType;

			interpCurr.camera[i] = interpPrev.camera[i];
			interpCurr.camera[i].playerType = playerType;
		}
	}

	if (canBlend && numCuts == numViews)
	{
		// nothing to blend across a cut: a half way frame would show the new view
		// with the cars still behind. Hold the old image and keep the timing.
		while (VSync(-1) - gTickVBlank < 1)
			SDL_Delay(1);
	}
	else if (canBlend)
	{
		Interp_ApplyEvents();

		// pauseflag stops the draw code from advancing effects a second time
		gInterpPass = 1;
		pauseflag = 1;

		// must differ from the real frame so cached object matrices are rebuilt
		ObjectDrawnValue = FrameCnt + 2048;

		for (int i = 0; i < numViews; i++)
		{
			// only this player's view was cut: draw it again as it was, the others still move
			Interp_ApplyWorld(&interpPrev, &interpCurr, isCut[i]);

			if (isCut[i])
				Interp_SetCamera(&interpPrev.camera[i]);
			else
				Interp_ApplyCamera(&interpPrev.camera[i], &interpCurr.camera[i]);

			if (numViews > 1)
			{
				current = MPcurrent[i];
				last = MPlast[i];

				// the other players' buffers still hold an old frame here, as they
				// are normally emptied after the first player's real view
				if (i > 0)
					ClearCurrentDrawBuffers();
			}

			RenderGame2(i);

			DrawSync(0);

			if (i == 0)
				PutDispEnv(&current->disp);

			PutDrawEnv(&current->draw);
			DrawOTag((u_long*)(current->ot + OTSIZE - 1));
			ClearCurrentDrawBuffers();

			ObjectDrawnValue += 16;
		}

		if (numViews > 1)
		{
			current = MPcurrent[0];
			last = MPlast[0];
		}

		DrawRearViewMirror();
		PsyX_EndScene();

		// PsyX works out the screen offset from the last two PutDispEnv calls.
		// Put the other buffer back so the real frame isn't shifted off screen.
		PutDispEnv(&last->disp);

		pauseflag = 0;
		gInterpPass = 0;

		Interp_RestoreWorld(&interpCurr);
		Interp_RestoreEvents();

		// the director menu is added during the game step, so the frame above
		// used it up. Add it again for the real frame.
		if (NoPlayerControl && AttractMode == 0)
		{
			gInterpPass = 1;	// don't advance its flashing twice
			ShowReplayOptions();
			gInterpPass = 0;
		}

		// show the real frame one vblank later
		while (VSync(-1) - gTickVBlank < 1)
			SDL_Delay(1);
	}

	// the real frame starts with the first player's view
	Interp_SetCamera(&interpCurr.camera[0]);

	interpPrev = interpCurr;
}

#endif // PSX


// [D] [T]
void DrawGame(void)
{
	if (NumPlayers == 1 || NoPlayerControl)
	{
#ifndef PSX
		Interp_DrawMidFrame();
#endif
		ObjectDrawnValue = FrameCnt;
		DrawPauseMenus();

		RenderGame2(0);
		gCameraReady = 0;
		SwapDrawBuffers();
#ifndef PSX
		DrawRearViewMirror();
#endif
	}
	else
	{
#ifndef PSX
		Interp_DrawMidFrame();
#endif
		ObjectDrawnValue = FrameCnt;
		RenderGame2(0);
		SwapDrawBuffers2(0);

		ObjectDrawnValue += 16;

		DrawPauseMenus();

#ifndef PSX
		// both cameras were already placed for the in-between frame
		if (gCameraReady)
			Interp_SetCamera(&interpCurr.camera[1]);
#endif
		RenderGame2(1);
		gCameraReady = 0;
		SwapDrawBuffers2(1);
	}

#ifndef PSX
	if (!FadingScreen)
		PsyX_EndScene();
#endif

	FrameCnt++;
}


// [D] [T]
void EndGame(GAMEMODE mode)
{
	WantedGameMode = mode;
	game_over = 1;
}


// [D] [T]
void EnablePause(PAUSEMODE mode)
{
	if (quick_replay == 0 && NoPlayerControl && mode == PAUSEMODE_GAMEOVER)
		return;

	if (!pauseflag)
	{
		WantPause = 1;
		PauseMode = mode;
	}
}

// [D] [T] This is really a Psy-Q function
void SsSetSerialVol(short s_num, short voll, short volr)
{
	SpuCommonAttr attr;

	if ((s_num & 0xffU) == 0)
	{
		attr.mask = 0xc0;
		if (0x7f < voll)
			voll = 0x7f;

		if (0x7f < volr)
			volr = 0x7f;

		attr.cd.volume.left = voll * 0x102;
		attr.cd.volume.right = volr * 0x102;
	}

	if (s_num == 1)
	{
		attr.mask = 0xc00;
		if (0x7f < voll)
			voll = 0x7f;

		if (0x7f < volr)
			volr = 0x7f;

		attr.ext.volume.left = voll * 0x102;
		attr.ext.volume.right = volr * 0x102;
	}

	SpuSetCommonAttr(&attr);
}

//-------------------------------------------

#if !defined(PSX) && !defined(__EMSCRIPTEN__)
#include <SDL_messagebox.h>
void PrintCommandLineArguments()
{
	const char* argumentsMessage =
		"Example: REDRIVER2 <command> [arguments]\n\n"
		"  -ini <filename.ini> : starts game with specific configuration ini\n"
		"  -cdimage <filename.iso> : starts game with specific ISO/BIN image file\n"
#ifdef DEBUG_OPTIONS
		"  -exportxasubtitles: Exports strings from XA WAV files to SBN\n"
		"  -startpos <x> <z>: Set player start position\n"
		"  -players <count> : Set player count (1 or 2)\n"
		"  -playercar <number>, -player2car <number> : set player wanted car\n"
		"  -chase <number> : using specified chase number for mission\n"
		"  -gametype <number> : sets the game type ID\n"
		"  -mission <number> : starts specified mission\n"
#endif // DEBUG_OPTIONS
		"  -replay <filename.d2rp> : starts replay from file\n"
#ifdef CUTSCENE_RECORDER
		"  -recordcutscene <filename> : starts cutscene recording session. Specify INI filename with it\n"
		"  -chaseautotest <filename> : starts chase autotesting. Specify INI filename with it\n"
		"  -recordtrail <filename> : records a Trailblazer/Gate Race trail. Specify INI filename with it\n"
#endif
		"  -nointro : disable intro screens\n"
		"  -nofmv : disable all FMVs\n";

	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "REDRIVER 2 command line arguments", argumentsMessage, NULL);
}
#endif

// [D] [T]
#ifdef PSX

extern "C" u_long memTab_org;
extern "C" u_long mallocTab_org;

// TODO: mapping in Linker script
//volatile u_char _memoryTab_org[0x50400]  __attribute__((aligned(0x10)));						// 0xE7000
//volatile u_char _mallocTab_org[0xD47BC /*0xC37BC*/] __attribute__((aligned(0x10)));				// 0x137400

volatile u_char* _memoryTab_org = (u_char*)&memTab_org;
volatile u_char* _mallocTab_org = (u_char*)&mallocTab_org;

volatile char* _frontend_buffer = NULL;
volatile char* _other_buffer = NULL;
volatile char* _other_buffer2 = NULL;
volatile OTTYPE* _OT1 = NULL;
volatile OTTYPE* _OT2 = NULL;
volatile char* _primTab1 = NULL;
volatile char* _primTab2 = NULL;
volatile char* _overlay_buffer = NULL;
volatile char* _replay_buffer = NULL;
volatile char* _sbank_buffer = NULL;
volatile char* malloctab = NULL;
volatile char* mallocptr = NULL;

int main(void)
#else
int redriver2_main(int argc, char** argv)
#endif // PSX
{
	char** ScreenNames;
	
	char* PALScreenNames[4] = {		// [A] don't show publisher logo
	//	"GFX\\SPLASH2.TIM",
	//	"GFX\\SPLASH3.TIM",
		"GFX\\SPLASH1P.TIM",
		NULL
	};

	char* NTSCScreenNames[4] = {		// [A] don't show publisher logo
	//	"GFX\\SPLASH2.TIM",
		//"GFX\\SPLASH3.TIM",
		"GFX\\SPLASH1N.TIM",
		NULL
	};

	char* OPMScreenNames[4] = {		// [A] don't show publisher logo
		//"GFX\\OPM1.TIM",
		"GFX\\OPM2.TIM",
		"GFX\\OPM3.TIM",
		NULL
	};

	//_stacksize = 0x4000;
	//_ramsize = 0x200000;

#ifdef PSX
	printf("------REDRIVER2 STARTUP------\n");

	volatile u_char* _path_org = &_memoryTab_org[0];				// 0xE7000
	volatile u_char* _otag1_org = &_memoryTab_org[0xC000];			// 0xF3000
	volatile u_char* _otag2_org = &_memoryTab_org[0x10200];			// 0xF7200
	volatile u_char* _primTab1_org = &_memoryTab_org[0x14400];		// 0xFB400
	volatile u_char* _primTab2_org = &_memoryTab_org[0x32400];		// 0x119400
	volatile u_char* _sbnk_org = &_mallocTab_org[0x48C00];			// 0x180000
	volatile u_char* _frnt_org = &_mallocTab_org[0x88C00];			// 0x1C0000
	volatile u_char* _repl_org = &_mallocTab_org[0xC47BC];			// 0x1FABBC

	_frontend_buffer = (char*)_otag1_org;
	_other_buffer = (char*)_otag1_org;
	_other_buffer2 = (char*)_path_org;
	_OT1 = (OTTYPE*)_otag1_org;
	_OT2 = (OTTYPE*)_otag2_org;
	_primTab1 = (char*)_primTab1_org;
	_primTab2 = (char*)_primTab2_org;
	_overlay_buffer = (char*)_frnt_org;
	_replay_buffer = (char*)_repl_org;
	_sbank_buffer = (char*)_sbnk_org;
	malloctab = (char*)_mallocTab_org;

	printf("path_org = %x\n", _path_org); // 0xE7000
	printf("otag1_org = %x\n", _otag1_org); // 0xF3000
	printf("otag2_org = %x\n", _otag2_org); // 0xF7200
	printf("primTab1_org = %x\n", _primTab1_org); // 0xFB400
	printf("primTab2_org = %x\n", _primTab2_org); // 0x119400
	printf("sbnk_org = %x\n", _sbnk_org); // 0x180000
	printf("frnt_org = %x\n", _frnt_org); // 0x1C0000
	printf("repl_org = %x\n", _repl_org); // 0x1FABBC

	printf("malloctab = %x\n", malloctab);
#endif

	SetDispMask(0);
	StopCallback();
	ResetCallback();
	ResetGraph(0);
	SsSetSerialVol(0, 0, 0);
	SetDispMask(0);
	SetGraphDebug(0);

	SetVideoMode(video_mode);

	CdInit();
	SsSetSerialVol(0, 0, 0);

	SpuInit();
	InitGeom();
	SetGeomOffset(160, 128);
	scr_z = 256;
	SetGeomScreen(256);
	MemCardInit(1);
	InitControllers();
	Init_FileSystem();
	InitSound();
	
	// [A] REDRIVER 2 version auto-detection
	// this is the only difference between the files on CD
#ifdef DEMO_VERSION
	ScreenNames = OPMScreenNames;
#elif NTSC_VERSION
	ScreenNames = NTSCScreenNames;

	if (!FileExists(ScreenNames[0]))
		ScreenNames[0] = PALScreenNames[0];
#elif PAL_VERSION
	ScreenNames = PALScreenNames;

	if (!FileExists(ScreenNames[0]))
		ScreenNames[0] = NTSCScreenNames[0];
#endif

#if !defined(PSX) && !defined(__EMSCRIPTEN__)
	// verify installation
	if (!FileExists("DATA\\FEFONT.BNK") || !FileExists("GFX\\FONT2.FNT"))
	{
		char str[320];
		sprintf(str, "Cannot initialize REDRIVER2\n\nGame files not found by folder '%s'\n", gDataFolder);
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ERROR!", str, NULL);
		return -1;
	}

	// init language
	if (!InitStringMng())
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ERROR!", "Unable to load language files!\n\nSee console for details", NULL);
		return -1;
	}

	// TODO: divide game by the states, place main loop here.
	
	if (argc <= 1)
#elif !defined(PSX)
	
	InitStringMng();
	
#endif
	{
		//PlayFMV(99);	// [A] don't show publisher logo

		ShowHiresScreens(ScreenNames, 300, 0); // [A]
		PlayFMV(0);		// play intro movie
	}

	CheckForCorrectDisc(0);
	
	// Init frontend
	LOAD_OVERLAY("FRONTEND.BIN", _overlay_buffer);

	SpuSetMute(0);

	// initializes sound system
	LoadSoundBankDynamic(NULL, 0, 0);

	InitialiseScoreTables();

	// by default go to frontend
	SetState(STATE_INITFRONTEND, (void*)2);

	LoadCurrentProfile(1);
	
#ifndef PSX	
	int commandLinePropsShown;
	int gameTypeSelected;
	commandLinePropsShown = 0;
	gameTypeSelected = GAME_TAKEADRIVE;

	for (int i = 1; i < argc; i++)
	{
		if (!strcmp(argv[i], "-ini") || 
			!strcmp(argv[i], "-cdimage"))
		{
			i++;
		}
		else if (!strcmp(argv[i], "-nofmv"))
		{
			gNoFMV = 1;
		}
		else if (!strcmp(argv[i], "-nointro"))
		{
			// do nothing. All command line features use it
		}
#ifdef DEBUG_OPTIONS
		else if (!strcmp(argv[i], "-exportxasubtitles"))
		{
			extern void StoreXASubtitles();
			StoreXASubtitles();
		}
		else if (!strcmp(argv[i], "-startpos"))
		{
			if (argc - i < 3)
			{
				printError("-startpos missing two number argument!");
				return -1;
			}

			gStartPos.x = atoi(argv[i + 1]);
			gStartPos.z = atoi(argv[i + 2]);

			i += 2;
		}
		else if (!strcmp(argv[i], "-playercar"))
		{
			if (argc - i < 2)
			{
				printError("-playercar missing number argument!");
				return -1;
			}
			wantedCar[0] = atoi(argv[i + 1]);
			i++;
		}
		else if (!strcmp(argv[i], "-player2car"))
		{
			if (argc - i < 2)
			{
				printError("-player2car missing number argument!");
				return -1;
			}
			wantedCar[1] = atoi(argv[i + 1]);
			i++;
		}
		else if (!strcmp(argv[i], "-players"))
		{
			if (argc - i < 2)
			{
				printError("-players missing number argument!");
				return -1;
			}
			NumPlayers = atoi(argv[i + 1]);
			i++;
		}
		else if (!strcmp(argv[i], "-chase"))
		{
			if (argc - i < 2)
			{
				printError("-chase missing number argument!");
				return -1;
			}

			gChaseNumber = atoi(argv[i + 1]);
			i++;
		}
		else if (!strcmp(argv[i], "-gametype"))
		{
			gameTypeSelected = atoi(argv[i + 1]);
		}
		else if (!strcmp(argv[i], "-mission"))
		{
			if (argc - i < 2)
			{
				printError("-mission missing number argument!");
				return -1;
			}

			SetFEDrawMode();

			gInFrontend = 0;
			AttractMode = 0;

			gCurrentMissionNumber = atoi(argv[i + 1]);
			i++;

			GameType = (GAMETYPE)gameTypeSelected;
			SetState(STATE_GAMELAUNCH);
		}
#endif // _DEBUG_OPTIONS
		else if (!strcmp(argv[i], "-replay"))
		{
			if (argc - i < 2)
			{
				printError("-replay missing argument!");
				return -1;
			}

			SetFEDrawMode();

			gInFrontend = 0;
			AttractMode = 0;

			char nameStr[512];
			sprintf(nameStr, "%s", argv[i + 1]);

			FILE* fp = fopen(nameStr, "rb");
			if (fp)
			{
				int replay_size = 0;
				fseek(fp, 0, SEEK_END);
				replay_size = ftell(fp);
				fseek(fp, 0, SEEK_SET);

				fread((char*)_other_buffer, replay_size, 1, fp);
				fclose(fp);

				if (LoadReplayFromBuffer((char*)_other_buffer))
				{
					CurrentGameMode = GAMEMODE_REPLAY;
					gLoadedReplay = 1;
					
					SetState(STATE_GAMELAUNCH);
				}
				else
				{
					printError("Error loading replay file '%s'!\n", nameStr);
				}
			}
			else
			{
				printError("Cannot open replay '%s'!\n", nameStr);
				return -1;
			}
			i++;
		}
#ifdef CUTSCENE_RECORDER
		else if (!strcmp(argv[i], "-chaseautotest"))
		{
			SetFEDrawMode();

			gInFrontend = 0;
			AttractMode = 0;

			InitChaseAutoTest(argv[i+1]);
			i++;
		}
		else if (!strcmp(argv[i], "-recordcutscene"))
		{
			SetFEDrawMode();

			gInFrontend = 0;
			AttractMode = 0;

			InitCutsceneRecorder(argv[i+1]);
			i++;
		}
		else if (!strcmp(argv[i], "-recordtrail"))
		{
			if (argc - i < 2)
			{
				printError("-recordtrail missing argument!");
				return -1;
			}

			SetFEDrawMode();

			gInFrontend = 0;
			AttractMode = 0;

			InitTrailRecorder(argv[i+1]);
			i++;
		}
#endif
		else
		{
#if !defined(PSX) && !defined(__EMSCRIPTEN__)
			if (!commandLinePropsShown)
				PrintCommandLineArguments();
#endif
			commandLinePropsShown = 1;
		}
	}
#endif // PSX

	DoStateLoop();

#ifndef PSX
	SaveCurrentProfile(1);
#endif

	return 1;
}

// [D] [T]
void FadeScreen(int end_value)
{
	int tmp2;

	tmp2 = pauseflag;

	pauseflag = 1;
	SetupScreenFade(-32, end_value, gFastLoadingScreens ? 128 : 8);
	FadingScreen = 1;

#ifndef PSX
	// this loop is timed by vsync alone, so keep the fade at its normal speed
	if (gFrameInterpolation)
		PsyX_SetSwapInterval(2);
#endif

	do {
		RenderGame();
	} while (FadingScreen);

#ifndef PSX
	if (gFrameInterpolation)
		PsyX_SetSwapInterval(1);
#endif

	DrawSync(0);
	SetDispMask(0);

	pauseflag = tmp2;
}


// [D] [T]
void UpdatePlayerInformation(void)
{
	short* playerFelony;
	WHEEL* wheel;
	int i, j;
	int wheelsInWater;
	int wheelsAboveWaterToDieWithFade;
	CAR_DATA* cp;

	cp = NULL;

	PlayerDamageBar.max = MaxPlayerDamage[0];
	Player2DamageBar.max = MaxPlayerDamage[1];

	playerFelony = GetPlayerFelony(&MainPlayer);

	if (gPlayerImmune != 0)
		*playerFelony = 0;

	FelonyBar.position = *playerFelony;

	for (i = 0; i < NumPlayers; i++)
	{
		if (player[i].playerType == PLAYER_TYPE_CAR)
		{
			cp = &car_data[player[i].playerCarId];

			if (gInvincibleCar != 0)
			{
				cp->totalDamage = 0;
				
				if (gInvincibleCar == INVINCIBLE_ON)
					ClearMem((char*)cp->ap.damage, sizeof(cp->ap.damage));
			}

			wheelsInWater = 0;
			wheelsAboveWaterToDieWithFade = 0;

			wheel = cp->hd.wheel;

			// [A] count the wheels above the water and in the water
			for (j = 0; j < 4; j++)
			{
				if ((wheel->surface & 7) == 1)
				{
					if (wheel->susCompression == 0)
						wheelsAboveWaterToDieWithFade++;
					else
						wheelsInWater++;
				}

				wheel++;
			}

			// [A] if all wheels above the water surface and we are falling down
			// fade out and end the game
			if(wheelsAboveWaterToDieWithFade > 0 && cp->hd.where.t[1] < -1000 && gDieWithFade == 0)
			{
				// fix for Havana tunnels and Chicago freeway
				if (GameLevel <= 1)
				{
					if(wheelsAboveWaterToDieWithFade == 4)
						gDieWithFade = 1;
				}
				else // car drown as usual
				{
					gDieWithFade = 1;
				}
			}

			if (wheelsInWater == 4) // apply water damage
				cp->totalDamage += MaxPlayerDamage[i] / 80;

			if (cp->totalDamage > MaxPlayerDamage[i])
				cp->totalDamage = MaxPlayerDamage[i];

			if (i == 0)
				PlayerDamageBar.position = cp->totalDamage;
			else
				Player2DamageBar.position = cp->totalDamage;
		}
		else
		{
			if (i == 0)
				PlayerDamageBar.position = 0;
			else
				Player2DamageBar.position = 0;
		}

		// die with fade on mountain race track
		if ((gCurrentMissionNumber > 479 && gCurrentMissionNumber < 482 ||
			gCurrentMissionNumber > 483 && gCurrentMissionNumber < 486) &&
			cp->hd.where.t[1] < -750 && gDieWithFade == 0)
		{
			gDieWithFade = 1;
		}
	}
}

int CurrentPlayerView = 0;

// [D] [T]
void RenderGame2(int view)
{
	POLY_F4* poly;
	int fadeColour;
	int i;
	int notInDreaAndStevesEvilLair;

	CurrentPlayerView = view;

	if (!gCameraReady)
		InitCamera(&player[view]);

#ifndef PSX
	int screenW, screenH;
	PsyX_GetScreenSize(&screenW, &screenH);

	float aspectVar = float(screenH) / float(screenW);

	FrAng = ratan2(160, float(scr_z) * aspectVar * 1.35f);

	extern void DoFreeCamera();
	if (!gInterpPass)
		DoFreeCamera();
#else
	FrAng = ratan2(160, scr_z);
#endif

	Set_Inv_CameraMatrix();
	SetCameraVector();

	SetupDrawMapPSX();
	setupYet = 0;

	if (gLoadedMotionCapture != 0)
		DrawAllPedestrians();

	// do a lot of stuff
	DisplayMissionTitle();
	DrawInGameCutscene();

#ifdef DYNAMIC_LIGHTING
	// before the events, so they are lit as well
	AddCarDynamicLights();
#endif

	// draw events from level itself
	DrawEvents(1);

	Set_Inv_CameraMatrix();
	SetCameraVector();

	SetupDrawMapPSX();
	
	DrawDrivingGames();
	DrawThrownBombs();
	AddGroundDebris();

	// draw events that use cell object
	DrawEvents(0);

	current->ot += 10;

	DrawSmashable_sprites();
	HandleDebris();

	current->ot -= 10;

	DrawAllExplosions();

	if (AttractMode != 0)
	{
		int colour;
		colour = CameraCnt & 0x1f;

		if (colour > 15)
			colour = 32 - colour;

		SetTextColour((colour & 0x1f) << 3, 0, 0);
		PrintString(G_LTXT(GTXT_DEMO), gOverlayXPos, 15);
	}

	for (i = 0; i < 2; i++)
	{
		if (player[i].playerCarId >= 0 && 
			player[i].horn.on != 0 &&
			CarHasSiren(car_data[player[i].playerCarId].ap.model) != 0)
		{
			AddCopCarLight(&car_data[player[i].playerCarId]);
		}
	}

	if (gLoadedOverlay)
		DisplayOverlays();

	DrawMission();

	if (!FastForward && NumPlayers == 1)
		DrawLensFlare();

	// Retro calls this BSOD...
	if (gDieWithFade)
	{
		fadeColour = (gDieWithFade << 4);

		if (gDieWithFade << 4 > 255)
			fadeColour = 255;

		poly = (POLY_F4*)current->primptr;

		setPolyF4(poly);
		setSemiTrans(poly, 1);

		poly->r0 = fadeColour;
		poly->g0 = fadeColour;
		poly->b0 = fadeColour;

#ifdef PSX
		setXYWH(poly, 0, 0, 320, 256);
#else
		setXYWH(poly, -500, 0, 1200, 256);
#endif

		addPrim(current->ot + 8, poly);

		current->primptr += sizeof(POLY_F4);
		POLY_FT3* null = (POLY_FT3*)current->primptr;

		setPolyFT3(null);
		null->x0 = -1;
		null->y0 = -1;
		null->x1 = -1;
		null->y1 = -1;
		null->x2 = -1;
		null->y2 = -1;
		null->tpage = 0x40;

		addPrim(current->ot + 8, null);
		current->primptr += sizeof(POLY_FT3);
	}

	// Steven Adams and Andreas Tawn of Havana team
	notInDreaAndStevesEvilLair = Havana3DOcclusion(DrawMapPSX, (int*)&ObjectDrawnValue);

	if (notInDreaAndStevesEvilLair)
	{		
		DrawSkyDome();

		if (current->primtab - (current->primptr - PRIMTAB_SIZE) > 40000)
		{
			DoWeather(gWeather);
		}
	}

	if (current->primtab - (current->primptr - PRIMTAB_SIZE) > 37000)
	{
		DrawTyreTracks();
	}

	DrawAllTheCars(view);

#ifndef PSX

#ifdef DYNAMIC_LIGHTING
	gNumDlights = 0;
#endif

	extern void DrawDebugOverlays();

	DrawDebugOverlays();
#endif
}


// [D] [T]
void RenderGame(void)
{
	DrawGame(); // [A] was inline
	FadeGameScreen(0);
}

int Havana3DLevelDraw = -1;
int Havana3DLevelMode = -1;			// 0 = uses 1.0 LEV file, 1 = uses v1.1 LEV file

// [D] [T]
void InitGameVariables(void)
{
	InitDebris();
	InitTyreTracks();
	TargetCar = 0;

	if (NewLevel)
	{
		gLoadedOverlay = 0;
		gLoadedMotionCapture = 0;
	}

	gRainCount = 0;

	if (!NoPlayerControl || AttractMode || quick_replay)
		pauseflag = 0;
	else
		pauseflag = 1;

	FastForward = 0;
	game_over = 0;
	saved_counter = 0;
	saved_leadcar_pos = 0;
	gStopPadReads = 0;
	DawnCount = 0;
	variable_weather = 0;
	current_camera_angle = 2048;
	gDieWithFade = 0;

	pedestrianFelony = 0;	// [A] reset pedestrian felony and also cop visibility state
	CopsCanSeePlayer = 0;

	Havana3DLevelDraw = -1;

	srand(0x1234);
	RandomInit(0xd431, 0x350b1);
	FrameCnt = 0;
	CameraCnt = 0;

	ClearMem((char*)&lightsOnDelay, sizeof(lightsOnDelay));

	PlayerStartInfo[0] = &ReplayStreams[0].SourceType;

	if (!_CutRec_InitPlayers())
	{
		ClearMem((char*)PlayerStartInfo[0], sizeof(STREAM_SOURCE));

		PlayerStartInfo[0]->type = 1;
		PlayerStartInfo[0]->model = defaultPlayerModel[0];
		PlayerStartInfo[0]->palette = defaultPlayerPalette;
		PlayerStartInfo[0]->controlType = CONTROL_TYPE_PLAYER;
		PlayerStartInfo[0]->flags = 0;

		PlayerStartInfo[0]->rotation = levelstartpos[GameLevel + (gWantNight * 4)][1];

		PlayerStartInfo[0]->position.vy = 0;
		PlayerStartInfo[0]->position.vx = levelstartpos[GameLevel + (gWantNight * 4)][0];
		PlayerStartInfo[0]->position.vz = levelstartpos[GameLevel + (gWantNight * 4)][2];

		numPlayersToCreate = 1;

		if (NumPlayers == 2)
		{
			PlayerStartInfo[1] = &ReplayStreams[1].SourceType;
			ClearMem((char*)PlayerStartInfo[1], sizeof(STREAM_SOURCE));

			PlayerStartInfo[1]->type = 1;
			PlayerStartInfo[1]->model = defaultPlayerModel[1];
			PlayerStartInfo[1]->palette = defaultPlayerPalette;
			PlayerStartInfo[1]->controlType = CONTROL_TYPE_PLAYER;
			PlayerStartInfo[1]->flags = 0;

			PlayerStartInfo[1]->rotation = levelstartpos[GameLevel][1];

			PlayerStartInfo[1]->position.vy = 0;
			PlayerStartInfo[1]->position.vx = levelstartpos[GameLevel][0] + 600;
			PlayerStartInfo[1]->position.vz = levelstartpos[GameLevel][2];

			numPlayersToCreate = NumPlayers;
		}
	}

	InitCivCars();
}

// [D] [T]
void DealWithHorn(char* hr, int i)
{
	int channel;
	int sample;
	CAR_DATA* car;

	car = &car_data[player[i].playerCarId];

	if (*hr == 0)
		return;

	if (*hr == 1)
	{
		channel = i != 0 ? 5 : 2;
		StopChannel(channel);
	}
	else if (*hr == 2)
	{
		sample = GetCarBankSample(car->ap.model);
		channel = i != 0 ? 5 : 2;

		Start3DSoundVolPitch(channel, SOUND_BANK_CARS, sample * 3 + 2,
			car->hd.where.t[0],
			car->hd.where.t[1],
			car->hd.where.t[2], -10000,
			4096);

		if (NumPlayers > 1 && NoPlayerControl == 0)
		{
			channel = i != 0 ? 5 : 2;

			SetPlayerOwnsChannel(channel, i);
		}

		channel = i != 0 ? 5 : 2;

		SetChannelPosition3(channel, 
			(VECTOR*)car->hd.where.t, 
			(LONGVECTOR3*)car->st.n.linearVelocity, 
			-2000, i * 8 + 4096, 0);
	}

	*hr = (*hr + 1) % 3;
}

// [D] [T]
int Havana3DOcclusion(occlFunc func, int* param)
{
	int loop;
	int draw;
	int otAltered;
	int outside;
	VECTOR tempPos;

#ifndef PSX
	if (gDemoLevel)
	{
		(*func)(param);
		return 1;
	}
#endif

	if (GameLevel == 1 && 
		camera_position.vx <= -430044 && camera_position.vx >= -480278 && 
		camera_position.vz <= -112814 && camera_position.vz >= -134323)
	{
		// TODO: Hardcode into different builds for PSX version
		if(Havana3DLevelMode == -1)
		{
			// try autodetecting
			tempPos.vy = -3823;
			tempPos.vx = -461964;
			tempPos.vz = -124831;

			if (GetSurfaceIndex(&tempPos) + 32 == 27)
				Havana3DLevelMode = 1;
			else
				Havana3DLevelMode = 0;
		}

		if(Havana3DLevelMode == 0)
		{
			// v1.0 method
			outside = 1;
			draw = 10;

			if (camera_position.vy < 447)
			{
				if (camera_position.vx > -469500)
					draw = 17;
				else
					draw = 16;
			}
			else
			{
				outside = 0;

				if (camera_position.vx < -453093 && camera_position.vx > -457217 &&
					camera_position.vz < -123393 && camera_position.vz > -127493 &&
					camera_position.vy < 3955)
				{
					if (camera_position.vy < 1245)
						draw = 15;
					else if (camera_position.vy < 2001)
						draw = 14;
					else if (camera_position.vy < 3071)
						draw = 13;
				}
				else
				{
					draw = 15;
					
					if (camera_position.vy >= 1730)
					{
						draw = 14;

						if (camera_position.vy >= 2500)
						{
							draw = 13;

							if(camera_position.vz < -120000)
							{
								draw = 12;

								// check final room
								if (camera_position.vy >= 3300 && camera_position.vx >= -458108)
									draw = 10;
							}
						}
					}
				}
			}

			events.camera = 1;

			loop = draw - 1;

			if (loop < 10)
				loop = 10;
		}
		else if(Havana3DLevelMode == 1)
		{
			// v1.1 method - simpler one
			outside = 0;

			if (camera_position.vy < 447)
			{
				if (camera_position.vx > -468500)
					draw = 17;
				else
					draw = 16;
			}
			else
			{
				tempPos.vy = -camera_position.vy;
				tempPos.vx = camera_position.vx;
				tempPos.vz = camera_position.vz;

				loop = GetSurfaceIndex(&tempPos);

				if (loop + 32 == 17)
				{
					Havana3DLevelDraw = -1;
					draw = 9;
				}
				else
				{
					if (loop + 7 < 7)
					{
						draw = loop + 32 & 15;

						if (Havana3DLevelDraw == -1)
							goto still_inside;

						loop = Havana3DLevelDraw - draw;

						if (loop < 0)
							loop = draw - Havana3DLevelDraw;

						if (loop < 2)
							goto still_inside;
					}

					outside = 1;
					draw = Havana3DLevelDraw;
				}
			}

			// FIXME: please handle this goto for me
		still_inside:
			if (Havana3DLevelDraw != draw)
				Havana3DLevelDraw = draw;

			events.camera = 1;

			loop = draw - 1;

			if (loop < 9)
				loop = 9;
		}
	
		otAltered = 0;

		while (true)
		{
			if (draw + 1 < loop)
			{
				events.camera = 0;
				return outside;
			}
			
			if (loop == 16) 
				break;
			
			if (draw != loop)
			{
				otAltered = 200;
			}
			
			events.draw = loop;
			current->ot += otAltered;
			
			(*func)(param);

			if (otAltered != 0)
			{
				current->ot -= otAltered;
				otAltered = 0;
			}
			
			loop++;
		}

		events.camera = 0;
	
		if (draw == 15 && camera_position.vx > -458001)
		{
			events.camera = 0;
			return outside;
		}
	
		(*func)(param);
		return 1;
	}

	(*func)(param);

	return 1;
}





