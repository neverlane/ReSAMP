// cleo's audio streams (ScriptAudioStream.h): bass' file and url streams on openal. A file is decoded a few buffers
// ahead on the game's thread, each frame, a url on the sa-mp stream's worker
#include "ScriptAudioStream.h"

#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Entity.h"
#include "AEAudioEnvironment.h"
#include "AudioStream.h"

#include <AL/al.h>
#include <AL/alext.h>
#include <dr_flac.h>
#include <dr_mp3.h>
#include <dr_wav.h>
#include <unordered_map>
#include <vorbis/vorbisfile.h>

#include <string.h>
#include <string>
#include <vector>

// a frame's worth is decoded ahead into each, so a low frame rate still keeps up
#define STREAM_BUFFERS 4
#define STREAM_BUFFER_FRAMES 8192
#define MAX_CHANNELS 8

enum eStreamFormat
{
    FORMAT_MP3,
    FORMAT_WAV,
    FORMAT_FLAC,
    FORMAT_OGG,
};

class CFileDecoder
{
public:
    virtual ~CFileDecoder() {}
    // interleaved floats, frames read (0 at the end, or while a url's data is on its way)
    virtual uint32 Read(float* pOut, uint32 numFrames) = 0;
    virtual void Rewind() = 0;
    virtual uint64 GetLengthFrames() = 0;
    // a 0 read was the end
    virtual bool IsEnded()
    {
        return true;
    }
    // played something, so it can start over
    virtual bool CanLoop()
    {
        return true;
    }
    uint32 m_nChannels = 0;
    uint32 m_nSampleRate = 0;
    // a file in memory instead of the path's, the decoder's own copy
    std::vector<uint8> m_Memory;
    size_t m_nMemoryPos = 0;
};

class CMp3FileDecoder : public CFileDecoder
{
    drmp3 m_Mp3;

public:
    bool Open(const char* path)
    {
        bool bOk = m_Memory.empty() ? drmp3_init_file(&m_Mp3, path, NULL) : drmp3_init_memory(&m_Mp3, m_Memory.data(), m_Memory.size(), NULL);
        if (!bOk)
            return false;
        m_nChannels = m_Mp3.channels;
        m_nSampleRate = m_Mp3.sampleRate;
        return true;
    }
    ~CMp3FileDecoder() override
    {
        drmp3_uninit(&m_Mp3);
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        return (uint32)drmp3_read_pcm_frames_f32(&m_Mp3, numFrames, pOut);
    }
    void Rewind() override
    {
        drmp3_seek_to_pcm_frame(&m_Mp3, 0);
    }
    uint64 GetLengthFrames() override
    {
        // counting walks the whole file and leaves the decoder at its start
        uint64 cursor = m_Mp3.currentPCMFrame;
        uint64 frames = drmp3_get_pcm_frame_count(&m_Mp3);
        drmp3_seek_to_pcm_frame(&m_Mp3, cursor);
        return frames;
    }
};

class CWavFileDecoder : public CFileDecoder
{
    drwav m_Wav;

public:
    bool Open(const char* path)
    {
        bool bOk = m_Memory.empty() ? drwav_init_file(&m_Wav, path, NULL) : drwav_init_memory(&m_Wav, m_Memory.data(), m_Memory.size(), NULL);
        if (!bOk)
            return false;
        m_nChannels = m_Wav.channels;
        m_nSampleRate = m_Wav.sampleRate;
        return true;
    }
    ~CWavFileDecoder() override
    {
        drwav_uninit(&m_Wav);
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        return (uint32)drwav_read_pcm_frames_f32(&m_Wav, numFrames, pOut);
    }
    void Rewind() override
    {
        drwav_seek_to_pcm_frame(&m_Wav, 0);
    }
    uint64 GetLengthFrames() override
    {
        return m_Wav.totalPCMFrameCount;
    }
};

class CFlacFileDecoder : public CFileDecoder
{
    drflac* m_pFlac = NULL;

public:
    bool Open(const char* path)
    {
        m_pFlac = m_Memory.empty() ? drflac_open_file(path, NULL) : drflac_open_memory(m_Memory.data(), m_Memory.size(), NULL);
        if (!m_pFlac)
            return false;
        m_nChannels = m_pFlac->channels;
        m_nSampleRate = m_pFlac->sampleRate;
        return true;
    }
    ~CFlacFileDecoder() override
    {
        if (m_pFlac)
            drflac_close(m_pFlac);
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        return (uint32)drflac_read_pcm_frames_f32(m_pFlac, numFrames, pOut);
    }
    void Rewind() override
    {
        drflac_seek_to_pcm_frame(m_pFlac, 0);
    }
    uint64 GetLengthFrames() override
    {
        return m_pFlac->totalPCMFrameCount;
    }
};

static size_t OggFileRead(void* pBuffer, size_t size, size_t count, void* pFile)
{
    return fread(pBuffer, size, count, (FILE*)pFile);
}

static int OggFileSeek(void* pFile, ogg_int64_t offset, int origin)
{
    return fseek((FILE*)pFile, (long)offset, origin);
}

static int OggFileClose(void* pFile)
{
    return fclose((FILE*)pFile);
}

static long OggFileTell(void* pFile)
{
    return ftell((FILE*)pFile);
}

static size_t OggMemoryRead(void* pBuffer, size_t size, size_t count, void* pDecoder)
{
    CFileDecoder* pThis = (CFileDecoder*)pDecoder;
    if (size == 0)
        return 0;
    size_t num = SDL_min(count, (pThis->m_Memory.size() - pThis->m_nMemoryPos) / size);
    memcpy(pBuffer, pThis->m_Memory.data() + pThis->m_nMemoryPos, num * size);
    pThis->m_nMemoryPos += num * size;
    return num;
}

static int OggMemorySeek(void* pDecoder, ogg_int64_t offset, int origin)
{
    CFileDecoder* pThis = (CFileDecoder*)pDecoder;
    ogg_int64_t base = origin == SEEK_SET ? 0 : origin == SEEK_CUR ? (ogg_int64_t)pThis->m_nMemoryPos : (ogg_int64_t)pThis->m_Memory.size();
    if (base + offset < 0 || base + offset > (ogg_int64_t)pThis->m_Memory.size())
        return -1;
    pThis->m_nMemoryPos = (size_t)(base + offset);
    return 0;
}

static long OggMemoryTell(void* pDecoder)
{
    return (long)((CFileDecoder*)pDecoder)->m_nMemoryPos;
}

class COggFileDecoder : public CFileDecoder
{
    OggVorbis_File m_File;
    bool m_bOpen = false;

public:
    bool Open(const char* path)
    {
        if (!m_Memory.empty())
        {
            ov_callbacks callbacks = {OggMemoryRead, OggMemorySeek, NULL, OggMemoryTell};
            if (ov_open_callbacks(this, &m_File, NULL, 0, callbacks) != 0)
                return false;
            m_bOpen = true;
            vorbis_info* pInfo = ov_info(&m_File, -1);
            m_nChannels = pInfo->channels;
            m_nSampleRate = pInfo->rate;
            return true;
        }
        FILE* fp = GameFOpen(path, "rb");
        if (!fp)
            return false;
        ov_callbacks callbacks = {OggFileRead, OggFileSeek, OggFileClose, OggFileTell};
        if (ov_open_callbacks(fp, &m_File, NULL, 0, callbacks) != 0)
        {
            fclose(fp);
            return false;
        }
        m_bOpen = true;
        vorbis_info* pInfo = ov_info(&m_File, -1);
        m_nChannels = pInfo->channels;
        m_nSampleRate = pInfo->rate;
        return true;
    }
    ~COggFileDecoder() override
    {
        if (m_bOpen)
            ov_clear(&m_File);
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        uint32 total = 0;
        while (total < numFrames)
        {
            float** ppPCM;
            int bitstream;
            long frames = ov_read_float(&m_File, &ppPCM, numFrames - total, &bitstream);
            if (frames <= 0)
                break;
            for (long f = 0; f < frames; f++)
            {
                for (uint32 c = 0; c < m_nChannels; c++)
                    pOut[(total + f) * m_nChannels + c] = ppPCM[c][f];
            }
            total += frames;
        }
        return total;
    }
    void Rewind() override
    {
        ov_pcm_seek(&m_File, 0);
    }
    uint64 GetLengthFrames() override
    {
        ogg_int64_t frames = ov_pcm_total(&m_File, -1);
        return frames > 0 ? (uint64)frames : 0;
    }
};

// the pcm comes from the worker, a new connection plays it from the start
class CNetDecoder : public CFileDecoder
{
    std::string m_URL;
    CNetAudioSource* m_pSource = NULL;
    // something was played since the connection opened
    bool m_bRead = false;

public:
    bool Open(const char* url)
    {
        m_URL = url;
        m_pSource = NetAudioSourceOpen(url);
        // until the first read
        m_nChannels = 2;
        m_nSampleRate = 44100;
        return m_pSource != NULL;
    }
    ~CNetDecoder() override
    {
        if (m_pSource)
            NetAudioSourceClose(m_pSource);
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        if (!m_pSource)
            return 0;
        uint32 frames = NetAudioSourceRead(m_pSource, pOut, numFrames, m_nChannels, m_nSampleRate);
        if (frames)
            m_bRead = true;
        return frames;
    }
    void Rewind() override
    {
        // still at its start
        if (m_pSource && !m_bRead && !NetAudioSourceEnded(m_pSource))
            return;
        if (m_pSource)
            NetAudioSourceClose(m_pSource);
        m_pSource = NetAudioSourceOpen(m_URL.c_str());
        m_bRead = false;
    }
    uint64 GetLengthFrames() override
    {
        return 0;
    }
    bool IsEnded() override
    {
        return !m_pSource || NetAudioSourceEnded(m_pSource);
    }
    bool CanLoop() override
    {
        return m_bRead;
    }
};

static bool IsURL(const char* path)
{
    return SDL_strncasecmp(path, "http://", 7) == 0 || SDL_strncasecmp(path, "https://", 8) == 0;
}

static eStreamFormat DetectFormat(const char* path, const std::vector<uint8>& memory)
{
    uint8 header[4] = {};
    if (!memory.empty())
        memcpy(header, memory.data(), SDL_min(memory.size(), sizeof(header)));
    else if (FILE* fp = GameFOpen(path, "rb"))
    {
        fread(header, 1, sizeof(header), fp);
        fclose(fp);
    }
    if (memcmp(header, "RIFF", 4) == 0)
        return FORMAT_WAV;
    if (memcmp(header, "fLaC", 4) == 0)
        return FORMAT_FLAC;
    if (memcmp(header, "OggS", 4) == 0)
        return FORMAT_OGG;
    return FORMAT_MP3;
}

template <typename T>
static CFileDecoder* OpenDecoder(const char* path, std::vector<uint8>* pMemory = NULL)
{
    T* pDecoder = new T;
    if (pMemory)
        pDecoder->m_Memory.swap(*pMemory);
    if (pDecoder->Open(path) && pDecoder->m_nChannels > 0 && pDecoder->m_nChannels <= MAX_CHANNELS && pDecoder->m_nSampleRate > 0)
        return pDecoder;
    delete pDecoder;
    return NULL;
}

class CScriptAudioStream
{
public:
    CFileDecoder* m_pDecoder = NULL;
    bool m_b3D = false;
    bool m_bURL = false;
    ALuint m_nSource = 0;
    ALuint m_aBuffers[STREAM_BUFFERS] = {};
    std::vector<ALuint> m_FreeBuffers;
    std::vector<float> m_Decoded;
    std::vector<float> m_Output;
    int32 m_nState = SCRIPT_AUDIO_STREAM_STOPPED;
    bool m_bLooped = false;
    // the file is decoded to its end, what's queued plays out
    bool m_bEnded = false;
    // stopped: a resume plays from the start
    bool m_bStopped = false;
    bool m_bGamePaused = false;
    float m_fVolume = 1.0f;
    CVector m_vecPosition;
    CEntity* m_pLink = NULL;

    ~CScriptAudioStream()
    {
        if (m_pLink)
            m_pLink->CleanUpOldReference(&m_pLink);
        if (m_nSource)
        {
            alSourceStop(m_nSource);
            alSourcei(m_nSource, AL_BUFFER, 0);
            alDeleteSources(1, &m_nSource);
            alDeleteBuffers(STREAM_BUFFERS, m_aBuffers);
        }
        delete m_pDecoder;
    }

    // memory, if there's some, is the file's and taken
    bool Init(const char* path, bool b3D, std::vector<uint8>& memory)
    {
        char resolved[MAX_RESOLVED_PATH];
        if (memory.empty() && IsURL(path))
        {
            m_bURL = true;
            m_pDecoder = OpenDecoder<CNetDecoder>(path);
        }
        else
        {
            if (memory.empty())
            {
                path = ResolveGamePath(path, resolved, sizeof(resolved));
                if (GetPathType(path) != PATH_FILE)
                    return false;
            }
            std::vector<uint8>* pMemory = memory.empty() ? NULL : &memory;
            switch (DetectFormat(path, memory))
            {
                case FORMAT_WAV:
                    m_pDecoder = OpenDecoder<CWavFileDecoder>(path, pMemory);
                    break;
                case FORMAT_FLAC:
                    m_pDecoder = OpenDecoder<CFlacFileDecoder>(path, pMemory);
                    break;
                case FORMAT_OGG:
                    m_pDecoder = OpenDecoder<COggFileDecoder>(path, pMemory);
                    break;
                default:
                    m_pDecoder = OpenDecoder<CMp3FileDecoder>(path, pMemory);
                    break;
            }
        }
        if (!m_pDecoder)
            return false;

        alGetError();
        alGenSources(1, &m_nSource);
        if (alGetError() != AL_NO_ERROR)
        {
            m_nSource = 0;
            return false;
        }
        alGenBuffers(STREAM_BUFFERS, m_aBuffers);
        if (alGetError() != AL_NO_ERROR)
        {
            alDeleteSources(1, &m_nSource);
            m_nSource = 0;
            return false;
        }
        m_b3D = b3D;
        alSourcei(m_nSource, AL_SOURCE_RELATIVE, AL_TRUE);
        alSource3f(m_nSource, AL_POSITION, 0.0f, 0.0f, 0.0f);
        // a 2d stream plays its channels as they are, a 3d one is mono (bass' BASS_SAMPLE_MONO) and panned
        if (!b3D)
            alSourcei(m_nSource, AL_DIRECT_CHANNELS_SOFT, AL_REMIX_UNMATCHED_SOFT);
        alSourcef(m_nSource, AL_GAIN, 0.0f);
        // a url's format is known once it plays, and may change
        m_Decoded.resize(STREAM_BUFFER_FRAMES * (m_bURL ? MAX_CHANNELS : m_pDecoder->m_nChannels));
        m_FreeBuffers.assign(m_aBuffers, m_aBuffers + STREAM_BUFFERS);
        return true;
    }

    uint32 GetOutputChannels()
    {
        if (m_b3D)
            return 1;
        // the queue keeps its channels
        return m_bURL || m_pDecoder->m_nChannels > 1 ? 2 : 1;
    }

    // a buffer's worth: 1 queued, 0 no data yet, -1 at the end of a file that doesn't loop
    int32 FillBuffer(ALuint buffer)
    {
        uint32 frames = m_pDecoder->Read(m_Decoded.data(), STREAM_BUFFER_FRAMES);
        if (frames == 0 && m_pDecoder->IsEnded())
        {
            if (!m_bLooped || !m_pDecoder->CanLoop())
                return -1;
            m_pDecoder->Rewind();
            frames = m_pDecoder->Read(m_Decoded.data(), STREAM_BUFFER_FRAMES);
            if (frames == 0)
                return m_pDecoder->IsEnded() ? -1 : 0;
        }
        if (frames == 0)
            return 0;
        uint32 channels = m_pDecoder->m_nChannels;

        uint32 outChannels = GetOutputChannels();
        m_Output.resize(frames * outChannels);
        for (uint32 f = 0; f < frames; f++)
        {
            const float* pIn = &m_Decoded[f * channels];
            if (outChannels == channels)
                memcpy(&m_Output[f * outChannels], pIn, channels * sizeof(float));
            else if (outChannels == 1)
            {
                float sum = 0.0f;
                for (uint32 c = 0; c < channels; c++)
                    sum += pIn[c];
                m_Output[f] = sum / channels;
            }
            else
            {
                // mono to both sides, past two the front pair
                m_Output[f * 2] = pIn[0];
                m_Output[f * 2 + 1] = pIn[channels > 1 ? 1 : 0];
            }
        }
        alBufferData(buffer, outChannels == 1 ? AL_FORMAT_MONO_FLOAT32 : AL_FORMAT_STEREO_FLOAT32, m_Output.data(), (ALsizei)(m_Output.size() * sizeof(float)),
                     (ALsizei)m_pDecoder->m_nSampleRate);
        alSourceQueueBuffers(m_nSource, 1, &buffer);
        return 1;
    }

    void FillFreeBuffers()
    {
        while (!m_bEnded && !m_FreeBuffers.empty())
        {
            int32 result = FillBuffer(m_FreeBuffers.back());
            if (result < 0)
                m_bEnded = true;
            if (result <= 0)
                break;
            m_FreeBuffers.pop_back();
        }
    }

    // plays once all the buffers are queued: at the start, and after an underrun that stopped the source
    void PlayIfBuffered()
    {
        ALint queued, state;
        alGetSourcei(m_nSource, AL_BUFFERS_QUEUED, &queued);
        alGetSourcei(m_nSource, AL_SOURCE_STATE, &state);
        if (state != AL_PLAYING && queued > 0 && (queued == STREAM_BUFFERS || m_bEnded))
            alSourcePlay(m_nSource);
    }

    void ClearQueue()
    {
        alSourceStop(m_nSource);
        alSourcei(m_nSource, AL_BUFFER, 0);
        m_FreeBuffers.assign(m_aBuffers, m_aBuffers + STREAM_BUFFERS);
        m_bEnded = false;
    }

    void Start()
    {
        ClearQueue();
        m_pDecoder->Rewind();
        m_bStopped = false;
        FillFreeBuffers();
        UpdateGain();
        if (!m_bGamePaused)
            PlayIfBuffered();
        m_nState = SCRIPT_AUDIO_STREAM_PLAYING;
    }

    // back to the start on the next play
    void Stop()
    {
        ClearQueue();
        m_bStopped = true;
        m_nState = SCRIPT_AUDIO_STREAM_PAUSED;
    }

    void Pause()
    {
        if (m_nState != SCRIPT_AUDIO_STREAM_PLAYING)
            return;
        alSourcePause(m_nSource);
        m_nState = SCRIPT_AUDIO_STREAM_PAUSED;
    }

    void Resume()
    {
        if (m_nState == SCRIPT_AUDIO_STREAM_PLAYING)
            return;
        // stopped, or played out: from the start, as bass does
        if (m_bStopped || m_nState == SCRIPT_AUDIO_STREAM_STOPPED)
        {
            Start();
            return;
        }
        m_nState = SCRIPT_AUDIO_STREAM_PLAYING;
        if (!m_bGamePaused)
            PlayIfBuffered();
    }

    void UpdateGain()
    {
        float gain = m_fVolume * FrontEndMenuManager.m_PrefsSfxVolume / (float)VOLUME_MAX;
        if (m_b3D)
        {
            // an entity that goes away leaves the stream where it was last
            if (m_pLink)
                m_vecPosition = m_pLink->GetPosition();
            CVector rel;
            CAEAudioEnvironment::GetPositionRelativeToCamera(&rel, &m_vecPosition);
            // bass' default 3d: inverse distance from a metre on
            float dist = rel.Magnitude();
            if (dist > 1.0f)
                gain /= dist;
            // openal's listener looks down -z with y up, as the mixer's sounds are placed
            alSource3f(m_nSource, AL_POSITION, rel.x, rel.z, -rel.y);
        }
        alSourcef(m_nSource, AL_GAIN, gain < 0.0f ? 0.0f : gain);
    }

    void Process()
    {
        bool bPaused = TIMER_PAUSED;
        if (bPaused != m_bGamePaused)
        {
            m_bGamePaused = bPaused;
            if (m_nState == SCRIPT_AUDIO_STREAM_PLAYING)
            {
                if (bPaused)
                    alSourcePause(m_nSource);
                else
                    PlayIfBuffered();
            }
        }
        if (m_nState != SCRIPT_AUDIO_STREAM_PLAYING || m_bGamePaused)
            return;

        ALint processed;
        alGetSourcei(m_nSource, AL_BUFFERS_PROCESSED, &processed);
        while (processed-- > 0)
        {
            ALuint buffer;
            alSourceUnqueueBuffers(m_nSource, 1, &buffer);
            m_FreeBuffers.push_back(buffer);
        }
        FillFreeBuffers();

        ALint queued;
        alGetSourcei(m_nSource, AL_BUFFERS_QUEUED, &queued);
        if (queued == 0 && m_bEnded)
        {
            // played out
            m_nState = SCRIPT_AUDIO_STREAM_STOPPED;
            return;
        }
        PlayIfBuffered();
        UpdateGain();
    }
};

static std::unordered_map<int32, CScriptAudioStream*> s_Streams;
static int32 s_nNextHandle = 1;

static CScriptAudioStream* GetStream(int32 handle)
{
    auto it = s_Streams.find(handle);
    return it != s_Streams.end() ? it->second : NULL;
}

static int32 AddStream(const char* pPath, bool b3D, std::vector<uint8>& memory)
{
    CScriptAudioStream* pStream = new CScriptAudioStream;
    if (!pStream->Init(pPath, b3D, memory))
    {
        delete pStream;
        return 0;
    }
    int32 handle = s_nNextHandle++;
    if (s_nNextHandle <= 0)
        s_nNextHandle = 1;
    s_Streams[handle] = pStream;
    return handle;
}

int32 ScriptAudioStreamLoad(const char* pPath, bool b3D)
{
    std::vector<uint8> memory;
    return AddStream(pPath, b3D, memory);
}

int32 ScriptAudioStreamLoadMemory(const void* pData, size_t size, bool b3D)
{
    if (!pData || !size)
        return 0;
    std::vector<uint8> memory((const uint8*)pData, (const uint8*)pData + size);
    return AddStream("", b3D, memory);
}

void ScriptAudioStreamRelease(int32 handle)
{
    auto it = s_Streams.find(handle);
    if (it == s_Streams.end())
        return;
    delete it->second;
    s_Streams.erase(it);
}

bool ScriptAudioStreamExists(int32 handle)
{
    return GetStream(handle) != NULL;
}

void ScriptAudioStreamAction(int32 handle, int32 action)
{
    CScriptAudioStream* pStream = GetStream(handle);
    if (!pStream)
        return;
    switch (action)
    {
        case 0:
            pStream->Stop();
            break;
        case 1:
            pStream->Start();
            break;
        case 2:
            pStream->Pause();
            break;
        case 3:
            pStream->Resume();
            break;
    }
}

int32 ScriptAudioStreamGetLength(int32 handle)
{
    CScriptAudioStream* pStream = GetStream(handle);
    // a url's length isn't known, as bass' for a live stream
    if (!pStream || pStream->m_bURL)
        return -1;
    return (int32)(pStream->m_pDecoder->GetLengthFrames() / pStream->m_pDecoder->m_nSampleRate);
}

int32 ScriptAudioStreamGetState(int32 handle)
{
    CScriptAudioStream* pStream = GetStream(handle);
    return pStream ? pStream->m_nState : SCRIPT_AUDIO_STREAM_STOPPED;
}

float ScriptAudioStreamGetVolume(int32 handle)
{
    CScriptAudioStream* pStream = GetStream(handle);
    return pStream ? pStream->m_fVolume : 0.0f;
}

void ScriptAudioStreamSetVolume(int32 handle, float volume)
{
    if (CScriptAudioStream* pStream = GetStream(handle))
        pStream->m_fVolume = volume;
}

void ScriptAudioStreamSetLooped(int32 handle, bool bLooped)
{
    if (CScriptAudioStream* pStream = GetStream(handle))
    {
        pStream->m_bLooped = bLooped;
        // a stream that ran out of file while not looping goes on
        if (bLooped)
            pStream->m_bEnded = false;
    }
}

void ScriptAudioStreamSetPosition(int32 handle, const CVector& pos)
{
    CScriptAudioStream* pStream = GetStream(handle);
    if (!pStream || !pStream->m_b3D)
        return;
    if (pStream->m_pLink)
        pStream->m_pLink->CleanUpOldReference(&pStream->m_pLink);
    pStream->m_pLink = NULL;
    pStream->m_vecPosition = pos;
}

void ScriptAudioStreamLink(int32 handle, CEntity* pEntity)
{
    CScriptAudioStream* pStream = GetStream(handle);
    if (!pStream || !pStream->m_b3D)
        return;
    if (pStream->m_pLink)
        pStream->m_pLink->CleanUpOldReference(&pStream->m_pLink);
    pStream->m_pLink = pEntity;
    if (pEntity)
        pEntity->RegisterReference(&pStream->m_pLink);
}

void ScriptAudioStreamsProcess()
{
    for (auto& it : s_Streams)
        it.second->Process();
}

void ScriptAudioStreamsReleaseAll()
{
    for (auto& it : s_Streams)
        delete it.second;
    s_Streams.clear();
}
