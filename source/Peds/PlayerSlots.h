#pragma once

class CPed;
class CPlayerPed;
class CVector;

// CWorld::Players slots used by remote players
#define FIRST_REMOTE_PLAYER_SLOT 2
#define MAX_PLAYER_SLOTS 210

CPlayerPed* GetLocalPed();
void SetLocalControllable(bool bControllable);

int AllocPlayerSlot();
void FreePlayerSlot(int iSlot);
CPlayerPed* CreatePlayerPedInSlot(int iSlot, int iSkin, const CVector& vecPos, float fRotation);
void DestroyPlayerPedInSlot(int iSlot);
int FindPlayerSlot(CPed* pPed);            // -1 when not a player ped
int CountUsedPlayerSlots();
