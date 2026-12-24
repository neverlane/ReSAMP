#include "../../App/Skeleton.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColTriangle.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/MemoryMgr.h"
#include "../../Core/Templates/PtrList.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Entity/Entity.h"
#include "../../World/Objects/Object.h"
#include "../../World/Pools.h"
#include "../../World/Sector.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/World.h"
#include "../Color.h"
#include "../RenderZone.h"
#include "../RwStuff/Setup.h"
#include "../Sprite.h"
#include "../Sprite2d.h"
#include "Effects/Fx.h"
#include "RtShadows.h"

// the shadow objects, and their m_nType: a building's or object's shadow, or a vehicle's
#define MAX_STENCIL_SHADOW_OBJECTS 64
#define STENCIL_SHADOW_TYPE_BUILDING 1
#define STENCIL_SHADOW_TYPE_VEHICLE 2
// the frame buffer depth (bits) the stencil shadows need
#define STENCIL_SHADOW_MIN_RASTER_DEPTH 32
// how far a volume is pushed away from the light: a plane's or heli's, any other vehicle's, and a building's
#define STENCIL_SHADOW_FLYING_EXTRUDE 40.0f
#define STENCIL_SHADOW_VEHICLE_EXTRUDE 5.0f
#define STENCIL_SHADOW_BUILDING_EXTRUDE 60.0f
// the distance from the centre the entities get their shadows within, and its square
#define STENCIL_SHADOW_RANGE 50.0f
#define STENCIL_SHADOW_RANGE_SQR 2500.0f

/* An entity's shadow, kept in one of two lists: the free ones and the ones in use */
class CStencilShadowObject
{
public:
    CEntity* m_pOwner;
    int16 m_nNumShadowTriangles;
    uint8 m_nType; /* STENCIL_SHADOW_TYPE_BUILDING or STENCIL_SHADOW_TYPE_VEHICLE */
    int32 m_nMaxVertices;
    int32 m_nNumVertices;
    CVector* m_pVertices;
    CStencilShadowObject* m_pNext;
    CStencilShadowObject* m_pPrev;

    CStencilShadowObject();
    ~CStencilShadowObject();
    CStencilShadowObject* Init(CEntity* pEntity, uint8 type);
    void Shutdown();
};

CStencilShadowObject aStencilShadowObjects[MAX_STENCIL_SHADOW_OBJECTS];

struct CStencilShadowEdge;
CVector* pointOut;
CVector* pointIn;
CStencilShadowEdge* pStencilShadowEdges;
CStencilShadowObject* pStencilShadowObjects;
CStencilShadowObject* pFreeStencilShadowObjects;

rw::V3d vecStencilShadowLightDirection = {1.0f, 1.0f, -2.0f};

/* A shadow's silhouette edges, while it's built: pairs of indices into pointOut */
struct CStencilShadowEdge
{
    uint16 m_nVertex1;
    uint16 m_nVertex2;
};

CStencilShadowObject::CStencilShadowObject() {}

CStencilShadowObject::~CStencilShadowObject() {}

// empties the temporary buffers
void ResetStencilShadowBuffers()
{
    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
}

// takes indices from the temporary buffer
uint16* AllocStencilShadowIndices(int32* pFirstIndex, int32 numIndices)
{
    uint16* pIndices = &TempBufferRenderIndexList[TempBufferIndicesStored];

    *pFirstIndex = TempBufferIndicesStored;
    TempBufferIndicesStored += numIndices;
    return pIndices;
}

// takes vertices from the temporary buffer
rw::RWDEVICE::Im3DVertex* AllocStencilShadowVertices(int32 numVertices)
{
    rw::RWDEVICE::Im3DVertex* pVertices = &TempVertexBuffer.m_3d[TempBufferVerticesStored];
    TempBufferVerticesStored += numVertices;
    return pVertices;
}

/* True for an object that's invisible, has exploded or has been shattered */
inline bool IsStencilShadowCasterHidden(CEntity* pEntity)
{
    if (pEntity->GetIsTypeObject())
    {
        CObject* pObject = (CObject*)pEntity;
        bool bInvisible = !pEntity->GetIsVisible();
        bool bExploded = pObject->m_nObjectFlags.bHasExploded;
        bool bShattered = pObject->m_nObjectFlags.bHasBeenShattered;
        return bInvisible || bExploded || bShattered;
    }
    return false;
}

// medium effects quality or better and a 32-bit raster
bool AreStencilShadowsEnabled()
{
    bool bEnabled = false;

    if (g_fx.GetFxQuality() >= FX_QUALITY_MEDIUM && Scene.camera->frameBuffer->depth >= STENCIL_SHADOW_MIN_RASTER_DEPTH)
        bEnabled = true;
    return bEnabled;
}
#if defined(COMPILER_GCC) || defined(COMPILER_CLANG)
static bool (*const portAreStencilShadowsEnabled)() __attribute__((used)) = AreStencilShadowsEnabled;
#endif

bool InitUnknownRenderingSubsystem()
{
    // the original sets d3d9's stencil clear value to 0, gl's default
    pFreeStencilShadowObjects = aStencilShadowObjects;
    pStencilShadowObjects = NULL;
    for (int32 i = 0; i < MAX_STENCIL_SHADOW_OBJECTS; i++)
    {
        CStencilShadowObject* pObject = &aStencilShadowObjects[i];

        pObject->m_pOwner = NULL;
        pObject->m_nNumShadowTriangles = 0;
        pObject->m_nType = 0;
        pObject->m_nNumVertices = 0;
        pObject->m_nMaxVertices = 0;
        pObject->m_pVertices = NULL;
        if (i == 0)
            pObject->m_pPrev = NULL;
        else
            pObject->m_pPrev = &aStencilShadowObjects[i - 1];
        if (i == MAX_STENCIL_SHADOW_OBJECTS - 1)
            pObject->m_pNext = NULL;
        else
            pObject->m_pNext = &aStencilShadowObjects[i + 1];
    }
    return true;
}

/* Adds edge a-b to the silhouette, or takes it out if it's there already: an edge two triangles facing the light
   share isn't on it */
// adds or takes out a silhouette edge
static void AddStencilShadowEdge(CStencilShadowEdge* pEdges, uint16* pNumEdges, uint16 a, uint16 b)
{
    for (int32 i = 0; i < *pNumEdges; i++)
    {
        if ((pEdges[i].m_nVertex1 == a && pEdges[i].m_nVertex2 == b) || (pEdges[i].m_nVertex1 == b && pEdges[i].m_nVertex2 == a))
        {
            if (*pNumEdges > 1)
            {
                pEdges[i].m_nVertex1 = pEdges[*pNumEdges - 1].m_nVertex1;
                pEdges[i].m_nVertex2 = pEdges[*pNumEdges - 1].m_nVertex2;
            }
            (*pNumEdges)--;
            return;
        }
    }
    pEdges[*pNumEdges].m_nVertex1 = a;
    pEdges[*pNumEdges].m_nVertex2 = b;
    (*pNumEdges)++;
}

/* Builds a vehicle's shadow volume from its collision model's shadow mesh: the triangles facing the light as they are,
   the others pushed away from it, and the silhouette's edges joining the two */
// the edge's quad: its four corners in one array, the two points, then each one pushed away from the light
bool BuildVehicleStencilShadowVolume(CStencilShadowObject* pObject, const CVector& vecCentre)
{
    CEntity* pEntity = pObject->m_pOwner;
    float fExtrude;

    if (pEntity->GetIsTypeVehicle() && (((CVehicle*)pEntity)->GetVehicleType() == VEHICLE_TYPE_PLANE || ((CVehicle*)pEntity)->GetVehicleType() == VEHICLE_TYPE_HELI))
        fExtrude = STENCIL_SHADOW_FLYING_EXTRUDE;
    else
        fExtrude = STENCIL_SHADOW_VEHICLE_EXTRUDE;

    CCollisionData* pColData = pEntity->GetColModel().GetCollisionData();

    if (!pColData)
        return false;
    if (pColData->m_nNoOfShadTriangles != pObject->m_nNumShadowTriangles)
        return false;

    CMatrix* pMatrix = &pEntity->GetMatrix();

    if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike*)pEntity)->CalculateLeanMatrix();
        pMatrix = &((CBike*)pEntity)->m_LeanMatrix;
    }

    CMatrix invMatrix;

    Invert(*pMatrix, invMatrix);

    CVector vecLight = vecStencilShadowLightDirection;
    CVector vecLocalLight;
    {
        CVector vecOrigin(0.0f, 0.0f, 0.0f);
        CVector vecTip = vecStencilShadowLightDirection;

        vecOrigin = invMatrix * vecOrigin;
        vecTip = invMatrix * vecTip;

        vecLocalLight = vecTip - vecOrigin;
    }
    int32 numTriangles = pObject->m_nNumShadowTriangles;
    CStencilShadowEdge* pEdges = pStencilShadowEdges;
    uint16 numEdges;

    pObject->m_nNumVertices = 0;
    numEdges = 0;
    CVector* pPointsIn = pointIn;
    CVector* pPointsOut = pointOut;
    int32 numPoints = pColData->m_nNoOfShadTriangleVerts;

    for (int32 i = 0; i < numPoints; i++)
        pColData->GetShadTrianglePoint(pPointsIn[i], i);
    TransformPoints(pPointsOut, numPoints, *pMatrix, pPointsIn);

    for (int32 i = 0; i < numTriangles; i++)
    {
        CColTriangle& triangle = pColData->m_pShadTriangleArray[i];
        uint16 a = triangle.m_nIndex1;
        uint16 b = triangle.m_nIndex2;
        uint16 c = triangle.m_nIndex3;
        CVector vecIn[3];
        CVector vecWorld[3];

        vecIn[0] = pPointsIn[a];
        vecIn[1] = pPointsIn[b];
        vecIn[2] = pPointsIn[c];
        vecWorld[0] = pPointsOut[a];
        vecWorld[1] = pPointsOut[b];
        vecWorld[2] = pPointsOut[c];
        CVector vecAB = vecIn[1] - vecIn[0];
        CVector vecAC = vecIn[2] - vecIn[0];
        CVector vecNormal;

        vecNormal.FromCross(vecAB, vecAC);

        if (DotProduct(vecNormal, vecLocalLight) >= 0.0f)
        {
            AddStencilShadowEdge(pEdges, &numEdges, a, b);
            AddStencilShadowEdge(pEdges, &numEdges, b, c);
            AddStencilShadowEdge(pEdges, &numEdges, c, a);
            if (pObject->m_nNumVertices + 3 >= pObject->m_nMaxVertices)
                break;
            CVector* pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

            *pVertices++ = vecWorld[0];
            *pVertices++ = vecWorld[2];
            *pVertices = vecWorld[1];
            pObject->m_nNumVertices += 3;
        }
        else
        {
            CVector vecFarA = vecWorld[0] + vecLight * fExtrude;
            CVector vecFarB = vecWorld[1] + vecLight * fExtrude;
            CVector vecFarC = vecWorld[2] + vecLight * fExtrude;

            if (pObject->m_nNumVertices + 3 >= pObject->m_nMaxVertices)
                break;
            CVector* pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

            *pVertices++ = vecFarA;
            *pVertices++ = vecFarC;
            *pVertices = vecFarB;
            pObject->m_nNumVertices += 3;
        }
    }

    for (int32 i = 0; i < numEdges; i++)
    {
        uint16 vertex1 = pEdges[i].m_nVertex1;
        uint16 vertex2 = pEdges[i].m_nVertex2;
        CVector vec[4];

        vec[0] = pPointsOut[vertex1];
        vec[1] = pPointsOut[vertex2];
        vec[2] = vec[0] + vecLight * fExtrude;
        vec[3] = vec[1] + vecLight * fExtrude;

        if (pObject->m_nNumVertices + 6 >= pObject->m_nMaxVertices)
            break;
        CVector* pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

        *pVertices++ = vec[0];
        *pVertices++ = vec[1];
        *pVertices++ = vec[2];
        *pVertices++ = vec[1];
        *pVertices++ = vec[3];
        *pVertices = vec[2];
        pObject->m_nNumVertices += 6;
    }
    return true;
}

/* The same for a building or an object, pushed 60 away from the light */
bool someShittyCrash_afterCarBlownUp(CStencilShadowObject* pObject, const CVector& vecCentre)
{
    CEntity* pEntity = pObject->m_pOwner;

    CCollisionData* pColData = pEntity->GetColModel().GetCollisionData();

    if (!pColData)
        return false;
    if (pColData->m_nNoOfShadTriangles != pObject->m_nNumShadowTriangles)
        return false;

    CMatrix* pMatrix = &pEntity->GetMatrix();

    CMatrix invMatrix;

    Invert(*pMatrix, invMatrix);

    CVector vecLight = vecStencilShadowLightDirection;
    CVector vecLocalLight;
    {
        CVector vecOrigin(0.0f, 0.0f, 0.0f);
        CVector vecTip = vecStencilShadowLightDirection;

        vecOrigin = invMatrix * vecOrigin;
        vecTip = invMatrix * vecTip;

        vecLocalLight = vecTip - vecOrigin;
    }
    int32 numTriangles = pObject->m_nNumShadowTriangles;
    CStencilShadowEdge* pEdges = pStencilShadowEdges;
    uint16 numEdges;

    pObject->m_nNumVertices = 0;
    numEdges = 0;
    CVector* pPointsIn = pointIn;
    CVector* pPointsOut = pointOut;
    int32 numPoints = pColData->m_nNoOfShadTriangleVerts;

    for (int32 i = 0; i < numPoints; i++)
        pColData->GetShadTrianglePoint(pPointsIn[i], i);
    TransformPoints(pPointsOut, numPoints, *pMatrix, pPointsIn);

    for (int32 i = 0; i < numTriangles; i++)
    {
        CColTriangle& triangle = pColData->m_pShadTriangleArray[i];
        uint16 a = triangle.m_nIndex1;
        uint16 b = triangle.m_nIndex2;
        uint16 c = triangle.m_nIndex3;
        CVector vecIn[3];
        CVector vecWorld[3];

        vecIn[0] = pPointsIn[a];
        vecIn[1] = pPointsIn[b];
        vecIn[2] = pPointsIn[c];
        vecWorld[0] = pPointsOut[a];
        vecWorld[1] = pPointsOut[b];
        vecWorld[2] = pPointsOut[c];
        CVector vecAB = vecIn[1] - vecIn[0];
        CVector vecAC = vecIn[2] - vecIn[0];
        CVector vecNormal;

        vecNormal.FromCross(vecAB, vecAC);

        if (DotProduct(vecNormal, vecLocalLight) >= 0.0f)
        {
            AddStencilShadowEdge(pEdges, &numEdges, a, b);
            AddStencilShadowEdge(pEdges, &numEdges, b, c);
            AddStencilShadowEdge(pEdges, &numEdges, c, a);
            if (pObject->m_nNumVertices + 3 >= pObject->m_nMaxVertices)
                break;
            CVector* pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

            *pVertices++ = vecWorld[0];
            *pVertices++ = vecWorld[2];
            *pVertices = vecWorld[1];
            pObject->m_nNumVertices += 3;
        }
        else
        {
            CVector vecFarA = vecWorld[0] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;
            CVector vecFarB = vecWorld[1] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;
            CVector vecFarC = vecWorld[2] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;

            if (pObject->m_nNumVertices + 3 >= pObject->m_nMaxVertices)
                break;
            CVector* pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

            *pVertices++ = vecFarA;
            *pVertices++ = vecFarC;
            *pVertices = vecFarB;
            pObject->m_nNumVertices += 3;
        }
    }

    for (int32 i = 0; i < numEdges; i++)
    {
        uint16 vertex1 = pEdges[i].m_nVertex1;
        uint16 vertex2 = pEdges[i].m_nVertex2;
        CVector vec[4];

        vec[0] = pPointsOut[vertex1];
        vec[1] = pPointsOut[vertex2];
        vec[2] = vec[0] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;
        vec[3] = vec[1] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;

        if (pObject->m_nNumVertices + 6 >= pObject->m_nMaxVertices)
            break;
        CVector* pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

        *pVertices++ = vec[0];
        *pVertices++ = vec[1];
        *pVertices++ = vec[2];
        *pVertices++ = vec[1];
        *pVertices++ = vec[3];
        *pVertices = vec[2];
        pObject->m_nNumVertices += 6;
    }
    return true;
}

bool SetStencilShadowLightDirection(const CVector& vecDirection)
{
    CVector vecDir = vecDirection;
    vecDir.Normalise();
    vecStencilShadowLightDirection = vecDir;
    return true;
}

/* The entity's shadow, if it has one */
CStencilShadowObject* FindStencilShadowObject(CEntity* pEntity)
{
    for (CStencilShadowObject* pObject = pStencilShadowObjects; pObject; pObject = pObject->m_pNext)
    {
        if (pObject->m_pOwner == pEntity)
            return pObject;
    }
    return NULL;
}

inline void MoveStencilShadowObject(CStencilShadowObject** ppFrom, CStencilShadowObject** ppTo, CStencilShadowObject* pObject);
bool RenderStencilShadowVolumes(const CRGBA& colourArg);

/* The signed square of an entity's distance from its bounding sphere: negative inside it. Two copies, one for each
   type of shadow */
static float GetStencilShadowDistSq(CEntity* pEntity, const CVector& vecCentre)
{
    CColModel& colModel = pEntity->GetColModel();
    CVector vecSphereCentre;

    pEntity->TransformIntoWorldSpace(vecSphereCentre, colModel.GetBoundOffset());
    float fRadius = colModel.GetBoundRadius();
    float fDistance = (vecCentre - vecSphereCentre).Magnitude();
    float fSign = 1.0f;

    if (fDistance < fRadius)
        fSign = -1.0f;
    fDistance -= fRadius;
    fSign *= fDistance;
    fSign *= fDistance;
    return fSign;
}

// the same, for vehicles
static float GetStencilShadowDistSq2(CEntity* pEntity, const CVector& vecCentre)
{
    CColModel& colModel = pEntity->GetColModel();
    CVector vecSphereCentre;

    pEntity->TransformIntoWorldSpace(vecSphereCentre, colModel.GetBoundOffset());
    float fRadius = colModel.GetBoundRadius();
    float fDistance = (vecCentre - vecSphereCentre).Magnitude();
    float fSign = 1.0f;

    if (fDistance < fRadius)
        fSign = -1.0f;
    fDistance -= fRadius;
    fSign *= fDistance;
    fSign *= fDistance;
    return fSign;
}

CStencilShadowObject* CStencilShadowObject::Init(CEntity* pEntity, uint8 type)
{
    if (type > 0 && type <= 2)
    {
        CCollisionData* pColData = pEntity->GetColModel().GetCollisionData();

        if (pColData && pColData->m_hasShadowTris)
        {
            int32 numTriangles = pColData->m_nNoOfShadTriangles;

            if (numTriangles <= 0)
                return NULL;
            m_nNumShadowTriangles = numTriangles;
            m_nMaxVertices = numTriangles * 15;
            m_pOwner = pEntity;
            m_nType = type;
            m_nNumVertices = 0;
            m_pVertices = (CVector*)CMemoryMgr::Malloc(m_nMaxVertices * sizeof(CVector), 0);
            m_pOwner->RegisterReference(&m_pOwner);
            MoveStencilShadowObject(&pFreeStencilShadowObjects, &pStencilShadowObjects, this);
            return this;
        }
    }
    return NULL;
}

void CStencilShadowObject::Shutdown()
{
    if (m_pOwner)
        m_pOwner->CleanUpOldReference(&m_pOwner);
    m_pOwner = NULL;
    m_nType = 0;
    m_nNumVertices = 0;
    m_nMaxVertices = 0;
    if (m_pVertices)
    {
        CMemoryMgr::Free(m_pVertices);
        m_pVertices = NULL;
    }
    MoveStencilShadowObject(&pStencilShadowObjects, &pFreeStencilShadowObjects, this);
}

void ShutdownStencilShadows()
{
    CStencilShadowObject* pObject = pStencilShadowObjects;

    while (pObject)
    {
        CStencilShadowObject* pNext = pObject->m_pNext;

        pObject->Shutdown();
        pObject = pNext;
    }
}

/* Renders the shadows: the volumes into the stencil buffer, front faces counting up and back faces down, then a
   darkening rectangle over the screen wherever the count isn't zero */
bool RenderStencilShadows()
{
    CRenderZone zone("RenderStencilShadows");
    if (!AreStencilShadowsEnabled() || AreRtShadowsEnabled())
        return false;

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::STENCILENABLE, TRUE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDZERO);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::STENCILFUNCTIONMASK, 0xffffffff);
    rw::SetRenderState(rw::STENCILFUNCTIONWRITEMASK, 0xffffffff);
    rw::SetRenderState(rw::STENCILFUNCTION, rw::STENCILALWAYS);
    rw::SetRenderState(rw::STENCILFAIL, rw::STENCILKEEP);
    rw::SetRenderState(rw::STENCILZFAIL, rw::STENCILKEEP);
    rw::SetRenderState(rw::STENCILPASS, rw::STENCILKEEP);
    rw::SetRenderState(rw::STENCILFUNCTIONREF, 0);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::STENCILZFAIL, rw::STENCILINCSAT);
    rw::SetRenderState(rw::CULLMODE, rw::CULLFRONT);
    RenderStencilShadowVolumes(CRGBA(0, 0, 0, 255));
    rw::SetRenderState(rw::STENCILZFAIL, rw::STENCILDECSAT);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    RenderStencilShadowVolumes(CRGBA(0, 0, 0, 255));
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::STENCILENABLE, FALSE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::STENCILENABLE, TRUE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    rw::SetRenderState(rw::STENCILFUNCTIONREF, 1);
    rw::SetRenderState(rw::STENCILFUNCTION, rw::STENCILLESSEQUAL);
    rw::SetRenderState(rw::STENCILFAIL, rw::STENCILKEEP);
    rw::SetRenderState(rw::STENCILZFAIL, rw::STENCILKEEP);
    rw::SetRenderState(rw::STENCILPASS, rw::STENCILKEEP);
    CSprite2d::InitPerFrame();

    CRGBA colour(0, 0, 0, 80); // samp: darker shadows

    colour.alpha = (colour.alpha * CTimeCycle::GetShadowStrength()) >> 8;
    CSprite2d::DrawRect(CRect(0.0f, 0.0f, (float)RsGlobal.screenWidth, (float)RsGlobal.screenHeight), colour);
    rw::SetRenderState(rw::STENCILENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    return true;
}

/* Moves pObject from the list ppFrom heads to the head of ppTo's */
inline void MoveStencilShadowObject(CStencilShadowObject** ppFrom, CStencilShadowObject** ppTo, CStencilShadowObject* pObject)
{
    if (!pObject->m_pPrev)
    {
        CStencilShadowObject* pNext = pObject->m_pNext;

        *ppFrom = pNext;
        if (pNext)
            pNext->m_pPrev = NULL;
    }
    else if (!pObject->m_pNext)
        pObject->m_pPrev->m_pNext = NULL;
    else
    {
        pObject->m_pNext->m_pPrev = pObject->m_pPrev;
        pObject->m_pPrev->m_pNext = pObject->m_pNext;
    }

    pObject->m_pNext = *ppTo;
    pObject->m_pPrev = NULL;
    *ppTo = pObject;
    if (pObject->m_pNext)
        pObject->m_pNext->m_pPrev = pObject;
}

void FlushStencilShadowBuffersIfFull(int32 numIndices, int32 numVertices)
{
    if (TempBufferIndicesStored + numIndices >= TEMPBUFFERINDEXSIZE || TempBufferVerticesStored + numVertices >= TEMPBUFFERVERTSIZE)
    {
        if (TempBufferIndicesStored && TempBufferVerticesStored)
        {
            rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
            rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                rw::im3d::End();
            }
            TempBufferVerticesStored = 0;
            TempBufferIndicesStored = 0;
        }
    }
}

/* Draws every shadow's volume in colour, two triangles at a time and then the odd one out */
bool RenderStencilShadowVolumes(const CRGBA& colourArg)
{
    CRGBA colour = colourArg;
    CStencilShadowObject* pNext;

    ResetStencilShadowBuffers();
    for (CStencilShadowObject* pObject = pStencilShadowObjects; pObject; pObject = pNext)
    {
        CVector* pShadowVertices;
        int32 numQuads;
        int32 i;
        int32 q;

        pNext = pObject->m_pNext;
        pShadowVertices = pObject->m_pVertices;
        numQuads = pObject->m_nNumVertices / 6;
        i = 0;
        for (q = 0; q < numQuads; q++)
        {
            CVector v0 = pShadowVertices[i + 0];
            CVector v1 = pShadowVertices[i + 1];
            CVector v2 = pShadowVertices[i + 2];
            CVector v3 = pShadowVertices[i + 3];
            CVector v4 = pShadowVertices[i + 4];
            CVector v5 = pShadowVertices[i + 5];
            int32 first;

            i += 6;
            FlushStencilShadowBuffersIfFull(6, 6);
            uint16* pIndices = AllocStencilShadowIndices(&first, 6);
            pIndices[0] = first;
            pIndices[1] = first + 1;
            pIndices[2] = first + 2;
            pIndices[3] = first + 3;
            pIndices[4] = first + 4;
            pIndices[5] = first + 5;
            rw::RWDEVICE::Im3DVertex* pBase = AllocStencilShadowVertices(6);
            rw::RWDEVICE::Im3DVertex* pVertices = pBase;
            pVertices->setX(v0.x);
            pVertices->setY(v0.y);
            pVertices->setZ(v0.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[1];
            pVertices->setX(v1.x);
            pVertices->setY(v1.y);
            pVertices->setZ(v1.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[2];
            pVertices->setX(v2.x);
            pVertices->setY(v2.y);
            pVertices->setZ(v2.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[3];
            pVertices->setX(v3.x);
            pVertices->setY(v3.y);
            pVertices->setZ(v3.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[4];
            pVertices->setX(v4.x);
            pVertices->setY(v4.y);
            pVertices->setZ(v4.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[5];
            pVertices->setX(v5.x);
            pVertices->setY(v5.y);
            pVertices->setZ(v5.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
        }
        if ((pObject->m_nNumVertices / 3) & 1)
        {
            CVector v0 = pShadowVertices[i + 0];
            CVector v1 = pShadowVertices[i + 1];
            CVector v2 = pShadowVertices[i + 2];
            int32 first;

            FlushStencilShadowBuffersIfFull(3, 3);
            uint16* pIndices = AllocStencilShadowIndices(&first, 3);
            pIndices[0] = first;
            pIndices[1] = first + 1;
            pIndices[2] = first + 2;
            rw::RWDEVICE::Im3DVertex* pBase = AllocStencilShadowVertices(3);
            rw::RWDEVICE::Im3DVertex* pVertices = pBase;
            pVertices->setX(v0.x);
            pVertices->setY(v0.y);
            pVertices->setZ(v0.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[1];
            pVertices->setX(v1.x);
            pVertices->setY(v1.y);
            pVertices->setZ(v1.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[2];
            pVertices->setX(v2.x);
            pVertices->setY(v2.y);
            pVertices->setZ(v2.z);
            pVertices->setColor(colour.red, colour.green, colour.blue, colour.alpha);
        }
    }

    if (TempBufferIndicesStored && TempBufferVerticesStored)
    {
        rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
        rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            rw::im3d::End();
        }
        TempBufferVerticesStored = 0;
        TempBufferIndicesStored = 0;
    }
    return true;
}

/* Drops the shadows that are no longer wanted and, unless bCleanUpOnly, gives the vehicles, buildings and objects within
   50 of vecCentre theirs. False when it ran out of free shadows */
bool CStencilShadows__ListEntities(const CVector& vecCentre, bool bCleanUpOnly)
{
    CStencilShadowObject* pObject;
    CStencilShadowObject* pNext;

    if (bCleanUpOnly)
    {
        pObject = pStencilShadowObjects;
        while (pObject)
        {
            CEntity* pEntity = pObject->m_pOwner;

            pNext = pObject->m_pNext;
            if (!pEntity || IsStencilShadowCasterHidden(pEntity))
                pObject->Shutdown();
            pObject = pNext;
        }
    }
    else
    {
        pObject = pStencilShadowObjects;
        while (pObject)
        {
            CEntity* pEntity = pObject->m_pOwner;

            pNext = pObject->m_pNext;
            if (pEntity && !IsStencilShadowCasterHidden(pEntity))
            {
                switch (pObject->m_nType)
                {
                    case STENCIL_SHADOW_TYPE_BUILDING:
                        if (GetStencilShadowDistSq(pEntity, vecCentre) > STENCIL_SHADOW_RANGE_SQR || !pEntity->IsInCurrentArea())
                            pObject->Shutdown();
                        break;
                    case STENCIL_SHADOW_TYPE_VEHICLE:
                        if (GetStencilShadowDistSq2(pEntity, vecCentre) > STENCIL_SHADOW_RANGE_SQR)
                            pObject->Shutdown();
                        break;
                }
            }
            else
                pObject->Shutdown();
            pObject = pNext;
        }

        if (pFreeStencilShadowObjects)
        {
            CVehiclePool* pPool = CPools::ms_pVehiclePool;
            int32 size = pPool->GetSize();

            for (int32 i = 0; i < size; i++)
            {
                CVehicle* pVehicle = pPool->GetSlot(i);

                if (!pVehicle)
                    continue;
                CColModel* pColModel = &pVehicle->GetColModel();
                if (pColModel && pColModel->GetCollisionData() && pColModel->GetCollisionData()->m_hasShadowTris && pVehicle->m_listEntryInfo.GetHeadPtr() &&
                    !FindStencilShadowObject(pVehicle) && GetStencilShadowDistSq2(pVehicle, vecCentre) <= STENCIL_SHADOW_RANGE_SQR)
                {
                    if (!pFreeStencilShadowObjects)
                        return false;
                    pFreeStencilShadowObjects->Init(pVehicle, STENCIL_SHADOW_TYPE_VEHICLE);
                    if (!pFreeStencilShadowObjects)
                        return false;
                }
            }

            if (pFreeStencilShadowObjects)
            {
                CVector vecPos = vecCentre;
                float fMinX = vecPos.x - STENCIL_SHADOW_RANGE;
                float fMinY = vecPos.y - STENCIL_SHADOW_RANGE;
                float fMaxX = vecPos.x + STENCIL_SHADOW_RANGE;
                float fMaxY = vecPos.y + STENCIL_SHADOW_RANGE;
                int32 nLeft = MAX((int32)SECTOR_FROM_COORD(fMinX), 0);
                int32 nTop = MAX((int32)SECTOR_FROM_COORD(fMinY), 0);
                int32 nRight = MIN((int32)SECTOR_FROM_COORD(fMaxX), NUM_SECTORS_X - 1);
                int32 nBottom = MIN((int32)SECTOR_FROM_COORD(fMaxY), NUM_SECTORS_Y - 1);

                CWorld::AdvanceCurrentScanCode();
                for (int32 y = nTop; y <= nBottom; y++)
                {
                    for (int32 x = nLeft; x <= nRight; x++)
                    {
                        CPtrNode* pNode = CWorld::GetSector(x, y).GetOverlapBuildingPtrList().GetHeadPtr();

                        while (pNode)
                        {
                            CEntity* pEntity = (CEntity*)pNode->GetPtr();
                            pNode = pNode->GetNextPtr();

                            if (IsStencilShadowCasterHidden(pEntity))
                                continue;
                            CColModel* pColModel = &pEntity->GetColModel();
                            if (!pColModel || !pColModel->GetCollisionData() || !pColModel->GetCollisionData()->m_hasShadowTris)
                                continue;
                            if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                                continue;
                            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                            if (!pEntity->IsInCurrentArea())
                                continue;
                            if (CModelInfo::GetModelInfo(pEntity->m_nModelIndex)->GetModelType() != MI_TYPE_ATOMIC)
                                continue;
                            if (FindStencilShadowObject(pEntity))
                                continue;
                            if (GetStencilShadowDistSq(pEntity, vecCentre) <= STENCIL_SHADOW_RANGE_SQR)
                            {
                                if (!pFreeStencilShadowObjects)
                                    return false;
                                pFreeStencilShadowObjects->Init(pEntity, STENCIL_SHADOW_TYPE_BUILDING);
                                if (!pFreeStencilShadowObjects)
                                    return false;
                            }
                        }

                        pNode = CWorld::GetRepeatSector(x, y).GetOverlapObjectPtrList().GetHeadPtr();

                        while (pNode)
                        {
                            CEntity* pEntity = (CEntity*)pNode->GetPtr();
                            pNode = pNode->GetNextPtr();

                            if (IsStencilShadowCasterHidden(pEntity))
                                continue;
                            CColModel* pColModel = &pEntity->GetColModel();
                            if (!pColModel || !pColModel->GetCollisionData() || !pColModel->GetCollisionData()->m_hasShadowTris)
                                continue;
                            if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                                continue;
                            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                            if (!pEntity->IsInCurrentArea())
                                continue;
                            if (CModelInfo::GetModelInfo(pEntity->m_nModelIndex)->GetModelType() != MI_TYPE_ATOMIC)
                                continue;
                            if (FindStencilShadowObject(pEntity))
                                continue;
                            if (GetStencilShadowDistSq(pEntity, vecCentre) <= STENCIL_SHADOW_RANGE_SQR)
                            {
                                if (!pFreeStencilShadowObjects)
                                    return false;
                                pFreeStencilShadowObjects->Init(pEntity, STENCIL_SHADOW_TYPE_BUILDING);
                                if (!pFreeStencilShadowObjects)
                                    return false;
                            }
                        }
                    }
                }
            }
        }
    }
    return true;
}

bool CStencilShadows__Process(const CVector& vecCentre)
{
    // only this function reads them
    static uint8 nStencilShadowSlot;
    static uint8 nStencilShadowFrame;

    if (!AreStencilShadowsEnabled() || AreRtShadowsEnabled())
        return false;

    nStencilShadowFrame++;
    if ((nStencilShadowFrame & 7) == 0)
        CStencilShadows__ListEntities(vecCentre, false);
    else
        CStencilShadows__ListEntities(vecCentre, true);

    pStencilShadowEdges = (CStencilShadowEdge*)CMemoryMgr::Malloc(0x6000, 0);
    pointIn = (CVector*)CMemoryMgr::Malloc(0x6000, 0);
    pointOut = (CVector*)CMemoryMgr::Malloc(0x6000, 0);

    int32 numType1 = 0;
    CStencilShadowObject* pObject = pStencilShadowObjects;

    while (pObject)
    {
        CStencilShadowObject* pNext = pObject->m_pNext;

        switch (pObject->m_nType)
        {
            case STENCIL_SHADOW_TYPE_BUILDING:
                if ((numType1 & 3) == nStencilShadowSlot)
                    someShittyCrash_afterCarBlownUp(pObject, vecCentre);
                numType1++;
                break;
            case STENCIL_SHADOW_TYPE_VEHICLE:
                BuildVehicleStencilShadowVolume(pObject, vecCentre);
                break;
        }
        pObject = pNext;
    }

    nStencilShadowSlot = (nStencilShadowSlot + 1) & 3;
    CMemoryMgr::Free(pStencilShadowEdges);
    pStencilShadowEdges = NULL;
    CMemoryMgr::Free(pointIn);
    pointIn = NULL;
    CMemoryMgr::Free(pointOut);
    pointOut = NULL;
    return true;
}
