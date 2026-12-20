#include "AEStreamingDecoder.h"

CAEStreamingDecoder::CAEStreamingDecoder(CAEDataStream *dataStream)
{
    m_pStream = dataStream;
    if (dataStream)
        dataStream->Initialise();
}

CAEStreamingDecoder::~CAEStreamingDecoder()
{
    if (m_pStream)
    {
        delete m_pStream;
        m_pStream = NULL;
    }
}
