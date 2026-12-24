#include "NetStats.h"

#include "../../Core/Platform/platform.h"
#include "../../Core/Timer.h"
#include "../../Network/NetGame.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"

#include <RakNetStatistics.h>

#include <stdio.h>
#include <string.h>

CNetStats* pNetStats;
CSvrNetStats* pSvrNetStats;

static char s_netStatsDisplay[16384];

// samp: title then one DrawText per newline terminated line, no backdrop
static void DrawStatsBox(const char* title, const char* body)
{
    static char line[16384];
    FontSize probe = pDefaultFont->GetTextScreenSize("Y", 0);
    int right = GuiScreenWidth() - 150;
    RECT rtitle = {10, 10, right, 10 + probe.cy};
    pDefaultFont->DrawText(title, rtitle, 0xff8888ee, true);
    int top = 10 + probe.cy, bottom = 10 + probe.cy * 2;
    int used = 0;
    for (const char* text = body; *text && used < (int)sizeof(line) - 1; ++text)
    {
        line[used] = *text;
        if (*text == '\n')
        {
            line[used] = 0;
            RECT rline = {10, top, right, bottom};
            pDefaultFont->DrawText(line, rline, 0xffffffff, true);
            top += probe.cy;
            bottom += probe.cy;
            used = 0;
        }
        else
            ++used;
    }
}

CNetStats::CNetStats() : m_bVisible(FALSE) {}

void CNetStats::Draw()
{
    if (!m_bVisible)
        return;
    s_netStatsDisplay[0] = 0;
    // sa-mp's lines: rates, pools, send rate, streaming memory, process memory, then raknet's
    if (!NetGetStatsHeader(s_netStatsDisplay, sizeof(s_netStatsDisplay)))
        return;
    char line[512];
    uint64_t committed, resident;
    if (GetProcessMemory(&committed, &resident))
    {
        snprintf(line, sizeof(line), "Process Mem: %uKB Working Set: %uKB\n", (unsigned)(committed >> 10), (unsigned)(resident >> 10));
        StrCat(s_netStatsDisplay, line);
    }
    // rates and raknet counters come from the netcode
    static char net[16384];
    NetGetStatisticsString(net, sizeof(net));
    StrCat(s_netStatsDisplay, net);
    DrawStatsBox("Client Network Stats", s_netStatsDisplay);
}

CSvrNetStats::CSvrNetStats() :
    m_bVisible(false), m_dwOpenSerial(0), m_dwLastSerial(0), m_dwLastRequest(0), m_dwLastBytesSent(0), m_dwLastBytesReceived(0), m_dwLastTick(0), m_dwDownload(0), m_dwUpload(0)
{}

void CSvrNetStats::SetVisible(bool bVisible)
{
    if (bVisible && !m_bVisible)
    {
        uint32 tick;
        NetGetServerStats(&m_dwOpenSerial, &tick);
        m_dwLastSerial = m_dwOpenSerial;
        m_dwDownload = 0;
        m_dwUpload = 0;
        NetRequestServerStats();
        m_dwLastRequest = TickCount();
    }
    m_bVisible = bVisible;
}

void CSvrNetStats::Draw()
{
    if (!m_bVisible)
        return;
    uint32 serial, tick;
    const RakNetStatisticsStruct& stats = NetGetServerStats(&serial, &tick);
    if (serial == m_dwOpenSerial)
        return;

    // asked again once a second once the server answers, what it sent last stays until the window closes
    if (TickCount() - m_dwLastRequest >= 1000)
    {
        NetRequestServerStats();
        m_dwLastRequest = TickCount();
    }

    // the server's sent is what came down here
    if (serial != m_dwLastSerial)
    {
        uint32 dwSent = (uint32)(stats.totalBitsSent >> 3);
        uint32 dwReceived = (uint32)(stats.bitsReceived >> 3);
        uint32 elapsed = tick - m_dwLastTick;
        if (m_dwLastSerial != m_dwOpenSerial && elapsed)
        {
            m_dwDownload = (uint32)((uint64_t)(dwSent - m_dwLastBytesSent) * 1000 / elapsed);
            m_dwUpload = (uint32)((uint64_t)(dwReceived - m_dwLastBytesReceived) * 1000 / elapsed);
        }
        m_dwLastBytesSent = dwSent;
        m_dwLastBytesReceived = dwReceived;
        m_dwLastTick = tick;
        m_dwLastSerial = serial;
    }

    snprintf(s_netStatsDisplay, sizeof(s_netStatsDisplay), "Download Rate: %.2f KB/s\nUpload Rate: %.2f KB/s\n", m_dwDownload / 1024.0, m_dwUpload / 1024.0);
    // StatisticsToString has no size parameter
    static char raknet[16384];
    StatisticsToString((RakNetStatisticsStruct*)&stats, raknet, 1);
    StrCat(s_netStatsDisplay, raknet);
    DrawStatsBox("Server Network Stats", s_netStatsDisplay);
}
