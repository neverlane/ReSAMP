#pragma once

#include "../Core/Maths/Matrix.h"
#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CEntity;
class CFallingGlassPane;
class CPtrList;
class CVector;
class CVehicle;

// the falling panes (CGlass::aGlassPanes) and the entities AskForObjectToBeRenderedInGlass can hold
#define NUM_GLASS_PANES 45
#define NUM_GLASS_ENTITIES 32
// a window breaks into this many triangles (CoorsWithTriangle, CentersWithTriangle)
#define NUM_GLASS_PANE_TRIANGLES 5
// CGlass::Render shares the temporary buffers out: the highlights from vertex 0 (index 0), the shattered panes from
// these and the reflections from these
#define GLASS_SHATTERED_FIRST_VERTEX 1024
#define GLASS_SHATTERED_FIRST_INDEX 2048
#define GLASS_REFLECTION_FIRST_VERTEX 1536
#define GLASS_REFLECTION_FIRST_INDEX 3072
// a falling pane's fall per time step: a car's windscreen and any other pane
#define GLASS_WINDSCREEN_PANE_GRAVITY 0.01f
#define GLASS_PANE_GRAVITY 0.02f
// GeneratePanesForWindow makes no more than this many rows and columns of panes
#define GLASS_MAX_PANE_REPETITIONS 3
// SLOWLY_FROM_POINT: a pane falls this many ms per unit away from the point
#define GLASS_PANE_DELAY_PER_UNIT 100.0f
// WindowRespondsToSoftCollision shatters a window hit harder than GLASS_SHATTER_SOFT_IMPULSE, and
// WindowRespondsToCollision breaks one hit harder than GLASS_BREAK_ALL_AT_ONCE_IMPULSE all at once (otherwise slowly
// from the point)
#define GLASS_SHATTER_SOFT_IMPULSE 50.0f
#define GLASS_BREAK_ALL_AT_ONCE_IMPULSE 300.0f
// WindowRespondsToExplosion: within BREAK_DIST the window breaks (with BREAK_IMPULSE), within SHATTER_DIST it shatters
#define GLASS_EXPLOSION_BREAK_DIST 10.0f
#define GLASS_EXPLOSION_BREAK_IMPULSE 10000.0f
#define GLASS_EXPLOSION_SHATTER_DIST 30.0f
// BreakGlassPhysically breaks a window at most once every this many ms
#define GLASS_BREAK_PHYSICALLY_INTERVAL 1000

class CFallingGlassPane
{
public:
    CMatrix Matrix;
    CVector MoveSpeed;
    CVector Spin;
    uint32 TimeOfActivation;
    float GroundZ;
    float ScaleShatteredTexture;
    uint8 TriangleType;
    bool Active;
    bool bShattered;
    bool bWindScreen;
    void Update();
    void Render();
};

class CGlass
{
public:
    // GeneratePanesForWindow's TypeOfAccident
    enum
    {
        ALL_AT_ONCE,
        SLOWLY_FROM_POINT,
        SMASH_CAR_WINDSCREEN,
    };

    static uint32 NumGlassEntities;
    static CEntity* apEntitiesToBeRendered[NUM_GLASS_ENTITIES];
    static CFallingGlassPane aGlassPanes[NUM_GLASS_PANES];
    static void Init();
    static void Update();
    static CFallingGlassPane* FindFreePane();
    static void Render();
    static void GeneratePanesForWindow(uint32 TypeOfAccident, CVector BaseCoors, CVector UpVec, CVector SideVec, CVector InitialSpeed, CVector CollisionPoint, float ExplodingForce,
                                       bool bShattered, bool bExplosion, int32 NumberMultiplier, bool bArgWindScreen);
    static void AskForObjectToBeRenderedInGlass(CEntity* pEntity);
    static bool GlassObjectKeepsOwnModel(CEntity* pEntity);
    static uint8 CalcAlphaWithNormal(CVector* pNormal);
    static void RenderHiLightPolys();
    static void RenderShatteredPolys();
    static void RenderReflectionPolys();
    static bool IsObjectGlass(CEntity* pEntity);
    static void WindowRespondsToCollision(CEntity* pEntity, float ImpulsMagnitude, CVector OtherGuysSpeed, CVector CollisionCoors, bool bExplosion);
    static void WindowRespondsToSoftCollision(CEntity* pEntity, float ImpulsMagnitude);
    static void WasGlassHitByBullet(CEntity* pEntity, CVector CoorsOfImpact);
    static void WindowRespondsToExplosion(CEntity* pEntity, CVector CoorsOfExplosion);
    static void CarWindscreenShatters(CVehicle* pVehicle, bool bExplosion);
    static void BreakGlassPhysically(CVector Coors, float Radius);
};

#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "Entity/Entity.h"

inline bool CGlass::IsObjectGlass(CEntity* pEntity)
{
    if (!pEntity->GetIsTypeObject())
        return false;
    CAtomicModelInfo* pModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->AsAtomicModelInfoPtr();
    if (!pModel)
        return false;
    return pModel->GetIsCodeGlass() || pModel->GetIsArtistGlass();
}

inline bool CGlass::GlassObjectKeepsOwnModel(CEntity* pEntity)
{
    CAtomicModelInfo* pModel = (CAtomicModelInfo*)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    return pModel->GetIsArtistGlass();
}
