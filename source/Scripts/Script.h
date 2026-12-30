#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Renderer/Color.h"

#include <string.h>

#define DEFAULT_HUD_WIDTH 640.0f
#define DEFAULT_HUD_HEIGHT 448.0f
#define HUD_MULT_X ((float)RsGlobal.screenWidth / DEFAULT_HUD_WIDTH)
#define HUD_MULT_Y ((float)RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT)

class CBuilding;
class CCheckpoint;
class CEntity;
class CObject;
class CPed;
class CRunningScript;
class CSprite2d;
class CTask;
class CVehicle;
class FxSystem_c;

#define NUM_SCRIPTS 96
#define SCRIPT_CAR_SPIN_PER_TIME_STEP 0.5f
#define SCRIPT_SLIDE_PER_TIME_STEP 0.5f
#define SCRIPT_SEARCHLIGHT_PER_TIME_STEP 0.5f
#define SCRIPT_ROTATE_PER_TIME_STEP 0.5f
#define SIZE_MAIN_SCRIPT 200000
#define SIZE_MISSION_SCRIPT 69000
#define SIZE_SCRIPT_SPACE (SIZE_MAIN_SCRIPT + SIZE_MISSION_SCRIPT)
// main.scm's $PLAYER_CHAR and $PLAYER_ACTOR, filled each frame as it would have
#define SCRIPT_VAR_PLAYER_CHAR 2
#define SCRIPT_VAR_PLAYER_ACTOR 3
#define NUM_MISSION_LOCAL_VARIABLES 1024
#define NUM_LOCAL_VARIABLES 34
#define SCRIPT_TIMERA 32
#define SCRIPT_TIMERB 33
#define SCRIPT_ONE_OFF_TIME_STEP 2.0f
#define MAX_STACK_DEPTH 8
#define SCRIPT_TEXT_LABEL_LENGTH 8
#define SCRIPT_TEXT_LABEL16_LENGTH 16
#define NUM_MISSION_CLEANUP_ENTITIES 75
#define NUM_STUCK_CARS 16
#define NUM_USED_OBJECTS 395
#define USED_OBJECT_NAME_LENGTH 24
#define NUM_SCRIPT_RESOURCES 75
#define STREAMED_SCRIPT_NAME_LENGTH 20
#define NUM_SCRIPT_SPHERES 16
#define NUM_INTRO_TEXT_LINES 96
#define NUM_INTRO_RECTANGLES 128
#define NUM_SCRIPT_SPRITES 128
#define NUM_BUILDING_SWAPS 25
#define NUM_INVISIBILITY_SETTINGS 20
#define NUM_CONNECT_LODS_OBJECTS 10
#define NUM_ATTACHED_ANIM_GROUPS 8
#define ATTACHED_ANIM_GROUP_NAME_LENGTH 16
#define NUM_CARDS_IN_STACK 312
#define NUM_SCRIPT_EFFECT_SYSTEMS 32
#define NUM_SCRIPT_SEARCHLIGHTS 8
#define SCRIPT_SEARCHLIGHT_ID_OFFSET 534            // the searchlights' cone ids (CHeli::StoreSearchLightCone's UniqueID), one per ScriptSearchLightArray entry
#define NUM_SCRIPT_CHECKPOINTS 20
#define NUM_SCRIPT_SEQUENCE_TASKS 64
#define NUM_SWITCH_JUMP_TABLE_ENTRIES 75
// the (value, address) pairs a SWITCH_START carries after its four arguments, and a SWITCH_CONTINUED
#define SWITCH_START_MAX_CASES 7
#define SWITCH_CONTINUED_MAX_CASES 9
#define SCRIPT_ANY_WHEEL 4
#define SCRIPT_METRES_PER_FOOT 0.3f
#define NUM_SCRIPT_PARAMS 32

#define SCRIPT_THING_INDEX_MASK 0xffff
#define SCRIPT_THING_REFERENCE_SHIFT 16
#define SCRIPT_THING_MAX_REFERENCE 0xfffe

#define SCRIPT_FIND_GROUND_Z (-100.0f)

#define ANDOR_ALL_MIN 1
#define ANDOR_ALL_MAX 8
#define ANDOR_ANY_MIN 21
#define ANDOR_ANY_MAX 28

#define UPSIDEDOWN_CAR_TIME 2000

#define SCRIPT_CORONA_ID_ROW_SIZE 12001.0f

#define SCRIPT_VEHICLE_CAM_TWEAK (NUM_VEHICLE_CAM_TWEAKS - 1)
#define STUCK_CAR_NO_LAST_POS (-5000.0f)

#define INTRO_TEXT_X_SCALE 0.48f
#define INTRO_TEXT_Y_SCALE 1.12f
#define INTRO_TEXT_WRAP_X 182.0f
#define INTRO_TEXT_CENTRE_SIZE DEFAULT_HUD_WIDTH

#define SCRIPT_STAND_STILL_FOREVER 999999
#define SCRIPT_MAX_ENTITIES_FOUND 16
// a task command's time argument: -1 for the task's own default time, -2 for one that never runs out
#define SCRIPT_TIME_DEFAULT (-1)
#define SCRIPT_TIME_FOREVER (-2)
#define SCRIPT_LOOK_AT_TIME 20000
#define SCRIPT_LOOK_AT_FOREVER 0x7fffffff
#define SCRIPT_SEEK_TIME 50000

#define SEARCHLIGHT_STATE_ACTIVE 0x80
#define NUM_CARDS_IN_DECK 52

enum eSaveTypes
{
    eCheckpointSave,
    eAutoSave,
    eTeminateSave,
    eExitSave,
    eOddjobSave,
    eStartmissionSave,
    eNormalSave,
};

enum
{
    CLEANUP_UNUSED,
    CLEANUP_CAR,
    CLEANUP_CHAR,
    CLEANUP_OBJECT,
    CLEANUP_EFFECT_SYSTEM,
    CLEANUP_PEDGROUP,
    CLEANUP_THREAT_LIST,
    CLEANUP_ATTRACTOR,
    CLEANUP_SEQUENCE_TASK,
    CLEANUP_DECISION_MAKER,
    CLEANUP_FRIEND_LIST,
    CLEANUP_SEARCHLIGHT,
    CLEANUP_CHECKPOINT,
    CLEANUP_TEXTURE_DICTIONARY,
};

struct cleanup_entity_struct
{
    uint8 Type;
    int32 Id;
};

enum EScriptCrossHair
{
    SCRIPT_CROSSHAIR_OFF,
    SCRIPT_CROSSHAIR_NORMAL,
    SCRIPT_CROSSHAIR_CAMERA,
};

class CMissionCleanup
{
    cleanup_entity_struct cleanup_entities[NUM_MISSION_CLEANUP_ENTITIES];
    uint8 Count;
    cleanup_entity_struct* FindFree();

public:
    void Init();
    void Process();
    void CheckIfCollisionHasLoadedForMissionObjects();
    void AddEntityToList(int32 Id, uint8 Type);
    void RemoveEntityFromList(int32 Id, uint8 Type);
    cleanup_entity_struct* GetMissionEntities()
    {
        return cleanup_entities;
    }
    void DoFadeScrewUpCheck();
};

struct stuck_car_data
{
    int32 CarID;
    CVector LastPos;
    int32 LastChecked;
    float StuckRadius;
    int32 CheckTime;
    bool bStuck;
    bool bWarpCar;
    bool bWarpIfStuckFlag;
    bool bWarpIfUpsideDownFlag;
    bool bWarpIfInWaterFlag;
    int8 NumberOfNodesToCheck;
};

class CStuckCarCheck
{
    stuck_car_data Cars[NUM_STUCK_CARS];
    void ResetArrayElement(uint16 Index);

public:
    void Init();
    void Process();
    void AddCarToCheck(int32 NewCarID, float StuckRad, uint32 CheckEvery, bool bWarpCar, bool bStuckFlag, bool bUpsideDownFlag, bool bInWaterFlag, int8 NumberOfNodesToCheck);
    void RemoveCarFromCheck(int32 RemoveCarID);
    bool HasCarBeenStuckForAWhile(int32 CheckCarID);
    bool IsCarInStuckCarArray(int32 CheckCarID);
};

enum
{
    SCOPE_DONTMATTER,
    SCOPE_LOCAL,
    SCOPE_GLOBAL,
};

class CRunningScript
{
public:
    CRunningScript* pNext;
    CRunningScript* pPrevious;
    char ScriptName[SCRIPT_TEXT_LABEL_LENGTH];
    uint8* BaseAddressOfThisScript;
    uint8* PCPointer;
    uint8* PCStack[MAX_STACK_DEPTH];
    uint16 StackDepth;
    int32 Locals[NUM_LOCAL_VARIABLES];
    bool bActive;
    bool CmpFlag;
    bool IsThisAMissionScript;
    bool bIsThisAMiniGameScript;
    uint32 ActivateTime;
    uint16 AndOrState;
    bool NotForLatestExpression;
    bool DeatharrestCheckEnabled;
    bool DoneDeatharrest;
    int32 EndOfScriptedCutscenePC;
    bool ThisMustBeTheOnlyMissionRunning;
    bool IsCustomScript;            // a cleo custom script (CCustomScript), not one of ScriptsArray's
    uint16 GetIndexOfGlobalVariable();
    int32* GetPointerToScriptVariable(uint8 VariableScope);
    void UpdatePC(int32 NewPCValue);
    void Init();
    bool Process();
    int8 ProcessOneCommand();
    static void ProcessCommands(void* pScript);
    static int16 LastCommand;            // the command being run, for a crash's message
    int8 ProcessCommands0To99(int32 CurrCommand);
    int8 ProcessCommands100To199(int32 CurrCommand);
    int8 ProcessCommands200To299(int32 CurrCommand);
    int8 ProcessCommands300To399(int32 CurrCommand);
    int8 ProcessCommands400To499(int32 CurrCommand);
    int8 ProcessCommands500To599(int32 CurrCommand);
    int8 ProcessCommands600To699(int32 CurrCommand);
    int8 ProcessCommands700To799(int32 CurrCommand);
    int8 ProcessCommands800To899(int32 CurrCommand);
    int8 ProcessCommands900To999(int32 CurrCommand);
    int8 ProcessCommands1000To1099(int32 CurrCommand);
    int8 ProcessCommands1100To1199(int32 CurrCommand);
    int8 ProcessCommands1200To1299(int32 CurrCommand);
    int8 ProcessCommands1300To1399(int32 CurrCommand);
    int8 ProcessCommands1400To1499(int32 CurrCommand);
    int8 ProcessCommands1500To1599(int32 CurrCommand);
    int8 ProcessCommands1600To1699(int32 CurrCommand);
    int8 ProcessCommands1700To1799(int32 CurrCommand);
    int8 ProcessCommands1800To1899(int32 CurrCommand);
    int8 ProcessCommands1900To1999(int32 CurrCommand);
    int8 ProcessCommands2000To2099(int32 CurrCommand);
    int8 ProcessCommands2100To2199(int32 CurrCommand);
    int8 ProcessCommands2200To2299(int32 CurrCommand);
    int8 ProcessCommands2300To2399(int32 CurrCommand);
    int8 ProcessCommands2400To2499(int32 CurrCommand);
    int8 ProcessCommands2500To2599(int32 CurrCommand);
    int8 ProcessCommands2600To2699(int32 CurrCommand);
    void ShutdownThisScript();
    void RemoveScriptFromList(CRunningScript** ppList);
    void AddScriptToList(CRunningScript** ppList);
    int32* GetPointerToLocalVariable(uint32 VarIndex);
    int32* GetPointerToLocalArrayElement(uint32 BaseAddress, uint16 ElementNumber, uint8 SizeOfEachElement);
    void ReadArrayInformation(int32 bUpdatePC, uint16* pReturnArrayBaseAddress, int32* pReturnArrayIndex);
    void ReadTextLabelFromScript(char* pStringToFill, uint8 MaxStringLength);
    void CollectParameters(int16 Number);
    int32 CollectNextParameterWithoutIncreasingPC();
    void StoreParameters(int16 Number);
    void ReadParametersForNewlyStartedScript(CRunningScript* pNewScript);
    void UpdateCompareFlag(bool LatestResult);
    void LocateCharCommand(int32 CurrCommand);
    void LocateCharCharCommand(int32 CurrCommand);
    void LocateCharCarCommand(int32 CurrCommand);
    void LocateCharObjectCommand(int32 CurrCommand);
    void LocateCarCommand(int32 CurrCommand);
    void LocateObjectCommand(int32 CurrCommand);
    void CharInAreaCheckCommand(int32 CurrCommand);
    void CarInAreaCheckCommand(int32 CurrCommand);
    void ObjectInAreaCheckCommand(int32 CurrCommand);
    void CharInAngledAreaCheckCommand(int32 CurrCommand);
    void ObjectInAngledAreaCheckCommand(int32 CurrCommand);
    void FlameInAngledAreaCheckCommand(int32 CurrCommand);
    void DoDeatharrestCheck();
    int16 GetPadState(uint16 PadNumber, uint16 ButtonNumber);
    bool IsPedDead(CPed* pPed);
    void GivePedScriptedTask(int32 iPedID, CTask* pTask, int32 CurrCommand);
    void PlayAnimScriptCommand(int32 CurrCommand);
    void SetCharCoordinates(CPed* pPed, float NewX, float NewY, float NewZ, bool bWarpGang, bool bOffset);
    void GetCorrectPedModelIndexForEmergencyServiceType(int32 PedType, int32* pPedModelIndex);
    void ScriptTaskPickUpObject(int32 CurrCommand);
    void CommandNotSupported(int32 CurrCommand);            // a command whose system is gone: its arguments are read, the console told once
};

struct UsedObjects
{
    char Name[USED_OBJECT_NAME_LENGTH];
    int32 Index;
};

struct intro_text_line
{
    float ScriptTextXScale;
    float ScriptTextYScale;
    CRGBA ScriptTextColor;
    bool ScriptTextJustify;
    bool ScriptTextCentre;
    bool ScriptTextBackgrnd;
    bool ScriptTextBackgrndOnlyText;
    float ScriptTextWrapX;
    float ScriptTextCentreSize;
    CRGBA ScriptTextBackgrndColor;
    bool ScriptTextProportional;
    CRGBA ScriptTextDropShadowColour;
    int8 ScriptTextDropShadow;
    int8 ScriptTextEdge;
    bool ScriptTextBeforeFade;
    bool ScriptTextRightJustify;
    uint8 Pad;
    int32 ScriptTextFontStyle;
    float ScriptTextAtX;
    float ScriptTextAtY;
    char ScriptTextLabel[SCRIPT_TEXT_LABEL_LENGTH];
    int32 NumberToInsert1;
    int32 NumberToInsert2;
};

struct script_sphere_struct
{
    bool bUsed;
    uint8 Pad;
    uint16 ReferenceIndex;
    uint32 UniqueId;
    CVector Centre;
    float Radius;
};

enum EScriptWindowType
{
    WINDOW_NONE,
    WINDOW_HEADER_AND_TEXT,
    WINDOW_HEADER_NO_TEXT,
    WINDOW_SOLID_COLOUR,
    WINDOW_SPRITE_NO_ROTATION,
    WINDOW_SPRITE_WITH_ROTATION,
};

struct intro_script_rectangle
{
    EScriptWindowType eWindowType;
    bool ScriptRectBeforeFade;
    int16 ScriptSpriteIndex;
    float ScriptRectMinX;
    float ScriptRectMinY;
    float ScriptRectMaxX;
    float ScriptRectMaxY;
    float ScriptRectRotation;
    CRGBA ScriptRectColour;
    char pTitle[10];
    char pMessage[10];
    int32 nAlignment;
    int32 nSwirl;
};

struct building_swap_struct
{
    CBuilding* pBuilding;
    int32 NewModelIndex;
    int32 OldModelIndex;
};

struct invisibility_setting_struct
{
    CEntity* pEntity;
};

struct script_effect_struct
{
    bool bUsed;
    uint8 Pad;
    uint16 ReferenceIndex;
    FxSystem_c* pFXSystem;
};

enum
{
    SEARCHLIGHT_STATIONARY,
    SEARCHLIGHT_MOVING_TOWARDS_POINT1,
    SEARCHLIGHT_MOVING_TOWARDS_POINT2,
    SEARCHLIGHT_MOVING_TOWARDS_TARGET_ENTITY,
    SEARCHLIGHT_MOVING_TOWARDS_POINT1_TO_STOP,
};

struct script_searchlight_struct
{
    bool bUsed;
    bool bClipIfColliding;
    bool bRenderGroundLight;
    uint8 SearchLightState;
    uint16 ReferenceIndex;
    CVector SearchLightSource;
    CVector SearchLightPointAt;
    float Radius;
    float SourceRadius;
    CVector SearchLightPoint1;
    CVector SearchLightPoint2;
    float MoveSpeed;
    CEntity* pSearchLightSourceEntity;
    CEntity* pSearchLightTargetEntity;
    CObject* pSearchLightBase;
    CObject* pSearchLightHousing;
    CObject* pSearchLightBulb;
    CVector vecEllipseCentre;
    CVector vecEllipseForward;
    CVector vecEllipseSide;
};

struct script_checkpoint_struct
{
    bool bUsed;
    uint16 ReferenceIndex;
    CCheckpoint* pCheckpoint;
};

struct jump_table_entry
{
    int32 Value;
    int32 Address;
};

struct script_unique_thing_struct
{
    bool bUsed;
    uint16 ReferenceIndex;
};

#define SCRIPT_THING_SPHERE 0
#define SCRIPT_THING_EFFECT_SYSTEM 1
#define SCRIPT_THING_SEARCHLIGHT 2
#define SCRIPT_THING_CHECKPOINT 3
#define SCRIPT_THING_SEQUENCE_TASK 4
#define SCRIPT_THING_FIRE 5            // gFireManager.m_Fires
#define SCRIPT_THING_2D_EFFECT 6
#define SCRIPT_THING_DECISION_MAKER 7
#define SCRIPT_THING_PED_GROUP 8

#define SCRIPT_RESOURCE_NONE 0
#define SCRIPT_RESOURCE_ANIMATION 1
#define SCRIPT_RESOURCE_MODEL 2
#define SCRIPT_RESOURCE_DECISION_MAKER 3

struct script_resource_struct
{
    int32 ResourceIndex;
    CRunningScript* pUsedBy;
    uint16 ResourceType;
};

class CScriptResourceManager
{
    script_resource_struct ScriptResources[NUM_SCRIPT_RESOURCES];

public:
    void Initialise();
    void Save();
    void Load();
    void AddToResourceManager(int32 Index, uint32 Type, CRunningScript* pScriptUsingThisResource);
    bool RemoveFromResourceManager(int32 Index, uint32 Type, CRunningScript* pScriptFreeingThisResource);
};

struct anim_group_attached_to_char
{
    int32 CharModelIndex;
    char AnimGroupName[ATTACHED_ANIM_GROUP_NAME_LENGTH];
};

struct connect_lods_objects
{
    int32 Object1ID;
    int32 Object2ID;
};

class CTheScripts
{
public:
    static CRunningScript ScriptsArray[NUM_SCRIPTS];
    static CRunningScript* pActiveScripts;
    static CRunningScript* pIdleScripts;
    static uint8 ScriptSpace[SIZE_SCRIPT_SPACE];
    static int32 LocalVariablesForCurrentMission[NUM_MISSION_LOCAL_VARIABLES];
    static CMissionCleanup MissionCleanUp;
    static CUpsideDownCarCheck UpsideDownCars;
    static CStuckCarCheck StuckCars;
    static CScriptResourceManager ScriptResourceManager;
    static uint32 OnAMissionFlag;
    static UsedObjects UsedObjectArray[NUM_USED_OBJECTS];
    static script_sphere_struct ScriptSphereArray[NUM_SCRIPT_SPHERES];
    // the texts and rectangles have one place more than are drawn: when the others are taken, the commands write to it
    // and the count stays
    static intro_text_line IntroTextLines[NUM_INTRO_TEXT_LINES + 1];
    static uint16 NumberOfIntroTextLinesThisFrame;
    static uint8 UseTextCommands;
    static bool bUseMessageFormatting;
    static uint16 MessageCentre;
    static uint16 MessageWidth;
    static intro_script_rectangle IntroRectangles[NUM_INTRO_RECTANGLES + 1];
    static uint16 NumberOfIntroRectanglesThisFrame;
    static CSprite2d ScriptSprites[NUM_SCRIPT_SPRITES];
    static building_swap_struct BuildingSwapArray[NUM_BUILDING_SWAPS];
    static invisibility_setting_struct InvisibilitySettingArray[NUM_INVISIBILITY_SETTINGS];
    static connect_lods_objects ScriptConnectLodsObjects[NUM_CONNECT_LODS_OBJECTS];
    static anim_group_attached_to_char ScriptAttachedAnimGroups[NUM_ATTACHED_ANIM_GROUPS];
    static bool StoreVehicleWasRandom;
    static int32 StoreVehicleIndex;
    static uint8 RadarZoomValue;
    static bool RadarShowBlipOnAllLevels;
    static bool HideAllFrontEndMapBlips;
    static bool bDisplayHud;
    static float fCameraHeadingWhenPlayerIsAttached;
    static float fCameraHeadingStepWhenPlayerIsAttached;
    static bool bEnableCraneRaise;
    static bool bEnableCraneLower;
    static bool bEnableCraneRelease;
    static EScriptCrossHair bDrawCrossHair;
    static int32 ForceRandomCarModel;
    static bool bAddNextMessageToPreviousBriefs;
    static bool bScriptHasFadedOut;
    static bool bDrawOddJobTitleBeforeFade;
    static bool bDrawSubtitlesBeforeFade;
    static uint8 FailCurrentMission;
    static bool bMiniGameInProgress;
    static bool bDisplayNonMiniGameHelpMessages;
    static int16 CardStack[NUM_CARDS_IN_STACK];
    static int16 CardStackPosition;
    static script_effect_struct ScriptEffectSystemArray[NUM_SCRIPT_EFFECT_SYSTEMS];
    static script_searchlight_struct ScriptSearchLightArray[NUM_SCRIPT_SEARCHLIGHTS];
    static uint16 NumberOfScriptSearchLights;
    static script_checkpoint_struct ScriptCheckpointArray[NUM_SCRIPT_CHECKPOINTS];
    static uint16 NumberOfScriptCheckpoints;
    static script_unique_thing_struct ScriptSequenceTaskArray[NUM_SCRIPT_SEQUENCE_TASKS];
    static uint16 NumberOfEntriesStillToReadForSwitch;
    static int32 ValueToCheckInSwitchStatement;
    static bool SwitchDefaultExists;
    static int32 SwitchDefaultAddress;
    static uint16 NumberOfEntriesInSwitchTable;
    static jump_table_entry SwitchJumpTable[NUM_SWITCH_JUMP_TABLE_ENTRIES];
    static void RemoveScriptTextureDictionary();
    static bool CheckDamagedWeaponType(int32 DamagedBy, int32 GeneralWeaponType);
    static void DrawScriptSpritesAndRectangles(bool bBeforeFade);
    static void Init();
    static void Shutdown();
    static void WipeLocalVariableMemoryForMissionScript();
    static void Process();
    static void ClearIntroTextsAndRectangles();
    static CRunningScript* StartNewScript(uint8* pStartPC);
    static CRunningScript* StartNewScript(uint8* pStartPC, uint16 ScriptIndex);
    static uint16 GetScriptIndexFromPointer(CRunningScript* pScript);
    static uint8* GetMainScriptAddress(int32 Offset);            // no main.scm: any address in it ends the script that goes there
    static void Save();
    static void Load();
    static void HighlightImportantArea(uintptr_t AreaID, float X1, float Y1, float X2, float Y2, float CentreZ);
    static void HighlightImportantAngledArea(uintptr_t AreaID, float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4, float CentreZ);
    static bool IsPedStopped(CPed* pPedToCheck);
    static bool IsVehicleStopped(CVehicle* pVehicleToCheck);
    static void CleanUpThisPed(CPed* pPed);
    static void CleanUpThisVehicle(CVehicle* pVehicle);
    static int32 GetNewUniqueScriptThingIndex(int32 ArrayIndex, uint8 ArrayToUse);
    static int32 GetActualScriptThingIndex(int32 Index, uint8 ArrayToUse);
    static void DrawScriptSpheres();
    static int32 AddScriptSphere(uint32 SphereId, CVector CentreCoords, float Radius);
    static void RemoveScriptSphere(int32 ScriptSphereIndex);
    static int32 AddScriptEffectSystem(FxSystem_c* pNewFXSystem);
    static void RemoveScriptEffectSystem(int32 ScriptEffectSystemIndex);
    static int32 AddScriptSearchLight(float NewSourceX, float NewSourceY, float NewSourceZ, CEntity* pSourceEntity, float NewPointAtX, float NewPointAtY, float NewPointAtZ,
                                      float NewRadius, float NewSourceRadius);
    static void RemoveScriptSearchLight(int32 ScriptSearchLightIndex);
    static bool IsPointWithinSearchLight(CVector& Position, int32 ActualSearchlightIndex);
    static bool IsEntityWithinSearchLight(int32 ScriptSearchLightIndex, CEntity* pEntityToCheck);
    static bool IsEntityWithinAnySearchLight(CEntity* pEntityToCheck, int32* pSearchLightIndex);
    static void MoveSearchLightBetweenTwoPoints(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float X2, float Y2, float Z2, float Speed);
    static void MoveSearchLightToEntity(int32 ScriptSearchLightIndex, CEntity* pNewSearchLightTargetEntity, float Speed);
    static void MoveSearchLightToPointAndStop(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float Speed);
    static void ProcessAllSearchLights();
    static void StoreAllSearchLights();
    static void AttachSearchlightToSearchlightObject(int32 ScriptSearchLightIndex, CObject* pBaseObject, CObject* pHousingObject, CObject* pBulbObject, float OffsetX,
                                                     float OffsetY, float OffsetZ);
    static int32 AddScriptCheckpoint(float NewX, float NewY, float NewZ, float PointAtX, float PointAtY, float PointAtZ, float Size, int32 CheckpointType);
    static void RemoveScriptCheckpoint(int32 ScriptCheckpointIndex);
    static void AddToBuildingSwapArray(CBuilding* pBildng, int32 OldModIndx, int32 NewModIndx);
    static void AddToInvisibilitySwapArray(CEntity* pEnt, bool bVisible);
    static void InitialiseConnectLodObjects(uint16 ArrayIndex);
    static void InitialiseAllConnectLodObjects();
    static void AddToListOfConnectedLodObjects(CObject* pObject1, CObject* pObject2);
    static void ScriptConnectLodsFunction(int32 ObjectId1, int32 ObjectId2);
    static void InitialiseSpecialAnimGroup(uint16 ArrayIndex);
    static void InitialiseSpecialAnimGroupsAttachedToCharModels();
    static void AddToListOfSpecialAnimGroupsAttachedToCharModels(int32 modelId, char* pAnimGroupName);
    static bool ScriptAttachAnimGroupToCharModel(int32 PedModelIndex, char* pAnimGroupName);
    static int32 ReadInt32FromScript(uint8*& PC);
    static uint16 ReadUInt16FromScript(uint8*& PC);
    static int16 ReadInt16FromScript(uint8*& PC);
    static int8 ReadInt8FromScript(uint8*& PC);
    static void ReinitialiseSwitchStatementData();
    static void AddToSwitchJumpTable(int32 NewValue, int32 NewAddress);
    static void UseSwitchJumpTable(int32* pJumpAddress);
};

inline void CopyUnalignedInt32(void* pDest, void* pSrc)
{
    memcpy(pDest, pSrc, 4);
}

inline void CopyUnalignedInt16(void* pDest, void* pSrc)
{
    memcpy(pDest, pSrc, 2);
}

inline int32 CTheScripts::ReadInt32FromScript(uint8*& PC)
{
    int32 NewVar;
    CopyUnalignedInt32(&NewVar, PC);
    PC += 4;
    return NewVar;
}

inline uint16 CTheScripts::ReadUInt16FromScript(uint8*& PC)
{
    uint16 NewVar = *(uint16*)PC;
    PC += 2;
    return NewVar;
}

inline int16 CTheScripts::ReadInt16FromScript(uint8*& PC)
{
    int16 NewVar;
    CopyUnalignedInt16(&NewVar, PC);
    PC += 2;
    return NewVar;
}

inline int8 CTheScripts::ReadInt8FromScript(uint8*& PC)
{
    int8 OneByte = *(int8*)PC;
    PC += 1;
    return OneByte;
}

extern int32 ScriptParams[NUM_SCRIPT_PARAMS];

extern int SkipToMissionPage;
extern int SkipToMissionNumber;
