#pragma once

#include "../Core/_types.h"

class CVector;

// CreateRoadsignAtomic's nPalID: the text's colour (anything else is white)
#define ROADSIGN_PAL_BLACK 1
#define ROADSIGN_PAL_GREY 2
#define ROADSIGN_PAL_RED 3
// RenderRoadsignAtomic: a sign isn't drawn beyond the first distance (500, squared), is opaque within the second (40,
// squared), and fades over their difference, up to the alpha below; the opaque one is drawn with this alpha test
// reference
#define ROADSIGN_DRAW_DIST_SQR 250000.0f
#define ROADSIGN_OPAQUE_DIST_SQR 1600.0f
#define ROADSIGN_FADE_DIST_SQR 248400.0f // ROADSIGN_DRAW_DIST_SQR - ROADSIGN_OPAQUE_DIST_SQR
#define ROADSIGN_FADE_MAX_ALPHA 254.0f
#define ROADSIGN_ALPHA_REF 100
// roadsignfont's characters: 8 x 16 pixels of 32 bits (32 bytes a row), four to the charset's row of 128 bytes, and
// a sign line's texture is a row of them
#define ROADSIGN_CHAR_WIDTH 8
#define ROADSIGN_CHAR_HEIGHT 16
#define ROADSIGN_CHAR_BYTES 32

class CCustomRoadsignMgr
{
    static rw::Texture* pCharsetTex;

public:
    CCustomRoadsignMgr();
    ~CCustomRoadsignMgr();
    static bool Initialise();
    static void Shutdown();
    static rw::Atomic* CreateRoadsignAtomic(float rsWidth, float rsHeight, int32 nNumLines, char* text1, char* text2, char* text3, char* text4, int32 nNumLettersInLine,
                                            uint8 nPalID);
    static rw::Atomic* RenderRoadsignAtomic(rw::Atomic* pAtomic, const CVector& camPos);

private:
    static rw::Texture* CreateRoadsignTexture(char* PlateText, int32 numLettersInLine);
    static rw::Atomic* CreateRoadsignAtomicA(float fRsWidth, float fRsHeight, int32 nNumLines, char* RoadsignText1, char* RoadsignText2, char* RoadsignText3, char* RoadsignText4,
                                             int32 nNumLettersInLine, uint8 nPalID);
    static rw::Atomic* SetAtomicAlpha(rw::Atomic* pAtomic, uint8 alpha);
};
