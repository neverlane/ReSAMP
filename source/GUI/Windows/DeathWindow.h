#pragma once

#include "../WinTypes.h"

class CGuiFont;

#define MAX_DISP_DEATH_MESSAGES 5

struct DeathWindowEntry
{
    // utf-8 names of up to 24 characters
    char killer[24 * 4 + 1];
    char victim[24 * 4 + 1];
    uint32 killerColor;
    uint32 victimColor;
    uint8 weapon;
};

class CDeathWindow
{
public:
    bool m_bEnabled;
    DeathWindowEntry m_entries[MAX_DISP_DEATH_MESSAGES];
    int m_nLongestNickWidth;
    int m_nWeaponWidth, m_nWeaponHeight;
    CGuiFont* m_pFont;
    CGuiFont* m_pWeaponFont;
    CGuiFont* m_pWeaponBackgroundFont;
    // SAMPAUX3 glyphs for the paused badge over player tags, made on first use
    bool m_bAuxiliaryFontsInitialized;
    CGuiFont* m_pAuxiliaryFont;
    CGuiFont* m_pAuxiliaryBackgroundFont;

    CDeathWindow();
    ~CDeathWindow();

    void ResetFonts();
    void CreateAuxiliaryFonts();
    void PushBack();
    void AddMessage(const char* killer, const char* victim, uint32 killerColor, uint32 victimColor, uint8 weapon);
    void AddEntry(const char* killer, const char* victim, uint32 killerColor, uint32 victimColor, uint8 weapon)
    {
        AddMessage(killer, victim, killerColor, victimColor, weapon);
    }
    void ToggleEnabled()
    {
        m_bEnabled = !m_bEnabled;
    }
    void Draw();

    static const char* GetWeaponSpriteId(uint8 weapon);

private:
    void DrawText(const char* text, RECT rect, uint32 color, int format);
    void DrawWeaponSprite(const char* glyph, RECT rect, uint32 color);
    SIZE GetWeaponSpriteRectSize();
};

extern CDeathWindow* pDeathWindow;
