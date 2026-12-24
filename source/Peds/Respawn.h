#pragma once

class CVector;

// the local player's death: some seconds later the ped is alive again at the respawn point, sa-mp spawns it from there
class CRespawn
{
public:
    static void SetPoint(const CVector& point, float heading);
    static void Update();
};
