#include "EntryExits.h"

#include "../Audio/AudioZones.h"
#include "../Collision/ColStore.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Maths/Rect.h"
#include "../Core/Templates/PtrList.h"
#include "../Core/Templates/QuadTree.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Clothes/Clothes.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/Task.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskGoTo.h"
#include "../Peds/Tasks/TaskSecondary.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Vehicle.h"
#include "Buildings/IplStore.h"
#include "Camera/Camera.h"
#include "Entity/Entity.h"
#include "Entity/Placeable.h"
#include "Game.h"
#include "Garages.h"
#include "Interiors/InteriorManager.h"
#include "Objects/Object.h"
#include "Scene/Effects/SpecialFX.h"
#include "Scene/Renderer.h"
#include "Shopping.h"
#include "Streaming/Streaming.h"
#include "Water/WaterLevel.h"
#include "Weather/Clock.h"
#include "Weather/TimeCycle.h"
#include "World.h"

#include <tracy/Tracy.hpp>

#include <new>
#include <string.h>

CEntryExit* CEntryExit::ms_spawnPoint;
CEntity* CEntryExit::ms_pDoor;
bool CEntryExit::ms_bWarping;
CQuadTreeNode* CEntryExitManager::mp_QuadTree = NULL;
CEntryExit* CEntryExitManager::mp_Active = NULL;
CEntryExitPool* CEntryExitManager::mp_poolEntryExits = NULL;
CEntity* CEntryExitManager::ms_visibleEntityList[ENTRYEXIT_MAX_VISIBLE_ENTITIES];
int32 CEntryExitManager::ms_numVisibleEntities = 0;
int32 CEntryExitManager::ms_oldAreaCode;
int32 CEntryExitManager::ms_exitEnterState;
bool CEntryExitManager::ms_bDisabled;
CEntryExit* CEntryExitManager::ms_entryExitStack[ENTRYEXIT_STACK_SIZE];
int32 CEntryExitManager::ms_entryExitStackPosn;

void CEntryExitManager::Init()
{
    CRect worldBB(-WORLD_HALF_SIZE, -WORLD_HALF_SIZE, WORLD_HALF_SIZE, WORLD_HALF_SIZE);

    mp_QuadTree = new CQuadTreeNode(worldBB, ENTRYEXIT_QUADTREE_DEPTH);

    ms_exitEnterState = EE_DOING_NOTHING;
    ms_bDisabled = false;
    ms_entryExitStackPosn = 0;

    mp_poolEntryExits = new CEntryExitPool(NUM_ENTRY_EXITS, "Entry Exits");
}

void CEntryExitManager::Shutdown()
{
    int32 i = mp_poolEntryExits->GetSize();
    while (i--)
    {
        CEntryExit* pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE)
        {
            mp_QuadTree->DeleteItem(pEE);
        }
    }

    delete mp_poolEntryExits;
    mp_poolEntryExits = NULL;

    delete mp_QuadTree;
    mp_QuadTree = NULL;

    ms_entryExitStackPosn = 0;
}

void CEntryExitManager::Update()
{
    ZoneScopedN("CEntryExitManager::Update");
    bool bDisabled = CPad::GetPad(0)->IsDisabled() || ms_bDisabled;

    if (ms_exitEnterState == EE_DOING_NOTHING)
    {
        CPtrListSingleLink Found;
        CRect rect(TheCamera.GetPosition() + ENTRYEXIT_MARKER_AHEAD_DIST * TheCamera.GetMatrix().GetForward(), ENTRYEXIT_MARKER_SEARCH_RANGE);

        mp_QuadTree->GetAllMatching(rect, Found);

        CPtrNode* pLinkNode = Found.GetHeadPtr();
        CEntryExit* pEntryExit;

        while (pLinkNode)
        {
            pEntryExit = (CEntryExit*)pLinkNode->GetPtr();
            if ((pEntryExit->flags & EEFLAG_ENABLED) &&
                ((pEntryExit->pLink && pEntryExit->areacode == CGame::currArea) || (pEntryExit->pLink == NULL && pEntryExit->areacode != CGame::currArea)))
            {
                CVector posn;
                pEntryExit->rect.GetCentre(posn.x, posn.y);
                posn.z = pEntryExit->pz;

                if (TheCamera.IsSphereVisible(posn, ENTRYEXIT_MARKER_VISIBLE_RADIUS) && !bDisabled && CClock::GetIsTimeInRange(pEntryExit->openTime, pEntryExit->shutTime))
                {
                    CVector camToEE = posn - TheCamera.GetPosition();
                    camToEE.z = 0.0f;
                    if (camToEE.MagnitudeSqr() < ENTRYEXIT_MARKER_RANGE * ENTRYEXIT_MARKER_RANGE)
                    {
                        posn.z += ENTRYEXIT_MARKER_Z_OFFSET;
                        C3dMarkers::PlaceMarkerCone((uintptr_t)pEntryExit, posn, ENTRYEXIT_MARKER_SIZE, 255, 255, 0, 255, ENTRYEXIT_MARKER_PERIOD, ENTRYEXIT_MARKER_PULSE_FRACTION,
                                                    ENTRYEXIT_MARKER_ROTATE_RATE, 0);
                    }
                }
            }
            pLinkNode = pLinkNode->GetNextPtr();
        }
    }

    CPed* pPlayerPed = FindPlayerPed();

    if (mp_Active)
    {
        if (mp_Active->TransitionFinished(pPlayerPed))
            mp_Active = NULL;
    }
    else
    {
        CPtrListSingleLink Found;
        CVector Pos3D;

        if (pPlayerPed->m_nPedFlags.bInVehicle)
            Pos3D = pPlayerPed->m_pMyVehicle->GetPosition();
        else
            Pos3D = pPlayerPed->GetPosition();

        mp_QuadTree->GetAllMatching(CVector2D(Pos3D), Found);

        CPtrNode* pLinkNode = Found.GetHeadPtr();
        CEntryExit* pEntryExit;
        bool bInEntryExit = false;

        while (pLinkNode)
        {
            pEntryExit = (CEntryExit*)pLinkNode->GetPtr();
            if (pEntryExit->IsInArea(Pos3D) && (pEntryExit->flags & EEFLAG_ENABLED))
            {
                bInEntryExit = true;
                if (!bDisabled && pEntryExit->TransitionStarted(pPlayerPed))
                {
                    mp_Active = pEntryExit;
                    break;
                }
            }
            pLinkNode = pLinkNode->GetNextPtr();
        }

        if (!bInEntryExit)
        {
            if (ms_exitEnterState == EE_JUST_ENTERED)
                ms_exitEnterState = EE_JUST_ENTERED2;
            else
                ms_exitEnterState = EE_DOING_NOTHING;
        }
    }
}

void CEntryExitManager::SetEnabledByName(const char* p_cName, bool enabled)
{
    SetEntryExitFlag(p_cName, EEFLAG_ENABLED, enabled);
}

void CEntryExitManager::SetEntryExitFlag(const char* pName, uint32 flag, bool bSet)
{
    int32 iSize = mp_poolEntryExits->GetSize();

    for (int32 i = 0; i < iSize; i++)
    {
        if (!mp_poolEntryExits->GetIsFree(i))
        {
            CEntryExit* p_newEntryExit = mp_poolEntryExits->GetSlot(i);

            if (StrNICmp(p_newEntryExit->cTitle, pName, ENTRYEXIT_TITLE_LENGTH) == 0)
            {
                if (bSet)
                    p_newEntryExit->flags |= flag;
                else
                    p_newEntryExit->flags &= ~flag;
            }
        }
    }
}

void CEntryExitManager::SetEnabled(int32 index, bool enabled)
{
    SetEntryExitFlagWithIndex(index, EEFLAG_ENABLED, enabled);
}

void CEntryExitManager::SetEntryExitFlagWithIndex(const int32 index, uint32 flag, bool bSet)
{
    CEntryExit* p_newEntryExit = GetEntryExit(index);

    if (bSet)
        p_newEntryExit->flags |= flag;
    else
        p_newEntryExit->flags &= ~flag;
}

int32 CEntryExitManager::AddOne(float px, float py, float pz, float prot, float wx, float wy, float wz, float spawnx, float spawny, float spawnz, float spawnrot, int32 areacode,
                                int32 flags, int32 extracol, int32 openTime, int32 shutTime, int32 ArgNumRandomPedsToCreate, const char* p_cTitle)
{
    int i;

    CEntryExit* p_newEntryExit = mp_poolEntryExits->New();

    if (p_newEntryExit == NULL)
    {
        CFileMgr::LogError("the map has more than %d doors, the rest is left out", mp_poolEntryExits->GetSize());
        return -1;
    }

    if (flags & EEFLAG_BURGLARY_HOUSE)
    {
        openTime = 0;
        shutTime = ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME;
    }

    if (flags & EEFLAG_RANDOMLY_CLOSED)
    {
        if (CGeneral::GetRandomTrueFalse())
        {
            openTime = 0;
            shutTime = 0;
        }
    }

    // sa-mp: burglary houses stay shut
    if (!(flags & EEFLAG_BURGLARY_HOUSE))
        flags |= EEFLAG_ENABLED;

    p_newEntryExit->rect.left = px - wx * 0.5f;
    p_newEntryExit->rect.bottom = py - wy * 0.5f;
    p_newEntryExit->rect.right = px + wx * 0.5f;
    p_newEntryExit->rect.top = py + wy * 0.5f;
    p_newEntryExit->pz = pz + ENTRYEXIT_RAISE_Z;
    p_newEntryExit->prot = DEGTORAD(prot);
    p_newEntryExit->spawnx = spawnx;
    p_newEntryExit->spawny = spawny;
    p_newEntryExit->spawnz = spawnz + ENTRYEXIT_RAISE_Z;
    p_newEntryExit->spawnrot = spawnrot;
    p_newEntryExit->areacode = areacode;
    p_newEntryExit->extracol = extracol;
    p_newEntryExit->openTime = openTime;
    p_newEntryExit->shutTime = shutTime;
    p_newEntryExit->flags = flags;
    p_newEntryExit->pLink = NULL;

    p_newEntryExit->NumRandomPedsToCreate = ArgNumRandomPedsToCreate;

    if (p_cTitle)
    {
        strncpy(p_newEntryExit->cTitle, p_cTitle, ENTRYEXIT_TITLE_LENGTH);
    }
    else
    {
        p_newEntryExit->cTitle[0] = '\0';
    }

    CVector vecRotated[2];
    vecRotated[0].x = wx * -0.5f;
    vecRotated[0].y = wy * -0.5f;
    vecRotated[0].z = 0.0f;
    vecRotated[1].x = wx * 0.5f;
    vecRotated[1].y = wy * 0.5f;
    vecRotated[1].z = 0.0f;

    CMatrix mat;
    mat.SetRotateZ(prot);

    for (i = 0; i < 2; i++)
    {
        vecRotated[i] = mat * vecRotated[i];
        vecRotated[i].x += px;
        vecRotated[i].y += py;
    }

    CRect actualDim;

    if (vecRotated[0].x < vecRotated[1].x)
    {
        actualDim.left = vecRotated[0].x;
        actualDim.right = vecRotated[1].x;
    }
    else
    {
        actualDim.left = vecRotated[1].x;
        actualDim.right = vecRotated[0].x;
    }

    if (vecRotated[0].y < vecRotated[1].y)
    {
        actualDim.bottom = vecRotated[0].y;
        actualDim.top = vecRotated[1].y;
    }
    else
    {
        actualDim.bottom = vecRotated[1].y;
        actualDim.top = vecRotated[0].y;
    }

    mp_QuadTree->AddItem(p_newEntryExit, actualDim);

    if (p_newEntryExit->flags & EEFLAG_LINK_TO_PAIR)
        LinkEntryExit(p_newEntryExit);

    return mp_poolEntryExits->GetJustIndex(p_newEntryExit);
}

void CEntryExitManager::DeleteOne(int32 index)
{
    if (mp_poolEntryExits->GetIsFree(index))
        return;

    CEntryExit* pEntryExit = mp_poolEntryExits->GetSlot(index);

    mp_QuadTree->DeleteItem(pEntryExit);
    mp_poolEntryExits->Delete(pEntryExit);
}

int32 CEntryExitManager::GetEntryExitIndex(const char* pName, uint8 flagsSet, uint8 flagsClear)
{
    int32 i = mp_poolEntryExits->GetSize();

    while (i--)
    {
        CEntryExit* pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE && (pEE->flags & flagsSet) == flagsSet && (pEE->flags & flagsClear) == 0 && StrNICmp(pEE->cTitle, pName, ENTRYEXIT_TITLE_LENGTH) == 0)
            return i;
    }

    return -1;
}

void CEntryExitManager::LinkEntryExit(CEntryExit* pEntryExit)
{
    // no flag required: the original's EEFLAG_ENABLED truncates to 0 in the byte parameter
    int32 index = GetEntryExitIndex(pEntryExit->cTitle, 0, EEFLAG_LINK_TO_PAIR);
    CEntryExit* pOtherEE;

    if (index != -1)
    {
        pOtherEE = mp_poolEntryExits->GetSlot(index);
        pEntryExit->pLink = pOtherEE;

        if (pOtherEE->pLink == NULL)
            pOtherEE->pLink = pEntryExit;

        pOtherEE->openTime = 0;
        pOtherEE->shutTime = ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME;
    }
}

void CEntryExitManager::PostEntryExitsCreation()
{
    int32 i = mp_poolEntryExits->GetSize();

    while (i--)
    {
        CEntryExit* pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE && (pEE->flags & EEFLAG_LINK_TO_PAIR) && pEE->pLink == NULL)
            LinkEntryExit(pEE);
    }
}

static CEntryExit* gpEntryExitCycle = NULL;

void CEntryExitManager::AddEntryExitToStack(CEntryExit* pEE)
{
    CEntryExit* pSpawnEE = pEE;
    if (pEE->pLink)
        pSpawnEE = pEE->pLink;

    if (ms_entryExitStackPosn > 0 && ms_entryExitStack[ms_entryExitStackPosn - 1] == pSpawnEE)
    {
        ms_entryExitStackPosn--;
    }
    else if (pSpawnEE->areacode == AREA_MAIN_MAP)
    {
        ms_entryExitStackPosn = 0;
    }
    else
    {
        // when every place is taken, the oldest one goes
        if (ms_entryExitStackPosn >= ENTRYEXIT_STACK_SIZE)
        {
            for (int32 i = 1; i < ENTRYEXIT_STACK_SIZE; i++)
                ms_entryExitStack[i - 1] = ms_entryExitStack[i];
            ms_entryExitStackPosn = ENTRYEXIT_STACK_SIZE - 1;
        }
        ms_entryExitStack[ms_entryExitStackPosn++] = pEE;
    }
}

void CEntryExitManager::PlayerPutOutside(CPed* pPlayer)
{
    // as COMMAND_SET_CHAR_AREA_VISIBLE does for the main map
    pPlayer->m_pLastEntryExit = NULL;
    ClearEntryExitStack();
    CTimeCycle::StopExtraColour(false);
}

void CEntryExitManager::GetPositionRelativeToOutsideWorld(CVector& posn)
{
    int32 i = ms_entryExitStackPosn;
    while (i--)
        ms_entryExitStack[i]->GetPositionRelativeToOutsideWorld(posn);
}

bool CEntryExit::IsInArea(const CVector& posn)
{
    if (prot == 0.0f)
    {
        if (rect.IsInside(CVector2D(posn)) && CMaths::Abs(posn.z - pz) < ENTRYEXIT_AREA_HEIGHT)
            return true;
    }
    else
    {
        CVector centre(rect.left + (rect.right - rect.left) * 0.5f, rect.bottom + (rect.top - rect.bottom) * 0.5f, 0.0f);
        CVector relpos = posn - centre;
        CMatrix mat;

        mat.SetRotateZ(prot);

        relpos = mat * relpos;
        relpos += centre;

        if (rect.IsInside(CVector2D(relpos)) && CMaths::Abs(posn.z - pz) < ENTRYEXIT_AREA_HEIGHT)
            return true;
    }

    return false;
}

bool CEntryExit::TransitionStarted(CPed* pPed)
{
    if (!(flags & EEFLAG_ENABLED) || CEntryExitManager::ms_exitEnterState != EE_DOING_NOTHING || !CClock::GetIsTimeInRange(openTime, shutTime))
        return false;

    if (pPed->m_nPedFlags.bInVehicle)
    {
        CVehicle* pVehicle = pPed->m_pMyVehicle;

        if ((pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_CAR && pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE) || (pVehicle->pHandling->mFlags & MF_IS_BIG))
            return false;

        if (!(flags & EEFLAG_CARS_ALLOWED) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            return false;

        if (!(flags & EEFLAG_BIKES_ALLOWED) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            return false;
    }
    else if (flags & EEFLAG_VEHICLES_ONLY)
        return false;

    if (pLink)
    {
        ms_spawnPoint = pLink;
        pLink->pLink = this;
    }
    else
        ms_spawnPoint = this;

    const CVector posn((rect.left + rect.right) * 0.5f, (rect.bottom + rect.top) * 0.5f, pz);
    const CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);
    CVector vec = spawn - posn;

    if (!((CPlayerPed*)pPed)->CanPlayerStartMission())
        return false;

    flags |= EEFLAG_IN_USE;
    ms_pDoor = NULL;
    pPed->m_nPedFlags.bCanExitCar = false;

    if (!(flags & (EEFLAG_SKIP_WALK_IN | EEFLAG_NO_TELEPORT)) && !pPed->m_nPedFlags.bInVehicle)
    {
        if (vec.Magnitude() > ENTRYEXIT_WARP_DIST)
            ms_bWarping = true;
        else
            ms_bWarping = false;

        vec.Normalise();

        static const float fUp = 1.0f;
        static const float fInfront = 1.0f;
        static const float fBehind = 3.0f;
        CVector Source;
        CVector LookAt;

        CEntity* pDoor = CEntryExitManager::FindNearestDoor(*this, ENTRYEXIT_DOOR_RANGE);

        if (pDoor)
        {
            CTask* pTask = new CTaskComplexGotoDoorAndOpen((CObject*)pDoor);
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            ms_pDoor = pDoor;

            vec = pDoor->GetPosition() - posn;
            vec.z = 0.0f;
            vec.Normalise();
        }
        else if (!ms_bWarping)
        {
            CTask* pTask = new CTaskComplexGotoDoorAndOpen(posn, vec * ENTRYEXIT_WALK_IN_DIST + posn);
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
        else
        {
            flags |= EEFLAG_SKIP_WALK_IN;
            return true;
        }

        Source = posn - vec * fBehind;
        Source.z += fUp;
        LookAt = posn + vec * fInfront;

        TheCamera.SetCamPositionForFixedMode(Source, CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(LookAt, CCamera::TRANS_JUMP_CUT, 1);
    }
    else
    {
        if (vec.Magnitude() > ENTRYEXIT_WARP_DIST)
            ms_bWarping = true;
    }

    CPad::GetPad(0)->DisableControlsPedCode();

    if (!pPed->m_nPedFlags.bInVehicle)
    {
        CTask* pTask = new CTaskSimpleUninterruptable();
        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
        pPed->GetPedIntelligence()->AddEvent(event, false);
    }

    return true;
}

bool CEntryExit::TransitionFinished(CPed* pPed)
{
    CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);

    CEntity* pHoldEntity = pPed->GetEntityThatThisPedIsHolding();
    if (pHoldEntity)
        pHoldEntity->SetAreaCode(ms_spawnPoint->areacode);

    if ((flags & (EEFLAG_SKIP_WALK_IN | EEFLAG_NO_TELEPORT)) || pPed->m_nPedFlags.bInVehicle)
    {
        switch (CEntryExitManager::ms_exitEnterState)
        {
            case EE_DOING_NOTHING:
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(ENTRYEXIT_QUICK_FADE_TIME, CCamera::FADE_OUT);
                CEntryExitManager::ms_exitEnterState = EE_CAMERA_FADE;

                CEntryExit* pNameEE = GetEntryExitToDisplayNameOf();
                if (pNameEE)
                    CHud::SetZoneName(TheText.Get(pNameEE->cTitle));
                return false;
            }
            case EE_CAMERA_FADE:
                if (TheCamera.GetFading())
                    return false;
                CEntryExitManager::ms_exitEnterState = EE_JUST_ENTERED;
                return false;
            default:
                CGame::currArea = (eVisibleArea)ms_spawnPoint->areacode;
                CEntryExitManager::ms_numVisibleEntities = 0;
                break;
        }
    }
    else
    {
        CColStore::AddCollisionNeededAtPosn(spawn);
        CIplStore::AddIplsNeededAtPosn(spawn);

        if (ms_bWarping)
        {
            CRenderer::SetIsLoadingPriority(false);
            CStreaming::AddModelsToRequestList(spawn, STRFLAG_LOADSCENE);
            ms_spawnPoint->RequestObjectsInFrustum();
            ThePaths.SetPathsNeededAtPosition(spawn);
        }

        switch (CEntryExitManager::ms_exitEnterState)
        {
            case EE_DOING_NOTHING:
            {
                CEntryExitManager::SetAreaCodeForVisibleObjects();
                CEntryExitManager::ms_exitEnterState = EE_ENTERING;
                CGame::currArea = (eVisibleArea)ms_spawnPoint->areacode;

                return false;
            }
            case EE_ENTERING:
            {
                if (pPed->GetPedIntelligence()->GetTaskPrimary() == NULL ||
                    pPed->GetPedIntelligence()->GetTaskPrimary()->GetTaskType() != CTaskTypes::TASK_COMPLEX_GOTO_DOOR_AND_OPEN)
                {
                    TheCamera.SetFadeColour(0, 0, 0);
                    TheCamera.Fade(ENTRYEXIT_FADE_TIME, CCamera::FADE_OUT);
                    CEntryExitManager::ms_exitEnterState = EE_CAMERA_FADE;
                }

                CEntryExit* pNameEE = GetEntryExitToDisplayNameOf();
                if (pNameEE)
                    CHud::SetZoneName(TheText.Get(pNameEE->cTitle));
                return false;
            }
            case EE_CAMERA_FADE:
                if (TheCamera.GetFading())
                    return false;
                CEntryExitManager::ms_exitEnterState = EE_JUST_ENTERED;
                break;
            default:
                break;
        }
    }

    pPed->SetAreaCode(CGame::currArea);
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pPed->m_pMyVehicle->SetAreaCode(CGame::currArea);

    if (CGame::currArea == AREA_MAIN_MAP)
        pPed->m_pLastEntryExit = NULL;
    else
        pPed->m_pLastEntryExit = this;

    CEntryExitManager::AddEntryExitToStack(this);

    pPed->m_nPedFlags.bCanExitCar = true;
    CPad::GetPad(0)->EnableControlsPedCode();

    if (flags & EEFLAG_NO_TELEPORT)
    {
        ms_spawnPoint->flags &= ~EEFLAG_IN_USE;
        return true;
    }

    TheCamera.SetPosition(spawn);
    TheCamera.RestoreWithJumpCut();
    CAudioZones::Update(true, spawn);
    CWaterLevel::FindNearestWaterAndItsFlow();
    CGarages::CloseHideOutGaragesBeforeSave();
    CEntryExitManager::ResetAreaCodeForVisibleObjects();

    g_interiorMan.SetEntryExitPtr(this);

    CStreaming::LoadAllRequestedModels(false);

    CTimer::Suspend();

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        float farClip = CTimeCycle::FindFarClipForCoors(spawn);
        ((rw::Camera*)TheCamera)->setFarPlane(farClip);
    }

    ms_spawnPoint->RequestObjectsInFrustum();
    CStreaming::LoadScene(spawn);

    CStreaming::LoadAllRequestedModels(false);

    if (g_interiorMan.Update())
    {
        CStreaming::SetLoadVehiclesInLoadScene(false);
        CStreaming::LoadScene(spawn);
        CStreaming::SetLoadVehiclesInLoadScene(true);
    }

    CTimer::Resume();

    CStreaming::ClearFlagForAll(STRFLAG_LOADSCENE);

    if (ms_spawnPoint->extracol <= 0)
        CTimeCycle::StopExtraColour(false);
    else
        CTimeCycle::StartExtraColour(ms_spawnPoint->extracol - 1, false);

    if (pPed->m_nPedFlags.bInVehicle)
    {
        CVector vehicleSpawn = spawn;
        CVehicle* pVehicle = pPed->m_pMyVehicle;

        vehicleSpawn.z -= ENTRYEXIT_RAISE_Z;
        vehicleSpawn.z += pVehicle->GetHeightAboveRoad();

        pVehicle->Teleport(vehicleSpawn, false);
        pVehicle->SetHeading(DEGTORAD(ms_spawnPoint->spawnrot));
    }
    else
    {
        ms_spawnPoint->FindValidTeleportPoint(spawn);

        pPed->Teleport(spawn, false);
        pPed->m_fCurrentHeading = DEGTORAD(ms_spawnPoint->spawnrot);
        pPed->m_fDesiredHeading = pPed->m_fCurrentHeading;
        pPed->SetHeading(pPed->m_fCurrentHeading);
    }

    TheCamera.Fade(ENTRYEXIT_FADE_TIME, CCamera::FADE_IN);

    CWorld::ClearSpaceForMissionEntity(pPed->GetPosition(), pPed);

    if (ms_spawnPoint->flags & EEFLAG_LEAVE_SHOP)
    {
        CShopping::RemoveLoadedShop();
    }
    else if (ms_spawnPoint->flags & EEFLAG_SHOP)
    {
        CShopping::LoadShop(cTitle);

        if (pLink)
            SetFlag(EEFLAG_LEAVE_SHOP);
    }

    CWorld::ManageAllObjectsAndDummies();

    ms_spawnPoint->flags &= ~EEFLAG_IN_USE;

    if (ms_spawnPoint->flags & EEFLAG_DELETE_AFTER_USE)
    {
        int32 index = CEntryExitManager::mp_poolEntryExits->GetJustIndex(ms_spawnPoint);
        CEntryExitManager::DeleteOne(index);
    }

    ((CTaskComplexFacial*)pPed->GetPedIntelligence()->GetTaskSecondaryFacialComplex())->StopAll();

    return true;
}

CEntryExit* CEntryExit::GetEntryExitToDisplayNameOf()
{
    if (ms_spawnPoint->areacode && cTitle[0])
    {
        if (areacode == AREA_MAIN_MAP)
            return this;

        if (CEntryExitManager::ms_entryExitStackPosn > 1 && CEntryExitManager::ms_entryExitStack[CEntryExitManager::ms_entryExitStackPosn - 1] == ms_spawnPoint)
            return CEntryExitManager::ms_entryExitStack[CEntryExitManager::ms_entryExitStackPosn - 2];

        return this;
    }

    return NULL;
}

void CEntryExit::RequestObjectsInFrustum()
{
    CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);
    CRenderer::RequestObjectsInDirection(spawn, spawnrot, STRFLAG_LOADSCENE);
}

void CEntryExit::GetPositionRelativeToOutsideWorld(CVector& posn)
{
    CEntryExit* pSpawnEE = this;
    CVector centre;
    GetCentre(centre);
    if (pLink)
        pSpawnEE = pLink;

    if (pSpawnEE->areacode)
    {
        posn += centre;
        posn -= CVector(pSpawnEE->spawnx, pSpawnEE->spawny, pSpawnEE->spawnz);
    }
}

#define EIGHTH_TURN_ANGLE(i) (((i) * PI * 2.0f) / 8.0f)

bool IsTeleportPointValid(const CVector& initPosn, const CVector& posn)
{
    if (!CWorld::TestSphereAgainstWorld(posn, ENTRYEXIT_TELEPORT_TEST_RADIUS, NULL, true, true, true, true, true, false) &&
        CWorld::GetIsLineOfSightClear(initPosn, posn, true, true, false, true, true, false, false))
        return true;
    return false;
}

void CEntryExit::FindValidTeleportPoint(CVector& posn)
{
    posn = CVector(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);

    if (!CWorld::TestSphereAgainstWorld(posn, ENTRYEXIT_TELEPORT_TEST_RADIUS, NULL, true, true, true, true, true, false))
        return;

    for (int32 i = 0; i < ENTRYEXIT_TELEPORT_NUM_ANGLES; i++)
    {
        float x = CMaths::Cos(EIGHTH_TURN_ANGLE(i)) * ENTRYEXIT_TELEPORT_NEAR_RING;
        float y = CMaths::Sin(EIGHTH_TURN_ANGLE(i)) * ENTRYEXIT_TELEPORT_NEAR_RING;
        CVector newPosn = posn;

        newPosn.x += x;
        newPosn.y += y;
        if (IsTeleportPointValid(posn, newPosn))
        {
            posn = newPosn;
            return;
        }
    }

    for (int32 i = 0; i < ENTRYEXIT_TELEPORT_NUM_ANGLES; i++)
    {
        float x = CMaths::Cos(EIGHTH_TURN_ANGLE(i)) * ENTRYEXIT_TELEPORT_FAR_RING;
        float y = CMaths::Sin(EIGHTH_TURN_ANGLE(i)) * ENTRYEXIT_TELEPORT_FAR_RING;
        CVector newPosn = posn;

        newPosn.x += x;
        newPosn.y += y;
        if (IsTeleportPointValid(posn, newPosn) == true)
        {
            posn = newPosn;
            return;
        }
    }
}

int32 CEntryExitManager::FindNearestEntryExit(const CVector2D& pos, float range, int32 areaLeaving)
{
    CPtrListSingleLink Found;
    const CRect bb(pos, range);
    CVector2D diff, enexpos;
    float fDistance = range * 2.0f;
    float fNewDist;

    mp_QuadTree->GetAllMatching(bb, Found);

    CPtrNode* pLinkNode = Found.GetHeadPtr();
    CEntryExit* pEntryExit;
    CEntryExit* pClosest = NULL;

    while (pLinkNode)
    {
        pEntryExit = (CEntryExit*)pLinkNode->GetPtr();
        pLinkNode = pLinkNode->GetNextPtr();

        int32 areaCode = pEntryExit->areacode;
        if (pEntryExit->pLink)
            areaCode = pEntryExit->pLink->areacode;

        if (areaCode == areaLeaving)
            continue;

        pEntryExit->rect.GetCentre(enexpos.x, enexpos.y);
        diff = pos - enexpos;
        fNewDist = diff.Magnitude();

        if (fNewDist < fDistance)
        {
            pClosest = pEntryExit;
            fDistance = fNewDist;
        }
    }

    if (pClosest)
        return mp_poolEntryExits->GetJustIndex(pClosest);
    return -1;
}

CEntity* CEntryExitManager::FindNearestDoor(const CEntryExit& entryExit, float range)
{
    CEntity* pNearEntities[ENTRYEXIT_DOOR_SEARCH_SIZE];
    CEntity* pResult = NULL;
    int16 numNearEntities;
    float nearestDist = range;

    CVector centre;
    entryExit.rect.GetCentre(centre.x, centre.y);
    centre.z = entryExit.pz;

    CWorld::FindObjectsInRange(centre, range, false, &numNearEntities, ENTRYEXIT_DOOR_SEARCH_SIZE, pNearEntities, false, false, false, true, false);

    while (numNearEntities--)
    {
        CEntity* pEntity = pNearEntities[numNearEntities];

        if (((CPhysical*)pEntity)->m_nPhysicalFlags.bDoorPhysics)
        {
            CVector diff = centre - pEntity->GetPosition();
            float distance = diff.Magnitude();

            if (distance < nearestDist)
            {
                pResult = pEntity;
                nearestDist = distance;
            }
        }
    }

    return pResult;
}

void CEntryExitManager::SetAreaCodeForVisibleObjects()
{
    CEntity* aEntities[ENTRYEXIT_MAX_FRUSTUM_ENTITIES];
    CEntity** pSprEntities = aEntities;
    int32 num = CRenderer::GetObjectsInFrustum(pSprEntities, ENTRYEXIT_MAX_FRUSTUM_ENTITIES, ENTRYEXIT_VISIBLE_OBJECTS_RANGE, NULL);
    CEntity* pPlayer = FindPlayerPed();

    ms_numVisibleEntities = 0;
    while (num-- && ms_numVisibleEntities < ENTRYEXIT_MAX_VISIBLE_ENTITIES)
    {
        if ((*pSprEntities)->GetAreaCode() == CGame::currArea && *pSprEntities != pPlayer)
        {
            ms_visibleEntityList[ms_numVisibleEntities++] = *pSprEntities;
            (*pSprEntities)->SetAreaCode(AREA_EVERYWHERE);
        }
        pSprEntities++;
    }

    ms_oldAreaCode = CGame::currArea;
}

void CEntryExitManager::ResetAreaCodeForVisibleObjects()
{
    while (ms_numVisibleEntities--)
        ms_visibleEntityList[ms_numVisibleEntities]->SetAreaCode(ms_oldAreaCode);
}
