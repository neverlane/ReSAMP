#include "Occlusion.h"

#include "../../App/Skeleton.h"
#include "../../Collision/ColModel.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Timer.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Entity.h"
#include "../../World/Entity/Physical.h"
#include "../../World/Game.h"
#include "../Draw.h"
#include "../RenderZone.h"

#include <tracy/Tracy.hpp>

typedef CVector COccVector;

COccluder COcclusion::aOccluders[NUM_OCCLUDERS];
int32 COcclusion::NumOccludersOnMap;
COccluder COcclusion::aInteriorOccluders[NUM_INTERIOR_OCCLUDERS];
int32 COcclusion::NumInteriorOccludersOnMap;
CActiveOccluder COcclusion::aActiveOccluders[NUM_ACTIVE_OCCLUDERS];
int32 COcclusion::NumActiveOccluders;
int16 COcclusion::FarAwayList = -1;
int16 COcclusion::NearbyList = -1;
int16 COcclusion::ListWalkThroughFA = -1;
int16 COcclusion::PreviousListWalkThroughFA = -1;

COccVector gOccluderCoors[8];
COccVector gCenterOnScreen;
COccVector gOccluderCoorsOnScreen[8];
bool gOccluderCoorsValid[8];
float gMinXInOccluder;
float gMaxXInOccluder;
float gMinYInOccluder;
float gMaxYInOccluder;

bool CalcScreenCoors(const COccVector& In, COccVector* pResult, float* pScaleX, float* pScaleY)
{
    *pResult = TheCamera.GetViewMatrix() * In;

    if (pResult->z > 1.0f)
    {
        float recipZ = 1.0f / pResult->z;
        pResult->x = pResult->x * (recipZ * RsGlobal.screenWidth);
        pResult->y = pResult->y * (recipZ * RsGlobal.screenHeight);

        *pScaleX = recipZ * RsGlobal.screenWidth;
        *pScaleY = recipZ * RsGlobal.screenHeight;

        *pScaleX *= DEFAULT_FOV / CDraw::GetFOV();
        *pScaleY *= DEFAULT_FOV / CDraw::GetFOV();

        return true;
    }

    return false;
}

bool CalcScreenCoors(const COccVector& In, COccVector* pResult)
{
    *pResult = TheCamera.GetViewMatrix() * In;

    if (pResult->z > 1.0f)
    {
        float recipZ = 1.0f / pResult->z;
        pResult->x = pResult->x * (recipZ * RsGlobal.screenWidth);
        pResult->y = pResult->y * (recipZ * RsGlobal.screenHeight);

        return true;
    }

    return false;
}

bool DoesInfiniteLineCrossFiniteLine(float Finite1X, float Finite1Y, float Finite2X, float Finite2Y, float BaseX, float BaseY, float DeltaX, float DeltaY)
{
    return ((Finite1X - BaseX) * DeltaY - (Finite1Y - BaseY) * DeltaX) * ((Finite2X - BaseX) * DeltaY - (Finite2Y - BaseY) * DeltaX) < 0.0f;
}

bool DoesInfiniteLineTouchScreen(float BaseX, float BaseY, float DeltaX, float DeltaY)
{
    if (BaseX > 0.0f && BaseY > 0.0f && BaseX < RsGlobal.screenWidth && BaseY < RsGlobal.screenHeight)
        return true;

    if (DoesInfiniteLineCrossFiniteLine(0.0f, 0.0f, RsGlobal.screenWidth, 0.0f, BaseX, BaseY, DeltaX, DeltaY))
        return true;
    if (DoesInfiniteLineCrossFiniteLine(0.0f, 0.0f, 0.0f, RsGlobal.screenHeight, BaseX, BaseY, DeltaX, DeltaY))
        return true;
    if (DoesInfiniteLineCrossFiniteLine(RsGlobal.screenWidth, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, BaseX, BaseY, DeltaX, DeltaY))
        return true;
    if (DoesInfiniteLineCrossFiniteLine(0.0f, RsGlobal.screenHeight, RsGlobal.screenWidth, RsGlobal.screenHeight, BaseX, BaseY, DeltaX, DeltaY))
        return true;

    return false;
}

void COcclusion::Init()
{
    NumOccludersOnMap = 0;
    NumInteriorOccludersOnMap = 0;

    FarAwayList = -1;
    NearbyList = -1;
    ListWalkThroughFA = -1;
    PreviousListWalkThroughFA = -1;
}

void COcclusion::AddOne(float X, float Y, float Z, float ArgWidth, float ArgLength, float ArgHeight, float ZRot, float YRot, float XRot, uint32 Flags, bool bInterior)
{
    int32 Length, Width, Height;
    int32 NumZeros;

    NumZeros = 0;

    Length = CMaths::Abs(ArgLength);
    Width = CMaths::Abs(ArgWidth);
    Height = CMaths::Abs(ArgHeight);

    if (Length == 0)
        NumZeros++;
    if (Width == 0)
        NumZeros++;
    if (Height == 0)
        NumZeros++;

    if (NumZeros > 1)
        return;

    while (ZRot < 0.0f)
        ZRot += 360.0f;
    while (ZRot > 360.0f)
        ZRot -= 360.0f;
    while (YRot < 0.0f)
        YRot += 360.0f;
    while (YRot > 360.0f)
        YRot -= 360.0f;
    while (XRot < 0.0f)
        XRot += 360.0f;
    while (XRot > 360.0f)
        XRot -= 360.0f;

    XRot *= PI / 180.0f;
    YRot *= PI / 180.0f;
    ZRot *= PI / 180.0f;

    if (!bInterior)
    {
        if (NumOccludersOnMap < NUM_OCCLUDERS)
        {
            aOccluders[NumOccludersOnMap].SetCenterX(X);
            aOccluders[NumOccludersOnMap].SetCenterY(Y);
            aOccluders[NumOccludersOnMap].SetCenterZ(Z);
            aOccluders[NumOccludersOnMap].SetLength(Length);
            aOccluders[NumOccludersOnMap].SetWidth(Width);
            aOccluders[NumOccludersOnMap].SetHeight(Height);
            aOccluders[NumOccludersOnMap].SetRotX(XRot);
            aOccluders[NumOccludersOnMap].SetRotY(YRot);
            aOccluders[NumOccludersOnMap].SetRotZ(ZRot);
            if (Flags)
                aOccluders[NumOccludersOnMap].bDontStream = true;
            else
                aOccluders[NumOccludersOnMap].bDontStream = false;
            aOccluders[NumOccludersOnMap].NextInList = FarAwayList;
            FarAwayList = NumOccludersOnMap;

            NumOccludersOnMap++;
        }
    }
    else
    {
        if (NumInteriorOccludersOnMap < NUM_INTERIOR_OCCLUDERS)
        {
            aInteriorOccluders[NumInteriorOccludersOnMap].SetCenterX(X);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetCenterY(Y);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetCenterZ(Z);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetLength(Length);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetWidth(Width);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetHeight(Height);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetRotX(XRot);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetRotY(YRot);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetRotZ(ZRot);

            NumInteriorOccludersOnMap++;
        }
    }
}

bool IsPointInsideLine(float LineBaseX, float LineBaseY, float LineDeltaX, float LineDeltaY, float TestPointX, float TestPointY, float Radius)
{
    if ((TestPointX - LineBaseX) * LineDeltaY - (TestPointY - LineBaseY) * LineDeltaX < Radius)
        return false;
    return true;
}

bool COcclusion::OccluderHidesBehind(CActiveOccluder* pTestOcc, CActiveOccluder* pHideOcc)
{
    int32 TestLine, HideLine;
    COcclusionLine *pTestLine, *pHideLine;

    if (pTestOcc->LinesUsed == 0)
        return pHideOcc->LinesUsed == 0;

    for (TestLine = 0; TestLine < pTestOcc->LinesUsed; TestLine++)
    {
        pTestLine = &pTestOcc->Lines[TestLine];
        for (HideLine = 0; HideLine < pHideOcc->LinesUsed; HideLine++)
        {
            pHideLine = &pHideOcc->Lines[HideLine];

            if (!IsPointInsideLine(pHideLine->BaseX, pHideLine->BaseY, pHideLine->DeltaX, pHideLine->DeltaY, pTestLine->BaseX, pTestLine->BaseY, 0.0f))
                return false;
            if (!IsPointInsideLine(pHideLine->BaseX, pHideLine->BaseY, pHideLine->DeltaX, pHideLine->DeltaY, pTestLine->BaseX + pTestLine->DeltaX * pTestLine->Length,
                                   pTestLine->BaseY + pTestLine->DeltaY * pTestLine->Length, 0.0f))
                return false;
        }
    }

    return true;
}

bool COccluder::ProcessLineSegment(int32 Pnt1, int32 Pnt2, CActiveOccluder* pActive)
{
    COccVector CoorsPoint1, CoorsPoint2;
    COccVector CoorsPoint1OnScreen, CoorsPoint2OnScreen;
    float Diff1, Diff2, Interp;
    float BaseX, BaseY, DeltaX, DeltaY;
    float ScaleX, ScaleY;

    if (!gOccluderCoorsValid[Pnt1] && !gOccluderCoorsValid[Pnt2])
        return true;

    if (gOccluderCoorsValid[Pnt1])
    {
        CoorsPoint1OnScreen = gOccluderCoorsOnScreen[Pnt1];
    }
    else
    {
        Diff1 = CMaths::Abs((TheCamera.GetViewMatrix() * gOccluderCoors[Pnt1]).z - OCCLUSION_NEAR_CLIP_Z);
        Diff2 = CMaths::Abs((TheCamera.GetViewMatrix() * gOccluderCoors[Pnt2]).z - OCCLUSION_NEAR_CLIP_Z);
        Interp = Diff2 / (Diff1 + Diff2);
        CoorsPoint1 = gOccluderCoors[Pnt1] * Interp + gOccluderCoors[Pnt2] * (1.0f - Interp);
        if (!CalcScreenCoors(CoorsPoint1, &CoorsPoint1OnScreen, &ScaleX, &ScaleY))
            return true;
    }

    if (gOccluderCoorsValid[Pnt2])
    {
        CoorsPoint2OnScreen = gOccluderCoorsOnScreen[Pnt2];
    }
    else
    {
        Diff1 = CMaths::Abs((TheCamera.GetViewMatrix() * gOccluderCoors[Pnt1]).z - OCCLUSION_NEAR_CLIP_Z);
        Diff2 = CMaths::Abs((TheCamera.GetViewMatrix() * gOccluderCoors[Pnt2]).z - OCCLUSION_NEAR_CLIP_Z);
        Interp = Diff2 / (Diff1 + Diff2);
        CoorsPoint2 = gOccluderCoors[Pnt1] * Interp + gOccluderCoors[Pnt2] * (1.0f - Interp);
        if (!CalcScreenCoors(CoorsPoint2, &CoorsPoint2OnScreen, &ScaleX, &ScaleY))
            return true;
    }

    gMinXInOccluder = CMaths::Min(gMinXInOccluder, CoorsPoint1OnScreen.x);
    gMinXInOccluder = CMaths::Min(gMinXInOccluder, CoorsPoint2OnScreen.x);
    gMaxXInOccluder = CMaths::Max(gMaxXInOccluder, CoorsPoint1OnScreen.x);
    gMaxXInOccluder = CMaths::Max(gMaxXInOccluder, CoorsPoint2OnScreen.x);
    gMinYInOccluder = CMaths::Min(gMinYInOccluder, CoorsPoint1OnScreen.y);
    gMinYInOccluder = CMaths::Min(gMinYInOccluder, CoorsPoint2OnScreen.y);
    gMaxYInOccluder = CMaths::Max(gMaxYInOccluder, CoorsPoint1OnScreen.y);
    gMaxYInOccluder = CMaths::Max(gMaxYInOccluder, CoorsPoint2OnScreen.y);

    DeltaX = CoorsPoint2OnScreen.x - CoorsPoint1OnScreen.x;
    DeltaY = CoorsPoint2OnScreen.y - CoorsPoint1OnScreen.y;

    BaseX = CoorsPoint1OnScreen.x;
    BaseY = CoorsPoint1OnScreen.y;

    if (!IsPointInsideLine(BaseX, BaseY, DeltaX, DeltaY, gCenterOnScreen.x, gCenterOnScreen.y, 0.0f))
    {
        BaseX += DeltaX;
        BaseY += DeltaY;
        DeltaX = -DeltaX;
        DeltaY = -DeltaY;
    }

    pActive->Lines[pActive->LinesUsed].Length = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY);
    DeltaX /= pActive->Lines[pActive->LinesUsed].Length;
    DeltaY /= pActive->Lines[pActive->LinesUsed].Length;

    pActive->Lines[pActive->LinesUsed].BaseX = BaseX;
    pActive->Lines[pActive->LinesUsed].BaseY = BaseY;
    pActive->Lines[pActive->LinesUsed].DeltaX = DeltaX;
    pActive->Lines[pActive->LinesUsed].DeltaY = DeltaY;

    if (!DoesInfiniteLineTouchScreen(BaseX, BaseY, DeltaX, DeltaY))
    {
        if (IsPointInsideLine(BaseX, BaseY, DeltaX, DeltaY, RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight * 0.5f, 0.0f))
            return false;
        return true;
    }

    pActive->LinesUsed++;
    return false;
}

bool CActiveOccluder::IsPointWithinOcclusionArea(float PointX, float PointY, float Radius)
{
    int32 Line;

    for (Line = 0; Line < LinesUsed; Line++)
    {
        if (!IsPointInsideLine(Lines[Line].BaseX, Lines[Line].BaseY, Lines[Line].DeltaX, Lines[Line].DeltaY, PointX, PointY, Radius))
            return false;
    }
    return true;
}

bool COccluder::ProcessOneOccluder(CActiveOccluder* pActive)
{
    CVector VecX, VecY, VecZ, Pos;
    float ScaleX, ScaleY;
    bool bFaceFacingCamera[6];
    CVector FaceNormal[6];
    int32 C, Face;

    pActive->LinesUsed = 0;

    Pos = CVector(GetCenterX(), GetCenterY(), GetCenterZ());

    if (!CalcScreenCoors(Pos, &gCenterOnScreen, &ScaleX, &ScaleY))
        return false;
    if (gCenterOnScreen.z < OCCLUSION_MIN_CENTRE_Z)
        return false;
    if (gCenterOnScreen.z > OCCLUSION_MAX_CENTRE_Z)
        return false;

    pActive->DistToCam = gCenterOnScreen.z - CVector(GetLength(), GetWidth(), GetHeight()).Magnitude();

    CMatrix XRot, YRot, ZRot, Full;
    XRot.SetRotateX(GetRotX());
    YRot.SetRotateY(GetRotY());
    ZRot.SetRotateZ(GetRotZ());
    Full = YRot * XRot * ZRot;

    gMinXInOccluder = gMinYInOccluder = OCCLUSION_SCREEN_EXTENT_INIT;
    gMaxXInOccluder = gMaxYInOccluder = -OCCLUSION_SCREEN_EXTENT_INIT;

    if (GetLength() == 0.0f || GetWidth() == 0.0f || GetHeight() == 0.0f)
    {
        if (GetLength() == 0.0f)
        {
            VecX = Full * CVector(GetWidth() * 0.5f, 0.0f, 0.0f);
            VecY = Full * CVector(0.0f, 0.0f, GetHeight() * 0.5f);
        }
        else if (GetWidth() == 0.0f)
        {
            VecX = Full * CVector(0.0f, GetLength() * 0.5f, 0.0f);
            VecY = Full * CVector(0.0f, 0.0f, GetHeight() * 0.5f);
        }
        else if (GetHeight() == 0.0f)
        {
            VecX = Full * CVector(0.0f, GetLength() * 0.5f, 0.0f);
            VecY = Full * CVector(GetWidth() * 0.5f, 0.0f, 0.0f);
        }

        gOccluderCoors[0] = Pos + VecX + VecY;
        gOccluderCoors[1] = Pos - VecX + VecY;
        gOccluderCoors[2] = Pos - VecX - VecY;
        gOccluderCoors[3] = Pos + VecX - VecY;

        for (C = 0; C < 4; C++)
            gOccluderCoorsValid[C] = CalcScreenCoors(CVector(gOccluderCoors[C]), &gOccluderCoorsOnScreen[C], &ScaleX, &ScaleY);

        if (ProcessLineSegment(0, 1, pActive))
            return false;
        if (ProcessLineSegment(1, 2, pActive))
            return false;
        if (ProcessLineSegment(2, 3, pActive))
            return false;
        if (ProcessLineSegment(3, 0, pActive))
            return false;

        if (gMaxXInOccluder - gMinXInOccluder < RsGlobal.screenWidth * OCCLUDER_FLAT_MIN_SCREEN_WIDTH ||
            gMaxYInOccluder - gMinYInOccluder < RsGlobal.screenHeight * OCCLUDER_FLAT_MIN_SCREEN_HEIGHT)
            return false;

        CVector Normal = CrossProduct(VecX, VecY);
        Normal.Normalise();
        CVector Coors = Pos;

        pActive->FaceNormals[0] = Normal;
        pActive->FaceOffset[0] = DotProduct(Coors, Normal);

        pActive->FacesUsed = 1;
    }
    else
    {
        VecX = Full * CVector(0.0f, GetLength() * 0.5f, 0.0f);
        VecY = Full * CVector(GetWidth() * 0.5f, 0.0f, 0.0f);
        VecZ = Full * CVector(0.0f, 0.0f, GetHeight() * 0.5f);

        FaceNormal[0] = VecX;
        FaceNormal[1] = -VecX;
        FaceNormal[2] = VecY;
        FaceNormal[3] = -VecY;
        FaceNormal[4] = VecZ;
        FaceNormal[5] = -VecZ;

        for (Face = 0; Face < 6; Face++)
            bFaceFacingCamera[Face] = DotProduct(FaceNormal[Face], Pos + FaceNormal[Face] - TheCamera.GetPosition()) < 0.0f;

        gOccluderCoors[0] = Pos + VecX + VecY + VecZ;
        gOccluderCoors[1] = Pos - VecX + VecY + VecZ;
        gOccluderCoors[2] = Pos + VecX - VecY + VecZ;
        gOccluderCoors[3] = Pos - VecX - VecY + VecZ;
        gOccluderCoors[4] = Pos + VecX + VecY - VecZ;
        gOccluderCoors[5] = Pos - VecX + VecY - VecZ;
        gOccluderCoors[6] = Pos + VecX - VecY - VecZ;
        gOccluderCoors[7] = Pos - VecX - VecY - VecZ;

        for (C = 0; C < 8; C++)
            gOccluderCoorsValid[C] = CalcScreenCoors(CVector(gOccluderCoors[C]), &gOccluderCoorsOnScreen[C], &ScaleX, &ScaleY);

        if (bFaceFacingCamera[0] ^ bFaceFacingCamera[2])
            if (ProcessLineSegment(0, 4, pActive))
                return false;
        if (bFaceFacingCamera[0] ^ bFaceFacingCamera[3])
            if (ProcessLineSegment(2, 6, pActive))
                return false;
        if (bFaceFacingCamera[0] ^ bFaceFacingCamera[4])
            if (ProcessLineSegment(0, 2, pActive))
                return false;
        if (bFaceFacingCamera[0] ^ bFaceFacingCamera[5])
            if (ProcessLineSegment(4, 6, pActive))
                return false;

        if (bFaceFacingCamera[1] ^ bFaceFacingCamera[2])
            if (ProcessLineSegment(1, 5, pActive))
                return false;
        if (bFaceFacingCamera[1] ^ bFaceFacingCamera[3])
            if (ProcessLineSegment(3, 7, pActive))
                return false;
        if (bFaceFacingCamera[1] ^ bFaceFacingCamera[4])
            if (ProcessLineSegment(1, 3, pActive))
                return false;
        if (bFaceFacingCamera[1] ^ bFaceFacingCamera[5])
            if (ProcessLineSegment(5, 7, pActive))
                return false;

        if (bFaceFacingCamera[4] ^ bFaceFacingCamera[2])
            if (ProcessLineSegment(0, 1, pActive))
                return false;
        if (bFaceFacingCamera[4] ^ bFaceFacingCamera[3])
            if (ProcessLineSegment(2, 3, pActive))
                return false;
        if (bFaceFacingCamera[5] ^ bFaceFacingCamera[3])
            if (ProcessLineSegment(6, 7, pActive))
                return false;
        if (bFaceFacingCamera[5] ^ bFaceFacingCamera[2])
            if (ProcessLineSegment(4, 5, pActive))
                return false;

        if (gMaxXInOccluder - gMinXInOccluder < RsGlobal.screenWidth * OCCLUDER_BOX_MIN_SCREEN_WIDTH ||
            gMaxYInOccluder - gMinYInOccluder < RsGlobal.screenHeight * OCCLUDER_BOX_MIN_SCREEN_HEIGHT)
            return false;

        pActive->FacesUsed = 0;
        for (Face = 0; Face < 6; Face++)
        {
            if (bFaceFacingCamera[Face])
            {
                CVector Normal = FaceNormal[Face];
                CVector Coors = Pos + Normal;
                Normal.Normalise();

                pActive->FaceNormals[pActive->FacesUsed] = Normal;
                pActive->FaceOffset[pActive->FacesUsed] = DotProduct(Coors, Normal);

                pActive->FacesUsed++;
            }
        }
    }

    return true;
}

bool COccluder::NearCamera()
{
    return (TheCamera.GetPosition() - CVector(GetCenterX(), GetCenterY(), GetCenterZ())).Magnitude() - MAX(GetLength(), GetWidth()) * 0.5f < OCCLUDER_NEAR_CAMERA_DIST;
}

bool CActiveOccluder::IsPointBehindOccluder(CVector Pos, float Radius)
{
    for (int32 Face = 0; Face < FacesUsed; Face++)
    {
        float DotPr = DotProduct(FaceNormals[Face], Pos) - FaceOffset[Face];
        float DotPrCam = DotProduct(FaceNormals[Face], TheCamera.GetPosition()) - FaceOffset[Face];

        if (DotPr * DotPrCam >= 0.0f || CMaths::Abs(DotPr) < Radius)
            return false;
    }
    return true;
}

bool CEntity::IsEntityOccluded()
{
    COccVector OnScreenCoors;
    float ScaleX, ScaleY, Size;
    int32 ActiveOcc;

    if (!COcclusion::NumActiveOccluders)
        return false;

    CVector Coors;
    float Radius;
    GetBoundSphere(Coors, Radius);

    if (CalcScreenCoors(Coors, &OnScreenCoors, &ScaleX, &ScaleY))
    {
        Size = CMaths::Max(ScaleX, ScaleY) * Radius * OCCLUSION_ENTITY_RADIUS_SCALE;

        for (ActiveOcc = 0; ActiveOcc < COcclusion::NumActiveOccluders; ActiveOcc++)
        {
            if (OnScreenCoors.z - Radius > COcclusion::aActiveOccluders[ActiveOcc].DistToCam)
            {
                if (COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, Size) &&
                    COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(Coors, Radius))
                    return true;

                if (COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, 0.0f))
                {
                    bool bVisible = false;
                    COccVector OnScreenCoors;

                    CVector vTest = GetMatrix() * CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin();
                    if (!CalcScreenCoors(vTest, &OnScreenCoors))
                        bVisible = true;
                    else if (!COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, 0.0f))
                        bVisible = true;
                    else if (!COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                        bVisible = true;

                    vTest = GetMatrix() * CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax();
                    if (bVisible || !CalcScreenCoors(vTest, &OnScreenCoors) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, 0.0f) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                        bVisible = true;

                    vTest = GetMatrix() * CVector(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().x, CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().y,
                                                  CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z);
                    if (bVisible || !CalcScreenCoors(vTest, &OnScreenCoors) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, 0.0f) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                        bVisible = true;

                    vTest = GetMatrix() * CVector(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().x, CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y,
                                                  CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().z);
                    if (bVisible || !CalcScreenCoors(vTest, &OnScreenCoors) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, 0.0f) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                        bVisible = true;

                    if (!bVisible)
                    {
                        if ((CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().x - CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().x >
                                 OCCLUSION_BIG_ENTITY_SIZE ||
                             CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().y - CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y >
                                 OCCLUSION_BIG_ENTITY_SIZE) &&
                            CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z - CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().z > OCCLUSION_BIG_ENTITY_HEIGHT)
                        {
                            vTest = GetMatrix() * CVector(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().x, CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y,
                                                          CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z);
                            if (!CalcScreenCoors(vTest, &OnScreenCoors) ||
                                !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, 0.0f) ||
                                !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                                bVisible = true;

                            vTest = GetMatrix() * CVector(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().x, CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y,
                                                          CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z);
                            if (bVisible || !CalcScreenCoors(vTest, &OnScreenCoors) ||
                                !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, 0.0f) ||
                                !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                                bVisible = true;

                            if (!bVisible)
                                return true;
                        }
                        else
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }

    return false;
}

void COcclusion::ProcessBeforeRendering()
{
    ZoneScopedN("COcclusion::ProcessBeforeRendering");
    int32 ActiveOccluder, HideBehindOccluder, C;
    int16 ListWalkThrough, PreviousListWalkThrough;

    NumActiveOccluders = 0;

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (ListWalkThroughFA == -1)
        {
            PreviousListWalkThroughFA = -1;
            ListWalkThroughFA = FarAwayList;
        }

        if (ListWalkThroughFA != -1)
        {
            int32 Tries;
            // 16 far-away occluders a frame, moved to the nearby list when they're near the camera
            for (Tries = 0; Tries < OCCLUDERS_FAR_AWAY_PER_FRAME; Tries++)
            {
                if (ListWalkThroughFA == -1)
                    break;

                if (aOccluders[ListWalkThroughFA].NearCamera())
                {
                    int16 OurIndex = ListWalkThroughFA;

                    if (PreviousListWalkThroughFA == -1)
                        FarAwayList = aOccluders[ListWalkThroughFA].NextInList;
                    else
                        aOccluders[PreviousListWalkThroughFA].NextInList = aOccluders[ListWalkThroughFA].NextInList;

                    ListWalkThroughFA = aOccluders[ListWalkThroughFA].NextInList;

                    aOccluders[OurIndex].NextInList = NearbyList;
                    NearbyList = OurIndex;
                }
                else
                {
                    PreviousListWalkThroughFA = ListWalkThroughFA;
                    ListWalkThroughFA = aOccluders[ListWalkThroughFA].NextInList;
                }
            }
        }

        // the nearby ones: processed, and moved back to the far-away list when they're no longer near
        ListWalkThrough = NearbyList;
        PreviousListWalkThrough = -1;
        while (ListWalkThrough != -1)
        {
            if (NumActiveOccluders < NUM_ACTIVE_OCCLUDERS && aOccluders[ListWalkThrough].ProcessOneOccluder(&aActiveOccluders[NumActiveOccluders]))
                NumActiveOccluders++;

            if (!aOccluders[ListWalkThrough].NearCamera())
            {
                int16 OurIndex = ListWalkThrough;

                if (PreviousListWalkThrough == -1)
                    NearbyList = aOccluders[ListWalkThrough].NextInList;
                else
                    aOccluders[PreviousListWalkThrough].NextInList = aOccluders[ListWalkThrough].NextInList;

                ListWalkThrough = aOccluders[ListWalkThrough].NextInList;

                aOccluders[OurIndex].NextInList = FarAwayList;
                FarAwayList = OurIndex;
            }
            else
            {
                PreviousListWalkThrough = ListWalkThrough;
                ListWalkThrough = aOccluders[ListWalkThrough].NextInList;
            }
        }
    }
    else
    {
        for (int32 IntOcc = 0; IntOcc < NumInteriorOccludersOnMap; IntOcc++)
        {
            if (NumActiveOccluders < NUM_ACTIVE_OCCLUDERS && aInteriorOccluders[IntOcc].ProcessOneOccluder(&aActiveOccluders[NumActiveOccluders]))
                NumActiveOccluders++;
        }
    }

    for (ActiveOccluder = 0; ActiveOccluder < NumActiveOccluders; ActiveOccluder++)
    {
        for (HideBehindOccluder = 0; HideBehindOccluder < NumActiveOccluders; HideBehindOccluder++)
        {
            if (ActiveOccluder != HideBehindOccluder && aActiveOccluders[HideBehindOccluder].DistToCam < aActiveOccluders[ActiveOccluder].DistToCam)
            {
                if (OccluderHidesBehind(&aActiveOccluders[ActiveOccluder], &aActiveOccluders[HideBehindOccluder]))
                {
                    for (C = ActiveOccluder; C < NumActiveOccluders - 1; C++)
                        aActiveOccluders[C] = aActiveOccluders[C + 1];

                    NumActiveOccluders--;
                    HideBehindOccluder = NumActiveOccluders;
                    ActiveOccluder--;
                }
            }
        }
    }
}

#ifdef RW_VULKAN
// past this the camera's view differs too much from the depth's
static const float DEPTH_CULL_MAX_CAMERA_MOVE = 5.0f;
static const float DEPTH_CULL_MARGIN = 0.5f;
static const float DEPTH_CULL_MIN_DEPTH = 1.0f;
// a bigger rect goes up a level
static const int32 DEPTH_CULL_MAX_TEXELS = 4;
// optimisation: the gpu's capture costs more than the culling saves every frame at high fps
static const uint32 DEPTH_CULL_CAPTURE_INTERVAL = 8;
// the gpu's levels, then down to 1x1 from its last
static const int32 DEPTH_CULL_LEVELS = OCCLUSION_DEPTH_LEVELS;

static const rw::vk::OcclusionDepth* s_pDepth;
static float s_fDepthMargin;
static float s_fDepthAge;
static uint32 s_nLastCapture;
static uint32 s_nLevelsTag;
static const rw::vk::OcclusionDepth* s_pLevelsDepth;
static const float* s_apLevels[DEPTH_CULL_LEVELS];
static float s_aCoarse[8 * 5 + 4 * 3 + 2 * 2 + 1];

static int32 LevelWidth(int32 level)
{
    return ((rw::vk::OCCLUSION_W - 1) >> level) + 1;
}

static int32 LevelHeight(int32 level)
{
    return ((rw::vk::OCCLUSION_H - 1) >> level) + 1;
}

static void BuildCoarseLevels(const rw::vk::OcclusionDepth* pDepth)
{
    for (int32 l = 0; l < rw::vk::OCCLUSION_LEVELS; l++)
        s_apLevels[l] = pDepth->levels[l];
    float* pOut = s_aCoarse;
    for (int32 l = rw::vk::OCCLUSION_LEVELS; l < DEPTH_CULL_LEVELS; l++)
    {
        const float* pIn = s_apLevels[l - 1];
        int32 inW = LevelWidth(l - 1), inH = LevelHeight(l - 1);
        int32 w = LevelWidth(l), h = LevelHeight(l);
        for (int32 y = 0; y < h; y++)
        {
            for (int32 x = 0; x < w; x++)
            {
                int32 x1 = x * 2 + 1 < inW ? x * 2 + 1 : inW - 1, y1 = y * 2 + 1 < inH ? y * 2 + 1 : inH - 1;
                float d = CMaths::Max(CMaths::Max(pIn[y * 2 * inW + x * 2], pIn[y * 2 * inW + x1]), CMaths::Max(pIn[y1 * inW + x * 2], pIn[y1 * inW + x1]));
                pOut[y * w + x] = d;
            }
        }
        s_apLevels[l] = pOut;
        pOut += w * h;
    }
}

static int32 ClampPixel(float p, int32 size)
{
    int32 i = (int32)CMaths::Floor(p);
    return i < 0 ? 0 : i >= size ? size - 1 : i;
}
#endif

bool COcclusion::IsDepthCullingOn()
{
#ifdef RW_VULKAN
    return CExtraSettings::Get(EXTRA_SETTING_OCCLUSION_CULLING) && CExtraSettings::IsAvailable(EXTRA_SETTING_OCCLUSION_CULLING);
#else
    return false;
#endif
}

void COcclusion::SetupDepthCulling()
{
    ZoneScopedN("COcclusion::SetupDepthCulling");
#ifdef RW_VULKAN
    s_pDepth = NULL;
    if (!IsDepthCullingOn() || TheCamera.m_bMirrorActive)
        return;
    const rw::vk::OcclusionDepth* pDepth = rw::vk::occlusionDepth();
    if (pDepth == NULL)
        return;
    float fMove = (TheCamera.GetPosition() - CVector(pDepth->camPos.x, pDepth->camPos.y, pDepth->camPos.z)).Magnitude();
    if (fMove > DEPTH_CULL_MAX_CAMERA_MOVE)
        return;
    if (pDepth != s_pLevelsDepth || pDepth->tag != s_nLevelsTag)
    {
        BuildCoarseLevels(pDepth);
        s_pLevelsDepth = pDepth;
        s_nLevelsTag = pDepth->tag;
    }
    s_pDepth = pDepth;
    s_fDepthMargin = fMove + DEPTH_CULL_MARGIN;
    s_fDepthAge = (CTimer::GetTimeInMilliseconds() - pDepth->tag) / 1000.0f;
#endif
}

void COcclusion::CaptureDepth()
{
    CRenderZone zone("COcclusion::CaptureDepth");
#ifdef RW_VULKAN
    uint32 now = CTimer::GetTimeInMilliseconds();
    if (!IsDepthCullingOn() || (now - s_nLastCapture < DEPTH_CULL_CAPTURE_INTERVAL && now >= s_nLastCapture))
        return;
    s_nLastCapture = now;
    rw::vk::occlusionCapture(now);
#endif
}

int32 COcclusion::GetDepthAge()
{
#ifdef RW_VULKAN
    if (!IsDepthCullingOn())
        return -1;
    return s_pDepth ? (int32)(s_fDepthAge * 1000.0f) : -2;
#else
    return -1;
#endif
}

#ifdef RW_VULKAN
const rw::vk::OcclusionDepth* COcclusion::GetDepthCulling(const float* const** pppLevels, float* pMargin)
{
    *pppLevels = s_apLevels;
    *pMargin = s_fDepthMargin;
    return s_pDepth;
}
#endif

bool COcclusion::IsBehindDepth(CEntity* pEntity)
{
#ifdef RW_VULKAN
    const rw::vk::OcclusionDepth* pDepth = s_pDepth;
    if (pDepth == NULL)
        return false;

    float margin = s_fDepthMargin;
    // move speed is per 50 fps frame
    if (pEntity->GetIsPhysical())
        margin += ((CPhysical*)pEntity)->GetMoveSpeed().Magnitude() * 50.0f * s_fDepthAge;

    const float* m = pDepth->viewProj;
    CVector camPos(pDepth->camPos.x, pDepth->camPos.y, pDepth->camPos.z);
    float cx, cy, cw, ex, ey, ew, nearest;
    const CBoundingBox& bounds = CModelInfo::GetBoundingBox(pEntity->GetModelIndex());
    const CVector& vecMin = bounds.GetBoundBoxMin();
    const CVector& vecMax = bounds.GetBoundBoxMax();
    // peds' and vehicles' animations and doors go outside their boxes, a sphere much bigger than the box is one
    // around more than the collision
    float fBoxRadius = (vecMax - vecMin).Magnitude() * 0.5f;
    float fSphereReach = (bounds.GetBoundOffset() - (vecMin + vecMax) * 0.5f).Magnitude() + bounds.GetBoundRadius();
    if (pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle() || fSphereReach > fBoxRadius * 1.1f + 0.5f)
    {
        CVector centre;
        float radius;
        pEntity->GetBoundSphere(centre, radius);
        radius += margin;
        CVector v = centre - camPos;
        cx = m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12];
        cy = m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13];
        cw = m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15];
        ex = radius * (CMaths::Abs(m[0]) + CMaths::Abs(m[4]) + CMaths::Abs(m[8]));
        ey = radius * (CMaths::Abs(m[1]) + CMaths::Abs(m[5]) + CMaths::Abs(m[9]));
        ew = radius * (CMaths::Abs(m[3]) + CMaths::Abs(m[7]) + CMaths::Abs(m[11]));
        nearest = cw - radius;
    }
    else
    {
        CVector v = pEntity->TransformIntoWorldSpace((vecMin + vecMax) * 0.5f) - camPos;
        cx = m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12];
        cy = m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13];
        cw = m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15];
        CVector axes[3] = {
            pEntity->GetRight() * ((vecMax.x - vecMin.x) * 0.5f + margin),
            pEntity->GetForward() * ((vecMax.y - vecMin.y) * 0.5f + margin),
            pEntity->GetUp() * ((vecMax.z - vecMin.z) * 0.5f + margin),
        };
        ex = ey = ew = 0.0f;
        for (int32 i = 0; i < 3; i++)
        {
            const CVector& a = axes[i];
            ex += CMaths::Abs(m[0] * a.x + m[4] * a.y + m[8] * a.z);
            ey += CMaths::Abs(m[1] * a.x + m[5] * a.y + m[9] * a.z);
            ew += CMaths::Abs(m[3] * a.x + m[7] * a.y + m[11] * a.z);
        }
        nearest = cw - ew;
    }
    if (nearest < DEPTH_CULL_MIN_DEPTH)
        return false;

    // the clip space extents of the box around it
    float wMin = cw - ew, wMax = cw + ew;
    if (wMin < DEPTH_CULL_MIN_DEPTH)
        return false;
    float xMin = (cx - ex) / ((cx - ex) >= 0.0f ? wMax : wMin);
    float xMax = (cx + ex) / ((cx + ex) >= 0.0f ? wMin : wMax);
    float yMin = (cy - ey) / ((cy - ey) >= 0.0f ? wMax : wMin);
    float yMax = (cy + ey) / ((cy + ey) >= 0.0f ? wMin : wMax);
    // only what the depth saw all of
    if (xMin < -1.0f || xMax > 1.0f || yMin < -1.0f || yMax > 1.0f)
        return false;

    const int32* rect = pDepth->rect;
    float px0 = (xMin - pDepth->pixelToNdc[2]) / pDepth->pixelToNdc[0] - rect[0];
    float px1 = (xMax - pDepth->pixelToNdc[2]) / pDepth->pixelToNdc[0] - rect[0];
    float py0 = (yMin - pDepth->pixelToNdc[3]) / pDepth->pixelToNdc[1] - rect[1];
    float py1 = (yMax - pDepth->pixelToNdc[3]) / pDepth->pixelToNdc[1] - rect[1];
    if (py0 > py1)
    {
        float t = py0;
        py0 = py1;
        py1 = t;
    }
    int32 x0 = ClampPixel(px0, rect[2]) * rw::vk::OCCLUSION_W / rect[2];
    int32 x1 = ClampPixel(px1, rect[2]) * rw::vk::OCCLUSION_W / rect[2];
    int32 y0 = ClampPixel(py0, rect[3]) * rw::vk::OCCLUSION_H / rect[3];
    int32 y1 = ClampPixel(py1, rect[3]) * rw::vk::OCCLUSION_H / rect[3];

    int32 level = 0;
    while (level < DEPTH_CULL_LEVELS - 1 && (x1 - x0 >= DEPTH_CULL_MAX_TEXELS || y1 - y0 >= DEPTH_CULL_MAX_TEXELS))
    {
        x0 >>= 1;
        x1 >>= 1;
        y0 >>= 1;
        y1 >>= 1;
        level++;
    }
    const float* pLevel = s_apLevels[level];
    int32 width = LevelWidth(level);
    for (int32 y = y0; y <= y1; y++)
    {
        for (int32 x = x0; x <= x1; x++)
        {
            if (pLevel[y * width + x] >= nearest)
                return false;
        }
    }
    return true;
#else
    return false;
#endif
}
