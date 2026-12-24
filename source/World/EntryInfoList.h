#pragma once

#include <stddef.h>

class CEntryInfoNode;

class CEntryInfoList
{
protected:
    friend class CEntryInfoNode;
    CEntryInfoNode* m_pHead;

public:
    CEntryInfoList()
    {
        m_pHead = NULL;
    }
    ~CEntryInfoList()
    {
        Flush();
    }
    void Flush();
    CEntryInfoNode* GetHeadPtr()
    {
        return m_pHead;
    }
};
