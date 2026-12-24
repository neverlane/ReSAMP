#include "Stats.h"

#include "../Core/FileMgr.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModLoader/DataMerge.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Network/NetGame.h"

#include <stdio.h>

float CStats::StatTypesFloat[MAX_FLOAT_STATS];
int32 CStats::StatTypesInt[MAX_INT_STATS];

void CPedStats::Initialise()
{
    ms_apPedStats = new CPedStats[PEDSTAT_NUM];

    for (uint16 i = 0; i < PEDSTAT_NUM; i++)
    {
        ms_apPedStats[i].m_fMaxHeadingChange = 15.0f;
        ms_apPedStats[i].m_nTemper = 50;
        ms_apPedStats[i].m_fDefendMult = 1.0f;
    }

    LoadPedStats();
}

void CPedStats::LoadPedStats()
{
    char* pLine;
    FILE* fid;
    char aString[32];
    int32 nFear, nTemper, nLawfulness, nSexiness, nFlags;
    float fFleeDist, fHeadingRate, fAttackMult, fDefendMult;

    fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\PEDSTATS.DAT"), "r");

    uint32 i = 0;
    for (pLine = CFileMgr::LoadLine(fid); pLine; pLine = CFileMgr::LoadLine(fid))
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        sscanf(pLine, "%31s %f %f %d %d %d %d %f %f %d", aString, &fFleeDist, &fHeadingRate, &nFear, &nTemper, &nLawfulness, &nSexiness, &fAttackMult, &fDefendMult, &nFlags);

        StrCopy(ms_apPedStats[i].m_sPedStatName, aString);
        ms_apPedStats[i].m_fMaxHeadingChange = fHeadingRate;
        ms_apPedStats[i].m_nTemper = nTemper;
        ms_apPedStats[i].m_fDefendMult = fDefendMult;

        i++;
    }

    CFileMgr::CloseFile(fid);
}

void CStats::Init()
{
    int32 i;

    for (i = 0; i < MAX_FLOAT_STATS; i++)
        StatTypesFloat[i] = 0.0f;

    CTimer::m_snTimeInMilliseconds = 0;

    for (i = 0; i < MAX_INT_STATS; i++)
        StatTypesInt[i] = 0;

    SetStatValue(MAX_HEALTH, 569.0f);
    SetStatValue(STAMINA, 100.0f);
}

float CStats::GetStatValue(uint16 index)
{
    if (index < MAX_FLOAT_STATS)
        return StatTypesFloat[index];
    if (index >= FIRST_INT_STAT && index < MAX_INT_FLOAT_STATS)
        return (float)StatTypesInt[index - FIRST_INT_STAT];
    return 0.0f;
}

void CStats::SetStatValue(uint16 index, float NewValue)
{
    // sa-mp: SetMaxStats locks the stats
    if (CNetGame::ms_bStatsLocked)
        return;
    if (index < MAX_FLOAT_STATS)
        StatTypesFloat[index] = NewValue;
    else if (index >= FIRST_INT_STAT && index < MAX_INT_FLOAT_STATS)
        StatTypesInt[index - FIRST_INT_STAT] = (int16)NewValue;
}

void CStats::IncrementStat(uint16 index, float amount)
{
    if (amount > 0.0f)
        SetStatValue(index, GetStatValue(index) + amount);
}

void CStats::DecrementStat(uint16 index, float amount)
{
    if (amount > 0.0f)
        SetStatValue(index, CMaths::Max(GetStatValue(index) - amount, 0.0f));
}

void CStats::SetNewRecordStat(uint16 index, float NewLevel)
{
    SetStatValue(index, CMaths::Max(GetStatValue(index), NewLevel));
}

float CStats::GetFatAndMuscleModifier(eStatModAbilities nAbility)
{
    static const float BASE_FAT_LEVEL = 200.0f;
    static const float BASE_MUSCLE_LEVEL = 50.0f;
    static const float MAX_HEALTH_MULT = 176.0f;

    float fModifier = 1.0f;

    switch (nAbility)
    {
        case STAT_MODIFIER_CLIMB_HEIGHT:
            if (GetStatValue(FAT) > 800.0f)
                fModifier = 2.0f;
            else if (GetStatValue(FAT) > 400.0f)
                fModifier = 1.0f;
            else
                fModifier = 0.0f;
            break;
        case STAT_MODIFIER_CLIMB_SPEED:
        {
            static const float CLIMB_FAT_MULT = -0.4f;
            static const float CLIMB_MUSCLE_MULT = 0.2f;
            fModifier = 1.0f + CLIMB_FAT_MULT * CMaths::Max(0.0f, (GetStatValue(FAT) - BASE_FAT_LEVEL) / (1000.0f - BASE_FAT_LEVEL));
            fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * CLIMB_MUSCLE_MULT / (1000.0f - BASE_MUSCLE_LEVEL);
            if (fModifier < 0.7f)
                fModifier = 0.7f;
            break;
        }
        case STAT_MODIFIER_JUMP_SPEED:
        {
            static const float JUMP_FAT_MULT = -0.2f;
            static const float JUMP_MUSCLE_MULT = -0.1f;
            fModifier = 1.0f + JUMP_FAT_MULT * CMaths::Max(0.0f, (GetStatValue(FAT) - BASE_FAT_LEVEL) / (1000.0f - BASE_FAT_LEVEL));
            fModifier += JUMP_MUSCLE_MULT * (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) / (1000.0f - BASE_MUSCLE_LEVEL);
            if (fModifier < 0.8f)
                fModifier = 0.8f;
            break;
        }
        case STAT_MODIFIER_FIGHT_SPEED:
        {
            static const float FIGHT_FAT_MULT = -0.2f;
            static const float FIGHT_MUSCLE_MULT = -0.1f;
            fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * FIGHT_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
            fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * FIGHT_MUSCLE_MULT / (1000.0f - BASE_MUSCLE_LEVEL);
            if (fModifier < 0.8f)
                fModifier = 0.8f;
            return fModifier;
        }
        case STAT_MODIFIER_FIGHT_DAMAGE:
        {
            static const float FIGHTDAM_FAT_MULT = 0.5f;
            static const float FIGHTDAM_MUSCLE_MULT = 1.0f;
            fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * FIGHTDAM_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
            fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * FIGHTDAM_MUSCLE_MULT / (1000.0f - BASE_MUSCLE_LEVEL);
            if (fModifier > 2.0f)
                fModifier = 2.0f;
            break;
        }
        case STAT_MODIFIER_BMX_SPRINT_SPEED:
        {
            static const float BMXSPRINT_FAT_MULT = -1.0f;
            static const float BMXSPRINT_MUSCLE_MULT = 0.5f;
            static const float BMXSPRINT_STAMINA_MULT = 0.5f;
            static const float BMXSPRINT_SKILL_MULT = 1.0f;
            fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * BMXSPRINT_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
            fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * BMXSPRINT_MUSCLE_MULT / (1000.0f - BASE_MUSCLE_LEVEL);
            fModifier += (GetStatValue(STAMINA) / 1000.0f) * BMXSPRINT_STAMINA_MULT;
            fModifier += (GetStatValue(CYCLE_SKILL) / 1000.0f) * BMXSPRINT_SKILL_MULT;
            if (fModifier > 2.0f)
                fModifier = 2.0f;
            else if (fModifier < 0.25f)
                fModifier = 0.25f;
            break;
        }
        case STAT_MODIFIER_BMX_BUNNYHOP:
        {
            static const float BMXHOP_FAT_MULT = -0.5f;
            static const float BMXHOP_SKILL_MULT = 1.0f;
            fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * BMXHOP_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
            fModifier += (GetStatValue(CYCLE_SKILL) / 1000.0f) * BMXHOP_SKILL_MULT;
            if (fModifier > 2.0f)
                fModifier = 2.0f;
            else if (fModifier < 0.5f)
                fModifier = 0.5f;
            break;
        }
        case STAT_MODIFIER_SPRINT_ENERGY:
        {
            static const float SPRINT_MAX_TIME = 3000.0f;
            fModifier = (GetStatValue(STAMINA) / 1000.0f) * SPRINT_MAX_TIME + 150.0f;
            break;
        }
        case STAT_MODIFIER_BREATH_UNDERWATER:
        {
            static const float BREATH_MAX_TIME = 3000.0f;
            fModifier = ((GetStatValue(UNDERWATER_BREATH_STAMINA) + GetStatValue(STAMINA)) / 2000.0f) * BREATH_MAX_TIME + 1000.0f;
            break;
        }
        case STAT_MODIFIER_MAX_HEALTH:
            fModifier = (GetStatValue(MAX_HEALTH) / 1000.0f) * MAX_HEALTH_MULT;
            break;
        case STAT_MODIFIER_MAX_HEALTH_LIMIT:
            fModifier = MAX_HEALTH_MULT;
            break;
        case STAT_MODIFIER_BIKE_WHEELIE_MULT:
        {
            static const float BIKE_WHEELIE_FORCE_MULT = 0.5f;
            fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_WHEELIE_FORCE_MULT;
            break;
        }
        case STAT_MODIFIER_BIKE_BALANCE_FORCE:
        {
            static const float BIKE_BALANCE_FORCE_MULT = 0.3f;
            fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_BALANCE_FORCE_MULT;
            break;
        }
        case STAT_MODIFIER_BIKE_BALANCE_DAMPING:
        {
            static const float BIKE_BALANCE_DAMP_MULT = 0.25f;
            fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_BALANCE_DAMP_MULT;
            break;
        }
        case STAT_MODIFIER_CAR_INAIR_BALANCE:
        {
            static const float INAIR_DRIVING_SKILL_MULT = 0.5f;
            static const float INAIR_FAT_MULT = 0.5f;
            fModifier = 1.0f + (GetStatValue(DRIVING_SKILL) / 1000.0f) * INAIR_DRIVING_SKILL_MULT;
            fModifier += (GetStatValue(FAT) - BASE_FAT_LEVEL) * INAIR_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
            if (fModifier > 1.0f)
                fModifier = 1.0f;
            break;
        }
    }

    return fModifier;
}
