#include "driver2.h"
#include "dr2roads.h"

#include "system.h"
#include "map.h"
#include "event.h"
#include "convert.h"
#include "mission.h"
#include "handling.h"
#include "main.h"
#include "ASM/d2mapasm.h"

sdPlane default_plane = { SURF_CONCRETE, 0, 0, 0, 2048 };

sdPlane sea_plane = { SURF_DEEPWATER, 0, 16384, 0, 2048 }; // a default surface if FindSurfaceD2 fails

sdPlane* GetSeaPlane()
{
#ifdef DEBUG_OPTIONS
	return playerghost ? &default_plane : &sea_plane;
#else
	return &sea_plane;
#endif
}

ROAD_MAP_LUMP_DATA roadMapLumpData;
short* RoadMapDataRegions[4];

int NumTempJunctions = 0;
int NumDriver2Junctions = 0;
DRIVER2_JUNCTION *Driver2JunctionsPtr = NULL;
u_int* Driver2TempJunctionsPtr = NULL;

DRIVER2_CURVE *Driver2CurvesPtr = NULL;
int NumDriver2Curves = 0;

int NumDriver2Straights = 0;
DRIVER2_STRAIGHT *Driver2StraightsPtr = NULL;

int gDisableChicagoBridges = 0;

const short ChicagoBridgeRoads1[] = {
	434,
	433,
	65,
	64,
	63,
	62,
	457,
	458,
	-1,
};

const short ChicagoBridgeRoads2[] = {
	336,
	319,
	284,
	260,
	254,
	222,
	-1,
};

const short ChicagoBridgeRoads3[] = {
	562,
	570,
	582,
	586,
	597,
	600,
	622,
	623,
	-1,
};

const short ChicagoStraights1[] = {
	61,
	297,
	488,
	489,
	516,
	771,
	777,
	778,
	-1,
};  

const short HavanaStraights1[] = {
	13,
	351,
	352,
	379,

	// Ferry straights and Fort straights
	14,
	183,
	194,
	472,
	592,

	// Thin Havana roads. No parking.
	170,
	171,
	172,
	375,
	380,

	// Broken Havana Striaghts
	593,
	594,
	595,
	596,
	597,
	598,
	599,
	600,
	601,
	602,
	603,
	-1,
};

const short HavanaCurves1[] = {
	16416,
	16417,
	16418,
	16419,

	// Ferry curve and Fort curve
	16492,
	16502,
	-1,
};

const short HavanaJunctions1[] = {
	8199,
	8227,
	8233,
	8273,
	8342,
	8412,
	8456,
	8491,
	8493,
	8496,
	8498,

	// Junction connected to broken straights
	8460,
	-1,
};

const short VegasStraights1[] = {
	463,
	466,
	467,
	471,
	472,
	477,
	485,
	486,
	509, // Fix striaght with wrong direction flagged.
	-1,
};

const short VegasCurves1[] = {
	// [A] Remove Parking on Ghost Town cruves.
	16443,
	16444,

	16510,
	16511,
	16512,
	16513,
	16514,
	16519,

	// [A] Fixes broken curve in Lakeside
	16525,
	16530,
	-1,
};

const short VegasJunctions1[] = { 
	8317,
	8320,
	8329,
	8337,
	8341,
	8343,
	8344,
	8348,
	8349,
	8350,
	8351,
	8352,
	8353,
	8354,
	8356,
	8357,
	8366,
	8367,
	8369,
	8370,
	8371,
	8372,
	-1,
};

const short VegasJunctions2[] = {
	8295,
	8296,
	8301,
	8302,
	8303,
	8305,
	8306,
	8307,
	8308,
	8310,
	8313,
	8314,
	8315,
	8321,
	8322,
	8323,
	8324,
	8330,
	8331,
	8332,
	8339,
	-1,
};

const short VegasJunctions3[] = {
	8263,
	8362,
	8363,
	8364,
	8365,
	-1,
};

const short VegasJunctions4[] = {
	8216,
	8217,
	8218,
	8219,
	8220,
	8221,
	8222,
	8230,
	8231,
	8232,
	8233,
	8234,
	8235,
	8236,
	8237,
	8251,
	8265,
	8266,
	8274,
	8275,
	8276,
	8277,
	8278,
	8279,
	8280,
	8282,
	8293,
	8311,
	8312,
	-1,
};

const short VegasJunctions5[] = {
	8210,
	8226,
	8227,
	8228,
	8229,
	8240,
	8241,
	8242,
	8243,
	8258,
	8260,
	-1,
};

const short RioStraights1[] = {
	271,
	294,
	295,
	506,
	507,
	516,
	535,
	643,
	644,
	645,
	646,

	// Obelisk straights
	20,
	21,

	// Thin Urca straights
	285,
	286,
	514,

	// [A] Fix broken straights at Mountain Pass under pass
	462,
	651,
	652,

	// [A] Fix broken straight at Mountain Pass
	654,
	-1,
};

const short RioCurves1[] = {
	16399,
	16451,
	16452,
	16453,
	16527,
	16528,
	16529,
	-1,
};

// [A] Chicago roads
const short* ChicagoBridgeRoads[] = {
	// Goose island
	ChicagoBridgeRoads1,

	// Downtown
	ChicagoBridgeRoads2,

	// Downtown 2
	ChicagoBridgeRoads3,
};

const short* ChicagoStraights[] = {
	ChicagoStraights1,
};

const short* HavanaStraights[] = {
	HavanaStraights1,
};

const short* HavanaCurves[] = {
	HavanaCurves1,
};

const short* HavanaJunctions[] = {
	HavanaJunctions1,
};

const short* VegasStraights[] = {
	VegasStraights1,
};

const short* VegasCurves[] = {
	VegasCurves1,
};

const short* VegasJunctions[] = {
	// Downtown
	VegasJunctions1,
	
	// North Vegas
	VegasJunctions2,

	// Upper Strip
	VegasJunctions3,

	// Mid Strip
	VegasJunctions4,

	// Lower Strip
	VegasJunctions5,
};

const short* RioStraights[] = {
	RioStraights1,
};

const short* RioCurves[] = {
	RioCurves1,
};

// [A] custom function for working with roads in very optimized way
int GetSurfaceRoadInfo(DRIVER2_ROAD_INFO* outRoadInfo, int surfId)
{
	DRIVER2_CURVE* curve;
	DRIVER2_STRAIGHT* straight;
	DRIVER2_JUNCTION* junction;

	ClearMem((char*)outRoadInfo, sizeof(DRIVER2_ROAD_INFO));
	outRoadInfo->surfId = surfId;

	if(IS_CURVED_SURFACE(surfId))
	{
		outRoadInfo->curve = curve = GET_CURVE(surfId);
		outRoadInfo->ConnectIdx = curve->ConnectIdx;
		outRoadInfo->NumLanes = curve->NumLanes;
		outRoadInfo->LaneDirs = curve->LaneDirs;
		outRoadInfo->AILanes = curve->AILanes;
		return 1;
	}
	else if (IS_STRAIGHT_SURFACE(surfId))
	{
		outRoadInfo->straight = straight = GET_STRAIGHT(surfId);
		outRoadInfo->ConnectIdx = straight->ConnectIdx;
		outRoadInfo->NumLanes = straight->NumLanes;
		outRoadInfo->LaneDirs = straight->LaneDirs;
		outRoadInfo->LaneFlip = straight->LaneFlip;
		outRoadInfo->AILanes = straight->AILanes;
		return 1;
	}
	else if (IS_JUNCTION_SURFACE(surfId))
	{
		junction = GET_JUNCTION(surfId);
		outRoadInfo->ConnectIdx = junction->ExitIdx;
	}

	return 0;
}

// [A]
int GetLaneByPositionOnRoad(DRIVER2_ROAD_INFO* roadInfo, VECTOR* pos)
{
	int dx, dz, lane;
	int lane_count;

	lane_count = ROAD_WIDTH_IN_LANES(roadInfo);
	lane = -1;

	if (roadInfo->straight)
	{
		dx = pos->vx - roadInfo->straight->Midx;
		dz = pos->vz - roadInfo->straight->Midz;

		lane = ROAD_LANES_COUNT(roadInfo) - (FIXEDH(dx * RCOS(roadInfo->straight->angle) -
													dz * RSIN(roadInfo->straight->angle)) + 512 >> 9);

		if (lane < 0)
			lane = 0;

		if (lane_count <= lane)
			lane = lane_count - 1;
	}
	else if(roadInfo->curve)
	{
		dx = pos->vx - roadInfo->curve->Midx;
		dz = pos->vz - roadInfo->curve->Midz;

		lane = (SquareRoot0(dx * dx + dz * dz) >> 9) - roadInfo->curve->inside * 2;
	
		if (lane < 0)
			lane = 0;

		if (lane >= lane_count)
			lane = lane_count - 1;
	}

	return lane;
}

// [D] [T]
void ProcessStraightsDriver2Lump(char *lump_file, int lump_size)
{
	Getlong((char *)&NumDriver2Straights, lump_file);
	Driver2StraightsPtr = (DRIVER2_STRAIGHT *)(lump_file + 4);

	// [A] the old 'packing' byte comes straight from the lump, so clear it before use
	for (int s = 0; s < NumDriver2Straights; s++)
		Driver2StraightsPtr[s].LaneFlip = 0;

	// [A] patch Driver 2 roads
	if (GameLevel == 0)
	{
		DRIVER2_STRAIGHT* str;
		int grp, i, j;
		int numLanes;
		if (gDisableChicagoBridges)
		{
			for (grp = 0; grp < 3; grp++)
			{
				// don't activate those roads in Caine's Compound
				if (grp == 0 && gCurrentMissionNumber == 7)
					continue;

				i = 0;
				while (ChicagoBridgeRoads[grp][i] >= 0)
				{
					str = GET_STRAIGHT(ChicagoBridgeRoads[grp][i]);
					numLanes = ROAD_LANES_COUNT(str);

					for (j = 0; j < numLanes; j++)
					{
						if ((numLanes & 1) && j == numLanes / 2)
							continue;

						str->AILanes |= 1 << j;
					}
					i++;
				}
			}
		}
		for (grp = 0; grp < 1; grp++) // [A] always allow cars on bridges that don't raise
		{
			i = 0;
			while (ChicagoStraights[grp][i] >= 0)
			{
				str = GET_STRAIGHT(ChicagoStraights[grp][i]);
				numLanes = ROAD_LANES_COUNT(str);

				for (j = 0; j < numLanes; j++)
				{
					if ((numLanes & 1) && j == numLanes / 2)
						continue;

					str->AILanes |= 1 << j;
				}
				i++;
			}
		}
	}
	else if (GameLevel == 1)
	{
		DRIVER2_STRAIGHT* str;
		int grp, i, j;
		int numLanes;

		for (grp = 0; grp < 1; grp++)
		{

			i = 0;
			while (HavanaStraights[grp][i] >= 0)
			{
				str = GET_STRAIGHT(HavanaStraights[grp][i]);
				numLanes = ROAD_LANES_COUNT(str);

				for (j = 0; j < numLanes; j++)
				{
					if (HavanaStraights[grp][i] != 14 && HavanaStraights[grp][i] != 183 && HavanaStraights[grp][i] != 194 && HavanaStraights[grp][i] != 472 &&
						HavanaStraights[grp][i] != 592)
						str->AILanes |= 1 << j;

					if (HavanaStraights[grp][i] == 472 || HavanaStraights[grp][i] == 592)
						str->LaneDirs = 0x0;

					if (HavanaStraights[grp][i] == 183)
						str->AILanes = 0x1;

					if (HavanaStraights[grp][i] == 194)
						str->AILanes = 0x2;

					if (HavanaStraights[grp][i] - 170U > 3 && HavanaStraights[grp][i] != 375 && HavanaStraights[grp][i] != 380)
					{
						str->NumLanes |= 0x40;
						str->NumLanes |= 0x80;
					}
					else
						str->LaneDirs |= 0xFF;

					if (HavanaStraights[grp][i] == 593)
					{
						str->LaneDirs = 0x2;
						str->length = 18432;
						str->ConnectIdx[0] = 8460;
						str->ConnectIdx[1] = 8460;
						str->Midx = 281088;
					}

					if (HavanaStraights[grp][i] - 594U < 10)
					{
						str->AILanes = 0x0;
						str->NumLanes = 0x00;
						str->ConnectIdx[0] = -1;
						str->ConnectIdx[3] = -1;
					}
				}
				i++;
			}
		}		
	}
	else if (GameLevel == 2)
	{
#if ENABLE_GAME_FIXES
		DRIVER2_STRAIGHT* str;

		Driver2StraightsPtr[348].ConnectIdx[2] = 8244;
		Driver2StraightsPtr[348].ConnectIdx[3] = 351;
#endif

		int grp, i, j;
		int numLanes;

		for (grp = 0; grp < 1; grp++)
		{

			i = 0;
			while (VegasStraights[grp][i] >= 0)
			{
				str = GET_STRAIGHT(VegasStraights[grp][i]);
				numLanes = ROAD_LANES_COUNT(str);

				for (j = 0; j < numLanes; j++)
				{
					if (VegasStraights[grp][i] != 463 && VegasStraights[grp][i] != 467 && VegasStraights[grp][i] != 472 && VegasStraights[grp][i] != 486)
						str->NumLanes |= 0x40;
					else
						str->NumLanes |= 0x80;

					if (VegasStraights[grp][i] - 466U < 2 || VegasStraights[grp][i] == 477 || VegasStraights[grp][i] - 485U < 2)
						str->LaneDirs = ~str->LaneDirs;

					if (VegasStraights[grp][i] == 509)
						str->LaneDirs = 0x2;
				}
				i++;
			}
		}
	}
	else
	{
		DRIVER2_STRAIGHT* str;
		int grp, i, j;
		int numLanes;
		int d;

		for (grp = 0; grp < 1; grp++)
		{

			i = 0;
			while (RioStraights[grp][i] >= 0)
			{
				str = GET_STRAIGHT(RioStraights[grp][i]);
				numLanes = ROAD_LANES_COUNT(str);

				for (j = 0; j < numLanes; j++)
				{
					if (RioStraights[grp][i] != 21 && RioStraights[grp][i] != 285 && RioStraights[grp][i] != 286 && RioStraights[grp][i] != 514)
						str->AILanes |= 1 << j;

					if (RioStraights[grp][i] == 654)
						str->LaneDirs = 0x1;

					if (RioStraights[grp][i] - 285U < 2 || RioStraights[grp][i] == 514)
						str->NumLanes |= 0x40;

					if (RioStraights[grp][i] == 20)
						str->AILanes = 0x2;

					if (RioStraights[grp][i] == 21)
					{
						str->AILanes = 0x1;
						str->NumLanes |= 0x40;
						str->NumLanes |= 0x80;
					}

					if (RioStraights[grp][i] == 462 || RioStraights[grp][i] - 651U < 2)
						str->LaneFlip = 1 << 2;   // slot index 2 = "lane 3" on the overlay; slot 3 ("lane 4") untouched
				}
				i++;
			}
		}
	}
}

// [D] [T]
void ProcessCurvesDriver2Lump(char *lump_file, int lump_size)
{
	Getlong((char *)&NumDriver2Curves, lump_file);
	Driver2CurvesPtr = (DRIVER2_CURVE *)(lump_file + 4);

	if (GameLevel == 1)
	{
		DRIVER2_CURVE* crv;
		int grp, i, j;
		int numLanes;
		for (grp = 0; grp < 1; grp++)
		{
			i = 0;
			while (HavanaCurves[grp][i] >= 0)
			{
				crv = GET_CURVE(HavanaCurves[grp][i]);
				numLanes = ROAD_LANES_COUNT(crv);

				for (j = 0; j < numLanes; j++)
				{
					crv->NumLanes |= 0x40;
					crv->NumLanes |= 0x80;

					if (HavanaCurves[grp][i] != 16492 && HavanaCurves[grp][i] != 16502)
						crv->AILanes |= 1 << j;

					if (HavanaCurves[grp][i] == 16492)
						crv->AILanes = 0x2;
				}
				i++;
			}
		}
	}
	else if (GameLevel == 2)
	{
		DRIVER2_CURVE* crv;
		int grp, i, j;
		int numLanes;
		for (grp = 0; grp < 1; grp++)
		{
			i = 0;
			while (VegasCurves[grp][i] >= 0)
			{
				crv = GET_CURVE(VegasCurves[grp][i]);
				numLanes = ROAD_LANES_COUNT(crv);

				for (j = 0; j < numLanes; j++)
				{
					if (VegasCurves[grp][i] - 16443U < 2)
					{
						crv->NumLanes &= ~(0x40 | 0x80);
					}

					if (VegasCurves[grp][i] - 16511U > 2 && VegasCurves[grp][i] != 16519)
						crv->LaneDirs = ~crv->LaneDirs;

					if (VegasCurves[grp][i] == 16513)
						crv->LaneDirs = 0x0;

					if (VegasCurves[grp][i] == 16530)
						crv->LaneDirs = 0x1;

					if (VegasCurves[grp][i] == 16513 || VegasCurves[grp][i] == 16525)
						crv->NumLanes |= 0x40;
					else if (VegasCurves[grp][i] - 16443U > 2)
						crv->NumLanes |= 0x80;
				}
				i++;
			}
		}
	}
	else if (GameLevel == 3)
	{
		DRIVER2_CURVE* crv;
		int grp, i, j;
		int numLanes;
		for (grp = 0; grp < 1; grp++)
		{
			i = 0;
			while (RioCurves[grp][i] >= 0)
			{
				crv = GET_CURVE(RioCurves[grp][i]);
				numLanes = ROAD_LANES_COUNT(crv);

				for (j = 0; j < numLanes; j++)
				{
					crv->AILanes |= 1 << j;
				}
				i++;
			}
		}
	}
}
    
// [D] [T]
void ProcessJunctionsDriver2Lump(char *lump_file, int lump_size, int fix)
{
	int loop;
	DRIVER2_JUNCTION *p;
	OLD_DRIVER2_JUNCTION *old;
	int i;

	Getlong((char *)&NumDriver2Junctions, lump_file);

	p = (DRIVER2_JUNCTION *)(lump_file + 4);
	Driver2JunctionsPtr = p;

	if (fix)	// this allows to load Alpha 1.6 LEV found in D2 demo
	{
		loop = 0;
		old = (OLD_DRIVER2_JUNCTION *)(lump_file + 4);

		for (loop = 0; loop < NumDriver2Junctions; loop++)
		{
			p->flags = old->flags;
			for (i = 0; i < 4; i++)
				p->ExitIdx[i] = old->ExitIdx[i];

			p++;
			old++;
		}
	}

	if (GameLevel == 1)
	{
		DRIVER2_JUNCTION* jnc;
		int grp, i, j;
		int numLanes;
		for (grp = 0; grp < 1; grp++)
		{
			i = 0;
			while (HavanaJunctions[grp][i] >= 0)
			{
				jnc = GET_JUNCTION(HavanaJunctions[grp][i]);

				if (HavanaJunctions[grp][i] != 8460)
					jnc->flags |= 0x1;
				else
					jnc->ExitIdx[3] = 593;

				i++;
			}
		}
	}
	else if (GameLevel == 2)
	{
		// [A] patch Vegas roads
		Driver2JunctionsPtr[8244 & 0x1fff].ExitIdx[1] = 348;
		Driver2JunctionsPtr[8244 & 0x1fff].ExitIdx[3] = 347;

		DRIVER2_JUNCTION* jnc;
		int grp, i, j;
		int numLanes;
		for (grp = 0; grp < 5; grp++)
		{
			i = 0;
			while (VegasJunctions[grp][i] >= 0)
			{
				jnc = GET_JUNCTION(VegasJunctions[grp][i]);

				jnc->flags |= 0x1;
				i++;
			}
		}
	}
}

// [D] [T]
int sdHeightOnPlane(VECTOR *pos, sdPlane *plane)
{
	int angle;
	int i, d;
	DRIVER2_CURVE *curve;
	int lx;
	int ly;

	if (plane)
	{
		d = plane->d;

		if ((d >> 1 ^ d) & 0x40000000) 
			return d ^ 0x40000000;

		if ((plane->surface & 0xE000) == 0x4000 && plane->b == 0)
		{
			// calculate curve point
			curve = &Driver2CurvesPtr[(plane->surface & 0x1fff) - 32];
			angle = ratan2(curve->Midz - pos->vz, curve->Midx - pos->vx);

			return ((curve->gradient * (angle + 2048 & 0xfff)) / ONE) - curve->height;
		}

		i = plane->b;

		if (i != 0)
		{
			if (i == 0x4000)
				return -d;

			lx = (int)plane->a * ((pos->vx - 512 & 0xffff) + 512);
			ly = (int)plane->c * ((pos->vz - 512 & 0xffff) + 512);

			return -d - (lx + ly) / i;
		}
	}

	return 0;
}

// [D] [T]
short* sdGetBSP(sdNode *node, XYPAIR *pos)
{
	int dot;

	while (node->value < 0) // & 0x80000000U)
	{
		dot = pos->y * RCOS(node->n.angle) - pos->x * RSIN(node->n.angle);

		if (dot < node->n.dist * 4096)
			node++;
		else
			node += node->n.offset;
	} 

	return (short *)node;
}

int sdLevel = 0; // pathfinding value

// [D] [T]
sdPlane* sdGetCell(VECTOR *pos)
{
	int nextLevel;
	sdPlane *plane;
	short *surface;
	short *BSPSurface;
	short *buffer;
	XYPAIR cell;
	XYPAIR cellPos;

#ifndef PSX
	if (gDemoLevel)
		return sdGetCell_alpha16(pos);
#endif

	sdLevel = 0;

	cellPos.x = pos->vx - 512;
	cellPos.y = pos->vz - 512;

	cell.x = cellPos.x & 1023;
	cell.y = cellPos.y & 1023;

	buffer = RoadMapDataRegions[(cellPos.x >> 16 & 1) ^ (regions_across / 2 & 1) + 
								(cellPos.y >> 15 & 2) ^ (regions_down & 2)];

	plane = GetSeaPlane();
	
	if (*buffer != 2)
		return &default_plane;
	
	sdPlane* planeData = (sdPlane*)((char*)buffer + buffer[1]);
	short* bspData = (short*)((char*)buffer + buffer[2]);
	sdNode* nodeData = (sdNode*)((char*)buffer + buffer[3]);
		
	surface = &buffer[(cellPos.x >> 10 & 63) + 
						(cellPos.y >> 10 & 63) * 64 + 4];

	// initial surface
	if (*surface == -1)
		return plane;

	// check surface has overlapping planes flag (aka multiple levels)
	if ((*surface & 0x6000) == 0x2000)
	{
		surface = &bspData[*surface & 0x1fff];
		do {
			if(-256 - pos->vy > *surface)
			{
				surface += 2;
				sdLevel++;
			}
			else
				break;
		} while (*surface != -0x8000); // end flag
			
		surface += 1;
	}

	// iterate surfaces if BSP
	do {
		nextLevel = 0;

		// check if it's has BSP properties
		// basically it determines surface bounds
		if (*surface & 0x4000)
		{				
			// get closest surface by BSP lookup
			BSPSurface = sdGetBSP(&nodeData[*surface & 0x3fff], &cell);

			if (*BSPSurface == 0x7fff)
			{
				sdLevel++;
				nextLevel = 1;
					
				BSPSurface = surface + 2; // get to the next node
			}

			surface = BSPSurface;
		}
	} while (nextLevel);

	plane = &planeData[*surface];

	if (((int)plane & 3) == 0 && *(int *)plane != -1) 
	{
		if (plane->surface - 16U < 16)
			plane = EventSurface(pos, plane);
	}
	else 
		plane = GetSeaPlane();

	return plane;
}

// [D] [T]
int GetSurfaceIndex(VECTOR *pos)
{
	sdPlane *plane = sdGetCell(pos);

	if (plane == NULL)
		return -32;

	return plane->surface - 32;
}

// [D] [T]
sdPlane * FindRoadInBSP(sdNode *node, sdPlane *base)
{
	sdPlane *plane;

	do
	{
		if (node->value > -1)
		{
			base += node->value;
			return (base->surface < 32) ? NULL : base;
		}

		plane = FindRoadInBSP(node + 1, base);
		node += node->n.offset;
	} while (plane == NULL);

	return plane;
}

// [D] [T]
int RoadInCell(VECTOR *pos)
{
	int moreLevels;
	sdPlane *plane;
	short *check;
	short *buffer;
	XYPAIR cellPos;

#ifndef PSX
	if (gDemoLevel)
	{
		return RoadInCell_alpha16(pos);
	}
#endif

	cellPos.x = pos->vx - 512;
	cellPos.y = pos->vz - 512;

	buffer = RoadMapDataRegions[(cellPos.x >> 16 & 1) ^ (regions_across / 2 & 1) + 
								(cellPos.y >> 15 & 2) ^ (regions_down & 2)];

	if (*buffer == 2)
	{
		sdPlane* planeData = (sdPlane*)((char*)buffer + buffer[1]);
		short* bspData = (short*)((char*)buffer + buffer[2]);
		sdNode* nodeData = (sdNode*)((char*)buffer + buffer[3]);

		check = &buffer[(cellPos.x >> 10 & 63) +
						(cellPos.y >> 10 & 63) * 64 + 4];

		if (*check == -1)
			return -1;

		if (*check & 0x8000)
		{
			moreLevels = (*check & 0x6000) == 0x2000;

			if (moreLevels)
				check = &bspData[(*check & 0x1fff) + 1];

			do
			{
				if (moreLevels && check[-1] == 0x8000)
					moreLevels = 0;

				if (*check & 0x4000)
				{
					plane = FindRoadInBSP(&nodeData[*check & 0x3fff], planeData);

					if (plane != NULL)
						break;
				}
				else
				{
					plane = &planeData[*check];

					if (plane->surface >= 32)
						break;
				}

				check += 2;
			} while (true);
		}
		else if (!(*check & 0xE000))
		{
			plane = &planeData[*check];
		}
		else
			plane = NULL;

		if (plane == NULL)
			return -1;

		if (plane->surface >= 32)
		{
			pos->vy = sdHeightOnPlane(pos, plane) + 256;
			return plane->surface - 32;
		}
	}

	return -1;
}

// [D] [T]
int MapHeight(VECTOR *pos)
{
	sdPlane *plane;

	plane = sdGetCell(pos);

	if (plane)
		return sdHeightOnPlane(pos, plane);

	return 0;
}

// [D] [T]
void FindSurfaceD2(VECTOR *pos, VECTOR *normal, VECTOR *out, sdPlane **plane)
{
	sdPlane* pl;
	pl = sdGetCell(pos);

	*plane = pl;
	out->vx = pos->vx;
	out->vz = pos->vz;
	out->vy = sdHeightOnPlane(pos, pl);

	if (pl == NULL || pl->b == 0)
	{
		normal->vx = 0;
		normal->vy = 4096;
		normal->vz = 0;
	}
	else
	{
		normal->vx = (int)pl->a >> 2;
		normal->vy = (int)pl->b >> 2;
		normal->vz = (int)pl->c >> 2;
	}
}