#include "Placeable.h"

CMatrix gDummyMatrix(1.0f);

void CMatrixLink::Insert(CMatrixLink* pLink)
{
    pLink->m_pNext = m_pNext;
    m_pNext->m_pPrev = pLink;
    pLink->m_pPrev = this;
    m_pNext = pLink;
}

void CMatrixLink::Remove()
{
    m_pNext->m_pPrev = m_pPrev;
    m_pPrev->m_pNext = m_pNext;
}

void CMatrixLinkList::Init(int32 size)
{
    m_pStore = new CMatrixLink[size];

    m_firstLink1.m_pNext = &m_lastLink1;
    m_lastLink1.m_pPrev = &m_firstLink1;
    m_firstLink2.m_pNext = &m_lastLink2;
    m_lastLink2.m_pPrev = &m_firstLink2;
    m_firstFreeLink.m_pNext = &m_lastFreeLink;
    m_lastFreeLink.m_pPrev = &m_firstFreeLink;

    while (size--)
        m_firstFreeLink.Insert(&m_pStore[size]);
}

void CMatrixLinkList::Shutdown()
{
    delete[] m_pStore;
    m_pStore = NULL;
}

CMatrixLink* CMatrixLinkList::AddToList1()
{
    CMatrixLink* pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink != &m_lastFreeLink)
    {
        pNewLink->Remove();
        m_firstLink1.Insert(pNewLink);
        return pNewLink;
    }
    return NULL;
}

CMatrixLink* CMatrixLinkList::AddToList2()
{
    CMatrixLink* pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink != &m_lastFreeLink)
    {
        pNewLink->Remove();
        m_firstLink2.Insert(pNewLink);
        return pNewLink;
    }
    return NULL;
}

void CMatrixLinkList::MoveToList2(CMatrixLink* pLink)
{
    pLink->Remove();
    m_firstLink2.Insert(pLink);
}

void CMatrixLinkList::MoveToFreeList(CMatrixLink* pLink)
{
    pLink->Remove();
    m_firstFreeLink.Insert(pLink);
}

CMatrixLinkList gMatrixList;

void TransformPoint(rw::V3d& result, const CSimpleTransform& t, const rw::V3d& v)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y + t.GetTranslate().x;
    result.y = s * v.x + c * v.y + t.GetTranslate().y;
    result.z = v.z + t.GetTranslate().z;
}

// optimisation: straight from the matrix, no copy into an rw matrix first
void TransformVectors(rw::V3d* pResult, int32 num, const CMatrix& m, const rw::V3d* pSource)
{
    while (num--)
    {
        const rw::V3d v = *pSource++;
        pResult->x = m.xx * v.x + m.xy * v.y + m.xz * v.z;
        pResult->y = m.yx * v.x + m.yy * v.y + m.yz * v.z;
        pResult->z = m.zx * v.x + m.zy * v.y + m.zz * v.z;
        pResult++;
    }
}

void TransformPoints(rw::V3d* pResult, int32 num, const CMatrix& m, const rw::V3d* pSource)
{
    while (num--)
    {
        const rw::V3d v = *pSource++;
        pResult->x = m.xx * v.x + m.xy * v.y + m.xz * v.z + m.tx;
        pResult->y = m.yx * v.x + m.yy * v.y + m.yz * v.z + m.ty;
        pResult->z = m.zx * v.x + m.zy * v.y + m.zz * v.z + m.tz;
        pResult++;
    }
}

void CSimpleTransform::UpdateRwMatrix(rw::Matrix* pMatrix) const
{
    float c = CMaths::Cos(m_heading);
    float s = CMaths::Sin(m_heading);
    pMatrix->right.x = c;
    pMatrix->right.y = s;
    pMatrix->right.z = 0.0f;
    pMatrix->up.x = -s;
    pMatrix->up.y = c;
    pMatrix->up.z = 0.0f;
    pMatrix->at.x = 0.0f;
    pMatrix->at.y = 0.0f;
    pMatrix->at.z = 1.0f;
    pMatrix->pos.x = m_translate.x;
    pMatrix->pos.y = m_translate.y;
    pMatrix->pos.z = m_translate.z;
    pMatrix->update();
}

void CSimpleTransform::UpdateMatrix(CMatrix* pMatrix) const
{
    pMatrix->SetTranslate(m_translate);
    pMatrix->SetRotateZOnly(m_heading);
}

CPlaceable::CPlaceable()
{
    m_pMat = NULL;
}

void CSimpleTransform::Invert(const CSimpleTransform& orig)
{
    float c = CMaths::Cos(orig.m_heading);
    float s = CMaths::Sin(orig.m_heading);
    m_translate.x = -c * orig.m_translate.x - s * orig.m_translate.y;
    m_translate.y = orig.m_translate.x * s - orig.m_translate.y * c;
    m_translate.z = -orig.m_translate.z;
    m_heading = -orig.m_heading;
}

void CPlaceable::SetMatrix(const CMatrix& mat)
{
    if (!m_pMat)
    {
        if (mat.zz == 1.0f)
        {
            m_transform = CSimpleTransform(mat);
            return;
        }
        AllocateMatrix();
    }
    *m_pMat = mat;
}

bool CPlaceable::IsWithinArea(float x1, float y1, float x2, float y2) const
{
    float temp_float;
    CVector posn = GetPosition();
    if (x1 > x2)
    {
        temp_float = x1;
        x1 = x2;
        x2 = temp_float;
    }
    if (y1 > y2)
    {
        temp_float = y1;
        y1 = y2;
        y2 = temp_float;
    }
    return posn.x >= x1 && posn.x <= x2 && posn.y >= y1 && posn.y <= y2;
}

bool CPlaceable::IsWithinArea(float x1, float y1, float z1, float x2, float y2, float z2) const
{
    float temp_float;
    CVector posn = GetPosition();
    if (x1 > x2)
    {
        temp_float = x1;
        x1 = x2;
        x2 = temp_float;
    }
    if (y1 > y2)
    {
        temp_float = y1;
        y1 = y2;
        y2 = temp_float;
    }
    if (z1 > z2)
    {
        temp_float = z1;
        z1 = z2;
        z2 = temp_float;
    }
    return posn.x >= x1 && posn.x <= x2 && posn.y >= y1 && posn.y <= y2 && posn.z >= z1 && posn.z <= z2;
}

void CPlaceable::InitMatrixArray()
{
    // sa-mp's GameIncreasePoolLimits: 20000 matrices instead of 900
    gMatrixList.Init(20000);
}

CPlaceable::~CPlaceable()
{
    if (m_pMat)
    {
        RemoveMatrix();
    }
    m_pMat = &gDummyMatrix;
}
void CPlaceable::AllocateStaticMatrix()
{
    if (m_pMat)
    {
        gMatrixList.MoveToList2((CMatrixLink*)m_pMat);
        return;
    }
    CMatrixLink* pLink = gMatrixList.AddToList2();
    if (!pLink)
    {
        pLink = gMatrixList.GetLastInList1()->GetPrevious();
        pLink->pPlaceable->RemoveMatrix();
        pLink = gMatrixList.AddToList2();
    }
    pLink->pPlaceable = this;
    m_pMat = &pLink->matrix;
}

void CPlaceable::AllocateMatrix()
{
    if (m_pMat)
        return;

    CMatrixLink* pLink = gMatrixList.AddToList1();
    if (!pLink)
    {
        pLink = gMatrixList.GetLastInList1()->GetPrevious();
        pLink->pPlaceable->RemoveMatrix();
        pLink = gMatrixList.AddToList1();
    }
    pLink->pPlaceable = this;
    m_pMat = &pLink->matrix;
}

void CPlaceable::RemoveMatrix()
{
    CMatrixLink* pLink = (CMatrixLink*)m_pMat;
    m_transform = CSimpleTransform(*m_pMat);
    m_pMat = NULL;
    pLink->pPlaceable = NULL;
    gMatrixList.MoveToFreeList(pLink);
}
