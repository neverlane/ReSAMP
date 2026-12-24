#include "DXUTGui.h"

#include "../../App/App.h"
#include "../../App/Input/Keyboard.h"
#include "../../App/Skeleton.h"
#include "../../Core/Charset.h"
#include "../../Core/Platform/platform.h"
#include "FontRender.h"
#include "GuiBase.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>

bool g_dxutScrollDragging;
int g_dxutScrollThumbOffsetY;
bool g_dxutListScrollInitialized;

#define SCROLLBAR_MINTHUMBSIZE 8
#define SCROLLBAR_ARROWCLICK_DELAY 0.33
#define SCROLLBAR_ARROWCLICK_REPEAT 0.05
#define DXUT_MAX_EDITBOXLENGTH 0xFFFF

double CDXUTDialog::s_fTimeRefresh = 0.0f;
CDXUTControl* CDXUTDialog::s_pControlFocus = nullptr;
CDXUTControl* CDXUTDialog::s_pControlPressed = nullptr;
bool CDXUTEditBox::s_bHideCaret;

inline int RectWidth(RECT& rc)
{
    return ((rc).right - (rc).left);
}
inline int RectHeight(RECT& rc)
{
    return ((rc).bottom - (rc).top);
}

// samp never runs dxut's main loop, so DXUTGetTime stays at 0 (no scroll arrow auto repeat, no refresh)
static double DXUTGetTime()
{
    return 0.0;
}

HWND DXUTGetHWND()
{
    return RsGlobal.ps ? (HWND)PSGLOBAL(m_field0) : nullptr;
}

// the cursor is drawn by the gui, nothing to capture
static void DXUTSetCapture() {}
static void DXUTReleaseCapture() {}

DXUTColor::operator uint32() const
{
    uint32 dr = r >= 1.0f ? 0xff : r <= 0.0f ? 0x00 : (uint32)(r * 255.0f + 0.5f);
    uint32 dg = g >= 1.0f ? 0xff : g <= 0.0f ? 0x00 : (uint32)(g * 255.0f + 0.5f);
    uint32 db = b >= 1.0f ? 0xff : b <= 0.0f ? 0x00 : (uint32)(b * 255.0f + 0.5f);
    uint32 da = a >= 1.0f ? 0xff : a <= 0.0f ? 0x00 : (uint32)(a * 255.0f + 0.5f);
    return (da << 24) | (dr << 16) | (dg << 8) | db;
}

// one quad through rw im2d, raster null for untextured
static void DXUTDrawQuad(rw::Raster* raster, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32 topLeft, uint32 topRight, uint32 bottomRight,
                         uint32 bottomLeft)
{
    rw::RWDEVICE::Im2DVertex verts[4];
    GuiSetVertex(verts[0], x0, y0, u0, v0, topLeft);
    GuiSetVertex(verts[1], x1, y0, u1, v0, topRight);
    GuiSetVertex(verts[2], x1, y1, u1, v1, bottomRight);
    GuiSetVertex(verts[3], x0, y1, u0, v1, bottomLeft);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, raster);
    if (raster)
    {
        // id3dxsprite samples linear with mips and clamps
        rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEARMIPLINEAR);
        rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
    }
    rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, verts, 4);
}

// CDXUTDialog

CDXUTDialog::CDXUTDialog()
{
    m_x = 0;
    m_y = 0;
    m_width = 0;
    m_height = 0;

    m_pManager = nullptr;
    m_bVisible = true;
    m_bCaption = false;
    m_bMinimized = false;
    m_wszCaption[0] = 0;
    m_nCaptionHeight = 18;

    m_colorTopLeft = 0;
    m_colorTopRight = 0;
    m_colorBottomLeft = 0;
    m_colorBottomRight = 0;

    m_pCallbackEvent = nullptr;
    m_pCallbackEventUserContext = nullptr;

    m_fTimeLastRefresh = 0;

    m_pControlMouseOver = nullptr;

    m_pNextDialog = this;
    m_pPrevDialog = this;

    m_nDefaultControlID = 0xffff;
    m_bNonUserEvents = false;
    m_bKeyboardInput = false;
    m_bMouseInput = true;
}

CDXUTDialog::~CDXUTDialog()
{
    RemoveAllControls();
    m_Fonts.RemoveAll();
    m_Textures.RemoveAll();
    for (int i = 0; i < m_DefaultElements.GetSize(); i++)
        delete m_DefaultElements.GetAt(i);
    m_DefaultElements.RemoveAll();
}

void CDXUTDialog::Init(CDXUTDialogResourceManager* pManager)
{
    m_pManager = pManager;
    InitDefaultElements();
}

void CDXUTDialog::SetCallback(PCALLBACKDXUTGUIEVENT pCallback, void* pUserContext)
{
    m_pCallbackEvent = pCallback;
    m_pCallbackEventUserContext = pUserContext;
}

void CDXUTDialog::SetCaptionText(const char* text)
{
    Utf8Copy(m_wszCaption, sizeof(m_wszCaption), text, 255);
}

void CDXUTDialog::RemoveAllControls()
{
    if (s_pControlFocus && s_pControlFocus->m_pDialog == this)
        s_pControlFocus = nullptr;
    if (s_pControlPressed && s_pControlPressed->m_pDialog == this)
        s_pControlPressed = nullptr;
    m_pControlMouseOver = nullptr;

    for (int i = 0; i < m_Controls.GetSize(); i++)
        delete m_Controls.GetAt(i);
    m_Controls.RemoveAll();
}

void CDXUTDialog::RemoveControl(int ID)
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl* pControl = m_Controls.GetAt(i);
        if (pControl->GetID() != ID)
            continue;
        if (s_pControlFocus == pControl)
            ClearFocus();
        if (s_pControlPressed == pControl)
            s_pControlPressed = nullptr;
        if (m_pControlMouseOver == pControl)
            m_pControlMouseOver = nullptr;
        delete pControl;
        m_Controls.Remove(i);
        for (int j = i; j < m_Controls.GetSize(); j++)
            m_Controls.GetAt(j)->m_Index = j;
        return;
    }
}

void CDXUTDialog::Refresh()
{
    if (s_pControlFocus)
        s_pControlFocus->OnFocusOut();
    if (m_pControlMouseOver)
        m_pControlMouseOver->OnMouseLeave();

    s_pControlFocus = nullptr;
    s_pControlPressed = nullptr;
    m_pControlMouseOver = nullptr;

    for (int i = 0; i < m_Controls.GetSize(); i++)
        m_Controls.GetAt(i)->Refresh();

    if (m_bKeyboardInput)
        FocusDefaultControl();
}

HRESULT CDXUTDialog::OnRender(float fElapsedTime)
{
    if (m_fTimeLastRefresh < s_fTimeRefresh)
    {
        m_fTimeLastRefresh = DXUTGetTime();
        Refresh();
    }

    if (!m_bVisible)
        return S_OK;

    // the background is a plain colour fan at the dialog's integer coords
    // optimisation: a fully transparent one isn't drawn, the game ui dialog's covers the whole screen
    bool bBackgroundIsVisible = ((m_colorTopLeft | m_colorTopRight | m_colorBottomRight | m_colorBottomLeft) & 0xff000000) != 0;
    if (!m_bMinimized && bBackgroundIsVisible)
        DXUTDrawQuad(nullptr, (float)m_x, (float)m_y, (float)m_x + m_width, (float)m_y + m_height, 0.0f, 0.5f, 1.0f, 1.0f, m_colorTopLeft, m_colorTopRight, m_colorBottomRight,
                     m_colorBottomLeft);

    if (m_bCaption)
    {
        RECT rc = {0, -m_nCaptionHeight, m_width, 0};
        DrawSprite(&m_CapElement, &rc);
        rc.left += 5;
        char output[sizeof(m_wszCaption)];
        StrCopy(output, m_wszCaption);
        DrawTextA(output, &m_CapElement, &rc, false, -1);
    }

    if (!m_bMinimized)
    {
        for (int i = 0; i < m_Controls.GetSize(); i++)
        {
            CDXUTControl* pControl = m_Controls.GetAt(i);
            // focused control is drawn last
            if (pControl == s_pControlFocus)
                continue;
            pControl->Render(fElapsedTime);
        }
        if (s_pControlFocus != nullptr && s_pControlFocus->m_pDialog == this)
            s_pControlFocus->Render(fElapsedTime);
    }
    return S_OK;
}

void CDXUTDialog::SendEvent(UINT nEvent, bool bTriggeredByUser, CDXUTControl* pControl)
{
    if (m_pCallbackEvent == nullptr)
        return;
    if (!bTriggeredByUser && !m_bNonUserEvents)
        return;
    m_pCallbackEvent(nEvent, pControl->GetID(), pControl, m_pCallbackEventUserContext);
}

DXUTFontNode* CDXUTDialog::GetFont(UINT index)
{
    if (m_pManager == nullptr)
        return nullptr;
    return m_pManager->GetFontNode(m_Fonts.GetAt(index));
}

DXUTTextureNode* CDXUTDialog::GetTexture(UINT index)
{
    if (m_pManager == nullptr)
        return nullptr;
    return m_pManager->GetTextureNode(m_Textures.GetAt(index));
}

bool CDXUTDialog::MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    bool bHandled = false;

    if (!m_bVisible)
        return false;
    if (m_bMinimized)
        return false;

    // the focused control gets the first shot
    if (s_pControlFocus && s_pControlFocus->m_pDialog == this && s_pControlFocus->GetEnabled())
    {
        if (s_pControlFocus->MsgProc(uMsg, wParam, lParam))
            return true;
    }

    switch (uMsg)
    {
        case WM_SIZE:
        case WM_MOVE:
        {
            POINT pt = {-1, -1};
            OnMouseMove(pt);
            break;
        }

        case WM_ACTIVATEAPP:
            if (s_pControlFocus && s_pControlFocus->m_pDialog == this && s_pControlFocus->GetEnabled())
            {
                if (wParam)
                    s_pControlFocus->OnFocusIn();
                else
                    s_pControlFocus->OnFocusOut();
            }
            break;

        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYUP:
        {
            if (s_pControlFocus && s_pControlFocus->m_pDialog == this && s_pControlFocus->GetEnabled())
            {
                if (s_pControlFocus->HandleKeyboard(uMsg, wParam, lParam))
                    return true;
            }

            // hotkeys are not checked while an edit box has focus
            if (uMsg == WM_KEYDOWN && (!s_pControlFocus || (s_pControlFocus->GetType() != DXUT_CONTROL_EDITBOX && s_pControlFocus->GetType() != DXUT_CONTROL_IMEEDITBOX)))
            {
                for (int i = 0; i < m_Controls.GetSize(); i++)
                {
                    CDXUTControl* pControl = m_Controls.GetAt(i);
                    if (pControl->GetHotkey() == wParam)
                    {
                        pControl->OnHotkey();
                        return true;
                    }
                }
            }

            if (uMsg == WM_KEYDOWN)
            {
                if (!m_bKeyboardInput)
                    return false;

                switch (wParam)
                {
                    case VK_RIGHT:
                    case VK_DOWN:
                        if (s_pControlFocus != nullptr)
                            return OnCycleFocus(true);
                        break;

                    case VK_LEFT:
                    case VK_UP:
                        if (s_pControlFocus != nullptr)
                            return OnCycleFocus(false);
                        break;

                    case VK_TAB:
                        if (s_pControlFocus == nullptr)
                        {
                            FocusDefaultControl();
                        }
                        else
                        {
                            bool bShiftDown = ((AsyncKeyState(VK_SHIFT) & 0x8000) != 0);
                            return OnCycleFocus(!bShiftDown);
                        }
                        return true;
                }
            }
            break;
        }

        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_MBUTTONDBLCLK:
        case WM_RBUTTONDBLCLK:
        case WM_MOUSEWHEEL:
        {
            if (!m_bMouseInput)
                return false;

            POINT mousePoint = {short(LOWORD(lParam)), short(HIWORD(lParam))};
            mousePoint.x -= m_x;
            mousePoint.y -= m_y;
            if (m_bCaption)
                mousePoint.y -= m_nCaptionHeight;

            if (s_pControlFocus && s_pControlFocus->m_pDialog == this && s_pControlFocus->GetEnabled())
            {
                if (s_pControlFocus->HandleMouse(uMsg, mousePoint, wParam, lParam))
                    return true;
            }

            CDXUTControl* pControl = GetControlAtPoint(mousePoint);
            if (pControl != nullptr && pControl->GetEnabled())
            {
                bHandled = pControl->HandleMouse(uMsg, mousePoint, wParam, lParam);
                if (bHandled)
                    return true;
            }
            else
            {
                // clicking empty space drops this dialog's focus
                if (uMsg == WM_LBUTTONDOWN && s_pControlFocus && s_pControlFocus->m_pDialog == this)
                {
                    s_pControlFocus->OnFocusOut();
                    s_pControlFocus = nullptr;
                }
            }

            switch (uMsg)
            {
                case WM_MOUSEMOVE:
                    OnMouseMove(mousePoint);
                    return false;
            }
            break;
        }
    }
    return false;
}

CDXUTControl* CDXUTDialog::GetControlAtPoint(POINT pt)
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl* pControl = m_Controls.GetAt(i);
        if (pControl == nullptr)
            continue;
        if (pControl->ContainsPoint(pt) && pControl->GetEnabled() && pControl->GetVisible())
            return pControl;
    }
    return nullptr;
}

void CDXUTDialog::OnMouseMove(POINT pt)
{
    CDXUTControl* pControl = GetControlAtPoint(pt);
    if (pControl == m_pControlMouseOver)
        return;
    if (m_pControlMouseOver)
        m_pControlMouseOver->OnMouseLeave();
    m_pControlMouseOver = pControl;
    if (pControl != nullptr)
        m_pControlMouseOver->OnMouseEnter();
}

HRESULT CDXUTDialog::SetDefaultElement(UINT nControlType, UINT iElement, CDXUTElement* pElement)
{
    for (int i = 0; i < m_DefaultElements.GetSize(); i++)
    {
        DXUTElementHolder* pElementHolder = m_DefaultElements.GetAt(i);
        if (pElementHolder->nControlType == nControlType && pElementHolder->iElement == iElement)
        {
            pElementHolder->Element = *pElement;
            return S_OK;
        }
    }
    DXUTElementHolder* pNewHolder = new DXUTElementHolder;
    pNewHolder->nControlType = nControlType;
    pNewHolder->iElement = iElement;
    pNewHolder->Element = *pElement;
    m_DefaultElements.Add(pNewHolder);
    return S_OK;
}

HRESULT CDXUTDialog::InitControl(CDXUTControl* pControl)
{
    if (pControl == nullptr)
        return E_INVALIDARG;

    pControl->m_Index = m_Controls.GetSize();

    for (int i = 0; i < m_DefaultElements.GetSize(); i++)
    {
        DXUTElementHolder* pElementHolder = m_DefaultElements.GetAt(i);
        if (pElementHolder->nControlType == pControl->GetType())
            pControl->SetElement(pElementHolder->iElement, &pElementHolder->Element);
    }
    return pControl->OnInit();
}

HRESULT CDXUTDialog::AddControl(CDXUTControl* pControl)
{
    HRESULT hr = InitControl(pControl);
    if (FAILED(hr))
        return hr;
    return m_Controls.Add(pControl);
}

HRESULT CDXUTDialog::AddIMEEditBox(int id, const char* text, int x, int y, int width, int height, bool isDefault, CDXUTIMEEditBox** created)
{
    CDXUTIMEEditBox* edit = new CDXUTIMEEditBox(this);
    if (created)
        *created = edit;
    HRESULT result = AddControl(edit);
    if (FAILED(result))
        return result;
    edit->SetID(id);
    edit->SetLocation(x, y);
    edit->SetSize(width, height);
    edit->m_bIsDefault = isDefault;
    if (text)
        edit->SetText(text);
    return S_OK;
}

CDXUTControl* CDXUTDialog::GetControl(int ID)
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl* pControl = m_Controls.GetAt(i);
        if (pControl->GetID() == ID)
            return pControl;
    }
    return nullptr;
}

CDXUTControl* CDXUTDialog::GetControl(int ID, UINT nControlType)
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl* pControl = m_Controls.GetAt(i);
        if (pControl->GetID() == ID && pControl->GetType() == nControlType)
            return pControl;
    }
    return nullptr;
}

CDXUTControl* CDXUTDialog::GetNextControl(CDXUTControl* pControl)
{
    int index = pControl->m_Index + 1;
    CDXUTDialog* pDialog = pControl->m_pDialog;
    // wrap into the next dialog in the chain
    while (index >= (int)pDialog->m_Controls.GetSize())
    {
        pDialog = pDialog->m_pNextDialog;
        index = 0;
    }
    return pDialog->m_Controls.GetAt(index);
}

CDXUTControl* CDXUTDialog::GetPrevControl(CDXUTControl* pControl)
{
    int index = pControl->m_Index - 1;
    CDXUTDialog* pDialog = pControl->m_pDialog;
    while (index < 0)
    {
        pDialog = pDialog->m_pPrevDialog;
        if (pDialog == nullptr)
            pDialog = pControl->m_pDialog;
        index = pDialog->m_Controls.GetSize() - 1;
    }
    return pDialog->m_Controls.GetAt(index);
}

void CDXUTDialog::RequestFocus(CDXUTControl* pControl)
{
    if (s_pControlFocus == pControl)
        return;
    if (!pControl->CanHaveFocus())
        return;
    if (s_pControlFocus)
        s_pControlFocus->OnFocusOut();
    pControl->OnFocusIn();
    s_pControlFocus = pControl;
}

HRESULT CDXUTDialog::DrawRect(RECT* pRect, D3DCOLOR color)
{
    RECT rcScreen = *pRect;
    OffsetRect(&rcScreen, m_x, m_y);
    if (m_bCaption)
        OffsetRect(&rcScreen, 0, m_nCaptionHeight);
    float offset = GuiPixelOffset();
    DXUTDrawQuad(nullptr, (float)rcScreen.left + offset, (float)rcScreen.top + offset, (float)rcScreen.right + offset, (float)rcScreen.bottom + offset, 0, 0, 0, 0, color, color,
                 color, color);
    return S_OK;
}

HRESULT CDXUTDialog::DrawSprite(CDXUTElement* pElement, RECT* prcDest)
{
    if (pElement->TextureColor.Current.a == 0)
        return S_OK;

    RECT rcTexture = pElement->rcTexture;
    RECT rcScreen = *prcDest;
    OffsetRect(&rcScreen, m_x, m_y);
    if (m_bCaption)
        OffsetRect(&rcScreen, 0, m_nCaptionHeight);

    DXUTTextureNode* pTextureNode = GetTexture(pElement->iTexture);
    if (pTextureNode == nullptr)
        return E_FAIL;
    if (!pTextureNode->pTexture || !RectWidth(rcTexture) || !RectHeight(rcTexture))
        return S_OK;

    // the sprite is scaled from the texture rect onto the destination rect
    float fScaleX = (float)RectWidth(rcScreen) / RectWidth(rcTexture);
    float fScaleY = (float)RectHeight(rcScreen) / RectHeight(rcTexture);
    float x0 = (float)rcScreen.left, y0 = (float)rcScreen.top;
    float x1 = x0 + RectWidth(rcTexture) * fScaleX, y1 = y0 + RectHeight(rcTexture) * fScaleY;
    float tw = (float)pTextureNode->nRasterWidth, th = (float)pTextureNode->nRasterHeight;
    uint32 color = pElement->TextureColor.Current;
    float offset = GuiPixelOffset();
    DXUTDrawQuad(pTextureNode->pTexture, x0 + offset, y0 + offset, x1 + offset, y1 + offset, rcTexture.left / tw, rcTexture.top / th, rcTexture.right / tw, rcTexture.bottom / th,
                 color, color, color, color);
    return S_OK;
}

HRESULT CDXUTDialog::CalcTextRect(LPCWSTR strText, CDXUTElement* pElement, RECT* prcDest, int nCount)
{
    DXUTFontNode* pFontNode = GetFont(pElement->iFont);
    if (pFontNode == nullptr)
        return E_FAIL;
    uint32 dwTextFormat = pElement->dwTextFormat | DT_CALCRECT;
    // only computing the rect, no sprite
    if (pFontNode->pFont)
        pFontNode->pFont->DrawTextW(false, strText, nCount, prcDest, dwTextFormat, pElement->FontColor.Current);
    return S_OK;
}

HRESULT CDXUTDialog::DrawTextW(LPCWSTR strText, CDXUTElement* pElement, RECT* prcDest, bool bShadow, int nCount)
{
    if (pElement->FontColor.Current.a == 0)
        return S_OK;

    RECT rcScreen = *prcDest;
    OffsetRect(&rcScreen, m_x, m_y);
    if (m_bCaption)
        OffsetRect(&rcScreen, 0, m_nCaptionHeight);

    DXUTFontNode* pFontNode = GetFont(pElement->iFont);
    if (!pFontNode->pFont)
    {
        m_pManager->CreateFont(pElement->iFont);
        return S_OK;
    }
    if (bShadow)
    {
        RECT rcShadow = rcScreen;
        OffsetRect(&rcShadow, 1, 1);
        pFontNode->pFont->DrawTextW(true, strText, nCount, &rcShadow, pElement->dwTextFormat, (uint32)(pElement->FontColor.Current.a * 255) << 24);
    }
    pFontNode->pFont->DrawTextW(true, strText, nCount, &rcScreen, pElement->dwTextFormat, pElement->FontColor.Current);
    return S_OK;
}

HRESULT CDXUTDialog::DrawTextA(const char* strText, CDXUTElement* pElement, RECT* prcDest, bool bShadow, int nCount)
{
    if (pElement->FontColor.Current.a == 0)
        return S_OK;

    RECT rcScreen = *prcDest;
    OffsetRect(&rcScreen, m_x, m_y);
    if (m_bCaption)
        OffsetRect(&rcScreen, 0, m_nCaptionHeight);

    DXUTFontNode* pFontNode = GetFont(pElement->iFont);
    if (!pFontNode->pFont)
    {
        m_pManager->CreateFont(pElement->iFont);
        return S_OK;
    }
    if (bShadow)
    {
        RECT rcShadow = rcScreen;
        OffsetRect(&rcShadow, 1, 1);
        pFontNode->pFont->DrawTextA(true, strText, nCount, &rcShadow, pElement->dwTextFormat, (uint32)(pElement->FontColor.Current.a * 255) << 24);
    }
    pFontNode->pFont->DrawTextA(true, strText, nCount, &rcScreen, pElement->dwTextFormat, pElement->FontColor.Current);
    return S_OK;
}

void CDXUTDialog::SetBackgroundColors(D3DCOLOR colorTopLeft, D3DCOLOR colorTopRight, D3DCOLOR colorBottomLeft, D3DCOLOR colorBottomRight)
{
    m_colorTopLeft = colorTopLeft;
    m_colorTopRight = colorTopRight;
    m_colorBottomLeft = colorBottomLeft;
    m_colorBottomRight = colorBottomRight;
}

void CDXUTDialog::ClearFocus()
{
    if (s_pControlFocus)
    {
        s_pControlFocus->OnFocusOut();
        s_pControlFocus = nullptr;
    }
    DXUTReleaseCapture();
}

void CDXUTDialog::FocusDefaultControl()
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl* pControl = m_Controls.GetAt(i);
        if (pControl->m_bIsDefault)
        {
            ClearFocus();
            s_pControlFocus = pControl;
            s_pControlFocus->OnFocusIn();
            return;
        }
    }
}

bool CDXUTDialog::OnCycleFocus(bool bForward)
{
    if (s_pControlFocus == nullptr || s_pControlFocus->m_pDialog != this)
        return false;

    CDXUTControl* pControl = s_pControlFocus;
    for (int i = 0; i < 0xffff; i++)
    {
        pControl = (bForward) ? GetNextControl(pControl) : GetPrevControl(pControl);
        if (pControl == s_pControlFocus)
            return true;
        if (pControl->m_pDialog->m_bKeyboardInput && pControl->CanHaveFocus())
        {
            s_pControlFocus->OnFocusOut();
            s_pControlFocus = pControl;
            s_pControlFocus->OnFocusIn();
            return true;
        }
    }
    return false;
}

HRESULT CDXUTDialog::SetFont(UINT index, const char* face, LONG height, LONG weight)
{
    for (UINT i = m_Fonts.GetSize(); i <= index; ++i)
        m_Fonts.Add(-1);
    int font = m_pManager->AddFont(face, height, weight);
    m_Fonts.SetAt(index, font);
    return S_OK;
}

HRESULT CDXUTDialog::SetTexture(UINT index, const char* strFilename)
{
    for (UINT i = m_Textures.GetSize(); i <= index; i++)
        m_Textures.Add(-1);
    int iTexture = m_pManager->AddTexture(strFilename);
    m_Textures.SetAt(index, iTexture);
    return S_OK;
}

void CDXUTDialog::InitFont()
{
    int height = FontGetDialogHeight();
    int weight = FontGetWeight();
    SetFont(0, FontGetFace(), height, weight);
    SetFont(1, FontGetFace(), height - 2, weight);
}

void CDXUTDialog::InitDefaultElements()
{
    SetTexture(0, "sampgui.png");
    InitFont();

    CDXUTElement element;
    RECT rect;
    // dxut leaves the element uninitialised, only font state matters for the static
    memset(&element, 0, sizeof(element));
    m_CapElement.SetFont(1, 0xffffffff, 5);
    SetRect(&rect, 17, 269, 241, 287);
    m_CapElement.SetTexture(0, &rect, 0xffffffff);
    m_CapElement.TextureColor.States[DXUT_STATE_NORMAL] = 0xc80a0a0a;
    m_CapElement.FontColor.States[DXUT_STATE_NORMAL] = 0xffd2d2d2;
    m_CapElement.SetFont(1, 0xffd2d2d2, 4);
    m_CapElement.TextureColor.Blend(DXUT_STATE_NORMAL, 10.0f);
    m_CapElement.FontColor.Blend(DXUT_STATE_NORMAL, 10.0f);
    element.SetFont(1, 0xffffffff, 5);
    element.SetFont(1, 0xffbebebe, 0x44);
    element.FontColor.States[DXUT_STATE_DISABLED] = 0xc8c8c8c8;
    SetDefaultElement(DXUT_CONTROL_STATIC, 0, &element);
    SetRect(&rect, 0, 0, 136, 54);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 5);
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xff95b0d0;
    element.TextureColor.States[DXUT_STATE_MOUSEOVER] = 0xffb92228;
    element.FontColor.States[DXUT_STATE_MOUSEOVER] = 0xffffffff;
    element.FontColor.States[DXUT_STATE_NORMAL] = 0xffc8c8c8;
    SetDefaultElement(DXUT_CONTROL_BUTTON, 0, &element);
    SetRect(&rect, 0, 0, 136, 54);
    element.SetTexture(0, &rect, 0xffffff);
    element.TextureColor.States[DXUT_STATE_MOUSEOVER] = 0xffb92228;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0x3c505050;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xc8ffffff;
    SetDefaultElement(DXUT_CONTROL_BUTTON, 1, &element);
    SetRect(&rect, 0, 54, 27, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 4);
    element.FontColor.States[DXUT_STATE_DISABLED] = 0xc8c8c8c8;
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0x96ffffff;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xffffffff;
    SetDefaultElement(DXUT_CONTROL_CHECKBOX, 0, &element);
    SetRect(&rect, 27, 54, 54, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_CHECKBOX, 1, &element);
    SetRect(&rect, 54, 54, 81, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 4);
    element.FontColor.States[DXUT_STATE_DISABLED] = 0xc8c8c8c8;
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0x96ffffff;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xffffffff;
    SetDefaultElement(DXUT_CONTROL_RADIOBUTTON, 0, &element);
    SetRect(&rect, 81, 54, 108, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_RADIOBUTTON, 1, &element);
    SetRect(&rect, 7, 81, 247, 123);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 5);
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_MOUSEOVER] = 0xffb92228;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xffb92228;
    element.TextureColor.States[DXUT_STATE_DISABLED] = 0x46c8c8c8;
    element.FontColor.States[DXUT_STATE_MOUSEOVER] = 0xffffffff;
    element.FontColor.States[DXUT_STATE_PRESSED] = 0xff000000;
    element.FontColor.States[DXUT_STATE_DISABLED] = 0xc8c8c8c8;
    SetDefaultElement(DXUT_CONTROL_COMBOBOX, 0, &element);
    SetRect(&rect, 272, 0, 325, 49);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xff969696;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xff969696;
    element.TextureColor.States[DXUT_STATE_DISABLED] = 0x46ffffff;
    SetDefaultElement(DXUT_CONTROL_COMBOBOX, 1, &element);
    SetRect(&rect, 7, 123, 241, 265);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 0);
    element.TextureColor.Init(0xffb92228, 0xc8808080, 0);
    SetDefaultElement(DXUT_CONTROL_COMBOBOX, 2, &element);
    SetRect(&rect, 7, 266, 241, 289);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 0);
    element.TextureColor.Init(0xffc8c8c8, 0xc8808080, 0);
    SetDefaultElement(DXUT_CONTROL_COMBOBOX, 3, &element);
    SetRect(&rect, 1, 290, 280, 331);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0x96ffffff;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_DISABLED] = 0x46ffffff;
    SetDefaultElement(DXUT_CONTROL_SLIDER, 0, &element);
    SetRect(&rect, 54, 54, 81, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffb92228, 0xff95b0d0, 0);
    element.TextureColor.States[DXUT_STATE_MOUSEOVER] = 0xfff0f0f0;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xffb92228;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xffdcdcdc;
    SetDefaultElement(DXUT_CONTROL_SLIDER, 1, &element);
    SetRect(&rect, 243, 144, 265, 155);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffffffff, 0xffffffff, 0);
    SetDefaultElement(DXUT_CONTROL_SCROLLBAR, 0, &element);
    SetRect(&rect, 243, 124, 265, 144);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffffffff, 0xffffffff, 0);
    SetDefaultElement(DXUT_CONTROL_SCROLLBAR, 1, &element);
    SetRect(&rect, 243, 155, 265, 176);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffffffff, 0xffffffff, 0);
    SetDefaultElement(DXUT_CONTROL_SCROLLBAR, 2, &element);
    SetRect(&rect, 266, 123, 286, 167);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffb92228, 0xff95b0d0, 0);
    SetDefaultElement(DXUT_CONTROL_SCROLLBAR, 3, &element);
    element.SetFont(0, 0xff000000, 4);
    SetRect(&rect, 14, 90, 241, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 0, &element);
    SetRect(&rect, 8, 82, 14, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 1, &element);
    SetRect(&rect, 14, 82, 241, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 2, &element);
    SetRect(&rect, 241, 82, 246, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 3, &element);
    SetRect(&rect, 8, 90, 14, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 4, &element);
    SetRect(&rect, 241, 90, 246, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 5, &element);
    SetRect(&rect, 8, 113, 14, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 6, &element);
    SetRect(&rect, 14, 113, 241, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 7, &element);
    SetRect(&rect, 241, 113, 246, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 8, &element);
    element.SetFont(0, 0xff000000, 4);
    SetRect(&rect, 14, 90, 241, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 0, &element);
    SetRect(&rect, 8, 82, 14, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 1, &element);
    SetRect(&rect, 14, 82, 241, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 2, &element);
    SetRect(&rect, 241, 82, 246, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 3, &element);
    SetRect(&rect, 8, 90, 14, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 4, &element);
    SetRect(&rect, 241, 90, 246, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 5, &element);
    SetRect(&rect, 8, 113, 14, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 6, &element);
    SetRect(&rect, 14, 113, 241, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 7, &element);
    SetRect(&rect, 241, 113, 246, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 8, &element);
    SetRect(&rect, 0, 0, 136, 54);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 5);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 9, &element);
    SetRect(&rect, 13, 124, 241, 265);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(1, 0xffffffff, 0x40);
    SetDefaultElement(DXUT_CONTROL_LISTBOX, 0, &element);
    SetRect(&rect, 17, 269, 241, 287);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(1, 0xffffffff, 0x40);
    element.TextureColor.Init(0xffb92228, 0xc8808080, 0);
    SetDefaultElement(DXUT_CONTROL_LISTBOX, 1, &element);
}

// CDXUTDialogResourceManager

CDXUTDialogResourceManager::CDXUTDialogResourceManager() : m_bDevice(false) {}

CDXUTDialogResourceManager::~CDXUTDialogResourceManager()
{
    OnDestroyDevice();
    for (int i = 0; i < m_FontCache.GetSize(); i++)
        delete m_FontCache.GetAt(i);
    m_FontCache.RemoveAll();
    for (int i = 0; i < m_TextureCache.GetSize(); i++)
        delete m_TextureCache.GetAt(i);
    m_TextureCache.RemoveAll();
}

bool CDXUTDialogResourceManager::MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (CDXUTIMEEditBox::StaticMsgProc(uMsg, wParam, lParam))
        return true;
    return false;
}

HRESULT CDXUTDialogResourceManager::OnCreateDevice()
{
    m_bDevice = true;
    for (int i = 0; i < m_FontCache.GetSize(); ++i)
        CreateFont(i);
    for (int j = 0; j < m_TextureCache.GetSize(); ++j)
        CreateTexture(j);
    InputResetIme();
    return S_OK;
}

void CDXUTDialogResourceManager::OnDestroyDevice()
{
    m_bDevice = false;
    for (int i = 0; i < m_FontCache.GetSize(); i++)
    {
        DXUTFontNode* pFontNode = m_FontCache.GetAt(i);
        delete pFontNode->pFont;
        pFontNode->pFont = nullptr;
    }
    for (int i = 0; i < m_TextureCache.GetSize(); i++)
    {
        DXUTTextureNode* pTextureNode = m_TextureCache.GetAt(i);
        if (pTextureNode->pTexture)
            pTextureNode->pTexture->destroy();
        pTextureNode->pTexture = nullptr;
    }
}

int CDXUTDialogResourceManager::AddFont(const char* face, LONG height, LONG weight)
{
    for (int i = 0; i < m_FontCache.GetSize(); ++i)
    {
        DXUTFontNode* node = m_FontCache.GetAt(i);
        if (!StrNICmp(node->strFace, face, MAX_PATH - 1) && node->nHeight == height && node->nWeight == weight)
            return i;
    }
    DXUTFontNode* node = new DXUTFontNode;
    memset(node, 0, sizeof(DXUTFontNode));
    StrCopy(node->strFace, face);
    node->nHeight = height;
    node->nWeight = weight;
    m_FontCache.Add(node);
    int index = m_FontCache.GetSize() - 1;
    if (m_bDevice)
        CreateFont(index);
    return index;
}

HRESULT CDXUTDialogResourceManager::CreateFont(UINT index)
{
    DXUTFontNode* node = m_FontCache.GetAt(index);
    delete node->pFont;
    node->pFont = new CGuiFont;
    node->pFont->Create(node->nHeight, 0, node->nWeight, FONT_CHARSET_DEFAULT, FONT_QUALITY_DEFAULT, node->strFace);
    // samp wraps every dialog font in CFontWrapper
    node->pFont->SetColorTags(true);
    return S_OK;
}

int CDXUTDialogResourceManager::AddTexture(const char* strFilename)
{
    for (int i = 0; i < m_TextureCache.GetSize(); i++)
    {
        DXUTTextureNode* pTextureNode = m_TextureCache.GetAt(i);
        if (0 == StrNICmp(pTextureNode->strFilename, strFilename, MAX_PATH - 1))
            return i;
    }
    DXUTTextureNode* pNewTextureNode = new DXUTTextureNode();
    memset(pNewTextureNode, 0, sizeof(DXUTTextureNode));
    StrCopy(pNewTextureNode->strFilename, strFilename);
    m_TextureCache.Add(pNewTextureNode);
    int iTexture = m_TextureCache.GetSize() - 1;
    if (m_bDevice)
        CreateTexture(iTexture);
    return iTexture;
}

HRESULT CDXUTDialogResourceManager::CreateTexture(UINT iTexture)
{
    DXUTTextureNode* pTextureNode = m_TextureCache.GetAt(iTexture);
    if (pTextureNode->strFilename[0] == 0)
        return S_OK;
    if (pTextureNode->pTexture)
        return S_OK;
    // D3DXCreateTextureFromFileEx with default sizes, mip chain and filters
    GuiImage image;
    if (!GuiLoadImage(pTextureNode->strFilename, image))
        return E_FAIL;
    pTextureNode->pTexture = GuiCreateRaster(image, true);
    if (!pTextureNode->pTexture)
        return E_FAIL;
    pTextureNode->dwWidth = image.width;
    pTextureNode->dwHeight = image.height;
    pTextureNode->nRasterWidth = pTextureNode->pTexture->width;
    pTextureNode->nRasterHeight = pTextureNode->pTexture->height;
    return S_OK;
}

// DXUTBlendColor / CDXUTElement

void DXUTBlendColor::Init(D3DCOLOR defaultColor, D3DCOLOR disabledColor, D3DCOLOR hiddenColor)
{
    for (int i = 0; i < MAX_CONTROL_STATES; i++)
        States[i] = defaultColor;
    States[DXUT_STATE_DISABLED] = disabledColor;
    States[DXUT_STATE_HIDDEN] = hiddenColor;
    Current = hiddenColor;
}

void DXUTBlendColor::Blend(UINT iState, float fElapsedTime, float fRate)
{
    DXUTColor destColor = States[iState];
    float s = 1.0f - powf(fRate, 30 * fElapsedTime);
    Current.r += s * (destColor.r - Current.r);
    Current.g += s * (destColor.g - Current.g);
    Current.b += s * (destColor.b - Current.b);
    Current.a += s * (destColor.a - Current.a);
}

void CDXUTElement::SetTexture(UINT iTexture, RECT* prcTexture, D3DCOLOR defaultTextureColor)
{
    this->iTexture = iTexture;
    if (prcTexture)
        rcTexture = *prcTexture;
    else
        SetRectEmpty(&rcTexture);
    TextureColor.Init(defaultTextureColor);
}

void CDXUTElement::SetFont(UINT iFont, D3DCOLOR defaultFontColor, uint32 dwTextFormat)
{
    this->iFont = iFont;
    this->dwTextFormat = dwTextFormat;
    FontColor.Init(defaultFontColor);
}

void CDXUTElement::Refresh()
{
    TextureColor.Current = TextureColor.States[DXUT_STATE_HIDDEN];
    FontColor.Current = FontColor.States[DXUT_STATE_HIDDEN];
}

// CDXUTControl

CDXUTControl::CDXUTControl(CDXUTDialog* pDialog)
{
    m_Type = DXUT_CONTROL_BUTTON;
    m_pDialog = pDialog;
    m_ID = 0;
    m_Index = 0;
    m_pUserData = nullptr;
    // dxut leaves the hotkey uninitialised, 0 never matches a key
    m_nHotkey = 0;

    m_bEnabled = true;
    m_bVisible = true;
    m_bMouseOver = false;
    m_bHasFocus = false;
    m_bIsDefault = false;

    // dxut resets the parent here, every subclass assigns it again
    m_pDialog = nullptr;

    m_x = 0;
    m_y = 0;
    m_width = 0;
    m_height = 0;

    memset(&m_rcBoundingBox, 0, sizeof(m_rcBoundingBox));
}

CDXUTControl::~CDXUTControl()
{
    for (int i = 0; i < m_Elements.GetSize(); ++i)
        delete m_Elements[i];
    m_Elements.RemoveAll();
}

void CDXUTControl::SetTextColor(D3DCOLOR Color)
{
    CDXUTElement* pElement = m_Elements.GetSize() ? m_Elements.GetAt(0) : nullptr;
    if (pElement)
        pElement->FontColor.States[DXUT_STATE_NORMAL] = Color;
}

HRESULT CDXUTControl::SetElement(UINT iElement, CDXUTElement* pElement)
{
    if (pElement == nullptr)
        return E_INVALIDARG;
    for (UINT i = m_Elements.GetSize(); i <= iElement; i++)
    {
        CDXUTElement* pNewElement = new CDXUTElement();
        memset(pNewElement, 0, sizeof(CDXUTElement));
        m_Elements.Add(pNewElement);
    }
    *m_Elements.GetAt(iElement) = *pElement;
    return S_OK;
}

void CDXUTControl::Refresh()
{
    m_bMouseOver = false;
    m_bHasFocus = false;
    for (int i = 0; i < m_Elements.GetSize(); i++)
        m_Elements.GetAt(i)->Refresh();
}

void CDXUTControl::UpdateRects()
{
    SetRect(&m_rcBoundingBox, m_x, m_y, m_x + m_width, m_y + m_height);
}

// CDXUTScrollBar

CDXUTScrollBar::CDXUTScrollBar(CDXUTDialog* pDialog)
{
    m_Type = DXUT_CONTROL_SCROLLBAR;
    m_pDialog = pDialog;

    m_bShowThumb = true;

    SetRect(&m_rcUpButton, 0, 0, 0, 0);
    SetRect(&m_rcDownButton, 0, 0, 0, 0);
    SetRect(&m_rcTrack, 0, 0, 0, 0);
    SetRect(&m_rcThumb, 0, 0, 0, 0);
    m_nPosition = 0;
    m_nPageSize = 1;
    m_nStart = 0;
    m_nEnd = 1;
    m_LastMouse.x = m_LastMouse.y = 0;
    m_Arrow = CLEAR;
    m_dArrowTS = 0.0;
}

CDXUTScrollBar::~CDXUTScrollBar() {}

void CDXUTScrollBar::UpdateRects()
{
    CDXUTControl::UpdateRects();

    // the arrows are square, the track fills the rest
    SetRect(&m_rcUpButton, m_rcBoundingBox.left, m_rcBoundingBox.top, m_rcBoundingBox.right, m_rcBoundingBox.top + RectWidth(m_rcBoundingBox));
    SetRect(&m_rcDownButton, m_rcBoundingBox.left, m_rcBoundingBox.bottom - RectWidth(m_rcBoundingBox), m_rcBoundingBox.right, m_rcBoundingBox.bottom);
    SetRect(&m_rcTrack, m_rcUpButton.left, m_rcUpButton.bottom, m_rcDownButton.right, m_rcDownButton.top);
    m_rcThumb.left = m_rcUpButton.left;
    m_rcThumb.right = m_rcUpButton.right;

    UpdateThumbRect();
}

void CDXUTScrollBar::UpdateThumbRect()
{
    if (m_nEnd - m_nStart > m_nPageSize)
    {
        int nThumbHeight = MAX(RectHeight(m_rcTrack) * m_nPageSize / (m_nEnd - m_nStart), SCROLLBAR_MINTHUMBSIZE);
        int nMaxPosition = m_nEnd - m_nStart - m_nPageSize;
        m_rcThumb.top = m_rcTrack.top + (m_nPosition - m_nStart) * (RectHeight(m_rcTrack) - nThumbHeight) / nMaxPosition;
        m_rcThumb.bottom = m_rcThumb.top + nThumbHeight;
        m_bShowThumb = true;
    }
    else
    {
        // no content to scroll
        m_rcThumb.bottom = m_rcThumb.top;
        m_bShowThumb = false;
    }
}

void CDXUTScrollBar::Scroll(int nDelta)
{
    m_nPosition += nDelta;
    Cap();
    UpdateThumbRect();
}

void CDXUTScrollBar::ShowItem(int nIndex)
{
    if (nIndex < 0)
        nIndex = 0;
    if (nIndex >= m_nEnd)
        nIndex = m_nEnd - 1;
    if (m_nPosition > nIndex)
        m_nPosition = nIndex;
    else if (m_nPosition + m_nPageSize <= nIndex)
        m_nPosition = nIndex - m_nPageSize + 1;
    UpdateThumbRect();
}

bool CDXUTScrollBar::HandleKeyboard(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    return false;
}

bool CDXUTScrollBar::HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam)
{
    m_LastMouse = pt;
    switch (uMsg)
    {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        {
            if (PtInRect(&m_rcUpButton, pt))
            {
                DXUTSetCapture();
                if (m_nPosition > m_nStart)
                    --m_nPosition;
                UpdateThumbRect();
                m_Arrow = CLICKED_UP;
                m_dArrowTS = DXUTGetTime();
                return true;
            }
            if (PtInRect(&m_rcDownButton, pt))
            {
                DXUTSetCapture();
                if (m_nPosition + m_nPageSize < m_nEnd)
                    ++m_nPosition;
                UpdateThumbRect();
                m_Arrow = CLICKED_DOWN;
                m_dArrowTS = DXUTGetTime();
                return true;
            }
            if (PtInRect(&m_rcThumb, pt))
            {
                DXUTSetCapture();
                g_dxutScrollThumbOffsetY = pt.y - m_rcThumb.top;
                g_dxutScrollDragging = true;
                return true;
            }
            // a click on the track pages
            if (m_rcThumb.left <= pt.x && m_rcThumb.right > pt.x)
            {
                DXUTSetCapture();
                if (m_rcThumb.top > pt.y && m_rcTrack.top <= pt.y)
                {
                    Scroll(-(m_nPageSize - 1));
                    return true;
                }
                else if (m_rcThumb.bottom <= pt.y && m_rcTrack.bottom > pt.y)
                {
                    Scroll(m_nPageSize - 1);
                    return true;
                }
            }
            break;
        }

        case WM_LBUTTONUP:
        {
            g_dxutScrollDragging = false;
            DXUTReleaseCapture();
            UpdateThumbRect();
            m_Arrow = CLEAR;
            break;
        }

        case WM_MOUSEMOVE:
        {
            if (g_dxutScrollDragging)
            {
                m_rcThumb.bottom += pt.y - g_dxutScrollThumbOffsetY - m_rcThumb.top;
                m_rcThumb.top = pt.y - g_dxutScrollThumbOffsetY;
                if (m_rcThumb.top < m_rcTrack.top)
                    OffsetRect(&m_rcThumb, 0, m_rcTrack.top - m_rcThumb.top);
                else if (m_rcThumb.bottom > m_rcTrack.bottom)
                    OffsetRect(&m_rcThumb, 0, m_rcTrack.bottom - m_rcThumb.bottom);

                int nMaxFirstItem = m_nEnd - m_nStart - m_nPageSize;
                int nMaxThumb = RectHeight(m_rcTrack) - RectHeight(m_rcThumb);
                // dxut divides by these unchecked, a full track would crash
                if (nMaxFirstItem > 0 && nMaxThumb > 0)
                    m_nPosition = m_nStart + (m_rcThumb.top - m_rcTrack.top + nMaxThumb / (nMaxFirstItem * 2)) * nMaxFirstItem / nMaxThumb;
                return true;
            }
            break;
        }
    }
    return false;
}

void CDXUTScrollBar::Render(float fElapsedTime)
{
    // arrow auto repeat, dead in samp since DXUTGetTime never advances
    if (m_Arrow != CLEAR)
    {
        double dCurrTime = DXUTGetTime();
        if (PtInRect(&m_rcUpButton, m_LastMouse))
        {
            switch (m_Arrow)
            {
                case CLICKED_UP:
                    if (SCROLLBAR_ARROWCLICK_DELAY < dCurrTime - m_dArrowTS)
                    {
                        Scroll(-1);
                        m_Arrow = HELD_UP;
                        m_dArrowTS = dCurrTime;
                    }
                    break;
                case HELD_UP:
                    if (SCROLLBAR_ARROWCLICK_REPEAT < dCurrTime - m_dArrowTS)
                    {
                        Scroll(-1);
                        m_dArrowTS = dCurrTime;
                    }
                    break;
                default:
                    break;
            }
        }
        else if (PtInRect(&m_rcDownButton, m_LastMouse))
        {
            switch (m_Arrow)
            {
                case CLICKED_DOWN:
                    if (SCROLLBAR_ARROWCLICK_DELAY < dCurrTime - m_dArrowTS)
                    {
                        Scroll(1);
                        m_Arrow = HELD_DOWN;
                        m_dArrowTS = dCurrTime;
                    }
                    break;
                case HELD_DOWN:
                    if (SCROLLBAR_ARROWCLICK_REPEAT < dCurrTime - m_dArrowTS)
                    {
                        Scroll(1);
                        m_dArrowTS = dCurrTime;
                    }
                    break;
                default:
                    break;
            }
        }
    }

    DXUT_CONTROL_STATE iState = DXUT_STATE_NORMAL;
    if (m_bVisible == false)
        iState = DXUT_STATE_HIDDEN;
    else if (m_bEnabled == false || m_bShowThumb == false)
        iState = DXUT_STATE_DISABLED;
    else if (m_bMouseOver)
        iState = DXUT_STATE_MOUSEOVER;
    else if (m_bHasFocus)
        iState = DXUT_STATE_FOCUS;

    float fBlendRate = (iState == DXUT_STATE_PRESSED) ? 0.0f : 0.8f;

    CDXUTElement* pElement = m_Elements.GetAt(0);
    pElement->TextureColor.Blend(iState, fElapsedTime, fBlendRate);
    m_pDialog->DrawSprite(pElement, &m_rcTrack);

    pElement = m_Elements.GetAt(1);
    pElement->TextureColor.Blend(iState, fElapsedTime, fBlendRate);
    m_pDialog->DrawSprite(pElement, &m_rcUpButton);

    pElement = m_Elements.GetAt(2);
    pElement->TextureColor.Blend(iState, fElapsedTime, fBlendRate);
    m_pDialog->DrawSprite(pElement, &m_rcDownButton);

    pElement = m_Elements.GetAt(3);
    pElement->TextureColor.Blend(iState, fElapsedTime, fBlendRate);
    m_pDialog->DrawSprite(pElement, &m_rcThumb);
}

void CDXUTScrollBar::SetTrackRange(int nStart, int nEnd)
{
    m_nStart = nStart;
    m_nEnd = nEnd;
    Cap();
    UpdateThumbRect();
}

void CDXUTScrollBar::Cap()
{
    if (m_nPosition < m_nStart || m_nEnd - m_nStart <= m_nPageSize)
        m_nPosition = m_nStart;
    else if (m_nPosition + m_nPageSize > m_nEnd)
        m_nPosition = m_nEnd - m_nPageSize;
}

// CUniBuffer

CUniBuffer::CUniBuffer(int nInitialSize)
{
    m_nBufferSize = 0;
    m_pwszBuffer = nullptr;
    m_bAnalyseRequired = true;
    m_pFontNode = nullptr;
    m_nativeMaskText = false;

    if (nInitialSize > 0)
        SetBufferSize(nInitialSize);
}

CUniBuffer::~CUniBuffer()
{
    delete[] m_pwszBuffer;
}

bool CUniBuffer::SetBufferSize(int nNewSize)
{
    if (m_nBufferSize == DXUT_MAX_EDITBOXLENGTH)
        return false;

    int nAllocateSize = (nNewSize == -1 || nNewSize < m_nBufferSize * 2) ? (m_nBufferSize ? m_nBufferSize * 2 : 256) : nNewSize * 2;
    if (nAllocateSize > DXUT_MAX_EDITBOXLENGTH)
        nAllocateSize = DXUT_MAX_EDITBOXLENGTH;

    WCHAR* pTempBuffer = new WCHAR[nAllocateSize];
    if (m_pwszBuffer)
    {
        memcpy(pTempBuffer, m_pwszBuffer, m_nBufferSize * sizeof(WCHAR));
        delete[] m_pwszBuffer;
    }
    else
    {
        memset(pTempBuffer, 0, sizeof(WCHAR) * nAllocateSize);
    }
    m_pwszBuffer = pTempBuffer;
    m_nBufferSize = nAllocateSize;
    return true;
}

// the text uniscribe analysed: the masked dots for a password box
const WCHAR* CUniBuffer::GetAnalysedText()
{
    return m_nativeMaskText ? InputMaskWideText(m_pwszBuffer) : m_pwszBuffer;
}

// deviation: uniscribe's ScriptStringAnalyse is replaced by the font's own advances summed up, the same
// positions for left to right text without kerning or shaping; there's no font fallback for missing glyphs
HRESULT CUniBuffer::Analyse()
{
    if (!m_pFontNode || !m_pFontNode->pFont)
        return E_FAIL;
    CGuiFont* font = m_pFontNode->pFont;
    const WCHAR* text = GetAnalysedText();
    int length = (int)wcslen(text);
    m_leadX.resize(length + 1);
    m_trailX.resize(length + 1);
    int x = 0;
    for (int i = 0; i < length;)
    {
        const WCHAR* next = text + i;
        uint32 codepoint = WideDecode(next, text + length);
        int units = (int)(next - (text + i));
        int advance = font->GetAdvance(codepoint);
        for (int u = 0; u < units; u++)
        {
            m_leadX[i + u] = x;
            m_trailX[i + u] = x + advance;
        }
        x += advance;
        i += units;
    }
    m_leadX[length] = m_trailX[length] = x;
    m_bAnalyseRequired = false;
    return S_OK;
}

WCHAR& CUniBuffer::operator[](int n)
{
    m_bAnalyseRequired = true;
    return m_pwszBuffer[n];
}

void CUniBuffer::Clear()
{
    *m_pwszBuffer = L'\0';
    m_bAnalyseRequired = true;
}

bool CUniBuffer::InsertChar(int nIndex, WCHAR wChar)
{
    if (nIndex < 0 || nIndex > (int)wcslen(m_pwszBuffer))
        return false;
    if (GetTextSize() + 1 >= DXUT_MAX_EDITBOXLENGTH)
        return false;
    if ((int)wcslen(m_pwszBuffer) + 1 >= m_nBufferSize)
    {
        if (!SetBufferSize(-1))
            return false;
    }

    // shift the tail right by one, terminator included
    WCHAR* dest = m_pwszBuffer + (int)wcslen(m_pwszBuffer) + 1;
    WCHAR* stop = m_pwszBuffer + nIndex;
    WCHAR* src = dest - 1;
    while (dest > stop)
        *dest-- = *src--;

    m_pwszBuffer[nIndex] = wChar;
    m_bAnalyseRequired = true;
    return true;
}

bool CUniBuffer::RemoveChar(int nIndex)
{
    if (!(int)wcslen(m_pwszBuffer) || nIndex < 0 || nIndex >= (int)wcslen(m_pwszBuffer))
        return false;
    memmove(m_pwszBuffer + nIndex, m_pwszBuffer + nIndex + 1, sizeof(WCHAR) * ((int)wcslen(m_pwszBuffer) - nIndex));
    m_bAnalyseRequired = true;
    return true;
}

bool CUniBuffer::InsertString(int nIndex, const WCHAR* pStr, int nCount)
{
    if (nIndex > (int)wcslen(m_pwszBuffer))
        return false;
    if (-1 == nCount)
        nCount = (int)wcslen(pStr);
    if (GetTextSize() + nCount >= DXUT_MAX_EDITBOXLENGTH)
        return false;
    if ((int)wcslen(m_pwszBuffer) + nCount >= m_nBufferSize)
    {
        if (!SetBufferSize((int)wcslen(m_pwszBuffer) + nCount + 1))
            return false;
    }
    memmove(m_pwszBuffer + nIndex + nCount, m_pwszBuffer + nIndex, sizeof(WCHAR) * ((int)wcslen(m_pwszBuffer) - nIndex + 1));
    memcpy(m_pwszBuffer + nIndex, pStr, nCount * sizeof(WCHAR));
    m_bAnalyseRequired = true;
    return true;
}

bool CUniBuffer::SetText(const char* text)
{
    if ((int)strlen(text) > 1024)
        return false;
    wchar_t converted[2048];
    InputUtf8ToWide(text, converted, 2048);
    SetText(converted);
    return true;
}

bool CUniBuffer::SetText(LPCWSTR wszText)
{
    int nRequired = (int)wcslen(wszText) + 1;
    if (nRequired >= DXUT_MAX_EDITBOXLENGTH)
        return false;
    while (GetBufferSize() < nRequired)
        if (!SetBufferSize(-1))
            break;
    if (GetBufferSize() >= nRequired)
    {
        wcscpy(m_pwszBuffer, wszText);
        m_bAnalyseRequired = true;
        return true;
    }
    return false;
}

HRESULT CUniBuffer::CPtoX(int nCP, bool bTrail, int* pX)
{
    *pX = 0;
    if (m_bAnalyseRequired && FAILED(Analyse()))
        return E_FAIL;
    // the terminator is the last position, as uniscribe analysed it with the text
    if (nCP < 0 || nCP >= (int)m_leadX.size())
        return E_INVALIDARG;
    *pX = bTrail ? m_trailX[nCP] : m_leadX[nCP];
    return S_OK;
}

HRESULT CUniBuffer::XtoCP(int nX, int* pCP, int* pnTrail)
{
    *pCP = 0;
    *pnTrail = FALSE;
    if (m_bAnalyseRequired && FAILED(Analyse()))
        return E_FAIL;
    // left of the string is its start, past the end its last trailing edge, as samp's fixup of uniscribe gave
    if (nX < 0)
        return S_OK;
    int length = (int)m_leadX.size() - 1;
    for (int i = 0; i < length; i++)
    {
        int lead = m_leadX[i], trail = m_trailX[i];
        if (nX >= trail)
            continue;
        // a surrogate pair answers with its first unit, or its last one for the trailing half
        int last = i;
        while (last + 1 < length && m_leadX[last + 1] == lead && m_trailX[last + 1] == trail)
            ++last;
        if ((nX - lead) * 2 >= trail - lead)
        {
            *pCP = last;
            *pnTrail = TRUE;
        }
        else
            *pCP = i;
        return S_OK;
    }
    *pCP = length;
    *pnTrail = TRUE;
    return S_OK;
}

// uniscribe's fWhiteSpace
static bool DXUTIsBreakSpace(WCHAR c)
{
    return c == L' ' || c == L'\t' || c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x205f || c == 0x3000;
}

// deviation: word stops are the starts of words after white space, uniscribe's fWordStop also stops at some
// punctuation of complex scripts
void CUniBuffer::GetPriorItemPos(int nCP, int* pPrior)
{
    *pPrior = nCP;
    if (m_bAnalyseRequired && FAILED(Analyse()))
        return;
    const WCHAR* text = GetAnalysedText();
    int length = (int)wcslen(text);
    int initial = length;
    if (nCP - 1 < initial)
        initial = nCP - 1;
    for (int i = initial; i > 0; --i)
        if (!DXUTIsBreakSpace(text[i]) && DXUTIsBreakSpace(text[i - 1]))
        {
            *pPrior = i;
            return;
        }
    *pPrior = 0;
}

void CUniBuffer::GetNextItemPos(int nCP, int* pPrior)
{
    *pPrior = nCP;
    if (m_bAnalyseRequired && FAILED(Analyse()))
        return;
    const WCHAR* text = GetAnalysedText();
    int length = (int)wcslen(text);
    int initial = length + 1;
    if (nCP + 1 < initial)
        initial = nCP + 1;
    for (int i = initial; i < length; ++i)
        if (DXUTIsBreakSpace(text[i]) && !DXUTIsBreakSpace(text[i + 1]))
        {
            *pPrior = i + 1;
            return;
        }
    *pPrior = length;
}

// CDXUTEditBox

CDXUTEditBox::CDXUTEditBox(CDXUTDialog* pDialog)
{
    m_Type = DXUT_CONTROL_EDITBOX;
    m_pDialog = pDialog;

    m_nBorder = 5;
    m_nSpacing = 4;

    m_bCaretOn = true;
    s_bHideCaret = false;

    m_nFirstVisible = 0;
    m_nSelStart = 0;
    m_nCaret = 0;
    m_bMouseDrag = false;
    m_nativeFlag126 = false;

    m_TextColor = 0xff101010;
    m_SelTextColor = 0xffffffff;
    m_SelBkColor = 0xff28325c;
    m_CaretColor = 0xff000000;
    m_bInsertMode = true;
    memset(&m_rcText, 0, sizeof(m_rcText));
    memset(m_rcRender, 0, sizeof(m_rcRender));
}

CDXUTEditBox::~CDXUTEditBox() {}

void CDXUTEditBox::PlaceCaret(int nCP)
{
    m_nCaret = nCP;

    int nX1st, nX, nX2;
    m_Buffer.CPtoX(m_nFirstVisible, false, &nX1st);
    m_Buffer.CPtoX(nCP, false, &nX);
    if (nCP == m_Buffer.GetTextSize())
        nX2 = nX;
    else
        m_Buffer.CPtoX(nCP, true, &nX2);

    // scroll so the caret stays inside the text rect
    if (nX < nX1st)
    {
        m_nFirstVisible = nCP;
    }
    else if (nX2 > nX1st + RectWidth(m_rcText))
    {
        int nXNewLeft = nX2 - RectWidth(m_rcText);
        int nCPNew1st, nNewTrail;
        m_Buffer.XtoCP(nXNewLeft, &nCPNew1st, &nNewTrail);
        int nXNew1st;
        m_Buffer.CPtoX(nCPNew1st, false, &nXNew1st);
        if (nXNew1st < nXNewLeft)
            ++nCPNew1st;
        m_nFirstVisible = nCPNew1st;
    }
}

void CDXUTEditBox::SetText(LPCWSTR wszText, bool bSelected)
{
    m_Buffer.SetText(wszText);
    m_nFirstVisible = 0;
    PlaceCaret(m_Buffer.GetTextSize());
    m_nSelStart = bSelected ? 0 : m_nCaret;
}

void CDXUTEditBox::SetText(const char* text, bool selected)
{
    m_Buffer.SetText(text);
    m_nFirstVisible = 0;
    PlaceCaret(m_Buffer.GetTextSize());
    m_nSelStart = selected ? 0 : m_nCaret;
}

const char* CDXUTEditBox::GetText()
{
    return InputWideToUtf8(m_Buffer.GetBuffer());
}

void CDXUTEditBox::SetPasswordMode(bool enabled)
{
    m_nativeFlag126 = enabled;
    m_Buffer.m_nativeMaskText = enabled;
}

void CDXUTEditBox::DeleteSelectionText()
{
    int nFirst = MIN(m_nCaret, m_nSelStart);
    int nLast = MAX(m_nCaret, m_nSelStart);
    PlaceCaret(nFirst);
    m_nSelStart = m_nCaret;
    for (int i = nFirst; i < nLast; ++i)
        m_Buffer.RemoveChar(nFirst);
}

void CDXUTEditBox::UpdateRects()
{
    CDXUTControl::UpdateRects();

    m_rcText = m_rcBoundingBox;
    InflateRect(&m_rcText, -m_nBorder, -m_nBorder);

    // the nine border pieces
    m_rcRender[0] = m_rcText;
    SetRect(&m_rcRender[1], m_rcBoundingBox.left, m_rcBoundingBox.top, m_rcText.left, m_rcText.top);
    SetRect(&m_rcRender[2], m_rcText.left, m_rcBoundingBox.top, m_rcText.right, m_rcText.top);
    SetRect(&m_rcRender[3], m_rcText.right, m_rcBoundingBox.top, m_rcBoundingBox.right, m_rcText.top);
    SetRect(&m_rcRender[4], m_rcBoundingBox.left, m_rcText.top, m_rcText.left, m_rcText.bottom);
    SetRect(&m_rcRender[5], m_rcText.right, m_rcText.top, m_rcBoundingBox.right, m_rcText.bottom);
    SetRect(&m_rcRender[6], m_rcBoundingBox.left, m_rcText.bottom, m_rcText.left, m_rcBoundingBox.bottom);
    SetRect(&m_rcRender[7], m_rcText.left, m_rcText.bottom, m_rcText.right, m_rcBoundingBox.bottom);
    SetRect(&m_rcRender[8], m_rcText.right, m_rcText.bottom, m_rcBoundingBox.right, m_rcBoundingBox.bottom);

    InflateRect(&m_rcText, -m_nSpacing, -m_nSpacing);
}

void CDXUTEditBox::CopyToClipboard()
{
    if (m_nCaret != m_nSelStart)
    {
        int nFirst = MIN(m_nCaret, m_nSelStart);
        int nLast = MAX(m_nCaret, m_nSelStart);
        char* pszText = SDL_iconv_string("UTF-8", "WCHAR_T", (const char*)(m_Buffer.GetBuffer() + nFirst), (size_t)(nLast - nFirst) * sizeof(wchar_t));
        if (pszText)
            SDL_SetClipboardText(pszText);
        SDL_free(pszText);
    }
}

void CDXUTEditBox::PasteFromClipboard()
{
    DeleteSelectionText();
    if (!SDL_HasClipboardText())
        return;
    char* pszText = SDL_GetClipboardText();
    wchar_t* pwszText = pszText ? (wchar_t*)SDL_iconv_string("WCHAR_T", "UTF-8", pszText, strlen(pszText) + 1) : NULL;
    SDL_free(pszText);
    if (pwszText)
    {
        if (m_Buffer.InsertString(m_nCaret, pwszText))
            PlaceCaret(m_nCaret + (int)wcslen(pwszText));
        m_nSelStart = m_nCaret;
        SDL_free(pwszText);
    }
}

bool CDXUTEditBox::HandleKeyboard(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;

    bool bHandled = false;
    switch (uMsg)
    {
        case WM_KEYDOWN:
        {
            switch (wParam)
            {
                case VK_TAB:
                    // the dialog cycles focus
                    break;

                case VK_HOME:
                    PlaceCaret(0);
                    if (AsyncKeyState(VK_SHIFT) >= 0)
                        m_nSelStart = m_nCaret;
                    ResetCaretBlink();
                    bHandled = true;
                    break;

                case VK_END:
                    PlaceCaret(m_Buffer.GetTextSize());
                    if (AsyncKeyState(VK_SHIFT) >= 0)
                        m_nSelStart = m_nCaret;
                    ResetCaretBlink();
                    bHandled = true;
                    break;

                case VK_INSERT:
                    if (AsyncKeyState(VK_CONTROL) < 0)
                        CopyToClipboard();
                    else if (AsyncKeyState(VK_SHIFT) < 0)
                        PasteFromClipboard();
                    else
                        m_bInsertMode = !m_bInsertMode;
                    break;

                case VK_DELETE:
                    if (m_nCaret != m_nSelStart)
                    {
                        DeleteSelectionText();
                        m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
                    }
                    else if (AsyncKeyState(VK_CONTROL) < 0)
                    {
                        // ctrl+delete: the next word
                        m_Buffer.GetNextItemPos(m_nCaret, &m_nSelStart);
                        if (m_nSelStart != m_nCaret)
                        {
                            DeleteSelectionText();
                            m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
                        }
                    }
                    else
                    {
                        if (m_Buffer.RemoveChar(m_nCaret))
                            m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
                    }
                    ResetCaretBlink();
                    bHandled = true;
                    break;

                case VK_LEFT:
                    if (AsyncKeyState(VK_CONTROL) < 0)
                    {
                        m_Buffer.GetPriorItemPos(m_nCaret, &m_nCaret);
                        PlaceCaret(m_nCaret);
                    }
                    else if (m_nCaret > 0)
                        PlaceCaret(m_nCaret - 1);
                    if (AsyncKeyState(VK_SHIFT) >= 0)
                        m_nSelStart = m_nCaret;
                    ResetCaretBlink();
                    bHandled = true;
                    break;

                case VK_RIGHT:
                    if (AsyncKeyState(VK_CONTROL) < 0)
                    {
                        m_Buffer.GetNextItemPos(m_nCaret, &m_nCaret);
                        PlaceCaret(m_nCaret);
                    }
                    else if (m_nCaret < m_Buffer.GetTextSize())
                        PlaceCaret(m_nCaret + 1);
                    if (AsyncKeyState(VK_SHIFT) >= 0)
                        m_nSelStart = m_nCaret;
                    ResetCaretBlink();
                    bHandled = true;
                    break;

                case VK_UP:
                case VK_DOWN:
                    // trapped so focus does not cycle
                    bHandled = true;
                    break;

                default:
                    bHandled = wParam != VK_ESCAPE;
            }
        }
    }
    return bHandled;
}

bool CDXUTEditBox::HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;

    switch (uMsg)
    {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        {
            if (!m_bHasFocus)
                m_pDialog->RequestFocus(this);
            if (!ContainsPoint(pt))
                return false;

            m_bMouseDrag = true;
            DXUTSetCapture();
            int nCP, nTrail, nX1st;
            m_Buffer.CPtoX(m_nFirstVisible, false, &nX1st);
            if (SUCCEEDED(m_Buffer.XtoCP(pt.x - m_rcText.left + nX1st, &nCP, &nTrail)))
            {
                if (nTrail && nCP < m_Buffer.GetTextSize())
                    PlaceCaret(nCP + 1);
                else
                    PlaceCaret(nCP);
                m_nSelStart = m_nCaret;
                ResetCaretBlink();
            }
            return true;
        }

        case WM_LBUTTONUP:
            DXUTReleaseCapture();
            m_bMouseDrag = false;
            break;

        case WM_MOUSEMOVE:
            if (m_bMouseDrag)
            {
                int nCP, nTrail, nX1st;
                m_Buffer.CPtoX(m_nFirstVisible, false, &nX1st);
                if (SUCCEEDED(m_Buffer.XtoCP(pt.x - m_rcText.left + nX1st, &nCP, &nTrail)))
                {
                    if (nTrail && nCP < m_Buffer.GetTextSize())
                        PlaceCaret(nCP + 1);
                    else
                        PlaceCaret(nCP);
                }
            }
            break;
    }
    return false;
}

void CDXUTEditBox::OnFocusIn()
{
    CDXUTControl::OnFocusIn();
    ResetCaretBlink();
}

void CDXUTEditBox::ResetCaretBlink()
{
    m_bCaretOn = true;
}

bool CDXUTEditBox::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;

    if (message == WM_KEYUP)
    {
        if (wparam != VK_RETURN)
            return false;
        m_pDialog->SendEvent(EVENT_EDITBOX_STRING, true, this);
        return true;
    }
    if (message != WM_CHAR)
        return false;

    WCHAR value = (WCHAR)wparam;
    switch (value)
    {
        case VK_BACK:
            if (m_nCaret != m_nSelStart)
            {
                DeleteSelectionText();
                m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
            }
            else if (m_nCaret > 0 && AsyncKeyState(VK_CONTROL) < 0)
            {
                // ctrl+backspace: the previous word
                m_Buffer.GetPriorItemPos(m_nCaret, &m_nSelStart);
                DeleteSelectionText();
                m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
            }
            else if (m_nCaret > 0)
            {
                PlaceCaret(m_nCaret - 1);
                m_nSelStart = m_nCaret;
                m_Buffer.RemoveChar(m_nCaret);
                m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
            }
            ResetCaretBlink();
            break;

        case 3:  // ctrl-c
        case 24: // ctrl-x
            CopyToClipboard();
            if (value == 24)
            {
                DeleteSelectionText();
                m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
            }
            break;

        case 22: // ctrl-v
            PasteFromClipboard();
            m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
            break;

        case 1: // ctrl-a
            if (m_nSelStart == m_nCaret)
            {
                m_nSelStart = 0;
                PlaceCaret(m_Buffer.GetTextSize());
            }
            break;

        default:
        {
            // other control characters
            if (value >= 2 && value <= 29)
                break;
            if (m_nCaret != m_nSelStart)
                DeleteSelectionText();
            // samp caps the text at 128 bytes in the ansi code page, what it is sent in
            char serverText[257];
            if (Utf8ToServer(InputWideToUtf8(m_Buffer.GetBuffer()), serverText, sizeof(serverText)) >= 128)
                break;
            // deviation: WM_CHAR carries utf-16 (the text input hands the gui unicode), samp converted ansi bytes
            bool inserted;
            if (!m_bInsertMode && m_nCaret < m_Buffer.GetTextSize())
            {
                m_Buffer[m_nCaret] = value;
                inserted = true;
            }
            else
                inserted = m_Buffer.InsertChar(m_nCaret, value);
            if (inserted)
            {
                PlaceCaret(m_nCaret + 1);
                m_nSelStart = m_nCaret;
            }
            ResetCaretBlink();
            m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
            break;
        }
    }
    return true;
}

void CDXUTEditBox::Render(float fElapsedTime)
{
    if (!m_bVisible)
        return;

    int selectionX = 0, caretX = 0;
    CDXUTElement* element = m_Elements.GetAt(0);
    if (element)
    {
        m_Buffer.SetFontNode(m_pDialog->GetFont(element->iFont));
        PlaceCaret(m_nCaret);
    }

    for (int e = 0; e < 9; ++e)
    {
        element = m_Elements.GetAt(e);
        element->TextureColor.Blend(DXUT_STATE_NORMAL, fElapsedTime, 0.7f);
        m_pDialog->DrawSprite(element, &m_rcRender[e]);
    }

    int firstX;
    m_Buffer.CPtoX(m_nFirstVisible, false, &firstX);
    m_Buffer.CPtoX(m_nCaret, false, &caretX);
    if (m_nCaret != m_nSelStart)
        m_Buffer.CPtoX(m_nSelStart, false, &selectionX);
    else
        selectionX = caretX;

    RECT selection = {0, 0, 0, 0};
    if (m_nCaret != m_nSelStart)
    {
        int left = caretX, right = selectionX;
        if (left > right)
        {
            int temporary = left;
            left = right;
            right = temporary;
        }
        SetRect(&selection, left, m_rcText.top, right, m_rcText.bottom);
        OffsetRect(&selection, m_rcText.left - firstX, 0);
        IntersectRect(&selection, &m_rcText, &selection);
        m_pDialog->DrawRect(&selection, m_SelBkColor);
    }

    m_Elements.GetAt(0)->FontColor.Current = m_TextColor;
    const WCHAR* text = m_Buffer.GetBuffer() + m_nFirstVisible;
    if (m_nativeFlag126)
        text = InputMaskWideText(text);
    m_pDialog->DrawTextW(text, m_Elements.GetAt(0), &m_rcText, false, -1);

    if (m_nCaret != m_nSelStart)
    {
        int first = MAX(m_nFirstVisible, MIN(m_nSelStart, m_nCaret));
        int count = MAX(m_nSelStart, m_nCaret) - first;
        m_Elements.GetAt(0)->FontColor.Current = m_SelTextColor;
        text = m_Buffer.GetBuffer() + first;
        if (m_nativeFlag126)
            text = InputMaskWideText(text);
        m_pDialog->DrawTextW(text, m_Elements.GetAt(0), &selection, false, count);
    }

    // samp drops the caret blink, it is drawn every frame
    if (m_bVisible && m_bEnabled)
    {
        RECT caret = {m_rcText.left - firstX + caretX - 1, m_rcText.top, m_rcText.left - firstX + caretX + 1, m_rcText.bottom};
        if (!m_bInsertMode)
        {
            int right;
            m_Buffer.CPtoX(m_nCaret, true, &right);
            caret.right = m_rcText.left - firstX + right;
        }
        m_pDialog->DrawRect(&caret, m_CaretColor);
    }
}

// CDXUTStatic / CDXUTButton

CDXUTStatic::CDXUTStatic(CDXUTDialog* parent) : CDXUTControl(nullptr)
{
    m_pDialog = parent;
    m_Type = DXUT_CONTROL_STATIC;
    memset(m_strText, 0, sizeof(m_strText));
    for (int i = 0; i < m_Elements.GetSize(); ++i)
        delete m_Elements[i];
    m_Elements.RemoveAll();
}

CDXUTStatic::~CDXUTStatic() {}

bool CDXUTStatic::ContainsPoint(POINT)
{
    return false;
}

void CDXUTStatic::Render(float elapsed)
{
    if (!m_bVisible)
        return;
    UINT state = m_bEnabled ? DXUT_STATE_NORMAL : DXUT_STATE_DISABLED;
    CDXUTElement* element = m_Elements.GetAt(0);
    element->FontColor.Blend(state, elapsed, 0.7f);
    m_pDialog->DrawTextA(m_strText, element, &m_rcBoundingBox, true, -1);
}

HRESULT CDXUTStatic::SetText(const char* value)
{
    if (!value)
    {
        m_strText[0] = 0;
        return S_OK;
    }
    Utf8Copy(m_strText, sizeof(m_strText), value, 259);
    return S_OK;
}

CDXUTButton::CDXUTButton(CDXUTDialog* parent) : CDXUTStatic(nullptr)
{
    m_pDialog = parent;
    m_Type = DXUT_CONTROL_BUTTON;
    m_bPressed = false;
    m_nHotkey = 0;
}

CDXUTButton::~CDXUTButton() {}

bool CDXUTButton::ContainsPoint(POINT point)
{
    return PtInRect(&m_rcBoundingBox, point);
}

bool CDXUTButton::CanHaveFocus()
{
    return m_bVisible && m_bEnabled;
}

void CDXUTButton::OnHotkey()
{
    m_pDialog->RequestFocus(this);
    m_pDialog->SendEvent(EVENT_BUTTON_CLICKED, true, this);
}

bool CDXUTButton::HandleKeyboard(UINT message, WPARAM wparam, LPARAM)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (message == WM_KEYDOWN && wparam == VK_SPACE)
    {
        m_bPressed = true;
        return true;
    }
    if (message == WM_KEYUP && wparam == VK_SPACE)
    {
        if (m_bPressed == true)
        {
            m_bPressed = false;
            m_pDialog->SendEvent(EVENT_BUTTON_CLICKED, true, this);
        }
        return true;
    }
    return false;
}

bool CDXUTButton::HandleMouse(UINT message, POINT point, WPARAM, LPARAM)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK)
    {
        if (!ContainsPoint(point))
            return false;
        m_bPressed = true;
        DXUTSetCapture();
        m_pDialog->SendEvent(EVENT_BUTTON_PRESSED, true, this);
        if (!m_bHasFocus)
            m_pDialog->RequestFocus(this);
        return true;
    }
    if (message == WM_LBUTTONUP && m_bPressed)
    {
        m_bPressed = false;
        DXUTReleaseCapture();
        if (!m_pDialog->m_bKeyboardInput)
            CDXUTDialog::ClearFocus();
        if (ContainsPoint(point))
            m_pDialog->SendEvent(EVENT_BUTTON_CLICKED, true, this);
        return true;
    }
    return false;
}

void CDXUTButton::Render(float elapsed)
{
    int offsetX = 0, offsetY = 0;
    UINT state = DXUT_STATE_NORMAL;
    if (!m_bVisible)
        state = DXUT_STATE_HIDDEN;
    else if (!m_bEnabled)
        state = DXUT_STATE_DISABLED;
    else if (m_bPressed)
    {
        state = DXUT_STATE_PRESSED;
        offsetX = 1;
        offsetY = 2;
    }
    else if (m_bMouseOver)
    {
        state = DXUT_STATE_MOUSEOVER;
        offsetX = -1;
        offsetY = -2;
    }
    else if (m_bHasFocus)
        state = DXUT_STATE_FOCUS;

    CDXUTElement* element = m_Elements.GetAt(0);
    float rate = state == DXUT_STATE_PRESSED ? 0.0f : 0.8f;
    RECT rect = m_rcBoundingBox;
    OffsetRect(&rect, offsetX, offsetY);
    element->TextureColor.Blend(state, elapsed, rate);
    element->FontColor.Blend(state, elapsed, rate);
    m_pDialog->DrawSprite(element, &rect);
    m_pDialog->DrawTextA(m_strText, element, &rect, false, -1);

    // second layer, transparent unless hovered, pressed or focused
    element = m_Elements.GetAt(1);
    element->TextureColor.Blend(state, elapsed, rate);
    element->FontColor.Blend(state, elapsed, rate);
    m_pDialog->DrawSprite(element, &rect);
    m_pDialog->DrawTextA(m_strText, element, &rect, false, -1);
}

HRESULT CDXUTDialog::AddButton(int id, const char* text, int x, int y, int width, int height, UINT hotkey, bool isDefault, CDXUTButton** created)
{
    CDXUTButton* button = new CDXUTButton(this);
    if (created)
        *created = button;
    HRESULT result = AddControl(button);
    if (FAILED(result))
        return result;
    button->SetID(id);
    button->SetText(text);
    button->SetLocation(x, y);
    button->SetSize(width, height);
    button->SetHotkey(hotkey);
    button->m_bIsDefault = isDefault;
    return S_OK;
}

// CDXUTCheckBox

CDXUTCheckBox::CDXUTCheckBox(CDXUTDialog* parent) : CDXUTButton(parent)
{
    m_Type = DXUT_CONTROL_CHECKBOX;
    m_bChecked = false;
    memset(&m_rcButton, 0, sizeof(m_rcButton));
    memset(&m_rcText, 0, sizeof(m_rcText));
}

bool CDXUTCheckBox::HandleKeyboard(UINT message, WPARAM wparam, LPARAM)
{
    if (!m_bEnabled || !m_bVisible || wparam != VK_SPACE)
        return false;
    if (message == WM_KEYDOWN)
    {
        m_bPressed = true;
        return true;
    }
    if (message == WM_KEYUP)
    {
        if (m_bPressed)
        {
            m_bPressed = false;
            SetCheckedInternal(!m_bChecked, true);
        }
        return true;
    }
    return false;
}

bool CDXUTCheckBox::HandleMouse(UINT message, POINT point, WPARAM, LPARAM)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK)
    {
        if (!ContainsPoint(point))
            return false;
        m_bPressed = true;
        DXUTSetCapture();
        if (!m_bHasFocus)
            m_pDialog->RequestFocus(this);
        return true;
    }
    if (message == WM_LBUTTONUP && m_bPressed)
    {
        m_bPressed = false;
        DXUTReleaseCapture();
        if (ContainsPoint(point))
            SetCheckedInternal(!m_bChecked, true);
        return true;
    }
    return false;
}

void CDXUTCheckBox::OnHotkey()
{
    if (m_pDialog->m_bKeyboardInput)
        m_pDialog->RequestFocus(this);
    SetCheckedInternal(!m_bChecked, true);
}

bool CDXUTCheckBox::ContainsPoint(POINT point)
{
    return PtInRect(&m_rcBoundingBox, point) || PtInRect(&m_rcButton, point);
}

void CDXUTCheckBox::UpdateRects()
{
    CDXUTControl::UpdateRects();
    m_rcButton = m_rcBoundingBox;
    m_rcButton.right = m_rcButton.left + (m_rcButton.bottom - m_rcButton.top);
    m_rcText = m_rcBoundingBox;
    m_rcText.left += (int)(1.25f * (m_rcButton.right - m_rcButton.left));
}

void CDXUTCheckBox::Render(float elapsed)
{
    UINT state = DXUT_STATE_NORMAL;
    if (!m_bVisible)
        state = DXUT_STATE_HIDDEN;
    else if (!m_bEnabled)
        state = DXUT_STATE_DISABLED;
    else if (m_bPressed)
        state = DXUT_STATE_PRESSED;
    else if (m_bMouseOver)
        state = DXUT_STATE_MOUSEOVER;
    else if (m_bHasFocus)
        state = DXUT_STATE_FOCUS;

    float rate = state == DXUT_STATE_PRESSED ? 0.0f : 0.8f;
    CDXUTElement* element = m_Elements.GetAt(0);
    element->TextureColor.Blend(state, elapsed, rate);
    element->FontColor.Blend(state, elapsed, rate);
    m_pDialog->DrawSprite(element, &m_rcButton);
    m_pDialog->DrawTextA(m_strText, element, &m_rcText, true, -1);

    if (!m_bChecked)
        state = DXUT_STATE_HIDDEN;
    element = m_Elements.GetAt(1);
    element->TextureColor.Blend(state, elapsed, rate);
    m_pDialog->DrawSprite(element, &m_rcButton);
}

void CDXUTCheckBox::SetCheckedInternal(bool checked, bool fromInput)
{
    m_bChecked = checked;
    m_pDialog->SendEvent(EVENT_CHECKBOX_CHANGED, fromInput, this);
}

// CDXUTSlider

CDXUTSlider::CDXUTSlider(CDXUTDialog* parent) : CDXUTControl(nullptr)
{
    m_pDialog = parent;
    m_Type = DXUT_CONTROL_SLIDER;
    m_nMin = 0;
    m_nMax = 100;
    m_nValue = 50;
    m_nDragX = 0;
    m_nDragOffset = 0;
    m_nButtonX = 0;
    m_bPressed = false;
    memset(&m_rcButton, 0, sizeof(m_rcButton));
}

bool CDXUTSlider::ContainsPoint(POINT point)
{
    return PtInRect(&m_rcBoundingBox, point) || PtInRect(&m_rcButton, point);
}

void CDXUTSlider::UpdateRects()
{
    CDXUTControl::UpdateRects();
    m_rcButton = m_rcBoundingBox;
    m_rcButton.right = m_rcButton.left + (m_rcButton.bottom - m_rcButton.top);
    OffsetRect(&m_rcButton, -(m_rcButton.right - m_rcButton.left) / 2, 0);
    int range = m_nMax - m_nMin;
    m_nButtonX = range ? (int)((m_nValue - m_nMin) * (float)(m_rcBoundingBox.right - m_rcBoundingBox.left) / range) : 0;
    OffsetRect(&m_rcButton, m_nButtonX, 0);
}

int CDXUTSlider::ValueFromPos(int x)
{
    int width = m_rcBoundingBox.right - m_rcBoundingBox.left;
    float valuePerPixel = width ? (float)(m_nMax - m_nMin) / width : 0.0f;
    return (int)(0.5f + m_nMin + valuePerPixel * (x - m_rcBoundingBox.left));
}

bool CDXUTSlider::HandleKeyboard(UINT message, WPARAM wparam, LPARAM)
{
    if (!m_bEnabled || !m_bVisible || message != WM_KEYDOWN)
        return false;
    int page = (m_nMax - m_nMin) / 10 > 10 ? (m_nMax - m_nMin) / 10 : 10;
    switch (wparam)
    {
        case VK_HOME:
            SetValueInternal(m_nMin, true);
            return true;
        case VK_END:
            SetValueInternal(m_nMax, true);
            return true;
        case VK_LEFT:
        case VK_DOWN:
            SetValueInternal(m_nValue - 1, true);
            return true;
        case VK_RIGHT:
        case VK_UP:
            SetValueInternal(m_nValue + 1, true);
            return true;
        case VK_NEXT:
            SetValueInternal(m_nValue - page, true);
            return true;
        case VK_PRIOR:
            SetValueInternal(m_nValue + page, true);
            return true;
    }
    return false;
}

bool CDXUTSlider::HandleMouse(UINT message, POINT point, WPARAM wparam, LPARAM)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    switch (message)
    {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            if (PtInRect(&m_rcButton, point))
            {
                m_bPressed = true;
                DXUTSetCapture();
                m_nDragX = point.x;
                m_nDragOffset = m_nButtonX - m_nDragX;
                if (!m_bHasFocus)
                    m_pDialog->RequestFocus(this);
                return true;
            }
            if (PtInRect(&m_rcBoundingBox, point))
            {
                m_nDragX = point.x;
                m_nDragOffset = 0;
                m_bPressed = true;
                if (!m_bHasFocus)
                    m_pDialog->RequestFocus(this);
                if (point.x > m_nButtonX + m_x)
                    SetValueInternal(m_nValue + 1, true);
                else if (point.x < m_nButtonX + m_x)
                    SetValueInternal(m_nValue - 1, true);
                return true;
            }
            break;
        case WM_LBUTTONUP:
            if (m_bPressed)
            {
                m_bPressed = false;
                DXUTReleaseCapture();
                m_pDialog->SendEvent(EVENT_SLIDER_VALUE_CHANGED, true, this);
                return true;
            }
            break;
        case WM_MOUSEMOVE:
            if (m_bPressed)
            {
                SetValueInternal(ValueFromPos(m_x + point.x + m_nDragOffset), true);
                return true;
            }
            break;
        case WM_MOUSEWHEEL:
        {
            int scroll = (short)HIWORD(wparam) / WHEEL_DELTA;
            SetValueInternal(m_nValue - scroll, true);
            return true;
        }
    }
    return false;
}

void CDXUTSlider::SetRange(int min, int max)
{
    m_nMin = min;
    m_nMax = max;
    SetValueInternal(m_nValue, false);
}

void CDXUTSlider::SetValueInternal(int value, bool fromInput)
{
    value = value < m_nMin ? m_nMin : value > m_nMax ? m_nMax : value;
    if (value == m_nValue)
        return;
    m_nValue = value;
    UpdateRects();
    m_pDialog->SendEvent(EVENT_SLIDER_VALUE_CHANGED, fromInput, this);
}

void CDXUTSlider::Render(float elapsed)
{
    int offsetX = 0, offsetY = 0;
    UINT state = DXUT_STATE_NORMAL;
    if (!m_bVisible)
        state = DXUT_STATE_HIDDEN;
    else if (!m_bEnabled)
        state = DXUT_STATE_DISABLED;
    else if (m_bPressed)
    {
        state = DXUT_STATE_PRESSED;
        offsetX = 1;
        offsetY = 2;
    }
    else if (m_bMouseOver)
    {
        state = DXUT_STATE_MOUSEOVER;
        offsetX = -1;
        offsetY = -2;
    }
    else if (m_bHasFocus)
        state = DXUT_STATE_FOCUS;

    float rate = state == DXUT_STATE_PRESSED ? 0.0f : 0.8f;
    CDXUTElement* element = m_Elements.GetAt(0);
    element->TextureColor.Blend(state, elapsed, rate);
    m_pDialog->DrawSprite(element, &m_rcBoundingBox);
    element = m_Elements.GetAt(1);
    element->TextureColor.Blend(state, elapsed, rate);
    RECT button = m_rcButton;
    OffsetRect(&button, offsetX, offsetY);
    m_pDialog->DrawSprite(element, &button);
}

// CDXUTListBox

CDXUTListBox::CDXUTListBox(CDXUTDialog* parent) : CDXUTControl(nullptr), m_ScrollBar(parent)
{
    m_pDialog = parent;
    m_dwStyle = 0;
    m_nSelStart = 0;
    m_bDrag = false;
    m_nTextHeight = 0;
    m_nColumnCount = 0;
    m_Type = DXUT_CONTROL_LISTBOX;
    m_nSBWidth = 16;
    m_nSelected = -1;
    m_nBorder = 6;
    m_nMargin = 5;
    m_nColumnWidth[0] = m_nColumnWidth[1] = m_nColumnWidth[2] = 0;
    memset(&m_rcText, 0, sizeof(m_rcText));
    memset(&m_rcSelection, 0, sizeof(m_rcSelection));
}

CDXUTListBox::~CDXUTListBox()
{
    RemoveAllItems();
}

bool CDXUTListBox::HandleKeyboard(UINT message, WPARAM key, LPARAM lparam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (m_ScrollBar.HandleKeyboard(message, key, lparam))
        return true;
    if (message != WM_KEYDOWN)
        return false;
    switch (key)
    {
        case VK_UP:
        case VK_DOWN:
        case VK_NEXT:
        case VK_PRIOR:
        case VK_HOME:
        case VK_END:
            break;
        default:
            return false;
    }
    int count = m_Items.GetSize();
    if (!count)
        return true;
    int old = m_nSelected;
    switch (key)
    {
        case VK_UP:
            --m_nSelected;
            break;
        case VK_DOWN:
            ++m_nSelected;
            break;
        case VK_NEXT:
            m_nSelected += m_ScrollBar.m_nPageSize - 1;
            break;
        case VK_PRIOR:
            m_nSelected -= m_ScrollBar.m_nPageSize - 1;
            break;
        case VK_HOME:
            m_nSelected = 0;
            break;
        case VK_END:
            m_nSelected = count - 1;
            break;
    }
    if (m_nSelected < 0)
        m_nSelected = 0;
    if (m_nSelected >= count)
        m_nSelected = count - 1;
    if (old != m_nSelected)
    {
        if (m_dwStyle & 1)
        {
            for (int i = 0; i < m_Items.GetSize(); ++i)
                m_Items[i]->bSelected = false;
            if (AsyncKeyState(VK_SHIFT) < 0)
            {
                int first = m_nSelStart, last = m_nSelected;
                if (first > last)
                {
                    int swap = first;
                    first = last;
                    last = swap;
                }
                for (int i = first; i <= last; ++i)
                    m_Items[i]->bSelected = true;
            }
            else
            {
                m_Items[m_nSelected]->bSelected = true;
                m_nSelStart = m_nSelected;
            }
        }
        else
            m_nSelStart = m_nSelected;
        m_ScrollBar.ShowItem(m_nSelected);
        m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
    }
    return true;
}

bool CDXUTListBox::HandleMouse(UINT message, POINT point, WPARAM keys, LPARAM lparam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (message == WM_LBUTTONDOWN && !m_bHasFocus)
        m_pDialog->RequestFocus(this);
    if (m_ScrollBar.HandleMouse(message, point, keys, lparam))
        return true;
    switch (message)
    {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            if (m_Items.GetSize() > 0 && PtInRect(&m_rcSelection, point))
            {
                int clicked = m_nTextHeight ? m_ScrollBar.m_nPosition + (point.y - m_rcText.top) / m_nTextHeight : -1;
                if (clicked < m_ScrollBar.m_nPosition || clicked >= m_Items.GetSize() || clicked >= m_ScrollBar.m_nPosition + m_ScrollBar.m_nPageSize)
                    return true;
                DXUTSetCapture();
                if (message == WM_LBUTTONDBLCLK)
                {
                    m_pDialog->SendEvent(EVENT_LISTBOX_ITEM_DBLCLK, true, this);
                    return true;
                }
                m_nSelected = clicked;
                if (!(keys & MK_SHIFT))
                    m_nSelStart = clicked;
                if (m_dwStyle & 1)
                {
                    DXUTListBoxItem* item = m_Items[clicked];
                    int modifiers = keys & (MK_SHIFT | MK_CONTROL);
                    if (modifiers == MK_CONTROL)
                        item->bSelected = !item->bSelected;
                    else if (modifiers == MK_SHIFT)
                    {
                        int first = m_nSelStart, last = clicked;
                        if (first > last)
                        {
                            int swap = first;
                            first = last;
                            last = swap;
                        }
                        for (int i = 0; i < first; ++i)
                            m_Items[i]->bSelected = false;
                        for (int i = last + 1; i < m_Items.GetSize(); ++i)
                            m_Items[i]->bSelected = false;
                        for (int i = first; i <= last; ++i)
                            m_Items[i]->bSelected = true;
                    }
                    else if (modifiers == (MK_SHIFT | MK_CONTROL))
                    {
                        int first = m_nSelStart, last = clicked;
                        if (first > last)
                        {
                            int swap = first;
                            first = last;
                            last = swap;
                        }
                        bool state = m_Items[m_nSelStart]->bSelected;
                        for (int i = first + 1; i < last; ++i)
                            m_Items[i]->bSelected = state;
                        item->bSelected = true;
                        m_nSelected = m_nSelStart;
                    }
                    else
                    {
                        for (int i = 0; i < m_Items.GetSize(); ++i)
                            m_Items[i]->bSelected = false;
                        item->bSelected = true;
                    }
                }
                m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
                return true;
            }
            break;

        case WM_LBUTTONUP:
            DXUTReleaseCapture();
            m_bDrag = false;
            if (m_nSelected < m_Items.GetSize() && m_nSelected != -1)
            {
                int first = m_nSelStart, last = m_nSelected;
                if (first > last)
                {
                    int swap = first;
                    first = last;
                    last = swap;
                }
                for (int i = first + 1; i < last; ++i)
                    m_Items[i]->bSelected = m_Items[m_nSelStart]->bSelected;
                m_Items[m_nSelected]->bSelected = m_Items[m_nSelStart]->bSelected;
                if (m_nSelStart != m_nSelected)
                    m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
            }
            break;

        case WM_MOUSEMOVE:
            if (m_bDrag)
            {
                int item = m_nTextHeight ? m_ScrollBar.m_nPosition + (point.y - m_rcText.top) / m_nTextHeight : -1;
                if (item >= m_ScrollBar.m_nPosition && item < m_Items.GetSize() && item < m_ScrollBar.m_nPosition + m_ScrollBar.m_nPageSize)
                    m_nSelected = item;
                else if (item < m_ScrollBar.m_nPosition)
                {
                    m_ScrollBar.Scroll(-1);
                    m_nSelected = m_ScrollBar.m_nPosition;
                }
                else if (item >= m_ScrollBar.m_nPosition + m_ScrollBar.m_nPageSize)
                {
                    m_ScrollBar.Scroll(1);
                    int last = m_ScrollBar.m_nPosition + m_ScrollBar.m_nPageSize;
                    if (m_Items.GetSize() < last)
                        last = m_Items.GetSize();
                    m_nSelected = last - 1;
                }
                else
                    break;
                m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
            }
            break;

        case WM_MOUSEWHEEL:
        {
            UINT lines = GetWheelScrollLines();
            int amount = (short)HIWORD(keys) / WHEEL_DELTA * lines;
            m_ScrollBar.Scroll(-amount);
            return true;
        }
    }
    return false;
}

void CDXUTListBox::Render(float elapsed)
{
    if (!m_bVisible)
        return;
    CDXUTElement* normal = m_Elements.GetAt(0);
    normal->TextureColor.Blend(DXUT_STATE_NORMAL, elapsed, 0.7f);
    normal->FontColor.Blend(DXUT_STATE_NORMAL, elapsed, 0.7f);
    CDXUTElement* selection = m_Elements.GetAt(1);
    selection->TextureColor.Blend(DXUT_STATE_NORMAL, elapsed, 0.7f);
    selection->FontColor.Blend(DXUT_STATE_NORMAL, elapsed, 0.7f);
    m_pDialog->DrawSprite(normal, &m_rcBoundingBox);
    if (m_Items.GetSize() > 0)
    {
        RECT text = m_rcText, highlight = m_rcSelection;
        text.bottom = text.top + m_pDialog->GetFont(normal->iFont)->nHeight;
        m_nTextHeight = text.bottom - text.top;
        if (m_ScrollBar.m_nPosition < 0)
        {
            m_ScrollBar.m_nPosition = 0;
            m_ScrollBar.Cap();
            m_ScrollBar.UpdateThumbRect();
        }
        // samp sizes the page once per process from the first list drawn
        if (!g_dxutListScrollInitialized)
        {
            m_ScrollBar.m_nPageSize = m_nTextHeight ? (m_rcText.bottom - m_rcText.top) / m_nTextHeight : m_rcText.bottom - m_rcText.top;
            m_ScrollBar.Cap();
            m_ScrollBar.UpdateThumbRect();
            g_dxutListScrollInitialized = true;
        }
        text.right = m_rcText.right;
        for (int i = m_ScrollBar.m_nPosition; i < m_Items.GetSize(); ++i)
        {
            if (text.bottom > m_rcText.bottom)
                break;
            DXUTListBoxItem* item = m_Items[i];
            bool selectedStyle = false;
            if (!(m_dwStyle & 1) && i == m_nSelected)
                selectedStyle = true;
            else if (m_dwStyle & 1)
            {
                if (m_bDrag && ((i >= m_nSelected && i < m_nSelStart) || (i <= m_nSelected && i > m_nSelStart)))
                    selectedStyle = m_Items[m_nSelStart]->bSelected;
                else if (item->bSelected)
                    selectedStyle = true;
            }
            CDXUTElement* element = normal;
            if (!item->bNoHighlight && selectedStyle)
            {
                highlight.top = text.top;
                highlight.bottom = text.bottom;
                m_pDialog->DrawSprite(selection, &highlight);
                element = selection;
            }
            else if (item->dwColor)
            {
                // the row colour sticks to the element until the next blend
                const float scale = 1.0f / 255.0f;
                normal->FontColor.Current.r = (float)((item->dwColor >> 16) & 255) * scale;
                normal->FontColor.Current.g = (float)((item->dwColor >> 8) & 255) * scale;
                normal->FontColor.Current.b = (float)(item->dwColor & 255) * scale;
                normal->FontColor.Current.a = (float)(item->dwColor >> 24) * scale;
            }
            m_pDialog->DrawTextA(item->strText, element, &text, false, -1);
            if (m_nColumnCount > 0)
            {
                int left = text.left;
                for (int column = 0; column < m_nColumnCount; ++column)
                {
                    text.left += m_nColumnWidth[column];
                    m_pDialog->DrawTextA(item->strSubItems[column], element, &text, false, -1);
                }
                text.left = left;
            }
            OffsetRect(&text, 0, m_nTextHeight);
        }
    }
    m_ScrollBar.Render(elapsed);
}

HRESULT CDXUTListBox::OnInit()
{
    return m_pDialog->InitControl(&m_ScrollBar);
}

bool CDXUTListBox::CanHaveFocus()
{
    return m_bVisible && m_bEnabled;
}

void CDXUTListBox::UpdateRects()
{
    CDXUTControl::UpdateRects();
    m_rcSelection = m_rcBoundingBox;
    m_rcSelection.right -= m_nSBWidth;
    InflateRect(&m_rcSelection, -m_nBorder, -m_nBorder);
    m_rcText = m_rcSelection;
    InflateRect(&m_rcText, -m_nMargin, 0);
    m_ScrollBar.SetLocation(m_rcBoundingBox.right - m_nSBWidth, m_rcBoundingBox.top);
    m_ScrollBar.SetSize(m_nSBWidth, m_height);
    DXUTFontNode* font = m_pDialog->GetFont(GetElement(0)->iFont);
    if (font && font->nHeight)
    {
        m_ScrollBar.m_nPageSize = (m_rcText.bottom - m_rcText.top) / font->nHeight;
        m_ScrollBar.Cap();
        m_ScrollBar.UpdateThumbRect();
        m_ScrollBar.ShowItem(m_nSelected);
    }
}

HRESULT CDXUTListBox::AddItem(const char* value, void* data, uint32 color)
{
    DXUTListBoxItem* item = new DXUTListBoxItem;
    Utf8Copy(item->strText, sizeof(item->strText), value, 256);
    item->pData = data;
    SetRect(&item->rcActive, 0, 0, 0, 0);
    item->bSelected = false;
    item->dwColor = color;
    item->bNoHighlight = false;
    memset(item->strSubItems, 0, sizeof(item->strSubItems));
    HRESULT result = m_Items.Add(item);
    if (FAILED(result))
    {
        delete item;
        return result;
    }
    m_ScrollBar.SetTrackRange(0, m_Items.GetSize());
    return result;
}

HRESULT CDXUTListBox::InsertItem(int index, const char* value, void* data)
{
    if (index < 0 || index >= m_Items.GetSize())
        return AddItem(value, data, 0);
    DXUTListBoxItem* item = new DXUTListBoxItem;
    memset(item, 0, sizeof(*item));
    Utf8Copy(item->strText, sizeof(item->strText), value, 256);
    item->pData = data;
    HRESULT result = m_Items.Insert(index, item);
    if (FAILED(result))
    {
        delete item;
        return result;
    }
    if (m_nSelected >= index)
        m_nSelected++;
    m_ScrollBar.SetTrackRange(0, m_Items.GetSize());
    return result;
}

void CDXUTListBox::SetSubItemText(int row, int column, const char* value)
{
    if (row < 0 || row >= m_Items.GetSize() || column < 0 || column >= m_nColumnCount)
        return;
    memset(m_Items[row]->strSubItems[column], 0, sizeof(m_Items[row]->strSubItems[column]));
    Utf8Copy(m_Items[row]->strSubItems[column], sizeof(m_Items[row]->strSubItems[column]), value, 128);
}

DXUTListBoxItem* CDXUTListBox::GetItem(int row)
{
    if (row < 0 || row >= m_Items.GetSize())
        return nullptr;
    return m_Items[row];
}

void CDXUTListBox::RemoveAllItems()
{
    for (int i = 0; i < m_Items.GetSize(); ++i)
        delete m_Items[i];
    m_Items.RemoveAll();
    m_ScrollBar.SetTrackRange(0, 1);
}

void CDXUTListBox::RemoveItem(int index)
{
    if (index < 0 || index >= m_Items.GetSize())
        return;
    delete m_Items[index];
    m_Items.Remove(index);
    m_ScrollBar.SetTrackRange(0, m_Items.GetSize());
    if (m_nSelected >= m_Items.GetSize())
        m_nSelected = m_Items.GetSize() - 1;
    m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
}

void CDXUTListBox::SelectItem(int index)
{
    int count = m_Items.GetSize();
    if (!count)
        return;
    int old = m_nSelected;
    m_nSelected = index;
    if (m_nSelected < 0)
        m_nSelected = 0;
    if (m_nSelected >= count)
        m_nSelected = count - 1;
    if (old != m_nSelected)
    {
        if (m_dwStyle & 1)
            m_Items[m_nSelected]->bSelected = true;
        m_nSelStart = m_nSelected;
        m_ScrollBar.ShowItem(m_nSelected);
    }
    m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
}

int CDXUTListBox::GetSelectedIndex(int previous)
{
    if (previous < -1)
        return -1;
    if (m_dwStyle & 1)
    {
        int count = m_Items.GetSize();
        for (int i = previous + 1; i < count; ++i)
            if (m_Items[i]->bSelected)
                return i;
        return -1;
    }
    return m_nSelected;
}

// samp input helpers

char g_inputUtf8Text[4097];

// deviation: utf-8 in place of CP_ACP, the gui keeps utf-8 and converts at the network
const char* InputWideToUtf8(const wchar_t* text)
{
    memset(g_inputUtf8Text, 0, sizeof(g_inputUtf8Text));
    // all or nothing, as the codepage conversion it replaces
    char converted[sizeof(g_inputUtf8Text)];
    int length = 0;
    for (const wchar_t* end = text + wcslen(text); text < end;)
    {
        char bytes[4];
        int count = Utf8Encode(WideDecode(text, end), bytes);
        if (length + count >= (int)sizeof(g_inputUtf8Text))
            return g_inputUtf8Text;
        memcpy(converted + length, bytes, count);
        length += count;
    }
    memcpy(g_inputUtf8Text, converted, length);
    return g_inputUtf8Text;
}

void InputUtf8ToWide(const char* text, wchar_t* output, int capacity)
{
    memset(output, 0, capacity * sizeof(wchar_t));
    int length = 0;
    for (const char* end = text + strlen(text); text < end;)
    {
        wchar_t units[2];
        int count = WideEncode(Utf8Decode(text, end), units);
        if (length + count >= capacity)
        {
            memset(output, 0, capacity * sizeof(wchar_t));
            return;
        }
        memcpy(output + length, units, count * sizeof(wchar_t));
        length += count;
    }
}

wchar_t g_inputMaskedText[256];

const wchar_t* InputMaskWideText(const wchar_t* text)
{
    memset(g_inputMaskedText, 0, 511);
    int length = (int)wcslen(text);
    int i = 0;
    if (length <= 255)
    {
        for (; i != length; ++i)
            g_inputMaskedText[i] = 0x25cf;
        g_inputMaskedText[i] = 0;
    }
    return g_inputMaskedText;
}
