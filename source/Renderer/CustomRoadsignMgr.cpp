#include "CustomRoadsignMgr.h"

#include "../Core/Maths/Vector.h"
#include "Color.h"
#include "RwStuff/TxdStore.h"

#include <string.h>

static uint8* pLockedCharsetPalette;

static uint8* pLockedCharsetRaster;

rw::Texture* CCustomRoadsignMgr::pCharsetTex;

bool CCustomRoadsignMgr::Initialise()
{
    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    {
        rw::Texture* texture;
        texture = rw::Texture::read("roadsignfont", NULL);
        // the plates copy the charset's pixels at 4 bytes each, which the gl3 raster may not have
        TextureMake8888(texture);
        texture->setFilter(rw::Texture::NEAREST);
        texture->setAddressU(rw::Texture::CLAMP);
        texture->setAddressV(rw::Texture::CLAMP);
        pCharsetTex = texture;
    }

    CTxdStore::PopCurrentTxd();

    rw::Raster* pCharsetRaster = pCharsetTex->raster;

    pLockedCharsetRaster = pCharsetRaster->lock(0, rw::Raster::LOCKREAD);

    return TRUE;
}

void CCustomRoadsignMgr::Shutdown()
{
    if (pCharsetTex)
    {
        rw::Raster* pCharsetRaster = pCharsetTex->raster;

        if (pLockedCharsetPalette)
        {
            pLockedCharsetPalette = NULL;
            pCharsetRaster->unlockPalette();
        }

        if (pLockedCharsetRaster)
        {
            pLockedCharsetRaster = NULL;
            pCharsetRaster->unlock(0);
        }

        pCharsetTex->destroy();
        pCharsetTex = NULL;
    }
}

static rw::Material* SetMaterialAlphaCB(rw::Material* pMaterial, void* data)
{
    uint32 alpha = (uint32)(uintptr_t)data;
    rw::RGBA* matCol = (&pMaterial->color);
    rw::RGBA color = *matCol;
    color.alpha = alpha;
    pMaterial->color = color;

    return pMaterial;
}

rw::Atomic* CCustomRoadsignMgr::SetAtomicAlpha(rw::Atomic* pAtomic, uint8 alpha)
{
    rw::Geometry* pGeometry = pAtomic->geometry;

    for (rw::int32 i_ = 0; i_ < pGeometry->matList.numMaterials; i_++)
        if (!SetMaterialAlphaCB(pGeometry->matList.materials[i_], (void*)(uintptr_t)alpha))
            break;

    return pAtomic;
}

#define DESTROY_ROADSIGN_PARTS()                                                                                                                                                   \
    do                                                                                                                                                                             \
    {                                                                                                                                                                              \
        for (int32 i = 0; i < 4; i++)                                                                                                                                              \
        {                                                                                                                                                                          \
            if (pMaterials[i])                                                                                                                                                     \
                pMaterials[i]->destroy();                                                                                                                                          \
        }                                                                                                                                                                          \
        if (pGeometry)                                                                                                                                                             \
            pGeometry->destroy();                                                                                                                                                  \
        if (pAtomic)                                                                                                                                                               \
            pAtomic->destroy();                                                                                                                                                    \
    }                                                                                                                                                                              \
    while (0)
#define COPY_VERTEX(o, a)                                                                                                                                                          \
    do                                                                                                                                                                             \
    {                                                                                                                                                                              \
        (o)->x = (a)->x;                                                                                                                                                           \
        (o)->y = (a)->y;                                                                                                                                                           \
        (o)->z = (a)->z;                                                                                                                                                           \
    }                                                                                                                                                                              \
    while (0)
#define SCALE_VERTEX(o, a, s)                                                                                                                                                      \
    do                                                                                                                                                                             \
    {                                                                                                                                                                              \
        (o)->x = ((a)->x) * ((s)->x);                                                                                                                                              \
        (o)->y = ((a)->y) * ((s)->y);                                                                                                                                              \
        (o)->z = ((a)->z) * ((s)->z);                                                                                                                                              \
    }                                                                                                                                                                              \
    while (0)
rw::Atomic* CCustomRoadsignMgr::CreateRoadsignAtomicA(float fRsWidth, float fRsHeight, int32 nNumLines, char* RoadsignText1, char* RoadsignText2, char* RoadsignText3,
                                                      char* RoadsignText4, int32 nNumLettersInLine, uint8 nPalID)
{
    rw::Atomic* pAtomic = NULL;
    rw::Frame* pFrame;

    char* pTextsTab[4] = {RoadsignText1, RoadsignText2, RoadsignText3, RoadsignText4};
    rw::Material* pMaterials[4] = {NULL};
    rw::Geometry* pGeometry = NULL;

    for (int32 i = 0; i < nNumLines; i++)
    {
        rw::Texture* pTexture;
        rw::Material* pMaterial = rw::Material::create();
        if (!pMaterial)
        {
            DESTROY_ROADSIGN_PARTS();
            return NULL;
        }

        rw::RGBA matColor = {255, 255, 255, 255};
        switch (nPalID)
        {
            case ROADSIGN_PAL_BLACK:
                matColor.red = 0;
                matColor.green = 0;
                matColor.blue = 0;
                break;
            case ROADSIGN_PAL_GREY:
                matColor.red = 128;
                matColor.green = 128;
                matColor.blue = 128;
                break;
            case ROADSIGN_PAL_RED:
                matColor.red = 255;
                matColor.green = 0;
                matColor.blue = 0;
                break;
            default:
                matColor.red = 255;
                matColor.green = 255;
                matColor.blue = 255;
                break;
        }

        pMaterial->color = matColor;

        pTexture = CreateRoadsignTexture(pTextsTab[i], nNumLettersInLine);
        if (!pTexture)
        {
            DESTROY_ROADSIGN_PARTS();
            return NULL;
        }

        pMaterial->setTexture(pTexture);
        pTexture->destroy();

        rw::SurfaceProperties surfProp;
        surfProp.ambient = 0.3f;
        surfProp.specular = 0.3f;
        surfProp.diffuse = 0.7f;
        pMaterial->surfaceProps = surfProp;

        pMaterials[i] = pMaterial;
    }

    const int32 numVerts = nNumLines * 4;
    const int32 numTris = nNumLines * 2;
    pGeometry = rw::Geometry::create(numVerts, numTris, rw::Geometry::POSITIONS | rw::Geometry::TEXTURED | rw::Geometry::PRELIT | rw::Geometry::MODULATE);
    if (!pGeometry)
    {
        DESTROY_ROADSIGN_PARTS();
        return NULL;
    }

    rw::MorphTarget* pMorphTarget = (&pGeometry->morphTargets[0]);
    rw::V3d* verts = pMorphTarget->vertices;

    const float SCALE_X = 1.0f;
    const float SCALE_Y = 1.0f;
    const float SCALE_Z = 1.0f;
    CVector vtab[4] = {CVector(0.0f, 0.0f, 0.0f), CVector(1.0f, 0.0f, 0.0f), CVector(1.0f, 1.0f, 0.0f), CVector(0.0f, 1.0f, 0.0f)};

    const float LineHeight = fRsHeight / float(nNumLines);
    const rw::V3d scale = {fRsWidth * SCALE_X, LineHeight * 0.95f * SCALE_Y, SCALE_Z};

    for (int32 i = 0; i < nNumLines; i++)
    {
        rw::V3d* currVerts = &verts[i * 4];

        COPY_VERTEX(&currVerts[0], &vtab[0]);
        COPY_VERTEX(&currVerts[1], &vtab[1]);
        COPY_VERTEX(&currVerts[2], &vtab[2]);
        COPY_VERTEX(&currVerts[3], &vtab[3]);

        SCALE_VERTEX(&currVerts[0], &currVerts[0], &scale);
        SCALE_VERTEX(&currVerts[1], &currVerts[1], &scale);
        SCALE_VERTEX(&currVerts[2], &currVerts[2], &scale);
        SCALE_VERTEX(&currVerts[3], &currVerts[3], &scale);

        rw::V3d trans = {fRsWidth * -0.5f, 0.0f, 0.0f};
        const float TRANS_Y = -0.5f;

        // each line's height on the sign, the lines centred as a block
        switch (nNumLines)
        {
            case 4:
                switch (i)
                {
                    case 0:
                        trans.y = LineHeight * 1.0f;
                        break;
                    case 1:
                        trans.y = LineHeight * 0.0f;
                        break;
                    case 2:
                        trans.y = LineHeight * -1.0f;
                        break;
                    case 3:
                        trans.y = LineHeight * -2.0f;
                        break;
                }
                break;
            case 3:
                switch (i)
                {
                    case 0:
                        trans.y = LineHeight * 0.5f;
                        break;
                    case 1:
                        trans.y = LineHeight * -0.5f;
                        break;
                    case 2:
                        trans.y = LineHeight * -1.5;
                        break;
                }
                break;
            case 2:
                switch (i)
                {
                    case 0:
                        trans.y = LineHeight * 0.0f;
                        break;
                    case 1:
                        trans.y = LineHeight * -1.0f;
                        break;
                }
                break;
            case 1:
                trans.y = LineHeight * TRANS_Y;
                break;
        }

        currVerts[0] = rw::add(currVerts[0], trans);
        currVerts[1] = rw::add(currVerts[1], trans);
        currVerts[2] = rw::add(currVerts[2], trans);
        currVerts[3] = rw::add(currVerts[3], trans);
    }

    rw::TexCoords* texCoord = pGeometry->texCoords[0];
    for (int32 i = 0; i < nNumLines; i++)
    {
        rw::TexCoords* currTC = &texCoord[i * 4];

        currTC[0].u = 0.0f;
        currTC[0].v = 1.0f;
        currTC[1].u = 1.0f;
        currTC[1].v = 1.0f;
        currTC[2].u = 1.0f;
        currTC[2].v = 0.0f;
        currTC[3].u = 0.0f;
        currTC[3].v = 0.0f;
    }

    rw::RGBA* prelitColors = pGeometry->colors;
    for (int32 i = 0; i < nNumLines; i++)
    {
        rw::RGBA* currCol = &prelitColors[i * 4];

        currCol[0].blue = 255;
        currCol[0].green = 255;
        currCol[0].red = 255;
        currCol[0].alpha = 255;
        currCol[1].blue = 255;
        currCol[1].green = 255;
        currCol[1].red = 255;
        currCol[1].alpha = 255;
        currCol[2].blue = 255;
        currCol[2].green = 255;
        currCol[2].red = 255;
        currCol[2].alpha = 255;
        currCol[3].blue = 255;
        currCol[3].green = 255;
        currCol[3].red = 255;
        currCol[3].alpha = 255;
    }

    rw::Triangle* tlist = pGeometry->triangles;
    for (int32 i = 0; i < nNumLines; i++)
    {
        tlist[i * 2].v[0] = i * 4;
        tlist[i * 2].v[1] = i * 4 + 1;
        tlist[i * 2].v[2] = i * 4 + 2;
        tlist[i * 2].matId = GeometryMaterialIndex(pGeometry, pMaterials[i]);

        tlist[i * 2 + 1].v[0] = i * 4;
        tlist[i * 2 + 1].v[1] = i * 4 + 2;
        tlist[i * 2 + 1].v[2] = i * 4 + 3;
        tlist[i * 2 + 1].matId = GeometryMaterialIndex(pGeometry, pMaterials[i]);

        pMaterials[i]->destroy();
        pMaterials[i] = NULL;
    }

    rw::Sphere boundingSphere;
    boundingSphere = pMorphTarget->calculateBoundingSphere();
    pMorphTarget->boundingSphere = boundingSphere;

    pGeometry->unlock();

    pAtomic = rw::Atomic::create();
    if (!pAtomic)
    {
        DESTROY_ROADSIGN_PARTS();
        return NULL;
    }

    pAtomic->setGeometry(pGeometry, 0);

    pGeometry->destroy();

    pAtomic->setFlags(rw::Atomic::RENDER);

    pFrame = rw::Frame::create();
    pFrame->matrix.setIdentity();
    pFrame->updateObjects();
    pAtomic->setFrame(pFrame);

    return pAtomic;
}
#undef SCALE_VERTEX
#undef COPY_VERTEX
#undef DESTROY_ROADSIGN_PARTS

rw::Atomic* CCustomRoadsignMgr::CreateRoadsignAtomic(float rsWidth, float rsHeight, int32 nNumLines, char* text1, char* text2, char* text3, char* text4, int32 nNumLettersInLine,
                                                     uint8 nPalID)
{
    char dummyLine[16] = {' '};

    rw::Atomic* pAtomic1;

    if (!text1)
        text1 = dummyLine;
    if (!text2)
        text2 = dummyLine;
    if (!text3)
        text3 = dummyLine;
    if (!text4)
        text4 = dummyLine;

    pAtomic1 = CreateRoadsignAtomicA(rsWidth, rsHeight, nNumLines, text1, text2, text3, text4, nNumLettersInLine, nPalID);

    return pAtomic1;
}

rw::Atomic* CCustomRoadsignMgr::RenderRoadsignAtomic(rw::Atomic* pAtomic, const CVector& camPos)
{
    rw::Frame* pFrame = pAtomic->getFrame();
    rw::Matrix* pMat = (&pFrame->matrix);
    rw::V3d* pAtmPos = (&pMat->pos);

    const CVector vecDist(camPos.x - pAtmPos->x, camPos.y - pAtmPos->y, camPos.z - pAtmPos->z);
    const float distSqr = vecDist.MagnitudeSqr();

    if (distSqr > ROADSIGN_DRAW_DIST_SQR)
    {
    }
    else if (distSqr >= ROADSIGN_OPAQUE_DIST_SQR)
    {
        const float ratio = (ROADSIGN_DRAW_DIST_SQR - distSqr) / ROADSIGN_FADE_DIST_SQR;
        const uint8 alpha = ratio * ROADSIGN_FADE_MAX_ALPHA;
        SetAtomicAlpha(pAtomic, alpha);
        pAtomic->render();
    }
    else
    {
        rw::SetRenderState(rw::ALPHATESTREF, ROADSIGN_ALPHA_REF);
        SetAtomicAlpha(pAtomic, 255);
        pAtomic->render();
    }

    return pAtomic;
}

static void getCharPXPY(uint8 letter, int32* PX, int32* PY)
{
    int32 px, py;

    switch (letter)
    {
        case '!':
            px = 0;
            py = 0;
            break;
        case '&':
            px = 2;
            py = 0;
            break;
        case '(':
            px = 0;
            py = 1;
            break;
        case ')':
            px = 1;
            py = 1;
            break;
        case '+':
            px = 2;
            py = 1;
            break;
        case '-':
            px = 0;
            py = 2;
            break;
        case '.':
            px = 1;
            py = 2;
            break;
        case '0':
            px = 3;
            py = 2;
            break;
        case '1':
            px = 0;
            py = 3;
            break;
        case '2':
            px = 1;
            py = 3;
            break;
        case '3':
            px = 2;
            py = 3;
            break;
        case '4':
            px = 3;
            py = 3;
            break;
        case '5':
            px = 0;
            py = 4;
            break;
        case '6':
            px = 1;
            py = 4;
            break;
        case '7':
            px = 2;
            py = 4;
            break;
        case '8':
            px = 3;
            py = 4;
            break;
        case '9':
            px = 0;
            py = 5;
            break;
        case ';':
            px = 1;
            py = 5;
            break;
        case ':':
            px = 2;
            py = 5;
            break;
        case '?':
            px = 3;
            py = 5;
            break;
        case 'A':
            px = 0;
            py = 6;
            break;
        case 'B':
            px = 1;
            py = 6;
            break;
        case 'C':
            px = 2;
            py = 6;
            break;
        case 'D':
            px = 3;
            py = 6;
            break;
        case 'E':
            px = 0;
            py = 7;
            break;
        case 'F':
            px = 1;
            py = 7;
            break;
        case 'G':
            px = 2;
            py = 7;
            break;
        case 'H':
            px = 3;
            py = 7;
            break;
        case 'I':
            px = 0;
            py = 8;
            break;
        case 'J':
            px = 1;
            py = 8;
            break;
        case 'K':
            px = 2;
            py = 8;
            break;
        case 'L':
            px = 3;
            py = 8;
            break;
        case 'M':
            px = 0;
            py = 9;
            break;
        case 'N':
            px = 1;
            py = 9;
            break;
        case 'O':
            px = 2;
            py = 9;
            break;
        case 'P':
            px = 3;
            py = 9;
            break;
        case 'Q':
            px = 0;
            py = 10;
            break;
        case 'R':
            px = 1;
            py = 10;
            break;
        case 'S':
            px = 2;
            py = 10;
            break;
        case 'T':
            px = 3;
            py = 10;
            break;
        case 'U':
            px = 0;
            py = 11;
            break;
        case 'V':
            px = 1;
            py = 11;
            break;
        case 'W':
            px = 2;
            py = 11;
            break;
        case 'X':
            px = 3;
            py = 11;
            break;
        case 'Y':
            px = 0;
            py = 12;
            break;
        case 'Z':
            px = 1;
            py = 12;
            break;
        case '[':
            px = 2;
            py = 12;
            break;
        case ']':
            px = 0;
            py = 13;
            break;
        case 'a':
            px = 1;
            py = 13;
            break;
        case 'b':
            px = 2;
            py = 13;
            break;
        case 'c':
            px = 3;
            py = 13;
            break;
        case 'd':
            px = 0;
            py = 14;
            break;
        case 'e':
            px = 1;
            py = 14;
            break;
        case 'f':
            px = 2;
            py = 14;
            break;
        case 'g':
            px = 3;
            py = 14;
            break;
        case 'h':
            px = 0;
            py = 15;
            break;
        case 'i':
            px = 1;
            py = 15;
            break;
        case 'j':
            px = 2;
            py = 15;
            break;
        case 'k':
            px = 3;
            py = 15;
            break;
        case 'l':
            px = 0;
            py = 16;
            break;
        case 'm':
            px = 1;
            py = 16;
            break;
        case 'n':
            px = 2;
            py = 16;
            break;
        case 'o':
            px = 3;
            py = 16;
            break;
        case 'p':
            px = 0;
            py = 17;
            break;
        case 'q':
            px = 1;
            py = 17;
            break;
        case 'r':
            px = 2;
            py = 17;
            break;
        case 's':
            px = 3;
            py = 17;
            break;
        case 't':
            px = 0;
            py = 18;
            break;
        case 'u':
            px = 1;
            py = 18;
            break;
        case 'v':
            px = 2;
            py = 18;
            break;
        case 'w':
            px = 3;
            py = 18;
            break;
        case 'x':
            px = 0;
            py = 19;
            break;
        case 'y':
            px = 1;
            py = 19;
            break;
        case 'z':
            px = 2;
            py = 19;
            break;
        case '<':
            px = 2;
            py = 20;
            break;
        case '>':
            px = 3;
            py = 20;
            break;
        case '^':
            px = 0;
            py = 21;
            break;
        case '~':
            px = 1;
            py = 21;
            break;
        case '%':
            px = 2;
            py = 21;
            break;
        case '#':
            px = 3;
            py = 21;
            break;
        case '$':
            px = 0;
            py = 22;
            break;
        case '*':
            px = 1;
            py = 22;
            break;
        case '@':
            px = 2;
            py = 22;
            break;
        case '|':
            px = 3;
            py = 22;
            break;
        case '{':
            px = 0;
            py = 23;
            break;
        case '}':
            px = 2;
            py = 23;
            break;
        default:
            px = 0;
            py = 26;
            break;
    }

    *PX = px;
    *PY = py;
}

static bool drawPlateTextEE(char* TheText, int32 nNumLetters, rw::Raster* pCharsetRaster, uint16* pPalette1555, rw::Raster* pPlateRaster)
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

    for (int32 LETTER = 0; LETTER < nNumLetters; LETTER++)
    {
        int32 PX = 1, PY = 1;
        getCharPXPY(TheText[LETTER], &PX, &PY);

        // gl3's locked rows run bottom up, so rows are found with RasterLockedRow and walked downwards
        uint8* Src = RasterLockedRow(pCharsetRaster, pCharset, PY * ROADSIGN_CHAR_HEIGHT) + PX * ROADSIGN_CHAR_BYTES;
        uint8* Dst = RasterLockedRow(pPlateRaster, pDestRaster, 0) + LETTER * ROADSIGN_CHAR_BYTES;

        for (int32 j = 0; j < ROADSIGN_CHAR_HEIGHT; j++)
        {
            uint64* _src64 = (uint64*)Src;
            uint64* _dst64 = (uint64*)Dst;

            *_dst64++ = *_src64++;
            *_dst64++ = *_src64++;
            *_dst64++ = *_src64++;
            *_dst64++ = *_src64++;

            Src -= srcStride;
            Dst -= dstStride;
        }
    }

    pPlateRaster->unlock(0);

    return TRUE;
}

rw::Texture* CCustomRoadsignMgr::CreateRoadsignTexture(char* PlateText, int32 numLettersInLine)
{
    rw::Raster* plateRaster;
    const uint32 BPP = 32;
    const uint32 flags = rw::Raster::TEXTURE | rw::Raster::C8888;

    plateRaster = rw::Raster::create(numLettersInLine * ROADSIGN_CHAR_WIDTH, ROADSIGN_CHAR_HEIGHT, BPP, flags);
    if (!plateRaster)
        return NULL;

    rw::Raster* pCharsetRaster = pCharsetTex->raster;
    if (!pCharsetRaster)
    {
        plateRaster->destroy();
        return NULL;
    }

    if (!drawPlateTextEE(PlateText, numLettersInLine, pCharsetRaster, NULL, plateRaster))
    {
        plateRaster->destroy();
        return NULL;
    }

    rw::Texture* pTex = rw::Texture::create(plateRaster);
    if (!pTex)
    {
        plateRaster->destroy();
        return NULL;
    }

    char textName[11] = {0};
    strncpy(textName, PlateText, 10);

    strncpy(pTex->name, textName, sizeof(pTex->name));
    pTex->setFilter(rw::Texture::LINEAR);

    return pTex;
}
