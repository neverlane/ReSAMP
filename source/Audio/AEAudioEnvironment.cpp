#include "AEAudioEnvironment.h"

#include "../Collision/ColPoint.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Vector.h"
#include "../Core/Timer.h"
#include "../GUI/Menu/ExtraSettings.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Placeable.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "Hardware/AEAudioUtility.h"

#include <tracy/Tracy.hpp>

static const float AE_COS_CONE_ANGLE = 0.707f;
static const float AE_COS_REAR_CONE_ANGLE = -0.707f;
static const float AE_MAX_DIRNL_MIKE_ATTN = -6.0f;
static const float AE_BOOM_MIKE_LENGTH = 0.5f;
static const float AE_MIN_MIKE_DIST_TO_PLAYER = 0.5f;
static const float AE_1ST_PERSON_PULLBACK_DIST = 2.0f;

float CAEAudioEnvironment::GetDopplerRelativeFrequency(float fOldDistance, float fNewDistance, uint32 TimeOldDistanceUpdated, uint32 TimeNewDistanceUpdated, float fDopplerScale)
{
    float fDistanceChange;
    float fRelativeVelocityMpS;
    float fAbsRelativeVelocityMpS;
    uint32 TimeStep;

    fDistanceChange = fNewDistance - fOldDistance;

    if (TheCamera.Get_Just_Switched_Status() || fDopplerScale == 0.0f || fDistanceChange == 0.0f || TimeNewDistanceUpdated <= TimeOldDistanceUpdated)
        return 1.0f;

    TimeStep = TimeNewDistanceUpdated - TimeOldDistanceUpdated;

    fRelativeVelocityMpS = fDistanceChange * 1000.0 / (float)TimeStep * fDopplerScale;

    fAbsRelativeVelocityMpS = CMaths::Abs(fRelativeVelocityMpS);
    if (fAbsRelativeVelocityMpS >= 340.0f)
        return 1.0f;

    if (fRelativeVelocityMpS >= 0.0f)
    {
        fRelativeVelocityMpS = MIN(35.0f, fRelativeVelocityMpS);
        return 340.0f / (fRelativeVelocityMpS + 340.0f);
    }
    else
    {
        fRelativeVelocityMpS = MAX(-35.0f, fRelativeVelocityMpS);
        return 340.0f / (fRelativeVelocityMpS + 340.0f);
    }
}

void CAEAudioEnvironment::GetPositionRelativeToCamera(CVector* pRelativePosition, CVector* pOriginalPosition)
{
    CMatrix CameraMatrix;
    CVector TranslatedPosition;
    CVector CamToPlayer;
    CVector MikePosition;
    float fDistToPlayer;
    float fBoomMikeLength;

    if (pOriginalPosition)
    {
        switch (TheCamera.Cams[TheCamera.ActiveCam].Mode)
        {
            case CCam::MODE_SNIPER:
            case CCam::MODE_ROCKETLAUNCHER:
            case CCam::MODE_1STPERSON:
                CameraMatrix = TheCamera.GetMatrix();
                MikePosition = TheCamera.GetPosition() - AE_1ST_PERSON_PULLBACK_DIST * CameraMatrix.GetForward();

                TranslatedPosition = *pOriginalPosition - MikePosition;

                pRelativePosition->x = -DotProduct(TranslatedPosition, CameraMatrix.GetRight());
                pRelativePosition->y = DotProduct(TranslatedPosition, CameraMatrix.GetForward());
                pRelativePosition->z = DotProduct(TranslatedPosition, CameraMatrix.GetUp());
                break;

            default:
                CPlayerPed* pPlayer = FindPlayerPed();
                if (!pPlayer)
                {
                    fDistToPlayer = AE_MIN_MIKE_DIST_TO_PLAYER;
                }
                else
                {
                    CamToPlayer = pPlayer->GetPosition() - TheCamera.GetPosition();
                    fDistToPlayer = CamToPlayer.Magnitude();
                }

                fBoomMikeLength = MAX(0.0f, MIN(fDistToPlayer - AE_MIN_MIKE_DIST_TO_PLAYER, AE_BOOM_MIKE_LENGTH));
                CameraMatrix = TheCamera.GetMatrix();
                MikePosition = TheCamera.GetPosition() + fBoomMikeLength * CameraMatrix.GetForward();

                TranslatedPosition = *pOriginalPosition - MikePosition;

                pRelativePosition->x = -DotProduct(TranslatedPosition, CameraMatrix.GetRight());
                pRelativePosition->y = DotProduct(TranslatedPosition, CameraMatrix.GetForward());
                pRelativePosition->z = DotProduct(TranslatedPosition, CameraMatrix.GetUp());
                break;
        }
    }
}

void CAEAudioEnvironment::GetPositionRelativeToCamera(CVector* pRelativePosition, CPlaceable* pPlaceableObject)
{
    GetPositionRelativeToCamera(pRelativePosition, &pPlaceableObject->GetPosition());
}

static float gAudioFreeSpacePathLoss[1280] = {
    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,
    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,
    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    0.0f,    -0.38f,  -0.76f,  -1.13f,  -1.49f,  -1.86f,  -2.21f,  -2.56f,
    -2.91f,  -3.25f,  -3.58f,  -3.91f,  -4.24f,  -4.56f,  -4.88f,  -5.2f,   -5.51f,  -5.82f,  -6.12f,  -6.42f,  -6.72f,  -7.01f,  -7.3f,   -7.59f,  -7.87f,  -8.15f,  -8.43f,
    -8.71f,  -8.98f,  -9.25f,  -9.51f,  -9.78f,  -10.04f, -10.3f,  -10.55f, -10.81f, -11.06f, -11.31f, -11.55f, -11.8f,  -12.04f, -12.28f, -12.52f, -12.75f, -12.99f, -13.22f,
    -13.45f, -13.68f, -13.9f,  -14.13f, -14.35f, -14.57f, -14.79f, -15.01f, -15.22f, -15.44f, -15.65f, -15.86f, -16.07f, -16.27f, -16.48f, -16.68f, -16.89f, -17.09f, -17.29f,
    -17.49f, -17.68f, -17.88f, -18.07f, -18.27f, -18.46f, -18.65f, -18.84f, -19.02f, -19.21f, -19.39f, -19.58f, -19.76f, -19.94f, -20.12f, -20.3f,  -20.48f, -20.66f, -20.83f,
    -21.01f, -21.18f, -21.36f, -21.53f, -21.7f,  -21.87f, -22.04f, -22.2f,  -22.37f, -22.54f, -22.7f,  -22.86f, -23.03f, -23.19f, -23.35f, -23.51f, -23.67f, -23.83f, -23.99f,
    -24.14f, -24.3f,  -24.45f, -24.61f, -24.76f, -24.91f, -25.07f, -25.22f, -25.37f, -25.52f, -25.66f, -25.81f, -25.96f, -26.11f, -26.25f, -26.4f,  -26.54f, -26.68f, -26.83f,
    -26.97f, -27.11f, -27.25f, -27.39f, -27.53f, -27.67f, -27.81f, -27.95f, -28.08f, -28.22f, -28.35f, -28.49f, -28.62f, -28.76f, -28.89f, -29.02f, -29.16f, -29.29f, -29.42f,
    -29.55f, -29.68f, -29.81f, -29.94f, -30.06f, -30.19f, -30.32f, -30.44f, -30.57f, -30.7f,  -30.82f, -30.94f, -31.07f, -31.19f, -31.31f, -31.44f, -31.56f, -31.68f, -31.8f,
    -31.92f, -32.04f, -32.16f, -32.28f, -32.4f,  -32.52f, -32.63f, -32.75f, -32.87f, -32.98f, -33.1f,  -33.21f, -33.33f, -33.44f, -33.56f, -33.67f, -33.78f, -33.9f,  -34.01f,
    -34.12f, -34.23f, -34.34f, -34.45f, -34.56f, -34.67f, -34.78f, -34.89f, -35.0f,  -35.11f, -35.22f, -35.33f, -35.43f, -35.54f, -35.65f, -35.75f, -35.86f, -35.96f, -36.07f,
    -36.17f, -36.28f, -36.38f, -36.49f, -36.59f, -36.69f, -36.79f, -36.9f,  -37.0f,  -37.1f,  -37.2f,  -37.3f,  -37.4f,  -37.5f,  -37.6f,  -37.7f,  -37.8f,  -37.9f,  -38.0f,
    -38.1f,  -38.2f,  -38.29f, -38.39f, -38.49f, -38.58f, -38.68f, -38.78f, -38.87f, -38.97f, -39.06f, -39.16f, -39.25f, -39.35f, -39.44f, -39.54f, -39.63f, -39.72f, -39.82f,
    -39.91f, -40.0f,  -40.09f, -40.19f, -40.28f, -40.37f, -40.46f, -40.55f, -40.64f, -40.73f, -40.82f, -40.91f, -41.0f,  -41.09f, -41.18f, -41.27f, -41.36f, -41.45f, -41.53f,
    -41.62f, -41.71f, -41.8f,  -41.89f, -41.97f, -42.06f, -42.15f, -42.23f, -42.32f, -42.4f,  -42.49f, -42.57f, -42.66f, -42.74f, -42.83f, -42.91f, -43.0f,  -43.08f, -43.16f,
    -43.25f, -43.33f, -43.41f, -43.5f,  -43.58f, -43.66f, -43.74f, -43.83f, -43.91f, -43.99f, -44.07f, -44.15f, -44.23f, -44.31f, -44.39f, -44.48f, -44.56f, -44.64f, -44.72f,
    -44.79f, -44.87f, -44.95f, -45.03f, -45.11f, -45.19f, -45.27f, -45.35f, -45.42f, -45.5f,  -45.58f, -45.66f, -45.73f, -45.81f, -45.89f, -45.97f, -46.04f, -46.12f, -46.19f,
    -46.27f, -46.35f, -46.42f, -46.5f,  -46.57f, -46.65f, -46.72f, -46.8f,  -46.87f, -46.95f, -47.02f, -47.09f, -47.17f, -47.24f, -47.32f, -47.39f, -47.46f, -47.54f, -47.61f,
    -47.68f, -47.75f, -47.83f, -47.9f,  -47.97f, -48.04f, -48.11f, -48.19f, -48.26f, -48.33f, -48.4f,  -48.47f, -48.54f, -48.61f, -48.68f, -48.75f, -48.82f, -48.89f, -48.96f,
    -49.03f, -49.1f,  -49.17f, -49.24f, -49.31f, -49.38f, -49.45f, -49.52f, -49.59f, -49.66f, -49.72f, -49.79f, -49.86f, -49.93f, -50.0f,  -50.06f, -50.13f, -50.2f,  -50.27f,
    -50.33f, -50.4f,  -50.47f, -50.53f, -50.6f,  -50.67f, -50.73f, -50.8f,  -50.87f, -50.93f, -51.0f,  -51.06f, -51.13f, -51.19f, -51.26f, -51.32f, -51.39f, -51.45f, -51.52f,
    -51.58f, -51.65f, -51.71f, -51.78f, -51.84f, -51.9f,  -51.97f, -52.03f, -52.1f,  -52.16f, -52.22f, -52.29f, -52.35f, -52.41f, -52.47f, -52.54f, -52.6f,  -52.66f, -52.72f,
    -52.79f, -52.85f, -52.91f, -52.97f, -53.04f, -53.1f,  -53.16f, -53.22f, -53.28f, -53.34f, -53.4f,  -53.47f, -53.53f, -53.59f, -53.65f, -53.71f, -53.77f, -53.83f, -53.89f,
    -53.95f, -54.01f, -54.07f, -54.13f, -54.19f, -54.25f, -54.31f, -54.37f, -54.43f, -54.49f, -54.55f, -54.6f,  -54.66f, -54.72f, -54.78f, -54.84f, -54.9f,  -54.96f, -55.01f,
    -55.07f, -55.13f, -55.19f, -55.25f, -55.3f,  -55.36f, -55.42f, -55.48f, -55.53f, -55.59f, -55.65f, -55.71f, -55.76f, -55.82f, -55.88f, -55.93f, -55.99f, -56.05f, -56.1f,
    -56.16f, -56.22f, -56.27f, -56.33f, -56.38f, -56.44f, -56.5f,  -56.55f, -56.61f, -56.66f, -56.72f, -56.77f, -56.83f, -56.88f, -56.94f, -56.99f, -57.05f, -57.1f,  -57.16f,
    -57.21f, -57.27f, -57.32f, -57.38f, -57.43f, -57.48f, -57.54f, -57.59f, -57.65f, -57.7f,  -57.75f, -57.81f, -57.86f, -57.91f, -57.97f, -58.02f, -58.07f, -58.13f, -58.18f,
    -58.23f, -58.29f, -58.34f, -58.39f, -58.45f, -58.5f,  -58.55f, -58.6f,  -58.66f, -58.71f, -58.76f, -58.81f, -58.86f, -58.92f, -58.97f, -59.02f, -59.07f, -59.12f, -59.17f,
    -59.23f, -59.28f, -59.33f, -59.38f, -59.43f, -59.48f, -59.53f, -59.58f, -59.63f, -59.69f, -59.74f, -59.79f, -59.84f, -59.89f, -59.94f, -59.99f, -60.04f, -60.09f, -60.14f,
    -60.19f, -60.24f, -60.29f, -60.34f, -60.39f, -60.44f, -60.49f, -60.54f, -60.59f, -60.64f, -60.69f, -60.74f, -60.78f, -60.83f, -60.88f, -60.93f, -60.98f, -61.03f, -61.08f,
    -61.13f, -61.18f, -61.22f, -61.27f, -61.32f, -61.37f, -61.42f, -61.47f, -61.51f, -61.56f, -61.61f, -61.66f, -61.71f, -61.75f, -61.8f,  -61.85f, -61.9f,  -61.94f, -61.99f,
    -62.04f, -62.09f, -62.13f, -62.18f, -62.23f, -62.28f, -62.32f, -62.37f, -62.42f, -62.46f, -62.51f, -62.56f, -62.6f,  -62.65f, -62.7f,  -62.74f, -62.79f, -62.84f, -62.88f,
    -62.93f, -62.97f, -63.02f, -63.07f, -63.11f, -63.16f, -63.2f,  -63.25f, -63.3f,  -63.34f, -63.39f, -63.43f, -63.48f, -63.52f, -63.57f, -63.61f, -63.66f, -63.71f, -63.75f,
    -63.8f,  -63.84f, -63.89f, -63.93f, -63.98f, -64.02f, -64.06f, -64.11f, -64.15f, -64.2f,  -64.24f, -64.29f, -64.33f, -64.38f, -64.42f, -64.46f, -64.51f, -64.55f, -64.6f,
    -64.64f, -64.69f, -64.73f, -64.77f, -64.82f, -64.86f, -64.9f,  -64.95f, -64.99f, -65.03f, -65.08f, -65.12f, -65.17f, -65.21f, -65.25f, -65.29f, -65.34f, -65.38f, -65.42f,
    -65.47f, -65.51f, -65.55f, -65.6f,  -65.64f, -65.68f, -65.72f, -65.77f, -65.81f, -65.85f, -65.89f, -65.94f, -65.98f, -66.02f, -66.06f, -66.11f, -66.15f, -66.19f, -66.23f,
    -66.27f, -66.32f, -66.36f, -66.4f,  -66.44f, -66.48f, -66.52f, -66.57f, -66.61f, -66.65f, -66.69f, -66.73f, -66.77f, -66.82f, -66.86f, -66.9f,  -66.94f, -66.98f, -67.02f,
    -67.06f, -67.1f,  -67.14f, -67.19f, -67.23f, -67.27f, -67.31f, -67.35f, -67.39f, -67.43f, -67.47f, -67.51f, -67.55f, -67.59f, -67.63f, -67.67f, -67.71f, -67.75f, -67.79f,
    -67.83f, -67.87f, -67.91f, -67.95f, -67.99f, -68.03f, -68.07f, -68.11f, -68.15f, -68.19f, -68.23f, -68.27f, -68.31f, -68.35f, -68.39f, -68.43f, -68.47f, -68.51f, -68.55f,
    -68.59f, -68.63f, -68.67f, -68.71f, -68.75f, -68.79f, -68.82f, -68.86f, -68.9f,  -68.94f, -68.98f, -69.02f, -69.06f, -69.1f,  -69.14f, -69.17f, -69.21f, -69.25f, -69.29f,
    -69.33f, -69.37f, -69.41f, -69.44f, -69.48f, -69.52f, -69.56f, -69.6f,  -69.64f, -69.67f, -69.71f, -69.75f, -69.79f, -69.83f, -69.86f, -69.9f,  -69.94f, -69.98f, -70.01f,
    -70.05f, -70.09f, -70.13f, -70.17f, -70.2f,  -70.24f, -70.28f, -70.32f, -70.35f, -70.39f, -70.43f, -70.47f, -70.5f,  -70.54f, -70.58f, -70.61f, -70.65f, -70.69f, -70.73f,
    -70.76f, -70.8f,  -70.84f, -70.87f, -70.91f, -70.95f, -70.98f, -71.02f, -71.06f, -71.09f, -71.13f, -71.17f, -71.2f,  -71.24f, -71.28f, -71.31f, -71.35f, -71.39f, -71.42f,
    -71.46f, -71.49f, -71.53f, -71.57f, -71.6f,  -71.64f, -71.68f, -71.71f, -71.75f, -71.78f, -71.82f, -71.86f, -71.89f, -71.93f, -71.96f, -72.0f,  -72.03f, -72.07f, -72.11f,
    -72.14f, -72.18f, -72.21f, -72.25f, -72.28f, -72.32f, -72.35f, -72.39f, -72.42f, -72.46f, -72.5f,  -72.53f, -72.57f, -72.6f,  -72.64f, -72.67f, -72.71f, -72.74f, -72.78f,
    -72.81f, -72.85f, -72.88f, -72.92f, -72.95f, -72.99f, -73.02f, -73.05f, -73.09f, -73.12f, -73.16f, -73.19f, -73.23f, -73.26f, -73.3f,  -73.33f, -73.37f, -73.4f,  -73.43f,
    -73.47f, -73.5f,  -73.54f, -73.57f, -73.61f, -73.64f, -73.67f, -73.71f, -73.74f, -73.78f, -73.81f, -73.84f, -73.88f, -73.91f, -73.95f, -73.98f, -74.01f, -74.05f, -74.08f,
    -74.11f, -74.15f, -74.18f, -74.22f, -74.25f, -74.28f, -74.32f, -74.35f, -74.38f, -74.42f, -74.45f, -74.48f, -74.52f, -74.55f, -74.58f, -74.62f, -74.65f, -74.68f, -74.72f,
    -74.75f, -74.78f, -74.82f, -74.85f, -74.88f, -74.91f, -74.95f, -74.98f, -75.01f, -75.05f, -75.08f, -75.11f, -75.14f, -75.18f, -75.21f, -75.24f, -75.28f, -75.31f, -75.34f,
    -75.37f, -75.41f, -75.44f, -75.47f, -75.5f,  -75.54f, -75.57f, -75.6f,  -75.63f, -75.67f, -75.7f,  -75.73f, -75.76f, -75.79f, -75.83f, -75.86f, -75.89f, -75.92f, -75.95f,
    -75.99f, -76.02f, -76.05f, -76.08f, -76.11f, -76.15f, -76.18f, -76.21f, -76.24f, -76.27f, -76.31f, -76.34f, -76.37f, -76.4f,  -76.43f, -76.46f, -76.5f,  -76.53f, -76.56f,
    -76.59f, -76.62f, -76.65f, -76.68f, -76.72f, -76.75f, -76.78f, -76.81f, -76.84f, -76.87f, -76.9f,  -76.93f, -76.97f, -77.0f,  -77.03f, -77.06f, -77.09f, -77.12f, -77.15f,
    -77.18f, -77.21f, -77.24f, -77.28f, -77.31f, -77.34f, -77.37f, -77.4f,  -77.43f, -77.46f, -77.49f, -77.52f, -77.55f, -77.58f, -77.61f, -77.64f, -77.68f, -77.71f, -77.74f,
    -77.77f, -77.8f,  -77.83f, -77.86f, -77.89f, -77.92f, -77.95f, -77.98f, -78.01f, -78.04f, -78.07f, -78.1f,  -78.13f, -78.16f, -78.19f, -78.22f, -78.25f, -78.28f, -78.31f,
    -78.34f, -78.37f, -78.4f,  -78.43f, -78.46f, -78.49f, -78.52f, -78.55f, -78.58f, -78.61f, -78.64f, -78.67f, -78.7f,  -78.73f, -78.76f, -78.79f, -78.82f, -78.85f, -78.88f,
    -78.91f, -78.94f, -78.97f, -79.0f,  -79.03f, -79.05f, -79.08f, -79.11f, -79.14f, -79.17f, -79.2f,  -79.23f, -79.26f, -79.29f, -79.32f, -79.35f, -79.38f, -79.41f, -79.44f,
    -79.46f, -79.49f, -79.52f, -79.55f, -79.58f, -79.61f, -79.64f, -79.67f, -79.7f,  -79.73f, -79.75f, -79.78f, -79.81f, -79.84f, -79.87f, -79.9f,  -79.93f, -79.96f, -79.98f,
    -80.01f, -80.04f, -80.07f, -80.1f,  -80.13f, -80.16f, -80.18f, -80.21f, -80.24f, -80.27f, -80.3f,  -80.33f, -80.36f, -80.38f, -80.41f, -80.44f, -80.47f, -80.5f,  -80.53f,
    -80.55f, -80.58f, -80.61f, -80.64f, -80.67f, -80.7f,  -80.72f, -80.75f, -80.78f, -80.81f, -80.84f, -80.86f, -80.89f, -80.92f, -80.95f, -80.98f, -81.0f,  -81.03f, -81.06f,
    -81.09f, -81.12f, -81.14f, -81.17f, -81.2f,  -81.23f, -81.25f, -81.28f, -81.31f, -81.34f, -81.36f, -81.39f, -81.42f, -81.45f, -81.48f, -81.5f,  -81.53f, -81.56f, -81.59f,
    -81.61f, -81.64f, -81.67f, -81.7f,  -81.72f, -81.75f, -81.78f, -81.8f,  -81.83f, -81.86f, -81.89f, -81.91f, -81.94f, -81.97f, -82.0f,  -82.02f, -82.05f, -82.08f, -82.1f,
    -82.13f, -82.16f, -82.19f, -82.21f, -82.24f, -82.27f, -82.29f, -82.32f, -82.35f, -82.37f, -82.4f,  -82.43f, -82.45f, -82.48f, -82.51f, -82.54f, -82.56f, -82.59f, -82.62f,
    -82.64f, -82.67f, -82.7f,  -82.72f, -82.75f, -82.78f, -82.8f,  -82.83f, -82.86f, -82.88f, -82.91f, -82.93f, -82.96f, -82.99f, -83.01f, -83.04f, -83.07f, -83.09f, -83.12f,
    -83.15f, -83.17f, -83.2f,  -83.23f, -83.25f, -83.28f, -83.3f,  -83.33f, -83.36f, -83.38f, -83.41f, -83.44f, -83.46f, -83.49f, -83.51f, -83.54f, -83.57f, -83.59f, -83.62f,
    -83.64f, -83.67f, -83.7f,  -83.72f, -83.75f, -83.77f, -83.8f,  -83.83f, -83.85f, -83.88f, -83.9f,  -83.93f, -83.95f, -83.98f, -84.01f, -84.03f, -84.06f, -84.08f, -84.11f,
    -84.13f, -84.16f, -84.19f, -84.21f, -84.24f, -84.26f, -84.29f,
};

float CAEAudioEnvironment::GetDistanceAttenuation(float fDistance)
{
    float fAttenuation;

    if (fDistance >= 128.0f)
        fAttenuation = AE_VOLUME_SILENT;
    else
        fAttenuation = gAudioFreeSpacePathLoss[(int32)CMaths::Floor(fDistance * 10.0f)];

    return fAttenuation;
}

float CAEAudioEnvironment::GetDirectionalMikeAttenuation(const CVector& RelativePosition)
{
    CVector vFront(0.0f, 1.0f, 0.0f);
    float fCosAngle;
    float fTranslatedRatio;
    CVector RelativePositionNormalised;

    RelativePositionNormalised = RelativePosition;
    RelativePositionNormalised.Normalise();
    fCosAngle = DotProduct(RelativePositionNormalised, vFront);

    if (AE_COS_CONE_ANGLE == -1.0f)
        return 0.0f;

    if (fCosAngle >= AE_COS_CONE_ANGLE)
        return 0.0f;

    if (fCosAngle <= AE_COS_REAR_CONE_ANGLE)
        return AE_MAX_DIRNL_MIKE_ATTN;

    fTranslatedRatio = (AE_COS_CONE_ANGLE - fCosAngle) / (AE_COS_CONE_ANGLE - AE_COS_REAR_CONE_ANGLE);

    return fTranslatedRatio * AE_MAX_DIRNL_MIKE_ATTN;
}

#define REVERB_RAYS 24
#define REVERB_RAYS_A_FRAME 4
// the rays go round in this long, as REVERB_RAYS_A_FRAME did at 60 fps
#define REVERB_SWEEP_TIME 0.1f
#define REVERB_RAY_LENGTH 60.0f
#define SPEED_OF_SOUND 343.0f
// a wall farther than this sends back an echo heard apart from the sound, 70 ms after it
#define ECHO_MIN_DISTANCE 12.0f
#define ECHO_GAIN 0.3f
// the echo effect's longest delays
#define ECHO_MAX_DELAY 0.207f
#define ECHO_MAX_LR_DELAY 0.404f

tAEReverb CAEAudioEnvironment::ms_Reverb = {0.0f, 1.49f, 0.83f, 0.05f, 0.007f, 0.011f, 1.0f, 0.0f, 0.1f, 0.1f};

// by ray: how far it hit, -1 for nothing, and that surface's absorption and high frequencies' decay
static float s_aRayDistances[REVERB_RAYS];
static float s_aRayAbsorptions[REVERB_RAYS];
static float s_aRayDecayHFs[REVERB_RAYS];
static int32 s_nNextRay;
static float s_fRaysDue;

// a fibonacci sphere's
static CVector GetRayDirection(int32 ray)
{
    float z = 1.0f - (ray + 0.5f) * 2.0f / REVERB_RAYS;
    float r = CMaths::Sqrt(1.0f - z * z);
    float angle = ray * 2.39996323f;
    return CVector(r * CMaths::Cos(angle), r * CMaths::Sin(angle), z);
}

static void Ease(float& value, float target)
{
    value += (target - value) * 0.4f;
}

bool CAEAudioEnvironment::ProbeReverb()
{
    ZoneScopedN("CAEAudioEnvironment::ProbeReverb");

    // optimisation: by the time, a high frame rate doesn't go round sooner
    s_fRaysDue = CMaths::Min(s_fRaysDue + CTimer::GetTimeStepInSecondsNonClipped() * (REVERB_RAYS / REVERB_SWEEP_TIME), (float)REVERB_RAYS_A_FRAME);
    int32 numRays = (int32)s_fRaysDue;
    s_fRaysDue -= numRays;

    CVector origin = TheCamera.GetPosition();
    for (int32 i = 0; i < numRays && s_nNextRay < REVERB_RAYS; i++)
    {
        int32 ray = s_nNextRay++;
        CColPoint colPoint;
        CEntity* pEntity = nullptr;
        s_aRayDistances[ray] = -1.0f;
        if (!CWorld::ProcessLineOfSight(origin, origin + GetRayDirection(ray) * REVERB_RAY_LENGTH, colPoint, pEntity, true, false, false, true, false, true, false, false))
            continue;

        uint32 surface = colPoint.GetSurfaceTypeB();
        s_aRayDistances[ray] = (colPoint.GetPosition() - origin).Magnitude();
        // sabine's absorption coefficients
        if (g_surfaceInfos.IsAudioGrass(surface) || g_surfaceInfos.IsAudioLongGrass(surface) || g_surfaceInfos.IsAudioSand(surface) || g_surfaceInfos.IsAudioGravel(surface))
        {
            s_aRayAbsorptions[ray] = 0.4f;
            s_aRayDecayHFs[ray] = 0.3f;
        }
        else if (g_surfaceInfos.IsAudioWood(surface))
        {
            s_aRayAbsorptions[ray] = 0.15f;
            s_aRayDecayHFs[ray] = 0.6f;
        }
        else
        {
            s_aRayAbsorptions[ray] = 0.08f;
            s_aRayDecayHFs[ray] = 0.85f;
        }
    }
    if (s_nNextRay < REVERB_RAYS)
        return false;
    s_nNextRay = 0;

    int32 hits = 0, sides = 0, sideHits = 0, farHits = 0;
    float distance = 0.0f, nearest = REVERB_RAY_LENGTH, absorption = 0.0f, decayHF = 0.0f, farDistance = 0.0f, farNearest = REVERB_RAY_LENGTH;
    for (int32 ray = 0; ray < REVERB_RAYS; ray++)
    {
        // walls and a ceiling enclose, the ground doesn't
        bool side = GetRayDirection(ray).z > -0.3f;
        sides += side;
        if (s_aRayDistances[ray] < 0.0f)
            continue;
        hits++;
        sideHits += side;
        distance += s_aRayDistances[ray];
        nearest = CMaths::Min(nearest, s_aRayDistances[ray]);
        absorption += s_aRayAbsorptions[ray];
        decayHF += s_aRayDecayHFs[ray];
        if (side && s_aRayDistances[ray] >= ECHO_MIN_DISTANCE)
        {
            farHits++;
            farDistance += s_aRayDistances[ray];
            farNearest = CMaths::Min(farNearest, s_aRayDistances[ray]);
        }
    }

    float enclosure = (float)sideHits / sides;
    float size = hits ? distance / hits : REVERB_RAY_LENGTH;
    // where no ray hit is open air, absorbing everything
    float meanAbsorption = (absorption + (REVERB_RAYS - hits)) / REVERB_RAYS;
    // sabine's rt60 = 0.161 V / (S a) for a cube twice the mean distance across
    Ease(ms_Reverb.fGain, 0.316f * enclosure * enclosure);
    Ease(ms_Reverb.fDecayTime, CMaths::Clamp(0.161f * 2.0f * size / (6.0f * meanAbsorption), 0.1f, 20.0f));
    Ease(ms_Reverb.fDecayHFRatio, hits ? decayHF / hits : 0.83f);
    Ease(ms_Reverb.fReflectionsGain, 0.05f + 0.6f * enclosure * CMaths::Min(1.0f, 3.0f / size));
    Ease(ms_Reverb.fReflectionsDelay, CMaths::Min(2.0f * nearest / SPEED_OF_SOUND, 0.3f));
    Ease(ms_Reverb.fLateReverbDelay, CMaths::Min(size / SPEED_OF_SOUND, 0.1f));
    Ease(ms_Reverb.fDensity, CMaths::Clamp(size / 20.0f, 0.1f, 1.0f));
    // a street's or a canyon's far walls, the nearest's echo first and the rest's spread after it
    Ease(ms_Reverb.fEchoGain, ECHO_GAIN * farHits / sides);
    if (farHits)
    {
        Ease(ms_Reverb.fEchoDelay, CMaths::Min(2.0f * farNearest / SPEED_OF_SOUND, ECHO_MAX_DELAY));
        Ease(ms_Reverb.fEchoLRDelay, CMaths::Min(2.0f * (farDistance / farHits - farNearest) / SPEED_OF_SOUND, ECHO_MAX_LR_DELAY));
    }
    return true;
}

// the settings the reverb was last set with
static bool s_bReverbOn, s_bEchoOn, s_bUnderwaterReverb;

void CAEAudioEnvironment::UpdateMixer()
{
    ZoneScopedN("CAEAudioEnvironment::UpdateMixer");

    AEAudioMixer.SetHrtf(CExtraSettings::Get(EXTRA_SETTING_HRTF) != 0);

    bool bReverb = CExtraSettings::Get(EXTRA_SETTING_REVERB) != 0;
    bool bEcho = CExtraSettings::Get(EXTRA_SETTING_ECHO) != 0;
    bool bUnderwater = CWeather::UnderWaterness >= 0.5f;
    if (bReverb && bUnderwater)
    {
        if (!s_bUnderwaterReverb)
            AEAudioMixer.SetUnderwaterReverb();
        s_bUnderwaterReverb = true;
    }
    else if (((bReverb || bEcho) && ProbeReverb()) || s_bUnderwaterReverb || bReverb != s_bReverbOn || bEcho != s_bEchoOn)
    {
        tAEReverb reverb = ms_Reverb;
        if (!bReverb)
            reverb.fGain = 0.0f;
        if (!bEcho || bUnderwater)
            reverb.fEchoGain = 0.0f;
        AEAudioMixer.SetReverb(reverb);
        s_bUnderwaterReverb = false;
    }
    s_bReverbOn = bReverb;
    s_bEchoOn = bEcho;
}
