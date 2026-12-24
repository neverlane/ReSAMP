#pragma once

#include "../../Core/_types.h"

#include <condition_variable>
#include <mutex>
#include <thread>

// the mixer's buffer (AEAudioMixer.h), with its volumes in hundredths of a decibel
class CAESoundBuffer;

#define MAX_SMOOTH_FADE_REQUESTS 64

enum AE_FADE_STATE
{
    AE_FADE_STATE_IDLE,
    AE_FADE_STATE_ACTIVE,
    AE_FADE_STATE_CANCELLED,
};

typedef struct
{
    CAESoundBuffer* oalSource;
    float startVol;
    float finishVol;
    float volDiff;
    float currentVol;
    bool shouldStop;
    uint16 duration;
    AE_FADE_STATE state;
    uint32 timeRequested;
} FadeRequest;

class CAESmoothFadeThread
{
    // a std::thread in place of the original's CreateThread handle and thread id
    std::thread m_Thread;
    // the requests, shared by the game, stream and fade threads
    std::mutex m_Mutex;
    // the thread sleeps on it while no request is active or cancelled
    std::condition_variable m_Wake;
    bool m_bPending;
    FadeRequest m_fadeRequests[MAX_SMOOTH_FADE_REQUESTS];
    bool m_bInitialised;
    bool m_bActive;
    uint16 m_numRequests;
    uint16 m_lastRequest;
    uint32 m_currentTime;
    bool m_bSmoothFadesDisabled;
    int m_nSmoothFades;

public:
    CAESmoothFadeThread();
    ~CAESmoothFadeThread();
    bool Initialise();
    void WaitForExit();
    void Start();
    void Stop();
    bool RequestFade(CAESoundBuffer* oalSource, float finishVolume, int16 duration, bool shouldStop);
    void CancelFade(CAESoundBuffer* oalSource);
    void SetBufferVolume(CAESoundBuffer* oalSource, float volume);
    void SetSmoothFadeLimit(int nSmoothFades)
    {
        m_nSmoothFades = nSmoothFades;
    }

private:
    void InitialiseRequestSlots();
    static void SmoothFadeProc(CAESmoothFadeThread* _this);
    void Service();
};

extern CAESmoothFadeThread AESmoothFadeThread;
