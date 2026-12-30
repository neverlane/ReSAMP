#include "PC_GrassRenderer.h"

#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../RwStuff/RenderEnv.h"

#include <tracy/Tracy.hpp>

CVector CGrassRenderer::m_vecCameraPos;
static rw::Texture* _pPlantTexture;
float CGrassRenderer::m_closeDist;
float CGrassRenderer::m_windBending;
float CGrassRenderer::m_farDist = GRASS_DEFAULT_FAR_ALPHA_DIST;
static uint16 m_currScanCode = 0xFFFF;

static CPPTriPlantBuffer PPTriPlantBuffer;

CGrassRenderer::CGrassRenderer() {}

CGrassRenderer::~CGrassRenderer() {}

bool CGrassRenderer::Initialise()
{
    return true;
}

void CGrassRenderer::SetCurrentScanCode(uint16 currScanCode)
{
    m_currScanCode = currScanCode;
}

void CGrassRenderer::AddTriPlant(PPTriPlant* pSrcPlant, uint32 ePlantModelSet)
{
    PPTriPlantBuffer.ChangeCurrentPlantModelsSet(ePlantModelSet);

    PPTriPlant* pDstPlant = PPTriPlantBuffer.GetPPTriPlantPtr(1);

    *pDstPlant = *pSrcPlant;

    PPTriPlantBuffer.IncreaseBufferIndex(ePlantModelSet, 1);
}

void CGrassRenderer::FlushTriPlantBuffer()
{
    PPTriPlantBuffer.Flush();
}

bool CGrassRenderer::SetPlantModelsTab(uint32 index, rw::Atomic** plantModels)
{
    return PPTriPlantBuffer.SetPlantModelsTab(index, plantModels);
}

rw::Atomic** CGrassRenderer::GetPlantModelsTab(uint32 index)
{
    return PPTriPlantBuffer.GetPlantModelsTab(index);
}

void CGrassRenderer::SetGlobalCameraPos(const CVector& camPos)
{
    m_vecCameraPos = camPos;
}

void CGrassRenderer::SetCloseFarAlphaDist(float closeDist, float farDist)
{
    m_closeDist = closeDist;
    m_farDist = farDist;
}

void CGrassRenderer::SetGlobalWindBending(float bending)
{
    m_windBending = bending;
}

static void SetMaterialColourAndTexture(rw::Atomic* pAtomic, rw::RGBA color, rw::Texture* pTexture)
{
    rw::Geometry* pGeom = pAtomic->geometry;

    _pPlantTexture = pTexture;

    for (int32 i = 0; i < pGeom->matList.numMaterials; i++)
    {
        rw::Material* pMat = pGeom->matList.materials[i];

        pMat->color = color;

        if (pMat->texture != _pPlantTexture)
            pMat->setTexture(_pPlantTexture);
    }
}

bool CGrassRenderer::DrawTriPlants(PPTriPlant* triPlants, int32 numTriPlants, rw::Atomic** plantModelsTab)
{
    ZoneScopedN("GrassDrawTriPlants");
    int32 TriIdx;

    TriIdx = 0;
    while (TriIdx < numTriPlants)
    {
        PPTriPlant* pCurrTriPlant = &triPlants[TriIdx];

        const CVector* v1 = &pCurrTriPlant->V1;
        const CVector* v2 = &pCurrTriPlant->V2;
        const CVector* v3 = &pCurrTriPlant->V3;

        CVector diff = pCurrTriPlant->center - m_vecCameraPos;
        const float dist = diff.Magnitude();

        float farDist = 0.0f;
        if (g_renderSettings.bHighQuality)
        {
            farDist = m_farDist;
        }
        else
        {
            farDist = m_farDist * 0.5f;
        }

        const float farFadeLimit = farDist + GRASS_FAR_FADE_DIST;

        if (dist > farFadeLimit)
        {
            TriIdx++;
            continue;
        }

        rw::Atomic* pAtomic = plantModelsTab[pCurrTriPlant->model_id];

        rw::Frame* pFrame = pAtomic->getFrame();

        rw::Matrix* pRwMatrix = &pFrame->matrix;

        // the seed is spread over rand's range; the original's 0..1 float truncated to 0, so every triangle
        // got the same sequence
        CGeneral::SetRandomSeed((uint32)(pCurrTriPlant->seed * CGeneral::RANDOM_MAX));

        rw::RGBA PCcolour;
        const uint8 srcAlpha = pCurrTriPlant->color.alpha;
        if (dist < farDist)
            PCcolour.alpha = srcAlpha;
        else
        {
            int32 alpha = CMaths::Floor((farFadeLimit - dist) / GRASS_FAR_FADE_DIST * srcAlpha);
            alpha = CMaths::Min(alpha, 255.0f);
            alpha = CMaths::Max(alpha, 0.0f);
            PCcolour.alpha = alpha;
        }

        // optimisation: fully transparent plants aren't drawn, the seed is set again for the next triangle
        if (PCcolour.alpha == 0)
        {
            TriIdx++;
            continue;
        }

        uint16 intensity = pCurrTriPlant->intensity;
        intensity = CMaths::Min(intensity, 255.0f);

        PCcolour.red = (pCurrTriPlant->color.red * intensity) >> 8;
        PCcolour.green = (pCurrTriPlant->color.green * intensity) >> 8;
        PCcolour.blue = (pCurrTriPlant->color.blue * intensity) >> 8;

        SetMaterialColourAndTexture(pAtomic, PCcolour, pCurrTriPlant->texture_ptr);

        const int32 count = pCurrTriPlant->num_plants;
        for (int32 i = 0; i < count; i++)
        {
            const float s = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            const float t = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            CVector posPlant;
            GenPointInTriangle(&posPlant, v1, v2, v3, s, t);

            CVector plantDiff = posPlant - m_vecCameraPos;
            const float plantDist = plantDiff.Magnitude();

            const float nearFadeLimit = m_closeDist - 2.0f;
            if (plantDist < nearFadeLimit)
            {
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                continue;
            }

            pFrame->translate(&posPlant, rw::COMBINEREPLACE);

            const float variationXY = pCurrTriPlant->scale_var_xy;
            const float scaleXY = pCurrTriPlant->scale.x + variationXY * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            pRwMatrix->right.x *= scaleXY;
            pRwMatrix->up.y *= scaleXY;

            const float variationZ = pCurrTriPlant->scale_var_z;
            const float scaleZ = pCurrTriPlant->scale.y + variationZ * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            pRwMatrix->at.z *= scaleZ;

            const float variationBend = pCurrTriPlant->wind_bend_var;
            const float bending = (1.0f + (variationBend * CGeneral::GetRandomNumberInRange(0.0f, 1.0f))) * (m_windBending * pCurrTriPlant->wind_bend_scale);
            pRwMatrix->at.x = bending;
            pRwMatrix->at.y = bending;

            pRwMatrix->update();

            pAtomic->render();
        }
        TriIdx++;
    }

    return true;
}

CPPTriPlantBuffer::CPPTriPlantBuffer()
{
    m_currentIndex = 0;
    SetPlantModelsSet(PPPLANTBUF_MODEL_SET0);
    for (int32 i = 0; i < NUM_PPPLANTBUF_MODEL_SETS; i++)
        m_pPlantModelsTab[i] = NULL;
}

CPPTriPlantBuffer::~CPPTriPlantBuffer() {}

void CPPTriPlantBuffer::Flush()
{
    if (m_currentIndex > 0)
    {
        rw::Atomic** plantModels;

        switch (m_plantModelsSet)
        {
            case PPPLANTBUF_MODEL_SET0:
                plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET0];
                break;
            case PPPLANTBUF_MODEL_SET1:
                plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET1];
                break;
            case PPPLANTBUF_MODEL_SET2:
                plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET2];
                break;
            case PPPLANTBUF_MODEL_SET3:
                plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET3];
                break;
            default:
                plantModels = NULL;
                break;
        }

        const uint32 nextSeed = CGeneral::GetRandomNumber();

        CGrassRenderer::DrawTriPlants(m_Buffer, m_currentIndex, plantModels);
        m_currentIndex = 0;

        CGeneral::SetRandomSeed(nextSeed);
    }
}

PPTriPlant* CPPTriPlantBuffer::GetPPTriPlantPtr(int32 amountToAdd)
{
    if (m_currentIndex + amountToAdd > PPTRIPLANT_BUFFER_SIZE)
        Flush();

    return &m_Buffer[m_currentIndex];
}

void CPPTriPlantBuffer::ChangeCurrentPlantModelsSet(int32 newSet)
{
    if (GetPlantModelsSet() != newSet)
    {
        Flush();
        SetPlantModelsSet(newSet);
    }
}

void CPPTriPlantBuffer::IncreaseBufferIndex(int32 pipeMode, int32 amount)
{
    if (GetPlantModelsSet() != pipeMode)
        return;

    m_currentIndex += amount;
    if (m_currentIndex >= PPTRIPLANT_BUFFER_SIZE)
        Flush();
}

bool CPPTriPlantBuffer::SetPlantModelsTab(uint32 index, rw::Atomic** pPlantModels)
{
    if (index >= NUM_PPPLANTBUF_MODEL_SETS)
        return false;

    m_pPlantModelsTab[index] = pPlantModels;
    return true;
}

rw::Atomic** CPPTriPlantBuffer::GetPlantModelsTab(uint32 index)
{
    if (index >= NUM_PPPLANTBUF_MODEL_SETS)
        return NULL;

    rw::Atomic** plantModels = m_pPlantModelsTab[index];
    return plantModels;
}
