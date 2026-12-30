#include "ObjectMaterialText.h"

#include "../../GUI/DXUT/FontRender.h"
#include "../../GUI/DXUT/GuiBase.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

CObjectMaterialText* pObjectMaterialText;

// optimisation: the fonts of the last texts, a server's signs share a few. opening one for every text took most of its time
struct STextFont
{
    std::string face;
    uint8 nSize;
    bool bBold;
    std::unique_ptr<CGuiFont> pFont;
};
static const size_t MOST_FONTS = 16;
// a font has room for 16 pages of letters, one with fewer left is made anew
static const int32 MOST_FONT_PAGES = 8;
// the last used is the last one
static std::vector<STextFont> s_aFonts;

static CGuiFont* GetFont(const char* pFace, uint8 nSize, bool bBold)
{
    for (size_t i = 0; i < s_aFonts.size(); i++)
    {
        if (s_aFonts[i].nSize != nSize || s_aFonts[i].bBold != bBold || s_aFonts[i].face != pFace)
            continue;
        if (s_aFonts[i].pFont->GetNumPages() > MOST_FONT_PAGES)
        {
            s_aFonts.erase(s_aFonts.begin() + i);
            break;
        }
        std::rotate(s_aFonts.begin() + i, s_aFonts.begin() + i + 1, s_aFonts.end());
        return s_aFonts.back().pFont.get();
    }
    auto pFont = std::make_unique<CGuiFont>();
    if (!pFont->Create(nSize, 0, bBold ? 700 : 400, FONT_CHARSET_DEFAULT, FONT_QUALITY_DEFAULT, pFace, false))
        return nullptr;
    if (s_aFonts.size() == MOST_FONTS)
        s_aFonts.erase(s_aFonts.begin());
    s_aFonts.push_back({pFace, nSize, bBold, std::move(pFont)});
    return s_aFonts.back().pFont.get();
}

CObjectMaterialText::CObjectMaterialText() {}

CObjectMaterialText::~CObjectMaterialText()
{
    s_aFonts.clear();
}

bool CObjectMaterialText::GetMaterialSize(uint8 materialSize, int* width, int* height)
{
    static const int sizes[14][2] = {{32, 32},  {64, 32},   {64, 64},   {128, 32}, {128, 64},  {128, 128}, {256, 32},
                                     {256, 64}, {256, 128}, {256, 256}, {512, 64}, {512, 128}, {512, 256}, {512, 512}};
    int index = materialSize / 10 - 1;
    if (materialSize % 10 || index < 0 || index > 13)
        return false;
    *width = sizes[index][0];
    *height = sizes[index][1];
    return true;
}

rw::Texture* CObjectMaterialText::Create(const char* text, const char* fontFace, uint8 fontSize, int width, int height, uint32 fontColor, uint32 backgroundColor, uint8 bold,
                                         uint8 align)
{
    CGuiFont* pFont = GetFont(fontFace, fontSize, bold != 0);
    if (!pFont)
        return nullptr;

    // left and right stay at the top, only centre is centred vertically too
    uint32 format = DT_NOCLIP;
    if (align == OBJECT_MATERIAL_TEXT_ALIGN_CENTER)
        format |= DT_CENTER | DT_VCENTER;
    else if (align == OBJECT_MATERIAL_TEXT_ALIGN_RIGHT)
        format |= DT_RIGHT;

    // a background makes an x8r8g8b8 target, cleared to it and opaque; none keeps alpha and adds the text onto
    // the cleared target (destblend blendfactor)
    std::vector<uint32> image((size_t)width * height, backgroundColor);
    RECT rect = {0, 0, width, height};
    pFont->DrawTextToImage(text ? text : "", &rect, format, fontColor, image.data(), width, height, backgroundColor == 0);
    if (backgroundColor)
        for (uint32& pixel : image)
            pixel |= 0xff000000;

    rw::Raster* raster = rw::Raster::create(width, height, 32, rw::Raster::TEXTURE | rw::Raster::C8888);
    if (!raster)
        return nullptr;
    uint8* pixels = raster->lock(0, rw::Raster::LOCKWRITE | rw::Raster::LOCKNOFETCH);
    if (pixels)
    {
        for (int y = 0; y < height; y++)
        {
            uint32* row = (uint32*)(pixels + GuiRasterRow(y, height) * raster->stride);
            const uint32* src = image.data() + (size_t)y * width;
            for (int x = 0; x < width; x++)
                row[x] = GuiRasterPixel(src[x]);
        }
        raster->unlock(0);
    }
    rw::Texture* texture = rw::Texture::create(raster);
    if (!texture)
    {
        raster->destroy();
        return nullptr;
    }
    texture->setFilter(rw::Texture::LINEAR);
    return texture;
}
