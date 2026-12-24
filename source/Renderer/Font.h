#pragma once

#include "../Core/_types.h"
#include "Color.h"

// the sub-font CFontDetails::ExtraFont selects
enum
{
    SUBFONT_NOT_USED,
    SUBFONT_STANDARD,
    SUBFONT_LETTERS_ONLY,
};

// CFont::SetFontStyle's styles (FO_FONT_STYLE_JAPAN is the same style as SPACEAGE) and CFont::SetOrientation's
// alignments
enum
{
    FO_FONT_STYLE_BANK,
    FO_FONT_STYLE_STANDARD,
    FO_FONT_STYLE_SPACEAGE,
    FO_FONT_STYLE_HEADING,
    FO_FONT_STYLE_JAPAN_BANK,
    FO_FONT_STYLE_HEADING_JAPAN,
    FO_FONT_STYLE_STANDARD_JAPAN,
    FO_FONT_STYLE_JAPAN = 2,
};

// half of a glyph's height h at scale s, as PrintChar's rectangles and GetHeight take it
#define HALF_GLYPH_HEIGHT(s, h) (((s) * (h)) / 2.0f)

// the two font textures (fonts.txd's font1 and font2), CFont::Size's and CFont::Sprite's entries, one per style up to
// FO_FONT_STYLE_STANDARD
#define NUM_FONT_TEXTURES 2
// fonts.dat's [PROP] widths: the characters a font has, then CFontSize::x's last entry, [REPLACEMENT_SPACE_CHAR]'s
// width, which is also the character PrintChar draws as a space with a sub-font
#define FONT_NUM_PROP_CHARACTERS 208
#define FONT_REPLACEMENT_SPACE_CHAR 208
// a glyph's cell in the font texture, at scale 1 (fonts.dat's widths are out of it), and the taller cell PrintChar
// draws the two main fonts' characters below 192 in
#define FONT_GLYPH_SIZE 32.0f
#define FONT_TALL_GLYPH_HEIGHT 40.0f
// the gap under each line, at scale 1 (GetHeight, PrintStringFromBottom, ProcessCurrentString, GetTextRect)
#define FONT_LINE_SPACING 2.0f
// GetTextRect's border round the text
#define FONT_TEXT_RECT_MARGIN 4.0f
// fontBuffer: the render states and characters queued for RenderFontBuffer
#define FONT_BUFFER_SIZE 512
// GetStringWidth's copy of the string: at most one less than this many characters
#define FONT_MAX_WIDTH_STRING 400
// ParseToken's `~h~`: the colour so far, brightened by this (each channel capped at 255)
#define FONT_HIGHLIGHT_SCALE 1.5f

enum
{
    FO_CENTRE,
    FO_LEFT,
    FO_RIGHT,
};

class CFontSize
{
public:
    uint8 x[FONT_NUM_PROP_CHARACTERS + 1];
    uint8 NonProportionalWidth;
};

struct CFontDetails
{
    CRGBA Color;
    float ScaleX;
    float ScaleY;
    float Slope;
    float SlopeRefX;
    float SlopeRefY;
    bool Justify;
    bool Centre;
    bool RightJustify;
    bool Background;
    bool BackgroundOutline;
    bool Proportional;
    bool Shadow;
    float AlphaFade;
    CRGBA BGColor;
    float WrapEnd;
    float Centrex;
    float RightJustifyWrap;
    uint8 Style;
    uint8 ExtraFont;
    int8 DropAmount;
    CRGBA DropColor;
    int8 EdgeAmount;
    int8 EdgeSpace;
};

struct CFontRenderState
{
    int32 id;
    float x;
    float y;
    float ScaleX;
    float ScaleY;
    CRGBA Colour;
    float PixelsToAdd;
    float Slope;
    float SlopeRefX;
    float SlopeRefY;
    bool Shadow;
    uint8 ExtraFont;
    bool Proportional;
    int16 Style;
    int8 EdgeAmount;
};

// what GetStringWidth measures with in place of the current style
struct CFontTextStyle
{
    int32 Style;
    float ScaleX;
    int8 Edge;
    bool Proportional;
};

// the `~r~`, `~g~`... tokens' colours
struct CFontTokenColours
{
    CRGBA Red;
    CRGBA Green;
    CRGBA Blue;
    CRGBA White;
    CRGBA Yellow;
    CRGBA Purple;
    CRGBA Black;
};

class CRect;
class CSprite2d;

// the button icons CFont::PS2Symbol selects (the `~u~`, `~x~`... tokens)
enum
{
    FO_PS2_NONE,
    FO_PS2_DPAD_UP,
    FO_PS2_DPAD_DOWN,
    FO_PS2_DPAD_LEFT,
    FO_PS2_DPAD_RIGHT,
    FO_PS2_CROSS,
    FO_PS2_CIRCLE,
    FO_PS2_SQUARE,
    FO_PS2_TRIANGLE,
    FO_PS2_L1,
    FO_PS2_L2,
    FO_PS2_L3,
    FO_PS2_R1,
    FO_PS2_R2,
    FO_PS2_R3,
    FO_MAX_PS2_SYMBOLS,
};

// the text is 8-bit: the strings are char arrays and the characters compare unsigned
class CFont
{
public:
    CFont();

protected:
    static CFontSize Size[NUM_FONT_TEXTURES];
    static CSprite2d Sprite[NUM_FONT_TEXTURES];
    static CSprite2d PS2Sprite[FO_MAX_PS2_SYMBOLS];
    static CFontDetails Details;
    static bool NewLine;
    static uint8 PS2Symbol;

public:
    static CFontRenderState RenderState;

    // the game's, set by Initialise
    static CFontTokenColours TokenColours;
    static void (*InsertControlKeys)(char* pString); // puts the keys' names in place of the `~k~` tokens

    static void LoadFontValues(const char* pPath);
    static void Shutdown();
    static void InitPerFrame();
    static void RenderFontBuffer();
    static void PrintChar(float x, float y, uint8 Character);
    static void RenderString(float x, float y, char* pStart, char* pEnd, float PixelsToAdd);
    static char* ParseToken(char* pCharacters, CRGBA& color, bool shadow, char* latest_token);
    static void PrintStringFromBottom(float x, float Bottomy, char* pCharacters);
    static void PrintString(float x, float y, char* pCharacters);
    static int16 GetNumberLines(float x, float y, char* pCharacters);
    static void ProcessStringToDisplay(float x, float y, char* pCharacters);
    static int16 ProcessCurrentString(bool PrintTheString, float x, float y, char* NewStringChars);
    static void GetTextRect(CRect* pRect, float x, float y, char* pCharacters);
    static float GetRenderedCharacterWidth(uint8 Character);
    static float GetCharacterSize(uint8 Character);
    static float GetCharacterSize(uint8 Character, const CFontTextStyle& style);
    static float GetStringWidth(char* pCharacters, bool bIncludeSpaces, const CFontTextStyle* pStyle = NULL);
    static float GetHeight()
    {
        return HALF_GLYPH_HEIGHT(Details.ScaleY, FONT_GLYPH_SIZE) + Details.ScaleY * FONT_LINE_SPACING;
    }
    static char* GetNextSpace(char* pCharacters);
    static uint8 FindSubFontCharacter(uint8 Character, uint8 subfont_type);
    static uint8 character_code(uint8 a);
    static void SetProportional(bool prop);
    static void SetBackground(bool bground, bool outline);
    static void Initialise(const char* pValuesPath, const CFontTokenColours& Colours, void (*pInsertControlKeys)(char* pString));
    static void SetScale(float fWidth, float fHeight);
    static void SetSlant(float angle);
    static void SetSlantRefPoint(float x, float y);
    static void SetColor(CRGBA Color);
    static void SetRightJustifyWrap(float Wrap);
    static void SetWrapx(float x);
    static void SetCentreSize(float x);
    static void SetFontStyle(uint8 NewStyle);
    static void SetAlphaFade(float Alpha);
    static void SetDropShadowPosition(int8 Amount);
    static void SetDropColor(CRGBA Color);
    static void SetEdge(int8 Amount);
    static void SetBackgroundColor(CRGBA Color);
    static void SetJustify(bool justify);
    static void SetOrientation(uint8 orientation);
    static uint8 RemapCharacterWithoutGraphic(uint8 Character);
};

// a thunk that jumps to CFont::RenderFontBuffer
void RenderFontBuffer();

// defined in Font.cpp
void AsciiToGxtChar(const char* aStr, char* pOutput);
