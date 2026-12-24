#include "DummyObject.h"

#include "../../Vehicles/HandlingMgr.h"
#include "../Buildings/IplStore.h"
#include "../Camera/Camera.h"
#include "Object.h"

CDummyObject::CDummyObject() {}

CDummyObject::CDummyObject(CObject* pObject)
{
    SetModelIndexNoCreate(pObject->GetModelIndex());

    if (pObject->m_pRwObject)
        AttachToRwObject(pObject->GetRwObject(), true);
    pObject->DetachFromRwObject();

    SetIplIndex(pObject->GetIplIndex());
    SetAreaCode(pObject->GetAreaCode());

    CIplStore::IncludeEntity(GetIplIndex(), this);
}

CDummyObject::~CDummyObject() {}

CObject* CDummyObject::CreateObject()
{
    m_nFlags.bImBeingRendered = true;
    CObject* pObject = CObject::Create(this);
    m_nFlags.bImBeingRendered = false;

    if (pObject == NULL)
        return NULL;

    m_nFlags.bIsVisible = false;
    m_nFlags.bUsesCollision = false;

    pObject->SetLod(GetLod());
    SetLod(NULL);

    return pObject;
}

void CDummyObject::UpdateFromObject(CObject* pObject)
{
    m_nFlags.bIsVisible = true;
    m_nFlags.bUsesCollision = true;

    pObject->m_nFlags.bImBeingRendered = true;
    AttachToRwObject(pObject->GetRwObject(), false);
    pObject->m_nFlags.bImBeingRendered = false;

    UpdateRwMatrix();

    pObject->DetachFromRwObject();

    if (pObject->GetIplIndex() > 0 && CIplStore::IsIgnored(pObject->GetIplIndex()))
    {
        m_nFlags.bRenderDamaged = pObject->m_nFlags.bRenderDamaged;
        m_nFlags.bIsVisible = pObject->m_nFlags.bIsVisible;
        m_nFlags.bUsesCollision = pObject->m_nFlags.bUsesCollision;
    }

    SetLod(pObject->GetLod());
    pObject->SetLod(NULL);
}
