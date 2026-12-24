#pragma once

#include "AEDataStream.h"

class CAEStreamingDecoder
{
protected:
    CAEDataStream* m_pStream;

    CAEStreamingDecoder(CAEDataStream* dataStream);

public:
    virtual bool Initialise() = 0;
    virtual long FillBuffer(void*, unsigned long) = 0;
    virtual long GetStreamLengthMs() = 0;
    virtual long GetStreamPlayTimeMs() = 0;
    virtual void SetCursor(unsigned long) = 0;
    virtual long GetSampleRate() = 0;
    virtual ~CAEStreamingDecoder();
    virtual int GetStreamID() = 0;
    unsigned int GetDataSize();
};
