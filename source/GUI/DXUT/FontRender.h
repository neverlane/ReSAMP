#pragma once

// id3dxfont emulation (freetype glyphs in rw rasters) and samp's CFonts on top of it

#include "../WinTypes.h"
#include "FontFace.h"

#include <vector>

#ifndef DT_SINGLELINE
// user32's DrawText flags, the ones d3dx's DrawText takes
#define DT_TOP 0x00000000
#define DT_LEFT 0x00000000
#define DT_CENTER 0x00000001
#define DT_RIGHT 0x00000002
#define DT_VCENTER 0x00000004
#define DT_BOTTOM 0x00000008
#define DT_WORDBREAK 0x00000010
#define DT_SINGLELINE 0x00000020
#define DT_EXPANDTABS 0x00000040
#define DT_NOCLIP 0x00000100
#define DT_CALCRECT 0x00000400
#endif

// CreateFont's charset and quality values samp passes, gdi's numbers
enum
{
    FONT_CHARSET_DEFAULT = 1,
    FONT_CHARSET_SYMBOL = 2
};
enum
{
    FONT_QUALITY_DEFAULT = 0,
    FONT_QUALITY_NONANTIALIASED = 3,
    FONT_QUALITY_ANTIALIASED = 4,
    FONT_QUALITY_CLEARTYPE = 5,
    FONT_QUALITY_CLEARTYPE_NATURAL = 6
};

// one D3DXCreateFont font: glyphs are rasterised on demand, layout follows d3dx DrawText
// (DT_LEFT/CENTER/RIGHT, DT_TOP/VCENTER/BOTTOM, DT_SINGLELINE, DT_EXPANDTABS, DT_NOCLIP, DT_CALCRECT)
class CGuiFont
{
public:
    CGuiFont();
    ~CGuiFont();

    // D3DXCreateFontA arguments, mip levels / italic / precision / pitch are fixed like samp passes them. bCommonGlyphs renders
    // ascii and cyrillic up front, for a font that's drawn on the screen
    bool Create(int height, int width, int weight, uint8 charset, uint8 quality, const char* face, bool bCommonGlyphs = true);
    void Release();

    // samp's CFontWrapper: DrawTextA through a sprite applies {RRGGBB} colour tags
    void SetColorTags(bool enable)
    {
        m_bColorTags = enable;
    }

    // sprite mirrors the ID3DXSprite argument: the wrapper only parses tags when one is given; text is utf-8
    INT DrawTextA(bool sprite, const char* text, INT count, RECT* rect, uint32 format, uint32 color);
    INT DrawTextW(bool sprite, const WCHAR* text, INT count, RECT* rect, uint32 format, uint32 color);
    // the text with its {RRGGBB} tags left out, in one colour (samp strips a copy for shadows and measuring)
    INT DrawTextPlain(const char* text, INT count, RECT* rect, uint32 format, uint32 color);
    // lays the tag-less text out into an 8 bit coverage image in place of the screen
    INT DrawTextToCoverage(const char* text, RECT* rect, uint32 format, uint8* coverage, int width, int height);
    // DrawTextA through a sprite into an argb image, {RRGGBB} tags coloured, blended as d3d does with src alpha
    // and inv src alpha or, with destOne, one as the dest factor
    INT DrawTextToImage(const char* text, RECT* rect, uint32 format, uint32 color, uint32* argb, int width, int height, bool destOne);
    int GetAdvance(uint32 codepoint);            // the pen advance DrawText gives a code point, what the edit box measures its caret with

    // id3dxsprite's Begin/End: the glyphs of every DrawText in between go out in one flush
    void BeginBatch()
    {
        m_nBatchDepth++;
    }
    void EndBatch();

    int GetHeight() const
    {
        return m_nHeight;
    }
    int GetNumPages() const
    {
        return m_nPages;
    }

    struct GlyphQuad
    {
        int page;
        float x0, y0, x1, y1, u0, v0, u1, v1;
        uint32 color;
    };

    // optimisation: text laid out once at 0,0 with DT_NOCLIP and drawn moved by whole pixels after, what
    // DrawTextA (or DrawTextPlain when plain) at that spot gives; the quads stay valid while GetId is the same
    void LayoutQuads(bool plain, const char* text, uint32 color, std::vector<GlyphQuad>& quads);
    void DrawQuads(const std::vector<GlyphQuad>& quads, int x, int y);
    // unique per Create, a font made again at the same address gets a new one
    uint32 GetId() const
    {
        return m_nId;
    }

private:
    struct Glyph
    {
        bool loaded;
        short page, x, y, w, h;
        short originX, originY;
        short advance;
    };
    enum
    {
        PAGE_SIZE = 512,
        MAX_PAGES = 16,
        GLYPH_BLOCKS = 0x110000 >> 8
    };
    struct Page
    {
        rw::Raster* raster;
        uint8* alpha;
        int cursorX, cursorY, rowHeight;
        bool dirty;
    };

    INT Layout(const uint32* text, const uint32* colors, INT count, RECT* rect, uint32 format, uint32 color);
    const Glyph& GetGlyph(uint32 ch);
    bool AllocGlyph(int w, int h, Glyph& glyph);
    void Flush();

    CFontFace m_face;
    int m_nHeight;
    uint8 m_nCharset;
    bool m_bAntialiased;
    bool m_bColorTags;
    Glyph* m_pGlyphBlocks[GLYPH_BLOCKS];
    Page m_pages[MAX_PAGES];
    int m_nPages;
    std::vector<GlyphQuad> m_quads;
    int m_nBatchDepth;
    uint32 m_nId;
};

typedef SIZE FontSize;            // samp names the screen size of a string FontSize

// render/fontrender.cpp: the chat font, the little font, their shadow twins and the plate font
class CFonts
{
public:
    CGuiFont* m_pFont;
    CGuiFont* m_pLittleFont;
    CGuiFont* m_pShadow;
    CGuiFont* m_pLittleShadow;
    CGuiFont* m_pLicensePlateFont;
    int m_nFontHeight;
    int m_nLittleFontHeight;

    CFonts();
    ~CFonts();

    void Reset();
    FontSize GetTextScreenSize(const char* text, int format = 0);
    FontSize GetLittleTextScreenSize(const char* text, int format = 0);
    void DrawText(const char* text, RECT rect, uint32 color, bool shadow);
    void DrawLittleText(const char* text, RECT rect, int format, uint32 color, bool shadow);
};

typedef CFonts CFontRender;

int FontGetHeight();
int FontGetDeathWindowHeight();
int FontGetWeight();
const char* FontGetFace();
int FontGetDialogHeight();

unsigned long ChatParseColorTag(const char* text);            // parses a {RRGGBB} tag at text, returns 0xffffffff when none
void ChatStripColorTags(char* text);

extern CFonts* pDefaultFont;
