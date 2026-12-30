#include "DebugDraw.h"

#include "../../Collision/ColModel.h"
#include "../../Collision/ColTriangle.h"
#include "../../Core/Console.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../Network/NetGame.h"
#include "../../Network/Pools/PlayerPool.h"
#include "../../Network/RemotePlayer.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Vehicles/Vehicle.h"
#include "../Entity/Entity.h"
#include "../World.h"
#include "FrameView.h"

#include <algorithm>
#include <math.h>
#include <vector>

static CDebugVar<bool> s_drawCollision("dbg_draw_collision", false, "The collision around as lines");
static CDebugVar<bool> s_drawSync("dbg_draw_sync", false, "Where the players' last sync packets have them, as lines");
static CDebugVar<bool> s_drawAim("dbg_draw_aim", false, "Where the players' cameras look by their last aim packets, a short ray from the head");

static const rw::RGBA COLOUR_TRIANGLE = {0xff, 0xff, 0x00, 0xff};
static const rw::RGBA COLOUR_BOX = {0x40, 0xff, 0x40, 0xff};
static const rw::RGBA COLOUR_SPHERE = {0x40, 0xa0, 0xff, 0xff};
static const rw::RGBA COLOUR_LINE = {0xff, 0x30, 0x30, 0xff};
static const rw::RGBA COLOUR_SYNC = {0xff, 0x40, 0xff, 0xff};
static const rw::RGBA COLOUR_AIM = {0xff, 0x20, 0x20, 0xff};

static const float COLLISION_DIST = 40.0f;
// the vertices are moved this much of the way to the camera: they stay where they are on the screen, but in front of the
// surface that's in the same place
static const float DEPTH_OFFSET = 0.004f;
static const int32 NUM_CIRCLE_POINTS = 16;
static const float AIM_RAY_LENGTH = 1.5f;
// without aiming a packet comes once a second, the ray turns to it smoothly: in so many seconds two thirds of the way
static const float AIM_RAY_TURN_TIME = 0.08f;
// a batch's indices are 16 bit
static const size_t MAX_BATCH_VERTICES = 0xffff;

static std::vector<rw::RWDEVICE::Im3DVertex> s_vertices;
static std::vector<uint16> s_indices;

static void Flush()
{
    if (!s_indices.empty())
    {
        rw::im3d::Transform(s_vertices.data(), (int32)s_vertices.size(), NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA | rw::im3d::ALLOPAQUE);
        rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPELINELIST, s_indices.data(), (int32)s_indices.size());
        rw::im3d::End();
    }
    s_vertices.clear();
    s_indices.clear();
}

static uint16 BeginVertices(size_t numVertices)
{
    if (s_vertices.size() + numVertices > MAX_BATCH_VERTICES)
        Flush();
    return (uint16)s_vertices.size();
}

static void AddVertex(const CVector& pos, const rw::RGBA& colour)
{
    const CVector drawn = pos + (g_view.GetCamPosition() - pos) * DEPTH_OFFSET;
    rw::RWDEVICE::Im3DVertex vertex = {};
    vertex.position = {drawn.x, drawn.y, drawn.z};
    vertex.setColor(colour.red, colour.green, colour.blue, colour.alpha);
    s_vertices.push_back(vertex);
}

static void AddLine(int32 a, int32 b)
{
    s_indices.push_back((uint16)a);
    s_indices.push_back((uint16)b);
}

// where a packet has something, for DrawBox and DrawSphere as an entity
struct SSyncedPlace
{
    CMatrix matrix;

    SSyncedPlace(const CVector& pos, const CGameQuaternion& quat)
    {
        quat.Get(&matrix);
        matrix.GetTranslate() = pos;
    }

    CVector TransformIntoWorldSpace(const CVector& point) const
    {
        return matrix * point;
    }
};

template <typename T>
static void DrawBox(const T& place, const CBox& box, const rw::RGBA& colour)
{
    const int32 first = BeginVertices(8);
    for (int32 i = 0; i < 8; i++)
    {
        const CVector corner(i & 1 ? box.m_vecMax.x : box.m_vecMin.x, i & 2 ? box.m_vecMax.y : box.m_vecMin.y, i & 4 ? box.m_vecMax.z : box.m_vecMin.z);
        AddVertex(place.TransformIntoWorldSpace(corner), colour);
        for (int32 axis = 1; axis < 8; axis <<= 1)
        {
            if (!(i & axis))
                AddLine(first + i, first + (i | axis));
        }
    }
}

template <typename T>
static void DrawSphere(const T& place, const CSphere& sphere, const rw::RGBA& colour)
{
    int32 first = BeginVertices(3 * NUM_CIRCLE_POINTS);
    for (int32 axis = 0; axis < 3; axis++, first += NUM_CIRCLE_POINTS)
    {
        for (int32 i = 0; i < NUM_CIRCLE_POINTS; i++)
        {
            const float angle = TWOPI * i / NUM_CIRCLE_POINTS;
            const float a = CMaths::Cos(angle) * sphere.m_fRadius;
            const float b = CMaths::Sin(angle) * sphere.m_fRadius;
            const CVector offset = axis == 0 ? CVector(0.0f, a, b) : (axis == 1 ? CVector(a, 0.0f, b) : CVector(a, b, 0.0f));
            AddVertex(place.TransformIntoWorldSpace(sphere.m_vecCentre + offset), colour);
            AddLine(first + i, first + (i + 1) % NUM_CIRCLE_POINTS);
        }
    }
}

static void DrawTriangles(const CEntity& entity, const CCollisionData& data)
{
    int32 numVertices = 0;
    for (int32 i = 0; i < data.m_nNoOfTriangles; i++)
    {
        const CColTriangle& triangle = data.m_pTriangleArray[i];
        numVertices = std::max({numVertices, triangle.m_nIndex1 + 1, triangle.m_nIndex2 + 1, triangle.m_nIndex3 + 1});
    }

    static std::vector<CVector> s_points;
    s_points.resize(numVertices);
    const int32 first = BeginVertices(numVertices);
    for (int32 i = 0; i < numVertices; i++)
    {
        CVector point;
        data.GetTrianglePoint(point, i);
        s_points[i] = entity.TransformIntoWorldSpace(point);
        AddVertex(s_points[i], COLOUR_TRIANGLE);
    }

    const CVector& camPos = g_view.GetCamPosition();
    auto isFar = [&](float a, float b, float c, float cam) { return std::min({a, b, c}) > cam + COLLISION_DIST || std::max({a, b, c}) < cam - COLLISION_DIST; };
    for (int32 i = 0; i < data.m_nNoOfTriangles; i++)
    {
        const CColTriangle& triangle = data.m_pTriangleArray[i];
        const CVector& a = s_points[triangle.m_nIndex1];
        const CVector& b = s_points[triangle.m_nIndex2];
        const CVector& c = s_points[triangle.m_nIndex3];
        // the ground's models are far bigger than the distance
        if (isFar(a.x, b.x, c.x, camPos.x) || isFar(a.y, b.y, c.y, camPos.y) || isFar(a.z, b.z, c.z, camPos.z))
            continue;
        AddLine(first + triangle.m_nIndex1, first + triangle.m_nIndex2);
        AddLine(first + triangle.m_nIndex2, first + triangle.m_nIndex3);
        AddLine(first + triangle.m_nIndex3, first + triangle.m_nIndex1);
    }
}

static void DrawEntityCollision(CEntity& entity)
{
    // a ped in a car has none
    if (!entity.GetUsesCollision())
        return;
    CColModel& colModel = entity.GetColModel();
    const CCollisionData* pData = colModel.GetCollisionData();
    // not loaded
    if (!pData)
        return;
    const CVector centre = entity.TransformIntoWorldSpace(colModel.GetBoundOffset());
    const float radius = colModel.GetBoundRadius();
    if ((centre - g_view.GetCamPosition()).Magnitude() > COLLISION_DIST + radius || !g_view.IsSphereVisible(centre, radius))
        return;

    if (pData->m_nNoOfTriangles)
        DrawTriangles(entity, *pData);
    for (int32 i = 0; i < pData->m_nNoOfBoxes; i++)
        DrawBox(entity, pData->m_pBoxArray[i], COLOUR_BOX);
    for (int32 i = 0; i < pData->m_nNoOfSpheres; i++)
        DrawSphere(entity, pData->m_pSphereArray[i], COLOUR_SPHERE);
    for (int32 i = 0; !pData->m_useDisksNotLines && i < pData->m_nNoOfLines; i++)
    {
        const int32 first = BeginVertices(2);
        AddVertex(entity.TransformIntoWorldSpace(pData->m_pLineArray[i].m_vecStart), COLOUR_LINE);
        AddVertex(entity.TransformIntoWorldSpace(pData->m_pLineArray[i].m_vecEnd), COLOUR_LINE);
        AddLine(first, first + 1);
    }
}

static void AddEntities(std::vector<CEntity*>& entities, CPtrList& list)
{
    for (CPtrNode* pNode = list.GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
        entities.push_back((CEntity*)pNode->GetPtr());
}

static void DrawCollision()
{
    const CVector& camPos = g_view.GetCamPosition();
    const int32 left = CWorld::ClampSector(SECTOR_FROM_COORD(camPos.x - COLLISION_DIST), NUM_SECTORS_X);
    const int32 right = CWorld::ClampSector(SECTOR_FROM_COORD(camPos.x + COLLISION_DIST), NUM_SECTORS_X);
    const int32 bottom = CWorld::ClampSector(SECTOR_FROM_COORD(camPos.y - COLLISION_DIST), NUM_SECTORS_Y);
    const int32 top = CWorld::ClampSector(SECTOR_FROM_COORD(camPos.y + COLLISION_DIST), NUM_SECTORS_Y);

    static std::vector<CEntity*> s_entities;
    s_entities.clear();
    for (int32 y = bottom; y <= top; y++)
    {
        for (int32 x = left; x <= right; x++)
        {
            CRepeatSector& repeatSector = CWorld::GetRepeatSector(x, y);
            AddEntities(s_entities, CWorld::GetSector(x, y).GetOverlapBuildingPtrList());
            AddEntities(s_entities, repeatSector.GetOverlapVehiclePtrList());
            AddEntities(s_entities, repeatSector.GetOverlapPedPtrList());
            AddEntities(s_entities, repeatSector.GetOverlapObjectPtrList());
        }
    }
    // an entity is in all the sectors it touches. not by the scan code, the workers go through the world meanwhile
    std::sort(s_entities.begin(), s_entities.end());
    s_entities.erase(std::unique(s_entities.begin(), s_entities.end()), s_entities.end());

    for (CEntity* pEntity : s_entities)
        DrawEntityCollision(*pEntity);
}

// a ped's spheres, or the box around the vehicle one drives. a passenger's packet has the vehicle's place, not its own
static void DrawSync()
{
    CPlayerPool* pPlayers = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!pPlayers)
        return;
    for (int32 i = 0; i <= pPlayers->GetLastId() && i < MAX_PLAYERS; i++)
    {
        CRemotePlayer* pRemote = pPlayers->GetSlotState((uint16)i) ? pPlayers->GetAt((uint16)i) : nullptr;
        if (!pRemote || !pRemote->IsActive())
            continue;
        if (pRemote->GetState() == PLAYER_STATE_ONFOOT)
        {
            const CCollisionData* pData = pRemote->GetPlayerPed()->GetColModel().GetCollisionData();
            const SSyncedPlace place(pRemote->m_ofSync.vecPos, pRemote->m_ofSync.quat);
            for (int32 j = 0; pData && j < pData->m_nNoOfSpheres; j++)
                DrawSphere(place, pData->m_pSphereArray[j], COLOUR_SYNC);
        }
        else if (pRemote->GetState() == PLAYER_STATE_DRIVER)
        {
            if (CVehicle* pVehicle = pRemote->GetVehicle())
                DrawBox(SSyncedPlace(pRemote->m_icSync.vecPos, pRemote->m_icSync.quat), pVehicle->GetColModel().GetBoundBox(), COLOUR_SYNC);
        }
    }
}

// how a player's ray is shown
struct SAimRay
{
    bool bShown = false;
    float fHeading = 0.0f;
    float fPitch = 0.0f;
};

static void DrawAim()
{
    static SAimRay s_rays[MAX_PLAYERS];
    CPlayerPool* pPlayers = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!pPlayers)
        return;
    for (int32 i = 0; i <= pPlayers->GetLastId() && i < MAX_PLAYERS; i++)
    {
        CRemotePlayer* pRemote = pPlayers->GetSlotState((uint16)i) ? pPlayers->GetAt((uint16)i) : nullptr;
        CPlayerPed* pPed = pRemote && pRemote->IsActive() ? pRemote->GetPlayerPed() : nullptr;
        const CVector vecSynced = pRemote ? pRemote->m_aimSync.vecAimf1 : CVector(0.0f, 0.0f, 0.0f);
        SAimRay& ray = s_rays[i];
        // all 0 until its first aim packet
        if (!pPed || !pPed->GetRwObject() || vecSynced.MagnitudeSqr() == 0.0f)
        {
            ray.bShown = false;
            continue;
        }
        const float fHeading = CMaths::ATan2(vecSynced.y, vecSynced.x);
        const float fPitch = CMaths::ATan2(vecSynced.z, vecSynced.Magnitude2D());
        const float fShare = ray.bShown ? 1.0f - expf(-CTimer::GetTimeStepInSeconds() / AIM_RAY_TURN_TIME) : 1.0f;
        ray.bShown = true;
        ray.fHeading = CMaths::LimitRadianAngle(ray.fHeading + CMaths::LimitRadianAngle(fHeading - ray.fHeading) * fShare);
        ray.fPitch += (fPitch - ray.fPitch) * fShare;
        if (!g_view.IsSphereVisible(pPed->GetPosition(), AIM_RAY_LENGTH + 1.0f))
            continue;
        const CVector vecFront(CMaths::Cos(ray.fHeading) * CMaths::Cos(ray.fPitch), CMaths::Sin(ray.fHeading) * CMaths::Cos(ray.fPitch), CMaths::Sin(ray.fPitch));
        CVector vecHead;
        pPed->GetBonePosition((rw::V3d&)vecHead, BONETAG_HEAD, false);
        const int32 first = BeginVertices(2);
        AddVertex(vecHead, COLOUR_AIM);
        AddVertex(vecHead + vecFront * AIM_RAY_LENGTH, COLOUR_AIM);
        AddLine(first, first + 1);
    }
}

void CDebugDraw::Render()
{
    if (!s_drawCollision.Get() && !s_drawSync.Get() && !s_drawAim.Get())
        return;
    CRenderZone zone("CDebugDraw::Render");
    DefinedState();
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    if (s_drawCollision.Get())
        DrawCollision();
    if (s_drawSync.Get())
        DrawSync();
    if (s_drawAim.Get())
        DrawAim();
    Flush();
    DefinedState();
}
