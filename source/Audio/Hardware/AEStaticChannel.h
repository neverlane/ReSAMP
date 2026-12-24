#pragma once

#include "../../Core/_types.h"
#include "AEAudioChannel.h"

class CAEStaticChannel : public CAEAudioChannel
{
    bool m_bNeedFade;
    bool m_bShouldPlay;
    bool m_bHardwareMixing;

public:
    CAEStaticChannel(uint16 channelID, bool bHardwareMixing, uint32 frequency, uint16 bitsPerSample);
    virtual ~CAEStaticChannel();
    bool SetAudioData(void* buffer, uint32 numBytes, uint16 SoundID, int16 BankSlotID, int16 loopStartOffset, uint32 SampleRate);
    virtual void Service();
    virtual bool IsSoundPlaying();
    virtual long int GetPlayTime();
    virtual long int GetLength();
    virtual void Play(int16 StartOffsetMs, int8 SoundFlags, float freqFac);
    virtual void SynchPlayback();
    virtual void Stop();
};
