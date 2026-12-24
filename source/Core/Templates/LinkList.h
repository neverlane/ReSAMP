#pragma once

#include "../_types.h"

#include <stddef.h>

template <typename T>
class CLinkList;

template <typename T>
class CLink
{
public:
    void Insert(CLink<T>* pLink);
    void Remove();
    CLink<T>* GetPrevious() const
    {
        return m_pPrev;
    }
    CLink<T>* GetNext() const
    {
        return m_pNext;
    }
    T item;

private:
    friend class CLinkList<T>;
    CLink<T>* m_pPrev;
    CLink<T>* m_pNext;
};

template <typename T>
class CLinkList
{
public:
    CLinkList()
    {
        m_pStore = NULL;
    }
    void Init(int32 size);
    void Shutdown();
    void Clear();
    CLink<T>* Insert(const T& item);
    CLink<T>* InsertSorted(const T& item);
    void Remove(CLink<T>* pLink);
    CLink<T>* GetFirst()
    {
        return &m_firstLink;
    }
    CLink<T>* GetLast()
    {
        return &m_lastLink;
    }

private:
    CLink<T> m_firstLink;
    CLink<T> m_lastLink;
    CLink<T> m_firstFreeLink;
    CLink<T> m_lastFreeLink;
    CLink<T>* m_pStore;
};

template <typename T>
inline void CLink<T>::Insert(CLink<T>* pLink)
{
    pLink->m_pNext = m_pNext;
    m_pNext->m_pPrev = pLink;
    pLink->m_pPrev = this;
    m_pNext = pLink;
}

template <typename T>
inline void CLink<T>::Remove()
{
    m_pNext->m_pPrev = m_pPrev;
    m_pPrev->m_pNext = m_pNext;
}

template <typename T>
inline void CLinkList<T>::Init(int32 size)
{
    m_pStore = new CLink<T>[size];
    m_firstLink.m_pNext = &m_lastLink;
    m_lastLink.m_pPrev = &m_firstLink;
    m_firstFreeLink.m_pNext = &m_lastFreeLink;
    m_lastFreeLink.m_pPrev = &m_firstFreeLink;
    while (size--)
        m_firstFreeLink.Insert(&m_pStore[size]);
}

template <typename T>
inline void CLinkList<T>::Shutdown()
{
    delete[] m_pStore;
    m_pStore = NULL;
}

template <typename T>
inline void CLinkList<T>::Clear()
{
    CLink<T>* pLink = m_firstLink.m_pNext;
    while (pLink != &m_lastLink)
    {
        Remove(pLink);
        pLink = m_firstLink.m_pNext;
    }
}

template <typename T>
inline CLink<T>* CLinkList<T>::Insert(const T& item)
{
    CLink<T>* pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink != &m_lastFreeLink)
    {
        pNewLink->item = item;
        pNewLink->Remove();
        m_firstLink.Insert(pNewLink);
        return pNewLink;
    }
    return NULL;
}

template <typename T>
inline CLink<T>* CLinkList<T>::InsertSorted(const T& item)
{
    CLink<T>* pLink;
    for (pLink = m_firstLink.m_pNext; pLink != &m_lastLink; pLink = pLink->m_pNext)
    {
        if (pLink->item >= item)
            break;
    }
    CLink<T>* pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink != &m_lastFreeLink)
    {
        pNewLink->item = item;
        pNewLink->Remove();
        pLink->m_pPrev->Insert(pNewLink);
        return pNewLink;
    }
    return NULL;
}

template <typename T>
inline void CLinkList<T>::Remove(CLink<T>* pLink)
{
    pLink->Remove();
    m_firstFreeLink.Insert(pLink);
}
