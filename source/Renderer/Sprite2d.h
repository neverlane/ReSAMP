#pragma once

#include "../Core/Maths/Rect.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/_types.h"
#include "Color.h"

// DrawBarChart's legend (the value in %): its scale per pixel of the bar's height, and where it goes. It's drawn right
// of the bar's end, this many pixels on, when the end is within BAR_LEGEND_MIN_WIDTH of the bar's start
#define BAR_LEGEND_SCALE_X 0.03f
#define BAR_LEGEND_SCALE_Y 0.04f
#define BAR_LEGEND_MIN_WIDTH 50.0f
#define BAR_LEGEND_OFFSET_X 5
#define BAR_LEGEND_OFFSET_Y 2.0f

class CSprite2d
{
public:
    rw::Texture* mpTexture;
    static thread_local rw::RWDEVICE::Im2DVertex maVertices[8];
    static float RecipNearClip;
    static float NearScreenZ;
    static int32 nextBufferVertex;
    static int32 nextBufferIndex;
    CSprite2d();
    ~CSprite2d();
    static void InitPerFrame();
    static void AddTrilistIndices(uint16* pIndices, uint16 baseIndex)
    {
        pIndices[0] = baseIndex;
        pIndices[1] = baseIndex + 1;
        pIndices[2] = baseIndex + 2;
        pIndices[3] = baseIndex + 3;
        pIndices[4] = baseIndex;
        pIndices[5] = baseIndex + 2;
    }
    static void AddToBuffer(const CRect& Rectangle, const CRGBA& rgba, float tu1, float tv1, float tu2, float tv2, float tu3, float tv3, float tu4, float tv4);
    static bool IsVertexBufferFull();
    static void RenderVertexBuffer();
    void Delete();
    void SetTexture(const char* pFilename);
    void SetTexture(const char* pFilename, const char* pMaskFilename);
    rw::Texture* SetAddressing(rw::Texture::Addressing address);
    void Draw(float x, float y, float Width, float Height, const CRGBA& rgba);
    void Draw(const CRect& Rectangle, const CRGBA& rgba);
    void Draw(const CRect& Rectangle, const CRGBA& TopLeftrgba, const CRGBA& TopRightrgba, const CRGBA& BottomLeftrgba, const CRGBA& BottomRightrgba);
    void Draw(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA& rgba);
    void Draw(const CRect& Rectangle, const CRGBA& rgba, float tu1, float tv1, float tu2, float tv2, float tu3, float tv3, float tu4, float tv4);
    static void SetVertices(const CRect& Rectangle, const CRGBA& TopLeftrgba, const CRGBA& TopRightrgba, const CRGBA& BottomLeftrgba, const CRGBA& BottomRightrgba);
    static void SetVertices(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA& TopLeftrgba, const CRGBA& TopRightrgba,
                            const CRGBA& BottomLeftrgba, const CRGBA& BottomRightrgba);
    static void SetVertices(const CRect& Rectangle, const CRGBA& TopLeftrgba, const CRGBA& TopRightrgba, const CRGBA& BottomLeftrgba, const CRGBA& BottomRightrgba, float tu1,
                            float tv1, float tu2, float tv2, float tu3, float tv3, float tu4, float tv4);
    static void SetVertices(int32 number, float* pVert, float* pTc, const CRGBA& rgba);
    static void SetVertices(int32 number, float* pVert, CRGBA* pRGBA);
    static void SetMaskVertices(int32 number, float* pVert, float z);
    static void SetVertices(rw::RWDEVICE::Im2DVertex* pVerts, const CRect& Rectangle, const CRGBA& TopLeftrgba, const CRGBA& TopRightrgba, const CRGBA& BottomLeftrgba,
                            const CRGBA& BottomRightrgba, float tu1, float tv1, float tu2, float tv2, float tu3, float tv3, float tu4, float tv4);
    void SetRenderState();
    static void DrawRect(const CRect& Rectangle, const CRGBA& rgba);
    static void Draw2DPolygon(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA& rgba);
    static void DrawCircleAtNearClip(const CVector2D& Centre, float Radius, const CRGBA& rgba, int32 NumSections);
    static void DrawBarChart(float x, float y, uint16 w, uint8 h, float value, int8 increase, bool legend, bool border, CRGBA c, CRGBA c2);
    static void DrawRect(const CRect& Rectangle, const CRGBA& topleftrgba, const CRGBA& toprightrgba, const CRGBA& bottomleftrgba, const CRGBA& bottomrightrgba);
};
