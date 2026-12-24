// the user tracks' mp3, flac and wav decoder (AEUserTrackDecoder.h): dr_libs reading the track's data stream
#include "AEUserTrackDecoder.h"

#include "AEDataStream.h"

#define DR_FLAC_IMPLEMENTATION
#include <dr_flac.h>
#define DR_MP3_IMPLEMENTATION
#include <dr_mp3.h>
#define DR_WAV_IMPLEMENTATION
#include <dr_wav.h>
#include <tracy/Tracy.hpp>

#include <stdio.h>

// as CAEVorbisDecoder's: a shorter track doesn't initialise
#define MIN_STREAM_LENGTH_MS 7000

// the streaming channel's frequencies are 16-bit (CAEAudioChannel::SetFrequency)
#define MAX_SAMPLE_RATE 65535

// the data stream's callbacks, shared by the three libraries
static size_t StreamRead(void* pUserData, void* pBuffer, size_t numBytes)
{
    return ((CAEDataStream*)pUserData)->FillBuffer(pBuffer, numBytes);
}

// CAEDataStream::Seek takes an end-relative offset as a distance back from the end
static bool StreamSeek(void* pUserData, int offset, int whence)
{
    CAEDataStream* pStream = (CAEDataStream*)pUserData;

    if (whence == SEEK_END)
        return pStream->Seek(-offset, SEEK_END) >= 0;
    return pStream->Seek(offset, whence) >= 0;
}

static bool StreamTell(void* pUserData, int64* pCursor)
{
    *pCursor = ((CAEDataStream*)pUserData)->GetCurrentPosition();
    return true;
}

static int ToWhence(int origin, int set, int cur)
{
    if (origin == set)
        return SEEK_SET;
    if (origin == cur)
        return SEEK_CUR;
    return SEEK_END;
}

static drmp3_bool32 Mp3Seek(void* pUserData, int offset, drmp3_seek_origin origin)
{
    return StreamSeek(pUserData, offset, ToWhence(origin, DRMP3_SEEK_SET, DRMP3_SEEK_CUR));
}

static drmp3_bool32 Mp3Tell(void* pUserData, drmp3_int64* pCursor)
{
    return StreamTell(pUserData, pCursor);
}

static drflac_bool32 FlacSeek(void* pUserData, int offset, drflac_seek_origin origin)
{
    return StreamSeek(pUserData, offset, ToWhence(origin, DRFLAC_SEEK_SET, DRFLAC_SEEK_CUR));
}

static drflac_bool32 FlacTell(void* pUserData, drflac_int64* pCursor)
{
    return StreamTell(pUserData, pCursor);
}

static drwav_bool32 WavSeek(void* pUserData, int offset, drwav_seek_origin origin)
{
    return StreamSeek(pUserData, offset, ToWhence(origin, DRWAV_SEEK_SET, DRWAV_SEEK_CUR));
}

static drwav_bool32 WavTell(void* pUserData, drwav_int64* pCursor)
{
    return StreamTell(pUserData, pCursor);
}

CAEUserTrackDecoder::CAEUserTrackDecoder(CAEDataStream* dataStream, eFormat format) :
    CAEStreamingDecoder(dataStream), m_Format(format), m_bInitialised(false), m_pDecoder(NULL), m_nChannels(0), m_nSampleRate(0), m_nTotalFrames(0), m_nCurrentFrame(0)
{}

CAEUserTrackDecoder::~CAEUserTrackDecoder()
{
    if (!m_pDecoder)
        return;

    switch (m_Format)
    {
        case FORMAT_MP3:
            drmp3_uninit((drmp3*)m_pDecoder);
            delete (drmp3*)m_pDecoder;
            break;
        case FORMAT_FLAC:
            drflac_close((drflac*)m_pDecoder);
            break;
        case FORMAT_WAV:
            drwav_uninit((drwav*)m_pDecoder);
            delete (drwav*)m_pDecoder;
            break;
    }
    m_pDecoder = NULL;
}

bool CAEUserTrackDecoder::Initialise()
{
    ZoneScopedN("CAEUserTrackDecoder::Initialise");

    m_bInitialised = false;

    switch (m_Format)
    {
        case FORMAT_MP3:
        {
            drmp3* pMp3 = new drmp3;
            if (!drmp3_init(pMp3, StreamRead, Mp3Seek, Mp3Tell, NULL, m_pStream, NULL))
            {
                delete pMp3;
                return false;
            }
            m_pDecoder = pMp3;
            m_nChannels = pMp3->channels;
            m_nSampleRate = pMp3->sampleRate;
            // a scan of the whole file, which leaves the decoder at its start
            m_nTotalFrames = drmp3_get_pcm_frame_count(pMp3);
            break;
        }
        case FORMAT_FLAC:
        {
            drflac* pFlac = drflac_open(StreamRead, FlacSeek, FlacTell, m_pStream, NULL);
            if (!pFlac)
                return false;
            m_pDecoder = pFlac;
            m_nChannels = pFlac->channels;
            m_nSampleRate = pFlac->sampleRate;
            m_nTotalFrames = pFlac->totalPCMFrameCount;
            break;
        }
        case FORMAT_WAV:
        {
            drwav* pWav = new drwav;
            if (!drwav_init(pWav, StreamRead, WavSeek, WavTell, m_pStream, NULL))
            {
                delete pWav;
                return false;
            }
            m_pDecoder = pWav;
            m_nChannels = pWav->channels;
            m_nSampleRate = pWav->sampleRate;
            m_nTotalFrames = pWav->totalPCMFrameCount;
            break;
        }
    }

#pragma todo("resample user tracks above 65535 Hz, which the streaming channel's 16-bit frequency can't play")
    if (m_nChannels == 0 || m_nSampleRate == 0 || m_nSampleRate > MAX_SAMPLE_RATE)
        return false;

    m_nCurrentFrame = 0;
    m_bInitialised = true;

    if (GetStreamLengthMs() < MIN_STREAM_LENGTH_MS)
        m_bInitialised = false;

    return m_bInitialised;
}

uint64 CAEUserTrackDecoder::ReadFrames(int16* pFrames, uint64 numFrames)
{
    switch (m_Format)
    {
        case FORMAT_MP3:
            return drmp3_read_pcm_frames_s16((drmp3*)m_pDecoder, numFrames, pFrames);
        case FORMAT_FLAC:
            return drflac_read_pcm_frames_s16((drflac*)m_pDecoder, numFrames, pFrames);
        case FORMAT_WAV:
            return drwav_read_pcm_frames_s16((drwav*)m_pDecoder, numFrames, pFrames);
    }
    return 0;
}

bool CAEUserTrackDecoder::SeekToFrame(uint64 frame)
{
    switch (m_Format)
    {
        case FORMAT_MP3:
            return drmp3_seek_to_pcm_frame((drmp3*)m_pDecoder, frame) != 0;
        case FORMAT_FLAC:
            return drflac_seek_to_pcm_frame((drflac*)m_pDecoder, frame) != 0;
        case FORMAT_WAV:
            return drwav_seek_to_pcm_frame((drwav*)m_pDecoder, frame) != 0;
    }
    return false;
}

// a mono track goes to both sides, and a track of more channels keeps its front left and right
long CAEUserTrackDecoder::FillBuffer(void* pBuffer, unsigned long size)
{
    ZoneScopedN("CAEUserTrackDecoder::FillBuffer");

    if (!m_bInitialised)
        return 0;

    int16* pOut = (int16*)pBuffer;
    uint64 numFrames = size / 4;
    uint64 numRead;

    if (m_nChannels == 2)
        numRead = ReadFrames(pOut, numFrames);
    else
    {
        if (m_Samples.size() < numFrames * m_nChannels)
            m_Samples.resize((size_t)(numFrames * m_nChannels));
        numRead = ReadFrames(m_Samples.data(), numFrames);

        for (uint64 i = 0; i < numRead; i++)
        {
            const int16* pFrame = &m_Samples[(size_t)(i * m_nChannels)];
            pOut[i * 2] = pFrame[0];
            pOut[i * 2 + 1] = m_nChannels == 1 ? pFrame[0] : pFrame[1];
        }
    }

    m_nCurrentFrame += numRead;
    return (long)(numRead * 4);
}

long CAEUserTrackDecoder::GetStreamLengthMs()
{
    if (!m_bInitialised)
        return -1;
    return (long)(m_nTotalFrames * 1000 / m_nSampleRate);
}

long CAEUserTrackDecoder::GetStreamPlayTimeMs()
{
    if (!m_bInitialised)
        return -1;
    return (long)(m_nCurrentFrame * 1000 / m_nSampleRate);
}

void CAEUserTrackDecoder::SetCursor(unsigned long ms)
{
    if (!m_bInitialised)
        return;

    uint64 frame = (uint64)ms * m_nSampleRate / 1000;

    if (m_nTotalFrames && frame > m_nTotalFrames)
        frame = m_nTotalFrames;
    if (SeekToFrame(frame))
        m_nCurrentFrame = frame;
}

long CAEUserTrackDecoder::GetSampleRate()
{
    if (!m_bInitialised)
        return -1;
    return m_nSampleRate;
}

int CAEUserTrackDecoder::GetStreamID()
{
    return m_pStream->m_ID;
}
