#include "AEStreamingDecoder.h"

CAEStreamingDecoder::CAEStreamingDecoder(CAEDataStream* stream)
{
    m_pStream = stream;
    if (stream)
        stream->Initialise();
}

CAEStreamingDecoder::~CAEStreamingDecoder()
{
    if (m_pStream)
    {
        delete m_pStream;
        m_pStream = NULL;
    }
}
