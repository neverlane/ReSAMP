#include "WeaponInfo.h"

#include "../Animation/AnimManager.h"
#include "../Core/FileMgr.h"
#include "../Core/Maths/Maths.h"
#include "../ModLoader/DataMerge.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskAttack.h"
#include "../Vehicles/HandlingMgr.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Entity.h"

#include <stdio.h>
#include <string.h>

CWeaponInfo aWeaponInfo[NUM_WEAPON_INFOS];

tAnimAimOffsets CWeaponInfo::ms_aWeaponAimOffsets[NUM_WEAPON_AIM_OFFSETS];

const char* CWeaponInfo::ms_aWeaponNames[] = {
    "UNARMED",      "BRASSKNUCKLE", "GOLFCLUB",     "NIGHTSTICK", "KNIFE",        "BASEBALLBAT",   "SHOVEL",    "POOLCUE",
    "KATANA",       "CHAINSAW",     "DILDO1",       "DILDO2",     "VIBE1",        "VIBE2",         "FLOWERS",   "CANE",
    "GRENADE",      "TEARGAS",      "MOLOTOV",      "ROCKET",     "ROCKET_HS",    "FREEFALL_BOMB", "PISTOL",    "PISTOL_SILENCED",
    "DESERT_EAGLE", "SHOTGUN",      "SAWNOFF",      "SPAS12",     "MICRO_UZI",    "MP5",           "AK47",      "M4",
    "TEC9",         "COUNTRYRIFLE", "SNIPERRIFLE",  "RLAUNCHER",  "RLAUNCHER_HS", "FTHROWER",      "MINIGUN",   "SATCHEL_CHARGE",
    "DETONATOR",    "SPRAYCAN",     "EXTINGUISHER", "CAMERA",     "NIGHTVISION",  "INFRARED",      "PARACHUTE", "",
    "ARMOUR",
};

void CWeaponInfo::Initialise()
{
    for (int32 i = 0; i < NUM_WEAPON_INFOS; i++)
    {
        aWeaponInfo[i].m_eFireType = FIRETYPE_MELEE;
        aWeaponInfo[i].m_fTargetRange = 0.0f;
        aWeaponInfo[i].m_fWeaponRange = 0.0f;
        aWeaponInfo[i].m_modelId = -1;
        aWeaponInfo[i].m_modelId2 = -1;
        aWeaponInfo[i].m_nWeaponSlot = -1;
        aWeaponInfo[i].m_animGroup = ANIM_STD_PED;
        aWeaponInfo[i].m_nAmmo = 0;
        aWeaponInfo[i].m_nDamage = 0;
        aWeaponInfo[i].m_vecFireOffset = CVector(0.0f, 0.0f, 0.0f);
        aWeaponInfo[i].m_SkillLevel = WEAPONSKILL_STD;
        aWeaponInfo[i].m_nReqStatLevel = 0;
        aWeaponInfo[i].m_fAccuracy = 1.0f;
        aWeaponInfo[i].m_fMoveSpeed = 1.0f;
        aWeaponInfo[i].m_animLoopStart = 0.0f;
        aWeaponInfo[i].m_animLoopEnd = 0.0f;
        aWeaponInfo[i].m_animFireTime = 0.0f;
        aWeaponInfo[i].m_anim2LoopStart = 0.0f;
        aWeaponInfo[i].m_anim2LoopEnd = 0.0f;
        aWeaponInfo[i].m_anim2FireTime = 0.0f;
        aWeaponInfo[i].m_animBreakoutTime = 0.0f;
        aWeaponInfo[i].m_fSpeed = 0.0f;
        aWeaponInfo[i].m_fRadius = 0.0f;
        aWeaponInfo[i].m_fLifeSpan = 0.0f;
        aWeaponInfo[i].m_fSpread = 0.0f;
        aWeaponInfo[i].m_nAimOffsetIndex = 0;
        aWeaponInfo[i].m_nFlags = 0;
        aWeaponInfo[i].m_defaultCombo = MCOMBO_UNARMED_1;
    }

    for (int32 i = 0; i < NUM_WEAPON_AIM_OFFSETS; i++)
    {
        ms_aWeaponAimOffsets[i].fAimFromX = 0.0f;
        ms_aWeaponAimOffsets[i].fAimFromZ = 0.0f;
        ms_aWeaponAimOffsets[i].fDuckAimX = 0.0f;
        ms_aWeaponAimOffsets[i].fDuckAimZ = 0.0f;
        ms_aWeaponAimOffsets[i].nReloadSampleA = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleB = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleCrouchedA = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleCrouchedB = 0;
    }

    LoadWeaponData();
}

void CWeaponInfo::LoadWeaponData()
{
    eWeaponType WeaponType = WEAPONTYPE_UNARMED;
    int16 WeaponTypeSlot;
    char* pLine;
    bool bAssocWeaponModel = false;
    char aIdent[8];
    char aWeaponName[32], aFireType[32];
    float fRange1, fRange2;
    int32 nModelId = 0, nModelId2;
    int32 nRSampleA, nRSampleB;
    int32 nRSampleCrouchedA, nRSampleCrouchedB;
    int32 nSlot;
    char aComboName[32];
    int32 nNumCombos;
    char aAnimGroupName[32];
    int32 nAmmo, nDamage;
    CVector vecFireOffset;
    int32 nSkillLevel, nReqStatLevel;
    float fSkillAccuracy, fSkillMoveSpeed;
    int32 nLoopStart, nLoopEnd, nFireTime;
    int32 nLoopStart2, nLoopEnd2, nFireTime2;
    int32 nBreakTime;
    int32 nFlags;
    float fSpeed, fRadius, fLifeSpan, fSpread;

    FILE* fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\WEAPON.DAT"), "rb");

    for (pLine = CFileMgr::LoadLine(fid); pLine; pLine = CFileMgr::LoadLine(fid))
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        aWeaponName[0] = '\0';
        aFireType[0] = '\0';
        aComboName[0] = '\0';
        aAnimGroupName[0] = '\0';

        if (*pLine == '\xa3')
        {
            sscanf(pLine, "%7s %31s %31s %f %f %d %d %d %31s %d %x %31s", aIdent, aWeaponName, aFireType, &fRange1, &fRange2, &nModelId, &nModelId2, &nSlot, aComboName,
                   &nNumCombos, &nFlags, aAnimGroupName);

            WeaponType = FindWeaponType(aWeaponName);

            aWeaponInfo[WeaponType].m_eFireType = FindWeaponFireType(aFireType);
            aWeaponInfo[WeaponType].m_fTargetRange = fRange1;
            aWeaponInfo[WeaponType].m_fWeaponRange = fRange2;
            aWeaponInfo[WeaponType].m_modelId = nModelId;
            aWeaponInfo[WeaponType].m_modelId2 = nModelId2;
            aWeaponInfo[WeaponType].m_nWeaponSlot = nSlot;

            aWeaponInfo[WeaponType].m_defaultCombo = CTaskSimpleFight::GetComboType(aComboName);

            aWeaponInfo[WeaponType].m_nFlags = nFlags;

            if (strncmp(aAnimGroupName, "null", 4))
            {
                for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                {
                    if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                    {
                        aWeaponInfo[WeaponType].m_animGroup = (AssocGroupId)i;
                        break;
                    }
                }
            }
            bAssocWeaponModel = true;
        }
        else if (*pLine == '$')
        {
            fSpeed = fRadius = fLifeSpan = fSpread = 0.0f;

            sscanf(pLine, "%7s %31s %31s %f %f %d %d %d %31s %d %d %f %f %f %d %d %f %f %d %d %d %d %d %d %d %x %f %f %f %f", aIdent, aWeaponName, aFireType, &fRange1, &fRange2,
                   &nModelId, &nModelId2, &nSlot, aAnimGroupName, &nAmmo, &nDamage, &vecFireOffset.x, &vecFireOffset.y, &vecFireOffset.z, &nSkillLevel, &nReqStatLevel,
                   &fSkillAccuracy, &fSkillMoveSpeed, &nLoopStart, &nLoopEnd, &nFireTime, &nLoopStart2, &nLoopEnd2, &nFireTime2, &nBreakTime, &nFlags, &fSpeed, &fRadius,
                   &fLifeSpan, &fSpread);

            WeaponType = FindWeaponType(aWeaponName);
            if (WeaponType >= WEAPONTYPE_PISTOL && WeaponType <= WEAPONTYPE_TEC9)
            {
                if (nSkillLevel == WEAPONSKILL_POOR)
                    WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL;
                else if (nSkillLevel == WEAPONSKILL_STD)
                    WeaponTypeSlot = WeaponType;
                else if (nSkillLevel == WEAPONSKILL_PRO)
                    WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + NUM_WEAPON_TYPES_WITH_SKILL;
                else if (nSkillLevel == WEAPONSKILL_SPECIAL)
                    WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + 2 * NUM_WEAPON_TYPES_WITH_SKILL;
                else            // no such skill level
                    continue;
            }
            else
            {
                WeaponTypeSlot = WeaponType;
                nSkillLevel = WEAPONSKILL_STD;
            }

            aWeaponInfo[WeaponTypeSlot].m_eFireType = FindWeaponFireType(aFireType);
            aWeaponInfo[WeaponTypeSlot].m_fTargetRange = fRange1;
            aWeaponInfo[WeaponTypeSlot].m_fWeaponRange = fRange2;
            aWeaponInfo[WeaponTypeSlot].m_modelId = nModelId;
            aWeaponInfo[WeaponTypeSlot].m_modelId2 = nModelId2;
            aWeaponInfo[WeaponTypeSlot].m_nWeaponSlot = nSlot;

            aWeaponInfo[WeaponTypeSlot].m_nAmmo = nAmmo;
            aWeaponInfo[WeaponTypeSlot].m_nDamage = nDamage;
            aWeaponInfo[WeaponTypeSlot].m_vecFireOffset = vecFireOffset;
            aWeaponInfo[WeaponTypeSlot].m_SkillLevel = (eWeaponSkill)nSkillLevel;
            aWeaponInfo[WeaponTypeSlot].m_nReqStatLevel = nReqStatLevel;
            aWeaponInfo[WeaponTypeSlot].m_fAccuracy = fSkillAccuracy;
            aWeaponInfo[WeaponTypeSlot].m_fMoveSpeed = fSkillMoveSpeed;
            aWeaponInfo[WeaponTypeSlot].m_animLoopStart = nLoopStart * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_animLoopEnd = nLoopEnd * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_animFireTime = nFireTime * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart = nLoopStart2 * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd = nLoopEnd2 * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2FireTime = nFireTime2 * (1.0f / 30.0f);

            aWeaponInfo[WeaponTypeSlot].m_animBreakoutTime = nBreakTime * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_nFlags = nFlags;

            aWeaponInfo[WeaponTypeSlot].m_fSpeed = fSpeed;
            aWeaponInfo[WeaponTypeSlot].m_fRadius = fRadius;
            aWeaponInfo[WeaponTypeSlot].m_fLifeSpan = fLifeSpan;
            aWeaponInfo[WeaponTypeSlot].m_fSpread = fSpread;

            if (strncmp(aAnimGroupName, "null", 4))
            {
                for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                {
                    if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                    {
                        aWeaponInfo[WeaponTypeSlot].m_animGroup = (AssocGroupId)i;
                        break;
                    }
                }
            }

            if (aWeaponInfo[WeaponTypeSlot].m_animGroup >= ANIM_ATTACK_PYTHON && aWeaponInfo[WeaponTypeSlot].m_animGroup <= ANIM_ATTACK_SPRAYCAN)
                aWeaponInfo[WeaponTypeSlot].m_nAimOffsetIndex = aWeaponInfo[WeaponTypeSlot].m_animGroup - ANIM_ATTACK_PYTHON;

            // a weapon's model takes the entry of the standard skill
            if (nSkillLevel == WEAPONSKILL_STD && WeaponType != WEAPONTYPE_DETONATOR)
            {
                bAssocWeaponModel = true;
            }
            else
            {
                bAssocWeaponModel = false;
            }

            // the loops' lengths, snapped to whole frames of BASE_FRAME and then shortened a little
            float BASE_FRAME = 0.02f;
            float fLoopLength = aWeaponInfo[WeaponTypeSlot].m_animLoopEnd - aWeaponInfo[WeaponTypeSlot].m_animLoopStart;
            fLoopLength = CMaths::Floor(fLoopLength / BASE_FRAME + 0.1f) * BASE_FRAME;
            fLoopLength -= 0.006f;
            aWeaponInfo[WeaponTypeSlot].m_animLoopEnd = aWeaponInfo[WeaponTypeSlot].m_animLoopStart + fLoopLength;

            fLoopLength = aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd - aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart;
            fLoopLength = CMaths::Floor(fLoopLength / BASE_FRAME + 0.1f) * BASE_FRAME;
            fLoopLength -= 0.006f;
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd = aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart + fLoopLength;
        }
        else if (*pLine == '%')
        {
            sscanf(pLine, "%7s %31s %f %f %f %f %d %d %d %d", aIdent, aAnimGroupName, &vecFireOffset.x, &vecFireOffset.z, &fRange1, &fRange2, &nRSampleA, &nRSampleB,
                   &nRSampleCrouchedA, &nRSampleCrouchedB);
            int32 nFindAnimGroup;
            for (nFindAnimGroup = 0; nFindAnimGroup < CAnimManager::GetNumAnimAssocDefinitions(); nFindAnimGroup++)
            {
                if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)nFindAnimGroup)))
                    break;
            }
            nFindAnimGroup -= ANIM_ATTACK_PYTHON;
            if (nFindAnimGroup < 0 || nFindAnimGroup >= NUM_WEAPON_AIM_OFFSETS)
            {
                CFileMgr::LogError("weapon.dat: %s isn't a weapon's animation group, its aim line is left out", aAnimGroupName);
                continue;
            }
            ms_aWeaponAimOffsets[nFindAnimGroup].fAimFromX = vecFireOffset.x;
            ms_aWeaponAimOffsets[nFindAnimGroup].fAimFromZ = vecFireOffset.z;
            ms_aWeaponAimOffsets[nFindAnimGroup].fDuckAimX = fRange1;
            ms_aWeaponAimOffsets[nFindAnimGroup].fDuckAimZ = fRange2;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleA = nRSampleA;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleB = nRSampleB;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleCrouchedA = nRSampleCrouchedA;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleCrouchedB = nRSampleCrouchedB;
        }
        else
        {
            sscanf(pLine, "%31s", aWeaponName);
            if (!strncmp(aWeaponName, "ENDWEAPONDATA", 13))
                break;
        }

        if (bAssocWeaponModel && nModelId > 0)
        {
            CWeaponModelInfo* pModelInfo = (CWeaponModelInfo*)CModelInfo::GetModelInfo(nModelId);
            pModelInfo->SetWeaponInfo(WeaponType);
        }
        bAssocWeaponModel = false;
    }

    CFileMgr::CloseFile(fid);
}

eFireType CWeaponInfo::FindWeaponFireType(const char* pString)
{
    if (!strcmp(pString, "MELEE"))
        return FIRETYPE_MELEE;
    else if (!strcmp(pString, "INSTANT_HIT"))
        return FIRETYPE_INSTANT_HIT;
    else if (!strcmp(pString, "PROJECTILE"))
        return FIRETYPE_PROJECTILE;
    else if (!strcmp(pString, "AREA_EFFECT"))
        return FIRETYPE_AREA_EFFECT;
    else if (!strcmp(pString, "CAMERA"))
        return FIRETYPE_CAMERA;
    else if (!strcmp(pString, "USE"))
        return FIRETYPE_USE;

    return FIRETYPE_INSTANT_HIT;
}

CWeaponInfo* CWeaponInfo::GetWeaponInfo(eWeaponType WeaponType, int8 nSkillLevel)
{
    // the skill levels' entries follow the standard ones: poor, pro and special for the 11 weapons from the pistol
    int16 WeaponTypeSlot = WEAPONTYPE_LAST_WEAPONTYPE;

    if (nSkillLevel == WEAPONSKILL_POOR)
        WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL;
    else if (nSkillLevel == WEAPONSKILL_STD)
        WeaponTypeSlot = WeaponType;
    else if (nSkillLevel == WEAPONSKILL_PRO)
        WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + NUM_WEAPON_TYPES_WITH_SKILL;
    else if (nSkillLevel == WEAPONSKILL_SPECIAL)
        WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + 2 * NUM_WEAPON_TYPES_WITH_SKILL;

    return &aWeaponInfo[WeaponTypeSlot];
}

// no default: no weapon in the range reaches it. The skill stats are from the pistol's (69): the TEC9 uses the micro
// uzi's and the country rifle the sniper rifle's
int32 CWeaponInfo::GetSkillStatIndex(eWeaponType WeaponType)
{
    if (WeaponType < WEAPONTYPE_PISTOL || WeaponType > WEAPONTYPE_TEC9)
        return -1;

    int32 nWeaponIndex = 0;

    if (WeaponType > WEAPONTYPE_M4)
    {
        switch (WeaponType)
        {
            case WEAPONTYPE_TEC9:
                nWeaponIndex = WEAPONTYPE_MICRO_UZI - WEAPONTYPE_PISTOL;
                break;
            case WEAPONTYPE_COUNTRYRIFLE:
                nWeaponIndex = WEAPONTYPE_SNIPERRIFLE - WEAPONTYPE_PISTOL;
                break;
        }
    }
    else
        nWeaponIndex = WeaponType - WEAPONTYPE_PISTOL;

    return nWeaponIndex + WEAPONTYPE_PISTOL_SKILL;
}

eWeaponType CWeaponInfo::FindWeaponType(const char* pString)
{
    for (int32 i = 0; i <= WEAPONTYPE_ARMOUR; i++)
    {
        if (!StrICmp(pString, ms_aWeaponNames[i]))
            return (eWeaponType)i;
    }

    return WEAPONTYPE_UNARMED;
}

static TweakFloat HEAD_RANGE_MULT = 0.04f;

float CWeaponInfo::GetTargetHeadRange()
{
    return m_fWeaponRange * HEAD_RANGE_MULT * (m_SkillLevel + 2);
}

int32 CWeaponInfo::GetWeaponReloadTime()
{
    if (IsWeaponFlagSet(WEAPONINFO_RELOAD))
    {
        if (IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL))
            return WEAPON_TWIN_PISTOL_RELOAD_TIME;
        else
            return WEAPON_RELOAD_TIME;
    }
    else if (IsWeaponFlagSet(WEAPONINFO_LONG_RELOAD))
        return WEAPON_RELOAD_TIME;
    else
    {
        int32 nMaxReloadSampleTime = WEAPON_MIN_RELOAD_TIME;
        if (GetReloadSampleTimeA(false) + WEAPON_RELOAD_SAMPLE_MARGIN > nMaxReloadSampleTime)
            nMaxReloadSampleTime = GetReloadSampleTimeA(false) + WEAPON_RELOAD_SAMPLE_MARGIN;
        else if (GetReloadSampleTimeA(true) + WEAPON_RELOAD_SAMPLE_MARGIN > nMaxReloadSampleTime)
            nMaxReloadSampleTime = GetReloadSampleTimeA(true) + WEAPON_RELOAD_SAMPLE_MARGIN;
        else if (GetReloadSampleTimeB(false) + WEAPON_RELOAD_SAMPLE_MARGIN > nMaxReloadSampleTime)
            nMaxReloadSampleTime = GetReloadSampleTimeB(false) + WEAPON_RELOAD_SAMPLE_MARGIN;
        else if (GetReloadSampleTimeB(true) + WEAPON_RELOAD_SAMPLE_MARGIN > nMaxReloadSampleTime)
            nMaxReloadSampleTime = GetReloadSampleTimeB(true) + WEAPON_RELOAD_SAMPLE_MARGIN;

        return nMaxReloadSampleTime;
    }
}
