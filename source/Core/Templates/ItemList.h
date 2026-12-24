#pragma once

#include "../_types.h"

class ListItem_c
{
    ListItem_c* m_prev;
    ListItem_c* m_next;

public:
    ListItem_c();
    ~ListItem_c();

    // List_c's inline accessors read m_next
    friend class List_c;
};

class List_c
{
    ListItem_c* m_head;
    ListItem_c* m_tail;
    int32 m_numItems;

public:
    List_c();
    ~List_c();
    int32 AddItem(ListItem_c* item);
    int32 RemoveItem(ListItem_c* item);
    ListItem_c* RemoveHead();
    int32 RemoveAll();
    int32 GetNumItems();
    ListItem_c* GetHead()
    {
        return m_head;
    }
    ListItem_c* GetNext(ListItem_c* item)
    {
        return item->m_next;
    }
    ListItem_c* GetPrev(ListItem_c* item);
    ListItem_c* GetItemOffset(bool head, int32 offset);
};
