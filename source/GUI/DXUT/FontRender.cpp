#include "FontRender.h"

#include "../../Core/Charset.h"
#include "../ClientConfig.h"
#include "GuiBase.h"

#include <tracy/Tracy.hpp>

#include <stdlib.h>
#include <string.h>
#include <vector>

CFonts* pDefaultFont;

// decoded text of the current DrawText: code points and, with colour tags, each one's colour
static std::vector<uint32> s_fontCodes;
static std::vector<uint32> s_fontColors;

// utf-8 to code points; with tags the {RRGGBB} tags are dropped and each code point gets the colour of the
// tag before it, what samp's CFontWrapper walk over the tagged text gives every drawn glyph
static INT FontDecode(const char* text, INT count, bool tags, bool colors, uint32 color)
{
    s_fontCodes.clear();
    s_fontColors.clear();
    if (!text)
        return 0;
    const char* end = text + (count < 0 ? strlen(text) : (size_t)count);
    while (text < end)
    {
        if (tags && *text == '{' && end - text >= 8)
        {
            unsigned long tag = ChatParseColorTag(text);
            if (tag != 0xffffffff)
            {
                color = (uint32)tag | 0xff000000;
                text += 8;
                continue;
            }
        }
        s_fontCodes.push_back(Utf8Decode(text, end));
        if (colors)
            s_fontColors.push_back(color);
    }
    return (INT)s_fontCodes.size();
}

CGuiFont::CGuiFont() : m_nHeight(0), m_nCharset(FONT_CHARSET_DEFAULT), m_bAntialiased(true), m_bColorTags(false), m_nPages(0), m_nBatchDepth(0), m_nId(0)
{
    memset(m_pGlyphBlocks, 0, sizeof(m_pGlyphBlocks));
    memset(m_pages, 0, sizeof(m_pages));
}

CGuiFont::~CGuiFont()
{
    Release();
}

void CGuiFont::Release()
{
    for (int i = 0; i < GLYPH_BLOCKS; i++)
    {
        delete[] m_pGlyphBlocks[i];
        m_pGlyphBlocks[i] = nullptr;
    }
    for (int i = 0; i < m_nPages; i++)
    {
        if (m_pages[i].raster)
            m_pages[i].raster->destroy();
        free(m_pages[i].alpha);
    }
    memset(m_pages, 0, sizeof(m_pages));
    m_nPages = 0;
    m_quads.clear();
    m_face.Release();
}

bool CGuiFont::Create(int height, int width, int weight, uint8 charset, uint8 quality, const char* face)
{
    Release();
    static uint32 s_lastId;
    m_nId = ++s_lastId;
    if (quality == FONT_QUALITY_NONANTIALIASED)
        m_bAntialiased = false;
    else if (quality == FONT_QUALITY_ANTIALIASED || quality == FONT_QUALITY_CLEARTYPE || quality == FONT_QUALITY_CLEARTYPE_NATURAL)
        m_bAntialiased = true;
    else
    {
#if defined(PLATFORM_WINDOWS)
        // default quality follows the desktop smoothing setting like gdi does for d3dx
        BOOL smoothing = TRUE;
        SystemParametersInfoA(SPI_GETFONTSMOOTHING, 0, &smoothing, 0);
        m_bAntialiased = smoothing != FALSE;
#else
        m_bAntialiased = true;
#endif
    }
    m_nHeight = height;
    m_nCharset = charset;
    // deviation: cleartype qualities get gdi's grayscale glyphs, as before
    if (!m_face.Create(height, width, weight, charset == FONT_CHARSET_SYMBOL, m_bAntialiased, face))
        return false;
    // optimisation: ascii and cyrillic are rendered up front, a new glyph mid game rerenders it and uploads its page
    for (uint32 ch = 0x20; ch < 0x7f; ch++)
        GetGlyph(ch);
    for (uint32 ch = 0x400; ch < 0x460; ch++)
        GetGlyph(ch);
    GetGlyph(0x490);
    GetGlyph(0x491);
    return true;
}

bool CGuiFont::AllocGlyph(int w, int h, Glyph& glyph)
{
    if (w + 2 > PAGE_SIZE || h + 2 > PAGE_SIZE)
        return false;
    Page* page = m_nPages ? &m_pages[m_nPages - 1] : nullptr;
    if (page && page->cursorX + w + 1 > PAGE_SIZE)
    {
        page->cursorX = 1;
        page->cursorY += page->rowHeight + 1;
        page->rowHeight = 0;
    }
    if (!page || page->cursorY + h + 1 > PAGE_SIZE)
    {
        if (m_nPages == MAX_PAGES)
            return false;
        // the raster comes with the first flush, text laid out into memory never needs one
        page = &m_pages[m_nPages++];
        page->raster = nullptr;
        page->alpha = (uint8*)calloc(PAGE_SIZE, PAGE_SIZE);
        page->cursorX = page->cursorY = 1;
        page->rowHeight = 0;
        page->dirty = true;
    }
    glyph.page = (short)(page - m_pages);
    glyph.x = (short)page->cursorX;
    glyph.y = (short)page->cursorY;
    glyph.w = (short)w;
    glyph.h = (short)h;
    page->cursorX += w + 1;
    if (h > page->rowHeight)
        page->rowHeight = h;
    return true;
}

const CGuiFont::Glyph& CGuiFont::GetGlyph(uint32 ch)
{
    if (ch > 0x10ffff)
        ch = 0xfffd;
    Glyph*& block = m_pGlyphBlocks[ch >> 8];
    if (!block)
    {
        block = new Glyph[256];
        memset(block, 0, sizeof(Glyph) * 256);
    }
    Glyph& glyph = block[ch & 0xff];
    if (glyph.loaded)
        return glyph;
    glyph.loaded = true;
    glyph.page = -1;
    ZoneScopedN("CGuiFont::GetGlyph render");

    FontFaceGlyph rendered;
    if (!m_face.RenderGlyph(ch, rendered))
        return glyph;
    glyph.advance = (short)rendered.advance;
    glyph.originX = (short)rendered.originX;
    glyph.originY = (short)rendered.originY;
    int w = rendered.width, h = rendered.height;
    if (w <= 0 || h <= 0 || !AllocGlyph(w, h, glyph))
        return glyph;
    Page& page = m_pages[glyph.page];
    for (int y = 0; y < h; y++)
    {
        uint8* out = page.alpha + (glyph.y + y) * PAGE_SIZE + glyph.x;
        const uint8* row = rendered.coverage + y * rendered.pitch;
        for (int x = 0; x < w; x++)
        {
            // gdi's GGO_GRAY8 has 65 levels, scaled up as before
            int level = (row[x] * 64 + 127) / 255;
            out[x] = level >= 64 ? 255 : (uint8)(level * 255 / 64);
        }
    }
    page.dirty = true;
    return glyph;
}

int CGuiFont::GetAdvance(uint32 codepoint)
{
    if (!m_face.IsValid() || codepoint == '\n' || codepoint == '\r' || codepoint == '\t')
        return 0;
    return GetGlyph(codepoint).advance;
}

INT CGuiFont::Layout(const uint32* text, const uint32* colors, INT count, RECT* rect, uint32 format, uint32 color)
{
    if (!m_face.IsValid() || !text || !rect || count <= 0)
        return 0;

    struct Line
    {
        int start, length, width;
    };
    static std::vector<Line> lines;
    lines.clear();

    const FontFaceMetrics& metrics = m_face.GetMetrics();
    bool singleLine = (format & DT_SINGLELINE) != 0;
    bool expandTabs = (format & DT_EXPANDTABS) != 0;
    int tabWidth = 8 * metrics.aveCharWidth;
    int maxWidth = 0;
    int pos = 0;
    while (pos < count)
    {
        int start = pos, width = 0;
        for (; pos < count; pos++)
        {
            uint32 ch = text[pos];
            if (ch == '\n' || ch == '\r')
            {
                if (!singleLine)
                    break;
                continue;
            }
            if (ch == '\t')
            {
                if (expandTabs && tabWidth > 0)
                    width = (width / tabWidth + 1) * tabWidth;
                continue;
            }
            width += GetGlyph(ch).advance;
        }
        Line line = {start, pos - start, width};
        lines.push_back(line);
        if (width > maxWidth)
            maxWidth = width;
        if (pos < count)
        {
            if (text[pos] == '\r' && pos + 1 < count && text[pos + 1] == '\n')
                pos += 2;
            else
                pos++;
        }
    }

    int lineHeight = metrics.height;
    int textHeight = (int)lines.size() * lineHeight;
    if (format & DT_CALCRECT)
    {
        rect->right = rect->left + maxWidth;
        rect->bottom = rect->top + textHeight;
        return textHeight;
    }

    int y = rect->top;
    if (format & DT_BOTTOM)
        y = rect->bottom - textHeight;
    else if (format & DT_VCENTER)
        y = rect->top + (rect->bottom - rect->top - textHeight) / 2;
    bool clip = !(format & DT_NOCLIP);
    float texel = 1.0f / PAGE_SIZE;

    for (size_t l = 0; l < lines.size(); l++, y += lineHeight)
    {
        const Line& line = lines[l];
        int x = rect->left;
        if (format & DT_CENTER)
            x = (rect->left + rect->right - line.width) / 2;
        else if (format & DT_RIGHT)
            x = rect->right - line.width;
        int penX = x;
        for (int i = line.start; i < line.start + line.length; i++)
        {
            uint32 ch = text[i];
            if (ch == '\n' || ch == '\r')
                continue;
            if (ch == '\t')
            {
                if (expandTabs && tabWidth > 0)
                    penX = x + ((penX - x) / tabWidth + 1) * tabWidth;
                continue;
            }
            const Glyph& glyph = GetGlyph(ch);
            if (glyph.page >= 0 && glyph.w > 0 && glyph.h > 0)
            {
                GlyphQuad quad;
                quad.page = glyph.page;
                quad.x0 = (float)(penX + glyph.originX);
                quad.y0 = (float)(y + metrics.ascent - glyph.originY);
                quad.x1 = quad.x0 + glyph.w;
                quad.y1 = quad.y0 + glyph.h;
                quad.u0 = glyph.x * texel;
                quad.v0 = glyph.y * texel;
                quad.u1 = (glyph.x + glyph.w) * texel;
                quad.v1 = (glyph.y + glyph.h) * texel;
                quad.color = colors ? colors[i] : color;
                bool visible = true;
                if (clip)
                {
                    // the quads are whole pixels, so clipping the uvs keeps the texels 1:1
                    if (quad.x0 < rect->left)
                    {
                        quad.u0 += (rect->left - quad.x0) * texel;
                        quad.x0 = (float)rect->left;
                    }
                    if (quad.y0 < rect->top)
                    {
                        quad.v0 += (rect->top - quad.y0) * texel;
                        quad.y0 = (float)rect->top;
                    }
                    if (quad.x1 > rect->right)
                    {
                        quad.u1 -= (quad.x1 - rect->right) * texel;
                        quad.x1 = (float)rect->right;
                    }
                    if (quad.y1 > rect->bottom)
                    {
                        quad.v1 -= (quad.y1 - rect->bottom) * texel;
                        quad.y1 = (float)rect->bottom;
                    }
                    visible = quad.x0 < quad.x1 && quad.y0 < quad.y1;
                }
                if (visible && (quad.color >> 24))
                    m_quads.push_back(quad);
            }
            penX += glyph.advance;
        }
    }
    if (!m_nBatchDepth)
        Flush();
    return textHeight;
}

void CGuiFont::Flush()
{
    if (m_quads.empty())
        return;

    for (int p = 0; p < m_nPages; p++)
    {
        Page& page = m_pages[p];
        if (!page.raster)
        {
            page.raster = rw::Raster::create(PAGE_SIZE, PAGE_SIZE, 32, rw::Raster::TEXTURE | rw::Raster::C8888);
            page.dirty = true;
        }
        if (!page.dirty || !page.raster)
            continue;
        ZoneScopedN("CGuiFont page upload");
        uint8* pixels = page.raster->lock(0, rw::Raster::LOCKWRITE | rw::Raster::LOCKNOFETCH);
        if (pixels)
        {
            // premultiplied white: the coverage in every channel
            int stride = page.raster->stride;
            for (int y = 0; y < PAGE_SIZE; y++)
            {
                uint32* row = (uint32*)(pixels + GuiRasterRow(y, PAGE_SIZE) * stride);
                const uint8* alpha = page.alpha + y * PAGE_SIZE;
                for (int x = 0; x < PAGE_SIZE; x++)
                    row[x] = (uint32)alpha[x] * 0x01010101u;
            }
            page.raster->unlock(0);
        }
        page.dirty = false;
    }

    // premultiplied alpha blends the same as src alpha on screen, and stays right inside the chat's render target
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    // id3dxsprite's linear filter: the same as point sampling on texel centres, smooth off them
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);

    const int batch = 256;
    // optimisation: 4 vertices a quad, the triangles from a fixed index list
    static rw::RWDEVICE::Im2DVertex verts[batch * 4];
    static uint16 indices[batch * 6];
    if (!indices[1])
    {
        for (int i = 0; i < batch; i++)
        {
            uint16 v = (uint16)(i * 4);
            uint16* idx = &indices[i * 6];
            idx[0] = v;
            idx[1] = v + 1;
            idx[2] = v + 2;
            idx[3] = v + 1;
            idx[4] = v + 3;
            idx[5] = v + 2;
        }
    }
    float offset = GuiPixelOffset();
    // optimisation: one pass in the order the quads came, a draw each time the page changes, so batching
    // many texts keeps later ones over earlier ones (one page is one draw as before)
    int n = 0, page = -1;
    for (size_t i = 0; i < m_quads.size(); i++)
    {
        const GlyphQuad& q = m_quads[i];
        if (!m_pages[q.page].raster)
            continue;
        if (q.page != page)
        {
            if (n)
                rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, verts, n * 4, indices, n * 6);
            n = 0;
            page = q.page;
            rw::SetRenderStatePtr(rw::TEXTURERASTER, m_pages[page].raster);
        }
        uint32 a = q.color >> 24;
        uint32 color = (a << 24) | ((((q.color >> 16) & 0xff) * a / 255) << 16) | ((((q.color >> 8) & 0xff) * a / 255) << 8) | ((q.color & 0xff) * a / 255);
        float x0 = q.x0 + offset, y0 = q.y0 + offset, x1 = q.x1 + offset, y1 = q.y1 + offset;
        rw::RWDEVICE::Im2DVertex* v = &verts[n * 4];
        GuiSetVertex(v[0], x0, y0, q.u0, q.v0, color);
        GuiSetVertex(v[1], x1, y0, q.u1, q.v0, color);
        GuiSetVertex(v[2], x0, y1, q.u0, q.v1, color);
        GuiSetVertex(v[3], x1, y1, q.u1, q.v1, color);
        if (++n == batch)
        {
            rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, verts, n * 4, indices, n * 6);
            n = 0;
        }
    }
    if (n)
        rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, verts, n * 4, indices, n * 6);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    m_quads.clear();
}

void CGuiFont::EndBatch()
{
    if (m_nBatchDepth > 0 && --m_nBatchDepth == 0)
        Flush();
}

INT CGuiFont::DrawTextW(bool sprite, const WCHAR* text, INT count, RECT* rect, uint32 format, uint32 color)
{
    if (!text)
        return 0;
    const WCHAR* end = text + (count < 0 ? wcslen(text) : (size_t)count);
    s_fontCodes.clear();
    while (text < end)
        s_fontCodes.push_back(WideDecode(text, end));
    return Layout(s_fontCodes.data(), nullptr, (INT)s_fontCodes.size(), rect, format, color);
}

INT CGuiFont::DrawTextA(bool sprite, const char* text, INT count, RECT* rect, uint32 format, uint32 color)
{
    if (!text)
        return 0;
    // CFontWrapper::DrawTextA lays out the whole stripped text whatever count says
    bool tags = sprite && m_bColorTags;
    INT length = FontDecode(text, tags ? -1 : count, tags, tags, color);
    return Layout(s_fontCodes.data(), tags ? s_fontColors.data() : nullptr, length, rect, format, color);
}

INT CGuiFont::DrawTextPlain(const char* text, INT count, RECT* rect, uint32 format, uint32 color)
{
    INT length = FontDecode(text, count, true, false, color);
    return Layout(s_fontCodes.data(), nullptr, length, rect, format, color);
}

INT CGuiFont::DrawTextToCoverage(const char* text, RECT* rect, uint32 format, uint8* coverage, int width, int height)
{
    INT length = FontDecode(text, -1, true, false, 0xffffffff);
    // the quads stay in memory and are copied out of the pages instead of drawn
    m_nBatchDepth++;
    size_t first = m_quads.size();
    INT result = Layout(s_fontCodes.data(), nullptr, length, rect, format, 0xffffffff);
    for (size_t i = first; i < m_quads.size(); i++)
    {
        const GlyphQuad& q = m_quads[i];
        const Page& page = m_pages[q.page];
        int x0 = (int)q.x0, y0 = (int)q.y0, x1 = (int)q.x1, y1 = (int)q.y1;
        int u0 = (int)(q.u0 * PAGE_SIZE + 0.5f), v0 = (int)(q.v0 * PAGE_SIZE + 0.5f);
        for (int y = y0; y < y1; y++)
        {
            if (y < 0 || y >= height)
                continue;
            for (int x = x0; x < x1; x++)
            {
                if (x < 0 || x >= width)
                    continue;
                uint8 value = page.alpha[(v0 + y - y0) * PAGE_SIZE + u0 + x - x0];
                uint8& out = coverage[y * width + x];
                if (value > out)
                    out = value;
            }
        }
    }
    m_quads.resize(first);
    m_nBatchDepth--;
    return result;
}

INT CGuiFont::DrawTextToImage(const char* text, RECT* rect, uint32 format, uint32 color, uint32* argb, int width, int height, bool destOne)
{
    INT length = FontDecode(text, -1, true, true, color);
    m_nBatchDepth++;
    size_t first = m_quads.size();
    INT result = Layout(s_fontCodes.data(), s_fontColors.data(), length, rect, format, color);
    for (size_t i = first; i < m_quads.size(); i++)
    {
        const GlyphQuad& q = m_quads[i];
        const Page& page = m_pages[q.page];
        int x0 = (int)q.x0, y0 = (int)q.y0, x1 = (int)q.x1, y1 = (int)q.y1;
        int u0 = (int)(q.u0 * PAGE_SIZE + 0.5f), v0 = (int)(q.v0 * PAGE_SIZE + 0.5f);
        uint32 r = (q.color >> 16) & 0xff, g = (q.color >> 8) & 0xff, b = q.color & 0xff, ca = q.color >> 24;
        for (int y = y0; y < y1; y++)
        {
            if (y < 0 || y >= height)
                continue;
            for (int x = x0; x < x1; x++)
            {
                if (x < 0 || x >= width)
                    continue;
                uint32 a = page.alpha[(v0 + y - y0) * PAGE_SIZE + u0 + x - x0] * ca / 255;
                if (!a)
                    continue;
                uint32& out = argb[y * width + x];
                uint32 keep = destOne ? 255 : 255 - a;
                // no separate alpha blend: the alpha channel goes through the same factors
                uint32 src[4] = {b, g, r, a};
                uint32 res = 0;
                for (int c = 0; c < 4; c++)
                {
                    uint32 v = (src[c] * a + ((out >> (c * 8)) & 0xff) * keep + 127) / 255;
                    res |= (v > 255 ? 255 : v) << (c * 8);
                }
                out = res;
            }
        }
    }
    m_quads.resize(first);
    m_nBatchDepth--;
    return result;
}

void CGuiFont::LayoutQuads(bool plain, const char* text, uint32 color, std::vector<GlyphQuad>& quads)
{
    bool tags = !plain && m_bColorTags;
    INT length = FontDecode(text, -1, plain || tags, tags, color);
    RECT rect = {0, 0, 0, 0};
    m_nBatchDepth++;
    size_t first = m_quads.size();
    Layout(s_fontCodes.data(), tags ? s_fontColors.data() : nullptr, length, &rect, DT_NOCLIP, color);
    quads.assign(m_quads.begin() + first, m_quads.end());
    m_quads.resize(first);
    m_nBatchDepth--;
}

void CGuiFont::DrawQuads(const std::vector<GlyphQuad>& quads, int x, int y)
{
    float dx = (float)x, dy = (float)y;
    for (const GlyphQuad& quad : quads)
    {
        GlyphQuad moved = quad;
        moved.x0 += dx;
        moved.x1 += dx;
        moved.y0 += dy;
        moved.y1 += dy;
        m_quads.push_back(moved);
    }
    if (!m_nBatchDepth)
        Flush();
}

// CFonts

CFonts::CFonts() : m_pFont(nullptr), m_pLittleFont(nullptr), m_pShadow(nullptr), m_pLittleShadow(nullptr), m_pLicensePlateFont(nullptr), m_nFontHeight(0), m_nLittleFontHeight(0)
{
    Reset();
}

CFonts::~CFonts()
{
    delete m_pFont;
    delete m_pLittleFont;
    delete m_pShadow;
    delete m_pLittleShadow;
    delete m_pLicensePlateFont;
}

void CFonts::Reset()
{
    delete m_pFont;
    delete m_pLittleFont;
    delete m_pShadow;
    delete m_pLittleShadow;
    delete m_pLicensePlateFont;

    int height = FontGetHeight();
    int smallHeight = height - 2;
    int weight = FontGetWeight();
    const char* face = FontGetFace();
    m_pFont = new CGuiFont;
    m_pFont->Create(height, 0, weight, FONT_CHARSET_DEFAULT, FONT_QUALITY_ANTIALIASED, face);
    m_pFont->SetColorTags(true);
    m_pShadow = new CGuiFont;
    m_pShadow->Create(height, 0, weight, FONT_CHARSET_DEFAULT, FONT_QUALITY_ANTIALIASED, face);
    m_pLittleFont = new CGuiFont;
    m_pLittleFont->Create(smallHeight, 0, weight, FONT_CHARSET_DEFAULT, FONT_QUALITY_ANTIALIASED, face);
    m_pLittleFont->SetColorTags(true);
    m_pLittleShadow = new CGuiFont;
    m_pLittleShadow->Create(smallHeight, 0, weight, FONT_CHARSET_DEFAULT, FONT_QUALITY_ANTIALIASED, face);
    m_pLicensePlateFont = new CGuiFont;
    m_pLicensePlateFont->Create(38, 10, 700, FONT_CHARSET_DEFAULT, FONT_QUALITY_ANTIALIASED, "Arial");
    m_pLicensePlateFont->SetColorTags(true);
    m_nFontHeight = GetTextScreenSize("Y", 0).cy;
    m_nLittleFontHeight = GetLittleTextScreenSize("Y", 0).cy;
}

FontSize CFonts::GetTextScreenSize(const char* text, int format)
{
    FontSize size = {0, 0};
    RECT rect = {0, 0, 0, 0};
    m_pFont->DrawTextPlain(text, -1, &rect, format | DT_CALCRECT, 0xff000000);
    size.cx = rect.right - rect.left;
    size.cy = rect.bottom - rect.top;
    return size;
}

FontSize CFonts::GetLittleTextScreenSize(const char* text, int format)
{
    FontSize size = {0, 0};
    RECT rect = {0, 0, 0, 0};
    m_pLittleFont->DrawTextPlain(text, -1, &rect, format | DT_CALCRECT, 0xff000000);
    size.cx = rect.right - rect.left;
    size.cy = rect.bottom - rect.top;
    return size;
}

void CFonts::DrawText(const char* text, RECT rect, uint32 color, bool shadow)
{
    if (!text || !*text)
        return;
    if (shadow)
    {
        // the four offsets go out in one flush
        m_pShadow->BeginBatch();
        --rect.top;
        m_pShadow->DrawTextPlain(text, -1, &rect, DT_NOCLIP, 0xff000000);
        rect.top += 2;
        m_pShadow->DrawTextPlain(text, -1, &rect, DT_NOCLIP, 0xff000000);
        --rect.top;
        --rect.left;
        m_pShadow->DrawTextPlain(text, -1, &rect, DT_NOCLIP, 0xff000000);
        rect.left += 2;
        m_pShadow->DrawTextPlain(text, -1, &rect, DT_NOCLIP, 0xff000000);
        --rect.left;
        m_pShadow->EndBatch();
    }
    m_pFont->DrawTextA(true, text, -1, &rect, DT_NOCLIP, color);
}

void CFonts::DrawLittleText(const char* text, RECT rect, int format, uint32 color, bool shadow)
{
    if (!text || !*text)
        return;
    if (shadow)
    {
        m_pLittleShadow->BeginBatch();
        --rect.top;
        m_pLittleShadow->DrawTextPlain(text, -1, &rect, format, 0xff000000);
        rect.top += 2;
        m_pLittleShadow->DrawTextPlain(text, -1, &rect, format, 0xff000000);
        --rect.top;
        --rect.left;
        m_pLittleShadow->DrawTextPlain(text, -1, &rect, format, 0xff000000);
        rect.left += 2;
        m_pLittleShadow->DrawTextPlain(text, -1, &rect, format, 0xff000000);
        --rect.left;
        m_pLittleShadow->EndBatch();
    }
    m_pLittleFont->DrawTextA(true, text, -1, &rect, format, color);
}

int FontGetHeight()
{
    int width = GuiScreenWidth(), height;
    if (width < 1024)
        height = 14;
    else if (width < 1400)
        height = 16;
    else if (width < 1600)
        height = 18;
    else
        height = 20;
    return height + g_guiSettings.fontSize * 2;
}

int FontGetDeathWindowHeight()
{
    int base = GuiScreenWidth() < 1024 ? 12 : 14;
    int adjusted = base + g_guiSettings.fontSize * 2;
    return adjusted < base ? base : adjusted;
}

int FontGetWeight()
{
    return g_guiSettings.fontWeight == 1 ? 400 : 700;
}

const char* FontGetFace()
{
    return g_guiSettings.fontFace[0] ? g_guiSettings.fontFace : "Arial";
}

int FontGetDialogHeight()
{
    return g_guiSettings.fontSize * 2 + 20;
}

static int IsHexDigit(char value)
{
    return (value >= '0' && value <= '9') || (value >= 'A' && value <= 'F') || (value >= 'a' && value <= 'f');
}

unsigned long ChatParseColorTag(const char* text)
{
    if (text[0] != '{')
        return 0xffffffff;
    for (int i = 1; i <= 6; i++)
        if (!IsHexDigit(text[i]))
            return 0xffffffff;
    if (text[7] != '}')
        return 0xffffffff;
    char digits[7];
    memcpy(digits, text + 1, 6);
    digits[6] = 0;
    return strtoul(digits, nullptr, 16);
}

void ChatStripColorTags(char* text)
{
    while (*text)
    {
        if (ChatParseColorTag(text) != 0xffffffff)
            memmove(text, text + 8, strlen(text + 8) + 1);
        else
            ++text;
    }
}
