#pragma once

#include "../WinTypes.h"

#include <vector>

class CDXUTDialog;
class CDXUTListBox;

// custom model / texture download progress (artwork downloads)
struct DownloadRecord
{
    uint32 row;
    uint8 type; // 1 model, else texture
    uint32 id;
    uint8 status; // 0 queued, 1 downloading, 3 failed, 4 done
    uint32 downloaded, total;
};

// samp's download window: a caption with the rate and a type / id / progress list
class CDownloadWindow
{
public:
    std::vector<DownloadRecord> m_records;
    int m_nX, m_nY, m_nWidth, m_nHeight, m_nListHeight;
    CDXUTDialog* m_pDialog;
    CDXUTListBox* m_pList;
    bool m_bVisible;
    int m_nColumnCount;
    char m_szColumnTitles[3][129];
    int m_nColumnWidths[3];
    uint32 m_dwCompleted;
    uint32 m_dwMode;
    uint32 m_dwRateTick, m_dwRateBytes;
    float m_fRate;

    CDownloadWindow();
    ~CDownloadWindow();

    void ResetDialogControls(CDXUTDialog* dialog);
    void ResetFonts();
    void ClearRecords();
    void Show(uint32 mode);
    void Hide();
    void GetRect(RECT* out);
    void Draw();
};

extern CDownloadWindow* pDownloadWindow;
