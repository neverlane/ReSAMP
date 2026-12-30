// sa-mp's internet audio streams (AudioStream.h): libcurl downloads, dr_libs and vorbisfile decode, and an openal
// source plays the pcm, in bass' place
#include "AudioStream.h"

#include "../App/App.h"
#include "../App/Skeleton.h"
#include "../Core/Charset.h"
#include "../Core/Threading/Thread.h"
#include "../FrontEnd/Frontend.h"
#include "../GUI/ClientConfig.h"
#include "../GUI/DXUT/FontRender.h"
#include "../GUI/DXUT/GuiBase.h"
#include "../GUI/Gui.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PlayerSlots.h"
#include "AudioEngine.h"
#include "Hardware/AEAudioMixer.h"
#include "Radio/RadioStations.h"

#ifdef PLATFORM_WINDOWS
// curl.h skips winsock2 under the project's _WINSOCKAPI_ (which keeps windows.h off winsock.h)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#define AL_ALEXT_PROTOTYPES
#include <AL/al.h>
#include <AL/alext.h>
#include <atomic>
#include <chrono>
#include <curl/curl.h>
#include <deque>
#include <dr_flac.h>
#include <dr_mp3.h>
#include <dr_wav.h>
#include <mutex>
#include <thread>
#include <tracy/Tracy.hpp>
#include <vorbis/vorbisfile.h>

#include <memory>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// sa-mp's bass settings: BASS_CONFIG_NET_AGENT and BASS_CONFIG_NET_TIMEOUT
#define STREAM_USER_AGENT "SA-MP/0.3"
#define STREAM_TIMEOUT_MS 10000
#define STREAM_MAX_REDIRECTS 10
// downloaded ahead of the decoder while the pcm ring is full
#define STREAM_BUFFER_BYTES (256 * 1024)
#define PLAYLIST_MAX_BYTES (64 * 1024)
#define PLAYLIST_MAX_DEPTH 3
// the icy header of a shoutcast v1 reply, which curl takes as an http/0.9 body
#define ICY_HEADER_MAX_BYTES (16 * 1024)
// the decoded pcm queued in buffers of BUFFER_MS, and how many fill before playback starts or resumes after an
// underrun
// bass buffered 5 s of the download (BASS_CONFIG_NET_BUFFER) and started at 75% of it
#define BUFFER_MS 100
#define QUEUE_BUFFERS 20
#define PREBUFFER_BUFFERS 10
#define DECODE_FRAMES 2048
#define DECODER_MAX_CHANNELS 8
#define STREAM_TEXT_CHARS 256
#define NET_SOURCE_AHEAD_FRAMES (96 * 1024)
// the least an mp3 read waits for: dr_mp3 asks for 64 kB at once, seconds of a live stream
#define MP3_MIN_READ 4096

static bool s_bInitialised;
static std::atomic<bool> s_bActive;
// the stream's volume as bass' BASS_CONFIG_GVOL_STREAM / 10000, written by the game thread each frame
static std::atomic<float> s_fGain;
static char s_szURL[257];
static CVector s_vecPos;
static float s_fRadius = 50.0f;
static bool s_bUsePos;
static std::mutex s_TextMutex;
static char s_szTitle[STREAM_TEXT_CHARS * UTF8_MAX_CHAR + 1];
static char s_szStation[STREAM_TEXT_CHARS * UTF8_MAX_CHAR + 1];

template <typename T>
static T Min(T a, T b)
{
    return a < b ? a : b;
}

static void SleepMs(int ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

static std::string ToLower(std::string s)
{
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] += 'a' - 'A';
    }
    return s;
}

static std::string Trim(const std::string& s)
{
    size_t start = 0, end = s.size();
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n'))
        start++;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n'))
        end--;
    return s.substr(start, end - start);
}

// radio slider as 0..1, what sa-mp's GetRadioVolume returns
static float GetRadioVolume()
{
    return FrontEndMenuManager.m_PrefsMusicVolume / (float)VOLUME_MAX;
}

// a worker's stop, and its curl multi handle for the stop to wake the poll
struct CStreamControl
{
    std::atomic<bool> m_bStopRequested{false};
    std::mutex m_WakeMutex;
    CURLM* m_pWakeMulti = nullptr;

    void Stop()
    {
        m_bStopRequested = true;
        std::lock_guard<std::mutex> lock(m_WakeMutex);
        if (m_pWakeMulti)
            curl_multi_wakeup(m_pWakeMulti);
    }
};

static CStreamControl s_Control;

// the http download, on the worker thread: curl's multi interface, pumped while the decoder waits for data
class CStreamConnection
{
    CStreamControl& m_Control;
    CURL* m_pEasy;
    CURLM* m_pMulti;
    std::vector<uint8> m_Data;
    size_t m_nReadPos;
    uint64 m_nConsumed;
    uint64 m_nReceived;
    bool m_bDone;
    std::chrono::steady_clock::time_point m_StartTime;
    std::string m_ContentType;
    // a shoutcast v1 reply's "ICY 200 OK" header, in the body
    int m_nIcyState;            // 0 deciding, 1 in the icy header, 2 audio
    std::string m_IcyHeader;
    // icy metadata blocks interleaved with the audio, taken out of it
    curl_slist* m_pHeaders;
    uint32 m_nMetaInt;
    uint32 m_nMetaLeft;
    uint32 m_nMetaSize;
    std::string m_Meta;

    void Reset()
    {
        m_pEasy = nullptr;
        m_pMulti = nullptr;
        m_Data.clear();
        m_nReadPos = 0;
        m_nConsumed = 0;
        m_nReceived = 0;
        m_bDone = true;
        m_ContentType.clear();
        m_nIcyState = 0;
        m_IcyHeader.clear();
        m_pHeaders = nullptr;
        m_nMetaInt = m_nMetaLeft = m_nMetaSize = 0;
        m_Meta.clear();
    }

    bool IsShown()
    {
        return &m_Control == &s_Control;
    }

    // "StreamTitle='artist - title';StreamUrl='...';", padded with zeros
    void ParseMetadata()
    {
        std::string title;
        size_t start = m_Meta.find("StreamTitle='");
        if (start != std::string::npos)
        {
            // deviation: up to the quote too, sa-mp cut a title at a ; of its own
            title = m_Meta.substr(start + strlen("StreamTitle='"));
            title = title.substr(0, title.find("';")).substr(0, STREAM_TEXT_CHARS);
        }
        std::lock_guard<std::mutex> lock(s_TextMutex);
        ServerToUtf8(title.c_str(), s_szTitle, sizeof(s_szTitle));
    }

    void ParseHeader(const std::string& line)
    {
        size_t colon = line.find(':');
        if (colon == std::string::npos)
            return;
        std::string name = ToLower(Trim(line.substr(0, colon)));
        std::string value = Trim(line.substr(colon + 1));
        if (name == "content-type")
        {
            value = ToLower(value);
            m_ContentType = Trim(value.substr(0, value.find(';')));
        }
        else if (name == "icy-metaint")
            m_nMetaInt = (uint32)strtoul(value.c_str(), nullptr, 10);
        else if (name == "icy-name" && IsShown())
        {
            std::lock_guard<std::mutex> lock(s_TextMutex);
            ServerToUtf8(value.substr(0, STREAM_TEXT_CHARS).c_str(), s_szStation, sizeof(s_szStation));
        }
    }

    void AppendAudio(const uint8* pData, size_t size)
    {
        while (size)
        {
            if (m_nMetaSize)
            {
                size_t n = Min<size_t>(size, m_nMetaSize - m_Meta.size());
                m_Meta.append((const char*)pData, n);
                pData += n;
                size -= n;
                if (m_Meta.size() == m_nMetaSize)
                {
                    if (IsShown())
                        ParseMetadata();
                    m_Meta.clear();
                    m_nMetaSize = 0;
                }
            }
            else if (!m_nMetaInt)
            {
                m_Data.insert(m_Data.end(), pData, pData + size);
                break;
            }
            else if (!m_nMetaLeft)
            {
                // the metadata's length byte, in 16-byte blocks
                m_nMetaSize = pData[0] * 16;
                m_nMetaLeft = m_nMetaInt;
                pData++;
                size--;
            }
            else
            {
                size_t n = Min<size_t>(size, m_nMetaLeft);
                m_Data.insert(m_Data.end(), pData, pData + n);
                m_nMetaLeft -= (uint32)n;
                pData += n;
                size -= n;
            }
        }
    }

    // false aborts the transfer
    bool AppendBody(const uint8* pData, size_t size)
    {
        if (m_nIcyState == 2)
        {
            AppendAudio(pData, size);
            return true;
        }

        m_IcyHeader.append((const char*)pData, size);
        if (m_nIcyState == 0)
        {
            if (m_IcyHeader.size() < 4)
                return true;
            if (m_IcyHeader.compare(0, 4, "ICY ") != 0)
            {
                std::string body;
                body.swap(m_IcyHeader);
                m_nMetaLeft = m_nMetaInt;
                m_nIcyState = 2;
                AppendAudio((const uint8*)body.data(), body.size());
                return true;
            }
            m_nIcyState = 1;
        }

        size_t end = m_IcyHeader.find("\r\n\r\n");
        size_t skip = 4;
        if (end == std::string::npos)
        {
            end = m_IcyHeader.find("\n\n");
            skip = 2;
        }
        if (end == std::string::npos)
            return m_IcyHeader.size() < ICY_HEADER_MAX_BYTES;

        // the icy reply's headers replace those of any redirect before it
        m_ContentType.clear();
        m_nMetaInt = 0;
        std::string header = m_IcyHeader.substr(0, end);
        std::string body = m_IcyHeader.substr(end + skip);
        m_IcyHeader.clear();
        size_t pos = 0;
        bool bStatus = true;
        while (pos <= header.size())
        {
            size_t eol = header.find('\n', pos);
            if (eol == std::string::npos)
                eol = header.size();
            std::string line = Trim(header.substr(pos, eol - pos));
            if (bStatus)
            {
                if (atoi(line.c_str() + 4) != 200)
                    return false;
                bStatus = false;
            }
            else
                ParseHeader(line);
            pos = eol + 1;
        }
        m_nMetaLeft = m_nMetaInt;
        m_nIcyState = 2;
        AppendAudio((const uint8*)body.data(), body.size());
        return true;
    }

    static size_t OnWrite(char* pData, size_t size, size_t count, void* pUser)
    {
        CStreamConnection* pConn = (CStreamConnection*)pUser;
        size_t bytes = size * count;
        pConn->m_nReceived += bytes;
        return pConn->AppendBody((const uint8*)pData, bytes) ? bytes : 0;
    }

    static size_t OnHeader(char* pData, size_t size, size_t count, void* pUser)
    {
        CStreamConnection* pConn = (CStreamConnection*)pUser;
        size_t bytes = size * count;
        std::string line = Trim(std::string(pData, bytes));
        if (line.compare(0, 5, "HTTP/") == 0)
        {
            pConn->m_ContentType.clear();
            pConn->m_nMetaInt = 0;
        }
        else
            pConn->ParseHeader(line);
        return bytes;
    }

    void Compact()
    {
        if (m_nReadPos >= 64 * 1024 && m_nReadPos * 2 >= m_Data.size())
        {
            m_Data.erase(m_Data.begin(), m_Data.begin() + m_nReadPos);
            m_nReadPos = 0;
        }
    }

public:
    explicit CStreamConnection(CStreamControl& control) : m_Control(control)
    {
        Reset();
    }
    ~CStreamConnection()
    {
        Close();
    }

    bool Open(const char* szURL)
    {
        Close();
        m_pEasy = curl_easy_init();
        m_pMulti = curl_multi_init();
        if (!m_pEasy || !m_pMulti)
        {
            Close();
            return false;
        }

        curl_easy_setopt(m_pEasy, CURLOPT_URL, szURL);
#if LIBCURL_VERSION_NUM >= 0x075500
        curl_easy_setopt(m_pEasy, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(m_pEasy, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
#else
        curl_easy_setopt(m_pEasy, CURLOPT_PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
        curl_easy_setopt(m_pEasy, CURLOPT_REDIR_PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
#endif
        curl_easy_setopt(m_pEasy, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(m_pEasy, CURLOPT_MAXREDIRS, (long)STREAM_MAX_REDIRECTS);
        curl_easy_setopt(m_pEasy, CURLOPT_USERAGENT, STREAM_USER_AGENT);
        curl_easy_setopt(m_pEasy, CURLOPT_CONNECTTIMEOUT_MS, (long)STREAM_TIMEOUT_MS);
        curl_easy_setopt(m_pEasy, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(m_pEasy, CURLOPT_FAILONERROR, 1L);
        // shoutcast v1 replies "ICY 200 OK", which curl only passes on as an http/0.9 body
        curl_easy_setopt(m_pEasy, CURLOPT_HTTP09_ALLOWED, 1L);
        // a revocation server that can't be reached doesn't fail the stream (schannel's check)
        curl_easy_setopt(m_pEasy, CURLOPT_SSL_OPTIONS, (long)CURLSSLOPT_REVOKE_BEST_EFFORT);
        curl_easy_setopt(m_pEasy, CURLOPT_WRITEFUNCTION, OnWrite);
        curl_easy_setopt(m_pEasy, CURLOPT_WRITEDATA, this);
        curl_easy_setopt(m_pEasy, CURLOPT_HEADERFUNCTION, OnHeader);
        curl_easy_setopt(m_pEasy, CURLOPT_HEADERDATA, this);
        // the title comes in the metadata; a server sending it unasked has its blocks taken out all the same
        if (IsShown())
        {
            m_pHeaders = curl_slist_append(nullptr, "Icy-MetaData: 1");
            curl_easy_setopt(m_pEasy, CURLOPT_HTTPHEADER, m_pHeaders);
        }
#if LIBCURL_VERSION_NUM >= 0x081400
        // the cleanup doesn't wait for a resolver thread stuck in getaddrinfo
        curl_multi_setopt(m_pMulti, CURLMOPT_QUICK_EXIT, 1L);
#endif

        if (curl_multi_add_handle(m_pMulti, m_pEasy) != CURLM_OK)
        {
            Close();
            return false;
        }
        m_bDone = false;
        m_StartTime = std::chrono::steady_clock::now();
        {
            std::lock_guard<std::mutex> lock(m_Control.m_WakeMutex);
            m_Control.m_pWakeMulti = m_pMulti;
        }
        return true;
    }

    void Close()
    {
        if (m_pMulti)
        {
            std::lock_guard<std::mutex> lock(m_Control.m_WakeMutex);
            m_Control.m_pWakeMulti = nullptr;
        }
        if (m_pMulti && m_pEasy)
            curl_multi_remove_handle(m_pMulti, m_pEasy);
        if (m_pEasy)
            curl_easy_cleanup(m_pEasy);
        curl_slist_free_all(m_pHeaders);
        if (m_pMulti)
            curl_multi_cleanup(m_pMulti);
        Reset();
    }

    void Pump(int timeoutMs)
    {
        if (m_bDone)
        {
            SleepMs(timeoutMs);
            return;
        }

        int running = 0;
        curl_multi_perform(m_pMulti, &running);

        CURLMsg* pMsg;
        int left;
        while ((pMsg = curl_multi_info_read(m_pMulti, &left)) != nullptr)
        {
            if (pMsg->msg == CURLMSG_DONE)
                m_bDone = true;
        }
        // as bass' net timeout: no reply in time fails the stream
        if (!m_bDone && !m_nReceived && std::chrono::steady_clock::now() - m_StartTime > std::chrono::milliseconds(STREAM_TIMEOUT_MS))
            m_bDone = true;

        if (!m_bDone && !m_Control.m_bStopRequested)
            curl_multi_poll(m_pMulti, nullptr, 0, timeoutMs, nullptr);
    }

    size_t GetBuffered()
    {
        return m_Data.size() - m_nReadPos;
    }

    const uint8* GetData()
    {
        return m_Data.data() + m_nReadPos;
    }

    const std::string& GetContentType()
    {
        return m_ContentType;
    }

    std::string GetEffectiveURL()
    {
        char* szURL = nullptr;
        if (m_pEasy && curl_easy_getinfo(m_pEasy, CURLINFO_EFFECTIVE_URL, &szURL) == CURLE_OK && szURL)
            return szURL;
        return std::string();
    }

    uint64 GetPosition()
    {
        return m_nConsumed;
    }

    void SetTitle(const char* szArtist, const char* szTitle)
    {
        if (!IsShown())
            return;
        std::string title = szArtist && szTitle ? std::string(szArtist) + " - " + szTitle : szTitle ? szTitle : szArtist ? szArtist : "";
        std::lock_guard<std::mutex> lock(s_TextMutex);
        Utf8Copy(s_szTitle, sizeof(s_szTitle), title.c_str(), STREAM_TEXT_CHARS);
    }

    // waits for numBytes without reading them, returns what's buffered
    size_t Peek(size_t numBytes)
    {
        while (GetBuffered() < numBytes && !m_bDone && !m_Control.m_bStopRequested)
            Pump(50);
        return GetBuffered();
    }

    // waits for minFill bytes (at most numBytes), then reads what's buffered up to numBytes. 0 at the end or a stop
    size_t Read(void* pBuffer, size_t numBytes, size_t minFill)
    {
        size_t need = Min(numBytes, minFill);
        while (GetBuffered() < need && !m_bDone && !m_Control.m_bStopRequested)
            Pump(50);
        if (m_Control.m_bStopRequested)
            return 0;
        size_t n = Min(numBytes, GetBuffered());
        if (n)
            memcpy(pBuffer, GetData(), n);
        m_nReadPos += n;
        m_nConsumed += n;
        Compact();
        return n;
    }

    bool Skip(uint64 numBytes)
    {
        uint8 discard[4096];
        while (numBytes)
        {
            size_t n = Read(discard, (size_t)Min<uint64>(numBytes, sizeof(discard)), sizeof(discard));
            if (!n)
                return false;
            numBytes -= n;
        }
        return true;
    }

    void Idle(int timeoutMs)
    {
        if (GetBuffered() < STREAM_BUFFER_BYTES)
            Pump(timeoutMs);
        else
            SleepMs(timeoutMs);
    }
};

// the decoders' read, seek and tell callbacks: the connection reads forward only
static size_t ConnRead(void* pUserData, void* pBuffer, size_t numBytes)
{
    return ((CStreamConnection*)pUserData)->Read(pBuffer, numBytes, numBytes);
}

static size_t ConnReadMp3(void* pUserData, void* pBuffer, size_t numBytes)
{
    return ((CStreamConnection*)pUserData)->Read(pBuffer, numBytes, MP3_MIN_READ);
}

static bool ConnSeek(void* pUserData, int offset, bool bFromStart)
{
    CStreamConnection* pConn = (CStreamConnection*)pUserData;
    int64 target = bFromStart ? offset : (int64)pConn->GetPosition() + offset;
    if (target < (int64)pConn->GetPosition())
        return false;
    return pConn->Skip((uint64)target - pConn->GetPosition());
}

static drflac_bool32 FlacSeek(void* pUserData, int offset, drflac_seek_origin origin)
{
    return origin != DRFLAC_SEEK_END && ConnSeek(pUserData, offset, origin == DRFLAC_SEEK_SET);
}

static drflac_bool32 FlacTell(void* pUserData, drflac_int64* pCursor)
{
    *pCursor = (drflac_int64)((CStreamConnection*)pUserData)->GetPosition();
    return DRFLAC_TRUE;
}

static drwav_bool32 WavSeek(void* pUserData, int offset, drwav_seek_origin origin)
{
    return origin != DRWAV_SEEK_END && ConnSeek(pUserData, offset, origin == DRWAV_SEEK_SET);
}

static drwav_bool32 WavTell(void* pUserData, drwav_int64* pCursor)
{
    *pCursor = (drwav_int64)((CStreamConnection*)pUserData)->GetPosition();
    return DRWAV_TRUE;
}

static size_t OggRead(void* pBuffer, size_t size, size_t count, void* pUserData)
{
    if (!size)
        return 0;
    return ((CStreamConnection*)pUserData)->Read(pBuffer, size * count, 1) / size;
}

// interleaved f32 frames from the stream; the format may change between reads (a vorbis chain's next link)
class CStreamDecoder
{
public:
    uint32 m_nChannels = 0;
    uint32 m_nSampleRate = 0;

    virtual ~CStreamDecoder() {}
    virtual uint32 Read(float* pOut, uint32 numFrames) = 0;
};

class CMp3Decoder : public CStreamDecoder
{
    drmp3 m_Mp3;
    bool m_bInitialised = false;

public:
    ~CMp3Decoder()
    {
        if (m_bInitialised)
            drmp3_uninit(&m_Mp3);
    }
    bool Init(CStreamConnection* pConn)
    {
        // no seek: the stream can't go back, dr_mp3 then reads past an id3v2 tag
        if (!drmp3_init(&m_Mp3, ConnReadMp3, nullptr, nullptr, nullptr, pConn, nullptr))
            return false;
        m_bInitialised = true;
        m_nChannels = m_Mp3.channels;
        m_nSampleRate = m_Mp3.sampleRate;
        return true;
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        return (uint32)drmp3_read_pcm_frames_f32(&m_Mp3, numFrames, pOut);
    }
};

class CFlacDecoder : public CStreamDecoder
{
    drflac* m_pFlac = nullptr;

public:
    ~CFlacDecoder()
    {
        if (m_pFlac)
            drflac_close(m_pFlac);
    }
    bool Init(CStreamConnection* pConn)
    {
        m_pFlac = drflac_open(ConnRead, FlacSeek, FlacTell, pConn, nullptr);
        if (!m_pFlac)
            return false;
        m_nChannels = m_pFlac->channels;
        m_nSampleRate = m_pFlac->sampleRate;
        return true;
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        return (uint32)drflac_read_pcm_frames_f32(m_pFlac, numFrames, pOut);
    }
};

class CWavDecoder : public CStreamDecoder
{
    drwav m_Wav;
    bool m_bInitialised = false;

public:
    ~CWavDecoder()
    {
        if (m_bInitialised)
            drwav_uninit(&m_Wav);
    }
    bool Init(CStreamConnection* pConn)
    {
        if (!drwav_init(&m_Wav, ConnRead, WavSeek, WavTell, pConn, nullptr))
            return false;
        m_bInitialised = true;
        m_nChannels = m_Wav.channels;
        m_nSampleRate = m_Wav.sampleRate;
        return true;
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        return (uint32)drwav_read_pcm_frames_f32(&m_Wav, numFrames, pOut);
    }
};

// ogg vorbis through vorbisfile, unseekable: it follows a chained stream's links, as icecast's track changes
class CVorbisDecoder : public CStreamDecoder
{
    OggVorbis_File m_File;
    bool m_bInitialised = false;
    CStreamConnection* m_pConn = nullptr;
    int m_nLink = 0;

    void ReadComments()
    {
        vorbis_comment* pComment = ov_comment(&m_File, -1);
        if (pComment)
            m_pConn->SetTitle(vorbis_comment_query(pComment, "artist", 0), vorbis_comment_query(pComment, "title", 0));
    }

public:
    ~CVorbisDecoder()
    {
        if (m_bInitialised)
            ov_clear(&m_File);
    }
    bool Init(CStreamConnection* pConn)
    {
        ov_callbacks callbacks = {OggRead, nullptr, nullptr, nullptr};
        if (ov_open_callbacks(pConn, &m_File, nullptr, 0, callbacks) != 0)
            return false;
        m_bInitialised = true;
        vorbis_info* pInfo = ov_info(&m_File, -1);
        if (!pInfo)
            return false;
        m_nChannels = pInfo->channels;
        m_nSampleRate = pInfo->rate;
        m_pConn = pConn;
        ReadComments();
        return true;
    }
    uint32 Read(float* pOut, uint32 numFrames) override
    {
        for (;;)
        {
            float** ppPCM;
            int bitstream;
            long frames = ov_read_float(&m_File, &ppPCM, numFrames, &bitstream);
            if (frames == OV_HOLE)
                continue;
            if (frames <= 0)
                return 0;
            vorbis_info* pInfo = ov_info(&m_File, -1);
            if (!pInfo || pInfo->channels < 1 || pInfo->channels > DECODER_MAX_CHANNELS)
                return 0;
            m_nChannels = pInfo->channels;
            m_nSampleRate = pInfo->rate;
            if (bitstream != m_nLink)
            {
                m_nLink = bitstream;
                ReadComments();
            }
            for (long i = 0; i < frames; i++)
            {
                for (uint32 c = 0; c < m_nChannels; c++)
                    pOut[i * m_nChannels + c] = ppPCM[c][i];
            }
            return (uint32)frames;
        }
    }
};

enum eStreamFormat
{
    STREAM_FORMAT_NONE,
    STREAM_FORMAT_MP3,
    STREAM_FORMAT_VORBIS,
    STREAM_FORMAT_FLAC,
    STREAM_FORMAT_WAV,
    STREAM_FORMAT_PLAYLIST,
};

static bool StartsWithNoCase(const uint8* pData, size_t size, const char* szPrefix)
{
    size_t len = strlen(szPrefix);
    if (size < len)
        return false;
    for (size_t i = 0; i < len; i++)
    {
        char c = (char)pData[i];
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (c != szPrefix[i])
            return false;
    }
    return true;
}

static bool HasPlaylistExtension(const std::string& url)
{
    bool bPlaylist = false;
    CURLU* pURL = curl_url();
    char* szPath = nullptr;
    if (pURL && curl_url_set(pURL, CURLUPART_URL, url.c_str(), 0) == CURLUE_OK && curl_url_get(pURL, CURLUPART_PATH, &szPath, 0) == CURLUE_OK)
    {
        std::string path = ToLower(szPath);
        size_t dot = path.rfind('.');
        std::string ext = dot == std::string::npos ? std::string() : path.substr(dot);
        bPlaylist = ext == ".m3u" || ext == ".m3u8" || ext == ".pls";
        curl_free(szPath);
    }
    if (pURL)
        curl_url_cleanup(pURL);
    return bPlaylist;
}

// by the data's signature, then the content type, as bass probes its formats
static eStreamFormat DetectFormat(CStreamConnection& conn)
{
    size_t size = conn.Peek(64);
    const uint8* pData = conn.GetData();
    if (!size)
        return STREAM_FORMAT_NONE;

    size_t start = 0;
    if (size >= 3 && pData[0] == 0xEF && pData[1] == 0xBB && pData[2] == 0xBF)
        start = 3;

    if (StartsWithNoCase(pData, size, "oggs"))
        return STREAM_FORMAT_VORBIS;
    if (StartsWithNoCase(pData, size, "flac"))
        return STREAM_FORMAT_FLAC;
    if (StartsWithNoCase(pData, size, "riff") || StartsWithNoCase(pData, size, "rifx") || StartsWithNoCase(pData, size, "rf64"))
        return STREAM_FORMAT_WAV;
    if (StartsWithNoCase(pData, size, "id3"))
        return STREAM_FORMAT_MP3;
    if (StartsWithNoCase(pData + start, size - start, "[playlist]") || StartsWithNoCase(pData + start, size - start, "#extm3u"))
        return STREAM_FORMAT_PLAYLIST;

    const std::string& type = conn.GetContentType();
    if (type.find("mpegurl") != std::string::npos || type.find("scpls") != std::string::npos || type.find("x-pls") != std::string::npos)
        return STREAM_FORMAT_PLAYLIST;
    if (type == "audio/mpeg" || type == "audio/mp3" || type == "audio/mpeg3" || type == "audio/x-mpeg" || type == "audio/mpg")
        return STREAM_FORMAT_MP3;
    if (type == "audio/ogg" || type == "application/ogg" || type == "audio/vorbis" || type == "audio/x-ogg")
        return STREAM_FORMAT_VORBIS;
    if (type == "audio/flac" || type == "audio/x-flac")
        return STREAM_FORMAT_FLAC;
    if (type == "audio/wav" || type == "audio/x-wav" || type == "audio/wave" || type == "audio/vnd.wave")
        return STREAM_FORMAT_WAV;
#pragma todo("audio streams: aac (aacp) and opus streams, which no decoder here reads")
    if (type.find("aac") != std::string::npos || type.find("mp4") != std::string::npos || type.find("opus") != std::string::npos)
        return STREAM_FORMAT_NONE;

    // a bare m3u: text with a url in it, or text named as a playlist
    bool bText = true;
    for (size_t i = start; i < size && bText; i++)
        bText = pData[i] >= 0x20 || pData[i] == '\r' || pData[i] == '\n' || pData[i] == '\t';
    if (bText && (std::string((const char*)pData + start, size - start).find("://") != std::string::npos || HasPlaylistExtension(conn.GetEffectiveURL())))
        return STREAM_FORMAT_PLAYLIST;

    // a live mp3 stream starts anywhere in a frame, dr_mp3 finds the next sync
    return STREAM_FORMAT_MP3;
}

// the playlist's first entry (pls' first FileN, m3u's first non-comment line), resolved against the playlist's url
static std::string ParsePlaylist(const std::string& text, const std::string& baseURL)
{
    bool bPls = ToLower(text).find("[playlist]") != std::string::npos;
    std::string entry;
    size_t pos = 0;
    while (pos < text.size() && entry.empty())
    {
        size_t eol = text.find('\n', pos);
        if (eol == std::string::npos)
            eol = text.size();
        std::string line = Trim(text.substr(pos, eol - pos));
        pos = eol + 1;
        if (line.size() >= 3 && (uint8)line[0] == 0xEF && (uint8)line[1] == 0xBB && (uint8)line[2] == 0xBF)
            line = Trim(line.substr(3));
        if (line.empty())
            continue;
        if (bPls)
        {
            size_t eq = line.find('=');
            if (eq != std::string::npos && ToLower(line.substr(0, 4)) == "file")
                entry = Trim(line.substr(eq + 1));
        }
        else if (line[0] != '#')
            entry = line;
    }
    if (entry.empty())
        return entry;

    std::string url = entry;
    CURLU* pURL = curl_url();
    if (pURL)
    {
        char* szURL = nullptr;
        if ((baseURL.empty() || curl_url_set(pURL, CURLUPART_URL, baseURL.c_str(), 0) == CURLUE_OK) && curl_url_set(pURL, CURLUPART_URL, entry.c_str(), 0) == CURLUE_OK &&
            curl_url_get(pURL, CURLUPART_URL, &szURL, 0) == CURLUE_OK)
        {
            url = szURL;
            curl_free(szURL);
        }
        curl_url_cleanup(pURL);
    }
    return url;
}

static CStreamDecoder* CreateDecoder(eStreamFormat format, CStreamConnection& conn)
{
    CStreamDecoder* pDecoder = nullptr;
    bool bOk = false;
    switch (format)
    {
        case STREAM_FORMAT_MP3:
        {
            CMp3Decoder* p = new CMp3Decoder;
            pDecoder = p;
            bOk = p->Init(&conn);
            break;
        }
        case STREAM_FORMAT_VORBIS:
        {
            CVorbisDecoder* p = new CVorbisDecoder;
            pDecoder = p;
            bOk = p->Init(&conn);
            break;
        }
        case STREAM_FORMAT_FLAC:
        {
            CFlacDecoder* p = new CFlacDecoder;
            pDecoder = p;
            bOk = p->Init(&conn);
            break;
        }
        case STREAM_FORMAT_WAV:
        {
            CWavDecoder* p = new CWavDecoder;
            pDecoder = p;
            bOk = p->Init(&conn);
            break;
        }
        default:
            break;
    }
    if (bOk && (pDecoder->m_nChannels < 1 || pDecoder->m_nChannels > DECODER_MAX_CHANNELS || !pDecoder->m_nSampleRate))
        bOk = false;
    if (!bOk)
    {
        delete pDecoder;
        return nullptr;
    }
    return pDecoder;
}

// the decoded pcm as f32 stereo at the stream's rate on an openal source's queue, openal resampling it. Played
// straight to the speakers at the stream volume
// bass played on its own output device, the stream now mixes with the game's sounds and their clipping
class CStreamOutput
{
    ALuint m_nSource = 0;
    ALuint m_aBuffers[QUEUE_BUFFERS] = {};
    std::vector<ALuint> m_FreeBuffers;
    std::vector<float> m_Pending;
    uint32 m_nSampleRate = 0;

    // takes back the played buffers, follows the volume, and plays once enough is queued: an underrun stops the
    // source, which then buffers again
    void Service(bool bEnded)
    {
        ALint processed = 0;
        alGetSourcei(m_nSource, AL_BUFFERS_PROCESSED, &processed);
        while (processed-- > 0)
        {
            ALuint buffer;
            alSourceUnqueueBuffers(m_nSource, 1, &buffer);
            m_FreeBuffers.push_back(buffer);
        }
        alSourcef(m_nSource, AL_GAIN, s_fGain);

        ALint state = AL_PLAYING;
        ALint queued = 0;
        alGetSourcei(m_nSource, AL_SOURCE_STATE, &state);
        alGetSourcei(m_nSource, AL_BUFFERS_QUEUED, &queued);
        if (state != AL_PLAYING && queued && (bEnded || queued >= PREBUFFER_BUFFERS))
            alSourcePlay(m_nSource);
    }

    // blocks while all the buffers are queued; false on a stop
    bool Queue(CStreamConnection& conn)
    {
        Service(false);
        while (m_FreeBuffers.empty())
        {
            if (s_Control.m_bStopRequested)
                return false;
            conn.Idle(10);
            Service(false);
        }
        ALuint buffer = m_FreeBuffers.back();
        m_FreeBuffers.pop_back();
        alBufferData(buffer, AL_FORMAT_STEREO_FLOAT32, m_Pending.data(), (ALsizei)(m_Pending.size() * sizeof(float)), (ALsizei)m_nSampleRate);
        alSourceQueueBuffers(m_nSource, 1, &buffer);
        m_Pending.clear();
        return true;
    }

public:
    ~CStreamOutput()
    {
        if (m_nSource)
        {
            alSourceStop(m_nSource);
            alSourcei(m_nSource, AL_BUFFER, 0);
            alDeleteSources(1, &m_nSource);
        }
        if (m_aBuffers[0])
            alDeleteBuffers(QUEUE_BUFFERS, m_aBuffers);
    }

    bool Init()
    {
        if (!AEAudioMixer.IsInitialised())
            return false;
        alGetError();
        alGenSources(1, &m_nSource);
        if (alGetError() != AL_NO_ERROR)
        {
            m_nSource = 0;
            return false;
        }
        alGenBuffers(QUEUE_BUFFERS, m_aBuffers);
        if (alGetError() != AL_NO_ERROR)
        {
            m_aBuffers[0] = 0;
            return false;
        }
        m_FreeBuffers.assign(m_aBuffers, m_aBuffers + QUEUE_BUFFERS);
        alSourcei(m_nSource, AL_SOURCE_RELATIVE, AL_TRUE);
        alSourcei(m_nSource, AL_DIRECT_CHANNELS_SOFT, AL_REMIX_UNMATCHED_SOFT);
        alSourcef(m_nSource, AL_GAIN, s_fGain);
        return true;
    }

    // blocks while the queue is full; false on a stop
    bool Write(const float* pFrames, uint32 numFrames, uint32 channels, uint32 sampleRate, CStreamConnection& conn)
    {
        if (sampleRate != m_nSampleRate)
        {
            if (m_nSampleRate && !Drain(conn))
                return false;
            m_nSampleRate = sampleRate;
        }

        uint32 bufferFrames = m_nSampleRate * BUFFER_MS / 1000 + 1;
        for (uint32 i = 0; i < numFrames; i++, pFrames += channels)
        {
            // mono to both sides, past stereo the front left and right
            m_Pending.push_back(pFrames[0]);
            m_Pending.push_back(pFrames[channels > 1 ? 1 : 0]);
            if (m_Pending.size() >= bufferFrames * 2 && !Queue(conn))
                return false;
        }
        return !s_Control.m_bStopRequested;
    }

    // the stream ended, or changed its rate: plays out what's queued. False on a stop
    bool Drain(CStreamConnection& conn)
    {
        if (!m_Pending.empty() && !Queue(conn))
            return false;
        for (;;)
        {
            if (s_Control.m_bStopRequested)
                return false;
            Service(true);
            if (m_FreeBuffers.size() == QUEUE_BUFFERS)
                return true;
            conn.Idle(20);
        }
    }
};

static CStreamDecoder* Connect(std::string url, CStreamConnection& conn, CStreamControl& control)
{
    for (int depth = 0; depth <= PLAYLIST_MAX_DEPTH && !control.m_bStopRequested; depth++)
    {
        if (!conn.Open(url.c_str()))
            break;
        eStreamFormat format = DetectFormat(conn);
        if (format != STREAM_FORMAT_PLAYLIST)
            return CreateDecoder(format, conn);

        std::string text;
        char buffer[4096];
        size_t n;
        while (text.size() < PLAYLIST_MAX_BYTES && (n = conn.Read(buffer, sizeof(buffer), sizeof(buffer))) != 0)
            text.append(buffer, n);
        url = ParsePlaylist(text, conn.GetEffectiveURL());
        conn.Close();
        if (url.empty())
            break;
    }
    return nullptr;
}

static void Worker(std::string url)
{
    {
        CStreamConnection conn(s_Control);
        std::unique_ptr<CStreamDecoder> pDecoder(Connect(url, conn, s_Control));

        if (pDecoder && !s_Control.m_bStopRequested)
        {
            CStreamOutput output;
            if (output.Init())
            {
                std::vector<float> pcm(DECODE_FRAMES * DECODER_MAX_CHANNELS);
                while (!s_Control.m_bStopRequested)
                {
                    uint32 frames = pDecoder->Read(pcm.data(), DECODE_FRAMES);
                    if (!frames || pDecoder->m_nChannels < 1 || pDecoder->m_nChannels > DECODER_MAX_CHANNELS)
                        break;
                    if (!output.Write(pcm.data(), frames, pDecoder->m_nChannels, pDecoder->m_nSampleRate, conn))
                        break;
                }
                if (!s_Control.m_bStopRequested)
                    output.Drain(conn);
            }
        }
    }

    // sa-mp's worker kept its loop (and the radio off) until the stop even after its stream ended, so a
    // server's one-shot join song left the radio dead for the session; here the worker ends with its stream
    s_bActive = false;
}

static bool Init()
{
    if (s_bInitialised)
        return true;
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return false;
    s_bInitialised = true;
    return true;
}

void AudioStreamPlay(const char* szURL, const CVector& vecPos, float fRadius, bool bUsePos)
{
    ZoneScopedN("AudioStreamPlay");

    if (!Init())
        return;
    AudioStreamStop();
    if (GetRadioVolume() <= 0.0f)
        return;
    strncpy(s_szURL, szURL, sizeof(s_szURL) - 1);
    s_szURL[sizeof(s_szURL) - 1] = 0;
    s_vecPos = vecPos;
    s_fRadius = fRadius;
    s_bUsePos = bUsePos;
    s_szTitle[0] = s_szStation[0] = 0;
    // sa-mp.cfg audiomsgoff, toggled by /audiomsg
    if (!(g_pConfig && g_pConfig->GetIntValue("audiomsgoff")) && pChatWindow)
        pChatWindow->AddInfoMessage("Audio stream: %s", s_szURL);
    s_Control.m_bStopRequested = false;
    s_fGain = 0.0f;
    s_bActive = true;
    try
    {
        CThread::Start("Audio url", THREADPRIORITY_NORMAL, Worker, std::string(s_szURL)).detach();
    }
    catch (...)
    {
        s_bActive = false;
    }
}

struct SNetPcmChunk
{
    std::vector<float> m_Samples;
    uint32 m_nFrames;
    uint32 m_nPos;
    uint32 m_nChannels;
    uint32 m_nSampleRate;
};

class CNetAudioSource
{
public:
    CStreamControl m_Control;
    std::mutex m_Mutex;
    std::deque<SNetPcmChunk> m_Chunks;
    uint32 m_nQueuedFrames = 0;
    std::atomic<bool> m_bWorkerDone{false};
    std::atomic<int> m_nRefs{2};

    void Release()
    {
        if (--m_nRefs == 0)
            delete this;
    }
};

static void NetWorker(CNetAudioSource* pSource, std::string url)
{
    {
        CStreamConnection conn(pSource->m_Control);
        std::unique_ptr<CStreamDecoder> pDecoder(Connect(url, conn, pSource->m_Control));
        while (pDecoder && !pSource->m_Control.m_bStopRequested)
        {
            // the download goes on while the game's thread is behind, or paused
            for (;;)
            {
                {
                    std::lock_guard<std::mutex> lock(pSource->m_Mutex);
                    if (pSource->m_nQueuedFrames < NET_SOURCE_AHEAD_FRAMES)
                        break;
                }
                if (pSource->m_Control.m_bStopRequested)
                    break;
                conn.Idle(10);
            }
            if (pSource->m_Control.m_bStopRequested)
                break;

            SNetPcmChunk chunk;
            chunk.m_Samples.resize(DECODE_FRAMES * DECODER_MAX_CHANNELS);
            uint32 frames = pDecoder->Read(chunk.m_Samples.data(), DECODE_FRAMES);
            if (!frames || pDecoder->m_nChannels < 1 || pDecoder->m_nChannels > DECODER_MAX_CHANNELS)
                break;
            chunk.m_Samples.resize(frames * pDecoder->m_nChannels);
            chunk.m_nFrames = frames;
            chunk.m_nPos = 0;
            chunk.m_nChannels = pDecoder->m_nChannels;
            chunk.m_nSampleRate = pDecoder->m_nSampleRate;
            std::lock_guard<std::mutex> lock(pSource->m_Mutex);
            pSource->m_Chunks.push_back(std::move(chunk));
            pSource->m_nQueuedFrames += frames;
        }
    }
    pSource->m_bWorkerDone = true;
    pSource->Release();
}

CNetAudioSource* NetAudioSourceOpen(const char* szURL)
{
    if (!Init())
        return nullptr;
    CNetAudioSource* pSource = new CNetAudioSource;
    try
    {
        CThread::Start("Audio url 3d", THREADPRIORITY_NORMAL, NetWorker, pSource, std::string(szURL)).detach();
    }
    catch (...)
    {
        delete pSource;
        return nullptr;
    }
    return pSource;
}

void NetAudioSourceClose(CNetAudioSource* pSource)
{
    pSource->m_Control.Stop();
    pSource->Release();
}

uint32 NetAudioSourceRead(CNetAudioSource* pSource, float* pOut, uint32 numFrames, uint32& channels, uint32& sampleRate)
{
    std::lock_guard<std::mutex> lock(pSource->m_Mutex);
    if (pSource->m_Chunks.empty() || (pSource->m_nQueuedFrames < numFrames && !pSource->m_bWorkerDone))
        return 0;
    channels = pSource->m_Chunks.front().m_nChannels;
    sampleRate = pSource->m_Chunks.front().m_nSampleRate;
    uint32 total = 0;
    while (total < numFrames && !pSource->m_Chunks.empty())
    {
        SNetPcmChunk& chunk = pSource->m_Chunks.front();
        if (chunk.m_nChannels != channels || chunk.m_nSampleRate != sampleRate)
            break;
        uint32 n = Min(numFrames - total, chunk.m_nFrames - chunk.m_nPos);
        memcpy(pOut + total * channels, chunk.m_Samples.data() + chunk.m_nPos * channels, n * channels * sizeof(float));
        chunk.m_nPos += n;
        total += n;
        pSource->m_nQueuedFrames -= n;
        if (chunk.m_nPos == chunk.m_nFrames)
            pSource->m_Chunks.pop_front();
    }
    return total;
}

bool NetAudioSourceEnded(CNetAudioSource* pSource)
{
    std::lock_guard<std::mutex> lock(pSource->m_Mutex);
    return pSource->m_bWorkerDone && pSource->m_Chunks.empty();
}

// as sa-mp's CAudioStream::Stop, without waiting the worker drops the stream within a tick
void AudioStreamStop(bool bWait)
{
    if (!s_bInitialised || !s_bActive)
        return;
    s_Control.Stop();
    if (bWait)
    {
        while (s_bActive)
            SleepMs(2);
    }
}

void AudioStreamProcess()
{
    ZoneScopedN("AudioStreamProcess");

    if (!s_bActive)
        return;
    // sa-mp's ControlGameRadio keeps the game radio off while a stream plays
    // sa-mp requests station -1, which the radio manager indexes out of its station list; RS_OFF is the
    // same request (no station, no tracks) inside it
    AudioEngine.StartRadio(RS_OFF, 0);
    AudioEngine.StopRadio(nullptr, false);

    // sa-mp's volumes on bass' 0..10000 stream volume: 7000 at full radio, 8000 at a positional stream's centre
    float fRadioVolume = GetRadioVolume();
    float fGain = 0.0f;
    if (!GuiIsMenuVisible() && IsForeground())
    {
        if (s_bUsePos)
        {
            CPlayerPed* pPed = GetLocalPed();
            float fDistance = pPed ? (pPed->GetPosition() - s_vecPos).Magnitude() : s_fRadius;
            if (fDistance < s_fRadius)
                fGain = fRadioVolume * 0.8f * (1.0f - fDistance / s_fRadius);
        }
        else
            fGain = fRadioVolume * 0.7f;
    }
    s_fGain = fGain;
}

void AudioStreamDraw()
{
    if (!s_bActive)
        return;
    char szText[sizeof(s_szTitle) + sizeof(s_szStation) + 3];
    {
        std::lock_guard<std::mutex> lock(s_TextMutex);
        if (!s_szTitle[0] || !s_szStation[0])
            return;
        snprintf(szText, sizeof(szText), "%s - %s", s_szTitle, s_szStation);
    }
    int height = GuiScreenHeight();
    RECT rect = {15, height - 20, GuiScreenWidth(), height + 10};
    pDefaultFont->DrawLittleText(szText, rect, DT_NOCLIP, 0x99ffffff, false);
}
