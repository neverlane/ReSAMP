#include "HandlingMgr.h"

#include "../Core/FileMgr.h"
#include "../Core/Maths/Maths.h"
#include "../ModLoader/DataMerge.h"
#include "../World/Camera/Camera.h"
#include "VehicleAnimGroupData.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char VehicleNames[VT_MAX][MAX_KEYWORD_LENGTH] = {
    "LANDSTAL", "BRAVURA",  "BUFFALO",  "LINERUN",  "PEREN",    "SENTINEL", "DUMPER",   "FIRETRUK",  "TRASH",     "STRETCH",   "MANANA",    "INFERNUS", "VOODOO",   "PONY",
    "MULE",     "CHEETAH",  "AMBULAN",  "MOONBEAM", "ESPERANT", "TAXI",     "WASHING",  "BOBCAT",    "MRWHOOP",   "BFINJECT",  "PREMIER",   "ENFORCER", "SECURICA", "BANSHEE",
    "BUS",      "RHINO",    "BARRACKS", "HOTKNIFE", "ARTICT1",  "PREVION",  "COACH",    "CABBIE",    "STALLION",  "RUMPO",     "RCBANDIT",  "ROMERO",   "PACKER",   "MONSTER",
    "ADMIRAL",  "TRAM",     "AIRTRAIN", "ARTICT2",  "TURISMO",  "FLATBED",  "YANKEE",   "GOLFCART",  "SOLAIR",    "TOPFUN",    "GLENDALE",  "OCEANIC",  "PATRIOT",  "HERMES",
    "SABRE",    "ZR350",    "WALTON",   "REGINA",   "COMET",    "BURRITO",  "CAMPER",   "BAGGAGE",   "DOZER",     "RANCHER",   "FBIRANCH",  "VIRGO",    "GREENWOO", "HOTRING",
    "SANDKING", "BLISTAC",  "BOXVILLE", "BENSON",   "MESA",     "BLOODRA",  "BLOODRB",  "SUPERGT",   "ELEGANT",   "JOURNEY",   "PETROL",    "RDTRAIN",  "NEBULA",   "MAJESTIC",
    "BUCCANEE", "CEMENT",   "TOWTRUCK", "FORTUNE",  "CADRONA",  "FBITRUCK", "WILLARD",  "FORKLIFT",  "TRACTOR",   "COMBINE",   "FELTZER",   "REMINGTN", "SLAMVAN",  "BLADE",
    "FREIGHT",  "STREAK",   "VINCENT",  "BULLET",   "CLOVER",   "SADLER",   "RANGER",   "HUSTLER",   "INTRUDER",  "PRIMO",     "TAMPA",     "SUNRISE",  "MERIT",    "UTILITY",
    "YOSEMITE", "WINDSOR",  "MTRUCK_A", "MTRUCK_B", "URANUS",   "JESTER",   "SULTAN",   "STRATUM",   "ELEGY",     "RCTIGER",   "FLASH",     "TAHOMA",   "SAVANNA",  "BANDITO",
    "FREIFLAT", "CSTREAK",  "KART",     "MOWER",    "DUNE",     "SWEEPER",  "BROADWAY", "TORNADO",   "DFT30",     "HUNTLEY",   "STAFFORD",  "NEWSVAN",  "TUG",      "PETROTR",
    "EMPEROR",  "FLOAT",    "EUROS",    "HOTDOG",   "CLUB",     "ARTICT3",  "RCCAM",    "POLICE_LA", "POLICE_SF", "POLICE_VG", "POLRANGER", "PICADOR",  "SWATVAN",  "ALPHA",
    "PHOENIX",  "BAGBOXA",  "BAGBOXB",  "STAIRS",   "BOXBURG",  "FARM_TR1", "UTIL_TR1", "ROLLER",    "BIKE",      "MOPED",     "DIRTBIKE",  "FCR900",   "NRG500",   "HPV1000",
    "BF400",    "WAYFARER", "QUADBIKE", "BMX",      "CHOPPERB", "MTB",      "FREEWAY",  "PREDATOR",  "SPEEDER",   "REEFER",    "RIO",       "SQUALO",   "TROPIC",   "COASTGRD",
    "DINGHY",   "MARQUIS",  "CUPBOAT",  "LAUNCH",   "SEAPLANE", "VORTEX",   "RUSTLER",  "BEAGLE",    "CROPDUST",  "STUNT",     "SHAMAL",    "HYDRA",    "NEVADA",   "AT400",
    "ANDROM",   "DODO",     "SPARROW",  "SEASPAR",  "MAVERICK", "COASTMAV", "POLMAV",   "HUNTER",    "LEVIATHN",  "CARGOBOB",  "RAINDANC",  "RCBARON",  "RCGOBLIN", "RCRAIDER"};

void cHandlingDataMgr::Initialise()
{
    LoadHandlingData();
    m_fWheelFriction = 0.9f;
    m_aResistanceTable[RT_AIR] = 1.0f;
    m_aResistanceTable[RT_WATER] = 0.8f;
    m_aResistanceTable[RT_ROLLING] = 0.98f;
}

void cHandlingDataMgr::LoadHandlingData()
{
    FILE* fid;

    fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\HANDLING.CFG"), "rb");

    int veh;
    char* pLine;
    tHandlingData* pHand = NULL;
    tBikeHandlingData* pBikeHand = NULL;
    tFlyingHandlingData* pFlyingHand = NULL;
    tBoatHandlingData* pBoatHand = NULL;

    while ((pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (!strcmp(pLine, ";the end"))
            break;

        if (pLine[0] == ';')
        {
        }
        else if (pLine[0] == '!')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                    case 1:
                        veh = FindExactWord(token, (char*)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                        pBikeHand = &m_aBikeHandlingData[veh - VT_BIKE];
                        pBikeHand->nVehicleID = (tVehicleType)veh;
                        break;
                    case 2:
                        pBikeHand->fLeanFwdCOMMult = atof(token);
                        break;
                    case 3:
                        pBikeHand->fLeanFwdForceMult = atof(token);
                        break;
                    case 4:
                        pBikeHand->fLeanBakCOMMult = atof(token);
                        break;
                    case 5:
                        pBikeHand->fLeanBakForceMult = atof(token);
                        break;
                    case 6:
                        pBikeHand->fMaxBankAngle = atof(token);
                        break;
                    case 7:
                        pBikeHand->fFullAnimAngle = atof(token);
                        break;
                    case 8:
                        pBikeHand->fDesLeanReturnFrac = atof(token);
                        break;
                    case 9:
                        pBikeHand->fSpeedSteerFrac = atof(token);
                        break;
                    case 10:
                        pBikeHand->fSlippySpeedSteerMult = atof(token);
                        break;
                    case 11:
                        pBikeHand->fNoRiderCOMz = atof(token);
                        break;
                    case 12:
                        pBikeHand->fWheelieBalancePoint = atof(token);
                        break;
                    case 13:
                        pBikeHand->fStoppieBalancePoint = atof(token);
                        break;
                    case 14:
                        pBikeHand->fWheelieSteerMult = atof(token);
                        break;
                    case 15:
                        pBikeHand->fRearBalanceMult = atof(token);
                        break;
                    case 16:
                        pBikeHand->fFrontBalanceMult = atof(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);
            ConvertBikeDataToGameUnits(pBikeHand);
        }
        else if (pLine[0] == '$')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                    case 1:
                        veh = FindExactWord(token, (char*)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                        pFlyingHand = &m_aFlyingHandlingData[veh - VT_SEAPLANE];
                        pFlyingHand->nVehicleID = (tVehicleType)veh;
                        break;
                    case 2:
                        pFlyingHand->fThrust = atof(token);
                        break;
                    case 3:
                        pFlyingHand->fThrustFallOff = atof(token);
                        break;
                    case 4:
                        pFlyingHand->fYawMult = atof(token);
                        break;
                    case 5:
                        pFlyingHand->fYawStabilise = atof(token);
                        break;
                    case 6:
                        pFlyingHand->fSideSlipMult = atof(token);
                        break;
                    case 7:
                        pFlyingHand->fRollMult = atof(token);
                        break;
                    case 8:
                        pFlyingHand->fRollStabilise = atof(token);
                        break;
                    case 9:
                        pFlyingHand->fPitchMult = atof(token);
                        break;
                    case 10:
                        pFlyingHand->fPitchStabilise = atof(token);
                        break;
                    case 11:
                        pFlyingHand->fFormLiftMult = atof(token);
                        break;
                    case 12:
                        pFlyingHand->fAttackLiftMult = atof(token);
                        break;
                    case 13:
                        pFlyingHand->fGearUpResMult = atof(token);
                        break;
                    case 14:
                        pFlyingHand->fGearDownLiftMult = atof(token);
                        break;
                    case 15:
                        pFlyingHand->fWindMult = atof(token);
                        break;
                    case 16:
                        pFlyingHand->fMoveRes = atof(token);
                        break;
                    case 17:
                        pFlyingHand->vecTurnRes.x = atof(token);
                        break;
                    case 18:
                        pFlyingHand->vecTurnRes.y = atof(token);
                        break;
                    case 19:
                        pFlyingHand->vecTurnRes.z = atof(token);
                        break;
                    case 20:
                        pFlyingHand->vecSpeedRes.x = atof(token);
                        break;
                    case 21:
                        pFlyingHand->vecSpeedRes.y = atof(token);
                        break;
                    case 22:
                        pFlyingHand->vecSpeedRes.z = atof(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);
        }
        else if (pLine[0] == '%')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                    case 1:
                        veh = FindExactWord(token, (char*)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                        pBoatHand = GetBoatPointer(veh);
                        pBoatHand->nVehicleID = (tVehicleType)veh;
                        break;
                    case 2:
                        pBoatHand->fThrustOffsetY = atof(token);
                        break;
                    case 3:
                        pBoatHand->fThrustOffsetZ = atof(token);
                        break;
                    case 4:
                        pBoatHand->fThrustAppOffsetZ = atof(token);
                        break;
                    case 5:
                        pBoatHand->fAquaplaneForce = atof(token);
                        break;
                    case 6:
                        pBoatHand->fAquaplaneLimit = atof(token);
                        break;
                    case 7:
                        pBoatHand->fAquaplaneOffsetY = atof(token);
                        break;
                    case 8:
                        pBoatHand->fWaveAudioMult = atof(token);
                        break;
                    case 9:
                        pBoatHand->vecMoveResistance.x = atof(token);
                        break;
                    case 10:
                        pBoatHand->vecMoveResistance.y = atof(token);
                        break;
                    case 11:
                        pBoatHand->vecMoveResistance.z = atof(token);
                        break;
                    case 12:
                        pBoatHand->vecTurnResistance.x = atof(token);
                        break;
                    case 13:
                        pBoatHand->vecTurnResistance.y = atof(token);
                        break;
                    case 14:
                        pBoatHand->vecTurnResistance.z = atof(token);
                        break;
                    case 15:
                        pBoatHand->Look_L_R_CamHeight = atof(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);
        }
        else if (pLine[0] == '^')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            int index = -1;
            int firstGroup = 0;
            int secondGroup = 0;
            int flags;
            int specialFlags;
            float criticalAnimTimes[CVehicleAnimGroup::MAX_INOUT];
            float processDoorStartTimes[CVehicleAnimGroup::MAX_DOOR_TIMES];
            float processDoorStopTimes[CVehicleAnimGroup::MAX_DOOR_TIMES];

            token = strtok(pLine, seps);
            flags = 0;
            specialFlags = 0;
            do
            {
                switch (count)
                {
                    case 1:
                        index = atoi(token);
                        break;
                    case 2:
                        firstGroup = atoi(token);
                        break;
                    case 3:
                        secondGroup = atoi(token);
                        break;
                    case 4:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 0.0f);
                        break;
                    case 5:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 1.0f);
                        break;
                    case 6:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 2.0f);
                        break;
                    case 7:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 3.0f);
                        break;
                    case 8:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 4.0f);
                        break;
                    case 9:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 5.0f);
                        break;
                    case 10:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 6.0f);
                        break;
                    case 11:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 7.0f);
                        break;
                    case 12:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 8.0f);
                        break;
                    case 13:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 9.0f);
                        break;
                    case 14:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 10.0f);
                        break;
                    case 15:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 11.0f);
                        break;
                    case 16:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 12.0f);
                        break;
                    case 17:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 13.0f);
                        break;
                    case 18:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 14.0f);
                        break;
                    case 19:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 15.0f);
                        break;
                    case 20:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 16.0f);
                        break;
                    case 21:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 17.0f);
                        break;
                    case 22:
                        criticalAnimTimes[CVehicleAnimGroup::GET_IN] = atof(token);
                        break;
                    case 23:
                        criticalAnimTimes[CVehicleAnimGroup::JUMP_OUT] = atof(token);
                        break;
                    case 24:
                        criticalAnimTimes[CVehicleAnimGroup::GET_OUT] = atof(token);
                        break;
                    case 25:
                        criticalAnimTimes[CVehicleAnimGroup::JACKED_OUT] = atof(token);
                        break;
                    case 26:
                        criticalAnimTimes[CVehicleAnimGroup::FALL_OUT] = atof(token);
                        break;
                    case 27:
                        processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE] = atof(token);
                        break;
                    case 28:
                        processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE] = atof(token);
                        break;
                    case 29:
                        processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE] = atof(token);
                        break;
                    case 30:
                        processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE] = atof(token);
                        break;
                    case 31:
                        processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE] = atof(token);
                        break;
                    case 32:
                        processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE] = atof(token);
                        break;
                    case 33:
                        processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE] = atof(token);
                        break;
                    case 34:
                        processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE] = atof(token);
                        break;
                    case 35:
                        specialFlags = atoi(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);

            if (index >= 0 && index < NUM_VEHICLE_ANIM_GROUPS)
            {
                CVehicleAnimGroup v;
                v.Set(firstGroup + ANIM_VEH_STD, secondGroup + ANIM_VEH_STD, flags, specialFlags, criticalAnimTimes, processDoorStartTimes, processDoorStopTimes);
                CVehicleAnimGroupData::Set(index, v);
            }
        }
        else
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                    case 0:
                        veh = FindExactWord(token, (char*)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                        pHand = &m_aHandlingData[veh];
                        pHand->nVehicleID = (tVehicleType)veh;
                        break;
                    case 1:
                        pHand->fMass = atof(token);
                        break;
                    case 2:
                        pHand->fTurnMass = atof(token);
                        break;
                    case 3:
                        pHand->fDragCoeff = atof(token);
                        break;
                    case 4:
                        pHand->CentreOfMass.x = atof(token);
                        break;
                    case 5:
                        pHand->CentreOfMass.y = atof(token);
                        break;
                    case 6:
                        pHand->CentreOfMass.z = atof(token);
                        break;
                    case 7:
                        pHand->nPercentSubmerged = atoi(token);
                        break;
                    case 8:
                        pHand->fTractionMultiplier = atof(token);
                        break;
                    case 9:
                        pHand->fTractionLoss = atof(token);
                        break;
                    case 10:
                        pHand->fTractionBias = atof(token);
                        break;
                    case 11:
                        pHand->Transmission.m_nNumberOfGears = atoi(token);
                        break;
                    case 12:
                        pHand->Transmission.m_fMaxVelocity = atof(token);
                        break;
                    case 13:
                        pHand->Transmission.m_fEngineAcceleration = atof(token) * 0.4;
                        break;
                    case 14:
                        pHand->Transmission.m_fEngineInertia = atof(token);
                        break;
                    case 15:
                        pHand->Transmission.m_nDriveType = token[0];
                        break;
                    case 16:
                        pHand->Transmission.m_nEngineType = token[0];
                        break;
                    case 17:
                        pHand->fBrakeDeceleration = atof(token);
                        break;
                    case 18:
                        pHand->fBrakeBias = atof(token);
                        break;
                    case 19:
                        pHand->bABS = atoi(token);
                        break;
                    case 20:
                        pHand->fSteeringLock = atof(token);
                        break;
                    case 21:
                        pHand->fSuspensionForce = atof(token);
                        break;
                    case 22:
                        pHand->fSuspensionDamping = atof(token);
                        break;
                    case 23:
                        pHand->fSuspensionHighSpdComDamp = atof(token);
                        break;
                    case 24:
                        pHand->fSuspensionUpperLimit = atof(token);
                        break;
                    case 25:
                        pHand->fSuspensionLowerLimit = atof(token);
                        break;
                    case 26:
                        pHand->fSuspensionBias = atof(token);
                        break;
                    case 27:
                        pHand->fSuspensionAntiDive = atof(token);
                        break;
                    case 28:
                        pHand->fSeatOffsetDist = atof(token);
                        break;
                    case 29:
                        pHand->fCollisionDamageMultiplier = atof(token);
                        break;
                    case 30:
                        pHand->nMonetaryValue = atoi(token);
                        break;
                    case 31:
                        sscanf(token, "%x", &pHand->mFlags);
                        break;
                    case 32:
                        sscanf(token, "%x", &pHand->hFlags);
                        pHand->Transmission.m_nFlags = pHand->hFlags;
                        break;
                    case 33:
                        pHand->HeadLightType = atoi(token);
                        break;
                    case 34:
                        pHand->RearLightType = atoi(token);
                        break;
                    case 35:
                        pHand->AnimGroup = atoi(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);
            ConvertDataToGameUnits(pHand);
        }
    }

    CFileMgr::CloseFile(fid);
}

int cHandlingDataMgr::FindExactWord(char* szLine, char* szArray, int nWidth, int nMaxCount)
{
    // silentpatch: a whole word match, a name being the start of another one picked the wrong entry
    for (int index = 0; index < nMaxCount; index++)
    {
        if (strcmp(szLine, szArray + index * nWidth) == 0)
            return index;
    }

    return nMaxCount;
}

cHandlingDataMgr::cHandlingDataMgr()
{
    memset(this, 0, sizeof(cHandlingDataMgr));
}

int32 cHandlingDataMgr::GetHandlingId(const char* pName)
{
    int32 i;

    for (i = 0; i < VT_MAX; i++)
    {
        if (!strncmp(pName, VehicleNames[i], MAX_KEYWORD_LENGTH))
            break;
    }

    return i;
}

void cHandlingDataMgr::ConvertDataToGameUnits(tHandlingData* pHand)
{
    pHand->Transmission.m_fEngineAcceleration *= GAME_ACCELERATION_CONST;
    pHand->Transmission.m_fMaxVelocity *= GAME_VELOCITY_CONST;
    pHand->fBrakeDeceleration *= GAME_ACCELERATION_CONST;

    pHand->fBuoyancyConstant = pHand->fMass * 0.008f * 100.0f / pHand->nPercentSubmerged;

    pHand->fCollisionDamageMultiplier = pHand->fCollisionDamageMultiplier * HANDLING_COLLISION_DAMAGE_MASS / pHand->fMass;

    float fSpeed = pHand->Transmission.m_fMaxVelocity;
    float fThrust;
    float fDrag;
    do
    {
        if (!(fSpeed > 0.0f))
            break;
        fSpeed -= 0.01f;
        fThrust = pHand->Transmission.m_fEngineAcceleration * (1.0 - 5.0 / 6.0);

        if (pHand->fDragCoeff < 0.01f)
            fDrag = -fSpeed * (1.0f / (pHand->fDragCoeff * (fSpeed * fSpeed) + 1.0f) - 1.0f);
        else
            fDrag = fSpeed * fSpeed * (0.5f * pHand->fDragCoeff / GAME_AIR_RESISTANCE_MASS);
    }
    while (fThrust < fDrag);

    if (pHand->nVehicleID == VT_RCBANDIT)
    {
        pHand->Transmission.m_fMaxFlatVelocity = pHand->Transmission.m_fMaxVelocity;
        pHand->Transmission.m_fMaxReverseVelocity = -pHand->Transmission.m_fMaxVelocity;
    }
    else if (pHand->hFlags & HF_USE_TOPSPEED_LIMIT)
    {
        pHand->Transmission.m_fMaxFlatVelocity = pHand->Transmission.m_fMaxVelocity / 1.2f;
        pHand->Transmission.m_fMaxReverseVelocity = MIN(-0.2f, pHand->Transmission.m_fMaxFlatVelocity * -0.25f);
    }
    else if (pHand->nVehicleID >= VT_BIKE && pHand->nVehicleID <= VT_FREEWAY)
    {
        pHand->Transmission.m_fMaxFlatVelocity = fSpeed;
        pHand->Transmission.m_fMaxVelocity = fSpeed * 1.2f;
        pHand->Transmission.m_fMaxReverseVelocity = -0.05f;
    }
    else
    {
        pHand->Transmission.m_fMaxFlatVelocity = fSpeed;
        pHand->Transmission.m_fMaxVelocity = fSpeed * 1.2f;
        pHand->Transmission.m_fMaxReverseVelocity = MIN(-0.2f, pHand->Transmission.m_fMaxFlatVelocity * -0.3f);
    }

    if (pHand->Transmission.m_nDriveType != '4')
        pHand->Transmission.m_fEngineAcceleration *= 0.5f;
    else
        pHand->Transmission.m_fEngineAcceleration *= 0.25f;

    pHand->Transmission.InitGearRatios();
}

void cHandlingDataMgr::ConvertBikeDataToGameUnits(tBikeHandlingData* pBikeHand)
{
    pBikeHand->fMaxBankAngle = CMaths::Sin(DEGTORAD(pBikeHand->fMaxBankAngle));
    pBikeHand->fFullAnimAngle = DEGTORAD(pBikeHand->fFullAnimAngle);
    pBikeHand->fWheelieBalancePoint = CMaths::Sin(DEGTORAD(pBikeHand->fWheelieBalancePoint));
    pBikeHand->fStoppieBalancePoint = CMaths::Sin(DEGTORAD(pBikeHand->fStoppieBalancePoint));
}

tFlyingHandlingData* cHandlingDataMgr::GetFlyingPointer(uint8 plane)
{
    if (plane >= VT_SEAPLANE && plane <= VT_RCRAIDER)
        return &m_aFlyingHandlingData[plane - VT_SEAPLANE];

    return &m_aFlyingHandlingData[0];
}

tBoatHandlingData* cHandlingDataMgr::GetBoatPointer(uint8 boat)
{
    if (boat >= VT_PREDATOR && boat <= VT_SEAPLANE)
        return &m_aBoatHandlingData[boat - VT_PREDATOR];

    return &m_aBoatHandlingData[0];
}

cHandlingDataMgr mod_HandlingManager;
