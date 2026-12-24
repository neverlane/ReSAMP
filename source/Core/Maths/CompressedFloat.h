#pragma once

#include "../_types.h"
#include "Quaternion.h"
#include "Vector.h"

typedef int16 CompressedFloat;
typedef int8 CompressedFloat8;

// the compressed floats' units: a collision vector's (and a triangle plane's offset's) 1/128, a normal's 1/4096 and a
// CompressedFloat8 translation's 1/8
#define COMPRESSED_TRANSLATION_SCALE 128.0f
#define COMPRESSED_NORMAL_SCALE 4096.0f
#define COMPRESSED_TRANSLATION8_SCALE 8.0f

struct CompressedVector
{
    CompressedFloat x;
    CompressedFloat y;
    CompressedFloat z;
};

struct CompressedQuat
{
    CompressedFloat x;
    CompressedFloat y;
    CompressedFloat z;
    CompressedFloat w;
};

typedef CompressedVector CollisionVector;
typedef CompressedFloat CollisionFloat;

// collision vectors are compressed, 1/128 to a unit, and these are a CollisionFloat's pair
inline CollisionFloat CompressTranslationFloat(const float f)
{
    return f * COMPRESSED_TRANSLATION_SCALE;
}

inline float DecompressTranslationFloat(const CollisionFloat i)
{
    return i / COMPRESSED_TRANSLATION_SCALE;
}

inline void CompressTranslationVector(CollisionVector& cv, const CVector& v)
{
    cv.x = v.x * COMPRESSED_TRANSLATION_SCALE;
    cv.y = v.y * COMPRESSED_TRANSLATION_SCALE;
    cv.z = v.z * COMPRESSED_TRANSLATION_SCALE;
}

inline void DecompressTranslationVector(CVector& v, const CollisionVector& cv)
{
    v.x = (cv.x / COMPRESSED_TRANSLATION_SCALE);
    v.y = (cv.y / COMPRESSED_TRANSLATION_SCALE);
    v.z = (cv.z / COMPRESSED_TRANSLATION_SCALE);
}

inline CompressedFloat CompressNormalFloat(const float f)
{
    return f * COMPRESSED_NORMAL_SCALE;
}

inline float DecompressNormalFloat(const CompressedFloat i)
{
    return (i / COMPRESSED_NORMAL_SCALE);
}

inline void CompressQuaternion(CompressedQuat& cq, const QuaternionData& q)
{
    cq.x = CompressNormalFloat(q.v[0]);
    cq.y = CompressNormalFloat(q.v[1]);
    cq.z = CompressNormalFloat(q.v[2]);
    cq.w = CompressNormalFloat(q.v[3]);
}

inline void DecompressQuaternion(QuaternionData& q, const CompressedQuat& cq)
{
    q.v[0] = DecompressNormalFloat(cq.x);
    q.v[1] = DecompressNormalFloat(cq.y);
    q.v[2] = DecompressNormalFloat(cq.z);
    q.v[3] = DecompressNormalFloat(cq.w);
}

inline CompressedFloat8 CompressTranslationFloat8(const float f)
{
    return f * COMPRESSED_TRANSLATION8_SCALE;
}

inline float DecompressTranslationFloat8(const CompressedFloat8 i)
{
    return (i / COMPRESSED_TRANSLATION8_SCALE);
}
