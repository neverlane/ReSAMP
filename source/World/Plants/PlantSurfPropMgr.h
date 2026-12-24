#pragma once

#include "../../Core/_types.h"

// the surface types that can have plant properties: 178, one short of NUM_SURFACE_TYPES, so the last surface
// (SURFACE_TYPE_RAILTRACK) never has any; and the properties there's room for
#define PLANTSURFPROP_NUM_SURFACE_TYPES 178
#define PLANTSURFPROP_MAX_PROPS 57

// the plants a surface property describes (CPlantSurfProp's m_PlantData)
#define PLANTSURFPROP_NUM_PLANTS 3

struct CPlantSurfPropPlantData
{
    uint16 m_nModelID;
    uint16 m_nTextureID;
    rw::RGBA m_rgbaColor;
    uint8 m_nIntensity;
    uint8 m_nIntensityVar;
    float m_fScaleXY;
    float m_fScaleZ;
    float m_fScaleVarXY;
    float m_fScaleVarZ;
    float m_fDensity;
    float m_fWindBendScale;
    float m_fWindBendVar;
};

struct CPlantSurfProp
{
    uint16 m_nPlantSlotID;
    CPlantSurfPropPlantData m_PlantData[PLANTSURFPROP_NUM_PLANTS];
};

class CPlantSurfPropMgr
{
    static CPlantSurfProp* m_SurfPropPtrTab[PLANTSURFPROP_NUM_SURFACE_TYPES];
    static CPlantSurfProp m_SurfPropTab[];
    static uint32 m_countSurfPropsAllocated;

public:
    CPlantSurfPropMgr();
    ~CPlantSurfPropMgr();
    static bool Initialise();
    static CPlantSurfProp* GetSurfProperties(uint16 nSurfaceType);
    static CPlantSurfProp* AllocSurfProperties(uint16 nSurfaceType, bool restartAlloc);

private:
    static bool LoadPlantsDat(const char* pFilename);
};
