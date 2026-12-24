#include "ItemList.h"

#include <stddef.h>

ListItem_c::ListItem_c()
{
    m_prev = NULL;
    m_next = NULL;
}

ListItem_c::~ListItem_c() {}

List_c::List_c()
{
    m_head = NULL;
    m_tail = NULL;
    m_numItems = 0;
}

List_c::~List_c() {}

int32 List_c::AddItem(ListItem_c* item)
{
    ListItem_c* headItem = m_head;

    m_head = item;
    item->m_prev = NULL;
    item->m_next = headItem;

    if (headItem)
        headItem->m_prev = item;
    else
        m_tail = item;

    return m_numItems++;
}

int32 List_c::RemoveItem(ListItem_c* item)
{
    ListItem_c* nextItem = item->m_next;
    ListItem_c* prevItem = item->m_prev;

    if (nextItem)
        nextItem->m_prev = prevItem;
    else
        m_tail = item->m_prev;

    if (prevItem)
        prevItem->m_next = nextItem;
    else
        m_head = item->m_next;

    return m_numItems--;
}

ListItem_c* List_c::RemoveHead()
{
    ListItem_c* returnPtr = NULL;

    if (m_head)
    {
        returnPtr = m_head;

        if (m_head == m_tail)
        {
            m_head = m_tail = NULL;
        }
        else
        {
            m_head = m_head->m_next;

            if (m_head)
                m_head->m_prev = NULL;
        }

        m_numItems--;

        return returnPtr;
    }

    return NULL;
}

int32 List_c::RemoveAll()
{
    m_head = NULL;
    m_tail = NULL;
    m_numItems = 0;

    return 0;
}

int32 List_c::GetNumItems()
{
    return m_numItems;
}

ListItem_c* List_c::GetPrev(ListItem_c* item)
{
    return item->m_prev;
}

ListItem_c* List_c::GetItemOffset(bool head, int32 offset)
{
    if (head)
    {
        ListItem_c* itemPtr = m_head;
        for (int32 i = 0; i < offset; i++)
        {
            if (itemPtr == NULL)
                return NULL;
            itemPtr = itemPtr->m_next;
        }
        return itemPtr;
    }
    else
    {
        ListItem_c* itemPtr = m_tail;
        for (int32 i = 0; i < offset; i++)
        {
            if (itemPtr == NULL)
                return NULL;
            itemPtr = itemPtr->m_prev;
        }
        return itemPtr;
    }
}
