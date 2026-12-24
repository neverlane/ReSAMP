#pragma once

#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Maths/Vector.h"

class CSimpleTransform
{
    CVector m_translate;
    float m_heading;

public:
    explicit CSimpleTransform(const CMatrix& m) : m_translate(m.tx, m.ty, m.tz)
    {
        m_heading = CMaths::ATan2(-m.xy, m.yy);
    }
    CSimpleTransform() : m_translate(0.0f, 0.0f, 0.0f), m_heading(0.0f) {}
    const CVector& GetTranslate() const
    {
        return m_translate;
    }
    void SetTranslate(float x, float y, float z)
    {
        m_translate.x = x;
        m_translate.y = y;
        m_translate.z = z;
    }
    CVector& GetTranslate()
    {
        return m_translate;
    }
    float GetHeading() const
    {
        return m_heading;
    }
    void SetHeading(float heading)
    {
        m_heading = heading;
    }
    CVector GetRight() const
    {
        return CVector(CMaths::Cos(m_heading), CMaths::Sin(m_heading), 0.0f);
    }
    void Invert(const CSimpleTransform& orig);
    CVector GetForward() const
    {
        return CVector(-CMaths::Sin(m_heading), CMaths::Cos(m_heading), 0.0f);
    }
    CVector GetUp() const
    {
        return CVector(0.0f, 0.0f, 1.0f);
    }
    void UpdateMatrix(CMatrix* pMatrix) const;
    void UpdateRwMatrix(rw::Matrix* pMatrix) const;
};

void TransformPoint(rw::V3d& result, const CSimpleTransform& t, const rw::V3d& v);
void TransformPoints(rw::V3d* pResult, int32 num, const CMatrix& m, const rw::V3d* pSource);
void TransformVectors(rw::V3d* pResult, int32 num, const CMatrix& m, const rw::V3d* pSource);

class CPlaceable
{
public:
    CSimpleTransform m_transform;
    CMatrix* m_pMat;
    CPlaceable();
    bool HasFullTransform() const
    {
        return m_pMat != NULL;
    }
    const CVector& GetPosition() const;
    CVector& GetPosition();
    bool IsWithinArea(float x1, float y1, float x2, float y2) const;
    bool IsWithinArea(float x1, float y1, float z1, float x2, float y2, float z2) const;
    static void InitMatrixArray();
    void AllocateStaticMatrix();
    void RemoveMatrix();
    float GetHeading() const
    {
        if (m_pMat)
            return CMaths::ATan2(-m_pMat->xy, m_pMat->yy);
        return m_transform.GetHeading();
    }
    void AllocateMatrix();
    bool HasFullTransform()
    {
        return m_pMat != NULL;
    }
    CVector GetRight() const
    {
        if (m_pMat)
            return m_pMat->GetRight();
        return m_transform.GetRight();
    }
    CVector GetUp() const
    {
        if (m_pMat)
            return m_pMat->GetUp();
        return m_transform.GetUp();
    }
    void SetOrientation(float ax, float ay, float az);
    void SetOrientation(const CVector&);
    CVector GetForward() const
    {
        if (m_pMat)
            return m_pMat->GetForward();
        return m_transform.GetForward();
    }
    float GetRoll() const
    {
        if (m_pMat)
        {
            float fRoll = m_pMat->GetRight().Magnitude2D();
            if (m_pMat->GetUp().z < 0.0f)
                fRoll *= -1.0f;
            return CMaths::ATan2(m_pMat->zx, fRoll);
        }
        return 0.0f;
    }
    CMatrix& GetMatrix()
    {
        if (!m_pMat)
        {
            AllocateMatrix();
            m_transform.UpdateMatrix(m_pMat);
        }
        return *m_pMat;
    }
    void SetPosition(const CVector& vec)
    {
        SetPosition(vec.x, vec.y, vec.z);
    }
    void SetHeading(float new_heading)
    {
        if (m_pMat)
            m_pMat->SetRotateZOnly(new_heading);
        else
            m_transform.SetHeading(new_heading);
    }
    // const callers read the matrix without allocating one
    const CMatrix& GetMatrix() const
    {
        return *m_pMat;
    }
    void TransformIntoWorldSpace(rw::V3d& result, const rw::V3d& vec) const
    {
        if (m_pMat)
            result = *m_pMat * vec;
        else
            TransformPoint(result, m_transform, vec);
    }
    rw::V3d TransformIntoWorldSpace(const rw::V3d& vec) const
    {
        rw::V3d v;
        if (m_pMat)
            v = *m_pMat * vec;
        else
            TransformPoint(v, m_transform, vec);
        return v;
    }
    virtual ~CPlaceable();
    void SetMatrix(const CMatrix& mat);
    void SetPosition(float x, float y, float z)
    {
        if (m_pMat)
        {
            m_pMat->tx = x;
            m_pMat->ty = y;
            m_pMat->tz = z;
        }
        else
            m_transform.SetTranslate(x, y, z);
    }
};

inline const CVector& CPlaceable::GetPosition() const
{
    if (m_pMat)
        return m_pMat->GetTranslate();
    return m_transform.GetTranslate();
}

inline CVector& CPlaceable::GetPosition()
{
    if (m_pMat)
        return m_pMat->GetTranslate();
    return m_transform.GetTranslate();
}

inline void CPlaceable::SetOrientation(float ax, float ay, float az)
{
    if (m_pMat)
    {
        CVector vec = GetPosition();
        m_pMat->SetRotate(ax, ay, az);
        m_pMat->Translate(vec.x, vec.y, vec.z);
    }
    else
        m_transform.SetHeading(az);
}

class CMatrixLink
{
public:
    CMatrix matrix;
    CPlaceable* pPlaceable;

private:
    CMatrixLink* m_pPrev;
    CMatrixLink* m_pNext;
    friend class CMatrixLinkList;

public:
    void Insert(CMatrixLink* pLink);
    void Remove();
    CMatrixLink* GetPrevious() const
    {
        return m_pPrev;
    }
    CMatrixLink* GetNext() const
    {
        return m_pNext;
    }
};

class CMatrixLinkList
{
public:
    CMatrixLink m_firstLink1;
    CMatrixLink m_lastLink1;
    CMatrixLink m_firstLink2;
    CMatrixLink m_lastLink2;
    CMatrixLink m_firstFreeLink;
    CMatrixLink m_lastFreeLink;
    CMatrixLink* m_pStore;
    CMatrixLinkList()
    {
        m_pStore = NULL;
    }
    void Init(int32 size);
    void Shutdown();
    CMatrixLink* AddToList1();
    CMatrixLink* AddToList2();
    void MoveToFreeList(CMatrixLink* pLink);
    void MoveToList2(CMatrixLink* pLink);
    CMatrixLink* GetLastInList1()
    {
        return &m_lastLink1;
    }
};
