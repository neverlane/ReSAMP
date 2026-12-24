#pragma once

#include "../Core/_types.h"

class CReference
{
public:
    CReference* pNext;
    void** ppReferenceAddress;
};

class CReferences
{
public:
    // 30000 references, not 3000. sa-mp's crowds of player peds (scanners, events, the ground they stand on)
    // ran the pool out, and then every register pruned the lists of each ped in the world first
    static const int32 NUM_REFERENCES = 30000;

    static CReference* pEmptyList;
    static CReference aRefs[NUM_REFERENCES];
    static void Init();
    static void RemoveReferencesToPlayer();
    static void PruneAllReferencesInWorld();
};
