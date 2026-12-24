#include "AnimBlendNode.h"

#include "../Core/Maths/Quaternion.h"
#include "../Core/Maths/Vector.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendSequence.h"

void CAnimBlendNode::Init()
{
    m_pAssociation = NULL;
    m_pSequence = NULL;
    m_fTimeRemaining = 0.0f;
    m_iPreviousFrame = -1;
    m_iCurrentFrame = -1;
}

bool CAnimBlendNode::NextKeyFrame(bool bCompressed, bool& bLooped)
{
    int32 numKeys = m_pSequence->GetNumKeyFrames();

    bLooped = false;
    if (numKeys <= 1)
        return false;

    m_iPreviousFrame = m_iCurrentFrame;

    while (m_fTimeRemaining <= 0.0f)
    {
        m_iCurrentFrame++;

        if (m_iCurrentFrame >= numKeys)
        {
            if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
            {
                m_iCurrentFrame--;
                m_fTimeRemaining = 0.0f;
                return false;
            }

            m_iCurrentFrame = 0;
            bLooped = true;
        }

        if (bCompressed)
            m_fTimeRemaining += DecompressKeyframeTimeFloat(m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame).m_fDeltaTime);
        else
            m_fTimeRemaining += m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime;
    }

    m_iPreviousFrame = m_iCurrentFrame - 1;
    if (m_iPreviousFrame < 0)
        m_iPreviousFrame += numKeys;

    return true;
}

bool CAnimBlendNode::Update(CVector& translation, CQuaternion& rotation, float partialScale)
{
    bool hasLooped = false;

    translation.x = 0.0f;
    translation.y = 0.0f;
    translation.z = 0.0f;

    rotation.x = 0.0f;
    rotation.y = 0.0f;
    rotation.z = 0.0f;
    rotation.w = 0.0f;

    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        if (m_fTimeRemaining <= 0.0f && NextKeyFrame(false, hasLooped))
            CalcDeltas();
    }

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CAnimBlendKeyFrame* pKeyFrame1 = &m_pSequence->GetKeyFrame(m_iPreviousFrame);
        const CAnimBlendKeyFrame* pKeyFrame2 = &m_pSequence->GetKeyFrame(m_iCurrentFrame);
        float fAlpha;

        if (pKeyFrame2->m_fDeltaTime != 0.0f)
            fAlpha = (pKeyFrame2->m_fDeltaTime - m_fTimeRemaining) / pKeyFrame2->m_fDeltaTime;
        else
            fAlpha = 0.0f;

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            CVector vecTransDelta = pKeyFrame2->m_vecTranslation - pKeyFrame1->m_vecTranslation;
            translation = pKeyFrame1->m_vecTranslation + vecTransDelta * fAlpha;
            translation *= blendAmount;
        }

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASROTATION))
        {
            rotation.Slerp(CQuaternion(pKeyFrame1->m_quatRotation), CQuaternion(pKeyFrame2->m_quatRotation), m_fTheta, m_fOOSinTheta, fAlpha);
            rotation.Scale(blendAmount);
        }
    }

    return hasLooped;
}

void CAnimBlendNode::CalcDeltas()
{
    if (m_pSequence->IsFlagSet(ABS_FLAG_HASROTATION))
    {
        const CAnimBlendKeyFrame* pKeyFrame = &m_pSequence->GetKeyFrame(m_iPreviousFrame);
        const CAnimBlendKeyFrame* pKeyFrame2 = &m_pSequence->GetKeyFrame(m_iCurrentFrame);

        InitSlerp(CQuaternion(pKeyFrame->m_quatRotation), CQuaternion(pKeyFrame2->m_quatRotation), &m_fTheta, &m_fOOSinTheta);
    }
}

void CAnimBlendNode::GetCurrentTranslation(CVector& translation, float partialScale)
{
    translation.x = 0.0f;
    translation.y = 0.0f;
    translation.z = 0.0f;

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CAnimBlendKeyFrame* pKeyFrame1 = &m_pSequence->GetKeyFrame(m_iPreviousFrame);
        const CAnimBlendKeyFrame* pKeyFrame2 = &m_pSequence->GetKeyFrame(m_iCurrentFrame);
        float fAlpha;

        if (pKeyFrame2->m_fDeltaTime != 0.0f)
            fAlpha = (pKeyFrame2->m_fDeltaTime - m_fTimeRemaining) / pKeyFrame2->m_fDeltaTime;
        else
            fAlpha = 0.0f;

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            CVector vecTransDelta = pKeyFrame2->m_vecTranslation - pKeyFrame1->m_vecTranslation;
            translation = pKeyFrame1->m_vecTranslation + vecTransDelta * fAlpha;
            translation *= blendAmount;
        }
    }
}

void CAnimBlendNode::GetEndTranslation(CVector& translation, float partialScale)
{
    translation = CVector(0.0f, 0.0f, 0.0f);

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CAnimBlendKeyFrame* pKeyFrame1 = &m_pSequence->GetKeyFrame(m_pSequence->GetNumKeyFrames() - 1);

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            translation = pKeyFrame1->m_vecTranslation * blendAmount;
        }
    }
}

bool CAnimBlendNode::FindKeyFrame(float fCurrentTime)
{
    if (m_pSequence->GetNumKeyFrames() < 1)
        return false;

    m_iCurrentFrame = 0;
    m_iPreviousFrame = 0;

    if (m_pSequence->GetNumKeyFrames() == 1)
    {
        m_fTimeRemaining = 0.0f;
        CalcDeltas();
    }
    else
    {
        m_iCurrentFrame++;

        while (fCurrentTime > m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime)
        {
            fCurrentTime -= m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime;

            if (m_iCurrentFrame + 1 >= m_pSequence->GetNumKeyFrames())
            {
                if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
                {
                    CalcDeltas();
                    m_fTimeRemaining = 0.0f;
                    return false;
                }

                m_iCurrentFrame = 0;
            }

            m_iPreviousFrame = m_iCurrentFrame;
            m_iCurrentFrame++;
        }

        m_fTimeRemaining = m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime - fCurrentTime;
        CalcDeltas();
    }

    return true;
}

bool CAnimBlendNode::UpdateCompressed(CVector& translation, CQuaternion& rotation, float partialScale)
{
    bool hasLooped = false;

    translation = CVector(0.0f, 0.0f, 0.0f);
    rotation = CQuaternion(0.0f, 0.0f, 0.0f, 0.0f);

    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        if (m_fTimeRemaining <= 0.0f && NextKeyFrame(true, hasLooped))
            CalcDeltasCompressed();
    }

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CCompressedAnimBlendKeyFrame* pKeyFrame1 = &m_pSequence->GetCompressedKeyFrame(m_iPreviousFrame);
        const CCompressedAnimBlendKeyFrame* pKeyFrame2 = &m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame);
        float fAlpha;

        if (pKeyFrame2->m_fDeltaTime != 0)
            fAlpha = (DecompressKeyframeTimeFloat(pKeyFrame2->m_fDeltaTime) - m_fTimeRemaining) / DecompressKeyframeTimeFloat(pKeyFrame2->m_fDeltaTime);
        else
            fAlpha = 0.0f;

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            CVector trans1, trans2;
            DecompressAnimTranslationVector(trans1, pKeyFrame1->m_vecTranslation);
            DecompressAnimTranslationVector(trans2, pKeyFrame2->m_vecTranslation);
            translation = trans1 + (trans2 - trans1) * fAlpha;
            translation *= blendAmount;
        }

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASROTATION))
        {
            QuaternionData quat1, quat2;
            DecompressQuaternion(quat1, pKeyFrame1->m_quatRotation);
            DecompressQuaternion(quat2, pKeyFrame2->m_quatRotation);
            rotation.Slerp(CQuaternion(quat1), CQuaternion(quat2), m_fTheta, m_fOOSinTheta, fAlpha);
            rotation.Scale(blendAmount);
        }
    }

    return hasLooped;
}

bool CAnimBlendNode::SetupKeyFrameCompressed()
{
    if (m_pSequence->GetNumKeyFrames() < 1)
        return false;

    m_iCurrentFrame = 1;
    m_iPreviousFrame = 0;

    if (m_pSequence->GetNumKeyFrames() == 1)
    {
        m_iCurrentFrame = 0;
        m_fTimeRemaining = 0.0f;
        CalcDeltasCompressed();
    }
    else
    {
        m_fTimeRemaining = DecompressKeyframeTimeFloat(m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame).m_fDeltaTime);
        CalcDeltasCompressed();
    }

    return true;
}

void CAnimBlendNode::CalcDeltasCompressed()
{
    if (m_pSequence->IsFlagSet(ABS_FLAG_HASROTATION))
    {
        const CCompressedAnimBlendKeyFrame* pKeyFrame = &m_pSequence->GetCompressedKeyFrame(m_iPreviousFrame);
        CCompressedAnimBlendKeyFrame* pKeyFrame2 = &m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame);
        QuaternionData quat1, quat2;

        DecompressQuaternion(quat1, pKeyFrame->m_quatRotation);
        DecompressQuaternion(quat2, pKeyFrame2->m_quatRotation);

        float fCosT = DotProduct(quat1, quat2);
        if (fCosT < 0.0f)
        {
            quat2.v[0] = -quat2.v[0];
            quat2.v[1] = -quat2.v[1];
            quat2.v[2] = -quat2.v[2];
            quat2.v[3] = -quat2.v[3];
            CompressQuaternion(pKeyFrame2->m_quatRotation, quat2);
        }

        InitSlerp(quat1, quat2, &m_fTheta, &m_fOOSinTheta);
    }
}

void CAnimBlendNode::GetCurrentTranslationCompressed(CVector& translation, float partialScale)
{
    translation = CVector(0.0f, 0.0f, 0.0f);

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CCompressedAnimBlendKeyFrame* pKeyFrame1 = &m_pSequence->GetCompressedKeyFrame(m_iPreviousFrame);
        const CCompressedAnimBlendKeyFrame* pKeyFrame2 = &m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame);

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            float fAlpha;

            if (pKeyFrame2->m_fDeltaTime != 0)
                fAlpha = (DecompressKeyframeTimeFloat(pKeyFrame2->m_fDeltaTime) - m_fTimeRemaining) / DecompressKeyframeTimeFloat(pKeyFrame2->m_fDeltaTime);
            else
                fAlpha = 0.0f;

            CVector trans1, trans2;
            DecompressAnimTranslationVector(trans1, pKeyFrame1->m_vecTranslation);
            DecompressAnimTranslationVector(trans2, pKeyFrame2->m_vecTranslation);
            translation = trans1 + (trans2 - trans1) * fAlpha;
            translation *= blendAmount;
        }
    }
}

void CAnimBlendNode::GetEndTranslationCompressed(CVector& translation, float partialScale)
{
    translation = CVector(0.0f, 0.0f, 0.0f);

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            DecompressAnimTranslationVector(translation, m_pSequence->GetCompressedKeyFrame(m_pSequence->GetNumKeyFrames() - 1).m_vecTranslation);
            translation *= blendAmount;
        }
    }
}
