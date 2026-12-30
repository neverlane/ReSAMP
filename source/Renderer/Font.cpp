#include "Font.h"

#include "../Core/Exceptions.h"
#include "../Core/FileMgr.h"
#include "../Core/Maths/Rect.h"
#include "Draw.h"
#include "RenderZone.h"
#include "RwStuff/TxdStore.h"
#include "ScreenScale.h"
#include "Sprite.h"
#include "Sprite2d.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <string.h>

bool CFont::NewLine;
uint8 CFont::PS2Symbol;
CFontDetails CFont::Details;
CFontRenderState CFont::RenderState;
CSprite2d CFont::Sprite[NUM_FONT_TEXTURES];
CSprite2d CFont::PS2Sprite[FO_MAX_PS2_SYMBOLS];
CFontSize CFont::Size[NUM_FONT_TEXTURES];
CFontTokenColours CFont::TokenColours;
void (*CFont::InsertControlKeys)(char* pString);

// entry 0x30 is 0
static const uint16 foreign_table[128] = {
    0,    0,    0,    0, 0,    0, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0, 0,    0,    0,    0,    0, 0,    0, 0, 0,    0,    0,    0,    0, 0, 0,
    0,    0xb0, 0,    0, 0,    0, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0, 0,    0,    0,    0xb1, 0, 0,    0, 0, 0,    0x5f, 0,    0,    0, 0, 0xaf,
    0x80, 0x81, 0x82, 0, 0x83, 0, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0, 0xad, 0x8e, 0x8f, 0x90, 0, 0x91, 0, 0, 0x92, 0x93, 0x94, 0x95, 0, 0, 0x96,
    0x97, 0x98, 0x99, 0, 0x9a, 0, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f, 0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0, 0xae, 0xa5, 0xa6, 0xa7, 0, 0xa8, 0, 0, 0xa9, 0xaa, 0xab, 0xac, 0, 0, 0,
};

static char fontBuffer[FONT_BUFFER_SIZE];
static char* pFontBufferPosn;

void AsciiToGxtChar(const char* aStr, char* pOutput)
{
    if (!pOutput)
        return;
    if (!aStr)
    {
        *pOutput = 0;
        return;
    }

    while (*aStr)
        *pOutput++ = *aStr++;
    *pOutput = 0;
}

void CFont::Initialise(const char* pValuesPath, const CFontTokenColours& Colours, void (*pInsertControlKeys)(char* pString))
{
    TokenColours = Colours;
    InsertControlKeys = pInsertControlKeys;

    int32 fontTxdId = CTxdStore::AddTxdSlot("fonts");
    CTxdStore::LoadTxd(fontTxdId, "MODELS\\FONTS.TXD");
    CTxdStore::AddRef(fontTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(fontTxdId);

    Sprite[0].SetTexture("font2", "font2m");
    Sprite[1].SetTexture("font1", "font1m");

    LoadFontValues(pValuesPath);

    SetScale(1.0f, 1.0f);
    SetSlantRefPoint(CDraw::GetScreenWidth(), 0.0f);
    SetSlant(0.0f);
    SetColor(CRGBA(255, 255, 255, 0));
    SetOrientation(FO_LEFT);
    SetJustify(false);
    SetWrapx(CDraw::GetScreenWidth());
    SetCentreSize(CDraw::GetScreenWidth());
    SetBackground(false, false);
    SetBackgroundColor(CRGBA(128, 128, 128, 128));
    SetProportional(true);
    SetFontStyle(FO_FONT_STYLE_BANK);
    SetRightJustifyWrap(0.0f);
    SetAlphaFade(255.0f);
    SetDropShadowPosition(0);

    CTxdStore::PopCurrentTxd();

    fontTxdId = CTxdStore::AddTxdSlot("ps2btns");
    CTxdStore::LoadTxd(fontTxdId, "MODELS\\PCBTNS.TXD");
    CTxdStore::AddRef(fontTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(fontTxdId);
    PS2Sprite[1].SetTexture("up", "upA");
    PS2Sprite[2].SetTexture("down", "downA");
    PS2Sprite[3].SetTexture("left", "leftA");
    PS2Sprite[4].SetTexture("right", "rightA");
    CTxdStore::PopCurrentTxd();
}

float CFont::GetRenderedCharacterWidth(uint8 Character)
{
    if (Character == '?')
        Character = 0;

    if (RenderState.Proportional == true)
        return Size[RenderState.Style].x[Character];

    return Size[RenderState.Style].NonProportionalWidth;
}

float CFont::GetCharacterSize(uint8 Character)
{
    if (Character == '?')
        Character = 0;

    if (Details.ExtraFont)
        Character = FindSubFontCharacter(Character, Details.ExtraFont);
    else
        Character = RemapCharacterWithoutGraphic(Character);

    if (Details.Proportional)
        return ((float)Size[Details.Style].x[Character] + Details.EdgeAmount) * Details.ScaleX;
    return ((float)Size[Details.Style].NonProportionalWidth + Details.EdgeAmount) * Details.ScaleX;
}

// the line after a section's title, which has to be there
static char* LoadFontValueLine(FILE* fid, const char* pPath)
{
    char* pLine = CFileMgr::LoadLine(fid);
    if (!pLine)
        FatalError("%s is cut short", pPath);
    return pLine;
}

void CFont::LoadFontValues(const char* pPath)
{
    char title[32];
    uint8 font_number_in_use = 0;
    int32 num[8];
    char* pLine;

    FILE* fid = CFileMgr::OpenFile(pPath, "rb");

    while ((pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == 0)
            continue;

        sscanf(pLine, "%31s", title);

        if (!strcmp(title, "[TOTAL_FONTS]"))
        {
            pLine = LoadFontValueLine(fid, pPath);
            sscanf(pLine, "%d", &num[0]);
        }
        else if (!strcmp(title, "[FONT_ID]"))
        {
            pLine = LoadFontValueLine(fid, pPath);
            sscanf(pLine, "%d", &num[0]);
            font_number_in_use = num[0];
        }
        else if (!strcmp(title, "[REPLACEMENT_SPACE_CHAR]"))
        {
            pLine = LoadFontValueLine(fid, pPath);
            sscanf(pLine, "%d", &num[0]);
            Size[font_number_in_use].x[FONT_REPLACEMENT_SPACE_CHAR] = num[0];
        }
        else if (!strcmp(title, "[PROP]"))
        {
            for (uint16 char_num = 0; char_num < FONT_NUM_PROP_CHARACTERS; char_num += 8)
            {
                pLine = LoadFontValueLine(fid, pPath);
                sscanf(pLine, "%d  %d  %d  %d  %d  %d  %d  %d", &num[0], &num[1], &num[2], &num[3], &num[4], &num[5], &num[6], &num[7]);
                for (uint8 c = 0; c < 8; c++)
                    Size[font_number_in_use].x[char_num + c] = num[c];
            }
        }
        else if (!strcmp(title, "[UNPROP]"))
        {
            pLine = LoadFontValueLine(fid, pPath);
            sscanf(pLine, "%d", &num[0]);
            Size[font_number_in_use].NonProportionalWidth = num[0];
        }
    }

    CFileMgr::CloseFile(fid);
}

void CFont::Shutdown()
{
    int32 fontTxdId;

    Sprite[0].Delete();
    Sprite[1].Delete();

    fontTxdId = CTxdStore::FindTxdSlot("fonts");

    CTxdStore::RemoveTxdSlot(fontTxdId);

    for (uint8 c = 1; c < 5; c++)
        PS2Sprite[c].Delete();

    fontTxdId = CTxdStore::FindTxdSlot("ps2btns");
    CTxdStore::RemoveTxdSlot(fontTxdId);
}

// a button symbol's width at the current scale, as PrintChar draws it and RenderFontBuffer steps past it
#define BUTTON_SPRITE_WIDTH() (RenderState.ScaleY * 17.0f)

void CFont::InitPerFrame()
{
    SetDropShadowPosition(0);
    NewLine = false;
    PS2Symbol = FO_PS2_NONE;
    RenderState.Style = -1;
    pFontBufferPosn = fontBuffer;
    CSprite::InitSpriteBuffer();
}

void CFont::PrintChar(float x, float y, uint8 Character)
{
    if (y < 0.0f || CDraw::GetScreenHeight() < y || x < 0.0f || CDraw::GetScreenWidth() < x)
        return;

    if (PS2Symbol)
    {
        CRect rect(x, y + RenderState.ScaleY * 2.0f, x + BUTTON_SPRITE_WIDTH(), y + RenderState.ScaleY * 19.0f);
        PS2Sprite[PS2Symbol].Draw(rect, CRGBA(255, 255, 255, RenderState.Colour.alpha));
        return;
    }
    else
    {
        bool CharacterIsSpace;
        float Texx, Texy;
        float Width;

        CharacterIsSpace = false;
        if (Character == 0 || Character == '?')
        {
            CharacterIsSpace = true;
            Character = 0;
        }

        Width = GetRenderedCharacterWidth(Character) / FONT_GLYPH_SIZE;

        if (RenderState.ExtraFont && Character == FONT_REPLACEMENT_SPACE_CHAR)
            Character = 0;

        Texy = Character >> 4;
        Texx = Character & 0xF;
        Texx = Texx / 16.0f;

        if (RenderState.Style == FO_FONT_STYLE_BANK || RenderState.Style == FO_FONT_STYLE_STANDARD)
        {
            Texy = Texy / 12.8;
            if (!CharacterIsSpace && RenderState.Slope == 0.0f)
            {
                if (Character >= 192)
                {
                    CRect rect(x, y, x + RenderState.ScaleX * FONT_GLYPH_SIZE, y + HALF_GLYPH_HEIGHT(RenderState.ScaleY, FONT_GLYPH_SIZE));
                    CSprite2d::AddToBuffer(rect, RenderState.Colour, Texx, Texy + 0.0021f, Texx + 0.0625f - 0.001f, Texy + 0.0021f, Texx, Texy + 0.078125f - 0.016f,
                                           Texx + 0.0625f - 0.001f, Texy + 0.078125f - 0.015f);
                }
                else
                {
                    CRect rect(x, y, x + RenderState.ScaleX * FONT_GLYPH_SIZE, y + HALF_GLYPH_HEIGHT(RenderState.ScaleY, FONT_TALL_GLYPH_HEIGHT));
                    CSprite2d::AddToBuffer(rect, RenderState.Colour, Texx, Texy + 0.0021f, Texx + 0.0625f - 0.001f, Texy + 0.0021f, Texx, Texy + 0.078125f - 0.0021f,
                                           Texx + 0.0625f - 0.001f, Texy + 0.078125f - 0.0021f);
                }
            }
            else if (!CharacterIsSpace)
            {
                CRect rect(x, y + 0.015f, x + RenderState.ScaleX * FONT_GLYPH_SIZE, y + 0.015f + HALF_GLYPH_HEIGHT(RenderState.ScaleY, FONT_TALL_GLYPH_HEIGHT));
                CSprite2d::AddToBuffer(rect, RenderState.Colour, Texx, Texy + 0.00055f, Texx + 0.0625f - 0.001f, Texy + 0.0021f + 0.01f, Texx, Texy + 0.078125f - 0.009f,
                                       Texx + 0.0625f - 0.001f, Texy + 0.078125f - 0.0021f + 0.01f);
            }
        }
        else
        {
            Texy = Texy / 16.0f;
            if (!CharacterIsSpace)
            {
                CRect rect(x, y, x + Width * (RenderState.ScaleX * FONT_GLYPH_SIZE), y + HALF_GLYPH_HEIGHT(RenderState.ScaleY, FONT_GLYPH_SIZE));
                CSprite2d::AddToBuffer(rect, RenderState.Colour, Texx, Texy, Texx + Width / 16.0f, Texy, Texx, Texy + 0.0625f, Texx + Width / 16.0f - 0.0001f,
                                       Texy + 0.0625f - 0.0001f);
            }
        }
    }
}

void CFont::RenderFontBuffer()
{
    uint8 ThisChar;
    CRGBA rgba;
    CRGBA temp_rgba;

    if (pFontBufferPosn == fontBuffer)
        return;
    ZoneScopedN("CFont::RenderFontBuffer");

    Sprite[RenderState.Style].SetRenderState();

    rw::SetRenderState(rw::VERTEXALPHA, TRUE);

    char* pBufferPosn = fontBuffer;
    RenderState = *(CFontRenderState*)pBufferPosn;

    float x = RenderState.x;
    float y = RenderState.y;

    rgba = RenderState.Colour;

    pBufferPosn += sizeof(CFontRenderState);

    while (pBufferPosn < pFontBufferPosn)
    {
        if (*pBufferPosn == '\0')
        {
            pBufferPosn++;
            while ((uintptr_t)pBufferPosn & 3)
                pBufferPosn++;

            if (pBufferPosn >= pFontBufferPosn)
                break;

            RenderState = *(CFontRenderState*)pBufferPosn;

            x = RenderState.x;
            y = RenderState.y;

            temp_rgba = RenderState.Colour;
            rgba = temp_rgba;

            pBufferPosn += sizeof(CFontRenderState);
        }

        PS2Symbol = FO_PS2_NONE;

        while (*pBufferPosn == '~' && !PS2Symbol)
        {
            pBufferPosn = ParseToken(pBufferPosn, rgba, RenderState.Shadow, NULL);

            if (!RenderState.Shadow)
                RenderState.Colour = rgba;
        }

        ThisChar = *pBufferPosn - ' ';

        if (RenderState.ExtraFont)
            ThisChar = FindSubFontCharacter(ThisChar, RenderState.ExtraFont);
        else
            ThisChar = RemapCharacterWithoutGraphic(ThisChar);

        if (RenderState.Slope != 0.0f)
            y = RenderState.Slope * (RenderState.SlopeRefX - x) + RenderState.SlopeRefY;

        if (!PS2Symbol || !RenderState.Shadow)
            PrintChar(x, y, ThisChar);

        if (PS2Symbol)
        {
            x += RenderState.EdgeAmount + BUTTON_SPRITE_WIDTH();
        }
        else
            x += (GetRenderedCharacterWidth(ThisChar) + RenderState.EdgeAmount) * RenderState.ScaleX;

        if (ThisChar == 0)
            x += RenderState.PixelsToAdd;

        if (*pBufferPosn != '\0' && !PS2Symbol)
            pBufferPosn++;

        if (PS2Symbol)
        {
            PS2Symbol = FO_PS2_NONE;
            Sprite[RenderState.Style].SetRenderState();
        }
    }

    CSprite::FlushSpriteBuffer();

    CSprite2d::RenderVertexBuffer();

    pFontBufferPosn = fontBuffer;
}

void CFont::RenderString(float x, float y, char* pCharacterStart, char* pCharacterEnd, float PixelsToAdd)
{
    CRGBA ColourInUse = Details.Color;

    if (RenderState.Style != Details.Style)
    {
        RenderFontBuffer();
        RenderState.Style = Details.Style;
    }

    if (Details.DropAmount != 0.0f)
    {
        Details.Shadow = true;

        CRGBA colour = Details.Color;
        int16 dropAmount = Details.DropAmount;

        Details.Color = Details.DropColor;
        Details.DropAmount = 0;

        if (Details.Slope != 0.0f)
        {
            Details.SlopeRefX += SCREEN_SCALE_X(dropAmount);
            Details.SlopeRefY += SCREEN_SCALE_Y(dropAmount);
        }

        RenderString(x + SCREEN_SCALE_X(dropAmount), y + SCREEN_SCALE_Y(dropAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);

        Details.Color = colour;
        Details.DropAmount = dropAmount;
        Details.Shadow = false;
    }
    else if (Details.EdgeAmount != 0.0f)
    {
        Details.Shadow = true;

        CRGBA colour = Details.Color;
        int16 edgeAmount = Details.EdgeAmount;

        Details.Color = Details.DropColor;
        Details.EdgeAmount = 0;

        if (Details.Slope != 0.0f)
        {
            Details.SlopeRefX += SCREEN_SCALE_X(edgeAmount);
            Details.SlopeRefY += SCREEN_SCALE_Y(edgeAmount);
        }

        RenderString(x + SCREEN_SCALE_X(edgeAmount), y - SCREEN_SCALE_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x - SCREEN_SCALE_X(edgeAmount), y - SCREEN_SCALE_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x + SCREEN_SCALE_X(edgeAmount), y + SCREEN_SCALE_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x - SCREEN_SCALE_X(edgeAmount), y + SCREEN_SCALE_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);

        RenderString(x + SCREEN_SCALE_X(edgeAmount), y, pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x - SCREEN_SCALE_X(edgeAmount), y, pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x, y + SCREEN_SCALE_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x, y - SCREEN_SCALE_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);

        Details.Color = colour;
        Details.EdgeAmount = edgeAmount;
        Details.Shadow = false;
    }

    // the text is 8-bit: 52 bytes are kept free
    if (pFontBufferPosn >= &fontBuffer[FONT_BUFFER_SIZE] - (pCharacterEnd - pCharacterStart + 52))
        RenderFontBuffer();

    CFontRenderState* pFontRenderState = (CFontRenderState*)pFontBufferPosn;
    pFontRenderState->x = x;
    pFontRenderState->y = y;
    pFontRenderState->ScaleX = Details.ScaleX;
    pFontRenderState->ScaleY = Details.ScaleY;
    pFontRenderState->Colour = Details.Color;
    pFontRenderState->PixelsToAdd = PixelsToAdd;
    pFontRenderState->Slope = Details.Slope;
    pFontRenderState->SlopeRefX = Details.SlopeRefX;
    pFontRenderState->SlopeRefY = Details.SlopeRefY;
    pFontRenderState->ExtraFont = Details.ExtraFont;
    pFontRenderState->Proportional = Details.Proportional;
    pFontRenderState->Style = Details.Style;
    pFontRenderState->Shadow = Details.Shadow;
    pFontRenderState->EdgeAmount = Details.EdgeSpace;

    pFontBufferPosn = (char*)((CFontRenderState*)pFontBufferPosn + 1);

    while (pCharacterStart < pCharacterEnd)
    {
        if (*pCharacterStart == '~')
        {
            CRGBA colour = Details.Color;
            const char* pTokenEnd = ParseToken(pCharacterStart, colour, RenderState.Shadow, NULL);

            if (!Details.Shadow && !PS2Symbol)
            {
                Details.Color.red = colour.red;
                Details.Color.green = colour.green;
                Details.Color.blue = colour.blue;
                ColourInUse = Details.Color;
            }

            PS2Symbol = FO_PS2_NONE;

            while (pCharacterStart != pTokenEnd)
                *pFontBufferPosn++ = *pCharacterStart++;
        }
        else
            *pFontBufferPosn++ = *pCharacterStart++;
    }

    *pFontBufferPosn++ = 0;

    while ((uintptr_t)pFontBufferPosn & 3)
        pFontBufferPosn++;

    if (!Details.Shadow)
        Details.Color = ColourInUse;
}

void CFont::PrintStringFromBottom(float x, float Bottomy, char* pCharacters)
{
    int16 NumberLines;

    NumberLines = GetNumberLines(x, Bottomy, pCharacters);

    Bottomy -= NumberLines * (HALF_GLYPH_HEIGHT(Details.ScaleY, FONT_GLYPH_SIZE) + Details.ScaleY * FONT_LINE_SPACING);

    if (Details.Slope != 0.0f)
        Bottomy -= Details.Slope * (Details.SlopeRefX - x) + Details.SlopeRefY;

    PrintString(x, Bottomy, pCharacters);
}

void CFont::PrintString(float x, float y, char* pCharacters)
{
    ZoneScopedN("CFont::PrintString");
    if (*pCharacters != '*' && *pCharacters != '\0')
    {
        if (Details.Background)
        {
            RenderState.Colour.red = Details.Color.red;
            RenderState.Colour.green = Details.Color.green;
            RenderState.Colour.blue = Details.Color.blue;

            CRect TextBox;
            GetTextRect(&TextBox, x, y, pCharacters);

            if (Details.BackgroundOutline)
            {
                TextBox.top -= 1.0f;
                TextBox.bottom += 1.0f;
                TextBox.left -= 1.0f;
                TextBox.right += 1.0f;
            }
            CSprite2d::DrawRect(TextBox, Details.BGColor);

            Details.Background = false;
        }

        ProcessStringToDisplay(x, y, pCharacters);
    }
}

int16 CFont::GetNumberLines(float x, float y, char* pCharacters)
{
    return ProcessCurrentString(false, x, y, pCharacters);
}

void CFont::ProcessStringToDisplay(float x, float y, char* pCharacters)
{
    ProcessCurrentString(true, x, y, pCharacters);
}

// the loop's second term, `&& *pNewStringChars`, is redundant
int16 CFont::ProcessCurrentString(bool PrintTheString, float x, float y, char* NewStringChars)
{
    char* pNewStringChars = NewStringChars;
    char NewTempChars[1024];            // sa-mp: long textdraws (original 256)
    bool FirstWord;
    int16 NumberSpaces = 0;
    float LastWordEndx;
    char* LineCharStart;
    float TempLengthTest;
    float TempCoorx;
    int16 NumberLines = 0;
    char PreviousColourTokenUsed;

    CRGBA original_colour = Details.Color;

    FirstWord = true;
    PreviousColourTokenUsed = 0;
    LastWordEndx = 0.0f;

    float fCurrentX = 0.0f;
    LineCharStart = pNewStringChars;
    if (!Details.Centre && !Details.RightJustify)
        fCurrentX = x;
    else
        fCurrentX = 0.0f;

    float fCurrentY = y;

    while (*pNewStringChars != '\0' && *pNewStringChars)
    {
        PS2Symbol = FO_PS2_NONE;

        float WordWidth = GetStringWidth(pNewStringChars, false);

        if (*pNewStringChars == '~')
        {
            CRGBA colour;
            pNewStringChars = ParseToken(pNewStringChars, colour, true, &PreviousColourTokenUsed);
        }

        if (!Details.Centre)
        {
            if (Details.RightJustify)
                TempLengthTest = x - Details.RightJustifyWrap;
            else
                TempLengthTest = Details.WrapEnd;
        }
        else
            TempLengthTest = Details.Centrex;

        if ((fCurrentX + WordWidth > TempLengthTest && !FirstWord) || NewLine)
        {
            float PixelsToAdd = 0.0f;
            char* LastCharOfLine;

            if (PS2Symbol)
                pNewStringChars -= 3;

            if (NewLine)
                LastCharOfLine = pNewStringChars - 3;
            else
                LastCharOfLine = pNewStringChars;

            if (Details.Justify && !Details.Centre)
                PixelsToAdd = (Details.WrapEnd - LastWordEndx) / NumberSpaces;

            if (!Details.Centre)
            {
                if (!Details.RightJustify)
                    TempCoorx = x;
                else
                {
                    fCurrentX -= GetCharacterSize(0);
                    TempCoorx = x - fCurrentX;
                }
            }
            else
                TempCoorx = x - fCurrentX * 0.5f;

            NumberLines++;
            if (PrintTheString)
                RenderString(TempCoorx, fCurrentY, LineCharStart, LastCharOfLine, PixelsToAdd);

            if (PreviousColourTokenUsed)
            {
                char colourToken[4];
                StrPrintf(colourToken, "~%c~", PreviousColourTokenUsed);

                AsciiToGxtChar(colourToken, NewTempChars);

                if (NewLine)
                    LastCharOfLine += 3;

                // sa-mp: bounded, the rest of a long line may not fit
                size_t nUsed = strlen(NewTempChars);
                size_t nRest = strlen(LastCharOfLine);
                if (nUsed + nRest >= sizeof(NewTempChars))
                    nRest = sizeof(NewTempChars) - 1 - nUsed;
                memmove(NewTempChars + nUsed, LastCharOfLine, nRest);
                NewTempChars[nUsed + nRest] = '\0';
                pNewStringChars = NewTempChars;

                PreviousColourTokenUsed = 0;
            }

            NewLine = false;

            fCurrentY += HALF_GLYPH_HEIGHT(Details.ScaleY, FONT_GLYPH_SIZE) + Details.ScaleY * FONT_LINE_SPACING;

            if (Details.Centre || Details.RightJustify)
                fCurrentX = 0.0f;
            else
                fCurrentX = x;

            LineCharStart = pNewStringChars;
            NumberSpaces = 0;
            LastWordEndx = 0.0f;
            FirstWord = true;
        }
        else
        {
            fCurrentX += WordWidth;
            pNewStringChars = GetNextSpace(pNewStringChars);

            if (*pNewStringChars == '\0')
            {
                if (!Details.Centre)
                {
                    if (!Details.RightJustify)
                        TempCoorx = x;
                    else
                        TempCoorx = x - fCurrentX;
                }
                else
                    TempCoorx = x - fCurrentX * 0.5f;

                NumberLines++;
                if (PrintTheString)
                    RenderString(TempCoorx, fCurrentY, LineCharStart, pNewStringChars, 0.0f);
            }
            else
            {
                if (!FirstWord)
                    NumberSpaces++;

                if (*pNewStringChars == '~')
                {
                }
                else
                {
                    fCurrentX += GetCharacterSize(0);
                    pNewStringChars++;
                }

                LastWordEndx = fCurrentX;
                FirstWord = false;
            }
        }

        if (PS2Symbol)
            PS2Symbol = FO_PS2_NONE;
    }

    if (PrintTheString)
        SetColor(original_colour);

    return NumberLines;
}

void CFont::GetTextRect(CRect* pRect, float x, float y, char* pCharacters)
{
    uint8 NumberLines = GetNumberLines(x, y, pCharacters);

    if (Details.Centre)
    {
        pRect->left = x - (Details.Centrex * 0.5f + FONT_TEXT_RECT_MARGIN);
        pRect->right = x + (Details.Centrex * 0.5f + FONT_TEXT_RECT_MARGIN);
    }
    else if (Details.RightJustify)
    {
        pRect->left = Details.RightJustifyWrap - FONT_TEXT_RECT_MARGIN;
        pRect->right = x + FONT_TEXT_RECT_MARGIN;
    }
    else
    {
        pRect->left = x - FONT_TEXT_RECT_MARGIN;
        pRect->right = Details.WrapEnd + FONT_TEXT_RECT_MARGIN;
    }

    pRect->top = y - FONT_TEXT_RECT_MARGIN;
    pRect->bottom = y + (HALF_GLYPH_HEIGHT(Details.ScaleY, FONT_GLYPH_SIZE) + Details.ScaleY * FONT_LINE_SPACING) * NumberLines + FONT_TEXT_RECT_MARGIN;
}

float CFont::GetCharacterSize(uint8 Character, const CFontTextStyle& style)
{
    if (Character == '?')
        Character = 0;

    uint8 new_font;
    uint8 extrafont;

    switch (style.Style)
    {
        case FO_FONT_STYLE_HEADING:
            new_font = FO_FONT_STYLE_STANDARD;
            extrafont = SUBFONT_STANDARD;
            break;
        case FO_FONT_STYLE_SPACEAGE:
            new_font = FO_FONT_STYLE_BANK;
            extrafont = SUBFONT_LETTERS_ONLY;
            break;
        default:
            new_font = style.Style;
            extrafont = SUBFONT_NOT_USED;
            break;
    }

    if (extrafont)
        Character = FindSubFontCharacter(Character, extrafont);
    else
        Character = RemapCharacterWithoutGraphic(Character);

    if (style.Proportional)
    {
        float fWidth = Size[new_font].x[Character];
        return (fWidth + style.Edge) * style.ScaleX;
    }
    float fWidth = Size[new_font].NonProportionalWidth;
    return (fWidth + style.Edge) * style.ScaleX;
}

float CFont::GetStringWidth(char* pInCharacters, bool bIncludeSpaces, const CFontTextStyle* pStyle)
{
    char* pCharacters = pInCharacters;

    float Width = 0.0f;
    bool FoundTilda = false;
    bool FoundWord = false;
    char TempString[FONT_MAX_WIDTH_STRING];
    int32 NewCharLoop;

    int32 TotalLength = (int32)strlen(pCharacters);

    for (NewCharLoop = 0; NewCharLoop < (TotalLength > FONT_MAX_WIDTH_STRING - 1 ? FONT_MAX_WIDTH_STRING - 1 : TotalLength); NewCharLoop++)
        TempString[NewCharLoop] = pCharacters[NewCharLoop];
    TempString[NewCharLoop] = 0;

    InsertControlKeys(TempString);

    pCharacters = TempString;

    while ((*pCharacters != ' ' || bIncludeSpaces) && *pCharacters != '\0')
    {
        if (*pCharacters == '~')
        {
            if (!bIncludeSpaces && (FoundTilda || FoundWord))
                return Width;

            pCharacters++;
            while (*pCharacters != '~')
                pCharacters++;
            pCharacters++;

            if (FoundWord || *pCharacters == '~')
                FoundTilda = true;
        }
        else
        {
            if (!bIncludeSpaces && *pCharacters == ' ' && FoundTilda)
                return Width;

            if (!pStyle)
                Width += GetCharacterSize(*pCharacters - ' ');
            else
                Width += GetCharacterSize(*pCharacters - ' ', *pStyle);

            pCharacters++;
            FoundWord = true;
        }
    }

    return Width;
}

char* CFont::GetNextSpace(char* pCharacters)
{
    while (*pCharacters != ' ' && *pCharacters != '\0' && *pCharacters != '~')
        pCharacters++;

    return pCharacters;
}

static CRGBA WithAlpha(const CRGBA& colour, uint8 alpha)
{
    return CRGBA(colour.red, colour.green, colour.blue, alpha);
}

char* CFont::ParseToken(char* pCharacters, CRGBA& color, bool shadow, char* latest_token)
{
    pCharacters++;

    switch (*pCharacters)
    {
        case 'R':
        case 'r':
            if (!shadow)
                color = WithAlpha(TokenColours.Red, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'G':
        case 'g':
            if (!shadow)
                color = WithAlpha(TokenColours.Green, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'B':
        case 'b':
            if (!shadow)
                color = WithAlpha(TokenColours.Blue, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'W':
        case 'w':
            if (!shadow)
                color = WithAlpha(TokenColours.White, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'H':
        case 'h':
            if (!shadow)
            {
                uint32 r, g, b;
                float fRed = color.red * FONT_HIGHLIGHT_SCALE;
                r = CMaths::Min(fRed, 255.0f);
                g = CMaths::Min(color.green * FONT_HIGHLIGHT_SCALE, 255.0f);
                b = CMaths::Min(color.blue * FONT_HIGHLIGHT_SCALE, 255.0f);
                color = CRGBA(r, g, b, color.alpha);
            }
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'Y':
        case 'y':
            if (!shadow)
                color = WithAlpha(TokenColours.Yellow, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'P':
        case 'p':
            if (!shadow)
                color = WithAlpha(TokenColours.Purple, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'l':
            if (!shadow)
                color = WithAlpha(TokenColours.Black, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'S':
        case 's':
            if (!shadow)
                color = WithAlpha(TokenColours.White, color.alpha);
            if (latest_token)
                *latest_token = *pCharacters;
            break;
        case 'Q':
        case 'q':
            PS2Symbol = FO_PS2_SQUARE;
            break;
        case 'T':
        case 't':
            PS2Symbol = FO_PS2_TRIANGLE;
            break;
        case 'O':
        case 'o':
            PS2Symbol = FO_PS2_CIRCLE;
            break;
        case 'X':
        case 'x':
            PS2Symbol = FO_PS2_CROSS;
            break;
        case '<':
            PS2Symbol = FO_PS2_DPAD_LEFT;
            break;
        case '>':
            PS2Symbol = FO_PS2_DPAD_RIGHT;
            break;
        case 'U':
        case 'u':
            PS2Symbol = FO_PS2_DPAD_UP;
            break;
        case 'D':
        case 'd':
            PS2Symbol = FO_PS2_DPAD_DOWN;
            break;
        case 'K':
        case 'k':
            PS2Symbol = FO_PS2_L1;
            break;
        case 'M':
        case 'm':
            PS2Symbol = FO_PS2_L2;
            break;
        case 'A':
        case 'a':
            PS2Symbol = FO_PS2_L3;
            break;
        case 'J':
        case 'j':
            PS2Symbol = FO_PS2_R1;
            break;
        case 'V':
        case 'v':
            PS2Symbol = FO_PS2_R2;
            break;
        case 'C':
        case 'c':
            PS2Symbol = FO_PS2_R3;
            break;
        case 'N':
        case 'n':
            NewLine = true;
            break;
    }

    while (*pCharacters != '~')
        pCharacters++;

    if (*pCharacters == '\0')
        return pCharacters + 2;
    return pCharacters + 1;
}

uint8 CFont::FindSubFontCharacter(uint8 Character, uint8 subfont_type)
{
    if (subfont_type == SUBFONT_STANDARD)
    {
        if (Character == 26)
            return 154;

        if (Character >= 8 && Character <= 9)
        {
            Character += 86;
            return Character;
        }

        if (Character == 4)
            return 93;
        if (Character == 7)
            return 206;
        if (Character == 14)
            return 207;
        if (Character == 1)
            return 208;
    }

    if (Character == 143)
        return 205;
    if (Character == 31)
        return 91;
    if (Character == 6)
        return 10;
    if (Character == 62)
        return 32;

    if (Character >= 16 && Character <= 25)
    {
        Character += 128;
        return Character;
    }
    if (Character >= 33 && Character <= 58)
    {
        Character += 122;
        return Character;
    }
    if (Character >= 65 && Character <= 90)
    {
        Character += 90;
        return Character;
    }
    if (Character >= 96 && Character <= 118)
    {
        Character += 85;
        return Character;
    }
    if (Character >= 119 && Character <= 140)
    {
        Character += 62;
        return Character;
    }
    if (Character >= 141 && Character <= 142)
        return 204;

    return Character;
}

uint8 CFont::character_code(uint8 a)
{
    if (a >= 128)
        return foreign_table[a - 128];
    return a;
}

void CFont::SetScale(float fWidth, float fHeight)
{
    Details.ScaleX = fWidth;
    Details.ScaleY = fHeight;
}

void CFont::SetSlantRefPoint(float x, float y)
{
    Details.SlopeRefX = x;
    Details.SlopeRefY = y;
}

void CFont::SetSlant(float angle)
{
    Details.Slope = angle;
}

void CFont::SetColor(CRGBA Color)
{
    Details.Color = Color;

    if (Details.AlphaFade < 255.0f)
    {
        float Temp = Details.Color.alpha;
        Temp = Details.AlphaFade * Temp;
        Temp /= 255.0f;
        Details.Color.alpha = Temp;
    }
}

void CFont::SetFontStyle(uint8 NewStyle)
{
    switch (NewStyle)
    {
        case FO_FONT_STYLE_SPACEAGE:
            Details.Style = FO_FONT_STYLE_BANK;
            Details.ExtraFont = SUBFONT_LETTERS_ONLY;
            break;
        case FO_FONT_STYLE_HEADING:
            Details.Style = FO_FONT_STYLE_STANDARD;
            Details.ExtraFont = SUBFONT_STANDARD;
            break;
        default:
            Details.Style = NewStyle;
            Details.ExtraFont = SUBFONT_NOT_USED;
            break;
    }
}

void CFont::SetWrapx(float x)
{
    Details.WrapEnd = x;
}

void CFont::SetCentreSize(float x)
{
    Details.Centrex = x;
}

void CFont::SetRightJustifyWrap(float Wrap)
{
    Details.RightJustifyWrap = Wrap;
}

void CFont::SetAlphaFade(float Alpha)
{
    Details.AlphaFade = Alpha;
}

void CFont::SetDropColor(CRGBA Color)
{
    Details.DropColor = Color;

    if (Details.AlphaFade < 255.0f)
    {
        float Temp = Details.Color.alpha;
        Temp = Details.AlphaFade * Temp;
        Temp /= 255.0f;
        Details.DropColor.alpha = Temp;
    }
}

void CFont::SetDropShadowPosition(int8 Amount)
{
    Details.EdgeAmount = 0;
    Details.EdgeSpace = 0;
    Details.DropAmount = Amount;
}

void CFont::SetEdge(int8 Amount)
{
    Details.DropAmount = 0;
    Details.EdgeAmount = Amount;
    Details.EdgeSpace = Amount;
}

void CFont::SetProportional(bool prop)
{
    Details.Proportional = prop;
}

void CFont::SetBackground(bool bground, bool outline)
{
    Details.Background = bground;
    Details.BackgroundOutline = outline;
}

void CFont::SetBackgroundColor(CRGBA Color)
{
    Details.BGColor = Color;
}

void CFont::SetJustify(bool justify)
{
    Details.Justify = justify;
}

void CFont::SetOrientation(uint8 orientation)
{
    switch (orientation)
    {
        case FO_CENTRE:
            Details.Centre = true;
            Details.RightJustify = false;
            break;
        case FO_LEFT:
            Details.Centre = false;
            Details.RightJustify = false;
            break;
        case FO_RIGHT:
            Details.Centre = false;
            Details.RightJustify = true;
            break;
    }
}

uint8 CFont::RemapCharacterWithoutGraphic(uint8 Character)
{
    if (Character == 145)
        Character = 64;
    else if (Character > 155)
        Character = 0;
    return Character;
}

void RenderFontBuffer()
{
    CRenderZone zone("RenderFontBuffer");
    CFont::RenderFontBuffer();
}
