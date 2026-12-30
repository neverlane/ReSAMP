#include "BaseModelInfo.h"

#include "../Collision/ColModel.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../World/2dEffect.h"
#include "../World/Entity/Entity.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"

#include <atomic>
#include <unordered_map>

#include <string>

// the models' names by their keys, which is all the game keeps of them, for the debug overlay
static std::unordered_map<uint32, std::string> s_modelNames;

CBaseModelInfo::CBaseModelInfo() : m_numRefs(0), m_txdIndex(-1), m_nBoundsGen(0) {}

void CBaseModelInfo::Init()
{
    m_numRefs = 0;
    m_txdIndex = -1;
    m_pColModel = NULL;
    m_nBoundsGen = 0;
    m_n2dEffects = -1;
    m_num2dEffects = 0;
    m_dynamicIndex = -1;
    m_lodDistance = MI_DEFAULT_LOD_DISTANCE;
    m_pRwObject = NULL;
    m_flags = 0;
    SetOwnsColModel(true);
    m_flags |= MI_IS_BACKFACE_CULLED;
}

void CBaseModelInfo::Shutdown()
{
    DeleteRwObject();
    DeleteCollisionModel();
    SetOwnsColModel(true);

    m_n2dEffects = -1;
    m_num2dEffects = 0;
    m_dynamicIndex = -1;
    m_txdIndex = -1;
}

void CBaseModelInfo::InitCopy(const char* pName)
{
    m_numRefs = 0;
    m_txdIndex = -1;
    m_n2dEffects = -1;
    m_num2dEffects = 0;
    m_pRwObject = NULL;
    m_nBoundsGen = 0;
    SetOwnsColModel(false);
    if (CTimeInfo* pTimeInfo = GetTimeInfo())
        pTimeInfo->SetOtherTimeModel(-1);
    SetModelName(pName);
}

void CBaseModelInfo::SetTexDictionary(const char* pName)
{
    m_txdIndex = CTxdStore::FindTxdSlot(pName);
    if (m_txdIndex == -1)
        m_txdIndex = CTxdStore::AddTxdSlot(pName);
}

void CBaseModelInfo::SetTexDictionary(int32 index)
{
    m_txdIndex = index;
}

void CBaseModelInfo::ClearTexDictionary()
{
    m_txdIndex = -1;
}

void CBaseModelInfo::AddTexDictionaryRef()
{
    CTxdStore::AddRef(m_txdIndex);
}

void CBaseModelInfo::RemoveTexDictionaryRef()
{
    CTxdStore::RemoveRef(m_txdIndex);
}

void CBaseModelInfo::AddRef()
{
    m_numRefs++;
    AddTexDictionaryRef();
}

void CBaseModelInfo::RemoveRef()
{
    m_numRefs--;
    RemoveTexDictionaryRef();
}

void CBaseModelInfo::CacheBounds(uint32 gen)
{
    if (m_pColModel)
    {
        m_vecBoundOffset = m_pColModel->GetBoundOffset();
        m_fBoundRadius = m_pColModel->GetBoundRadius();
    }
    else
    {
        m_vecBoundOffset = CVector(0.0f, 0.0f, 0.0f);
        m_fBoundRadius = 0.0f;
    }
    // the bounds before the generation, for a reader on another thread
    std::atomic_signal_fence(std::memory_order_release);
    m_nBoundsGen = gen;
}

void CBaseModelInfo::SetColModel(CColModel* pColModel, bool bOwnColModel)
{
    m_pColModel = pColModel;
    m_nBoundsGen = 0;
    SetOwnsColModel(bOwnColModel);
    CEntity::InvalidateAllBounds();

    if (bOwnColModel)
    {
        CTimeInfo* pTimeInfo = GetTimeInfo();
        if (pTimeInfo)
        {
            int32 otherModel = pTimeInfo->GetOtherTimeModel();
            if (otherModel != -1)
            {
                CBaseModelInfo* pOtherModel = CModelInfo::GetModelInfo(otherModel);
                pOtherModel->SetColModel(pColModel, false);
            }
        }
    }
}

void CBaseModelInfo::DeleteCollisionModel()
{
    if (m_pColModel && GetOwnsColModel())
    {
        delete m_pColModel;
    }

    m_pColModel = NULL;
    m_nBoundsGen = 0;
}

C2dEffect* CBaseModelInfo::Get2dEffect(int32 i)
{
    rw::Geometry* pGeom = NULL;
    int32 num2dEffects = m_num2dEffects;

    if (GetRwModelType() == rw::Atomic::ID && GetRwObject())
    {
        rw::Atomic* pAtomic = (rw::Atomic*)GetRwObject();
        pGeom = pAtomic->geometry;
        num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
    }
    else if (GetRwModelType() == rw::Clump::ID && GetRwObject())
    {
        rw::Atomic* pAtomic = Get2DEffectAtomic((rw::Clump*)GetRwObject());
        if (pAtomic)
        {
            pGeom = pAtomic->geometry;
            num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
        }
    }

    if (i >= num2dEffects)
        return RpGeometryGet2dEffect(pGeom, i - num2dEffects);

    C2dEffect* pEff = &CModelInfo::Get2dEffectStore().FirstElement()[m_n2dEffects + i];
    return pEff;
}

void CBaseModelInfo::Add2dEffect(C2dEffect* pEffect)
{
    if (m_n2dEffects < 0)
    {
        m_n2dEffects = pEffect - CModelInfo::Get2dEffectStore().FirstElement();
        m_num2dEffects = 1;
    }
    else
    {
        m_num2dEffects++;
    }
}

void CBaseModelInfo::GetOriginalImage(uint8 (&image)[0x20]) const
{
    // built field by field, so a 64-bit build answers as the 32-bit original; pointers keep their low dword
    const void* pVtable = *(void* const*)this;
    uint32 dwVtable = (uint32)(uintptr_t)pVtable;
    uint32 dwColModel = (uint32)(uintptr_t)m_pColModel;
    uint32 dwRwObject = (uint32)(uintptr_t)m_pRwObject;
    memset(image, 0, sizeof(image));
    memcpy(image + 0x00, &dwVtable, 4);
    memcpy(image + 0x04, &m_hashKey, 4);
    memcpy(image + 0x08, &m_numRefs, 2);
    memcpy(image + 0x0a, &m_txdIndex, 2);
    memcpy(image + 0x0c, &m_alpha, 1);
    memcpy(image + 0x0d, &m_num2dEffects, 1);
    memcpy(image + 0x0e, &m_n2dEffects, 2);
    memcpy(image + 0x10, &m_dynamicIndex, 2);
    memcpy(image + 0x12, &m_flags, 2);
    memcpy(image + 0x14, &dwColModel, 4);
    memcpy(image + 0x18, &m_lodDistance, 4);
    memcpy(image + 0x1c, &dwRwObject, 4);
}

void CBaseModelInfo::SetModelName(const char* pName)
{
    m_hashKey = CKeyGen::GetUppercaseKey(pName);
    s_modelNames[m_hashKey] = pName;
}

const char* CBaseModelInfo::GetModelName()
{
    auto it = s_modelNames.find(m_hashKey);
    return it != s_modelNames.end() ? it->second.c_str() : NULL;
}
