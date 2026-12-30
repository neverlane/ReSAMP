#include "ObjectPool.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Platform/platform.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/ModelUtil.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/ScriptCamera.h"
#include "../../World/Objects/Object.h"
#include "../../World/Objects/ObjectMaterial.h"
#include "../../World/Pools.h"
#include "../../World/Weather/Clock.h"
#include "../../World/World.h"
#include "../CustomModels/CustomModels.h"
#include "../LocalPlayer.h"
#include "../NetGame.h"
#include "PlayerPool.h"
#include "VehiclePool.h"

// MoveObject rotation is only used when all three components are above this
#define OBJECT_MOTION_ROTATION_SENTINEL (-999.0f)

CNetObjectPool::~CNetObjectPool()
{
    for (int i = 0; i < MAX_OBJECTS; i++)
        Delete((uint16)i);
}

bool CNetObjectPool::New(uint16 wObjectID, int iModel, CVector vecPos, CVector vecRot, float fDrawDistance)
{
    if (wObjectID >= MAX_OBJECTS)
        return false;
    if (GetSlotState(wObjectID))
        Delete(wObjectID);
    uint8 nHourOn = 0, nHourOff = 0;
    if (const CCustomModels* pModels = pNetGame->GetCustomModels())
        pModels->GetObjectHours(iModel, nHourOn, nHourOff);
    const int iServerModel = iModel;
    iModel = LoadObjectModel(iModel);
    if (iModel < 0)
        return false;

    CObject* pObject = CObject::CreateScriptObject(iModel, vecPos, vecRot, fDrawDistance);
    if (!pObject)
        return false;
    // the script places it (move, attach), so it doesn't test the world itself. peds and vehicles still
    // collide with it from their side, without it every moving one ran up to six collision passes a frame
    pObject->m_nPhysicalFlags.bDontProcessCollisionOurSelves = true;

    NetObject* pNet = TakeSlot(wObjectID);
    pNet->pObject = pObject;
    pObject->m_wNetPoolID = wObjectID;
    pNet->iModel = iModel;
    pNet->iServerModel = iServerModel;
    pNet->fDrawDistance = fDrawDistance;
    pNet->wAttachedVehicleID = INVALID_VEHICLE_ID;
    pNet->wAttachedObjectID = INVALID_OBJECT_ID;
    pNet->vecTargetRot = vecRot;
    pNet->nHourOn = nHourOn;
    pNet->nHourOff = nHourOff;
    ProcessHours(pNet);
    return true;
}

bool CNetObjectPool::Delete(uint16 wObjectID)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet)
        return false;

    for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        ObjectMaterialRelease(pNet, &pNet->Materials[i]);
    CObject* pObject = pNet->pObject;
    ScriptCameraDetachFromObject(wObjectID);
    if (pObject)
    {
        // what sleeps on it falls
        CVehicle::WakeOnObject(pObject);
        CObject::DestroyScriptObject(pObject);
    }
    for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        delete[] pNet->Materials[i].szText;
    FreeSlot(wObjectID);
    return true;
}

void CNetObjectPool::RefreshCustomModels()
{
    for (int i = 0; i <= GetLastId(); i++)
    {
        NetObject* pNet = GetSlot(i);
        const int iModel = pNet && pNet->pObject ? LoadLateObjectModel(pNet->iServerModel, pNet->iModel) : -1;
        if (iModel < 0)
            continue;
        if (pNet->fDrawDistance != 0.0f)
            CModelInfo::GetModelInfo(iModel)->SetLodDistance(pNet->fDrawDistance);
        const bool bNoCameraCol = pNet->pObject->m_pObjectInfo == &pNet->ObjectInfo;
        CVehicle::WakeOnObject(pNet->pObject);
        pNet->pObject->ChangeModel(iModel);
        pNet->iModel = iModel;
        if (bNoCameraCol)
            SetNoCameraCol((uint16)i);
        if (const CCustomModels* pModels = pNetGame->GetCustomModels())
            pModels->GetObjectHours(pNet->iServerModel, pNet->nHourOn, pNet->nHourOff);
        ProcessHours(pNet);
    }
}

uint16 CNetObjectPool::FindIDFromGtaPtr(CEntity* pGtaObject)
{
    // optimisation: the id the pool gave the object, not a search of the pool
    if (!pGtaObject || !pGtaObject->GetIsTypeObject())
        return INVALID_OBJECT_ID;
    uint16 id = ((CObject*)pGtaObject)->m_wNetPoolID;
    return GetAt(id) == pGtaObject ? id : INVALID_OBJECT_ID;
}

void CNetObjectPool::SetPosition(uint16 wObjectID, CVector vecPos)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet || !pNet->pObject)
        return;
    CVehicle::WakeOnObject(pNet->pObject);
    // COMMAND_SET_OBJECT_COORDINATES
    pNet->pObject->Teleport(vecPos, false);
    // a move still running goes on to its target from here
    if (pNet->bIsMoving)
    {
        pNet->vecStart = vecPos;
        pNet->qwMoveStartCounter = SDL_GetPerformanceCounter();
        pNet->fMoveDistance = (pNet->vecTarget - vecPos).Magnitude();
    }
}

void CNetObjectPool::SetRotation(uint16 wObjectID, CVector vecRot)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet || !pNet->pObject)
        return;
    pNet->vecTargetRot = vecRot;
    CVehicle::WakeOnObject(pNet->pObject);
    pNet->pObject->PlaceAt(pNet->pObject->GetPosition(), vecRot);
}

static void StopMotion(NetObject* pNet)
{
    if (CObject* pObject = pNet->pObject)
        pObject->StopMoving();
    pNet->bIsMoving = false;
}

void CNetObjectPool::MoveObject(uint16 wObjectID, CVector vecTarget, float fSpeed, CVector vecTargetRot)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet || !pNet->pObject)
        return;
    CObject* pObject = pNet->pObject;

    // a move still running snaps to its end first
    if (pNet->bIsMoving)
    {
        StopMotion(pNet);
        CMatrix mat(pObject->GetMatrix());
        mat.GetTranslate() = pNet->vecTarget;
        if (pNet->bRotationEnabled)
            pNet->quatTarget.Get(&mat);
        pObject->ApplyScriptMatrix(mat);
    }

    pNet->vecStart = pObject->GetPosition();
    pNet->qwMoveStartCounter = SDL_GetPerformanceCounter();
    pNet->vecTarget = vecTarget;
    pNet->fMoveSpeed = fSpeed;
    pNet->bIsMoving = true;
    if (vecTargetRot.x > OBJECT_MOTION_ROTATION_SENTINEL && vecTargetRot.y > OBJECT_MOTION_ROTATION_SENTINEL && vecTargetRot.z > OBJECT_MOTION_ROTATION_SENTINEL)
    {
        pNet->bRotationEnabled = true;
        pNet->vecTargetRot = vecTargetRot;
        float fX, fY, fZ;
        pObject->GetEulerInverted(&fX, &fY, &fZ);
        pNet->vecTargetEuler.x = CMaths::NormalizeAngle(vecTargetRot.y);
        pNet->vecTargetEuler.y = CMaths::NormalizeAngle(vecTargetRot.x);
        pNet->vecTargetEuler.z = CMaths::NormalizeAngle(vecTargetRot.z);
        pNet->vecEulerDelta.x = CMaths::GetAngleDifference(fX, pNet->vecTargetEuler.x);
        pNet->vecEulerDelta.y = CMaths::GetAngleDifference(fY, pNet->vecTargetEuler.y);
        pNet->vecEulerDelta.z = CMaths::GetAngleDifference(fZ, pNet->vecTargetEuler.z);
        CMatrix rot;
        rot.SetRotate(DEGTORAD(vecTargetRot.x), DEGTORAD(vecTargetRot.y), DEGTORAD(vecTargetRot.z));
        pNet->quatStart.Set(pObject->GetMatrix());
        pNet->quatTarget.Set(rot);
        pNet->quatStart.Normalise();
        pNet->quatTarget.Normalise();
    }
    else
        pNet->bRotationEnabled = false;
    pNet->fMoveDistance = pNet->fTurnDistance = (vecTarget - pObject->GetPosition()).Magnitude();
    if (CPlayerPool* pPlayers = pNetGame->GetPlayerPool())
        if (CLocalPlayer* pLocal = pPlayers->GetLocalPlayer())
            pLocal->ProcessSurfing();
    // sa-mp's ClearBackendFlag8, bit 3 of the physical flags
    pObject->m_nPhysicalFlags.bInfiniteMassFixed = false;
}

void CNetObjectPool::StopObject(uint16 wObjectID)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (pNet)
        StopMotion(pNet);
}

void CNetObjectPool::AttachToVehicle(uint16 wObjectID, uint16 wVehicleID, CVector vecOffset, CVector vecRot)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet)
        return;
    pNet->wAttachedVehicleID = wVehicleID;
    pNet->wAttachedObjectID = INVALID_OBJECT_ID;
    pNet->vecAttachOffset = vecOffset;
    pNet->vecAttachRot = vecRot;
    ProcessAttachment(pNet);
}

void CNetObjectPool::AttachToObject(uint16 wObjectID, uint16 wParentID, CVector vecOffset, CVector vecRot, bool bSyncRotation)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet)
        return;
    pNet->wAttachedObjectID = wParentID;
    pNet->wAttachedVehicleID = INVALID_VEHICLE_ID;
    pNet->vecAttachOffset = vecOffset;
    pNet->vecAttachRot = vecRot;
    pNet->bSyncRotation = bSyncRotation;
    ProcessAttachment(pNet);
}

void CNetObjectPool::SetMaterial(uint16 wObjectID, uint8 byteIndex, int iModel, const char* szTxd, const char* szTexture, uint32 dwColor)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet || byteIndex >= MAX_OBJECT_MATERIALS)
        return;
    // as sa-mp's CObject::SetMaterial, a model without model info leaves the slot alone
    if (iModel > 0 && (iModel >= 20000 || !CModelInfo::GetModelInfo(iModel)))
        return;
    NetObjectMaterial* pMat = &pNet->Materials[byteIndex];
    ObjectMaterialRelease(pNet, pMat);
    delete[] pMat->szText;
    pMat->szText = nullptr;
    pMat->byteType = 1;
    pMat->iModel = iModel;
    // only a real model brings a texture, a negative one is colour only, model 0 is the shared blanktex
    if (iModel < 0)
        szTxd = szTexture = "";
    else if (iModel == 0)
        szTxd = szTexture = "blanktex";
    strncpy(pMat->szTxd, szTxd ? szTxd : "", sizeof(pMat->szTxd) - 1);
    strncpy(pMat->szTexture, szTexture ? szTexture : "", sizeof(pMat->szTexture) - 1);
    pMat->dwColor = dwColor;
    ObjectMaterialApply(pNet, pMat);
}

void CNetObjectPool::SetMaterialText(uint16 wObjectID, uint8 byteIndex, uint8 byteMaterialSize, const char* szFont, uint8 byteFontSize, uint8 byteBold, uint32 dwFontColor,
                                     uint32 dwBackgroundColor, uint8 byteAlignment, const char* szText)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet || byteIndex >= MAX_OBJECT_MATERIALS)
        return;
    NetObjectMaterial* pMat = &pNet->Materials[byteIndex];
    const bool bKeepsText = ObjectMaterialKeepsText(pMat);
    if (!bKeepsText)
        ObjectMaterialRelease(pNet, pMat);
    delete[] pMat->szText;
    size_t len = szText ? strlen(szText) : 0;
    pMat->szText = new char[len + 1];
    memcpy(pMat->szText, szText ? szText : "", len + 1);
    pMat->byteType = 2;
    pMat->byteMaterialSize = byteMaterialSize;
    strncpy(pMat->szFont, szFont ? szFont : "", sizeof(pMat->szFont) - 1);
    pMat->byteFontSize = byteFontSize;
    pMat->byteBold = byteBold;
    pMat->dwFontColor = dwFontColor;
    pMat->dwBackgroundColor = dwBackgroundColor;
    pMat->byteAlignment = byteAlignment;
    if (bKeepsText)
        pMat->bTextDrawn = false;
    else
        ObjectMaterialApply(pNet, pMat);
}

void CNetObjectPool::SetNoCameraCol(uint16 wObjectID)
{
    NetObject* pNet = GetSlot(wObjectID);
    if (!pNet || !pNet->pObject)
        return;
    pNet->pObject->SetNoCameraCollision(&pNet->ObjectInfo);
}

void CNetObjectPool::ProcessAttachment(NetObject* pNetObject)
{
    CObject* pObject = pNetObject->pObject;
    if (!pObject)
        return;
    if (pObject->m_pAttachToEntity)
    {
        // AttachObjectToObject without SyncRotation: the object keeps its own world rotation while it follows the
        // parent, so the attach rotation is redone against the parent every frame
        if (!pNetObject->bSyncRotation && pNetObject->wAttachedObjectID != INVALID_OBJECT_ID)
            pObject->UpdateAttachRotation(pNetObject->vecAttachRot);
        return;
    }

    CEntity* pParent = nullptr;
    if (pNetObject->wAttachedVehicleID != INVALID_VEHICLE_ID)
        pParent = (CEntity*)pNetGame->GetVehiclePool()->GetAt(pNetObject->wAttachedVehicleID);
    else if (pNetObject->wAttachedObjectID != INVALID_OBJECT_ID)
        pParent = (CEntity*)GetAt(pNetObject->wAttachedObjectID);
    if (!pParent)
        return;

    pObject->AttachToEntityDeg(pParent, pNetObject->vecAttachOffset, pNetObject->vecAttachRot);
}

// the motion half of sa-mp's CObject::Process. placed where the clock says the move is, between where it
// started and its target, with the move speed the game reads (surfing) set to it, so it moves and arrives as the
// server has it at any frame rate as at 30 fps
void CNetObjectPool::ProcessMovement(NetObject* pNetObject)
{
    CObject* pObject = pNetObject->pObject;
    if (!pObject)
    {
        pNetObject->bIsMoving = false;
        return;
    }

    CMatrix mat(pObject->GetMatrix());
    double dSeconds = (double)(SDL_GetPerformanceCounter() - pNetObject->qwMoveStartCounter) / (double)SDL_GetPerformanceFrequency();
    double dTravelled = dSeconds * pNetObject->fMoveSpeed;
    if (dTravelled >= pNetObject->fMoveDistance)
    {
        mat.GetTranslate() = pNetObject->vecTarget;
        if (pNetObject->bRotationEnabled)
            pNetObject->quatTarget.Get(&mat);
        pObject->ApplyScriptMatrix(mat);
        StopMotion(pNetObject);
        return;
    }

    float fProgress = (float)(dTravelled / pNetObject->fMoveDistance);
    CVector vecDelta = pNetObject->vecTarget - pNetObject->vecStart;
    // game move speed is per 1/50 s
    pObject->m_vecMoveSpeed = vecDelta * (pNetObject->fMoveSpeed / pNetObject->fMoveDistance / TIMER_STEPS_PER_SECOND);
    mat.GetTranslate() = pNetObject->vecStart + vecDelta * fProgress;
    if (pNetObject->bRotationEnabled)
    {
        // put further away than it began it waits with the turn, sa-mp's went past the start
        fProgress = CMaths::Max(0.0f, 1.0f - pNetObject->fMoveDistance * (1.0f - fProgress) / pNetObject->fTurnDistance);
        float fX, fY, fZ;
        pObject->GetEulerInverted(&fX, &fY, &fZ);
        float fDesired = pNetObject->vecTargetEuler.z - (1.0f - fProgress) * pNetObject->vecEulerDelta.z;
        float fTurn = CMaths::GetAngleDifference(fZ, fDesired) * 0.01f;
        if (fTurn > 0.001f)
            fTurn = 0.001f;
        else if (fTurn < -0.001f)
            fTurn = -0.001f;
        pObject->m_vecTurnSpeed = CVector(0.0f, 0.0f, fTurn);
        CGameQuaternion quat;
        quat.Slerp(pNetObject->quatStart, pNetObject->quatTarget, fProgress);
        quat.Normalise();
        quat.Get(&mat);
    }
    pObject->ApplyScriptMatrix(mat);
}

// one off its hours isn't drawn, what stands on it still does
void CNetObjectPool::ProcessHours(NetObject* pNetObject)
{
    CObject* pObject = pNetObject->pObject;
    if ((!pNetObject->nHourOn && !pNetObject->nHourOff) || !pObject)
        return;
    const bool bHidden = !CClock::GetIsTimeInRange(pNetObject->nHourOn, pNetObject->nHourOff);
    // it may be broken, that's hidden too and stays so
    if (bHidden != pNetObject->bHidden && (pNetObject->bHidden || pObject->m_nFlags.bIsVisible))
    {
        pNetObject->bHidden = bHidden;
        pObject->m_nFlags.bIsVisible = !bHidden;
    }
}

void CNetObjectPool::Process()
{
    for (int i = 0; i <= GetLastId(); i++)
    {
        NetObject* pNet = GetSlot(i);
        if (!pNet)
            continue;
        ProcessHours(pNet);
        // an attached object only follows its parent
        if (pNet->wAttachedVehicleID != INVALID_VEHICLE_ID || pNet->wAttachedObjectID != INVALID_OBJECT_ID)
        {
            ProcessAttachment(pNet);
            continue;
        }
        if (pNet->bIsMoving)
            ProcessMovement(pNet);
    }
}
