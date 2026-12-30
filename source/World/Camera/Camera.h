#pragma once

#include "../../Core/Timer.h"
#include "../../Core/_types.h"
#include "../../Renderer/Draw.h"
#include "../Entity/Placeable.h"

class CEntity;
class CPed;
class CVector;
struct SPlayerAim;

enum CarZoomLevel
{
    ZOOM_ZERO,
    ZOOM_ONE,
    ZOOM_TWO,
    ZOOM_THREE,
    ZOOM_FOUR,
    ZOOM_FIVE,
};

enum
{
    SCRIPT_ZOOM_ONE,
    SCRIPT_ZOOM_TWO,
    SCRIPT_ZOOM_THREE,
};

enum
{
    NO_ONE,
    SCRIPT_CAM_CONTROL,
    OBBE_CAM_CONTROL,
};

enum
{
    FADING_OUT,
    FADING_IN,
    NOT_FADING,
};

enum
{
    CLEAR_SCREEN,
    IN_MIDDLE_OF_FADING,
    DARK_SCREEN,
};

enum
{
    MOVIECAM0,
    MOVIECAM1,
    MOVIECAM2,
    MOVIECAM3,
    MOVIECAM4,
    MOVIECAM5,
    MOVIECAM6,
    MOVIECAM7,
    MOVIECAM8,
    MOVIECAM9,
    MOVIECAM10,
    MOVIECAM11,
    MOVIECAM12,
    MOVIECAM13,
    MOVIECAM14,
    MOVIECAM15,
    MOVIECAM16,
    MOVIECAM17,
    MOVIECAM18,
    MOVIECAM19,
    MOVIECAM20,
    MOVIECAM21,
    MOVIECAM22,
    MOVIECAM23,
    MOVIECAM24,
    MOVIECAM25,
    MOVIECAMPLANE1,
    MOVIECAMPLANE2,
    MOVIECAMPLANE3,
    CAM_ON_A_STRING_LAST_RESORT,
    NOT_IN_OBBE_MODE_YET,
};

enum
{
    LOOKING_BEHIND,
    LOOKING_LEFT,
    LOOKING_RIGHT,
    LOOKING_FORWARD,
};

class CPed;

class CCam
{
public:
    bool Using3rdPersonMouseCam();
    void DoCamBump(float fBumpHorz, float fBumpVert);
    bool GetWeaponFirstPersonOn();
    enum
    {
        MODE_NONE,
        MODE_TOPDOWN,
        MODE_GTACLASSIC,
        MODE_BEHINDCAR,
        MODE_FOLLOWPED,
        MODE_AIMING,
        MODE_DEBUG,
        MODE_SNIPER,
        MODE_ROCKETLAUNCHER,
        MODE_MODELVIEW,
        MODE_BILL,
        MODE_SYPHON,
        MODE_CIRCLE,
        MODE_CHEESYZOOM,
        MODE_WHEELCAM,
        MODE_FIXED,
        MODE_1STPERSON,
        MODE_FLYBY,
        MODE_CAM_ON_A_STRING,
        MODE_REACTION,
        MODE_FOLLOW_PED_WITH_BIND,
        MODE_CHRIS,
        MODE_BEHINDBOAT,
        MODE_PLAYER_FALLEN_WATER,
        MODE_CAM_ON_TRAIN_ROOF,
        MODE_CAM_RUNNING_SIDE_TRAIN,
        MODE_BLOOD_ON_THE_TRACKS,
        MODE_IM_THE_PASSENGER_WOOWOO,
        MODE_SYPHON_CRIM_IN_FRONT,
        MODE_PED_DEAD_BABY,
        MODE_PILLOWS_PAPS,
        MODE_LOOK_AT_CARS,
        MODE_ARRESTCAM_ONE,
        MODE_ARRESTCAM_TWO,
        MODE_M16_1STPERSON,
        MODE_SPECIAL_FIXED_FOR_SYPHON,
        MODE_FIGHT_CAM,
        MODE_TOP_DOWN_PED,
        MODE_LIGHTHOUSE,
        MODE_SNIPER_RUNABOUT,
        MODE_ROCKETLAUNCHER_RUNABOUT,
        MODE_1STPERSON_RUNABOUT,
        MODE_M16_1STPERSON_RUNABOUT,
        MODE_FIGHT_CAM_RUNABOUT,
        MODE_EDITOR,
        MODE_HELICANNON_1STPERSON,
        MODE_CAMERA,
        MODE_ATTACHCAM,
        MODE_TWOPLAYER,
        MODE_TWOPLAYER_IN_CAR_AND_SHOOTING,
        MODE_TWOPLAYER_SEPARATE_CARS,
        MODE_ROCKETLAUNCHER_HS,
        MODE_ROCKETLAUNCHER_RUNABOUT_HS,
        MODE_AIMWEAPON,
        MODE_TWOPLAYER_SEPARATE_CARS_TOPDOWN,
        MODE_AIMWEAPON_FROMCAR,
        MODE_DW_HELI_CHASE,
        MODE_DW_CAM_MAN,
        MODE_DW_BIRDY,
        MODE_DW_PLANE_SPOTTER,
        MODE_DW_DOG_FIGHT,
        MODE_DW_FISH,
        MODE_DW_PLANECAM1,
        MODE_DW_PLANECAM2,
        MODE_DW_PLANECAM3,
        MODE_AIMWEAPON_ATTACHED,
    };
    enum
    {
        PED_MAX_ZOOM_IN = -1,
    };
    enum
    {
        PED_MAX_ZOOM_OUT = 1,
    };
    bool m_bCamLookingAtVector;
    bool m_bCollisionChecksOn;
    bool LookBehindCamWasInFront;
    bool LookingBehind;
    bool LookingLeft;
    bool LookingRight;
    bool ResetStatics;
    bool Rotating;
    int16 Mode;
    int m_iDoCollisionChecksOnFrameNum;
    int m_iDoCollisionCheckEveryNumOfFrames;
    int m_iFrameNumWereAt;
    int32 DirectionWasLooking;
    float m_fSyphonModeTargetZOffSet;
    float m_fAlphaSpeedOverOneFrame;
    float m_fBetaSpeedOverOneFrame;
    float m_fCloseInPedHeightOffset;
    float m_fCloseInPedHeightOffsetSpeed;
    float m_fCloseInCarHeightOffset;
    float m_fCloseInCarHeightOffsetSpeed;
    float m_fFovSpeedOverOneFrame;
    float m_fTransitionBeta;
    float m_fTrueBeta;
    float m_fTrueAlpha;
    float Alpha;
    float AlphaSpeed;
    float FOV;
    float FOVSpeed;
    float Beta;
    float BetaSpeed;
    float Distance;
    float DistanceSpeed;
    float CA_MIN_DISTANCE;
    float CA_MAX_DISTANCE;
    float SpeedVar;
    float m_fTargetZoomGroundOne;
    float m_fTargetZoomGroundTwo;
    float m_fTargetZoomGroundThree;
    float m_fTargetZoomOneZExtra;
    float m_fTargetZoomTwoZExtra;
    float m_fTargetZoomTwoInteriorZExtra;
    float m_fTargetZoomThreeZExtra;
    float Beta_Targeting;
    float X_Targetting;
    float Y_Targetting;
    int32 CarWeAreFocussingOn;
    float CarWeAreFocussingOnI;
    float m_fCamBumpedHorz;
    float m_fCamBumpedVert;
    int32 m_nCamBumpedTime;
    static constexpr int32 CAM_BUMPED_SWING_PERIOD = 800;
    static constexpr int32 CAM_BUMPED_END_TIME = 600;
    static constexpr float CAM_BUMPED_DAMP_RATE = 0.95f;
    static constexpr float CAM_BUMPED_MOVE_MULT = 0.1f;
    CVector m_cvecSourceSpeedOverOneFrame;
    CVector m_cvecTargetSpeedOverOneFrame;
    CVector m_cvecUpOverOneFrame;
    CVector m_cvecTargetCoorsForFudgeInter;
    CVector m_cvecCamFixedModeVector;
    CVector m_cvecCamFixedModeSource;
    CVector m_cvecCamFixedModeUpOffSet;
    CVector m_vecLastAboveWaterCamPosition;
    CVector m_vecBufferedPlayerBodyOffset;
    CVector Front;
    CVector Source;
    CVector SourceBeforeLookBehind;
    CVector Up;
    CVector m_aTargetHistoryPos[4];
    uint32 m_nTargetHistoryTime[4];
    CEntity* CamTargetEntity;
    CCam()
    {
        Init();
    }
    ~CCam() {}
    void Init();
    void Process();
    void ClipBeta();
    bool GetBoatLook_L_R_HeightOffset(float& HeightOffset);
    void GetVectorsReadyForRW();
    bool LookBehind();
    bool LookRight(bool bIsRight);
    void KeepTrackOfTheSpeed(const CVector& TheSource, const CVector& TheTargetToLookAt, const CVector& TheUpVector, const float& TrueAlpha, const float& TrueBeta,
                             const float& TheFOV);
    void Process_Fixed(const CVector& ThisCamsTarget, float TargetOrientation);
    void Process_SpecialFixedForSyphon(const CVector& ThisCamsTarget, float TargetOrientation);
    void Process_1stPerson(const CVector& ThisCamsTarget, float TargetOrientation);
    bool Process_WheelCam(const CVector& ThisCamsTarget, float TargetOrientation);
    void Process_1rstPersonPedOnPC(const CVector& ThisCamsTarget, float TargetOrientation);
    void Process_Rocket(const CVector& ThisCamsTarget, float TargetOrientation, bool bHeatSeeking);
    void Process_AimWeapon(const CVector& ThisCamsTarget, float TargetOrientation);
    void Process_FollowPedWithMouse(const CVector& ThisCamsTarget, float TargetOrientation);
    void Process_M16_1stPerson(const CVector& ThisCamsTarget, float TargetOrientation);
    void ProcessPedsDeadBaby();
    void Finalise_DW_CineyCams(CVector* pSrc, CVector* pDst, float roll, float fov, float nearClip, float degreeShake);
    bool Process_DW_HeliChaseCam(bool bCheckValid);
    bool Process_DW_BirdyCam(bool bCheckValid);
    bool Process_DW_CamManCam(bool bCheckValid);
    bool Process_DW_PlaneSpotterCam(bool bCheckValid);
    bool Process_DW_PlaneCam1(bool bCheckValid);
    bool Process_DW_PlaneCam2(bool bCheckValid);
    bool Process_DW_PlaneCam3(bool bCheckValid);
    void Process_AttachedCam();
    void GetCoreDataForDWCineyCamMode(CEntity** pEntity, class CVehicle** pVehicle, CVector* dst, CVector* src, CVector* targetUp, CVector* targetRight, CVector* targetForward,
                                      CVector* targetMotion, float* targetVel, CVector* targetAngMotion, float* targetAngVel, class CColSphere* sph);
    bool IsTimeToExitThisDWCineyCamMode(int32 camId, CVector* pSrc, CVector* pDst, float t, bool bLineOfSightCheck);
    void CacheLastSettingsDWCineyCam();
    void Process_FollowPed_SA(const CVector& ThisCamsTarget, float TargetOrientation, bool bScriptSetAngles);
    void Process_FollowCar_SA(const CVector& ThisCamsTarget, float TargetOrientation, bool bScriptSetAngles);
    bool Process_DW_DogFightCam(bool bCheckValid);
    bool Process_DW_FishCam(bool bCheckValid);
};

class CQueuedMode
{
public:
    int16 Mode;
    float Duration;
    int16 MinZoom;
    int16 MaxZoom;
};

const float MAX_HORIZ_MOUSE_ACCEL = 0.005f;
const float MIN_HORIZONTAL_ACCEL = MAX_HORIZ_MOUSE_ACCEL / 16.0f;

class CCamera : public CPlaceable
{
    // CEntity::GetIsBoundingBoxOnScreen reads m_vecFrustumWorldNormals directly
    friend class CEntity;

public:
    void PersistFOV(bool bSet)
    {
        m_bPersistFOV = bSet;
    }
    void ForceCinemaCam(bool bSet)
    {
        m_bForceCinemaCam = bSet;
    }
    bool IsCamMoveScriptRunning()
    {
        return CTimer::GetTimeInMilliseconds() <= m_vectorMoveEndTime;
    }
    bool IsCamTrackScriptRunning()
    {
        return CTimer::GetTimeInMilliseconds() <= m_vectorTrackEndTime;
    }
    void AddShakeSimple(float durationMs, int32 shakeCamId, float degreeOfShake);
    void SetCameraDirectlyInFrontForFollowPed_CamOnAString();
    void CamShake(float Power, float xCoor, float yCoor, float zCoor);
    void ResetCamShakeForce()
    {
        m_fCamShakeForce = 0.0f;
    }
    static float m_fMouseAccelHorzntl;
    static float m_fMouseAccelVertical;
    static float m_f3rdPersonCHairMultX;
    static float m_f3rdPersonCHairMultY;
    static bool m_bUseMouse3rdPerson;
    bool m_bCamDirectlyBehind;
    bool m_bCamDirectlyInFront;
    bool m_bCullZoneChecksOn;
    bool m_bInFirstPersonOnFoot;
    bool m_bLeftFirstPersonByTargeting;
    bool m_bIdleOn;
    bool m_bInATunnelAndABigVehicle;
    bool m_bIgnoreFadingStuffForMusic;
    bool m_bPlayerIsInGarage;
    bool m_bPlayerWasOnBike;
    bool m_bJustCameOutOfGarage;
    bool m_bJustInitalised;
    bool m_bJust_Switched;
    bool m_bLookingAtPlayer;
    bool m_bLookingAtVector;
    bool m_bMoveCamToAvoidGeom;
    bool m_bObbeCinematicPedCamOn;
    bool m_bObbeCinematicCarCamOn;
    bool m_bRestoreByJumpCut;
    bool m_bUseNearClipScript;
    bool m_bStartInterScript;
    bool m_bTargetJustBeenOnTrain;
    bool m_bTargetJustCameOffTrain;
    bool m_bUseSpecialFovTrain;
    bool m_bUseTransitionBeta;
    bool m_bUseScriptZoomValuePed;
    bool m_bUseScriptZoomValueCar;
    bool m_bWaitForInterpolToFinish;
    bool m_bWantsToSwitchWidescreenOff;
    bool m_WideScreenOn;
    bool m_bHeadBob;
    bool m_bEnable1rstPersonCamCntrlsScript;
    bool m_bAllow1rstPersonWeaponsCamera;
    bool m_bDisableFirstPersonInCar;
    bool m_bGarageFixedCamPositionSet;
    bool m_vecDoingSpecialInterPolation;
    bool m_bScriptParametersSetForInterPol;
    bool m_bFading;
    bool m_bMusicFading;
    bool m_bFailedCullZoneTestPreviously;
    bool m_FadeTargetIsSplashScreen;
    bool WorldViewerBeingUsed;
    uint8 m_uiTransitionState;
    uint8 ActiveCam;
    uint32 m_uiCamShakeStart;
    uint32 m_uiFirstPersonCamLastInputTime;
    uint32 m_uiTimeLastChange;
    uint32 m_uiTimeTransitionStart;
    uint32 m_uiTransitionDuration;
    uint32 m_uiTransitionDurationTargetCoors;
    int m_BlurBlue;
    int m_BlurGreen;
    int m_BlurRed;
    int32 m_BlurType;
    int m_iWorkOutSpeedThisNumFrames;
    int m_iNumFramesSoFar;
    int m_motionBlur;
    int m_imotionBlurAddAlpha;
    int m_iCheckCullZoneThisNumFrames;
    int m_iZoneCullFrameNumWereAt;
    int WhoIsInControlOfTheCamera;
    int32 m_nCarZoom;
    float m_fCarZoomBase;
    float m_fCarZoomTotal;
    float m_fCarZoomSmoothed;
    float m_fCarZoomValueScript;
    int32 m_nPedZoom;
    float m_fPedZoomBase;
    float m_fPedZoomTotal;
    float m_fPedZoomSmoothed;
    float m_fPedZoomValueScript;
    float CamFrontXNorm;
    float CamFrontYNorm;
    float DistanceToWater;
    float HeightOfNearestWater;
    float FOVDuringInter;
    float LODDistMultiplier;
    enum
    {
        FRUSTUM_LEFT,
        FRUSTUM_RIGHT,
        FRUSTUM_BOTTOM,
        FRUSTUM_TOP,
    };
    enum
    {
        TRANS_NONE,
        TRANS_INTERPOLATION,
        TRANS_JUMP_CUT,
    };
    float GenerationDistMultiplier;
    float m_fAlphaDuringInterPol;
    float m_fBetaDuringInterPol;
    float m_fBetaWhenInterPol;
    float m_fFOVWhenInterPol;
    float m_fFOVSpeedAtStartInter;
    float m_PedOrientForBehindOrInFront;
    float m_CameraAverageSpeed;
    float m_CameraSpeedSoFar;
    float m_fCamShakeForce;
    float m_fFovForTrain;
    float m_fNearClipScript;
    float m_ScreenReductionPercentage;
    float Orientation;
    float PlayerExhaustion;
    float SoundDistUp;
    float SoundDistUpAsRead;
    float SoundDistUpAsReadOld;
    float m_fAvoidTheGeometryProbsTimer;
    int16 m_nAvoidTheGeometryProbsDirn;
    float m_fStartingFOVForInterPol;
    CCam Cams[3];
    class CGarage* pToGarageWeAreIn;
    class CGarage* pToGarageWeAreInForHackAvoidFirstPerson;
    CQueuedMode m_PlayerMode;
    CQueuedMode PlayerWeaponMode;
    CVector m_PreviousCameraPosition;
    CVector m_cvecAimingTargetCoors;
    CVector m_vecFixedModeVector;
    CVector m_vecFixedModeSource;
    CVector m_vecFixedModeUpOffSet;
    CVector m_cvecStartingSourceForInterPol;
    CVector m_cvecStartingTargetForInterPol;
    CVector m_cvecStartingUpForInterPol;
    CVector m_cvecSourceSpeedAtStartInter;
    CVector m_cvecTargetSpeedAtStartInter;
    CVector m_cvecUpSpeedAtStartInter;
    CVector m_vecSourceWhenInterPol;
    CVector m_vecTargetWhenInterPol;
    CVector m_vecUpWhenInterPol;
    CVector m_vecClearGeometryVec;
    CVector m_vecGameCamPos;
    CVector SourceDuringInter;
    CVector TargetDuringInter;
    CVector UpDuringInter;
    CVector m_vecAttachedCamOffset;
    CVector m_vecAttachedCamLookAt;
    float m_fAttachedCamAngle;
    rw::Camera* m_pRwCamera;
    CEntity* pTargetEntity;
    CEntity* pAttachedEntity;
    bool m_bMirrorActive;
    bool m_bResetOldMatrix;
    CMatrix m_cameraMatrix;

protected:
    CMatrix m_cameraMatrixOld;
    CMatrix m_viewMatrix;
    CMatrix m_matInverse;
    CMatrix m_matMirrorInverse;
    CMatrix m_matMirror;
    CVector m_vecFrustumNormals[4];
    CVector m_vecFrustumWorldNormals[4];
    CVector m_vecFrustumWorldNormals_Mirror[4];
    float m_fFrustumPlaneOffsets[4];
    float m_fFrustumPlaneOffsets_Mirror[4];
    float m_fFloatingFade;
    float m_fFloatingFadeMusic;
    float m_fTimeToFadeOut;
    float m_fTimeToFadeMusic;
    float m_fTimeToWaitToFadeMusic;
    float m_fFractionInterToStopMoving;
    float m_fFractionInterToStopCatchUp;
    float m_fFractionInterToStopMovingTarget;
    float m_fFractionInterToStopCatchUpTarget;
    float m_fGaitSwayBuffer;
    float m_fScriptPercentageInterToStopMoving;
    float m_fScriptPercentageInterToCatchUp;
    uint32 m_fScriptTimeForInterPolation;
    int16 m_iFadingDirection;
    int m_iModeObbeCamIsInForCar;
    int16 m_iModeToGoTo;
    int16 m_iMusicFadingDirection;
    int16 m_iTypeOfSwitch;

public:
    int32 m_numExtrasEntitysToIgnore;
    CEntity* m_pExtrasEntitysToIgnore[2];
    float m_duckZMod;
    float m_duckZMod_Aim;
    double m_vectorTrackStartTime;
    double m_vectorTrackEndTime;
    CVector m_vectorTrackFrom;
    CVector m_vectorTrackTo;
    bool m_bVectorTrackSmoothEnds;
    CVector m_VectorTrackScript;
    bool m_bVectorTrackScript;
    float m_DegreeHandShake;
    double m_shakeStartTime;
    double m_shakeEndTime;
    int32 m_CurShakeCam;
    double m_FOVLerpStartTime;
    double m_FOVLerpEndTime;
    float m_FOVLerpStart;
    float m_FOVLerpEnd;
    bool m_bFOVLerpSmoothEnds;
    bool m_bFOVScript;
    float m_MyFOV;
    double m_vectorMoveStartTime;
    double m_vectorMoveEndTime;
    CVector m_vectorMoveFrom;
    CVector m_vectorMoveTo;
    bool m_bVectorMoveSmoothEnds;
    CVector m_VectorMoveScript;
    bool m_bVectorMoveScript;
    bool m_bPersistFOV;
    bool m_bPersistCamPos;
    bool m_bPersistCamLookAt;
    bool m_bForceCinemaCam;
    bool GetLookingLRBFirstPerson();
    bool GetLookingForwardFirstPerson();
    operator rw::Camera*()
    {
        return m_pRwCamera;
    }
    const CMatrix& GetViewMatrix() const;
    void UpdateViewMatrix()
    {
        m_viewMatrix.Update();
    }
    CVector* GetGameCamPosition();
    void CalculateDerivedValues(bool bMirror, bool bUpdateOrientation);
    void Init();
    void Process();
    void CamControl();
    void ProcessFade();
    void SetRwCamera(rw::Camera* pRwCamera);
    bool Get_Just_Switched_Status();
    int GetLookDirection();
    void SetFadeColour(uint8 RedFade, uint8 GreenFade, uint8 BlueFade);
    void Fade(float FadeOutTime, int16 OutOrIn);
    void Restore();
    void RestoreWithJumpCut();
    bool GetFading();
    void SetCamPositionForFixedMode(const CVector& CamPosToGoTo, const CVector& UpOffsets);
    void DrawBordersForWideScreen();
    void ProcessMusicFade();
    void RenderMotionBlur();
    void SetMotionBlurAlpha(int blur);
    void InitialiseScriptableComponents();
    void ResetDuckingSystem(CPed* pPed);
    void PersistLookAt(bool bSet)
    {
        m_bPersistCamLookAt = bSet;
    }
    void PersistPosition(bool bSet)
    {
        m_bPersistCamPos = bSet;
    }
    float GetAverageCameraSpeed()
    {
        return m_CameraAverageSpeed;
    }
    void SetParametersForScriptInterpolation(float PercentageInterToStopMoving, float PercentageInterToCatchUp, uint32 TimeForInterPolation);
    void ProcessWideScreenOn();
    void ProcessVectorTrackLinear();
    void ProcessVectorTrackLinear(float t);
    void ProcessVectorMoveLinear();
    void ProcessVectorMoveLinear(float t);
    void ProcessFOVLerp();
    void ProcessFOVLerp(float t);
    void ProcessScriptedCommands();
    float Find3rdPersonQuickAimPitch();
    bool ConsiderPedAsDucking(CPed* pPed);
    void SetMotionBlur(int Red, int Green, int Blue, int blur, int Type);
    bool Using1stPersonWeaponMode();
    void SetCameraDirectlyBehindForFollowPed_CamOnAString();
    void SetZoomValueFollowPedScript(int16 ZoomVal);
    int GetFadingDirection();
    void StartTransition(int16 Mode);
    void StartTransitionWhenNotFinishedInter(int16 Mode);
    void UpdateAimingCoors(const CVector& NewAimingCoors);
    void TakeControl(CEntity* NewTarget, int16 CamMode, int16 CamSwitchStyle, int WhoIsTakingControl);
    void TakeControlNoEntity(const CVector& TargetCoors, int16 CamSwitchStyle, int WhoIsTakingControl);
    void TakeControlAttachToEntity(CEntity* NewTarget, CEntity* AttachEntity, CVector& vecOffset, CVector& vecLookAt, float fTilt, int16 CamSwitchStyle, int WhoIsTakingControl);
    const CMatrix& GetInverseMatrix() const
    {
        return m_matInverse;
    }
    const CMatrix& GetMirrorInverseMatrix() const
    {
        return m_matMirrorInverse;
    }
    const CVector& GetLeftFrustumNormal() const
    {
        return m_vecFrustumNormals[FRUSTUM_LEFT];
    }
    const CVector& GetRightFrustumNormal() const
    {
        return m_vecFrustumNormals[FRUSTUM_RIGHT];
    }
    const CVector& GetBottomFrustumNormal() const
    {
        return m_vecFrustumNormals[FRUSTUM_BOTTOM];
    }
    const CVector& GetTopFrustumNormal() const
    {
        return m_vecFrustumNormals[FRUSTUM_TOP];
    }
    const CVector* GetFrustumWorldNormals() const
    {
        return m_vecFrustumWorldNormals;
    }
    const CVector* GetFrustumWorldNormals_Mirror() const
    {
        return m_vecFrustumWorldNormals_Mirror;
    }
    const float* GetFrustumPlaneOffsets() const
    {
        return m_fFrustumPlaneOffsets;
    }
    const float* GetFrustumPlaneOffsets_Mirror() const
    {
        return m_fFrustumPlaneOffsets_Mirror;
    }
    bool IsSphereVisible(const CVector& posn, float radius, const CMatrix* pMat)
    {
        const CVector vecCentre = *pMat * posn;
        if (vecCentre.y + radius < CDraw::GetNearClipZ())
            return false;
        if (vecCentre.y - radius > CDraw::GetFarClipZ())
            return false;
        if (vecCentre.x * GetLeftFrustumNormal().x + vecCentre.y * GetLeftFrustumNormal().y > radius)
            return false;
        if (vecCentre.x * GetRightFrustumNormal().x + vecCentre.y * GetRightFrustumNormal().y > radius)
            return false;
        if (vecCentre.y * GetBottomFrustumNormal().y + vecCentre.z * GetBottomFrustumNormal().z > radius)
            return false;
        if (vecCentre.y * GetTopFrustumNormal().y + vecCentre.z * GetTopFrustumNormal().z > radius)
            return false;
        return true;
    }
    bool IsSphereVisible(const CVector& posn, float radius)
    {
        if (IsSphereVisible(posn, radius, &GetInverseMatrix()))
            return true;
        if (m_bMirrorActive)
            return IsSphereVisible(posn, radius, &GetMirrorInverseMatrix());
        return false;
    }
    bool IsSphereVisible2d(const CVector& posn, float radius)
    {
        return IsSphereVisible(posn, radius, &m_matInverse) ? true : false;
    }
    void SetCameraUpForMirror();
    void DealWithMirrorBeforeConstructRenderList(bool bMirrorActive, CVector MirrorNormal, float MirrorV, CMatrix* pMatrix);
    void RestoreCameraAfterMirror();
    CMatrix& GetMatrix()
    {
        return m_cameraMatrix;
    }
    float GetGaitSway()
    {
        return m_fGaitSwayBuffer;
    }
    void SetZoomValueCamStringScript(int16 ZoomVal);
    int GetScreenFadeStatus();
    int GetBlurType()
    {
        return m_BlurType;
    }
    float CalculateGroundHeight(uint32 nBoundBoxPos);
    void SetNewPlayerWeaponMode(int16 Mode, int16 MinZoom, int16 MaxZoom);
    bool Find3rdPersonCamTargetVector(float fRange, CVector vecGunMuzzle, CVector& vecSource, CVector& vecTarget);
    static bool Find3rdPersonCamTargetVector(const SPlayerAim& aim, float fRange, CVector vecGunMuzzle, CVector& vecSource, CVector& vecTarget);
    void ClearPlayerWeaponMode();
    enum
    {
        FADE_OUT,
        FADE_IN,
    };
    void SetNearClipScript(float NearClipValue);
    void SetWideScreenOn();
    void SetWideScreenOff();
    bool ConeCastCollisionResolve(CVector* pPos, CVector* pLookAt, CVector* pDest, float rad, float minDist, float* pDist);
    bool CameraColDetAndReact(CVector* pSource, CVector* pVecTargetCoords);
    void AvoidTheGeometry(const CVector& TheCamPos, const CVector& TheTargetPos, CVector& ResultantCameraPos, float fFOV);
    float GetRoughDistanceToGround();
    bool IsExtraEntityToIgnore(CEntity* pEntity);
    void CopyCameraMatrixToRWCam(bool bMirrorCam);
    void CameraGenericModeSpecialCases(CPed* pPed);
    void CameraVehicleModeSpecialCases(class CVehicle* pVehicle);
    void CameraPedAimModeSpecialCases(CPed* pPed);
    void CameraPedModeSpecialCases(CPed* pPed);
    static void SetCamCollisionVarDataSet(int32 id);
    static void SetColVarsAimWeapon(int32 nAimType);
    static void SetColVarsPed(int32 nType, int32 nPedZoom);
    static void SetColVarsVehicle(int32 nType, int32 nCarZoom);
    void HandleCameraMotionForDucking(CPed* pPed, CVector* pSource, CVector* pTarget, bool bIsLookingBehind);
    void HandleCameraMotionForDuckingDuringAim(CPed* pPed, CVector* pSource, CVector* pTarget, bool bIsLookingBehind);
    void VectorTrackLinear(CVector* pTo, CVector* pFrom, float time, bool bSetSmoothEnds);
    void ProcessShake();
    void ProcessShake(float time);
    void LerpFOV(float from, float to, float time, bool bSetSmoothEnds);
    void VectorMoveLinear(CVector* pTo, CVector* pFrom, float time, bool bSetSmoothEnds);
    void DontProcessObbeCinemaCamera();
    void GetScreenRect(class CRect& rect);
    bool GetArrPosForVehicleType(int eTypeOfVehicle, int& ArrPosResult);
    // one per model
    class CVehicleCamTweak
    {
    public:
        int32 m_ModelId;
        float m_LenMod;
        float m_TargetZMod;
        float m_PitchMod;
        CVehicleCamTweak()
        {
            Reset();
        }
        ~CVehicleCamTweak() {}
        void Reset()
        {
            m_ModelId = -1;
            m_LenMod = 1.0f;
            m_TargetZMod = 1.0f;
            m_PitchMod = 0.0f;
        }
        void Set(int32 mid, float len, float targetZMod, float pitchMod)
        {
            m_ModelId = mid;
            m_LenMod = len;
            m_TargetZMod = targetZMod;
            m_PitchMod = pitchMod;
        }
    };
#define NUM_VEHICLE_CAM_TWEAKS 5
    CCamera::CVehicleCamTweak m_VehicleTweaks[NUM_VEHICLE_CAM_TWEAKS];
    bool m_bInitedVehicleCamTweaks;
    float m_VehicleTweakLenMod;
    float m_VehicleTweakTargetZMod;
    float m_VehicleTweakPitchMod;
    int32 m_VehicleTweakLastModelId;
    void InitCameraVehicleTweaks();
    void ApplyVehicleCameraTweaks(class CVehicle* pVehicle);
    void SetCameraDirectlyInFrontForFollowPed_ForAPed_CamOnAString(CPed* pPed);
    void StoreValuesDuringInterPol(CVector& TheSource, CVector& TheTarget, CVector& TheUp, float& TheFOV);
    void CalculateFrustumPlanes(bool bMirrored);
    bool TryToStartNewCamMode(int32 MovieCamMode);
    bool IsItTimeForNewcam(int32 MovieCamMode, int32 TimeWhenStarted);
    void ProcessObbeCinemaCameraCar();
    void ProcessObbeCinemaCameraTrain();
    void ProcessObbeCinemaCameraHeli();
    void ProcessObbeCinemaCameraPlane();
    void ProcessObbeCinemaCameraBoat();
    void UpdateTargetEntity();
    void ImproveNearClip(class CVehicle* pVehicle, CPed* pPed, CVector* pSource, CVector* pTarget);
    void CalculateMirroredMatrix(CVector MirrorNormal, float MirrorV, CMatrix* pMat, CMatrix* pResult);
    CCamera();
    ~CCamera();
    const CMatrix& GetOldMatrix() const
    {
        return m_cameraMatrixOld;
    }
    void UpdateSoundDistances();
};

inline const CMatrix& CCamera::GetViewMatrix() const
{
    return m_viewMatrix;
}

// the first ten are the player's on foot
enum
{
    CAM_COL_VARS_PLAYER_AIM_WEAP_ONFOOT,
    CAM_COL_VARS_PLAYER_AIM_WEAP_ONBIKE,
    CAM_COL_VARS_PLAYER_AIM_WEAP_INCAR,
    CAM_COL_VARS_PLAYER_AIM_WEAP_MELEE,
    CAM_COL_VARS_PLAYER_OUTSIDE_NEAR_RANGE,
    CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE,
    CAM_COL_VARS_PLAYER_OUTSIDE_FAR_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_NEAR_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_MED_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_MED_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_MED_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_MED_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_MED_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_MED_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_MED_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_FAR_RANGE,
    CAM_COL_VARS_MAX,
};

struct SCamColVars
{
    float camRad;
    float maxCamRad;
    float camMinDist;
    float distToModClipping;
    float clippingDistance;
    float speedZoomOut;
};

// the cinema cameras' hand-held shake
class CHandShaker
{
public:
    CVector ang;
    CVector lim;
    CVector motion;
    CVector vel;
    CVector slow;
    CMatrix resultMat;
    float scaleReactionMin;
    float scaleReactionMax;
    int32 twitchFreq;
    float twitchVel;
    CHandShaker()
    {
        SetDefaults();
    }
    ~CHandShaker() {}
    void Reset();
    void SetDefaults();
    void Process(float degree);
};

extern CCamera TheCamera;

void CamShakeNoPos(CCamera* pCam, float Power);

static const float gPedCylinderWidth = 1.0f;

float GetNearestDistanceOfPedSphereToCameraNearClip(CPed* pPed);

extern "C" float gLastRadiusUsedInCollisionPreventionOfCamera;

extern bool gbFirstPersonRunThisFrame;
extern bool gAllowScriptedFixedCameraCollision;
extern uint8 gCurCamColVars;
extern float gCurDistForCam;
