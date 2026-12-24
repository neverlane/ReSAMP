#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"
#include "AudioCollisionTypes.h"

class CAESound;
class CEntity;
class CPhysical;
class CVector;

enum eCollisionSoundStatus
{
    COLLISION_SOUND_INACTIVE,
    COLLISION_SOUND_ONE_SHOT,
    COLLISION_SOUND_LOOPING,
};

typedef struct
{
    CEntity* pEntityA;
    CEntity* pEntityB;
    CAESound* pSound;
    uint32 LoopStopTimeMs;
    int8 SoundStatus;
    uint8 SurfaceA;
    uint8 SurfaceB;
} tCollisionSound;

class CAECollisionAudioEntity : public CAEAudioEntity
{
    short m_CollisionSoundIDHistory[AE_SURFACE_TYPE_LAST];
    short m_nLastBulletHitSoundID;
    int m_nActiveCollisionSounds;
    tCollisionSound m_CollisionSoundList[300];

public:
    CAECollisionAudioEntity() {}
    ~CAECollisionAudioEntity() {}
    void Initialise();
    void InitialisePostLoading();
    void ReportCollision(CEntity* pEntityA, CEntity* pEntityB, uint8 SurfaceA, uint8 SurfaceB, CVector& vPosition, CVector* pvNormal, float fImpulseMagnitude, float fRelVelSqr,
                         bool bForceOneShot, bool bForceLooping);
    void ReportBulletHit(CEntity* pHitEntity, uint8 HitSurface, CVector& vPosition, float fAngleOfIncidence);
    void ReportObjectDestruction(CEntity* pEntity);
    void ReportGlassCollisionEvent(tAudioEvent AudioEvent, CVector& vPosition, uint32 PlayDelayMs);
    void ReportWaterSplash(CPhysical* pPhysical, float fForcedVolumeOffsetdB, bool bForceSplash);
    void ReportWaterSplash(CVector vPosition, float fForcedVolumeOffsetdB);
    void Service();
    void Reset();
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    static float GetSurfaceHardnessVolumeOffset(uint8 Surface);

private:
    void PlayOneShotCollisionSound(CEntity* pEntityA, CEntity* pEntityB, uint8 SurfaceA, uint8 SurfaceB, float fImpulseMagnitude, CVector& vPosition);
    void PlayLoopingCollisionSound(CEntity* pEntityA, CEntity* pEntityB, uint8 SurfaceA, uint8 SurfaceB, float fImpulseMagnitude, CVector& vPosition, bool bForceLooping);
    void PlayBulletHitCollisionSound(uint8 HitSurface, CVector& vPosition, float fAngleOfIncidence);
    void UpdateLoopingCollisionSound(CAESound* pSound, CEntity* pEntityA, CEntity* pEntityB, uint8 SurfaceA, uint8 SurfaceB, float fImpulseMagnitude, CVector& vPosition,
                                     bool bForceLooping);
    int8 GetCollisionSoundStatus(CEntity* pEntityA, CEntity* pEntityB, uint8 SurfaceA, uint8 SurfaceB, int* pCollisionIndex);
    short ChooseCollisionSoundID(uint8 Surface);
    void AddCollisionSoundIDToHistory(uint8 Surface, short SoundID);
    void AddCollisionSoundToList(CEntity* pEntityA, CEntity* pEntityB, uint8 SurfaceA, uint8 SurfaceB, CAESound* pSound, int SoundStatus);
};
