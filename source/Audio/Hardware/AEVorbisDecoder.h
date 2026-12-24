// the Ogg Vorbis decoder (AEVorbisDecoder.cpp), for the radio's streams and the user's tracks
#pragma once

// libvorbisfile 1.3.7 (third-party/vorbis.vcxproj): ov_callbacks, OggVorbis_File, vorbis_info
// and the ov_ functions
#include "AEStreamingDecoder.h"

#include <vorbis/vorbisfile.h>

class CAEDataStream;

class CAEVorbisDecoder : public CAEStreamingDecoder
{
    ov_callbacks m_Callbacks;
    OggVorbis_File* m_pOggFile;
    bool m_bInitialised;
    bool m_bCheckLength; // a stream shorter than 7 seconds doesn't initialise
    CAEDataStream* m_pDataStream;
    vorbis_info* m_pInfo;

public:
    CAEVorbisDecoder(CAEDataStream* dataStream, bool bStream);
    virtual bool Initialise();
    virtual long FillBuffer(void*, unsigned long);
    virtual long GetStreamLengthMs();
    virtual long GetStreamPlayTimeMs();
    virtual void SetCursor(unsigned long);
    virtual long GetSampleRate();
    virtual ~CAEVorbisDecoder();
    virtual int GetStreamID();
};
