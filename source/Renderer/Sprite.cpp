#include "Sprite.h"

#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "Draw.h"
#include "RwStuff/RenderEnv.h"
#include "Sprite2d.h"

bool CSprite::m_bFlushSpriteBufferSwitchZTest;
static int32 nSpriteBufferIndex;
VertexBuffer TempVertexBuffer;
uint16 TempBufferRenderIndexList[TEMPBUFFERINDEXSIZE];
int32 TempBufferIndicesStored;
int32 TempBufferVerticesStored;
static rw::RWDEVICE::Im2DVertex verts[4];
float CSprite::m_f2DNearScreenZ;
float CSprite::m_f2DFarScreenZ;
float CSprite::m_fRecipNearClipPlane;
const CMatrix* CSprite::m_pViewMatrix;

bool CSprite::CalcScreenCoors(const rw::V3d& In, rw::V3d* pResult, float* pScaleX, float* pScaleY, bool ClipFarPlane, bool ClipNearPlane)
{
    float nearClip, farClip;

    nearClip = g_renderEnv.nearClip;
    farClip = g_renderEnv.farClip;

    *pResult = *m_pViewMatrix * *(CVector*)&In;

    if ((!(pResult->z > nearClip + 1.0f) && ClipNearPlane) || (!(pResult->z < farClip) && ClipFarPlane))
        return false;

    float recipZ = 1.0f / pResult->z;

    pResult->x = pResult->x * (recipZ * CDraw::GetScreenWidth());
    pResult->y = pResult->y * (recipZ * CDraw::GetScreenHeight());

    // both scales are written unconditionally, with no aspect correction
    *pScaleX = recipZ * CDraw::GetScreenWidth();
    *pScaleY = recipZ * CDraw::GetScreenHeight();

    *pScaleX *= DEFAULT_FOV / g_renderEnv.fov;
    *pScaleY *= DEFAULT_FOV / g_renderEnv.fov;

    return true;
}

inline void CSprite::CheckSpriteBufferLoad()
{
    // a sprite is a quad (4 vertices, 6 indices): flushed at 384 of them
    if (nSpriteBufferIndex >= MAX_SPRITES_IN_BUFFER)
        FlushSpriteBuffer();
}

void CSprite::FlushSpriteBuffer()
{
    if (nSpriteBufferIndex > 0)
    {
        if (m_bFlushSpriteBufferSwitchZTest)
        {
            rw::SetRenderState(rw::ZTESTENABLE, FALSE);
            rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempVertexBuffer.m_2d, nSpriteBufferIndex * 4, TempBufferRenderIndexList, nSpriteBufferIndex * 6);
            rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        }
        else
        {
            rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempVertexBuffer.m_2d, nSpriteBufferIndex * 4, TempBufferRenderIndexList, nSpriteBufferIndex * 6);
        }

        nSpriteBufferIndex = 0;
    }
}

void CSprite::InitSpriteBuffer()
{
    m_f2DNearScreenZ = rw::im2d::GetNearZ();
    m_f2DFarScreenZ = rw::im2d::GetFarZ();
}

void CSprite::RenderBufferedOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, uint8 R, uint8 G, uint8 B, int16 Intensity16, float RecipZ,
                                         uint8 Alpha)
{
    CSprite::m_bFlushSpriteBufferSwitchZTest = false;

    float x[4], y[4], u[4], v[4];

    x[0] = ScreenX - SizeX;
    x[1] = ScreenX - SizeX;
    x[2] = ScreenX + SizeX;
    x[3] = ScreenX + SizeX;

    y[0] = ScreenY - SizeY;
    y[1] = ScreenY + SizeY;
    y[2] = ScreenY + SizeY;
    y[3] = ScreenY - SizeY;

    u[0] = 0.0f;
    v[0] = 0.0f;
    u[1] = 0.0f;
    v[1] = 1.0f;
    u[2] = 1.0f;
    v[2] = 1.0f;
    u[3] = 1.0f;
    v[3] = 0.0f;

    for (int32 count = 0; count < 4; count++)
    {
        if (x[count] < 0.0f)
        {
            u[count] = x[count] / SizeX * -0.5f;
            x[count] = 0.0f;
        }

        if (x[count] > CDraw::GetScreenWidth())
        {
            const float offset = x[count] - CDraw::GetScreenWidth();
            u[count] = 1.0f - (offset * 0.5f) / SizeX;
            x[count] = CDraw::GetScreenWidth();
        }

        if (y[count] < 0.0f)
        {
            v[count] = y[count] / SizeY * -0.5f;
            y[count] = 0.0f;
        }

        if (y[count] > CDraw::GetScreenHeight())
        {
            const float offset = y[count] - CDraw::GetScreenHeight();
            v[count] = 1.0f - (offset * 0.5f) / SizeY;
            y[count] = CDraw::GetScreenHeight();
        }
    }

    rw::RWDEVICE::Im2DVertex* pVerts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * 4];

    pVerts[0].setScreenX(x[0]);
    pVerts[1].setScreenX(x[1]);
    pVerts[2].setScreenX(x[2]);
    pVerts[3].setScreenX(x[3]);

    pVerts[0].setScreenY(y[0]);
    pVerts[1].setScreenY(y[1]);
    pVerts[2].setScreenY(y[2]);
    pVerts[3].setScreenY(y[3]);

    const float ZBufferVal =
        (m_f2DFarScreenZ - m_f2DNearScreenZ) * (ScreenZ - g_renderEnv.nearClip) * g_renderEnv.farClip / ((g_renderEnv.farClip - g_renderEnv.nearClip) * ScreenZ) + m_f2DNearScreenZ;

    rw::RGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < 4; i++)
    {
        rw::RWDEVICE::Im2DVertex* pv = &pVerts[i];

        pv->setScreenZ(ZBufferVal);
        pv->setRecipCameraZ(RecipZ);
        pv->setColor(col.red, col.green, col.blue, col.alpha);
    }

    pVerts[0].setU(u[0], RecipZ);
    pVerts[0].setV(v[0], RecipZ);
    pVerts[1].setU(u[1], RecipZ);
    pVerts[1].setV(v[1], RecipZ);
    pVerts[2].setU(u[2], RecipZ);
    pVerts[2].setV(v[2], RecipZ);
    pVerts[3].setU(u[3], RecipZ);
    pVerts[3].setV(v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, uint8 R, uint8 G, uint8 B, int16 Intensity16, float RecipZ, uint8 Alpha,
                                 bool FlipU, bool FlipV)
{
    float x[4], y[4], u[4], v[4];

    x[0] = ScreenX - SizeX;
    x[1] = ScreenX - SizeX;
    x[2] = ScreenX + SizeX;
    x[3] = ScreenX + SizeX;

    y[0] = ScreenY - SizeY;
    y[1] = ScreenY + SizeY;
    y[2] = ScreenY + SizeY;
    y[3] = ScreenY - SizeY;

    if (!FlipU)
    {
        u[0] = 0.0f;
        u[1] = 0.0f;
        u[2] = 1.0f;
        u[3] = 1.0f;
    }
    else
    {
        u[0] = 1.0f;
        u[1] = 1.0f;
        u[2] = 0.0f;
        u[3] = 0.0f;
    }

    if (!FlipV)
    {
        v[0] = 0.0f;
        v[1] = 1.0f;
        v[2] = 1.0f;
        v[3] = 0.0f;
    }
    else
    {
        v[0] = 1.0f;
        v[1] = 0.0f;
        v[2] = 0.0f;
        v[3] = 1.0f;
    }

    for (int32 count = 0; count < 4; count++)
    {
        if (x[count] < 0.0f)
        {
            u[count] = x[count] / SizeX * -0.5f;
            x[count] = 0.0f;
        }

        if (x[count] > CDraw::GetScreenWidth())
        {
            const float offset = x[count] - CDraw::GetScreenWidth();
            u[count] = 1.0f - (offset * 0.5f) / SizeX;
            x[count] = CDraw::GetScreenWidth();
        }

        if (y[count] < 0.0f)
        {
            v[count] = y[count] / SizeY * -0.5f;
            y[count] = 0.0f;
        }

        if (y[count] > CDraw::GetScreenHeight())
        {
            const float offset = y[count] - CDraw::GetScreenHeight();
            v[count] = 1.0f - (offset * 0.5f) / SizeY;
            y[count] = CDraw::GetScreenHeight();
        }
    }

    verts[0].setScreenX(x[0]);
    verts[1].setScreenX(x[1]);
    verts[2].setScreenX(x[2]);
    verts[3].setScreenX(x[3]);

    verts[0].setScreenY(y[0]);
    verts[1].setScreenY(y[1]);
    verts[2].setScreenY(y[2]);
    verts[3].setScreenY(y[3]);

    const float ZBufferVal =
        (rw::im2d::GetFarZ() - rw::im2d::GetNearZ()) * (ScreenZ - g_renderEnv.nearClip) * g_renderEnv.farClip / ((g_renderEnv.farClip - g_renderEnv.nearClip) * ScreenZ) +
        rw::im2d::GetNearZ();

    verts[0].setScreenZ(ZBufferVal);
    verts[0].setRecipCameraZ(RecipZ);
    verts[1].setScreenZ(ZBufferVal);
    verts[1].setRecipCameraZ(RecipZ);
    verts[2].setScreenZ(ZBufferVal);
    verts[2].setRecipCameraZ(RecipZ);
    verts[3].setScreenZ(ZBufferVal);
    verts[3].setRecipCameraZ(RecipZ);

    rw::RGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    verts[0].setColor(col.red, col.green, col.blue, col.alpha);
    verts[1].setColor(col.red, col.green, col.blue, col.alpha);
    verts[2].setColor(col.red, col.green, col.blue, col.alpha);
    verts[3].setColor(col.red, col.green, col.blue, col.alpha);

    verts[0].setU(u[0], RecipZ);
    verts[0].setV(v[0], RecipZ);
    verts[1].setU(u[1], RecipZ);
    verts[1].setV(v[1], RecipZ);
    verts[2].setU(u[2], RecipZ);
    verts[2].setV(v[2], RecipZ);
    verts[3].setU(u[3], RecipZ);
    verts[3].setV(v[3], RecipZ);

    rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, verts, 4);
}

void CSprite::RenderBufferedOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, uint8 R, uint8 G, uint8 B, int16 Intensity16,
                                                       float RecipZ, float Rotation, uint8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = false;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    float x[4], y[4], u[4], v[4];

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > CDraw::GetScreenWidth() && x[1] > CDraw::GetScreenWidth() && x[2] > CDraw::GetScreenWidth() && x[3] > CDraw::GetScreenWidth())
        return;
    if (y[0] > CDraw::GetScreenHeight() && y[1] > CDraw::GetScreenHeight() && y[2] > CDraw::GetScreenHeight() && y[3] > CDraw::GetScreenHeight())
        return;

    rw::RWDEVICE::Im2DVertex* pVerts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * 4];

    pVerts[0].setScreenX(x[0]);
    pVerts[1].setScreenX(x[1]);
    pVerts[2].setScreenX(x[2]);
    pVerts[3].setScreenX(x[3]);

    pVerts[0].setScreenY(y[0]);
    pVerts[1].setScreenY(y[1]);
    pVerts[2].setScreenY(y[2]);
    pVerts[3].setScreenY(y[3]);

    const float ZBufferVal =
        (m_f2DFarScreenZ - m_f2DNearScreenZ) * (ScreenZ - g_renderEnv.nearClip) * g_renderEnv.farClip / ((g_renderEnv.farClip - g_renderEnv.nearClip) * ScreenZ) + m_f2DNearScreenZ;

    rw::RGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < 4; i++)
    {
        rw::RWDEVICE::Im2DVertex* pv = &pVerts[i];

        pv->setScreenZ(ZBufferVal);
        pv->setRecipCameraZ(RecipZ);
        pv->setColor(col.red, col.green, col.blue, col.alpha);
    }

    pVerts[0].setU(u[0], RecipZ);
    pVerts[0].setV(v[0], RecipZ);
    pVerts[1].setU(u[1], RecipZ);
    pVerts[1].setV(v[1], RecipZ);
    pVerts[2].setU(u[2], RecipZ);
    pVerts[2].setV(v[2], RecipZ);
    pVerts[3].setU(u[3], RecipZ);
    pVerts[3].setV(v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite_Triangle(float ScreenX1, float ScreenY1, float ScreenX2, float ScreenY2, float ScreenX3, float ScreenY3, float ScreenZ, uint8 R, uint8 G, uint8 B,
                                          int16 Intensity16, float RecipZ, uint8 Alpha)
{
    int32 Multiplier;

    if (ScreenZ < 2.3f)
    {
        if (ScreenZ < 1.3f)
            return;

        Multiplier = (ScreenZ - 1.3f) * 255.0f;
        R = (Multiplier * R) >> 8;
        G = (Multiplier * G) >> 8;
        B = (Multiplier * B) >> 8;
        Intensity16 = (Multiplier * Intensity16) >> 8;
    }

    verts[0].setScreenX(ScreenX1);
    verts[1].setScreenX(ScreenX2);
    verts[2].setScreenX(ScreenX3);

    verts[0].setScreenY(ScreenY1);
    verts[1].setScreenY(ScreenY2);
    verts[2].setScreenY(ScreenY3);

    const float ZBufferVal =
        (rw::im2d::GetFarZ() - rw::im2d::GetNearZ()) * (ScreenZ - g_renderEnv.nearClip) * g_renderEnv.farClip / ((g_renderEnv.farClip - g_renderEnv.nearClip) * ScreenZ) +
        rw::im2d::GetNearZ();

    verts[0].setScreenZ(ZBufferVal);
    verts[0].setRecipCameraZ(RecipZ);
    verts[1].setScreenZ(ZBufferVal);
    verts[1].setRecipCameraZ(RecipZ);
    verts[2].setScreenZ(ZBufferVal);
    verts[2].setRecipCameraZ(RecipZ);

    rw::RGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    verts[0].setColor(col.red, col.green, col.blue, col.alpha);
    verts[1].setColor(col.red, col.green, col.blue, col.alpha);
    verts[2].setColor(col.red, col.green, col.blue, col.alpha);

    rw::im2d::RenderPrimitive(rw::PRIMTYPETRILIST, verts, 3);
}

void CSprite::RenderOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, uint8 R, uint8 G, uint8 B, int16 Intensity16, float RecipZ,
                                               float Rotation, uint8 Alpha)
{
    float x[4], y[4], u[4], v[4];
    float CosRot, SinRot;
    int32 Multiplier;

    if (ScreenZ < 2.3f)
    {
        if (ScreenZ < 1.3f)
            return;

        Multiplier = (ScreenZ - 1.3f) * 255.0f;
        R = R * Multiplier >> 8;
        G = G * Multiplier >> 8;
        B = B * Multiplier >> 8;
        Intensity16 = Intensity16 * Multiplier >> 8;
    }

    SinRot = CMaths::Sin(Rotation);
    CosRot = CMaths::Cos(Rotation);

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > CDraw::GetScreenWidth() && x[1] > CDraw::GetScreenWidth() && x[2] > CDraw::GetScreenWidth() && x[3] > CDraw::GetScreenWidth())
        return;
    if (y[0] > CDraw::GetScreenHeight() && y[1] > CDraw::GetScreenHeight() && y[2] > CDraw::GetScreenHeight() && y[3] > CDraw::GetScreenHeight())
        return;

    verts[0].setScreenX(x[0]);
    verts[1].setScreenX(x[1]);
    verts[2].setScreenX(x[2]);
    verts[3].setScreenX(x[3]);

    verts[0].setScreenY(y[0]);
    verts[1].setScreenY(y[1]);
    verts[2].setScreenY(y[2]);
    verts[3].setScreenY(y[3]);

    const float ZBufferVal =
        (rw::im2d::GetFarZ() - rw::im2d::GetNearZ()) * (ScreenZ - g_renderEnv.nearClip) * g_renderEnv.farClip / ((g_renderEnv.farClip - g_renderEnv.nearClip) * ScreenZ) +
        rw::im2d::GetNearZ();

    verts[0].setScreenZ(ZBufferVal);
    verts[0].setRecipCameraZ(RecipZ);
    verts[1].setScreenZ(ZBufferVal);
    verts[1].setRecipCameraZ(RecipZ);
    verts[2].setScreenZ(ZBufferVal);
    verts[2].setRecipCameraZ(RecipZ);
    verts[3].setScreenZ(ZBufferVal);
    verts[3].setRecipCameraZ(RecipZ);

    rw::RGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    verts[0].setColor(col.red, col.green, col.blue, col.alpha);
    verts[1].setColor(col.red, col.green, col.blue, col.alpha);
    verts[2].setColor(col.red, col.green, col.blue, col.alpha);
    verts[3].setColor(col.red, col.green, col.blue, col.alpha);

    verts[0].setU(u[0], RecipZ);
    verts[0].setV(v[0], RecipZ);
    verts[1].setU(u[1], RecipZ);
    verts[1].setV(v[1], RecipZ);
    verts[2].setU(u[2], RecipZ);
    verts[2].setV(v[2], RecipZ);
    verts[3].setU(u[3], RecipZ);
    verts[3].setV(v[3], RecipZ);

    rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, verts, 4);
}

void CSprite::RenderBufferedOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, uint8 R, uint8 G, uint8 B, int16 Intensity16,
                                                          float RecipZ, float Rotation, uint8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = false;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    float x[4], y[4], u[4], v[4];

    x[0] = ScreenX - CosRot * SizeX - SinRot * SizeY;
    x[1] = ScreenX - CosRot * SizeX + SinRot * SizeY;
    x[2] = ScreenX + CosRot * SizeX + SinRot * SizeY;
    x[3] = ScreenX + CosRot * SizeX - SinRot * SizeY;

    y[0] = ScreenY - CosRot * SizeY + SinRot * SizeX;
    y[1] = ScreenY + CosRot * SizeY + SinRot * SizeX;
    y[2] = ScreenY + CosRot * SizeY - SinRot * SizeX;
    y[3] = ScreenY - CosRot * SizeY - SinRot * SizeX;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > CDraw::GetScreenWidth() && x[1] > CDraw::GetScreenWidth() && x[2] > CDraw::GetScreenWidth() && x[3] > CDraw::GetScreenWidth())
        return;
    if (y[0] > CDraw::GetScreenHeight() && y[1] > CDraw::GetScreenHeight() && y[2] > CDraw::GetScreenHeight() && y[3] > CDraw::GetScreenHeight())
        return;

    rw::RWDEVICE::Im2DVertex* pVerts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * 4];

    pVerts[0].setScreenX(x[0]);
    pVerts[1].setScreenX(x[1]);
    pVerts[2].setScreenX(x[2]);
    pVerts[3].setScreenX(x[3]);

    pVerts[0].setScreenY(y[0]);
    pVerts[1].setScreenY(y[1]);
    pVerts[2].setScreenY(y[2]);
    pVerts[3].setScreenY(y[3]);

    const float ZBufferVal =
        (m_f2DFarScreenZ - m_f2DNearScreenZ) * (ScreenZ - g_renderEnv.nearClip) * g_renderEnv.farClip / ((g_renderEnv.farClip - g_renderEnv.nearClip) * ScreenZ) + m_f2DNearScreenZ;

    rw::RGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < 4; i++)
    {
        rw::RWDEVICE::Im2DVertex* pv = &pVerts[i];

        pv->setScreenZ(ZBufferVal);
        pv->setRecipCameraZ(RecipZ);
        pv->setColor(col.red, col.green, col.blue, col.alpha);
    }

    pVerts[0].setU(u[0], RecipZ);
    pVerts[0].setV(v[0], RecipZ);
    pVerts[1].setU(u[1], RecipZ);
    pVerts[1].setV(v[1], RecipZ);
    pVerts[2].setU(u[2], RecipZ);
    pVerts[2].setV(v[2], RecipZ);
    pVerts[3].setU(u[3], RecipZ);
    pVerts[3].setV(v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderBufferedOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY, const rw::RGBA& rgbaColor, int16 Intensity16, uint8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = true;

    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(&TempVertexBuffer.m_2d[nSpriteBufferIndex * 4], CRect(ScreenX - SizeX, ScreenY - SizeY, ScreenX + SizeX, ScreenY + SizeY), color, color, color, color);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * 6], nSpriteBufferIndex * 4);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::Set4Vertices2D(rw::RWDEVICE::Im2DVertex* maVertices, const CRect& Rectangle, const CRGBA& TopLeftrgba, const CRGBA& TopRightrgba, const CRGBA& BottomLeftrgba,
                             const CRGBA& BottomRightrgba)
{
    const float fScreenZ = m_f2DNearScreenZ;
    const float fRecipCameraZ = m_fRecipNearClipPlane;

    rw::RWDEVICE::Im2DVertex* pv = maVertices;

    pv->setScreenX(Rectangle.left);
    pv->setScreenY(Rectangle.bottom);
    pv->setScreenZ(fScreenZ);
    pv->setRecipCameraZ(fRecipCameraZ);
    pv->setU(0.0f, fRecipCameraZ);
    pv->setV(0.0f, fRecipCameraZ);
    pv->setColor(BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue, BottomLeftrgba.alpha);
    pv = &maVertices[1];

    pv->setScreenX(Rectangle.right);
    pv->setScreenY(Rectangle.bottom);
    pv->setScreenZ(fScreenZ);
    pv->setRecipCameraZ(fRecipCameraZ);
    pv->setU(1.0f, fRecipCameraZ);
    pv->setV(0.0f, fRecipCameraZ);
    pv->setColor(BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue, BottomRightrgba.alpha);
    pv = &maVertices[2];

    pv->setScreenX(Rectangle.right);
    pv->setScreenY(Rectangle.top);
    pv->setScreenZ(fScreenZ);
    pv->setRecipCameraZ(fRecipCameraZ);
    pv->setU(1.0f, fRecipCameraZ);
    pv->setV(1.0f, fRecipCameraZ);
    pv->setColor(TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
    pv = &maVertices[3];

    pv->setScreenX(Rectangle.left);
    pv->setScreenY(Rectangle.top);
    pv->setScreenZ(fScreenZ);
    pv->setRecipCameraZ(fRecipCameraZ);
    pv->setU(0.0f, fRecipCameraZ);
    pv->setV(1.0f, fRecipCameraZ);
    pv->setColor(TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

void CSprite::Set4Vertices2D(rw::RWDEVICE::Im2DVertex* maVertices, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA& TopLeftrgba,
                             const CRGBA& TopRightrgba, const CRGBA& BottomLeftrgba, const CRGBA& BottomRightrgba)
{
    const float fNearScreenZ = m_f2DNearScreenZ;
    const float fRecipCameraZ = m_fRecipNearClipPlane;

    rw::RWDEVICE::Im2DVertex* pv = maVertices;

    pv->setScreenX(x3);
    pv->setScreenY(y3);
    pv->setScreenZ(fNearScreenZ);
    pv->setRecipCameraZ(fRecipCameraZ);
    pv->setU(0.0f, fRecipCameraZ);
    pv->setV(0.0f, fRecipCameraZ);
    pv->setColor(BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue, BottomLeftrgba.alpha);
    pv = &maVertices[1];

    pv->setScreenX(x4);
    pv->setScreenY(y4);
    pv->setScreenZ(fNearScreenZ);
    pv->setRecipCameraZ(fRecipCameraZ);
    pv->setU(1.0f, fRecipCameraZ);
    pv->setV(0.0f, fRecipCameraZ);
    pv->setColor(BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue, BottomRightrgba.alpha);
    pv = &maVertices[2];

    pv->setScreenX(x2);
    pv->setScreenY(y2);
    pv->setScreenZ(fNearScreenZ);
    pv->setRecipCameraZ(fRecipCameraZ);
    pv->setU(1.0f, fRecipCameraZ);
    pv->setV(1.0f, fRecipCameraZ);
    pv->setColor(TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
    pv = &maVertices[3];

    pv->setScreenX(x1);
    pv->setScreenY(y1);
    pv->setScreenZ(fNearScreenZ);
    pv->setRecipCameraZ(fRecipCameraZ);
    pv->setU(0.0f, fRecipCameraZ);
    pv->setV(1.0f, fRecipCameraZ);
    pv->setColor(TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}
