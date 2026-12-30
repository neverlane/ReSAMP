#pragma once

// sa-mp's per player ped special action state (held drinks/cigar, urinating, dancing, cuffed, carry), the CPed
// methods are declared in Ped.h

class CPed;

// held object types as sa-mp numbers them
#define STUFF_NONE 0
#define STUFF_BEER 1
#define STUFF_WINE 2
#define STUFF_SPRUNK 3
#define STUFF_CIGAR 4

void ProcessPedPoses();            // sa-mp's CPlayerPool::ProcessPlayerPosesAndAccessories: bone pose overrides while cuffed or carrying

uint32 GetDrunkLevel();            // sa-mp's 0..50000 drunk level of the local player, beer/wine add 1250
void SetDrunkLevel(uint32 dwLevel);
void ProcessDrunk(CPed* pPed);            // per frame while spawned: decays the level, drives the engine's drunkenness and drunk steering

// weapon skill stats 0..10 (pistol .. sniper), as SetPlayerSkillLevel; the local ped's go to CStats, remote
// player peds keep their own (sa-mp's per player skill swap), read back by CPed::GetWeaponSkill
#define NUM_WEAPON_SKILLS 11

bool GetPedWeaponSkillStat(CPed* pPed, int iStatIndex, float* pfValue);            // CPed::GetWeaponSkill: a remote player ped's own skill stat, false uses CStats
