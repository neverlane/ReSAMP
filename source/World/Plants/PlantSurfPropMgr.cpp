// most of CPlantSurfPropMgr's functions are in PC_PlantsMgr_overlay.cpp, its statics are here
#include "PlantSurfPropMgr.h"

uint32 CPlantSurfPropMgr::m_countSurfPropsAllocated;
CPlantSurfProp CPlantSurfPropMgr::m_SurfPropTab[PLANTSURFPROP_MAX_PROPS];
CPlantSurfProp* CPlantSurfPropMgr::m_SurfPropPtrTab[PLANTSURFPROP_NUM_SURFACE_TYPES];

CPlantSurfPropMgr::CPlantSurfPropMgr() {}

CPlantSurfPropMgr::~CPlantSurfPropMgr() {}

CPlantSurfProp* CPlantSurfPropMgr::GetSurfProperties(uint16 nSurfaceType)
{
    if (nSurfaceType < PLANTSURFPROP_NUM_SURFACE_TYPES)
        return m_SurfPropPtrTab[nSurfaceType];

    return NULL;
}
