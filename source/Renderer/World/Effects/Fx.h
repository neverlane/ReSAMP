#pragma once

#include "../../../Core/Maths/Vector.h"
#include "../../../Core/Templates/ItemList.h"
#include "../../../Core/_types.h"

class CEntity;
class CVehicle;
class FxSystem_c;

enum FxQuality_e
{
    FX_QUALITY_LOW,
    FX_QUALITY_MEDIUM,
    FX_QUALITY_HIGH,
    FX_QUALITY_VERY_HIGH,
};

// Fx_c's distances from the camera: no effect is made beyond FX_CULL_DIST, or beyond FX_FAR_CULL_DIST for sparks and
// bullet impacts (sparks at half the rate beyond FX_SPARKS_HALF_RATE_DIST). A wheel's effects are made every fourth
// frame beyond FX_WHEEL_FAR_DIST and every other one beyond FX_WHEEL_NEAR_DIST (or for another vehicle than the
// player's)
#define FX_CULL_DIST 25.0f
#define FX_FAR_CULL_DIST 150.0f
#define FX_SPARKS_HALF_RATE_DIST 15.0f
#define FX_WHEEL_FAR_DIST 20.0f
#define FX_WHEEL_NEAR_DIST 8.0f
// AddBlood's pools of blood: how long (in ms, plus up to 4095) a small and a big one stay
#define FX_BLOOD_POOL_SMALL_TIME 2000
#define FX_BLOOD_POOL_BIG_TIME 8000

class FxEntitySystem_c : public ListItem_c
{
public:
    FxSystem_c* pFxSys;
    CEntity* pEntity;
};

class Fx_c
{
public:
    FxSystem_c* m_fxSysBlood;
    FxSystem_c* m_fxSysBoatSplash;
    FxSystem_c* m_fxSysBubble;
    FxSystem_c* m_fxSysDebris;
    FxSystem_c* m_fxSysSmoke;
    FxSystem_c* m_fxSysGunshell;
    FxSystem_c* m_fxSysSand;
    FxSystem_c* m_fxSysSand2;
    FxSystem_c* m_fxSysSmokeHuge;
    FxSystem_c* m_fxSysSmoke2;
    FxSystem_c* m_fxSysSpark;
    FxSystem_c* m_fxSysSpark2;
    FxSystem_c* m_fxSysSplash;
    FxSystem_c* m_fxSysWake;
    FxSystem_c* m_fxSysWaterSplash;
    FxSystem_c* m_fxSysWheelDirt;
    FxSystem_c* m_fxSysGlass;
    List_c m_entityFxList;

private:
    int32 m_randomizer;
    FxQuality_e m_fxQuality;

public:
    Fx_c();
    ~Fx_c();
    bool Init();
    void Exit();
    void Update(rw::Camera* camPtr, float deltaTime);
    void Render(rw::Camera* camPtr, bool doHeatHaze);
    void Reset();
    void AddBlood(CVector& pos, CVector& dir, int32 num, float lightMult);
    void AddWood(CVector& pos, CVector& dir, int32 num, float lightMult);
    void AddSparks(CVector& pos, CVector& dir, float speed, int32 num, CVector vecMoveSpeed, bool useGravity, float sparkSpread, float lifeMult);
    void AddTyreBurst(CVector& pos, CVector& dir);
    void AddBulletImpact(CVector& pos, CVector& dir, int32 surfaceId, int32 num, float lightMult);
    void AddPunchImpact(CVector& pos, CVector& dir, int32 num);
    void AddDebris(CVector& pos, rw::RGBA& col, float sizeScale, int32 num);
    void AddGlass(CVector& pos, rw::RGBA& col, float sizeScale, int32 num);
    void AddWheelSpray(CVehicle* pVeh, CVector pos, bool bWheelsSpinning, bool bInWater, float lightMult);
    void AddWheelGrass(CVehicle* pVeh, CVector pos, bool bWheelsSpinning, float lightMult);
    void AddWheelGravel(CVehicle* pVeh, CVector pos, bool bWheelsSpinning, float lightMult);
    void AddWheelMud(CVehicle* pVeh, CVector pos, bool bWheelsSpinning, float lightMult);
    void AddWheelSand(CVehicle* pVeh, CVector pos, bool bWheelsSpinning, float lightMult);
    void AddWheelDust(CVehicle* pVeh, CVector pos, bool bWheelsSpinning, float lightMult);
    // the clods of grass, gravel and mud
    void AddWheelDirt(CVehicle* pVeh, CVector pos, float red, float green, float blue, float lightMult);
    // the clouds of sand and dust
    void AddWheelCloud(CVehicle* pVeh, CVector pos, bool bWheelsSpinning, float red, float green, float blue, float lifeScale, float lightMult);
    void TriggerWaterHydrant(CVector& pos);
    void TriggerGunshot(CEntity* pEntity, CVector& pos, CVector& dir, bool bDoFlash);
    void TriggerTankFire(CVector& pos, CVector& dir);
    void TriggerWaterSplash(CVector& pos);
    void TriggerBulletSplash(CVector& pos);
    void TriggerFootSplash(CVector& pos);
    void CreateEntityFx(CEntity* pEntity, const char* bpName, rw::V3d* offsetPos, rw::Matrix* parentMat);
    void DestroyEntityFx(CEntity* pEntity);
    void CreateMatFromVec(rw::Matrix* resMat, CVector* pos, CVector* dir);
    void SetFxQuality(FxQuality_e fxQuality);
    FxQuality_e GetFxQuality();

private:
    void InitStaticSystems();
    void ExitStaticSystems();
    void ExitEntitySystems();
};

// defined in Fx.cpp
extern Fx_c g_fx;
