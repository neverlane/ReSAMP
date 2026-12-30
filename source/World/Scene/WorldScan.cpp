#include "WorldScan.h"

#include "../../Core/Maths/Maths.h"

#include <tracy/Tracy.hpp>

#define MAX_EXTRA_BLOCKS 4

int32 NumExtraBlocks;
int32 ExtraBlocksX[MAX_EXTRA_BLOCKS];
int32 ExtraBlocksY[MAX_EXTRA_BLOCKS];

float CalcNewDeltaVal(rw::V2d* pStartPoint, rw::V2d* pEndPoint)
{
    return (pEndPoint->x - pStartPoint->x) / (pEndPoint->y - pStartPoint->y);
}

void CWorldScan::ScanWorld(rw::V2d* Points, int32 NumPoints, void (*HitFunc)(int32, int32))
{
    ZoneScopedN("CWorldScan::ScanWorld");
    bool bFrustumPointAllreadyFound[MAX_WORLDSCAN_POINTS] = {false, false, false, false, false};
    int32 C2, C3, C, NumHullPoints;
    rw::V2d HullPoints[MAX_WORLDSCAN_POINTS];

    // remove points that are on top of each other
    for (C = 0; C < NumPoints - 1; C++)
    {
        for (C2 = C + 1; C2 < NumPoints; C2++)
        {
            if (Points[C].x == Points[C2].x && Points[C].y == Points[C2].y)
            {
                for (C3 = C2; C3 < NumPoints - 1; C3++)
                {
                    Points[C3].x = Points[C3 + 1].x;
                    Points[C3].y = Points[C3 + 1].y;
                }

                NumPoints--;
                C2--;
            }
        }
    }

    // find the convex hull, starting with the point with the smallest y
    int32 CurrentIndex = 0;
    float SmallestY = Points[0].y;

    for (C = 1; C < NumPoints; C++)
    {
        if (Points[C].y < SmallestY)
        {
            SmallestY = Points[C].y;
            CurrentIndex = C;
        }
    }

    HullPoints[0].x = Points[CurrentIndex].x;
    HullPoints[0].y = Points[CurrentIndex].y;
    bFrustumPointAllreadyFound[CurrentIndex] = true;
    NumHullPoints = 1;

    float CurrentAngle = 0.0f;

    while (true)
    {
        float SmallestAngleDiff = WORLDSCAN_ANGLE_DIFF_INIT;
        int32 CandidateIndex = CurrentIndex;            // found already: ends the hull if no other point is left

        for (C = 0; C < NumPoints; C++)
        {
            if (C != CurrentIndex)
            {
                float Angle = CMaths::GetATanOfXY(Points[C].x - Points[CurrentIndex].x, Points[C].y - Points[CurrentIndex].y);
                float AngleDiff = Angle - CurrentAngle;
                while (AngleDiff < 0.0f)
                    AngleDiff += TWOPI;
                while (AngleDiff >= TWOPI)
                    AngleDiff -= TWOPI;
                if (AngleDiff < SmallestAngleDiff)
                {
                    SmallestAngleDiff = AngleDiff;
                    CandidateIndex = C;
                }
            }
        }

        if (bFrustumPointAllreadyFound[CandidateIndex])
            break;

        HullPoints[NumHullPoints].x = Points[CandidateIndex].x;
        HullPoints[NumHullPoints].y = Points[CandidateIndex].y;
        bFrustumPointAllreadyFound[CandidateIndex] = true;
        NumHullPoints++;
        CurrentAngle += SmallestAngleDiff;
        CurrentIndex = CandidateIndex;
    }

    if (NumHullPoints < 3)
        return;

    int32 lowest = 0, highest = 0;
    int32 left, right, nextLeft, nextRight;
    float lowestY = HullPoints[0].y;
    float highestY = HullPoints[0].y;
    int32 iHighestY;
    float leftDelta, rightDelta;
    float leftValue, rightValue;
    int32 tempLeftValue = WORLDSCAN_EXTENT_INIT, tempRightValue = -WORLDSCAN_EXTENT_INIT;
    int32 count;
    float difference;
    int32 i;

    for (i = 1; i < NumHullPoints; i++)
    {
        if (HullPoints[i].y < lowestY)
        {
            lowest = i;
            lowestY = HullPoints[i].y;
        }
        else if (HullPoints[i].y > highestY)
        {
            highest = i;
            highestY = HullPoints[i].y;
        }
    }

    i = CMaths::Floor(lowestY);
    iHighestY = CMaths::Floor(highestY);

    nextLeft = lowest;
    nextRight = lowest;
    count = 0;
    do
    {
        count++;
        left = nextLeft;
        nextLeft = left - 1;
        if (nextLeft < 0)
            nextLeft = NumHullPoints - 1;
        if (HullPoints[left].x < tempLeftValue)
            tempLeftValue = CMaths::Floor(HullPoints[left].x);
    }
    while ((int32)CMaths::Floor(HullPoints[left].y) == (int32)CMaths::Floor(HullPoints[nextLeft].y) && count < NumHullPoints);

    count = 0;
    do
    {
        count++;
        right = nextRight;
        nextRight = right + 1;
        if (nextRight == NumHullPoints)
            nextRight = 0;
        if (HullPoints[right].x > tempRightValue)
            tempRightValue = CMaths::Floor(HullPoints[right].x);
    }
    while ((int32)CMaths::Floor(HullPoints[right].y) == (int32)CMaths::Floor(HullPoints[nextRight].y) && count < NumHullPoints);

    difference = CMaths::Ceil(HullPoints[right].y) - HullPoints[right].y;
    rightValue = HullPoints[right].x;
    rightDelta = CalcNewDeltaVal(&HullPoints[right], &HullPoints[nextRight]);
    rightValue += difference * rightDelta;
    difference = CMaths::Ceil(HullPoints[left].y) - HullPoints[left].y;
    leftValue = HullPoints[left].x;
    leftDelta = CalcNewDeltaVal(&HullPoints[left], &HullPoints[nextLeft]);
    leftValue += difference * leftDelta;

    if (i != iHighestY)
    {
        if (leftDelta < 0.0f && tempLeftValue > (int32)CMaths::Floor(leftValue))
            tempLeftValue = CMaths::Floor(leftValue);
        if (rightDelta >= 0.0f && tempRightValue < (int32)CMaths::Floor(rightValue))
            tempRightValue = CMaths::Floor(rightValue);
    }

    while (i <= iHighestY)
    {
        for (C = tempLeftValue; C <= tempRightValue; C++)
        {
            HitFunc(C, i);

            for (int32 Ex = 0; Ex < NumExtraBlocks; Ex++)
            {
                if (C == ExtraBlocksX[Ex] && i == ExtraBlocksY[Ex])
                {
                    for (int32 R = Ex; R < NumExtraBlocks - 1; R++)
                    {
                        ExtraBlocksX[R] = ExtraBlocksX[R + 1];
                        ExtraBlocksY[R] = ExtraBlocksY[R + 1];
                    }
                    NumExtraBlocks--;
                    Ex = MAX_EXTRA_BLOCKS;
                }
            }
        }

        rightValue += rightDelta;
        leftValue += leftDelta;
        i++;

        if (i == (int32)CMaths::Floor(HullPoints[nextLeft].y))
        {
            if (i != iHighestY)
            {
                if (leftDelta < 0.0f)
                    tempLeftValue = CMaths::Floor(HullPoints[nextLeft].x);
                else
                    tempLeftValue = CMaths::Floor(leftValue - leftDelta);

                do
                {
                    left = nextLeft;
                    nextLeft = left - 1;
                    if (nextLeft < 0)
                        nextLeft = NumHullPoints - 1;
                    leftValue = HullPoints[left].x;
                    if (tempLeftValue > (int32)CMaths::Floor(leftValue))
                        tempLeftValue = CMaths::Floor(leftValue);
                }
                while (i == (int32)CMaths::Floor(HullPoints[nextLeft].y));

                leftDelta = CalcNewDeltaVal(&HullPoints[left], &HullPoints[nextLeft]);
                difference = CMaths::Ceil(HullPoints[left].y) - HullPoints[left].y;
                leftValue += difference * leftDelta;

                if (leftDelta < 0.0f && tempLeftValue > (int32)CMaths::Floor(leftValue))
                    tempLeftValue = CMaths::Floor(leftValue);
            }
            else
            {
                if (leftDelta < 0.0f)
                {
                    do
                    {
                        tempLeftValue = CMaths::Floor(HullPoints[nextLeft].x);
                        left = nextLeft;
                        nextLeft = left - 1;
                        if (nextLeft < 0)
                            nextLeft = NumHullPoints - 1;
                    }
                    while (tempLeftValue > (int32)CMaths::Floor(HullPoints[nextLeft].x));
                }
                else
                {
                    tempLeftValue = CMaths::Floor((leftValue - leftDelta));
                }
            }
        }
        else
        {
            if (leftDelta < 0.0f)
                tempLeftValue = CMaths::Floor(leftValue);
            else
                tempLeftValue = CMaths::Floor(leftValue - leftDelta);
        }

        if (i == (int32)CMaths::Floor(HullPoints[nextRight].y))
        {
            if (i != iHighestY)
            {
                if (rightDelta >= 0.0f)
                    tempRightValue = CMaths::Floor(HullPoints[nextRight].x);
                else
                    tempRightValue = CMaths::Floor(rightValue - rightDelta);

                do
                {
                    right = nextRight;
                    nextRight = right + 1;
                    if (nextRight == NumHullPoints)
                        nextRight = 0;
                    rightValue = HullPoints[right].x;
                    if (tempRightValue < (int32)CMaths::Floor(rightValue))
                        tempRightValue = CMaths::Floor(rightValue);
                }
                while (i == (int32)CMaths::Floor(HullPoints[nextRight].y));

                rightDelta = CalcNewDeltaVal(&HullPoints[right], &HullPoints[nextRight]);
                difference = CMaths::Ceil(HullPoints[right].y) - HullPoints[right].y;
                rightValue += difference * rightDelta;

                if (rightDelta >= 0.0f && tempRightValue < (int32)CMaths::Floor(rightValue))
                    tempRightValue = CMaths::Floor(rightValue);
            }
            else
            {
                if (rightDelta >= 0.0f)
                {
                    do
                    {
                        tempRightValue = CMaths::Floor(HullPoints[nextRight].x);
                        right = nextRight;
                        nextRight = right + 1;
                        if (nextRight == NumHullPoints)
                            nextRight = 0;
                    }
                    while (tempRightValue < (int32)CMaths::Floor(HullPoints[nextRight].x));
                }
                else
                {
                    tempRightValue = CMaths::Floor(rightValue - rightDelta);
                }
            }
        }
        else
        {
            if (rightDelta >= 0.0f)
                tempRightValue = CMaths::Floor(rightValue);
            else
                tempRightValue = CMaths::Floor(rightValue - rightDelta);
        }
    }

    for (int32 E = 0; E < NumExtraBlocks; E++)
    {
        HitFunc(ExtraBlocksX[E], ExtraBlocksY[E]);
    }

    NumExtraBlocks = 0;
}
