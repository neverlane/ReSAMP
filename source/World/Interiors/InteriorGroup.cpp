#include "InteriorGroup.h"

#include "../../Animation/AnimManager.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../2dEffect.h"
#include "../Entity/Entity.h"
#include "../Streaming/Streaming.h"
#include "../Weather/Clock.h"
#include "Interior.h"
#include "InteriorManager.h"

#include <stddef.h>

void InteriorGroup_c::Init(CEntity* pEntity, int32 groupId)
{
    for (int32 i = 0; i < 8; i++)
    {
        m_pInteriors[i] = NULL;
    }

    m_pEntity = pEntity;
    m_groupId = groupId;
    m_numInteriors = 0;

    m_lastIsVisible = m_isVisible = false;

    m_animsReferenced = false;
}

void InteriorGroup_c::Exit()
{
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i])
        {
            m_pInteriors[i]->Exit();
            g_interiorMan.ReturnInteriorToPool(m_pInteriors[i]);
        }
    }

    DereferenceAnims();
}

void InteriorGroup_c::Update()
{
    CalcIsVisible();

    ReferenceAnims();
}

void InteriorGroup_c::AddInterior(Interior_c* pInterior)
{
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i] == NULL)
        {
            m_pInteriors[i] = pInterior;
            m_numInteriors++;
            return;
        }
    }
}

CEntity* InteriorGroup_c::GetEntity()
{
    return m_pEntity;
}

void InteriorGroup_c::Setup()
{
    if (ContainsInteriorType(IT_LOUNGE))
        m_groupType = INTGROUP_HOUSE;
    else if (ContainsInteriorType(IT_SHOP) || ContainsInteriorType(IT_OFFLICENSE))
        m_groupType = INTGROUP_SHOP;
    else if (ContainsInteriorType(IT_OFFICE))
        m_groupType = INTGROUP_OFFICE;
    else
        m_groupType = -1;

    ReferenceAnims();
}

void InteriorGroup_c::ReferenceAnims()
{
    if (!m_animsReferenced)
    {
        int32 blockIndex;
        if (m_groupType == 0)
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_house");
        else if (m_groupType == 1)
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_shop");
        else if (m_groupType == 2)
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_office");
        else            // no peds, no anims
            return;

        CAnimBlock* pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
        if (pAnimBlock->m_loaded != true)
        {
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
        }
        else
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_animsReferenced = true;
        }
    }
}

void InteriorGroup_c::DereferenceAnims()
{
    if (m_animsReferenced)
    {
        int32 blockIndex;
        if (m_groupType == 0)
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_house");
        else if (m_groupType == 1)
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_shop");
        else if (m_groupType == 2)
            blockIndex = CAnimManager::GetAnimationBlockIndex("int_office");
        else            // no peds, no anims
            return;

        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

void InteriorGroup_c::CalcIsVisible()
{
    m_lastIsVisible = m_isVisible;
    m_isVisible = false;

    for (int32 i = 0; i < m_numInteriors; i++)
    {
        if (m_pInteriors[i]->IsVisible())
        {
            m_isVisible = true;
            break;
        }
    }
}

bool InteriorGroup_c::ContainsInteriorType(int32 interiorType)
{
    for (int32 i = 0; i < 8; i++)
    {
        if (m_pInteriors[i])
        {
            if (m_pInteriors[i]->m_box->m_type == interiorType)
                return true;
        }
    }

    return false;
}
