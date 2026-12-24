#include "Camera.h"

#include "../../Audio/AudioEngine.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColPoint.h"
#include "../../Collision/ColSphere.h"
#include "../../Collision/Collision.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Hud.h"
#include "../../FrontEnd/Messages.h"
#include "../../FrontEnd/Text.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Clothes/Clothes.h"
#include "../../Peds/IK/IKChain.h"
#include "../../Peds/Input/ControllerConfig.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/Tasks/TaskAttack.h"
#include "../../Peds/Tasks/TaskCar.h"
#include "../../Peds/Tasks/TaskGoTo.h"
#include "../../Peds/Tasks/TaskJumpFall.h"
#include "../../Peds/Tasks/TaskManager.h"
#include "../../Peds/Tasks/TaskPlayer.h"
#include "../../Peds/Tasks/TaskSecondary.h"
#include "../../Peds/Tasks/TaskTypes.h"
#include "../../Renderer/Color.h"
#include "../../Renderer/Draw.h"
#include "../../Renderer/MBlur.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Renderer/Sprite2d.h"
#include "../../Renderer/World/PostEffects.h"
#include "../../Renderer/World/Renderer.h"
#include "../../Renderer/World/Shadows.h"
#include "../../Scripts/Script.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Boat.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../Vehicles/Heli.h"
#include "../../Vehicles/Planes.h"
#include "../../Vehicles/Train.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/Weapon.h"
#include "../../Weapons/WeaponEffects.h"
#include "../../Weapons/WeaponInfo.h"
#include "../Entity/Entity.h"
#include "../Game.h"
#include "../Garages.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Pools.h"
#include "../Water/WaterLevel.h"
#include "../Weather/TimeCycle.h"
#include "../Weather/Weather.h"
#include "../World.h"
#include "../ZoneCull.h"
// for the model IDs this file compares with
#include "../../Animation/AnimManagerData.h"
#include "../../App/Skeleton.h"
#include "../../Core/Maths/Rect.h"
#include "../../FrontEnd/Frontend.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../Network/LocalPlayer.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/ScreenScale.h"
#include "../Entity/Placeable.h"

#include <tracy/Tracy.hpp>

#include <math.h>
#include <stdio.h>
#include <string.h>

extern uint8 gCurCamColVars;
extern float gCurDistForCam;

bool gbFirstPersonRunThisFrame = false;
CHandShaker gHandShaker[6];

// an eased lerp from a to b, t eased by a sine curve
#define UNK_MACRO_51B850(a, b, t) ((a) + ((CMaths::Sin((270.0f - (t) * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) * ((b) - (a)))

// a lerp from a to b
#define UNK_MACRO_51A740(a, b, t) ((a) + (t) * ((b) - (a)))

bool gPlayerPedVisible = true;
int8 gbCineyCamMessageDisplayed = 2;
static int32 DirectionIsLooking = LOOKING_FORWARD;
static int32 gLastCamMode = -1;
static uint32 gLastTime2PlayerCameraWasOK = 0;
static uint32 gLastTime2PlayerCameraCollided = 0;
CVector gTargetCoordsForLookingBehind;
bool gAllowScriptedFixedCameraCollision = false;
static bool bDidWeProcessAnyCinemaCam = false;
bool CCamera::m_bUseMouse3rdPerson = false;
float fRangePlayerRadius = 0.5f;
float fCloseNearClipLimit = 0.15f;
float PLAYERPED_LEVEL_SMOOTHING_CONST_INV = 0.6f;
float PLAYERPED_TREND_SMOOTHING_CONST_INV = 0.8f;
float PLAYERFIGHT_LEVEL_SMOOTHING_CONST = 0.9f;
static const int HELI_CAM_DIST_AWAY_ONE = 34;
static const int HELI_CAM_DIST_AWAY_TWO = 30;
static const int HELI_CAM_DIST_AWAY_THREE = 25;
static const int HELI_CAM_DIST_AWAY_FOUR = 23;
static const int HELI_CAM_MAX_DIST_AWAY_ONE = 44;
static const int HELI_CAM_MAX_DIST_AWAY_TWO = 50;
static const int HELI_CAM_MAX_DIST_AWAY_THREE = 50;
static const int HELI_CAM_MAX_DIST_AWAY_FOUR = 57;
static const int HELI_CAM_MAX_DIST_AWAY_FIVE = 36;
static const int HELI_CAM_DIST_TOO_CLOSE_ONE = 3;
static const int HELI_CAM_DIST_TOO_CLOSE_TWO = 3;
static const int HELI_CAM_DIST_TOO_CLOSE_THREE = 2;
static const int HELI_CAM_DIST_TOO_CLOSE_FOUR = 1;
static const int HELI_CAM_DIST_TOO_CLOSE_FIVE = 2;
// the underwater look fades in from this far over the surface to half way at it
static const float CAM_UNDERWATER_FADE_ABOVE = 0.6f;
// and is whole this far under it
static const float CAM_UNDERWATER_FADE_BELOW = 0.1f;
float TiltTopSpeed[5] = {0.035f, 0.035f, 0.001f, 0.005f, 0.035f};
float TiltSpeedStep[5] = {0.016f, 0.016f, 0.0002f, 0.0014f, 0.016f};
float TiltOverShoot[5] = {1.05f, 1.05f, 0.0f, 0.0f, 1.0f};
float ZOOM_ONE_DISTANCE[5] = {-1.0f, -0.2f, -3.2f, 0.05f, -2.41f};
float ZOOM_TWO_DISTANCE[5] = {1.0f, 1.4f, 0.65f, 1.9f, 6.49f};
float ZOOM_THREE_DISTANCE[5] = {6.0f, 6.0f, 15.9f, 15.9f, 15.0f};
float ZmOneAlphaOffset[5] = {0.08f, 0.08f, 0.15f, 0.08f, 0.08f};
float ZmTwoAlphaOffset[5] = {0.07f, 0.08f, 0.3f, 0.08f, 0.08f};
float ZmThreeAlphaOffset[5] = {0.055f, 0.05f, 0.15f, 0.06f, 0.08f};
float MAX_ANGLE_BEFORE_AIMWEAPON_JUMPCUT = 30.0f;
static float DrunkRotation = 0.0f;
CCamera TheCamera;
int8 gCinematicModeSwitchDir = 1;
int32 CCam::CAM_BUMPED_SWING_PERIOD = 800;
int32 CCam::CAM_BUMPED_END_TIME = 600;
float CCam::CAM_BUMPED_DAMP_RATE = 0.95f;
float CCam::CAM_BUMPED_MOVE_MULT = 0.1f;
float CCamera::m_fMouseAccelHorzntl;
float CCamera::m_fMouseAccelVertical;
float CCamera::m_f3rdPersonCHairMultX;
float CCamera::m_f3rdPersonCHairMultY;
int32 gDWLastModeForCineyCam = -1;
// JustGoneIntoObbeCamera: set by the cinema cameras, cleared and read by CamControl
static bool JustGoneIntoObbeCamera = false;
static float AvoidTheWallsFraction = 0.0f;
static float AvoidTheWallsFractionSpeed = 0.0f;

float BOAT_1STPERSON_LR_OFFSETZ = 0.2f;
float BOAT_1STPERSON_L_OFFSETX = 0.7f;
float BOAT_1STPERSON_R_OFFSETX = 0.3f;

float AIMWEAPON_STICK_SENS = 0.007f;
// the lock-on turn rate
float AIMWEAPON_TARGET_SENS = 0.1f;
float AIMWEAPON_FREETARGET_SENS = 0.1f;
float AIMWEAPON_DRIVE_SENS_MULT = 0.25f;
float AIMWEAPON_DRIVE_CLOSE_ENOUGH = 0.17453294f;
float AIMWEAPON_RIFLE1_ZOOM = 50.0f;
float AIMWEAPON_RIFLE2_ZOOM = 35.0f;

float AIMWEAPON_SETTINGS[4][7] = {
    {1.0f, 1.6f, 1.0f, -0.12f, 0.0f, 0.7853982f, 1.553343f},
    {3.5f, 0.7f, 1.0f, -0.16f, 0.2f, DEGTORAD(35.0f), DEGTORAD(70.0f)},
    {6.0f, 0.7f, 1.0f, -0.16f, 0.4f, DEGTORAD(35.0f), DEGTORAD(70.0f)},
    {2.5f, 0.7f, 1.0f, -0.12f, 0.15f, 0.7853982f, 0.79412484f},
};

static bool ACQUIRED_FREEAIM_DIRECTION = false;
static int32 ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 0;
static float ACQUIRED_FREEAIM_PEDHEADING = -1001.0f;
static uint32 FREEAIM_INCAR_TARGET_TAP_TIME = 0;
int32 ACQUIRED_FREEAIM_STATIC_LIM_A = 5000;
int32 ACQUIRED_FREEAIM_STATIC_LIM_B = 2000;

static TweakFloat fTweakFOV = 1.1f;
static TweakFloat fMouseAvoidGeomReturnRate = 0.92f;
static TweakFloat fTweakPedAimDirn = -0.05f;
static TweakFloat AIMWEAPON_FOV_ZOOM_RATE = 1.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_TARGETING_ALPHA = 3.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_TARGETING_BETA = 20.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_FIGHTING_ALPHA = 0.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_FIGHTING_BETA = 70.0f;
static TweakFloat AIMWEAPON_EXTRA_MELEE_ANGLE_RATE = 0.96f;

float gLastCamDist = 0.0f;
bool gForceCamBehindPlayer = false;

static TweakFloat SWIM_CAM_ALPHA_FORCE = 0.5f;
static TweakFloat SWIM_CAM_ALPHA_EXTRA = -0.2617994f;
static TweakFloat JETPACK_CAM_ALPHA_FORCE = 3.0f;
static TweakFloat JETPACK_CAM_ALPHA_EXTRA = -0.34906587f;

struct CamFollowPedData
{
    float fTargetOffsetZ;
    float fBaseCamDist;
    float fBaseCamZ;
    float fMinDist;
    float fMinFollowDist;
    float fDiffAlphaRate;
    float fDiffAlphaCap;
    float fDiffBetaRate;
    float fDiffBetaCap;
    float fDiffBetaSwing;
    float fDiffBetaSwingCap;
    float fStickMult;
    float fUpLimit;
    float fDownLimit;
};

// CARCAM_SET's rows
enum
{
    FOLLOW_CAR_INCAR,
    FOLLOW_CAR_ONBIKE,
    FOLLOW_CAR_INHELI,
    FOLLOW_CAR_INPLANE,
    FOLLOW_CAR_INBOAT,
    FOLLOW_CAR_RCCAR,
    FOLLOW_CAR_RCHELI,
};

static TweakFloat M16_1STPERSON_SOFTLIMIT_ANG = 0.75f;
static TweakFloat M16_1STPERSON_SOFTLIMIT_MULT = 0.05f;
static TweakFloat M16_1STPERSON_ROTATETHEHELI_SPEED = 0.1f;
static TweakFloat M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE = 7.0f;
static TweakFloat fCameraNearClipMult = 0.15f;

extern int32 gLastFrameProcessedDWCineyCam;
extern bool gbExitCam[9];

extern CVector DWCineyCamLastPos;
extern CVector DWCineyCamLastUp;
extern CVector DWCineyCamLastRight;
extern CVector DWCineyCamLastFwd;
extern float DWCineyCamLastFov;
extern float DWCineyCamLastNearClip;

#define UNK_MACRO_51CC30(t) (1.0f - 2.0f * (t))

float fTestShiftHeliCamTarget = 0.6f;
float CAR_FOV_START_SPEED = 0.4f;
float CAR_FOV_FADE_MULT = 0.98f;

// PEDCAM_SET's rows
enum
{
    FOLLOW_PED_OUTSIDE,
    FOLLOW_PED_INSIDE,
    FOLLOW_PED_2PLAYER,
    FOLLOW_PED_NUMSETTTINGS,
};

CamFollowPedData PEDCAM_SET[FOLLOW_PED_NUMSETTTINGS] = {
    {0.6f, 2.0f, 0.15f, 2.0f, 4.0f, 0.8f, 0.1f, 0.8f, 0.1f, 0.1f, 0.02f, 1.0f, DEGTORAD(45.0f), DEGTORAD(85.0f)},
    {0.6f, 2.0f, 0.15f, 2.0f, 3.0f, 0.9f, 0.1f, 0.8f, 0.1f, 0.3f, 0.05f, 1.0f, DEGTORAD(45.0f), DEGTORAD(45.0f)},
    {0.6f, 2.0f, 0.15f, 2.0f, 4.0f, 0.8f, 0.1f, 0.8f, 0.1f, 0.1f, 0.02f, 1.0f, DEGTORAD(45.0f), DEGTORAD(85.0f)},
};

CamFollowPedData CARCAM_SET[7] = {
    {1.3f, 1.0f, 0.4f, 10.0f, 15.0f, 0.5f, 1.0f, 0.85f, 0.2f, 0.075f, 0.05f, 0.8f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.1f, 10.0f, 11.0f, 0.5f, 1.0f, 0.85f, 0.2f, 0.075f, 0.05f, 0.75f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.2f, 10.0f, 15.0f, 0.05f, 0.05f, 0.9f, 0.05f, 0.01f, 0.05f, 1.0f, 0.17453294f, 1.2217305f},
    {1.1f, 3.5f, 0.2f, 10.0f, 25.0f, 0.5f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 1.553343f, 1.553343f},
    {1.3f, 1.0f, 0.4f, 10.0f, 15.0f, 0.5f, 1.0f, 0.9f, 0.05f, 0.005f, 0.05f, 1.0f, 0.34906587f, 1.2217305f},
    {1.1f, 1.0f, 0.2f, 10.0f, 5.0f, 0.5f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.2f, 10.0f, 5.0f, 0.5f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 0.34906587f, 1.2217305f},
};

int BOAT_UNDERWATER_CAM_BLUR = 20;
float BOAT_UNDERWATER_CAM_COLORMAG_LIMIT = 10.0f;
float fBike1stPersonOffsetZ = 0.15f;
float fDuckingRightOffset = 0.18f;
float fDuckingBackOffset = 0.5f;

float fBaseDist = 1.7f;
float fAngleDist = 2.0f;
float fFalloff = 3.0f;
float fStickSens = 0.01f;
float fTranslateCamUp = 0.8f;
float fDefaultAlphaOrient = -0.22f;

float fWheelCamCarXOffset = 0.33f;
float fWheelCamBikeXOffset = 0.2f;

float DEADCAM_HEIGHT_START = 2.0f;
float DEADCAM_HEIGHT_RATE = 0.04f;
float DEADCAM_WAFT_AMPLITUDE = 2.0f;
float DEADCAM_WAFT_RATE = 600.0f;
float DEADCAM_WAFT_TILT_AMP = -0.35f;

float fAvoidProbTimerDamp = 0.9f;
float fAvoidTweakFOV = 1.15f;

static int nCarCamStartMode = -1; // a mode to start a car's camera in (-1 when none)

// the cinema camera's shot sequences, one per vehicle kind, cycled through by the ProcessObbeCinemaCamera* functions
// below; the entry after the cycle is where they end up when no shot can start
int32 SequenceOfCarCams[12] = {MOVIECAM20, MOVIECAM22, MOVIECAM7, MOVIECAM3, MOVIECAM22, MOVIECAM1, MOVIECAM21, MOVIECAM8, MOVIECAM2, MOVIECAM22, MOVIECAM5, MOVIECAM6};

int32 SequenceOfTrainCams[7] = {MOVIECAM20, MOVIECAM22, MOVIECAM2, MOVIECAM21, MOVIECAM3, MOVIECAM0, MOVIECAM0};

static const int NUM_CAMS_HELI = 7;

int32 SequenceOfHeliCams[8] = {MOVIECAMPLANE1, MOVIECAMPLANE2, MOVIECAM23, MOVIECAM20, MOVIECAM22, MOVIECAMPLANE3, MOVIECAM23, MOVIECAM0};

static const int NUM_CAMS_PLANE = 6;

int32 SequenceOfPlaneCams[7] = {MOVIECAMPLANE1, MOVIECAMPLANE2, MOVIECAM20, MOVIECAM22, MOVIECAMPLANE3, MOVIECAM23, MOVIECAM0};

static const int NUM_CAMS_BOAT = 3;

int32 SequenceOfBoatCams[4] = {MOVIECAM20, MOVIECAM3, MOVIECAM18, MOVIECAM0};

float fHeliMinHeightAboveWater = 1.0f;
float fSeaplaneMinHeightAboveWater = -2.0f;

SCamColVars gCamColVars[CAM_COL_VARS_MAX] = {
    {1.0f, 3.0f, 0.1f, 0.75f, 0.04f, 0.2f},  {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.1f, 0.5f, 0.05f, 0.2f},  {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.05f, 0.3f, 0.05f, 0.2f},  {0.65f, 3.0f, 0.1f, 0.5f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},  {0.65f, 3.0f, 0.05f, 0.3f, 0.05f, 0.2f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f}, {0.65f, 0.65f, 0.07f, 0.3f, 0.05f, 0.1f}, {0.65f, 0.65f, 0.05f, 0.3f, 0.05f, 0.1f}, {0.65f, 0.65f, 0.02f, 0.3f, 0.05f, 0.1f},
    {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 0.25f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f}, {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
};

uint8 gCurCamColVars = CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE;
float gCurDistForCam = 1.0f;
float gPedCylinderWidth = 1.0f;

float gRadiusScalarForLengthToVehicle = 0.2939f;

extern SCamColVars* gpCamColVars;
extern float gPedClipDist;

// AIMWEAPON_SETTINGS's rows and Process_AimWeapon's nAimType
enum
{
    AIMWEAPON_ONFOOT,
    AIMWEAPON_ONBIKE,
    AIMWEAPON_INCAR,
    AIMWEAPON_MELEE,
};

static const float gDuckBugFixLo = 0.3f;
static const float gDuckBugFixMed = 0.3f;

CMatrix StoreMatrixForMirror;

SCamColVars* gpCamColVars = &gCamColVars[gCurCamColVars];
CVector DWCineyCamLastPos;
CVector DWCineyCamLastUp;
CVector DWCineyCamLastRight;
CVector DWCineyCamLastFwd;
float DWCineyCamLastFov;
float DWCineyCamLastNearClip;
int32 gLastFrameProcessedDWCineyCam = -1;
int32 gDWCineyCamStartTime = -1;
int32 gDWCineyCamEndTime = -1;
int32 gDWCamMaxDurationMs[9] = {20000, 10000, 5000, 10000, 1, 1, 12000, 7000, 5000};
float gMovieCamMinDist[9] = {3.0f, 3.0f, 1.0f, 3.0f, 5.0f, 3.0f, 3.0f, 3.0f, 3.0f};
float gMovieCamMaxDist[9] = {185.0f, 100.0f, 100.0f, 100.0f, 30.0f, 30.0f, 100.0f, 100.0f, 100.0f};

bool bIsLampPost(int32 idx)
{
    return idx == MODEL_LAMPPOST1 || idx == MODEL_LAMPPOST2 || idx == MODEL_LAMPPOST3 || idx == MODEL_BOLLARDLIGHT || idx == MODEL_MLAMPPOST || idx == MODEL_STREETLAMP1 ||
           idx == MODEL_STREETLAMP2 || idx == MODEL_TELGRPHPOLE02 || idx == MODEL_MTRAFFIC1 || idx == MODEL_MTRAFFIC2 || idx == MODEL_CJ_TRAFFIC_LIGHT3 ||
           idx == MODEL_CJ_TRAFFIC_LIGHT4 || idx == MODEL_GAY_TRAFFIC_LIGHT || idx == MODEL_CJ_TRAFFIC_LIGHT5;
}

void WellBufferMe(float TheTarget, float* TheValueToChange, float* ValueSpeedSoFar, float TopSpeed, float SpeedStep, bool IsAnAngle)
{
    float DeltaChange = 0.0f;
    float ReqSpeed;

    DeltaChange = TheTarget - *TheValueToChange;

    if (IsAnAngle == true)
    {
        DeltaChange = TheTarget - *TheValueToChange;
        while (DeltaChange >= PI)
            DeltaChange -= TWOPI;
        while (DeltaChange < -PI)
            DeltaChange += TWOPI;
    }

    ReqSpeed = DeltaChange * TopSpeed;

    if (ReqSpeed - *ValueSpeedSoFar > 0.0f)
        *ValueSpeedSoFar += SpeedStep * CMaths::Abs(ReqSpeed - *ValueSpeedSoFar) * CTimer::GetTimeStep();
    else
        *ValueSpeedSoFar -= SpeedStep * CMaths::Abs(ReqSpeed - *ValueSpeedSoFar) * CTimer::GetTimeStep();

    if (ReqSpeed < 0.0f && *ValueSpeedSoFar < ReqSpeed)
        *ValueSpeedSoFar = ReqSpeed;
    else if (ReqSpeed > 0.0f && *ValueSpeedSoFar > ReqSpeed)
        *ValueSpeedSoFar = ReqSpeed;

    *TheValueToChange += *ValueSpeedSoFar * MIN(10.0f, CTimer::GetTimeStep());
}

void MakeAngleLessThan180(float& AngleToChange)
{
    while (AngleToChange >= PI)
        AngleToChange -= TWOPI;
    while (AngleToChange < -PI)
        AngleToChange += TWOPI;
}

inline void CCam::ClipBeta()
{
    if (Beta > PI)
        Beta -= TWOPI;
    else if (Beta < -PI)
        Beta += TWOPI;
}

bool CCam::GetBoatLook_L_R_HeightOffset(float& HeightOffset)
{
    int nModelIndex;
    if (CamTargetEntity == NULL)
        return false;

    nModelIndex = CamTargetEntity->GetModelIndex();

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(nModelIndex);

    int32 nHandlingIndex = pModelInfo->m_handlingId;

    tBoatHandlingData* pBoatHandlingData = mod_HandlingManager.GetBoatPointer(nHandlingIndex);
    if (pBoatHandlingData)
    {
        HeightOffset = pBoatHandlingData->Look_L_R_CamHeight;
        return true;
    }
    return false;
}

// unused, nothing reads it
enum eCamCountPayment
{
    CAM_COUNT_PAYMENT_0,
    CAM_COUNT_PAYMENT_1,
    CAM_COUNT_PAYMENT_2,
    CAM_COUNT_PAYMENT_3,
    CAM_COUNT_PAYMENT_4,
    CAM_COUNT_PAYMENT_5,
    CAM_COUNT_PAYMENT_6,
    CAM_COUNT_PAYMENT_7,
    CAM_COUNT_PAYMENT_8,
    CAM_COUNT_PAYMENT_9,
    CAM_COUNT_PAYMENT_10,
    CAM_COUNT_PAYMENT_11,
    CAM_COUNT_PAYMENT_12,
    CAM_COUNT_PAYMENT_13,
    CAM_COUNT_PAYMENT_14,
    CAM_COUNT_PAYMENT_15,
    CAM_COUNT_PAYMENT_16,
    CAM_COUNT_PAYMENT_17,
};

void CCam::GetVectorsReadyForRW()
{
    CVector TempRight;
    Up = CVector(0.0f, 0.0f, 1.0f);
    Front.Normalise();
    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = 0.0001f;
        Front.y = 0.0001f;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);
}

bool CCam::GetWeaponFirstPersonOn()
{
    if (CamTargetEntity && CamTargetEntity->GetIsTypePed())
        return ((CPed*)CamTargetEntity)->GetWeapon()->GetFirstPersonWeaponMode();
    return false;
}

void CCam::Init()
{
    Mode = MODE_FOLLOWPED;

    Front = CVector(0.0f, 0.0f, -1.0f);
    Up = CVector(0.0f, 0.0f, 1.0f);

    Rotating = false;
    m_iDoCollisionChecksOnFrameNum = 1;
    m_iDoCollisionCheckEveryNumOfFrames = 9;
    m_iFrameNumWereAt = 0;
    m_bCollisionChecksOn = true;
    BetaSpeed = 0.0f;
    AlphaSpeed = 0.0f;

    Distance = 30.0f;
    DistanceSpeed = 0.0f;
    ResetStatics = true;
    Beta = 0.0f;
    CA_MIN_DISTANCE = 0.0f;
    CA_MAX_DISTANCE = 0.0f;

    LookingBehind = false;
    LookingLeft = false;
    LookingRight = false;
    m_fSyphonModeTargetZOffSet = 0.5f;
    DirectionWasLooking = LOOKING_FORWARD;
    LookBehindCamWasInFront = false;
    m_fCloseInPedHeightOffset = 0.0f;
    m_fCloseInPedHeightOffsetSpeed = 0.0f;
    m_fCloseInCarHeightOffset = 0.0f;
    m_fCloseInCarHeightOffsetSpeed = 0.0f;

    Beta_Targeting = 0.0f;
    Y_Targetting = 0.0f;
    X_Targetting = 0.0f;
    CarWeAreFocussingOn = 0;
    CarWeAreFocussingOnI = 0.0f;
    m_fCamBumpedHorz = 1.0f;
    m_fCamBumpedVert = 0.0f;
    m_nCamBumpedTime = 0;

    for (int i = 0; i < 4; i++)
    {
        m_aTargetHistoryPos[i] = CVector(0.0f, 0.0f, 0.0f);
        m_nTargetHistoryTime[i] = 0;
    }

    gPlayerPedVisible = true;
    gbCineyCamMessageDisplayed = 2;
    DirectionIsLooking = LOOKING_FORWARD;
    gLastCamMode = -1;

    gLastTime2PlayerCameraWasOK = 0;
    gLastTime2PlayerCameraCollided = 0;

    TheCamera.m_bForceCinemaCam = false;
}

void CCam::KeepTrackOfTheSpeed(const CVector& TheSource, const CVector& TheTargetToLookAt, const CVector& TheUpVector, const float& TrueAlpha, const float& TrueBeta,
                               const float& TheFOV)
{
    static CVector PreviousSource = TheSource;
    static CVector PreviousTarget = TheTargetToLookAt;
    static CVector PreviousUp = TheUpVector;

    static float PreviousBeta = TrueBeta;
    static float PreviousAlpha = TrueAlpha;
    static float PreviousFov = TheFOV;

    if (TheCamera.m_bJust_Switched)
    {
        PreviousSource = TheSource;
        PreviousTarget = TheTargetToLookAt;
        PreviousUp = TheUpVector;
    }

    m_cvecSourceSpeedOverOneFrame = TheSource - PreviousSource;
    m_cvecTargetSpeedOverOneFrame = TheTargetToLookAt - PreviousTarget;
    m_cvecUpOverOneFrame = TheUpVector - PreviousUp;
    m_fFovSpeedOverOneFrame = TheFOV - PreviousFov;
    m_fBetaSpeedOverOneFrame = TrueBeta - PreviousBeta;
    MakeAngleLessThan180(m_fBetaSpeedOverOneFrame);
    m_fAlphaSpeedOverOneFrame = TrueAlpha - PreviousAlpha;
    MakeAngleLessThan180(m_fAlphaSpeedOverOneFrame);

    PreviousSource = TheSource;
    PreviousTarget = TheTargetToLookAt;
    PreviousUp = TheUpVector;
    PreviousBeta = TrueBeta;
    PreviousAlpha = TrueAlpha;
    PreviousFov = TheFOV;
}

float FTrunc(float n, int digits)
{
    float doComplete5i;
    float doComplete5;
    float result;
    doComplete5 = n * powf(10.0f, digits + 1);
    if (n < 0.0f)
        doComplete5 -= 5.0f;
    else
        doComplete5 += 5.0f;
    doComplete5 /= 10.0f;
    modff(doComplete5, &doComplete5i);
    result = doComplete5i / powf(10.0f, digits);
    return result;
}

void VecTrunc(CVector* pV, int digits)
{
    pV->x = FTrunc(pV->x, digits);
    pV->y = FTrunc(pV->y, digits);
    pV->z = FTrunc(pV->z, digits);
}

void CCamera::Init()
{
    memset((uint8*)this + sizeof(CPlaceable), 0, sizeof(CCamera) - sizeof(CPlaceable));
    m_pRwCamera = NULL;

    TheCamera.InitialiseScriptableComponents();

    m_bPlayerWasOnBike = false;
    Cams[0].Init();
    Cams[1].Init();
    Cams[2].Init();
    Cams[0].Mode = CCam::MODE_FOLLOWPED;
    Cams[1].Mode = CCam::MODE_FOLLOWPED;
    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;

    Cams[0].m_fTargetZoomGroundOne = -0.55f;
    Cams[0].m_fTargetZoomGroundTwo = 1.5f;
    Cams[0].m_fTargetZoomGroundThree = 3.6f;
    Cams[0].m_fTargetZoomOneZExtra = 0.06f;
    Cams[0].m_fTargetZoomTwoZExtra = -0.1f;
    Cams[0].m_fTargetZoomTwoInteriorZExtra = 0.0f;
    Cams[0].m_fTargetZoomThreeZExtra = -0.07f;

    m_bMoveCamToAvoidGeom = false;
    ClearPlayerWeaponMode();
    m_bInATunnelAndABigVehicle = false;

    Cams[0].CamTargetEntity = NULL;
    Cams[1].CamTargetEntity = NULL;
    Cams[2].CamTargetEntity = NULL;
    Cams[0].m_bCamLookingAtVector = false;
    Cams[1].m_bCamLookingAtVector = false;
    Cams[2].m_bCamLookingAtVector = false;

    m_bHeadBob = false;
    m_fFractionInterToStopMoving = 0.25f;
    m_fFractionInterToStopCatchUp = 0.75f;
    m_fGaitSwayBuffer = 0.85f;

    m_bScriptParametersSetForInterPol = false;

    m_uiCamShakeStart = 0;
    m_fCamShakeForce = 0.0f;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_bIgnoreFadingStuffForMusic = false;
    m_bWaitForInterpolToFinish = false;
    pToGarageWeAreIn = NULL;
    pToGarageWeAreInForHackAvoidFirstPerson = NULL;
    m_bPlayerIsInGarage = false;
    m_bJustCameOutOfGarage = false;
    m_fNearClipScript = 0.9f;
    m_bUseNearClipScript = false;

    m_vecDoingSpecialInterPolation = false;

    m_WideScreenOn = false;
    m_bRestoreByJumpCut = false;
    m_nCarZoom = ZOOM_TWO;
    m_nPedZoom = ZOOM_TWO;
    m_fCarZoomBase = m_fCarZoomTotal = m_fCarZoomSmoothed = 0.0f;
    m_fPedZoomBase = m_fPedZoomTotal = m_fPedZoomSmoothed = 0.0f;
    pTargetEntity = NULL;
    if (!FindPlayerVehicle())
    {
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
    }
    else
    {
        pTargetEntity = FindPlayerVehicle();
    }

    if (pTargetEntity)
    {
        REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
    }

    m_ScreenReductionPercentage = 0.0f;
    m_WideScreenOn = false;
    m_bWantsToSwitchWidescreenOff = false;
    WorldViewerBeingUsed = false;
    PlayerExhaustion = 1.0f;

    m_PedOrientForBehindOrInFront = 0.0f;

    {
        m_bFading = false;
        CDraw::FadeValue = 0;
        m_fFloatingFade = 0.0f;
        m_bMusicFading = false;
        m_fTimeToFadeMusic = 0.0f;
        m_fFloatingFadeMusic = 0.0f;
        m_fMouseAccelVertical = 0.0015f;
    }

    m_iTypeOfSwitch = TRANS_INTERPOLATION;
    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
    m_fPedZoomValueScript = 0.0f;
    m_fCarZoomValueScript = 0.0f;

    m_bUseSpecialFovTrain = false;
    m_fFovForTrain = 70.0f;

    m_iModeToGoTo = CCam::MODE_FOLLOWPED;
    m_bJust_Switched = false;
    m_bUseTransitionBeta = false;

    GetMatrix().SetScale(1.0f);
    m_bTargetJustBeenOnTrain = false;
    m_uiTimeLastChange = 0;

    m_bIdleOn = false;

    LODDistMultiplier = 1.0f;
    // SetCamDirectlyBehind written out
    m_bCamDirectlyBehind = false;
    m_bCamDirectlyInFront = false;

    m_motionBlur = 0;
    m_bGarageFixedCamPositionSet = false;
    SetMotionBlur(255, 255, 255, 0, 0);

    m_bCullZoneChecksOn = false;
    m_bFailedCullZoneTestPreviously = false;
    m_iCheckCullZoneThisNumFrames = 6;
    m_iZoneCullFrameNumWereAt = 0;

    m_CameraAverageSpeed = 0.0f;
    m_CameraSpeedSoFar = 0.0f;

    m_PreviousCameraPosition = CVector(0.0f, 0.0f, 0.0f);
    m_iWorkOutSpeedThisNumFrames = 4;
    m_iNumFramesSoFar = 0;
    m_bJustInitalised = true;
    m_uiTransitionState = 0;
    m_uiTimeTransitionStart = 0;
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;

    m_f3rdPersonCHairMultX = 0.53f;
    m_f3rdPersonCHairMultY = 0.4f;

    m_fAvoidTheGeometryProbsTimer = 0.0f;
    m_nAvoidTheGeometryProbsDirn = 0;

    gPlayerPedVisible = true;
    m_bResetOldMatrix = true;
}

void CCamera::InitCameraVehicleTweaks()
{
    m_VehicleTweakLenMod = 1.0f;
    m_VehicleTweakTargetZMod = 1.0f;
    m_VehicleTweakPitchMod = 0.0f;
    m_VehicleTweakLastModelId = -1;

    if (!m_bInitedVehicleCamTweaks)
    {
        for (int32 i = 0; i < 5; i++)
            m_VehicleTweaks[i].Set(-1, 1.0f, 1.0f, 0.0f);

        m_VehicleTweaks[0].Set(501, 1.0f, 1.0f, 0.178997f);

        m_bInitedVehicleCamTweaks = true;
    }
}

void CCamera::ApplyVehicleCameraTweaks(CVehicle* pVehicle)
{
    if (pVehicle->GetModelIndex() != m_VehicleTweakLastModelId)
    {
        InitCameraVehicleTweaks();

        CVehicleCamTweak* pTweak = m_VehicleTweaks;
        for (int32 i = 0; i < 5; pTweak++, i++)
        {
            if (pTweak->m_ModelId < 0)
                continue;

            if (pTweak->m_ModelId == pVehicle->GetModelIndex())
            {
                m_VehicleTweakLenMod = pTweak->m_LenMod;
                m_VehicleTweakLastModelId = pTweak->m_ModelId;
                m_VehicleTweakTargetZMod = pTweak->m_TargetZMod;
                m_VehicleTweakPitchMod = pTweak->m_PitchMod;
                return;
            }
        }
    }
}

void CCam::Process_1stPerson(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    gbFirstPersonRunThisFrame = true;

    CVector TargetCoors;
    static float DontLookThroughWorldFixer = 0.0f;

    FOV = DEFAULT_FOV;
    TargetCoors = ThisCamsTarget;

    if (CamTargetEntity->GetRwObject() == NULL)
        return;

    if (ResetStatics)
    {
        Beta = TargetOrientation;
        Alpha = 0.0f;
        if (CamTargetEntity->GetIsTypePed())
        {
            Beta = ((CPed*)CamTargetEntity)->m_fCurrentHeading + HALFPI;
            Alpha = 0.0f;
        }
        DontLookThroughWorldFixer = 0.0f;
        TheCamera.m_fAvoidTheGeometryProbsTimer = 0.0f;
    }

    if (CamTargetEntity->GetIsTypePed())
    {
    }
    else
    {
        static double timeLastWheelieWheelCam = -1.0;
        static const float timeMinimumForWheelieWheelCam = 3000.0f;

        double time = CTimer::GetTimeInMilliseconds();

        if (timeLastWheelieWheelCam > time)
            timeLastWheelieWheelCam = 0.0f;

        float dTime = time - timeLastWheelieWheelCam;
        if (dTime < timeMinimumForWheelieWheelCam || (((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
                                                      (((CBike*)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera || TheCamera.m_fAvoidTheGeometryProbsTimer > 0.0f)))
        {
            if (dTime >= timeMinimumForWheelieWheelCam)
                timeLastWheelieWheelCam = time;

            if (!CPad::GetPad(0)->GetLeftShoulder2() && !CPad::GetPad(0)->GetRightShoulder2())
            {
                if (Process_WheelCam(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired))
                {
                    if (((CBike*)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera)
                    {
                        TheCamera.m_fAvoidTheGeometryProbsTimer = 50.0f;
                    }
                    else
                    {
                        TheCamera.m_fAvoidTheGeometryProbsTimer -= CTimer::GetTimeStep();
                        ((CBike*)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera = true;
                    }
                    return;
                }

                timeLastWheelieWheelCam = 0.0f;
                TheCamera.m_fAvoidTheGeometryProbsTimer = 0.0f;
                ((CBike*)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera = false;
            }
        }

        CVector TempRight;
        float HeightOffSet = 0.62f;
        float DoorDepthOffSet = 0.08f;
        CVector vecDoorPosition;

        const CMatrix* pTargetMatrix = &CamTargetEntity->GetMatrix();
        if (((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            ((CBike*)CamTargetEntity)->CalculateLeanMatrix();
            pTargetMatrix = &((CBike*)CamTargetEntity)->m_LeanMatrix;
        }

        CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(CamTargetEntity->GetModelIndex());
        vecDoorPosition = pModelInfo->GetFrontSeatPosn();

        vecDoorPosition.x = 0.0f;
        vecDoorPosition.y += DoorDepthOffSet;
        vecDoorPosition.z += HeightOffSet;
        FOV = 60.0f;

        Source = Multiply3x3(*pTargetMatrix, vecDoorPosition);
        Source += CamTargetEntity->GetPosition();

        if (((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            Source.z += 0.5f;
        }
        else if (((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (((CVehicle*)CamTargetEntity)->pDriver)
            {
                CVector vecShoulderHeight(0.0f, 0.0f, 0.0f);
                ((CVehicle*)CamTargetEntity)->pDriver->GetBonePosition(vecShoulderHeight, BONETAG_NECK, true);
                vecShoulderHeight += ((CVehicle*)CamTargetEntity)->m_vecMoveSpeed * CTimer::GetTimeStep();
                Source.z = vecShoulderHeight.z + fBike1stPersonOffsetZ;

                CVector right = CrossProduct(Front, Up);
                static const float scaleSideVec = 1.0f;
                right *= scaleSideVec;
                CVector a = Source + right;
                CVector b = Source - right;
                if (CWorld::GetIsLineOfSightClear(a, b, true, false, false, false, false, false, false) == false)
                {
                    Source = CamTargetEntity->GetPosition();
                    Source.z = vecShoulderHeight.z + fBike1stPersonOffsetZ + 0.62f;
                }
            }
        }

        if (((CVehicle*)CamTargetEntity)->IsUpsideDown())
        {
            if (DontLookThroughWorldFixer < 0.5f)
                DontLookThroughWorldFixer += 0.03f;
            else
                DontLookThroughWorldFixer = 0.5f;
        }
        else
        {
            if (DontLookThroughWorldFixer < 0.0f)
                DontLookThroughWorldFixer -= 0.03f;
            else
                DontLookThroughWorldFixer = 0.0f;
        }

        Source.z += DontLookThroughWorldFixer;

        Front = pTargetMatrix->GetForward();
        Front.Normalise();

        Up = pTargetMatrix->GetUp();

        Up.Normalise();
        TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();
        Up = CrossProduct(TempRight, Front);
        Up.Normalise();

        float fCamWaterLevel = 0.0f;
        if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
        {
            if (Source.z < fCamWaterLevel - 0.3f)
            {
                float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() + CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                     CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
                if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
                {
                    fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                    TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag, CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                            CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
                }
                else
                {
                    TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(), CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
                }
            }
        }
    }

    ResetStatics = false;
}

static CVector vecPedPosEst(0.0f, 0.0f, 10000.0f);
static CVector vecPedPosTrend(0.0f, 0.0f, 0.0f);
// unused
CVector LookatOffset(0.0f, 0.0f, 0.326f);
static CVector vecHeadCamOffset(0.06f, 0.05f, 0.0f);
CVector vecWheelCamBoatOffset(-0.5f, -0.8f, 0.3f);
CVector vecWheelCamBoatOffsetAlt(0.2f, -0.2f, -0.3f);

int32 ConvertPedNode2BoneTag(int32 nPedNode);

void CCam::Process_1rstPersonPedOnPC(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    static CVector InitialHeadPos;

    {
        CVector TargetCoors;
        float fStickX = 0.0f;
        float fStickY = 0.0f;
        float StickBetaOffset = 0.0f;
        float StickAlphaOffset = 0.0f;
        float AlphaStep = 0.0f, AlphaMultiplier = 0.0f, BetaStep = 0.0f, BetaMultiplier = 0.0f;
        static float DontLookThroughWorldFixer = 0.0f;
        CColPoint colPoint;

        TargetCoors = ThisCamsTarget;
        AlphaStep = 0.015f;
        AlphaMultiplier = 0.1f;
        BetaStep = 0.015f;
        BetaMultiplier = 0.1f;
        if (Mode != MODE_SNIPER_RUNABOUT)
            FOV = DEFAULT_FOV;
        if (CamTargetEntity->GetRwObject() == NULL)
            return;

        if (CamTargetEntity->GetIsTypePed())
        {
            static bool FailedTestTwelveFramesAgo = false;

            CVector posn = vecHeadCamOffset;
            rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)CamTargetEntity->m_pRwObject);
            int32 nBone = ConvertPedNode2BoneTag(PED_HEAD);

            nBone = pHierarchy->getIndex(nBone);

            rw::Matrix* pMatrix = &pHierarchy->matrices[nBone];
            rw::V3d::transformPoints(&posn, &posn, 1, pMatrix);

            rw::V3d vecScale;
            vecScale.x = 0.0f;
            vecScale.y = 0.0f;
            vecScale.z = 0.0f;
            pMatrix->scale(&vecScale, rw::COMBINEPRECONCAT);
            if (ResetStatics)
            {
                Beta = TargetOrientation;
                Alpha = 0.0f;
                if (CamTargetEntity->GetIsTypePed())
                {
                    Beta = ((CPed*)CamTargetEntity)->m_fCurrentHeading + HALFPI;
                    Alpha = 0.0f;
                    m_bCollisionChecksOn = true;
                }

                m_vecBufferedPlayerBodyOffset = posn;
                InitialHeadPos = posn;
            }

            m_vecBufferedPlayerBodyOffset.y = posn.y;

            if (TheCamera.m_bHeadBob)
            {
                m_vecBufferedPlayerBodyOffset.x = TheCamera.GetGaitSway() * m_vecBufferedPlayerBodyOffset.x + (1.0f - TheCamera.GetGaitSway()) * posn.x;
                m_vecBufferedPlayerBodyOffset.z = TheCamera.GetGaitSway() * m_vecBufferedPlayerBodyOffset.z + (1.0f - TheCamera.GetGaitSway()) * posn.z;
                posn = CamTargetEntity->GetMatrix() * m_vecBufferedPlayerBodyOffset;
            }
            else
            {
                CVector HeadDiff = posn - InitialHeadPos;
                CVector PlayHead = CamTargetEntity->GetMatrix().GetForward();

                HeadDiff.z = PlayHead.z = 0.0f;
                PlayHead.Normalise();
                posn = CamTargetEntity->GetPosition() + PlayHead * HeadDiff.Magnitude() * 1.23f;
                posn.z += 0.59f;
            }

            Source = posn;
            rw::V3d TorsoPos;
            ((CPed*)CamTargetEntity)->GetBonePosition(TorsoPos, BONETAG_SPINE1, true);
            CVector TempTorsoVec;

            rw::V2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();
            bool bUsingMouse = false;
            if (vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f)
            {
                bUsingMouse = true;
                fStickX = vecMouseMovement.x * -3.0f;
                fStickY = vecMouseMovement.y * 4.0f;
            }
            else
            {
                fStickX = -CPad::GetPad(0)->LookAroundLeftRight();
                fStickY = CPad::GetPad(0)->LookAroundUpDown();
            }

            if (bUsingMouse)
            {
                StickBetaOffset = fStickX * (FOV / 80.0f) * CCamera::m_fMouseAccelHorzntl;
                // the vertical speed follows the horizontal one (-3.0 against 4.0 above), not a constant of its own
                StickAlphaOffset = fStickY * (FOV / 80.0f) * (CCamera::m_fMouseAccelHorzntl * 0.75f);
            }
            else
            {
                float X_Sign = 1.0f;
                float Y_Sign = 1.0f;

                if (fStickX < 0.0f)
                    X_Sign = -1.0f;
                if (fStickY < 0.0f)
                    Y_Sign = -1.0f;

                StickBetaOffset = (fStickX * fStickX * 0.0001f) * (0.8f / 14.0f * (FOV / 80.0f)) * X_Sign * CTimer::GetTimeStep();
                StickAlphaOffset = (fStickY * fStickY * 4.44444449e-05f) * (1.0f / 14.0f * (FOV / 80.0f)) * Y_Sign * CTimer::GetTimeStep();
            }

            Beta += StickBetaOffset;
            Alpha += StickAlphaOffset;
            ClipBeta();

            if (Alpha > 1.0471976f)
                Alpha = 1.0471976f;
            else if (Alpha < -1.56206977f)
                Alpha = -1.56206977f;

            if (((CPed*)CamTargetEntity)->IsPlayer() && ((CPed*)CamTargetEntity)->m_pAttachToEntity)
            {
                CPlayerPed* pPlayerPed = (CPlayerPed*)CamTargetEntity;
                float fDefaultHeading;
                switch (pPlayerPed->m_nAttachLookDirn)
                {
                    case 0:
                        fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() + HALFPI;
                        break;
                    case 1:
                        fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() + PI;
                        break;
                    case 2:
                        fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() - HALFPI;
                        break;
                    case 3:
                        fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading();
                        break;
                }

                float fCamDelta = Beta - fDefaultHeading;

                if (fCamDelta > PI)
                    fCamDelta -= TWOPI;
                else if (fCamDelta < -PI)
                    fCamDelta += TWOPI;

                if (fCamDelta > pPlayerPed->m_fAttachHeadingLimit)
                    fCamDelta = pPlayerPed->m_fAttachHeadingLimit;
                else if (fCamDelta < -pPlayerPed->m_fAttachHeadingLimit)
                    fCamDelta = -pPlayerPed->m_fAttachHeadingLimit;

                Beta = fDefaultHeading + fCamDelta;
            }

            TargetCoors = Source + 3.0f * CVector(CMaths::Cos(Beta) * CMaths::Cos(Alpha), CMaths::Cos(Alpha) * CMaths::Sin(Beta), CMaths::Sin(Alpha));

            Front = TargetCoors - Source;
            Front.Normalise();
            Source += 0.4f * Front;

            GetVectorsReadyForRW();

            float CamDirection;
            CamDirection = CMaths::ATan2(-Front.x, Front.y);
            ((CPed*)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
            ((CPed*)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

            TheCamera.pTargetEntity->SetHeading(CamDirection);
            TheCamera.pTargetEntity->UpdateRwMatrix();

            if (Mode == MODE_SNIPER_RUNABOUT)
            {
                if (CPad::GetPad(0)->SniperZoomOut() || CPad::GetPad(0)->SniperZoomIn())
                {
                    if (CPad::GetPad(0)->SniperZoomOut())
                    {
                        FOV *= (255.0f * CTimer::GetTimeStep() + 10000.0f) / 10000.0f;
                    }
                    else if (CPad::GetPad(0)->SniperZoomIn())
                    {
                        FOV /= (255.0f * CTimer::GetTimeStep() + 10000.0f) / 10000.0f;
                    }
                }

                TheCamera.SetMotionBlur(180, 255, 180, 120, 1);

                if (FOV > DEFAULT_FOV)
                    FOV = DEFAULT_FOV;
                if (FOV < 15.0f)
                    FOV = 15.0f;
            }
        }

        ResetStatics = false;

        Scene.camera->setNearPlane(0.05f);
    }
}

void CCam::Process_FollowPedWithMouse(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    CVector vecTargetCoords, vecIdealSource;
    float MaxRotationUp = PI / 4.0f;
    float MaxRotationDown = 89.5f * PI / 180.0f;
    float fStickX, fStickY;
    float StickAlphaOffset = 0.0f;
    float StickBetaOffset = 0.0f;
    bool HackPlayerOnStoppingTrain = false;
    bool bUsingMouse = false;

    FOV = DEFAULT_FOV;

    if (!CamTargetEntity->GetIsTypePed())
        return;

    if (ResetStatics)
    {
        Rotating = false;
        m_bCollisionChecksOn = true;

        CPad::GetPad(0)->ClearMouseHistory();

        ResetStatics = false;
    }

    if (FindPlayerVehicle())
    {
        if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
            HackPlayerOnStoppingTrain = true;
    }

    vecTargetCoords = ThisCamsTarget;
    vecTargetCoords.z += fTranslateCamUp;

    if (CPad::GetPad(0)->DisablePlayerControls & DISABLE_CONTROLS_SCRIPT)
    {
        CVector vecCam2Target = Source - vecTargetCoords;
        vecCam2Target.Normalise();
        float fNewBeta = 0.0f;
        if (vecCam2Target.z < -0.9f)
            fNewBeta = TargetOrientation + PI;
        else
            fNewBeta = CMaths::ATan2(vecCam2Target.y, vecCam2Target.x);

        StickBetaOffset = fNewBeta - Beta;
        StickAlphaOffset = 0.0f;
    }
    else
    {
        rw::V2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();

        if ((vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f) && !CPad::GetPad(0)->DisablePlayerControls)
        {
            bUsingMouse = true;
            fStickX = vecMouseMovement.x * -2.5f;
            fStickY = vecMouseMovement.y * 4.0f;
        }
        else
        {
            fStickX = -CPad::GetPad(0)->LookAroundLeftRight();
            fStickY = CPad::GetPad(0)->LookAroundUpDown();
        }

        if (bUsingMouse)
        {
            StickBetaOffset = fStickX * (FOV / 80.0f) * CCamera::m_fMouseAccelHorzntl;
            // the vertical speed follows the horizontal one (-2.5 against 4.0 above), not a constant of its own
            StickAlphaOffset = fStickY * (FOV / 80.0f) * (CCamera::m_fMouseAccelHorzntl * 0.625f);
        }
        else
        {
            StickBetaOffset = fStickSens * fStickX * (5.0f / 70.0f * (FOV / 80.0f)) * CTimer::GetTimeStep();
            StickAlphaOffset = fStickSens * fStickY * (3.0f / 70.0f * (FOV / 80.0f)) * CTimer::GetTimeStep();
        }
    }

    // silentpatch: not during fades, the mouse's vertical axis locked up
    if (CPad::GetPad(0)->DisablePlayerControls & DISABLE_CONTROLS_SCRIPT)
    {
        if (Alpha < fDefaultAlphaOrient - 0.05f)
            StickAlphaOffset = 0.05f;
        else if (Alpha < fDefaultAlphaOrient)
            StickAlphaOffset = fDefaultAlphaOrient - Alpha;
        else if (Alpha > fDefaultAlphaOrient + 0.05f)
            StickAlphaOffset = -0.05f;
        else if (Alpha > fDefaultAlphaOrient)
            StickAlphaOffset = fDefaultAlphaOrient - Alpha;
        else
            StickAlphaOffset = 0.0f;
    }

    Beta += StickBetaOffset;
    Alpha += StickAlphaOffset;
    ClipBeta();

    if (Alpha > MaxRotationUp)
        Alpha = MaxRotationUp;
    else if (Alpha < -MaxRotationDown)
        Alpha = -MaxRotationDown;

    float fDefaultDistFromPed = fBaseDist;
    if (Alpha > 0.0f)
        fDefaultDistFromPed += fAngleDist * CMaths::Cos(MIN(HALFPI, fFalloff * Alpha));
    else
        fDefaultDistFromPed += fAngleDist * CMaths::Cos(Alpha);

    if (TheCamera.m_bUseTransitionBeta == true)
        Beta = m_fTransitionBeta;

    if (TheCamera.m_bCamDirectlyBehind == true)
        Beta = TheCamera.m_PedOrientForBehindOrInFront + PI;

    if (TheCamera.m_bCamDirectlyInFront == true)
        Beta = TheCamera.m_PedOrientForBehindOrInFront;

    if (HackPlayerOnStoppingTrain)
        Beta = TargetOrientation;

    Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Cos(Alpha) * CMaths::Sin(Beta), CMaths::Sin(Alpha));

    Source = vecTargetCoords - fDefaultDistFromPed * Front;
    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    CColPoint colPoint;
    CEntity* pHitEntity = NULL;

    CWorld::pIgnoreEntity = CamTargetEntity;
    if (CWorld::ProcessLineOfSight(vecTargetCoords, Source, colPoint, pHitEntity, true, true, true, true, false, false, true, false))
    {
        float fDistColToPed = (vecTargetCoords - colPoint.GetPosition()).Magnitude();
        float fDistCamToCol = fDefaultDistFromPed - fDistColToPed;

        if (pHitEntity->GetIsTypePed() && fDistCamToCol > 0.4f)
        {
            if (CWorld::ProcessLineOfSight(colPoint.GetPosition(), Source, colPoint, pHitEntity, true, true, true, true, false, false, true, false))
            {
                fDistColToPed = (vecTargetCoords - colPoint.GetPosition()).Magnitude();
                Source = colPoint.GetPosition();
                if (fDistColToPed < 0.6f)
                    Scene.camera->setNearPlane(MAX(0.05f, fDistColToPed - 0.3f));
            }
            else
            {
                Scene.camera->setNearPlane(MIN(0.9f, fDistCamToCol - 0.35f));
            }
        }
        else
        {
            Source = colPoint.GetPosition();
            if (fDistColToPed < 0.6f)
                Scene.camera->setNearPlane(MAX(0.05f, fDistColToPed - 0.3f));
        }
    }

    CWorld::pIgnoreEntity = NULL;

    int32 nCountLoop = 0;
    CVector vecTest;
    float fTanFOV = CMaths::Tan(0.5f * DEGTORAD(FOV));
    if (FrontEndMenuManager.m_PrefsUseWideScreen)
        fTanFOV = fTanFOV * CDraw::GetAspectRatio() * fTweakFOV;
    else
        fTanFOV = fTanFOV * CDraw::GetAspectRatio() * fTweakFOV;

    float fNearClip = Scene.camera->nearPlane;
    float fNearClipWidth = fNearClip * fTanFOV;

    CEntity* pFindEntity = CWorld::TestSphereAgainstWorld(Source + fNearClip * Front, fNearClipWidth, NULL, true, true, false, true, false, false);
    while (pFindEntity)
    {
        CVector vecColToSource = gaTempSphereColPoints[0].GetPosition() - Source;
        float fTemp1 = DotProduct(vecColToSource, Front);
        vecTest = vecColToSource - fTemp1 * Front;

        fTemp1 = vecTest.Magnitude() / fTanFOV;
        fTemp1 = CLAMP(fTemp1, 0.1f, fNearClip);

        if (fTemp1 < fNearClip)
            Scene.camera->setNearPlane(fTemp1);

        if (fTemp1 == 0.1f)
            Source = Source + 0.3f * (vecTargetCoords - Source);

        fNearClip = Scene.camera->nearPlane;
        fNearClipWidth = fNearClip * CMaths::Tan(0.5f * DEGTORAD(FOV)) * CDraw::GetAspectRatio() * fTweakFOV;
        pFindEntity = CWorld::TestSphereAgainstWorld(Source + fNearClip * Front, fNearClipWidth, NULL, true, true, false, true, false, false);

        if (++nCountLoop > 5)
            pFindEntity = NULL;
    }

    float fNewDistance = (vecTargetCoords - Source).Magnitude();
    if (fNewDistance < Distance)
    {
        Distance = fNewDistance;
    }
    else
    {
        float fTimeRateOfChange = CMaths::Pow(fMouseAvoidGeomReturnRate, CTimer::GetTimeStep());
        Distance = Distance * fTimeRateOfChange + fNewDistance * (1.0f - fTimeRateOfChange);

        if (fNewDistance > 0.05f)
            Source = vecTargetCoords + (Source - vecTargetCoords) * Distance / fNewDistance;

        float PlayCamDistWithCol = Distance - fRangePlayerRadius;
        if (PlayCamDistWithCol < Scene.camera->nearPlane)
            Scene.camera->setNearPlane(MAX(PlayCamDistWithCol, 0.1f));
    }

    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;
    GetVectorsReadyForRW();

    if (TheCamera.GetFadingDirection() == FADING_IN && CDraw::FadeValue > 128)
    {
        float CamDirection;
        CamDirection = CMaths::ATan2(-Front.x, Front.y);
        ((CPed*)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed*)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

        TheCamera.pTargetEntity->SetHeading(CamDirection);
        TheCamera.pTargetEntity->UpdateRwMatrix();
    }
}

void CCam::Process_M16_1stPerson(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    if (!CamTargetEntity->GetIsTypePed())
        return;
    else
    {
        float MaxRotationUp = 1.04719758f;
        float MaxRotationDown = 1.49225652f;
        float StickBetaOffset = 0.0f;
        float StickAlphaOffset = 0.0f;
        float HeightToNose = 0.1f;
        float DistBack = 0.3f;

        static float TargetFOV;
        // cleared with the other statics and never read
        static bool FailedTestTwelveFramesAgo;

        bool bAttachedToEntity = false;

        if (((CPed*)CamTargetEntity)->IsPlayer() && ((CPed*)CamTargetEntity)->m_pAttachToEntity)
            bAttachedToEntity = true;

        CVector TargetCoors = ThisCamsTarget;

        if (ResetStatics)
        {
            if (!CCamera::m_bUseMouse3rdPerson || ((CPed*)CamTargetEntity)->GetWeaponLockOnTarget() || bAttachedToEntity)
            {
                if (bAttachedToEntity)
                    Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
                else
                    Beta = ((CPed*)CamTargetEntity)->m_fCurrentHeading - HALFPI;

                Alpha = 0.0f;
            }

            ResetStatics = false;
            FailedTestTwelveFramesAgo = false;
            m_bCollisionChecksOn = true;
            FOVSpeed = 0.0f;
            TargetFOV = FOV;
            AlphaSpeed = 0.0f;
            BetaSpeed = 0.0f;
        }

        if (Mode == MODE_SNIPER || Mode == MODE_CAMERA)
        {
            bool SniperJustMovedByMouseWheel = false;

            int MsZoomIn = ControlsManager.GetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_IN);
            int MsZoomOut = ControlsManager.GetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_OUT);

            if ((CPad::GetPad(0)->GetAmountWheelMoved() > 0.0f && MsZoomOut == WHEEL_MS_UP) || (CPad::GetPad(0)->GetAmountWheelMoved() < 0.0f && MsZoomOut == WHEEL_MS_DOWN))
            {
                TargetFOV *= ((CMaths::Abs(CPad::GetPad(0)->GetAmountWheelMoved()) * M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE) + 10000.0f) / 10000.0f;
                SniperJustMovedByMouseWheel = true;
            }
            else if ((CPad::GetPad(0)->GetAmountWheelMoved() > 0.0f && MsZoomIn == WHEEL_MS_UP) || (CPad::GetPad(0)->GetAmountWheelMoved() < 0.0f && MsZoomIn == WHEEL_MS_DOWN))
            {
                TargetFOV /= ((CMaths::Abs(CPad::GetPad(0)->GetAmountWheelMoved()) * M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE + 10000.0f) / 10000.0f);
                SniperJustMovedByMouseWheel = true;
            }

            bool bZoomOut = CPad::GetPad(0)->SniperZoomOut();

            if (bZoomOut && !SniperJustMovedByMouseWheel)
            {
                FOV *= (10000.0f + 255.0f * CTimer::GetTimeStep()) / 10000.0f;
                FOVSpeed = 0.0f;
                TargetFOV = FOV;
            }
            else if (CPad::GetPad(0)->SniperZoomIn() && !SniperJustMovedByMouseWheel)
            {
                FOV /= (10000.0f + 255.0f * CTimer::GetTimeStep()) / 10000.0f;
                FOVSpeed = 0.0f;
                TargetFOV = FOV;
            }
            else
            {
                if (CMaths::Abs(TargetFOV - FOV) > 0.5f)
                    WellBufferMe(TargetFOV, &FOV, &FOVSpeed, 0.5f, 0.25f, false);
                else
                    FOVSpeed = 0.0f;
            }

            if (FOV > DEFAULT_FOV)
                FOV = DEFAULT_FOV;
            if (TargetFOV > DEFAULT_FOV)
                TargetFOV = DEFAULT_FOV;
            else if (Mode == MODE_CAMERA)
            {
                if (FOV < 3.0f)
                    FOV = 3.0f;
                if (TargetFOV < 3.0f)
                    TargetFOV = 3.0f;
            }
            else
            {
                if (FOV < 15.0f)
                    FOV = 15.0f;
                if (TargetFOV < 15.0f)
                    TargetFOV = 15.0f;
            }

            TheCamera.SetMotionBlur(180, 255, 180, 120, 1);
        }
        else
        {
            FOV = DEFAULT_FOV;
        }

        if (bAttachedToEntity && CTheScripts::fCameraHeadingStepWhenPlayerIsAttached > 0.0f)
        {
            float fDiff = Beta - CTheScripts::fCameraHeadingWhenPlayerIsAttached;
            if (fDiff < 0.0f)
                fDiff += TWOPI;
            float fDiff2 = TWOPI - fDiff;

            // the script's step a frame at 25 fps, a frame being 2.0 of time step
            float fStep = CTheScripts::fCameraHeadingStepWhenPlayerIsAttached * CTimer::GetTimeStep() * 0.5f;
            if (fDiff < fStep || fDiff2 < fStep)
            {
                Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
                CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = 0.0f;
            }
            else if (fDiff > fDiff2)
                Beta += fStep;
            else
                Beta -= fStep;
        }

        float fStickX;
        float fStickY;

        rw::V2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();
        bool bUsingMouse = false;
        if (vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f)
        {
            bUsingMouse = true;
            fStickX = vecMouseMovement.x * -3.0f;
            fStickY = vecMouseMovement.y * 3.0f;

            if (CPad::GetPad(0)->IsDisabled() || CPad::GetPad(0)->JustOutOfFrontEnd || CTimer::GetTimeStep() <= 0.0f)
            {
                fStickX = 0.0f;
                fStickY = 0.0f;
            }
        }
        else
        {
            fStickX = -CPad::GetPad(0)->SniperModeLookLeftRight((CPed*)CamTargetEntity);
            fStickY = CPad::GetPad(0)->SniperModeLookUpDown((CPed*)CamTargetEntity);
        }

        if (bUsingMouse)
        {
            float fSensitivityX = (FOV * 0.0125f) * CCamera::m_fMouseAccelHorzntl;
            float fSensitivityY = (FOV * 0.0125f) * CCamera::m_fMouseAccelHorzntl; // -3.0 and 3.0 above: the same
            StickBetaOffset = fStickX * fSensitivityX;
            StickAlphaOffset = fSensitivityY * fStickY;

            AlphaSpeed = 0.0f;
            BetaSpeed = 0.0f;
        }
        else
        {
            if (bAttachedToEntity)
            {
                StickBetaOffset = fStickX / PAD_STICK_RANGE;
                StickBetaOffset = StickBetaOffset * CMaths::Abs(StickBetaOffset) * (0.04f * (FOV / 80.0f)) * CTimer::GetTimeStep();
                StickAlphaOffset = fStickY / PAD_STICK_RANGE;
                StickAlphaOffset = StickAlphaOffset * CMaths::Abs(StickAlphaOffset) * (0.034285713f * (FOV / 80.0f)) * CTimer::GetTimeStep();
            }
            else
            {
                float fSignX = 1.0f;
                float fSignY = 1.0f;

                if (fStickX < 0.0f)
                    fSignX = -1.0f;
                if (fStickY < 0.0f)
                    fSignY = -1.0f;

                float fSensitivityX = (fStickX * fStickX * 0.0001f);
                float fSensitivityY = (fStickY * fStickY * 4.44444449e-05f);
                StickBetaOffset = fSensitivityX * ((FOV * 0.0125f) * 0.0571428575f) * CTimer::GetTimeStep() * fSignX;
                StickAlphaOffset = fSensitivityY * ((FOV * 0.0125f) * 0.0714285746f) * CTimer::GetTimeStep() * fSignY;
            }

            static const float M16_1STPERSON_STICK_RATE_UP = 0.8f;
            static const float M16_1STPERSON_STICK_RATE_DOWN = 0.5f;

            float fRate = M16_1STPERSON_STICK_RATE_UP;

            if (CMaths::Abs(fStickX) < 2.0f && CMaths::Abs(fStickY) < 2.0f)
                fRate = M16_1STPERSON_STICK_RATE_DOWN;

            fRate = CMaths::Pow(fRate, CTimer::GetTimeStep());

            BetaSpeed = StickBetaOffset * (1.0f - fRate) + fRate * BetaSpeed;
            AlphaSpeed = fRate * AlphaSpeed + (1.0f - fRate) * StickAlphaOffset;
            StickBetaOffset = BetaSpeed;
            StickAlphaOffset = AlphaSpeed;
        }

        Beta += StickBetaOffset;
        Alpha += StickAlphaOffset;
        ClipBeta();

        if (m_nCamBumpedTime > 0)
        {
            float fAngTime = (CTimer::GetTimeInMilliseconds() - m_nCamBumpedTime) / (float)CAM_BUMPED_SWING_PERIOD;
            fAngTime = CMaths::Cos(fAngTime * TWOPI);
            Beta += fAngTime * CAM_BUMPED_MOVE_MULT * m_fCamBumpedHorz;
            Alpha += fAngTime * CAM_BUMPED_MOVE_MULT * m_fCamBumpedVert;

            m_fCamBumpedHorz *= CMaths::Pow(CAM_BUMPED_DAMP_RATE, CTimer::GetTimeStep());
            m_fCamBumpedVert *= CMaths::Pow(CAM_BUMPED_DAMP_RATE, CTimer::GetTimeStep());

            if (CTimer::GetTimeInMilliseconds() > (uint32)(m_nCamBumpedTime + CAM_BUMPED_END_TIME))
                m_nCamBumpedTime = 0;
        }

        if (((CPed*)CamTargetEntity)->m_nPedFlags.bIsDucking)
            DistBack = 0.8f;

        if (bAttachedToEntity)
        {
            CPlayerPed* pPlayerPed = (CPlayerPed*)CamTargetEntity;
            float fCentreAlpha, fCentreBeta;
            switch (pPlayerPed->m_nAttachLookDirn)
            {
                case 1:
                    fCentreAlpha = CMaths::ASin(CLAMP(-pPlayerPed->m_pAttachToEntity->GetMatrix().GetRight().z, -1.0f, 1.0f));
                    fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading();
                    break;
                case 2:
                    fCentreAlpha = CMaths::ASin(CLAMP(-pPlayerPed->m_pAttachToEntity->GetMatrix().GetForward().z, -1.0f, 1.0f));
                    fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() + HALFPI;
                    break;
                case 3:
                    fCentreAlpha = CMaths::ASin(CLAMP(pPlayerPed->m_pAttachToEntity->GetMatrix().GetRight().z, -1.0f, 1.0f));
                    fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() - PI;
                    break;
                case 0:;
                default:
                    fCentreAlpha = CMaths::ASin(CLAMP(pPlayerPed->m_pAttachToEntity->GetMatrix().GetForward().z, -1.0f, 1.0f));
                    fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() - HALFPI;
                    break;
            }

            pPlayerPed->PositionAttachedPed();
            pPlayerPed->UpdateRwMatrix();
            pPlayerPed->UpdateRwFrame();
            pPlayerPed->UpdateRpHAnim();

            CVector posn(0.0f, 0.0f, 0.0f);

            if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle() && ((CVehicle*)pPlayerPed->m_pAttachToEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                DistBack = HeightToNose = 0.0f;
                ((CPed*)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);
                MaxRotationDown = MaxRotationUp = pPlayerPed->m_fAttachVerticalLimit;
            }
            else
            {
                ((CPed*)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);
            }

            Source = posn;
            Source += HeightToNose * CamTargetEntity->GetMatrix().GetUp();
            Source -= DistBack * CamTargetEntity->GetMatrix().GetForward();

            float fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            float fSoftLimitAngle = pPlayerPed->m_fAttachHeadingLimit * M16_1STPERSON_SOFTLIMIT_ANG;
            float fSoftLimitRange = pPlayerPed->m_fAttachHeadingLimit * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (fCentreBeta - Beta > PI)
                fCentreBeta -= TWOPI;
            else if (fCentreBeta - Beta < -PI)
                fCentreBeta += TWOPI;

            CHeli* pHeli = NULL;
            if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle() && ((CVehicle*)pPlayerPed->m_pAttachToEntity)->GetVehicleType() == VEHICLE_TYPE_HELI)
                pHeli = (CHeli*)pPlayerPed->m_pAttachToEntity;

            float fTargetDiff = fCentreBeta - Beta;
            if (fTargetDiff > fSoftLimitAngle)
            {
                fTargetDiff -= fSoftLimitAngle;
                fSoftMoveRate *= CMaths::Abs(fTargetDiff);
                if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftMoveRate)
                    fSoftMoveRate = CMaths::Abs(fTargetDiff) - fSoftLimitRange;

                if (pHeli && pHeli->HeliRequestedOrientation > 0.0f)
                    pHeli->SetHeliOrientation(pHeli->HeliRequestedOrientation - fTargetDiff * M16_1STPERSON_ROTATETHEHELI_SPEED * CTimer::GetTimeStep());
            }
            else if (fTargetDiff < -fSoftLimitAngle)
            {
                fTargetDiff += fSoftLimitAngle;
                fSoftMoveRate *= CMaths::Abs(fTargetDiff);
                if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftMoveRate)
                    fSoftMoveRate = CMaths::Abs(fTargetDiff) - fSoftLimitRange;

                if (pHeli && pHeli->HeliRequestedOrientation > 0.0f)
                    pHeli->SetHeliOrientation(pHeli->HeliRequestedOrientation - fTargetDiff * M16_1STPERSON_ROTATETHEHELI_SPEED * CTimer::GetTimeStep());
            }
            else
                fTargetDiff = 0.0f;

            if (fTargetDiff != 0.0f)
            {
                if (fTargetDiff < 0.0f)
                    Beta -= fSoftMoveRate;
                else
                    Beta += fSoftMoveRate;
            }

            fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            fSoftLimitAngle = MaxRotationUp * M16_1STPERSON_SOFTLIMIT_ANG;
            fSoftLimitRange = MaxRotationUp * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (Alpha > fCentreAlpha + fSoftLimitAngle)
            {
                fTargetDiff = fCentreAlpha - Alpha;
                if (fTargetDiff < -fSoftLimitAngle)
                {
                    fTargetDiff += fSoftLimitAngle;
                    fSoftLimitAngle = fSoftMoveRate * CMaths::Abs(fTargetDiff);
                    if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftLimitAngle)
                        fSoftLimitAngle = CMaths::Abs(fTargetDiff) - fSoftLimitRange;
                    Alpha -= fSoftLimitAngle;
                }
            }

            fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            fSoftLimitAngle = MaxRotationDown * M16_1STPERSON_SOFTLIMIT_ANG;
            fSoftLimitRange = MaxRotationDown * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (Alpha < fCentreAlpha - fSoftLimitAngle)
            {
                fTargetDiff = fCentreAlpha - Alpha;
                if (fTargetDiff > fSoftLimitAngle)
                {
                    fTargetDiff -= fSoftLimitAngle;
                    fSoftLimitAngle = fSoftMoveRate * CMaths::Abs(fTargetDiff);
                    if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftLimitAngle)
                        fSoftLimitAngle = CMaths::Abs(fTargetDiff) - fSoftLimitRange;
                    Alpha += fSoftLimitAngle;
                }
            }
        }
        else
        {
            if (Alpha > MaxRotationUp)
                Alpha = MaxRotationUp;
            else if (Alpha < -MaxRotationDown)
                Alpha = -MaxRotationDown;

            CamTargetEntity->UpdateRwMatrix();
            CamTargetEntity->UpdateRwFrame();
            CamTargetEntity->UpdateRpHAnim();

            CVector posn(0.0f, 0.0f, 0.0f);
            ((CPed*)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);

            Source = posn;
            Source.z += HeightToNose;

            if (((CPed*)CamTargetEntity)->m_nPedFlags.bIsDucking)
            {
                Source.x -= fDuckingBackOffset * CamTargetEntity->GetMatrix().GetForward().x;
                Source.y -= fDuckingBackOffset * CamTargetEntity->GetMatrix().GetForward().y;
                Source.x -= fDuckingRightOffset * CamTargetEntity->GetMatrix().GetRight().x;
                Source.y -= fDuckingRightOffset * CamTargetEntity->GetMatrix().GetRight().y;
            }
            else
            {
                Source.x -= DistBack * CamTargetEntity->GetMatrix().GetForward().x;
                Source.y -= DistBack * CamTargetEntity->GetMatrix().GetForward().y;
            }
        }

        static const float alphaLimHeliCam = 1.2f;

        if (Alpha < -alphaLimHeliCam)
            Alpha = -alphaLimHeliCam;
        else if (Alpha > alphaLimHeliCam)
            Alpha = alphaLimHeliCam;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));
        TargetCoors = Source + 3.0f * Front;
        Source += 0.4f * Front;

        if (m_bCollisionChecksOn == true)
        {
            if (!CWorld::GetIsLineOfSightClear(TargetCoors, Source, true, true, false, true, false, true, true))
            {
                Scene.camera->setNearPlane(0.3f);
                FailedTestTwelveFramesAgo = true;
            }
            else
            {
                CVector TestTarget;
                TestTarget = Source + 3.0f * CVector(CMaths::Cos(Beta + DEGTORAD(35.0f)) * CMaths::Cos(Alpha - 0.34906587f),
                                                     CMaths::Sin(Beta + DEGTORAD(35.0f)) * CMaths::Cos(Alpha - 0.34906587f), CMaths::Sin(Alpha - 0.34906587f));
                if (!CWorld::GetIsLineOfSightClear(TestTarget, Source, true, true, false, true, false, true, true))
                {
                    Scene.camera->setNearPlane(0.3f);
                    FailedTestTwelveFramesAgo = true;
                }
                else
                {
                    TestTarget = Source + 3.0f * CVector(CMaths::Cos(Beta - DEGTORAD(35.0f)) * CMaths::Cos(Alpha - 0.34906587f),
                                                         CMaths::Sin(Beta - DEGTORAD(35.0f)) * CMaths::Cos(Alpha - 0.34906587f), CMaths::Sin(Alpha - 0.34906587f));
                    if (!CWorld::GetIsLineOfSightClear(TestTarget, Source, true, true, false, true, false, true, true))
                    {
                        Scene.camera->setNearPlane(0.3f);
                        FailedTestTwelveFramesAgo = true;
                    }
                    else
                        FailedTestTwelveFramesAgo = false;
                }
            }
        }

        if (!FailedTestTwelveFramesAgo)
        {
            if (Mode == MODE_CAMERA)
            {
                float fNearClipScale = 1.0f + (15.0f - MIN(15.0f, FOV)) * fCameraNearClipMult;
                Scene.camera->setNearPlane(fNearClipScale * 0.3f);
            }
        }

        Source -= 0.4f * Front;

        GetVectorsReadyForRW();

        float CamDirection = CMaths::ATan2(-Front.x, Front.y);
        ((CPed*)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed*)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;
    }
}

void CCam::Process_Rocket(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired, bool bHeatSeeking)
{
    if (CamTargetEntity->GetIsTypePed())
    {
        FOV = DEFAULT_FOV;
        // cleared with the two floats and never read
        static bool FailedTestTwelveFramesAgo;

        if (ResetStatics)
        {
            // with the mouse and no lock-on target, keep the angles
            if (!CCamera::m_bUseMouse3rdPerson || ((CPed*)CamTargetEntity)->HasWeaponLockOnTarget())
            {
                Beta = ((CPed*)CamTargetEntity)->m_fCurrentHeading - HALFPI;
                Alpha = 0.0f;
            }

            ResetStatics = false;
            FailedTestTwelveFramesAgo = false;

            m_bCollisionChecksOn = true;
        }

        ((CPed*)CamTargetEntity)->UpdateRwMatrix();
        ((CPed*)CamTargetEntity)->UpdateRwFrame();
        ((CPed*)CamTargetEntity)->UpdateRpHAnim();

        CVector posn;
        ((CPed*)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);

        Source = posn;
        Source.z += 0.1f;

        float fStickX;
        float fStickY;
        float StickBetaOffset;
        float StickAlphaOffset;

        rw::V2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();
        bool bUsingMouse = false;
        if (vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f)
        {
            bUsingMouse = true;
            fStickX = vecMouseMovement.x * -3.0f;
            fStickY = vecMouseMovement.y * 4.0f;
        }
        else
        {
            fStickX = -CPad::GetPad(0)->SniperModeLookLeftRight((CPed*)CamTargetEntity);
            fStickY = CPad::GetPad(0)->SniperModeLookUpDown((CPed*)CamTargetEntity);
        }

        if (bUsingMouse)
        {
            StickBetaOffset = fStickX * (FOV / 80.0f) * CCamera::m_fMouseAccelHorzntl;
            // the vertical speed follows the horizontal one (-3.0 against 4.0 above), not a constant of its own
            StickAlphaOffset = fStickY * (FOV / 80.0f) * (CCamera::m_fMouseAccelHorzntl * 0.75f);
        }
        else
        {
            float fSignX = 1.0f;
            float fSignY = 1.0f;

            if (fStickX < 0.0f)
                fSignX = -1.0f;
            if (fStickY < 0.0f)
                fSignY = -1.0f;

            StickBetaOffset = (fStickX * fStickX * 0.0001f) * ((FOV / 80.0f) * 0.0571428575f) * CTimer::GetTimeStep() * fSignX;
            StickAlphaOffset = (fStickY * fStickY * 4.44444449e-05f) * ((FOV / 80.0f) * 0.0714285746f) * CTimer::GetTimeStep() * fSignY;
        }

        Beta += StickBetaOffset;
        Alpha += StickAlphaOffset;
        ClipBeta();

        float MaxRotationUp = 60.0f * PI / 180.0f;
        float MaxRotationDown = 89.5f * PI / 180.0f;

        if (Alpha > MaxRotationUp)
            Alpha = MaxRotationUp;
        else if (Alpha < -MaxRotationDown)
            Alpha = -MaxRotationDown;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Cos(Alpha) * CMaths::Sin(Beta), CMaths::Sin(Alpha));

        GetVectorsReadyForRW();

        float CamDirection;
        CamDirection = CGeneral::GetATanOfXY(Front.x, Front.y) - HALFPI;
        ((CPed*)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed*)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

        if (bHeatSeeking)
        {
            CPlayerPed* pPlayerPed = FindPlayerPed();

            CPlayerPedData* pPlayerPedData = pPlayerPed->GetPlayerData();

            if (pPlayerPedData->m_FireHSMissilePressedTime == 0)
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();

            CEntity* pTargetEntity = CWeapon::PickTargetForHeatSeekingMissile(Source, Front, 1.2f, pPlayerPed, false, pPlayerPedData->m_LastHSMissileTarget);

            bool bLOS;

            // `< 1` is `== 0` for this unsigned field
            if (pTargetEntity && CTimer::GetTimeInMilliseconds() - (pPlayerPedData->m_LastHSMissileLOSTime < 1) > 1000)
            {
                pPlayerPedData->m_LastHSMissileLOSTime = CTimer::GetTimeInMilliseconds() > 1;

                bool bThisUsesCollision = pPlayerPed->m_nFlags.bUsesCollision;
                bool bTargetUsesCollision = pTargetEntity->m_nFlags.bUsesCollision;

                pPlayerPed->m_nFlags.bUsesCollision = false;
                pTargetEntity->m_nFlags.bUsesCollision = false;

                bLOS = CWorld::GetIsLineOfSightClear(pPlayerPed->GetPosition(), pTargetEntity->GetPosition(), true, true, false, true, false, true, false);

                pPlayerPed->m_nFlags.bUsesCollision = bThisUsesCollision;
                pTargetEntity->m_nFlags.bUsesCollision = bTargetUsesCollision;

                pPlayerPedData->m_bLastHSMissileLOS = bLOS;
            }
            else
                bLOS = pPlayerPedData->m_bLastHSMissileLOS;

            if (!bLOS)
                pTargetEntity = NULL;

            if (!pTargetEntity || pTargetEntity != pPlayerPedData->m_LastHSMissileTarget)
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();

            if (pTargetEntity)
                CWeaponEffects::MarkTarget(0, pTargetEntity->GetPosition(), 255, 255, 255, 100, 1.3f, TARGET_FLIGHT);

            uint32 delta_ms = CTimer::GetTimeInMilliseconds() - pPlayerPedData->m_FireHSMissilePressedTime;
            if (delta_ms > 1500)
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 0;
                gCrossHair[0].m_blue = 0;
                gCrossHair[0].clearTargetTimer = 0;
                gCrossHair[0].m_bLockedOn = true;
            }
            else
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 255;
                gCrossHair[0].m_blue = 255;
                gCrossHair[0].clearTargetTimer = 0;
                gCrossHair[0].m_bLockedOn = false;
            }

            pPlayerPedData->m_LastHSMissileTarget = pTargetEntity;
        }
    }

    static const float rocketNearClip = 0.15f;
    Scene.camera->setNearPlane(rocketNearClip);
}

bool CCam::Process_WheelCam(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    CVector TempRight, TempUp, ColBoxOffset;
    float Angle = 0.0f;
    FOV = DEFAULT_FOV;
    if (CamTargetEntity->GetIsTypePed())
    {
        Source = Multiply3x3(CamTargetEntity->GetMatrix(), CVector(-0.3f, -0.5f, 0.1f));

        Source += CamTargetEntity->GetPosition();

        Front = CVector(1.0f, 0.0f, 0.0f);
    }
    else
    {
        ColBoxOffset = CamTargetEntity->GetColModel().GetBoundBoxMin();
        ColBoxOffset.x -= fWheelCamCarXOffset;
        ColBoxOffset.y = -2.3f;
        ColBoxOffset.z = 0.3f;

        Source = CamTargetEntity->GetMatrix() * ColBoxOffset;
        Front = CamTargetEntity->GetMatrix().GetForward();
    }

    if (CamTargetEntity->GetIsTypeVehicle() &&
        (((CVehicle*)CamTargetEntity)->GetVehicleAppearance() == APR_HELI || ((CVehicle*)CamTargetEntity)->GetVehicleAppearance() == APR_PLANE))
    {
        TempRight = CamTargetEntity->GetMatrix().GetRight();
        TempUp = CamTargetEntity->GetMatrix().GetUp();

        ColBoxOffset.x = -1.55f;
        Source = CamTargetEntity->GetMatrix() * ColBoxOffset;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() && ((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
    {
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();

        CVector vecBoatFwdTemp(0.0f, 0.0f, 0.0f);
        if (((CVehicle*)CamTargetEntity)->pDriver)
        {
            ((CVehicle*)CamTargetEntity)->pDriver->GetBonePosition(vecBoatFwdTemp, BONETAG_HEAD, true);
            vecBoatFwdTemp += ((CVehicle*)CamTargetEntity)->m_vecMoveSpeed * CTimer::GetTimeStep();
            vecBoatFwdTemp += vecWheelCamBoatOffset.x * TempRight;
            vecBoatFwdTemp += vecWheelCamBoatOffset.y * CamTargetEntity->GetMatrix().GetForward();
            vecBoatFwdTemp.z += vecWheelCamBoatOffset.z;

            if (CamTargetEntity->GetModelIndex() == MODEL_PREDATOR)
            {
                static const float gThisCameraSucks1 = -1.0f;
                static const float gThisCameraSucks2 = 1.0f;
                vecBoatFwdTemp += vecWheelCamBoatOffsetAlt.x * TempRight;
                vecBoatFwdTemp += vecWheelCamBoatOffsetAlt.y * (CamTargetEntity->GetMatrix().GetForward() * gThisCameraSucks1);
                vecBoatFwdTemp.z += vecWheelCamBoatOffsetAlt.z * gThisCameraSucks2;
            }

            Source = vecBoatFwdTemp;
        }
        else
            Source.z += 2.0f * vecWheelCamBoatOffset.z;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() && ((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        TempRight = CamTargetEntity->GetMatrix().GetRight();
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        Front = CrossProduct(Up, TempRight);
        Front.Normalise();

        ColBoxOffset.x += fWheelCamCarXOffset - fWheelCamBikeXOffset;
        Source = CamTargetEntity->GetPosition();
        Source += CamTargetEntity->GetMatrix().GetRight() * ColBoxOffset.x;
        Source += Front * ColBoxOffset.y;
        Source += Up * ColBoxOffset.z;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() && ((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
    {
        bool bTrainInReverse = DotProduct(((CVehicle*)CamTargetEntity)->m_vecMoveSpeed, Front) < 0.0f;

        if (bTrainInReverse)
            Front = -Front;

        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();
    }
    else
    {
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();
    }

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
    {
        if (Source.z < fCamWaterLevel - 0.3f)
        {
            float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() + CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                 CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
            if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
            {
                fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag, CTimeCycle::GetWaterGreen() * fWaterColourMag, CTimeCycle::GetWaterBlue() * fWaterColourMag,
                                        BOAT_UNDERWATER_CAM_BLUR, 2);
            }
            else
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(), CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
        }
    }

    Angle = CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1FFFF) * (TWOPI / 0x20000)) * 0.4f;
    Up = TempUp * CMaths::Cos(Angle) + TempRight * CMaths::Sin(Angle);

    Up.Normalise();
    Front.Normalise();

    CColPoint colPoint;
    CEntity* pHitEntity = NULL;
    bool bReturnOk = true;

    CWorld::pIgnoreEntity = CamTargetEntity;
    if (CWorld::ProcessLineOfSight(Source, CamTargetEntity->GetPosition(), colPoint, pHitEntity, true, false, false, true, false, false, true, false))
        bReturnOk = false;

    CWorld::pIgnoreEntity = NULL;

    return bReturnOk;
}

void CCam::ProcessPedsDeadBaby()
{
    CVector PlayerPosition;
    CVector DeadCamPos;
    CVector vecTempRight;

    if (TheCamera.pTargetEntity->GetIsTypePed())
    {
        ((CPed*)TheCamera.pTargetEntity)->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
    }
    else if (TheCamera.pTargetEntity->GetIsTypeVehicle())
    {
        PlayerPosition = TheCamera.pTargetEntity->GetPosition();
        PlayerPosition.z += TheCamera.pTargetEntity->GetColModel().GetBoundBoxMax().z;
    }
    else
        return;

    static float startTimeDWDeadCam;
    static float cameraRot;

    if (ResetStatics)
    {
        startTimeDWDeadCam = CTimer::GetTimeInMilliseconds();
        TheCamera.m_uiTimeLastChange = CTimer::GetTimeInMilliseconds();
        cameraRot = 0.0f;
        DeadCamPos = PlayerPosition;
        DeadCamPos.z += DEADCAM_HEIGHT_START;

        float fCamWaterLevel = 0.0f;
        if (CWaterLevel::GetWaterLevelNoWaves(DeadCamPos.x, DeadCamPos.y, DeadCamPos.z, &fCamWaterLevel, NULL, NULL))
        {
            if (fCamWaterLevel + 1.5f > DeadCamPos.z)
                DeadCamPos.z = fCamWaterLevel + 1.5f;
        }

        vecTempRight = CrossProduct(TheCamera.pTargetEntity->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.z = 0.0f;
        vecTempRight.Normalise();

        Front = PlayerPosition - DeadCamPos;
        Front.Normalise();

        Up = CrossProduct(vecTempRight, Front);
        Up.Normalise();

        ResetStatics = false;
    }
    else
    {
        DeadCamPos = Source;

        if (!CWorld::TestSphereAgainstWorld(DeadCamPos + CVector(0.0f, 0.0f, 0.2f), 0.3f, TheCamera.pTargetEntity, true, true, false, true, false, true))
            DeadCamPos.z += DEADCAM_HEIGHT_RATE * CTimer::GetTimeStep();

        vecTempRight = CrossProduct(TheCamera.pTargetEntity->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.z = 0.0f;
        vecTempRight.Normalise();

        float fTimeOffset = CTimer::GetTimeInMilliseconds() - TheCamera.m_uiTimeLastChange;
        float fWaftOffset = (MIN(1000.0f, fTimeOffset) / 1000.0f) * CMaths::Sin(fTimeOffset / DEADCAM_WAFT_RATE);
        CVector vecWaftPos = vecTempRight * DEADCAM_WAFT_AMPLITUDE * fWaftOffset;
        vecWaftPos.x += PlayerPosition.x;
        vecWaftPos.y += PlayerPosition.y;
        vecWaftPos.z = DeadCamPos.z;

        CVector vecTempTest = vecWaftPos - DeadCamPos;
        vecTempTest.Normalise();

        if (!CWorld::TestSphereAgainstWorld(DeadCamPos + 0.2f * vecTempTest, 0.3f, TheCamera.pTargetEntity, true, true, false, true, false, true))
        {
            DeadCamPos = vecWaftPos;
        }

        Front = CVector(0.0f, 0.0f, -1.0f);

        Front += vecTempRight * DEADCAM_WAFT_TILT_AMP * (MIN(2000.0f, fTimeOffset) / 2000.0f) * CMaths::Cos(fTimeOffset / DEADCAM_WAFT_RATE);

        Front.Normalise();

        Up = CrossProduct(vecTempRight, Front);
        Up.Normalise();
    }

    Source = DeadCamPos;
    CVector SourceBeforeChange = Source;
    TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);

    TheCamera.m_bMoveCamToAvoidGeom = false;
}

bool CCam::Using3rdPersonMouseCam()
{
    if (CCamera::m_bUseMouse3rdPerson && Mode == MODE_FOLLOWPED)
        return true;
    return false;
}

CCamera::CCamera()
{
    m_CurShakeCam = 1;
    m_pMat = &m_cameraMatrix;
    ResetDuckingSystem(NULL);
    InitialiseScriptableComponents();
}

CCamera::~CCamera()
{
    m_pMat = NULL;
}

bool bAvoidTest1 = false;

void CCamera::AvoidTheGeometry(const CVector& TheCamPos, const CVector& TheTargetPos, CVector& ResultantCameraPos, float fFOV)
{
    float TempBeta = 0.0f;
    float TempAlpha = 0.0f;
    float fDefaultDistFromPlayer = 0.0f;
    float fGroundDistance = 0.0f;

    CVector PlayerToCam = TheTargetPos - TheCamPos;
    m_vecClearGeometryVec = CVector(0.0f, 0.0f, 0.0f);

    fDefaultDistFromPlayer = PlayerToCam.Magnitude();
    fGroundDistance = PlayerToCam.Magnitude2D();

    if (PlayerToCam.x == 0.0f && PlayerToCam.y == 0.0f)
        TempBeta = CGeneral::GetATanOfXY(m_cameraMatrix.xy, m_cameraMatrix.yy);
    else
        TempBeta = CGeneral::GetATanOfXY(PlayerToCam.x, PlayerToCam.y);

    if (fGroundDistance != 0.0f || PlayerToCam.z != 0.0f)
        TempAlpha = CGeneral::GetATanOfXY(fGroundDistance, PlayerToCam.z);

    CVector Front(CMaths::Cos(TempBeta) * CMaths::Cos(TempAlpha), CMaths::Sin(TempBeta) * CMaths::Cos(TempAlpha), CMaths::Sin(TempAlpha));
    ResultantCameraPos = TheTargetPos - fDefaultDistFromPlayer * Front;
    Front.Normalise();

    CColPoint colPoint;
    CEntity* pHitEntity = NULL;

    CWorld::pIgnoreEntity = pTargetEntity;

    if (CWorld::ProcessLineOfSight(TheTargetPos, ResultantCameraPos, colPoint, pHitEntity, true, false, false, true, false, false, true, false))
    {
        CVector ColPointTagToCam = colPoint.GetPosition();

        ResultantCameraPos = colPoint.GetPosition();

        if (bAvoidTest1)
        {
            if (CWorld::ProcessLineOfSight(ResultantCameraPos, TheTargetPos, colPoint, pHitEntity, false, true, true, true, false, false, true, false))
            {
                if ((ResultantCameraPos - colPoint.GetPosition()).Magnitude() < Scene.camera->nearPlane)
                {
                    ResultantCameraPos = colPoint.GetPosition();
                }
                else if ((ResultantCameraPos - ColPointTagToCam).Magnitude() < Scene.camera->nearPlane)
                {
                    ResultantCameraPos = ColPointTagToCam;
                }
            }
        }
    }

    CWorld::pIgnoreEntity = NULL;

    float PlayCamDist = (TheTargetPos - ResultantCameraPos).Magnitude();
    if (FindPlayerPed())
    {
        float PlayCamDistWithCol = PlayCamDist - fRangePlayerRadius;
        if (PlayCamDistWithCol < Scene.camera->nearPlane)
        {
            Scene.camera->setNearPlane(MAX(PlayCamDistWithCol, fCloseNearClipLimit));
        }
    }

    CVector vecTest;
    float fTanFOV = CMaths::Tan(0.5f * DEGTORAD(fFOV));
    if (FrontEndMenuManager.m_PrefsUseWideScreen)
        fTanFOV = fTanFOV * CDraw::GetAspectRatio() * fAvoidTweakFOV;
    else
        fTanFOV = fTanFOV * CDraw::GetAspectRatio() * fAvoidTweakFOV;

    float fNearClip = Scene.camera->nearPlane;
    float fNearClipWidth = fNearClip * fTanFOV;

    CVector CenterOfCircle = ResultantCameraPos + fNearClip * Front;
    CEntity* pFindEntity = CWorld::TestSphereAgainstWorld(CenterOfCircle, fNearClipWidth, NULL, true, false, false, true, false, true);
    float AvoidTheWallTargetFraction = 0.0f;

    if (pFindEntity)
    {
        CVector CentreToCol = gaTempSphereColPoints[0].GetPosition() - CenterOfCircle;
        CVector CameraSphereEdgeToCol = gaTempSphereColPoints[0].GetPosition() - ResultantCameraPos;

        float NearClipDepthForNoClip = DotProduct(CameraSphereEdgeToCol, Front);

        if (NearClipDepthForNoClip > fCloseNearClipLimit && NearClipDepthForNoClip < 0.9f)
        {
            if (NearClipDepthForNoClip < Scene.camera->nearPlane)
                Scene.camera->setNearPlane(NearClipDepthForNoClip);
        }
        else if (NearClipDepthForNoClip < fCloseNearClipLimit)
        {
            Scene.camera->setNearPlane(fCloseNearClipLimit);
        }

        float DistOuterSphereToColPoint = fNearClipWidth - CentreToCol.Magnitude();
        CentreToCol.Normalise();
        CVector ColNormal = gaTempSphereColPoints[0].GetNormal();
        ColNormal.Normalise();
        CVector ColPointSphereOuter = DistOuterSphereToColPoint * CentreToCol;

        if (DotProduct(ColNormal, -CentreToCol) < 0.0f)
        {
            ColNormal = -ColNormal;
        }
        AvoidTheWallTargetFraction = 1.0f;

        m_vecClearGeometryVec = ColNormal * DotProduct(-ColPointSphereOuter, ColNormal);

        if (pTargetEntity && pTargetEntity->GetIsTypePed() && Scene.camera->nearPlane < fCloseNearClipLimit * 2.0f)
        {
            if (DotProduct(ColNormal, pTargetEntity->GetMatrix().GetForward()) < 0.0f)
            {
                if (m_fAvoidTheGeometryProbsTimer < 0.0f)
                    m_fAvoidTheGeometryProbsTimer = 0.0f;
                m_fAvoidTheGeometryProbsTimer += CTimer::GetTimeStep();
            }
            else if (DotProduct(ColNormal, pTargetEntity->GetMatrix().GetForward()) > 0.5f)
            {
                if (m_fAvoidTheGeometryProbsTimer > 0.0f)
                    m_fAvoidTheGeometryProbsTimer = 0.0f;
                m_fAvoidTheGeometryProbsTimer -= CTimer::GetTimeStep();
            }

            if (m_nAvoidTheGeometryProbsDirn == 0)
            {
                if (CrossProduct(pTargetEntity->GetPosition() - ResultantCameraPos, ColNormal).z > 0.0f)
                    m_nAvoidTheGeometryProbsDirn = -1;
                else
                    m_nAvoidTheGeometryProbsDirn = 1;
            }
        }
    }

    m_fAvoidTheGeometryProbsTimer *= CMaths::Pow(fAvoidProbTimerDamp, CTimer::GetTimeStep());

    WellBufferMe(AvoidTheWallTargetFraction, &AvoidTheWallsFraction, &AvoidTheWallsFractionSpeed, 0.2f, 0.05f, false);
    m_vecClearGeometryVec = AvoidTheWallsFraction * m_vecClearGeometryVec;
    m_bMoveCamToAvoidGeom = true;
}

void CamShakeNoPos(CCamera* pCam, float Power)
{
    float CurrentShakeForce = pCam->m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - pCam->m_uiCamShakeStart) * 0.001f;
    CurrentShakeForce = MIN(CurrentShakeForce, 2.0f);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);
    if (Power > CurrentShakeForce)
    {
        pCam->m_fCamShakeForce = Power;
        pCam->m_uiCamShakeStart = CTimer::GetTimeInMilliseconds();
    }
}

void CCamera::CamShake(float Power, float xCoor, float yCoor, float zCoor)
{
    CVector WorkingDist;
    float DistOnGround = 0.0f;
    float DistFromCam = 0.0f;
    WorkingDist.x = Cams[ActiveCam].Source.x - xCoor;
    WorkingDist.y = Cams[ActiveCam].Source.y - yCoor;
    WorkingDist.z = Cams[ActiveCam].Source.z - zCoor;

    DistOnGround = CMaths::Sqrt(WorkingDist.x * WorkingDist.x + WorkingDist.y * WorkingDist.y);
    DistFromCam = CMaths::Sqrt(DistOnGround * DistOnGround + WorkingDist.z * WorkingDist.z);

    if (DistFromCam > 100.0f)
        DistFromCam = 100.0f;
    else if (DistFromCam < 0.0f)
        DistFromCam = 0.0f;

    float CurrentShakeForce = 0.0f;
    float DistanceFactor = 1.0 - DistFromCam * 0.01;

    CurrentShakeForce = m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - m_uiCamShakeStart) * 0.001f;
    CurrentShakeForce *= DistanceFactor;
    CurrentShakeForce = MIN(CurrentShakeForce, 2.0f);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);

    Power = DistanceFactor * 0.35f * Power;
    if (Power > CurrentShakeForce)
    {
        m_fCamShakeForce = Power;
        m_uiCamShakeStart = CTimer::GetTimeInMilliseconds();
    }
}

void CCamera::ClearPlayerWeaponMode()
{
    PlayerWeaponMode.Mode = CCam::MODE_NONE;
    PlayerWeaponMode.MaxZoom = CCam::PED_MAX_ZOOM_OUT;
    PlayerWeaponMode.MinZoom = CCam::PED_MAX_ZOOM_IN;
    PlayerWeaponMode.Duration = 0.0f;
}

void CCamera::DontProcessObbeCinemaCamera()
{
    bDidWeProcessAnyCinemaCam = false;
}

void CCamera::GetScreenRect(CRect& rect)
{
    rect.left = 0.0f;
    rect.right = RsGlobal.screenWidth;
    if (m_WideScreenOn)
    {
        rect.top = m_ScreenReductionPercentage / 100.0f * (RsGlobal.screenHeight / 2) - 22.0f * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));
        rect.bottom = RsGlobal.screenHeight - m_ScreenReductionPercentage / 100.0f * (RsGlobal.screenHeight / 2) - 14.0f * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));
    }
    else
    {
        rect.top = 0.0f;
        rect.bottom = RsGlobal.screenHeight;
    }
}

// the bars fill the screen's edges outside GetScreenRect's top and bottom, 5 pixels over. CRect's constructor takes
// (left, bottom, right, top), and the top is the smaller y, so the bars go from -5 down to the rect's top and from its
// bottom to the screen's height + 5
void CCamera::DrawBordersForWideScreen()
{
    CRect screenRect;
    GetScreenRect(screenRect);

    if (GetBlurType() == 0 || GetBlurType() == 2)
        SetMotionBlurAlpha(80);

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

    CSprite2d::DrawRect(CRect(-5.0f, screenRect.top, RsGlobal.screenWidth + 5, -5.0f), CRGBA(0, 0, 0, 255));
    CSprite2d::DrawRect(CRect(-5.0f, RsGlobal.screenHeight + 5, RsGlobal.screenWidth + 5, screenRect.bottom), CRGBA(0, 0, 0, 255));
}

void CCamera::Fade(float FadeOutTime, int16 OutOrIn)
{
    if (CLocalPlayer::ms_bCameraFadeDisabled) // sa-mp
        return;
    m_bFading = true;
    m_iFadingDirection = OutOrIn;
    m_fTimeToFadeOut = FadeOutTime;

    if (!m_bIgnoreFadingStuffForMusic || OutOrIn == FADE_IN)
    {
        m_bMusicFading = true;
        m_iMusicFadingDirection = OutOrIn;
        m_fTimeToFadeMusic = MIN(MAX(FadeOutTime * 0.3f, 0.3f), FadeOutTime);

        if (OutOrIn == FADE_OUT)
        {
            m_fTimeToWaitToFadeMusic = FadeOutTime - m_fTimeToFadeMusic;
            m_fTimeToFadeMusic = MAX(m_fTimeToFadeMusic - 0.1f, 0.0f);
        }
        else
        {
            m_fTimeToWaitToFadeMusic = 0.0f;
        }
    }
}

bool CCamera::Find3rdPersonCamTargetVector(float fRange, CVector vecGunMuzzle, CVector& vecSource, CVector& vecTarget)
{
    float fScreenAngle, fScreenPosMult;

    fScreenAngle = DEGTORAD(Cams[ActiveCam].FOV * 0.5f);
    fScreenPosMult = (m_f3rdPersonCHairMultX - 0.5f) * 2.0f;
    float fRightMult = CMaths::Tan(fScreenAngle) * fScreenPosMult;

    fScreenPosMult = (0.5f - m_f3rdPersonCHairMultY) * 2.0f;
    float fUpMult = fScreenPosMult * (1.0f / CDraw::GetAspectRatio()) * CMaths::Tan(fScreenAngle);

    vecSource = Cams[ActiveCam].Source;
    vecTarget = Cams[ActiveCam].Front;

    vecTarget += Cams[ActiveCam].Up * fUpMult;
    vecTarget += CrossProduct(Cams[ActiveCam].Front, Cams[ActiveCam].Up) * fRightMult;
    vecTarget.Normalise();

    float fGunVec = DotProduct(vecGunMuzzle - vecSource, vecTarget);
    vecSource += fGunVec * vecTarget;

    vecTarget = vecSource + fRange * vecTarget;

    return true;
}

float CCamera::Find3rdPersonQuickAimPitch()
{
    float fScreenAngle = DEGTORAD(Cams[ActiveCam].FOV * 0.5f);
    float fScreenPosMult = (0.5f - m_f3rdPersonCHairMultY) * 2.0f;
    float fUpMult = fScreenPosMult * (1.0f / CDraw::GetAspectRatio()) * CMaths::Tan(fScreenAngle);

    float fPitch = Cams[ActiveCam].Alpha + CMaths::ATan(fUpMult);
    return -fPitch;
}

bool CCamera::GetFading()
{
    return m_bFading;
}

int CCamera::GetFadingDirection()
{
    if (m_bFading == false)
        return NOT_FADING;
    if (m_iFadingDirection == FADE_IN)
        return FADING_IN;
    return FADING_OUT;
}

bool CCamera::Get_Just_Switched_Status()
{
    return m_bJust_Switched;
}

int CCamera::GetScreenFadeStatus()
{
    if (m_fFloatingFade == 0.0f)
        return CLEAR_SCREEN;
    else if (m_fFloatingFade == 255.0f)
        return DARK_SCREEN;
    else
        return IN_MIDDLE_OF_FADING;
}

CVector* CCamera::GetGameCamPosition()
{
    return &m_vecGameCamPos;
}

bool CCamera::GetLookingLRBFirstPerson()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
        return true;
    return false;
}

int CCamera::GetLookDirection()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING || Cams[ActiveCam].Mode == CCam::MODE_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_BEHINDBOAT ||
        Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED)
    {
        if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
            return Cams[ActiveCam].DirectionWasLooking;
    }
    return LOOKING_FORWARD;
}

bool CCamera::GetLookingForwardFirstPerson()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && Cams[ActiveCam].DirectionWasLooking == LOOKING_FORWARD)
        return true;
    return false;
}

bool CCamera::GetArrPosForVehicleType(int eTypeOfVehicle, int& ArrPosResult)
{
    switch (eTypeOfVehicle)
    {
        case APR_CAR:
            ArrPosResult = 0;
            break;
        case APR_BIKE:
            ArrPosResult = 1;
            break;
        case APR_HELI:
            ArrPosResult = 2;
            break;
        case APR_PLANE:
            ArrPosResult = 3;
            break;
        case APR_BOAT:
            ArrPosResult = 4;
            break;
        default:
            return false;
    }
    return true;
}

float CCamera::CalculateGroundHeight(uint32 nBoundBoxPos)
{
    ZoneScopedN("CCamera::CalculateGroundHeight");
    static float fGroundHeight;
    static float fGroundHeightBase;
    static float fGroundHeightTop;
    static CVector fLastPosnCalcuation(0.0f, 0.0f, 0.0f);
    CVector camPosn = GetPosition();

    if (CMaths::Abs(fLastPosnCalcuation.x - camPosn.x) > 20.0f || CMaths::Abs(fLastPosnCalcuation.y - camPosn.y) > 20.0f || CMaths::Abs(fLastPosnCalcuation.z - camPosn.z) > 20.0f)
    {
        CColPoint TestColPoint;
        CEntity* pTestEntity;

        camPosn.z = 1000.0f;
        if (CWorld::ProcessVerticalLine(camPosn, -1000.0f, TestColPoint, pTestEntity, true, false, false, false, true, false, NULL))
        {
            fGroundHeight = TestColPoint.GetPosition().z;
            fGroundHeightTop = pTestEntity->GetPosition().z + CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.z;

            if (CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.x - CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.x >
                    120.0f ||
                CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.y - CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.y >
                    120.0f)
            {
                fGroundHeightBase = TestColPoint.GetPosition().z;
            }
            else
            {
                fGroundHeightBase = pTestEntity->GetPosition().z;
                fGroundHeightBase += CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
            }

            if (fGroundHeightBase < 0.0f)
                fGroundHeightBase = 0.0f;
        }
        fLastPosnCalcuation = GetPosition();
    }

    if (nBoundBoxPos == 2)
        return fGroundHeightTop;
    if (nBoundBoxPos == 1)
        return fGroundHeight;
    return fGroundHeightBase;
}

void CCamera::CopyCameraMatrixToRWCam(bool bMirrorCam)
{
    ZoneScopedN("CCamera::CopyCameraMatrixToRWCam");
    rw::Frame* cameraFrame = m_pRwCamera->getFrame();
    rw::Matrix* cameraMatrix = (&cameraFrame->matrix);

    if (!bMirrorCam)
        m_cameraMatrixOld.UpdateMatrix(cameraMatrix);

    cameraMatrix->pos.x = m_cameraMatrix.tx;
    cameraMatrix->pos.y = m_cameraMatrix.ty;
    cameraMatrix->pos.z = m_cameraMatrix.tz;

    cameraMatrix->at.x = m_cameraMatrix.xy;
    cameraMatrix->at.y = m_cameraMatrix.yy;
    cameraMatrix->at.z = m_cameraMatrix.zy;

    cameraMatrix->up.x = m_cameraMatrix.xz;
    cameraMatrix->up.y = m_cameraMatrix.yz;
    cameraMatrix->up.z = m_cameraMatrix.zz;

    cameraMatrix->right.x = m_cameraMatrix.xx;
    cameraMatrix->right.y = m_cameraMatrix.yx;
    cameraMatrix->right.z = m_cameraMatrix.zx;

    static CVector gLastRWCameraTrans(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraAt(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraUp(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraRight(-99999.0f, -99999.0f, -99999.0f);

    static const float clampTrans = 0.00001f;
    static const float clampRot = 0.00001f;
    {
        CVector d;
        d = gLastRWCameraTrans - CVector(cameraMatrix->pos);
        if (d.MagnitudeSqr() < clampTrans * clampTrans)
            cameraMatrix->pos = gLastRWCameraTrans;

        d = gLastRWCameraAt - CVector(cameraMatrix->at);
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->at = gLastRWCameraAt;

        d = gLastRWCameraUp - CVector(cameraMatrix->up);
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->up = gLastRWCameraUp;

        d = gLastRWCameraRight - CVector(cameraMatrix->right);
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->right = gLastRWCameraRight;

        gLastRWCameraTrans = cameraMatrix->pos;
        gLastRWCameraAt = cameraMatrix->at;
        gLastRWCameraUp = cameraMatrix->up;
        gLastRWCameraRight = cameraMatrix->right;
    }

    cameraMatrix->update();

    cameraFrame->updateObjects();

    FrameOrthoNormalize(cameraFrame);

    if (m_bResetOldMatrix && !bMirrorCam)
    {
        m_cameraMatrixOld.UpdateMatrix(cameraMatrix);
        m_bResetOldMatrix = false;
    }
}

void CCamera::CalculateMirroredMatrix(CVector MirrorNormal, float MirrorV, CMatrix* pMat, CMatrix* pResult)
{
    CVector CamPos = pMat->GetTranslate();
    float DistanceOut = DotProduct(CamPos, MirrorNormal) - MirrorV;
    CVector NewCameraPos = CamPos - (DistanceOut * 2.0f) * MirrorNormal;

    pResult->GetTranslate().x = NewCameraPos.x;
    pResult->GetTranslate().y = NewCameraPos.y;
    pResult->GetTranslate().z = NewCameraPos.z;

    CVector OldAt = CVector(pMat->GetForward().x, pMat->GetForward().y, pMat->GetForward().z);
    float InMirrorDir = DotProduct(OldAt, MirrorNormal);
    CVector NewAt = OldAt - (2.0f * InMirrorDir) * MirrorNormal;

    pResult->GetForward().x = NewAt.x;
    pResult->GetForward().y = NewAt.y;
    pResult->GetForward().z = NewAt.z;

    CVector OldUp = CVector(pMat->GetUp().x, pMat->GetUp().y, pMat->GetUp().z);
    float InMirrorDirUp = DotProduct(OldUp, MirrorNormal);
    CVector NewUp = OldUp - (2.0f * InMirrorDirUp) * MirrorNormal;

    pResult->GetUp().x = NewUp.x;
    pResult->GetUp().y = NewUp.y;
    pResult->GetUp().z = NewUp.z;

    pResult->GetRight().x = pResult->GetForward().z * pResult->GetUp().y - pResult->GetForward().y * pResult->GetUp().z;
    pResult->GetRight().y = pResult->GetForward().x * pResult->GetUp().z - pResult->GetForward().z * pResult->GetUp().x;
    pResult->GetRight().z = pResult->GetForward().y * pResult->GetUp().x - pResult->GetForward().x * pResult->GetUp().y;
}

void CCamera::SetCameraUpForMirror()
{
    CMatrix* pMat = &GetMatrix();
    StoreMatrixForMirror = *pMat;

    *pMat = m_matMirror;

    CopyCameraMatrixToRWCam(true);

    CalculateDerivedValues(true, false);
}

void CCamera::RestoreCameraAfterMirror()
{
    SetMatrix(StoreMatrixForMirror);

    CopyCameraMatrixToRWCam(true);

    CalculateDerivedValues(false, false);
}

void CCamera::DealWithMirrorBeforeConstructRenderList(bool bMirrorActive, CVector MirrorNormal, float MirrorV, CMatrix* pMatrix)
{
    m_bMirrorActive = bMirrorActive;

    if (bMirrorActive)
    {
        if (pMatrix)
        {
            m_matMirror = *pMatrix;
        }
        else
        {
            CalculateMirroredMatrix(MirrorNormal, MirrorV, &m_cameraMatrix, &m_matMirror);
        }

        m_matMirrorInverse = Invert(m_matMirror);
    }
}

void CCamera::CalculateFrustumPlanes(bool bMirrored)
{
    float fov = CDraw::GetFOV() * (3.1415f / 180.0f) * 0.5f;
    float fCos = CMaths::Cos(fov);
    float fSin = CMaths::Sin(fov);

    m_vecFrustumNormals[FRUSTUM_LEFT] = CVector(fCos, -fSin, 0.0f);
    m_vecFrustumNormals[FRUSTUM_RIGHT] = CVector(-fCos, -fSin, 0.0f);

    fCos *= (float)RsGlobal.screenHeight / (float)RsGlobal.screenWidth;
    fSin *= (float)RsGlobal.screenHeight / (float)RsGlobal.screenWidth;

    m_vecFrustumNormals[FRUSTUM_BOTTOM] = CVector(0.0f, -fSin, -fCos);
    m_vecFrustumNormals[FRUSTUM_TOP] = CVector(0.0f, -fSin, fCos);

    if (!bMirrored)
    {
        TransformVectors(m_vecFrustumWorldNormals, 4, GetMatrix(), m_vecFrustumNormals);
        for (int32 i = 0; i < 4; i++)
            m_fFrustumPlaneOffsets[i] = DotProduct(CVector(m_vecFrustumWorldNormals[i]), GetPosition());
    }
    else
    {
        TransformVectors(m_vecFrustumWorldNormals_Mirror, 4, GetMatrix(), m_vecFrustumNormals);
        for (int32 i = 0; i < 4; i++)
            m_fFrustumPlaneOffsets_Mirror[i] = DotProduct(CVector(m_vecFrustumWorldNormals_Mirror[i]), GetPosition());
    }
}

void CCamera::CalculateDerivedValues(bool bMirror, bool bUpdateOrientation)
{
    ZoneScopedN("CCamera::CalculateDerivedValues");
    m_matInverse = Invert(GetMatrix());

    CalculateFrustumPlanes(bMirror);

    if (m_cameraMatrix.xy == 0.0f && m_cameraMatrix.yy == 0.0f)
    {
        m_cameraMatrix.xy = 0.0001f;
    }
    else if (bUpdateOrientation)
    {
        Orientation = CMaths::ATan2(m_cameraMatrix.xy, m_cameraMatrix.yy);
    }

    CamFrontXNorm = m_cameraMatrix.GetForward().x;
    CamFrontYNorm = m_cameraMatrix.GetForward().y;
    float Length = CMaths::Sqrt(CamFrontXNorm * CamFrontXNorm + CamFrontYNorm * CamFrontYNorm);
    if (Length == 0.0f)
    {
        CamFrontXNorm = 1.0f;
    }
    else
    {
        CamFrontXNorm /= Length;
        CamFrontYNorm /= Length;
    }
}

void CCamera::ProcessFade()
{
    if (m_bFading == true)
    {
        if (m_iFadingDirection == FADE_IN)
        {
            if (m_fTimeToFadeOut == 0.0f)
                m_fFloatingFade = 0.0f;
            else
                m_fFloatingFade -= CTimer::GetTimeStepInSeconds() * 255.0f / m_fTimeToFadeOut;
            if (m_fFloatingFade <= 0.0f)
            {
                m_bFading = false;
                m_fFloatingFade = 0.0f;
            }
        }
        else if (m_iFadingDirection == FADE_OUT)
        {
            if (m_fFloatingFade >= 255.0f)
                m_bFading = false;
            if (m_fTimeToFadeOut == 0.0f)
                m_fFloatingFade = 255.0f;
            else
                m_fFloatingFade += CTimer::GetTimeStepInSeconds() * 255.0f / m_fTimeToFadeOut;
            if (m_fFloatingFade >= 255.0f)
            {
                m_fFloatingFade = 255.0f;
            }
        }

        CDraw::FadeValue = m_fFloatingFade;
    }
}

void CCamera::ProcessMusicFade()
{
    if (m_bMusicFading)
    {
        if (m_fTimeToWaitToFadeMusic > 0.0f)
        {
            m_fTimeToWaitToFadeMusic -= CTimer::GetTimeStepInSeconds();
        }
        else if (m_iMusicFadingDirection == FADE_IN)
        {
            if (m_fTimeToFadeMusic <= 0.0f)
                m_fFloatingFadeMusic = 1.0f;
            else
                m_fFloatingFadeMusic += CTimer::GetTimeStepInSeconds() / m_fTimeToFadeMusic;
            if (m_fFloatingFadeMusic >= 1.0f)
            {
                m_bMusicFading = false;
                m_fFloatingFadeMusic = 1.0f;
            }
        }
        else if (m_iFadingDirection == FADE_OUT)
        {
            if (m_fFloatingFadeMusic <= 0.0f)
            {
                m_bMusicFading = false;
                m_fFloatingFadeMusic = 0.0f;
            }
            if (m_fTimeToFadeMusic <= 0.0f)
                m_fFloatingFadeMusic = 0.0f;
            else
                m_fFloatingFadeMusic -= CTimer::GetTimeStepInSeconds() / m_fTimeToFadeMusic;
            if (m_fFloatingFadeMusic <= 0.0f)
            {
                m_fFloatingFadeMusic = 0.0f;
            }
        }

        if (AudioEngine.IsLoadingTuneActive())
            return;

        AudioEngine.SetMusicFaderScalingFactor(m_fFloatingFadeMusic);
        AudioEngine.SetEffectsFaderScalingFactor(m_fFloatingFadeMusic);
    }
}

bool CameraObscuredByWaterLevel()
{
    CVector* pCamPos = &TheCamera.Cams[TheCamera.ActiveCam].Source;
    float LocalWaterHeight;
    bool bWaterFound = CWaterLevel::GetWaterLevel(pCamPos->x, pCamPos->y, pCamPos->z, &LocalWaterHeight, true, NULL);
    if (!bWaterFound)
        return false;
    if (LocalWaterHeight < pCamPos->z)
        return false;
    return true;
}

void CCamera::ProcessWideScreenOn()
{
    if (!m_bWantsToSwitchWidescreenOff)
    {
        m_ScreenReductionPercentage = 30.0f;
    }
    else
    {
        m_bWantsToSwitchWidescreenOff = false;
        m_WideScreenOn = false;
        m_ScreenReductionPercentage = 0.0f;
    }
}

void CCamera::RenderMotionBlur() {}

void CCamera::Restore()
{
    CRenderZone zone("CCamera::RenderMotionBlur");
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;
    m_iTypeOfSwitch = TRANS_INTERPOLATION;

    m_bUseNearClipScript = false;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_bScriptParametersSetForInterPol = false;

    WhoIsInControlOfTheCamera = NO_ONE;
    if (FindPlayerVehicle() == NULL)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        CLEAR_REFERENCE(pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        pTargetEntity->RegisterReference(&pTargetEntity);
    }
    else
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
        CLEAR_REFERENCE(pTargetEntity);
        pTargetEntity = FindPlayerVehicle();
        pTargetEntity->RegisterReference(&pTargetEntity);
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK || CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        CLEAR_REFERENCE(pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
    }

    if (pAttachedEntity)
    {
        CLEAN_UP_REFERENCE(pAttachedEntity, &pAttachedEntity);
        pAttachedEntity = NULL;
    }

    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;

    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
    m_bStartInterScript = true;
    m_fAvoidTheGeometryProbsTimer = 0.0f;
}

void CCamera::RestoreWithJumpCut()
{
    m_bRestoreByJumpCut = true;
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;
    m_iTypeOfSwitch = TRANS_JUMP_CUT;
    WhoIsInControlOfTheCamera = NO_ONE;
    m_bUseNearClipScript = false;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_bScriptParametersSetForInterPol = false;

    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;

    if (FindPlayerVehicle() == NULL)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        CLEAR_REFERENCE(pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        pTargetEntity->RegisterReference(&pTargetEntity);
    }
    else
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
        CLEAR_REFERENCE(pTargetEntity);
        pTargetEntity = FindPlayerVehicle();
        pTargetEntity->RegisterReference(&pTargetEntity);
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK || CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        CLEAR_REFERENCE(pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
    }

    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
}

void CCamera::SetCameraDirectlyBehindForFollowPed_CamOnAString()
{
    m_bCamDirectlyBehind = true;

    CPlayerPed* ThePlayer = FindPlayerPed();
    if (ThePlayer)
    {
        m_PedOrientForBehindOrInFront = CGeneral::GetATanOfXY(ThePlayer->GetMatrix().GetForward().x, ThePlayer->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCameraDirectlyInFrontForFollowPed_ForAPed_CamOnAString(CPed* pPed)
{
    if (pPed)
    {
        m_bLookingAtPlayer = false;

        TheCamera.pTargetEntity = pPed;
        CLEAR_REFERENCE(TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);
        TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity = pPed;
        REGISTER_REFERENCE(TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity, &TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);

        m_bCamDirectlyInFront = true;
        m_PedOrientForBehindOrInFront = CGeneral::GetATanOfXY(pPed->GetMatrix().GetForward().x, pPed->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCamPositionForFixedMode(const CVector& CamPosToGoTo, const CVector& UpOffsets)
{
    m_vecFixedModeSource = CamPosToGoTo;
    m_vecFixedModeUpOffSet = UpOffsets;

    m_bGarageFixedCamPositionSet = false;
}

void CCamera::SetFadeColour(uint8 RedFade, uint8 GreenFade, uint8 BlueFade)
{
    m_FadeTargetIsSplashScreen = false;
    if (RedFade == 2 && GreenFade == 2 && BlueFade == 2)
        m_FadeTargetIsSplashScreen = true;

    CDraw::FadeRed = RedFade;
    CDraw::FadeGreen = GreenFade;
    CDraw::FadeBlue = BlueFade;
}

void CCamera::SetMotionBlur(int Red, int Green, int Blue, int blur, int Type)
{
    m_BlurRed = Red;
    m_BlurGreen = Green;
    m_BlurBlue = Blue;
    m_BlurType = Type;
    m_motionBlur = blur;
}

void CCamera::SetMotionBlurAlpha(int blur)
{
    m_imotionBlurAddAlpha = blur;
}

void CCamera::SetNearClipScript(float NearClipValue)
{
    m_fNearClipScript = NearClipValue;
    m_bUseNearClipScript = true;
}

void CCamera::SetNewPlayerWeaponMode(int16 Mode, int16 MinZoom, int16 MaxZoom)
{
    PlayerWeaponMode.Mode = Mode;
    PlayerWeaponMode.MaxZoom = MaxZoom;
    PlayerWeaponMode.MinZoom = MinZoom;
    PlayerWeaponMode.Duration = 0.0f;
}

bool CCamera::Using1stPersonWeaponMode()
{
    if (PlayerWeaponMode.Mode == CCam::MODE_SNIPER || PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON || PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER ||
        PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS || PlayerWeaponMode.Mode == CCam::MODE_HELICANNON_1STPERSON || PlayerWeaponMode.Mode == CCam::MODE_CAMERA ||
        PlayerWeaponMode.Mode == CCam::MODE_AIMWEAPON_ATTACHED)
        return true;
    return false;
}

void CCamera::SetRwCamera(rw::Camera* pRwCamera)
{
    m_pRwCamera = pRwCamera;
    m_viewMatrix.Attach(&pRwCamera->viewMatrix, false);
}

void CCamera::SetParametersForScriptInterpolation(float PercentageInterToStopMoving, float PercentageInterToCatchUp, uint32 TimeForInterPolation)
{
    m_fScriptPercentageInterToStopMoving = PercentageInterToStopMoving / 100.0f;
    m_fScriptPercentageInterToCatchUp = PercentageInterToCatchUp / 100.0f;
    m_fScriptTimeForInterPolation = TimeForInterPolation;
    m_bScriptParametersSetForInterPol = true;
}

void CCamera::SetWideScreenOn()
{
    m_WideScreenOn = true;
    m_bWantsToSwitchWidescreenOff = false;
}

void CCamera::SetWideScreenOff()
{
    m_bWantsToSwitchWidescreenOff = m_WideScreenOn == true;
}

void CCamera::SetZoomValueFollowPedScript(int16 ZoomVal)
{
    // an if and else ifs, where Android's has a switch
    if (ZoomVal == SCRIPT_ZOOM_ONE)
        m_fPedZoomValueScript = 0.25f;
    else if (ZoomVal == SCRIPT_ZOOM_TWO)
        m_fPedZoomValueScript = 1.5f;
    else if (ZoomVal == SCRIPT_ZOOM_THREE)
        m_fPedZoomValueScript = 2.9f;

    m_bUseScriptZoomValuePed = true;
}

void CCamera::StartTransition(int16 Mode)
{
    int16 nOldMode = Cams[ActiveCam].Mode;

    m_bUseTransitionBeta = false;

    m_fFractionInterToStopMoving = 0.25f;
    m_fFractionInterToStopCatchUp = 0.75f;

    // make the ped face the way the camera was looking when leaving an aiming mode
    if (Cams[ActiveCam].Mode == CCam::MODE_SNIPER || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
        Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS || Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT || Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
        Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT)
    {
        if (pTargetEntity->GetIsTypePed())
        {
            float CamDirection;
            CamDirection = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) - HALFPI;
            ((CPed*)pTargetEntity)->m_fCurrentHeading = CamDirection;
            ((CPed*)pTargetEntity)->m_fDesiredHeading = CamDirection;
        }
    }

    Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
    CLEAR_REFERENCE(Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].CamTargetEntity = pTargetEntity;
    REGISTER_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
    Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
    Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;

    switch (Mode)
    {
        case CCam::MODE_SNIPER:
        case CCam::MODE_ROCKETLAUNCHER:
        case CCam::MODE_M16_1STPERSON:
        case CCam::MODE_SNIPER_RUNABOUT:
        case CCam::MODE_ROCKETLAUNCHER_RUNABOUT:
        case CCam::MODE_1STPERSON_RUNABOUT:
        case CCam::MODE_M16_1STPERSON_RUNABOUT:
        case CCam::MODE_FIGHT_CAM_RUNABOUT:
        case CCam::MODE_HELICANNON_1STPERSON:
        case CCam::MODE_CAMERA:
        case CCam::MODE_ROCKETLAUNCHER_HS:
        case CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS:
            if (FindPlayerVehicle())
                Cams[ActiveCam].Beta = CMaths::ATan2(FindPlayerVehicle()->GetMatrix().GetForward().x, FindPlayerVehicle()->GetMatrix().GetForward().y);
            else
                Cams[ActiveCam].Beta =
                    CMaths::ATan2(CWorld::Players[CWorld::PlayerInFocus].pPed->GetMatrix().GetForward().x, CWorld::Players[CWorld::PlayerInFocus].pPed->GetMatrix().GetForward().y);
            Cams[ActiveCam].Alpha = 0.0f;
            break;
        case CCam::MODE_FOLLOWPED:
        {
            float CamOffsetForHack = 55.0f * PI / 180.0f;

            if (m_bJustCameOutOfGarage)
            {
                Cams[ActiveCam].Beta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) + PI;
                Cams[ActiveCam].m_fTransitionBeta = 0.0f;
            }

            if (m_bTargetJustCameOffTrain)
                m_bCamDirectlyInFront = true;

            if (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING)
            {
                m_bUseTransitionBeta = true;
                bool MatrixWouldCauseCrash = false;
                if (!MatrixWouldCauseCrash)
                {
                    float TargetOrientation = 0.0f;
                    float TempBeta = 0.0f;
                    TempBeta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);
                    TargetOrientation = TempBeta;
                    float CamDiff = TempBeta - TargetOrientation;
                    while (CamDiff > PI)
                        CamDiff -= TWOPI;
                    while (CamDiff < -PI)
                        CamDiff += TWOPI;
                    if (CMaths::Abs(CamDiff) > HALFPI)
                        Cams[ActiveCam].m_fTransitionBeta = TempBeta + CamOffsetForHack;
                    else
                        Cams[ActiveCam].m_fTransitionBeta = TempBeta + (PI + CamOffsetForHack);
                }
            }
            break;
        }
        case CCam::MODE_BEHINDCAR:
            Cams[ActiveCam].BetaSpeed = 0.0f;
            break;
        case CCam::MODE_BEHINDBOAT:
            Cams[ActiveCam].BetaSpeed = 0.0f;
            break;
        case CCam::MODE_CAM_ON_A_STRING:
        {
            if (m_bLookingAtPlayer == true && !m_bJustCameOutOfGarage)
            {
                m_bUseTransitionBeta = true;
                bool FixedModeSpecialCaseActive = false;
                if (Cams[ActiveCam].Mode == CCam::MODE_FIXED)
                    FixedModeSpecialCaseActive = true;
                float CurrentCamBeta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);
                if (FixedModeSpecialCaseActive)
                    Cams[ActiveCam].m_fTransitionBeta = CurrentCamBeta;
                else
                    Cams[ActiveCam].m_fTransitionBeta = CurrentCamBeta;
            }
            break;
        }
        case CCam::MODE_PED_DEAD_BABY:
            Cams[ActiveCam].Alpha = 15.0f * PI / 180.0f;
            break;
    }

    float fTempBeta = Cams[ActiveCam].Beta;
    if ((Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED && Mode == CCam::MODE_CAM_ON_A_STRING) ||
        (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING && Mode == CCam::MODE_FOLLOWPED))
    {
        Cams[ActiveCam].Mode = Mode;
    }
    else
    {
        Cams[ActiveCam].Init();
        Cams[ActiveCam].Mode = Mode;
        Cams[ActiveCam].Beta = fTempBeta;
    }

    m_uiTransitionDuration = 1350;

    bool bGoingFromSyphonToPed = false;
    if (Mode == CCam::MODE_SYPHON && nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT)
    {
        m_uiTransitionDuration = 1800;
    }
    else if (Mode == CCam::MODE_CAM_ON_A_STRING && (nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT || nOldMode == CCam::MODE_FOLLOWPED || nOldMode == CCam::MODE_SYPHON ||
                                                    nOldMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON || nOldMode == CCam::MODE_AIMWEAPON))
    {
        m_fFractionInterToStopMoving = 0.1f;
        m_fFractionInterToStopCatchUp = 0.9f;
        m_uiTransitionDuration = 750;
    }
    else if (nOldMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
    {
        static const float fTestFixedSyphonPedMoving = 0.2f;
        static const float fTestFixedSyphonPedCatchUp = 0.8f;
        static const uint32 fTestFixedSyphonPedDuration = 1000;

        m_fFractionInterToStopMoving = fTestFixedSyphonPedMoving;
        m_fFractionInterToStopCatchUp = fTestFixedSyphonPedCatchUp;
        m_uiTransitionDuration = fTestFixedSyphonPedDuration;
    }
    else if (nOldMode == CCam::MODE_FIXED)
    {
        m_fFractionInterToStopMoving = 0.05f;
        m_fFractionInterToStopCatchUp = 0.95f;
    }
    else if (m_bPlayerWasOnBike && Mode == CCam::MODE_FOLLOWPED && nOldMode == CCam::MODE_CAM_ON_A_STRING)
    {
        m_uiTransitionDuration = 800;
        m_fFractionInterToStopMoving = 0.02f;
        m_fFractionInterToStopCatchUp = 0.98f;
    }
    else if ((Mode == CCam::MODE_CAM_ON_A_STRING || Mode == CCam::MODE_BEHINDBOAT) &&
             (nOldMode == CCam::MODE_SNIPER_RUNABOUT || nOldMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT || nOldMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
              nOldMode == CCam::MODE_1STPERSON_RUNABOUT || nOldMode == CCam::MODE_M16_1STPERSON_RUNABOUT || nOldMode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
              nOldMode == CCam::MODE_CAMERA))
    {
        m_fFractionInterToStopMoving = 0.0f;
        m_fFractionInterToStopCatchUp = 1.0f;
        m_uiTransitionDuration = 1;
    }
    else if (Mode == CCam::MODE_AIMWEAPON)
    {
        static const float fTestSyphonPedMoving = 0.0f;
        static const float fTestSyphonPedCatchUp = 1.0f;
        static const uint32 fTestSyphonPedDuration = 400;

        m_fFractionInterToStopMoving = fTestSyphonPedMoving;
        m_fFractionInterToStopCatchUp = fTestSyphonPedCatchUp;
        m_uiTransitionDuration = fTestSyphonPedDuration;
        bGoingFromSyphonToPed = true;
    }
    else if ((Mode == CCam::MODE_FOLLOWPED || Mode == CCam::MODE_SYPHON_CRIM_IN_FRONT || Mode == CCam::MODE_SYPHON || Mode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON) &&
             (nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT || nOldMode == CCam::MODE_FOLLOWPED || nOldMode == CCam::MODE_SYPHON || nOldMode == CCam::MODE_AIMWEAPON))
    {
        m_fFractionInterToStopMoving = 0.1f;
        m_fFractionInterToStopCatchUp = 0.9f;
        m_uiTransitionDuration = 350;
        bGoingFromSyphonToPed = true;
    }
    else
    {
        m_uiTransitionDuration = 1350;
    }

    m_uiTransitionState = 1;
    m_uiTimeTransitionStart = CTimer::GetTimeInMilliseconds();

    if (m_vecDoingSpecialInterPolation)
    {
        m_cvecStartingSourceForInterPol = SourceDuringInter;
        m_cvecStartingTargetForInterPol = TargetDuringInter;
        m_cvecStartingUpForInterPol = UpDuringInter;
    }
    else
    {
        m_cvecStartingSourceForInterPol = Cams[ActiveCam].Source;
        m_cvecStartingTargetForInterPol = Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter;
        m_cvecStartingUpForInterPol = Cams[ActiveCam].Up;
    }

    Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;
    Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
    Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
    Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
    Cams[ActiveCam].Mode = Mode;
    CLEAR_REFERENCE(Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].CamTargetEntity = pTargetEntity;
    REGISTER_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    m_uiTransitionState = 1;
    m_uiTimeTransitionStart = CTimer::GetTimeInMilliseconds();
    m_fStartingFOVForInterPol = Cams[ActiveCam].FOV;
    m_cvecSourceSpeedAtStartInter = Cams[ActiveCam].m_cvecSourceSpeedOverOneFrame;
    m_cvecTargetSpeedAtStartInter = Cams[ActiveCam].m_cvecTargetSpeedOverOneFrame;
    m_cvecUpSpeedAtStartInter = Cams[ActiveCam].m_cvecUpOverOneFrame;
    m_fFOVSpeedAtStartInter = Cams[ActiveCam].m_fFovSpeedOverOneFrame;

    if (!m_bLookingAtPlayer)
    {
        if (m_bScriptParametersSetForInterPol == true)
        {
            m_fFractionInterToStopMoving = m_fScriptPercentageInterToStopMoving;
            m_fFractionInterToStopCatchUp = m_fScriptPercentageInterToCatchUp;
            m_uiTransitionDuration = m_fScriptTimeForInterPolation;
        }
        m_uiTransitionDurationTargetCoors = m_uiTransitionDuration;
        m_fFractionInterToStopMovingTarget = m_fFractionInterToStopMoving;
        m_fFractionInterToStopCatchUpTarget = m_fFractionInterToStopCatchUp;
    }
    else
    {
        m_uiTransitionDurationTargetCoors = bGoingFromSyphonToPed ? 350 : 600;
        m_fFractionInterToStopMovingTarget = 0.0f;
        m_fFractionInterToStopCatchUpTarget = 1.0f;
    }
}

void CCamera::StartTransitionWhenNotFinishedInter(int16 Mode)
{
    m_vecDoingSpecialInterPolation = true;
    StartTransition(Mode);
}

void CCamera::StoreValuesDuringInterPol(CVector& TheSource, CVector& TheTarget, CVector& TheUp, float& TheFOV)
{
    SourceDuringInter = TheSource;
    TargetDuringInter = TheTarget;
    UpDuringInter = TheUp;
    FOVDuringInter = TheFOV;

    CVector VecForBetaAlpha = TheSource - TargetDuringInter;
    float DistOnGround = CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
    m_fBetaDuringInterPol = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);
    m_fAlphaDuringInterPol = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);
}

void CCamera::UpdateSoundDistances()
{
    ZoneScopedN("CCamera::UpdateSoundDistances");
    CVector ScanStart, TempVec;
    CColPoint TestColPoint;
    CEntity* TestEntity;
    float Inter;
    static uint32 LastScanTime;

    if ((Cams[ActiveCam].Mode == CCam::MODE_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_SNIPER || Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
         Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT || Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT || Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
         Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS) &&
        pTargetEntity->GetIsTypePed())
        ScanStart = GetPosition() + m_cameraMatrix.GetForward() * 0.5f;
    else
        ScanStart = GetPosition() + m_cameraMatrix.GetForward() * 5.0f;

    // a scan every 400 ms (12 frames at 30 fps), blended in over the next 200 ms
    uint32 Now = CTimer::GetTimeInMilliseconds();
    if (Now - LastScanTime >= 400)
    {
        LastScanTime = Now;
        SoundDistUpAsReadOld = SoundDistUpAsRead;
        if (CWorld::ProcessVerticalLine(ScanStart, ScanStart.z + 20.0f, TestColPoint, TestEntity, true, false, false, false, true, false, NULL))
            SoundDistUpAsRead = TestColPoint.GetPosition().z - ScanStart.z;
        else
            SoundDistUpAsRead = 20.0f;
    }

    Inter = CMaths::Min(1.0f, (Now - LastScanTime + 1000.0f / 30.0f) / 200.0f);
    SoundDistUp = SoundDistUpAsRead * Inter + SoundDistUpAsReadOld * (1.0f - Inter);
}

void CCamera::UpdateTargetEntity()
{
    bool InObbeCamCanGoIntoUpdateLoop = false;
    bool PedInMidWayGettingIntoCarState = false;

    m_bPlayerWasOnBike = false;
    if (pTargetEntity)
    {
        if (pTargetEntity->GetIsTypeVehicle())
        {
            static const float USE_BIKE_TRANSITION_SPEED = 0.3f;
            if (((CVehicle*)pTargetEntity)->m_vecMoveSpeed.MagnitudeSqr() > USE_BIKE_TRANSITION_SPEED)
                m_bPlayerWasOnBike = true;
        }
    }

    if (WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
    {
        InObbeCamCanGoIntoUpdateLoop = true;
        if (m_iModeObbeCamIsInForCar == MOVIECAM8 || m_iModeObbeCamIsInForCar == MOVIECAM7)
        {
            InObbeCamCanGoIntoUpdateLoop = false;

            if (FindPlayerVehicle() == NULL)
            {
                CLEAR_REFERENCE(pTargetEntity);
                pTargetEntity = FindPlayerPed();
                REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
            }
        }
    }

    if (((m_bLookingAtPlayer == true || InObbeCamCanGoIntoUpdateLoop) && m_uiTransitionState == 0) || pTargetEntity == NULL || m_bTargetJustBeenOnTrain == true)
    {
        if (FindPlayerVehicle() == NULL || (FindPlayerPed()->GetPedIntelligence()->GetTaskActiveSimplest() &&
                                            FindPlayerPed()->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
        {
            CLEAR_REFERENCE(pTargetEntity);
            pTargetEntity = FindPlayerPed();
            REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);

            if (FindPlayerPed()->GetPedState() == PED_ENTER_CAR || FindPlayerPed()->GetPedState() == PED_CARJACK || FindPlayerPed()->GetPedState() == PED_OPEN_DOOR)
            {
                PedInMidWayGettingIntoCarState = true;
            }
            if (!PedInMidWayGettingIntoCarState && pTargetEntity != Cams[ActiveCam].CamTargetEntity)
            {
                if (Cams[ActiveCam].CamTargetEntity)
                    CLEAN_UP_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
                Cams[ActiveCam].CamTargetEntity = pTargetEntity;
                REGISTER_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
            }
        }
        else
        {
            CLEAR_REFERENCE(pTargetEntity);
            pTargetEntity = FindPlayerVehicle();
            REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
        }

        bool bTargetCarIsLocked = true;
        if (CWorld::Players[CWorld::PlayerInFocus].pPed)
        {
            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle)
            {
                if (FindPlayerPed()->m_pMyVehicle->CanPedOpenLocks(FindPlayerPed()))
                    bTargetCarIsLocked = false;
            }
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR && bTargetCarIsLocked == false && !PedInMidWayGettingIntoCarState &&
            m_nCarZoom != ZOOM_ZERO)
        {
            CLEAR_REFERENCE(pTargetEntity);
            pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle == NULL)
                pTargetEntity = FindPlayerPed();
            REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
        }

        if ((CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK || CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR) &&
            bTargetCarIsLocked == false)
        {
            if (!PedInMidWayGettingIntoCarState && m_nCarZoom != ZOOM_ZERO)
            {
                CLEAR_REFERENCE(pTargetEntity);
                pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
                REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
            }

            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle == NULL)
            {
                CLEAR_REFERENCE(pTargetEntity);
                pTargetEntity = FindPlayerPed();
                REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
            }
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
        {
            CLEAR_REFERENCE(pTargetEntity);
            pTargetEntity = FindPlayerPed();
            REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_DRAGGED_FROM_CAR)
        {
            CLEAR_REFERENCE(pTargetEntity);
            pTargetEntity = FindPlayerPed();
            REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
        }
    }
}

void CCamera::TakeControl(CEntity* NewTarget, int16 CamMode, int16 CamSwitchStyle, int WhoIsTakingControl)
{
    bool SafeToTakeControl = true;

    if (WhoIsTakingControl == OBBE_CAM_CONTROL)
    {
        if (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
            SafeToTakeControl = false;
    }

    if (m_bForceCinemaCam)
        SafeToTakeControl = true;

    if (!SafeToTakeControl)
        return;

    WhoIsInControlOfTheCamera = WhoIsTakingControl;
    if (NewTarget == NULL)
    {
        if (FindPlayerVehicle())
            NewTarget = FindPlayerVehicle();
        else
            NewTarget = CWorld::Players[CWorld::PlayerInFocus].pPed;
    }
    else if (CamMode == CCam::MODE_NONE)
    {
        if (pTargetEntity->GetIsTypePed())
            CamMode = CCam::MODE_FOLLOWPED;
        else if (pTargetEntity->GetIsTypeVehicle())
            CamMode = CCam::MODE_CAM_ON_A_STRING;
    }

    m_bLookingAtVector = false;

    CLEAR_REFERENCE(pTargetEntity);
    pTargetEntity = NewTarget;
    REGISTER_REFERENCE(NewTarget, &pTargetEntity);
    m_iModeToGoTo = CamMode;
    m_iTypeOfSwitch = CamSwitchStyle;
    m_bLookingAtPlayer = false;
    m_bStartInterScript = true;
    {
    }
}

void CCamera::TakeControlNoEntity(const CVector& TargetCoors, int16 CamSwitchStyle, int WhoIsTakingControl)
{
    bool SafeToTakeControl = true;

    if (WhoIsTakingControl == OBBE_CAM_CONTROL)
    {
        if (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
            SafeToTakeControl = false;
    }

    if (SafeToTakeControl)
    {
        WhoIsInControlOfTheCamera = WhoIsTakingControl;
        m_bLookingAtVector = true;
        m_iModeToGoTo = CCam::MODE_FIXED;
        m_bLookingAtPlayer = false;
        m_vecFixedModeVector = TargetCoors;
        m_iTypeOfSwitch = CamSwitchStyle;
        m_bStartInterScript = true;
    }
}

void CCamera::TakeControlAttachToEntity(CEntity* NewTarget, CEntity* AttachEntity, CVector& vecOffset, CVector& vecLookAt, float fTilt, int16 CamSwitchStyle,
                                        int WhoIsTakingControl)
{
    if (WhoIsTakingControl == OBBE_CAM_CONTROL && WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
        return;

    WhoIsInControlOfTheCamera = WhoIsTakingControl;

    if (AttachEntity == NULL)
    {
        if (FindPlayerVehicle())
            AttachEntity = FindPlayerVehicle();
        else
            AttachEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
    }

    if (NewTarget)
    {
        CLEAR_REFERENCE(pTargetEntity);
        pTargetEntity = NewTarget;
        REGISTER_REFERENCE(NewTarget, &pTargetEntity);
        m_bLookingAtVector = false;
    }
    else
    {
        m_bLookingAtVector = true;
        m_vecAttachedCamLookAt = vecLookAt != vecOffset ? vecLookAt : CVector(0.0f, 0.0f, 0.0f);
    }

    m_vecAttachedCamOffset = vecOffset != CVector(0.0f, 0.0f, 0.0f) ? vecOffset : CVector(0.0f, 0.0f, 2.0f);
    m_fAttachedCamAngle = fTilt;
    CLEAR_REFERENCE(pAttachedEntity);
    pAttachedEntity = AttachEntity;
    REGISTER_REFERENCE(AttachEntity, &pAttachedEntity);
    m_iModeToGoTo = CCam::MODE_ATTACHCAM;
    m_iTypeOfSwitch = CamSwitchStyle;
    m_bLookingAtPlayer = false;
    m_bStartInterScript = true;
}

void CCam::Process_AttachedCam()
{
    // entity can be streamed out while attached, keep the last view
    if (!TheCamera.pAttachedEntity || (!TheCamera.m_bLookingAtVector && !TheCamera.pTargetEntity))
        return;

    FOV = DEFAULT_FOV;
    float tiltAngle = DEGTORAD(TheCamera.m_fAttachedCamAngle);

    Source = Multiply3x3(TheCamera.pAttachedEntity->GetMatrix(), TheCamera.m_vecAttachedCamOffset);
    Source += TheCamera.pAttachedEntity->GetPosition();

    if (TheCamera.m_bLookingAtVector)
    {
        Front = Multiply3x3(TheCamera.pAttachedEntity->GetMatrix(), TheCamera.m_vecAttachedCamLookAt);
        Front += TheCamera.pAttachedEntity->GetPosition();
        Front -= Source;
    }
    else
        Front = TheCamera.pTargetEntity->GetPosition() - Source;

    Front.Normalise();

    CVector TempUp(0.0f, 0.0f, 1.0f);
    CVector TempRight = CrossProduct(Front, TempUp);
    TempRight.Normalise();
    TempUp = CrossProduct(TempRight, Front);
    TempUp.Normalise();

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL) && Source.z < fCamWaterLevel - 0.3f)
    {
        float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() + CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                             CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
        if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
        {
            fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
            TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag, CTimeCycle::GetWaterGreen() * fWaterColourMag, CTimeCycle::GetWaterBlue() * fWaterColourMag,
                                    BOAT_UNDERWATER_CAM_BLUR, 2);
        }
        else
            TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(), CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
    }

    Up = TempUp * CMaths::Cos(tiltAngle) + TempRight * CMaths::Sin(tiltAngle);

    CWorld::pIgnoreEntity = NULL;
}

void CCamera::UpdateAimingCoors(const CVector& NewAimingCoors)
{
    m_cvecAimingTargetCoors = NewAimingCoors;
}

void CCam::DoCamBump(float fBumpHorz, float fBumpVert)
{
    m_fCamBumpedHorz = fBumpHorz;
    m_fCamBumpedVert = fBumpVert;
    m_nCamBumpedTime = CTimer::GetTimeInMilliseconds();
}

void CCamera::SetCamCollisionVarDataSet(int32 id)
{
    if (id == gCurCamColVars)
        return;

    gCurDistForCam = 1.0f;
    gCurCamColVars = id;
    gpCamColVars = &gCamColVars[id];
}

bool CCamera::ConeCastCollisionResolve(CVector* pPos, CVector* pLookAt, CVector* pDest, float rad, float minDist, float* pDist)
{
    if (*pPos == *pLookAt)
        return false;

    CColSphere lookAt;
    lookAt.Set(rad, *pLookAt, 0, 0, 255);

    CColSphere cam;
    cam.Set(rad, *pPos, 0, 0, 255);

    bool bCollided = CCollision::CameraConeCastVsWorldCollision(&lookAt, &cam, pDist, minDist);

    if (bCollided)
    {
        CVector d = *pPos - *pLookAt;
        *pDest = *pLookAt + *pDist * d;
    }
    else
    {
        *pDest = *pPos;
        *pDist = 1.0f;
    }

    return bCollided;
}

void CCamera::SetColVarsAimWeapon(int32 nAimType)
{
    switch (nAimType)
    {
        case AIMWEAPON_ONFOOT:
            SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_ONFOOT);
            break;
        case AIMWEAPON_ONBIKE:
            SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_ONBIKE);
            break;
        case AIMWEAPON_INCAR:
            SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_INCAR);
            break;
        case AIMWEAPON_MELEE:
            SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_MELEE);
            break;
    }
}

void CCamera::SetColVarsPed(int32 nType, int32 nPedZoom)
{
    // zooms ZOOM_ONE..ZOOM_THREE pick each set's near, medium and far range
    switch (nType)
    {
        case FOLLOW_PED_OUTSIDE:
            SetCamCollisionVarDataSet(nPedZoom + CAM_COL_VARS_PLAYER_OUTSIDE_NEAR_RANGE - ZOOM_ONE);
            break;
        case FOLLOW_PED_INSIDE:
            SetCamCollisionVarDataSet(nPedZoom + CAM_COL_VARS_PLAYER_INSIDE_NEAR_RANGE - ZOOM_ONE);
            break;
    }
}

void CCamera::SetColVarsVehicle(int32 nType, int32 nCarZoom)
{
    // zooms ZOOM_ONE..ZOOM_THREE pick each set's near, medium and far range; boats use the cars' sets
    switch (nType)
    {
        case FOLLOW_CAR_INCAR:
        case FOLLOW_CAR_INBOAT:
            SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE - ZOOM_ONE);
            break;
        case FOLLOW_CAR_ONBIKE:
            SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_BIKE_NEAR_RANGE - ZOOM_ONE);
            break;
        case FOLLOW_CAR_INHELI:
            SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_HELI_NEAR_RANGE - ZOOM_ONE);
            break;
        case FOLLOW_CAR_INPLANE:
            SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_PLANE_NEAR_RANGE - ZOOM_ONE);
            break;
        case FOLLOW_CAR_RCCAR:
            SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_RCCAR_NEAR_RANGE - ZOOM_ONE);
            break;
        case FOLLOW_CAR_RCHELI:
            SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_RCHELI_NEAR_RANGE - ZOOM_ONE);
            break;
    }
}

void CCamera::CameraGenericModeSpecialCases(CPed* pPed)
{
    m_numExtrasEntitysToIgnore = 0;

    if (pPed == NULL)
        return;

    CTaskSimpleHoldEntity* pTaskHold = pPed->GetPedIntelligence()->GetTaskHold(false);
    if (pTaskHold)
    {
        CEntity* pEnt = pTaskHold->GetEntityBeingHeld();
        if (pEnt)
        {
            m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pEnt;
        }
    }
}

void CCamera::CameraPedModeSpecialCases(CPed* pPed)
{
    CCollision::bCamCollideWithVehicles = true;
    CCollision::bCamCollideWithObjects = true;
    CCollision::bCamCollideWithPeds = true;
}

void CCamera::CameraPedAimModeSpecialCases(CPed* pPed)
{
    CCollision::bCamCollideWithVehicles = true;
    CCollision::bCamCollideWithObjects = true;
    CCollision::bCamCollideWithPeds = true;

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pPed->m_pMyVehicle;
    }
}

void CCamera::CameraVehicleModeSpecialCases(CVehicle* pVehicle)
{
    static const float SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES = 0.2f;

    CCollision::bCamCollideWithObjects = false;
    float speedSqr = pVehicle->m_vecMoveSpeed.MagnitudeSqr();

    if (speedSqr > SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES * SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES)
    {
        CCollision::relVelCamCollisionVehiclesSqr = 1.0f * 1.0f;
        CCollision::bCamCollideWithVehicles = true;
        CCollision::bCamCollideWithPeds = false;
        CCollision::bCamCollideWithObjects = false;
    }
    else
    {
        CCollision::relVelCamCollisionVehiclesSqr = 0.1f * 0.1f;
        CCollision::bCamCollideWithVehicles = true;
        CCollision::bCamCollideWithPeds = true;
        CCollision::bCamCollideWithObjects = true;
    }

    CEntity* pTrailer = pVehicle->m_pVehicleBeingTowed;
    if (pTrailer)
    {
        m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pTrailer;
    }
}

bool CCamera::IsExtraEntityToIgnore(CEntity* pEntity)
{
    for (int32 i = 0; i < m_numExtrasEntitysToIgnore; i++)
    {
        if (m_pExtrasEntitysToIgnore[i] == pEntity)
            return true;
    }

    return false;
}

bool CCamera::ConsiderPedAsDucking(CPed* pPed)
{
    CTaskSimpleDuck* pTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
    return pTask && pPed->m_nPedFlags.bIsDucking && !pTask->GetIsAborting();
}

void CCamera::ResetDuckingSystem(CPed* pPed)
{
    m_duckZMod = 0.0f;
    m_duckZMod_Aim = 0.0f;

    if (pPed && ConsiderPedAsDucking(pPed))
    {
        float speedSqr = pPed->GetMoveSpeed().MagnitudeSqr();
        // both arms store the same value
        {
            bool bPedIsMoving = speedSqr > 0.001f * 0.001f;

            if (bPedIsMoving)
                m_duckZMod = gDuckBugFixMed - 0.5f;
            else
                m_duckZMod = gDuckBugFixLo - 1.0f;
        }
        {
            bool bPedIsMoving = speedSqr > 0.001f * 0.001f;

            if (bPedIsMoving)
                m_duckZMod_Aim = -0.35f;
            else
                m_duckZMod_Aim = -0.35f;
        }
    }
}

void CCamera::HandleCameraMotionForDucking(CPed* pPed, CVector* pSource, CVector* pTarget, bool bIsLookingBehind)
{
    float duckZModTo = 0.0f;

    if (ConsiderPedAsDucking(pPed))
    {
        bool bPedIsMoving = pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f * 0.001f;

        if (bPedIsMoving)
            duckZModTo = gDuckBugFixMed - 0.5f;
        else
            duckZModTo = gDuckBugFixLo - 1.0f;
    }

    float speed = 0.1f * CTimer::GetTimeStep();
    float delta = duckZModTo - m_duckZMod;

    if (!bIsLookingBehind)
        m_duckZMod += delta * speed;

    if (pSource)
        pSource->z += m_duckZMod;

    if (pTarget)
        pTarget->z += m_duckZMod;
}

void CCamera::HandleCameraMotionForDuckingDuringAim(CPed* pPed, CVector* pSource, CVector* pTarget, bool bIsLookingBehind)
{
    float duckZModTo = 0.0f;

    if (ConsiderPedAsDucking(pPed))
    {
        // both arms are the same
        bool bPedIsMoving = pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f * 0.001f;

        if (bPedIsMoving)
            duckZModTo = -0.35f;
        else
            duckZModTo = -0.35f;
    }

    float speed = 0.13f * CTimer::GetTimeStep();
    float delta = duckZModTo - m_duckZMod_Aim;

    if (!bIsLookingBehind)
        m_duckZMod_Aim += delta * speed;

    if (pSource)
        pSource->z += m_duckZMod_Aim;

    if (pTarget)
        pTarget->z += m_duckZMod_Aim;
}

void CCamera::VectorMoveLinear(CVector* pTo, CVector* pFrom, float time, bool bSetSmoothEnds)
{
    m_vectorMoveStartTime = CTimer::GetTimeInMilliseconds();
    m_vectorMoveEndTime = m_vectorMoveStartTime + time;
    m_vectorMoveFrom = *pFrom;
    m_vectorMoveTo = *pTo;
    m_bVectorMoveSmoothEnds = bSetSmoothEnds;
}

void CCamera::VectorTrackLinear(CVector* pTo, CVector* pFrom, float time, bool bSetSmoothEnds)
{
    m_vectorTrackStartTime = CTimer::GetTimeInMilliseconds();
    m_vectorTrackEndTime = m_vectorTrackStartTime + time;
    m_vectorTrackFrom = *pFrom;
    m_vectorTrackTo = *pTo;
    m_bVectorTrackSmoothEnds = bSetSmoothEnds;
}

void CCamera::LerpFOV(float from, float to, float time, bool bSetSmoothEnds)
{
    m_FOVLerpStartTime = CTimer::GetTimeInMilliseconds();
    m_FOVLerpEndTime = m_FOVLerpStartTime + time;
    m_FOVLerpStart = from;
    m_FOVLerpEnd = to;
    m_bFOVLerpSmoothEnds = bSetSmoothEnds;
}

void CCamera::InitialiseScriptableComponents()
{
    m_vectorTrackStartTime = -1.0f;
    m_vectorTrackEndTime = -1.0f;

    m_shakeStartTime = -1.0f;
    m_shakeEndTime = -1.0f;

    m_FOVLerpEndTime = -1.0f;
    m_FOVLerpStartTime = -1.0f;
    m_FOVLerpStart = 0.0f;
    m_FOVLerpEnd = 0.0f;

    m_bVectorTrackSmoothEnds = true;
    m_bFOVLerpSmoothEnds = true;
    m_bVectorMoveSmoothEnds = true;

    m_vectorMoveStartTime = -1.0f;
    m_vectorMoveEndTime = -1.0f;

    m_bPersistFOV = false;
    m_bPersistCamPos = false;
    m_bPersistCamLookAt = false;

    m_bVectorTrackScript = false;
    m_bVectorMoveScript = false;
    m_bFOVScript = false;
}

void CCamera::ProcessVectorTrackLinear()
{
    double curTime = CTimer::GetTimeInMilliseconds();
    if (curTime <= m_vectorTrackEndTime)
    {
        float t = (curTime - m_vectorTrackStartTime) / (m_vectorTrackEndTime - m_vectorTrackStartTime);
        ProcessVectorTrackLinear(t);
    }
    else if (m_bPersistCamLookAt)
    {
        // the last frame before the end stopped short of it
        if (m_vectorTrackEndTime > 0.0)
            ProcessVectorTrackLinear(1.0f);
        else
            m_bVectorTrackScript = true;
    }
}

void CCamera::ProcessVectorTrackLinear(float t)
{
    m_bVectorTrackScript = true;

    if (m_bVectorTrackSmoothEnds)
    {
        m_VectorTrackScript.x = UNK_MACRO_51B850(m_vectorTrackFrom.x, m_vectorTrackTo.x, t);
        m_VectorTrackScript.y = UNK_MACRO_51B850(m_vectorTrackFrom.y, m_vectorTrackTo.y, t);
        m_VectorTrackScript.z = UNK_MACRO_51B850(m_vectorTrackFrom.z, m_vectorTrackTo.z, t);
    }
    else
    {
        m_VectorTrackScript.x = UNK_MACRO_51A740(m_vectorTrackFrom.x, m_vectorTrackTo.x, t);
        m_VectorTrackScript.y = UNK_MACRO_51A740(m_vectorTrackFrom.y, m_vectorTrackTo.y, t);
        m_VectorTrackScript.z = UNK_MACRO_51A740(m_vectorTrackFrom.z, m_vectorTrackTo.z, t);
    }
}

void CCamera::ProcessVectorMoveLinear()
{
    double curTime = CTimer::GetTimeInMilliseconds();
    if (curTime <= m_vectorMoveEndTime)
    {
        float t = (curTime - m_vectorMoveStartTime) / (m_vectorMoveEndTime - m_vectorMoveStartTime);
        ProcessVectorMoveLinear(t);
    }
    else if (m_bPersistCamPos)
    {
        // the last frame before the end stopped short of it
        if (m_vectorMoveEndTime > 0.0)
            ProcessVectorMoveLinear(1.0f);
        else
            m_bVectorMoveScript = true;
    }
}

void CCamera::ProcessVectorMoveLinear(float t)
{
    m_bVectorMoveScript = true;

    if (m_bVectorMoveSmoothEnds)
    {
        m_VectorMoveScript.x = UNK_MACRO_51B850(m_vectorMoveFrom.x, m_vectorMoveTo.x, t);
        m_VectorMoveScript.y = UNK_MACRO_51B850(m_vectorMoveFrom.y, m_vectorMoveTo.y, t);
        m_VectorMoveScript.z = UNK_MACRO_51B850(m_vectorMoveFrom.z, m_vectorMoveTo.z, t);
    }
    else
    {
        m_VectorMoveScript.x = UNK_MACRO_51A740(m_vectorMoveFrom.x, m_vectorMoveTo.x, t);
        m_VectorMoveScript.y = UNK_MACRO_51A740(m_vectorMoveFrom.y, m_vectorMoveTo.y, t);
        m_VectorMoveScript.z = UNK_MACRO_51A740(m_vectorMoveFrom.z, m_vectorMoveTo.z, t);
    }
}

void CCamera::ProcessShake()
{
    double curTime = CTimer::GetTimeInMilliseconds();
    if (curTime <= m_shakeEndTime)
    {
        float t = (curTime - m_shakeStartTime) / (m_shakeEndTime - m_shakeStartTime);
        ProcessShake(t);
    }
}

void CCamera::ProcessFOVLerp()
{
    double curTime = CTimer::GetTimeInMilliseconds();
    if (curTime <= m_FOVLerpEndTime)
    {
        float t = (curTime - m_FOVLerpStartTime) / (m_FOVLerpEndTime - m_FOVLerpStartTime);
        ProcessFOVLerp(t);
    }
    else if (m_bPersistFOV)
    {
        m_bFOVScript = true;
    }
}

void CCamera::ProcessShake(float time)
{
    CCam* pCam = &Cams[ActiveCam];

    // the shakers' settings, set up once
    static bool gInitShakeCams = false;
    if (!gInitShakeCams)
    {
        gInitShakeCams = true;
        gHandShaker[1].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[1].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[1].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[1].scaleReactionMin = 0.3f;
        gHandShaker[1].scaleReactionMax = 1.0f;
        gHandShaker[1].twitchFreq = 15;
        gHandShaker[1].twitchVel = 0.001f;

        gHandShaker[2].lim = CVector(0.02f, 0.02f, 0.04f);
        gHandShaker[2].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[2].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[2].scaleReactionMin = 0.3f;
        gHandShaker[2].scaleReactionMax = 1.0f;
        gHandShaker[2].twitchFreq = 20;
        gHandShaker[2].twitchVel = 0.001f;

        gHandShaker[3].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[3].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[3].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[3].scaleReactionMin = 0.3f;
        gHandShaker[3].scaleReactionMax = 1.0f;
        gHandShaker[3].twitchFreq = 10;
        gHandShaker[3].twitchVel = 0.0005f;

        gHandShaker[4].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[4].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[4].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[4].scaleReactionMin = 0.3f;
        gHandShaker[4].scaleReactionMax = 1.0f;
        gHandShaker[4].twitchFreq = 20;
        gHandShaker[4].twitchVel = 0.002f;

        gHandShaker[5].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[5].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[5].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[5].scaleReactionMin = 0.3f;
        gHandShaker[5].scaleReactionMax = 1.0f;
        gHandShaker[5].twitchFreq = 2;
        gHandShaker[5].twitchVel = 0.003f;
    }

    CHandShaker* pS = &gHandShaker[m_CurShakeCam];
    pS->Process(m_DegreeHandShake);
    float roll = pS->ang.z * m_DegreeHandShake;
    CVector temp = Multiply3x3(pCam->Front, pS->resultMat);
    pCam->Front = temp;
    pCam->Front.Normalise();

    pCam->Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    CVector TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);

    if (pCam->Front.x == 0.0f && pCam->Front.y == 0.0f)
    {
        pCam->Front.x = 0.0001f;
        pCam->Front.y = 0.0001f;
    }

    TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);
}

void CCamera::ProcessFOVLerp(float t)
{
    m_bFOVScript = true;

    if (m_bFOVLerpSmoothEnds)
        m_MyFOV = UNK_MACRO_51B850(m_FOVLerpStart, m_FOVLerpEnd, t);
    else
        m_MyFOV = m_FOVLerpStart + t * (m_FOVLerpEnd - m_FOVLerpStart);
}

void CCamera::ProcessScriptedCommands()
{
    ProcessVectorMoveLinear();
    ProcessVectorTrackLinear();
    ProcessFOVLerp();
}

float CCamera::GetRoughDistanceToGround()
{
    float heightOfGround = CalculateGroundHeight(0);
    float heightOfCam = Cams[ActiveCam].Source.z;
    return heightOfCam - heightOfGround;
}

float GetNearestDistanceOfPedSphereToCameraNearClip(CPed* pPed)
{
    float nearestDist = 999999.0f;
    CPedModelInfo* pModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(pPed->GetModelIndex());
    pModelInfo->AnimatePedColModelSkinnedWorld((rw::Clump*)pPed->m_pRwObject);
    CColModel* pColModel = pModelInfo->GetHitColModel();
    CCollisionData* pColData = pColModel->GetCollisionData();

    CCam* pCam = &TheCamera.Cams[TheCamera.ActiveCam];

    float planeD = DotProduct(pCam->Front, pCam->Source);
    float nearClip = Scene.camera->nearPlane;
    for (int32 i = 0; i < NUM_PED_COL_SPHERES; i++)
    {
        CColSphere* pSphere = &pColData->m_pSphereArray[i];
        float pdtp = DotProduct(pSphere->m_vecCentre, pCam->Front) - planeD;
        pdtp -= pSphere->m_fRadius;
        pdtp -= nearClip;
        nearestDist = MIN(pdtp, nearestDist);
    }

    return nearestDist;
}

void CCamera::ImproveNearClip(CVehicle* pVehicle, CPed* pPed, CVector* pSource, CVector* pTarget)
{
    static const float gDistToImproveNonVerticalClip = 10.0f;
    static const float gNonVerticalNearClipTarget = 1.0f;

    static const float gFlyingVehicleNearClip = 5.0f;
    static const float gFlyingPedNearClip = 2.0f;
    static const float gScaleOfDistToVehicleClip = 0.1f;
    static const float gScaleOfDistToPedClip = 0.3f;
    static const float gIgnoreThisCollisionDist = 0.3f;
    static const float gDist2GroundHeightTrigger = 10.0f;

    // the camera is far enough from its target: no need for a close near clip
    float dist = (*pSource - *pTarget).Magnitude();
    if (dist > gDistToImproveNonVerticalClip)
    {
        float curClip = Scene.camera->nearPlane;
        float proposedClip = gCurDistForCam * gNonVerticalNearClipTarget;
        if (proposedClip > curClip)
        {
            Scene.camera->setNearPlane(proposedClip);
        }
    }

    if (pVehicle)
    {
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        {
            if (gCurDistForCam > gIgnoreThisCollisionDist)
            {
                float h = GetRoughDistanceToGround();
                if (h > gDist2GroundHeightTrigger)
                {
                    float curClip = Scene.camera->nearPlane;
                    float dist = (*pSource - *pTarget).Magnitude();
                    float proposedClip = gCurDistForCam * gFlyingVehicleNearClip;
                    float distToVehicleClip = dist * gScaleOfDistToVehicleClip;
                    proposedClip = CMaths::Min(distToVehicleClip, proposedClip);
                    if (proposedClip > curClip)
                        Scene.camera->setNearPlane(proposedClip);
                }
            }
            else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            {
                static const float gCloseHeliClip = 0.1f;
                Scene.camera->setNearPlane(gCloseHeliClip);
            }
        }
    }
    else if (pPed)
    {
        if (!pPed->GetIsStanding())
        {
            bool bIsParachuting = pPed->GetPedIntelligence()->GetUsingParachute();

            CTaskSimpleSwim* pSwimTask = pPed->GetPedIntelligence()->GetTaskSwim();
            if (pSwimTask)
            {
                bool bUnderWater = pSwimTask->m_nSwimState == SWIM_UNDERWATER;
                float waterZ = 0.0f;
                bool bWater = CWaterLevel::GetWaterLevel(pSource->x, pSource->y, pSource->z, &waterZ, false, NULL);
                float waterSurfaceDelta = waterZ - pSource->z;
                static const float gWaterSurfaceDeltaTolerance = 0.3f;
                static const float gSwimClipCloseToWater = 0.1f;
                static const float gSwimClipUnderWater = 0.1f;
                float absWaterDelta = CMaths::Abs(waterSurfaceDelta);
                bool bReallyCloseToWater = absWaterDelta < gWaterSurfaceDeltaTolerance;

                if (bWater && bReallyCloseToWater)
                {
                    Scene.camera->setNearPlane(gSwimClipCloseToWater);
                }
                else if (bUnderWater && TheCamera.m_nPedZoom == ZOOM_ONE)
                    Scene.camera->setNearPlane(gSwimClipUnderWater);
            }
            else if (bIsParachuting || pPed->GetPedIntelligence()->GetTaskJetPack())
            {
                float h = GetRoughDistanceToGround();
                if (h > gDist2GroundHeightTrigger)
                {
                    float curClip = Scene.camera->nearPlane;
                    float dist = (*pSource - *pTarget).Magnitude();
                    float proposedClip = gCurDistForCam * gFlyingPedNearClip;
                    float distToPedClip = dist * gScaleOfDistToPedClip;
                    proposedClip = CMaths::Min(distToPedClip, proposedClip);
                    if (proposedClip > curClip)
                        Scene.camera->setNearPlane(proposedClip);
                }
            }
        }
        else
        {
            float radiusOfCameraUnderNoCollision = gLastRadiusUsedInCollisionPreventionOfCamera;
            float fov = TheCamera.Cams[TheCamera.ActiveCam].FOV * 0.5f;
            float ang = 90.0f - fov;
            float furthestClip = radiusOfCameraUnderNoCollision * CMaths::Sin(DEGTORAD(ang));

            float nearestDist = 999999.0f;
            CPedModelInfo* pModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(pPed->GetModelIndex());
            pModelInfo->AnimatePedColModelSkinnedWorld((rw::Clump*)pPed->m_pRwObject);
            CColModel* pColModel = pModelInfo->GetHitColModel();
            CCollisionData* pColData = pColModel->GetCollisionData();

            CCam* pCam = &TheCamera.Cams[ActiveCam];

            float planeD = DotProduct(pCam->Front, pCam->Source);
            for (int32 i = 0; i < NUM_PED_COL_SPHERES; i++)
            {
                CColSphere* pSphere = &pColData->m_pSphereArray[i];
                float pdtp = DotProduct(pSphere->m_vecCentre, pCam->Front) - planeD;
                pdtp -= pSphere->m_fRadius;

                if (pSphere->m_data.m_nPieceType == PED_SPHERE_HEAD)
                {
                    static const float gAfroScaler = 1.0f;
                    pdtp -= pSphere->m_fRadius * gAfroScaler;
                }

                nearestDist = MIN(pdtp, nearestDist);
            }

            static const float nearestMinClipDist = 0.02f;
            if (nearestDist > furthestClip)
                nearestDist = furthestClip;
            else if (nearestDist < nearestMinClipDist)
                nearestDist = nearestMinClipDist;

            static const float neverMoreThanThisClip = 0.3f;
            if (nearestDist > neverMoreThanThisClip)
                nearestDist = neverMoreThanThisClip;

            // round to a hundredth
            nearestDist *= 100.0f;
            int32 nd = nearestDist;
            nearestDist = (float)nd / 100.0f;

            Scene.camera->setNearPlane(nearestDist);
        }
    }

    {
        float nearestDist = 999999.0f;
        CCollision::CheckPeds(pSource, &Cams[ActiveCam].Front, &nearestDist);
    }
}

void CCam::GetCoreDataForDWCineyCamMode(CEntity** pEntity, CVehicle** pVehicle, CVector* dst, CVector* src, CVector* targetUp, CVector* targetRight, CVector* targetForward,
                                        CVector* targetMotion, float* targetVel, CVector* targetAngMotion, float* targetAngVel, CColSphere* sph)
{
    *pEntity = CamTargetEntity;
    *pVehicle = (CVehicle*)*pEntity;
    *dst = (*pVehicle)->GetPosition();
    *src = DWCineyCamLastPos;

    *targetUp = (*pVehicle)->GetUp();
    *targetRight = (*pVehicle)->GetRight();
    *targetForward = (*pVehicle)->GetForward();

    *targetMotion = (*pVehicle)->m_vecMoveSpeed;
    *targetVel = targetMotion->Magnitude();

    *targetAngMotion = (*pVehicle)->m_vecTurnSpeed;
    *targetAngVel = targetAngMotion->Magnitude();

    sph->Set((*pVehicle)->GetBoundRadius(), (*pVehicle)->GetBoundCentre(), 0, 0, 255);
}

void CCam::CacheLastSettingsDWCineyCam()
{
    DWCineyCamLastUp = Up;
    CVector TempRight = CrossProduct(Front, Up);
    DWCineyCamLastRight = TempRight;
    DWCineyCamLastFwd = Front;
    DWCineyCamLastFov = FOV;
    DWCineyCamLastNearClip = Scene.camera->nearPlane;
    DWCineyCamLastPos = Source;
}

void CHandShaker::SetDefaults()
{
    lim = CVector(0.02f, 0.02f, 0.01f);
    motion = CVector(0.0002f, 0.0002f, 0.0001f);
    slow = CVector(1.3f, 1.3f, 1.4f);

    scaleReactionMin = 0.3f;
    scaleReactionMax = 1.0f;
    twitchFreq = 20;
    twitchVel = 0.001f;

    Reset();
}

void CHandShaker::Reset()
{
    ang = CVector(0.0f, 0.0f, 0.0f);
    vel = CVector(CGeneral::GetRandomNumberInRange(0.0f, motion.x), CGeneral::GetRandomNumberInRange(0.0f, motion.y), CGeneral::GetRandomNumberInRange(0.0f, motion.z));
}

void CHandShaker::Process(float degree)
{
    CVector scaleReaction;
    scaleReaction.x = scaleReactionMin + CMaths::Abs(ang.x / lim.x) * (scaleReactionMax - scaleReactionMin);
    scaleReaction.y = scaleReactionMin + (scaleReactionMax - scaleReactionMin) * CMaths::Abs(ang.y / lim.y);
    scaleReaction.z = scaleReactionMin + (scaleReactionMax - scaleReactionMin) * CMaths::Abs(ang.z / lim.z);

    if ((ang.x > 0.0f && vel.x > 0.0f) || (ang.x < 0.0f && vel.x < 0.0f))
        scaleReaction.x *= slow.x;
    if ((ang.y > 0.0f && vel.y > 0.0f) || (ang.y < 0.0f && vel.y < 0.0f))
        scaleReaction.y *= slow.y;
    if ((ang.z > 0.0f && vel.z > 0.0f) || (ang.z < 0.0f && vel.z < 0.0f))
        scaleReaction.z *= slow.z;

    CVector rDelta(scaleReaction.x * CGeneral::GetRandomNumberInRange(0.0f, motion.x), scaleReaction.y * CGeneral::GetRandomNumberInRange(0.0f, motion.y),
                   scaleReaction.z * CGeneral::GetRandomNumberInRange(0.0f, motion.z));

    if (ang.x > 0.0f)
        rDelta.x *= -1.0f;
    if (ang.y > 0.0f)
        rDelta.y *= -1.0f;
    if (ang.z > 0.0f)
        rDelta.z *= -1.0f;

    // the push and the movement are scaled by the frame's share of a 30 fps frame (unrounded), and the
    // twitch is rolled once per 30 Hz tick at its 30 fps odds, so the shake is the same at any frame rate as at 30 fps
    float timeExpiredScale = CTimer::ms_fTimeStepNonClipped / TIMER_STEP_AT_30FPS;
    vel += rDelta * timeExpiredScale;

    for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
    {
        if (CGeneral::GetRandomNumberInRange(1, twitchFreq) == 2)
        {
            vel += CVector(CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel), CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel),
                           CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel));
        }
    }

    ang += vel * timeExpiredScale;

    if (ang.x > lim.x)
        ang.x = lim.x;
    else if (ang.x < -lim.x)
        ang.x = -lim.x;
    if (ang.y > lim.y)
        ang.y = lim.y;
    else if (ang.y < -lim.y)
        ang.y = -lim.y;
    if (ang.z > lim.z)
        ang.z = lim.z;
    else if (ang.z < -lim.z)
        ang.z = -lim.z;

    resultMat.SetRotate(ang.x * degree, ang.y * degree, ang.z * degree);
}

// the near clip is 0.4 whatever nearClip is
void CCam::Finalise_DW_CineyCams(CVector* pSrc, CVector* pDst, float roll, float fov, float nearClip, float degreeShake)
{
    Front = *pDst - *pSrc;
    Front.Normalise();

    Source = *pSrc;

    Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    CVector TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = 0.0001f;
        Front.y = 0.0001f;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    FOV = fov;

    Scene.camera->setNearPlane(0.4f);

    CacheLastSettingsDWCineyCam();

    gLastFrameProcessedDWCineyCam = CTimer::m_FrameCounter;

    CHandShaker* pS = &gHandShaker[0];
    pS->Process(degreeShake);
    roll = pS->ang.z * degreeShake;
    CVector temp = Multiply3x3(Front, pS->resultMat);
    Front = temp;

    Front.Normalise();

    Source = *pSrc;

    Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = 0.0001f;
        Front.y = 0.0001f;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);
}

// the DW heli chase camera's settings (gHCM); 0x9c bytes
class CHeliCamSettings
{
public:
    CVector heliMoveTo;                               // 0x00
    CVector heliMoveFrom;                             // 0x0c
    float heliSpeed;                                  // 0x18
    float behindStart;                                // 0x1c
    float heliHeight;                                 // 0x20
    float heliOutSideOfVehicle;                       // 0x24
    float zoomInTime;                                 // 0x28
    float zoomFOVStart;                               // 0x2c
    float zoomFOVEnd;                                 // 0x30
    float heliSpeedLookInFrontMul;                    // 0x34
    float heliRollScale;                              // 0x38
    float heliClip;                                   // 0x3c
    bool gbLockDest;                                  // 0x40
    int32 gLockDestTimeOut;                           // 0x44
    int32 gLockDestHeliTimeoutDefault;                // 0x48
    CVector gLockedDest;                              // 0x4c
    int32 numAttemptsToFindAValidOne;                 // 0x58
    bool gbHeliCollided;                              // 0x5c
    int32 gDefaultFramesOutOfSightBeforeWeLoseTheCar; // 0x60
    int32 gFramesBeenOutOfSight;                      // 0x64
    float gHeliDistFOVZoomMore;                       // 0x68
    float gHeliDistFOVZoomMoreMax;                    // 0x6c
    float gLessFOV;                                   // 0x70
    float gLenToCarToPushCameraOut;                   // 0x74
    float gRadiusOfSphereAroundHeli;                  // 0x78
    float gZoomOutFOV;                                // 0x7c
    bool gbWeLostTheCar;                              // 0x80
    bool gbNoZoom;                                    // 0x81
    float gFOVZoomBackOutFrom;                        // 0x84
    bool gZoomBackOut;                                // 0x88
    int32 gZoomBackOutTimeStart;                      // 0x8c
    int32 gZoomBackOutTimeEnd;                        // 0x90
    float timeToZoomOut;                              // 0x94
    int32 gZoomBackOutSpeed;                          // 0x98
    CHeliCamSettings()
    {
        SetDefault();
    }
    ~CHeliCamSettings() {}
    void SetDefault();
    void Reset();
    void RandomiseABit();
};

void CHeliCamSettings::RandomiseABit()
{
    heliSpeed *= CGeneral::GetRandomNumberInRange(0.1f, 1.5f);
    behindStart *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    heliHeight *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    heliOutSideOfVehicle *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    zoomInTime *= CGeneral::GetRandomNumberInRange(0.5f, 2.0f);
}

void CHeliCamSettings::Reset()
{
    gbLockDest = false;

    gbHeliCollided = false;
    gbWeLostTheCar = false;
    gbNoZoom = false;
    gZoomOutFOV = zoomFOVStart - zoomFOVEnd;
    gFramesBeenOutOfSight = gDefaultFramesOutOfSightBeforeWeLoseTheCar;
    gLockDestTimeOut = gLockDestHeliTimeoutDefault;
    gZoomBackOut = false;
}

void CHeliCamSettings::SetDefault()
{
    heliSpeed = 50.0f;
    behindStart = 30.0f;
    heliHeight = 55.0f;
    heliOutSideOfVehicle = 50.0f;
    zoomInTime = 0.05f;
    zoomFOVStart = 70.0f;
    zoomFOVEnd = 22.0f;
    heliSpeedLookInFrontMul = 1.0f;
    heliRollScale = 0.0f;
    heliClip = 10.0f;
    gLockDestHeliTimeoutDefault = 30;
    numAttemptsToFindAValidOne = 8;
    gDefaultFramesOutOfSightBeforeWeLoseTheCar = 60;
    gHeliDistFOVZoomMore = 100.0f;
    gHeliDistFOVZoomMoreMax = 110.0f;
    gLessFOV = 10.0f;
    gLenToCarToPushCameraOut = 5.0f;
    gRadiusOfSphereAroundHeli = 12.0f;
    timeToZoomOut = 0.75f;
    gZoomBackOutSpeed = 4000;

    Reset();
}

CHeliCamSettings gHCM[1];

bool CCam::Process_DW_DogFightCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;
    return false;
}

bool CCam::Process_DW_FishCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;
    return false;
}

float WaveFunc(float val, float min, float max, float freq)
{
    float dx = max - min;
    float x = val - min;
    float t = x / dx;
    float tBig = t * freq * 360.0f;
    float y = CMaths::Sin(DEGTORAD(tBig));
    return y;
}

bool CCam::Process_DW_HeliChaseCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    int32 selectSettings = CGeneral::GetRandomNumberInRange(0, 0);

    CHeliCamSettings* pS = &gHCM[selectSettings];

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    int32 camId = MODE_DW_HELI_CHASE - MODE_DW_HELI_CHASE;

    CEntity* pEntity;
    CVehicle* pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward, &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    if (gDWLastModeForCineyCam != MODE_DW_HELI_CHASE || (uint32)gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        bool bIsValid = false;

        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_HELI_CHASE;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        pS->SetDefault();
        pS->Reset();
        pS->RandomiseABit();

        gHandShaker[0].Reset();

        for (int32 i = 0; i < pS->numAttemptsToFindAValidOne; i++)
        {
            CVector fwd = targetForward;

            pS->heliMoveFrom = dst - fwd * pS->behindStart;
            pS->heliMoveTo = dst + fwd * pS->heliSpeed;
            pS->heliMoveFrom.z += pS->heliHeight;
            pS->heliMoveTo.z += pS->heliHeight;

            bool bSign1 = CGeneral::GetRandomTrueFalse();
            bool bSign2 = CGeneral::GetRandomTrueFalse();
            float mul1 = 1.0f;
            float mul2 = 1.0f;

            if (bSign1)
                mul1 = -1.0f;
            if (bSign2)
                mul2 = -1.0f;

            CVector sideVec = targetRight;
            sideVec.z = 0.0f;

            pS->heliMoveFrom += sideVec * pS->heliOutSideOfVehicle * mul1;
            pS->heliMoveTo += sideVec * pS->heliOutSideOfVehicle * mul2;

            if (!CWorld::TestSphereAgainstWorld(pS->heliMoveFrom, pS->gRadiusOfSphereAroundHeli, NULL, true, true, false, false, false, false))
            {
                CColPoint colPoint;
                CEntity* pHitEntity;

                CWorld::pIgnoreEntity = pEntity;
                bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, pS->heliMoveFrom, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
                CWorld::pIgnoreEntity = NULL;

                if (bLineOfSightToVehicleIsClear)
                {
                    bIsValid = true;
                    break;
                }
            }
        }

        if (!bIsValid)
        {
            pS->Reset();
            gbExitCam[camId] = true;
            return false;
        }

        pS->gbNoZoom = CGeneral::GetRandomTrueFalse();
        pS->gZoomBackOut = CGeneral::GetRandomTrueFalse();
    }

    if (gbExitCam[camId])
        return false;

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    src = CVector(UNK_MACRO_51A740(pS->heliMoveFrom.x, pS->heliMoveTo.x, t), UNK_MACRO_51A740(pS->heliMoveFrom.y, pS->heliMoveTo.y, t),
                  UNK_MACRO_51A740(pS->heliMoveFrom.z, pS->heliMoveTo.z, t));

    dst += targetForward + targetForward * targetVel * pS->heliSpeedLookInFrontMul;

    CVector toCar = dst - src;
    float lenToCar = toCar.Magnitude2D();
    toCar /= lenToCar;

    if (lenToCar < pS->gLenToCarToPushCameraOut)
    {
        src.x = dst.x - toCar.x * pS->gLenToCarToPushCameraOut;
        src.y = dst.y - toCar.y * pS->gLenToCarToPushCameraOut;
    }

    float newFOV = pS->zoomFOVEnd;
    if (t < pS->zoomInTime && !pS->gbNoZoom)
    {
        newFOV = UNK_MACRO_51B850(pS->zoomFOVStart, pS->zoomFOVEnd, t * (1.0f / pS->zoomInTime));
    }

    float lessFOV = 0.0f;

    float dist = (src - dst).Magnitude();
    if (dist > pS->gHeliDistFOVZoomMore)
    {
        float t = (dist - pS->gHeliDistFOVZoomMore) / (pS->gHeliDistFOVZoomMoreMax - pS->gHeliDistFOVZoomMore) < 0.0f
                      ? 0.0f
                      : ((dist - pS->gHeliDistFOVZoomMore) / (pS->gHeliDistFOVZoomMoreMax - pS->gHeliDistFOVZoomMore) > 1.0f
                             ? 1.0f
                             : (dist - pS->gHeliDistFOVZoomMore) / (pS->gHeliDistFOVZoomMoreMax - pS->gHeliDistFOVZoomMore));
        lessFOV += ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) * pS->gLessFOV;
    }

    newFOV -= lessFOV;

    float roll = t * pS->heliRollScale;

    static const float buildingCheckRadius = 15.0f;
    if (pS->gbHeliCollided || CWorld::TestSphereAgainstWorld(src, buildingCheckRadius, NULL, true, true, false, false, false, false))
    {
        static CVector SlowPos;
        static const float slowDownDegree = 0.5f;
        static int32 gTimeSlowTime = 100;

        if (!pS->gbHeliCollided)
        {
            pS->gbHeliCollided = true;
            gTimeSlowTime = 100;
            SlowPos = src;
        }

        if (gTimeSlowTime-- < 0)
        {
            src = DWCineyCamLastPos;
            gbExitCam[camId] = true;
            return false;
        }

        {
            CVector d = src - SlowPos;
            src = SlowPos + d * slowDownDegree;
        }
    }

    if (!pS->gbLockDest)
    {
        CColPoint colPoint;
        CEntity* pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (!bLineOfSightToVehicleIsClear)
        {
            pS->gbWeLostTheCar = true;

            if (!pS->gZoomBackOut && pS->gFramesBeenOutOfSight < pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar / 4)
            {
                pS->gFOVZoomBackOutFrom = newFOV;
                pS->gZoomBackOut = true;
                pS->gZoomBackOutTimeStart = curTime;
                pS->gZoomBackOutTimeEnd = curTime + pS->gZoomBackOutSpeed;
            }

            if (pS->gFramesBeenOutOfSight-- == 0)
            {
                pS->gLockedDest = dst;
                pS->gbLockDest = true;
            }
        }
        else
        {
            if (++pS->gFramesBeenOutOfSight > pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar)
                pS->gFramesBeenOutOfSight = pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar;
        }
    }
    else
    {
        dst = pS->gLockedDest;
        if (pS->gLockDestTimeOut-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    if (!pS->gZoomBackOut && t >= pS->timeToZoomOut)
    {
        pS->gFOVZoomBackOutFrom = newFOV;
        pS->gZoomBackOut = true;
        pS->gZoomBackOutTimeStart = curTime;
        pS->gZoomBackOutTimeEnd = curTime + pS->gZoomBackOutSpeed;
    }

    if (pS->gZoomBackOut)
    {
        float zt = (((float)curTime - (float)pS->gZoomBackOutTimeStart) / ((float)pS->gZoomBackOutTimeEnd - (float)pS->gZoomBackOutTimeStart) < 0.0f
                        ? 0.0f
                        : (((float)curTime - (float)pS->gZoomBackOutTimeStart) / ((float)pS->gZoomBackOutTimeEnd - (float)pS->gZoomBackOutTimeStart) > 1.0f
                               ? 1.0f
                               : ((float)curTime - (float)pS->gZoomBackOutTimeStart) / ((float)pS->gZoomBackOutTimeEnd - (float)pS->gZoomBackOutTimeStart))) *
                   180.0f;
        newFOV = pS->gFOVZoomBackOutFrom + ((CMaths::Sin((270.0f - zt) * PI / 180.0f) + 1.0f) * 0.5f) * (pS->zoomFOVStart - pS->gFOVZoomBackOutFrom);
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    float nearClip;
    Finalise_DW_CineyCams(&src, &dst, roll, newFOV, nearClip = pS->heliClip, 1.0f);
    return true;
}

bool CCam::Process_DW_CamManCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity* pEntity;
    CVehicle* pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward, &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    int32 camId = MODE_DW_CAM_MAN - MODE_DW_HELI_CHASE;
    static CVector persistantLampPostPos;
    static int32 gTimeOutDefault = 100;
    static int32 timeout = gTimeOutDefault;

    if (gDWLastModeForCineyCam != MODE_DW_CAM_MAN || (uint32)gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_CAM_MAN;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        timeout = gTimeOutDefault;

        gHandShaker[0].Reset();

        static const float distToScanForLampPosts = 50.0f;
        static const float distToAcceptLampPosts = 5.0f;

        {
            CEntity* ppResults[16];
            CEntity* pFoundEntity = NULL;
            int16 nNum, i;
            float BestDist, Dist;
            CVector vecTestLosTarget, vecTestLosStart;

            CVector scanPos = dst + targetForward * distToScanForLampPosts;

            CWorld::FindObjectsInRange(scanPos, distToScanForLampPosts, true, &nNum, 15, ppResults, false, false, false, true, true);
            BestDist = 10000.0f;

            for (i = 0; i < nNum; i++)
            {
                if (ppResults[i]->GetIsStatic() && ppResults[i]->GetMatrix().GetUp().z > 0.9f && bIsLampPost(ppResults[i]->GetModelIndex()))
                {
                    Dist = (ppResults[i]->GetPosition() - dst).Magnitude2D();

                    if (Dist < BestDist && Dist > distToAcceptLampPosts)
                    {
                        vecTestLosStart = ppResults[i]->GetColModel().GetBoundBoxMax();
                        vecTestLosStart = ppResults[i]->GetMatrix() * vecTestLosStart;

                        vecTestLosStart.z -= ppResults[i]->GetColModel().GetBoundBoxMax().z;
                        vecTestLosStart.z += ppResults[i]->GetColModel().GetBoundBoxMin().z * 0.5f;

                        vecTestLosTarget = vecTestLosStart - dst;
                        vecTestLosTarget.Normalise();
                        // heightOffset is a guess: the original adds a zero to z
                        float heightOffset = 0.0f;
                        vecTestLosTarget += dst;
                        vecTestLosTarget.z += heightOffset;

                        static float heightToleranceToAcceptLampPosts = 6.0f;

                        if (CMaths::Abs(heightOffset) < heightToleranceToAcceptLampPosts &&
                            CWorld::GetIsLineOfSightClear(vecTestLosStart, vecTestLosTarget, true, false, false, false, false, true, true))
                        {
                            BestDist = Dist;
                            pFoundEntity = ppResults[i];
                            src = vecTestLosStart;
                            persistantLampPostPos = vecTestLosStart;
                        }
                    }
                }
            }

            if (!pFoundEntity)
            {
                gbExitCam[camId] = true;
                return false;
            }
        }
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    if (!gbExitCam[camId])
    {
        static const float gRadiusAroundLampost = 1.0f;
        src = persistantLampPostPos;
        CVector toCar = dst - src;
        toCar.Normalise();
        src += toCar * gRadiusAroundLampost;
    }

    CVector distVec = dst - src;
    float len = distVec.Magnitude();
    static const float lenDiv = 30.0f;
    static const float nearFOV = 70.0f;
    static const float farFOV = 15.0f;

    float nt = len / lenDiv < 0.0f ? 0.0f : (len / lenDiv > 1.0f ? 1.0f : len / lenDiv);
    float newFOV = UNK_MACRO_51B850(nearFOV, farFOV, nt);

    static float timeToZoomInAtStart = 0.1f;
    if (t < timeToZoomInAtStart)
    {
        static float startFOV = 70.0f;
        float tToZoom = t / timeToZoomInAtStart < 0.0f ? 0.0f : (t / timeToZoomInAtStart > 1.0f ? 1.0f : t / timeToZoomInAtStart);
        newFOV = UNK_MACRO_51B850(startFOV, newFOV, tToZoom);
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    CColPoint colPoint;
    CEntity* pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    if (!bLineOfSightToVehicleIsClear)
    {
        if (timeout-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeout++ > gTimeOutDefault)
            timeout = gTimeOutDefault;
    }

    float tmLen = targetMotion.Magnitude();
    static const float tmMul = 8.0f;
    static const float minTmLen = 0.2f;
    float degree = CMaths::Max(tmLen * tmMul, minTmLen) < 0.0f ? 0.0f : (CMaths::Max(tmLen * tmMul, minTmLen) > 1.0f ? 1.0f : CMaths::Max(tmLen * tmMul, minTmLen));

    float nearClip = newFOV / DEFAULT_FOV;
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 10.0f - nearClip * 9.7f, degree);

    return true;
}

bool CCam::Process_DW_BirdyCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity* pEntity;
    CVehicle* pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward, &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    int32 camId = MODE_DW_BIRDY - MODE_DW_HELI_CHASE;
    static CVector persistantLampPostPosBirdy[2];
    static int32 gTimeOutDefault = 30;
    static int32 timeout = gTimeOutDefault;

    if (gDWLastModeForCineyCam != MODE_DW_BIRDY || (uint32)gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_BIRDY;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        timeout = gTimeOutDefault;

        gHandShaker[0].Reset();

        {
            static const float range1 = 50.0f;
            static const float distToScanForLampPostsBirdy1 = 2.0f;
            static const float range2 = 50.0f;
            static const float distToScanForLampPostsBirdy2 = 1.0f;

            CEntity* ppResults1[128];
            CEntity* ppResults2[128];
            CEntity* ppResultsLamp1[128];
            CEntity* ppResultsLamp2[128];
            int16 nNum1, nNum2;

            CVector vecTestLosTarget;
            CVector vecTestLosStart1, vecTestLosStart2;

            CVector scanPos1 = dst + targetForward * range1 * distToScanForLampPostsBirdy1;
            CWorld::FindObjectsInRange(scanPos1, range1, true, &nNum1, 127, ppResults1, false, false, false, true, true);

            CVector scanPos2 = dst - targetForward * range2 * distToScanForLampPostsBirdy2;
            CWorld::FindObjectsInRange(scanPos2, range2, true, &nNum2, 127, ppResults2, false, false, false, true, true);

            int16 nNumLamp1 = 0;
            for (int32 i = 0; i < nNum1; i++)
            {
                if (ppResults1[i]->GetIsStatic() && ppResults1[i]->GetMatrix().GetUp().z > 0.9f && bIsLampPost(ppResults1[i]->GetModelIndex()))
                    ppResultsLamp1[nNumLamp1++] = ppResults1[i];
            }

            int16 nNumLamp2 = 0;
            for (int32 i = 0; i < nNum2; i++)
            {
                if (ppResults2[i]->GetIsStatic() && ppResults2[i]->GetMatrix().GetUp().z > 0.9f && bIsLampPost(ppResults2[i]->GetModelIndex()))
                    ppResultsLamp2[nNumLamp2++] = ppResults2[i];
            }

            bool bOK = false;

            for (int32 i = 0; i < nNumLamp1; i++)
            {
                if (bOK)
                    break;

                if (ppResultsLamp1[i]->GetIsStatic() && ppResultsLamp1[i]->GetMatrix().GetUp().z > 0.9f && bIsLampPost(ppResultsLamp1[i]->GetModelIndex()))
                {
                    vecTestLosStart1 = ppResultsLamp1[i]->GetColModel().GetBoundBoxMax();
                    vecTestLosStart1 = ppResultsLamp1[i]->GetMatrix() * vecTestLosStart1;

                    float heightScope = ppResultsLamp1[i]->GetColModel().GetBoundBoxMax().z - ppResultsLamp1[i]->GetColModel().GetBoundBoxMin().z * 0.5f;
                    vecTestLosStart1.z -= CGeneral::GetRandomNumberInRange(1.0f, heightScope);

                    // a guess, as in Process_DW_CamManCam
                    float heightOffset = 0.0f;
                    vecTestLosTarget = vecTestLosStart1 - dst;
                    vecTestLosTarget.Normalise();
                    vecTestLosTarget += dst;
                    vecTestLosTarget.z += heightOffset;

                    static float heightToleranceToAcceptLampPosts = 6.0f;

                    if (CMaths::Abs(heightOffset) < heightToleranceToAcceptLampPosts)
                    {
                        for (int32 j = i; j < nNumLamp2; j++)
                        {
                            if (bOK)
                                break;

                            if (ppResultsLamp2[j]->GetIsStatic() && ppResultsLamp2[j]->GetMatrix().GetUp().z > 0.9f && bIsLampPost(ppResultsLamp2[j]->GetModelIndex()))
                            {
                                vecTestLosStart2 = ppResultsLamp2[j]->GetColModel().GetBoundBoxMax();
                                vecTestLosStart2 = ppResultsLamp2[j]->GetMatrix() * vecTestLosStart2;

                                float heightScope = ppResultsLamp2[j]->GetColModel().GetBoundBoxMax().z - ppResultsLamp2[j]->GetColModel().GetBoundBoxMin().z * 0.5f;
                                vecTestLosStart2.z -= CGeneral::GetRandomNumberInRange(1.0f, heightScope);

                                if (CWorld::GetIsLineOfSightClear(vecTestLosStart1, vecTestLosStart2, true, false, false, false, false, true, true) &&
                                    CWorld::GetIsLineOfSightClear(vecTestLosStart2, vecTestLosTarget, true, false, false, false, false, true, true))
                                {
                                    src = vecTestLosStart1;
                                    persistantLampPostPosBirdy[0] = vecTestLosStart1;
                                    persistantLampPostPosBirdy[1] = vecTestLosStart2;
                                    bOK = true;
                                }
                            }
                        }
                    }
                }
            }

            if (!bOK)
            {
                gbExitCam[camId] = true;
                return false;
            }
        }
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    static const float toOtherScale = 1.0f;
    CVector goingFrom = persistantLampPostPosBirdy[1];
    CVector goingTo = persistantLampPostPosBirdy[0];
    CVector toOther = goingFrom - goingTo;
    toOther.Normalise();

    goingFrom -= toOther * toOtherScale;
    goingTo += toOther * toOtherScale * 2.0f;

    if (!gbExitCam[camId])
    {
        src = CVector(UNK_MACRO_51B850(goingFrom.x, goingTo.x, t), UNK_MACRO_51B850(goingFrom.y, goingTo.y, t), UNK_MACRO_51B850(goingFrom.z, goingTo.z, t));
    }

    float newFOV = DEFAULT_FOV;

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    CColPoint colPoint;
    CEntity* pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    if (!bLineOfSightToVehicleIsClear)
    {
        if (timeout-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeout++ > gTimeOutDefault)
            timeout = gTimeOutDefault;
    }

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 0.3f, 0.0f);
    return true;
}

bool CCam::Process_DW_PlaneSpotterCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity* pEntity;
    CVehicle* pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward, &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANE_SPOTTER - MODE_DW_HELI_CHASE;

    static const int32 numAttemptsForPlaneSpotter = 8;
    static CVector planeSpotterLocation;
    static const float gMaxHeightDiffForPlaneSpotter = 100.0f;
    static const float planeSpotterTrans = 100.0f;
    static bool gbFOVZoomPlaneSpotter;

    if (gDWLastModeForCineyCam != MODE_DW_PLANE_SPOTTER || (uint32)gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANE_SPOTTER;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsClear = false;
        for (int32 i = 0; i < numAttemptsForPlaneSpotter; i++)
        {
            src = dst;
            src.z -= gMaxHeightDiffForPlaneSpotter;
            src.x += CGeneral::GetRandomNumberInRange(planeSpotterTrans * 0.5f, planeSpotterTrans);
            src.y += CGeneral::GetRandomNumberInRange(planeSpotterTrans * 0.5f, planeSpotterTrans);

            CColPoint colPoint;
            CEntity* pHitEntity;

            CWorld::pIgnoreEntity = pEntity;
            bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
            CWorld::pIgnoreEntity = NULL;

            if (!bLineOfSightToVehicleIsClear)
            {
                planeSpotterLocation = colPoint.GetPosition();
                planeSpotterLocation.z += 2.0f;
                break;
            }
        }

        if (bLineOfSightToVehicleIsClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        gbFOVZoomPlaneSpotter = CGeneral::GetRandomTrueFalse();
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    src = planeSpotterLocation;

    float newFOV = DEFAULT_FOV;

    CVector d = src - dst;
    if (d.Magnitude2D() < 5.0f)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gbFOVZoomPlaneSpotter)
    {
        CVector distVec = dst - src;
        float len = distVec.Magnitude();
        static const float lenDivPlane = 100.0f;
        static const float nearFOVPlane = 70.0f;
        static const float farFOVPlane = 12.0f;

        float nt = len / lenDivPlane < 0.0f ? 0.0f : (len / lenDivPlane > 1.0f ? 1.0f : len / lenDivPlane);
        newFOV = UNK_MACRO_51B850(nearFOVPlane, farFOVPlane, nt);

        static float timeToZoomInAtStart = 0.1f;
        if (t < timeToZoomInAtStart)
        {
            static float startFOV = nearFOVPlane;
            float tToZoom = t / timeToZoomInAtStart < 0.0f ? 0.0f : (t / timeToZoomInAtStart > 1.0f ? 1.0f : t / timeToZoomInAtStart);
            newFOV = UNK_MACRO_51B850(startFOV, newFOV, tToZoom);
        }
    }

    CColPoint colPoint;
    CEntity* pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static const int32 gTimeOutDefaultPlaneSpotter = 100;
    static int32 timeoutPlaneSpotter = gTimeOutDefaultPlaneSpotter;

    if (!bLineOfSightToVehicleIsClear)
    {
        if (timeoutPlaneSpotter-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneSpotter++ > gTimeOutDefaultPlaneSpotter)
            timeoutPlaneSpotter = gTimeOutDefaultPlaneSpotter;
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    float nearClip = newFOV / DEFAULT_FOV;
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 10.0f - nearClip * 9.7f, 1.0f);
    return true;
}

bool CCam::Process_DW_PlaneCam1(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity* pEntity;
    CVehicle* pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward, &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM1 - MODE_DW_HELI_CHASE;

    static float dirMove;
    static float randSign = 1.0f;
    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;

    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM1 || (uint32)gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM1;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity* pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        dirMove = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove *= -1.0f;

        if (CGeneral::GetRandomTrueFalse())
            randSign = -1.0f;
    }
    else
    {
        static const float theCameraRoughDistToGround = 30.0f;
        if (TheCamera.GetRoughDistanceToGround() < theCameraRoughDistToGround)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    static const float planeCamDistForward = 10.0f;
    static const float planeCamDistSide = 30.0f;
    static const float planeCamDistUp = 15.0f;
    static const float planeAirWaveFloating = 0.5f;
    static const int planeAirWaveFloatingNumWaves = 4;
    static const float planePitchYFactor = -150.0f;
    CVector fwd = targetForward;
    CVector right = targetRight;

    fwd.Normalise();
    right.Normalise();

    right *= randSign;

    src = dst + fwd * planeCamDistForward;
    src += right * planeCamDistSide;
    src += targetUp * planeCamDistUp;
    src += targetUp * planePitchYFactor * (t - 0.5f) * dirMove;

    float waveHeight = WaveFunc(curTime, gDWCineyCamStartTime, gDWCineyCamEndTime, planeAirWaveFloatingNumWaves);
    src += targetUp * planeAirWaveFloating * waveHeight;

    float newFOV = DEFAULT_FOV;

    CColPoint colPoint;
    CEntity* pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static const int32 gTimeOutDefaultPlaneCam1 = 100;
    static int32 timeoutPlaneCam1 = gTimeOutDefaultPlaneCam1;

    if (!bLineOfSightToVehicleIsClear)
    {
        if (timeoutPlaneCam1-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam1++ > gTimeOutDefaultPlaneCam1)
            timeoutPlaneCam1 = gTimeOutDefaultPlaneCam1;
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 5.0f, 1.0f);
    return true;
}

bool CCam::Process_DW_PlaneCam2(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity* pEntity;
    CVehicle* pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward, &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM2 - MODE_DW_HELI_CHASE;

    static float dirMove2, dirMove3;
    static float randSign2 = 1.0f;
    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;

    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM2 || (uint32)gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM2;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity* pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        dirMove2 = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove2 *= -1.0f;

        dirMove3 = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove3 *= -1.0f;

        if (CGeneral::GetRandomTrueFalse())
            randSign2 = -1.0f;
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    static const float planeCamDistForward2 = 30.0f;
    static const float planeCamDistSide2 = 30.0f;
    static const float planeCamDistUp2 = 5.0f;
    static const float planeAirWaveFloating2 = 0.5f;
    static const int planeAirWaveFloatingNumWaves2 = 4;
    CVector fwd = targetForward;
    CVector right = targetRight;

    fwd.Normalise();
    right.Normalise();

    right *= 1.0f - t;
    fwd *= UNK_MACRO_51CC30(t);
    fwd *= dirMove3;

    right *= randSign2;

    src = dst + fwd * planeCamDistForward2;
    src += right * planeCamDistSide2;
    src += targetUp * planeCamDistUp2;

    float waveHeight = WaveFunc(curTime, gDWCineyCamStartTime, gDWCineyCamEndTime, planeAirWaveFloatingNumWaves2);
    src += targetUp * planeAirWaveFloating2 * waveHeight;

    float newFOV = DEFAULT_FOV;

    CColPoint colPoint;
    CEntity* pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static const int32 gTimeOutDefaultPlaneCam2 = 100;
    static int32 timeoutPlaneCam2 = gTimeOutDefaultPlaneCam2;

    if (!bLineOfSightToVehicleIsClear)
    {
        if (timeoutPlaneCam2-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam2++ > gTimeOutDefaultPlaneCam2)
            timeoutPlaneCam2 = gTimeOutDefaultPlaneCam2;
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 5.0f, 1.0f);
    return true;
}

bool CCam::Process_DW_PlaneCam3(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity* pEntity;
    CVehicle* pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward, &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM3 - MODE_DW_HELI_CHASE;

    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;
    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM3 || (uint32)gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM3;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity* pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    static float fwd1 = 15.0f;
    static const float up1 = 5.0f;

    CVector d = CModelInfo::GetBoundingBox(pEntity->m_nModelIndex).GetBoundBoxMax() - CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMin();
    d *= 0.5f;
    fwd1 = d.y * 2.0f;

    src = dst + targetForward * fwd1;
    src += targetUp * up1;

    float newFOV = DEFAULT_FOV;

    CColPoint colPoint;
    CEntity* pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static const int32 gTimeOutDefaultPlaneCam3 = 100;
    static int32 timeoutPlaneCam3 = gTimeOutDefaultPlaneCam3;

    if (!bLineOfSightToVehicleIsClear)
    {
        if (timeoutPlaneCam3-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam3++ > gTimeOutDefaultPlaneCam3)
            timeoutPlaneCam3 = gTimeOutDefaultPlaneCam3;
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 5.0f, 1.0f);
    return true;
}

// camId is the shot, MOVIECAM20 to MOVIECAMPLANE3
bool CCam::IsTimeToExitThisDWCineyCamMode(int32 camId, CVector* pSrc, CVector* pDst, float t, bool bLineOfSightCheck)
{
    camId -= 20u;

    if (gbExitCam[camId])
        return true;

    float* pMin = &gMovieCamMinDist[camId];
    float* pMax = &gMovieCamMaxDist[camId];

    CVector Diff = *pDst - *pSrc;
    float len = Diff.Magnitude();
    bool bLenInDistLimits = len >= *pMin && len <= *pMax;

    CEntity* pEntity = CamTargetEntity;

    bool bLineOfSightToVehicleIsClear = true;

    if (bLineOfSightCheck)
    {
        CColPoint colPoint;
        CEntity* pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(*pDst, *pSrc, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;
    }

    bool bTimeExpired = CTimer::GetTimeInMilliseconds() > (uint32)gDWCineyCamEndTime;

    switch (camId + MOVIECAM20)
    {
        case MOVIECAM20:
        case MOVIECAM21:
        case MOVIECAM22:
        case MOVIECAM23:
        case MOVIECAM24:
        case MOVIECAM25:
        case MOVIECAMPLANE1:
        case MOVIECAMPLANE2:
        case MOVIECAMPLANE3:
            if (!bLenInDistLimits || !bLineOfSightToVehicleIsClear || bTimeExpired)
                return true;
            break;
    }

    return false;
}

void CCam::Process_SpecialFixedForSyphon(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    Source = m_cvecCamFixedModeSource;

    m_cvecTargetCoorsForFudgeInter = ThisCamsTarget;
    m_cvecTargetCoorsForFudgeInter.z += m_fSyphonModeTargetZOffSet;
    Front = ThisCamsTarget - Source;
    TheCamera.AvoidTheGeometry(CVector(Source), m_cvecTargetCoorsForFudgeInter, Source, FOV);
    Front.z += m_fSyphonModeTargetZOffSet;

    GetVectorsReadyForRW();

    Up += m_cvecCamFixedModeUpOffSet;
    Up.Normalise();
    CVector TempRight = CrossProduct(Up, Front);
    TempRight.Normalise();
    Front = CrossProduct(TempRight, Up);
    Front.Normalise();
    FOV = DEFAULT_FOV;

    if (CamTargetEntity && CamTargetEntity->GetIsTypePed() && ((CPed*)CamTargetEntity)->GetWeaponLockOnTarget())
    {
        CPed* pPed = (CPed*)CamTargetEntity;
        CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());

        if (pWeaponInfo && (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking) && pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
        {
            CVector vecDelta = pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition();
            pPed->m_fCurrentHeading = pPed->m_fDesiredHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
            pPed->SetHeading(pPed->m_fCurrentHeading);
            pPed->UpdateRwMatrix();
        }
    }
}

void CCam::Process_Fixed(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    if (DirectionWasLooking != LOOKING_FORWARD)
        DirectionWasLooking = LOOKING_FORWARD;

    Source = m_cvecCamFixedModeSource;
    Front = ThisCamsTarget - Source;
    Front.Normalise();
    m_cvecTargetCoorsForFudgeInter = ThisCamsTarget;
    GetVectorsReadyForRW();

    Up = CVector(0.0f, 0.0f, 1.0f);
    Up += m_cvecCamFixedModeUpOffSet;
    Up.Normalise();
    CVector TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    FOV = DEFAULT_FOV;
    if (TheCamera.m_bUseSpecialFovTrain == true)
    {
        FOV = TheCamera.m_fFovForTrain;
    }

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
    {
        if (Source.z < fCamWaterLevel)
        {
            float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() + CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                 CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
            if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
            {
                fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag, CTimeCycle::GetWaterGreen() * fWaterColourMag, CTimeCycle::GetWaterBlue() * fWaterColourMag,
                                        BOAT_UNDERWATER_CAM_BLUR, 2);
            }
            else
            {
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(), CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
            }
        }
    }

    if (gAllowScriptedFixedCameraCollision)
    {
        float dist = 1.0f;
        float rad = 2.0f;
        float minDist = 0.1f;
        CVector resultPos;

        CVector v = ThisCamsTarget;

        CEntity* pOldEntity = CWorld::pIgnoreEntity;

        CWorld::pIgnoreEntity = FindPlayerVehicle();

        if (TheCamera.ConeCastCollisionResolve(&Source, &v, &resultPos, rad, minDist, &dist))
        {
            Source = resultPos;
        }

        CWorld::pIgnoreEntity = pOldEntity;
    }
}

float gPedClipDist = 0.0f;
float gLastRadiusUsedInCollisionPreventionOfCamera = 0.0f;
bool gbExitCam[9] = {false};

bool CCamera::IsItTimeForNewcam(int32 MovieCamMode, int32 TimeWhenStarted)
{
    CVector Diff;
    float NearClipWheelCam = 0.6f;

    if (MovieCamMode < 0)
        return true;

    static const float maxTimeForAnyCam = 20000.0f;
    static const float aNewReasonableMaxTimeForSomeCams = 15000.0f;

    float tExpired = (float)(int32)(CTimer::GetTimeInMilliseconds() - TimeWhenStarted);

    if (tExpired > maxTimeForAnyCam)
        return true;

    float fStickX = CPad::GetPad(0)->GetRightStickX();

    // set while the stick is back near the middle
    static bool gRightStickCinematicCameraSwitchReturnedToZero = true;
    float stickXAbs = CMaths::Abs(fStickX);
    float stickRange = PAD_STICK_RANGE;
    if (stickXAbs <= stickRange * 0.25f)
    {
        gRightStickCinematicCameraSwitchReturnedToZero = true;
    }
    else if (stickXAbs > stickRange * 0.75f && gRightStickCinematicCameraSwitchReturnedToZero)
    {
        if (fStickX > 0.0f)
            gCinematicModeSwitchDir = 1;
        else
            gCinematicModeSwitchDir = -1;
        gRightStickCinematicCameraSwitchReturnedToZero = false;
        return true;
    }

    switch (MovieCamMode)
    {
        case MOVIECAM0:
        {
            CVehicle* pVehicle = FindPlayerVehicle();
            if (pVehicle)
            {
                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                        return true;
                }

                if (pVehicle->GetModelIndex() == MODEL_RHINO)
                    return true;

                if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), Cams[ActiveCam].Source, true, false, false, false, false, false, false))
                    return true;
            }
            if (CTimer::GetTimeInMilliseconds() > (uint32)(TimeWhenStarted + 5000))
                return true;

            Scene.camera->setNearPlane(0.15f);
            break;
        }
        case MOVIECAM1:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (FindPlayerVehicle())
            {
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                        return true;
                }
            }
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            Diff.z = 0.0f;
            if (Diff.Magnitude() > 40.0f && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
                return true;
            if (Diff.Magnitude() < 4.5f)
                return true;
            break;
        case MOVIECAM2:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (FindPlayerVehicle())
            {
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                        return true;
                }
            }
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            Diff.z = 0.0f;
            if (Diff.Magnitude() < 2.0f)
            {
                float TempNearClip = Diff.Magnitude() * 0.5f;
                if (TempNearClip < 0.05f)
                    TempNearClip = 0.05f;
                SetNearClipScript(TempNearClip);
            }
            if ((Diff.Magnitude() > 29.0f && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) || Diff.Magnitude() < 2.0f)
                return true;
            Scene.camera->setNearPlane(0.15f);
            break;
        case MOVIECAM3:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            Diff.z = 0.0f;
            if (Diff.Magnitude() > 48.0f && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
                return true;
            Scene.camera->setNearPlane(0.15f);
            break;
        case MOVIECAM4:
            if (CTimer::GetTimeInMilliseconds() > (uint32)(TimeWhenStarted + 3000))
                return true;
            break;
        case MOVIECAM5:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (FindPlayerVehicle())
            {
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                        return true;
                }
            }
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            Diff.z = 0.0f;
            if (Diff.Magnitude() > 38.0f && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
                return true;
            break;
        case MOVIECAM6:
            if (CTimer::GetTimeInMilliseconds() > (uint32)(TimeWhenStarted + 3000))
                return true;
            break;
        case MOVIECAM7:
            if (CTimer::GetTimeInMilliseconds() > (uint32)(TimeWhenStarted + 2000) && !FindPlayerVehicle()->GetIsOnScreen())
                return true;
            break;
        case MOVIECAM8:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (FindPlayerVehicle())
            {
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                        return true;
                }
            }
            if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), Cams[ActiveCam].Source, true, false, false, false, false, false, false))
                return true;
            if (CTimer::GetTimeInMilliseconds() > (uint32)(TimeWhenStarted + 1000))
                return true;
            SetNearClipScript(NearClipWheelCam);
            break;
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
            break;
        case MOVIECAM15:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (!FindPlayerVehicle())
                break;
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            Diff.z = 0.0f;
            if (Diff.Magnitude() > 44.0f && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
                return true;
            if (Diff.Magnitude() < 3.0f)
                return true;
            break;
        case MOVIECAM16:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (!FindPlayerVehicle())
                break;
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            Diff.z = 0.0f;
            if (Diff.Magnitude() > 50.0f)
                return true;
            if (Diff.Magnitude() < 3.0f)
                return true;
            break;
        case MOVIECAM17:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (!FindPlayerVehicle())
                break;
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            Diff.z = 0.0f;
            if (Diff.Magnitude() > 50.0f && DotProduct(FindPlayerSpeed(), Diff) > 0.0f)
                return true;
            if (Diff.Magnitude() < 2.0f)
                return true;
            break;
        case MOVIECAM18:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            if (Diff.Magnitude() > 57.0f)
                return true;
            if (Diff.Magnitude() < 1.0f)
                return true;
            break;
        case MOVIECAM19:
            if (tExpired > aNewReasonableMaxTimeForSomeCams)
                return true;
            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), m_vecFixedModeSource, true, false, false, false, false, false, false))
                return true;
            Diff = FindPlayerCoors() - m_vecFixedModeSource;
            Diff.z = 0.0f;
            if (Diff.Magnitude() > 36.0f)
                return true;
            if (Diff.Magnitude() < 2.0f)
                return true;
            break;
        case MOVIECAM20:
            if (!Cams[ActiveCam].Process_DW_HeliChaseCam(true))
                return true;
            break;
        case MOVIECAM21:
            if (!Cams[ActiveCam].Process_DW_CamManCam(true))
                return true;
            break;
        case MOVIECAM22:
            if (!Cams[ActiveCam].Process_DW_BirdyCam(true))
                return true;
            break;
        case MOVIECAM23:
            if (!Cams[ActiveCam].Process_DW_PlaneSpotterCam(true))
                return true;
            break;
        case MOVIECAM24:
            if (!Cams[ActiveCam].Process_DW_DogFightCam(true))
                return true;
            break;
        case MOVIECAM25:
            if (!Cams[ActiveCam].Process_DW_FishCam(true))
                return true;
            break;
        case MOVIECAMPLANE1:
            if (!Cams[ActiveCam].Process_DW_PlaneCam1(true))
                return true;
            break;
        case MOVIECAMPLANE2:
            if (!Cams[ActiveCam].Process_DW_PlaneCam2(true))
                return true;
            break;
        case MOVIECAMPLANE3:
            if (!Cams[ActiveCam].Process_DW_PlaneCam3(true))
                return true;
            break;
        case CAM_ON_A_STRING_LAST_RESORT:
            if (CTimer::GetTimeInMilliseconds() > (uint32)(TimeWhenStarted + 5000))
                return true;
            break;
    }
    return false;
}

bool CCamera::TryToStartNewCamMode(int32 MovieCamMode)
{
    CVector FixedCoors, Speed;
    float NewZ;
    bool bIs;
    CVector Diff;
    float HorizontalAng;
    bool GroundFound;
    float GroundPosZ;
    CVector CamDiff;

    switch (MovieCamMode)
    {
        case MOVIECAM0:
        {
            CVehicle* pVehicle = FindPlayerVehicle();
            if (!pVehicle)
                return false;

            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }

            if (pVehicle->GetModelIndex() == MODEL_RHINO)
                return false;

            {
                CVector TempSource, TempFront;
                TempSource = Multiply3x3(FindPlayerVehicle()->GetMatrix(), CVector(-1.4f, -2.3f, 0.3f));
                TempSource += FindPlayerVehicle()->GetPosition();
                // its result is unused
                TempFront = FindPlayerVehicle()->GetMatrix().GetForward();

                if (!CWorld::GetIsLineOfSightClear(pVehicle->GetPosition(), TempSource, true, false, false, false, false, false, false))
                    return false;
            }
            TakeControl(pVehicle, CCam::MODE_WHEELCAM, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            return true;
        }
        case MOVIECAM1:
            FixedCoors = FindPlayerCoors();
            Speed = FindPlayerSpeed();
            Speed.z = 0.0f;
            Speed.Normalise();
            FixedCoors += Speed * 20.0f;
            FixedCoors += CVector(Speed.y * 3.0f, -Speed.x * 3.0f, 0.0f);
            if (FindPlayerVehicle())
            {
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                        return false;
                }
            }
            NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + 5.0f, &bIs, NULL);
            if (bIs)
                FixedCoors.z = NewZ + 1.5f;
            else
            {
                NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - 5.0f, &bIs);
                if (bIs)
                    FixedCoors.z = NewZ + 1.5f;
            }

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;
            Diff = FindPlayerCoors() - FixedCoors;
            Diff.z = 0.0f;
            if ((Diff.Magnitude() > 40.0f && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) || Diff.Magnitude() < 4.5f)
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        case MOVIECAM2:
            if (FindPlayerVehicle())
            {
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                        return false;
                }
            }
            FixedCoors = FindPlayerCoors();
            Speed = FindPlayerSpeed();
            Speed.z = 0.0f;
            Speed.Normalise();
            FixedCoors += Speed * 16.0f;
            FixedCoors += CVector(Speed.y * 2.5f, -Speed.x * 2.5f, 0.0f);
            NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + 5.0f, &bIs, NULL);
            if (bIs)
                FixedCoors.z = NewZ + 0.5f;
            else
            {
                NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - 5.0f, &bIs);
                if (bIs)
                    FixedCoors.z = NewZ + 0.5f;
            }

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;
            Diff = FindPlayerCoors() - FixedCoors;
            Diff.z = 0.0f;
            if ((Diff.Magnitude() > 29.0f && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) || Diff.Magnitude() < 2.0f)
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            Scene.camera->setNearPlane(0.15f);

            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        case MOVIECAM3:
            FixedCoors = FindPlayerCoors();
            Speed = FindPlayerSpeed();
            Speed.z = 0.0f;
            Speed.Normalise();
            FixedCoors += Speed * 30.0f;
            FixedCoors += CVector(Speed.y * 8.0f, -Speed.x * 8.0f, 0.0f);
            FixedCoors.z += 16.0f;

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

            if (CameraObscuredByWaterLevel())
                return false;

            Scene.camera->setNearPlane(0.15f);
            return true;
        case MOVIECAM5:
            FixedCoors = FindPlayerCoors();
            Speed = FindPlayerSpeed();
            Speed.z = 0.0f;
            Speed.Normalise();
            FixedCoors += Speed * 30.0f;
            FixedCoors += CVector(-Speed.y * 6.0f, Speed.x * 6.0f, 0.0f);
            NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + 5.0f, &bIs, NULL);
            if (bIs)
                FixedCoors.z = NewZ + 3.5f;
            else
            {
                NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - 5.0f, &bIs);
                if (bIs)
                    FixedCoors.z = NewZ + 3.5f;
            }

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        case MOVIECAM6:
            TakeControl(FindPlayerEntity(), CCam::MODE_1STPERSON, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            return true;
        case MOVIECAM7:
        case MOVIECAM8:
            // chase cams for a wanted player
            return false;
        case MOVIECAM15:
        {
            if (!FindPlayerVehicle())
                return false;
            FixedCoors = FindPlayerCoors();
            Speed = FindPlayerSpeed();
            Speed.z = 0.0f;
            Speed.Normalise();
            FixedCoors += Speed * HELI_CAM_DIST_AWAY_ONE;
            FixedCoors.z = FindPlayerCoors().z + 0.5f;
            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                FixedCoors.z += 1.0f;

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;

            CVector CamDiff = FindPlayerCoors() - FixedCoors;
            Diff = FindPlayerCoors() - FixedCoors;
            Diff.z = 0.0f;
            if ((CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_ONE && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) || CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_ONE)
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        case MOVIECAM16:
        {
            if (!FindPlayerVehicle())
                return false;
            FixedCoors = FindPlayerCoors();
            Speed = FindPlayerSpeed();
            Speed.z = 0.0f;
            Speed.Normalise();
            float HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(60.0f);
            Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
            Speed.Normalise();
            FixedCoors += Speed * HELI_CAM_DIST_AWAY_TWO;
            FixedCoors.z = FindPlayerCoors().z - 5.5f;

            bool RoofFound = false;
            float RoofPosZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofFound);
            if (RoofFound == true)
            {
                FixedCoors.z = RoofPosZ + 0.5f;
            }
            else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofPosZ, NULL, NULL))
            {
                float fMinHeightAboveWater = fHeliMinHeightAboveWater;
                if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

                if (FixedCoors.z < RoofPosZ + fMinHeightAboveWater)
                    FixedCoors.z = RoofPosZ + fMinHeightAboveWater;
            }

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;

            CVector CamDiff = FindPlayerCoors() - FixedCoors;
            if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_TWO)
                return false;
            if (CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_TWO)
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        case MOVIECAM17:
        {
            if (!FindPlayerVehicle())
                return false;
            FixedCoors = FindPlayerCoors();
            Speed = FindPlayerSpeed();
            Speed.z = 0.0f;
            Speed.Normalise();
            float HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(190.0f);
            Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
            Speed.Normalise();
            FixedCoors += Speed * HELI_CAM_DIST_AWAY_THREE;
            FixedCoors.z = FindPlayerCoors().z - 1.0f;

            bool RoofFound = false;
            float RoofPosZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofFound);
            if (RoofFound == true)
            {
                FixedCoors.z = RoofPosZ + 0.5f;
            }
            else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofPosZ, NULL, NULL))
            {
                float fMinHeightAboveWater = fHeliMinHeightAboveWater;
                if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

                if (FixedCoors.z < RoofPosZ + fMinHeightAboveWater)
                    FixedCoors.z = RoofPosZ + fMinHeightAboveWater;
            }

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;

            CamDiff = FindPlayerCoors() - FixedCoors;
            Diff = FindPlayerCoors() - FixedCoors;
            Diff.z = 0.0f;
            if ((CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_THREE && DotProduct(FindPlayerSpeed(), Diff) > 0.0f) || CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_THREE)
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        case MOVIECAM18:
        {
            FixedCoors = FindPlayerCoors();
            if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                FixedCoors.z += HELI_CAM_DIST_AWAY_FOUR;
            else
                FixedCoors.z -= HELI_CAM_DIST_AWAY_FOUR;

            Speed = FindPlayerSpeed();
            HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(145.0f);
            Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
            Speed.z = 0.0f;
            Speed.Normalise();
            FixedCoors += Speed * 15.0f;

            GroundFound = false;
            GroundPosZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundFound, NULL);
            if (GroundPosZ == 1.0f)
            {
                if (FixedCoors.z < GroundPosZ)
                    FixedCoors.z = GroundPosZ + 0.5f;
            }
            else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundPosZ, NULL, NULL))
            {
                float fMinHeightAboveWater = fHeliMinHeightAboveWater;
                if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

                if (FixedCoors.z < GroundPosZ + fMinHeightAboveWater)
                    FixedCoors.z = GroundPosZ + fMinHeightAboveWater;
            }

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;

            CVector CamDiff = FindPlayerCoors() - FixedCoors;
            if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FOUR)
                return false;
            if (CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FOUR)
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        case MOVIECAM19:
            FixedCoors = FindPlayerCoors();
            if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                FixedCoors.z += 4.0f;
            else
                FixedCoors.z -= 1.0f;

            Speed = FindPlayerSpeed();
            HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(28.0f);
            Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
            Speed.z = 0.0f;
            Speed.Normalise();
            FixedCoors += Speed * 12.5f;

            GroundFound = false;
            GroundPosZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundFound, NULL);
            if (GroundPosZ == 1.0f)
            {
                if (FixedCoors.z < GroundPosZ)
                    FixedCoors.z = GroundPosZ + 0.5f;
            }
            else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundPosZ, NULL, NULL))
            {
                float fMinHeightAboveWater = fHeliMinHeightAboveWater;
                if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

                if (FixedCoors.z < GroundPosZ + fMinHeightAboveWater)
                    FixedCoors.z = GroundPosZ + fMinHeightAboveWater;
            }

            if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(), FixedCoors, true, false, false, false, false, false, false))
                return false;

            CamDiff = FindPlayerCoors() - FixedCoors;
            if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FIVE)
                return false;
            if (CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FIVE)
                return false;

            SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
            TakeControl(FindPlayerEntity(), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        case MOVIECAM20:
            if (Cams[ActiveCam].Process_DW_HeliChaseCam(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_HELI_CHASE, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case MOVIECAM21:
            if (Cams[ActiveCam].Process_DW_CamManCam(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_CAM_MAN, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case MOVIECAM22:
            if (Cams[ActiveCam].Process_DW_BirdyCam(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_BIRDY, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case MOVIECAM23:
            if (Cams[ActiveCam].Process_DW_PlaneSpotterCam(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_PLANE_SPOTTER, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case MOVIECAM24:
            if (Cams[ActiveCam].Process_DW_DogFightCam(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_DOG_FIGHT, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case MOVIECAM25:
            if (Cams[ActiveCam].Process_DW_FishCam(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_FISH, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case MOVIECAMPLANE1:
            if (Cams[ActiveCam].Process_DW_PlaneCam1(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_PLANECAM1, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case MOVIECAMPLANE2:
            if (Cams[ActiveCam].Process_DW_PlaneCam2(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_PLANECAM2, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case MOVIECAMPLANE3:
            if (Cams[ActiveCam].Process_DW_PlaneCam3(true))
            {
                TakeControl(FindPlayerEntity(), CCam::MODE_DW_PLANECAM3, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
                if (CameraObscuredByWaterLevel())
                    return false;
                return true;
            }
            return false;
        case CAM_ON_A_STRING_LAST_RESORT:
            TakeControl(FindPlayerEntity(), CCam::MODE_CAM_ON_A_STRING, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            return true;
    }
    return false;
}

bool CCamera::CameraColDetAndReact(CVector* pSource, CVector* pVecTargetCoords)
{
    bool bCollided = false;
    CVector dest;
    float dist;
    CVector delta = *pSource - *pVecTargetCoords;

    float len = delta.Magnitude();
    float radius = gRadiusScalarForLengthToVehicle * len * gpCamColVars->camRad;

    if (gCurCamColVars >= CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE)
    {
        CEntity* pEntity = CWorld::pIgnoreEntity;
        if (pEntity && pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetVehicleType() == VEHICLE_TYPE_CAR)
        {
            static uint32 DIST_LOWEST_Z_STORED;
            static float DIST_LOWEST_Z;
            if (pEntity->GetModelIndex() != DIST_LOWEST_Z_STORED)
            {
                CColModel& colModel = pEntity->GetColModel();
                CCollisionData* pColData = colModel.GetCollisionData();
                DIST_LOWEST_Z = 100.0f;
                if (pColData)
                {
                    for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
                    {
                        if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < DIST_LOWEST_Z)
                            DIST_LOWEST_Z = pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
                    }
                }
                DIST_LOWEST_Z_STORED = pEntity->GetModelIndex();
            }

            float fCamPosZ = DotProduct(*pVecTargetCoords - pEntity->GetPosition(), pEntity->GetMatrix().GetUp());
            fCamPosZ = CMaths::Max(0.2f, fCamPosZ - DIST_LOWEST_Z);
            if (fCamPosZ > gpCamColVars->maxCamRad)
            {
                if (gpCamColVars->maxCamRad < radius)
                    radius = gpCamColVars->maxCamRad;
            }
            else if (fCamPosZ < radius)
                radius = fCamPosZ;
        }
        else if (pEntity)
        {
            CVector d = CModelInfo::GetBoundingBox(pEntity->m_nModelIndex).GetBoundBoxMax() - CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMin();
            d *= 0.5f;
            float smallestDim = d.x < d.y ? (d.x < d.z ? d.x : d.z) : (d.y < d.z ? d.y : d.z);
            if (smallestDim > gpCamColVars->maxCamRad)
            {
                if (gpCamColVars->maxCamRad < radius)
                    radius = gpCamColVars->maxCamRad;
            }
            else if (smallestDim < radius)
                radius = smallestDim;
        }
    }

    if (radius > gpCamColVars->maxCamRad)
        radius = gpCamColVars->maxCamRad;

    static const float gThinnestCollisionRadiusAllowed = 0.65f;
    float thinRad = gThinnestCollisionRadiusAllowed;

    if (radius < thinRad)
        radius = thinRad;

    float minDist = gpCamColVars->camMinDist;

    if (gCurCamColVars <= CAM_COL_VARS_PLAYER_INSIDE_FAR_RANGE)
    {
        static const float minDistAllowedToPlayer = 0.3f;
        static const float minDistAllowedToPlayer2 = 0.18f;

        float minDistAllowed = minDistAllowedToPlayer;
        if (gCurCamColVars <= CAM_COL_VARS_PLAYER_AIM_WEAP_MELEE)
            minDistAllowed = minDistAllowedToPlayer2;

        CVector delta = *pSource - *pVecTargetCoords;
        float len = delta.Magnitude();

        minDist = minDistAllowed / len;
    }

    bool bIsABike = false;
    static const float gNearestDistToBikeAllowed = 0.05f;
    if (gCurCamColVars >= CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE)
    {
        CEntity* pEntity = CWorld::pIgnoreEntity;
        if (pEntity && pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            bIsABike = true;
            minDist = gNearestDistToBikeAllowed;
        }
    }

    gLastRadiusUsedInCollisionPreventionOfCamera = radius;

    if (TheCamera.ConeCastCollisionResolve(pSource, pVecTargetCoords, &dest, radius, minDist, &dist))
    {
        bCollided = true;
        if (dist <= gpCamColVars->distToModClipping)
        {
            Scene.camera->setNearPlane(gpCamColVars->clippingDistance);
        }
    }

    if (dist < gCurDistForCam)
    {
        gCurDistForCam = dist;
    }
    else
    {
        static CVector gCamPosCached(0.0f, 0.0f, 0.0f);
        static const float gSpeedToConsiderZoomOut = 0.01f;
        static const float gMaxAmountToZoomOutCurDistTForCamCollision = 0.05f;
        CVector d = *pSource - gCamPosCached;
        float len = d.MagnitudeSqr();

        // the move threshold and the cap are per 30 fps frame, scaled by the step, so the camera zooms
        // back out at any frame rate as at 30 fps
        float StepRatio = CTimer::GetTimeStepRatio30();
        if (len > gSpeedToConsiderZoomOut * gSpeedToConsiderZoomOut * StepRatio * StepRatio)
        {
            float moveDelta = gpCamColVars->speedZoomOut * CTimer::GetTimeStep();
            float amountToMove = moveDelta * (dist - gCurDistForCam);
            if (amountToMove > gMaxAmountToZoomOutCurDistTForCamCollision * StepRatio)
                amountToMove = gMaxAmountToZoomOutCurDistTForCamCollision * StepRatio;

            gCurDistForCam += amountToMove;
        }

        gCamPosCached = *pSource;
    }

    if (gCurDistForCam > 1.0f)
        gCurDistForCam = 1.0f;

    *pSource = *pVecTargetCoords + delta * gCurDistForCam;

    if (bIsABike)
    {
        static const float gCollisionTriggerForNearerClipOnBikes = 0.5f;
        if (gCurDistForCam < gCollisionTriggerForNearerClipOnBikes)
        {
            static const float gBikeNearClip = 0.05f;
            Scene.camera->setNearPlane(gBikeNearClip);
        }
    }

    return bCollided;
}

void CCam::Process()
{
    ZoneScopedN("CCam::Process");
    CVector ThisCamsTarget;
    float SpeedVarDesired = 0.0f;
    float Length = 0.0f;
    float SpeedX = 0.0f, SpeedY = 0.0f;
    float TargetOrientation = 0.0f;

    if (CamTargetEntity == NULL)
    {
        CamTargetEntity = TheCamera.pTargetEntity;
        REGISTER_REFERENCE(CamTargetEntity, &CamTargetEntity);
    }

    if (gCrossHair[0].m_type == TARGET_FLIGHT)
    {
        CPlayerPed* player = FindPlayerPed();
        if (!player || !player->m_pMyVehicle || player->m_pMyVehicle->GetModelIndex() != MODEL_HYDRA)
        {
            CWeaponEffects::ClearCrossHairImmediately(0);
        }
    }

    m_iFrameNumWereAt++;
    if (m_iFrameNumWereAt > m_iDoCollisionCheckEveryNumOfFrames)
        m_iFrameNumWereAt = 1;
    m_bCollisionChecksOn = m_iFrameNumWereAt == m_iDoCollisionChecksOnFrameNum;

    if (!m_bCamLookingAtVector)
    {
        if (CamTargetEntity->GetIsTypeVehicle())
        {
            ThisCamsTarget = CamTargetEntity->GetPosition();

            if (CamTargetEntity->GetMatrix().GetForward().x == 0.0f && CamTargetEntity->GetMatrix().GetForward().y == 0.0f)
                TargetOrientation = 0.0f;
            else
                TargetOrientation = CGeneral::GetATanOfXY(CamTargetEntity->GetMatrix().GetForward().x, CamTargetEntity->GetMatrix().GetForward().y);

            CVector TempFront(0.0f, 0.0f, 0.0f);
            TempFront.x = CamTargetEntity->GetMatrix().GetForward().x;
            TempFront.y = CamTargetEntity->GetMatrix().GetForward().y;
            TempFront.Normalise();
            Length = CMaths::Sqrt(TempFront.x * TempFront.x + TempFront.y * TempFront.y);
            if (Length != 0.0f)
            {
                TempFront.x = TempFront.x / Length;
                TempFront.y = TempFront.y / Length;
            }

            SpeedX = TempFront.x * ((CPhysical*)CamTargetEntity)->GetMoveSpeed().x;
            SpeedY = TempFront.y * ((CPhysical*)CamTargetEntity)->GetMoveSpeed().y;

            if (SpeedX + SpeedY > 0.0f)
            {
                SpeedVarDesired = MIN(1.0f, CMaths::Sqrt(SpeedX * SpeedX + SpeedY * SpeedY) / 0.9f);
            }
            else
            {
                SpeedVarDesired = -MIN(0.5f, CMaths::Sqrt(SpeedX * SpeedX + SpeedY * SpeedY) / 1.8f);
            }

            SpeedVar = (1.0f - 0.895f) * SpeedVarDesired + 0.895f * SpeedVar;

            if (DirectionWasLooking != LOOKING_FORWARD && !(CPad::GetPad(0)->GetLookBehindForCar() && !CPad::GetPad(0)->GetLookLeft() && !CPad::GetPad(0)->GetLookRight()))
            {
                TheCamera.m_bCamDirectlyBehind = true;
            }
        }
        else
        {
            if (CamTargetEntity == FindPlayerPed())
            {
                CVector vecTargetPedPos = FindPlayerPed()->GetPosition();
                if (FindPlayerPed()->GetPedIntelligence()->GetTaskClimb())
                    FindPlayerPed()->GetPedIntelligence()->GetTaskClimb()->GetCameraTargetPos(FindPlayerPed(), vecTargetPedPos);

                CVector vecNewPosEstimate, vecNewTrendEstimate;
                float fTimeScaledLevelSmooth, fTimeScaledTrendSmooth;

                if ((vecPedPosEst - vecTargetPedPos).MagnitudeSqr() > 3.0f * 3.0f || CTimer::GetTimeStep() < 0.2f || Using3rdPersonMouseCam() || TheCamera.m_bCamDirectlyBehind ||
                    TheCamera.m_bCamDirectlyInFront)
                {
                    vecNewPosEstimate = vecTargetPedPos;
                    vecNewTrendEstimate = CVector(0.0f, 0.0f, 0.0f);
                }
                else if (FindPlayerPed()->GetPedIntelligence()->GetTaskFighting() && Mode == MODE_AIMWEAPON)
                {
                    fTimeScaledLevelSmooth = CMaths::Pow(PLAYERFIGHT_LEVEL_SMOOTHING_CONST, CTimer::GetTimeStep());
                    vecNewPosEstimate = fTimeScaledLevelSmooth * vecPedPosEst + (1.0f - fTimeScaledLevelSmooth) * vecTargetPedPos;
                    vecNewTrendEstimate = CVector(0.0f, 0.0f, 0.0f);
                }
                else
                {
                    fTimeScaledLevelSmooth = 1.0f - CMaths::Pow(PLAYERPED_LEVEL_SMOOTHING_CONST_INV, CTimer::GetTimeStep());
                    fTimeScaledTrendSmooth = 1.0f - CMaths::Pow(PLAYERPED_TREND_SMOOTHING_CONST_INV, CTimer::GetTimeStep());

                    vecNewPosEstimate = fTimeScaledLevelSmooth * vecTargetPedPos + (1.0f - fTimeScaledLevelSmooth) * (vecPedPosEst + vecPedPosTrend * CTimer::GetTimeStep());
                    vecNewPosEstimate.z = vecTargetPedPos.z;

                    // the trend per step (the test above keeps the step at 0.2 or more), where the original's
                    // Max(1.0f, step) made it a trend per frame above 50 fps; the same at any frame rate as at 30 fps
                    vecNewTrendEstimate = fTimeScaledTrendSmooth * (vecNewPosEstimate - vecPedPosEst) / CTimer::GetTimeStep() + (1.0f - fTimeScaledTrendSmooth) * vecPedPosTrend;
                    vecNewTrendEstimate.z = 0.0f;
                }

                ThisCamsTarget = vecNewPosEstimate;

                vecPedPosEst = vecNewPosEstimate;
                vecPedPosTrend = vecNewTrendEstimate;
            }
            else
            {
                ThisCamsTarget = CamTargetEntity->GetPosition();
            }

            if (CamTargetEntity->GetMatrix().GetForward().x == 0.0f && CamTargetEntity->GetMatrix().GetForward().y == 0.0f)
                TargetOrientation = 0.0f;
            else
                TargetOrientation = CGeneral::GetATanOfXY(CamTargetEntity->GetMatrix().GetForward().x, CamTargetEntity->GetMatrix().GetForward().y);

            SpeedVarDesired = 0.0f;
            SpeedVar = 0.0f;
        }
    }
    else
    {
        ThisCamsTarget = m_cvecCamFixedModeVector;
    }

    DirectionWasLooking = DirectionIsLooking;
    DirectionIsLooking = LOOKING_FORWARD;

    if (&TheCamera.Cams[TheCamera.ActiveCam] == this)
    {
        bool bNotTransitioning = TheCamera.m_uiTransitionState == 0;

        if ((Mode == MODE_CAM_ON_A_STRING || Mode == MODE_1STPERSON || Mode == MODE_BEHINDBOAT || Mode == MODE_BEHINDCAR) && CamTargetEntity->GetIsTypeVehicle())
        {
            bool bIgnoreLeftRight =
                CamTargetEntity && (((CVehicle*)CamTargetEntity)->GetVehicleAppearance() == APR_HELI || ((CVehicle*)CamTargetEntity)->GetVehicleAppearance() == APR_PLANE);

            if (CPad::GetPad(0)->GetLookBehindForCar())
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_BEHIND)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_BEHIND;
            }
            else if (CPad::GetPad(0)->GetLookLeft() && !bIgnoreLeftRight)
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_LEFT)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_LEFT;
            }
            else if (CPad::GetPad(0)->GetLookRight() && !bIgnoreLeftRight)
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_RIGHT)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_RIGHT;
            }
            else
            {
                if (DirectionWasLooking != LOOKING_FORWARD)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_FORWARD;
            }
        }
        else if (Mode == MODE_FOLLOWPED && CamTargetEntity->GetIsTypePed())
        {
            if (CPad::GetPad(0)->GetLookBehindForPed())
            {
                if (DirectionWasLooking != LOOKING_BEHIND && bNotTransitioning)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_BEHIND;
            }
            else
            {
                if (DirectionWasLooking != LOOKING_FORWARD)
                    gCurDistForCam = 1.0f;
                DirectionIsLooking = LOOKING_FORWARD;
            }
        }
        else if (Mode == MODE_AIMWEAPON)
        {
            if (DirectionWasLooking != LOOKING_FORWARD)
                gCurDistForCam = 1.0f;
            DirectionIsLooking = LOOKING_FORWARD;
        }
    }

    if (TheCamera.m_bJust_Switched)
    {
        gCurDistForCam = 1.0f;
        TheCamera.m_bResetOldMatrix = true;
    }

    if (Mode != MODE_BEHINDCAR && Mode != MODE_CAM_ON_A_STRING && Mode != MODE_BEHINDBOAT && Mode != MODE_1STPERSON)
    {
        CPostEffects::SpeedFXDisableForThisFrame();
    }

    gbFirstPersonRunThisFrame = false;

    switch (Mode)
    {
        case MODE_BEHINDCAR:
        case MODE_CAM_ON_A_STRING:
        case MODE_BEHINDBOAT:
            Process_FollowCar_SA(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
            break;
        case MODE_FOLLOWPED:
        {
            static const bool USE_FOLLOWPED_SA_WITH_MOUSE = true;
            if (CCamera::m_bUseMouse3rdPerson && !USE_FOLLOWPED_SA_WITH_MOUSE)
                Process_FollowPedWithMouse(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            else
                Process_FollowPed_SA(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
            break;
        }
        case MODE_SNIPER:
            Process_M16_1stPerson(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            break;
        case MODE_ROCKETLAUNCHER:
            Process_Rocket(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
            break;
        case MODE_ROCKETLAUNCHER_HS:
            Process_Rocket(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, true);
            break;
        case MODE_M16_1STPERSON:
        case MODE_HELICANNON_1STPERSON:
        case MODE_CAMERA:
            Process_M16_1stPerson(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            break;
        case MODE_AIMWEAPON:
        case MODE_AIMWEAPON_FROMCAR:
        case MODE_AIMWEAPON_ATTACHED:
            Process_AimWeapon(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            break;
        case MODE_WHEELCAM:
            Process_WheelCam(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            break;
        case MODE_FIXED:
            Process_Fixed(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            break;
        case MODE_SPECIAL_FIXED_FOR_SYPHON:
            Process_SpecialFixedForSyphon(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            break;
        case MODE_1STPERSON:
            Process_1stPerson(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            break;
        case MODE_PED_DEAD_BABY:
            ProcessPedsDeadBaby();
            TheCamera.m_bPlayerIsInGarage = false;
            TheCamera.m_bJustCameOutOfGarage = false;
            break;
        case MODE_SNIPER_RUNABOUT:
        case MODE_ROCKETLAUNCHER_RUNABOUT:
        case MODE_1STPERSON_RUNABOUT:
        case MODE_M16_1STPERSON_RUNABOUT:
        case MODE_FIGHT_CAM_RUNABOUT:
        case MODE_ROCKETLAUNCHER_RUNABOUT_HS:
            Process_1rstPersonPedOnPC(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
            break;
        case MODE_DW_HELI_CHASE:
            Process_DW_HeliChaseCam(false);
            break;
        case MODE_DW_CAM_MAN:
            Process_DW_CamManCam(false);
            break;
        case MODE_DW_BIRDY:
            Process_DW_BirdyCam(false);
            break;
        case MODE_DW_PLANE_SPOTTER:
            Process_DW_PlaneSpotterCam(false);
            break;
        case MODE_DW_DOG_FIGHT:
            Process_DW_DogFightCam(false);
            break;
        case MODE_DW_FISH:
            Process_DW_FishCam(false);
            break;
        case MODE_DW_PLANECAM1:
            Process_DW_PlaneCam1(false);
            break;
        case MODE_DW_PLANECAM2:
            Process_DW_PlaneCam2(false);
            break;
        case MODE_DW_PLANECAM3:
            Process_DW_PlaneCam3(false);
            break;
        case MODE_ATTACHCAM:
            Process_AttachedCam();
            break;
        default:
            Source = CVector(0.0f, 0.0f, 0.0f);
            Front = CVector(0.0f, 1.0f, 0.0f);
            Up = CVector(0.0f, 0.0f, 1.0f);
            break;
    }

    if (Mode < MODE_DW_HELI_CHASE || Mode > MODE_DW_PLANECAM3)
    {
        gDWLastModeForCineyCam = -1;
    }

    gLastCamMode = Mode;

    CVector VecForBetaAlpha = Source - m_cvecTargetCoorsForFudgeInter;
    float DistOnGround = CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
    m_fTrueBeta = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);
    m_fTrueAlpha = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);

    if (TheCamera.m_uiTransitionState == 0)
    {
        KeepTrackOfTheSpeed(Source, m_cvecTargetCoorsForFudgeInter, Up, m_fTrueAlpha, m_fTrueBeta, FOV);
    }

    LookingBehind = LookingLeft = LookingRight = false;
    SourceBeforeLookBehind = Source;

    if (&TheCamera.Cams[TheCamera.ActiveCam] == this)
    {
        switch (DirectionIsLooking)
        {
            case LOOKING_BEHIND:
                LookBehind();
                break;
            case LOOKING_LEFT:
                LookRight(false);
                break;
            case LOOKING_RIGHT:
                LookRight(true);
                break;
        }

        DirectionWasLooking = DirectionIsLooking;
    }

    if (TheCamera.m_bFOVScript)
    {
        FOV = TheCamera.m_MyFOV;
        TheCamera.m_bFOVScript = false;
    }

    if (TheCamera.m_bVectorMoveScript)
    {
        Source = TheCamera.m_VectorMoveScript;
        TheCamera.m_bVectorMoveScript = false;
    }

    if (TheCamera.m_bVectorTrackScript)
    {
        Front = TheCamera.m_VectorTrackScript - Source;
        Front.Normalise();
        GetVectorsReadyForRW();
        TheCamera.m_bVectorTrackScript = false;
    }
}

bool CCam::LookBehind()
{
    CColPoint colPoint;
    CVector TestVector;
    CVector TargetCoors;

    bool bIsCar = (Mode == MODE_CAM_ON_A_STRING || Mode == MODE_BEHINDBOAT || Mode == MODE_BEHINDCAR) && CamTargetEntity->GetIsTypeVehicle();
    bool bIsPed = CamTargetEntity->GetIsTypePed();
    bool bIsFPCar = Mode == MODE_1STPERSON && CamTargetEntity->GetIsTypeVehicle();

    if (!bIsCar && !bIsFPCar && !bIsPed)
        return false;

    TargetCoors = CamTargetEntity->GetPosition();
    Front = CamTargetEntity->GetPosition() - Source;

    if (bIsCar)
    {
        TargetCoors = gTargetCoordsForLookingBehind;

        LookingBehind = true;

        float GroundDistance = 0.0f;

        if (Mode == MODE_CAM_ON_A_STRING)
            GroundDistance = CA_MAX_DISTANCE;
        else
            GroundDistance = 15.5f;

        Source = CamTargetEntity->GetMatrix().GetForward();

        Source.z += 0.2f;
        Source = TargetCoors + GroundDistance * Source;

        CVector TempSource;
        CVector TempTarget = TargetCoors;

        CWorld::pIgnoreEntity = CamTargetEntity;
        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases((CVehicle*)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TempTarget);

        Front = CamTargetEntity->GetPosition() - Source;
        GetVectorsReadyForRW();

        TheCamera.ImproveNearClip((CVehicle*)CamTargetEntity, NULL, &Source, &TempTarget);
        CWorld::pIgnoreEntity = NULL;
    }

    if (bIsFPCar)
    {
        LookingBehind = true;

        float DistanceInFront = 0.25f;
        Scene.camera->setNearPlane(0.05f);

        Front = CamTargetEntity->GetMatrix().GetForward();
        Front.Normalise();
        if (((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            Source.z -= 0.5f;
        }

        if (((CVehicle*)CamTargetEntity)->GetVehicleAppearance() == APR_BIKE)
        {
            DistanceInFront = 2.3f;
            Source += DistanceInFront * Front;

            Front = -Front;

            GetVectorsReadyForRW();
        }
        else if (((CVehicle*)CamTargetEntity)->GetVehicleAppearance() == APR_HELI)
        {
            Front = -1.0f * CamTargetEntity->GetMatrix().GetUp();
            Up = CamTargetEntity->GetMatrix().GetForward();
            Source += DistanceInFront * Front;
        }
        else
        {
            Source += DistanceInFront * Front;
            Front = -Front;
        }
    }

    if (bIsPed)
    {
        static const float extraPedLookBackDist = 2.0f;

        Source = CVector(-CMaths::Cos(Beta), -CMaths::Sin(Beta), 0.0f);
        Source.z -= DotProduct(((CPed*)CamTargetEntity)->m_vecGroundNormal, Source);
        Source.z += 0.3f;
        Source.Normalise();
        Source = Source * MAX(0.6f, TheCamera.m_fPedZoomSmoothed + extraPedLookBackDist) + TargetCoors;

        // TestTarget and TempSource are unused
        CVector TestTarget;

        CVector TempSource;

        static float gLookBackNearZModSource[3] = {0.6f, 0.0f, 0.0f};
        static float gLookBackNearZModTarget[3] = {0.6f, 0.6f, 0.6f};

        static float gLookBackZModColModSource[3];
        static float gLookBackZModColModTarget[3];
        static float gScaleWhenLookingBackSwimming[3] = {-1.0f, -1.0f, -1.0f};
        static float gExtraHeightWhenLookingBackSwimming[3] = {0.0f, 1.0f, 1.0f};

        int idx = TheCamera.m_nPedZoom - 1;
        float zDeltaSrc = gLookBackNearZModSource[idx];
        float zDeltaDst = gLookBackNearZModTarget[idx];

        if (((CPed*)CamTargetEntity)->GetPedIntelligence()->GetTaskSwim())
        {
            float scale = gScaleWhenLookingBackSwimming[idx];
            float extraHeight = gExtraHeightWhenLookingBackSwimming[idx];

            CVector ToTarget = TargetCoors - Source;
            Source = TargetCoors + ToTarget * scale;
            Source.z += extraHeight;
        }

        Source.z += zDeltaSrc;
        TargetCoors.z += zDeltaDst;

        TheCamera.HandleCameraMotionForDucking((CPed*)CamTargetEntity, &Source, &TargetCoors, false);

        TheCamera.CameraGenericModeSpecialCases((CPed*)CamTargetEntity);
        TheCamera.CameraPedModeSpecialCases((CPed*)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TargetCoors);

        Front = TargetCoors - Source;
        GetVectorsReadyForRW();

        TheCamera.ImproveNearClip(NULL, (CPed*)CamTargetEntity, &Source, &TargetCoors);

        if (TheCamera.m_nPedZoom == ZOOM_ONE && Scene.camera->nearPlane > 0.05f)
        {
            Scene.camera->setNearPlane(0.05f);
        }
    }

    GetVectorsReadyForRW();

    return true;
}

bool CCam::LookRight(bool bIsRight)
{
    bool bIsCar = (Mode == MODE_CAM_ON_A_STRING || Mode == MODE_BEHINDBOAT || Mode == MODE_BEHINDCAR) && CamTargetEntity->GetIsTypeVehicle();
    bool bIsPed = CamTargetEntity->GetIsTypePed();
    bool bIsFPCar = Mode == MODE_1STPERSON && CamTargetEntity->GetIsTypeVehicle();

    float signForLeftRightSwitch = 1.0f;

    if (!bIsRight)
    {
        LookingLeft = true;
        signForLeftRightSwitch = -1.0f;
    }
    else
    {
        LookingRight = true;
    }

    if (!bIsCar && !bIsFPCar && !bIsPed)
        return false;

    if (bIsCar)
    {
        CVector TargetCoors;
        CColPoint colPoint;

        float Offset = HALFPI;

        TargetCoors = CamTargetEntity->GetPosition();

        float GroundDistance = 0.0f;
        if (Mode == MODE_CAM_ON_A_STRING)
        {
            GroundDistance = CA_MAX_DISTANCE;
        }
        else if (Mode == MODE_BEHINDBOAT)
        {
            GroundDistance = 9.0f;
            float BoatLookLeftAndRightOffset = 0.0f;
            if (GetBoatLook_L_R_HeightOffset(BoatLookLeftAndRightOffset) && !CCullZones::Cam1stPersonForPlayer())
            {
                Source.z = TargetCoors.z + BoatLookLeftAndRightOffset;
            }
        }
        else
        {
            GroundDistance = 9.0f;
        }

        CVector CarForward = CamTargetEntity->GetMatrix().GetForward();
        CarForward.Normalise();
        float CarAngle = CGeneral::GetATanOfXY(CarForward.x, CarForward.y) + Offset * signForLeftRightSwitch;

        Source.x = TargetCoors.x + GroundDistance * CMaths::Cos(CarAngle);
        Source.y = TargetCoors.y + GroundDistance * CMaths::Sin(CarAngle);

        CColModel& TargetColModel = CamTargetEntity->GetColModel();
        CVector TempSource;
        CVector TempTarget = TargetCoors;
        float fOriginalHeight = Source.z;

        CWorld::pIgnoreEntity = CamTargetEntity;
        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases((CVehicle*)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TempTarget);
        CWorld::pIgnoreEntity = NULL;

        CVector vecRightSideHeight = CamTargetEntity->GetPosition();
        if (!bIsRight)
            vecRightSideHeight += CamTargetEntity->GetMatrix().GetRight() * TargetColModel.GetBoundBoxMax().x;
        else
            vecRightSideHeight += CamTargetEntity->GetMatrix().GetRight() * TargetColModel.GetBoundBox().m_vecMin.x;

        vecRightSideHeight += CamTargetEntity->GetMatrix().GetUp() * TargetColModel.GetBoundBoxMax().z;
        float fLimitHeight = MIN(fOriginalHeight, MAX(m_cvecTargetCoorsForFudgeInter.z, vecRightSideHeight.z) + 0.1f);
        Source.z = MAX(fLimitHeight, Source.z);

        Front = CamTargetEntity->GetPosition() - Source;
        Front.z += 1.1f;

        if (Mode == MODE_BEHINDBOAT)
            Front.z += 1.2f;

        GetVectorsReadyForRW();
    }
    else if (bIsFPCar)
    {
        if (!bIsRight)
            LookingLeft = true;
        else
            LookingRight = true;

        static const float fpClipInCar = 0.05f;
        Scene.camera->setNearPlane(fpClipInCar);

        if (((CVehicle*)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (((CVehicle*)CamTargetEntity)->pDriver)
            {
                CVector vecShoulderHeight(0.0f, 0.0f, 0.0f);
                CPed* pPed = ((CVehicle*)CamTargetEntity)->pDriver;

                pPed->SetPedPositionInCar();
                pPed->UpdateRwMatrix();
                pPed->UpdateRwFrame();
                pPed->UpdateRpHAnim();

                pPed->GetBonePosition(vecShoulderHeight, BONETAG_NECK, true);

                if (bIsRight)
                    vecShoulderHeight += BOAT_1STPERSON_L_OFFSETX * CamTargetEntity->GetMatrix().GetRight();
                else
                    vecShoulderHeight += BOAT_1STPERSON_R_OFFSETX * CamTargetEntity->GetMatrix().GetRight();
                vecShoulderHeight += BOAT_1STPERSON_LR_OFFSETZ * CamTargetEntity->GetMatrix().GetUp();
                Source = vecShoulderHeight;
            }
            else
            {
                Source.z -= 0.5f;
            }
        }

        if (((CVehicle*)CamTargetEntity)->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            Source -= 0.35f * CamTargetEntity->GetMatrix().GetRight();

        Up = CamTargetEntity->GetMatrix().GetUp();
        Up.Normalise();
        Front = CamTargetEntity->GetMatrix().GetForward();
        Front.Normalise();

        if (bIsRight)
            Front = CrossProduct(Front, Up);
        else
            Front = CrossProduct(Up, Front);

        Front.Normalise();

        if (((CVehicle*)CamTargetEntity)->GetVehicleAppearance() == APR_BIKE)
            Source -= 1.45f * Front;
    }

    return true;
}

// CCamera::m_bUseMouse3rdPerson picks the mouse (scaled by the mouse accelerations) over the pad; a passenger's double
// tap of the target button turns round (FREEAIM_INCAR_TARGET_TAP_TIME)
void CCam::Process_AimWeapon(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    static CVector vecWeaponTargetPos(0.0f, 0.0f, 0.0f);
    CVector vecTargetCoords, vecIdealSource;
    float fStickX, fStickY;
    float StickAlphaOffset = 0.0f;
    float StickBetaOffset;

    if (!CamTargetEntity->GetIsTypePed())
        return;

    if (!((CPed*)CamTargetEntity)->IsPlayer())
        return;

    CPed* pPed = (CPed*)CamTargetEntity;
    CWeaponInfo* pWeaponInfo;
    if (pPed->GetPedIntelligence()->GetTaskUseGun())
        pWeaponInfo = pPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo();
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), 1);

    int nAimType = AIMWEAPON_ONFOOT;
    if (pPed->m_nPedFlags.bInVehicle)
    {
        if (pPed->m_pMyVehicle && (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
        {
            nAimType = AIMWEAPON_ONBIKE;
        }
        else
        {
            nAimType = AIMWEAPON_INCAR;
        }
    }
    else if (pPed->GetPedIntelligence()->GetTaskJetPack())
        nAimType = AIMWEAPON_ONBIKE;
    else if (pPed->GetWeapon()->IsTypeMelee())
        nAimType = AIMWEAPON_MELEE;

    float fDesiredFOV = DEFAULT_FOV;
    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_AK47 || pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_M4)
        fDesiredFOV = AIMWEAPON_RIFLE1_ZOOM;
    else if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_COUNTRYRIFLE)
        fDesiredFOV = AIMWEAPON_RIFLE2_ZOOM;

    if (!TheCamera.m_uiTransitionState)
    {
        if (ResetStatics && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_COUNTRYRIFLE)
        {
            FOV = fDesiredFOV;
        }
        else
        {
            float fRate = CTimer::GetTimeStep() * AIMWEAPON_FOV_ZOOM_RATE;
            if (fDesiredFOV > FOV + fRate)
                FOV += fRate;
            else if (fDesiredFOV < FOV - fRate)
                FOV -= fRate;
            else
                FOV = fDesiredFOV;
        }
    }

    float fAspectR;

    float fAimAngleBeta, fAimAngleAlpha;
    static float FIGHT_AIM_TOWARD_TARGET = 0.0f;
    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
    {
        static float FIGHT_AIM_ANGLE_ALPHA = AIMWEAPON_EXTRA_MELEE_TARGETING_ALPHA;
        static float FIGHT_AIM_ANGLE_BETA = AIMWEAPON_EXTRA_MELEE_TARGETING_BETA;
        float fDesFightAimAngleAlpha = AIMWEAPON_EXTRA_MELEE_TARGETING_ALPHA;
        float fDesFightAimAngleBeta = AIMWEAPON_EXTRA_MELEE_TARGETING_BETA;
        float fDesFightAimTowardTarget = 0.0f;
        if (pPed->GetPedIntelligence()->GetTaskFighting() && pPed->GetMoveState() < PEDMOVE_WALK && pPed->GetWeaponLockOnTarget())
        {
            static float sAimWeaponMeleeLOSCounter = 0.0f;
            if (sAimWeaponMeleeLOSCounter > CTimer::GetTimeStep())
                sAimWeaponMeleeLOSCounter -= CTimer::GetTimeStep();
            else if (sAimWeaponMeleeLOSCounter < -CTimer::GetTimeStep())
                sAimWeaponMeleeLOSCounter += CTimer::GetTimeStep();
            else
            {
                CVector vecTestPos = pPed->GetPosition() + CVector(0.0f, 0.0f, 0.75f);
                CVector vecOffset = CrossProduct(pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition(), CVector(0.0f, 0.0f, 1.0f));
                vecOffset *= 2.0f / CMaths::Max(0.7f, vecOffset.Magnitude());
                if (CWorld::GetIsLineOfSightClear(vecTestPos, vecTestPos + vecOffset, true, true, false, true, false, true, true))
                    sAimWeaponMeleeLOSCounter = 100.0f;
                else
                    sAimWeaponMeleeLOSCounter = -100.0f;
            }

            if (sAimWeaponMeleeLOSCounter >= 0.0f)
            {
                fDesFightAimAngleAlpha = AIMWEAPON_EXTRA_MELEE_FIGHTING_ALPHA;
                fDesFightAimAngleBeta = AIMWEAPON_EXTRA_MELEE_FIGHTING_BETA;
                fDesFightAimTowardTarget = 1.0f;
            }
        }

        if (ResetStatics)
        {
            FIGHT_AIM_ANGLE_ALPHA = fDesFightAimAngleAlpha;
            FIGHT_AIM_ANGLE_BETA = fDesFightAimAngleBeta;
            FIGHT_AIM_TOWARD_TARGET = 0.0f;
        }
        else if (!TheCamera.m_uiTransitionState)
        {
            float fRate = CMaths::Pow(AIMWEAPON_EXTRA_MELEE_ANGLE_RATE, CTimer::GetTimeStep());
            FIGHT_AIM_ANGLE_ALPHA = fRate * FIGHT_AIM_ANGLE_ALPHA + (1.0f - fRate) * fDesFightAimAngleAlpha;
            FIGHT_AIM_ANGLE_BETA = fRate * FIGHT_AIM_ANGLE_BETA + (1.0f - fRate) * fDesFightAimAngleBeta;
            FIGHT_AIM_TOWARD_TARGET = fRate * FIGHT_AIM_TOWARD_TARGET + (1.0f - fRate) * fDesFightAimTowardTarget;
        }

        fAimAngleAlpha = FIGHT_AIM_ANGLE_ALPHA;
        fAimAngleBeta = FIGHT_AIM_ANGLE_BETA;

        fAimAngleBeta = DEGTORAD(fAimAngleBeta);
        fAimAngleAlpha = DEGTORAD(fAimAngleAlpha);
    }
    else
    {
        float fScreenAngle, fScreenPosMult;
        fScreenAngle = (PI / 180.0f) * (FOV * 0.5f);
        fScreenPosMult = (CCamera::m_f3rdPersonCHairMultX - 0.5f) * 2.0f;
        fAimAngleBeta = CMaths::ATan(CMaths::Tan(fScreenAngle) * fScreenPosMult);

        fScreenPosMult = (0.5f - CCamera::m_f3rdPersonCHairMultY) * 2.0f;
        fAspectR = CDraw::GetAspectRatio();
        fAimAngleAlpha = CMaths::ATan(CMaths::Tan(fScreenAngle) * (fScreenPosMult * (1.0f / fAspectR)));

        FIGHT_AIM_TOWARD_TARGET = 0.0f;
    }

    if (ResetStatics)
    {
        TheCamera.ResetDuckingSystem(pPed);

        Rotating = false;
        m_bCollisionChecksOn = true;
        ACQUIRED_FREEAIM_DIRECTION = true;
        ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 60000;
        ACQUIRED_FREEAIM_PEDHEADING = -1001.0f;
        FREEAIM_INCAR_TARGET_TAP_TIME = 0;

        AlphaSpeed = 0.0f;
        BetaSpeed = 0.0f;

        if (!CCamera::m_bUseMouse3rdPerson || pPed->GetWeaponLockOnTarget())
        {
            Alpha = AIMWEAPON_SETTINGS[nAimType][3];

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                Beta = pPed->m_fCurrentHeading - HALFPI - fAimAngleBeta;
                Alpha += CMaths::ASin(CLAMP(pPed->m_pMyVehicle->GetMatrix().GetForward().z, -1.0f, 1.0f));
            }
            else if (!pPed->GetWeaponLockOnTarget())
            {
                Beta = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;

                if (pPed->GetIsStanding())
                {
                    float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
                    Alpha -= CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));

                    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
                        Alpha += CWeapon::ms_fExtinguisherAimAngle;
                }
            }
        }
    }

    if (CTheScripts::fCameraHeadingStepWhenPlayerIsAttached > 0.0f)
    {
        float fDiff = Beta - CTheScripts::fCameraHeadingWhenPlayerIsAttached;
        if (fDiff < 0.0f)
            fDiff += TWOPI;
        float fDiff2 = TWOPI - fDiff;

        // the script's step a frame at 25 fps, a frame being 2.0 of time step
        float fStep = CTheScripts::fCameraHeadingStepWhenPlayerIsAttached * CTimer::GetTimeStep() * 0.5f;
        if (fDiff < fStep || fDiff2 < fStep)
        {
            Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
            CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = 0.0f;
        }
        else if (fDiff > fDiff2)
            Beta += fStep;
        else
            Beta -= fStep;
    }

    vecTargetCoords = ThisCamsTarget;

    float MOVED_Z = vecTargetCoords.z;
    CVector vecCamTargetPosZ;

    pPed->UpdateRpHAnim();

    vecCamTargetPosZ.z = (pPed->GetPosition() + CVector(0.0f, 0.0f, 0.5f)).z + AIMWEAPON_SETTINGS[nAimType][4];
    if (FOV < DEFAULT_FOV)
        vecCamTargetPosZ.z += CMaths::Min(1.0f, (DEFAULT_FOV - FOV) / (DEFAULT_FOV - AIMWEAPON_RIFLE1_ZOOM)) * 0.1f;

    vecTargetCoords.z = vecCamTargetPosZ.z;

    MOVED_Z = vecTargetCoords.z - MOVED_Z;

    float fSide = 0.2f;
    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) && pPed->GetPlayerData()->m_pClothes->HasVisibleNewHairCut(1))
        fSide = 0.3f;
    else if (FOV < DEFAULT_FOV)
        fSide = CMaths::Min(1.0f, (DEFAULT_FOV - FOV) / (DEFAULT_FOV - AIMWEAPON_RIFLE2_ZOOM)) * 0.1f + 0.2f;

    static const bool TEST_POSITION_AIM_CAM_USING_CAM = true;
    if (TEST_POSITION_AIM_CAM_USING_CAM)
    {
        CVector vecTempRight = CrossProduct(Front, Up);
        float fSideMult2;
        fSideMult2 = 1.0f - CMaths::ACos(CMaths::Max(0.0f, CMaths::Min(1.0f, DotProduct(vecTempRight, pPed->GetMatrix().GetRight())))) / HALFPI;
        vecTargetCoords += (fSide * fSideMult2) * vecTempRight;
    }
    else
    {
        vecTargetCoords += fSide * pPed->GetMatrix().GetRight();
    }

    if (pPed->GetWeaponLockOnTarget())
    {
        CVector vecTempTarget(0.0f, 0.0f, 0.0f);
        if (pPed->GetWeaponLockOnTarget()->GetIsTypePed() && pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
            ((CPed*)pPed->GetWeaponLockOnTarget())->GetBonePosition(vecTempTarget, BONETAG_SPINE1, true);
        else
            vecTempTarget = pPed->GetWeaponLockOnTarget()->GetPosition();

        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
        {
            static const float TWEAK_MELEE_TARGETZ = 0.75f;
            vecTempTarget.z += TWEAK_MELEE_TARGETZ * MOVED_Z;
        }

        if (ResetStatics || !pPed->GetPedIntelligence()->GetTaskFighting())
            vecWeaponTargetPos = vecTempTarget;
        else
        {
            float fSmooth = CMaths::Pow(PLAYERFIGHT_LEVEL_SMOOTHING_CONST, CTimer::GetTimeStep());
            vecWeaponTargetPos = fSmooth * vecWeaponTargetPos + (1.0f - fSmooth) * vecTempTarget;
        }
    }

    if (pPed->GetWeaponLockOnTarget())
    {
        CVector vecDelta = vecWeaponTargetPos - vecTargetCoords;
        float fTargetBeta = CMaths::ATan2(-vecDelta.x, vecDelta.y) - HALFPI;
        float fTargetAlpha = CMaths::ATan2(vecDelta.z, vecDelta.Magnitude2D());

        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
        {
            fTargetAlpha *= CMaths::Cos(fAimAngleBeta);
        }
        else
        {
            float fDistToCam = MIN((vecTargetCoords - Source).Magnitude(), AIMWEAPON_SETTINGS[nAimType][0]);
            float fDistToPed = vecDelta.Magnitude();
            float fDistCamToPed = fDistToPed + fDistToCam;

            fAimAngleAlpha *= fDistCamToPed / fDistToPed;
            fAimAngleBeta *= fDistCamToPed / fDistToPed;
        }

        fTargetBeta += fAimAngleBeta;
        fTargetAlpha -= fAimAngleAlpha;

        if (fTargetAlpha < -PI)
            fTargetAlpha += TWOPI;
        else if (fTargetAlpha > PI)
            fTargetAlpha -= TWOPI;

        float fTargetRate = CTimer::GetTimeStep() * AIMWEAPON_TARGET_SENS;
        if (ResetStatics)
            fTargetRate = 1000.0f;

        float fTargetDiff = fTargetAlpha - Alpha;

        if (CMaths::Abs(fTargetDiff) < fTargetRate)
            Alpha = fTargetAlpha;
        else if (fTargetDiff < 0.0f)
            Alpha -= fTargetRate;
        else
            Alpha += fTargetRate;

        if (fTargetBeta - Beta > PI)
            fTargetBeta -= TWOPI;
        else if (fTargetBeta - Beta < -PI)
            fTargetBeta += TWOPI;

        fTargetDiff = fTargetBeta - Beta;

        if (CMaths::Abs(fTargetDiff) < fTargetRate)
            Beta = fTargetBeta;
        else if (fTargetDiff < 0.0f)
            Beta -= fTargetRate;
        else
            Beta += fTargetRate;

        AlphaSpeed = 0.0f;
        BetaSpeed = 0.0f;
    }
    else if (CCamera::m_bUseMouse3rdPerson && !CPad::GetPad(0)->DisablePlayerControls &&
             (CPad::GetPad(0)->GetAmountMouseMoved().x != 0.0f || CPad::GetPad(0)->GetAmountMouseMoved().y != 0.0f))
    {
        rw::V2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();
        float fFOVScale = FOV * 0.0125f;
        // the vertical speed follows the horizontal one (-2.5 against 4.0), not a constant of its own
        fStickY = (vecMouseMovement.y * 4.0f) * fFOVScale * (CCamera::m_fMouseAccelHorzntl * 0.625f);
        fStickX = (vecMouseMovement.x * -2.5f) * fFOVScale * CCamera::m_fMouseAccelHorzntl;

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;

        Beta += fStickX;
        Alpha += fStickY;
    }
    else
    {
        fStickX = -CPad::GetPad(0)->AimWeaponLeftRight(pPed);
        fStickY = CPad::GetPad(0)->AimWeaponUpDown(pPed);

        static const float AIM_WEAPON_STICK_RATE_UP = 0.5f;
        static const float AIM_WEAPON_STICK_RATE_DOWN = 0.8f;
        float fRate = AIM_WEAPON_STICK_RATE_DOWN;

        StickBetaOffset = ((5.0f / 70.0f) * (FOV * 0.0125f)) * CMaths::Abs(fStickX) * fStickX * CTimer::GetTimeStep() * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS;
        StickAlphaOffset = ((FOV * 0.0125f) * (3.0f / 70.0f)) * CMaths::Abs(fStickY) * fStickY * CTimer::GetTimeStep() * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS;

        if (CMaths::Abs(fStickX) < 2.0f && CMaths::Abs(fStickY) < 2.0f)
            fRate = AIM_WEAPON_STICK_RATE_UP;
        fRate = CMaths::Pow(fRate, CTimer::GetTimeStep());

        float fOneMinusRate = 1.0f - fRate;
        BetaSpeed = fRate * BetaSpeed + fOneMinusRate * StickBetaOffset;
        AlphaSpeed = fRate * AlphaSpeed + fOneMinusRate * StickAlphaOffset;
        StickBetaOffset = BetaSpeed;
        StickAlphaOffset = AlphaSpeed;

        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)
        {
            if (CPad::GetPad(0)->TargetJustDown())
            {
                static const float fTargetTapTime = 500.0f;
                if ((float)(CTimer::GetTimeInMilliseconds() - FREEAIM_INCAR_TARGET_TAP_TIME) < fTargetTapTime)
                {
                    StickBetaOffset = PI;
                    StickAlphaOffset = 0.0f;
                }
                else
                    FREEAIM_INCAR_TARGET_TAP_TIME = CTimer::GetTimeInMilliseconds();
            }
        }
        else if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
        {
            if (fStickX != 0.0f || fStickY != 0.0f)
                ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 0;
            else if (!CPad::GetPad(0)->GetWeapon((CPlayerPed*)pPed))
                ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER += CTimer::GetTimeElapsedInMilliseconds();

            if (ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER > ACQUIRED_FREEAIM_STATIC_LIM_A)
            {
                ACQUIRED_FREEAIM_DIRECTION = false;
                ACQUIRED_FREEAIM_PEDHEADING = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;
            }
            else if (ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER > ACQUIRED_FREEAIM_STATIC_LIM_B)
            {
                float fAngleDiff = pPed->m_fCurrentHeading - HALFPI - fAimAngleBeta - Beta;
                if (fAngleDiff > TWOPI)
                    fAngleDiff -= TWOPI;
                else if (fAngleDiff < -TWOPI)
                    fAngleDiff += TWOPI;

                if (fAngleDiff < (PI / 6.0f))
                {
                    ACQUIRED_FREEAIM_DIRECTION = false;
                    ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = ACQUIRED_FREEAIM_STATIC_LIM_A + 1;
                    ACQUIRED_FREEAIM_PEDHEADING = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;
                }
                else
                    ACQUIRED_FREEAIM_DIRECTION = true;
            }
            else
            {
                ACQUIRED_FREEAIM_DIRECTION = true;

                if (CPad::GetPad(0)->GetWeapon((CPlayerPed*)pPed))
                    ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 0;
            }
        }

        if (!ACQUIRED_FREEAIM_DIRECTION)
        {
            float fTargetBeta = pPed->m_fCurrentHeading - HALFPI;
            if (ACQUIRED_FREEAIM_PEDHEADING < -1000.0f)
                ACQUIRED_FREEAIM_PEDHEADING = fTargetBeta;
            else
                fTargetBeta = ACQUIRED_FREEAIM_PEDHEADING;

            if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) && pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
            {
                pPed->m_fCurrentHeading = pPed->m_fDesiredHeading = ACQUIRED_FREEAIM_PEDHEADING + HALFPI;
                pPed->SetHeading(pPed->m_fCurrentHeading);
                pPed->UpdateRwMatrix();
            }

            fTargetBeta -= fAimAngleBeta;

            float fTargetRate = CTimer::GetTimeStep() * AIMWEAPON_FREETARGET_SENS;
            float fCloseEnoughRange = 0.0f;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
            {
                fTargetRate *= AIMWEAPON_DRIVE_SENS_MULT;
                fCloseEnoughRange = AIMWEAPON_DRIVE_CLOSE_ENOUGH;
            }

            if (fTargetBeta - Beta > PI)
                fTargetBeta -= TWOPI;
            else if (fTargetBeta - Beta < -PI)
                fTargetBeta += TWOPI;

            float fTargetDiff = fTargetBeta - Beta;
            if (fCloseEnoughRange > 0.0f)
            {
                if (fTargetDiff > fCloseEnoughRange)
                    fTargetDiff -= fCloseEnoughRange;
                else if (fTargetDiff < -fCloseEnoughRange)
                    fTargetDiff += fCloseEnoughRange;
                else
                    fTargetDiff = 0.0f;
            }

            if (CMaths::Abs(fTargetDiff) < fTargetRate)
            {
                Beta += fTargetDiff;
                ACQUIRED_FREEAIM_DIRECTION = true;
            }
            else if (fTargetDiff < 0.0f)
                Beta -= fTargetRate;
            else
                Beta += fTargetRate;

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
            {
                float fTargetAlpha = CMaths::ASin(CLAMP(pPed->m_pMyVehicle->GetMatrix().GetForward().z, -1.0f, 1.0f));
                fTargetAlpha += AIMWEAPON_SETTINGS[nAimType][3];
                if (fTargetAlpha - Alpha > PI)
                    fTargetAlpha -= TWOPI;
                else if (fTargetAlpha - Alpha < -PI)
                    fTargetAlpha += TWOPI;
                fTargetDiff = fTargetAlpha - Alpha;

                if (fTargetDiff > fCloseEnoughRange)
                    fTargetDiff -= fCloseEnoughRange;
                else if (fTargetDiff < -fCloseEnoughRange)
                    fTargetDiff += fCloseEnoughRange;
                else
                    fTargetDiff = 0.0f;

                if (CMaths::Abs(fTargetDiff) < fTargetRate)
                    Alpha += fTargetDiff;
                else if (fTargetDiff < 0.0f)
                    Alpha -= fTargetRate;
                else
                    Alpha += fTargetRate;
            }
            else
            {
                Alpha += StickAlphaOffset;
            }
        }
        else
        {
            ACQUIRED_FREEAIM_PEDHEADING = -1001.0f;
            Beta += StickBetaOffset;
            Alpha += StickAlphaOffset;
        }
    }

    ClipBeta();

    if (Alpha > AIMWEAPON_SETTINGS[nAimType][5])
        Alpha = AIMWEAPON_SETTINGS[nAimType][5];
    else if (Alpha < -AIMWEAPON_SETTINGS[nAimType][6])
        Alpha = -AIMWEAPON_SETTINGS[nAimType][6];

    float fDefaultDistFromPed = AIMWEAPON_SETTINGS[nAimType][0];
    if (Alpha > 0.0f)
        fDefaultDistFromPed += AIMWEAPON_SETTINGS[nAimType][1] * CMaths::Cos(MIN(HALFPI, Alpha * AIMWEAPON_SETTINGS[nAimType][2]));
    else
        fDefaultDistFromPed += AIMWEAPON_SETTINGS[nAimType][1] * CMaths::Cos(Alpha);

    Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));
    Source = vecTargetCoords - fDefaultDistFromPed * Front;

    TheCamera.HandleCameraMotionForDuckingDuringAim(pPed, &Source, &vecTargetCoords, false);

    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    CCamera::SetColVarsAimWeapon(nAimType);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        TheCamera.CameraGenericModeSpecialCases(pPed);
        TheCamera.CameraPedAimModeSpecialCases(pPed);
        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);
        TheCamera.ImproveNearClip(NULL, pPed, &Source, &vecTargetCoords);
    }

    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;

    if (FIGHT_AIM_TOWARD_TARGET > 0.0f && pPed->GetWeaponLockOnTarget())
    {
        CVector vecTempTarget = (1.0f - FIGHT_AIM_TOWARD_TARGET * 0.5f) * vecTargetCoords + (FIGHT_AIM_TOWARD_TARGET * 0.5f) * vecWeaponTargetPos;
        Front = vecTempTarget - Source;
        Front.Normalise();
    }

    GetVectorsReadyForRW();

    if ((!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking) && pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE &&
        !pPed->m_nPedFlags.bInVehicle)
    {
        float CamDirection = -101.0f;
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_SPRAYCAN)
            CamDirection = CMaths::ATan2(-Front.x, Front.y) - fAimAngleBeta;
        else if (pPed->GetWeaponLockOnTarget())
        {
            CVector vecDelta = pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition();
            CamDirection = CMaths::ATan2(-vecDelta.x, vecDelta.y);
        }
        else if (ACQUIRED_FREEAIM_DIRECTION)
            CamDirection = CMaths::ATan2(-Front.x, Front.y) - fAimAngleBeta;

        if (CamDirection > -100.0f)
        {
            pPed->m_fCurrentHeading = CamDirection + fTweakPedAimDirn;
            pPed->m_fDesiredHeading = CamDirection + fTweakPedAimDirn;
            pPed->SetHeading(CamDirection);
            pPed->UpdateRwMatrix();
        }

        ((CPlayerPed*)TheCamera.pTargetEntity)->GetPlayerData()->m_fLookPitch = TheCamera.Find3rdPersonQuickAimPitch();
    }

    ResetStatics = false;
}

void CCam::Process_FollowPed_SA(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired, bool bScriptSetAngles)
{
    if (!CamTargetEntity->GetIsTypePed())
        return;

    if (!((CPed*)CamTargetEntity)->IsPlayer())
        return;

    CPed* pPed = (CPed*)CamTargetEntity;
    CPad* pPad = CPad::GetPad(0);

    CVector vecTargetCoords = ThisCamsTarget;

    int32 nType = FOLLOW_PED_OUTSIDE;
    if (CGame::currArea != AREA_MAIN_MAP)
        nType = FOLLOW_PED_INSIDE;

    float distToPlayer = PEDCAM_SET[nType].fBaseCamDist;

    if (!pPed->GetIsStanding() && TheCamera.m_nPedZoom == ZOOM_THREE)
    {
        bool bIsParachuting = pPed->GetPedIntelligence()->GetUsingParachute();
        if (bIsParachuting)
            distToPlayer *= 2.0f;
    }

    float fCamDistance = distToPlayer + TheCamera.m_fPedZoomSmoothed;
    float fMinDistance = PEDCAM_SET[nType].fMinDist;
    float fMinFollowDist = PEDCAM_SET[nType].fMinFollowDist;

    float fUpLimit = PEDCAM_SET[nType].fUpLimit;
    float fDownLimit = PEDCAM_SET[nType].fDownLimit;

    if (fCamDistance > gLastCamDist)
        fMinDistance = fCamDistance;

    gLastCamDist = fCamDistance;

    float fCamAlpha = PEDCAM_SET[nType].fBaseCamZ;
    if (TheCamera.m_nPedZoom == ZOOM_ONE)
        fCamAlpha += m_fTargetZoomOneZExtra;
    else if (TheCamera.m_nPedZoom == ZOOM_TWO)
    {
        if (nType == FOLLOW_PED_INSIDE)
            fCamAlpha += m_fTargetZoomTwoInteriorZExtra;
        else
            fCamAlpha += m_fTargetZoomTwoZExtra;
    }
    else if (TheCamera.m_nPedZoom == ZOOM_THREE)
        fCamAlpha += m_fTargetZoomThreeZExtra;

    float fForceCamAlphaMult = 0.0f;
    float fForceCamBetaMult = 0.0f;

    if (pPed->GetPedIntelligence()->GetTaskSwim())
    {
        fForceCamBetaMult = 1.0f;

        if (pPed->GetPedIntelligence()->GetTaskSwim()->m_nSwimState != SWIM_UNDERWATER)
            fForceCamAlphaMult = SWIM_CAM_ALPHA_FORCE;
    }
    else if (pPed->GetPedIntelligence()->GetTaskJetPack())
    {
        fForceCamBetaMult = 0.5f;
        if (!pPed->GetIsStanding())
            fForceCamAlphaMult = JETPACK_CAM_ALPHA_FORCE;
    }

    if (!TheCamera.m_uiTransitionState)
    {
        float fDesiredFOV = DEFAULT_FOV;
        if (ResetStatics)
            FOV = fDesiredFOV;
        else
        {
            float fRate = CTimer::GetTimeStep() * AIMWEAPON_FOV_ZOOM_RATE;
            if (fDesiredFOV > FOV + fRate)
                FOV += fRate;
            else if (fDesiredFOV < FOV - fRate)
                FOV -= fRate;
            else
                FOV = fDesiredFOV;
        }
    }

    vecTargetCoords.z += PEDCAM_SET[nType].fTargetOffsetZ;
    float fFollowDist = MAX(fCamDistance, fMinFollowDist);

    if (ResetStatics || TheCamera.m_bCamDirectlyBehind || TheCamera.m_bCamDirectlyInFront || bScriptSetAngles)
    {
        if (bScriptSetAngles)
        {
            vecPedPosEst = pPed->GetPosition();
            vecPedPosTrend = CVector(0.0f, 0.0f, 0.0f);

            vecTargetCoords = pPed->GetPosition();
            vecTargetCoords.z += PEDCAM_SET[nType].fTargetOffsetZ;
        }

        TheCamera.ResetDuckingSystem(pPed);

        Rotating = false;
        gForceCamBehindPlayer = false;
        m_bCollisionChecksOn = true;
        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Beta = pPed->GetHeading() - HALFPI;
            if (TheCamera.m_bCamDirectlyInFront)
                Beta += PI;
        }

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;
        Distance = 1000.0f;

        if (fCamDistance == TheCamera.m_fPedZoomBase)
            fCamDistance = TheCamera.m_fPedZoomSmoothed = TheCamera.m_fPedZoomTotal;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = 0.0f;
            if (pPed->GetIsStanding())
            {
                float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
                Alpha -= CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
            }
        }

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));

        m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * Front;
        m_nTargetHistoryTime[0] = CTimer::GetTimeInMilliseconds();
        m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * Front;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
            Alpha = -fCamAlpha;

        if (pPed->GetPedIntelligence()->GetTaskSwim() && pPed->GetPedIntelligence()->GetTaskSwim()->m_nSwimState != SWIM_UNDERWATER)
            Alpha += SWIM_CAM_ALPHA_EXTRA;
        else if (pPed->GetPedIntelligence()->GetTaskJetPack())
            Alpha += JETPACK_CAM_ALPHA_EXTRA;

        CPad::GetPad(0)->ClearMouseHistory();
    }
    else if (pPed->m_pGroundPhysical)
    {
        if ((pPed->m_pGroundPhysical->GetIsTypeVehicle() && ((CVehicle*)pPed->m_pGroundPhysical)->GetVehicleType() == VEHICLE_TYPE_TRAIN) ||
            (pPed->m_pGroundPhysical->m_pAttachToEntity && pPed->m_pGroundPhysical->m_pAttachToEntity->GetIsTypeVehicle() &&
             ((CVehicle*)pPed->m_pGroundPhysical->m_pAttachToEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
        {
            static const float AMOUNT_OF_SPEED_TO_ADD = 0.01f;
            float fMagnitude = pPed->m_pGroundPhysical->GetMoveSpeed().Magnitude();
            fMagnitude = CMaths::Max(0.0f, fMagnitude - AMOUNT_OF_SPEED_TO_ADD) / CMaths::Max(AMOUNT_OF_SPEED_TO_ADD, fMagnitude);
            m_aTargetHistoryPos[0] += fMagnitude * pPed->m_pGroundPhysical->GetMoveSpeed() * CTimer::GetTimeStep();
            m_aTargetHistoryPos[1] += fMagnitude * pPed->m_pGroundPhysical->GetMoveSpeed() * CTimer::GetTimeStep();
        }
    }

    Front = vecTargetCoords - m_aTargetHistoryPos[0];
    Front.Normalise();
    float fTempLength = (vecTargetCoords - m_aTargetHistoryPos[1]).Magnitude();
    if (fTempLength < fCamDistance && fCamDistance > PEDCAM_SET[nType].fMinDist)
        fCamDistance = MAX(fMinDistance, fTempLength);

    float fTargetDiff = 0.0f;
    float fDiffMult = 0.0f;
    float fDiffCap = 0.0f;
    float fTargetBeta = CMaths::ATan2(-Front.x, Front.y) - HALFPI;
    if (fTargetBeta < -PI)
        fTargetBeta += TWOPI;

    float fHeadingBeta = pPed->GetHeading() - HALFPI;
    if (fHeadingBeta - fTargetBeta > PI)
        fHeadingBeta -= TWOPI;
    else if (fHeadingBeta - fTargetBeta < -PI)
        fHeadingBeta += TWOPI;

    if (pPad->GetForceCameraBehindPlayer())
        gForceCamBehindPlayer = true;
    else if (gForceCamBehindPlayer)
    {
        if (pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f || CMaths::Abs(fHeadingBeta - fTargetBeta) < 0.01f || pPad->AimWeaponLeftRight(pPed) || pPad->AimWeaponUpDown(pPed))
            gForceCamBehindPlayer = false;
    }

    static float HEADING_TOWARD_PLAYER_BETA_LIMIT = DEGTORAD(170.0f);
    if (CMaths::Abs(fHeadingBeta - fTargetBeta) < HEADING_TOWARD_PLAYER_BETA_LIMIT || gForceCamBehindPlayer || fForceCamBetaMult != 0.0f)
    {
        fDiffMult = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffBetaSwing;
        fDiffCap = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffBetaSwingCap;
        if (gForceCamBehindPlayer || fForceCamBetaMult != 0.0f)
        {
            static const float FORCE_CAM_SPEED_MULT = 0.5f;
            fDiffMult = MIN(1.0f, fDiffMult * FORCE_CAM_SPEED_MULT);
            static const float FORCE_CAM_CAP_MULT = 2.0f;
            fDiffCap = FORCE_CAM_CAP_MULT * fDiffCap;

            if (fForceCamBetaMult != 0.0f)
            {
                fDiffMult *= fForceCamBetaMult;
                fDiffCap *= fForceCamBetaMult;
            }
        }
        else
        {
            if (pPed->m_pGroundPhysical)
                fDiffMult = MIN(1.0f, fDiffMult * (pPed->GetMoveSpeed() - pPed->m_pGroundPhysical->GetMoveSpeed()).Magnitude());
            else
                fDiffMult = MIN(1.0f, fDiffMult * pPed->GetMoveSpeed().Magnitude());
        }

        fTargetDiff = (fHeadingBeta - fTargetBeta) * fDiffMult;
        if (fTargetDiff > fDiffCap)
            fTargetDiff = fDiffCap;
        else if (fTargetDiff < -fDiffCap)
            fTargetDiff = -fDiffCap;
    }

    fTargetBeta += fTargetDiff;

    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    float fCamControlBetaSpeed = (fTargetBeta - Beta) / MAX(1.0f, CTimer::GetTimeStep());

    float fTargetAlpha = CMaths::ASin(CLAMP(Front.z, -1.0f, 1.0f));
    static float HEADING_TOWARD_PLAYER_FOR_ALPHA = HALFPI;
    static const float HEADING_TOWARD_PLAYER_ALPHA_MAX = 0.34906587f;
    if (CMaths::Abs(fHeadingBeta - fTargetBeta) > HEADING_TOWARD_PLAYER_FOR_ALPHA && pPed->GetMoveSpeed().MagnitudeSqr() > 0.002f)
    {
        float fAlphaLimit = CMaths::Abs(fHeadingBeta - fTargetBeta);
        fAlphaLimit = CMaths::Min(1.0f, (fAlphaLimit - HEADING_TOWARD_PLAYER_FOR_ALPHA) * 1.2f / (PI - HEADING_TOWARD_PLAYER_FOR_ALPHA));
        fAlphaLimit = HALFPI - (HALFPI - HEADING_TOWARD_PLAYER_ALPHA_MAX) * fAlphaLimit;
        static const float HEADING_TOWARD_PLAYER_ALPHA_RATE = 0.9f;
        float fRate = CMaths::Pow(HEADING_TOWARD_PLAYER_ALPHA_RATE, CTimer::GetTimeStep());

        if (fTargetAlpha > fAlphaLimit)
            fTargetAlpha = fTargetAlpha * fRate + fAlphaLimit * (1.0f - fRate);
        else if (fTargetAlpha < -fAlphaLimit)
            fTargetAlpha = fTargetAlpha * fRate - fAlphaLimit * (1.0f - fRate);
    }

    fTargetDiff = 0.0f;
    if (fForceCamAlphaMult != 0.0f || (gForceCamBehindPlayer && pPed->GetIsStanding()))
    {
        float fGroundAlpha = 0.0f;
        if (pPed->GetPedIntelligence()->GetTaskJetPack())
            fGroundAlpha = JETPACK_CAM_ALPHA_EXTRA;
        else if (pPed->GetPedIntelligence()->GetTaskSwim())
            fGroundAlpha = SWIM_CAM_ALPHA_EXTRA;
        else if (pPed->GetIsStanding())
        {
            float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
            fGroundAlpha = -CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
        }

        static const float FORCE_CAM_ALPHA_SPEED_MULT = 1.0f;
        fDiffMult = MIN(1.0f, FORCE_CAM_ALPHA_SPEED_MULT * fDiffMult);
        static const float FORCE_CAM_ALPHA_CAP_MULT = 4.0f;
        fDiffCap = FORCE_CAM_ALPHA_CAP_MULT * fDiffCap;

        if (fForceCamAlphaMult != 0.0f)
        {
            fDiffMult *= fForceCamAlphaMult;
            fDiffCap *= fForceCamAlphaMult;
        }

        fTargetDiff = (fGroundAlpha - fTargetAlpha) * fDiffMult;
        if (fTargetDiff > fDiffCap)
            fTargetDiff = fDiffCap;
        else if (fTargetDiff < -fDiffCap)
            fTargetDiff = -fDiffCap;
    }

    fTargetAlpha += fTargetDiff;
    fTargetAlpha -= fCamAlpha;

    if (fTargetAlpha > fUpLimit)
        fTargetAlpha = fUpLimit;
    else if (fTargetAlpha < -fDownLimit)
        fTargetAlpha = -fDownLimit;

    fDiffMult = CMaths::Pow(PEDCAM_SET[nType].fDiffAlphaRate, CTimer::GetTimeStep());
    fDiffCap = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffAlphaCap;

    fTargetDiff = (1.0f - fDiffMult) * (fTargetAlpha - Alpha);
    if (fTargetDiff > fDiffCap)
        fTargetDiff = fDiffCap;
    else if (fTargetDiff < -fDiffCap)
        fTargetDiff = -fDiffCap;

    float StickBetaOffset = -pPad->AimWeaponLeftRight(pPed);
    float StickAlphaOffset = pPad->AimWeaponUpDown(pPed);

    if (pPed->GetPedIntelligence()->GetTaskUseGun() && pPed->GetPedIntelligence()->GetTaskUseGun()->GetIsFiring() && pPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo() &&
        !pPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (CMaths::Abs(pPad->GetPedWalkLeftRight()) > CMaths::Abs(StickBetaOffset))
            StickBetaOffset = -pPad->GetPedWalkLeftRight();
    }

    if ((StickAlphaOffset != 0.0f || StickBetaOffset != 0.0f) && !pPad->GetPedWalkLeftRight() && !pPad->GetPedWalkUpDown())
    {
        CPed* pPlayerPed = FindPlayerPed(0);
        CVector playerForward = pPlayerPed->GetMatrix().GetForward();
        CVector cameraForward = TheCamera.GetForward();

        if (DotProduct(playerForward, cameraForward) > 0.3f)
        {
            CVector lookAtPos = pPlayerPed->GetPosition() + 5.0f * cameraForward;
            g_ikChainMan.LookAt("FollowPedSA", pPlayerPed, NULL, 1500, -1, &lookAtPos, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
    }

    StickBetaOffset = AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * CMaths::Abs(StickBetaOffset) * StickBetaOffset * ((FOV / 80.0f) * 0.0714285746f);
    StickAlphaOffset = AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * CMaths::Abs(StickAlphaOffset) * StickAlphaOffset * ((FOV / 80.0f) * 0.042857144f);

    if (pPed->GetPedIntelligence()->GetTaskClimb())
    {
        pPed->GetPedIntelligence()->GetTaskClimb()->GetCameraStickModifier(pPed, Alpha, Beta, StickAlphaOffset, StickBetaOffset);
    }
    else if (pPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
    {
        ((CTaskComplexEnterCar*)pPed->GetPedIntelligence()->GetTaskActive())->GetCameraStickModifier(pPed, fCamDistance, Alpha, Beta, StickAlphaOffset, StickBetaOffset);
    }

    fDiffMult = CMaths::Pow(PEDCAM_SET[nType].fDiffBetaRate, CTimer::GetTimeStep());
    fDiffCap = PEDCAM_SET[nType].fDiffBetaCap;

    fCamControlBetaSpeed += StickBetaOffset;

    if (fCamControlBetaSpeed > fDiffCap)
        fCamControlBetaSpeed = fDiffCap;
    else if (fCamControlBetaSpeed < -fDiffCap)
        fCamControlBetaSpeed = -fDiffCap;

    BetaSpeed = (1.0f - fDiffMult) * fCamControlBetaSpeed + fDiffMult * BetaSpeed;

    static const float fPedBetaSpeedMin = 0.0001f;
    if (CMaths::Abs(BetaSpeed) < fPedBetaSpeedMin)
        BetaSpeed = 0.0f;

    if (CCamera::m_bUseMouse3rdPerson && !pPad->DisablePlayerControls)
    {
        StickBetaOffset = (pPad->GetAmountMouseMoved().x * -2.5f) * (FOV / 80.0f) * CCamera::m_fMouseAccelHorzntl;
        Beta += StickBetaOffset;
        BetaSpeed = 0.0f;
    }
    else
    {
        Beta += CTimer::GetTimeStep() * BetaSpeed;
    }

    ClipBeta();

    AlphaSpeed = (1.0f - fDiffMult) * AlphaSpeed + StickAlphaOffset * fDiffMult;

    if (AlphaSpeed > fDiffCap)
        AlphaSpeed = fDiffCap;
    else if (AlphaSpeed < -fDiffCap)
        AlphaSpeed = -fDiffCap;

    static const float fPedAlphaSpeedMin = 0.0001f;
    if (CMaths::Abs(AlphaSpeed) < fPedAlphaSpeedMin)
        AlphaSpeed = 0.0f;

    fTargetAlpha += CTimer::GetTimeStep() * AlphaSpeed;

    if (CCamera::m_bUseMouse3rdPerson && !pPad->DisablePlayerControls)
    {
        // silentpatch: the vertical axis isn't locked during fades
        StickAlphaOffset = (pPad->GetAmountMouseMoved().y * 2.5f) * (FOV / 80.0f) * CCamera::m_fMouseAccelHorzntl;

        AlphaSpeed = 0.0f;
        Alpha += StickAlphaOffset;
    }
    else
    {
        Alpha += fTargetDiff;
    }

    if (Alpha > fUpLimit)
    {
        Alpha = fUpLimit;
        AlphaSpeed = 0.0f;
    }
    else if (Alpha < -fDownLimit)
    {
        Alpha = -fDownLimit;
        AlphaSpeed = 0.0f;
    }

    static float gOldAlpha = -9999.0f;
    static float gAlphaTol = 0.0001f;
    static float gOldBeta = -9999.0f;
    static float gBetaTol = 0.0001f;

    float dA = gOldAlpha - Alpha;
    if (CMaths::Abs(dA) < gAlphaTol)
        Alpha = gOldAlpha;
    gOldAlpha = Alpha;

    float dB = gOldBeta - Beta;
    if (CMaths::Abs(dB) < gBetaTol)
        Beta = gOldBeta;
    gOldBeta = Beta;

    Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));

    GetVectorsReadyForRW();

    // TheCamera.SetCamDirectlyBehind(false) written out
    {
        CCamera* pCam = &TheCamera;
        bool bCamBehind = false;
        pCam->m_bCamDirectlyBehind = bCamBehind;
        if (!bCamBehind)
            pCam->m_bCamDirectlyInFront = false;
    }

    Source = vecTargetCoords - fCamDistance * Front;

    VecTrunc(&Source, 4);

    fTargetAlpha += fCamAlpha;
    m_aTargetHistoryPos[0] =
        vecTargetCoords - fFollowDist * CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha), -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha), CMaths::Sin(fTargetAlpha));
    m_aTargetHistoryPos[1] =
        vecTargetCoords - fCamDistance * CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha), -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha), CMaths::Sin(fTargetAlpha));

    if (pPad->GetForceCameraBehindPlayer() && pPad->AimWeaponLeftRight(NULL))
    {
        float fHeadingDiff = Beta - (pPed->GetCurrentHeading() - HALFPI);

        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;

        if (CMaths::Abs(fHeadingDiff) < CTimer::GetTimeStep() * 0.1f)
            pPed->SetDesiredHeading(Beta + HALFPI);
    }

    TheCamera.HandleCameraMotionForDucking(pPed, &Source, &vecTargetCoords, false);

    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    VecTrunc(&Source, 4);

    CCamera::SetColVarsPed(nType, TheCamera.m_nPedZoom);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        TheCamera.CameraGenericModeSpecialCases(pPed);
        TheCamera.CameraPedModeSpecialCases(pPed);
        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);
        TheCamera.ImproveNearClip(NULL, pPed, &Source, &vecTargetCoords);
        VecTrunc(&Source, 4);
    }

    // TheCamera.SetCamDirectlyBehind(false) written out
    {
        CCamera* pCam = &TheCamera;
        bool bCamBehind = false;
        pCam->m_bCamDirectlyBehind = bCamBehind;
        if (!bCamBehind)
            pCam->m_bCamDirectlyInFront = false;
    }

    VecTrunc(&Source, 4);

    GetVectorsReadyForRW();

    ResetStatics = false;
}

void CCam::Process_FollowCar_SA(const CVector& ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired, bool bScriptSetAngles)
{
    if (!CamTargetEntity->GetIsTypeVehicle())
        return;

    CVehicle* pVehicle = (CVehicle*)CamTargetEntity;
    CVector vecTargetCoords = ThisCamsTarget;
    CPad* pPad = CPad::GetPad(0);

    int32 nType = FOLLOW_CAR_INCAR;

    TheCamera.ApplyVehicleCameraTweaks(pVehicle);

    if (pVehicle->GetModelIndex() == MODEL_RCBANDIT || pVehicle->GetModelIndex() == MODEL_RCBARON || pVehicle->GetModelIndex() == MODEL_RCTIGER ||
        pVehicle->GetModelIndex() == MODEL_RCCAM)
        nType = FOLLOW_CAR_RCCAR;
    else if (pVehicle->GetModelIndex() == MODEL_RCRAIDER || pVehicle->GetModelIndex() == MODEL_RCGOBLIN)
        nType = FOLLOW_CAR_RCHELI;
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        nType = FOLLOW_CAR_ONBIKE;
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        nType = FOLLOW_CAR_INHELI;
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        if (pVehicle->GetModelIndex() == MODEL_HYDRA && ((CAutomobile*)pVehicle)->m_nSuspensionHydraulics >= CPlane::HARRIER_NOZZLE_SWITCH_LIMIT)
            nType = FOLLOW_CAR_INHELI;
        else if (pVehicle->GetModelIndex() == MODEL_VORTEX)
            nType = FOLLOW_CAR_INCAR;
        else
            nType = FOLLOW_CAR_INPLANE;
    }
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT)
        nType = FOLLOW_CAR_INBOAT;

    float fCamDistance = TheCamera.m_fCarZoomSmoothed + CARCAM_SET[nType].fBaseCamDist;

    int PositionInArray = 0;
    TheCamera.GetArrPosForVehicleType(pVehicle->GetVehicleAppearance(), PositionInArray);
    float fCamAlpha = 0.0f;
    if (TheCamera.m_nCarZoom == ZOOM_ONE)
        fCamAlpha = ZmOneAlphaOffset[PositionInArray];
    else if (TheCamera.m_nCarZoom == ZOOM_TWO)
        fCamAlpha = ZmTwoAlphaOffset[PositionInArray];
    else if (TheCamera.m_nCarZoom == ZOOM_THREE)
        fCamAlpha = ZmThreeAlphaOffset[PositionInArray];

    float CarHeight = pVehicle->GetColModel().GetBoundBoxMax().z;
    float CarLength = 2.0f * CMaths::Abs(pVehicle->GetColModel().GetBoundBoxMin().y);

    static float sBlendExtraPos = 0.0f;
    static const float BLEND_EXTRA_POS_RATE = 0.02f;
    if (pVehicle->m_pVehicleBeingTowed)
    {
        if (sBlendExtraPos < 1.0f)
            sBlendExtraPos = CMaths::Min(1.0f, sBlendExtraPos + BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());

        static const float TRAILER_CAMDIST_MULT = 0.5f;
        CarLength += (pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMax() - pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMin()).Magnitude() *
                     TRAILER_CAMDIST_MULT * sBlendExtraPos;
        CarHeight += (CMaths::Max(CarHeight, pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMax().z) - CarHeight) * sBlendExtraPos;

        vecTargetCoords = (1.0f - sBlendExtraPos * 0.5f) * vecTargetCoords + (sBlendExtraPos * 0.5f) * pVehicle->m_pVehicleBeingTowed->GetPosition();
    }
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE || pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
    {
        if (pVehicle->pPassengers[0])
        {
            if (sBlendExtraPos < 1.0f)
                sBlendExtraPos = CMaths::Min(1.0f, sBlendExtraPos + BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());
        }
        else if (sBlendExtraPos > 0.0f)
            sBlendExtraPos = CMaths::Max(0.0f, sBlendExtraPos - BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());

        static const float BIKE_WITH_PASSENGER_HEIGHT_ADD = 0.4f;
        CarHeight += BIKE_WITH_PASSENGER_HEIGHT_ADD * sBlendExtraPos;
    }
    else
    {
        sBlendExtraPos = 0.0f;
    }

    CarLength *= TheCamera.m_VehicleTweakLenMod;

    fCamDistance += CarLength;
    float fMinDistance = CARCAM_SET[nType].fMinDist * CarLength;

    if (pVehicle->GetVehicleAppearance() == APR_HELI)
        vecTargetCoords += pVehicle->GetMatrix().GetUp() * fTestShiftHeliCamTarget * CarHeight;
    else
    {
        float fTargetZMod = CarHeight * CARCAM_SET[nType].fTargetOffsetZ - CARCAM_SET[nType].fBaseCamZ;

        if (fTargetZMod > 0.0f)
        {
            vecTargetCoords.z += fTargetZMod;
            fCamDistance += fTargetZMod;
            static const float TEST_CAM_ALPHA_RAISE_MULT = 0.3f;
            fCamAlpha += TEST_CAM_ALPHA_RAISE_MULT / fCamDistance * fTargetZMod;
        }
    }

    vecTargetCoords.z *= TheCamera.m_VehicleTweakTargetZMod;
    fCamAlpha += TheCamera.m_VehicleTweakPitchMod;

    float fTempMinFollowDist = CARCAM_SET[nType].fMinFollowDist;
    if (TheCamera.m_nCarZoom == ZOOM_ONE && (nType == FOLLOW_CAR_INCAR || nType == FOLLOW_CAR_ONBIKE))
        fTempMinFollowDist *= 0.65f;
    float fFollowDist = MAX(fCamDistance, fTempMinFollowDist);

    CA_MAX_DISTANCE = fCamDistance;
    CA_MIN_DISTANCE = 3.5f;

    if (ResetStatics)
    {
        FOV = DEFAULT_FOV;
    }
    else
    {
        if ((pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR || pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE) &&
            DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) > CAR_FOV_START_SPEED)
            FOV += (DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) - CAR_FOV_START_SPEED) * CTimer::GetTimeStep();

        if (FOV > DEFAULT_FOV)
            FOV = DEFAULT_FOV + (FOV - DEFAULT_FOV) * CMaths::Pow(CAR_FOV_FADE_MULT, CTimer::GetTimeStep());

        if (FOV > 100.0f)
            FOV = 100.0f;
        else if (FOV < DEFAULT_FOV)
            FOV = DEFAULT_FOV;
    }

    if (ResetStatics || TheCamera.m_bCamDirectlyBehind || TheCamera.m_bCamDirectlyInFront)
    {
        ResetStatics = false;
        Rotating = false;
        m_bCollisionChecksOn = true;
        TheCamera.m_bResetOldMatrix = true;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = 0.0f;
            Beta = pVehicle->GetHeading() - HALFPI;
            if (TheCamera.m_bCamDirectlyInFront)
                Beta += PI;
        }

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;
        Distance = 1000.0f;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));

        m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * Front;
        m_nTargetHistoryTime[0] = CTimer::GetTimeInMilliseconds();
        m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * Front;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = -fCamAlpha;
        }
    }

    Front = vecTargetCoords - m_aTargetHistoryPos[0];
    Front.Normalise();

    float fTempLength = (vecTargetCoords - m_aTargetHistoryPos[1]).Magnitude();
    float fTargetDiff = 0.0f;
    float fDiffMult = 0.0f;
    float fDiffCap = 0.0f;

    float fTargetBeta = CMaths::ATan2(-Front.x, Front.y) - HALFPI;
    if (fTargetBeta < -PI)
        fTargetBeta += TWOPI;

    float fHeadingBeta = 0.0f;
    if (pVehicle->GetMoveSpeed().Magnitude2D() > 0.02f)
        fHeadingBeta = CMaths::ATan2(-pVehicle->GetMoveSpeed().x, pVehicle->GetMoveSpeed().y) - HALFPI;
    else
        fHeadingBeta = fTargetBeta;

    if (fHeadingBeta > fTargetBeta + PI)
        fHeadingBeta -= TWOPI;
    else if (fHeadingBeta < fTargetBeta - PI)
        fHeadingBeta += TWOPI;

    {
        fDiffMult = CTimer::GetTimeStep() * CARCAM_SET[nType].fDiffBetaSwing;
        fDiffCap = CTimer::GetTimeStep() * CARCAM_SET[nType].fDiffBetaSwingCap;

        float fAltSpeed = DotProduct(Front, pVehicle->GetMoveSpeed());
        fAltSpeed = (pVehicle->GetMoveSpeed() - fAltSpeed * Front).Magnitude();
        fDiffMult = MIN(1.0f, fDiffMult * fAltSpeed);
    }

    fTargetDiff = fDiffMult * (fHeadingBeta - fTargetBeta);
    if (fTargetDiff > fDiffCap)
        fTargetDiff = fDiffCap;
    else if (fTargetDiff < -fDiffCap)
        fTargetDiff = -fDiffCap;

    fTargetBeta += fTargetDiff;

    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    float fCamControlBetaSpeed = (fTargetBeta - Beta) / CMaths::Max(1.0f, CTimer::GetTimeStep());

    float fTargetAlpha = CMaths::ASin(CLAMP(Front.z, -1.0f, 1.0f));

    if (fTempLength < fCamDistance && fCamDistance > fMinDistance)
        fCamDistance = CMaths::Max(fMinDistance, fTempLength);

    float fAlphaUpLimit = CARCAM_SET[nType].fUpLimit;

    if (pVehicle->GetMoveSpeed().MagnitudeSqr() < 0.2f * 0.2f && (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE || ((CBike*)pVehicle)->nNoOfContactWheels >= 4) &&
        pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI && (pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE || ((CAutomobile*)pVehicle)->nNoOfContactWheels != 0))
    {
        CVector vecTempRight = CrossProduct(pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.Normalise();
        CVector vecTempUp = CrossProduct(vecTempRight, pVehicle->GetMatrix().GetForward());
        vecTempUp.Normalise();

        if (DotProduct(Front, vecTempUp) > 0.0f)
        {
            CColModel& vehCol = pVehicle->GetColModel();
            float fVehicleHeight = pVehicle->GetHeightAboveRoad();
            fVehicleHeight += vecTargetCoords.z - pVehicle->GetPosition().z;

            float fBetaDiff = CMaths::ASin(CMaths::Abs(CMaths::Sin(Beta - (pVehicle->GetHeading() - HALFPI))));
            float fCornerAngle = CMaths::ATan2(vehCol.GetBoundBoxMax().x, -vehCol.GetBoundBoxMin().y);

            static const float STICK_DOWN_WIDTH_ADD = 1.2f;
            static const float STICK_DOWN_LENGTH_ADD = 1.5f;
            static const float STICK_DOWN_DIST_LIMIT_MULT = 1.2f;

            float fVehicleDist;
            if (fBetaDiff > fCornerAngle)
                fVehicleDist = (STICK_DOWN_WIDTH_ADD + vehCol.GetBoundBoxMax().x) / CMaths::Cos(CMaths::Max(0.0f, HALFPI - fBetaDiff));
            else
                fVehicleDist = (STICK_DOWN_LENGTH_ADD - vehCol.GetBoundBoxMin().y) / CMaths::Cos(fBetaDiff);

            fAlphaUpLimit =
                CMaths::Cos(Beta - (pVehicle->GetHeading() - HALFPI)) * CMaths::ATan2(pVehicle->GetMatrix().GetForward().z, pVehicle->GetMatrix().GetForward().Magnitude2D()) +
                CMaths::ATan2(fVehicleHeight, fVehicleDist * STICK_DOWN_DIST_LIMIT_MULT);

            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile*)pVehicle)->nNoOfContactWheels > 1 &&
                CMaths::Abs(DotProduct(pVehicle->GetTurnSpeed(), pVehicle->GetMatrix().GetForward())) < 0.05f)
                fAlphaUpLimit += CMaths::Cos(Beta - (pVehicle->GetHeading() - HALFPI) + HALFPI) *
                                 CMaths::ATan2(pVehicle->GetMatrix().GetRight().z, pVehicle->GetMatrix().GetRight().Magnitude2D());
        }
    }

    fTargetAlpha -= fCamAlpha;

    if (fTargetAlpha > fAlphaUpLimit)
        fTargetAlpha = fAlphaUpLimit;
    else if (fTargetAlpha < -CARCAM_SET[nType].fDownLimit)
        fTargetAlpha = -CARCAM_SET[nType].fDownLimit;

    fDiffCap = CTimer::GetTimeStep() * CARCAM_SET[nType].fDiffAlphaCap;
    fDiffMult = CMaths::Pow(CARCAM_SET[nType].fDiffAlphaRate, CTimer::GetTimeStep());

    fTargetDiff = (1.0f - fDiffMult) * (fTargetAlpha - Alpha);
    if (fTargetDiff > fDiffCap)
        fTargetDiff = fDiffCap;
    else if (fTargetDiff < -fDiffCap)
        fTargetDiff = -fDiffCap;

    float StickBetaOffset = -pPad->AimWeaponLeftRight(NULL);
    float StickAlphaOffset = pPad->AimWeaponUpDown(NULL);

    if (CCamera::m_bUseMouse3rdPerson)
        StickAlphaOffset = 0.0f;

    float fFOVScale = FOV / 80.0f;
    StickBetaOffset = CMaths::Abs(StickBetaOffset) * (fFOVScale / 14.0f) * StickBetaOffset * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS;
    StickAlphaOffset = CMaths::Abs(StickAlphaOffset) * (fFOVScale * (0.6f / 14.0f)) * StickAlphaOffset * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS;

    bool bFixAlphaAngle = true;
    int16 ModelIndex = pVehicle->GetModelIndex();
    // the stick works the hydraulics or the arm only for the driver, a passenger or a spectator looks around
    if (pVehicle->pDriver != FindPlayerPed())
        bFixAlphaAngle = false;
    else if (ModelIndex == MODEL_PACKER || ModelIndex == MODEL_DOZER || ModelIndex == MODEL_DUMPER || ModelIndex == MODEL_CEMENT || ModelIndex == MODEL_ANDROM ||
             ModelIndex == MODEL_HYDRA || ModelIndex == MODEL_TOWTRUCK || ModelIndex == MODEL_FORKLIFT || ModelIndex == MODEL_TRACTOR)
        StickAlphaOffset = 0.0f;
    else if (ModelIndex == MODEL_RCTIGER || pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && (pVehicle->hFlagsLocal & HF_HYDRAULICS_INSTALLED))
    {
        StickBetaOffset = 0.0f;
        StickAlphaOffset = 0.0f;
    }
    else
        bFixAlphaAngle = false;

    if (DirectionIsLooking != LOOKING_FORWARD)
    {
        StickAlphaOffset = 0.0f;
        StickBetaOffset = 0.0f;
    }

    if (nType == FOLLOW_CAR_INCAR && CMaths::Abs(pPad->GetSteeringUpDown()) > 120.0f && pVehicle->pDriver && pVehicle->pDriver->GetPedIntelligence()->GetTaskActive() &&
        pVehicle->pDriver->GetPedIntelligence()->GetTaskActive()->GetTaskType() != CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
    {
        float fStickY = pPad->GetSteeringUpDown();
        StickAlphaOffset += CMaths::Abs(fStickY) * ((FOV / 80.0f) * (0.6f / 14.0f)) * fStickY * AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * 0.5f;
    }

    if (StickAlphaOffset > 0.0f)
        StickAlphaOffset *= 0.5f;

    bool bUsingMouse = false;
    // silentpatch: only when looking forwards, looking left/right/behind the mouse moved the camera up and down
    if (CCamera::m_bUseMouse3rdPerson && DirectionIsLooking == LOOKING_FORWARD && !pPad->DisablePlayerControls)
    {
        float fStickY = pPad->GetAmountMouseMoved().y * 2.0f;
        float fStickX = pPad->GetAmountMouseMoved().x * -2.0f;
        bool bMouseSteering;
        // sa-mp: a passenger doesn't steer, the mouse looks around
        if (pVehicle->pDriver != FindPlayerPed())
            bMouseSteering = false;
        else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            bMouseSteering = CVehicle::m_bEnableMouseFlying;
        else
            bMouseSteering = CVehicle::m_bEnableMouseSteering;

        static float fMouseLookTimer;
        if ((fStickX == 0.0f && fStickY == 0.0f) || (!pPad->GetVehicleMouseLook() && bMouseSteering))
        {
            if (fMouseLookTimer > 0.0f)
            {
                StickAlphaOffset = 0.0f;
                StickBetaOffset = 0.0f;
                BetaSpeed = 0.0f;
                AlphaSpeed = 0.0f;
                fTargetAlpha = Alpha;
                fMouseLookTimer = CMaths::Max(0.0f, fMouseLookTimer - CTimer::GetTimeStep());
                bUsingMouse = true;
            }
        }
        else
        {
            static const float fMouseLookTime = 1.0f;
            StickAlphaOffset = fStickY * (FOV / 80.0f) * CCamera::m_fMouseAccelHorzntl;
            StickBetaOffset = fStickX * (FOV / 80.0f) * CCamera::m_fMouseAccelHorzntl;
            BetaSpeed = 0.0f;
            AlphaSpeed = 0.0f;
            fTargetAlpha = Alpha;
            fMouseLookTimer = fMouseLookTime * 50.0f;
            bUsingMouse = true;
        }
    }

    if (bFixAlphaAngle)
    {
        static const float gStickAlphaFix = 0.05f;
        static bool gAcquiredAlpha = false;

        if (gLastCamMode != MODE_CAM_ON_A_STRING)
            gAcquiredAlpha = false;

        if (!gAcquiredAlpha && CMaths::Abs(fCamAlpha + Alpha) > 0.05f)
            StickAlphaOffset = (-fCamAlpha - Alpha) * gStickAlphaFix;
        else
            gAcquiredAlpha = true;
    }

    StickAlphaOffset *= CARCAM_SET[nType].fStickMult;
    StickBetaOffset *= CARCAM_SET[nType].fStickMult;

    fDiffMult = CMaths::Pow(CARCAM_SET[nType].fDiffBetaRate, CTimer::GetTimeStep());
    fDiffCap = CARCAM_SET[nType].fDiffBetaCap;

    fCamControlBetaSpeed += StickBetaOffset;

    if (fCamControlBetaSpeed > fDiffCap)
        fCamControlBetaSpeed = fDiffCap;
    else if (fCamControlBetaSpeed < -fDiffCap)
        fCamControlBetaSpeed = -fDiffCap;

    BetaSpeed = (1.0f - fDiffMult) * fCamControlBetaSpeed + fDiffMult * BetaSpeed;

    static const float fCarBetaSpeedMin = 0.0001f;
    if (CMaths::Abs(BetaSpeed) < fCarBetaSpeedMin)
        BetaSpeed = 0.0f;

    if (bUsingMouse)
        Beta += StickBetaOffset;
    else
        Beta += CTimer::GetTimeStep() * BetaSpeed;

    if (TheCamera.m_bJustCameOutOfGarage)
        Beta = CGeneral::GetATanOfXY(Front.x, Front.y) + PI;

    ClipBeta();

    if (nType <= FOLLOW_CAR_ONBIKE && fTargetAlpha < Alpha && fTempLength >= fCamDistance)
    {
        int nWheelsOnGround = 0;
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            nWheelsOnGround = ((CAutomobile*)pVehicle)->nNoOfContactWheels;
        else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            nWheelsOnGround = ((CBike*)pVehicle)->nNoOfContactWheels;

        if (nWheelsOnGround > 1)
        {
            static const float CREST_HILL_STICK_MULT = 0.075f;
            StickAlphaOffset += (fTargetAlpha - Alpha) * CREST_HILL_STICK_MULT;
        }
    }

    AlphaSpeed = (1.0f - fDiffMult) * StickAlphaOffset + fDiffMult * AlphaSpeed;

    if (StickAlphaOffset > 0.0f)
        fDiffCap *= 0.5f;

    if (AlphaSpeed > fDiffCap)
        AlphaSpeed = fDiffCap;
    else if (AlphaSpeed < -fDiffCap)
        AlphaSpeed = -fDiffCap;

    static const float fCarAlphaSpeedMin = 0.0001f;
    if (CMaths::Abs(AlphaSpeed) < fCarAlphaSpeedMin)
        AlphaSpeed = 0.0f;

    if (bUsingMouse)
    {
        fTargetAlpha += StickAlphaOffset;
        Alpha += StickAlphaOffset;
    }
    else
    {
        fTargetAlpha += CTimer::GetTimeStep() * AlphaSpeed;
        Alpha += fTargetDiff;
    }

    if (Alpha > fAlphaUpLimit)
    {
        Alpha = fAlphaUpLimit;
        AlphaSpeed = 0.0f;
    }
    else if (Alpha < -CARCAM_SET[nType].fDownLimit)
    {
        Alpha = -CARCAM_SET[nType].fDownLimit;
        AlphaSpeed = 0.0f;
    }

    static float gOldAlpha = -9999.0f;
    static float gAlphaTol = 0.0001f;
    static float gOldBeta = -9999.0f;
    static float gBetaTol = 0.0001f;

    float dA = gOldAlpha - Alpha;
    if (CMaths::Abs(dA) < gAlphaTol)
        Alpha = gOldAlpha;
    gOldAlpha = Alpha;

    float dB = gOldBeta - Beta;
    if (CMaths::Abs(dB) < gBetaTol)
        Beta = gOldBeta;
    gOldBeta = Beta;

    Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));

    VecTrunc(&Source, 4);
    GetVectorsReadyForRW();
    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;

    Source = vecTargetCoords - fCamDistance * Front;
    fTargetAlpha += fCamAlpha;
    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    m_aTargetHistoryPos[2] = m_aTargetHistoryPos[0];
    m_aTargetHistoryPos[0] =
        vecTargetCoords - CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha), -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha), CMaths::Sin(fTargetAlpha)) * fFollowDist;
    m_aTargetHistoryPos[1] =
        vecTargetCoords - CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha), -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha), CMaths::Sin(fTargetAlpha)) * fCamDistance;

    TheCamera.SetColVarsVehicle(nType, TheCamera.m_nCarZoom);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        CWorld::pIgnoreEntity = pVehicle;

        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases(pVehicle);

        bool bTopCast = false;
        if (pVehicle->m_nVehicleFlags.bIsBig)
        {
            gTopSphereCastTest = true;
            bTopCast = true;
        }

        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);
        TheCamera.ImproveNearClip(pVehicle, NULL, &Source, &vecTargetCoords);
        CWorld::pIgnoreEntity = NULL;
        VecTrunc(&Source, 4);
    }

    TheCamera.m_bCamDirectlyBehind = false;
    TheCamera.m_bCamDirectlyInFront = false;
    VecTrunc(&Source, 4);
    GetVectorsReadyForRW();
    gTargetCoordsForLookingBehind = vecTargetCoords;
}

void CCamera::ProcessObbeCinemaCameraCar()
{
    static int32 OldMode = -1;
    static int32 TimeForNext = 0;
    int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
        }

        JustGoneIntoObbeCamera = true;
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfCarCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % 11;
        if (OldMode < 0)
            OldMode = 11 - 1;
        else if (OldMode > 11 - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfCarCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= 11)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % 11;
            if (OldMode < 0)
                OldMode = 11 - 1;
            else if (OldMode > 11 - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        TimeForNext = CTimer::GetTimeInMilliseconds();
        if (InfiniteLoopSafetyCounterTwo >= 11)
        {
            OldMode = 11;
            TryToStartNewCamMode(SequenceOfCarCams[OldMode]);
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::CamControl()
{
    ZoneScopedN("CCamera::CamControl");
    static int16 GameMode;
    static int16 ReqMode, ReqMinZoom, ReqMaxZoom;
    static bool PlaceForFixedWhenSniperFound = false;
    bool NeedToDoAJumpCutForGameCam = false;
    bool TargetIsBoat = FALSE;
    bool PretendPlayerInAGarage = false;
    CVector PlayerFrontVector;
    CVector CenterOfGarage;
    CVector CenterOfDoorOne;
    CVector CenterOfDoorTwo;
    CVector CenterToActiveDoor;
    CVector PlayerPosition;
    CVector DoorFront;
    CVector TheCamPosition;
    CEntity* pDoorWeAreUnder = NULL;
    int DoorWeAreUnder = 0;
    float DistanceCarToDoorOne = 0.0f;
    float DistanceCarToDoorTwo = 0.0f;
    float CamDistanceAwayForGarage = 13.0f;
    int ModeAtStartOfCamControl = Cams[ActiveCam].Mode;
    m_bObbeCinematicPedCamOn = false;
    m_bObbeCinematicCarCamOn = false;
    m_bUseTransitionBeta = FALSE;
    m_bUseSpecialFovTrain = false;
    m_bJustCameOutOfGarage = false;
    m_bTargetJustCameOffTrain = false;
    m_bInATunnelAndABigVehicle = false;
    _pad1f[1] = false;
    JustGoneIntoObbeCamera = false;

    if ((Cams[ActiveCam].CamTargetEntity == NULL) && (pTargetEntity == NULL))
    {
        if (pTargetEntity)
            pTargetEntity->CleanUpOldReference(&pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
    }

    m_iZoneCullFrameNumWereAt++;

    if (m_iZoneCullFrameNumWereAt > m_iCheckCullZoneThisNumFrames)
    {
        m_iZoneCullFrameNumWereAt = 1;
    }
    if (m_iZoneCullFrameNumWereAt == m_iCheckCullZoneThisNumFrames)
    {
        m_bCullZoneChecksOn = true;
    }
    else
    {
        m_bCullZoneChecksOn = false;
    }

    if (m_bCullZoneChecksOn == true)
    {
        if (CCullZones::CamCloseInForPlayer())
        {
            m_bFailedCullZoneTestPreviously = true;
        }
        else
        {
            m_bFailedCullZoneTestPreviously = false;
        }
    }

    if (m_bLookingAtPlayer == true)
    {
        CPad::GetPad(0)->EnableControlsCamera();
        FindPlayerPed()->m_nFlags.bIsVisible = true;
    }

    if (TIMER_NOT_PAUSED)
    {
        if (m_bIdleOn == false)
        {
            float CarTargetCloseHeightOffset = 0.0f;
            float PedTargetCloseHeightOffset = 0.0f;

            if (m_bTargetJustBeenOnTrain == true)
            {
                bool NeedToRestoreCamera = false;

                if ((pTargetEntity->GetIsTypeVehicle()) == false)
                {
                    NeedToRestoreCamera = true;
                }
                else
                {
                    if (((CVehicle*)pTargetEntity)->GetBaseVehicleType() != VEHICLE_TYPE_TRAIN)
                    {
                        NeedToRestoreCamera = true;
                    }
                }

                if (NeedToRestoreCamera)
                {
                    Restore();
                    m_bTargetJustCameOffTrain = true;
                    m_bTargetJustBeenOnTrain = false;
                    SetWideScreenOff();
                }
            }

            if (pTargetEntity->GetIsTypeVehicle())
            {
                if (nCarCamStartMode > 0)
                {
                    bool bCollisionCheckIsStillBad = false;

                    if (bCollisionCheckIsStillBad)
                    {
                    }
                    else
                    {
                        ReqMode = nCarCamStartMode;
                        nCarCamStartMode = -1;
                    }
                }

                if (((CVehicle*)pTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
                {
                    ReqMode = CCam::MODE_BEHINDCAR;
                }
                else
                {
                    if (((CVehicle*)pTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    {
                        if ((pTargetEntity->GetModelIndex()) != MODEL_SKIMMER)
                        {
                            TargetIsBoat = TRUE;
                        }
                    }

                    if ((CPad::GetPad(0)->CycleCameraModeUpJustDown() || CPad::GetPad(0)->CycleCameraModeDownJustDown()) && !m_WideScreenOn && !m_bFailedCullZoneTestPreviously &&
                        (m_bLookingAtPlayer == true || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL))
                    {
                        if (CPad::GetPad(0)->CycleCameraModeUpJustDown())
                            m_nCarZoom -= 1;
                        else
                            m_nCarZoom += 1;

                        if (m_nCarZoom > ZOOM_FIVE)
                            m_nCarZoom = ZOOM_ZERO;
                        else if (m_nCarZoom < ZOOM_ZERO)
                            m_nCarZoom = ZOOM_FIVE;

                        if (m_nCarZoom == ZOOM_FOUR)
                        {
                            if (CPad::GetPad(0)->CycleCameraModeUpJustDown())
                                m_nCarZoom = ZOOM_THREE;
                            else
                                m_nCarZoom = ZOOM_FIVE;
                        }
                        else if (m_nCarZoom == ZOOM_ZERO && m_bDisableFirstPersonInCar)
                        {
                            if (CPad::GetPad(0)->CycleCameraModeUpJustDown())
                                m_nCarZoom = ZOOM_FIVE;
                            else
                                m_nCarZoom = ZOOM_ONE;
                        }
                    }

                    if (m_bFailedCullZoneTestPreviously && m_nCarZoom != ZOOM_FOUR && m_nCarZoom != ZOOM_ZERO)
                    {
                        ReqMode = CCam::MODE_CAM_ON_A_STRING;
                    }
                    int32 iVehicleType = ((CVehicle*)pTargetEntity)->GetBaseVehicleType();

                    if (iVehicleType == VEHICLE_TYPE_BOAT)
                    {
                        if ((pTargetEntity->GetModelIndex()) == MODEL_SKIMMER)
                        {
                            iVehicleType = VEHICLE_TYPE_CAR;
                        }
                    }

                    if (iVehicleType == VEHICLE_TYPE_CAR || iVehicleType == VEHICLE_TYPE_BIKE)
                    {
                        CAttributeZone* pZoneLikeAGarage = NULL;
                        if (iVehicleType == VEHICLE_TYPE_BIKE && CCullZones::CamStairsForPlayer())
                        {
                            if ((pZoneLikeAGarage = CCullZones::FindZoneWithStairsAttributeForPlayer()) != NULL)
                            {
                                PretendPlayerInAGarage = true;
                            }
                        }

                        if (CGarages::IsPointInAGarageCameraZone(pTargetEntity->GetPosition()) || PretendPlayerInAGarage)
                        {
                            CObject *pDoor1, *pDoor2;
                            if ((m_bGarageFixedCamPositionSet == false && m_bLookingAtPlayer == true) || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
                            {
                                if (pToGarageWeAreIn != NULL || pZoneLikeAGarage != NULL)
                                {
                                    PlayerPosition = pTargetEntity->GetPosition();

                                    if (pToGarageWeAreIn != NULL)
                                    {
                                        pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);

                                        if (pDoor1 != NULL)
                                        {
                                            DoorWeAreUnder = 1;
                                            CenterOfDoorOne.x = pDoor1->GetPosition().x;
                                            CenterOfDoorOne.y = pDoor1->GetPosition().y;
                                            CenterOfDoorOne.z = 0;
                                            PlayerPosition.z = 0;
                                            DistanceCarToDoorOne = (PlayerPosition - CenterOfDoorOne).Magnitude();
                                        }
                                        else if (pDoor2 != NULL)
                                        {
                                            if (DoorWeAreUnder == 1)
                                            {
                                                CenterOfDoorTwo.x = pDoor2->GetPosition().x;
                                                CenterOfDoorTwo.y = pDoor2->GetPosition().y;
                                                CenterOfDoorTwo.z = 0;
                                                PlayerPosition.z = 0;
                                                DistanceCarToDoorTwo = (PlayerPosition - CenterOfDoorTwo).Magnitude();
                                                if (DistanceCarToDoorTwo < DistanceCarToDoorOne)
                                                {
                                                    DoorWeAreUnder = 2;
                                                }
                                            }
                                            else
                                            {
                                                DoorWeAreUnder = 2;
                                            }
                                        }
                                        else
                                        {
                                            DoorWeAreUnder = 1;
                                            CenterOfDoorOne.x = pTargetEntity->GetPosition().x;
                                            CenterOfDoorOne.y = pTargetEntity->GetPosition().y;
                                            CenterOfDoorTwo.z = 0;
                                        }
                                    }
                                    else
                                    {
                                        DoorWeAreUnder = 1;
                                        CenterOfDoorOne = Cams[ActiveCam].Source;
                                        CenterOfGarage = PlayerPosition;
                                        if ((CenterOfGarage - CenterOfDoorOne).Magnitude2D() > 15.0f)
                                        {
                                            bool bFoundExitDirn = true;
                                            CVector vecTestExitDirn = pTargetEntity->GetPosition() - CenterOfGarage;
                                            vecTestExitDirn.z = 0.0f;
                                            vecTestExitDirn.Normalise();

                                            float fMaxZoneDim = MAX(ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X),
                                                                    ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));

                                            CVector vecTestExitPos = pTargetEntity->GetPosition() + 2.0f * fMaxZoneDim * vecTestExitDirn;
                                            if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos, true, false, false, false, false, false, true))
                                            {
                                                vecTestExitPos = pTargetEntity->GetPosition() - 2.0f * fMaxZoneDim * vecTestExitDirn;
                                                if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos, true, false, false, false, false, false, true))
                                                {
                                                    bFoundExitDirn = false;
                                                }
                                            }

                                            if (bFoundExitDirn)
                                                CenterOfDoorOne = vecTestExitPos;
                                        }
                                    }

                                    if (pToGarageWeAreIn != NULL)
                                    {
                                        CenterOfGarage = CVector((pToGarageWeAreIn->MinX + pToGarageWeAreIn->MaxX) / 2, (pToGarageWeAreIn->MinY + pToGarageWeAreIn->MaxY) / 2, 0);
                                    }
                                    else
                                    {
                                        CenterOfDoorOne.z = 0.0f;
                                        if (pZoneLikeAGarage == NULL)
                                        {
                                            CenterOfGarage = CVector(pTargetEntity->GetPosition().x, pTargetEntity->GetPosition().y, 0);
                                        }
                                    }

                                    if (DoorWeAreUnder == 1)
                                    {
                                        DoorFront = CenterOfDoorOne - CenterOfGarage;
                                    }
                                    else
                                    {
                                        DoorFront = CenterOfDoorTwo - CenterOfGarage;
                                    }

                                    bool GroundFound;
                                    float GroundZ = 0.0f;
                                    float HeightUp = 3.1f;
                                    PlayerPosition = pTargetEntity->GetPosition();
                                    GroundZ = CWorld::FindGroundZFor3DCoord(PlayerPosition.x, PlayerPosition.y, PlayerPosition.z, &GroundFound, NULL);
                                    if (GroundFound == false)
                                    {
                                        GroundZ = PlayerPosition.z - 0.20f;
                                    }
                                    DoorFront.z = 0;
                                    DoorFront.Normalise();

                                    if (DoorWeAreUnder == 1)
                                    {
                                        if (pToGarageWeAreIn == NULL && pZoneLikeAGarage != NULL)
                                        {
                                            CamDistanceAwayForGarage = 3.75f + 0.7f * MAX(ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X),
                                                                                          ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));
                                            TheCamPosition = CenterOfGarage + CamDistanceAwayForGarage * DoorFront;
                                        }
                                        else
                                        {
                                            TheCamPosition = CenterOfDoorOne + (CamDistanceAwayForGarage * DoorFront);
                                        }
                                    }
                                    else
                                    {
                                        TheCamPosition = CenterOfDoorTwo + (CamDistanceAwayForGarage * DoorFront);
                                    }
                                    TheCamPosition.z = GroundZ + HeightUp;

                                    CVector player;
                                    CVector door1(0, 0, 0);
                                    CVector door2(0, 0, 0);
                                    CVector directionOfDoor1;
                                    CVector directionOfDoor2;
                                    CVector doorDir;

                                    if (pDoor1)
                                    {
                                        door1 = pDoor1->GetRelatedDummy()->GetPosition();
                                        directionOfDoor1 = pDoor1->GetRelatedDummy()->GetMatrix().GetRight();
                                        doorDir = directionOfDoor1;
                                    }

                                    if (pDoor2)
                                    {
                                        door2 = pDoor2->GetRelatedDummy()->GetPosition();
                                        directionOfDoor2 = pDoor2->GetRelatedDummy()->GetMatrix().GetRight();
                                        doorDir = directionOfDoor2;
                                    }

                                    CVector posForCamera;
                                    if (pDoor1)
                                    {
                                        if (pDoor2)
                                            posForCamera = (door2 - door1) * 0.5f + door1;
                                        else
                                            posForCamera = door1;
                                    }
                                    else if (pDoor2)
                                    {
                                        posForCamera = door2;
                                    }
                                    else
                                    {
                                        posForCamera = PlayerPosition;
                                        doorDir = posForCamera - CenterOfGarage;
                                        doorDir.z = 0.0f;
                                        doorDir.Normalise();
                                    }

                                    static float gLenFromDoor = -10.0f;
                                    static float gHeightFromDoor = 2.0f;
                                    TheCamPosition = posForCamera + doorDir * gLenFromDoor;
                                    TheCamPosition.z += gHeightFromDoor;

                                    SetCamPositionForFixedMode((TheCamPosition), CVector(0, 0, 0));

                                    m_bGarageFixedCamPositionSet = true;
                                }
                            }

                            if ((CGarages::CameraShouldBeOutside() || PretendPlayerInAGarage) && m_bGarageFixedCamPositionSet == true &&
                                (m_bLookingAtPlayer == true || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL))
                            {
                                if (pToGarageWeAreIn != NULL || pZoneLikeAGarage != NULL)
                                {
                                    ReqMode = CCam::MODE_FIXED;
                                    m_bPlayerIsInGarage = true;
                                }
                            }
                            else
                            {
                                if (m_bPlayerIsInGarage)
                                {
                                    m_bJustCameOutOfGarage = true;
                                    m_bPlayerIsInGarage = false;
                                }
                                ReqMode = CCam::MODE_CAM_ON_A_STRING;
                            }
                        }
                        else
                        {
                            if (m_bPlayerIsInGarage)
                            {
                                m_bJustCameOutOfGarage = true;
                                m_bPlayerIsInGarage = false;
                            }
                            pDoorWeAreUnder = NULL;
                            m_bGarageFixedCamPositionSet = false;
                            ReqMode = CCam::MODE_CAM_ON_A_STRING;
                        }
                    }
                    else if (iVehicleType == VEHICLE_TYPE_BOAT)
                    {
                        ReqMode = CCam::MODE_BEHINDBOAT;
                    }

                    eVehicleAppearance VehicleApperance = ((CVehicle*)(pTargetEntity))->GetVehicleAppearance();
                    int PositionInArray = 0;
                    GetArrPosForVehicleType(VehicleApperance, PositionInArray);

                    if ((m_nCarZoom == ZOOM_ZERO) && (!m_bPlayerIsInGarage))
                    {
                        m_fCarZoomBase = 0.0f;
                        ReqMode = CCam::MODE_1STPERSON;
                    }
                    else if (m_nCarZoom == ZOOM_ONE)
                        m_fCarZoomBase = ZOOM_ONE_DISTANCE[PositionInArray];
                    else if (m_nCarZoom == ZOOM_TWO)
                        m_fCarZoomBase = ZOOM_TWO_DISTANCE[PositionInArray];
                    else if (m_nCarZoom == ZOOM_THREE)
                        m_fCarZoomBase = ZOOM_THREE_DISTANCE[PositionInArray];

                    if ((m_nCarZoom == ZOOM_FOUR) && (!m_bPlayerIsInGarage))
                    {
                        m_fCarZoomBase = 1.0f;
                    }
                    if (m_fCarZoomTotal == 0.0f)
                        m_fCarZoomTotal = m_fCarZoomBase;

                    if (m_bUseScriptZoomValueCar == true)
                    {
                        if (m_fCarZoomSmoothed < m_fCarZoomValueScript)
                        {
                            m_fCarZoomSmoothed = MIN(m_fCarZoomValueScript, m_fCarZoomSmoothed + CTimer::GetTimeStep() * 0.12f);
                        }
                        else
                        {
                            m_fCarZoomSmoothed = MAX(m_fCarZoomValueScript, m_fCarZoomSmoothed - CTimer::GetTimeStep() * 0.12f);
                        }
                    }
                    else if (m_bFailedCullZoneTestPreviously)
                    {
                        float ZoomedInVal = -0.65f;
                        CarTargetCloseHeightOffset = 0.65f;
                        if (m_fCarZoomSmoothed < ZoomedInVal)
                        {
                            m_fCarZoomSmoothed = MIN(ZoomedInVal, m_fCarZoomSmoothed + CTimer::GetTimeStep() * 0.12f);
                        }
                        else
                        {
                            m_fCarZoomSmoothed = MAX(ZoomedInVal, m_fCarZoomSmoothed - CTimer::GetTimeStep() * 0.12f);
                        }
                    }
                    else
                    {
                        if (m_fCarZoomSmoothed < m_fCarZoomBase)
                        {
                            m_fCarZoomSmoothed = MIN(m_fCarZoomBase, m_fCarZoomSmoothed + CTimer::GetTimeStep() * 0.12f);
                        }
                        else
                        {
                            m_fCarZoomSmoothed = MAX(m_fCarZoomBase, m_fCarZoomSmoothed - CTimer::GetTimeStep() * 0.12f);
                        }

                        if ((m_nCarZoom == ZOOM_THREE) && (m_fCarZoomBase == 0.0f))
                        {
                            m_fCarZoomSmoothed = m_fCarZoomBase;
                        }
                    }

                    WellBufferMe(CarTargetCloseHeightOffset, &(Cams[ActiveCam].m_fCloseInCarHeightOffset), &(Cams[ActiveCam].m_fCloseInCarHeightOffsetSpeed), 0.1f, 0.25f, false);
                }
            }
            else if (pTargetEntity->GetIsTypePed())
            {
                if ((CPad::GetPad(0)->CycleCameraModeUpJustDown() || CPad::GetPad(0)->CycleCameraModeDownJustDown()) && !m_WideScreenOn && !m_bFailedCullZoneTestPreviously &&
                    !_pad1f[0] && (m_bLookingAtPlayer == true || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL))
                {
                    if (CPad::GetPad(0)->CycleCameraModeUpJustDown())
                        m_nPedZoom -= 1;
                    else
                        m_nPedZoom += 1;

                    if (m_nPedZoom > ZOOM_THREE)
                        m_nPedZoom = ZOOM_ONE;
                    else if (m_nPedZoom < ZOOM_ONE)
                        m_nPedZoom = ZOOM_THREE;
                }

                ReqMode = CCam::MODE_FOLLOWPED;

                if (((m_bLookingAtPlayer == true) || (m_bEnable1rstPersonCamCntrlsScript)) && (pTargetEntity->GetIsTypePed()) &&
                    ((m_WideScreenOn == false) || (m_bEnable1rstPersonCamCntrlsScript)) && Cams[0].Using3rdPersonMouseCam() == false)
                {
                    if (FindPlayerPed()->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL &&
                        (CPad::GetPad(0)->LookAroundLeftRight() != 0 || CPad::GetPad(0)->LookAroundUpDown() != 0))
                    {
                    }

                    if (_pad1f[0])
                    {
                        if (CPad::GetPad(0)->GetPedWalkLeftRight() || CPad::GetPad(0)->GetPedWalkUpDown() || CPad::GetPad(0)->GetButtonSquare() ||
                            CPad::GetPad(0)->GetButtonTriangle() || CPad::GetPad(0)->GetButtonCross() || CPad::GetPad(0)->GetButtonCircle() || CPad::GetPad(0)->GetSelect())
                        {
                            _pad1f[0] = false;
                        }
                        else
                        {
                            if ((CTimer::GetTimeInMilliseconds() - m_uiFirstPersonCamLastInputTime) > 2850.0f)
                            {
                                _pad1f[0] = false;
                            }
                            else if (CPad::GetPad(0)->TargetJustDown())
                            {
                                _pad1f[0] = false;
                                _pad1f[1] = true;
                            }
                        }
                    }
                }
                else
                    _pad1f[0] = false;

                if (FindPlayerPed()->IsPedInControl() == false || FindPlayerPed()->GetPlayerData()->m_moveBlendRatio > 0.0f)
                    _pad1f[0] = false;

                if (_pad1f[0])
                {
                    ReqMode = CCam::MODE_1STPERSON;
                    CPad::GetPad(0)->DisableControlsCamera();
                }

                switch (m_nPedZoom)
                {
                    case ZOOM_ONE:
                        m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundOne;
                        break;
                    case ZOOM_THREE:
                        m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundThree;
                        break;
                    case ZOOM_TWO:
                    default:
                        m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundTwo;
                        break;
                }

                if (m_bUseScriptZoomValuePed == true)
                {
                    if (m_fPedZoomSmoothed < m_fPedZoomValueScript)
                        m_fPedZoomSmoothed = MIN(m_fPedZoomValueScript, m_fPedZoomSmoothed + CTimer::GetTimeStep() * 0.12f);
                    else
                        m_fPedZoomSmoothed = MAX(m_fPedZoomValueScript, m_fPedZoomSmoothed - CTimer::GetTimeStep() * 0.12f);
                }
                else if (m_bFailedCullZoneTestPreviously)
                {
                    static const float PedZoomedInVal = 0.5f;
                    PedTargetCloseHeightOffset = 0.7f;
                    if (m_fPedZoomSmoothed < PedZoomedInVal)
                        m_fPedZoomSmoothed = MIN(PedZoomedInVal, m_fPedZoomSmoothed + CTimer::GetTimeStep() * 0.12f);
                    else
                        m_fPedZoomSmoothed = MAX(PedZoomedInVal, m_fPedZoomSmoothed - CTimer::GetTimeStep() * 0.12f);
                }
                else
                {
                    if (m_fPedZoomSmoothed < m_fPedZoomBase)
                        m_fPedZoomSmoothed = MIN(m_fPedZoomBase, m_fPedZoomSmoothed + CTimer::GetTimeStep() * 0.12f);
                    else
                        m_fPedZoomSmoothed = MAX(m_fPedZoomBase, m_fPedZoomSmoothed - CTimer::GetTimeStep() * 0.12f);

                    if (m_nPedZoom == ZOOM_THREE && m_fPedZoomBase == 0.0f)
                    {
                        m_fPedZoomSmoothed = m_fPedZoomBase;
                    }
                }

                WellBufferMe(PedTargetCloseHeightOffset, &(Cams[ActiveCam].m_fCloseInPedHeightOffset), &(Cams[ActiveCam].m_fCloseInPedHeightOffsetSpeed), 0.1f, 0.025f, false);

                CAttributeZone* pZoneLikeAGarage = NULL;
                if (CCullZones::CamStairsForPlayer())
                {
                    if ((pZoneLikeAGarage = CCullZones::FindZoneWithStairsAttributeForPlayer()) != NULL)
                    {
                        PretendPlayerInAGarage = true;
                    }
                }
                if (CGarages::IsPointInAGarageCameraZone(pTargetEntity->GetPosition()) || PretendPlayerInAGarage)
                {
                    if ((m_bGarageFixedCamPositionSet == false) && (m_bLookingAtPlayer == true))
                    {
                        if ((pToGarageWeAreIn != NULL) || (PretendPlayerInAGarage))
                        {
                            if (pToGarageWeAreIn != NULL)
                            {
                                PlayerPosition = pTargetEntity->GetPosition();

                                CObject *pDoor1, *pDoor2;
                                pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);

                                if (pDoor1 != NULL)
                                {
                                    DoorWeAreUnder = 1;
                                    CenterOfDoorOne.x = pDoor1->GetPosition().x;
                                    CenterOfDoorOne.y = pDoor1->GetPosition().y;
                                    CenterOfDoorOne.z = 0;
                                    PlayerPosition.z = 0;
                                    DistanceCarToDoorOne = (PlayerPosition - CenterOfDoorOne).Magnitude();
                                }
                                else if (pDoor2 != NULL)
                                {
                                    if (DoorWeAreUnder == 1)
                                    {
                                        CenterOfDoorTwo.x = pDoor2->GetPosition().x;
                                        CenterOfDoorTwo.y = pDoor2->GetPosition().y;
                                        CenterOfDoorTwo.z = 0;
                                        PlayerPosition.z = 0;
                                        DistanceCarToDoorTwo = (PlayerPosition - CenterOfDoorTwo).Magnitude();
                                        if (DistanceCarToDoorTwo < DistanceCarToDoorOne)
                                        {
                                            DoorWeAreUnder = 2;
                                        }
                                    }
                                    else
                                    {
                                        DoorWeAreUnder = 2;
                                    }
                                }
                                else
                                {
                                    DoorWeAreUnder = 1;
                                    CenterOfDoorOne.x = pTargetEntity->GetPosition().x;
                                    CenterOfDoorOne.y = pTargetEntity->GetPosition().y;
                                    CenterOfDoorTwo.z = 0;
                                }
                            }
                            else
                            {
                                DoorWeAreUnder = 1;
                                CenterOfDoorOne = Cams[ActiveCam].Source;

                                if (pZoneLikeAGarage)
                                {
                                    CenterOfGarage = pZoneLikeAGarage->ZoneDef.FindCenter();
                                    {
                                        bool bFoundExitDirn = true;
                                        CVector vecTestExitDirn = pTargetEntity->GetPosition() - CenterOfGarage;
                                        vecTestExitDirn.z = 0.0f;
                                        vecTestExitDirn.Normalise();

                                        float fMaxZoneDim = MAX(ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X),
                                                                ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));

                                        CVector vecTestExitPos = pTargetEntity->GetPosition() + 2.0f * fMaxZoneDim * vecTestExitDirn;
                                        if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos, true, false, false, false, false, false, true))
                                        {
                                            vecTestExitPos = pTargetEntity->GetPosition() - 2.0f * fMaxZoneDim * vecTestExitDirn;
                                            if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos, true, false, false, false, false, false, true))
                                            {
                                                bFoundExitDirn = false;
                                            }
                                        }

                                        if (bFoundExitDirn)
                                            CenterOfDoorOne = vecTestExitPos;
                                    }
                                }
                            }

                            if (pToGarageWeAreIn != NULL)
                            {
                                CenterOfGarage = CVector((pToGarageWeAreIn->MinX + pToGarageWeAreIn->MaxX) / 2, (pToGarageWeAreIn->MinY + pToGarageWeAreIn->MaxY) / 2, 0);
                            }
                            else
                            {
                                CenterOfDoorOne.z = 0.0f;
                                if (pZoneLikeAGarage == NULL)
                                {
                                    CenterOfGarage = CVector(pTargetEntity->GetPosition().x, pTargetEntity->GetPosition().y, 0);
                                }
                            }

                            if (DoorWeAreUnder == 1)
                            {
                                DoorFront = CenterOfDoorOne - CenterOfGarage;
                            }
                            else
                            {
                                DoorFront = CenterOfDoorTwo - CenterOfGarage;
                            }

                            bool GroundFound;
                            float GroundZ = 0.0f;
                            float HeightUp = 3.1f;
                            PlayerPosition = pTargetEntity->GetPosition();
                            GroundZ = CWorld::FindGroundZFor3DCoord(PlayerPosition.x, PlayerPosition.y, PlayerPosition.z, &GroundFound, NULL);
                            if (GroundFound == false)
                            {
                                GroundZ = PlayerPosition.z - 0.20f;
                            }
                            DoorFront.z = 0;

                            if (DoorWeAreUnder == 1)
                            {
                                if ((pToGarageWeAreIn == NULL) && (PretendPlayerInAGarage))
                                {
                                    DoorFront.Normalise();
                                    if (pZoneLikeAGarage)
                                    {
                                        CamDistanceAwayForGarage = 3.75f + 0.7f * MAX(ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X),
                                                                                      ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));
                                        TheCamPosition = CenterOfGarage + CamDistanceAwayForGarage * DoorFront;
                                    }
                                    else
                                    {
                                        CamDistanceAwayForGarage = 3.75f;
                                        TheCamPosition = CenterOfDoorOne + CamDistanceAwayForGarage * DoorFront;
                                    }
                                }
                                else
                                {
                                    DoorFront.Normalise();
                                    TheCamPosition = CenterOfDoorOne + (CamDistanceAwayForGarage * DoorFront);
                                }
                            }
                            else
                            {
                                DoorFront.Normalise();
                                TheCamPosition = CenterOfDoorTwo + (CamDistanceAwayForGarage * DoorFront);
                            }

                            if ((m_nPedZoom == ZOOM_FOUR) && (!PretendPlayerInAGarage))
                            {
                                TheCamPosition = CenterOfGarage;
                                TheCamPosition.z += FindPlayerPed()->GetPosition().z + 2.1f;
                                if (pToGarageWeAreIn != NULL)
                                {
                                    if (TheCamPosition.z > pToGarageWeAreIn->MaxX)
                                    {
                                        TheCamPosition.z = pToGarageWeAreIn->MaxX;
                                    }
                                }
                            }
                            else
                            {
                                TheCamPosition.z = GroundZ + HeightUp;
                            }

                            SetCamPositionForFixedMode((TheCamPosition), CVector(0, 0, 0));
                            m_bGarageFixedCamPositionSet = true;
                        }

                        CVector player;
                        CVector door1(0, 0, 0);
                        CVector door2(0, 0, 0);
                        CVector directionOfDoor1;
                        CVector directionOfDoor2;
                        CVector doorDir;

                        if (pToGarageWeAreIn != NULL)
                        {
                            CObject *pDoor1, *pDoor2;
                            pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);

                            if (pDoor1)
                            {
                                door1 = pDoor1->GetRelatedDummy()->GetPosition();
                                directionOfDoor1 = pDoor1->GetRelatedDummy()->GetMatrix().GetRight();
                                doorDir = directionOfDoor1;
                            }

                            if (pDoor2)
                            {
                                door2 = pDoor2->GetRelatedDummy()->GetPosition();
                                directionOfDoor2 = pDoor2->GetRelatedDummy()->GetMatrix().GetRight();
                                doorDir = directionOfDoor2;
                            }

                            CVector posForCamera;
                            if (pDoor1)
                            {
                                if (pDoor2)
                                    posForCamera = (door2 - door1) * 0.5f + door1;
                                else
                                    posForCamera = door1;
                            }
                            else if (pDoor2)
                            {
                                posForCamera = door2;
                            }
                            else
                            {
                                posForCamera = PlayerPosition;
                                doorDir = posForCamera - CenterOfGarage;
                                doorDir.z = 0.0f;
                                doorDir.Normalise();
                            }

                            static float gLenFromDoor = -10.0f;
                            static float gHeightFromDoor = 2.0f;
                            TheCamPosition = posForCamera + doorDir * gLenFromDoor;
                            TheCamPosition.z += gHeightFromDoor;

                            SetCamPositionForFixedMode((TheCamPosition), CVector(0, 0, 0));
                            m_bGarageFixedCamPositionSet = true;
                        }
                    }

                    if (((CGarages::CameraShouldBeOutside() || (PretendPlayerInAGarage)) && (m_bLookingAtPlayer == true) && (m_bGarageFixedCamPositionSet == true)))
                    {
                        if ((pToGarageWeAreIn != NULL) || (PretendPlayerInAGarage))
                        {
                            ReqMode = CCam::MODE_FIXED;
                            m_bPlayerIsInGarage = true;
                        }
                    }
                    else
                    {
                        if (m_bPlayerIsInGarage)
                        {
                            m_bJustCameOutOfGarage = true;
                            m_bPlayerIsInGarage = false;
                        }
                        ReqMode = CCam::MODE_FOLLOWPED;
                    }
                }
                else
                {
                    if (m_bPlayerIsInGarage)
                    {
                        m_bJustCameOutOfGarage = true;
                        m_bPlayerIsInGarage = false;
                    }
                    m_bGarageFixedCamPositionSet = false;
                }

                if (!CPad::GetPad(0)->GetTarget() && PlayerWeaponMode.Mode != CCam::MODE_NONE && PlayerWeaponMode.Mode != CCam::MODE_HELICANNON_1STPERSON &&
                    PlayerWeaponMode.Mode != CCam::MODE_AIMWEAPON_FROMCAR && PlayerWeaponMode.Mode != CCam::MODE_AIMWEAPON_ATTACHED &&
                    !(PlayerWeaponMode.Mode == CCam::MODE_CAMERA && FindPlayerPed()->m_pAttachToEntity))
                {
                    ClearPlayerWeaponMode();
                }

                if (m_PlayerMode.Mode != CCam::MODE_NONE)
                {
                    ReqMode = m_PlayerMode.Mode;
                }

                if ((PlayerWeaponMode.Mode != CCam::MODE_NONE) && (PretendPlayerInAGarage == false))
                {
                    if (PlayerWeaponMode.Mode == CCam::MODE_SNIPER || PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER || PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
                        PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON || PlayerWeaponMode.Mode == CCam::MODE_HELICANNON_1STPERSON ||
                        PlayerWeaponMode.Mode == CCam::MODE_SNIPER || PlayerWeaponMode.Mode == CCam::MODE_CAMERA || Cams[ActiveCam].GetWeaponFirstPersonOn())
                    {
                        if ((CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState()) == PED_SEEK_CAR)
                        {
                            if ((ReqMode != CCam::MODE_TOP_DOWN_PED) && (!(Cams[ActiveCam].GetWeaponFirstPersonOn())))
                            {
                                ReqMode = CCam::MODE_FOLLOWPED;
                            }
                            else
                            {
                                ReqMode = PlayerWeaponMode.Mode;
                            }
                        }
                        else
                        {
                            ReqMode = PlayerWeaponMode.Mode;
                        }
                    }
                    else if (ReqMode != CCam::MODE_TOP_DOWN_PED)
                    {
                        float CrimToPlayerDist = 0.0f;
                        float PlayerToCamDistance = 0.0f;
                        static const float MinDistBetweenPlayerDeadCrim = 3.0f;
                        static const float MinDistBetweenPlayerAliveCrim = 1.5f;
                        static const float MaxDistBetweenPlayerCrim = 4.0f;
                        static const float SpecialFixedCamDist = 4.0f;
                        static const float MaxPlayerToCameraDist = 10.0f;

                        float PlayerToCrimAngle = 0.0f;
                        float PlayerToCamAngle = 0.0f;
                        bool TargetDyingOrDead = false;
                        CVector PlayerPos = pTargetEntity->GetPosition();
                        CVector PlayerToCrimVector = m_cvecAimingTargetCoors - PlayerPos;
                        CVector PlayerToCamVector = Cams[ActiveCam].Source - PlayerPos;

                        if ((m_bPlayerIsInGarage == false) || (PretendPlayerInAGarage == false))
                        {
                            float DistToUseRePedStatus = 0.0f;
                            if (FindPlayerPed()->GetWeaponLockOnTarget() || FindPlayerPed()->GetPlayerData()->m_bFreeAiming)
                            {
                                if (FindPlayerPed()->GetWeaponLockOnTarget() && FindPlayerPed()->GetWeaponLockOnTarget()->GetIsTypePed() &&
                                    (((CPed*)FindPlayerPed()->GetWeaponLockOnTarget())->GetPedState() == PED_DEAD ||
                                     ((CPed*)FindPlayerPed()->GetWeaponLockOnTarget())->GetPedState() == PED_DIE))
                                {
                                    TargetDyingOrDead = true;
                                    DistToUseRePedStatus = MinDistBetweenPlayerDeadCrim;
                                }
                                CrimToPlayerDist = CMaths::Sqrt(PlayerToCrimVector.x * PlayerToCrimVector.x + PlayerToCrimVector.y * PlayerToCrimVector.y);
                                PlayerToCamDistance = CMaths::Sqrt(PlayerToCamVector.x * PlayerToCamVector.x + PlayerToCamVector.y * PlayerToCamVector.y);

                                PlayerToCamAngle = CGeneral::GetATanOfXY(PlayerToCamVector.x, PlayerToCamVector.y);
                                PlayerToCrimAngle = CGeneral::GetATanOfXY(PlayerToCrimVector.x, PlayerToCrimVector.y);

                                ReqMode = PlayerWeaponMode.Mode;
                                float SpecialFixedSyphonDist = 0.0f;
                                if (ReqMode == CCam::MODE_AIMWEAPON && TargetDyingOrDead && FindPlayerPed()->GetWeaponLockOnTarget())
                                {
                                    if (m_uiTransitionState == TRANS_NONE || Cams[ActiveCam].Mode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
                                    {
                                        if (Cams[ActiveCam].Mode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON && FindPlayerPed()->GetWeaponLockOnTarget()->GetIsTypePed())
                                            DistToUseRePedStatus = MaxDistBetweenPlayerCrim;

                                        if (CrimToPlayerDist < DistToUseRePedStatus)
                                        {
                                            ReqMode = CCam::MODE_SPECIAL_FIXED_FOR_SYPHON;
                                            SpecialFixedSyphonDist = SpecialFixedCamDist;

                                            if (TargetDyingOrDead)
                                            {
                                                if (ReqMode == CCam::MODE_SYPHON_CRIM_IN_FRONT)
                                                {
                                                    SpecialFixedSyphonDist = 5.0f;
                                                }
                                                else
                                                {
                                                    SpecialFixedSyphonDist = 5.6f;
                                                }
                                                ReqMode = CCam::MODE_SPECIAL_FIXED_FOR_SYPHON;
                                            }
                                        }
                                    }
                                }
                                if (ReqMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
                                {
                                    if (PlaceForFixedWhenSniperFound == false)
                                    {
                                        CVector TheFixedCamPositionToGoTo;
                                        CColPoint TempCol;
                                        CEntity* TempHit = NULL;

                                        TheFixedCamPositionToGoTo = pTargetEntity->GetPosition();
                                        TheFixedCamPositionToGoTo.x += CMaths::Cos(PlayerToCamAngle) * SpecialFixedSyphonDist;
                                        TheFixedCamPositionToGoTo.y += CMaths::Sin(PlayerToCamAngle) * SpecialFixedSyphonDist;
                                        TheFixedCamPositionToGoTo.z += 1.15f;
                                        if (CWorld::ProcessLineOfSight(pTargetEntity->GetPosition(), TheFixedCamPositionToGoTo, TempCol, TempHit, true, false, false, true, false,
                                                                       true, true, false))
                                        {
                                            SetCamPositionForFixedMode(TempCol.GetPosition(), CVector(0, 0, 0));
                                        }
                                        else
                                        {
                                            SetCamPositionForFixedMode(TheFixedCamPositionToGoTo, CVector(0, 0, 0));
                                        }

                                        PlaceForFixedWhenSniperFound = true;
                                    }
                                }
                                else
                                {
                                    PlaceForFixedWhenSniperFound = false;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_DEAD)
    {
        m_bObbeCinematicCarCamOn = false;

        if (Cams[ActiveCam].Mode != CCam::MODE_PED_DEAD_BABY)
            Cams[ActiveCam].ResetStatics = true;
        ReqMode = CCam::MODE_PED_DEAD_BABY;
    }

    if (m_bRestoreByJumpCut == true)
    {
        if (!((ReqMode == CCam::MODE_FOLLOWPED) || (ReqMode == CCam::MODE_M16_1STPERSON) || (ReqMode == CCam::MODE_SNIPER) || (ReqMode == CCam::MODE_ROCKETLAUNCHER) ||
              (ReqMode == CCam::MODE_ROCKETLAUNCHER_HS) || (ReqMode == CCam::MODE_CAMERA) || (ReqMode == CCam::MODE_SYPHON) || (ReqMode == CCam::MODE_SYPHON_CRIM_IN_FRONT) ||
              (ReqMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON) || (ReqMode == CCam::MODE_CAM_ON_A_STRING) || (ReqMode == CCam::MODE_BEHINDCAR) || (m_bUseMouse3rdPerson)))
        {
            SetCameraDirectlyBehindForFollowPed_CamOnAString();
        }

        ReqMode = m_iModeToGoTo;
        Cams[ActiveCam].Mode = ReqMode;
        m_bJust_Switched = TRUE;
        Cams[ActiveCam].ResetStatics = true;
        Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
        CLEAR_REFERENCE(Cams[ActiveCam].CamTargetEntity);
        Cams[ActiveCam].CamTargetEntity = pTargetEntity;
        REGISTER_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
        Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
        Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
        Cams[ActiveCam].m_bCamLookingAtVector = false;
        Cams[ActiveCam].m_vecLastAboveWaterCamPosition = Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
        m_bRestoreByJumpCut = false;
        Cams[ActiveCam].ResetStatics = true;
        m_fCarZoomSmoothed = m_fCarZoomBase;
        m_fPedZoomSmoothed = m_fPedZoomBase;
        m_uiTransitionState = TRANS_NONE;
        m_vecDoingSpecialInterPolation = false;
    }

    if (gbModelViewer)
    {
        ReqMode = CCam::MODE_MODELVIEW;
    }

    bool CanTryObbeCam = true;

    if (pTargetEntity != NULL)
    {
        if (pTargetEntity->GetIsTypeVehicle() == false)
        {
            if (m_nPedZoom == ZOOM_FIVE)
            {
                m_bObbeCinematicPedCamOn = true;
            }
        }
        else
        {
            if (m_nCarZoom == ZOOM_FIVE)
            {
                m_bObbeCinematicCarCamOn = true;
            }
        }
    }

    if (FindPlayerVehicle() != NULL)
    {
        if ((FindPlayerVehicle()->GetBaseVehicleType()) == VEHICLE_TYPE_TRAIN)
        {
            m_bObbeCinematicCarCamOn = true;
        }
    }

    if (pTargetEntity != NULL)
    {
        if (pTargetEntity->GetIsTypeVehicle())
        {
            CPlayerPed* PlayerPed;
            PlayerPed = FindPlayerPed();
            if (PlayerPed)
            {
                if (PlayerPed->GetPedState() == PED_DEAD)
                {
                    CanTryObbeCam = false;
                    m_bObbeCinematicPedCamOn = false;
                    ReqMode = CCam::MODE_PED_DEAD_BABY;
                }
            }
        }
    }

    if ((m_bTargetJustBeenOnTrain == true) || (ReqMode == CCam::MODE_PED_DEAD_BABY) || (ReqMode == CCam::MODE_PED_DEAD_BABY) || (ReqMode == CCam::MODE_PLAYER_FALLEN_WATER) ||
        (ReqMode == CCam::MODE_SYPHON_CRIM_IN_FRONT) || (ReqMode == CCam::MODE_SYPHON) || (ReqMode == CCam::MODE_SNIPER) || (ReqMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON) ||
        (ReqMode == CCam::MODE_ROCKETLAUNCHER) || (ReqMode == CCam::MODE_ROCKETLAUNCHER_HS) || (ReqMode == CCam::MODE_PLAYER_FALLEN_WATER) ||
        (ReqMode == CCam::MODE_ARRESTCAM_ONE) || (ReqMode == CCam::MODE_ARRESTCAM_TWO) || (ReqMode == CCam::MODE_M16_1STPERSON) || (ReqMode == CCam::MODE_FIGHT_CAM) ||
        (ReqMode == CCam::MODE_SNIPER_RUNABOUT) || (ReqMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT) || (ReqMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS) ||
        (ReqMode == CCam::MODE_M16_1STPERSON_RUNABOUT) || (ReqMode == CCam::MODE_FIGHT_CAM_RUNABOUT) || (ReqMode == CCam::MODE_1STPERSON_RUNABOUT) ||
        (ReqMode == CCam::MODE_HELICANNON_1STPERSON) || (ReqMode == CCam::MODE_CAMERA) || (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL) || (m_bJustCameOutOfGarage) ||
        (m_bPlayerIsInGarage) || (Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY))
    {
        CanTryObbeCam = false;
    }

    if (m_bForceCinemaCam)
    {
        m_bObbeCinematicCarCamOn = true;
        CanTryObbeCam = true;
    }

    if ((m_bObbeCinematicPedCamOn) && (CanTryObbeCam == true))
    {
    }
    else if ((m_bObbeCinematicCarCamOn) && (CanTryObbeCam == true))
    {
        CPostEffects::SpeedFXDisableForThisFrame();

        if (pTargetEntity->GetIsTypeVehicle())
        {
            int32 vehicleType = ((CVehicle*)pTargetEntity)->GetVehicleType();

            if (vehicleType == VEHICLE_TYPE_PLANE)
                ProcessObbeCinemaCameraPlane();
            else if ((((CVehicle*)pTargetEntity)->GetVehicleAppearance() == APR_HELI))
                ProcessObbeCinemaCameraHeli();
            else if (vehicleType == VEHICLE_TYPE_BOAT)
                ProcessObbeCinemaCameraBoat();
            else if (vehicleType == VEHICLE_TYPE_TRAIN)
            {
                ProcessObbeCinemaCameraTrain();
            }
            else
                ProcessObbeCinemaCameraCar();
        }
    }
    else
    {
        if (m_bPlayerIsInGarage)
        {
            if (m_bObbeCinematicCarCamOn)
            {
                NeedToDoAJumpCutForGameCam = true;
            }
        }
        CanTryObbeCam = false;
        DontProcessObbeCinemaCamera();
    }

    if (m_bLookingAtPlayer == true)
    {
        if ((ReqMode == CCam::MODE_TOPDOWN) || (ReqMode == CCam::MODE_1STPERSON) || (ReqMode == CCam::MODE_TOP_DOWN_PED))
        {
            NeedToDoAJumpCutForGameCam = true;
        }
        else if ((ReqMode == CCam::MODE_CAM_ON_A_STRING) || (ReqMode == CCam::MODE_BEHINDBOAT))
        {
            switch (Cams[ActiveCam].Mode)
            {
                case CCam::MODE_TOPDOWN:
                case CCam::MODE_1STPERSON:
                case CCam::MODE_TOP_DOWN_PED:
                    NeedToDoAJumpCutForGameCam = true;
                    break;
            }
        }
        else if (ReqMode == CCam::MODE_FIXED)
        {
            if (Cams[ActiveCam].Mode == CCam::MODE_TOPDOWN)
            {
                NeedToDoAJumpCutForGameCam = true;
            }
        }

        if ((ReqMode == CCam::MODE_AIMWEAPON || ReqMode == CCam::MODE_AIMWEAPON_FROMCAR || ReqMode == CCam::MODE_AIMWEAPON_ATTACHED) && pTargetEntity &&
            pTargetEntity->GetIsTypePed())
        {
            bool bIsUsingJetPack = false;

            if (pTargetEntity->GetIsTypePed() && ((CPed*)pTargetEntity)->GetPedIntelligence()->GetTaskJetPack())
                bIsUsingJetPack = true;

            if (ReqMode == CCam::MODE_AIMWEAPON && Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED && !bIsUsingJetPack)
            {
                float fTargetBeta = 0.0f;
                if (((CPed*)pTargetEntity)->GetWeaponLockOnTarget())
                {
                    CVector vecAimDelta = ((CPed*)pTargetEntity)->GetWeaponLockOnTarget()->GetPosition() - pTargetEntity->GetPosition();
                    fTargetBeta = CMaths::ATan2(-vecAimDelta.x, vecAimDelta.y) - HALFPI;
                }
                else
                {
                    fTargetBeta = pTargetEntity->GetHeading() - HALFPI;
                }

                if (fTargetBeta > Cams[ActiveCam].Beta + PI)
                    fTargetBeta -= TWOPI;
                else if (fTargetBeta < Cams[ActiveCam].Beta - PI)
                    fTargetBeta += TWOPI;

                if (CMaths::Abs(fTargetBeta - Cams[ActiveCam].Beta) > DEGTORAD(MAX_ANGLE_BEFORE_AIMWEAPON_JUMPCUT))
                    NeedToDoAJumpCutForGameCam = true;
                else if ((pTargetEntity->GetPosition() - GetMatrix().GetTranslate()).Magnitude() > 1.5f * (TheCamera.m_fPedZoomSmoothed + 2.0f))
                    NeedToDoAJumpCutForGameCam = true;

                if (TheCamera.m_bUseMouse3rdPerson)
                    NeedToDoAJumpCutForGameCam = false;
            }
            else
                NeedToDoAJumpCutForGameCam = true;
        }

        if (ReqMode == CCam::MODE_TOPDOWN)
        {
            if ((Cams[ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED) || (Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY))
            {
                NeedToDoAJumpCutForGameCam = false;
            }
        }
        else if (ReqMode == CCam::MODE_TOP_DOWN_PED)
        {
            if ((Cams[ActiveCam].Mode == CCam::MODE_TOPDOWN) || (Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY))
            {
                NeedToDoAJumpCutForGameCam = false;
            }
        }

        if ((((ReqMode == CCam::MODE_1STPERSON) || (ReqMode == CCam::MODE_SNIPER) || (ReqMode == CCam::MODE_M16_1STPERSON) || (ReqMode == CCam::MODE_ROCKETLAUNCHER) ||
              (ReqMode == CCam::MODE_ROCKETLAUNCHER_HS) || (ReqMode == CCam::MODE_SNIPER_RUNABOUT) || (ReqMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT) ||
              (ReqMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS) || (ReqMode == CCam::MODE_M16_1STPERSON_RUNABOUT) || (ReqMode == CCam::MODE_FIGHT_CAM_RUNABOUT) ||
              (ReqMode == CCam::MODE_1STPERSON_RUNABOUT) || (ReqMode == CCam::MODE_HELICANNON_1STPERSON) || (ReqMode == CCam::MODE_ARRESTCAM_ONE) ||
              (ReqMode == CCam::MODE_ARRESTCAM_TWO) || (ReqMode == CCam::MODE_CAMERA))) &&
            (pTargetEntity->GetIsTypePed()))
        {
            NeedToDoAJumpCutForGameCam = true;
        }
        else if ((ReqMode == CCam::MODE_FIXED) && (m_bPlayerIsInGarage == true))
        {
            if (((Cams[ActiveCam].Mode == CCam::MODE_SNIPER) || (Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON) || (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER) ||
                 (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS) || (Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON) ||
                 (Cams[ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED) || (PretendPlayerInAGarage) || (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON) ||
                 (Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT) || (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT) ||
                 (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS) || (Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT) ||
                 (Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT) || (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT) ||
                 (Cams[ActiveCam].Mode == CCam::MODE_CAMERA)) &&
                (pTargetEntity != NULL) && (pTargetEntity->GetIsTypeVehicle()))
            {
                NeedToDoAJumpCutForGameCam = true;
            }
        }

        else if (ReqMode == CCam::MODE_FOLLOWPED)
        {
            bool JumpCutForSyphons = false;
            if (Cams[ActiveCam].Mode == CCam::MODE_AIMWEAPON)
            {
                if (((CPed*)pTargetEntity)->CanWeRunAndFireWithWeapon() && !((CPed*)pTargetEntity)->m_nPedFlags.bIsDucking)
                {
                    float fPedHeading = pTargetEntity->GetHeading() - HALFPI;
                    if (fPedHeading > Cams[ActiveCam].Beta + PI)
                        fPedHeading -= TWOPI;
                    else if (fPedHeading < Cams[ActiveCam].Beta - PI)
                        fPedHeading += TWOPI;

                    if (CMaths::Abs(fPedHeading - Cams[ActiveCam].Beta) > DEGTORAD(MAX_ANGLE_BEFORE_AIMWEAPON_JUMPCUT) || !((CPed*)pTargetEntity)->GetIsStanding())
                        JumpCutForSyphons = true;
                    if (TheCamera.m_bUseMouse3rdPerson)
                    {
                        JumpCutForSyphons = false;
                        m_bJustCameOutOfGarage = true;
                    }
                }
            }

            if ((Cams[ActiveCam].Mode == CCam::MODE_1STPERSON) || (Cams[ActiveCam].Mode == CCam::MODE_SNIPER) || (Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON) ||
                (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER) || (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS) ||
                (Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY) || (Cams[ActiveCam].Mode == CCam::MODE_ARRESTCAM_ONE) || (Cams[ActiveCam].Mode == CCam::MODE_ARRESTCAM_TWO) ||
                (Cams[ActiveCam].Mode == CCam::MODE_PILLOWS_PAPS) || (Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT) ||
                (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT) || (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS) ||
                (Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT) || (Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT) ||
                (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT) || (Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON) ||
                (Cams[ActiveCam].Mode == CCam::MODE_TOPDOWN) || (Cams[ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED) || (Cams[ActiveCam].Mode == CCam::MODE_CAMERA) ||
                (JumpCutForSyphons))
            {
                if (!m_bJustCameOutOfGarage)
                {
                    if ((Cams[ActiveCam].Mode == CCam::MODE_SNIPER) || (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER) ||
                        (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS) || (Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON) ||
                        (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON) || (Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT) ||
                        (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT) || (Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS) ||
                        (Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT) || (Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT) ||
                        (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT) || (Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON) ||
                        (Cams[ActiveCam].Mode == CCam::MODE_CAMERA))
                    {
                        float CamDirection;
                        CamDirection = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) - (PI / 2);
                        ((CPed*)pTargetEntity)->m_fCurrentHeading = CamDirection;
                        ((CPed*)pTargetEntity)->m_fDesiredHeading = CamDirection;
                    }

                    NeedToDoAJumpCutForGameCam = true;
                    m_bUseTransitionBeta = true;
                    if (Cams[ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED)
                    {
                        CVector CamToPlayer = Cams[ActiveCam].Source - (FindPlayerPed()->GetPosition());
                        CamToPlayer.z = 0;
                        CamToPlayer.Normalise();
                        if ((CamToPlayer.x = 0.001f) && (CamToPlayer.y = 0.001f))
                        {
                            CamToPlayer.y = 1.0f;
                        }
                        Cams[ActiveCam].m_fTransitionBeta = CGeneral::GetATanOfXY(CamToPlayer.x, CamToPlayer.y);
                    }
                    else
                    {
                        Cams[ActiveCam].m_fTransitionBeta = (CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) + PI);
                    }
                }
            }
        }
        else if (ReqMode == CCam::MODE_LIGHTHOUSE)
        {
            NeedToDoAJumpCutForGameCam = true;
        }
        else if (ReqMode == CCam::MODE_ARRESTCAM_ONE || ReqMode == CCam::MODE_ARRESTCAM_TWO || ReqMode == CCam::MODE_PED_DEAD_BABY)
        {
            NeedToDoAJumpCutForGameCam = true;
        }
        else if (Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY && ReqMode != CCam::MODE_PED_DEAD_BABY)
        {
            NeedToDoAJumpCutForGameCam = true;
        }

        if (ReqMode != Cams[ActiveCam].Mode)
        {
            if (Cams[ActiveCam].CamTargetEntity == NULL)
            {
                NeedToDoAJumpCutForGameCam = true;
            }
        }

        if (m_bPlayerIsInGarage)
        {
            if (pToGarageWeAreIn != NULL)
            {
                if (pToGarageWeAreIn->Type == CGarage::GARAGE_BOMBSHOP1 || pToGarageWeAreIn->Type == CGarage::GARAGE_BOMBSHOP2 ||
                    pToGarageWeAreIn->Type == CGarage::GARAGE_BOMBSHOP3)
                {
                    if (pTargetEntity->GetIsTypeVehicle() && ((CVehicle*)pTargetEntity)->GetModelIndex() == MODEL_MRWHOOP)
                    {
                        if (ReqMode != Cams[ActiveCam].Mode)
                            NeedToDoAJumpCutForGameCam = true;
                    }
                }
            }

            if (Cams[ActiveCam].CamTargetEntity)
            {
                // dotproduct test with TheCamPosition
                CVector v1 = Cams[ActiveCam].CamTargetEntity->GetPosition() - m_vecFixedModeSource;
                CVector v2 = Cams[ActiveCam].CamTargetEntity->GetPosition() - Cams[ActiveCam].Source;
                float dot = DotProduct(v1, v2);
                if (dot < 0.0f)
                {
                    NeedToDoAJumpCutForGameCam = true;
                }
            }
        }

        if (ReqMode != Cams[ActiveCam].Mode && (m_uiTransitionState == TRANS_NONE || NeedToDoAJumpCutForGameCam == true))
        {
            if (NeedToDoAJumpCutForGameCam == true)
            {
                if (!(m_bPlayerIsInGarage) || (m_bJustCameOutOfGarage))
                {
                    if (!((ReqMode == CCam::MODE_FOLLOWPED) || (ReqMode == CCam::MODE_M16_1STPERSON) || (ReqMode == CCam::MODE_SNIPER) || (ReqMode == CCam::MODE_ROCKETLAUNCHER) ||
                          (ReqMode == CCam::MODE_ROCKETLAUNCHER_HS) || (ReqMode == CCam::MODE_CAMERA) || (ReqMode == CCam::MODE_SYPHON) || (ReqMode == CCam::MODE_1STPERSON) ||
                          (ReqMode == CCam::MODE_SYPHON_CRIM_IN_FRONT) || (ReqMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON) || (m_bUseMouse3rdPerson)))
                    {
                        SetCameraDirectlyBehindForFollowPed_CamOnAString();
                    }
                }
                Cams[ActiveCam].Mode = ReqMode;
                m_bJust_Switched = TRUE;
                Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
                CLEAR_REFERENCE(Cams[ActiveCam].CamTargetEntity);
                Cams[ActiveCam].CamTargetEntity = pTargetEntity;
                REGISTER_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
                Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
                Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
                Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;
                Cams[ActiveCam].m_vecLastAboveWaterCamPosition = Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
                m_fCarZoomSmoothed = m_fCarZoomBase;
                m_fPedZoomSmoothed = m_fPedZoomBase;
                m_uiTransitionState = TRANS_NONE;
                m_vecDoingSpecialInterPolation = false;

                m_bStartInterScript = FALSE;
                Cams[ActiveCam].ResetStatics = true;
            }
            else if (m_bWaitForInterpolToFinish == false)
            {
                StartTransition(ReqMode);
            }
        }
        else if ((m_uiTransitionState != TRANS_NONE) && (ReqMode != Cams[ActiveCam].Mode))
        {
            bool SafeToInterpolate = true;
            CVector PlayerFarAway;

            if (m_bWaitForInterpolToFinish == false)
            {
                if ((m_bLookingAtPlayer) && (m_uiTransitionState != TRANS_NONE))
                {
                    PlayerFarAway.x = FindPlayerPed()->GetPosition().x - GetMatrix().tx;
                    PlayerFarAway.y = FindPlayerPed()->GetPosition().y - GetMatrix().ty;
                    PlayerFarAway.z = FindPlayerPed()->GetPosition().z - GetMatrix().tz;

                    if (pTargetEntity != NULL)
                    {
                        if (pTargetEntity->GetIsTypePed())
                        {
                            if (PlayerFarAway.Magnitude() > 17.5f)
                            {
                                if ((ReqMode == CCam::MODE_SYPHON) || (ReqMode == CCam::MODE_SYPHON_CRIM_IN_FRONT))
                                {
                                    m_bWaitForInterpolToFinish = true;
                                }
                            }
                        }
                    }
                }
            }

            if (m_bWaitForInterpolToFinish == true)
            {
                SafeToInterpolate = false;
            }

            if (SafeToInterpolate)
            {
                StartTransitionWhenNotFinishedInter(ReqMode);
            }
        }
        else if ((ReqMode == CCam::MODE_FIXED) && (pTargetEntity != Cams[ActiveCam].CamTargetEntity))
        {
            if (m_bPlayerIsInGarage)
            {
                if (m_uiTransitionState == TRANS_NONE)
                {
                    StartTransition(ReqMode);
                }
                else
                {
                    StartTransitionWhenNotFinishedInter(ReqMode);
                }
            }
        }
    }
    else
    {
        bool bJumpToFirstPerson = false;
        bool bFirstPersonWeaponActive = false;
        if ((m_bEnable1rstPersonCamCntrlsScript == true) || (m_bAllow1rstPersonWeaponsCamera == true))
        {
            if (ReqMode == CCam::MODE_1STPERSON)
            {
                if (Cams[ActiveCam].Mode != ReqMode)
                {
                    bJumpToFirstPerson = true;
                }
            }
            else if (((PlayerWeaponMode.Mode == CCam::MODE_SNIPER) || (PlayerWeaponMode.Mode == CCam::MODE_1STPERSON) || (PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER) ||
                      (PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS)) &&
                     (CPad::GetPad(0)->GetTarget()) && (m_bAllow1rstPersonWeaponsCamera))
            {
                bJumpToFirstPerson = true;
                bFirstPersonWeaponActive = true;
            }
            else
            {
                if (Cams[ActiveCam].Mode != m_iModeToGoTo)
                {
                    m_bStartInterScript = TRUE;
                    m_iTypeOfSwitch = TRANS_JUMP_CUT;
                    CPad::GetPad(0)->EnableControlsCamera();
                }
            }
        }

        if (((m_uiTransitionState == TRANS_NONE) && (m_bStartInterScript == TRUE)) && (m_iTypeOfSwitch == TRANS_INTERPOLATION))
        {
            ReqMode = m_iModeToGoTo;
            StartTransition(ReqMode);
        }
        else if (((m_uiTransitionState != TRANS_NONE) && (m_bStartInterScript == TRUE)) && (m_iTypeOfSwitch == TRANS_INTERPOLATION))
        {
            ReqMode = m_iModeToGoTo;
            StartTransitionWhenNotFinishedInter(ReqMode);
        }
        else if (((m_bStartInterScript == TRUE) && (m_iTypeOfSwitch == TRANS_JUMP_CUT)) || (bJumpToFirstPerson))
        {
            m_uiTransitionState = TRANS_NONE;
            m_vecDoingSpecialInterPolation = false;
            if ((m_bEnable1rstPersonCamCntrlsScript == true) && (ReqMode == CCam::MODE_1STPERSON))
            {
                Cams[ActiveCam].Mode = ReqMode;
            }
            else if (bFirstPersonWeaponActive)
            {
                Cams[ActiveCam].Mode = PlayerWeaponMode.Mode;
            }
            else
            {
                Cams[ActiveCam].Mode = m_iModeToGoTo;
            }
            m_bJust_Switched = TRUE;

            Cams[ActiveCam].ResetStatics = true;
            Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
            CLEAR_REFERENCE(Cams[ActiveCam].CamTargetEntity);
            Cams[ActiveCam].CamTargetEntity = pTargetEntity;
            REGISTER_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
            Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
            Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
            Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;
            Cams[ActiveCam].m_vecLastAboveWaterCamPosition = Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
            m_bJust_Switched = TRUE;
            m_fCarZoomSmoothed = m_fCarZoomBase;
            m_fPedZoomSmoothed = m_fPedZoomBase;
        }
    }
    m_bStartInterScript = FALSE;

    if (Cams[ActiveCam].CamTargetEntity == NULL)
    {
        if (Cams[ActiveCam].CamTargetEntity)
            Cams[ActiveCam].CamTargetEntity->CleanUpOldReference(&Cams[ActiveCam].CamTargetEntity);
        Cams[ActiveCam].CamTargetEntity = pTargetEntity;
        REGISTER_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    }

    if ((pTargetEntity->GetIsTypePed() &&
         (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_SNIPER || Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
          Cams[ActiveCam].Mode == CCam::MODE_CAMERA || Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
          Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS)))
    {
        if (FindPlayerPed()->m_nFlags.bIsVisible)
        {
            FindPlayerPed()->m_nFlags.bIsVisible = false;

            CTaskSimpleHoldEntity* pTask = FindPlayerPed()->GetPedIntelligence()->GetTaskHold(false);

            if (pTask && pTask->GetEntityBeingHeld())
            {
                pTask->GetEntityBeingHeld()->m_nFlags.bIsVisible = false;
            }
        }
    }
    else
    {
        FindPlayerPed()->m_nFlags.bIsVisible = true;
    }

    if (Cams[ActiveCam].Mode == CCam::MODE_FIXED)
    {
        FindPlayerPed()->m_nFlags.bIsVisible = gPlayerPedVisible;
    }

    bool JustGoneOutOfObbeCam = false;
    if (CanTryObbeCam == false)
    {
        if (WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
        {
            RestoreWithJumpCut();
            JustGoneOutOfObbeCam = true;
            SetCameraDirectlyBehindForFollowPed_CamOnAString();
        }
    }
    if ((ModeAtStartOfCamControl != Cams[ActiveCam].Mode) || (JustGoneOutOfObbeCam) || (Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED) ||
        (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING))
    {
        if ((CPad::GetPad(0)->CycleCameraModeJustDown()) && ((m_bLookingAtPlayer == true) || (WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)) && (m_WideScreenOn == false))
        {
            if (WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
            {
                if (JustGoneIntoObbeCamera == true)
                {
                    if (!CPad::GetPad(0)->IsDisabled())
                    {
                        AudioEngine.ReportFrontendAudioEvent(32, 0.0f, 1.0f);
                    }
                }
            }
            else //always play the sound
            {
                AudioEngine.ReportFrontendAudioEvent(32, 0.0f, 1.0f);
            }
        }
    }
}

void CCamera::Process()
{
    ZoneScopedN("CCamera::Process");
    ResetMadeInvisibleObjects();

    CVector Right;
    CVector FinalSource, FinalFront, FinalUp, DebugFinalSource, DebugFinalFront, DebugFinalUp, FudgedTargetCoors;
    CVector TestTempRight;
    CVector TempTargetWhenInterPol;
    uint16 Random;
    uint32 TimeInInterpolation;
    float InterValue = 0.0f, CurrentShakeForce = 0.0f;
    float FinalFOV = 0.0f;
    float BetaBefore = 0.0f;
    float BetaAfter = 0.0f;
    float BetaDiff = 0.0f;
    static const float MinDistCamAwayFromPlayWhenInter = 1.3f;
    bool WasDoingACarLookThingy = false;

    m_bJust_Switched = false;

    if (m_bLookingAtPlayer == true || m_bTargetJustBeenOnTrain == true || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
        UpdateTargetEntity();

    if (pTargetEntity == NULL)
    {
        pTargetEntity = FindPlayerPed();
        REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
    }
    if (Cams[ActiveCam].CamTargetEntity == NULL)
    {
        Cams[ActiveCam].CamTargetEntity = pTargetEntity;
        REGISTER_REFERENCE(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    }
    if (Cams[(ActiveCam + 1) % 2].CamTargetEntity == NULL)
    {
        Cams[(ActiveCam + 1) % 2].CamTargetEntity = pTargetEntity;
        REGISTER_REFERENCE(Cams[(ActiveCam + 1) % 2].CamTargetEntity, &Cams[(ActiveCam + 1) % 2].CamTargetEntity);
    }

    CamControl();

    TheCamera.ProcessScriptedCommands();

    if (m_bFading)
        ProcessFade();
    if (m_bMusicFading)
        ProcessMusicFade();
    if (m_WideScreenOn)
        ProcessWideScreenOn();

    Scene.camera->setNearPlane(0.3f);

    if (Cams[ActiveCam].Front.x == 0.0f && Cams[ActiveCam].Front.y == 0.0f)
        BetaBefore = 0.0f;
    else
        BetaBefore = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);

    Cams[ActiveCam].Process();

    if (Cams[ActiveCam].Front.x == 0.0f && Cams[ActiveCam].Front.y == 0.0f)
        BetaAfter = 0.0f;
    else
        BetaAfter = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);

    if (m_uiTransitionState)
    {
        if (CTimer::GetTimeInMilliseconds() > m_uiTimeTransitionStart + m_uiTransitionDuration)
        {
            m_uiTransitionState = 0;
            m_vecDoingSpecialInterPolation = false;
            m_bWaitForInterpolToFinish = false;
        }
    }

    if (m_bUseNearClipScript)
        Scene.camera->setNearPlane(m_fNearClipScript);

    BetaDiff = BetaAfter - BetaBefore;
    while (BetaDiff >= PI)
        BetaDiff -= TWOPI;
    while (BetaDiff < -PI)
        BetaDiff += TWOPI;

    if (CMaths::Abs(BetaDiff) > 0.3f)
        m_bJust_Switched = true;

    if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD && pTargetEntity->GetIsTypeVehicle())
        WasDoingACarLookThingy = true;

    ProcessShake();

    if (m_uiTransitionState == 0 || WasDoingACarLookThingy)
    {
        FinalSource = Cams[ActiveCam].Source;
        FinalUp = Cams[ActiveCam].Up;
        if (m_bMoveCamToAvoidGeom)
        {
            FinalSource += m_vecClearGeometryVec;
            FinalFront = Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter - FinalSource;
            FinalFront.Normalise();
            CVector TempRight = CrossProduct(FinalFront, FinalUp);
            TempRight.Normalise();
            FinalUp = CrossProduct(TempRight, FinalFront);
            FinalUp.Normalise();
        }
        else
        {
            FinalFront = Cams[ActiveCam].Front;
            FinalUp = Cams[ActiveCam].Up;
        }
        FinalFOV = Cams[ActiveCam].FOV;
    }
    else
    {
        float InterFraction = 0.0f;
        float TargetInterFraction = 0.0f;
        float TempBeta = 0.0f;
        CVector TempDistanceVec;

        TimeInInterpolation = CTimer::GetTimeInMilliseconds() - m_uiTimeTransitionStart;
        if (TimeInInterpolation >= m_uiTransitionDuration)
            TimeInInterpolation = m_uiTransitionDuration;
        InterFraction = (float)TimeInInterpolation / m_uiTransitionDuration;

        float TempInterValue = (float)TimeInInterpolation / m_uiTransitionDurationTargetCoors;
        TargetInterFraction = TempInterValue < 0.0f ? 0.0f : (TempInterValue > 1.0f ? 1.0f : TempInterValue);

        if (TargetInterFraction <= m_fFractionInterToStopMovingTarget)
        {
            if (m_fFractionInterToStopMovingTarget == 0.0f)
                TempInterValue = 0.0f;
            else
                TempInterValue = (m_fFractionInterToStopMovingTarget - TargetInterFraction) / m_fFractionInterToStopMovingTarget;
            float TargetInterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            m_vecTargetWhenInterPol = m_cvecStartingTargetForInterPol + m_cvecTargetSpeedAtStartInter * TargetInterValue;
            TempTargetWhenInterPol = m_vecTargetWhenInterPol;
        }
        else if (TargetInterFraction > m_fFractionInterToStopMovingTarget)
        {
            if (m_fFractionInterToStopCatchUpTarget == 0.0f)
                TempInterValue = 1.0f;
            else
                TempInterValue = (TargetInterFraction - m_fFractionInterToStopMovingTarget) / m_fFractionInterToStopCatchUpTarget;
            float TargetInterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            if (m_fFractionInterToStopMovingTarget == 0.0f)
                m_vecTargetWhenInterPol = m_cvecStartingTargetForInterPol;
            TempTargetWhenInterPol = m_vecTargetWhenInterPol + (Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter - m_vecTargetWhenInterPol) * TargetInterValue;
        }

        if (InterFraction <= m_fFractionInterToStopMoving)
        {
            if (m_fFractionInterToStopMoving == 0.0f)
                TempInterValue = 0.0f;
            else
                TempInterValue = (m_fFractionInterToStopMoving - InterFraction) / m_fFractionInterToStopMoving;
            InterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            m_vecSourceWhenInterPol = m_cvecStartingSourceForInterPol + m_cvecSourceSpeedAtStartInter * InterValue;
            if (m_bLookingAtPlayer)
            {
                CVector TempForGroundDist = m_vecSourceWhenInterPol - TempTargetWhenInterPol;
                if (TempForGroundDist.Magnitude2D() < MinDistCamAwayFromPlayWhenInter)
                {
                    float VecAngle = CGeneral::GetATanOfXY(TempForGroundDist.x, TempForGroundDist.y);
                    m_vecSourceWhenInterPol.x = TempTargetWhenInterPol.x + CMaths::Cos(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                    m_vecSourceWhenInterPol.y = TempTargetWhenInterPol.y + CMaths::Sin(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                }
            }
            m_vecUpWhenInterPol = m_cvecStartingUpForInterPol + m_cvecUpSpeedAtStartInter * InterValue;
            m_fFOVWhenInterPol = m_fStartingFOVForInterPol + (InterValue * m_fFOVSpeedAtStartInter);

            FinalSource = m_vecSourceWhenInterPol;
            FinalFront = TempTargetWhenInterPol - FinalSource;
            StoreValuesDuringInterPol(FinalSource, m_vecTargetWhenInterPol, m_vecUpWhenInterPol, m_fFOVWhenInterPol);
            FinalFront.Normalise();
            if (m_bLookingAtPlayer == true)
                FinalUp = CVector(0.0f, 0.0f, 1.0f);
            else
                FinalUp = m_vecUpWhenInterPol;
            FinalUp.Normalise();

            if (Cams[ActiveCam].Mode != CCam::MODE_TOPDOWN && Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                FinalFront.Normalise();
                FinalUp.Normalise();
                Right = CrossProduct(FinalFront, FinalUp);
                Right.Normalise();
                FinalUp = CrossProduct(Right, FinalFront);
                FinalUp.Normalise();
            }
            else
            {
                FinalFront.Normalise();
                Right = CVector(-1.0f, 0.0f, 0.0f);
                FinalUp = CrossProduct(FinalFront, Right);
                FinalUp.Normalise();
            }
            FinalFOV = m_fFOVWhenInterPol;
        }
        else if (InterFraction > m_fFractionInterToStopMoving && InterFraction <= 1.0f)
        {
            if (m_fFractionInterToStopCatchUp == 0.0f)
                TempInterValue = 1.0f;
            else
                TempInterValue = (InterFraction - m_fFractionInterToStopMoving) / m_fFractionInterToStopCatchUp;
            InterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);

            FinalSource = m_vecSourceWhenInterPol + (Cams[ActiveCam].Source - m_vecSourceWhenInterPol) * InterValue;
            if (m_bLookingAtPlayer)
            {
                CVector TempForGroundDist;
                TempForGroundDist = FinalSource - TempTargetWhenInterPol;
                if (TempForGroundDist.Magnitude2D() < MinDistCamAwayFromPlayWhenInter)
                {
                    float VecAngle = CGeneral::GetATanOfXY(TempForGroundDist.x, TempForGroundDist.y);
                    FinalSource.x = TempTargetWhenInterPol.x + CMaths::Cos(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                    FinalSource.y = TempTargetWhenInterPol.y + CMaths::Sin(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                }
            }
            FinalFOV = m_fFOVWhenInterPol + InterValue * (Cams[ActiveCam].FOV - m_fFOVWhenInterPol);
            FinalUp = m_vecUpWhenInterPol + (Cams[ActiveCam].Up - m_vecUpWhenInterPol) * InterValue;
            TempBeta = Cams[ActiveCam].m_fTrueBeta - m_fBetaWhenInterPol;
            MakeAngleLessThan180(TempBeta);

            FinalFront = TempTargetWhenInterPol - FinalSource;
            StoreValuesDuringInterPol(FinalSource, TempTargetWhenInterPol, FinalUp, FinalFOV);
            FinalFront.Normalise();
            if (m_bLookingAtPlayer == true)
                FinalUp = CVector(0.0f, 0.0f, 1.0f);

            if (Cams[ActiveCam].Mode != CCam::MODE_TOPDOWN && Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                FinalFront.Normalise();
                FinalUp.Normalise();
                Right = CrossProduct(FinalFront, FinalUp);
                Right.Normalise();
                FinalUp = CrossProduct(Right, FinalFront);
                FinalUp.Normalise();
            }
            else
            {
                FinalFront.Normalise();
                Right = CVector(-1.0f, 0.0f, 0.0f);
                FinalUp = CrossProduct(FinalFront, Right);
                FinalUp.Normalise();
            }
            FinalFOV = m_fFOVWhenInterPol;
        }

        CVector VecForBetaAlpha = FinalSource - TempTargetWhenInterPol;
        float DistOnGround = CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
        float TempTrueAlpha = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);
        float TempTrueBeta = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);

        Cams[ActiveCam].KeepTrackOfTheSpeed(FinalSource, TempTargetWhenInterPol, FinalUp, TempTrueAlpha, TempTrueBeta, FinalFOV);
    }

    if (m_uiTransitionState && !m_bLookingAtVector && m_bLookingAtPlayer == true && !CCullZones::CamStairsForPlayer() && !m_bPlayerIsInGarage)
    {
        CColPoint CollisionPoint;
        CEntity* pHitEntity = NULL;
        if (CWorld::ProcessLineOfSight(pTargetEntity->GetPosition(), FinalSource, CollisionPoint, pHitEntity, true, false, false, true, false, true, true, false))
        {
            FinalSource = CollisionPoint.GetPosition();
            Scene.camera->setNearPlane(0.05f);
        }
    }

    if (CMBlur::Drunkness > 0.0f)
    {
        float drunk;
        drunk = CMBlur::Drunkness * -0.02f;
        float angle = DEGTORAD(DrunkRotation);
        float CosAngle = CMaths::Cos(angle);
        FinalSource.x += CosAngle * drunk;
        float SinAngle = CMaths::Sin(angle);
        FinalSource.z += SinAngle * drunk;

        FinalUp.Normalise();
        drunk = CMBlur::Drunkness * 0.05f;
        FinalUp.x += CosAngle * drunk;
        FinalUp.y += SinAngle * drunk;
        FinalUp.Normalise();

        FinalFront.Normalise();
        drunk = CMBlur::Drunkness * -0.1f;
        FinalFront.x += CosAngle * drunk;
        FinalFront.y += SinAngle * drunk;
        FinalFront.Normalise();

        Right = CrossProduct(FinalFront, FinalUp);
        Right.Normalise();
        FinalUp = CrossProduct(Right, FinalFront);
        FinalUp.Normalise();

        // scaled by the step, to sway at any frame rate as at 30 fps
        DrunkRotation += 5.0f * CTimer::GetTimeStepRatio30();
    }

    TestTempRight = CrossProduct(FinalUp, FinalFront);

    m_cameraMatrix.xx = TestTempRight.x;
    m_cameraMatrix.xy = FinalFront.x;
    m_cameraMatrix.xz = FinalUp.x;
    m_cameraMatrix.yx = TestTempRight.y;
    m_cameraMatrix.yy = FinalFront.y;
    m_cameraMatrix.yz = FinalUp.y;
    m_cameraMatrix.zx = TestTempRight.z;
    m_cameraMatrix.zy = FinalFront.z;
    m_cameraMatrix.zz = FinalUp.z;
    m_cameraMatrix.tx = FinalSource.x;
    m_cameraMatrix.ty = FinalSource.y;
    m_cameraMatrix.tz = FinalSource.z;

    CurrentShakeForce = m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - m_uiCamShakeStart) * 0.00028f;
    CurrentShakeForce = MIN(CurrentShakeForce, 2.0f);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);
    const float blur_delta = CurrentShakeForce;
    Random = CGeneral::GetRandomNumber();
    CurrentShakeForce *= 0.1f;
    m_cameraMatrix.tx += CurrentShakeForce * ((Random & 0xF) - 7);
    m_cameraMatrix.ty += CurrentShakeForce * (((Random & 0xF0) >> 4) - 7);
    m_cameraMatrix.tz += CurrentShakeForce * (((Random & 0xF00) >> 8) - 7);

    if (CurrentShakeForce > 0.0f && GetBlurType() != 1)
    {
        int32 alpha = (int32)(blur_delta * 255.0f) + 25;
        if (alpha > 150)
            alpha = 150;
        SetMotionBlurAlpha(alpha);
    }

    static bool bBlurSet = false;
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && FindPlayerVehicle() && FindPlayerVehicle()->GetMatrix().zz < 0.2f)
    {
        SetMotionBlur(255, 255, 255, 240, 1);
        bBlurSet = true;
    }
    else if (bBlurSet)
    {
        bBlurSet = false;
    }

    CDraw::SetFOV(FinalFOV);

    CalculateDerivedValues(false, true);

    CopyCameraMatrixToRWCam(false);

    m_vecGameCamPos.x = m_cameraMatrix.tx;
    m_vecGameCamPos.y = m_cameraMatrix.ty;
    m_vecGameCamPos.z = m_cameraMatrix.tz;

    UpdateSoundDistances();

    LODDistMultiplier = DEFAULT_FOV / CDraw::GetFOV();
    GenerationDistMultiplier = LODDistMultiplier;
    LODDistMultiplier *= CRenderer::GetLodDistanceScale();

    float farclip = Scene.camera->farPlane;
    farclip *= 100.0f;
    int32 nd = farclip;
    farclip = nd / 100.0f;
    Scene.camera->setFarPlane(farclip);

    CDraw::SetNearClipZ(m_pRwCamera->nearPlane);
    CDraw::SetFarClipZ(m_pRwCamera->farPlane);

    if (m_bJustInitalised == true || m_bJust_Switched == true)
    {
        m_PreviousCameraPosition.x = m_cameraMatrix.tx;
        m_PreviousCameraPosition.y = m_cameraMatrix.ty;
        m_PreviousCameraPosition.z = m_cameraMatrix.tz;
        m_bJustInitalised = false;
    }

    CVector DistDiff(m_cameraMatrix.tx - m_PreviousCameraPosition.x, m_cameraMatrix.ty - m_PreviousCameraPosition.y, m_cameraMatrix.tz - m_PreviousCameraPosition.z);
    m_CameraSpeedSoFar += CMaths::Sqrt(DistDiff.x * DistDiff.x + DistDiff.y * DistDiff.y + DistDiff.z * DistDiff.z);
    m_iNumFramesSoFar++;
    if (m_iNumFramesSoFar == m_iWorkOutSpeedThisNumFrames)
    {
        m_CameraAverageSpeed = m_CameraSpeedSoFar / m_iWorkOutSpeedThisNumFrames;
        m_CameraSpeedSoFar = 0.0f;
        m_iNumFramesSoFar = 0;
    }
    m_PreviousCameraPosition.x = m_cameraMatrix.tx;
    m_PreviousCameraPosition.y = m_cameraMatrix.ty;
    m_PreviousCameraPosition.z = m_cameraMatrix.tz;

    float OrientPlusPi = Orientation + PI;
    if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
    {
        if (Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
        {
            Cams[ActiveCam].Source = Cams[ActiveCam].SourceBeforeLookBehind;
            Orientation = OrientPlusPi;
        }
    }

    if (m_uiTransitionState)
    {
        if (Cams[(ActiveCam + 1) % 2].CamTargetEntity && pTargetEntity)
        {
            if (pTargetEntity->GetIsTypePed() && !Cams[(ActiveCam + 1) % 2].CamTargetEntity->GetIsTypeVehicle() && Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                if (Cams[(ActiveCam + 1) % 2].DirectionWasLooking != LOOKING_FORWARD)
                {
                    Cams[(ActiveCam + 1) % 2].Source = Cams[ActiveCam % 2].SourceBeforeLookBehind;
                    Orientation = OrientPlusPi;
                }
            }
        }
    }

    m_bMoveCamToAvoidGeom = false;

    float LocalWaterHeight;
    CVector TestPos = GetPosition() + 0.4f * GetForward();
    bool bWaterFound = CWaterLevel::GetWaterLevel(TestPos.x, TestPos.y, TestPos.z, &LocalWaterHeight, true, NULL);

    if (bWaterFound && !(LocalWaterHeight < TestPos.z - CAM_UNDERWATER_FADE_ABOVE))
    {
        CWeather::WaterDepth = MAX(0.0f, LocalWaterHeight - TestPos.z);
        // over the surface as the original. under it the original faded on for another 0.6, so just under it the
        // surface was seen from below with the fog, far clip and sky only half underwater
        if (TestPos.z > LocalWaterHeight)
            CWeather::UnderWaterness = 0.5f * (1.0f - (TestPos.z - LocalWaterHeight) / CAM_UNDERWATER_FADE_ABOVE);
        else
            CWeather::UnderWaterness = 0.5f + 0.5f * MIN(1.0f, (LocalWaterHeight - TestPos.z) / CAM_UNDERWATER_FADE_BELOW);
    }
    else
        CWeather::UnderWaterness = 0.0f;
}

void CCamera::ProcessObbeCinemaCameraTrain()
{
    static int32 OldMode = -1;
    static int32 TimeForNext = 0;
    int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
        }

        JustGoneIntoObbeCamera = true;
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfTrainCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % 6;
        if (OldMode < 0)
            OldMode = 6 - 1;
        else if (OldMode > 6 - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfTrainCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= 6)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % 6;
            if (OldMode < 0)
                OldMode = 6 - 1;
            else if (OldMode > 6 - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        TimeForNext = CTimer::GetTimeInMilliseconds();
        if (InfiniteLoopSafetyCounterTwo >= 6)
        {
            OldMode = 6;
            TryToStartNewCamMode(SequenceOfTrainCams[OldMode]);
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraHeli()
{
    static int32 OldMode = 14;
    static int32 TimeForNext = 0;
    int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
        }

        JustGoneIntoObbeCamera = true;
    }

    if (!bDidWeProcessAnyCinemaCam || CameraObscuredByWaterLevel() || IsItTimeForNewcam(SequenceOfHeliCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_HELI;
        if (OldMode < 0)
            OldMode = NUM_CAMS_HELI - 1;
        else if (OldMode > NUM_CAMS_HELI - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfHeliCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_HELI)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_HELI;
            if (OldMode < 0)
                OldMode = NUM_CAMS_HELI - 1;
            else if (OldMode > NUM_CAMS_HELI - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_HELI)
        {
            OldMode = NUM_CAMS_HELI;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraPlane()
{
    static int32 OldMode = -1;
    static int32 TimeForNext = 0;
    int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;
        JustGoneIntoObbeCamera = true;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
        }
    }

    if (!bDidWeProcessAnyCinemaCam || CameraObscuredByWaterLevel() || IsItTimeForNewcam(SequenceOfPlaneCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_PLANE;
        if (OldMode < 0)
            OldMode = NUM_CAMS_PLANE - 1;
        else if (OldMode > NUM_CAMS_PLANE - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfPlaneCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_PLANE)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_PLANE;
            if (OldMode < 0)
                OldMode = NUM_CAMS_PLANE - 1;
            else if (OldMode > NUM_CAMS_PLANE - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_PLANE)
        {
            OldMode = NUM_CAMS_PLANE;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraBoat()
{
    static int32 OldMode = 14;
    static int32 TimeForNext = 0;
    int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
        }

        JustGoneIntoObbeCamera = true;
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfBoatCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_BOAT;
        if (OldMode < 0)
            OldMode = NUM_CAMS_BOAT - 1;
        else if (OldMode > NUM_CAMS_BOAT - 1)
            OldMode = 0;

        while (!TryToStartNewCamMode(SequenceOfBoatCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_BOAT)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_BOAT;
            if (OldMode < 0)
                OldMode = NUM_CAMS_BOAT - 1;
            else if (OldMode > NUM_CAMS_BOAT - 1)
                OldMode = 0;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_BOAT)
        {
            OldMode = NUM_CAMS_BOAT;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::SetZoomValueCamStringScript(int16 ZoomVal)
{
    if (!Cams[0].CamTargetEntity->GetIsTypeVehicle())
    {
        SetZoomValueFollowPedScript(ZoomVal);
        return;
    }

    eVehicleAppearance VehicleApperance = ((CVehicle*)Cams[0].CamTargetEntity)->GetVehicleAppearance();
    int PositionInArray = 0;
    GetArrPosForVehicleType(VehicleApperance, PositionInArray);

    // an if chain on PC, where Android has a switch
    if (ZoomVal == SCRIPT_ZOOM_ONE)
        m_fCarZoomValueScript = ZOOM_ONE_DISTANCE[PositionInArray];
    else if (ZoomVal == SCRIPT_ZOOM_TWO)
        m_fCarZoomValueScript = ZOOM_TWO_DISTANCE[PositionInArray];
    else if (ZoomVal == SCRIPT_ZOOM_THREE)
        m_fCarZoomValueScript = ZOOM_THREE_DISTANCE[PositionInArray];

    m_bUseScriptZoomValueCar = true;
}

void CCamera::AddShakeSimple(float durationMs, int32 shakeCamId, float degreeOfShake)
{
    m_DegreeHandShake = degreeOfShake;
    m_CurShakeCam = shakeCamId;
    m_shakeStartTime = CTimer::GetTimeInMilliseconds();
    m_shakeEndTime = m_shakeStartTime + durationMs;
}

void CCamera::SetCameraDirectlyInFrontForFollowPed_CamOnAString()
{
    m_bCamDirectlyInFront = true;

    CPlayerPed* ThePlayer = FindPlayerPed();
    if (ThePlayer)
        m_PedOrientForBehindOrInFront = CGeneral::GetATanOfXY(ThePlayer->GetMatrix().GetForward().x, ThePlayer->GetMatrix().GetForward().y);
}
