#pragma once

#include "../../../Core/Maths/Matrix.h"
#include "../../../Core/Maths/Vector.h"
#include "../../../Core/_types.h"
#include "../../Color.h"

class CEntity;

// the special effects' arrays: the bullet traces, the motion blur streaks and each streak's points, the user's 3d
// markers and direction arrows (the script's), the 3d markers and the checkpoints
#define MAX_NUM_BULLET_TRACES 16
#define MAX_NUM_MOTIONBLUR_STREAKS 4
#define MOTIONBLUR_STREAK_POINTS 3
#define MAX_NUM_USER_3DMARKERS 5
#define MAX_NUM_DIRECTION_ARROWS 5
#define MAX_NUM_3DMARKERS 32
#define MAX_NUM_CHECKPOINTS 32
// the m_nType of a free 3d marker and of a free checkpoint
#define MARKER3D_FREE 257
#define CHECKPOINT_FREE 257
// C3dMarker::m_roofHeight when there's no roof over the marker
#define MARKER3D_NO_ROOF_HEIGHT 65535.0f
// the usual pulse fraction of a new 3d marker or checkpoint
#define MARKER3D_DEFAULT_PULSE_FRACTION 0.25f
// C3dMarkers::Render: a marker's greatest camera range to be drawn (a torus's always is). PlaceMarker: an arrow or cone
// shrinks from the far to the near camera range, and a marker fades within this of its size
#define MARKER3D_RENDER_RANGE 150.0f
#define MARKER3D_SHRINK_FAR_RANGE 25.0f
#define MARKER3D_SHRINK_NEAR_RANGE 5.0f
#define MARKER3D_FADE_RANGE 12.0f
// CBrightLights: a light is registered within the far distance of the camera, and drawn fully bright within the near
#define BRIGHTLIGHT_FULL_DIST 45.0f
#define BRIGHTLIGHT_MAX_DIST 60.0f

struct CBulletTrace
{
    CVector Start;
    CVector End;
    bool bIsUsed;
    uint32 TimeCreated;
    uint32 LifeTime;
    float Size;
    uint8 Opaqueness;
    void Update();
};

class CBulletTraces
{
public:
    static CBulletTrace aTraces[MAX_NUM_BULLET_TRACES];
    static void Init();
    static void AddTrace(CVector* pStart, CVector* pEnd, int32 WeaponType, CEntity* pFiredByEntity);
    static void AddTrace(CVector* pStart, CVector* pEnd, float SizeArg, uint32 LifeTimeArg, uint8 OpaquenessArg);
    static void Render();
    static void Update();
};

class CRegisteredMotionBlurStreak
{
public:
    uintptr_t ID;
    uint8 R;
    uint8 G;
    uint8 B;
    uint8 A;
    CVector FirstPoints[MOTIONBLUR_STREAK_POINTS];
    CVector SecondPoints[MOTIONBLUR_STREAK_POINTS];
    bool bThisOneUsed[MOTIONBLUR_STREAK_POINTS];
    void Update();
    void Render();
};

class CMotionBlurStreaks
{
public:
    static CRegisteredMotionBlurStreak aStreaks[MAX_NUM_MOTIONBLUR_STREAKS];
    static void RegisterStreak(uintptr_t ID, uint8 R, uint8 G, uint8 B, uint8 A, CVector FirstPoint, CVector SecondPoint);
    static void Init();
    static void Render();
    static void Update();
};

class CBrightLight
{
public:
    CVector Coors;
    CVector Up;
    CVector Side;
    CVector Front;
    float DistToCam;
    uint8 Type;
    uint8 Red;
    uint8 Green;
    uint8 Blue;
    // Type's values
    enum
    {
        NONE,
        TRAFFICLIGHT_GREEN,
        TRAFFICLIGHT_ORANGE,
        TRAFFICLIGHT_RED,
        CAR_WHITE_LONG,
        CAR_WHITE_SMALL,
        CAR_WHITE_BIG,
        CAR_WHITE_TALL,
        CAR_RED_LONG,
        CAR_RED_SMALL,
        CAR_RED_BIG,
        CAR_RED_TALL,
        SIREN,
        TRAFFICLIGHT_GREEN_SMALL,
        TRAFFICLIGHT_ORANGE_SMALL,
        TRAFFICLIGHT_RED_SMALL,
        LAST_BRIGHTLIGHT_TYPE,
    };
};

class CBrightLights
{
public:
    enum
    {
        MAX_NUM_BRIGHTLIGHTS = 32,
    };
    static CBrightLight aBrightLights[MAX_NUM_BRIGHTLIGHTS];
    static int32 NumBrightLights;
    static void Init();
    static void Render();
    static void RenderOutGeometryBuffer();
    static void RegisterOne(CVector Coors, CVector Up, CVector Side, CVector Front, uint8 Type, uint8 Red, uint8 Green, uint8 Blue);
};

class CShinyText
{
public:
    CVector Coors1;
    CVector Coors2;
    CVector Coors3;
    CVector Coors4;
    float Tex1U;
    float Tex1V;
    float Tex2U;
    float Tex2V;
    float Tex3U;
    float Tex3V;
    float Tex4U;
    float Tex4V;
    float DistToCam;
    uint8 Type;
    uint8 Red;
    uint8 Green;
    uint8 Blue;
    enum
    {
        NONE,
        HANDMAN,
        WINDOW,
    };
};

class CShinyTexts
{
public:
    enum
    {
        MAX_NUM_SHINYTEXTS = 32,
    };
    static CShinyText aShinyTexts[MAX_NUM_SHINYTEXTS];
    static int32 NumShinyTexts;
    static void Init();
    static void Render();
    static void RenderOutGeometryBuffer();
    static void RegisterOne(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, float Tex1U, float Tex1V, float Tex2U, float Tex2V, float Tex3U, float Tex3V,
                            float Tex4U, float Tex4V, uint8 Type, uint8 Red, uint8 Green, uint8 Blue, float Range);
};

static const rw::RGBA COLMISSIONMARKER = {255, 0, 0, 255};
static const rw::RGBA COLMISSIONTUBE = {255, 0, 0, 32};
static const rw::RGBA COLMISSIONTORUS = {255, 0, 0, 255};

// C3dMarker::m_nType's values (and C3dMarkers::m_pRpClumpArray's slots); a free marker has type 257
enum
{
    MARKER3D_ARROW,
    MARKER3D_CYLINDER2,
    MARKER3D_TUBE,
    MARKER3D_ARROW2,
    MARKER3D_TORUS,
    MARKER3D_CONE,
    MARKER3D_CONE_NO_COLLISION,
    MARKER3D_NUM,
};

class C3dMarker
{
public:
    CMatrix m_mat;
    rw::Object* m_pRwObject;
    rw::Material* m_pMaterial;
    uint16 m_nType;
    bool m_bIsUsed;
    bool m_bIsActive;
    uintptr_t m_nIdentifier;
    rw::RGBA rwColour;
    uint16 m_nPulsePeriod;
    int16 m_nRotateRate;
    uint32 m_nStartTime;
    float m_fPulseFraction;
    float m_fStdSize;
    float m_fSize;
    float m_fBrightness;
    float m_fCameraRange;
    CVector m_normal;
    int16 m_LastMapReadX;
    int16 m_LastMapReadY;
    float m_roofHeight;
    CVector m_lastPosition;
    uint32 m_OnScreenTestTime;
    bool AddMarker(uintptr_t nIdentifier, uint16 nType, float fSize, uint8 setr, uint8 setg, uint8 setb, uint8 seta, uint16 nPeriod, float fPulseFrac, int16 nRotRate);
    void DeleteMarkerObject();
    void Render();
    void UpdateZCoordinate(CVector vecTempPlayerPos, float fSize);
    void SetZCoordinateIfNotUpToDate(float NewZ);
    bool IsZCoordinateUpToDate();
};

class C3dMarkers
{
private:
    static bool IgnoreRenderLimit;

public:
    struct user3dMarkers
    {
        bool bActive;
        CVector pos;
        int32 r;
        int32 g;
        int32 b;
    };
    static user3dMarkers ms_user3dMarkers[MAX_NUM_USER_3DMARKERS];
    static rw::RGBA m_user3dMarkerColor;
    static int32 User3dMarkerFindFirstFreeSlot();
    static void User3dMarkerDeleteAll();
    static void User3dMarkersDraw();
    static rw::Atomic* User3dMarkerAtomicCB(rw::Atomic* pAtomic, void* pData);
    struct directionArrows
    {
        bool bActive;
        CVector pos;
        float fSize;
        CVector normal;
        int32 r;
        int32 g;
        int32 b;
        int32 a;
    };
    static directionArrows ms_directionArrows[MAX_NUM_DIRECTION_ARROWS];
    static void DirectionArrowsInit();
    static int32 DirectionArrowFindFirstFreeSlot();
    static void DirectionArrowSet(CVector pos, float fSize, int32 r, int32 g, int32 b, int32 a, float normalX, float normalY, float normalZ);
    static void DirectionArrowsDraw();
    static rw::Clump* m_pRpClumpArray[MARKER3D_NUM];
    static C3dMarker m_aMarkerArray[MAX_NUM_3DMARKERS];
    static int32 NumActiveMarkers;
    static rw::RGBA m_colDiamond;
    static float m_angleDiamond;
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static rw::Clump* LoadMarker(const char* name);
    static void ForceRender(bool value);
    static void PlaceMarkerCone(uintptr_t nIdentifier, CVector& vecPosition, float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate,
                                bool useCollision);
    static C3dMarker* PlaceMarker(uintptr_t nIdentifier, uint16 nType, CVector& vecPosition, float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac,
                                  int16 nRotRate, float normalX, float normalY, float normalZ, bool zCheck);
    static C3dMarker* PlaceMarkerSet(uintptr_t nIdentifier, uint16 nType, CVector& vecPosition, float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac,
                                     int16 nRotRate);
    static int32 User3dMarkerSet(float x, float y, float z, int32 colID);
    static void User3dMarkerDelete(int32 n);
};

// CCheckpoint::m_nType's values; a free checkpoint has type 257
enum
{
    CHECKPOINT_TUBE,
    CHECKPOINT_ENDTUBE,
    CHECKPOINT_EMPTYTUBE,
    CHECKPOINT_TORUS,
    CHECKPOINT_TORUS_NOFADE,
    CHECKPOINT_TORUSROT,
    CHECKPOINT_TORUSTHROUGH,
    CHECKPOINT_TORUS_UPDOWN,
    CHECKPOINT_TORUS_DOWN,
    CHECKPOINT_NUM,
};

class CCheckpoint
{
public:
    uint16 m_nType;
    bool m_bIsUsed;
    bool m_rotFlag;
    uint32 m_nIdentifier;
    rw::RGBA rwColour;
    uint16 m_nPulsePeriod;
    int16 m_nRotateRate;
    CVector m_pos;
    CVector m_pointDir;
    float m_fPulseFraction;
    float m_fSize;
    float m_fCameraRange;
    float m_multiSize;
    void Render();
};

class CCheckpoints
{
public:
    static CCheckpoint m_aCheckPtArray[MAX_NUM_CHECKPOINTS];
    static int32 NumActiveCPts;
    static void Init();
    static void Update();
    static void UpdatePos(uint32 nIdentifier, CVector& newPos);
    static void SetHeading(uint32 nIdentifier, float fHeading);
    static void Render();
    static CCheckpoint* PlaceMarker(uint32 nIdentifier, uint16 nType, CVector& vecPosition, CVector& pointDir, float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod,
                                    float fPulseFrac, int16 nRotRate);
    static void DeleteCP(uint32 nIdentifier, uint16 nType);
};

class CSpecialFX
{
public:
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
};

class CMirrors
{
public:
    // TypeOfMirror's values
    enum
    {
        MIRTYPE_NONE,
        MIRTYPE_WALL,
        MIRTYPE_FLOOR,
        MIRTYPE_SPHEREMAP,
    };

    static rw::Raster* pBuffer;
    static rw::Raster* pZBuffer;
    static float MirrorV;
    static CVector MirrorNormal;
    static int32 TypeOfMirror;
    static uint32 MirrorFlags;
    static bool bRenderingReflection;
    static bool d3dRestored;
    static void Init();
    static void ShutDown();
    static void BeforeConstructRenderList();
    static void BeforeMainRender();
    static void CreateBuffer();
    static void RenderMirrorBuffer();
    static void BuildCameraMatrixForScreens(CMatrix* pCamMatrix);
    static void BuildCamMatrix(CMatrix* pCamMatrix, CVector Source, CVector Dest);
};

struct CScreenDefinition
{
    float x1;
    float y1;
    float z1;
    float x2;
    float y2;
    float z2;
    float x3;
    float y3;
    float z3;
    float x4;
    float y4;
    float z4;
};
