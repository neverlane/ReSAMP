#pragma once

#include "../_types.h"

#include <math.h>

#define PI 3.1415927f
#define TWOPI (PI * 2.0f)
#define HALFPI (PI / 2.0f)

#define DEGTORAD(x) ((x) * PI / 180.0f)
#define RADTODEG(x) ((x) * 180.0f / PI)

#define ABS(a) (((a) < 0) ? (-(a)) : (a))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
// x held between lo and hi
#define CLAMP(x, lo, hi) MAX(lo, MIN(hi, x))

#define SIN_TABLE_SIZE 256 // one entry per 256th of a turn

class CMaths
{
public:
    // public so that Sprite2d.cpp's and WaterLevel.cpp's own table lookups can read it
    static float ms_SinTable[SIN_TABLE_SIZE];

    static void InitMathsTables();

    static float Sin(float f)
    {
        return sinf(f);
    }
    static float Cos(float f)
    {
        return cosf(f);
    }
    static float Tan(float f)
    {
        return tanf(f);
    }
    static float ASin(float f)
    {
        return asinf(f);
    }
    static float ACos(float f)
    {
        return acosf(f);
    }
    static float ATan(float x)
    {
        return atanf(x);
    }
    static float ATan2(float y, float x)
    {
        return atan2f(y, x);
    }

    static float Sqr(float f)
    {
        return f * f;
    }
    static float Sqrt(float f);
    static float RecipSqrt(float f)
    {
        return RecipSqrt(1.0f, f);
    }
    static float RecipSqrt(float n, float d);
    static float Pow(float x, float y)
    {
        return powf(x, y);
    }
    static float Log10(float x)
    {
        return log10f(x);
    }
    static float Ceil(float f)
    {
        return ceilf(f);
    }
    static float Floor(float f)
    {
        return floorf(f);
    }
    static float Abs(float f);
    static float Min(float v1, float v2);
    static float Max(float v1, float v2);
    static float Clamp(float val, const float minval, const float maxval);
    static bool Eq(const float val1, const float val2, const float epsilon);

    static float MultNorm(float a, float b)
    {
        return (a * b);
    }

    // a table lookup, with the angle (radians) turned into 256ths of a turn; the cosine is the sine a quarter turn on
    static float SinTabel(float Arg)
    {
        return ms_SinTable[(int32)(Arg * SIN_TABLE_SIZE / TWOPI) & 0xff];
    }
    static float CosTabel(float Arg)
    {
        return ms_SinTable[(int32)((Arg * SIN_TABLE_SIZE / TWOPI) + SIN_TABLE_SIZE / 4) & 0xff];
    }
};

inline float CMaths::Sqrt(float f)
{
    return sqrtf(f);
}

inline float CMaths::RecipSqrt(float n, float d)
{
    return n / sqrtf(d);
}

inline float CMaths::Abs(float f)
{
    return fabsf(f);
}

inline float CMaths::Min(float v1, float v2)
{
    if (v1 < v2)
        return v1;
    else
        return v2;
}

inline float CMaths::Max(float v1, float v2)
{
    if (v1 > v2)
        return v1;
    else
        return v2;
}

inline float CMaths::Clamp(const float val, const float minval, const float maxval)
{
    return val < minval ? minval : (val > maxval ? maxval : val);
}

inline bool CMaths::Eq(const float val1, const float val2, const float epsilon)
{
    return Abs(val1 - val2) < epsilon;
}
