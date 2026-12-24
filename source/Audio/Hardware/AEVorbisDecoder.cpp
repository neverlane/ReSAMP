// the Ogg Vorbis decoder, for the radio's streams and the user's tracks, through vorbisfile
#include "AEVorbisDecoder.h"

#include "AEDataStream.h"

#include <tracy/Tracy.hpp>

size_t vorbisReadCB(void* ptr, size_t size, size_t nmemb, void* datasource);
int vorbisSeekCB(void* datasource, ogg_int64_t offset, int whence);
int vorbisCloseCB(void* datasource);
long vorbisTellCB(void* datasource);

CAEVorbisDecoder::CAEVorbisDecoder(CAEDataStream* dataStream, bool bStream) :
    CAEStreamingDecoder(dataStream), m_bInitialised(false), m_bCheckLength(bStream), m_pDataStream(dataStream), m_pInfo(NULL)
{
    m_pOggFile = NULL;
    m_Callbacks.read_func = vorbisReadCB;
    m_Callbacks.close_func = vorbisCloseCB;
    m_Callbacks.seek_func = vorbisSeekCB;
    m_Callbacks.tell_func = vorbisTellCB;
}

CAEVorbisDecoder::~CAEVorbisDecoder()
{
    if (m_pOggFile)
    {
        ov_clear(m_pOggFile);
        delete m_pOggFile;
    }
}

int CAEVorbisDecoder::GetStreamID()
{
    return m_pDataStream->m_ID;
}

long CAEVorbisDecoder::FillBuffer(void* pBuffer, unsigned long size)
{
    ZoneScopedN("CAEVorbisDecoder::FillBuffer");

    int bitstream = -1;
    unsigned long total = 0;

    while (total < size)
    {
        long read = ov_read(m_pOggFile, (char*)pBuffer + total, size - total, 0, 2, 1, &bitstream);

        if (read <= 0)
            break;
        total += read;
    }
    return total;
}

bool CAEVorbisDecoder::Initialise()
{
    ZoneScopedN("CAEVorbisDecoder::Initialise");

    bool bResult = false;

    m_pOggFile = new OggVorbis_File;
    if (ov_open_callbacks(m_pDataStream, m_pOggFile, NULL, 0, m_Callbacks) == 0)
    {
        m_pInfo = ov_info(m_pOggFile, -1);
        m_bInitialised = true;
        // a user track has to be long enough and stereo, the stream channel plays 16 bit stereo
        if (m_bCheckLength && (GetStreamLengthMs() < 7000 || m_pInfo->channels != 2))
        {
            bResult = false;
            m_bInitialised = false;
        }
        else
        {
            bResult = true;
        }
    }
    return bResult;
}

long CAEVorbisDecoder::GetSampleRate()
{
    if (m_bInitialised)
        return m_pInfo->rate;
    return -1;
}

size_t vorbisReadCB(void* ptr, size_t size, size_t nmemb, void* datasource)
{
    if (!datasource)
        return 0;
    return ((CAEDataStream*)datasource)->FillBuffer(ptr, size * nmemb) / size;
}

int vorbisSeekCB(void* datasource, ogg_int64_t offset, int whence)
{
    if (!datasource)
        return -1;
    return ((CAEDataStream*)datasource)->Seek((long)offset, whence);
}

#pragma warning(disable : 4715)
int vorbisCloseCB(void* datasource)
{
    if (!datasource)
        return -1;
    ((CAEDataStream*)datasource)->Close();
    return 0;
}

long vorbisTellCB(void* datasource)
{
    if (!datasource)
        return -1;
    return ((CAEDataStream*)datasource)->GetCurrentPosition();
}

long CAEVorbisDecoder::GetStreamLengthMs()
{
    if (!m_bInitialised)
        return -1;
    return ov_time_total(m_pOggFile, -1) * 1000.0;
}

long CAEVorbisDecoder::GetStreamPlayTimeMs()
{
    if (!m_bInitialised)
        return -1;
    return ov_time_tell(m_pOggFile) * 1000.0;
}

void CAEVorbisDecoder::SetCursor(unsigned long ms)
{
    if (m_bInitialised)
        ov_time_seek(m_pOggFile, ms / 1000.0f);
}
