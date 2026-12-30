#include "CustomCarPlateMgr.h"

#include "../../Core/General.h"
#include "../../GUI/DXUT/FontRender.h"
#include "../../GUI/DXUT/GuiBase.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Renderer/RwStuff/TxdStore.h"

#include <stdlib.h>
#include <string.h>
#include <string>

// sa-mp's plate is drawn at twice the width it's kept at
#define NET_PLATE_WIDTH 64
#define NET_PLATE_HEIGHT 32
#define NET_PLATE_DEFAULT_TEXT "XYZSR998"

static uint8 currentCarPlateDesign;
static rw::Material* pPlateMaterial;
static uint8* pLockedCharsetRaster;
uint16* CCustomCarPlateMgr::pPalette1555Tab[CARPLATEMGR_PLATEDESIGN_NUM];
rw::Texture* CCustomCarPlateMgr::pPlatebackTexTab[CARPLATEMGR_PLATEDESIGN_NUM];
rw::Texture* CCustomCarPlateMgr::pCharsetTex;
rw::Texture* CCustomCarPlateMgr::pDefaultNetPlateTex;

bool CCustomCarPlateMgr::Initialise()
{
    int32 particleTxdId = CTxdStore::FindTxdSlot("vehicle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    {
        rw::Texture* texture;
        texture = rw::Texture::read("platecharset", NULL);
        // the plates copy the charset's pixels at 4 bytes each, which the raster may not have
        TextureMake8888(texture);
        texture->setFilter(rw::Texture::NEAREST);
        texture->setAddressU(rw::Texture::CLAMP);
        texture->setAddressV(rw::Texture::CLAMP);
        pCharsetTex = texture;

        texture = rw::Texture::read("plateback1", NULL);
        texture->setFilter(rw::Texture::LINEAR);
        texture->setAddressU(rw::Texture::CLAMP);
        texture->setAddressV(rw::Texture::CLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_SF] = texture;

        texture = rw::Texture::read("plateback2", NULL);
        texture->setFilter(rw::Texture::LINEAR);
        texture->setAddressU(rw::Texture::CLAMP);
        texture->setAddressV(rw::Texture::CLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_VEGAS] = texture;

        texture = rw::Texture::read("plateback3", NULL);
        texture->setFilter(rw::Texture::LINEAR);
        texture->setAddressU(rw::Texture::CLAMP);
        texture->setAddressV(rw::Texture::CLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_LA] = texture;
    }

    CTxdStore::PopCurrentTxd();

    rw::Raster* pCharsetRaster = pCharsetTex->raster;

    pLockedCharsetRaster = pCharsetRaster->lock(0, rw::Raster::LOCKREAD);

    return pLockedCharsetRaster != NULL;
}

bool CCustomCarPlateMgr::GeneratePlateText(char* pDestBuf, int32 maxNumChars)
{
    if (maxNumChars < 4)
        return FALSE;

    pDestBuf[0] = CGeneral::GetRandomNumberInRange('A', 'X');
    pDestBuf[1] = CGeneral::GetRandomNumberInRange('A', 'X');
    pDestBuf[2] = CGeneral::GetRandomNumberInRange('0', '9');
    pDestBuf[3] = CGeneral::GetRandomNumberInRange('0', '9');

    for (int32 index = 4; index < maxNumChars;)
    {
        pDestBuf[index++] = ' ';
        pDestBuf[index++] = CGeneral::GetRandomNumberInRange('0', '9');
        pDestBuf[index++] = CGeneral::GetRandomNumberInRange('A', 'X');
        pDestBuf[index++] = CGeneral::GetRandomNumberInRange('A', 'X');
    }

    return TRUE;
}

void CCustomCarPlateMgr::Shutdown()
{
    if (pCharsetTex)
    {
        rw::Raster* pCharsetRaster = pCharsetTex->raster;
        pCharsetRaster->unlock(0);
        pLockedCharsetRaster = NULL;

        pCharsetTex->destroy();
        pCharsetTex = NULL;
    }

    if (pDefaultNetPlateTex)
    {
        pDefaultNetPlateTex->destroy();
        pDefaultNetPlateTex = NULL;
    }

    for (int32 i = 0; i < CARPLATEMGR_PLATEDESIGN_NUM; i++)
    {
        if (pPlatebackTexTab[i])
        {
            pPlatebackTexTab[i]->destroy();
            pPlatebackTexTab[i] = NULL;
        }
    }

    int32 vehicleTxdSlot = CTxdStore::FindTxdSlot("vehicle");
    if (vehicleTxdSlot != -1)
        CTxdStore::RemoveTxd(vehicleTxdSlot);
}

static void getCharPXPY(uint8 letter, int32* PX, int32* PY)
{
    int32 px, py;

    switch (letter)
    {
        case 'A':
        case 'a':
            px = 0;
            py = 0;
            break;
        case 'B':
        case 'b':
            px = 1;
            py = 0;
            break;
        case 'C':
        case 'c':
            px = 2;
            py = 0;
            break;
        case 'D':
        case 'd':
            px = 3;
            py = 0;
            break;
        case 'E':
        case 'e':
            px = 0;
            py = 1;
            break;
        case 'F':
        case 'f':
            px = 1;
            py = 1;
            break;
        case 'G':
        case 'g':
            px = 2;
            py = 1;
            break;
        case 'H':
        case 'h':
            px = 3;
            py = 1;
            break;
        case 'I':
        case 'i':
            px = 0;
            py = 2;
            break;
        case 'J':
        case 'j':
            px = 1;
            py = 2;
            break;
        case 'K':
        case 'k':
            px = 2;
            py = 2;
            break;
        case 'L':
        case 'l':
            px = 3;
            py = 2;
            break;
        case 'M':
        case 'm':
            px = 0;
            py = 3;
            break;
        case 'N':
        case 'n':
            px = 1;
            py = 3;
            break;
        case 'O':
        case 'o':
            px = 2;
            py = 3;
            break;
        case 'P':
        case 'p':
            px = 3;
            py = 3;
            break;
        case 'Q':
        case 'q':
            px = 0;
            py = 4;
            break;
        case 'R':
        case 'r':
            px = 1;
            py = 4;
            break;
        case 'S':
        case 's':
            px = 2;
            py = 4;
            break;
        case 'T':
        case 't':
            px = 3;
            py = 4;
            break;
        case 'U':
        case 'u':
            px = 0;
            py = 5;
            break;
        case 'V':
        case 'v':
            px = 1;
            py = 5;
            break;
        case 'W':
        case 'w':
            px = 2;
            py = 5;
            break;
        case 'X':
        case 'x':
            px = 3;
            py = 5;
            break;
        case 'Y':
        case 'y':
            px = 0;
            py = 6;
            break;
        case 'Z':
        case 'z':
            px = 1;
            py = 6;
            break;
        case '0':
            px = 2;
            py = 6;
            break;
        case '1':
            px = 3;
            py = 6;
            break;
        case '2':
            px = 0;
            py = 7;
            break;
        case '3':
            px = 1;
            py = 7;
            break;
        case '4':
            px = 2;
            py = 7;
            break;
        case '5':
            px = 3;
            py = 7;
            break;
        case '6':
            px = 0;
            py = 8;
            break;
        case '7':
            px = 1;
            py = 8;
            break;
        case '8':
            px = 2;
            py = 8;
            break;
        case '9':
            px = 3;
            py = 8;
            break;
        case ' ':
            px = 0;
            py = 9;
            break;
        default:
            px = 0;
            py = 9;
            break;
    }

    *PX = px;
    *PY = py;
}

static bool drawPlateTextEE(char* TheText, rw::Raster* pCharsetRaster, uint16* pPalette1555, rw::Raster* pPlateRaster)
{
    uint8* pDestRaster = pPlateRaster->lock(0, rw::Raster::LOCKWRITE | rw::Raster::LOCKNOFETCH);
    if (!pDestRaster)
        return FALSE;

    uint8* pCharset = pLockedCharsetRaster;
    if (!pCharset)
        return FALSE;

    const int32 srcStride = pCharsetRaster->stride;
    if (!srcStride)
        return FALSE;

    const int32 dstStride = pPlateRaster->stride;
    if (!dstStride)
        return FALSE;

    for (int32 LETTER = 0; LETTER < CARPLATE_NUM_CHARS; LETTER++)
    {
        int32 PX = 1, PY = 1;
        getCharPXPY(TheText[LETTER], &PX, &PY);

        // librw's locked rows run bottom up, so rows are found with RasterLockedRow and walked downwards
        uint8* Src = RasterLockedRow(pCharsetRaster, pCharset, PY * CARPLATE_CHAR_HEIGHT) + PX * CARPLATE_CHAR_BYTES;
        uint8* Dst = RasterLockedRow(pPlateRaster, pDestRaster, 0) + LETTER * CARPLATE_CHAR_BYTES;

        for (int32 j = 0; j < CARPLATE_CHAR_HEIGHT; j++)
        {
            uint8* _src8 = Src;
            uint8* _dst8 = Dst;
            for (int32 k = 0; k < CARPLATE_CHAR_BYTES; k++)
                *_dst8++ = *_src8++;

            Src -= srcStride;
            Dst -= dstStride;
        }
    }

    pPlateRaster->unlock(0);

    return TRUE;
}

rw::Material* CCustomCarPlateMgr::SetupMaterialPlatebackTexture(rw::Material* pMaterial, uint8 plateDesign)
{
    pMaterial->setTexture(pPlatebackTexTab[plateDesign]);

    return pMaterial;
}

// a 32-bit raster where the original's was 24-bit (C888 in 32 bits on d3d, 3 bytes a pixel in librw)
rw::Texture* CCustomCarPlateMgr::CreatePlateTexture(char* PlateText, uint8 plateDesign)
{
    rw::Raster* plateRaster;
    const uint32 BPP = 32;
    const uint32 flags = rw::Raster::TEXTURE | rw::Raster::C8888;

    plateRaster = rw::Raster::create(CARPLATE_NUM_CHARS * CARPLATE_CHAR_WIDTH, CARPLATE_CHAR_HEIGHT, BPP, flags);
    if (!plateRaster)
        return NULL;

    rw::Raster* pCharsetRaster = pCharsetTex->raster;
    if (!pCharsetRaster)
    {
        plateRaster->destroy();
        return NULL;
    }

    if (!drawPlateTextEE(PlateText, pCharsetRaster, pPalette1555Tab[plateDesign], plateRaster))
    {
        plateRaster->destroy();
        return NULL;
    }

    rw::Texture* pTex = rw::Texture::create(plateRaster);
    if (!pTex)
        return NULL;

    strncpy(pTex->name, PlateText, sizeof(pTex->name));
    // silentpatch: filtered, the plate's text shimmered unfiltered
    pTex->setFilter(rw::Texture::LINEAR);

    return pTex;
}

rw::Texture* CCustomCarPlateMgr::CreatePlateTexture(const char* szText)
{
    if (!*szText)
    {
        if (!pDefaultNetPlateTex)
            pDefaultNetPlateTex = CreatePlateTexture(NET_PLATE_DEFAULT_TEXT);
        if (pDefaultNetPlateTex)
            pDefaultNetPlateTex->addRef();
        return pDefaultNetPlateTex;
    }
    if (!pDefaultFont)
        return NULL;

    const int width = NET_PLATE_WIDTH * 2;
    std::vector<uint32> drawn(width * NET_PLATE_HEIGHT, 0xffbeb6a8);
    std::string plain = szText;
    ChatStripColorTags(&plain[0]);
    CGuiFont* pFont = pDefaultFont->m_pLicensePlateFont;
    static const int outline[4][2] = {{0, -2}, {2, 0}, {0, 2}, {-2, 0}};
    for (const int(&offset)[2] : outline)
    {
        RECT rect = {offset[0], 3 + offset[1], width, NET_PLATE_HEIGHT};
        pFont->DrawTextToImage(plain.c_str(), &rect, DT_NOCLIP | DT_CENTER | DT_VCENTER, 0xb4f0eee4, drawn.data(), width, NET_PLATE_HEIGHT, false);
    }
    RECT rect = {0, 3, width, NET_PLATE_HEIGHT};
    pFont->DrawTextToImage(szText, &rect, DT_NOCLIP | DT_CENTER | DT_VCENTER, 0xee444470, drawn.data(), width, NET_PLATE_HEIGHT, false);

    GuiImage plate = {NET_PLATE_WIDTH, NET_PLATE_HEIGHT, std::vector<uint32>(NET_PLATE_WIDTH * NET_PLATE_HEIGHT)};
    for (size_t i = 0; i < plate.pixels.size(); i++)
    {
        // the average of two pixels, a byte at a time
        uint32 a = drawn[i * 2], b = drawn[i * 2 + 1];
        plate.pixels[i] = ((a & b) + (((a ^ b) & 0xfefefefe) >> 1)) | 0xff000000;
    }
    rw::Raster* pRaster = GuiCreateRaster(plate, false);
    if (!pRaster)
        return NULL;
    rw::Texture* pTex = rw::Texture::create(pRaster);
    if (!pTex)
    {
        pRaster->destroy();
        return NULL;
    }
    pTex->setFilter(rw::Texture::LINEAR);
    return pTex;
}

static rw::Material* SetCarPlateMatAfterUpgradeCB(rw::Material* pMaterial, void* pData)
{
    rw::Texture* pTexture = pMaterial->texture;
    char* pName;
    if (pTexture && (pName = pTexture->name) != NULL)
    {
        if (!StrICmp("carplate", pName))
        {
            RpGeometryReplaceOldMaterialWithNewMaterial((rw::Geometry*)pData, pMaterial, pPlateMaterial);
        }
        else if (!StrICmp("carpback", pName))
        {
            CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, currentCarPlateDesign);
        }
    }

    return pMaterial;
}

static rw::Atomic* SetCustomCarPlateAfterUpgradeCB(rw::Atomic* pAtomic, void* pData)
{
    rw::Geometry* pGeom = pAtomic->geometry;
    for (rw::int32 i_ = 0; i_ < pGeom->matList.numMaterials; i_++)
        if (!SetCarPlateMatAfterUpgradeCB(pGeom->matList.materials[i_], pGeom))
            break;

    return pAtomic;
}

bool CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade(rw::Clump* pClump, rw::Material* pCarPlateMaterial, uint8 plateDesign)
{
    if (!pCarPlateMaterial)
        return FALSE;

    currentCarPlateDesign = plateDesign;
    pPlateMaterial = pCarPlateMaterial;

    FORLIST(lnk, pClump->atomics) if (!SetCustomCarPlateAfterUpgradeCB(rw::Atomic::fromClump(lnk), NULL)) break;

    return TRUE;
}

rw::Material* CCustomCarPlateMgr::SetupMaterialPlateTexture(rw::Material* pMaterial, char* PlateText, uint8 plateDesign)
{
    if (!pMaterial)
        return NULL;

    rw::Texture* newPlateTex = CreatePlateTexture(PlateText, plateDesign);
    if (!newPlateTex)
        return NULL;

    pMaterial->setTexture(newPlateTex);
    newPlateTex->destroy();

    return pMaterial;
}

static rw::Material* SetCarPlateMatCB(rw::Material* pMaterial, void* pData)
{
    char* pText = (char*)pData;

    rw::Texture* pTexture = pMaterial->texture;
    char* pName;
    if (pTexture && (pName = pTexture->name) != NULL)
    {
        if (!StrICmp("carplate", pName))
        {
            pPlateMaterial = pMaterial;
            CCustomCarPlateMgr::SetupMaterialPlateTexture(pMaterial, pText, currentCarPlateDesign);
        }
        else if (!StrICmp("carpback", pName))
        {
            CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, currentCarPlateDesign);
        }
    }

    return pMaterial;
}

static rw::Atomic* SetCustomCarPlateCB(rw::Atomic* pAtomic, void* pData)
{
    rw::Geometry* pGeom = pAtomic->geometry;
    for (rw::int32 i_ = 0; i_ < pGeom->matList.numMaterials; i_++)
        if (!SetCarPlateMatCB(pGeom->matList.materials[i_], pData))
            break;

    return pAtomic;
}

rw::Material* CCustomCarPlateMgr::SetupClump(rw::Clump* pClump, char* pText, uint8 plateDesign)
{
    currentCarPlateDesign = plateDesign;
    pPlateMaterial = NULL;

    FORLIST(lnk, pClump->atomics) if (!SetCustomCarPlateCB(rw::Atomic::fromClump(lnk), pText)) break;

    return pPlateMaterial;
}
