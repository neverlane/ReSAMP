// small helpers for what librw lacks next to the rw 3.x sdk. Included from base.h, after rw.h
#pragma once

#include "../../Core/FileMgr.h"
#include "../../Core/Maths/RwMaths.h"
#include "../../Core/_types.h"

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

// rw's RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, path): NULL (and a line in the log) when the file can't be opened
inline rw::Stream* StreamOpenFileRead(const char* path)
{
    rw::StreamFile* pStream = new rw::StreamFile;
    if (!pStream->open(path, "rb"))
    {
        CFileMgr::LogOpenError(path);
        delete pStream;
        return NULL;
    }
    return pStream;
}

inline void StreamClose(rw::Stream* pStream)
{
    // ~Stream only reaches the base close, the file has to be closed here
    if (pStream)
        pStream->close();
    delete pStream;
}

inline void FrameOrthoNormalize(rw::Frame* pFrame)
{
    MatrixOrthoNormalize(&pFrame->matrix, &pFrame->matrix);
    pFrame->updateObjects();
}

// a colour packed the way librw's FOGCOLOR render state takes it (rw 3.x's RWRGBALONG packs argb)
inline uint32 RWRGBALONG(uint8 r, uint8 g, uint8 b, uint8 a)
{
    return (uint32)r | ((uint32)g << 8) | ((uint32)b << 16) | ((uint32)a << 24);
}

// a 32-bit (C8888) copy of a raster, for the game's code that edits pixels at 4 bytes each: the pc txds' rasters
// can come out of the conversion compressed, palettized or 24-bit
inline rw::Raster* RasterCopyAs8888(rw::Raster* pSrc)
{
    rw::Image* pImage = pSrc->toImage();
    pImage->unpalettize();
    pImage->convertTo32();
    rw::Raster* pDest = rw::Raster::create(pImage->width, pImage->height, 32, rw::Raster::C8888 | rw::Raster::TEXTURE);
    pDest->setFromImage(pImage);
    pImage->destroy();
    return pDest;
}

inline rw::Texture* TextureCopyAs8888(rw::Texture* pSrc)
{
    rw::Texture* pDest = rw::Texture::create(RasterCopyAs8888(pSrc->raster));
    pDest->setFilter(rw::Texture::LINEAR);
    return pDest;
}

inline void TextureMake8888(rw::Texture* pTexture)
{
    rw::Raster* pRaster = pTexture->raster;
    pTexture->raster = RasterCopyAs8888(pRaster);
    pRaster->destroy();
}

// RpGeometryTriangleSetMaterial's index: the material joins the geometry's list the first time it's used
inline rw::uint16 GeometryMaterialIndex(rw::Geometry* pGeometry, rw::Material* pMaterial)
{
    int32 index = pGeometry->matList.findIndex(pMaterial);
    if (index < 0)
        index = pGeometry->matList.appendMaterial(pMaterial);
    return (rw::uint16)index;
}

// rw's locked pixels run top down, librw's rasters bottom up (it samples 1 - v): the locked row of image row y
inline uint8* RasterLockedRow(rw::Raster* pRaster, uint8* pPixels, int32 y)
{
    return pPixels + (pRaster->height - 1 - y) * pRaster->stride;
}
