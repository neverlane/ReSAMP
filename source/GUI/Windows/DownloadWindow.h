#pragma once

#include "../WinTypes.h"

#include <vector>

class CDXUTDialog;
class CDXUTListBox;

struct DownloadRecord
{
    uint32 id;
    uint32 downloaded, total;
};

// 0.3.DL's: how the server's models download
class CDownloadWindow
{
public:
    enum
    {
        STATUS_BEGIN = 0,
        STATUS_PROGRESS = 1,
        STATUS_ERROR = 3,
        STATUS_DONE = 4,
    };

    CDownloadWindow();

    void ResetDialogControls(CDXUTDialog* dialog);
    void Recalc();
    bool IsShown() const
    {
        return m_bShown;
    }
    void Show(int count);
    void Hide();
    void UpdateRecord(uint8 type, uint32 id, uint8 status, uint32 downloaded, uint32 total, int error, const char* detail);
    void Draw();

private:
    int FindRecord(uint32 id) const;

    std::vector<DownloadRecord> m_records;            // a list's row each
    CDXUTDialog* m_pDialog;
    CDXUTListBox* m_pList;
    bool m_bShown;
    int m_nX, m_nY;
    int m_nCompleted, m_nRequested;
    uint32 m_dwSpeedTick, m_dwSpeedBytes;
    float m_fSpeed;            // KB/s
};

extern CDownloadWindow* pDownloadWindow;
