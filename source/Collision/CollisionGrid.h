// optimisation: the collision passes' ped and vehicle lists, through their bound spheres. A sector's lists held every ped
// and car of a crowd, and each CheckCollision and ProcessShift walked all of them for the few its bound sphere
// touches. This gives those of a list that can touch a sphere, in the list's own order, so the passes see the same
// entities in the same order as the walk
#pragma once

#include "../Core/Maths/Vector.h"

class CEntity;
class CPhysical;
class CPtrList;
class CPtrListDoubleLink;

class CCollisionGrid
{
public:
    // around the collision passes in CWorld::Process: peds and vehicles only move there when they're processed or a
    // hit takes their move back, and each is put back with Update
    static void Begin();
    static void End();
    static void Update(CEntity* pEntity);
    static bool IsActive()
    {
        return ms_bActive;
    }
    // the peds (or vehicles) of pList that are near the sphere, ordered as the list is (latest added first), with
    // those whose m_pNOCollisionVehicle ties them to pThis whether near or not: the walk lets that go when the two
    // don't touch. Returns how many
    static int32 FindInList(CPhysical* pThis, const CVector& centre, float radius, CPtrListDoubleLink* pList, bool bVehicles, CEntity** apFound, int32 nMaxFound);

    // optimisation: a sector's buildings or objects near the sphere, in the list's order, from an array of their bounds
    // kept until the list changes. With them those tied by m_pNOCollisionVehicle, as FindInList has.
    // Returns how many, -1 when they don't fit
    static int32 FindNearInSector(CPhysical* pThis, const CVector& centre, float radius, CPtrList* pList, CEntity** apFound, int32 nMaxFound);
    // an object was added, will be removed, got another model or a tie by m_pNOCollisionVehicle: the bounds of the lists
    // it's in are made again
    static void ObjectChanged(CPhysical* pObject);
    static void ObjectMoved(CPhysical* pObject);                     // it was only moved, within its sectors
    static const uint32& GetChangeCount(CPtrList* pList);            // how many times that happened to a list, good until End

    // optimisation: most of the buildings whose bound sphere a ped or a vehicle touches have nothing anywhere near it, and
    // each pass tested them all to find that out. it's found out for a sphere grown around the one that moves, and again
    // only when it gets out of that or the buildings or their collision change
    static bool IsNothingNear(CPhysical* pThis, CEntity* pBuilding);
    static void BuildingsChanged();

private:
    static bool ms_bActive;
};
