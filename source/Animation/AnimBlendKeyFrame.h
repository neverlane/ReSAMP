#pragma once

#include "../Core/Maths/CompressedFloat.h"
#include "../Core/Maths/Quaternion.h"
#include "../Core/Maths/Vector.h"

typedef struct
{
    QuaternionData m_quatRotation;
    float m_fDeltaTime;
    CVector m_vecTranslation;
} CAnimBlendKeyFrame;

typedef struct
{
    QuaternionData m_quatRotation;
    float m_fDeltaTime;
} CAnimBlendKeyFrameNoTrans;

typedef struct
{
    CompressedQuat m_quatRotation;
    CompressedFloat m_fDeltaTime;
    CompressedVector m_vecTranslation;
} CCompressedAnimBlendKeyFrame;

typedef struct
{
    CompressedQuat m_quatRotation;
    CompressedFloat m_fDeltaTime;
} CCompressedAnimBlendKeyFrameNoTrans;
