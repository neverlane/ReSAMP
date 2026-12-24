#include "CivilianPed.h"

#include "../Network/NetGame.h"
#include "../Vehicles/HandlingMgr.h"

CCivilianPed::CCivilianPed(ePedType PedType, uint32 PedModelIndex) : CPed(PedType)
{
    SetModelIndex(PedModelIndex);
    m_PedSpeechAudioEntity.Initialise(this);
}

CCivilianPed::~CCivilianPed() {}

void CCivilianPed::ProcessControl()
{
    // sa-mp: a bullet, melee and explosion proof ped (an invulnerable actor) can't be pushed
    bool bPinned = pNetGame && m_nPhysicalFlags.bNotDamagedByBullets && m_nPhysicalFlags.bNotDamagedByMelee && m_nPhysicalFlags.bIgnoresExplosions;
    CVector vecPinnedPos = GetPosition();
    if (bPinned)
    {
        m_vecMoveSpeed.x = 0.0f;
        m_vecMoveSpeed.y = 0.0f;
    }

    CPed::ProcessControl();

    if (bPinned)
    {
        GetPosition() = vecPinnedPos;
        m_vecMoveSpeed.x = 0.0f;
        m_vecMoveSpeed.y = 0.0f;
    }
    if (GetWasPostponed())
        return;
    if (GetPedState() == PED_DEAD)
        return;
    GetWeapon()->Update(this);
}
