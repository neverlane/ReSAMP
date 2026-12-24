// what the server makes under ids of its own: a slot an id, up to SIZE of them. A slot is zeroed when it's taken and
// when it's freed, so T has to be fine with that
#pragma once

#include "../_types.h"

#include <string.h>

template <typename T, int32 SIZE>
class CNetPool
{
protected:
    T m_aSlots[SIZE];
    bool m_aSlotStates[SIZE];
    int32 m_nLastId;

    CNetPool()
    {
        memset((void*)m_aSlots, 0, sizeof(m_aSlots));
        memset(m_aSlotStates, 0, sizeof(m_aSlotStates));
        m_nLastId = -1;
    }
    // an unused id's slot, in use from here on
    T* TakeSlot(int32 id)
    {
        memset((void*)&m_aSlots[id], 0, sizeof(T));
        m_aSlotStates[id] = true;
        if (id > m_nLastId)
            m_nLastId = id;
        return &m_aSlots[id];
    }
    void FreeSlot(int32 id)
    {
        memset((void*)&m_aSlots[id], 0, sizeof(T));
        m_aSlotStates[id] = false;
        while (m_nLastId >= 0 && !m_aSlotStates[m_nLastId])
            m_nLastId--;
    }

public:
    bool GetSlotState(int32 id) const
    {
        return (uint32)id < (uint32)SIZE && m_aSlotStates[id];
    }
    // NULL when the id isn't in use
    T* GetSlot(int32 id)
    {
        return GetSlotState(id) ? &m_aSlots[id] : NULL;
    }
    // the highest id in use, -1 when there's none
    int32 GetLastId() const
    {
        return m_nLastId;
    }
};
