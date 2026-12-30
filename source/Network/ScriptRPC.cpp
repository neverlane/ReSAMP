#include "ScriptRPC.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/AudioStream.h"
#include "../Audio/Entities/AEPoliceScannerAudioEntity.h"
#include "../Collision/ColStore.h"
#include "../FrontEnd/Messages.h"
#include "../GUI/Gui.h"
#include "../ModelInfo/ModelUtil.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedAttachments.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedSpecialActions.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PlayerSlots.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Peds/Wanted.h"
#include "../Renderer/MBlur.h"
#include "../Scripts/Native/World.h"
#include "../Vehicles/Train.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Explosion.h"
#include "../Weapons/Weapon.h"
#include "../World/Buildings/RemovedBuildings.h"
#include "../World/Camera/Camera.h"
#include "../World/Camera/ScriptCamera.h"
#include "../World/EntryExits.h"
#include "../World/Game.h"
#include "../World/Objects/Object.h"
#include "../World/Shopping.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "LocalPlayer.h"
#include "NetGame.h"
#include "Pools/ActorPool.h"
#include "Pools/GangZonePool.h"
#include "Pools/MenuPool.h"
#include "Pools/ObjectPool.h"
#include "Pools/PlayerPool.h"
#include "Pools/TextDrawPool.h"
#include "Pools/VehiclePool.h"
#include "RemotePlayer.h"
#include "RpcQueue.h"
#include "Transport/NetMessages.h"

#include <string.h>

static CLocalPlayer* LocalPlayer()
{
    return pNetGame->GetPlayerPool()->GetLocalPlayer();
}

// the local one's or a remote's, null without one
static CPlayerPed* GetPlayerPed(uint16 nPlayer)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (nPlayer == pPlayerPool->GetLocalPlayerID())
        return GetLocalPed();
    CRemotePlayer* pRemote = pPlayerPool->GetAt(nPlayer);
    return pRemote ? pRemote->GetPlayerPed() : nullptr;
}

// bCreate: CreateObject's, where models above 20000 are none too
static void SetMaterials(uint16 nObject, const std::vector<SObjectMaterial>& materials, bool bCreate)
{
    CNetObjectPool* pObjectPool = pNetGame->GetObjectPool();
    for (const SObjectMaterial& material : materials)
    {
        if (material.bText)
        {
            pObjectPool->SetMaterialText(nObject, material.nIndex, material.nSize, material.font.c_str(), material.nFontSize, material.bBold, material.nColor, material.nBackColor,
                                         material.nAlign, material.text.c_str());
            continue;
        }
        const int nModel = (material.nModel == 0xFFFF || (bCreate && material.nModel > 20000)) ? -1 : material.nModel;
        pObjectPool->SetMaterial(nObject, material.nIndex, nModel, material.txd.c_str(), material.texture.c_str(), material.nColor);
    }
}

static void Apply(const SSetPlayerName& call)
{
    // sa-mp renames a remote only on status 1 but always takes the local name
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (call.nStatus == 1)
        pPlayerPool->SetPlayerName(call.nPlayer, call.name.c_str());
    if (call.nPlayer == pPlayerPool->GetLocalPlayerID())
        pPlayerPool->SetLocalPlayerName(call.name.c_str());
}

// the world goes on for a while around the map, but far off (an unset coordinate's 2147483647) there's nothing to stand
// on and the coordinates are too coarse to move by
static bool IsPlaceable(const CVector& vecPos)
{
    return fabsf(vecPos.x) <= 20000.0f && fabsf(vecPos.y) <= 20000.0f && fabsf(vecPos.z) <= 1000000.0f;
}

static void Apply(const SSetPlayerPosition& call)
{
    if (!IsPlaceable(call.vecPos))
        return;
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed)
        return;
    LocalPlayer()->ClearSurfing();
    pPed->TeleportTo(call.vecPos);
}

static void Apply(const SSetPlayerPositionFindZ& call)
{
    if (!IsPlaceable(call.vecPos))
        return;
    // 02ce GET_GROUND_Z_FOR_3D_COORD: the ground below the given point
    CVector vecPos = call.vecPos;
    vecPos.z = CWorld::FindGroundZFor3DCoord(vecPos.x, vecPos.y, vecPos.z, nullptr, nullptr) + 1.5f;
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed)
        return;
    LocalPlayer()->ClearSurfing();
    pPed->TeleportTo(vecPos);
}

static void Apply(const SSetPlayerHealth& call)
{
    if (CPlayerPed* pPed = GetLocalPed())
        pPed->m_nHealth = call.fHealth;
}

static void Apply(const SSetPlayerArmor& call)
{
    if (CPlayerPed* pPed = GetLocalPed())
        pPed->m_nArmour = call.fArmour;
}

static void Apply(const STogglePlayerControllable& call)
{
    pNetGame->SetPlayerControllable(call.bControllable != 0);
}

static void Apply(const SPlaySound& call)
{
    NetPlaySound(call.nSound, call.vecPos);
}

static void Apply(const SSetPlayerWorldBounds& call)
{
    memcpy(pNetGame->GetSettings()->fWorldBoundaries, call.aBounds, sizeof(call.aBounds));
}

static void Apply(const SGivePlayerMoney& call)
{
    CWorld::Players[0].Score += call.nAmount;
}

static void Apply(const SResetPlayerMoney&)
{
    // sa-mp's CGame::ResetMoney is ADD_SCORE(-money): the hud counter rolls down
    CWorld::Players[0].Score = 0;
}

static void Apply(const SSetPlayerFacingAngle& call)
{
    if (CPlayerPed* pPed = GetLocalPed())
        pPed->SetHeadingDeg(call.fAngle);
}

static void Apply(const SResetPlayerWeapons&)
{
    if (CPlayerPed* pPed = GetLocalPed())
        pPed->ClearWeapons();
}

static void Apply(const SGivePlayerWeapon& call)
{
    // sa-mp's CPed::GiveWeapon: unknown ids refused, so no weapon info lookup past the table
    if (CPlayerPed* pPed = GetLocalPed())
        pPed->GiveAndArmWeapon(call.nWeapon, call.nAmmo);
}

static void Apply(const SSetPlayerArmedWeapon& call)
{
    CPlayerPed* pPed = GetLocalPed();
    if (call.nWeapon >= 0 && call.nWeapon < 47 && pPed)
        pPed->SetArmedWeapon(call.nWeapon);
}

static void Apply(const SSetPlayerAmmo& call)
{
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed)
        return;
    // sa-mp's CPed::SetWeaponAmmo: only the first slot holding that weapon, total ammo only
    for (int i = 0; i < NUM_WEAPON_SLOTS; i++)
    {
        if (pPed->m_WeaponSlots[i].m_eWeaponType == call.nWeapon)
        {
            pPed->m_WeaponSlots[i].m_nAmmoTotal = call.nAmmo;
            break;
        }
    }
}

static void Apply(const SSetPlayerDrunkLevel& call)
{
    // the local player's drunk level drives visuals and steering (ProcessDrunk)
    SetDrunkLevel(call.nLevel);
}

static void Apply(const SSetPlayerDrunkVisuals& call)
{
    CWorld::Players[0].PlayerPedData.m_nDrunkenness = (uint8)call.nVisuals;
    CWorld::Players[0].PlayerPedData.m_bFadeDrunkenness = false;
    if (call.nVisuals == 0)
        CMBlur::ClearDrunkBlur();
}

static void Apply(const SSetPlayerDrunkHandling& call)
{
    // as COMMAND_SET_DRUNK_INPUT_DELAY on pad 0, clamped to the steering buffer
    CPad::GetPad(0)->SetDrunkInputDelay(call.nHandling < PAD_DRUNK_BUFFER_SIZE ? (int32)call.nHandling : PAD_DRUNK_BUFFER_SIZE - 1);
}

static void Apply(const SSetPlayerFightingStyle& call)
{
    CPed* pPed = GetPlayerPed(call.nPlayer);
    // as COMMAND_GIVE_MELEE_ATTACK_TO_CHAR(style, 6); sa-mp styles are the melee combo ids
    // 4 normal .. 7 kneehead, 15 grabkick, 16 elbow; anything else would index past the combo table
    const bool bValid = (call.nStyle >= 4 && call.nStyle <= 7) || call.nStyle == 15 || call.nStyle == 16;
    if (pPed && bValid)
    {
        pPed->m_nExtraMeleeCombo = call.nStyle;
        pPed->m_nExtraMeleeComboFlags = 6;
    }
}

static void Apply(const SSetPlayerTeam& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (call.nPlayer == pPlayerPool->GetLocalPlayerID())
        pPlayerPool->GetLocalPlayer()->SetTeam(call.nTeam);
    else if (CRemotePlayer* pRemote = pPlayerPool->GetAt(call.nPlayer))
        pRemote->SetTeam(call.nTeam);
}

static void Apply(const SSetPlayerSkin& call)
{
    const int iModel = LoadSkinModel(call.nModel, call.nCustomSkin);
    if (iModel < 0)
    {
        if (pChatWindow)
            pChatWindow->AddInfoMessage("Warning: SetPlayerSkin %d isn't a valid ped model.", call.nModel);
        return;
    }
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    CPed* pPed = nullptr;
    // sa-mp compares the whole dword with the local id
    if (call.nPlayer == pPlayerPool->GetLocalPlayerID())
        pPed = GetLocalPed();
    else if (CRemotePlayer* pRemote = pPlayerPool->GetAt((uint16)call.nPlayer))
        pPed = pRemote->GetPlayerPed();
    if (pPed)
        pPed->SetSkin(iModel);
}

static void Apply(const SSetSpawnInfo& call)
{
    LocalPlayer()->SetSpawnInfo(&call.spawn, call.nCustomSkin);
}

static void Apply(const SSetPlayerColor& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (call.nPlayer == pPlayerPool->GetLocalPlayerID())
        pPlayerPool->GetLocalPlayer()->SetPlayerColor(call.nColor);
    else if (CRemotePlayer* pRemote = pPlayerPool->GetAt(call.nPlayer))
        pRemote->SetPlayerColor(call.nColor);
}

static void Apply(const SShowPlayerNametag& call)
{
    if (CRemotePlayer* pRemote = pNetGame->GetPlayerPool()->GetAt(call.nPlayer))
        pRemote->ShowNameTag(call.bShow != 0);
}

static void Apply(const SSetPlayerVelocity& call)
{
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed)
        return;
    // sa-mp sets the ped's speed only (never the vehicle's), flipping the standing bits first so it lifts off
    if (pPed->m_nPedFlags.bIsStanding || pPed->m_nPedFlags.bWasStanding)
    {
        pPed->m_nPedFlags.bIsStanding = !pPed->m_nPedFlags.bIsStanding;
        pPed->m_nPedFlags.bWasStanding = !pPed->m_nPedFlags.bWasStanding;
    }
    pPed->SetMoveSpeed(call.vecSpeed);
}

static void Apply(const SSetPlayerInterior& call)
{
    // as COMMAND_SET_AREA_VISIBLE + COMMAND_SET_CHAR_AREA_VISIBLE
    CGame::currArea = call.nInterior;
    CStreaming::RemoveBuildingsNotInArea(call.nInterior);
    if (CPlayerPed* pPed = GetLocalPed())
    {
        pPed->SetAreaCode(call.nInterior);
        if (call.nInterior == AREA_MAIN_MAP)
            CEntryExitManager::PlayerPutOutside(pPed);
        // 04e4 REQUEST_COLLISION at the ped
        CColStore::RequestCollision(CVector(pPed->GetPosition().x, pPed->GetPosition().y, 0.0f), CGame::currArea);
    }
}

static void Apply(const SSetPlayerWantedLevel& call)
{
    // only the hud stars are left of the wanted system
    if (CWanted* pWanted = FindPlayerWanted())
        pWanted->SetWantedLevel(call.nLevel);
}

static void Apply(const SSetPlayerSpecialAction& call)
{
    LocalPlayer()->ApplySpecialAction(call.nAction);
}

static void Apply(const SForceClassSelection&)
{
    LocalPlayer()->ReturnToClassSelection();
}

static void Apply(const SEnableStuntBonus& call)
{
    CScriptWorld::SetStuntBonusEnabled(call.bEnable);
}

static void Apply(const SSetPlayerWidescreen& call)
{
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Widescreen = %i", (int)call.bOn);
    if (call.bOn)
        TheCamera.SetWideScreenOn();
    else
        TheCamera.SetWideScreenOff();
}

static void Apply(const SSetPlayerShopName& call)
{
    // sa-mp loads the shop section, an empty name empties the shop (names over 8 chars are skipped like sa-mp does)
    if (strlen(call.aName) <= 8)
        CShopping::LoadShop(call.aName);
    // sa-mp points the ped's last entry exit at the name so the shop code (ammunation etc) reads it as the title;
    // here a zeroed entry exit (area 0, no link) carries the name instead of a raw string
    static CEntryExit s_ShopEntryExit;
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed)
        return;
    if (call.aName[0])
    {
        memset(&s_ShopEntryExit, 0, sizeof(s_ShopEntryExit));
        strncpy(s_ShopEntryExit.cTitle, call.aName, ENTRYEXIT_TITLE_LENGTH);
        pPed->m_pLastEntryExit = &s_ShopEntryExit;
    }
    else if (pPed->m_pLastEntryExit == &s_ShopEntryExit)
        pPed->m_pLastEntryExit = nullptr;
}

static void Apply(const SSetPlayerAttachedObject& call)
{
    if (call.bCreate)
        PlayerAttachObject(call.nPlayer, call.nIndex, &call.object);
    else
        PlayerRemoveAttachedObject(call.nPlayer, call.nIndex);
}

static void Apply(const SRemoveBuildingForPlayer& call)
{
    RemoveBuilding(call.nModel, call.vecPos, call.fRadius);
}

static void Apply(const SPlayCrimeReport& call)
{
    // sa-mp feeds the local player's scanner (AddAudioEvent with the swim/jetpack branch nopped and a temp vehicle
    // for the description), here the description is passed straight in
    static CAEPoliceScannerAudioEntity s_CrimeReportScanner;
    CVector vecPos = call.vecPos;
    s_CrimeReportScanner.ReportCrime((int)call.nCrime, vecPos, call.bInVehicle ? (int16)call.nVehicleModel : -1, (int16)call.nVehicleColor);
}

static void Apply(const SPlayAudioStream& call)
{
    AudioStreamPlay(call.url.c_str(), call.vecPos, call.fRadius, call.bUsePos != 0);
}

static void Apply(const SStopAudioStream&)
{
    AudioStreamStop(false);
}

static void Apply(const SApplyAnimation& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    CRemotePlayer* pRemote = call.nPlayer == pPlayerPool->GetLocalPlayerID() ? nullptr : pPlayerPool->GetAt(call.nPlayer);
    // keeps the sync from replacing the anim until ClearAnimations
    if (pRemote)
        pRemote->SetScriptedAnimation(true);
    const SAnimation& anim = call.animation;
    if (CPed* pPed = GetPlayerPed(call.nPlayer))
        pPed->ApplyScriptAnimation(anim.library.c_str(), anim.name.c_str(), anim.fDelta, anim.bLoop, anim.bLockX, anim.bLockY, anim.bFreeze, anim.nTime);
}

static void Apply(const SClearAnimations& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    CRemotePlayer* pRemote = call.nPlayer == pPlayerPool->GetLocalPlayerID() ? nullptr : pPlayerPool->GetAt(call.nPlayer);
    if (pRemote)
        pRemote->SetScriptedAnimation(false);
    // teleporting to the own position drops anims and tasks
    if (CPed* pPed = GetPlayerPed(call.nPlayer))
        pPed->TeleportTo(pPed->GetPosition());
}

// null for one who isn't there
static const char* GetPlayerName(uint16 nPlayer, uint32& nColor)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (nPlayer == pPlayerPool->GetLocalPlayerID())
    {
        nColor = pPlayerPool->GetLocalPlayer()->GetPlayerColorAsARGB();
        return pPlayerPool->GetLocalPlayerName();
    }
    if (!pPlayerPool->GetSlotState(nPlayer))
        return nullptr;
    if (CRemotePlayer* pRemote = pPlayerPool->GetAt(nPlayer))
        nColor = pRemote->GetPlayerColorAsARGB();
    return pPlayerPool->GetPlayerName(nPlayer);
}

static void Apply(const SDeathMessage& call)
{
    if (!pDeathWindow || call.nVictim == INVALID_PLAYER_ID)
        return;
    uint32 nKillerColor = 0, nVictimColor = 0;
    const char* szKiller = GetPlayerName(call.nKiller, nKillerColor);
    const char* szVictim = GetPlayerName(call.nVictim, nVictimColor);
    pDeathWindow->AddMessage(szKiller, szVictim, nKillerColor, nVictimColor, call.nWeapon);
}

static void Apply(const SSetPlayerCameraPosition& call)
{
    // as sa-mp's CCamera::Set: stop, detach, then COMMAND_SET_FIXED_CAMERA_POSITION
    ScriptCameraStop();
    TheCamera.SetCamPositionForFixedMode(call.vecPos, CVector(0.0f, 0.0f, 0.0f));
}

static void Apply(const SSetPlayerCameraLookAt& call)
{
    const uint8 nStyle = call.nStyle < 1 || call.nStyle > 2 ? 2 : call.nStyle;
    // as sa-mp's CCamera::PointAt: stop, detach, then COMMAND_POINT_CAMERA_AT_POINT
    ScriptCameraStop();
    TheCamera.TakeControlNoEntity(call.vecPos, nStyle, 1);
}

static void Apply(const SSetCameraBehindPlayer&)
{
    // as COMMAND_RESTORE_CAMERA_JUMPCUT + COMMAND_SET_CAMERA_BEHIND_PLAYER
    ScriptCameraRestore();
    TheCamera.RestoreWithJumpCut();
    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
}

static void Apply(const SAttachCameraToObject& call)
{
    CNetObjectPool* pObjectPool = pNetGame->GetObjectPool();
    if (pObjectPool && pObjectPool->GetAt(call.nObject))
    {
        // keeps ProcessSpectating from taking the camera back
        LocalPlayer()->m_bSpectateProcessed = true;
        ScriptCameraAttachToObject(call.nObject);
    }
}

static void Apply(const SInterpolateCamera& call)
{
    const uint8 nMode = call.nMode < 1 || call.nMode > 2 ? 2 : call.nMode;
    if (call.nTime <= 0)
        return;
    LocalPlayer()->m_bSpectateProcessed = true;
    if (call.bMove)
        ScriptCameraMoveVector(call.vecFrom, call.vecTo, call.nTime, nMode);
    else
        ScriptCameraTrackVector(call.vecFrom, call.vecTo, call.nTime, nMode);
}

static void Apply(const SCreateObject& call)
{
    CNetObjectPool* pObjectPool = pNetGame->GetObjectPool();
    pObjectPool->New(call.nObject, call.nModel, call.vecPos, call.vecRot, call.fDrawDistance);
    if (call.bNoCameraCol)
        pObjectPool->SetNoCameraCol(call.nObject);
    if (call.nAttachVehicle != INVALID_VEHICLE_ID)
        pObjectPool->AttachToVehicle(call.nObject, call.nAttachVehicle, call.vecAttachOffset, call.vecAttachRot);
    else if (call.nAttachObject != INVALID_OBJECT_ID)
        pObjectPool->AttachToObject(call.nObject, call.nAttachObject, call.vecAttachOffset, call.vecAttachRot, call.bSyncRotation != 0);
    SetMaterials(call.nObject, call.materials, true);
}

static void Apply(const SSetObjectMaterial& call)
{
    SetMaterials(call.nObject, call.materials, false);
}

static void Apply(const SSetObjectPosition& call)
{
    pNetGame->GetObjectPool()->SetPosition(call.nObject, call.vecPos);
}

static void Apply(const SSetObjectRotation& call)
{
    pNetGame->GetObjectPool()->SetRotation(call.nObject, call.vecRot);
}

static void Apply(const SDestroyObject& call)
{
    CNetObjectPool* pObjectPool = pNetGame->GetObjectPool();
    if (CEntity* pObject = pObjectPool->GetAt(call.nObject))
        LocalPlayer()->ClearSurfing(pObject);
    pObjectPool->Delete(call.nObject);
}

static void Apply(const SMoveObject& call)
{
    // sa-mp ignores the origin, and any move of the object being edited
    if (pObjectEdit && pObjectEdit->m_bEditing && pObjectEdit->m_wObjectId == call.nObject)
        return;
    pNetGame->GetObjectPool()->MoveObject(call.nObject, call.vecTarget, call.fSpeed, call.vecRot);
}

static void Apply(const SStopObject& call)
{
    pNetGame->GetObjectPool()->StopObject(call.nObject);
}

static void Apply(const SStopObjectCameraCollision& call)
{
    pNetGame->GetObjectPool()->SetNoCameraCol(call.nObject);
}

static void Apply(const SAttachObjectToPlayer& call)
{
    CObject* pObject = pNetGame->GetObjectPool()->GetAt(call.nObject);
    CPed* pPed = GetPlayerPed(call.nPlayer);
    if (!pObject || !pPed)
        return;
    // as COMMAND_ATTACH_OBJECT_TO_CHAR (0x69b), rotation in degrees
    if (pObject->m_pAttachToEntity)
        pObject->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
    pObject->AttachEntityToEntity(pPed, call.vecOffset, CVector(DEGTORAD(call.vecRot.x), DEGTORAD(call.vecRot.y), DEGTORAD(call.vecRot.z)));
}

static void Apply(const SSetActorAnimation& call)
{
    const SAnimation& anim = call.animation;
    pNetGame->GetActorPool()->ApplyAnimation(call.nActor, anim.library.c_str(), anim.name.c_str(), anim.fDelta, anim.bLoop, anim.bLockX, anim.bLockY, anim.bFreeze, anim.nTime);
}

static void Apply(const SClearActorAnimations& call)
{
    pNetGame->GetActorPool()->ClearAnimations(call.nActor);
}

static void Apply(const SSetActorRotation& call)
{
    pNetGame->GetActorPool()->SetFacingAngle(call.nActor, call.fAngle);
}

static void Apply(const SSetActorPosition& call)
{
    pNetGame->GetActorPool()->SetPos(call.nActor, call.vecPos);
}

static void Apply(const SSetActorHealth& call)
{
    pNetGame->GetActorPool()->SetHealth(call.nActor, call.fHealth);
}

static void Apply(const SSetPlayerMapIcon& call)
{
    pNetGame->SetMapIcon(call.nIndex, call.vecPos.x, call.vecPos.y, call.vecPos.z, call.nIcon, call.nColor, call.nStyle);
}

static void Apply(const SRemovePlayerMapIcon& call)
{
    pNetGame->DisableMapIcon(call.nIndex);
}

static void Apply(const SCreateExplosion& call)
{
    // COMMAND_ADD_EXPLOSION_VARIABLE_SHAKE: sa-mp passes the radius as a double where an int is read, so the shake is
    // the double's low dword (0 for most radii, no shake)
    double dRadius = call.fRadius;
    uint64 qwBits;
    memcpy(&qwBits, &dRadius, sizeof(qwBits));
    uint32 dwShake = (uint32)qwBits;
    float fShake;
    memcpy(&fShake, &dwShake, sizeof(fShake));
    CExplosion::AddExplosion(NULL, NULL, (eExplosionType)call.nType, call.vecPos, 0, true, fShake, false);
}

static void Apply(const SSetGravity& call)
{
    pNetGame->GetSettings()->fGravity = call.fGravity;
    PHYSICAL_GRAVITY = call.fGravity;
}

static void Apply(const SDisableVehicleCollisions& call)
{
    pNetGame->m_bDisableVehicleCollisions = call.bDisable;
}

static void Apply(const SNop125&) {}

static void Apply(const SDestroyWeaponPickupEx&) {}

static void Apply(const SMoveVehicleComponent& call)
{
    // as COMMAND_REMOVE_VEHICLE_MOD: the component is an upgrade model id, not an upgrade slot
    CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(call.nVehicle);
    if (pVehicle && pVehicle->m_pRwObject && IsValidUpgradeModel(call.nComponent))
        pVehicle->RemoveVehicleUpgrade(call.nComponent);
}

static void Apply(const SSetVehicleTires& call)
{
    if (CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool())
        pVehiclePool->SetTires(call.nVehicle, call.nTires);
}

static void Apply(const SSetVehiclePosition& call)
{
    if (!IsPlaceable(call.vecPos))
        return;
    if (CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(call.nVehicle))
    {
        // what sleeps on it falls
        CVehicle::WakeOnObject(pVehicle);
        // sa-mp: engines and trams are moved along their track
        if (IsTrainVehicleModel(pVehicle->GetModelIndex()))
            CTrain::SetNewTrainPosition((CTrain*)pVehicle, call.vecPos);
        else
            pVehicle->Teleport(call.vecPos, false);
    }
}

static void Apply(const SSetVehicleZAngle& call)
{
    CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(call.nVehicle);
    if (!pVehicle)
        return;
    float fAngle = call.fAngle;
    if (fAngle < 0.0f)
        fAngle += 360.0f;
    if (fAngle > 360.0f)
        fAngle -= 360.0f;
    // what sleeps on it, only its place is watched
    CVehicle::WakeOnObject(pVehicle);
    pVehicle->SetHeading(DEGTORAD(fAngle));
    pVehicle->UpdateRwMatrix();
}

static void Apply(const SSetVehicleParams& call)
{
    pNetGame->GetVehiclePool()->AssignSpecialParams(call.nVehicle, call.bObjective, call.bDoorsLocked);
}

static void Apply(const SLinkVehicleToInterior& call)
{
    pNetGame->GetVehiclePool()->LinkToInterior(call.nVehicle, call.nInterior);
}

static void Apply(const SSetVehicleHealth& call)
{
    if (CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(call.nVehicle))
        pVehicle->m_nHealth = call.fHealth;
}

static void Apply(const SAttachTrailer& call)
{
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    CVehicle* pTrailer = pVehiclePool->GetAt(call.nTrailer);
    CVehicle* pTractor = pVehiclePool->GetAt(call.nVehicle);
    if (!pTrailer || !pTractor || pTrailer == pTractor)
        return;
    pVehiclePool->GetSlot(call.nVehicle)->wTrailerID = call.nTrailer;
    pTrailer->SetTowLink(pTractor, true);
}

static void Apply(const SDetachTrailer& call)
{
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    CVehicle* pTractor = pVehiclePool->GetAt(call.nVehicle);
    if (!pTractor)
        return;
    pVehiclePool->GetSlot(call.nVehicle)->wTrailerID = INVALID_VEHICLE_ID;
    if (pTractor->m_pVehicleBeingTowed)
        CNetVehiclePool::DetachTowed(pTractor->m_pVehicleBeingTowed);
}

static void Apply(const SSetVehicleVelocity& call)
{
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed || !pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
        return;
    if (call.bTurn == 0)
        pPed->m_pMyVehicle->m_vecMoveSpeed = call.vecSpeed;
    else if (call.bTurn == 1)
        pPed->m_pMyVehicle->m_vecTurnSpeed = call.vecSpeed;
}

static void Apply(const SSetNumberPlate& call)
{
    pNetGame->GetVehiclePool()->SetNumberPlate(call.nVehicle, call.plate.c_str());
}

static void Apply(const SPutPlayerInVehicle& call)
{
    CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(call.nVehicle);
    CPlayerPed* pPed = GetLocalPed();
    if (!pVehicle || !pPed)
        return;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        pPed->RemoveFromVehicle();
    pPed->PutIntoVehicle(pVehicle, call.nSeat);
}

static void Apply(const SRemovePlayerFromVehicle&)
{
    // sa-mp's CPed::ExitVehicle: the ped climbs out (TASK_LEAVE_CAR), no warp
    if (CPlayerPed* pPed = GetLocalPed())
        pPed->ExitVehicle();
}

static void Apply(const STogglePlayerSpectating& call)
{
    LocalPlayer()->ToggleSpectating(call.bToggle != 0);
}

static uint8 GetSpectateMode(uint8 nMode, uint8 nNormal)
{
    return nMode == 2 ? 15 : nMode == 3 ? 14 : nNormal;
}

static void Apply(const SSpectatePlayer& call)
{
    CLocalPlayer* pLocal = LocalPlayer();
    pLocal->m_byteSpectateMode = GetSpectateMode(call.nMode, 4);
    pLocal->SpectatePlayer(call.nPlayer);
}

static void Apply(const SSpectateVehicle& call)
{
    CLocalPlayer* pLocal = LocalPlayer();
    pLocal->m_byteSpectateMode = GetSpectateMode(call.nMode, 3);
    pLocal->SpectateVehicle(call.nVehicle);
}

static void Apply(const SDisplayGametext& call)
{
    // 0.3.7 only has the game's 7 styles and hands the text over as is; it clears prints first (COMMAND_CLEAR_PRINTS)
    DisplayGameText(call.text.c_str(), call.nTime, call.nStyle);
}

static void Apply(const SInitMenu& call)
{
    CMenuPool* pMenuPool = pNetGame->GetMenuPool();
    if (pMenuPool->GetSlotState(call.nMenu))
        pMenuPool->Delete(call.nMenu);
    MENU_INT interaction = call.interaction;
    const uint8 nColumns = (uint8)call.columns.size();
    if (!pMenuPool->New(call.nMenu, call.title.c_str(), call.fX, call.fY, nColumns, call.fColumn1Width, call.fColumn2Width, &interaction))
        return;
    for (uint8 i = 0; i < nColumns; i++)
    {
        pMenuPool->SetColumnTitle(call.nMenu, i, call.columns[i].header.c_str());
        for (const std::string& item : call.columns[i].items)
            pMenuPool->AddMenuItem(call.nMenu, i, item.c_str());
    }
}

static void Apply(const SShowMenu& call)
{
    pNetGame->GetMenuPool()->ShowMenu(call.nMenu);
}

static void Apply(const SHideMenu& call)
{
    pNetGame->GetMenuPool()->HideMenu(call.nMenu);
}

static void Apply(const SShowTextDraw& call)
{
    if (call.nLength >= MAX_TEXT_DRAW_LINE)
    {
        if (pChatWindow)
            pChatWindow->AddInfoMessage("Warning: ignoring large TextDraw size=%u", call.nLength);
        return;
    }
    pNetGame->GetTextDrawPool()->Create(call.nTextDraw, (const TextDrawTransmit*)&call.format, call.text.c_str());
}

static void Apply(const SHideTextDraw& call)
{
    pNetGame->GetTextDrawPool()->Delete(call.nTextDraw);
}

static void Apply(const STextDrawSetString& call)
{
    if (CTextDraw* pTextDraw = pNetGame->GetTextDrawPool()->GetAt(call.nTextDraw))
        pTextDraw->SetText(call.text.c_str());
}

static void Apply(const SClickTextDraw& call)
{
    // as sa-mp, object selection and editing end first
    if (pObjectSelection && pObjectSelection->m_bEnabled)
        pObjectSelection->Enable(FALSE);
    if (pObjectEdit && pObjectEdit->m_bEditing)
        pObjectEdit->Disable(FALSE);
    if (!pTextDrawSelection)
        return;
    if (call.bEnable)
        pTextDrawSelection->Enable(call.nColor);
    else
        pTextDrawSelection->Disable();
}

static void Apply(const SGangZoneCreate& call)
{
    pNetGame->GetGangZonePool()->New(call.nZone, call.fMinX, call.fMinY, call.fMaxX, call.fMaxY, call.nColor);
}

static void Apply(const SGangZoneDestroy& call)
{
    pNetGame->GetGangZonePool()->Delete(call.nZone);
}

static void Apply(const SGangZoneFlash& call)
{
    pNetGame->GetGangZonePool()->Flash(call.nZone, call.nColor);
}

static void Apply(const SGangZoneStopFlash& call)
{
    pNetGame->GetGangZonePool()->StopFlash(call.nZone);
}

static const SCallHandler s_aScriptCalls[] = {
    HandleCall<SSetPlayerName>(),
    HandleCall<SSetPlayerPosition>(),
    HandleCall<SSetPlayerPositionFindZ>(),
    HandleCall<SSetPlayerHealth>(),
    HandleCall<SSetPlayerArmor>(),
    HandleCall<STogglePlayerControllable>(),
    HandleCall<SPlaySound>(),
    HandleCall<SSetPlayerWorldBounds>(),
    HandleCall<SGivePlayerMoney>(),
    HandleCall<SResetPlayerMoney>(),
    HandleCall<SSetPlayerFacingAngle>(),
    HandleCall<SResetPlayerWeapons>(),
    HandleCall<SGivePlayerWeapon>(),
    HandleCall<SSetPlayerArmedWeapon>(),
    HandleCall<SSetPlayerAmmo>(),
    HandleCall<SSetPlayerDrunkLevel>(),
    HandleCall<SSetPlayerDrunkVisuals>(),
    HandleCall<SSetPlayerDrunkHandling>(),
    HandleCall<SSetPlayerFightingStyle>(),
    HandleCall<SSetPlayerTeam>(),
    HandleCall<SSetPlayerSkin>(),
    HandleCall<SSetSpawnInfo>(),
    HandleCall<SSetPlayerColor>(),
    HandleCall<SShowPlayerNametag>(),
    HandleCall<SSetPlayerVelocity>(),
    HandleCall<SSetPlayerInterior>(),
    HandleCall<SSetPlayerWantedLevel>(),
    HandleCall<SSetPlayerSpecialAction>(),
    HandleCall<SForceClassSelection>(),
    HandleCall<SEnableStuntBonus>(),
    HandleCall<SSetPlayerWidescreen>(),
    HandleCall<SSetPlayerShopName>(),
    HandleCall<SSetPlayerAttachedObject>(),
    HandleCall<SRemoveBuildingForPlayer>(),
    HandleCall<SPlayCrimeReport>(),
    HandleCall<SPlayAudioStream>(),
    HandleCall<SStopAudioStream>(),
    HandleCall<SApplyAnimation>(),
    HandleCall<SClearAnimations>(),
    HandleCall<SDeathMessage>(),
    HandleCall<SSetPlayerCameraPosition>(),
    HandleCall<SSetPlayerCameraLookAt>(),
    HandleCall<SSetCameraBehindPlayer>(),
    HandleCall<SAttachCameraToObject>(),
    HandleCall<SInterpolateCamera>(),
    HandleCall<SCreateObject>(),
    HandleCall<SSetObjectMaterial>(),
    HandleCall<SSetObjectPosition>(),
    HandleCall<SSetObjectRotation>(),
    HandleCall<SDestroyObject>(),
    HandleCall<SMoveObject>(),
    HandleCall<SStopObject>(),
    HandleCall<SStopObjectCameraCollision>(),
    HandleCall<SAttachObjectToPlayer>(),
    HandleCall<SSetActorAnimation>(),
    HandleCall<SClearActorAnimations>(),
    HandleCall<SSetActorRotation>(),
    HandleCall<SSetActorPosition>(),
    HandleCall<SSetActorHealth>(),
    HandleCall<SSetPlayerMapIcon>(),
    HandleCall<SRemovePlayerMapIcon>(),
    HandleCall<SCreateExplosion>(),
    HandleCall<SSetGravity>(),
    HandleCall<SDisableVehicleCollisions>(),
    HandleCall<SNop125>(),
    HandleCall<SDestroyWeaponPickupEx>(),
    HandleCall<SMoveVehicleComponent>(),
    HandleCall<SSetVehicleTires>(),
    HandleCall<SSetVehiclePosition>(),
    HandleCall<SSetVehicleZAngle>(),
    HandleCall<SSetVehicleParams>(),
    HandleCall<SLinkVehicleToInterior>(),
    HandleCall<SSetVehicleHealth>(),
    HandleCall<SAttachTrailer>(),
    HandleCall<SDetachTrailer>(),
    HandleCall<SSetVehicleVelocity>(),
    HandleCall<SSetNumberPlate>(),
    HandleCall<SPutPlayerInVehicle>(),
    HandleCall<SRemovePlayerFromVehicle>(),
    HandleCall<STogglePlayerSpectating>(),
    HandleCall<SSpectatePlayer>(),
    HandleCall<SSpectateVehicle>(),
    HandleCall<SDisplayGametext>(),
    HandleCall<SInitMenu>(),
    HandleCall<SShowMenu>(),
    HandleCall<SHideMenu>(),
    HandleCall<SShowTextDraw>(),
    HandleCall<SHideTextDraw>(),
    HandleCall<STextDrawSetString>(),
    HandleCall<SClickTextDraw>(),
    HandleCall<SGangZoneCreate>(),
    HandleCall<SGangZoneDestroy>(),
    HandleCall<SGangZoneFlash>(),
    HandleCall<SGangZoneStopFlash>(),
};

void RegisterScriptRPCs()
{
    for (const SCallHandler& handler : s_aScriptCalls)
        CRpcQueue::SetHandler(handler);
}
