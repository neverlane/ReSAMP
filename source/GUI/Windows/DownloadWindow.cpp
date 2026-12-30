#include "DownloadWindow.h"

#include "../../Core/Timer.h"
#include "../DXUT/DXUTGui.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"

#include <stdio.h>

#define DOWNLOAD_WINDOW_WIDTH 640
#define DOWNLOAD_WINDOW_HEIGHT 300
#define DOWNLOAD_COLUMN_TYPE 180
#define DOWNLOAD_COLUMN_ID 220

CDownloadWindow* pDownloadWindow;

CDownloadWindow::CDownloadWindow() :
    m_pDialog(nullptr), m_pList(nullptr), m_bShown(false), m_nX(0), m_nY(0), m_nCompleted(0), m_nRequested(-1), m_dwSpeedTick(TickCount()), m_dwSpeedBytes(0), m_fSpeed(0.0f)
{}

void CDownloadWindow::ResetDialogControls(CDXUTDialog* dialog)
{
    m_pDialog = dialog;
    if (!dialog)
        return;
    m_pList = new CDXUTListBox(dialog);
    dialog->AddControl(m_pList);
    m_pList->OnInit();
    m_pList->GetElement(0)->TextureColor.Init(0xc8ffffff, 0xc8808080, 0);
    m_pList->SetEnabled(false);
    m_pList->SetVisible(false);
    m_pList->m_nColumnCount = 2;
    m_pList->SetColumnWidth(0, DOWNLOAD_COLUMN_TYPE);
    m_pList->SetColumnWidth(1, DOWNLOAD_COLUMN_ID);
    Recalc();
}

void CDownloadWindow::Recalc()
{
    if (!m_pDialog)
        return;
    m_nX = GuiScreenWidth() / 2 - DOWNLOAD_WINDOW_WIDTH / 2;
    m_nY = GuiScreenHeight() / 2 - DOWNLOAD_WINDOW_HEIGHT / 2;
    m_pDialog->SetSize(DOWNLOAD_WINDOW_WIDTH, DOWNLOAD_WINDOW_HEIGHT);
    m_pDialog->SetCaptionHeight(pDefaultFont->GetTextScreenSize("Y").cy + 4);
    m_pDialog->SetLocation(m_nX, m_nY);
    // the columns' names are above the list
    const int titles = pDefaultFont->GetLittleTextScreenSize("Y").cy;
    m_pList->SetLocation(2, titles + 2);
    m_pList->SetSize(DOWNLOAD_WINDOW_WIDTH - 4, DOWNLOAD_WINDOW_HEIGHT - m_pDialog->GetCaptionHeight() - titles - 4);
}

void CDownloadWindow::Show(int count)
{
    if (!m_pDialog)
        return;
    m_nRequested = count;
    m_pDialog->SetCaptionText("Updating models..");
    m_pDialog->EnableCaption(true);
    m_pDialog->EnableKeyboardInput(false);
    m_pDialog->EnableMouseInput(false);
    m_pDialog->SetVisible(true);
    m_pList->SetVisible(true);
    m_pList->SetEnabled(true);
    Recalc();
    m_bShown = true;
}

void CDownloadWindow::Hide()
{
    if (!m_bShown)
        return;
    m_pDialog->SetVisible(false);
    m_pList->SetVisible(false);
    m_pList->SetEnabled(false);
    m_pList->RemoveAllItems();
    m_records.clear();
    m_nCompleted = 0;
    m_nRequested = -1;
    m_bShown = false;
}

int CDownloadWindow::FindRecord(uint32 id) const
{
    for (size_t i = 0; i < m_records.size(); i++)
        if (m_records[i].id == id)
            return (int)i;
    return -1;
}

void CDownloadWindow::UpdateRecord(uint8 type, uint32 id, uint8 status, uint32 downloaded, uint32 total, int error, const char* detail)
{
    if (!m_bShown)
        return;
    char text[68];
    int row = FindRecord(id);
    if (row == -1)
    {
        row = (int)m_records.size();
        m_records.push_back({id, 0, total});
        m_pList->AddItem(type == 1 ? "Model" : "Texture", (void*)-1, 0xffffffff);
        snprintf(text, sizeof(text), "0x%X", id);
        m_pList->SetSubItemText(row, 0, text);
        m_pList->GetItem(row)->bNoHighlight = true;
        m_pList->SelectItem(row);
    }
    DownloadRecord& record = m_records[row];
    m_dwSpeedBytes += downloaded - record.downloaded;
    record.downloaded = downloaded;
    if (TickCount() - m_dwSpeedTick > 1000)
    {
        m_fSpeed = (float)m_dwSpeedBytes / 1024.0f;
        m_dwSpeedTick = TickCount();
        m_dwSpeedBytes = 0;
    }

    const double percentage = record.total ? downloaded * 100.0 / record.total : 0.0;
    switch (status)
    {
        case STATUS_ERROR:
            if (detail)
                snprintf(text, sizeof(text), "{CC8888}(%d) %.16s..", error, detail);
            else
                snprintf(text, sizeof(text), "{CC8888}Error(%d) %u/%u", error, record.downloaded, record.total);
            break;
        case STATUS_DONE:
            m_nCompleted++;
            snprintf(text, sizeof(text), "{77AA77}%.0f%%", percentage);
            break;
        default:
            snprintf(text, sizeof(text), "%.0f%%", percentage);
            break;
    }
    m_pList->SetSubItemText(row, 1, text);
    if (m_nRequested > 0)
    {
        snprintf(text, sizeof(text), "Updating models.. [%d/%d] (%.2f KB/s)", m_nCompleted, m_nRequested, m_fSpeed);
        m_pDialog->SetCaptionText(text);
    }
}

void CDownloadWindow::Draw()
{
    if (!m_bShown)
        return;
    m_pDialog->OnRender(10.0f);
    RECT rect = {m_nX + 16, m_nY + m_pDialog->GetCaptionHeight() + 3, m_nX + DOWNLOAD_WINDOW_WIDTH, m_nY + DOWNLOAD_WINDOW_HEIGHT};
    pDefaultFont->DrawLittleText("Type", rect, DT_NOCLIP | DT_SINGLELINE, 0xffa9c4e4, true);
    rect.left += DOWNLOAD_COLUMN_TYPE;
    pDefaultFont->DrawLittleText("ID", rect, DT_NOCLIP | DT_SINGLELINE, 0xffa9c4e4, true);
    rect.left += DOWNLOAD_COLUMN_ID;
    pDefaultFont->DrawLittleText("Progress", rect, DT_NOCLIP | DT_SINGLELINE, 0xffa9c4e4, true);
}
