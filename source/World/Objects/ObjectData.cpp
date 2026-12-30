#include "ObjectData.h"

#include "../../Collision/ColModel.h"
#include "../../Core/FileMgr.h"
#include "../../ModLoader/DataMerge.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../Scene/Effects/FxManager.h"
#include "Object.h"

#include <stdio.h>
#include <string.h>

CObjectInfo CObjectData::ms_aObjectInfo[NUM_OBJECT_INFOS];

void CObjectData::Initialise(const char* pFilename, bool bReload)
{
    uint32 loop;
    bool bFound;

    ms_aObjectInfo[0].m_fMass = 99999.0f;
    ms_aObjectInfo[0].m_fTurnMass = 99999.0f;
    ms_aObjectInfo[0].m_fAirResistance = 0.99f;
    ms_aObjectInfo[0].m_fElasticity = 0.1f;
    ms_aObjectInfo[0].m_fBuoyancyConstant = 99999.0f * PHYSICAL_GRAVITY * (100.0f / 50.0f);
    ms_aObjectInfo[0].m_fUprootLimit = 0.0f;
    ms_aObjectInfo[0].m_fCollisionDamageMultiplier = 1.0f;
    ms_aObjectInfo[0].m_nCollisionDamageEffect = 0;
    ms_aObjectInfo[0].m_nCollisionSpecial = OB_COL_DEFAULT;
    ms_aObjectInfo[0].m_CamAvoidThis = CAMERA_ALLOW_COLLISION;

    ms_aObjectInfo[1] = ms_aObjectInfo[0];
    ms_aObjectInfo[1].m_CamAvoidThis = CAMERA_DISALLOW_COLLISION;

    ms_aObjectInfo[2] = ms_aObjectInfo[0];
    ms_aObjectInfo[2].m_nCollisionSpecial = OB_COL_FENCE;

    ms_aObjectInfo[3] = ms_aObjectInfo[0];
    ms_aObjectInfo[3].m_nCollisionSpecial = OB_COL_FENCE;
    ms_aObjectInfo[3].m_CamAvoidThis = CAMERA_DISALLOW_COLLISION;

    ms_aObjectInfo[4] = ms_aObjectInfo[0];
    ms_aObjectInfo[4].m_nCollisionSpecial = OB_COL_GRENADE;

    FILE* fid;
    char* pLine;

    fid = CFileMgr::OpenFile(CModData::GetPath(pFilename), "rb");

    int32 nObjectIndex = 5;

    for (pLine = CFileMgr::LoadLine(fid); pLine; pLine = CFileMgr::LoadLine(fid))
    {
        if (*pLine == ';' || *pLine == '\0')
            continue;

        if (*pLine == '*')
            break;
        memset(&ms_aObjectInfo[nObjectIndex], 0, sizeof(CObjectInfo));

        char name[256];
        char fxName[256];
        int32 fxMode;
        int32 causesExplosion;
        float fPercentSubmerged;
        uint32 Num1, Num2, CamAvoid;
        int32 produceSparks;

        sscanf(pLine, "%255s %f %f %f %f %f %f %f %d %d %d %d %d %f %f %f %255s %f %f %f %f %f %d %d", name, &ms_aObjectInfo[nObjectIndex].m_fMass,
               &ms_aObjectInfo[nObjectIndex].m_fTurnMass, &ms_aObjectInfo[nObjectIndex].m_fAirResistance, &ms_aObjectInfo[nObjectIndex].m_fElasticity, &fPercentSubmerged,
               &ms_aObjectInfo[nObjectIndex].m_fUprootLimit, &ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier, &Num1, &Num2, &CamAvoid, &causesExplosion, &fxMode,
               &ms_aObjectInfo[nObjectIndex].m_fxOffset.x, &ms_aObjectInfo[nObjectIndex].m_fxOffset.y, &ms_aObjectInfo[nObjectIndex].m_fxOffset.z, fxName,
               &ms_aObjectInfo[nObjectIndex].m_smashMult, &ms_aObjectInfo[nObjectIndex].m_breakVelX, &ms_aObjectInfo[nObjectIndex].m_breakVelY,
               &ms_aObjectInfo[nObjectIndex].m_breakVelZ, &ms_aObjectInfo[nObjectIndex].m_breakVelRand, &ms_aObjectInfo[nObjectIndex].m_gunBreakMode, &produceSparks);
        ms_aObjectInfo[nObjectIndex].m_produceSparks = produceSparks;

        ms_aObjectInfo[nObjectIndex].m_pFxSysBP = NULL;
        ms_aObjectInfo[nObjectIndex].m_fxMode = fxMode;
        if (fxMode > 0)
            ms_aObjectInfo[nObjectIndex].m_pFxSysBP = g_fxMan.FindFxSystemBP(fxName);

        ms_aObjectInfo[nObjectIndex].m_fBuoyancyConstant = ms_aObjectInfo[nObjectIndex].m_fMass * (100.0f / fPercentSubmerged) * PHYSICAL_GRAVITY;
        ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect = Num1;
        ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial = Num2;
        ms_aObjectInfo[nObjectIndex].m_CamAvoidThis = CamAvoid;
        ms_aObjectInfo[nObjectIndex].m_causesExplosion = causesExplosion;

        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(name, NULL);
        if (pModelInfo)
        {
            if (ms_aObjectInfo[nObjectIndex].m_fMass == ms_aObjectInfo[0].m_fMass &&
                ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier == ms_aObjectInfo[0].m_fCollisionDamageMultiplier &&
                ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect == ms_aObjectInfo[0].m_nCollisionDamageEffect &&
                (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[0].m_nCollisionSpecial ||
                 ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[2].m_nCollisionSpecial))
            {
                if (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[0].m_nCollisionSpecial)
                {
                    if (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == CAMERA_DISALLOW_COLLISION)
                        pModelInfo->SetDynamicIndex(1);
                    else
                        pModelInfo->SetDynamicIndex(0);
                }
                else
                {
                    if (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == CAMERA_DISALLOW_COLLISION)
                        pModelInfo->SetDynamicIndex(3);
                    else
                        pModelInfo->SetDynamicIndex(2);
                }
            }
            else
            {
                bFound = false;
                loop = 0;
                while (loop < (uint32)nObjectIndex && !bFound)
                {
                    if ((ms_aObjectInfo[nObjectIndex].m_fMass == ms_aObjectInfo[loop].m_fMass) && (ms_aObjectInfo[nObjectIndex].m_fTurnMass == ms_aObjectInfo[loop].m_fTurnMass) &&
                        (ms_aObjectInfo[nObjectIndex].m_fAirResistance == ms_aObjectInfo[loop].m_fAirResistance) &&
                        (ms_aObjectInfo[nObjectIndex].m_fElasticity == ms_aObjectInfo[loop].m_fElasticity) &&
                        (ms_aObjectInfo[nObjectIndex].m_fBuoyancyConstant == ms_aObjectInfo[loop].m_fBuoyancyConstant) &&
                        (ms_aObjectInfo[nObjectIndex].m_fUprootLimit == ms_aObjectInfo[loop].m_fUprootLimit) &&
                        (ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier == ms_aObjectInfo[loop].m_fCollisionDamageMultiplier) &&
                        (ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect == ms_aObjectInfo[loop].m_nCollisionDamageEffect) &&
                        (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[loop].m_nCollisionSpecial) &&
                        (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == ms_aObjectInfo[loop].m_CamAvoidThis) &&
                        (ms_aObjectInfo[nObjectIndex].m_causesExplosion == ms_aObjectInfo[loop].m_causesExplosion) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxMode == ms_aObjectInfo[loop].m_fxMode) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.x == ms_aObjectInfo[loop].m_fxOffset.x) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.y == ms_aObjectInfo[loop].m_fxOffset.y) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.z == ms_aObjectInfo[loop].m_fxOffset.z) &&
                        (ms_aObjectInfo[nObjectIndex].m_pFxSysBP == ms_aObjectInfo[loop].m_pFxSysBP) &&
                        (ms_aObjectInfo[nObjectIndex].m_smashMult == ms_aObjectInfo[loop].m_smashMult) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelX == ms_aObjectInfo[loop].m_breakVelX) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelY == ms_aObjectInfo[loop].m_breakVelY) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelZ == ms_aObjectInfo[loop].m_breakVelZ) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelRand == ms_aObjectInfo[loop].m_breakVelRand) &&
                        (ms_aObjectInfo[nObjectIndex].m_gunBreakMode == ms_aObjectInfo[loop].m_gunBreakMode) &&
                        (ms_aObjectInfo[nObjectIndex].m_produceSparks == ms_aObjectInfo[loop].m_produceSparks))
                    {
                        bFound = true;
                        pModelInfo->SetDynamicIndex(loop);
                    }
                    else
                        loop++;
                }

                if (!bFound)
                {
                    pModelInfo->SetDynamicIndex(nObjectIndex);
                    nObjectIndex++;
                }
            }
        }
    }

    CFileMgr::CloseFile(fid);
}

void CObjectData::SetObjectData(int32 nModelIndex, CObject& obj)
{
    if (CModelInfo::GetModelInfo(nModelIndex)->IsDynamic())
    {
        CObjectInfo& info = ms_aObjectInfo[CModelInfo::GetModelInfo(nModelIndex)->GetDynamicIndex()];
        obj.m_pObjectInfo = &info;

        obj.SetMass(info.m_fMass);
        obj.SetTurnMass(info.m_fTurnMass);
        obj.SetAirResistance(info.m_fAirResistance);
        obj.SetElasticity(info.m_fElasticity);
        obj.SetBuoyancyConstant(info.m_fBuoyancyConstant);
        obj.SetDamageEffect(info.m_nCollisionDamageEffect);

        if (info.m_fMass >= OBJECT_INFINITE_MASS_MIN)
        {
            obj.m_nPhysicalFlags.bInfiniteMass = true;
            obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
            obj.m_nPhysicalFlags.bDoGravity = false;

            if (info.m_nCollisionDamageEffect == D_EFFECT_NONE)
                obj.SetIgnoresExplosions(true);
        }

        if (info.m_nCollisionSpecial == OB_COL_SWINGDOOR)
        {
            obj.m_nPhysicalFlags.bDoorPhysics = true;
            obj.m_nObjectFlags.bWasDoorLocked = false;
            obj.m_nObjectFlags.bDoorOpenedEnough = false;
        }
        else if (info.m_nCollisionSpecial == OB_COL_LOCKDOOR)
        {
            obj.m_nPhysicalFlags.bDoorPhysics = true;
            obj.m_nPhysicalFlags.bInfiniteMass = true;
            obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
            obj.m_nObjectFlags.bWasDoorLocked = true;
            obj.m_nObjectFlags.bDoorOpenedEnough = false;
        }
        else if (info.m_nCollisionSpecial == OB_COL_HANGING)
        {
            obj.m_nPhysicalFlags.bHangingPhysics = true;
            obj.SetCentreOfMass(0.0f, 0.0f, CModelInfo::GetColModel(nModelIndex).GetBoundBoxMin().z * 0.8f);
        }
        else if (info.m_nCollisionSpecial == OB_COL_POOLBALL)
        {
            obj.m_nPhysicalFlags.bPoolBallPhysics = true;
            obj.m_nPhysicalFlags.bDoGravity = false;
        }
    }
    else
    {
        obj.m_pObjectInfo = &ms_aObjectInfo[0];
        obj.m_fMass = OBJECT_INFINITE_MASS;            // not SetMass
        obj.SetTurnMass(OBJECT_INFINITE_MASS);
        // the original leaves these as they are in its pool's slot. such an object still hits others when it's attached to
        // something that moves, and garbage throws them away at any speed
        obj.SetElasticity(ms_aObjectInfo[0].m_fElasticity);
        obj.SetBuoyancyConstant(ms_aObjectInfo[0].m_fBuoyancyConstant);
        obj.m_nPhysicalFlags.bInfiniteMass = true;
        obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
        obj.m_nPhysicalFlags.bDoGravity = false;
        obj.SetIgnoresExplosions(true);
    }
}
