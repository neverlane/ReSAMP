#include "PedSpecialActions.h"

#include "../Animation/AnimManager.h"
#include "../Animation/PedAnims.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/ScriptAudioEvents.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../GUI/ClientConfig.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/PlayerPool.h"
#include "../Renderer/MBlur.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/Effects/FxManager.h"
#include "../Renderer/World/Effects/FxSystem.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../World/Objects/Object.h"
#include "../World/World.h"
#include "IK/IKChain.h"
#include "Input/Pad.h"
#include "Ped.h"
#include "PedIntelligence.h"
#include "PlayerPed.h"
#include "PlayerSlots.h"
#include "Stats.h"
#include "Tasks/TaskAnims.h"
#include "Tasks/TaskAttack.h"
#include "Tasks/TaskBasic.h"
#include "Tasks/TaskJumpFall.h"
#include "Tasks/TaskSecondary.h"
#include "Tasks/TaskTypes.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

struct PedSpecialState
{
    int iStuffType;
    CObject* pStuff;
    FxSystem_c* pPissFx;
    bool bUrinating;
    bool bDancing;
    int iDanceStyle;
    int iLastDanceMove;
    CObject* pChute;
    bool bCuffed;
    bool bCarry;
    CVector vecHeadDir;
    uint32 dwHeadDirTick;
    uint32 dwHeadTaskTick;
    bool bHasSkills;
    float fSkills[NUM_WEAPON_SKILLS];
};

static PedSpecialState s_States[MAX_PLAYER_SLOTS];

// sa-mp's own drunk level, local ped only
static uint32 s_dwDrunkLevel;
static uint32 s_dwDrunkVehicleTick;
static int s_iDrunkShake;

static const char* s_szDanceLibs[4] = {"WOP", "GFUNK", "RUNNINGMAN", "STRIP"};
static const char* s_szDanceLoops[4] = {"DANCE_LOOP", "DANCE_LOOP", "DANCE_LOOP", "STR_Loop_B"};
// sa-mp's move tables: girls, boys (styles 0-2) and the strip set (style 3)
static const char* s_szDanceMoves[3][16] = {
    {"DANCE_G1", "DANCE_G2", "DANCE_G3", "DANCE_G4", "DANCE_G5", "DANCE_G6", "DANCE_G7", "DANCE_G8", "DANCE_G9", "DANCE_G10", "DANCE_G11", "DANCE_G12", "DANCE_G13", "DANCE_G14",
     "DANCE_G15", "DANCE_G16"},
    {"DANCE_B1", "DANCE_B2", "DANCE_B3", "DANCE_B4", "DANCE_B5", "DANCE_B6", "DANCE_B7", "DANCE_B8", "DANCE_B9", "DANCE_B10", "DANCE_B11", "DANCE_B12", "DANCE_B13", "DANCE_B14",
     "DANCE_B15", "DANCE_B16"},
    {"strip_A", "strip_B", "strip_C", "strip_D", "strip_E", "strip_F", "strip_G", "STR_A2B", "STR_B2A", "STR_B2C", "STR_C1", "STR_C2", "STR_C2B", "STR_A2B", "STR_B2C", "STR_C2"}};

static PedSpecialState* GetState(CPed* pPed)
{
    if (!pPed)
        return nullptr;
    int iSlot = FindPlayerSlot(pPed);
    if (iSlot < 0 || iSlot >= MAX_PLAYER_SLOTS)
        return nullptr;
    return &s_States[iSlot];
}

static bool IsFemale(CPed* pPed)
{
    CPedModelInfo* pInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(pPed->m_nModelIndex);
    return pInfo && CPedModelInfo::IsFemaleType(pInfo->GetDefaultPedType());
}

// sa-mp stops a scripted state by teleporting the ped in place, which drops its anim
static void ResetInPlace(CPed* pPed)
{
    pPed->CancelPendingAnimation();
    if (!pPed->m_nPedFlags.bInVehicle)
        pPed->TeleportTo(pPed->GetPosition());
}

bool CPed::HasNamedAnim()
{
    return GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_SIMPLE_NAMED_ANIM) != nullptr;
}

int CPed::GetStuff()
{
    PedSpecialState* s = GetState(this);
    return s ? s->iStuffType : STUFF_NONE;
}

void CPed::GiveStuff(int iType)
{
    PedSpecialState* s = GetState(this);
    if (!s)
        return;
    if (s->pStuff)
        DropStuff();
    int iModel;
    CVector vecOffset;
    switch (iType)
    {
        case STUFF_CIGAR:
            iModel = 1485;
            vecOffset = CVector(0.0f, 0.0f, 0.0f);
            break;
        case STUFF_BEER:
            iModel = 1543;
            vecOffset = CVector(0.05f, 0.03f, -0.3f);
            break;
        case STUFF_WINE:
            iModel = 1486;
            vecOffset = CVector(0.05f, 0.03f, -0.05f);
            break;
        case STUFF_SPRUNK:
            iModel = 1546;
            vecOffset = CVector(0.04f, 0.1f, -0.02f);
            break;
        default:
            return;
    }
    if (!LoadModel(iModel))
        return;
    // COMMAND_CREATE_OBJECT at the ped, then COMMAND_TASK_PICK_UP_OBJECT ped obj x y z 6 16 NULL NULL -1
    CObject* pObject = CObject::Create(iModel, false);
    if (!pObject)
        return;
    pObject->ObjectCreatedBy = MISSION_OBJECT;
    pObject->SetPosition(GetPosition());
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    CWorld::Add(pObject);
    CTask* pTask = new CTaskSimpleHoldEntity(pObject, &vecOffset, 6, 16, ANIM_STD_NUM, ANIM_STD_PED, false);
    GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTask);
    s->pStuff = pObject;
    s->iStuffType = iType;
}

void CPed::DropStuff()
{
    PedSpecialState* s = GetState(this);
    if (!s)
        return;
    if (s->pStuff)
    {
        CTaskSimpleHoldEntity* pHold = GetPedIntelligence()->GetTaskHold(false);
        if (pHold)
            pHold->DropEntity(this, false);
        CObject* pObject = s->pStuff;
        s->pStuff = nullptr;
        CWorld::Remove(pObject);
        CWorld::RemoveReferencesToDeletedObject(pObject);
        delete pObject;
    }
    // only the smoke or drink anim stops with it, sa-mp's teleport in place stopped the ped too
    CTask* pAnim = GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_SIMPLE_NAMED_ANIM);
    rw::Clump* pClump = (rw::Clump*)m_pRwObject;
    if (s->iStuffType && pAnim &&
        (RpAnimBlendClumpGetAssociation(pClump, "smkcig_prtl") || RpAnimBlendClumpGetAssociation(pClump, "dnk_stndM_loop") ||
         RpAnimBlendClumpGetAssociation(pClump, "dnk_stndF_loop")))
        pAnim->MakeAbortable(this, CTask::ABORT_PRIORITY_URGENT, nullptr);
    s->iStuffType = STUFF_NONE;
}

bool CPed::ApplyStuff(bool bLocal, bool bFire)
{
    PedSpecialState* s = GetState(this);
    if (!s || !s->iStuffType)
        return false;
    if (GetWeapon()->m_eWeaponType != WEAPONTYPE_UNARMED)
        SetCurrentWeapon(WEAPONTYPE_UNARMED);
    if (!bLocal || HasNamedAnim() || !bFire)
        return false;
    if (s->iStuffType == STUFF_CIGAR)
    {
        ApplyAnimation("GANGS", "smkcig_prtl", 700.0f, false, false, false, false, 2750);
        return true;
    }
    ApplyAnimation("BAR", IsFemale(this) ? "dnk_stndF_loop" : "dnk_stndM_loop", 4.0f, false, false, false, false, -1);
    // sprunk doesn't make you drunk
    if (s->iStuffType != STUFF_SPRUNK)
        SetDrunkLevel(s_dwDrunkLevel + 1250 > 50000 ? 50000 : s_dwDrunkLevel + 1250);
    return true;
}

bool CPed::IsUrinating()
{
    PedSpecialState* s = GetState(this);
    return s && s->bUrinating;
}

void CPed::StartUrinating(bool bLocal)
{
    PedSpecialState* s = GetState(this);
    if (!s || s->bUrinating)
        return;
    if (bLocal)
        ApplyAnimation("PAULNMAC", "PISS_LOOP", 4.0f, true, false, false, false, -1);
    // COMMAND_CREATE_FX_SYSTEM_ON_CHAR "PETROLCAN" ped 0 0.58 -0.08 0 0.01 0, then COMMAND_PLAY_FX_SYSTEM
    CVector vecPos(0.0f, 0.58f, -0.08f);
    CVector vecDir(0.0f, 0.01f, 0.0f);
    rw::Matrix mat;
    memset(&mat, 0, sizeof(mat));
    g_fx.CreateMatFromVec(&mat, &vecPos, &vecDir);
    char szName[] = "PETROLCAN";
    s->pPissFx = g_fxMan.CreateFxSystem(szName, &mat, GetRwMatrix(), true);
    if (s->pPissFx)
        s->pPissFx->Play();
    s->bUrinating = true;
}

void CPed::StopUrinating()
{
    PedSpecialState* s = GetState(this);
    if (!s || !s->bUrinating)
        return;
    if (s->pPissFx)
    {
        s->pPissFx->Kill();
        s->pPissFx = nullptr;
    }
    ResetInPlace(this);
    s->bUrinating = false;
}

bool CPed::IsDancing()
{
    PedSpecialState* s = GetState(this);
    return s && s->bDancing;
}

int CPed::GetDanceStyle()
{
    PedSpecialState* s = GetState(this);
    return s ? s->iDanceStyle : 0;
}

void CPed::StartDancing(int iStyle, bool bLocal)
{
    PedSpecialState* s = GetState(this);
    if (!s || iStyle < 0 || iStyle > 3)
        return;
    s->bDancing = true;
    s->iDanceStyle = iStyle;
    s->iLastDanceMove = -1;
    if (bLocal)
        ApplyAnimation(s_szDanceLibs[iStyle], s_szDanceLoops[iStyle], 16.0f, true, false, false, false, -1);
}

void CPed::StopDancing()
{
    PedSpecialState* s = GetState(this);
    if (!s)
        return;
    s->bDancing = false;
    ResetInPlace(this);
}

void CPed::ProcessDancing(const CControllerState& pad)
{
    PedSpecialState* s = GetState(this);
    if (!s || !s->bDancing)
        return;
    int iStyle = s->iDanceStyle;
    if (!HasNamedAnim())
        ApplyAnimation(s_szDanceLibs[iStyle], s_szDanceLoops[iStyle], 4.0f, true, false, false, false, 0);
    short sV = pad.LeftStickY, sH = pad.LeftStickX;
    int iMove;
    if (sV > 0)
        iMove = sH < 0 ? 4 : (sH > 0 ? 5 : 0);
    else if (sV < 0)
        iMove = sH < 0 ? 6 : (sH > 0 ? 7 : 1);
    else if (sH < 0)
        iMove = 2;
    else if (sH > 0)
        iMove = 3;
    else
        return;
    if (pad.ButtonCross)
        iMove += 8;
    if (s->iLastDanceMove == iMove)
        return;
    s->iLastDanceMove = iMove;
    int iTable = iStyle == 3 ? 2 : (IsFemale(this) ? 0 : 1);
    ApplyAnimation(s_szDanceLibs[iStyle], s_szDanceMoves[iTable][iMove], 4.0f, false, false, false, false, 0);
}

// ---- bone pose overrides (cuffed / carry) ----

// sa-mp's tables of bone quaternions (bone id, x, y, z, w), raw bits kept as sa-mp has them
static const uint32 s_dwCuffedPose[9][5] = {
    {0x00000009, 0xbf2b14fd, 0x3e38cda7, 0xbf38b8e1, 0xbc4c0bdd}, {0x0000000a, 0x3d2bd2b7, 0x3f07455a, 0x3d9ce0fc, 0x3f583090},
    {0x0000000b, 0xbdcc5543, 0x3f0e6245, 0x3e959429, 0x3f4586fd}, {0x0000000c, 0xbf05aa93, 0xbec5dfa8, 0xbee184a1, 0x3f1ea37b},
    {0x0000000d, 0xb97fda40, 0x00000000, 0x3e9b074a, 0x3f73fb8b}, {0x0000000f, 0x3f23e3c1, 0xbe08e326, 0xbf41388b, 0xbd510d39},
    {0x00000010, 0x3c69ff0d, 0xbf01e00d, 0x3de86163, 0x3f5aa876}, {0x00000011, 0x3e027aea, 0xbf0cee39, 0x3ea91eeb, 0x3f418bc6},
    {0x00000012, 0x3f1470da, 0x3eede311, 0xbe784a0e, 0x3f1fb0a3},
};

static const uint32 s_dwCarryPose[12][5] = {
    {0x00000007, 0x3d440e17, 0xbd80895d, 0x3f147b03, 0x3f4f8f69}, {0x00000009, 0xbf24ab2e, 0xbd978a2b, 0xbf3f8cfc, 0xbe140a28},
    {0x0000000e, 0x00000000, 0x00000000, 0x3dee03b4, 0x3f7e43ee}, {0x00000013, 0x397fda40, 0x00000000, 0x3e2d883c, 0x3f7c4c16},
    {0x0000000a, 0xbe05c422, 0x3f0c8440, 0xbde2070c, 0x3f517657}, {0x0000000b, 0x00000000, 0x00000000, 0xbf1f0175, 0x3f48a1cf},
    {0x0000000c, 0xbf7ca3d7, 0xbd98023a, 0x3cdc0336, 0xbe104253}, {0x0000000d, 0xb97fda40, 0x00000000, 0x3e2d883c, 0x3f7c4c16},
    {0x0000000f, 0x3f25b888, 0x3db5097d, 0xbf3d89be, 0xbe21c865}, {0x00000010, 0x3e368944, 0xbf13e76d, 0xbd8b06c4, 0x3f4b2a39},
    {0x00000011, 0x00000000, 0x00000000, 0xbf1228dd, 0x3f522cba}, {0x00000012, 0xbf768134, 0xbd170a3d, 0xbc68101f, 0x3e88a99b},
};

// the interpolated key frame of a bone node, as sa-mp's CPed::GetBoneQuaternion
static rw::Quat* GetBoneQuaternion(CPed* pPed, int iBone)
{
    if (!pPed->m_pRwObject)
        return nullptr;
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
    if (!pHierarchy)
        return nullptr;
    return (rw::Quat*)pHierarchy->interpolator->getInterpFrame(iBone);
}

static void ApplyPoseTable(CPed* pPed, const uint32 (*pTable)[5], int iCount)
{
    for (int i = 0; i < iCount; i++)
    {
        rw::Quat* pQuat = GetBoneQuaternion(pPed, (int)pTable[i][0]);
        if (pQuat)
            memcpy(pQuat, &pTable[i][1], 16);
    }
}

// sa-mp's CPed::ApplySecondaryPose (carry)
static void ApplyCarryPose(CPed* pPed)
{
    ApplyPoseTable(pPed, s_dwCarryPose, 12);
    pPed->UpdateRpHAnim();
}

static void RotateBone(CPed* pPed, int iBone, int iAxis, float fAngle)
{
    static const rw::V3d axes[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    rw::Quat* pQuat = GetBoneQuaternion(pPed, iBone);
    if (pQuat)
        QuatRotate(pQuat, &axes[iAxis], fAngle, rw::COMBINEPOSTCONCAT);
}

// sa-mp's CPed::ApplyDancePose (cuffed)
static void ApplyCuffedPose(CPed* pPed)
{
    ApplyPoseTable(pPed, s_dwCuffedPose, 9);
    float fFactor = 0.0f;
    if (rw::Quat* pRoot = GetBoneQuaternion(pPed, 0))
    {
        rw::V3d vecAxis = {0.0f, 0.0f, 0.0f};
        float fAngle = 0.0f;
        QuatQueryRotate(pRoot, &vecAxis, &fAngle);
        fFactor = 1.0f - vecAxis.z;
    }
    CPedModelInfo* pInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(pPed->m_nModelIndex);
    if (pInfo && pInfo->GetModelType() == MI_TYPE_PED && (pInfo->GetDefaultPedType() == PEDTYPE_CIVFEMALE || pInfo->GetDefaultPedType() == PEDTYPE_PROSTITUTE))
    {
        RotateBone(pPed, 9, 1, -6.25f);
        RotateBone(pPed, 9, 0, 12.5f);
        RotateBone(pPed, 15, 1, 6.25f);
        RotateBone(pPed, 15, 0, -12.5f);
    }
    else if (pInfo && pInfo->GetModelType() == MI_TYPE_PED && pInfo->GetMotionAnimGroup() == 124)
    {
        RotateBone(pPed, 9, 1, 10.0f);
        RotateBone(pPed, 9, 0, 25.0f);
        RotateBone(pPed, 15, 1, -10.0f);
        RotateBone(pPed, 15, 0, -25.0f);
    }
    else
    {
        fFactor = fFactor + 0.25f;
        RotateBone(pPed, 9, 1, fFactor * -5.0f);
        RotateBone(pPed, 9, 0, fFactor * 25.0f);
        RotateBone(pPed, 15, 1, fFactor * 5.0f);
        RotateBone(pPed, 15, 0, fFactor * -25.0f);
    }
    pPed->UpdateRpHAnim();
}

// sa-mp's CPed::ProcessAnimationPose
static void ProcessPedPose(CPed* pPed)
{
    PedSpecialState* s = GetState(pPed);
    if (!s)
        return;
    if (s->bCuffed)
        ApplyCuffedPose(pPed);
    if (s->bCarry)
        ApplyCarryPose(pPed);
}

// sa-mp's CPlayerPool::ProcessPlayerPosesAndAccessories, the poses of every player ped
void ProcessPedPoses()
{
    if (!(pNetGame && pNetGame->GetPlayerPool()))
        return;
    if (CPed* pLocal = GetLocalPed())
        ProcessPedPose(pLocal);
    for (uint16 w = 0; w < MAX_PLAYERS; w++)
    {
        if (!pNetGame->GetPlayerPool()->GetSlotState(w) || w == pNetGame->GetPlayerPool()->GetLocalPlayerID())
            continue;
        if (CPed* pPed = pNetGame->GetPlayerPool()->GetRemotePlayerPed(w))
            ProcessPedPose(pPed);
    }
}

// ---- parachute canopy ----

static void PlayChuteAnim(CObject* pObj, const char* szAnim, float fBlend, bool bLoop)
{
    // COMMAND_PLAY_OBJECT_ANIM with the hold last frame flag
    if (!pObj->m_pRwObject)
        return;
    CAnimBlock* pAnimBlock = CAnimManager::GetAnimationBlock("PARACHUTE");
    CAnimBlendHierarchy* pHier = CAnimManager::GetAnimation(szAnim, pAnimBlock);
    if (!pHier)
        return;
    int32 flags = bLoop ? ABA_FLAG_ISLOOPED : 0;
    if (!RpAnimBlendClumpIsInitialized((rw::Clump*)pObj->m_pRwObject))
        RpAnimBlendClumpInit((rw::Clump*)pObj->m_pRwObject);
    CAnimManager::BlendAnimation((rw::Clump*)pObj->m_pRwObject, pHier, flags, fBlend);
}

// sa-mp's CPed::DestroyParachute: detach and delete the canopy
void CPed::DestroyParachute()
{
    PedSpecialState* s = GetState(this);
    if (!s || !s->pChute)
        return;
    CObject* pObject = s->pChute;
    if (pObject->m_pAttachToEntity)
        pObject->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
    pObject->CleanUpOldReference((CEntity**)&s->pChute);
    s->pChute = nullptr;
    CWorld::Remove(pObject);
    CWorld::RemoveReferencesToDeletedObject(pObject);
    delete pObject;
}

// sa-mp's CPed::OpenParachute: false when the canopy can't be created
static bool OpenParachute(CPed* pPed)
{
    PedSpecialState* s = GetState(pPed);
    if (!s)
        return false;
    if (s->pChute)
        return true;
    if (!LoadModel(3131))
        return false;
    // COMMAND_CREATE_OBJECT
    CBaseModelInfo* pModel = CModelInfo::GetModelInfo(3131);
    pModel->SetAlpha(255);
    CObject* pObject = CObject::Create(3131, false);
    if (!pObject)
        return false;
    pObject->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
    CVector vecPos = pPed->GetPosition();
    vecPos.z += pObject->GetDistanceFromCentreOfMassToBaseOfModel();
    pObject->SetPosition(vecPos);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CWorld::ClearSpaceForMissionEntity(vecPos, pObject);
    CWorld::Add(pObject);
    s->pChute = pObject;
    pObject->RegisterReference((CEntity**)&s->pChute);
    pObject->AttachEntityToEntity(pPed, CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 0.0f));
    pObject->m_nFlags.bIsVisible = false;
    pObject->SetObjectScale(0.0f);
    PlayChuteAnim(pObject, "PARA_OPEN_O", 1000.0f, false);
    pObject->m_nFlags.bIsVisible = true;
    pObject->SetObjectScale(1.0f);
    return true;
}

// sa-mp's CPed::CheckParachuteWeapon: the canopy goes when the ped no longer holds the parachute
void CPed::CheckParachuteWeapon()
{
    PedSpecialState* s = GetState(this);
    if (!s || !s->pChute)
        return;
    if (GetWeapon()->m_eWeaponType == WEAPONTYPE_PARACHUTE)
        return;
    // COMMAND_DETACH_OBJECT and COMMAND_REMOVE_OBJECT_ELEGANTLY
    CObject* pObject = s->pChute;
    if (pObject->m_pAttachToEntity)
        pObject->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
    CObject::CleanUpThisObject(pObject);
    if (pObject->GetRwObject())
        FORLIST(lnk, ((rw::Clump*)pObject->m_pRwObject)->atomics)
    if (!CClumpModelInfo::SetAtomicRendererCB(rw::Atomic::fromClump(lnk), (void*)CVisibilityPlugins::RenderFadingClumpCB))
        break;
    pObject->m_nObjectFlags.bFadeOut = TRUE;
    pObject->CleanUpOldReference((CEntity**)&s->pChute);
    s->pChute = nullptr;
}

// sa-mp's CPed::ProcessParachuteEvent: remote peds mirror the parachute anims on their canopy
void CPed::ProcessParachuteEvent(const char* szName)
{
    if (GetWeapon()->m_eWeaponType != WEAPONTYPE_PARACHUTE)
        return;
    if (!strcmp(szName, "PARA_OPEN"))
    {
        if (!OpenParachute(this))
            return;
        CPed* pLocal = GetLocalPed();
        if (!pLocal)
            return;
        static_assert(SOUND_PARACHUTE_OPEN == 1039, "parachute open sound id");
        const CVector& vecPos = GetPosition();
        const CVector& vecLocal = pLocal->GetPosition();
        CVector vecSound = (vecPos - vecLocal) * 0.1f + vecLocal;
        AudioEngine.ReportMissionAudioEvent(SOUND_PARACHUTE_OPEN, vecSound);
        return;
    }
    const char* szAnim = nullptr;
    bool bLoop = true;
    if (!strcmp(szName, "PARA_DECEL"))
        szAnim = "PARA_DECEL_O";
    else if (!strcmp(szName, "PARA_FLOAT"))
        szAnim = "PARA_FLOAT_O";
    else if (!strcmp(szName, "PARA_STEERR"))
        szAnim = "PARA_STEERR_O";
    else if (!strcmp(szName, "PARA_STEERL"))
        szAnim = "PARA_STEERL_O";
    else if (!strcmp(szName, "PARA_LAND_WATER"))
    {
        szAnim = "PARA_LAND_WATER_O";
        bLoop = false;
    }
    if (szAnim && OpenParachute(this))
        PlayChuteAnim(GetState(this)->pChute, szAnim, 1.0f, bLoop);
}

bool CPed::IsCuffed()
{
    PedSpecialState* s = GetState(this);
    return s && s->bCuffed;
}

void CPed::SetCuffed(bool bOn)
{
    PedSpecialState* s = GetState(this);
    if (s)
        s->bCuffed = bOn;
}

bool CPed::IsCarrying()
{
    PedSpecialState* s = GetState(this);
    return s && s->bCarry;
}

void CPed::SetCarrying(bool bOn)
{
    PedSpecialState* s = GetState(this);
    if (s)
        s->bCarry = bOn;
}

void CPed::BlockInput(CControllerState& pad)
{
    PedSpecialState* s = GetState(this);
    if (!s || (!s->bCuffed && !s->bCarry))
        return;
    pad.ButtonCross = 0;
    if (s->bCarry)
    {
        pad.ButtonSquare = 0;
        pad.ShockButtonL = 0;
    }
    // both also keep the ped unarmed
    if (GetWeapon()->m_eWeaponType != WEAPONTYPE_UNARMED)
        SetCurrentWeapon(WEAPONTYPE_UNARMED);
}

bool CPed::HasJetpack()
{
    return GetPedIntelligence()->GetTaskJetPack() != nullptr;
}

void CPed::SetJetpack(bool bOn)
{
    if (m_nPedFlags.bInVehicle)
        return;
    CPedIntelligence* pIntel = GetPedIntelligence();
    if (bOn && !pIntel->GetTaskJetPack())
        pIntel->AddTaskPrimary(new CTaskSimpleJetPack(nullptr, 10.0f, 0, nullptr), false);
    else if (!bOn && pIntel->GetTaskJetPack())
        pIntel->GetTaskJetPack()->DropJetPack(this);
}

bool CPed::UsingCellphone()
{
    return GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
}

void CPed::SetCellphone(bool bOn)
{
    CPedIntelligence* pIntel = GetPedIntelligence();
    if (bOn && !UsingCellphone())
        pIntel->AddTaskPrimary(new CTaskComplexUseMobilePhone(-1), false);
    else if (!bOn && UsingCellphone())
        ((CTaskComplexUseMobilePhone*)pIntel->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE))->Stop(this);
}

bool CPed::HasHandsUp()
{
    return GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_SIMPLE_HANDS_UP);
}

void CPed::SetHandsUp(bool bOn)
{
    if (m_nPedFlags.bInVehicle)
        return;
    CPedIntelligence* pIntel = GetPedIntelligence();
    if (bOn && !HasHandsUp())
        pIntel->AddTaskPrimary(new CTaskSimpleHandsUp(-1), false);
    else if (!bOn && HasHandsUp())
        ResetInPlace(this);
}

bool CPed::HasDriveBy()
{
    CTask* pTask = GetPedIntelligence()->GetTaskManager().GetTask(TASK_PRIORITY_PRIMARY);
    return pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY;
}

bool CPed::StartDriveBy()
{
    if (!m_nPedFlags.bInVehicle || !m_pMyVehicle)
        return false;
    eWeaponType eType = GetWeapon()->m_eWeaponType;
    if (eType == WEAPONTYPE_PARACHUTE)
    {
        SetCurrentWeapon(WEAPONTYPE_UNARMED);
        return false;
    }
    SetCurrentWeapon(eType);
    CTaskSimpleGangDriveBy* pTask = new CTaskSimpleGangDriveBy(300.0f, 20, DRIVEBY_AI_ALL_DIRN, true);
    pTask->SetFromScriptCommand(true);
    GetPedIntelligence()->GetTaskManager().SetTask(pTask, TASK_PRIORITY_PRIMARY, false);
    return true;
}

void CPed::StopDriveBy()
{
    if (HasDriveBy())
        GetPedIntelligence()->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_PRIMARY, false);
}

void CPed::ProcessHead(const CVector& vecAimFront, int iTime)
{
    PedSpecialState* s = GetState(this);
    if (!s || s->iStuffType || !g_bHeadMove)
        return;
    uint32 dwNow = TickCount();
    if (dwNow - s->dwHeadDirTick > 1000)
    {
        s->dwHeadDirTick = dwNow;
        s->vecHeadDir = vecAimFront * 20.0f;
    }
    if (dwNow - s->dwHeadTaskTick > 200)
    {
        s->dwHeadTaskTick = dwNow;
        CVector vecTarget = GetPosition() + s->vecHeadDir;
        rw::V3d target = {vecTarget.x, vecTarget.y, vecTarget.z};
        char szID[] = "FollowPedSA";
        g_ikChainMan.LookAt(szID, this, nullptr, iTime, -1, &target, false, 0.1f, 500, 3, false);
    }
}

void CPed::SetFightingStyle(int iStyle)
{
    m_nExtraMeleeCombo = (uint8)iStyle;
    m_nExtraMeleeComboFlags = 6;
}

uint32 GetDrunkLevel()
{
    return s_dwDrunkLevel;
}

void SetDrunkLevel(uint32 dwLevel)
{
    s_dwDrunkLevel = dwLevel;
}

// as COMMAND_SET_PLAYER_DRUNKENNESS, only touched on change so scripted drunk visuals survive at 0
static void SetDrunkShake(int iShake)
{
    if (iShake == s_iDrunkShake)
        return;
    s_iDrunkShake = iShake;
    CWorld::Players[0].PlayerPedData.m_nDrunkenness = (uint8)iShake;
    CWorld::Players[0].PlayerPedData.m_bFadeDrunkenness = false;
    if (!iShake)
        CMBlur::ClearDrunkBlur();
}

void ProcessDrunk(CPed* pPed)
{
    int iLevel = (int)s_dwDrunkLevel;
    if (iLevel <= 2000)
    {
        if (iLevel > 0)
            s_dwDrunkLevel--;
        SetDrunkShake(0);
        return;
    }
    int iShake = (int)(iLevel * 0.02f);
    if (iShake > 250)
        iShake = 250;
    else if (iShake < 5)
        iShake = 0;
    SetDrunkShake(iShake);

    // drunk steering: random yaw kicks on the driven vehicle every 200ms
    if (pPed && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
    {
        CVehicle* pVehicle = pPed->m_pMyVehicle;
        uint32 dwNow = TickCount();
        if (!s_dwDrunkVehicleTick || dwNow - s_dwDrunkVehicleTick > 200)
        {
            float fDelta = 0.0f;
            int iOutcome = rand() % 40;
            if (iOutcome >= 20)
            {
                fDelta = iLevel < 5000 ? 0.012f : 0.015f;
                if (iOutcome <= 30)
                    fDelta = -fDelta;
            }
            const CVector& vecMove = pVehicle->GetMoveSpeed();
            if (fabsf(vecMove.x) > 0.05f || fabsf(vecMove.y) > 0.05f)
            {
                CVector vecTurn = pVehicle->GetTurnSpeed();
                vecTurn.z += fDelta;
                pVehicle->SetTurnSpeed(vecTurn);
            }
            s_dwDrunkVehicleTick = TickCount();
        }
    }
    s_dwDrunkLevel--;
}

void CPed::SetWeaponSkillLevel(int iSkill, uint16 wValue)
{
    if (iSkill < 0 || iSkill >= NUM_WEAPON_SKILLS)
        return;
    if (this == GetLocalPed())
    {
        CStats::StatTypesFloat[WEAPONTYPE_PISTOL_SKILL + iSkill] = (float)wValue; // sa-mp writes the stat directly
        return;
    }
    PedSpecialState* s = GetState(this);
    if (!s)
        return;
    if (!s->bHasSkills)
    {
        // skills never sent keep the local ones, as sa-mp's per player copy starts from them
        for (int i = 0; i < NUM_WEAPON_SKILLS; i++)
            s->fSkills[i] = CStats::GetStatValue(WEAPONTYPE_PISTOL_SKILL + i);
        s->bHasSkills = true;
    }
    s->fSkills[iSkill] = (float)wValue;
}

bool GetPedWeaponSkillStat(CPed* pPed, int iStatIndex, float* pfValue)
{
    int iSkill = iStatIndex - WEAPONTYPE_PISTOL_SKILL;
    if (iSkill < 0 || iSkill >= NUM_WEAPON_SKILLS || pPed == GetLocalPed())
        return false;
    PedSpecialState* s = GetState(pPed);
    if (!s || !s->bHasSkills)
        return false;
    *pfValue = s->fSkills[iSkill];
    return true;
}

void CPed::ResetSpecialState()
{
    PedSpecialState* s = GetState(this);
    if (!s)
        return;
    DropStuff();
    DestroyParachute();
    if (s->pPissFx)
    {
        s->pPissFx->Kill();
        s->pPissFx = nullptr;
    }
    memset(s, 0, sizeof(*s));
}
