#include "AESmoothFadeThread.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Threading/Thread.h"
#include "AEAudioChannel.h"
#include "AEAudioMixer.h"
#include "AEAudioUtility.h"

#include <chrono>
#include <tracy/Tracy.hpp>

CAESmoothFadeThread::CAESmoothFadeThread() : m_bInitialised(false), m_bActive(false), m_bPending(false), m_numRequests(0), m_lastRequest(0)
{
    m_currentTime = 0;
    m_nSmoothFades = 0;
}

// a std::thread still running at exit would terminate the process
CAESmoothFadeThread::~CAESmoothFadeThread()
{
    Stop();
    WaitForExit();
}

void CAESmoothFadeThread::InitialiseRequestSlots()
{
    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
        m_fadeRequests[i].oalSource = NULL;
    }
}

void CAESmoothFadeThread::Start()
{
    // std::thread starts here, where the original resumed a thread made suspended in Initialise
    m_bActive = true;
    if (!m_Thread.joinable())
        m_Thread = CThread::Start("Audio fades", THREADPRIORITY_NORMAL, SmoothFadeProc, this);
}

void CAESmoothFadeThread::Stop()
{
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_bActive = false;
    }
    m_Wake.notify_one();
}

void CAESmoothFadeThread::WaitForExit()
{
    if (m_Thread.joinable())
        m_Thread.join();
}

void CAESmoothFadeThread::CancelFade(CAESoundBuffer* oalSource)
{
    if (m_bSmoothFadesDisabled)
        return;

    std::lock_guard<std::mutex> lock(m_Mutex);
    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource == oalSource)
        {
            m_fadeRequests[i].state = AE_FADE_STATE_CANCELLED;
            m_bPending = true;
            m_Wake.notify_one();
        }
    }
}

bool CAESmoothFadeThread::RequestFade(CAESoundBuffer* oalSource, float finishVolume, int16 duration, bool shouldStop)
{
    bool foundSlot;
    float currentVol;
    int slot = 0;
    uint32 status;

    foundSlot = false;

    if (!m_bInitialised || m_bSmoothFadesDisabled)
        return false;

    status = oalSource->GetStatus();
    if (!(status & AE_BUFFER_STATUS_PLAYING))
        return false;

    currentVol = oalSource->GetVolume() * 0.01f;

    if (currentVol == finishVolume || CMaths::Eq(currentVol, finishVolume, 0.01f))
    {
        if (shouldStop)
            oalSource->Stop();

        return true;
    }

    std::lock_guard<std::mutex> lock(m_Mutex);
    // the thread may have slept, its time with it
    m_currentTime = (uint32)CAEAudioUtility::GetCurrentTimeInMilliseconds();
    for (int i = 0; i < m_nSmoothFades; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_IDLE)
        {
            if (!foundSlot)
            {
                foundSlot = true;
                slot = i;
            }
        }
        else if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE)
        {
            if (m_fadeRequests[i].oalSource == oalSource && duration - (m_currentTime - m_fadeRequests[i].timeRequested) > 1)
            {
                slot = i;
                foundSlot = true;
                break;
            }
        }
    }

    if (foundSlot)
    {
        if (m_fadeRequests[slot].state == AE_FADE_STATE_ACTIVE)
        {
            if (m_fadeRequests[slot].shouldStop)
                return true;
        }
        else
        {
            g_numSoundChannelsUsed++;
            oalSource->AddRef();
            m_fadeRequests[slot].oalSource = oalSource;
        }

        m_fadeRequests[slot].currentVol = currentVol;
        m_fadeRequests[slot].startVol = currentVol;
        m_fadeRequests[slot].finishVol = finishVolume;
        m_fadeRequests[slot].volDiff = (finishVolume - currentVol);
        m_fadeRequests[slot].shouldStop = shouldStop;

        // the original's hardware buffers fade in 20 ms: the mixer's are all software ones
        switch (duration)
        {
            case -1:
                duration = 30;
                break;
            case -2:
                duration = 28;
                break;
        }

        m_fadeRequests[slot].duration = duration;
        m_fadeRequests[slot].timeRequested = m_currentTime;
        m_fadeRequests[slot].state = AE_FADE_STATE_ACTIVE;
        m_bPending = true;
        m_Wake.notify_one();
    }

    return foundSlot;
}

void CAESmoothFadeThread::SetBufferVolume(CAESoundBuffer* oalSource, float volume)
{
    if (!m_bSmoothFadesDisabled)
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
        {
            if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource == oalSource)
            {
                if (m_fadeRequests[i].shouldStop)
                    return;

                if (volume == m_fadeRequests[i].finishVol || CMaths::Eq(m_fadeRequests[i].finishVol, volume, 0.01f))
                    return;

                m_fadeRequests[i].state = AE_FADE_STATE_CANCELLED;
                m_bPending = true;
                m_Wake.notify_one();
                break;
            }
        }
    }

    oalSource->SetVolume((int32)(volume * 100.0f));
}

void CAESmoothFadeThread::Service()
{
    ZoneScopedN("CAESmoothFadeThread::Service");

    float currentVol;

    std::lock_guard<std::mutex> lock(m_Mutex);
    m_currentTime = (uint32)CAEAudioUtility::GetCurrentTimeInMilliseconds();
    m_bPending = false;

    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource)
        {
            if (m_currentTime >= m_fadeRequests[i].timeRequested)
            {
                if (m_currentTime - m_fadeRequests[i].timeRequested >= m_fadeRequests[i].duration)
                {
                    currentVol = m_fadeRequests[i].oalSource->GetVolume() * 0.01f;

                    if (m_fadeRequests[i].shouldStop || currentVol == m_fadeRequests[i].currentVol || CMaths::Eq(currentVol, m_fadeRequests[i].currentVol, 0.01f))
                    {
                        m_fadeRequests[i].oalSource->SetVolume((int32)(m_fadeRequests[i].finishVol * 100.0f));

                        if (m_fadeRequests[i].shouldStop)
                            m_fadeRequests[i].oalSource->Stop();
                    }

                    g_numSoundChannelsUsed--;

                    if (m_fadeRequests[i].oalSource)
                        m_fadeRequests[i].oalSource->Release();

                    m_fadeRequests[i].oalSource = NULL;
                    m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
                }
                else
                {
                    float LinearVolDiff = CMaths::Pow(10.0f, m_fadeRequests[i].volDiff / 20.0f) - 1.0f;

                    currentVol = (float)(m_currentTime - m_fadeRequests[i].timeRequested) / m_fadeRequests[i].duration;
                    m_fadeRequests[i].currentVol = m_fadeRequests[i].startVol + CMaths::Log10(currentVol * LinearVolDiff + 1.0f) * 20.0f;
                    m_fadeRequests[i].oalSource->SetVolume((int32)(m_fadeRequests[i].currentVol * 100.0f));
                    m_bPending = true;
                }
            }
            else
                m_bPending = true;
        }
        else if (m_fadeRequests[i].state == AE_FADE_STATE_CANCELLED)
        {
            g_numSoundChannelsUsed--;

            if (m_fadeRequests[i].oalSource)
                m_fadeRequests[i].oalSource->Release();

            m_fadeRequests[i].oalSource = NULL;
            m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
        }
    }
}

void CAESmoothFadeThread::SmoothFadeProc(CAESmoothFadeThread* _this)
{
    while (_this->m_bActive)
    {
        {
            // optimisation: asleep with no fades, rather than waking every millisecond
            std::unique_lock<std::mutex> lock(_this->m_Mutex);
            _this->m_Wake.wait(lock, [_this] { return _this->m_bPending || !_this->m_bActive; });
        }
        _this->Service();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

bool CAESmoothFadeThread::Initialise()
{
    InitialiseRequestSlots();

    m_bSmoothFadesDisabled = false;
    m_bInitialised = true;
    return true;
}
