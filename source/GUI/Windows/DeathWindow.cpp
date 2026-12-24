#include "DeathWindow.h"

#include "../../Core/Charset.h"
#include "../../Core/Platform/platform.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"

#include <string.h>

CDeathWindow* pDeathWindow;

// samp ships gtaweap3.ttf for the weapon icons
static const char s_weaponFontFace[] = "GTAWEAPON3";

CDeathWindow::CDeathWindow() :
    m_bEnabled(TRUE), m_nLongestNickWidth(0), m_nWeaponWidth(0), m_nWeaponHeight(0), m_pFont(nullptr), m_pWeaponFont(nullptr), m_pWeaponBackgroundFont(nullptr),
    m_bAuxiliaryFontsInitialized(FALSE), m_pAuxiliaryFont(nullptr), m_pAuxiliaryBackgroundFont(nullptr)
{
    memset(m_entries, 0, sizeof(m_entries));
    ResetFonts();
}

CDeathWindow::~CDeathWindow()
{
    delete m_pFont;
    delete m_pWeaponFont;
    delete m_pWeaponBackgroundFont;
    delete m_pAuxiliaryFont;
    delete m_pAuxiliaryBackgroundFont;
}

void CDeathWindow::CreateAuxiliaryFonts()
{
    m_pAuxiliaryFont = new CGuiFont;
    m_pAuxiliaryFont->Create(20, 0, 400, FONT_CHARSET_SYMBOL, FONT_QUALITY_DEFAULT, "SAMPAUX3");
    m_pAuxiliaryBackgroundFont = new CGuiFont;
    m_pAuxiliaryBackgroundFont->Create(22, 0, 400, FONT_CHARSET_SYMBOL, FONT_QUALITY_DEFAULT, "SAMPAUX3");
    m_bAuxiliaryFontsInitialized = TRUE;
}

void CDeathWindow::ResetFonts()
{
    delete m_pFont;
    delete m_pWeaponFont;
    delete m_pWeaponBackgroundFont;
    int height = FontGetDeathWindowHeight();
    m_pFont = new CGuiFont;
    m_pFont->Create(height, 0, FontGetWeight(), FONT_CHARSET_DEFAULT, FONT_QUALITY_DEFAULT, FontGetFace());
    RECT longest = {0, 0, 0, 0};
    m_pFont->DrawTextA(false, "LONGESTNICKNICK_NICKNICK", -1, &longest, DT_CALCRECT, 0xff000000);
    m_nLongestNickWidth = longest.right - longest.left;
    m_pWeaponFont = new CGuiFont;
    m_pWeaponFont->Create(height + 8, 0, 400, FONT_CHARSET_SYMBOL, FONT_QUALITY_DEFAULT, s_weaponFontFace);
    m_pWeaponBackgroundFont = new CGuiFont;
    m_pWeaponBackgroundFont->Create(height + 12, 0, 400, FONT_CHARSET_SYMBOL, FONT_QUALITY_DEFAULT, s_weaponFontFace);
    SIZE size = GetWeaponSpriteRectSize();
    m_nWeaponWidth = size.cx;
    m_nWeaponHeight = size.cy;
}

void CDeathWindow::PushBack()
{
    memmove(m_entries, m_entries + 1, sizeof(DeathWindowEntry) * (MAX_DISP_DEATH_MESSAGES - 1));
}

void CDeathWindow::AddMessage(const char* killer, const char* victim, uint32 killerColor, uint32 victimColor, uint8 weapon)
{
    PushBack();
    DeathWindowEntry* entry = &m_entries[MAX_DISP_DEATH_MESSAGES - 1];
    entry->weapon = weapon;
    entry->killerColor = killerColor;
    entry->victimColor = victimColor;
    // samp copies unbounded, names are capped here
    Utf8Copy(entry->killer, sizeof(entry->killer), killer ? killer : "", 24);
    Utf8Copy(entry->victim, sizeof(entry->victim), victim ? victim : "", 24);
}

void CDeathWindow::DrawText(const char* text, RECT rect, uint32 color, int format)
{
    format |= DT_NOCLIP;
    rect.top--;
    m_pFont->DrawTextA(true, text, -1, &rect, format, 0xff000000);
    rect.top += 2;
    m_pFont->DrawTextA(true, text, -1, &rect, format, 0xff000000);
    rect.top--;
    rect.left--;
    m_pFont->DrawTextA(true, text, -1, &rect, format, 0xff000000);
    rect.left += 2;
    m_pFont->DrawTextA(true, text, -1, &rect, format, 0xff000000);
    rect.left--;
    m_pFont->DrawTextA(true, text, -1, &rect, format, color);
}

void CDeathWindow::DrawWeaponSprite(const char* glyph, RECT rect, uint32 color)
{
    rect.top -= 5;
    m_pWeaponBackgroundFont->DrawTextA(true, "G", -1, &rect, DT_NOCLIP, 0xff000000);
    m_pWeaponBackgroundFont->DrawTextA(true, "G", -1, &rect, DT_NOCLIP | DT_CALCRECT, 0xff000000);
    m_pWeaponFont->DrawTextA(true, glyph, -1, &rect, DT_NOCLIP | DT_CENTER | DT_VCENTER, color);
}

SIZE CDeathWindow::GetWeaponSpriteRectSize()
{
    RECT rect = {0, 0, 100, 100};
    if (m_pWeaponBackgroundFont)
        m_pWeaponBackgroundFont->DrawTextA(false, "G", -1, &rect, DT_CALCRECT | DT_VCENTER, 0xff000000);
    SIZE size = {rect.right - rect.left, rect.bottom - rect.top};
    return size;
}

void CDeathWindow::Draw()
{
    int y = (int)(GuiScreenHeight() * 0.3);
    int x = (int)(GuiScreenWidth() * 0.75);
    int totalWidth = m_nWeaponWidth + m_nLongestNickWidth * 2;
    if (x + totalWidth > GuiScreenWidth())
        x = GuiScreenWidth() - totalWidth;
    int base = x, right = x + 60, bottom = y + 30;
    if (!m_pFont || !m_pWeaponFont || !m_bEnabled)
        return;
    RECT measured = {0, 0, 0, 0};
    for (int i = 0; i < MAX_DISP_DEATH_MESSAGES; i++)
    {
        DeathWindowEntry* entry = &m_entries[i];
        if (entry->killer[0] && entry->victim[0])
        {
            m_pFont->DrawTextA(false, entry->killer, -1, &measured, DT_CALCRECT, 0xffffffff);
            RECT rect = {x + m_nLongestNickWidth - (measured.right - measured.left), y, right, bottom};
            DrawText(entry->killer, rect, entry->killerColor, 0);
            x += m_nLongestNickWidth + 3;
            right = x + 35;
            RECT icon = {x, y, right, bottom};
            DrawWeaponSprite(GetWeaponSpriteId(entry->weapon), icon, 0xffffffff);
            right += m_nWeaponWidth;
            x += m_nWeaponWidth;
            RECT victim = {x, y, right, bottom};
            DrawText(entry->victim, victim, entry->victimColor, 0);
            x = base;
        }
        else if (!entry->killer[0] && entry->victim[0])
        {
            m_pFont->DrawTextA(false, entry->victim, -1, &measured, DT_CALCRECT, 0xff000000);
            RECT rect = {x + m_nLongestNickWidth - (measured.right - measured.left), y, right, bottom};
            DrawText(entry->victim, rect, entry->victimColor, 0);
            int left = x + m_nLongestNickWidth + 3;
            right = left + 35;
            uint32 color = 0xffffffff;
            if (entry->weapon == 200)
                color = 0xff1111aa;
            else if (entry->weapon == 201)
                color = 0xffaa1111;
            RECT icon = {left, y, right, bottom};
            DrawWeaponSprite(GetWeaponSpriteId(entry->weapon), icon, color);
        }
        y += m_nWeaponHeight + 5;
        bottom += m_nWeaponHeight + 5;
        right = x + 60;
    }
}

const char* CDeathWindow::GetWeaponSpriteId(uint8 weapon)
{
    switch (weapon)
    {
        case 0:
            return "%";
        case 1:
            return "B";
        case 2:
            return ">";
        case 3:
            return "(";
        case 4:
            return "C";
        case 5:
            return "?";
        case 6:
            return "&";
        case 7:
            return "\"";
        case 8:
            return "!";
        case 9:
            return "1";
        case 10:
        case 11:
        case 12:
        case 13:
            return "E";
        case 14:
            return "$";
        case 15:
            return "#";
        case 16:
            return "@";
        case 17:
            return "D";
        case 22:
            return "6";
        case 23:
            return "2";
        case 24:
            return "3";
        case 25:
            return "=";
        case 26:
            return "0";
        case 27:
            return "+";
        case 28:
            return "I";
        case 29:
            return "8";
        case 30:
            return "H";
        case 31:
            return "5";
        case 32:
            return "7";
        case 33:
            return ".";
        case 34:
            return "A";
        case 35:
            return "4";
        case 36:
            return ")";
        case 37:
            return "P";
        case 38:
            return "F";
        case 39:
            return "<";
        case 40:
            return ";";
        case 41:
            return "/";
        case 42:
            return ",";
        case 46:
            return ":";
        case 49:
            return "L";
        case 50:
            return "R";
        case 51:
            return "Q";
        case 53:
            return "J";
        case 54:
            return "K";
        case 200:
        case 201:
            return "N";
    }
    return "J";
}
