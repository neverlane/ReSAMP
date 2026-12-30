#include "Maths.h"

float CMaths::ms_SinTable[SIN_TABLE_SIZE];

void CMaths::InitMathsTables()
{
    for (int32 i = 0; i < SIN_TABLE_SIZE; i++)
        ms_SinTable[i] = Sin(i * (TWOPI / SIN_TABLE_SIZE));
}

float CMaths::NormalizeAngle(float fAngle)
{
    double dAngle = fAngle;
    if (dAngle > 180.0)
        dAngle -= 360.0;
    if (dAngle < -180.0)
        dAngle += 360.0;
    return (float)dAngle;
}

float CMaths::GetAngleDifference(float fFrom, float fTo)
{
    fTo = NormalizeAngle(fTo);
    fTo -= fFrom;
    return NormalizeAngle(fTo);
}

float CMaths::GetAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2)
{
    return GetRadianAngleBetweenPoints(fX1, fY1, fX2, fY2) * (180.0f / PI);
}

float CMaths::GetRadianAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2)
{
    float fReturnAngle;
    float fYdiff, fXdiff;

    fXdiff = fX2 - fX1;
    fYdiff = fY2 - fY1;

    if (fYdiff == 0.0f)
        fYdiff = 0.0001f;

    if (fXdiff > 0.0f)
    {
        if (fYdiff > 0.0f)
            fReturnAngle = PI / 2.0f - CMaths::ATan(fXdiff / fYdiff) + PI / 2.0f;
        else
            fReturnAngle = PI / 2.0f - (CMaths::ATan(fXdiff / fYdiff) + PI / 2.0f);
    }
    else
    {
        if (fYdiff > 0.0f)
            fReturnAngle = -PI / 2.0f - (CMaths::ATan(fXdiff / fYdiff) + PI / 2.0f);
        else
            fReturnAngle = PI / 2.0f - CMaths::ATan(fXdiff / fYdiff) - PI / 2.0f;
    }

    return fReturnAngle;
}

float CMaths::LimitAngle(float fLimitAngle)
{
    while (fLimitAngle >= 180.0f)
        fLimitAngle -= 360.0f;
    while (fLimitAngle < -180.0f)
        fLimitAngle += 360.0f;
    return fLimitAngle;
}

float CMaths::LimitRadianAngle(float fLimitAngle)
{
    fLimitAngle = MAX(-25.0f, fLimitAngle);
    fLimitAngle = MIN(25.0f, fLimitAngle);
    while (fLimitAngle >= PI)
        fLimitAngle -= TWOPI;
    while (fLimitAngle < -PI)
        fLimitAngle += TWOPI;
    return fLimitAngle;
}

float CMaths::GetATanOfXY(float X, float Y)
{
    float Value;

    if (X == 0.0f && Y == 0.0f)
        return 0.0f;

    if (ABS(X) < ABS(Y))
    {
        if (Y > 0.0f)
        {
            if (X > 0.0f)
            {
                Value = X / Y;
                Value = 0.5f * PI - CMaths::ATan(Value);
            }
            else
            {
                Value = -X / Y;
                Value = 0.5f * PI + CMaths::ATan(Value);
            }
        }
        else
        {
            if (X > 0.0f)
            {
                Value = X / -Y;
                Value = 1.5f * PI + CMaths::ATan(Value);
            }
            else
            {
                Value = -X / -Y;
                Value = 1.5f * PI - CMaths::ATan(Value);
            }
        }
    }
    else
    {
        if (Y > 0.0f)
        {
            if (X > 0.0f)
            {
                Value = Y / X;
                Value = CMaths::ATan(Value);
            }
            else
            {
                Value = Y / -X;
                Value = PI - CMaths::ATan(Value);
            }
        }
        else
        {
            if (X > 0.0f)
            {
                Value = -Y / X;
                Value = 2.0f * PI - CMaths::ATan(Value);
            }
            else
            {
                Value = -Y / -X;
                Value = PI + CMaths::ATan(Value);
            }
        }
    }

    return Value;
}

bool CMaths::SolveQuadratic(const float a, const float b, const float c, float& xminus, float& xplus)
{
    const float alpha = b * b - 4.0f * a * c;
    if (alpha < 0.0f)
        return false;

    {
        const float beta = CMaths::Sqrt(alpha);
        xplus = (-b + beta) * 0.5f / a;
        xminus = (-b - beta) * 0.5f / a;
    }

    return true;
}
