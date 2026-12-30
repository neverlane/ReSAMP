#include "PedModelInfo.h"

#include "../Animation/AnimManagerData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColLine.h"
#include "../Collision/Collision.h"
#include "../Collision/SurfaceTable.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/NodeNamePlugin.h"
#include "../World/Game.h"
#include "../World/Scene/VisibilityPlugins.h"
#include "HierarchyIds.h"

#include <string.h>

// a custom skin can miss a bone, the root stands in for it
// a cube's corner is this many half sizes from its centre
#define BOX_CORNER_RATIO 1.7321f
// for the rounding, and a clump whose frame is scaled
#define SPINE_REACH_SLACK 0.5f
// how far from the ped any animation could take the spine, for one that isn't posed yet
#define SPINE_MAX_REACH 5.0f

static rw::Matrix* GetBoneMatrix(rw::HAnimHierarchy* pHierarchy, int32 boneId)
{
    int32 index = pHierarchy->getIndex(boneId);
    return &pHierarchy->matrices[index < 0 ? 0 : index];
}

RwObjectNameIdAssocation CPedModelInfo::m_pPedIds[] = {
    {"Smid", PED_TORSO, 0},
    {"Shead", PED_HEAD, 0},
    {"Supperarml", PED_UPPERARML, 0},
    {"Supperarmr", PED_UPPERARMR, 0},
    {"SLhand", PED_HANDL, 0},
    {"SRhand", PED_HANDR, 0},
    {"Supperlegl", PED_UPPERLEGL, 0},
    {"Supperlegr", PED_UPPERLEGR, 0},
    {"Sfootl", PED_FOOTL, 0},
    {"Sfootr", PED_FOOTR, 0},
    {"Slowerlegl", PED_KNEEL, 0},
    {"Slowerlegr", PED_KNEER, 0},
    {NULL, 0, 0},
};

colModelNodeInfo CPedModelInfo::m_pColNodeInfos[] = {
    {NULL, BONETAG_HEAD, PED_SPHERE_HEAD, 0.05f, 0.0f, 0.0f, 0.15f},
    {NULL, BONETAG_SPINE1, PED_SPHERE_CHEST, 0.2f, 0.0f, 0.0f, 0.2f},
    {NULL, BONETAG_SPINE1, PED_SPHERE_CHEST, 0.0f, 0.0f, 0.0f, 0.2f},
    {NULL, BONETAG_SPINE, PED_SPHERE_MIDSECTION, -0.1f, 0.0f, 0.0f, 0.2f},
    {NULL, BONETAG_L_UPPERARM, PED_SPHERE_UPPERARM_L, 0.06f, 0.0f, 0.0f, 0.14f},
    {NULL, BONETAG_R_UPPERARM, PED_SPHERE_UPPERARM_R, 0.06f, 0.0f, 0.0f, 0.14f},
    {NULL, BONETAG_L_FOREARM, PED_SPHERE_UPPERARM_L, 0.05f, 0.0f, 0.0f, 0.14f},
    {NULL, BONETAG_R_FOREARM, PED_SPHERE_UPPERARM_R, 0.05f, 0.0f, 0.0f, 0.14f},
    {NULL, BONETAG_L_CALF, PED_SPHERE_LEG_L, -0.1f, 0.0f, 0.0f, 0.18f},
    {NULL, BONETAG_R_CALF, PED_SPHERE_LEG_R, -0.1f, 0.0f, 0.0f, 0.18f},
    {NULL, BONETAG_L_FOOT, PED_SPHERE_LEG_L, -0.18f, 0.0f, 0.0f, 0.16f},
    {NULL, BONETAG_R_FOOT, PED_SPHERE_LEG_R, -0.18f, 0.0f, 0.0f, 0.16f},
};

void CPedModelInfo::DeleteRwObject()
{
    CClumpModelInfo::DeleteRwObject();
    delete m_pHitColModel;
    m_pHitColModel = NULL;
}

rw::Frame* FindPedFrameFromNameCB(rw::Frame* pFrame, void* pData)
{
    if (StrICmp(((RwObjectNameAssoc*)pData)->pName + 1, GetFrameNodeName(pFrame) + 1) == 0)
    {
        ((RwObjectNameAssoc*)pData)->pObject = (rw::Object*)pFrame;
        return NULL;
    }

    pFrame->forAllChildren(FindPedFrameFromNameCB, pData);
    if (((RwObjectNameAssoc*)pData)->pObject != NULL)
        return NULL;
    return pFrame;
}

void CPedModelInfo::CreateHitColModelSkinned(rw::Clump* pClump)
{
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    rw::Matrix* pMatrix;
    CColModel* pColModel = new CColModel;
    CColSphere* pColSpheres;
    CVector zero;
    CVector posn;

    rw::Matrix* pInvertMatrix = CGame::m_pWorkingMatrix1;
    rw::Matrix* pResultantMatrix = CGame::m_pWorkingMatrix2;

    pColModel->AllocateData(NUM_PED_COL_SPHERES, 0, 0, 0, 0, false);

    rw::Matrix::invert(pInvertMatrix, (&pClump->getFrame()->matrix));

    pColSpheres = pColModel->m_pColData->m_pSphereArray;

    for (int32 i = 0; i < NUM_PED_COL_SPHERES; i++)
    {
        posn.x = m_pColNodeInfos[i].xOffset;
        posn.y = m_pColNodeInfos[i].yOffset;
        posn.z = m_pColNodeInfos[i].zOffset;

        *pResultantMatrix = *pInvertMatrix;

        pMatrix = GetBoneMatrix(pHierarchy, m_pColNodeInfos[i].boneId);

        pResultantMatrix->transform(pMatrix, rw::COMBINEPRECONCAT);

        rw::V3d::transformPoints(&posn, &posn, 1, pResultantMatrix);

        pColSpheres[i].m_vecCentre = posn;
        pColSpheres[i].m_fRadius = m_pColNodeInfos[i].fRadius;

        pColSpheres[i].m_data.m_nSurfaceType = SURFACE_TYPE_PED;
        pColSpheres[i].m_data.m_nPieceType = m_pColNodeInfos[i].nPieceType;
    }

    pColModel->GetBoundSphere().Set(PED_HIT_COL_BOUND_RADIUS, CVector(0.0f, 0.0f, 0.0f));
    pColModel->GetBoundBox().Set(CVector(-PED_HIT_COL_HALF_WIDTH, -PED_HIT_COL_HALF_WIDTH, -PED_HIT_COL_HALF_HEIGHT),
                                 CVector(PED_HIT_COL_HALF_WIDTH, PED_HIT_COL_HALF_WIDTH, PED_HIT_COL_HALF_HEIGHT));
    pColModel->m_level = LEVEL_GENERIC;
    m_pHitColModel = pColModel;
}

// a ped the camera doesn't see isn't posed, its bones are where it was last seen. a shot can still hit it
static void PoseUnseen(rw::Clump* pClump)
{
    if (RpAnimBlendClumpUpdateAnimations(pClump))
        GetAnimHierarchyFromSkinClump(pClump)->updateMatrices();
}

CColModel* CPedModelInfo::AnimatePedColModelSkinned(rw::Clump* pClump)
{
    ASSERT_NOT_IN_JOB();
    PoseUnseen(pClump);
    if (m_pHitColModel == NULL)
    {
        CreateHitColModelSkinned(pClump);
        return m_pHitColModel;
    }

    CCollisionData* pHitColData = m_pHitColModel->GetCollisionData();
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    rw::Matrix* pMatrix;
    CVector zero(0.0f, 0.0f, 0.0f);
    CVector posn;

    rw::Matrix* pInvertMatrix = CGame::m_pWorkingMatrix1;
    rw::Matrix* pResultantMatrix = CGame::m_pWorkingMatrix2;

    rw::Matrix::invert(pInvertMatrix, (&pClump->getFrame()->matrix));

    for (int32 i = 0; i < NUM_PED_COL_SPHERES; i++)
    {
        posn.x = m_pColNodeInfos[i].xOffset;
        posn.y = m_pColNodeInfos[i].yOffset;
        posn.z = m_pColNodeInfos[i].zOffset;

        *pResultantMatrix = *pInvertMatrix;

        pMatrix = GetBoneMatrix(pHierarchy, m_pColNodeInfos[i].boneId);

        pResultantMatrix->transform(pMatrix, rw::COMBINEPRECONCAT);

        rw::V3d::transformPoints(&posn, &posn, 1, pResultantMatrix);

        pHitColData->m_pSphereArray[i].m_vecCentre = posn;
    }

    posn = zero;
    *pResultantMatrix = *pInvertMatrix;
    pMatrix = GetBoneMatrix(pHierarchy, BONETAG_SPINE1);
    pResultantMatrix->transform(pMatrix, rw::COMBINEPRECONCAT);

    rw::V3d::transformPoints(&posn, &posn, 1, pResultantMatrix);

    m_pHitColModel->GetBoundSphere().Set(PED_HIT_COL_BOUND_RADIUS, posn);
    m_pHitColModel->GetBoundBox().Set(posn - CVector(PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE),
                                      posn + CVector(PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE));

    return m_pHitColModel;
}

// optimisation: the box hangs on the spine alone, so it's tested before the other bones place the spheres. A shot into a
// crowd placed those of every ped in the sectors it crossed
CColModel* CPedModelInfo::AnimatePedColModelSkinned(rw::Clump* pClump, const CMatrix& mat, const CColLine& line, float fGrowth)
{
    // optimisation: most are far off the line, and need no matrices and no pose
    CVector toPed = mat.GetTranslate() - line.m_vecStart;
    CVector delta = line.m_vecEnd - line.m_vecStart;
    float fLengthSqr = delta.MagnitudeSqr();
    float fRatio = fLengthSqr > 0.0f ? MIN(MAX(DotProduct(toPed, delta) / fLengthSqr, 0.0f), 1.0f) : 0.0f;
    float fDistanceSqr = (toPed - delta * fRatio).MagnitudeSqr();
    float fMaxReach = SPINE_MAX_REACH + (PED_ANIM_HIT_COL_HALF_SIZE + fGrowth) * BOX_CORNER_RATIO;
    if (fDistanceSqr > fMaxReach * fMaxReach)
        return NULL;

    PoseUnseen(pClump);
    if (m_pHitColModel)
    {
        const rw::Matrix& frameMatrix = pClump->getFrame()->matrix;
        rw::Matrix* pSpineMatrix = GetBoneMatrix(GetAnimHierarchyFromSkinClump(pClump), BONETAG_SPINE1);

        // the box is within its corner's distance of the spine, and the spine as far from the ped as in the clump's frame
        CVector spine(pSpineMatrix->pos.x - frameMatrix.pos.x, pSpineMatrix->pos.y - frameMatrix.pos.y, pSpineMatrix->pos.z - frameMatrix.pos.z);
        float fReach = spine.Magnitude() + (PED_ANIM_HIT_COL_HALF_SIZE + fGrowth) * BOX_CORNER_RATIO + SPINE_REACH_SLACK;
        if (fDistanceSqr > fReach * fReach)
            return NULL;

        rw::Matrix* pInvertMatrix = CGame::m_pWorkingMatrix1;
        rw::Matrix* pResultantMatrix = CGame::m_pWorkingMatrix2;
        CVector posn(0.0f, 0.0f, 0.0f);

        rw::Matrix::invert(pInvertMatrix, &frameMatrix);
        *pResultantMatrix = *pInvertMatrix;
        pResultantMatrix->transform(pSpineMatrix, rw::COMBINEPRECONCAT);
        rw::V3d::transformPoints(&posn, &posn, 1, pResultantMatrix);

        CVector halfSize(PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE);
        CVector growth(fGrowth, fGrowth, fGrowth);
        CBox box;
        box.m_vecMin = posn - halfSize - growth;
        box.m_vecMax = posn + halfSize + growth;

        CMatrix matTransform;
        Invert(mat, matTransform);
        if (!CCollision::TestLineBox(CColLine(matTransform * line.m_vecStart, matTransform * line.m_vecEnd), box))
            return NULL;
    }
    return AnimatePedColModelSkinned(pClump);
}

CColModel* CPedModelInfo::AnimatePedColModelSkinnedWorld(rw::Clump* pClump)
{
    PoseUnseen(pClump);
    if (m_pHitColModel == NULL)
    {
        CreateHitColModelSkinned(pClump);
    }

    CCollisionData* pHitColData = m_pHitColModel->GetCollisionData();
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    rw::Matrix* pMatrix;
    CVector zero(0.0f, 0.0f, 0.0f);
    CVector posn;

    for (int32 i = 0; i < NUM_PED_COL_SPHERES; i++)
    {
        posn.x = m_pColNodeInfos[i].xOffset;
        posn.y = m_pColNodeInfos[i].yOffset;
        posn.z = m_pColNodeInfos[i].zOffset;

        pMatrix = GetBoneMatrix(pHierarchy, m_pColNodeInfos[i].boneId);

        rw::V3d::transformPoints(&posn, &posn, 1, pMatrix);

        pHitColData->m_pSphereArray[i].m_vecCentre = posn;
    }

    posn = zero;
    pMatrix = GetBoneMatrix(pHierarchy, BONETAG_SPINE1);

    rw::V3d::transformPoints(&posn, &posn, 1, pMatrix);

    m_pHitColModel->GetBoundSphere().Set(PED_HIT_COL_BOUND_RADIUS, posn);
    m_pHitColModel->GetBoundBox().Set(posn - CVector(PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE),
                                      posn + CVector(PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE, PED_ANIM_HIT_COL_HALF_SIZE));

    return m_pHitColModel;
}

void CPedModelInfo::SetClump(rw::Clump* pClump)
{
    CClumpModelInfo::SetClump(pClump);
    SetFrameIds(m_pPedIds);
    if (m_pHitColModel == NULL)
        CreateHitColModelSkinned(pClump);

    FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!SetAtomicRendererCB(rw::Atomic::fromClump(lnk), (void*)CVisibilityPlugins::RenderPedCB)) break;
}

static const char* aPedTypeNames[PEDTYPE_LAST_PEDTYPE] = {
    "PLAYER1",    "PLAYER2", "PLAYER_NETWORK", "PLAYER_UNUSED", "CIVMALE",  "CIVFEMALE", "COP",      "GANG1",    "GANG2",    "GANG3",    "GANG4",
    "GANG5",      "GANG6",   "GANG7",          "GANG8",         "GANG9",    "GANG10",    "DEALER",   "MEDIC",    "FIREMAN",  "CRIMINAL", "BUM",
    "PROSTITUTE", "SPECIAL", "MISSION1",       "MISSION2",      "MISSION3", "MISSION4",  "MISSION5", "MISSION6", "MISSION7", "MISSION8",
};

ePedType CPedModelInfo::FindPedType(char* pString)
{
    for (int i = 0; i < PEDTYPE_LAST_PEDTYPE; i++)
    {
        if (!strcmp(pString, aPedTypeNames[i]))
            return (ePedType)i;
    }

    if (!strcmp(pString, "PLAYER_NETWORK"))
        return PEDTYPE_PLAYER_NETWORK;
    else if (!strcmp(pString, "PLAYER_UNUSED"))
        return PEDTYPE_PLAYER_UNUSED;

    return PEDTYPE_LAST_PEDTYPE;
}

CPedStats* CPedStats::ms_apPedStats;

void CPedStats::Shutdown()
{
    delete[] ms_apPedStats;
}

CPedStats* CPedStats::GetPedStatInfo(char* pString)
{
    for (uint16 i = 0; i < PEDSTAT_NUM; i++)
    {
        if (strcmp(ms_apPedStats[i].m_sPedStatName, pString) == 0)
            return &ms_apPedStats[i];
    }

    return NULL;
}

ePedStats CPedStats::GetPedStatType(char* pString)
{
    for (uint16 i = 0; i < PEDSTAT_NUM; i++)
    {
        if (strcmp(ms_apPedStats[i].m_sPedStatName, pString) == 0)
            return (ePedStats)i;
    }

    return PEDSTAT_SENSIBLE_GUY;
}
