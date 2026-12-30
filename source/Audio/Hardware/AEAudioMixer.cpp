#include "AEAudioMixer.h"

#include "../../Core/FileMgr.h"
#include "../../Core/Log.h"
#include "../../Core/Platform/platform.h"

#define AL_ALEXT_PROTOTYPES
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>
#include <AL/efx-presets.h>
#include <atomic>
#include <tracy/Tracy.hpp>

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>

CAEAudioMixer AEAudioMixer;

// hundredths of a decibel to an amplitude, the minimum being silence as DirectSound's
static float VolumeToGain(int32 volume)
{
    if (volume <= AE_BUFFER_VOLUME_MIN)
        return 0.0f;
    if (volume >= AE_BUFFER_VOLUME_MAX)
        return 1.0f;
    return powf(10.0f, volume / 2000.0f);
}

CAESoundBuffer::CAESoundBuffer(uint32 numBytes, uint16 numChannels, uint32 sampleRate, bool b3D, const void* pData) :
    m_nRefs(1), m_nBytes(numBytes), m_nChannels(numChannels), m_nSampleRate(sampleRate), m_b3D(b3D), m_nVolume(AE_BUFFER_VOLUME_MAX), m_nSource(0), m_nBuffer(0), m_nCursor(0),
    m_bLooping(false), m_bEnded(false), m_bEQEnabled(false), m_fLowPassGain(1.0f), m_fLowPassGainHF(1.0f), m_fRadius(0.0f)
{
    m_nLoopBytes = numBytes / (numChannels * 2) * (numChannels * 2);
    m_nLoopStart = 0;
    m_pData = new uint8[numBytes];
    if (pData)
        memcpy(m_pData, pData, numBytes);
    else
        memset(m_pData, 0, numBytes);
    memset(m_aPosition, 0, sizeof(m_aPosition));
    memset(m_EQ, 0, sizeof(m_EQ));
    memset(m_EQFilters, 0, sizeof(m_EQFilters));
}

// once the source is stopped the mixer no longer calls the callback
CAESoundBuffer::~CAESoundBuffer()
{
    if (m_nSource)
    {
        alSourceStop(m_nSource);
        alSourcei(m_nSource, AL_BUFFER, 0);
        alDeleteSources(1, &m_nSource);
    }
    if (m_nBuffer)
        alDeleteBuffers(1, &m_nBuffer);
    delete[] m_pData;
}

bool CAESoundBuffer::CreateSource()
{
    alGetError();
    alGenSources(1, &m_nSource);
    if (alGetError() != AL_NO_ERROR)
    {
        m_nSource = 0;
        return false;
    }
    alGenBuffers(1, &m_nBuffer);
    if (alGetError() != AL_NO_ERROR)
    {
        m_nBuffer = 0;
        return false;
    }
    alBufferCallbackSOFT(m_nBuffer, m_nChannels == 1 ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16, m_nSampleRate, Callback, this);
    alSourcei(m_nSource, AL_BUFFER, m_nBuffer);

    // the game does its own distance attenuation and doppler (the listener's settings), a position only places the sound
    alSourcei(m_nSource, AL_SOURCE_RELATIVE, AL_TRUE);
    alSource3f(m_nSource, AL_POSITION, 0.0f, 0.0f, 0.0f);
    if (m_b3D)
    {
        alSourcei(m_nSource, AL_SOURCE_SPATIALIZE_SOFT, AL_TRUE);
        SetReverbSend(true);
    }
    else
        alSourcei(m_nSource, AL_DIRECT_CHANNELS_SOFT, AL_REMIX_UNMATCHED_SOFT);
    alSourcef(m_nSource, AL_GAIN, 1.0f);
    return alGetError() == AL_NO_ERROR;
}

CAESoundBuffer* CAESoundBuffer::Create(uint32 numBytes, const tAEWaveFormat& format, bool b3D, const void* pData)
{
    ZoneScopedN("CAESoundBuffer::Create");

    if (!AEAudioMixer.IsInitialised() || !numBytes || format.wBitsPerSample != 16 || (format.nChannels != 1 && format.nChannels != 2))
        return NULL;

    CAESoundBuffer* pBuffer = new CAESoundBuffer(numBytes, format.nChannels, format.nSamplesPerSec, b3D, pData);
    if (!pBuffer->CreateSource())
    {
        delete pBuffer;
        return NULL;
    }

    std::lock_guard<std::mutex> lock(AEAudioMixer.m_Mutex);
    AEAudioMixer.m_Buffers.push_back(pBuffer);
    return pBuffer;
}

long CAESoundBuffer::AddRef()
{
    std::lock_guard<std::mutex> lock(AEAudioMixer.m_Mutex);
    return ++m_nRefs;
}

long CAESoundBuffer::Release()
{
    long refs;
    {
        std::lock_guard<std::mutex> lock(AEAudioMixer.m_Mutex);
        refs = --m_nRefs;
        if (refs == 0)
        {
            std::vector<CAESoundBuffer*>& buffers = AEAudioMixer.m_Buffers;
            for (size_t i = 0; i < buffers.size(); i++)
            {
                if (buffers[i] == this)
                {
                    buffers.erase(buffers.begin() + i);
                    break;
                }
            }
        }
    }
    if (refs == 0)
        delete this;
    return refs;
}

void CAESoundBuffer::Write(uint32 offset, const void* pSrc, uint32 numBytes)
{
    ZoneScopedN("CAESoundBuffer::Write");

    std::lock_guard<std::mutex> lock(m_Lock);
    if (offset >= m_nBytes)
        return;
    if (numBytes > m_nBytes - offset)
        numBytes = m_nBytes - offset;
    memcpy(m_pData + offset, pSrc, numBytes);
}

void CAESoundBuffer::SetLoopStart(uint32 offset)
{
    std::lock_guard<std::mutex> lock(m_Lock);
    uint32 blockAlign = m_nChannels * 2;
    m_nLoopStart = offset < m_nLoopBytes ? offset / blockAlign * blockAlign : 0;
}

// on a playing buffer only the looping changes, as DirectSound's. One that was read to its end but still plays it out
// starts again
void CAESoundBuffer::Play(bool bLooping)
{
    ALint state = AL_STOPPED;
    alGetSourcei(m_nSource, AL_SOURCE_STATE, &state);
    bool bStart;
    {
        std::lock_guard<std::mutex> lock(m_Lock);
        m_bLooping = bLooping;
        bStart = state != AL_PLAYING || m_bEnded;
        if (bStart)
            m_bEnded = false;
    }
    if (bStart)
        alSourcePlay(m_nSource);
}

// as DirectSound's, the play cursor stays where it was
void CAESoundBuffer::Stop()
{
    alSourceStop(m_nSource);
}

uint32 CAESoundBuffer::GetStatus()
{
    ALint state = AL_STOPPED;
    alGetSourcei(m_nSource, AL_SOURCE_STATE, &state);
    if (state != AL_PLAYING)
        return 0;
    std::lock_guard<std::mutex> lock(m_Lock);
    return AE_BUFFER_STATUS_PLAYING | (m_bLooping ? AE_BUFFER_STATUS_LOOPING : 0);
}

int32 CAESoundBuffer::GetVolume()
{
    return m_nVolume;
}

void CAESoundBuffer::SetVolume(int32 volume)
{
    if (volume < AE_BUFFER_VOLUME_MIN)
        volume = AE_BUFFER_VOLUME_MIN;
    else if (volume > AE_BUFFER_VOLUME_MAX)
        volume = AE_BUFFER_VOLUME_MAX;
    // optimisation: most channels' volumes stay the same from frame to frame
    if (volume == m_nVolume)
        return;
    m_nVolume = volume;
    alSourcef(m_nSource, AL_GAIN, VolumeToGain(volume));
}

// DirectSound's range, 100 Hz to 200 kHz
void CAESoundBuffer::SetFrequency(uint32 frequency)
{
    if (frequency < 100)
        frequency = 100;
    else if (frequency > 200000)
        frequency = 200000;
    alSourcef(m_nSource, AL_PITCH, (float)frequency / m_nSampleRate);
}

// the cursor is where the mixer has read to, a little ahead of what's heard, as DirectSound's play cursor
uint32 CAESoundBuffer::GetCurrentPosition()
{
    std::lock_guard<std::mutex> lock(m_Lock);
    return m_nCursor;
}

void CAESoundBuffer::SetCurrentPosition(uint32 offset)
{
    std::lock_guard<std::mutex> lock(m_Lock);
    uint32 blockAlign = m_nChannels * 2;
    m_nCursor = offset < m_nLoopBytes ? offset / blockAlign * blockAlign : 0;
    m_bEnded = false;
}

// openal's listener looks down -z with y up
void CAESoundBuffer::SetPosition(float x, float y, float z)
{
    if (!m_b3D || (m_aPosition[0] == x && m_aPosition[1] == z && m_aPosition[2] == -y))
        return;
    m_aPosition[0] = x;
    m_aPosition[1] = z;
    m_aPosition[2] = -y;
    alSourcefv(m_nSource, AL_POSITION, m_aPosition);
}

void CAESoundBuffer::SetRadius(float radius)
{
    if (!m_b3D || radius == m_fRadius)
        return;
    m_fRadius = radius;
    alSourcef(m_nSource, AL_SOURCE_RADIUS, radius);
}

void CAESoundBuffer::SetReverbSend(bool bOn)
{
    if (m_b3D && AEAudioMixer.m_nReverbSlot)
    {
        alSource3i(m_nSource, AL_AUXILIARY_SEND_FILTER, bOn ? AEAudioMixer.m_nReverbSlot : AL_EFFECTSLOT_NULL, 0, AL_FILTER_NULL);
        alSource3i(m_nSource, AL_AUXILIARY_SEND_FILTER, bOn ? AEAudioMixer.m_nEchoSlot : AL_EFFECTSLOT_NULL, 1, AL_FILTER_NULL);
    }
}

void CAESoundBuffer::SetLowPass(float gain, float gainHF)
{
    ALuint filter = AEAudioMixer.m_nLowPassFilter;
    if (!filter || (gain == m_fLowPassGain && gainHF == m_fLowPassGainHF))
        return;
    m_fLowPassGain = gain;
    m_fLowPassGainHF = gainHF;
    if (gain >= 1.0f && gainHF >= 1.0f)
    {
        alSourcei(m_nSource, AL_DIRECT_FILTER, AL_FILTER_NULL);
        return;
    }
    alFilterf(filter, AL_LOWPASS_GAIN, gain);
    alFilterf(filter, AL_LOWPASS_GAINHF, gainHF);
    alSourcei(m_nSource, AL_DIRECT_FILTER, filter);
}

void CAESoundBuffer::SetEQ(bool bEnabled, const tAEParamEq* pBands)
{
    std::lock_guard<std::mutex> lock(m_Lock);
    m_bEQEnabled = bEnabled;
    if (bEnabled)
    {
        memcpy(m_EQ, pBands, sizeof(m_EQ));
        UpdateEQ();
    }
}

// under the lock: DirectSound's ParamEq bandwidth is in semitones, rbj's peaking biquad takes a q. A change keeps the
// filters' state. It runs on the buffer's samples as the source reads them, as DirectSound ran its effects before mixing
void CAESoundBuffer::UpdateEQ()
{
    for (int i = 0; i < AE_BUFFER_MAX_EQ_BANDS; i++)
    {
        double octaves = (m_EQ[i].fBandwidth < 1.0f ? 1.0 : m_EQ[i].fBandwidth) / 12.0;
        double q = sqrt(pow(2.0, octaves)) / (pow(2.0, octaves) - 1.0);
        double centre = m_EQ[i].fCenter < 80.0f ? 80.0 : m_EQ[i].fCenter;
        double a = pow(10.0, m_EQ[i].fGain / 40.0);
        double w0 = 2.0 * M_PI * centre / m_nSampleRate;
        double alpha = sin(w0) / (2.0 * q);
        double a0 = 1.0 + alpha / a;

        tAEPeakFilter& filter = m_EQFilters[i];
        filter.b0 = (float)((1.0 + alpha * a) / a0);
        filter.b1 = (float)(-2.0 * cos(w0) / a0);
        filter.b2 = (float)((1.0 - alpha * a) / a0);
        filter.a1 = filter.b1;
        filter.a2 = (float)((1.0 - alpha / a) / a0);
    }
}

// under the lock: the bytes from the cursor, fewer at a sound's end, which stops the source once it has played them.
// A sound that isn't looped leaves its cursor back at the start, as DirectSound's
int32 CAESoundBuffer::Read(void* pOut, int32 numBytes)
{
    ZoneScopedN("CAESoundBuffer::Read");

    uint8* pDst = (uint8*)pOut;
    int32 given = 0;

    while (given < numBytes && m_nLoopBytes && !m_bEnded)
    {
        if (m_nCursor >= m_nLoopBytes)
        {
            if (!m_bLooping)
            {
                m_bEnded = true;
                break;
            }
            m_nCursor = m_nLoopStart;
        }
        uint32 part = m_nLoopBytes - m_nCursor;
        if (part > (uint32)(numBytes - given))
            part = numBytes - given;
        memcpy(pDst + given, m_pData + m_nCursor, part);
        given += part;
        m_nCursor += part;
    }
    if (m_nCursor >= m_nLoopBytes && !m_bLooping)
    {
        m_bEnded = true;
        m_nCursor = 0;
    }

    if (m_bEQEnabled && given)
    {
        int16* pSamples = (int16*)pDst;
        uint32 numFrames = given / (m_nChannels * 2);
        for (int b = 0; b < AE_BUFFER_MAX_EQ_BANDS; b++)
        {
            tAEPeakFilter& filter = m_EQFilters[b];
            for (uint32 c = 0; c < m_nChannels; c++)
            {
                for (uint32 i = c; i < numFrames * m_nChannels; i += m_nChannels)
                {
                    float x = pSamples[i];
                    float y = filter.b0 * x + filter.z1[c];
                    filter.z1[c] = filter.b1 * x - filter.a1 * y + filter.z2[c];
                    filter.z2[c] = filter.b2 * x - filter.a2 * y;
                    pSamples[i] = (int16)(y < -32768.0f ? -32768.0f : y > 32767.0f ? 32767.0f : y);
                }
            }
        }
    }
    return given;
}

// on openal's mixer thread
int32 CAESoundBuffer::Callback(void* pUser, void* pOut, int32 numBytes) noexcept
{
    CAESoundBuffer* pBuffer = (CAESoundBuffer*)pUser;
    std::lock_guard<std::mutex> lock(pBuffer->m_Lock);
    return pBuffer->Read(pOut, numBytes);
}

// on openal's event thread, which mustn't call into openal: the device is reopened on the game's
static std::atomic<bool> s_bDefaultDeviceChanged;
static const ALCenum s_aDeviceEvents[] = {ALC_EVENT_TYPE_DEFAULT_DEVICE_CHANGED_SOFT};

// openal's dll doesn't export these
static LPALCEVENTCALLBACKSOFT s_pEventCallback;
static LPALCEVENTCONTROLSOFT s_pEventControl;
static LPALCREOPENDEVICESOFT s_pReopenDevice;

static void ALC_APIENTRY DeviceEventCallback(ALCenum eventType, ALCenum deviceType, ALCdevice* pDevice, ALCsizei length, const ALCchar* pMessage, void* pUser) noexcept
{
    if (eventType == ALC_EVENT_TYPE_DEFAULT_DEVICE_CHANGED_SOFT && deviceType == ALC_PLAYBACK_DEVICE_SOFT)
        s_bDefaultDeviceChanged = true;
}

static void GetDeviceText(ALCdevice* pDevice, char* pText, size_t size)
{
    ALCint frequency = 0;
    alcGetIntegerv(pDevice, ALC_FREQUENCY, 1, &frequency);
    const ALCchar* pName = alcGetString(pDevice, ALC_ALL_DEVICES_SPECIFIER);
    snprintf(pText, size, "%s, %d hz", pName ? pName : "unknown", frequency);
}

static void PrintDevice(ALCdevice* pDevice)
{
    char text[256];
    GetDeviceText(pDevice, text, sizeof(text));
    CLog::Print("* sound: %s", text);
}

CAEAudioMixer::CAEAudioMixer() :
    m_pDevice(NULL), m_pContext(NULL), m_nReverbEffect(0), m_nReverbSlot(0), m_nLowPassFilter(0), m_nEchoEffect(0), m_nEchoSlot(0), m_fEchoGain(0.0f), m_bMuted(false)
{}

// at exit without CAEAudioHardware::Terminate only the device is closed: the smooth fade thread, destroyed in another
// unit's order, may still hold buffers, their openal calls then do nothing
CAEAudioMixer::~CAEAudioMixer()
{
    if (m_pContext)
    {
        alcMakeContextCurrent(NULL);
        alcDestroyContext((ALCcontext*)m_pContext);
        m_pContext = NULL;
    }
    if (m_pDevice)
    {
        alcCloseDevice((ALCdevice*)m_pDevice);
        m_pDevice = NULL;
    }
}

bool CAEAudioMixer::Initialise(uint32 sampleRate)
{
    if (m_pDevice)
        return true;

    // openal soft's options from the user's files too, over those next to the exe
    SetPathVariable("ALSOFT_CONF", (std::string(CFileMgr::GetUserDirectory()) + PATH_SEPARATOR_STRING "alsoft.ini").c_str());
    ALCdevice* pDevice = alcOpenDevice(NULL);
    if (!pDevice)
        return false;

    // hrtf off until SetHrtf
    // the reverb's and the echo's sends
    const ALCint attributes[] = {ALC_FREQUENCY, (ALCint)sampleRate, ALC_HRTF_SOFT, ALC_FALSE, ALC_MAX_AUXILIARY_SENDS, 2, 0};
    static_assert(sizeof(attributes) == sizeof(m_aAttributes), "attributes");
    memcpy(m_aAttributes, attributes, sizeof(attributes));
    ALCcontext* pContext = alcCreateContext(pDevice, attributes);
    if (!pContext || !alcMakeContextCurrent(pContext))
    {
        if (pContext)
            alcDestroyContext(pContext);
        alcCloseDevice(pDevice);
        return false;
    }
    m_pDevice = pDevice;
    m_pContext = pContext;

    alDistanceModel(AL_NONE);
    alDopplerFactor(0.0f);

    alGetError();
    alGenEffects(1, &m_nReverbEffect);
    alGenAuxiliaryEffectSlots(1, &m_nReverbSlot);
    alGenFilters(1, &m_nLowPassFilter);
    alGenEffects(1, &m_nEchoEffect);
    alGenAuxiliaryEffectSlots(1, &m_nEchoSlot);
    if (alGetError() == AL_NO_ERROR)
    {
        alEffecti(m_nReverbEffect, AL_EFFECT_TYPE, AL_EFFECT_EAXREVERB);
        alAuxiliaryEffectSlotf(m_nReverbSlot, AL_EFFECTSLOT_GAIN, 1.0f);
        alFilteri(m_nLowPassFilter, AL_FILTER_TYPE, AL_FILTER_LOWPASS);
        // one echo, its highs damped, a little to each side
        alEffecti(m_nEchoEffect, AL_EFFECT_TYPE, AL_EFFECT_ECHO);
        alEffectf(m_nEchoEffect, AL_ECHO_DAMPING, 0.6f);
        alEffectf(m_nEchoEffect, AL_ECHO_FEEDBACK, 0.1f);
        alEffectf(m_nEchoEffect, AL_ECHO_SPREAD, -0.6f);
        alAuxiliaryEffectSlotf(m_nEchoSlot, AL_EFFECTSLOT_GAIN, 0.0f);
    }
    else
    {
        if (m_nEchoSlot)
            alDeleteAuxiliaryEffectSlots(1, &m_nEchoSlot);
        if (m_nEchoEffect)
            alDeleteEffects(1, &m_nEchoEffect);
        if (m_nLowPassFilter)
            alDeleteFilters(1, &m_nLowPassFilter);
        if (m_nReverbSlot)
            alDeleteAuxiliaryEffectSlots(1, &m_nReverbSlot);
        if (m_nReverbEffect)
            alDeleteEffects(1, &m_nReverbEffect);
        m_nReverbSlot = m_nReverbEffect = m_nLowPassFilter = m_nEchoEffect = m_nEchoSlot = 0;
    }

    s_bDefaultDeviceChanged = false;
    s_pEventCallback = (LPALCEVENTCALLBACKSOFT)alcGetProcAddress(pDevice, "alcEventCallbackSOFT");
    s_pEventControl = (LPALCEVENTCONTROLSOFT)alcGetProcAddress(pDevice, "alcEventControlSOFT");
    s_pReopenDevice = (LPALCREOPENDEVICESOFT)alcGetProcAddress(pDevice, "alcReopenDeviceSOFT");
    if (s_pEventCallback && s_pEventControl)
    {
        s_pEventCallback(DeviceEventCallback, NULL);
        s_pEventControl(1, s_aDeviceEvents, ALC_TRUE);
    }

    PrintDevice(pDevice);
    return true;
}

void CAEAudioMixer::SetHrtf(bool bOn)
{
    ALCint hrtf = bOn ? ALC_TRUE : ALC_FALSE;
    if (!m_pDevice || m_aAttributes[3] == hrtf)
        return;
    m_aAttributes[3] = hrtf;
    alcResetDeviceSOFT((ALCdevice*)m_pDevice, (const ALCint*)m_aAttributes);
}

void CAEAudioMixer::Service()
{
    ZoneScopedN("CAEAudioMixer::Service");

    if (!m_pDevice || !s_bDefaultDeviceChanged.exchange(false))
        return;
    if (s_pReopenDevice && s_pReopenDevice((ALCdevice*)m_pDevice, NULL, (const ALCint*)m_aAttributes))
        PrintDevice((ALCdevice*)m_pDevice);
}

// the buffers still alive (the smooth fade thread's) are freed with the device
void CAEAudioMixer::Shutdown()
{
    if (!m_pDevice)
        return;

    for (size_t i = 0; i < m_Buffers.size(); i++)
        delete m_Buffers[i];
    m_Buffers.clear();

    if (m_nReverbSlot)
    {
        alDeleteAuxiliaryEffectSlots(1, &m_nEchoSlot);
        alDeleteEffects(1, &m_nEchoEffect);
        alDeleteFilters(1, &m_nLowPassFilter);
        alDeleteAuxiliaryEffectSlots(1, &m_nReverbSlot);
        alDeleteEffects(1, &m_nReverbEffect);
        m_nReverbSlot = m_nReverbEffect = m_nLowPassFilter = m_nEchoEffect = m_nEchoSlot = 0;
    }

    if (s_pEventCallback && s_pEventControl)
    {
        s_pEventControl(1, s_aDeviceEvents, ALC_FALSE);
        s_pEventCallback(NULL, NULL);
    }

    alcMakeContextCurrent(NULL);
    alcDestroyContext((ALCcontext*)m_pContext);
    m_pContext = NULL;
    alcCloseDevice((ALCdevice*)m_pDevice);
    m_pDevice = NULL;
}

// loaded into the slot again for a change to apply
static void LoadReverb(ALuint effect, ALuint slot, const EFXEAXREVERBPROPERTIES& props)
{
    alEffectf(effect, AL_EAXREVERB_DENSITY, props.flDensity);
    alEffectf(effect, AL_EAXREVERB_DIFFUSION, props.flDiffusion);
    alEffectf(effect, AL_EAXREVERB_GAIN, props.flGain);
    alEffectf(effect, AL_EAXREVERB_GAINHF, props.flGainHF);
    alEffectf(effect, AL_EAXREVERB_GAINLF, props.flGainLF);
    alEffectf(effect, AL_EAXREVERB_DECAY_TIME, props.flDecayTime);
    alEffectf(effect, AL_EAXREVERB_DECAY_HFRATIO, props.flDecayHFRatio);
    alEffectf(effect, AL_EAXREVERB_DECAY_LFRATIO, props.flDecayLFRatio);
    alEffectf(effect, AL_EAXREVERB_REFLECTIONS_GAIN, props.flReflectionsGain);
    alEffectf(effect, AL_EAXREVERB_REFLECTIONS_DELAY, props.flReflectionsDelay);
    alEffectfv(effect, AL_EAXREVERB_REFLECTIONS_PAN, props.flReflectionsPan);
    alEffectf(effect, AL_EAXREVERB_LATE_REVERB_GAIN, props.flLateReverbGain);
    alEffectf(effect, AL_EAXREVERB_LATE_REVERB_DELAY, props.flLateReverbDelay);
    alEffectfv(effect, AL_EAXREVERB_LATE_REVERB_PAN, props.flLateReverbPan);
    alEffectf(effect, AL_EAXREVERB_ECHO_TIME, props.flEchoTime);
    alEffectf(effect, AL_EAXREVERB_ECHO_DEPTH, props.flEchoDepth);
    alEffectf(effect, AL_EAXREVERB_MODULATION_TIME, props.flModulationTime);
    alEffectf(effect, AL_EAXREVERB_MODULATION_DEPTH, props.flModulationDepth);
    alEffectf(effect, AL_EAXREVERB_AIR_ABSORPTION_GAINHF, props.flAirAbsorptionGainHF);
    alEffectf(effect, AL_EAXREVERB_HFREFERENCE, props.flHFReference);
    alEffectf(effect, AL_EAXREVERB_LFREFERENCE, props.flLFReference);
    alEffectf(effect, AL_EAXREVERB_ROOM_ROLLOFF_FACTOR, props.flRoomRolloffFactor);
    alEffecti(effect, AL_EAXREVERB_DECAY_HFLIMIT, props.iDecayHFLimit);
    alAuxiliaryEffectSloti(slot, AL_EFFECTSLOT_EFFECT, effect);
}

void CAEAudioMixer::SetReverb(const tAEReverb& reverb)
{
    ZoneScopedN("CAEAudioMixer::SetReverb");

    if (!m_nReverbSlot)
        return;

    EFXEAXREVERBPROPERTIES props = EFX_REVERB_PRESET_GENERIC;
    props.flGain = reverb.fGain;
    props.flDecayTime = reverb.fDecayTime;
    props.flDecayHFRatio = reverb.fDecayHFRatio;
    props.flReflectionsGain = reverb.fReflectionsGain;
    props.flReflectionsDelay = reverb.fReflectionsDelay;
    props.flLateReverbDelay = reverb.fLateReverbDelay;
    props.flDensity = reverb.fDensity;
    LoadReverb(m_nReverbEffect, m_nReverbSlot, props);

    alEffectf(m_nEchoEffect, AL_ECHO_DELAY, reverb.fEchoDelay);
    alEffectf(m_nEchoEffect, AL_ECHO_LRDELAY, reverb.fEchoLRDelay);
    alAuxiliaryEffectSloti(m_nEchoSlot, AL_EFFECTSLOT_EFFECT, m_nEchoEffect);
    m_fEchoGain = reverb.fEchoGain;
    alAuxiliaryEffectSlotf(m_nEchoSlot, AL_EFFECTSLOT_GAIN, m_bMuted ? 0.0f : m_fEchoGain);
}

void CAEAudioMixer::SetUnderwaterReverb()
{
    if (!m_nReverbSlot)
        return;

    EFXEAXREVERBPROPERTIES props = EFX_REVERB_PRESET_UNDERWATER;
    props.flGain = VolumeToGain(-1200);
    LoadReverb(m_nReverbEffect, m_nReverbSlot, props);

    m_fEchoGain = 0.0f;
    alAuxiliaryEffectSlotf(m_nEchoSlot, AL_EFFECTSLOT_GAIN, 0.0f);
}

// the listener's gain doesn't reach the reverb's tail, the slot is muted too
void CAEAudioMixer::SetMuted(bool bMuted)
{
    if (!m_pContext)
        return;
    m_bMuted = bMuted;
    alListenerf(AL_GAIN, bMuted ? 0.0f : 1.0f);
    if (m_nReverbSlot)
    {
        alAuxiliaryEffectSlotf(m_nReverbSlot, AL_EFFECTSLOT_GAIN, bMuted ? 0.0f : 1.0f);
        alAuxiliaryEffectSlotf(m_nEchoSlot, AL_EFFECTSLOT_GAIN, bMuted ? 0.0f : m_fEchoGain);
    }
}
