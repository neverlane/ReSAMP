#include "TempColModels.h"

#include "../ModelInfo/PedModelInfo.h"
#include "../World/Game.h"
#include "ColModel.h"
#include "SurfaceTable.h"

CColModel CTempColModels::ms_colModelBBox;
CColModel CTempColModels::ms_colModelPed1;
CColModel CTempColModels::ms_colModelPed2;
CColModel CTempColModels::ms_colModelDoor1;
CColModel CTempColModels::ms_colModelBumper1;
CColModel CTempColModels::ms_colModelPanel1;
CColModel CTempColModels::ms_colModelBonnet1;
CColModel CTempColModels::ms_colModelBoot1;
CColModel CTempColModels::ms_colModelWheel1;
CColModel CTempColModels::ms_colModelBodyPart1;
CColModel CTempColModels::ms_colModelBodyPart2;
CColModel CTempColModels::ms_colModelWeapon;

void CTempColModels::Initialise()
{
    CCollisionData* pColData;

    ms_colModelBBox.GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelBBox.GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelBBox.m_level = LEVEL_GENERIC;

    ms_colModelPed1.AllocateData(3, 0, 2, 0, 0, false);
    pColData = ms_colModelPed1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.0f, 0.8f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_LEG, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.0f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_MID, 255);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.0f, 1.6f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_HEAD, 255);
    pColData->m_pLineArray[0].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, -1.0f));
    pColData->m_pLineArray[1].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 1.0f));
    pColData->m_nNoOfLines = 0;
    ms_colModelPed1.GetBoundSphere().Set(1.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPed1.GetBoundBox().Set(CVector(-0.35f, -0.35f, -1.0f), CVector(0.35f, 0.35f, 0.95f));
    ms_colModelPed1.m_level = LEVEL_GENERIC;

    ms_colModelPed2.AllocateData(9, 0, 2, 0, 0, false);
    pColData = ms_colModelPed2.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.0f, 0.8f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_LEG, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.0f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_MID, 255);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.0f, 1.6f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_HEAD, 255);
    pColData->m_pSphereArray[3].Set(0.13f, CVector(0.18f, 0.35f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_R, 255);
    pColData->m_pSphereArray[4].Set(0.13f, CVector(0.18f, 0.5f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_R, 255);
    pColData->m_pSphereArray[5].Set(0.13f, CVector(-0.18f, 0.35f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_L, 255);
    pColData->m_pSphereArray[6].Set(0.13f, CVector(-0.18f, 0.5f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_L, 255);
    pColData->m_pSphereArray[7].Set(0.2f, CVector(0.0f, 0.5f, 1.45f - 1.0f), SURFACE_TYPE_PED, PED_SPHERE_LEG_R, 255);
    pColData->m_pSphereArray[8].Set(0.35f, CVector(0.0f, 0.55f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_SPHERE_MIDSECTION, 255);
    pColData->m_pLineArray[0].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, -1.0f));
    pColData->m_pLineArray[1].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 1.0f));
    pColData->m_nNoOfLines = 0;
    ms_colModelPed2.GetBoundSphere().Set(1.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPed2.GetBoundBox().Set(CVector(-0.35f, -0.35f, -1.0f), CVector(0.35f, 0.9f, 0.95f));
    ms_colModelPed2.m_level = LEVEL_GENERIC;

    ms_colModelDoor1.AllocateData(3, 0, 0, 0, 0, false);
    pColData = ms_colModelDoor1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.0f, -0.25f, -0.35f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.0f, -0.95f, -0.35f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.25f, CVector(0.0f, -0.6f, 0.25f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelDoor1.GetBoundSphere().Set(1.5f, CVector(0.0f, -0.6f, 0.0f));
    ms_colModelDoor1.GetBoundBox().Set(CVector(-0.3f, 0.0f, -0.6f), CVector(0.3f, -1.2f, 0.6f));
    ms_colModelDoor1.m_level = LEVEL_GENERIC;

    ms_colModelBumper1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBumper1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.85f, -0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.4f, 0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.15f, CVector(-0.4f, 0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.15f, CVector(-0.85f, -0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBumper1.GetBoundSphere().Set(2.2f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelBumper1.GetBoundBox().Set(CVector(-1.2f, -0.3f, -0.2f), CVector(1.2f, 0.3f, 0.2f));
    ms_colModelBumper1.m_level = LEVEL_GENERIC;

    ms_colModelPanel1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelPanel1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.15f, 0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.15f, -0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.15f, CVector(-0.15f, -0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.15f, CVector(-0.15f, 0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelPanel1.GetBoundSphere().Set(1.4f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPanel1.GetBoundBox().Set(CVector(-0.3f, -0.6f, -0.15f), CVector(0.3f, 0.6f, 0.15f));
    ms_colModelPanel1.m_level = LEVEL_GENERIC;

    ms_colModelBonnet1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBonnet1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(-0.4f, 0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(-0.4f, 0.9f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.2f, CVector(0.4f, 0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.2f, CVector(0.4f, 0.9f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBonnet1.GetBoundSphere().Set(1.7f, CVector(0.0f, 0.5f, 0.0f));
    ms_colModelBonnet1.GetBoundBox().Set(CVector(-0.7f, -0.2f, -0.3f), CVector(0.7f, 1.2f, 0.3f));
    ms_colModelBonnet1.m_level = LEVEL_GENERIC;

    ms_colModelBoot1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBoot1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(-0.4f, -0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(-0.4f, -0.6f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.2f, CVector(0.4f, -0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.2f, CVector(0.4f, -0.6f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBoot1.GetBoundSphere().Set(1.4f, CVector(0.0f, -0.4f, 0.0f));
    ms_colModelBoot1.GetBoundBox().Set(CVector(-0.7f, -0.9f, -0.3f), CVector(0.7f, 0.2f, 0.3f));
    ms_colModelBoot1.m_level = LEVEL_GENERIC;

    ms_colModelWheel1.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelWheel1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(-0.3f, 0.0f, 0.0f), SURFACE_TYPE_WHEELBASE, 0, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.3f, 0.0f, 0.0f), SURFACE_TYPE_WHEELBASE, 0, 255);
    ms_colModelWheel1.GetBoundSphere().Set(1.4f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelWheel1.GetBoundBox().Set(CVector(-0.7f, -0.4f, -0.4f), CVector(0.7f, 0.4f, 0.4f));
    ms_colModelWheel1.m_level = LEVEL_GENERIC;

    ms_colModelBodyPart1.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelBodyPart1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(0.0f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(0.8f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    ms_colModelBodyPart1.GetBoundSphere().Set(0.7f, CVector(0.4f, 0.0f, 0.0f));
    ms_colModelBodyPart1.GetBoundBox().Set(CVector(-0.3f, -0.3f, -0.3f), CVector(1.1f, 0.3f, 0.3f));
    ms_colModelBodyPart1.m_level = LEVEL_GENERIC;

    ms_colModelBodyPart2.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelBodyPart2.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.0f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.5f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    ms_colModelBodyPart2.GetBoundSphere().Set(0.5f, CVector(0.25f, 0.0f, 0.0f));
    ms_colModelBodyPart2.GetBoundBox().Set(CVector(-0.2f, -0.2f, -0.2f), CVector(0.7f, 0.2f, 0.2f));
    ms_colModelBodyPart2.m_level = LEVEL_GENERIC;

    ms_colModelWeapon.SetBoundRadius(0.25f);
    ms_colModelWeapon.SetBoundBoxMin(CVector(-0.25f, -0.25f, -0.25f));
    ms_colModelWeapon.SetBoundBoxMax(CVector(0.25f, 0.25f, 0.25f));
}

void CTempColModels::Shutdown()
{
    ms_colModelBBox.RemoveCollisionVolumes();
    ms_colModelPed1.RemoveCollisionVolumes();
    ms_colModelPed2.RemoveCollisionVolumes();
    ms_colModelDoor1.RemoveCollisionVolumes();
    ms_colModelBumper1.RemoveCollisionVolumes();
    ms_colModelPanel1.RemoveCollisionVolumes();
    ms_colModelBonnet1.RemoveCollisionVolumes();
    ms_colModelBoot1.RemoveCollisionVolumes();
    ms_colModelWheel1.RemoveCollisionVolumes();
    ms_colModelBodyPart1.RemoveCollisionVolumes();
    ms_colModelBodyPart2.RemoveCollisionVolumes();
    ms_colModelWeapon.RemoveCollisionVolumes();
}
