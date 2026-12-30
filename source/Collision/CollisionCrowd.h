// the other players' peds between themselves, all of a frame's at once: their contacts are found and solved together before
// the collision passes, which then only test them against everything else
#pragma once

class CPhysical;

class CCollisionCrowd
{
public:
    static void Begin();
    static void End();
    static bool IsIn(CPhysical* pPhysical);
};
