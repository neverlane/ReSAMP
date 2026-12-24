#pragma once

#include "../../Core/_types.h"
#include "../AESoundManager.h"

#define AUDIO_EVENT_VOLUMES_SIZE 45401

class CAESound;
class CEntity;

class CAEAudioEntity
{
public:
    static signed char* m_pAudioEventVolumes;

protected:
    CEntity* m_pGameEntity;
    CAESound ScratchSound;

public:
    CAEAudioEntity() {}
    ~CAEAudioEntity() {}
    virtual void UpdateParameters(CAESound* pSound, int16 PlayPosition);
};
