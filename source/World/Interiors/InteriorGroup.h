#pragma once

#include "../../Core/Templates/ItemList.h"
#include "../../Core/_types.h"

class CEntity;
class CEntryExit;
class CVector;
class Interior_c;

// a group's interiors
#define MAX_GROUP_INTERIORS 8

// InteriorGroup_c::m_groupType (-1: none of these), which picks the peds and the animation block.
#define INTGROUP_HOUSE 0  // has a lounge: "int_house"
#define INTGROUP_SHOP 1   // a shop or off-licence: "int_shop"
#define INTGROUP_OFFICE 2 // "int_office"

class InteriorGroup_c : public ListItem_c
{
    CEntity* m_pEntity;
    int8 m_groupId;
    int8 m_groupType;
    int8 m_numInteriors;
    Interior_c* m_pInteriors[MAX_GROUP_INTERIORS];
    CEntryExit* m_pEntryExit;
    bool m_isVisible;
    bool m_lastIsVisible;
    bool m_animsReferenced;
    // InteriorManager_c sets up the groups
    friend class InteriorManager_c;

public:
    void Init(CEntity* pEntity, int32 groupId);
    void Exit();
    void Update();
    void AddInterior(Interior_c* pInterior);
    CEntity* GetEntity();

private:
    void Setup();
    void ReferenceAnims();
    void DereferenceAnims();
    bool ContainsInteriorType(int32 interiorType);
    void CalcIsVisible();
};
