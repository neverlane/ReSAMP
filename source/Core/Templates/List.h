#pragma once

#include <stddef.h>

struct ListLink
{
    ListLink* pNext;
    ListLink* pPrev;
};
typedef struct ListLink ListLink;

inline void ClearListLink(ListLink* pLink)
{
    pLink->pNext = NULL;
    pLink->pPrev = NULL;
}

inline void AddListLink(ListLink* pLink, ListLink* pNewLink)
{
    if (pLink->pNext)
        pLink->pNext->pPrev = pNewLink;
    pNewLink->pNext = pLink->pNext;
    pNewLink->pPrev = pLink;
    pLink->pNext = pNewLink;
}

inline void RemoveListLink(ListLink* pLink)
{
    if (pLink->pPrev)
        pLink->pPrev->pNext = pLink->pNext;
    if (pLink->pNext)
        pLink->pNext->pPrev = pLink->pPrev;
    ClearListLink(pLink);
}
