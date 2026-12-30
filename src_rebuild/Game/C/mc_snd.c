#include "driver2.h"
#include "mc_snd.h"
#include "gamesnd.h"
#include "cutscene.h"
#include "mission.h"
#include "cars.h"
#include "players.h"
#include "convert.h"
#include "sound.h"
#include "xaplay.h"
#include "glaunch.h"
#include "cop_ai.h"
#include "felony.h"
#include "event.h"

typedef struct __io
{
	char in;
	char out;
} io;

typedef struct __xa_request
{
	short delay;
	char bank;
	char track;
	char mission;
	char cutscene;
} xa_request;

char missionstarts[47] = {
	0xFF, 0xFF, 0, 2, 4, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	6, 8, 9, 10, 0xFF, 13, 14, 0xFF, 15, 0xFF, 20,
	21, 23, 25, 28, 30, 0xFF, 32, 34, 36,
	38, 0xFF, 42, 44, 0xFF, 46, 0xFF, 0xFF, 0xFF,
	51, 53, 0xFF, 0xFF, 0xFF, 54, 0xFF, 58
};

io id_map[58] =
{
				     // Null
				     // Surveilance tip off
	{0, 0},{0, 1},   // Chase the witness | 0 - 1
	{2, 0},{3, 1},   // Train Pursuit | 2 - 3
	{4, 0},{5, 1},   // Tailing the drop | 4 - 5
				     // Escape to the safehouse
				     // Chase the intruder
				     // Caine's Compound
				     // Jones rendezvous
		             // Leaving Chicago
	{4, 0},{5, 1},   // Follow up the lead | 6 - 7
	{11, 0},         // Hijack the truck | 8
	{11, 0},         // [A] Truck to the lock up | 9
	{12, 0},{12, 1},{11, 2}, // Stop the truck | 10 - 12
		             // Find the clue
	{14, 0},         // Escape to ferry | 13
	{14, 0},         // To the docks | 14
			         // Back to Jones
	{15, 0},{16, 1},{16, 2},{18, 3},{18, 4}, // Tail Jericho | 15 - 19
			         // Pursue Jericho
	{11, 0},         // Escape the Brazilians | 20
	{31, 0},{11, 1}, // Casino Getaway | 21 - 22
	{16, 0},{11, 1}, // Beat the train | 23 - 24
	{20, 0},{12, 1},{13, 2}, // Car Bomb | 25 - 27
	{21, 0},{31, 1}, // Car Bomb Getaway | 28 - 29
	{31, 0},{11, 1}, // Bank Job | 30 - 31
	                 // Steal the ambulance
	{23, 0},{24, 1}, // Stake out | 32 - 33
	{55, 0},         // [A] Steal the keys | 34
	{26, 0},{27, 1},{28, 2}, // C4 Deal | 35 - 37
	{34, 0},{29, 1},{29, 2},{20, 3}, // Destroy the yard | 38 - 41
	                 // Bus Crush
	{31, 0},{11, 1}, // Steal the cop car | 42 - 43
	{31, 0},{33, 1}, // Caine's Cash | 44 - 45
	                 // Save Jones
	{34, 0},{36, 1},{29, 2},{29, 3},{20, 4}, // Boat jump | 46 - 50
									 // Lose the cops
									 // Jones in trouble
									 // Chase the gun man
	{37, 0},{38, 1},				 // Lenny Escaping | 50 - 52
	{39, 0},						 // Lenny Gets Caught | 53
									 // Red River
							    	 // Chauffer the Wise Guys
					                 // Change of Plans
	{34, 0},{29, 1},{29, 2},{20, 3}, // Damage Control | 54 - 57
									 // Escape Rio
									 // missionstarts end | 58
};

xa_request xa_data[26] = {
	{16, 0, 0, 1, 0},
	{25, 0, 1, 2, 0},
	{30, 0, 2, 3, 0},
	{38, 0, 3, 4, 0},
	{16, 0, 4, 9, 0},
	{130, 0, 5, 10, 0},
	{90, 0, 6, 13, 0},
	{16, 0, 7, 14, 0},
	{640, 1, 0, 18, 1},
	{16, 1, 1, 22, 0},
	{450, 1, 2, 23, 0},
	{16, 1, 3, 25, 0},
	{16, 1, 4, 26, 0},
	{20, 1, 5, 27, 0},
	{40, 1, 6, 28, 0},
	{350, 1, 7, 29, 1},
	{16, 2, 0, 29, 0},
	{16, 2, 1, 30, 0},
	{150, 2, 2, 31, 0},
	{16, 2, 3, 32, 0},
	{16, 2, 4, 34, 0},
	{25, 2, 5, 35, 0},
	{16, 2, 6, 37, 0},
	{16, 2, 7, 39, 0},
	{750, 3, 0, 33, 1},
	
	{0, 0, 0, 0xFF, 0},
};

int cutscene_timer = 0;
static LONGVECTOR3 pos;
static intptr_t bodgevar = 0;

// [D] [T]
char GetMissionSound(char id)
{
	u_char end;
	u_char rnd;
	u_char c;
	u_char start;

	start =  missionstarts[gCurrentMissionNumber];
	rnd = Random2(5);

	if (start != 0xff)
	{
		c = 1;
		do {
			end = missionstarts[gCurrentMissionNumber + c];
			c++;
		} while (end == 0xff);

		while (start < end) 
		{
			c = start + 1;
	
			if (id_map[start].in == id) 
			{
				if (c == end)
					return id_map[start].out + phrase_top;
				
				if(id_map[c].in == id)
					return id_map[start + (rnd % 2 & 0xffU)].out + phrase_top;

				return id_map[start].out + phrase_top;

			}
	
			start = c;
		}
	}
	return -1;
}

xa_request xa;

// [D] [T]
void RequestXA(void)
{
	xa_request* pXA;

	xa.delay = 0xFFFF;
	xa.bank = 0;
	xa.track = 0;
	xa.mission = -1;
	xa.cutscene = 0;

	pXA = xa_data;

	while (pXA->mission > -1)
	{
		if (pXA->mission == gCurrentMissionNumber && pXA->cutscene == gInGameCutsceneID)
		{
			xa = *pXA;
			break;
		}

		pXA++;
	}
}

// [D] [T]
void HandleRequestedXA(void)
{
	if (xa.cutscene == 0 && xa.mission != 0)
	{
		PrepareXA();
		xa.mission = 0;
	}

	if (xa.delay == 0)
		PlayXA(xa.bank, xa.track);

	if (xa.delay > -1)
		xa.delay--;
}

// [D] [T]
void InitializeCutsceneSound(int cutscene)
{
	int i;

	cutscene_timer = 0;
	i = 0;
	while (i < 16)
	{
		force_idle[i] = -1;
		force_siren[i++] = 0;
	}
}


int jericho_in_back = 0;
static int rio_alarm = 0;

// [D] [T]
void DoCutsceneSound(void)
{
	cutscene_timer++;

	switch (gCurrentMissionNumber)
	{
		case 2:
			if (gInGameCutsceneID != 1)
				return;

			if (cutscene_timer > 74)
				force_idle[1] = -1;
			else
				force_idle[1] = 0;

			if (cutscene_timer == 210)
				Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 2, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], 2500, 4068);

			if (cutscene_timer == 225)
				Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 3, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], 7500, 4068);
			break;
		case 5:
			if (gInGameCutsceneID != 0)
				return;

			if (cutscene_timer > 150)
			{
				force_siren[2] = 1;
				force_siren[1] = 1;
			}
			else if (cutscene_timer > 140)
			{
				force_siren[1] = 1;
				force_siren[2] = 0;
			}
			else
			{
				force_siren[1] = 0;
				force_siren[2] = 0;
			}

			break;
		case 7:
			if (gInGameCutsceneID == 0)
			{
				if (cutscene_timer < 100)
					force_idle[1] = 0;
				else
					force_idle[1] = -1;
			}
			if (gInGameCutsceneID != 1)
				return;

			force_idle[1] = 0;
			break;

		case 9:
			if (gInGameCutsceneID == 1)
			{
				if (cutscene_timer == 150 || cutscene_timer == 160)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 2, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], 4000, 4068);

				if (cutscene_timer == 165 || cutscene_timer == 175)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 3, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], 4000, 4068);
			}
			break;

		case 12:
			if (cutscene_timer == 150)
				force_siren[1] = 1;

			if (cutscene_timer == 180)
				force_siren[2] = 1;
			break;
		case 18:
			if (gInGameCutsceneID == 0)
			{
				if (cutscene_timer == 1)
					MissionSay(15);

				if (cutscene_timer == 206)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 4, car_data[2].hd.where.t[0], -car_data[2].hd.where.t[1], car_data[2].hd.where.t[2], -2500, 3072);
			}
		
			if (gInGameCutsceneID == 1)
			{
				if (cutscene_timer == 6)
					PrepareXA();

				if (cutscene_timer == 471)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 2, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], 4000, 4068);

				if (cutscene_timer == 486)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 3, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], 4000, 4068);
			}

			break;
		case 21:
			if (gInGameCutsceneID == 0)
				jericho_in_back = 1;

			if (gInGameCutsceneID == 1 && cutscene_timer == 80)
				SetEnvSndVol(rio_alarm, 3000);
			break;
		case 23:
			if (cutscene_timer == 416)
				Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 2, car_data[2].hd.where.t[0], -car_data[2].hd.where.t[1], car_data[2].hd.where.t[2], -500, 4068);

			if (cutscene_timer == 431)
				Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 3, car_data[2].hd.where.t[0], -car_data[2].hd.where.t[1], car_data[2].hd.where.t[2], -500, 4068);
			break;

		case 24:
			if (cutscene_timer == 250)
				force_siren[2] = 1;

			if (cutscene_timer == 255)
				force_siren[3] = 1;

			if (cutscene_timer == 370)
				Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, 0, car_data[2].hd.where.t[0], -car_data[2].hd.where.t[1], car_data[2].hd.where.t[2], 8000, 4068);
			break;

		case 25:
			if (gInGameCutsceneID == 1)
			{
				jericho_in_back = gInGameCutsceneID;

				force_siren[3] = 1;

				if (cutscene_timer == 3)
				force_siren[4] = 1;
			}

			break;
		case 26:
			if (gInGameCutsceneID != 0)
				return;

			force_siren[2] = 1;
			force_siren[1] = 1;
			break;
		case 27:
			if (gInGameCutsceneID != 0)
				return;

			if (cutscene_timer == 460)
			{
				Start3DTrackingSound(-1, SOUND_BANK_MISSION, GetMissionSound(24), (VECTOR*)car_data[2].hd.where.t, NULL);
				force_siren[2] = 1;
			}

			if (cutscene_timer == 463)
				force_siren[3] = 1;


			if (cutscene_timer == 641)
				force_siren[4] = 1;

			if (cutscene_timer == 644)
				force_siren[5] = 1;

			if (cutscene_timer == 647)
				force_siren[6] = 1;

			if (cutscene_timer == 650)
				force_siren[7] = 1;


			if (cutscene_timer == 510)
				MissionSay(23);

			if (cutscene_timer < 51)
				return;

			force_idle[1] = 0;
			break;

		case 29:
			if (gInGameCutsceneID == 1)
			{
				if (cutscene_timer == 6)
					PrepareXA();

				if (cutscene_timer == 180)
				{
					Start3DTrackingSound(-1, SOUND_BANK_MISSION,
						GetMissionSound(26), 
						(VECTOR*)car_data[2].hd.where.t,
						(LONGVECTOR3*)car_data[2].st.n.linearVelocity);
				}

				if (cutscene_timer < 641)
					force_siren[3] = 0;
				else
					force_siren[3] = 1;

				if (cutscene_timer == 910) //[A]
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, 1, 159291, -600, 733452, 10000, 3072);

				if (cutscene_timer == 915) //[A]
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, 2, 159291, -600, 733452, 10000, 4096);
			}
			break;
		case 33:
			if (gInGameCutsceneID != 1)
				return;

			if (cutscene_timer == 6)
				PrepareXA();

			if (cutscene_timer == 880)
				Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 4, car_data[4].hd.where.t[0], -car_data[4].hd.where.t[1], car_data[4].hd.where.t[2], 2500, 3072);

			if (cutscene_timer == 900)
				SetEnvSndVol(rio_alarm, 3000);

			if (cutscene_timer == 920)
				Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 4, car_data[3].hd.where.t[0], -car_data[3].hd.where.t[1], car_data[3].hd.where.t[2], 2500, 3072);

			//force_idle[1] = 0;
			break;
		case 36:
			force_siren[1] = 1;

			if (cutscene_timer == 7)
				force_siren[2] = 1;

			force_idle[1] = 0;
			force_idle[2] = 0;
			break;
		case 37:
			if (cutscene_timer == 375)
				Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 4, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], -2500, 3072);
			break;
		case 41: // [A] Red River
			if (gInGameCutsceneID == 0)
			{
				if (cutscene_timer == 345)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 4, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], -2500, 3072);
			}
			break;
		case 44: // [A] Damage Control
			if (gInGameCutsceneID == 0)
			{
				if (cutscene_timer == 1)
				{
					TriggerEvent(12);
					TriggerEvent(13);
					TriggerEvent(14);
					TriggerEvent(15);
				}

				if (cutscene_timer == 110)
				{
					TriggerEvent(11);
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(34), -115450, -276, 314907, -1000, 0x1000);
				}

				if (cutscene_timer == 170)
				{
					TriggerEvent(10);
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(34), -115450, -250, 319031, -1000, 0x1000);
				}

				// Event 15
				if (cutscene_timer == 15 || cutscene_timer == 45 || cutscene_timer == 75 || cutscene_timer == 85 || cutscene_timer == 135 || cutscene_timer == 165
					|| cutscene_timer == 195 || cutscene_timer == 225 || cutscene_timer == 255 || cutscene_timer == 285 || cutscene_timer == 315 || cutscene_timer == 345 
					|| cutscene_timer == 375 || cutscene_timer == 405 || cutscene_timer == 435)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -274, 298513, -1500, 4096);

				// Event 14
				if (cutscene_timer == 10 || cutscene_timer == 40 || cutscene_timer == 70 || cutscene_timer == 80 || cutscene_timer == 130 || cutscene_timer == 160
					|| cutscene_timer == 190 || cutscene_timer == 220 || cutscene_timer == 250 || cutscene_timer == 280 || cutscene_timer == 310 || cutscene_timer == 340 
					|| cutscene_timer == 370 || cutscene_timer == 400 || cutscene_timer == 430)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -250, 302627, -1500, 4096);

				// Event 13
				if (cutscene_timer == 5 || cutscene_timer == 35 || cutscene_timer == 65 || cutscene_timer == 95 || cutscene_timer == 125 || cutscene_timer == 155
					|| cutscene_timer == 185 || cutscene_timer == 215 || cutscene_timer == 245 || cutscene_timer == 275 || cutscene_timer == 305 || cutscene_timer == 335 
					|| cutscene_timer == 365 || cutscene_timer == 395 || cutscene_timer == 425)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -275, 306713, -1500, 4096);

				// Event 12
				if (cutscene_timer == 0 || cutscene_timer == 30 || cutscene_timer == 60 || cutscene_timer == 90 || cutscene_timer == 120 || cutscene_timer == 150
					|| cutscene_timer == 180 || cutscene_timer == 210 || cutscene_timer == 240 || cutscene_timer == 270 || cutscene_timer == 300 || cutscene_timer == 330 
					|| cutscene_timer == 360 || cutscene_timer == 390 || cutscene_timer == 420)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -250, 310882, -1500, 4096);

				// Event 11
				if (cutscene_timer == 145 || cutscene_timer == 175 || cutscene_timer == 205 || cutscene_timer == 235 || cutscene_timer == 265 || cutscene_timer == 295
					|| cutscene_timer == 325 || cutscene_timer == 355 || cutscene_timer == 385 || cutscene_timer == 415)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -276, 314907, -1500, 4096);

				// Event 10
				if (cutscene_timer == 200 || cutscene_timer == 230 || cutscene_timer == 260 || cutscene_timer == 290 || cutscene_timer == 320 || cutscene_timer == 350
					|| cutscene_timer == 380 || cutscene_timer == 410)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -250, 319031, -1500, 4096);
			}

			if (gInGameCutsceneID == 1)
			{
				// Event 15
				if (cutscene_timer == 25 || cutscene_timer == 55 || cutscene_timer == 85 || cutscene_timer == 115 || cutscene_timer == 145 || cutscene_timer == 175 
					|| cutscene_timer == 205 || cutscene_timer == 235 || cutscene_timer == 265 || cutscene_timer == 295 || cutscene_timer == 325 || cutscene_timer == 355
					|| cutscene_timer == 385 || cutscene_timer == 415 || cutscene_timer == 445)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -274, 298513, -1500, 4096);

				// Event 14
				if (cutscene_timer == 20 || cutscene_timer == 50 || cutscene_timer == 80 || cutscene_timer == 110 || cutscene_timer == 140 || cutscene_timer == 170 
					|| cutscene_timer == 200 || cutscene_timer == 230 || cutscene_timer == 260 || cutscene_timer == 290 || cutscene_timer == 320 || cutscene_timer == 350
					|| cutscene_timer == 380 || cutscene_timer == 410 || cutscene_timer == 440)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -250, 302627, -1500, 4096);

				// Event 13
				if (cutscene_timer == 15 || cutscene_timer == 45 || cutscene_timer == 75 || cutscene_timer == 105 || cutscene_timer == 135 || cutscene_timer == 165 
					|| cutscene_timer == 195 || cutscene_timer == 225 || cutscene_timer == 255 || cutscene_timer == 285 || cutscene_timer == 315 || cutscene_timer == 345
					|| cutscene_timer == 375 || cutscene_timer == 405 || cutscene_timer == 435)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -275, 306713, -1500, 4096);

				// Event 12
				if (cutscene_timer == 10 || cutscene_timer == 40 || cutscene_timer == 70 || cutscene_timer == 100 || cutscene_timer == 130 || cutscene_timer == 160 
					|| cutscene_timer == 190 || cutscene_timer == 220 || cutscene_timer == 250 || cutscene_timer == 280 || cutscene_timer == 310 || cutscene_timer == 340
					|| cutscene_timer == 370 || cutscene_timer == 400 || cutscene_timer == 430)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -250, 310882, -1500, 4096);

				// Event 11
				if (cutscene_timer == 5 || cutscene_timer == 35 || cutscene_timer == 65 || cutscene_timer == 95 || cutscene_timer == 125 || cutscene_timer == 155 
					|| cutscene_timer == 185 || cutscene_timer == 215 || cutscene_timer == 245 || cutscene_timer == 275 || cutscene_timer == 305 || cutscene_timer == 335
					|| cutscene_timer == 365 || cutscene_timer == 395 || cutscene_timer == 425)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -276, 314907, -1500, 4096);

				// Event 10
				if (cutscene_timer == 0 || cutscene_timer == 30 || cutscene_timer == 60 || cutscene_timer == 90 || cutscene_timer == 120 || cutscene_timer == 150 
					|| cutscene_timer == 180 || cutscene_timer == 210 || cutscene_timer == 240 || cutscene_timer == 270 || cutscene_timer == 300 || cutscene_timer == 330
					|| cutscene_timer == 360 || cutscene_timer == 390 || cutscene_timer == 420)
					Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), -115450, -250, 319031, -1500, 4096);

				if (cutscene_timer == 190)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 4, car_data[5].hd.where.t[0], -car_data[5].hd.where.t[1], car_data[5].hd.where.t[2], 2500, 3072);

				if (cutscene_timer == 235)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 4, car_data[4].hd.where.t[0], -car_data[4].hd.where.t[1], car_data[4].hd.where.t[2], 2500, 3072);
			}
			break;
			case 45: // [A] Jones to the hospital
				if (cutscene_timer == 10)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 2, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], -500, 4068);

				if (cutscene_timer == 25)
					Start3DSoundVolPitch(-1, SOUND_BANK_TANNER, 3, car_data[1].hd.where.t[0], -car_data[1].hd.where.t[1], car_data[1].hd.where.t[2], -500, 4068);
				break;
	}
}

char es_mobile[1];
static int holdall;

// [D] [T]
void InitializeMissionSound(void)
{
	bodgevar = 0;
	holdall = -1;

	es_mobile[0] = -1;

	jericho_in_back = 0;

	if (GameLevel == 0)
	{
		es_mobile[0] = AddEnvSnd(3, 0, SOUND_BANK_ENVIRONMENT, 4, -10000, 0, 0, 0, 0);
	}
	else if (GameLevel == 1)
	{
		if (gCurrentMissionNumber - 15U < 2)
		{
			es_mobile[0] = AddEnvSnd(3, 0x20, SOUND_BANK_MISSION, GetMissionSound(14), 0, -10000, 0, 0, 0);
		}
		else if (gCurrentMissionNumber == 20)
		{
			jericho_in_back = 1;
		}
	}
	else if (GameLevel == 2)
	{
		if (gCurrentMissionNumber == 21)
		{
			rio_alarm = AddEnvSnd(3, 32, SOUND_BANK_MISSION, GetMissionSound(31), -10000, -70188, 273241, 0, 0);
		}
		else if (gCurrentMissionNumber == 22)
		{
			es_mobile[0] = AddEnvSnd(3, 0, SOUND_BANK_MISSION, 0, -10000, 0, 0, 0, 0);
		}
		else if (gCurrentMissionNumber == 24)
		{
			AddEnvSnd(3, 0x20, SOUND_BANK_MISSION, GetMissionSound(31), 3000, -37000, 270500, 0, 0);
		}
		else if (gCurrentMissionNumber == 25)
		{
			AddEnvSnd(3, 0x20, SOUND_BANK_MISSION, GetMissionSound(31), 3000, 152798, 40395, 0, 0);
		}
		else if (gCurrentMissionNumber - 54U < 2) // sounds for vegas train in take a ride
		{
			es_mobile[0] = AddEnvSnd(3, 0, SOUND_BANK_MISSION, 2, -10000, 0, 0, 0, 0);
		}
	}
	else if (GameLevel == 3)
	{
		if (gCurrentMissionNumber == 32)
		{
			rio_alarm = AddEnvSnd(3, 32, SOUND_BANK_MISSION, GetMissionSound(31), -10000, -123328, -254720, 0, 0);
		}
		else if (gCurrentMissionNumber == 33)
		{
			rio_alarm = AddEnvSnd(3, 32, SOUND_BANK_MISSION, GetMissionSound(31), -10000, -203250, 339500, 0, 0);
		}
		else if (gCurrentMissionNumber == 35)
		{
			es_mobile[0] = AddEnvSnd(3, 32, SOUND_BANK_MISSION, GetMissionSound(36), -10000, 0, 0, 0, 0);
		}
		else if (gCurrentMissionNumber == 40)
		{
			holdall = Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(39), 0, 0, 0, -10000, 4096);
			LockChannel(holdall);
		}
		else if (gCurrentMissionNumber == 46)
		{
			jericho_in_back = 1;
		}
	}
}

// [D] [T]
void DoMissionSound(void)
{
	int chan;
	LONGVECTOR4 V;
	VECTOR* P;
	int i;
	static int channel = 0;

	switch (gCurrentMissionNumber)
	{
		case 3: // [A] Jones speech
			if (bodgevar == 0 && TargetComplete(&MissionTargets[2], 0))
			{
				channel = GetFreeChannel();

				StartSound(channel, SOUND_BANK_MISSION, 8, 1000, 4096);

				bodgevar = 1;
			}
			else if (bodgevar == 1 && (MainPlayer.playerType == PLAYER_TYPE_PEDESTRIAN) && TargetDistance(&MissionTargets[3], 0) < 4000)
			{
				channel = GetFreeChannel();

				Start3DTrackingSound(channel, SOUND_BANK_MISSION, 7, (VECTOR*)car_data[0].hd.where.t, (LONGVECTOR3*)car_data[0].st.n.linearVelocity);
				SetChannelVolume(channel, 7000, 10000);
				bodgevar = 2;
			}
			break;
		case 11:
		case 12:
		case 13:
		case 20:
			if (bodgevar == 1)
			{
				channel = GetFreeChannel();
				
				Start3DSoundVolPitch(channel, SOUND_BANK_MISSION, GetMissionSound(11), pos[0], pos[1], pos[2], -1000, 0x1000);
				bodgevar = 2;
			}
			else if (bodgevar == 3)
			{
				if (channel > -1)
					StopChannel(channel);

				bodgevar = 4;
			}
			break;
		case 21:
			if (bodgevar == 1)
			{
				channel = GetFreeChannel();

				Start3DSoundVolPitch(channel, SOUND_BANK_MISSION, GetMissionSound(11), pos[0], pos[1], pos[2], -1000, 4096);
				bodgevar = 2;
			}
			else if (bodgevar == 3)
			{
				if (channel > -1)
					StopChannel(channel);

				bodgevar = 4;
			}
			break;
		case 22:
			if (bodgevar == 1)
			{
				channel = GetFreeChannel();

				Start3DSoundVolPitch(channel, SOUND_BANK_MISSION, 1, pos[0], pos[1], pos[2], -1000, 4096);
				bodgevar = 2;
			}
			else if (bodgevar == 3)
			{
				if (channel > -1)
					StopChannel(channel);

				bodgevar = 4;
			}
			break;
		case 23:
			if (holdall == -1)
			{
				for (i = 0; i < 16; i++)
				{
					if (MissionTargets[i].type == Target_Car)
					{
						holdall = MissionTargets[i].s.car.slot;
						break;
					}
				}
			}
			else
			{
				// car bomb timer
				int carId = MainPlayer.playerCarId;

				if (carId == holdall)
				{
					if ((Mission.timer[0].count != 0) && (Mission.timer[0].count == (Mission.timer[0].count / 3000) * 3000))
					{
						chan = GetFreeChannel();

						StartSound(chan, SOUND_BANK_MISSION, GetMissionSound(20), -1500, 4096);
						SetChannelPosition3(chan, 
							(VECTOR*)car_data[carId].hd.where.t, 
							(LONGVECTOR3*)car_data[carId].st.n.linearVelocity, 
							-1500, 4096 - Mission.timer[0].count / 750, 0);
					}
				}
			}
			break;
		case 25:
			if (bodgevar == 1)
			{
				channel = GetFreeChannel();

				Start3DSoundVolPitch(channel, SOUND_BANK_MISSION, GetMissionSound(11), pos[0], pos[1], pos[2], -1000, 0x1000);
				holdall++;
				bodgevar = 2;
			}
			else if (bodgevar == 3)
			{
				if (channel > -1)
					StopChannel(channel);

				bodgevar = 4;
			}
			break;
		case 28: // [A] Steal the keys
			if (bodgevar == 0 && TargetComplete(&MissionTargets[2], 0))
			{
				channel = GetFreeChannel();

				StartSound(channel, SOUND_BANK_MISSION, 0, -1000, 4096);

				bodgevar = 1;
			}
			break;
		case 29:
			break;	
		case 30:
		{
			VECTOR Q[3] = {
				{-12283,-275,841243},
				{-13482,-250,841184},
				{-14380,-276,840579},
			};

			if (bodgevar > 24 && bodgevar < 28)
			{
				P = &Q[bodgevar - 25];

				Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(34), P->vx, P->vy, P->vz, -1000, 0x1000);

				bodgevar += 4;
			}
			else if (bodgevar >= 29)
			{
				// bomb ticks
				for (i = 0; i < 3; i++)
				{
					if ((bodgevar - 29) >= i)
					{
						P = &Q[i];

						if ((Mission.timer[0].count / 3000) * 3000 == Mission.timer[0].count - (300 + 500 * i))
						{
							Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), P->vx, P->vy, P->vz, -1500, 4096 - Mission.timer[0].count / 750);
						}
					}
				}
			}
			break;
		}
		case 32:
			if (holdall == -1)
			{
				holdall = 0;
			}
			else
			{
				if (bodgevar == 1)
				{
					channel = GetFreeChannel();
					Start3DSoundVolPitch(channel, SOUND_BANK_MISSION, GetMissionSound(11), pos[0], pos[1], pos[2], -1000, 0x1000);
					bodgevar = 2;
				}
				else if (bodgevar == 3)
				{
					if (channel > -1)
						StopChannel(channel);

					if (++holdall == 2)
						SetEnvSndVol(rio_alarm, 3000);

					bodgevar = 4;
				}
			}
			break;
		case 33:
			if (bodgevar == 0 && TargetDistance(&MissionTargets[0], 0) < 500 && (MainPlayer.playerType == PLAYER_TYPE_PEDESTRIAN)) // [A] Tanner tell the limo driver to step out
			{
				channel = GetFreeChannel();

				StartSound(channel, SOUND_BANK_MISSION, 1, 1000, 4096);
				bodgevar = 1;
			}

			if (holdall == -1)
			{
				StartSound(2, SOUND_BANK_VOICES, 0, -10000, 0x81);
				holdall = 0;
			}
			break;
		case 35:
		{
			VECTOR Q[3] = {
				{201520, -177, 385248},
				{201392, -177, 389200},
				{199376, -177, 389200}
			};

			if (bodgevar > 0 && bodgevar < 4)
			{
				// make click sound
				P = &Q[bodgevar - 1];

				Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(34), P->vx, P->vy, P->vz, -1000, 4096);

				bodgevar += 4;
			}
			else if (bodgevar >= 5)
			{
				// bomb ticks
				for (i = 0; i < 3; i++)
				{
					if ((bodgevar - 5) >= i)
					{
						P = &Q[i];

						if ((Mission.timer[0].count / 3000) * 3000 == Mission.timer[0].count - (300 + 500 * i))
						{
							Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), P->vx, P->vy, P->vz, -1500, 4096 - Mission.timer[0].count / 750);
						}
					}
				}
			}
			break;
		}
		case 39:
			if (bodgevar == 0 && TargetComplete(&MissionTargets[3], 0)) // [A] Jericho tell player to move it
			{
				channel = GetFreeChannel();

				StartSound(channel, SOUND_BANK_MISSION, 3, 3000, 4096);

				bodgevar = 1;
			}
			if (holdall == -1)
			{
				for (i = 0; i < 16; i++)
				{
					if (MissionTargets[i].type == Target_Car)
					{
						if (holdall == -1)
						{
							holdall = 20;
						}
						else if (holdall == 20)
						{
							holdall = MissionTargets[i].s.car.slot;
						}
					}
				}
			}
			else if (MainPlayer.playerCarId == holdall)
			{
				jericho_in_back = 1;
			}
			break;
		case 40:
			if (bodgevar == 0)
			{
				if (holdall != -1)
				{
					StopChannel(holdall);
					UnlockChannel(holdall);
					holdall = -1;
				}
			}
			else
			{
				int dx, dz;
				int* C = (int*)bodgevar; // Ahhh, Reflections...	// LONGVECTOR3

				dx = C[0] - car_data[MainPlayer.playerCarId].hd.where.t[0];
				dz = C[2] - car_data[MainPlayer.playerCarId].hd.where.t[2];

				if (ABS(dx) < 32768 && ABS(dz) < 32768)
				{
					V[0] = pos[0] - C[0];
					V[1] = pos[1] - C[1];
					V[2] = pos[2] - C[2];

					SetChannelPosition3(holdall, (VECTOR*)C, (LONGVECTOR3*)V, 0, 4096, 0);

					pos[0] = C[0];
					pos[1] = C[1];
					pos[2] = C[2];
				}
			}
			break;
		case 44:
		{
			VECTOR Q[6] = {
				{-115450,-250,319031},
				{-115450,-276,314907},
				{-115450,-250,310882},
				{-115450,-275,306713},
				{-115450,-250,302627},
				{-115450,-274,298513},
			};

			// bomb ticks
			for (i = 0; i < 6; i++)
			{
				if ((bodgevar - 1) >= i && TargetActive(&MissionTargets[0], 0) && TargetDistance(&MissionTargets[0], 0) < 22000)
				{
					P = &Q[i];

					if ((Mission.timer[0].count / 3000) * 3000 == Mission.timer[0].count - (300 + 500 * i))
						Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, GetMissionSound(20), P->vx, P->vy, P->vz, -1500, 4096 - Mission.timer[0].count / 750);
				}
			}

		break;
		}
		case 52:	// Havana sounds
		case 53:
			if (bodgevar > 0 && bodgevar <= 2)
			{
				// garage door sound or elevator
				if(channel == -1)
				{
					channel = GetFreeChannel();
					Start3DSoundVolPitch(channel, SOUND_BANK_MISSION, 2 - bodgevar, pos[0], pos[1], pos[2], -1000, 4096);
				}
				else
					SetChannelPosition3(channel, (VECTOR*)pos, NULL, -1000, 4096, 0 );
			}
			else if (bodgevar == 3)
			{
				if (channel > -1)
					StopChannel(channel);
				channel = -1;

				bodgevar = 4;
			}
			break;

		case 54:	// Vegas sounds
		case 55:
			if (bodgevar == 1)
			{
				channel = GetFreeChannel();
				Start3DSoundVolPitch(channel, SOUND_BANK_MISSION, 1, pos[0], pos[1], pos[2], -1000, 4096);
				bodgevar = 2;
			}
			else if (bodgevar == 3)
			{
				if (channel > -1)
					StopChannel(channel);

				bodgevar = 4;
			}
			else if (bodgevar == 5)
			{
				// Vegas special garage door
				Start3DSoundVolPitch(-1, SOUND_BANK_MISSION, 0, -157800, -250, 643700, -1000, 4096);
				bodgevar = 6;
			}
			// Rio sounds
		case 56:
		case 57:
			if (bodgevar == 1)
			{
				channel = GetFreeChannel();
				Start3DSoundVolPitch(channel, SOUND_BANK_MISSION, 0, pos[0], pos[1], pos[2], -1000, 4096);
				bodgevar = 2;
			}
			else if (bodgevar == 3)
			{
				if (channel > -1)
					StopChannel(channel);

				bodgevar = 4;
			}
			break;
	}

	if (MissionHeader->type & 4)
	{
		if (g321GoDelay == 1 || g321GoDelay == 32 || g321GoDelay == 64)
		{
			channel = GetFreeChannel();

			StartSound(channel, SOUND_BANK_MISSION, 0, -1000, 4096);
		}
		else if (g321GoDelay == 95)
			StartSound(channel, SOUND_BANK_MISSION, 1, -1000, 4096);
	}
}

// [D] [T]
void SetMSoundVar(intptr_t var, VECTOR* V)
{
	if (V)
	{
		pos[0] = V->vx;
		pos[1] = -V->vy;
		pos[2] = V->vz;
	}

	bodgevar = var;
}

// [D] [T]
char SilenceThisCar(int car)
{
	if (gInGameCutsceneActive == 0)
	{
		// a "player" car with no controller is a parked car
		if (car_data[car].controlType == CONTROL_TYPE_PLAYER && *car_data[car].ai.padid < 0 && gInGameChaseActive == 0)
			return 1;

		return car_data[car].controlType == CONTROL_TYPE_CUTSCENE && car_data[car].ai.c.ctrlState == CIV_AI_CTRL_EMPTY;
	}

	switch (gCurrentMissionNumber)
	{
		case 1:
		case 14:
		case 17:
			if (gInGameCutsceneID != 0)
				return 0;

				return 1;

			break;
		case 2:
			if (gInGameCutsceneID != 1)
				return 0;

			if (car == 2 && cutscene_timer < 200)
				return 1;

			if (car != 1)
				return 0;

			if (car == 1 && cutscene_timer < 35 || cutscene_timer > 210)
				return 1;

		case 3:
			if (car == 2)
				return 1;

			return 0;
		case 25:
			if (gInGameCutsceneID != 0)
				return 0;

			if (car == 2)
				return 1;

			return 1;
		case 6:
			if (gInGameCutsceneID == 0)
			{
				if (car - 2U < 2)
					return 1;
			}
			else
			{
				if (gInGameCutsceneID != 1)
					return 0;

				if (cutscene_timer < 253)
					return 1;
			}

			return 0;
		case 7:
		case 21:
		case 28:
		case 30:
		case 31:
			if (gInGameCutsceneID != 0)
				return 0;

			return 1;
		case 10:
			if (gInGameCutsceneID != 0)
				return 0;

			if (car == 3)
				return 1;

			return 0;

		case 12:
			if (gInGameCutsceneID != 1)
				return 1;

		case 16:
			if (gInGameCutsceneID != 0)
				return 0;

			return 1;

		case 19:
			if (gInGameCutsceneID == 0 && car != 1)
				return 1;

			break;
		case 18:
			if (gInGameCutsceneID == 0 && car != 1 && cutscene_timer <= 206)
				return 1;

			if (gInGameCutsceneID == 1 && car > 2)
				return 1;

			if (car == 1)
			{
				if (cutscene_timer >= 471)
					return 1;

				return 0;
			}

			break;
		case 23:
			if (gInGameCutsceneID != 0)
				return 0;

			if (cutscene_timer < 160)
				return 1;

			if (car != 1)
				return 0;

			if (cutscene_timer >= 416)
				return 1;

			return 0;

		case 24:
			if (gInGameCutsceneID != 0)
				return 0;

			if (gInGameCutsceneID == 0)
			{
				if (car - 1U > 2)
					return 1;

				// Make car in car bomb getaway damaged in cutscnee. Done this way since there is no cutscene flag for such a thing.
				car_data[8].totalDamage = 65535;
				car_data[8].ap.damage[0] = 4095;
				car_data[8].ap.damage[1] = 4095;
				car_data[8].ap.damage[2] = 4095;
				car_data[8].ap.damage[3] = 4095;
				car_data[8].ap.damage[4] = 4095;
				car_data[8].ap.damage[5] = 4095;
				car_data[8].ap.needsDenting = 1;
			}

		case 27:
			if (gInGameCutsceneID != 0)
				return 0;

			if (car - 6U < 2)
				return 1;

			if (car - 2U > 1)
				return 0;

			if (cutscene_timer >= 681)
				return 1;

			return 0;
		case 29:
			if (gInGameCutsceneID == 0)
				return 1;

			if (gInGameCutsceneID == 1)
			{
				if (car > 3)
					return 1;

				return 0;
			}
			break;
		case 33:
			if (gInGameCutsceneID == 1)
			{
				if (car == 4 && cutscene_timer < 880)
					return 1;

				if (car == 3 && cutscene_timer < 920)
					return 1;

				return 0;
			}
			break;
		case 37:
			if (cutscene_timer < 377)
				return 1;
			
			return 0;
			break;
		case 38:
			if (gInGameCutsceneID == 0)
			{
				if (car - 2U < 2)
					return 1;

				return 0;
			}

			break;
		case 34:
		case 35:
		case 39:
			if (gInGameCutsceneID == 0)
				return 1;

		case 41: // [A] Red River
			if (gInGameCutsceneID != 0)
				return 0;

			if (gInGameCutsceneID == 0 && car == 1 && cutscene_timer <= 345)
				return 1;

			if (car != 1)
				return 1;

			return 0;

		case 42: // [A] Chauffer the wise guys
			if (gInGameCutsceneID != 1)
				return 1;

		case 44: // [A] Damage Control
			if (gInGameCutsceneID == 0)
				return 1;

			if (gInGameCutsceneID == 1)
			{
				if (car == 4 && cutscene_timer < 235)
					return 1;

				if (car == 5 && cutscene_timer < 190)
					return 1;

				return 0;
			}
	}

	return 0;
}


// [D] [T]
void AdjustPlayerCarVolume(void)
{
	if (gInGameCutsceneID != 0)
		return;

	if (gCurrentMissionNumber == 3 || gCurrentMissionNumber == 5 || gCurrentMissionNumber == 27)
	{
		MainPlayer.revsvol = -6750;
		MainPlayer.idlevol = -10000;
	}
	else
	{
		MainPlayer.revsvol = -10000;
		MainPlayer.idlevol = -8000;
	}
}





