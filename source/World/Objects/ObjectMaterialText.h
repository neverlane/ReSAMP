#pragma once

#include "../../GUI/WinTypes.h"

enum
{
    OBJECT_MATERIAL_TEXT_ALIGN_LEFT = 0,
    OBJECT_MATERIAL_TEXT_ALIGN_CENTER = 1,
    OBJECT_MATERIAL_TEXT_ALIGN_RIGHT = 2
};

// SetObjectMaterialText: sa-mp's CObjectMaterialText, the d3dx font drawn with freetype into an rw texture
class CObjectMaterialText
{
public:
    CObjectMaterialText();
    ~CObjectMaterialText();

    // CObjectMaterialText::Create's arguments, colours argb, size from GetMaterialSize; the text is utf-8
    static rw::Texture* Create(const char* text, const char* fontFace, uint8 fontSize, int width, int height, uint32 fontColor, uint32 backgroundColor, uint8 bold, uint8 align);
    // samp's OBJECT_MATERIAL_SIZE_* (10 to 140 in steps of 10), false for any other value
    static bool GetMaterialSize(uint8 materialSize, int* width, int* height);
};

extern CObjectMaterialText* pObjectMaterialText;
