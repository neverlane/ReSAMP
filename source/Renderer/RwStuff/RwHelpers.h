// small helpers for what librw lacks next to the rw 3.x sdk. Included from stdafx.h, after rw.h
#pragma once

#include "../../Core/FileMgr.h"
#include "../../Core/_types.h"

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

// rw's RwV3dNormalize: normalises in into out and returns the old length, leaving out zero for a zero vector
inline float V3dNormalize(rw::V3d* out, const rw::V3d* in)
{
    const float length = sqrtf(in->x * in->x + in->y * in->y + in->z * in->z);
    if (length > 0.0f)
    {
        const float recip = 1.0f / length;
        out->x = in->x * recip;
        out->y = in->y * recip;
        out->z = in->z * recip;
    }
    else
    {
        out->x = out->y = out->z = 0.0f;
    }
    return length;
}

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

// rw's RwStreamClose for a stream from StreamOpenFileRead
inline void StreamClose(rw::Stream* pStream)
{
    // ~Stream only reaches the base close, the file has to be closed here
    if (pStream)
        pStream->close();
    delete pStream;
}

// rw's _rwInvSqrt: zero stays zero
inline float InvSqrtOrZero(float length2)
{
    return length2 != 0.0f ? 1.0f / sqrtf(length2) : 0.0f;
}

// rw's RwMatrixOrthoNormalize: the axes are made unit length, the most square pair of them keeps its first axis,
// the third axis is crossed from that pair and the pair's second from the third and the first
inline rw::Matrix* MatrixOrthoNormalize(rw::Matrix* pDst, const rw::Matrix* pSrc)
{
    rw::V3d right = pSrc->right;
    rw::V3d up = pSrc->up;
    rw::V3d at = pSrc->at;
    const rw::V3d pos = pSrc->pos;
    const float recipRight = InvSqrtOrZero(rw::dot(right, right));
    right = rw::scale(right, recipRight);
    const float recipUp = InvSqrtOrZero(rw::dot(up, up));
    up = rw::scale(up, recipUp);
    const float recipAt = InvSqrtOrZero(rw::dot(at, at));
    at = rw::scale(at, recipAt);

    rw::V3d *pU, *pV, *pW;
    if (!(recipRight > 0.0f))
    {
        pU = &up, pV = &at, pW = &right;
    }
    else if (!(recipUp > 0.0f))
    {
        pU = &at, pV = &right, pW = &up;
    }
    else if (!(recipAt > 0.0f))
    {
        pU = &right, pV = &up, pW = &at;
    }
    else
    {
        // |up . at|, |right . at| and |right . up|
        const float upAt = fabsf(rw::dot(up, at));
        const float rightAt = fabsf(rw::dot(right, at));
        const float rightUp = fabsf(rw::dot(right, up));
        if (upAt < rightAt)
        {
            if (upAt < rightUp)
                pU = &up, pV = &at, pW = &right;
            else
                pU = &right, pV = &up, pW = &at;
        }
        else
        {
            if (rightAt < rightUp)
                pU = &at, pV = &right, pW = &up;
            else
                pU = &right, pV = &up, pW = &at;
        }
    }

    *pW = rw::cross(*pU, *pV);
    *pW = rw::scale(*pW, InvSqrtOrZero(rw::dot(*pW, *pW)));
    *pV = rw::cross(*pW, *pU);
    *pV = rw::scale(*pV, InvSqrtOrZero(rw::dot(*pV, *pV)));

    pDst->right = right;
    pDst->up = up;
    pDst->at = at;
    pDst->pos = pos;
    pDst->flags = (pDst->flags & ~(rw::Matrix::TYPEMASK | rw::Matrix::IDENTITY)) | rw::Matrix::TYPEORTHONORMAL;
    return pDst;
}

// rw's RwFrameOrthoNormalize
inline void FrameOrthoNormalize(rw::Frame* pFrame)
{
    MatrixOrthoNormalize(&pFrame->matrix, &pFrame->matrix);
    pFrame->updateObjects();
}

// rw's RtQuatQueryRotate: the unit axis and the angle (degrees) of a quaternion's rotation. as rw's, a half angle
// over 90 degrees gives the negated axis and 360 less the angle, so the angle stays within 180
inline void QuatQueryRotate(const rw::Quat* pQuat, rw::V3d* pAxis, float* pAngle)
{
    const float s = sqrtf(pQuat->x * pQuat->x + pQuat->y * pQuat->y + pQuat->z * pQuat->z);
    const float factor = (s > 0.0f) ? 1.0f / s : 0.0f;
    const float radians = atan2f(s, pQuat->w);
    if (radians > (float)M_PI / 2.0f)
    {
        pAxis->x = pQuat->x * -factor;
        pAxis->y = pQuat->y * -factor;
        pAxis->z = pQuat->z * -factor;
        *pAngle = ((float)M_PI - radians) * (360.0f / (float)M_PI);
    }
    else
    {
        pAxis->x = pQuat->x * factor;
        pAxis->y = pQuat->y * factor;
        pAxis->z = pQuat->z * factor;
        *pAngle = radians * (360.0f / (float)M_PI);
    }
}

// rw's RtQuatRotate: the angle is in degrees (librw's Quat::rotate takes radians), a zero axis gives a zero vector
// part as rw's RwV3dNormalize. preconcat is quat * rot, postconcat rot * quat, as rw's and librw's
inline rw::Quat* QuatRotate(rw::Quat* pQuat, const rw::V3d* pAxis, float angle, rw::CombineOp op)
{
    const float halfAngle = angle * ((float)M_PI / 360.0f);
    const float s = sinf(halfAngle);
    rw::V3d axis;
    V3dNormalize(&axis, pAxis);
    const rw::Quat rot = rw::makeQuat(cosf(halfAngle), axis.x * s, axis.y * s, axis.z * s);
    switch (op)
    {
        case rw::COMBINEREPLACE:
            *pQuat = rot;
            break;
        case rw::COMBINEPRECONCAT:
            *pQuat = rw::mult(*pQuat, rot);
            break;
        case rw::COMBINEPOSTCONCAT:
            *pQuat = rw::mult(rot, *pQuat);
            break;
    }
    return pQuat;
}

// a colour packed the way librw's FOGCOLOR render state takes it (rw 3.x's RWRGBALONG packs argb)
inline uint32 RWRGBALONG(uint8 r, uint8 g, uint8 b, uint8 a)
{
    return (uint32)r | ((uint32)g << 8) | ((uint32)b << 16) | ((uint32)a << 24);
}

// a 32-bit (C8888) copy of a raster, for the game's code that edits pixels at 4 bytes each: the pc txds' rasters
// can come out of the gl3 conversion compressed, palettized or 24-bit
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

// replaces a texture's raster with its 32-bit copy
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

// rw's RtQuatConvertToMatrix: scales by 2 / |q|^2, so a quaternion that isn't unit length still gives a rotation
// (librw's Matrix::makeRotation is rw's RtQuatUnitConvertToMatrix)
inline rw::Matrix* QuatConvertToMatrix(const rw::Quat* pQuat, rw::Matrix* pMatrix)
{
    const float rS = 2.0f / (pQuat->x * pQuat->x + pQuat->y * pQuat->y + pQuat->z * pQuat->z + pQuat->w * pQuat->w);
    const rw::V3d imag = {pQuat->x, pQuat->y, pQuat->z};
    const rw::V3d rV = rw::scale(imag, rS);
    const rw::V3d rW = rw::scale(rV, pQuat->w);
    const rw::V3d square = {imag.x * rV.x, imag.y * rV.y, imag.z * rV.z};
    const rw::V3d cross = {imag.y * rV.z, imag.z * rV.x, imag.x * rV.y};
    pMatrix->right.x = 1.0f - (square.y + square.z);
    pMatrix->right.y = cross.z + rW.z;
    pMatrix->right.z = cross.y - rW.y;
    pMatrix->up.x = cross.z - rW.z;
    pMatrix->up.y = 1.0f - (square.z + square.x);
    pMatrix->up.z = cross.x + rW.x;
    pMatrix->at.x = cross.y + rW.y;
    pMatrix->at.y = cross.x - rW.x;
    pMatrix->at.z = 1.0f - (square.x + square.y);
    pMatrix->pos.x = pMatrix->pos.y = pMatrix->pos.z = 0.0f;
    pMatrix->flags = rw::Matrix::TYPEORTHONORMAL;
    return pMatrix;
}

// rw's RtQuatSetupSlerpCache and RtQuatSlerp: an obtuse pair negates the end, not the start as librw's slerp does,
// t is clamped to the ends, and a cosine from 0.99999 up is lerped without normalising
inline rw::Quat QuatSlerp(const rw::Quat& from, const rw::Quat& to, float t)
{
    if (t <= 0.0f)
        return from;
    if (t >= 1.0f)
        return to;
    float cosOm = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w;
    rw::Quat raTo = to;
    if (cosOm < 0.0f)
    {
        cosOm = (cosOm < -1.0f) ? 1.0f : -cosOm;
        raTo = rw::makeQuat(-to.w, -to.x, -to.y, -to.z);
    }
    else if (cosOm > 1.0f)
    {
        cosOm = 1.0f;
    }
    float sclFrom = 1.0f - t;
    float sclTo = t;
    if (!(cosOm >= 0.99999f))
    {
        const float omega = acosf(cosOm);
        const float cosecOm = 1.0f / sinf(omega);
        sclFrom = sinf(sclFrom * omega) * cosecOm;
        sclTo = sinf(sclTo * omega) * cosecOm;
    }
    return rw::makeQuat(from.w * sclFrom + raTo.w * sclTo, from.x * sclFrom + raTo.x * sclTo, from.y * sclFrom + raTo.y * sclTo, from.z * sclFrom + raTo.z * sclTo);
}

// rw's locked pixels run top down, librw's gl3 rasters bottom up (it samples 1 - v): the locked row of image row y
inline uint8* RasterLockedRow(rw::Raster* pRaster, uint8* pPixels, int32 y)
{
    return pPixels + (pRaster->height - 1 - y) * pRaster->stride;
}
