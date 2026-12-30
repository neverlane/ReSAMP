#pragma once

#include "../../Core/_types.h"

// the plate designs (plateback1-3), by the region whose plates they are
enum
{
    CARPLATE_DESIGN_SF = 0,
    CARPLATE_DESIGN_VEGAS,
    CARPLATE_DESIGN_LA,
    CARPLATEMGR_PLATEDESIGN_NUM,
};

// a character is 8 x 16 pixels of 32 bits
#define CARPLATE_NUM_CHARS 8
#define CARPLATE_CHAR_WIDTH 8
#define CARPLATE_CHAR_HEIGHT 16
#define CARPLATE_CHAR_BYTES 32

class CCustomCarPlateMgr
{
public:
    CCustomCarPlateMgr();

private:
    static rw::Texture* pCharsetTex;
    static rw::Texture* pDefaultNetPlateTex;
    static rw::Texture* pPlatebackTexTab[CARPLATEMGR_PLATEDESIGN_NUM];
    static uint16* pPalette1555Tab[CARPLATEMGR_PLATEDESIGN_NUM];

public:
    static bool Initialise();
    static void Shutdown();
    static rw::Material* SetupClump(rw::Clump* pClump, char* pText, uint8 plateDesign);
    static bool SetupClumpAfterVehicleUpgrade(rw::Clump* pClump, rw::Material* pCarPlateMaterial, uint8 plateDesign);
    static rw::Material* SetupMaterialPlateTexture(rw::Material* pMaterial, char* PlateText, uint8 plateDesign);
    static rw::Texture* CreatePlateTexture(char* PlateText, uint8 plateDesign);
    // sa-mp's plate: utf-8 text with {RRGGBB} tags, the one every vehicle without a plate shares when it's empty
    static rw::Texture* CreatePlateTexture(const char* szText);
    static rw::Material* SetupMaterialPlatebackTexture(rw::Material* pMaterial, uint8 plateDesign);
    static rw::Texture* GetPlatebackTexture(uint8 plateDesign)
    {
        return pPlatebackTexTab[plateDesign];
    }
    static bool GeneratePlateText(char* pDestBuf, int32 maxNumChars);
};
