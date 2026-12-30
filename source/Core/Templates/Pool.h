#pragma once

#include "../Threading/JobManager.h"
#include "../_types.h"

#include <stddef.h>

// a slot's flag byte: the top bit says it's free, the low seven count its reuses, and a handle (GetIndex) is the slot's
// index above that byte
#define POOL_FLAG_IS_FREE 0x80
#define POOL_FLAG_IS_FREE_SHIFT 7            // the free bit's number
#define POOL_FLAG_REFERENCE_MASK 0x7f
#define POOL_INDEX_SHIFT 8
#define POOL_INDEX_FLAGS_MASK 0xff

template <typename T, typename S>
class CPool
{
public:
    typedef T ReturnType;
    typedef uint8 StorageType[sizeof(S)];

protected:
    StorageType* m_aStorage;
    uint8* m_aFlags;
    int32 m_nSize;
    int32 m_nFreeIndex;

public:
    CPool(int32 nSize, const char* pName);
    ~CPool();
    static int32 GetStorageSize()
    {
        return sizeof(S);
    }
    int32 GetSize()
    {
        return m_nSize;
    }
    int32 GetNoOfUsedSpaces();
    int32 GetNoOfFreeSpaces()
    {
        return m_nSize - GetNoOfUsedSpaces();
    }
    void Flush();
    T* New();
    T* New(int32 index);
    void Delete(T* pT);
    T* GetAt(int32 index);            // a handle's item, NULL if its slot is another one's by now or the handle is no handle at all
    void SetNotFreeAt(int32 index);
    int32 GetIndex(T* pT);
    int32 GetJustIndex(T* pT);
    T* GetSlot(int32 index);
    bool GetIsFree(int32 index)
    {
        ASSERT(index >= 0 && index < m_nSize, "slot %d of %d", index, m_nSize);
        return m_aFlags[index] >> POOL_FLAG_IS_FREE_SHIFT;
    }
    int32 GetReference(int32 index)
    {
        return m_aFlags[index] & POOL_FLAG_REFERENCE_MASK;
    }
    bool IsValidPtr(T* pPtr);

protected:
    void SetIsFree(int32 index, bool bIsFree)
    {
        if (bIsFree)
            m_aFlags[index] |= POOL_FLAG_IS_FREE;
        else
            m_aFlags[index] &= ~POOL_FLAG_IS_FREE;
    }
    void SetReference(int32 index, int32 nReference)
    {
        m_aFlags[index] = (m_aFlags[index] & POOL_FLAG_IS_FREE) | (nReference & POOL_FLAG_REFERENCE_MASK);
    }
};

template <typename T, typename S>
inline CPool<T, S>::CPool(int32 nSize, const char* pName)
{
    m_aStorage = new StorageType[nSize];
    m_aFlags = new uint8[nSize];
    m_nSize = nSize;
    m_nFreeIndex = -1;
    for (int32 i = 0; i < nSize; i++)
    {
        SetIsFree(i, true);
        SetReference(i, 0);
    }
}

template <typename T, typename S>
inline CPool<T, S>::~CPool()
{
    Flush();
}

template <typename T, typename S>
inline int32 CPool<T, S>::GetNoOfUsedSpaces()
{
    int32 nNoOfUsedSpaces = 0;
    for (int32 i = 0; i < m_nSize; i++)
    {
        if (!GetIsFree(i))
            nNoOfUsedSpaces++;
    }
    return nNoOfUsedSpaces;
}

template <typename T, typename S>
inline void CPool<T, S>::Flush()
{
    if (m_nSize > 0)
    {
        delete[] m_aStorage;
        delete[] m_aFlags;
        m_aStorage = NULL;
        m_aFlags = NULL;
        m_nSize = 0;
        m_nFreeIndex = 0;
    }
}

template <typename T, typename S>
inline T* CPool<T, S>::New()
{
    ASSERT_NOT_IN_JOB();
    bool wrap = false;
    do
    {
        if (++m_nFreeIndex == m_nSize)
        {
            m_nFreeIndex = 0;
            if (wrap)
                return NULL;
            wrap = true;
        }
    }
    while (!GetIsFree(m_nFreeIndex));
    SetIsFree(m_nFreeIndex, false);
    SetReference(m_nFreeIndex, GetReference(m_nFreeIndex) + 1);
    return (T*)&m_aStorage[m_nFreeIndex];
}

template <typename T, typename S>
inline T* CPool<T, S>::New(int32 index)
{
    ASSERT_NOT_IN_JOB();
    StorageType* pT = &m_aStorage[index >> POOL_INDEX_SHIFT];
    SetNotFreeAt(index);
    return (T*)pT;
}

template <typename T, typename S>
inline void CPool<T, S>::Delete(T* pT)
{
    ASSERT_NOT_IN_JOB();
    ASSERT(IsValidPtr(pT), "not the pool's item, or a deleted one");
    int32 index = (int32)((StorageType*)pT - m_aStorage);
    SetIsFree(index, true);
    if (index < m_nFreeIndex)
        m_nFreeIndex = index;
}

template <typename T, typename S>
inline T* CPool<T, S>::GetSlot(int32 index)
{
    ASSERT(index >= 0 && index < m_nSize, "slot %d of %d", index, m_nSize);
    if (m_aFlags[index] & POOL_FLAG_IS_FREE)
        return NULL;
    return (T*)&m_aStorage[index];
}

template <typename T, typename S>
inline T* CPool<T, S>::GetAt(int32 index)
{
    // a negative one is above any size too
    uint32 slot = (uint32)(index >> POOL_INDEX_SHIFT);
    if (slot < (uint32)m_nSize && m_aFlags[slot] == (index & POOL_INDEX_FLAGS_MASK))
        return (T*)&m_aStorage[slot];
    return NULL;
}

template <typename T, typename S>
inline void CPool<T, S>::SetNotFreeAt(int32 index)
{
    SetIsFree(index >> POOL_INDEX_SHIFT, false);
    SetReference(index >> POOL_INDEX_SHIFT, index & POOL_FLAG_REFERENCE_MASK);

    // a full pool stops at the last slot, New goes round from it and finds nothing
    for (m_nFreeIndex = 0; m_nFreeIndex < m_nSize - 1 && !GetIsFree(m_nFreeIndex); m_nFreeIndex++)
        ;
}

template <typename T, typename S>
inline int32 CPool<T, S>::GetIndex(T* pT)
{
    int32 index = (int32)((StorageType*)pT - m_aStorage);
    return (index << POOL_INDEX_SHIFT) + m_aFlags[index];
}

template <typename T, typename S>
inline int32 CPool<T, S>::GetJustIndex(T* pT)
{
    int32 index = (int32)((StorageType*)pT - m_aStorage);
    return index;
}

template <typename T, typename S>
inline bool CPool<T, S>::IsValidPtr(T* pPtr)
{
    int32 index = (int32)((StorageType*)pPtr - m_aStorage);
    if (index < 0 || index >= m_nSize)
        return false;
    if (GetIsFree(index))
        return false;
    return true;
}
