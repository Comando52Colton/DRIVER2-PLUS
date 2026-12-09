#ifndef LEADAI_H
#define LEADAI_H

extern void InitLead(CAR_DATA *cp); 
extern u_int FreeRoamer(CAR_DATA *cp);

extern int gLeadRecoverToRoad;	// 1: lead cars that are far off their road drive back to it
extern int gLeadAvoidWater;	// 1: lead cars steer away from models flagged SHAPE_FLAG_WATER

#endif
