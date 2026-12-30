#include "AtomicModelInfo.h"

#include "../Animation/AnimManager.h"
#include "../Core/KeyGen.h"
#include "../Renderer/Pipes/CarFXRenderer.h"
#include "../Renderer/Pipes/CustomBuildingRenderer.h"
#include "../World/2dEffect.h"
#include "HierarchyIds.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"
#include "VehicleModelInfo.h"

#include <string.h>

bool CDamageAtomicModelInfo::m_bCreateDamagedVersion;

void CAtomicModelInfo::SetAtomic(rw::Atomic* pAtomic)
{
    rw::Geometry* pGeom;

    if (m_pRwObject)
    {
        pGeom = ((rw::Atomic*)m_pRwObject)->geometry;

        m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
    }

    m_pRwObject = (rw::Object*)pAtomic;

    pGeom = pAtomic->geometry;

    m_num2dEffects += RpGeometryGetNum2dEffects(pGeom);

    AddTexDictionaryRef();
    if (GetAnimFileIndex() != -1)
        CAnimManager::AddAnimBlockRef(GetAnimFileIndex());

    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(pAtomic, NULL);
    }

    SetHasBeenPreRendered(true);
}

void CAtomicModelInfo::Init()
{
    CBaseModelInfo::Init();
}

void CAtomicModelInfo::DeleteRwObject()
{
    if (m_pRwObject)
    {
        rw::Geometry* pGeom = ((rw::Atomic*)m_pRwObject)->geometry;

        m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);

        rw::Frame* pFrame = ((rw::Atomic*)m_pRwObject)->getFrame();
        ((rw::Atomic*)m_pRwObject)->destroy();
        pFrame->destroy();
        m_pRwObject = NULL;

        RemoveTexDictionaryRef();
        if (GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRef(GetAnimFileIndex());
    }
}

rw::Object* CAtomicModelInfo::CreateInstance(rw::Matrix* pMatrix)
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    rw::Atomic* pAtomic = ((rw::Atomic*)m_pRwObject)->clone();
    rw::Frame* pFrame = rw::Frame::create();
    *(&pFrame->matrix) = *pMatrix;
    pAtomic->setFrame(pFrame);

    RemoveRef();

    return (rw::Object*)pAtomic;
}

rw::Object* CAtomicModelInfo::CreateInstance()
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    rw::Atomic* pAtomic = ((rw::Atomic*)m_pRwObject)->clone();
    rw::Frame* pFrame = rw::Frame::create();
    pAtomic->setFrame(pFrame);

    RemoveRef();

    return (rw::Object*)pAtomic;
}

void CAtomicModelInfo::SetupVehicleUpgradeFlags(const char* pName)
{
    if (GetIsUpgrade())
        return;

    typedef struct
    {
        const char* pPrefix;
        int32 id;
    } UpgradePrefix;

    const UpgradePrefix pUpgradePrefixes[NUM_UPGRADE_PREFIXES + 1] = {
        {"bnt_", VEH_UPGRADE_BONNET},        {"bntl_", VEH_UPGRADE_BONNET_LEFT},
        {"bntr_", VEH_UPGRADE_BONNET_RIGHT}, {"spl_", VEH_UPGRADE_SPOILER},
        {"wg_l_", VEH_UPGRADE_WING_LEFT},    {"wg_r_", VEH_UPGRADE_WING_RIGHT},
        {"fbb_", VEH_UPGRADE_FRONTBULLBAR},  {"bbb_", VEH_UPGRADE_BACKBULLBAR},
        {"lgt_", VEH_UPGRADE_FRONTLIGHTS},   {"rf_", VEH_UPGRADE_ROOF},
        {"nto_", VEH_UPGRADE_NITRO},         {"hydralics", VEH_UPGRADE_HYDRAULICS},
        {"stereo", VEH_UPGRADE_STEREO},      {NULL},
    };
    const UpgradePrefix pReplacementPrefixes[NUM_REPLACEMENT_PREFIXES + 1] = {
        {"chss_", CAR_CHASSIS},   {"wheel_", CAR_WHEEL_RF}, {"exh_", CAR_EXHAUST},
        {"fbmp_", CAR_BUMPFRONT}, {"rbmp_", CAR_BUMPREAR},  {"misc_a_", CAR_MISC_A},
        {"misc_b_", CAR_MISC_B},  {"misc_c_", CAR_MISC_C},  {NULL},
    };

    m_flags &= MI_BASE_FLAGS_MASK;

    int32 i;
    for (i = 0; pUpgradePrefixes[i].pPrefix != NULL; i++)
    {
        if (!strncmp(pUpgradePrefixes[i].pPrefix, pName, strlen(pUpgradePrefixes[i].pPrefix)))
        {
            m_flags |= MI_IS_UPGRADE | (pUpgradePrefixes[i].id << MI_UPGRADE_ID_SHIFT);
            return;
        }
    }

    for (i = 0; pReplacementPrefixes[i].pPrefix != NULL; i++)
    {
        if (!strncmp(pReplacementPrefixes[i].pPrefix, pName, strlen(pReplacementPrefixes[i].pPrefix)))
        {
            m_flags |= MI_IS_UPGRADE | MI_REPLACEMENT_UPGRADE | (pReplacementPrefixes[i].id << MI_UPGRADE_ID_SHIFT);
            return;
        }
    }
}

CTimeInfo* CTimeInfo::FindOtherTimeModel(const char* pName)
{
    char otherName[24];
    char* pIdentifier;
    int32 i;
    CBaseModelInfo* pModelInfo;
    CTimeInfo* pTimeInfo = NULL;

    snprintf(otherName, sizeof(otherName), "%s", pName);

    if ((pIdentifier = strstr(otherName, "_nt")) != NULL)
    {
        strncpy(pIdentifier, "_dy", 4);
    }
    else if ((pIdentifier = strstr(otherName, "_dy")) != NULL)
    {
        strncpy(pIdentifier, "_nt", 4);
    }
    else
    {
        return NULL;
    }

    uint32 key = CKeyGen::GetUppercaseKey(otherName);

    for (i = 0; i < NUM_STOCK_MODEL_INFOS; i++)
    {
        pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo)
        {
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo)
            {
                if (pModelInfo->GetHashKey() == key)
                    break;
            }
        }
    }

    if (i == NUM_STOCK_MODEL_INFOS)
        return NULL;

    m_otherModel = i;
    return pTimeInfo;
}

void CDamageAtomicModelInfo::Init()
{
    CAtomicModelInfo::Init();
    m_pDamageAtomic = NULL;
}

void CDamageAtomicModelInfo::SetDamagedAtomic(rw::Atomic* pAtomic)
{
    m_pDamageAtomic = pAtomic;

    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(pAtomic, NULL);
    }
}

rw::Object* CDamageAtomicModelInfo::CreateInstance(rw::Matrix* pMatrix)
{
    if (m_bCreateDamagedVersion)
    {
        if (m_pDamageAtomic == NULL)
            return NULL;

        rw::Atomic* pAtomic = m_pDamageAtomic->clone();
        rw::Frame* pFrame = rw::Frame::create();
        *(&pFrame->matrix) = *pMatrix;
        pAtomic->setFrame(pFrame);
        return (rw::Object*)pAtomic;
    }

    return CAtomicModelInfo::CreateInstance(pMatrix);
}

rw::Object* CDamageAtomicModelInfo::CreateInstance()
{
    if (m_bCreateDamagedVersion)
    {
        if (m_pDamageAtomic == NULL)
            return NULL;

        rw::Atomic* pAtomic = m_pDamageAtomic->clone();
        rw::Frame* pFrame = rw::Frame::create();
        pAtomic->setFrame(pFrame);
        return (rw::Object*)pAtomic;
    }

    return CAtomicModelInfo::CreateInstance();
}

void CDamageAtomicModelInfo::DeleteRwObject()
{
    if (m_pDamageAtomic)
    {
        rw::Frame* pFrame = m_pDamageAtomic->getFrame();
        m_pDamageAtomic->destroy();
        pFrame->destroy();
        m_pDamageAtomic = NULL;
    }

    CAtomicModelInfo::DeleteRwObject();
}
