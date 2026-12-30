// the portable audio output in DirectSound's place, on openal soft. The channels keep DirectSound's model: each owns a
// CAESoundBuffer of 16-bit pcm, with a play cursor, volume in hundredths of a decibel, a frequency, a 3D position,
// looping, play and stop, and the engine refills it as before.
//
// a buffer is an openal source playing a callback buffer that reads the buffer's memory at its cursor, so the cursor
// and Write keep DirectSound's meaning: a ring the streaming channel refills behind the cursor, a static sound's loop.
//
// threading: openal's mixer thread calls a buffer's callback under the buffer's own lock, the game, stream and smooth
// fade threads call its methods as they called DirectSound's. No openal call is made under that lock: stopping a source
// waits for the mixer. The sample data may be written without the lock only while the buffer isn't playing
// (SetAudioData's fill); a playing buffer's data goes through Write
#pragma once

#include "../../Core/_types.h"

#include <mutex>

#include <vector>

// GetStatus' bits, as DirectSound's DSBSTATUS_PLAYING and DSBSTATUS_LOOPING
#define AE_BUFFER_STATUS_PLAYING 0x1
#define AE_BUFFER_STATUS_LOOPING 0x4

// the volumes' range in hundredths of a decibel, as DirectSound's DSBVOLUME_MIN and DSBVOLUME_MAX
#define AE_BUFFER_VOLUME_MIN (-10000)
#define AE_BUFFER_VOLUME_MAX 0

#define AE_BUFFER_MAX_EQ_BANDS 2            // the parametric eq bands a buffer can have, as the streaming channel's two DirectSound ParamEq effects

// a buffer's sample format: 16-bit pcm, mono or stereo (WAVEFORMATEX's fields the channels use)
struct tAEWaveFormat
{
    uint16 nChannels;
    uint32 nSamplesPerSec;
    uint32 nAvgBytesPerSec;
    uint16 nBlockAlign;
    uint16 wBitsPerSample;
};

// a peaking eq band, as DirectSound's DSFXParamEq: centre in Hz, bandwidth in semitones, gain in dB
struct tAEParamEq
{
    float fCenter;
    float fBandwidth;
    float fGain;
};

struct tAEPeakFilter
{
    float b0, b1, b2, a1, a2;
    float z1[2], z2[2];
};

// the eax reverb's properties the listener's surroundings set, the rest being its generic environment's
struct tAEReverb
{
    float fGain;
    float fDecayTime;
    float fDecayHFRatio;
    float fReflectionsGain;
    float fReflectionsDelay;
    float fLateReverbDelay;
    float fDensity;
    // the echo effect's: a far wall's or hillside's single echo
    float fEchoGain;
    float fEchoDelay;
    float fEchoLRDelay;
};

class CAEAudioMixer;

// one playback voice, in IDirectSoundBuffer's place. Reference counted as DirectSound's were: the smooth fade thread
// keeps a buffer alive while it fades it out
class CAESoundBuffer
{
    friend class CAEAudioMixer;

    long m_nRefs;
    uint8* m_pData;
    uint32 m_nBytes;
    uint32 m_nLoopBytes;            // the whole frames' bytes
    uint32 m_nLoopStart;
    uint16 m_nChannels;
    uint32 m_nSampleRate;
    bool m_b3D;
    int32 m_nVolume;
    float m_aPosition[3];
    uint32 m_nSource;            // ALuint
    uint32 m_nBuffer;            // ALuint

    std::mutex m_Lock;
    uint32 m_nCursor;
    bool m_bLooping;
    bool m_bEnded;            // a sound that isn't looped has been read to its end, the source plays out what it was given
    bool m_bEQEnabled;
    float m_fLowPassGain;
    float m_fLowPassGainHF;
    float m_fRadius;
    tAEParamEq m_EQ[AE_BUFFER_MAX_EQ_BANDS];
    tAEPeakFilter m_EQFilters[AE_BUFFER_MAX_EQ_BANDS];

    CAESoundBuffer(uint32 numBytes, uint16 numChannels, uint32 sampleRate, bool b3D, const void* pData);
    ~CAESoundBuffer();
    bool CreateSource();
    void UpdateEQ();
    int32 Read(void* pOut, int32 numBytes);
    static int32 Callback(void* pUser, void* pOut, int32 numBytes) noexcept;

public:
    // a stopped buffer with a copy of the data, silent without it, or NULL without a mixer
    static CAESoundBuffer* Create(uint32 numBytes, const tAEWaveFormat& format, bool b3D, const void* pData = NULL);

    long AddRef();
    long Release();

    uint32 GetSize()
    {
        return m_nBytes;
    }
    void Write(uint32 offset, const void* pSrc, uint32 numBytes);            // copies to the sample data under the lock, clipped to the buffer

    void SetLoopStart(uint32 offset);            // a looped sound plays its start once, then loops from here
    void Play(bool bLooping);
    void Stop();
    uint32 GetStatus();
    int32 GetVolume();
    void SetVolume(int32 volume);
    void SetFrequency(uint32 frequency);
    uint32 GetCurrentPosition();
    void SetCurrentPosition(uint32 offset);
    void SetPosition(float x, float y, float z);            // the source's position relative to the listener, for 3D buffers: x right, y forward, z up
    void SetRadius(float radius);                           // a 3D buffer's size in metres: nearer than it the sound comes from all around, 0 for a point
    void SetEQ(bool bEnabled, const tAEParamEq* pBands);
    void SetReverbSend(bool bOn);            // a 3D buffer's send to the reverb, on from the start as EAX's default source room
    // the direct sound's low pass, the reverb's send not: its gain and its high frequencies' further gain, 1 for none
    void SetLowPass(float gain, float gainHF);
};

class CAEAudioMixer
{
    friend class CAESoundBuffer;

    std::mutex m_Mutex;
    std::vector<CAESoundBuffer*> m_Buffers;
    void* m_pDevice;                    // ALCdevice
    void* m_pContext;                   // ALCcontext
    uint32 m_nReverbEffect;             // ALuint
    uint32 m_nReverbSlot;               // ALuint
    uint32 m_nLowPassFilter;            // ALuint, its settings copied into a source as it's set
    uint32 m_nEchoEffect;               // ALuint
    uint32 m_nEchoSlot;                 // ALuint, the sources' second send
    float m_fEchoGain;
    bool m_bMuted;
    int32 m_aAttributes[7];            // ALCint, the context's, to reopen the device with

public:
    CAEAudioMixer();
    ~CAEAudioMixer();
    bool Initialise(uint32 sampleRate);
    void Shutdown();
    bool IsInitialised()
    {
        return m_pDevice != NULL;
    }
    void SetMuted(bool bMuted);            // muted, everything plays on (buffers play out, the stream drains) but the output is silence
    void SetHrtf(bool bOn);                // the device is reset with it, the sources staying
    // on the game thread: a change of the system's default device moves the output to it, the sources, buffers and
    // reverb going along
    void Service();
    void SetReverb(const tAEReverb& reverb);
    void SetUnderwaterReverb();
};

extern CAEAudioMixer AEAudioMixer;
