#pragma once

#include "../_types.h"

#include <stddef.h>

template <typename T, int SIZE>
class CStore
{
public:
    CStore()
    {
        m_nextItem = 0;
    }
    void Init()
    {
        m_nextItem = 0;
    }
    // NULL when the store is full
    T* GetNextItem()
    {
        if (m_nextItem >= SIZE)
            return NULL;
        return &m_storeArray[m_nextItem++];
    }
    T& operator[](int32 i)
    {
        return m_storeArray[i];
    }
    void SetItemsUsed(int32 num)
    {
        m_nextItem = num;
    }
    void ForAllItemsUsed(void (T::*func)());
    T* FirstElement()
    {
        return m_storeArray;
    }

private:
    int32 m_nextItem;
    T m_storeArray[SIZE];
};

template <typename T, int SIZE>
inline void CStore<T, SIZE>::ForAllItemsUsed(void (T::*func)())
{
    for (int32 i = 0; i < m_nextItem; i++)
        (m_storeArray[i].*func)();
}
