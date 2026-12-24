#include "PedAttachments.h"

#include "../Animation/AnimBlendClumpData.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/ModelUtil.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/ObjectPool.h"
#include "../Network/Pools/PlayerPool.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../World/Objects/Object.h"
#include "../World/Objects/ObjectMaterial.h"
#include "../World/Pools.h"
#include "../World/World.h"
#include "PlayerPed.h"
#include "PlayerSlots.h"

#include <string.h>

struct NetPedAttachment
{
    NET_ATTACHED_OBJECT info;
    NetObject* pNet; // the object, with the material colours for ObjectMaterial.cpp
    int32 iPedRef;   // sa-mp keeps accessories on the ped, they die with it
};

static NetPedAttachment* s_pAttachments[MAX_PLAYERS][MAX_PLAYER_ATTACHED_OBJECTS];
static int s_iHighestPlayer = -1;

static CPed* GetPlayerPed(uint16 wPlayerID)
{
    if (!(pNetGame && pNetGame->GetPlayerPool()))
        return nullptr;
    if (wPlayerID == pNetGame->GetPlayerPool()->GetLocalPlayerID())
        return GetLocalPed();
    return pNetGame->GetPlayerPool()->GetRemotePlayerPed(wPlayerID);
}

static void DestroyAttachment(NetPedAttachment* pAttach)
{
    NetObject* pNet = pAttach->pNet;
    for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        ObjectMaterialRelease(pNet, &pNet->Materials[i]);
    if (CObject* pObject = pNet->pObject)
    {
        CWorld::Remove(pObject);
        CWorld::RemoveReferencesToDeletedObject(pObject);
        delete pObject;
    }
    delete pNet;
    delete pAttach;
}

void PlayerRemoveAttachedObject(uint16 wPlayerID, int iIndex)
{
    if (wPlayerID >= MAX_PLAYERS || iIndex < 0 || iIndex >= MAX_PLAYER_ATTACHED_OBJECTS)
        return;
    if (NetPedAttachment* pAttach = s_pAttachments[wPlayerID][iIndex])
    {
        DestroyAttachment(pAttach);
        s_pAttachments[wPlayerID][iIndex] = nullptr;
    }
}

void PlayerRemoveAllAttachedObjects(uint16 wPlayerID)
{
    for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
        PlayerRemoveAttachedObject(wPlayerID, i);
}

void RemoveAllAttachedObjects()
{
    for (int p = 0; p <= s_iHighestPlayer; p++)
        PlayerRemoveAllAttachedObjects((uint16)p);
    s_iHighestPlayer = -1;
}

// as sa-mp's CPed::AddAccessory
void PlayerAttachObject(uint16 wPlayerID, int iIndex, const NET_ATTACHED_OBJECT* pInfo)
{
    if (wPlayerID >= MAX_PLAYERS || iIndex < 0 || iIndex >= MAX_PLAYER_ATTACHED_OBJECTS)
        return;
    if (pInfo->iBone <= 0 || pInfo->iBone > 18)
        return;
    CPed* pPed = GetPlayerPed(wPlayerID);
    if (!pPed || !pPed->m_pRwObject)
        return;
    PlayerRemoveAttachedObject(wPlayerID, iIndex);

    // sa-mp falls back to 18631 (a question mark) for models it can't create
    int iModel = pInfo->iModel;
    if (iModel < 0 || iModel >= 20000 || !CModelInfo::GetModelInfo(iModel))
        iModel = 18631;
    if (!LoadModel(iModel))
        return;

    // as sa-mp's object constructor with draw distance 200, which goes on an object model
    CBaseModelInfo* pModel = CModelInfo::GetModelInfo(iModel);
    uint8 modelType = pModel->GetModelType();
    if (modelType == MI_TYPE_ATOMIC || modelType == MI_TYPE_TIME || modelType == MI_TYPE_LOD)
        pModel->SetLodDistance(200.0f);
    CObject* pObject = CObject::Create(iModel, false);
    if (!pObject)
        return;
    pObject->ObjectCreatedBy = MISSION_OBJECT;
    pObject->SetPosition(pPed->GetPosition());
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    pObject->SetUsesCollision(false);
    CWorld::Add(pObject);

    NetPedAttachment* pAttach = new NetPedAttachment;
    pAttach->info = *pInfo;
    pAttach->info.iModel = iModel;
    pAttach->iPedRef = CPools::GetPedRef(pPed);
    pAttach->pNet = new NetObject;
    memset(pAttach->pNet, 0, sizeof(NetObject));
    pAttach->pNet->pObject = pObject;
    pAttach->pNet->iModel = iModel;
    pAttach->pNet->wAttachedVehicleID = INVALID_VEHICLE_ID;
    pAttach->pNet->wAttachedObjectID = INVALID_OBJECT_ID;
    // material colours on material 0 and 1, as SetObjectMaterial(-1, index, 0, 0, colour)
    for (int i = 0; i < 2; i++)
    {
        uint32 dwColor = i ? pInfo->dwMaterialColor2 : pInfo->dwMaterialColor1;
        if (!dwColor)
            continue;
        NetObjectMaterial* pMat = &pAttach->pNet->Materials[i];
        pMat->byteType = 1;
        pMat->iModel = -1;
        pMat->dwColor = dwColor;
        ObjectMaterialApply(pAttach->pNet, pMat);
    }
    s_pAttachments[wPlayerID][iIndex] = pAttach;
    if (wPlayerID > s_iHighestPlayer)
        s_iHighestPlayer = wPlayerID;
}

static void PlaceOnBone(CPed* pPed, rw::HAnimHierarchy* pHierarchy, NetPedAttachment* pAttach)
{
    CObject* pObject = pAttach->pNet->pObject;
    AnimBlendFrameData* pFrame = pPed->m_aPedFrames[pAttach->info.iBone];
    if (!pFrame)
        return;
    int32 index = pHierarchy->getIndex(pFrame->boneTag);
    if (index < 0)
        return;
    rw::Matrix mat = pHierarchy->matrices[index];

    // offset in bone space, then the rotations (degrees, zero skipped) and the scale before the bone matrix
    rw::V3d offset = {pAttach->info.vecOffset.x, pAttach->info.vecOffset.y, pAttach->info.vecOffset.z};
    rw::V3d pos;
    rw::V3d::transformPoints(&pos, &offset, 1, &mat);
    mat.pos = pos;
    static const rw::V3d axes[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    const float rot[3] = {pAttach->info.vecRot.x, pAttach->info.vecRot.y, pAttach->info.vecRot.z};
    for (int axis = 0; axis < 3; axis++)
        if (rot[axis] != 0.0f)
            mat.rotate(&axes[axis], rot[axis], rw::COMBINEPRECONCAT);
    rw::V3d scale = {pAttach->info.vecScale.x, pAttach->info.vecScale.y, pAttach->info.vecScale.z};
    mat.scale(&scale, rw::COMBINEPRECONCAT);

    CMatrix newMatrix;
    newMatrix.UpdateMatrix(&mat);
    CWorld::Remove(pObject);
    pObject->SetMatrix(newMatrix);
    pObject->UpdateRwFrame();
    CWorld::Add(pObject);
}

// the objects of players that left or whose ped went away. sa-mp does this in ProcessAccessories, after
// the render list is built, here it runs with the network so a deleted object isn't left in it
void RemoveStaleAttachedObjects()
{
    if (!(pNetGame && pNetGame->GetPlayerPool()))
        return;
    for (int p = 0; p <= s_iHighestPlayer; p++)
    {
        uint16 wPlayerID = (uint16)p;
        bool bAny = false;
        for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
            if (s_pAttachments[p][i])
                bAny = true;
        if (!bAny)
            continue;
        // a player that left takes its objects with it
        if (wPlayerID != pNetGame->GetPlayerPool()->GetLocalPlayerID() && !pNetGame->GetPlayerPool()->GetSlotState(wPlayerID))
        {
            PlayerRemoveAllAttachedObjects(wPlayerID);
            continue;
        }
        CPed* pPed = GetPlayerPed(wPlayerID);
        // as sa-mp's CPed::Destroy, a removed or respawned ped deletes the objects it carried
        for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
        {
            NetPedAttachment* pAttach = s_pAttachments[p][i];
            if (pAttach && (!pPed || CPools::GetPedRef(pPed) != pAttach->iPedRef))
                PlayerRemoveAttachedObject(wPlayerID, i);
        }
    }
}

// as sa-mp's CPed::ProcessAccessories, run for each player from CPlayerPool::ProcessPlayerPosesAndAccessories
void ProcessAttachedObjects()
{
    if (!(pNetGame && pNetGame->GetPlayerPool()))
        return;
    for (int p = 0; p <= s_iHighestPlayer; p++)
    {
        uint16 wPlayerID = (uint16)p;
        bool bAny = false;
        for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
            if (s_pAttachments[p][i])
                bAny = true;
        if (!bAny)
            continue;
        CPed* pPed = GetPlayerPed(wPlayerID);
        rw::HAnimHierarchy* pHierarchy = nullptr;
        if (pPed && pPed->m_pRwObject)
        {
            pPed->UpdateRpHAnim();
            pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
        }
        for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
        {
            NetPedAttachment* pAttach = s_pAttachments[p][i];
            if (!pAttach || !pAttach->pNet->pObject)
                continue;
            if (!pHierarchy)
            {
                // sa-mp parks them at the origin while the ped has no model
                CObject* pObject = pAttach->pNet->pObject;
                CWorld::Remove(pObject);
                pObject->SetPosition(CVector(0.0f, 0.0f, 0.0f));
                pObject->UpdateRwMatrix();
                pObject->UpdateRwFrame();
                CWorld::Add(pObject);
                continue;
            }
            PlaceOnBone(pPed, pHierarchy, pAttach);
        }
    }
}

NET_ATTACHED_OBJECT* GetLocalAttachedObject(int iIndex, CObject** ppObject, CMatrix* pBoneMatrix)
{
    if (!(pNetGame && pNetGame->GetPlayerPool()) || iIndex < 0 || iIndex >= MAX_PLAYER_ATTACHED_OBJECTS)
        return nullptr;
    uint16 wPlayerID = pNetGame->GetPlayerPool()->GetLocalPlayerID();
    if (wPlayerID >= MAX_PLAYERS)
        return nullptr;
    NetPedAttachment* pAttach = s_pAttachments[wPlayerID][iIndex];
    if (!pAttach)
        return nullptr;
    if (ppObject)
        *ppObject = pAttach->pNet->pObject;
    if (pBoneMatrix)
    {
        pBoneMatrix->SetUnity();
        CPed* pPed = GetPlayerPed(wPlayerID);
        rw::HAnimHierarchy* pHierarchy = pPed && pPed->m_pRwObject ? GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject) : nullptr;
        AnimBlendFrameData* pFrame = pHierarchy ? pPed->m_aPedFrames[pAttach->info.iBone] : nullptr;
        int32 index = pFrame ? pHierarchy->getIndex(pFrame->boneTag) : -1;
        if (index >= 0)
        {
            rw::Matrix mat = pHierarchy->matrices[index];
            pBoneMatrix->UpdateMatrix(&mat);
        }
    }
    return &pAttach->info;
}
