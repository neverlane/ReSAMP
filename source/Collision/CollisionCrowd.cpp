#include "CollisionCrowd.h"

#include "../Core/Maths/SIMD.h"
#include "../Core/Timer.h"
#include "../Network/RemotePlayer.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../World/Pools.h"
#include "../World/World.h"
#include "../World/WorldTick.h"

#include <string.h>

// two of the ped model's 0.35 spheres
static const float CROWD_DISTANCE = 0.7f;
// two standing one over the other touch up to here, the outer spheres' centres are 0.8 apart
static const float CROWD_HEIGHT = 1.5f;
// neighbours this much further away are solved too, the others may push them together
static const float CROWD_MARGIN = 0.1f;
static const float CROWD_SLOP = 0.005f;
// how fast two that are inside each other part, in metres a time step
static const float CROWD_PUSH_RATE = 0.2f;
static const float CROWD_MAX_PUSH = 0.06f;
static const int32 CROWD_STEPS = 4;
// one that stands by its sync gives way this much, one on its way goes around it
static const float CROWD_STANDING_SHARE = 0.1f;
// and goes back to its place, in a share of the way a time step, unless the others hold it
static const float CROWD_RETURN_RATE = 0.05f;
static const float CROWD_MAX_RETURN = 0.02f;
static const float CROWD_RETURN_DISTANCE = 0.05f;
// one that touched a wall isn't pushed for this long, in ms: the others would press it into the wall or up a ledge
static const uint32 CROWD_WALL_TIME = 500;
static const int32 MAX_CROWD_PAIRS = NUM_PEDS * 12;

struct SCrowdPair
{
    int32 a;
    int32 b;
    float nx;
    float ny;
    float gap;
};

static CPed* s_apPeds[NUM_PEDS];
static bool s_abIn[NUM_PEDS];
static int32 s_nPeds;
static float s_x[NUM_PEDS + 4], s_y[NUM_PEDS + 4], s_z[NUM_PEDS + 4];
static float s_endX[NUM_PEDS + 4], s_endY[NUM_PEDS + 4];
static float s_speedX[NUM_PEDS], s_speedY[NUM_PEDS];
static float s_pushX[NUM_PEDS], s_pushY[NUM_PEDS];
static float s_share[NUM_PEDS];
static float s_step[NUM_PEDS];
// by the pool's index, when the ped last touched a wall and which ped it was
static uint32 s_anWallTime[NUM_PEDS];
static CPed* s_apWallPeds[NUM_PEDS];
static SCrowdPair s_aPairs[MAX_CROWD_PAIRS];
static int32 s_nPairs;

static bool CanBeInCrowd(CPed* pPed)
{
    return pPed->IsRemotePlayer() && pPed->GetUsesCollision() && pPed->m_nPhysicalFlags.bPedPhysics && !pPed->m_nPhysicalFlags.bInfiniteMass &&
           !pPed->m_nPhysicalFlags.bCoorsFrozenByScript && !pPed->m_nPhysicalFlags.bDontProcessCollisionOurSelves && !pPed->m_pAttachToEntity && !pPed->m_pNOCollisionVehicle &&
           !pPed->m_nPedFlags.bInVehicle && !pPed->m_nPedFlags.bTestForBlockedPositions && pPed->m_nHealth > 0.0f && pPed->m_listEntryInfo.GetHeadPtr() &&
           pPed->HasFullTransform() && pPed->GetUp().z > 0.9f;
}

static bool IsStandingBySync(const ONFOOT_SYNC_DATA& sync)
{
    const float STANDING_SPEED = 0.01f;            // half a metre a second
    return !sync.lrAnalog && !sync.udAnalog && sync.vecMoveSpeed.MagnitudeSqr() < STANDING_SPEED * STANDING_SPEED;
}

static void AddPair(int32 a, int32 b)
{
    if (s_nPairs == MAX_CROWD_PAIRS)
        return;
    SCrowdPair& pair = s_aPairs[s_nPairs++];
    pair.a = a;
    pair.b = b;
    pair.nx = s_x[a] - s_x[b];
    pair.ny = s_y[a] - s_y[b];
    float distance = CMaths::Sqrt(pair.nx * pair.nx + pair.ny * pair.ny);
    pair.gap = distance - CROWD_DISTANCE;
    if (distance > 0.001f)
    {
        pair.nx /= distance;
        pair.ny /= distance;
    }
    else
    {
        // in the same place: each pair parts its own way
        pair.nx = CMaths::Cos((float)(a * 7 + b));
        pair.ny = CMaths::Sin((float)(a * 7 + b));
    }
}

// which of the four from j on are near i, now or by the end of the frame, a bit for each
static int32 GetNearFour(int32 i, int32 j, float reachSqr)
{
#ifdef SIMD_SSE2
    __m128 dx = _mm_sub_ps(_mm_loadu_ps(s_x + j), _mm_set1_ps(s_x[i])), dy = _mm_sub_ps(_mm_loadu_ps(s_y + j), _mm_set1_ps(s_y[i]));
    __m128 ex = _mm_sub_ps(_mm_loadu_ps(s_endX + j), _mm_set1_ps(s_endX[i])), ey = _mm_sub_ps(_mm_loadu_ps(s_endY + j), _mm_set1_ps(s_endY[i]));
    __m128 now = _mm_cmplt_ps(_mm_add_ps(_mm_mul_ps(dx, dx), _mm_mul_ps(dy, dy)), _mm_set1_ps(reachSqr));
    __m128 then = _mm_cmplt_ps(_mm_add_ps(_mm_mul_ps(ex, ex), _mm_mul_ps(ey, ey)), _mm_set1_ps(reachSqr));
    __m128 level = _mm_cmplt_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f), _mm_sub_ps(_mm_loadu_ps(s_z + j), _mm_set1_ps(s_z[i]))), _mm_set1_ps(CROWD_HEIGHT));
    return _mm_movemask_ps(_mm_and_ps(_mm_or_ps(now, then), level));
#else
    int32 mask = 0;
    for (int32 k = 0; k < 4; k++)
    {
        float dx = s_x[j + k] - s_x[i], dy = s_y[j + k] - s_y[i];
        float ex = s_endX[j + k] - s_endX[i], ey = s_endY[j + k] - s_endY[i];
        if ((dx * dx + dy * dy < reachSqr || ex * ex + ey * ey < reachSqr) && CMaths::Abs(s_z[j + k] - s_z[i]) < CROWD_HEIGHT)
            mask |= 1 << k;
    }
    return mask;
#endif
}

static void FindPairs()
{
    s_nPairs = 0;
    const float reach = CROWD_DISTANCE + CROWD_MARGIN;
    for (int32 i = 0; i + 1 < s_nPeds; i++)
    {
        for (int32 j = i + 1; j < s_nPeds; j += 4)
        {
            int32 mask = GetNearFour(i, j, reach * reach);
            for (int32 k = 0; mask; k++, mask >>= 1)
            {
                if ((mask & 1) && j + k < s_nPeds)
                    AddPair(i, j + k);
            }
        }
    }
}

void CCollisionCrowd::Begin()
{
    s_nPeds = 0;
    memset(s_abIn, 0, sizeof(s_abIn));
    if (CTimer::GetTimeStep() <= 0.0f)
        return;

    for (CPtrNode* pNode = CWorld::ms_listMovingEntityPtrs.GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        if (!pEntity->GetIsTypePed() || pEntity->GetIsInSafePosition() || !CanBeInCrowd((CPed*)pEntity))
            continue;
        CPed* pPed = (CPed*)pEntity;
        const CVector& pos = pPed->GetPosition();
        int32 i = s_nPeds++;
        s_apPeds[i] = pPed;
        int32 index = CPools::GetPedPool().GetJustIndex(pPed);
        s_abIn[index] = true;
        s_x[i] = pos.x;
        s_y[i] = pos.y;
        s_z[i] = pos.z;
        s_speedX[i] = pPed->m_vecMoveSpeed.x;
        s_speedY[i] = pPed->m_vecMoveSpeed.y;
        s_step[i] = CWorldTick::GetStep(pPed);
        s_endX[i] = pos.x + s_speedX[i] * s_step[i];
        s_endY[i] = pos.y + s_speedY[i] * s_step[i];
        s_pushX[i] = s_pushY[i] = 0.0f;
        s_share[i] = 1.0f;
        CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pPed);
        if (pRemote && IsStandingBySync(pRemote->m_ofSync))
        {
            s_share[i] = CROWD_STANDING_SHARE;
            float x = pRemote->m_ofSync.vecPos.x - pos.x, y = pRemote->m_ofSync.vecPos.y - pos.y;
            float distance = CMaths::Sqrt(x * x + y * y);
            if (distance > CROWD_RETURN_DISTANCE)
            {
                float speed = CMaths::Min(distance * CROWD_RETURN_RATE, CROWD_MAX_RETURN) / distance;
                s_pushX[i] = x * speed;
                s_pushY[i] = y * speed;
            }
        }
        if (s_apWallPeds[index] == pPed && CTimer::GetTimeInMilliseconds() - s_anWallTime[index] < CROWD_WALL_TIME)
            s_share[i] = 0.0f;
    }

    FindPairs();

    for (int32 step = 0; step < CROWD_STEPS; step++)
    {
        for (int32 i = 0; i < s_nPairs; i++)
        {
            const SCrowdPair& pair = s_aPairs[i];
            int32 a = pair.a, b = pair.b;
            float shares = s_share[a] + s_share[b];
            if (shares <= 0.0f)
                continue;
            float shareA = s_share[a] / shares, shareB = 1.0f - shareA;
            float closing = -((s_speedX[a] - s_speedX[b]) * pair.nx + (s_speedY[a] - s_speedY[b]) * pair.ny);
            float excess = closing - CMaths::Max(pair.gap, 0.0f) / CMaths::Max(s_step[a], s_step[b]);
            if (excess > 0.0f)
            {
                s_speedX[a] += pair.nx * excess * shareA;
                s_speedY[a] += pair.ny * excess * shareA;
                s_speedX[b] -= pair.nx * excess * shareB;
                s_speedY[b] -= pair.ny * excess * shareB;
            }
            // those inside each other part, by a speed that isn't kept after the frame
            float parting = (s_pushX[a] - s_pushX[b]) * pair.nx + (s_pushY[a] - s_pushY[b]) * pair.ny;
            float wanted = CMaths::Min(CMaths::Max(-pair.gap - CROWD_SLOP, 0.0f) * CROWD_PUSH_RATE, CROWD_MAX_PUSH);
            if (parting < wanted)
            {
                float push = wanted - parting;
                s_pushX[a] += pair.nx * push * shareA;
                s_pushY[a] += pair.ny * push * shareA;
                s_pushX[b] -= pair.nx * push * shareB;
                s_pushY[b] -= pair.ny * push * shareB;
            }
        }
    }

    for (int32 i = 0; i < s_nPeds; i++)
    {
        s_apPeds[i]->m_vecMoveSpeed.x = s_speedX[i] + s_pushX[i];
        s_apPeds[i]->m_vecMoveSpeed.y = s_speedY[i] + s_pushY[i];
    }
}

void CCollisionCrowd::End()
{
    for (int32 i = 0; i < s_nPeds; i++)
    {
        if (s_apPeds[i]->GetHasHitWall())
        {
            int32 index = CPools::GetPedPool().GetJustIndex(s_apPeds[i]);
            s_apWallPeds[index] = s_apPeds[i];
            s_anWallTime[index] = CTimer::GetTimeInMilliseconds();
        }

        // what a wall left of the push is taken back
        float push = CMaths::Sqrt(s_pushX[i] * s_pushX[i] + s_pushY[i] * s_pushY[i]);
        if (push < 0.00001f)
            continue;
        float nx = s_pushX[i] / push, ny = s_pushY[i] / push;
        CVector& vecSpeed = s_apPeds[i]->m_vecMoveSpeed;
        float left = CMaths::Min(vecSpeed.x * nx + vecSpeed.y * ny, push);
        if (left > 0.0f)
        {
            vecSpeed.x -= nx * left;
            vecSpeed.y -= ny * left;
        }
    }
    s_nPeds = 0;
    memset(s_abIn, 0, sizeof(s_abIn));
}

bool CCollisionCrowd::IsIn(CPhysical* pPhysical)
{
    return s_nPeds > 0 && pPhysical->GetIsTypePed() && s_abIn[CPools::GetPedPool().GetJustIndex((CPed*)pPhysical)];
}
