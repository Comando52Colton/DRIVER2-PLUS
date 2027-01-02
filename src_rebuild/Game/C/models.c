#include "driver2.h"
#include "models.h"
#include "system.h"
#include "spool.h"
#include "mission.h"
#include "cars.h"

#if USE_PC_FILESYSTEM
extern int gContentOverride;
#endif

extern int gSpecLoadedModel;

MODEL dummyModel = { 0 };

char* modelname_buffer = NULL;
char *car_models_lump = NULL;

MODEL* modelpointers[MAX_MODEL_SLOTS];
MODEL* pLodModels[MAX_MODEL_SLOTS];

int num_models_in_pack = 0;

u_short *Low2HighDetailTable = NULL;
u_short *Low2LowerDetailTable = NULL;

// [A]
int permanentModelSlotBitfield[MAX_MODEL_SLOTS / 32];
int litSprites[MAX_MODEL_SLOTS / 32];
int groundTexModels[MAX_MODEL_SLOTS / 32];

// [A] Models that share their textures with the ground. Night textures are made dark, except those of the
// ground, which the game darkens as it draws it. On these models they'd be too bright, so they get the same.
// Model numbers are of the full cities (not multiplayer). Each list ends with { -1 }

#define ALL_MODELS		-2
#define ALL_PAGES		-1
#define ALL_TEXTURES	-1

// { model }					darkens all of the model
// { model, page }				only the polygons with this texture page ("page_57" in an exported .obj is 57)
// { model, page, texture }		only the ones with this texture of the page (the number at the end of its exported
//								file name: PAGE_57/NAME_3.TIM is 3)
// { ALL_MODELS, page, texture }	this texture on every building and event object of the city
// For more than one page or texture, add the model once for each
struct GROUND_TEX_MODEL
{
	short model;
	short page;
	short texture;

	GROUND_TEX_MODEL(int model, int page = ALL_PAGES, int texture = ALL_TEXTURES) :
		model(model), page(page), texture(texture) {}
};

static const GROUND_TEX_MODEL groundTexModelsChicago[] = {
	{ 725, 0, 4 },       // Fire escape
	{ 1003, 0 },         // Water fountain side
	{ 1073, 0, 4 },      // El train station platform floor
	{ -1 }
};

static const GROUND_TEX_MODEL groundTexModelsHavana[] = {
	{ 49, 0 },              // Landmark roof
	{ 80 },                 // Security booth support beams
	{ 728, 1 },             // Plaza building roof
	{ 798, 21 },			// Old Havana roof
	{ 887, 0 },             // Brick top
	{ 1471 },               // Ferry ramp
	{ ALL_MODELS, 0, 18 },	// 1LANEB, the roofs of many buildings
	{ -1 }
};

static const GROUND_TEX_MODEL groundTexModelsVegas[] = {
	{ 750, 1 },             // Billboard legs
	{ ALL_MODELS, 3, 2 },   // Various models
	{ -1 }
};

static const GROUND_TEX_MODEL groundTexModelsRio[] = {
	{ 212 },
	{ 220 },			// BARRIER21IA_UN
	{ 221 },			// BARRIER21IB_UN
	{ 222 },			// BARRIER22OA_UN
	{ 223 },			// BARRIER22OB_UN
	{ 224 },			// BARRIER5I_UN
	{ 225 },			// BARRIER6O_UN
	{ 226 },			// STRAIGHT
	{ 227 },
	{ 228 },
	{ 229 },
	{ 1056, 0 },        // Top of front police station wall
	{ 1092, 57 },	    // Train station platform floor
	{ 1144 },           // Gazibo Patio Side
	{ 1229, 0, 6 },     // BOAT01 deck
	{ -1 }
};

static const GROUND_TEX_MODEL* const groundTexModelLists[4] = {
	groundTexModelsChicago,
	groundTexModelsHavana,
	groundTexModelsVegas,
	groundTexModelsRio
};

static int HasGroundTextures(int modelIdx)
{
	const GROUND_TEX_MODEL* list;

	if (gMultiplayerLevels)
		return 0;

	for (list = groundTexModelLists[GameLevel]; list->model != -1; list++)
	{
		if (list->model == modelIdx || list->model == ALL_MODELS)
			return 1;
	}

	return 0;
}

// [A] for a model with its bit set in groundTexModels: is this texture one of those to darken
int IsGroundTexture(int modelIdx, int page, int texture)
{
	const GROUND_TEX_MODEL* list;

	for (list = groundTexModelLists[GameLevel]; list->model != -1; list++)
	{
		if ((list->model == modelIdx || list->model == ALL_MODELS) &&
			(list->page == ALL_PAGES || list->page == page) &&
			(list->texture == ALL_TEXTURES || list->texture == texture))
			return 1;
	}

	return 0;
}

// [A] The opposite: textures that are dark already, but are on models that are drawn as the ground, which
// would darken them again. These are drawn at full brightness, on all ground models of the city.
// { page, texture }, numbers as above. Each list ends with { -1 }

struct DARK_TEXTURE
{
	short page;
	short texture;
};

static const DARK_TEXTURE darkTexturesChicago[] = {
	{ 1, 3 },			// RIVER3A, walls of the river
	{ 62, 28 },         // EL3, railroad tracks
	{ -1 }
};

static const DARK_TEXTURE darkTexturesHavana[] = {
	{ -1 }
};

static const DARK_TEXTURE darkTexturesVegas[] = {
	{ -1 }
};

static const DARK_TEXTURE darkTexturesRio[] = {
	{ -1 }
};

static const DARK_TEXTURE* const darkTextureLists[4] = {
	darkTexturesChicago,
	darkTexturesHavana,
	darkTexturesVegas,
	darkTexturesRio
};

// [A] only for ground models at night
int IsDarkTexture(int page, int texture)
{
	const DARK_TEXTURE* list;

	if (gMultiplayerLevels)
		return 0;

	for (list = darkTextureLists[GameLevel]; list->page != -1; list++)
	{
		if (list->page == page && list->texture == texture)
			return 1;
	}

	return 0;
}

// [A] returns freed slot count
int CleanSpooledModelSlots()
{
	int i;
	int num_freed;

	num_freed = 0;

	// assign model pointers
	for (i = 0; i < MAX_MODEL_SLOTS; i++) // [A] bug fix. Init with dummyModel
	{
		// if bit does not indicate usage - reset to dummy model
		if((permanentModelSlotBitfield[i >> 5] & 1 << (i & 31)) == 0)
		{
			if(modelpointers[i] != &dummyModel)
			{
				modelpointers[i] = &dummyModel;
				pLodModels[i] = &dummyModel;
				litSprites[i >> 5] &= ~(1 << (i & 31));
				groundTexModels[i >> 5] &= ~(1 << (i & 31));

				num_freed++;
			}
		}
	}

	return num_freed;
}

// [A]
void ProcessModel(int modelIdx)
{
	MODEL* model;
	int lit;

	model = modelpointers[modelIdx];
	model->tri_verts = 0; // [A] this is used as additional flags for animated models and triangle processing
	lit = 0;

	if (gTimeOfDay == TIME_NIGHT)
	{
		if (GameLevel == 0)
		{
			// chicago
		}
		else if (GameLevel == 1)
		{
			// havana
			if (model->shape_flags & SHAPE_FLAG_SPRITE)
				lit = modelIdx != 1223 && !(model->flags2 & MODEL_FLAG_TREE);
		}
		else if (GameLevel == 2)
		{
			// vegas
			if (model->shape_flags & SHAPE_FLAG_SPRITE)
			{
				if (gMultiplayerLevels)
					lit = modelIdx == 263 || modelIdx == 275;
				else
					lit = modelIdx == 945 || modelIdx == 497;
			}
		}
		else if (GameLevel == 3)
		{
			// rio
		}

		if (HasGroundTextures(modelIdx))
			groundTexModels[modelIdx >> 5] |= 1 << (modelIdx & 31);
	}

	if(lit)
		litSprites[modelIdx >> 5] |= 1 << (modelIdx & 31);
}

// [D] [T]
void ProcessMDSLump(char *lump_file, int lump_size)
{
	char* mdsfile;
	MODEL *model;
	MODEL *parentmodel;
	int modelAmts;
	int i, size;
	int litModel;

	modelAmts = *(int *)lump_file;
	mdsfile = (lump_file + 4);
	num_models_in_pack = modelAmts;

	// [A] usage bits
	ClearMem((char*)permanentModelSlotBitfield, sizeof(permanentModelSlotBitfield));
	ClearMem((char*)litSprites, sizeof(litSprites));
	ClearMem((char*)groundTexModels, sizeof(groundTexModels));

	// assign model pointers
	for (i = 0; i < MAX_MODEL_SLOTS; i++) // [A] bug fix. Init with dummyModel
	{
		modelpointers[i] = &dummyModel;
		pLodModels[i] = &dummyModel;
	}

	for (i = 0; i < modelAmts; i++)
	{
		size = *(int*)mdsfile;
		mdsfile += sizeof(int);

		if (size)
		{
			// add the usage bit
			permanentModelSlotBitfield[i >> 5] |= 1 << (i & 31);
			
			model = (MODEL*)mdsfile;
			modelpointers[i] = model;

			ProcessModel(i);
		}

		mdsfile += size;
	}

	// process parent instances
	for (i = 0; i < modelAmts; i++)
	{
		model = modelpointers[i];
		if (model->instance_number != -1) 
		{
			parentmodel = modelpointers[model->instance_number];
#if MODEL_RELOCATE_POINTERS
			// convert to real offsets
			model->vertices = (int)(char*)parentmodel + parentmodel->vertices;
			model->normals = (int)(char*)parentmodel + parentmodel->normals;
			model->point_normals = (int)(char*)parentmodel + parentmodel->point_normals;
			if (parentmodel->collision_block != 0)
				model->collision_block = (int)(char*)parentmodel + parentmodel->collision_block;
#else
			if (parentmodel->collision_block != 0)
				model->collision_block = parentmodel->collision_block;
#endif
		}
	}

#if MODEL_RELOCATE_POINTERS
	// process models without parents
	for (i = 0; i < modelAmts; i++)
	{
		model = modelpointers[i];
		model->poly_block += (int)(char*)model;

		if (model->instance_number == -1) 
		{
			model->vertices += (int)model;
			model->normals += (int)model;
			model->point_normals += (int)model;

			if (model->collision_block != 0)
				model->collision_block += (int)model;
		}
	}
#endif
}

char* _MDL_GETTER_vertices(MODEL* mdl)
{
	if (mdl->instance_number != -1)
		mdl = modelpointers[mdl->instance_number];
	return (char*)mdl + mdl->vertices;
}

char* _MDL_GETTER_normals(MODEL* mdl)
{
	if (mdl->instance_number != -1)
		mdl = modelpointers[mdl->instance_number];
	return (char*)mdl + mdl->normals;
}

char* _MDL_GETTER_point_normals(MODEL* mdl)
{
	if (mdl->instance_number != -1)
		mdl = modelpointers[mdl->instance_number];
	return (char*)mdl + mdl->point_normals;
}

char* _MDL_GETTER_collision_block(MODEL* mdl)
{
	if (mdl->instance_number != -1)
		mdl = modelpointers[mdl->instance_number];

	if (!mdl->collision_block)
		return 0;

	return (char*)mdl + mdl->collision_block;
}

// [D] [T]
int ProcessCarModelLump(char *lump_ptr, int lump_size)
{
	int size;
	int* offsets;
	char* models_offset;
	char* mem;
	MODEL* model;
	int model_number;
	int i;

	int specMemReq;

	specMemReq = 0;

	models_offset = lump_ptr + 4 + 160;	// also skip model count
	offsets = (int*)(lump_ptr + 100);

	// compute special memory requirement for spooling
	for (i = 8; i < 13; i++)
	{
		int cleanOfs = offsets[0];
		int damOfs = offsets[1];
		int lowOfs = offsets[2];

		if (cleanOfs != -1)
		{
			size = ((MODEL*)(models_offset + cleanOfs))->poly_block;

			if (damOfs != -1)
				size += ((MODEL*)(models_offset + damOfs))->normals;

			if (lowOfs != -1)
				size += ((MODEL*)(models_offset + lowOfs))->poly_block;

			size = (size + 2048) + 2048;
			if (size > specMemReq)
				specMemReq = size;

			size = (damOfs - cleanOfs) + 2048;
			if (size > specMemReq)
				specMemReq = size;

			size = (lowOfs - damOfs) + 2048;
			if (size > specMemReq)
				specMemReq = size;

			if (i != 11)	// what the fuck is this hack about?
			{
				// next model offset?
				size = (offsets[3] - lowOfs) + 2048;

				if(size > specMemReq)
					specMemReq = size;
			}
		}

		offsets += 3;
	}

	startBuildNewCars(0);

	for (i = 0; i < MAX_CAR_RESIDENT_MODELS; i++)
	{
		gCarCleanModelPtr[i] = NULL;
		gCarDamModelPtr[i] = NULL;
		gCarLowModelPtr[i] = NULL;

		if (i == SPECIAL_CAR_SLOT)
		{
			startBuildNewCars(1);
			specmallocptr = (char*)mallocptr;
		}

		model_number = residentCarModels[i];

		if (model_number == 13)
		{
			model_number = 10 - (residentCarModels[0] + residentCarModels[1] + residentCarModels[2]);

			if (model_number < 1)
				model_number = 1;
			else if (model_number > 4)
				model_number = 4;
		}

		if (i == SPECIAL_CAR_SLOT)
			gSpecLoadedModel = model_number;

		if (model_number != -1)
		{
			offsets = (int *)(lump_ptr + 4 + model_number * sizeof(int)*3);

			int cleanOfs = offsets[0];
			int damOfs = offsets[1];
			int lowOfs = offsets[2];

#if USE_PC_FILESYSTEM
			if (mem = LoadCarModelFromFile(NULL, model_number, CAR_MODEL_CLEAN))
			{
				D_MALLOC_BEGIN();
				model = GetCarModel(mem, (char**)&mallocptr, 1);
				D_MALLOC_END();

				gCarCleanModelPtr[i] = model;
				buildNewCarFromModel(i, 1, mem, model);
				cleanOfs = -1; // skip loading
			}

			if (mem = LoadCarModelFromFile(NULL, model_number, CAR_MODEL_DAMAGED))
			{
				D_MALLOC_BEGIN();
				model = GetCarModel(mem, (char**)&mallocptr, 0);
				D_MALLOC_END();

				gCarDamModelPtr[i] = model;
				damOfs = -1; // skip loading
			}

			if (mem = LoadCarModelFromFile(NULL, model_number, CAR_MODEL_LOWDETAIL))
			{
				D_MALLOC_BEGIN();
				model = GetCarModel(mem, (char**)&mallocptr, 1);
				D_MALLOC_END();

				gCarLowModelPtr[i] = model;
				buildNewCarFromModel(i, 0, mem, model);
				lowOfs = -1; // skip loading
			}
#endif
			
			if (cleanOfs != -1)
			{
				D_MALLOC_BEGIN();
				mem = models_offset + cleanOfs;
				model = GetCarModel(mem, (char**)&mallocptr, 1);

				gCarCleanModelPtr[i] = model;
				buildNewCarFromModel(i, 1, mem, model);

				D_MALLOC_END();
			}

			if (damOfs != -1)
			{
				D_MALLOC_BEGIN();
				mem = models_offset + damOfs;
				model = GetCarModel(mem, (char**)&mallocptr, 0);

				gCarDamModelPtr[i] = model;
				D_MALLOC_END();
			}
			
			if (lowOfs != -1)
			{
				D_MALLOC_BEGIN();
				mem = models_offset + lowOfs;
				model = GetCarModel(mem, (char**)&mallocptr, 1);

				gCarLowModelPtr[i] = model;
				buildNewCarFromModel(i, 0, mem, model);
				D_MALLOC_END();
			}
		}
	}

	D_MALLOC_BEGIN();

#if USE_PC_FILESYSTEM
	// extra spool memory needed
	specMemReq += 4096;
#endif

	mallocptr = specmallocptr + specMemReq;
	specLoadBuffer = specmallocptr + specMemReq - 2048;
	D_MALLOC_END();

	return 0;
}

// [D] [T]
MODEL* FindModelPtrWithName(char *name)
{
	int idx;
	idx = FindModelIdxWithName(name);

	return idx >= 0 ? modelpointers[idx] : NULL;
}

// [D] [T]
int FindModelIdxWithName(char *name)
{
	char *str;
	int i;

	i = 0;
	str = modelname_buffer;

	while (i < num_models_in_pack)
	{
		if (!strcmp(str, name))
			return i;

		while (*str++) {} // go to next string

		i++;
	}

	return -1;
}
