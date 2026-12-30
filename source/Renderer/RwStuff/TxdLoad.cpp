#include "TxdLoad.h"

#include "../../Core/_types.h"
#include "RenderEnv.h"

// zstd's own, its dll doesn't export it
#define XXH_INLINE_ALL
#include <common/xxhash.h>
#include <mutex>
#include <unordered_map>

#define rwID_SHAREDRASTERPLUGIN 0x0253F203

typedef struct _rwStreamTexDictionary rwStreamTexDictionary;

struct _rwStreamTexDictionary
{
    uint16 numTextures;
    uint16 deviceId;
};

bool anisotropySupported = false;

// the rasters of the loaded txds by their files' pixels: many txds have the same texture, it's in memory once
static std::unordered_map<uint64, rw::Raster*> s_sharedRasters;
// the streaming's thread shares them while the game destroys them
static std::mutex s_sharedLock;
static int32 s_sharedRasterOffset = -1;

// a raster's key in s_sharedRasters, 0 if it isn't there
static uint64& GetSharedRasterKey(void* pRaster)
{
    return *(uint64*)((uint8*)pRaster + s_sharedRasterOffset);
}

static void* SharedRasterConstructor(void* pRaster, int32 offset, int32 size)
{
    *(uint64*)((uint8*)pRaster + offset) = 0;
    return pRaster;
}

static void* SharedRasterDestructor(void* pRaster, int32 offset, int32 size)
{
    if (uint64 key = GetSharedRasterKey(pRaster))
    {
        std::lock_guard<std::mutex> lock(s_sharedLock);
        // another may have its place by now
        auto it = s_sharedRasters.find(key);
        if (it != s_sharedRasters.end() && it->second == pRaster)
            s_sharedRasters.erase(it);
    }
    return pRaster;
}

static void* SharedRasterCopyConstructor(void* pDest, void* pSrc, int32 offset, int32 size)
{
    return SharedRasterConstructor(pDest, offset, size);
}

bool SharedRasterPluginAttach()
{
    s_sharedRasterOffset = rw::Raster::registerPlugin(sizeof(uint64), rwID_SHAREDRASTERPLUGIN, SharedRasterConstructor, SharedRasterDestructor, SharedRasterCopyConstructor);
    return s_sharedRasterOffset != -1;
}

// a texture as the file describes it, the same from either reader
struct SRasterDesc
{
    uint32 platform;
    uint32 format;
    uint32 type;
    uint32 width;
    uint32 height;
    uint32 d3dFormat;
    uint32 numLevels;
    uint32 hasAlpha;
    // the renderer keeps the last sampler with the raster
    uint32 filterAddressing;
};

// what the file has: the format, the sizes and the pixels of every level. 0 if it can't be read
static uint64 HashRaster(rw::Texture* pTexture)
{
    rw::Raster* pRaster = pTexture->raster;
    if (pRaster->platform != rw::PLATFORM_D3D8 && pRaster->platform != rw::PLATFORM_D3D9)
        return 0;

    const rw::d3d::D3dRaster* pD3dRaster = GETD3DRASTEREXT(pRaster);
    const int32 numLevels = pRaster->getNumLevels();
    const SRasterDesc desc = {(uint32)pRaster->platform, (uint32)pRaster->format, (uint32)pRaster->type,        (uint32)pRaster->width,    (uint32)pRaster->height,
                              pD3dRaster->format,        (uint32)numLevels,       (uint32)pD3dRaster->hasAlpha, pTexture->filterAddressing};
    uint64 hash = XXH64(&desc, sizeof(desc), 0);

    if (pRaster->format & (rw::Raster::PAL4 | rw::Raster::PAL8))
        hash = XXH64(pD3dRaster->palette, 4 * (pRaster->format & rw::Raster::PAL4 ? 32 : 256), hash);

    for (int32 i = 0; i < numLevels; i++)
    {
        const uint8* pPixels = pRaster->lock(i, rw::Raster::LOCKREAD);
        if (!pPixels)
            return 0;
        hash = XXH64(pPixels, rw::d3d::getLevelSize(pRaster, i), hash);
        pRaster->unlock(i);
    }
    return hash;
}

static bool ShareRaster(rw::Texture* pTexture, uint64 key)
{
    std::lock_guard<std::mutex> lock(s_sharedLock);
    auto it = s_sharedRasters.find(key);
    if (it == s_sharedRasters.end())
        return false;
    // one with none left is on its way out
    int32 numRefs = it->second->refCount;
    while (numRefs > 0 && !it->second->refCount.compare_exchange_weak(numRefs, numRefs + 1))
        ;
    if (numRefs <= 0)
        return false;
    pTexture->raster = it->second;
    return true;
}

static void AddSharedRaster(rw::Raster* pRaster, uint64 key)
{
    std::lock_guard<std::mutex> lock(s_sharedLock);
    GetSharedRasterKey(pRaster) = key;
    s_sharedRasters[key] = pRaster;
}

// no texel has alpha under half, as librw's dxtSolidAlpha
static bool IsDxtAlphaSolid(int32 dxt, const uint8* pBlocks, int32 numBlocks)
{
    for (int32 i = 0; i < numBlocks; i++)
    {
        const uint8* pBlock = pBlocks + i * (dxt == 1 ? 8 : 16);
        if (dxt == 1)
        {
            // index 3 is transparent when the colours are in this order
            if ((pBlock[0] | pBlock[1] << 8) > (pBlock[2] | pBlock[3] << 8))
                continue;
            for (int32 j = 0; j < 16; j++)
            {
                if ((pBlock[4 + j / 4] >> j % 4 * 2 & 3) == 3)
                    return false;
            }
        }
        else if (dxt == 3)
        {
            for (int32 j = 0; j < 8; j++)
            {
                if ((pBlock[j] & 0x88) != 0x88)
                    return false;
            }
        }
        else
        {
            const uint32 a0 = pBlock[0], a1 = pBlock[1];
            uint32 alphas[8] = {a0, a1, 0, 0, 0, 0, 0, 255};
            const uint32 steps = a0 > a1 ? 7 : 5;
            for (uint32 j = 1; j < steps; j++)
                alphas[j + 1] = ((steps - j) * a0 + j * a1) / steps;
            uint64 indices = 0;
            for (int32 j = 0; j < 6; j++)
                indices |= (uint64)pBlock[2 + j] << j * 8;
            for (int32 j = 0; j < 16; j++)
            {
                if (alphas[indices >> j * 3 & 7] < 128)
                    return false;
            }
        }
    }
    return true;
}

// the and of all a8r8g8b8 pixels
static uint32 AndPixels(const uint8* pPixels, uint32 numPixels)
{
    uint32 result = 0xFFFFFFFF;
    uint32 block[256];
    for (uint32 i = 0; i < numPixels; i += 256)
    {
        const uint32 num = MIN(256u, numPixels - i);
        memcpy(block, pPixels + i * 4, num * 4);
        for (uint32 j = 0; j < num; j++)
            result &= block[j];
    }
    return result;
}

// a8r8g8b8 to rgba, or-ed with alphaMask. the last row first, as librw has them
static void CopyPixelsFlipped(uint8* pDst, uint32 dstStride, const uint8* pSrc, uint32 width, uint32 height, uint32 alphaMask)
{
    uint32 block[256];
    for (uint32 y = 0; y < height; y++)
    {
        const uint8* pSrcRow = pSrc + (size_t)(height - 1 - y) * width * 4;
        uint8* pDstRow = pDst + (size_t)y * dstStride;
        for (uint32 x = 0; x < width; x += 256)
        {
            const uint32 num = MIN(256u, width - x);
            memcpy(block, pSrcRow + x * 4, num * 4);
            for (uint32 j = 0; j < num; j++)
                block[j] = (block[j] & 0xFF00FF00) | (block[j] >> 16 & 0xFF) | (block[j] & 0xFF) << 16 | alphaMask;
            memcpy(pDstRow + x * 4, block, num * 4);
        }
    }
}

struct SNativeTexture
{
    uint32 platform;
    uint32 filterAddressing;
    char name[32];
    char mask[32];
    uint32 format;
    uint32 d3dFormat;            // has alpha with d3d8
    uint16 width;
    uint16 height;
    uint8 depth;
    uint8 numLevels;
    uint8 type;
    uint8 flags;            // the dxt compression with d3d8
};
VALIDATE_SIZE(SNativeTexture, 0x58);

// the pixels go from the file's data right into the memory the gpu copies them from. librw's way makes a d3d raster
// first and takes uncompressed ones through an image pixel by pixel.
// only the formats the game's files have, NULL with the stream where it was for the rest
static rw::Texture* ReadTextureFromMemory(rw::Stream* pStream)
{
    using rw::Raster;

    rw::StreamMemory* pMemory = dynamic_cast<rw::StreamMemory*>(pStream);
    if (!pMemory || rw::platform != rw::PLATFORM_VULKAN)
        return NULL;

    const uint32 start = pMemory->tell();
    SNativeTexture header;
    if (!rw::findChunk(pStream, rw::ID_STRUCT, NULL, NULL) || pMemory->eof() || pStream->read8(&header, sizeof(header)) != sizeof(header) || pMemory->eof())
    {
        pStream->seek(start, 0);
        return NULL;
    }

    const bool bD3d9 = header.platform == rw::PLATFORM_D3D9;
    int32 dxt = 0;
    if (bD3d9 && header.flags & 8)
        dxt = header.d3dFormat == rw::d3d::D3DFMT_DXT1 ? 1 : header.d3dFormat == rw::d3d::D3DFMT_DXT3 ? 3 : header.d3dFormat == rw::d3d::D3DFMT_DXT5 ? 5 : -1;
    else if (!bD3d9)
        dxt = header.flags;

    const uint32 format = header.format | header.type;
    const uint32 pixelFormat = format & 0xF00;
    const bool bMipmaps = (format & Raster::MIPMAP) != 0;
    const uint32 numLevels = bMipmaps ? header.numLevels : 1;
    const uint8* apLevels[16];
    uint32 aSizes[16];
    uint32 position = pMemory->tell();

    bool bCanRead = (bD3d9 || header.platform == rw::PLATFORM_D3D8) && header.width && header.height && header.numLevels && numLevels <= 16 && (format & 0xFF) == Raster::TEXTURE &&
                    !(format & (Raster::AUTOMIPMAP | Raster::PAL4 | Raster::PAL8)) && !(bD3d9 && header.flags & 2);
    if (dxt)
        bCanRead = bCanRead && (dxt == 1 || dxt == 3 || dxt == 5) && rw::vk::vkCaps.dxtSupported;
    else
        bCanRead = bCanRead && (pixelFormat == Raster::C8888 || pixelFormat == Raster::C888) && !bMipmaps;
    if (bCanRead)
    {
        uint32 width = header.width, height = header.height;
        for (uint32 i = 0; i < header.numLevels && bCanRead; i++)
        {
            uint32 size;
            if (pMemory->length - position < sizeof(size))
            {
                bCanRead = false;
                break;
            }
            memcpy(&size, pMemory->data + position, sizeof(size));
            position += sizeof(size);
            if (i < numLevels)
            {
                apLevels[i] = pMemory->data + position;
                aSizes[i] = dxt ? (width + 3) / 4 * ((height + 3) / 4) * (dxt == 1 ? 8 : 16) : width * height * 4;
                bCanRead = size == aSizes[i];
                // many files have no data for the levels under 4 pixels: the last one's blocks stand in for them,
                // librw leaves whatever was in the memory
                if (size == 0 && i > 0 && dxt)
                {
                    apLevels[i] = apLevels[i - 1];
                    bCanRead = true;
                }
                width = MAX(width / 2, 1u);
                height = MAX(height / 2, 1u);
            }
            bCanRead = bCanRead && size <= pMemory->length - position;
            position += size;
        }
    }

    rw::Texture* pTexture = bCanRead ? rw::Texture::create(NULL) : NULL;
    if (!pTexture)
    {
        pStream->seek(start, 0);
        return NULL;
    }
    pTexture->filterAddressing = header.filterAddressing;
    memcpy(pTexture->name, header.name, sizeof(header.name));
    memcpy(pTexture->mask, header.mask, sizeof(header.mask));

    SRasterDesc desc = {header.platform, format & 0xFF00, header.type, header.width, header.height, 0, numLevels, 0, header.filterAddressing};
    if (dxt)
    {
        desc.d3dFormat = dxt == 1 ? rw::d3d::D3DFMT_DXT1 : dxt == 3 ? rw::d3d::D3DFMT_DXT3 : rw::d3d::D3DFMT_DXT5;
        desc.hasAlpha = bD3d9 ? header.flags & 1 : header.d3dFormat != 0;
    }
    else
    {
        desc.d3dFormat = pixelFormat == Raster::C8888 ? rw::d3d::D3DFMT_A8R8G8B8 : rw::d3d::D3DFMT_X8R8G8B8;
        desc.hasAlpha = pixelFormat == Raster::C8888;
    }
    uint64 key = XXH64(&desc, sizeof(desc), 0);
    for (uint32 i = 0; i < numLevels; i++)
        key = XXH64(apLevels[i], aSizes[i], key);

    if (key && ShareRaster(pTexture, key))
    {
        pStream->seek(position, 0);
        return pTexture;
    }

    Raster* pRaster;
    if (dxt)
    {
        pRaster = Raster::create(header.width, header.height, 16, (format & 0xFF00) | Raster::TEXTURE | Raster::DONTALLOCATE);
        if (pRaster)
        {
            rw::vk::allocateDXT(pRaster, dxt, numLevels, desc.hasAlpha);
            if (desc.hasAlpha)
                rw::vk::setSolidAlpha(pRaster, IsDxtAlphaSolid(dxt, apLevels[0], aSizes[0] / (dxt == 1 ? 8 : 16)));
        }
    }
    else
    {
        // one that's opaque everywhere is drawn as opaque
        const uint32 allPixels = desc.hasAlpha ? AndPixels(apLevels[0], header.width * header.height) : 0;
        const bool bAlpha = desc.hasAlpha && allPixels >> 24 != 0xFF;
        pRaster = Raster::create(header.width, header.height, bAlpha ? 32 : 24, (bAlpha ? Raster::C8888 : Raster::C888) | Raster::TEXTURE);
        if (pRaster)
            rw::vk::setSolidAlpha(pRaster, bAlpha && allPixels >> 31);
    }

    for (uint32 i = 0; pRaster && i < numLevels; i++)
    {
        // the lock gives the raster this level's size
        uint8* pPixels = pRaster->lock(i, Raster::LOCKWRITE | Raster::LOCKNOFETCH);
        if (dxt)
            rw::flipDXT(dxt, pPixels, (uint8*)apLevels[i], pRaster->width, pRaster->height);
        else
            CopyPixelsFlipped(pPixels, pRaster->stride, apLevels[i], pRaster->width, pRaster->height, desc.hasAlpha ? 0 : 0xFF000000);
        pRaster->unlock(i);
    }

    if (!pRaster)
    {
        pTexture->destroy();
        pStream->seek(start, 0);
        return NULL;
    }

    pTexture->raster = pRaster;
    if (key)
        AddSharedRaster(pRaster, key);
    pStream->seek(position, 0);
    return pTexture;
}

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

    pTexture = ReadTextureFromMemory(stream);
    if (!pTexture)
    {
        pTexture = rw::Texture::streamReadNative(stream);
        if (!pTexture)
        {
            return NULL;
        }
        const uint64 key = HashRaster(pTexture);
        rw::Raster* pRaster = pTexture->raster;
        if (key && ShareRaster(pTexture, key))
        {
            pRaster->destroy();
        }
        else
        {
            // the pc txds hold d3d rasters, which vulkan can't draw, so they're converted as they load
            pTexture->raster = rw::Raster::convertTexToCurrentPlatform(pRaster);
            if (key && pTexture->raster->platform == rw::platform)
                AddSharedRaster(pTexture->raster, key);
        }
    }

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

// the size is the file's: a damaged txd's may be any, only the header's own is read
static bool ReadTexDictionaryHeader(rw::Stream* pStream, rwStreamTexDictionary& header, uint32 size)
{
    if (size < sizeof(header) || pStream->read8(&header, sizeof(header)) != sizeof(header))
        return false;
    if (size > sizeof(header))
        pStream->seek(size - sizeof(header));
    return true;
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

    if (!ReadTexDictionaryHeader(pStream, binTexDict, size))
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
