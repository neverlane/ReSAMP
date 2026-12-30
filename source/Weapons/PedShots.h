#pragma once
#include "../Core/Maths/Vector.h"
#include "WeaponInfo.h"

class CEntity;
class CPed;
class CColPoint;

// sa-mp's PedBulletData for a remote shot: where it was synced to hit, on what
struct ShotData
{
    CVector vecOrigin, vecTarget, vecOffset;
    CEntity* pEntity;
};

void SetShotCompMode(int iLagComp);            // lag compensation mode from InitGame, the shot hooks stay once a lag compensated server installed them
bool ShotHooksInstalled();
void SetLocalShotHand(bool bLHand);            // the hand the local player's next shot goes from, its twin weapons' left one's too, around CWeapon::Fire

bool ShotWeaponFire(CEntity* pShooter);            // sa-mp's shot hooks: CWeapon::Fire's instant hit and sniper calls, true when they were taken over
// around the shot line of sight in FireInstantHit and CBulletInfo::Update, true clears the result
void ShotLineBegin(const CVector& vecOrigin, CVector& vecTarget);
bool ShotLineEnd(const CVector& vecOrigin, CColPoint& colPoint, CEntity*& pHit);
// FireSniper's AddBullet, true when the bullet was added and run
bool ShotSniperBullet(CEntity* pOwner, int iWeaponType, const CVector& vecPos, const CVector& vecVelocity);
