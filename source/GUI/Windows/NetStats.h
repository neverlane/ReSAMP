#pragma once

#include "../../Core/_types.h"

class CNetStats
{
public:
    bool m_bVisible;

    CNetStats();
    void Draw();
};

// the server's stats (f10): nothing until the server answers, then its last ones, forgotten on close
class CSvrNetStats
{
public:
    bool m_bVisible;

    CSvrNetStats();
    void SetVisible(bool bVisible);            // asks the server on open
    void Draw();

private:
    // the server's stats up to it came before the window opened
    uint32 m_dwOpenSerial;
    uint32 m_dwLastSerial;
    uint32 m_dwLastRequest;
    uint32 m_dwLastBytesSent;
    uint32 m_dwLastBytesReceived;
    uint32 m_dwLastTick;
    uint32 m_dwDownload;
    uint32 m_dwUpload;
};

extern CNetStats* pNetStats;
extern CSvrNetStats* pSvrNetStats;
