#pragma once

// freetype faces found by their gdi face name and sized like gdi's CreateFont, for the gui's text

#include <stdint.h>

#include <string>
#include <vector>

struct FT_FaceRec_;

// the font file and the face in it gdi's mapper would take for a face name and weight, its stand-ins included
bool FontFindFile(const char* faceName, int weight, std::string& path, int& index);

// TEXTMETRIC's fields the layout uses
struct FontFaceMetrics
{
    int height;
    int ascent;
    int descent;
    int internalLeading;
    int aveCharWidth;
};

// one rasterised glyph, coverage 0..255; the origin is the black box's top left from the pen on the baseline,
// as gdi's gmptGlyphOrigin
struct FontFaceGlyph
{
    int width, height, pitch;
    int originX, originY;
    int advance;
    const uint8_t* coverage;
};

class CFontFace
{
public:
    CFontFace();
    ~CFontFace();

    // CreateFont's height (negative the em size, positive the cell height), width (0 keeps the aspect) and weight
    bool Create(int height, int width, int weight, bool symbolCharset, bool antialiased, const char* faceName);
    void Release();
    bool IsValid() const
    {
        return m_face != nullptr;
    }
    const FontFaceMetrics& GetMetrics() const
    {
        return m_metrics;
    }
    // the glyph of a code point, the face's default glyph when it has none
    bool RenderGlyph(uint32_t codepoint, FontFaceGlyph& glyph);

private:
    unsigned int GetGlyphIndex(uint32_t codepoint);

    FT_FaceRec_* m_face;
    FontFaceMetrics m_metrics;
    std::vector<uint8_t> m_coverage;
    bool m_bSymbol;
    bool m_bAntialiased;
    bool m_bSyntheticBold;
};

// fonts samp ships next to the game (gtaweap3.ttf, sampaux3.ttf), found by face name before the system's
void FontAddPrivateFile(const char* path);
void FontRemovePrivateFile(const char* path);
