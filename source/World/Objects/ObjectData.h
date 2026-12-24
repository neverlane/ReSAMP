#pragma once

#include "../../Core/_types.h"

class FxSystemBP_c;

// CObjectData::ms_aObjectInfo's size: the five built-in entries, then object.dat's
#define NUM_OBJECT_INFOS 160
// CObjectInfo::m_fxMode, object.dat's effect column: when the object's effect plays
#define OBJECT_FX_NONE 0
#define OBJECT_FX_ON_HIT 1
#define OBJECT_FX_ON_DESTROY 2
#define OBJECT_FX_ON_HIT_AND_DESTROY 3
// the mass of an object that doesn't move (CObjectData::SetObjectData's default); a mass from OBJECT_INFINITE_MASS_MIN
// up counts as infinite
#define OBJECT_INFINITE_MASS 99999.0f
#define OBJECT_INFINITE_MASS_MIN 99998.0f

class CObjectInfo
{
public:
    float m_fMass;
    float m_fTurnMass;
    float m_fAirResistance;
    float m_fElasticity;
    float m_fBuoyancyConstant;
    float m_fUprootLimit;
    float m_fCollisionDamageMultiplier;
    uint8 m_nCollisionDamageEffect;
    uint8 m_nCollisionSpecial;
    uint8 m_CamAvoidThis;
    uint8 m_causesExplosion;
    uint8 m_fxMode;
    rw::V3d m_fxOffset;
    FxSystemBP_c* m_pFxSysBP;
    float m_smashMult;
    float m_breakVelX;
    float m_breakVelY;
    float m_breakVelZ;
    float m_breakVelRand;
    int32 m_gunBreakMode;
    uint8 m_produceSparks;
};

class CObject;

class CObjectData
{
public:
    static CObjectInfo ms_aObjectInfo[NUM_OBJECT_INFOS];
    static void Initialise(const char* pFilename, bool bReload);
    static void SetObjectData(int32 nModelIndex, CObject& obj);
};
