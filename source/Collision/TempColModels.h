#pragma once

class CColModel;

#define NUM_CUTOBJ_COLMODELS 20

class CTempColModels
{
public:
    static CColModel ms_colModelBBox;
#ifdef _WIN32
    alignas(4)
#endif
    static CColModel ms_colModelCutObj[NUM_CUTOBJ_COLMODELS];
    static CColModel ms_colModelPed1;
    static CColModel ms_colModelPed2;
    static CColModel ms_colModelDoor1;
    static CColModel ms_colModelBumper1;
    static CColModel ms_colModelPanel1;
    static CColModel ms_colModelBonnet1;
    static CColModel ms_colModelBoot1;
    static CColModel ms_colModelWheel1;
    static CColModel ms_colModelBodyPart1;
    static CColModel ms_colModelBodyPart2;
    static CColModel ms_colModelWeapon;

    static void Initialise();
    static void Shutdown();
};
