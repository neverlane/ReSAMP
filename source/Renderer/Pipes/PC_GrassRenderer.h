#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

struct PPTriPlant
{
    CVector V1;
    CVector V2;
    CVector V3;
    CVector center;
    uint16 model_id;
    uint16 num_plants;
    rw::V2d scale;
    rw::Texture* texture_ptr;
    rw::RGBA color;
    uint8 intensity;
    uint8 intensity_var;
    float seed;
    float scale_var_xy;
    float scale_var_z;
    float wind_bend_scale;
    float wind_bend_var;
};

class CGrassRenderer
{
    static CVector m_vecCameraPos;
    static float m_closeDist;
    static float m_farDist;
    static float m_windBending;

public:
    CGrassRenderer();
    ~CGrassRenderer();
    static bool Initialise();
    static void AddTriPlant(PPTriPlant* pSrcPlant, uint32 ePlantModelSet);
    static void FlushTriPlantBuffer();
    static bool DrawTriPlants(PPTriPlant* triPlants, int32 numTriPlants, rw::Atomic** plantModelsTab);

private:
    static void GenPointInTriangle(CVector* pRes, const CVector* V1, const CVector* V2, const CVector* V3, float s, float t);

public:
    static bool SetPlantModelsTab(uint32 index, rw::Atomic** plantModels);
    static rw::Atomic** GetPlantModelsTab(uint32 index);
    static void SetGlobalCameraPos(const CVector& camPos);
    static void SetCloseFarAlphaDist(float closeDist, float farDist);
    static void SetGlobalWindBending(float bending);
    static void SetCurrentScanCode(uint16 currScanCode);
};

// the plant model sets (CPPTriPlantBuffer's m_pPlantModelsTab)
enum
{
    PPPLANTBUF_MODEL_SET0,
    PPPLANTBUF_MODEL_SET1,
    PPPLANTBUF_MODEL_SET2,
    PPPLANTBUF_MODEL_SET3,
};

// the plants CPPTriPlantBuffer holds before it draws them
#define PPTRIPLANT_BUFFER_SIZE 32
// CPPTriPlantBuffer's model sets, one per PPPLANTBUF_MODEL_SET
#define NUM_PPPLANTBUF_MODEL_SETS 4
// CGrassRenderer's alpha distances: m_farDist's start value, the ones CPlantMgr::Initialise sets, and the distance past
// the far one over which the plants fade out
#define GRASS_DEFAULT_FAR_ALPHA_DIST 10.0f
#define GRASS_CLOSE_ALPHA_DIST 3.0f
#define GRASS_FAR_ALPHA_DIST 60.0f
#define GRASS_FAR_FADE_DIST 20.0f

class CPPTriPlantBuffer
{
    int32 m_currentIndex;
    PPTriPlant m_Buffer[PPTRIPLANT_BUFFER_SIZE];
    int32 m_plantModelsSet;
    rw::Atomic** m_pPlantModelsTab[NUM_PPPLANTBUF_MODEL_SETS];

public:
    CPPTriPlantBuffer();
    ~CPPTriPlantBuffer();
    void Flush();
    PPTriPlant* GetPPTriPlantPtr(int32 amountToAdd);
    void ChangeCurrentPlantModelsSet(int32 newSet);
    void IncreaseBufferIndex(int32 pipeMode, int32 amount);
    void SetPlantModelsSet(int32 set)
    {
        m_plantModelsSet = set;
    }
    int32 GetPlantModelsSet()
    {
        return m_plantModelsSet;
    }
    bool SetPlantModelsTab(uint32 index, rw::Atomic** pPlantModels);
    rw::Atomic** GetPlantModelsTab(uint32 index);
};

inline void CGrassRenderer::GenPointInTriangle(CVector* pRes, const CVector* V1, const CVector* V2, const CVector* V3, float s, float t)
{
    if (s + t > 1.0f)
    {
        s = 1.0f - s;
        t = 1.0f - t;
    }

    const float a = 1.0f - s - t;
    const float b = s;
    const float c = t;

    pRes->x = a * V1->x + b * V2->x + c * V3->x;
    pRes->y = a * V1->y + b * V2->y + c * V3->y;
    pRes->z = a * V1->z + b * V2->z + c * V3->z;
}
