#include "../../Collision/ColStore.h"
#include "../../Core/Maths/Maths.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../World.h"
#include "Object.h"
#include "ObjectData.h"

CObject* CObject::CreateScriptObject(int iModel, const CVector& vecPos, const CVector& vecRot, float fDrawDistance)
{
    CBaseModelInfo* pModel = CModelInfo::GetModelInfo(iModel);
    pModel->SetAlpha(255);
    // as sa-mp, a non zero draw distance becomes the object model's lod distance
    uint8 modelType = pModel->GetModelType();
    if (fDrawDistance != 0.0f && (modelType == MI_TYPE_ATOMIC || modelType == MI_TYPE_TIME || modelType == MI_TYPE_LOD))
        pModel->SetLodDistance(fDrawDistance);
    CObject* pObject = CObject::Create(iModel, false);
    if (!pObject)
        return nullptr;
    pObject->ObjectCreatedBy = MISSION_OBJECT;
    pObject->SetPosition(vecPos);
    pObject->SetOrientation(DEGTORAD(vecRot.x), DEGTORAD(vecRot.y), DEGTORAD(vecRot.z));
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    // sa-mp's SetBackendHighFlag, bit 31 of the entity flags
    pObject->m_nFlags.bTunnelTransition = true;
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CWorld::Add(pObject);
    return pObject;
}

void CObject::DestroyScriptObject(CObject* pObject)
{
    if (pObject->m_pAttachToEntity)
        pObject->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
    CWorld::Remove(pObject);
    CWorld::RemoveReferencesToDeletedObject(pObject);
    delete pObject;
}

void CObject::ChangeModel(int iModel)
{
    CWorld::Remove(this);
    if (m_nObjectFlags.bReferencedCollision)
        CColStore::RemoveRef(CModelInfo::GetColModel(m_nModelIndex).GetLevel());
    m_nObjectFlags.bReferencedCollision = false;
    DeleteRwObject();
    m_nModelIndex = -1;
    CModelInfo::GetModelInfo(iModel)->SetAlpha(255);
    SetModelIndex(iModel);
    // as Init
    CObjectData::SetObjectData(m_nModelIndex, *this);
    CColModel& colModel = CModelInfo::GetColModel(m_nModelIndex);
    if (colModel.m_hasCollisionVolumes)
    {
        CColStore::AddRef(colModel.GetLevel());
        m_nObjectFlags.bReferencedCollision = true;
    }
    UpdateRwMatrix();
    UpdateRwFrame();
    CWorld::Add(this);
}

void CObject::ApplyScriptMatrix(const CMatrix& mat)
{
    CWorld::Remove(this);
    SetMatrix(mat);
    UpdateRwMatrix();
    UpdateRwFrame();
    CWorld::Add(this);
}

void CObject::PlaceAt(const CVector& vecPos, const CVector& vecRot)
{
    CWorld::Remove(this);
    SetPosition(vecPos);
    SetOrientation(DEGTORAD(vecRot.x), DEGTORAD(vecRot.y), DEGTORAD(vecRot.z));
    UpdateRwMatrix();
    UpdateRwFrame();
    CWorld::Add(this);
}

void CObject::StopMoving()
{
    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
}

// the camera's collision tests skip objects whose info says CAMERA_DISALLOW_COLLISION; pInfo holds the copy
void CObject::SetNoCameraCollision(CObjectInfo* pInfo)
{
    *pInfo = *m_pObjectInfo;
    pInfo->m_CamAvoidThis = CAMERA_DISALLOW_COLLISION;
    m_pObjectInfo = pInfo;
}

// AttachObjectToObject without SyncRotation: the object keeps its own world rotation while it follows the
// parent, so the attach rotation is redone against the parent every frame
void CObject::UpdateAttachRotation(const CVector& vecAttachRot)
{
    CMatrix world;
    world.ResetOrientation();
    world.Rotate(DEGTORAD(vecAttachRot.x), DEGTORAD(vecAttachRot.y), DEGTORAD(vecAttachRot.z));
    CMatrix parent(m_pAttachToEntity->GetMatrix());
    parent.SetTranslateOnly(0.0f, 0.0f, 0.0f);
    CMatrix rel = Invert(parent) * world;
    rw::Matrix rwRel;
    rel.UpdateRwMatrix(&rwRel);
    m_AttachQuat = rwRel.getRotation();
    // an identity quat falls back to the tilt, which must then be none
    m_vecAttachTiltOffset = CVector(0.0f, 0.0f, 0.0f);
}

void CObject::AttachToEntityDeg(CEntity* pParent, const CVector& vecOffset, const CVector& vecRotDeg)
{
    CVector vecRot(DEGTORAD(vecRotDeg.x), DEGTORAD(vecRotDeg.y), DEGTORAD(vecRotDeg.z));
    AttachEntityToEntity(pParent, vecOffset, vecRot);
}

void CObject::GetEulerInverted(float* x, float* y, float* z)
{
    CMatrix mat(GetMatrix());
    mat.ConvertToEulerAngles(*x, *y, *z, 0x15);
    *x = (float)((double)*x * 57.2957763671875 * -1.0);
    *y = (float)((double)*y * 57.2957763671875 * -1.0);
    *z = (float)((double)*z * 57.2957763671875 * -1.0);
}
