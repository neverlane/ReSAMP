#pragma once

#include "../Core/Maths/Matrix.h"
#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

#include <vector>

class CEntity;
class CObject;

class CMovingThings
{
public:
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render_BeforeClouds();
};

class CScrollBar
{
public:
    uint32 TimerInString;
    char* String;
    CVector Coors;
    uint32 CurrCharInString;
    uint32 NumCharsInCurrString;
    float dX;
    float dY;
    float dZ;
    float Brightness;
    uint8 ScrollValues[40];
    uint8 Type;
    bool Active;
    uint8 R;
    uint8 G;
    uint8 B;
    float SpriteSize;
    CScrollBar();
};

// the planes' vapour trails (CPlaneTrails::aArray) and each trail's points. A point is added every
// PLANE_TRAIL_POINT_INTERVAL ms and lasts PLANE_TRAIL_POINT_LIFE ms
#define NUM_PLANE_TRAILS 3
#define NUM_PLANE_TRAIL_POINTS 16
#define PLANE_TRAIL_POINT_INTERVAL 2000
#define PLANE_TRAIL_POINT_LIFE 30000

class CPlaneTrail
{
public:
    CVector aPoints[NUM_PLANE_TRAIL_POINTS];
    uint32 aTimeWhenAdded[NUM_PLANE_TRAIL_POINTS];
    void Init();
    void Render(float WeatherAlpha);
    void RegisterPoint(CVector Coors);
};

class CPlaneTrails
{
public:
    static CPlaneTrail aArray[NUM_PLANE_TRAILS];
    static void Init();
    static void Render();
    static void RegisterPoint(CVector Coors, uint32 ID);
    static void Update();
};

// the escalators (CEscalators::aArray) and the steps one can have
#define NUM_ESCALATORS 32
#define MAX_NUM_ESCALATOR_STEPS 42
// a normal step's length; a bigger step (MODEL_ESC_STEP8) is eight of them
#define ESCALATOR_STEP_LENGTH 0.4f
#define ESCALATOR_BIG_STEP_LENGTH 3.2f // 8 * ESCALATOR_STEP_LENGTH
// CEscalator::Update: the steps move this fraction of a step per time step (their speed is that times the length),
// are made when the camera comes within ACTIVATE_DIST of the escalator's sprite size, only while the object pool keeps
// FREE_OBJECTS spaces over, and go beyond DEACTIVATE_DIST
#define ESCALATOR_STEP_SHIFT_SPEED 0.04f
#define ESCALATOR_STEP_SPEED 0.016f // ESCALATOR_STEP_SHIFT_SPEED * ESCALATOR_STEP_LENGTH
#define ESCALATOR_ACTIVATE_DIST 20.0f
#define ESCALATOR_DEACTIVATE_DIST 23.0f
#define ESCALATOR_FREE_OBJECTS 10

class CEscalator
{
public:
    CVector Point1;
    CVector Point2;
    CVector Point3;
    CVector Point4;
    CMatrix StepMatrix;
    bool bUsed;
    bool bActive;
    bool bGoingDown;
    int32 NumNormalStepsNeeded;
    int32 NumBiggerStepsNeeded1;
    int32 NumBiggerStepsNeeded2;
    float FractionPoint2;
    float FractionPoint3;
    CVector SpriteCenter;
    float SpriteSize;
    float StepShift;
    CEntity* pOwnerEntity;
    CObject* pSteps[MAX_NUM_ESCALATOR_STEPS];
    CEscalator()
    {
        bActive = false;
        for (int32 C = 0; C < MAX_NUM_ESCALATOR_STEPS; C++)
            pSteps[C] = NULL;
    }
    ~CEscalator() {}
    void AddThisOne(const CVector& ArgPoint1, const CVector& ArgPoint2, const CVector& ArgPoint3, const CVector& ArgPoint4, bool ArgGoingDown, CEntity* pOwner);
    void Update();
    void SwitchOff(bool bDeferRemoval = false);
};

class CEscalators
{
public:
    static CEscalator aArray[NUM_ESCALATORS];
    static std::vector<CObject*> ms_stepsToRemove;
    static void RemoveDeferredSteps();
    static void Init();
    static void Update();
    static void Shutdown();
    static void AddOne(const CVector& Point1, const CVector& Point2, const CVector& Point3, const CVector& Point4, bool ArgGoingDown, CEntity* pOwner);
};
