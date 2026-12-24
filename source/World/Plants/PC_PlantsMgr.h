#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "../../Renderer/Color.h"

// the triangle skip mask that processes every triangle (else only those whose index & 7 equals the mask)
#define PLANTMGR_PROCESS_ALL_TRIS 0xFAFAFAFA
// the triangles are processed an eighth a frame: a triangle's index & this, against the frame's skip counter
#define PLANTMGR_TRI_SKIP_MASK 7

// CPlantMgr's arrays: the plant slots (each a list of close triangles, a texture set and a model set), the models and
// textures of a set, the location triangles, the collision entity entries, and the plant types a triangle has
#define NUM_PLANT_SLOTS 4
#define NUM_PLANT_MODELS_PER_SET 4
#define NUM_PLANT_TEXTURES_PER_SET 4
#define MAX_NUM_PLANT_LOCTRIS 256
#define MAX_NUM_PLANT_COLENTRIES 40
#define NUM_PLANTS_PER_LOCTRI 3 // same as PLANTSURFPROP_NUM_PLANTS (PlantSurfPropMgr.h)
// CPlantMgr::Update: the entities within this of the camera get their collision cached, and their triangles within the
// nearer distance get plants
#define PLANTMGR_COLENTITY_RANGE 340.0f
#define PLANTMGR_LOCTRI_RANGE 100.0f
#define PLANTMGR_COLENTITY_RANGE_SQR (PLANTMGR_COLENTITY_RANGE * PLANTMGR_COLENTITY_RANGE)
#define PLANTMGR_LOCTRI_RANGE_SQR (PLANTMGR_LOCTRI_RANGE * PLANTMGR_LOCTRI_RANGE)
// LoadPlantsDat's fields on a line of plants.dat
#define NUM_PLANT_CONFIG_FIELDS 18

class CAtomicModelInfo;
class CEntity;
class CPlantLocTri;

class CPlantColEntEntry
{
public:
    CEntity* m_pEntity;
    CPlantLocTri** m_LocTriArray;
    uint16 m_nNumTris;

private:
    CPlantColEntEntry* m_pNextEntry;
    CPlantColEntEntry* m_pPrevEntry;

public:
    CPlantColEntEntry() {}
    ~CPlantColEntEntry() {}
    CPlantColEntEntry* AddEntry(CEntity* pEntity);
    void ReleaseEntry();

    friend class CPlantMgr;
};

// sa-mp: only the plant triangles, the procedural objects' flags and list are cut
class CPlantLocTri
{
public:
    CVector m_V1;
    CVector m_V2;
    CVector m_V3;
    CVector m_Center;
    float m_SphereRadius;
    float m_Seed[NUM_PLANTS_PER_LOCTRI];
    uint16 m_nMaxNumPlants[NUM_PLANTS_PER_LOCTRI];
    uint8 m_nSurfaceType;
    uint8 m_nLighting;

private:
    CPlantLocTri* m_pNextTri;
    CPlantLocTri* m_pPrevTri;

public:
    CPlantLocTri() {}
    ~CPlantLocTri() {}
    CPlantLocTri* Add(const rw::V3d& v1, const rw::V3d& v2, const rw::V3d& v3, uint8 nSurfaceType, uint8 nLighting);
    void Release();

    friend class CPlantMgr;
};

class CPlantMgr
{
    static CPlantColEntEntry* m_UnusedColEntListHead;
    static CPlantColEntEntry* m_CloseColEntListHead;
    static CPlantColEntEntry m_ColEntCacheTab[MAX_NUM_PLANT_COLENTRIES];
    static CPlantLocTri* m_UnusedLocTriListHead;
    static CPlantLocTri* m_CloseLocTriListHead[NUM_PLANT_SLOTS];
    static CPlantLocTri m_LocTrisTab[MAX_NUM_PLANT_LOCTRIS];
    static uint16 m_scanCode;
    static CRGBA m_AmbientColor;

public:
    static rw::Texture* PC_PlantTextureTab0[NUM_PLANT_TEXTURES_PER_SET];
    static rw::Texture* PC_PlantTextureTab1[NUM_PLANT_TEXTURES_PER_SET];
    static rw::Texture* PC_PlantTextureTab2[NUM_PLANT_TEXTURES_PER_SET];
    static rw::Texture* PC_PlantTextureTab3[NUM_PLANT_TEXTURES_PER_SET];
    static rw::Texture** PC_PlantSlotTextureTab[NUM_PLANT_SLOTS];
    static rw::Atomic* PC_PlantModelsTab0[NUM_PLANT_MODELS_PER_SET];
    static rw::Atomic* PC_PlantModelsTab1[NUM_PLANT_MODELS_PER_SET];
    static rw::Atomic* PC_PlantModelsTab2[NUM_PLANT_MODELS_PER_SET];
    static rw::Atomic* PC_PlantModelsTab3[NUM_PLANT_MODELS_PER_SET];
    static rw::Atomic** PC_PlantModelSlotTab[NUM_PLANT_SLOTS];
    CPlantMgr();
    ~CPlantMgr();
    static bool Initialise();
    static void Shutdown();
    static bool ReloadConfig();
    static bool Update(const CVector& cameraPos);
    static void Render();
    static void UpdateAmbientColor();

private:
    static float CalculateWindBending();

public:
    static bool SetPlantFriendlyFlagInAtomicMI(CAtomicModelInfo* pModelInfo);

private:
    static bool _ColEntityCache_Update(const CVector& camPos, bool bQuickUpdate);
    static CPlantColEntEntry* _ColEntityCache_FindInCache(CEntity* pEntity);
    static CPlantColEntEntry* _ColEntityCache_Add(CEntity* pEntity, bool bCheckCacheFirst);
    static bool _UpdateLocTris(const CVector& camPos, int32 iTriProcessSkipMask);
    static bool _ProcessEntryCollisionDataSections(CPlantColEntEntry* pEntry, const CVector& camPos, int32 iTriProcessSkipMask);
    static void _ProcessEntryCollisionDataSections_AddLocTris(CPlantColEntEntry* pEntry, const CVector& camPos, int32 iTriProcessSkipMask, int32 colStartIndex, int32 colEndIndex);
    static void _ProcessEntryCollisionDataSections_RemoveLocTris(CPlantColEntEntry* pEntry, const CVector& camPos, int32 iTriProcessSkipMask, int32 colStartIndex,
                                                                 int32 colEndIndex);
    static CPlantColEntEntry* MoveColEntToList(CPlantColEntEntry** ppCurrentList, CPlantColEntEntry** ppNewList, CPlantColEntEntry* pEntry);
    static CPlantLocTri* MoveLocTriToList(CPlantLocTri** ppCurrentList, CPlantLocTri** ppNewList, CPlantLocTri* pTri);
    static void AdvanceCurrentScanCode()
    {
        m_scanCode++;
    }
    static uint16 GetCurrentScanCode()
    {
        return m_scanCode;
    }

    friend class CPlantColEntEntry;
    friend class CPlantLocTri;
};
