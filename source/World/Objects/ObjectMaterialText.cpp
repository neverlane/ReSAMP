#include "ObjectMaterialText.h"

#include "../../GUI/DXUT/FontRender.h"
#include "../../GUI/DXUT/GuiBase.h"

#include <vector>

CObjectMaterialText* pObjectMaterialText;

CObjectMaterialText::CObjectMaterialText() {}

CObjectMaterialText::~CObjectMaterialText() {}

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
    CGuiFont font;
    if (!font.Create(fontSize, 0, bold ? 700 : 400, FONT_CHARSET_DEFAULT, FONT_QUALITY_DEFAULT, fontFace))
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
    font.DrawTextToImage(text ? text : "", &rect, format, fontColor, image.data(), width, height, backgroundColor == 0);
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
