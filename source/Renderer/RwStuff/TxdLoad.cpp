#include "../../Core/_types.h"
#include "RenderEnv.h"

typedef struct _rwStreamTexDictionary rwStreamTexDictionary;

struct _rwStreamTexDictionary
{
    uint16 numTextures; // 0x0
    uint16 deviceId;    // 0x2
};

// whether anisotropic filtering is supported
bool anisotropySupported = false;

static int32 numberTextures = -1;
static int32 streamPosition;

rw::Texture* destroyTexture(rw::Texture* pTexture, void* data)
{
    pTexture->destroy();

    return NULL;
}

rw::Texture* RwTextureGtaStreamRead(rw::Stream* stream)
{
    uint32 size, version;
    rw::Texture* pTexture;

    if (!rw::findChunk(stream, rw::ID_TEXTURENATIVE, &size, &version))
    {
        return NULL;
    }

    pTexture = rw::Texture::streamReadNative(stream);
    if (!pTexture)
    {
        return NULL;
    }
    // the pc txds hold d3d rasters, which librw's gl3 can't draw, so they're converted as they load
    pTexture->raster = rw::Raster::convertTexToCurrentPlatform(pTexture->raster);

    uint32 texFilterMode = pTexture->getFilter();

    if (texFilterMode == rw::Texture::NEAREST)
    {
        pTexture->setFilter(rw::Texture::LINEAR);
    }
    else if (texFilterMode == rw::Texture::MIPNEAREST)
    {
        pTexture->setFilter(rw::Texture::MIPLINEAR);
    }

    if (anisotropySupported)
    {
        if (pTexture->getMaxAnisotropy() >= 1 && g_renderSettings.bHighQuality)
        {
            pTexture->setMaxAnisotropy(rw::getMaxSupportedMaxAnisotropy());
        }
    }

    return pTexture;
}

rw::TexDictionary* RwTexDictionaryGtaStreamRead(rw::Stream* pStream)
{
    uint32 size, version;
    rwStreamTexDictionary binTexDict;
    rw::TexDictionary* texDict;

    if (!rw::findChunk(pStream, rw::ID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (pStream->read8(&binTexDict, size) != size)
    {
        return NULL;
    }

    texDict = rw::TexDictionary::create();
    if (!texDict)
    {
        return NULL;
    }

    while (binTexDict.numTextures--)
    {
        rw::Texture* pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            FORLIST(lnk, texDict->textures) if (!destroyTexture(rw::Texture::fromDict(lnk), NULL)) break;
            texDict->destroy();
            return NULL;
        }

        // rw's RwTexDictionaryAddTexture adds at the head (librw's add appends)
        texDict->addFront(pTexture);
    }

    return texDict;
}

rw::TexDictionary* RwTexDictionaryGtaStreamRead1(rw::Stream* pStream)
{
    uint32 size, version;
    rwStreamTexDictionary binTexDict;
    rw::TexDictionary* texDict;

    numberTextures = 0;

    if (!rw::findChunk(pStream, rw::ID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (pStream->read8(&binTexDict, size) != size)
    {
        return NULL;
    }

    texDict = rw::TexDictionary::create();
    if (!texDict)
    {
        return NULL;
    }

    numberTextures = binTexDict.numTextures / 2;

    while (binTexDict.numTextures > numberTextures)
    {
        rw::Texture* pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            FORLIST(lnk, texDict->textures) if (!destroyTexture(rw::Texture::fromDict(lnk), NULL)) break;
            texDict->destroy();
            return NULL;
        }

        texDict->addFront(pTexture);
        binTexDict.numTextures--;
    }

    numberTextures = binTexDict.numTextures;
    streamPosition = pStream->tell();

    return texDict;
}

rw::TexDictionary* RwTexDictionaryGtaStreamRead2(rw::Stream* pStream, rw::TexDictionary* texDict)
{
    pStream->seek(streamPosition - pStream->tell());

    while (numberTextures--)
    {
        rw::Texture* pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            FORLIST(lnk, texDict->textures) if (!destroyTexture(rw::Texture::fromDict(lnk), NULL)) break;
            texDict->destroy();
            return NULL;
        }

        texDict->addFront(pTexture);
    }

    return texDict;
}
