#include "../../App/Skeleton.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColTriangle.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/MemoryMgr.h"
#include "../../Core/Templates/PtrList.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/Color.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Renderer/Sprite.h"
#include "../../Renderer/Sprite2d.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Vehicle.h"
#include "../Entity/Entity.h"
#include "../Objects/Object.h"
#include "../Pools.h"
#include "../Sector.h"
#include "../World.h"
#include "Effects/Fx.h"
#include "FrameView.h"
#include "RtShadows.h"

#include <vector>

#define MAX_STENCIL_SHADOW_OBJECTS 64
#define STENCIL_SHADOW_TYPE_BUILDING 1
#define STENCIL_SHADOW_TYPE_VEHICLE 2
// how far a volume is pushed away from the light
#define STENCIL_SHADOW_FLYING_EXTRUDE 40.0f
#define STENCIL_SHADOW_VEHICLE_EXTRUDE 5.0f
#define STENCIL_SHADOW_BUILDING_EXTRUDE 60.0f
// the entities within this get their shadows
#define STENCIL_SHADOW_RANGE 50.0f
#define STENCIL_SHADOW_RANGE_SQR 2500.0f

/* An entity's shadow, kept in one of two lists: the free ones and the ones in use */
class CStencilShadowObject
{
public:
    CEntity* m_pOwner;
    int16 m_nNumShadowTriangles;
    uint8 m_nType; /* STENCIL_SHADOW_TYPE_BUILDING or STENCIL_SHADOW_TYPE_VEHICLE */
    // the volume: the mesh's points in the world, the same ones pushed away from the light, and its triangles' indices
    int32 m_nNumPoints;
    CVector* m_pVertices;
    int32 m_nMaxIndices;
    int32 m_nNumIndices;
    uint16* m_pIndices;
    CStencilShadowObject* m_pNext;
    CStencilShadowObject* m_pPrev;

    CStencilShadowObject();
    ~CStencilShadowObject();
    CStencilShadowObject* Init(CEntity* pEntity, uint8 type);
    void Shutdown();
};

CStencilShadowObject aStencilShadowObjects[MAX_STENCIL_SHADOW_OBJECTS];

struct CStencilShadowEdge;
CVector* pointIn;
CStencilShadowEdge* pStencilShadowEdges;
CStencilShadowObject* pStencilShadowObjects;
CStencilShadowObject* pFreeStencilShadowObjects;
/* the volumes as they're drawn, by StencilShadowsBeforeRender: in parts whose points 16 bit indices reach */
struct tStencilShadowPart
{
    std::vector<rw::RWDEVICE::Im3DVertex> aVertices;
    std::vector<uint16> aIndices;
};
static std::vector<tStencilShadowPart> s_aParts;
static size_t s_nNumParts;

rw::V3d vecStencilShadowLightDirection = {1.0f, 1.0f, -2.0f};

// the room for a shadow mesh's points and its silhouette's edges, as many as the original's buffers held
#define MAX_STENCIL_SHADOW_POINTS 2048
#define MAX_STENCIL_SHADOW_EDGES 6144

/* A shadow's silhouette edges, while it's built: pairs of its points */
struct CStencilShadowEdge
{
    uint16 m_nVertex1;
    uint16 m_nVertex2;
    bool m_bOnSilhouette;
};

// optimisation: where each edge is in the list, found by its two points. the original looks through the whole list for each
// triangle's edges, with many cars in view that took most of the frame. twice the edges' room, a power of 2
#define STENCIL_SHADOW_EDGE_TABLE_SIZE 16384

struct tStencilShadowEdgePlace
{
    uint32 nShadow;            // the shadow that wrote it, an older one's place is free
    uint16 nEdge;
};
static tStencilShadowEdgePlace s_aEdgePlaces[STENCIL_SHADOW_EDGE_TABLE_SIZE];
static uint32 s_nEdgeShadow;

CStencilShadowObject::CStencilShadowObject() {}

CStencilShadowObject::~CStencilShadowObject() {}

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

// medium effects quality or better, and their setting on
bool AreStencilShadowsEnabled()
{
    return g_fx.GetFxQuality() >= FX_QUALITY_MEDIUM && CExtraSettings::Get(EXTRA_SETTING_STENCIL_SHADOWS) != 0;
}
#if defined(COMPILER_GCC) || defined(COMPILER_CLANG)
static bool (*const portAreStencilShadowsEnabled)() __attribute__((used)) = AreStencilShadowsEnabled;
#endif

bool InitStencilShadows()
{
    pFreeStencilShadowObjects = aStencilShadowObjects;
    pStencilShadowObjects = NULL;
    for (int32 i = 0; i < MAX_STENCIL_SHADOW_OBJECTS; i++)
    {
        CStencilShadowObject* pObject = &aStencilShadowObjects[i];

        pObject->m_pOwner = NULL;
        pObject->m_nNumShadowTriangles = 0;
        pObject->m_nType = 0;
        pObject->m_nNumPoints = 0;
        pObject->m_pVertices = NULL;
        pObject->m_nNumIndices = 0;
        pObject->m_nMaxIndices = 0;
        pObject->m_pIndices = NULL;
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

static void BeginStencilShadowEdges()
{
    s_nEdgeShadow++;
    if (s_nEdgeShadow == 0)
    {
        memset(s_aEdgePlaces, 0, sizeof(s_aEdgePlaces));
        s_nEdgeShadow = 1;
    }
}

/* Adds edge a-b to the silhouette, or takes it out if it's there already: an edge two triangles facing the light
   share isn't on it */
static void AddStencilShadowEdge(CStencilShadowEdge* pEdges, uint16* pNumEdges, uint16 a, uint16 b)
{
    const uint32 nLow = a < b ? a : b;
    const uint32 nHigh = a < b ? b : a;
    uint32 nPlace = ((nLow << 16 | nHigh) * 2654435761u) >> 18;

    while (s_aEdgePlaces[nPlace].nShadow == s_nEdgeShadow)
    {
        CStencilShadowEdge& edge = pEdges[s_aEdgePlaces[nPlace].nEdge];
        if ((edge.m_nVertex1 == a && edge.m_nVertex2 == b) || (edge.m_nVertex1 == b && edge.m_nVertex2 == a))
        {
            edge.m_bOnSilhouette = !edge.m_bOnSilhouette;
            edge.m_nVertex1 = a;
            edge.m_nVertex2 = b;
            return;
        }
        nPlace = (nPlace + 1) & (STENCIL_SHADOW_EDGE_TABLE_SIZE - 1);
    }
    if (*pNumEdges >= MAX_STENCIL_SHADOW_EDGES)
        return;
    s_aEdgePlaces[nPlace].nShadow = s_nEdgeShadow;
    s_aEdgePlaces[nPlace].nEdge = *pNumEdges;
    pEdges[*pNumEdges].m_nVertex1 = a;
    pEdges[*pNumEdges].m_nVertex2 = b;
    pEdges[*pNumEdges].m_bOnSilhouette = true;
    (*pNumEdges)++;
}

static float GetStencilShadowExtrude(CEntity* pEntity)
{
    if (!pEntity->GetIsTypeVehicle())
        return STENCIL_SHADOW_BUILDING_EXTRUDE;
    const int32 type = ((CVehicle*)pEntity)->GetVehicleType();
    return type == VEHICLE_TYPE_PLANE || type == VEHICLE_TYPE_HELI ? STENCIL_SHADOW_FLYING_EXTRUDE : STENCIL_SHADOW_VEHICLE_EXTRUDE;
}

/* Builds an entity's shadow volume from its collision model's shadow mesh: the triangles facing the light as they are,
   the others pushed away from it, and the silhouette's edges joining the two */
static bool BuildStencilShadowVolume(CStencilShadowObject* pObject)
{
    CEntity* pEntity = pObject->m_pOwner;
    CCollisionData* pColData = pEntity->GetColModel().GetCollisionData();
    const int32 numPoints = pObject->m_nNumPoints;

    // one that can't be built isn't drawn as it was before
    pObject->m_nNumIndices = 0;
    // a modded model's shadow mesh may have more points, it has no shadow then
    if (!pColData || pColData->m_nNoOfShadTriangles != pObject->m_nNumShadowTriangles || pColData->m_nNoOfShadTriangleVerts != numPoints || numPoints > MAX_STENCIL_SHADOW_POINTS)
        return false;

    CMatrix* pMatrix = &pEntity->GetMatrix();

    if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike*)pEntity)->CalculateLeanMatrix();
        pMatrix = &((CBike*)pEntity)->m_LeanMatrix;
    }

    CMatrix invMatrix;

    Invert(*pMatrix, invMatrix);

    CVector vecLocalLight;
    {
        CVector vecOrigin(0.0f, 0.0f, 0.0f);
        CVector vecTip = vecStencilShadowLightDirection;

        vecOrigin = invMatrix * vecOrigin;
        vecTip = invMatrix * vecTip;

        vecLocalLight = vecTip - vecOrigin;
    }

    CVector* pPointsIn = pointIn;
    CVector* pVertices = pObject->m_pVertices;

    for (int32 i = 0; i < numPoints; i++)
        pColData->GetShadTrianglePoint(pPointsIn[i], i);
    TransformPoints(pVertices, numPoints, *pMatrix, pPointsIn);
    const CVector vecPush = CVector(vecStencilShadowLightDirection) * GetStencilShadowExtrude(pEntity);
    for (int32 i = 0; i < numPoints; i++)
        pVertices[numPoints + i] = pVertices[i] + vecPush;

    CStencilShadowEdge* pEdges = pStencilShadowEdges;
    uint16 numEdges = 0;
    uint16* pIndices = pObject->m_pIndices;
    int32 numIndices = 0;

    BeginStencilShadowEdges();
    for (int32 i = 0; i < pObject->m_nNumShadowTriangles; i++)
    {
        const CColTriangle& triangle = pColData->m_pShadTriangleArray[i];
        const uint16 a = triangle.m_nIndex1;
        const uint16 b = triangle.m_nIndex2;
        const uint16 c = triangle.m_nIndex3;
        CVector vecNormal;

        vecNormal.FromCross(pPointsIn[b] - pPointsIn[a], pPointsIn[c] - pPointsIn[a]);

        const bool bFacesLight = DotProduct(vecNormal, vecLocalLight) >= 0.0f;
        if (bFacesLight)
        {
            AddStencilShadowEdge(pEdges, &numEdges, a, b);
            AddStencilShadowEdge(pEdges, &numEdges, b, c);
            AddStencilShadowEdge(pEdges, &numEdges, c, a);
        }
        if (numIndices + 3 >= pObject->m_nMaxIndices)
            break;
        const uint16 first = bFacesLight ? 0 : numPoints;
        pIndices[numIndices++] = first + a;
        pIndices[numIndices++] = first + c;
        pIndices[numIndices++] = first + b;
    }

    // an edge's two points and the pushed ones make two triangles
    for (int32 i = 0; i < numEdges; i++)
    {
        if (!pEdges[i].m_bOnSilhouette)
            continue;
        if (numIndices + 6 >= pObject->m_nMaxIndices)
            break;
        const uint16 near1 = pEdges[i].m_nVertex1;
        const uint16 near2 = pEdges[i].m_nVertex2;
        const uint16 far1 = numPoints + near1;
        const uint16 far2 = numPoints + near2;

        pIndices[numIndices++] = near1;
        pIndices[numIndices++] = near2;
        pIndices[numIndices++] = far1;
        pIndices[numIndices++] = near2;
        pIndices[numIndices++] = far2;
        pIndices[numIndices++] = far1;
    }
    pObject->m_nNumIndices = numIndices;
    return true;
}

bool SetStencilShadowLightDirection(const CVector& vecDirection)
{
    CVector vecDir = vecDirection;
    vecDir.Normalise();
    vecStencilShadowLightDirection = vecDir;
    return true;
}

CStencilShadowObject* FindStencilShadowObject(CEntity* pEntity)
{
    for (CStencilShadowObject* pObject = pStencilShadowObjects; pObject; pObject = pObject->m_pNext)
    {
        if (pObject->m_pOwner == pEntity)
            return pObject;
    }
    return NULL;
}

bool HasStencilShadow(CEntity* pEntity)
{
    if (!AreStencilShadowsEnabled() || AreRtShadowsEnabled())
        return false;
    const CStencilShadowObject* pObject = FindStencilShadowObject(pEntity);
    return pObject && pObject->m_nNumIndices > 0;
}

float GetStencilShadowBottom(CEntity* pEntity)
{
    float fBottom = pEntity->GetPosition().z;
    if (const CStencilShadowObject* pObject = FindStencilShadowObject(pEntity))
    {
        for (int32 i = 0; i < pObject->m_nNumPoints * 2; i++)
            fBottom = MIN(fBottom, pObject->m_pVertices[i].z);
    }
    return fBottom;
}

inline void MoveStencilShadowObject(CStencilShadowObject** ppFrom, CStencilShadowObject** ppTo, CStencilShadowObject* pObject);
static void RenderStencilShadowVolumes(bool bFirstPass);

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
            m_pOwner = pEntity;
            m_nType = type;
            m_nNumPoints = pColData->m_nNoOfShadTriangleVerts;
            m_pVertices = (CVector*)CMemoryMgr::Malloc(m_nNumPoints * 2 * sizeof(CVector), 0);
            m_nMaxIndices = numTriangles * 15;
            m_nNumIndices = 0;
            m_pIndices = (uint16*)CMemoryMgr::Malloc(m_nMaxIndices * sizeof(uint16), 0);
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
    m_nNumPoints = 0;
    m_nNumIndices = 0;
    m_nMaxIndices = 0;
    if (m_pVertices)
    {
        CMemoryMgr::Free(m_pVertices);
        m_pVertices = NULL;
    }
    if (m_pIndices)
    {
        CMemoryMgr::Free(m_pIndices);
        m_pIndices = NULL;
    }
    MoveStencilShadowObject(&pStencilShadowObjects, &pFreeStencilShadowObjects, this);
}

void RemoveStencilShadow(CEntity* pEntity)
{
    if (CStencilShadowObject* pObject = FindStencilShadowObject(pEntity))
        pObject->Shutdown();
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
    // the peds' marks go, the volumes are counted from 0
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    rw::SetRenderState(rw::STENCILPASS, rw::STENCILZERO);
    CSprite2d::InitPerFrame();
    const CRGBA black(0, 0, 0, 255);
    CSprite2d::DrawRect(CRect(0.0f, 0.0f, (float)RsGlobal.screenWidth, (float)RsGlobal.screenHeight), black, black, black, black);
    rw::SetRenderState(rw::STENCILPASS, rw::STENCILKEEP);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::STENCILZFAIL, rw::STENCILINCSAT);
    rw::SetRenderState(rw::CULLMODE, rw::CULLFRONT);
    RenderStencilShadowVolumes(true);
    rw::SetRenderState(rw::STENCILZFAIL, rw::STENCILDECSAT);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    RenderStencilShadowVolumes(false);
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

    CRGBA colour(0, 0, 0, 80);            // samp: darker shadows

    colour.alpha = (colour.alpha * g_view.colours.m_nShadowStrength) >> 8;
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

// optimisation: a volume the camera doesn't see, away from the light its entity's bound is in, isn't sent to the gpu
static bool IsStencilShadowInView(const CStencilShadowObject* pObject)
{
    CEntity* pEntity = pObject->m_pOwner;
    if (!pEntity)
        return true;
    const float fExtrude = GetStencilShadowExtrude(pEntity);
    CVector vecCentre;
    pEntity->TransformIntoWorldSpace(vecCentre, pEntity->GetColModel().GetBoundOffset());
    vecCentre += CVector(vecStencilShadowLightDirection) * (fExtrude * 0.5f);
    return g_view.IsSphereVisible(vecCentre, pEntity->GetColModel().GetBoundRadius() + fExtrude * 0.5f);
}

void StencilShadowsBeforeRender()
{
    s_nNumParts = 0;
    if (!AreStencilShadowsEnabled() || AreRtShadowsEnabled())
        return;
    for (const CStencilShadowObject* pObject = pStencilShadowObjects; pObject; pObject = pObject->m_pNext)
    {
        if (!pObject->m_nNumIndices || !IsStencilShadowInView(pObject))
            continue;
        const size_t numVertices = pObject->m_nNumPoints * 2;
        if (!s_nNumParts || s_aParts[s_nNumParts - 1].aVertices.size() + numVertices > 0xFFFF)
        {
            if (s_aParts.size() == s_nNumParts)
                s_aParts.emplace_back();
            s_aParts[s_nNumParts].aVertices.clear();
            s_aParts[s_nNumParts].aIndices.clear();
            s_nNumParts++;
        }
        tStencilShadowPart& part = s_aParts[s_nNumParts - 1];
        const size_t first = part.aVertices.size();
        const size_t firstIndex = part.aIndices.size();
        part.aVertices.resize(first + numVertices);
        part.aIndices.resize(firstIndex + pObject->m_nNumIndices);
        for (size_t i = 0; i < numVertices; i++)
        {
            part.aVertices[first + i].position = pObject->m_pVertices[i];
            part.aVertices[first + i].setColor(0, 0, 0, 255);
        }
        for (int32 i = 0; i < pObject->m_nNumIndices; i++)
            part.aIndices[firstIndex + i] = (uint16)(first + pObject->m_pIndices[i]);
    }
}

/* Draws them. A single part, the usual case, is sent for the first pass only */
static void RenderStencilShadowVolumes(bool bFirstPass)
{
    for (size_t i = 0; i < s_nNumParts; i++)
    {
        tStencilShadowPart& part = s_aParts[i];
        if (bFirstPass || s_nNumParts > 1)
            rw::im3d::Transform(part.aVertices.data(), (int32)part.aVertices.size(), NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
        rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, part.aIndices.data(), (int32)part.aIndices.size());
        if (!bFirstPass || s_nNumParts > 1)
            rw::im3d::End();
    }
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
    static uint8 nStencilShadowSlot;
    static uint8 nStencilShadowFrame;

    if (!AreStencilShadowsEnabled() || AreRtShadowsEnabled())
        return false;

    nStencilShadowFrame++;
    if ((nStencilShadowFrame & 7) == 0)
        CStencilShadows__ListEntities(vecCentre, false);
    else
        CStencilShadows__ListEntities(vecCentre, true);

    pStencilShadowEdges = (CStencilShadowEdge*)CMemoryMgr::Malloc(MAX_STENCIL_SHADOW_EDGES * sizeof(CStencilShadowEdge), 0);
    pointIn = (CVector*)CMemoryMgr::Malloc(MAX_STENCIL_SHADOW_POINTS * sizeof(CVector), 0);

    int32 numType1 = 0;
    CStencilShadowObject* pObject = pStencilShadowObjects;

    while (pObject)
    {
        CStencilShadowObject* pNext = pObject->m_pNext;

        switch (pObject->m_nType)
        {
            case STENCIL_SHADOW_TYPE_BUILDING:
                if ((numType1 & 3) == nStencilShadowSlot)
                    BuildStencilShadowVolume(pObject);
                numType1++;
                break;
            case STENCIL_SHADOW_TYPE_VEHICLE:
                BuildStencilShadowVolume(pObject);
                break;
        }
        pObject = pNext;
    }

    nStencilShadowSlot = (nStencilShadowSlot + 1) & 3;
    CMemoryMgr::Free(pStencilShadowEdges);
    pStencilShadowEdges = NULL;
    CMemoryMgr::Free(pointIn);
    pointIn = NULL;
    return true;
}
