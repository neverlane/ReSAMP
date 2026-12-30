// the user tracks' mp3, flac and wav decoder, through dr_libs (third-party/audio_impl.c), in place of the original's
// QuickTime, Windows Media and wave decoders. Ogg Vorbis tracks keep CAEVorbisDecoder
#pragma once

#include "../../Core/_types.h"
#include "AEStreamingDecoder.h"

#include <vector>

class CAEDataStream;

class CAEUserTrackDecoder : public CAEStreamingDecoder
{
public:
    enum eFormat
    {
        FORMAT_MP3,
        FORMAT_FLAC,
        FORMAT_WAV,
    };

private:
    eFormat m_Format;
    bool m_bInitialised;
    void* m_pDecoder;            // the format's drmp3, drflac or drwav
    uint32 m_nChannels;
    uint32 m_nSampleRate;
    uint64 m_nTotalFrames;
    uint64 m_nCurrentFrame;
    std::vector<int16> m_Samples;

    uint64 ReadFrames(int16* pFrames, uint64 numFrames);
    bool SeekToFrame(uint64 frame);

public:
    CAEUserTrackDecoder(CAEDataStream* dataStream, eFormat format);
    virtual ~CAEUserTrackDecoder();
    virtual bool Initialise();
    virtual long FillBuffer(void* pBuffer, unsigned long size);            // 16-bit stereo, as the streaming channel plays it
    virtual long GetStreamLengthMs();
    virtual long GetStreamPlayTimeMs();
    virtual void SetCursor(unsigned long ms);
    virtual long GetSampleRate();
    virtual int GetStreamID();
};
