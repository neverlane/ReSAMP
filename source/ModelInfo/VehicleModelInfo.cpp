#include "VehicleModelInfo.h"

#include "../Animation/AnimManager.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../ModLoader/DataMerge.h"
#include "../Peds/Player.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/Pipes/CarFXRenderer.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/NodeNamePlugin.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Weather/Weather.h"
#include "AtomicModelInfo.h"
#include "ClumpModelInfo.h"
#include "HierarchyIds.h"
#include "ModelIds.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"

#include <ctype.h>
#include <math.h>
#include <new>
#include <stdio.h>
#include <string.h>

int8 CVehicleModelInfo::ms_compsToUse[2] = {-2, -2};

CPool<CVehicleModelInfo::CVehicleStructure, CVehicleModelInfo::CVehicleStructure>* CVehicleModelInfo::CVehicleStructure::m_pInfoPool;

rw::SurfaceProperties gLightSurfProps = {16.0f, 0.0f, 0.0f};

static RwObjectNameIdAssocation carIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR | VEHCOMP_TOP},
    {"door_rr_dummy", CAR_DOOR_RR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR | VEHCOMP_TOP},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR | VEHCOMP_TOP},
    {"door_lr_dummy", CAR_DOOR_LR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR | VEHCOMP_TOP},
    {"bump_front_dummy", CAR_BUMPFRONT, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", CAR_BUMPREAR, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", CAR_WING_RF, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", CAR_WING_LF, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", CAR_BONNET, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", CAR_BOOT, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR | VEHCOMP_TOP},
    {"windscreen_dummy", CAR_WINDSCREEN, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"exhaust_ok", CAR_EXHAUST, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", CAR_MISC_A, 0},
    {"misc_b", CAR_MISC_B, 0},
    {"misc_c", CAR_MISC_C, 0},
    {"misc_d", CAR_MISC_D, 0},
    {"misc_e", CAR_MISC_E, 0},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"ug_bonnet", VEH_UPGRADE_BONNET, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_left", VEH_UPGRADE_BONNET_LEFT, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_right", VEH_UPGRADE_BONNET_RIGHT, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_dam", VEH_UPGRADE_BONNET_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_left_dam", VEH_UPGRADE_BONNET_LEFT_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_right_dam", VEH_UPGRADE_BONNET_RIGHT_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_spoiler", VEH_UPGRADE_SPOILER, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_spoiler_dam", VEH_UPGRADE_SPOILER_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_wing_left", VEH_UPGRADE_WING_LEFT, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_wing_right", VEH_UPGRADE_WING_RIGHT, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_frontbullbar", VEH_UPGRADE_FRONTBULLBAR, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_backbullbar", VEH_UPGRADE_BACKBULLBAR, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_lights", VEH_UPGRADE_FRONTLIGHTS, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_lights_dam", VEH_UPGRADE_FRONTLIGHTS_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_roof", VEH_UPGRADE_ROOF, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_nitro", VEH_UPGRADE_NITRO, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation planeIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_rr_dummy", CAR_DOOR_RR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_lr_dummy", CAR_DOOR_LR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"static_prop", PLANE_STATIC_PROP, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA},
    {"moving_prop", PLANE_MOVING_PROP, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA},
    {"static_prop2", PLANE_STATIC_PROP2, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA},
    {"moving_prop2", PLANE_MOVING_PROP2, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA},
    {"rudder", PLANE_RUDDER, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevator_l", PLANE_ELEVATOR_L, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevator_r", PLANE_ELEVATOR_R, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"aileron_l", PLANE_AILERON_L, VEHCOMP_DAMAGEABLE},
    {"aileron_r", PLANE_AILERON_R, VEHCOMP_DAMAGEABLE},
    {"gear_l", PLANE_GEAR_L, 0},
    {"gear_r", PLANE_GEAR_R, 0},
    {"misc_a", PLANE_MISC_A, 0},
    {"misc_b", PLANE_MISC_B, 0},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"aileron_pos", PLANE_AILERON_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"elevator_pos", PLANE_ELEVATOR_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"rudder_pos", PLANE_RUDDER_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"wingtip_pos", PLANE_WINGTIP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation heliIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FRONTDOOR | VEHCOMP_DONTCULL},
    {"door_rr_dummy", CAR_DOOR_RR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_REARDOOR | VEHCOMP_DONTCULL},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FRONTDOOR | VEHCOMP_DONTCULL},
    {"door_lr_dummy", CAR_DOOR_LR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_REARDOOR | VEHCOMP_DONTCULL},
    {"static_rotor", HELI_STATIC_ROTOR, VEHCOMP_DAMAGEABLE | VEHCOMP_ALPHA},
    {"moving_rotor", HELI_MOVING_ROTOR, VEHCOMP_DAMAGEABLE | VEHCOMP_ALPHA},
    {"static_rotor2", HELI_STATIC_ROTOR2, VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT},
    {"moving_rotor2", HELI_MOVING_ROTOR2, VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT | VEHCOMP_ALPHA},
    {"rudder", HELI_RUDDER, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevators", HELI_ELEVATORS, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", HELI_MISC_A, VEHCOMP_DAMAGEABLE},
    {"misc_b", HELI_MISC_B, VEHCOMP_DAMAGEABLE},
    {"misc_c", HELI_MISC_C, VEHCOMP_DAMAGEABLE},
    {"misc_d", HELI_MISC_D, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation truckIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", CAR_DOOR_RR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", CAR_DOOR_LR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"bump_front_dummy", CAR_BUMPFRONT, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", CAR_BUMPREAR, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", CAR_WING_RF, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", CAR_WING_LF, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", CAR_BONNET, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", CAR_BOOT, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"windscreen_dummy", CAR_WINDSCREEN, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"transmission_f", TRUCK_TRANSMISSION_F, 0},
    {"transmission_r", TRUCK_TRANSMISSION_R, 0},
    {"loadbay", TRUCK_LOADBAY, VEHCOMP_DAMAGEABLE},
    {"misc_a", TRUCK_MISC_A, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation quadIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", CAR_DOOR_RR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", CAR_DOOR_LR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"body_front_dummy", QUAD_BODY_F, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"body_rear_dummy", QUAD_BODY_R, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"suspension_rf", QUAD_SUSPENSION_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"suspension_lf", QUAD_SUSPENSION_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"rear_axle", QUAD_REAR_AXLE, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"handlebars", QUAD_HANDLEBARS, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"misc_a", QUAD_MISC_A, VEHCOMP_DAMAGEABLE},
    {"misc_b", QUAD_MISC_B, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation boatIds[] = {
    {"boat_moving_hi", BOAT_MOVING, 0},
    {"boat_rudder_hi", BOAT_RUDDER, 0},
    {"boat_flap_left", BOAT_FLAP_LEFT, 0},
    {"boat_flap_right", BOAT_FLAP_RIGHT, 0},
    {"boat_rearflap_left", BOAT_REARFLAP_LEFT, 0},
    {"boat_rearflap_right", BOAT_REARFLAP_RIGHT, 0},
    {"static_prop", BOAT_STATIC_PROP, VEHCOMP_REAR},
    {"moving_prop", BOAT_MOVING_PROP, VEHCOMP_REAR | VEHCOMP_ALPHA},
    {"static_prop2", BOAT_STATIC_PROP2, VEHCOMP_REAR},
    {"moving_prop2", BOAT_MOVING_PROP2, VEHCOMP_REAR | VEHCOMP_ALPHA},
    {"windscreen_hi_ok", BOAT_WINDSCREEN, VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"ped_frontseat", BOAT_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation trainIds[] = {
    {"door_lf_dummy", TRAIN_DOORLHS, VEHCOMP_DAMAGEABLE | VEHCOMP_LEFT},
    {"door_rf_dummy", TRAIN_DOORRHS, VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT},
    {"wheel_rf1_dummy", TRAIN_WHEEL_RF1, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rf2_dummy", TRAIN_WHEEL_RF2, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rf3_dummy", TRAIN_WHEEL_RF3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb1_dummy", TRAIN_WHEEL_RR1, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb2_dummy", TRAIN_WHEEL_RR2, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb3_dummy", TRAIN_WHEEL_RR3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf1_dummy", TRAIN_WHEEL_LF1, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lf2_dummy", TRAIN_WHEEL_LF2, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lf3_dummy", TRAIN_WHEEL_LF3, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb1_dummy", TRAIN_WHEEL_LR1, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb2_dummy", TRAIN_WHEEL_LR2, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb3_dummy", TRAIN_WHEEL_LR3, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"bogie_front", TRAIN_BOGIE_FRONT, VEHCOMP_PARENT_CLONE},
    {"bogie_rear", TRAIN_BOGIE_REAR, VEHCOMP_CLONE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_left_entry", TRAIN_FRONT_POS, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {"ped_mid_entry", TRAIN_MID_POS, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {"ped_right_entry", TRAIN_REAR_POS, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation fakeHeliIds[] = {
    {"chassis_dummy", FAKE_HELI_CHASSIS, VEHCOMP_DAMAGEABLE},
    {"toprotor", FAKE_HELI_TOPROTOR, VEHCOMP_ALPHA},
    {"backrotor", FAKE_HELI_REARROTOR, VEHCOMP_ALPHA},
    {"tail", FAKE_HELI_TAIL, 0},
    {"topknot", FAKE_HELI_TOPKNOT, 0},
    {"skid_left", FAKE_HELI_SKID_LEFT, 0},
    {"skid_right", FAKE_HELI_SKID_RIGHT, 0},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation fakePlaneIds[] = {
    {"wheel_front_dummy", FAKE_PLANE_FRONTWHEELS, 0},
    {"wheel_rear_dummy", FAKE_PLANE_REARWHEELS, 0},
    {"propeller", FAKE_PLANE_PROPELLER, VEHCOMP_FRONT | VEHCOMP_ALPHA},
    {"light_tailplane", FAKE_PLANE_TAILLIGHT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"light_left", FAKE_PLANE_LEFTLIGHT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"light_right", FAKE_PLANE_RIGHTLIGHT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation bikeIds[] = {
    {"chassis_dummy", BIKE_CHASSIS, 0},
    {"forks_front", BIKE_FORKS, 0},
    {"forks_rear", BIKE_SWINGARM, 0},
    {"wheel_front", BIKE_WHEEL_F, 0},
    {"wheel_rear", BIKE_WHEEL_R, 0},
    {"mudguard", BIKE_MUDGUARD_F, 0},
    {"handlebars", BIKE_HANDLEBARS, 0},
    {"misc_a", BIKE_MISC_A, 0},
    {"misc_b", BIKE_MISC_B, 0},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"bargrip", BIKE_BARGRIP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", BIKE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", BIKE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation bmxIds[] = {
    {"chassis_dummy", BMX_CHASSIS, 0},
    {"forks_front", BMX_FORKS, 0},
    {"forks_rear", BMX_SWINGARM, 0},
    {"wheel_front", BMX_WHEEL_F, 0},
    {"wheel_rear", BMX_WHEEL_R, 0},
    {"handlebars", BMX_HANDLEBARS, 0},
    {"chainset", BMX_CHAINSET, 0},
    // the frames' names and ids cross over, as in the original
    {"pedal_r", BMX_PEDAL_L, 0},
    {"pedal_l", BMX_PEDAL_R, 0},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"bargrip", BIKE_BARGRIP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", BIKE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", BIKE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation trailerIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", CAR_DOOR_RR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", CAR_DOOR_LR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"bump_front_dummy", CAR_BUMPFRONT, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", CAR_BUMPREAR, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", CAR_WING_RF, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", CAR_WING_LF, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", CAR_BONNET, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", CAR_BOOT, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"windscreen_dummy", CAR_WINDSCREEN, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"exhaust_ok", CAR_EXHAUST, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", CAR_MISC_A, VEHCOMP_DAMAGEABLE},
    {"misc_b", CAR_MISC_B, VEHCOMP_DAMAGEABLE},
    {"misc_c", CAR_MISC_C, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

VehicleDesc CVehicleModelInfo::ms_vehicleDescs[] = {
    {carIds}, {truckIds}, {quadIds}, {heliIds}, {planeIds}, {boatIds}, {trainIds}, {fakeHeliIds}, {fakePlaneIds}, {bikeIds}, {bmxIds}, {trailerIds},
};

// holds the common vehicle textures: FileLoader's SetupCommonData sets it
rw::TexDictionary* vehicleTxd = NULL;

// sa-mp: the table grows to 256 with sa-mp's defaults, carcols.dat then overwrites its own entries. single player
// never indexes past 127
rw::RGBA CVehicleModelInfo::ms_vehicleColourTable[NUM_VEHICLE_COLOURS] = {
    {0, 0, 0, 255},       {245, 245, 245, 255}, {42, 119, 161, 255},  {132, 4, 16, 255},    {38, 55, 57, 255},    {134, 68, 110, 255},  {215, 142, 16, 255},  {76, 117, 183, 255},
    {189, 190, 198, 255}, {94, 112, 114, 255},  {70, 89, 122, 255},   {101, 106, 121, 255}, {93, 126, 141, 255},  {88, 89, 90, 255},    {214, 218, 214, 255}, {156, 161, 163, 255},
    {51, 95, 63, 255},    {115, 14, 26, 255},   {123, 10, 42, 255},   {159, 157, 148, 255}, {59, 78, 120, 255},   {115, 46, 62, 255},   {105, 30, 59, 255},   {150, 145, 140, 255},
    {81, 84, 89, 255},    {63, 62, 69, 255},    {165, 169, 167, 255}, {99, 92, 90, 255},    {61, 74, 104, 255},   {151, 149, 146, 255}, {66, 31, 33, 255},    {95, 39, 43, 255},
    {132, 148, 171, 255}, {118, 123, 124, 255}, {100, 100, 100, 255}, {90, 87, 82, 255},    {37, 37, 39, 255},    {45, 58, 53, 255},    {147, 163, 150, 255}, {109, 122, 136, 255},
    {34, 25, 24, 255},    {111, 103, 95, 255},  {124, 28, 42, 255},   {95, 10, 21, 255},    {25, 56, 38, 255},    {93, 27, 32, 255},    {157, 152, 114, 255}, {122, 117, 96, 255},
    {152, 149, 134, 255}, {173, 176, 176, 255}, {132, 137, 136, 255}, {48, 79, 69, 255},    {77, 98, 104, 255},   {22, 34, 72, 255},    {39, 47, 75, 255},    {125, 98, 86, 255},
    {158, 164, 171, 255}, {156, 141, 113, 255}, {109, 24, 34, 255},   {78, 104, 129, 255},  {156, 156, 152, 255}, {145, 115, 71, 255},  {102, 28, 38, 255},   {148, 157, 159, 255},
    {164, 167, 165, 255}, {142, 140, 70, 255},  {52, 26, 30, 255},    {106, 122, 140, 255}, {170, 173, 142, 255}, {171, 152, 143, 255}, {133, 31, 46, 255},   {111, 130, 151, 255},
    {88, 88, 83, 255},    {154, 167, 144, 255}, {96, 26, 35, 255},    {32, 32, 44, 255},    {164, 160, 150, 255}, {170, 157, 132, 255}, {120, 34, 43, 255},   {14, 49, 109, 255},
    {114, 42, 63, 255},   {123, 113, 94, 255},  {116, 29, 40, 255},   {30, 46, 50, 255},    {77, 50, 47, 255},    {124, 27, 68, 255},   {46, 91, 32, 255},    {57, 90, 131, 255},
    {109, 40, 55, 255},   {167, 162, 143, 255}, {175, 177, 177, 255}, {54, 65, 85, 255},    {109, 108, 110, 255}, {15, 106, 137, 255},  {32, 75, 107, 255},   {43, 62, 87, 255},
    {155, 159, 157, 255}, {108, 132, 149, 255}, {77, 132, 149, 255},  {174, 155, 127, 255}, {64, 108, 143, 255},  {31, 37, 59, 255},    {171, 146, 118, 255}, {19, 69, 115, 255},
    {150, 129, 108, 255}, {100, 104, 106, 255}, {16, 80, 130, 255},   {161, 153, 131, 255}, {56, 86, 148, 255},   {82, 86, 97, 255},    {127, 105, 86, 255},  {140, 146, 154, 255},
    {89, 110, 135, 255},  {71, 53, 50, 255},    {68, 98, 79, 255},    {115, 10, 39, 255},   {34, 52, 87, 255},    {100, 13, 27, 255},   {163, 173, 198, 255}, {105, 88, 83, 255},
    {155, 139, 128, 255}, {98, 11, 28, 255},    {91, 93, 94, 255},    {98, 68, 40, 255},    {115, 24, 39, 255},   {27, 55, 109, 255},   {236, 106, 174, 255}, {0, 0, 0, 255},
    {23, 117, 23, 255},   {33, 6, 6, 255},      {18, 84, 120, 255},   {69, 42, 13, 255},    {87, 30, 30, 255},    {1, 7, 1, 255},       {37, 34, 90, 255},    {44, 137, 170, 255},
    {138, 77, 189, 255},  {53, 150, 58, 255},   {183, 183, 183, 255}, {70, 76, 141, 255},   {132, 136, 140, 255}, {129, 120, 103, 255}, {129, 122, 38, 255},  {106, 80, 111, 255},
    {88, 62, 111, 255},   {140, 185, 114, 255}, {130, 79, 120, 255},  {109, 39, 106, 255},  {30, 29, 19, 255},    {30, 19, 6, 255},     {31, 37, 24, 255},    {44, 69, 49, 255},
    {30, 76, 153, 255},   {46, 95, 67, 255},    {30, 153, 72, 255},   {30, 153, 153, 255},  {153, 153, 118, 255}, {124, 132, 153, 255}, {153, 46, 30, 255},   {44, 30, 8, 255},
    {20, 36, 7, 255},     {153, 62, 77, 255},   {30, 76, 153, 255},   {25, 129, 129, 255},  {26, 41, 42, 255},    {22, 97, 111, 255},   {27, 102, 135, 255},  {108, 63, 153, 255},
    {72, 26, 14, 255},    {122, 115, 153, 255}, {116, 109, 153, 255}, {83, 56, 126, 255},   {34, 36, 7, 255},     {62, 25, 12, 255},    {70, 33, 14, 255},    {153, 30, 30, 255},
    {141, 76, 141, 255},  {128, 91, 128, 255},  {123, 62, 126, 255},  {60, 23, 55, 255},    {115, 53, 23, 255},   {120, 24, 24, 255},   {131, 52, 26, 255},   {142, 47, 28, 255},
    {126, 62, 83, 255},   {124, 109, 124, 255}, {2, 12, 2, 255},      {7, 36, 7, 255},      {22, 48, 18, 255},    {22, 48, 27, 255},    {100, 43, 79, 255},   {54, 132, 82, 255},
    {153, 149, 144, 255}, {129, 141, 150, 255}, {153, 153, 30, 255},  {127, 153, 76, 255},  {131, 146, 146, 255}, {120, 130, 34, 255},  {43, 60, 153, 255},   {58, 58, 11, 255},
    {138, 121, 78, 255},  {14, 31, 73, 255},    {21, 55, 28, 255},    {21, 39, 58, 255},    {55, 87, 117, 255},   {6, 8, 32, 255},      {7, 19, 38, 255},     {32, 57, 75, 255},
    {44, 80, 137, 255},   {21, 66, 108, 255},   {16, 50, 80, 255},    {36, 22, 99, 255},    {105, 32, 21, 255},   {140, 141, 148, 255}, {81, 96, 19, 255},    {9, 15, 2, 255},
    {140, 87, 58, 255},   {82, 136, 142, 255},  {153, 92, 82, 255},   {153, 88, 30, 255},   {153, 58, 99, 255},   {153, 143, 78, 255},  {153, 49, 30, 255},   {13, 24, 66, 255},
    {82, 30, 30, 255},    {66, 66, 13, 255},    {76, 153, 30, 255},   {8, 42, 29, 255},     {150, 130, 29, 255},  {25, 127, 25, 255},   {59, 20, 31, 255},    {116, 82, 23, 255},
    {137, 63, 141, 255},  {126, 26, 108, 255},  {11, 55, 11, 255},    {39, 69, 13, 255},    {7, 31, 36, 255},     {120, 69, 115, 255},  {138, 101, 58, 255},  {115, 38, 23, 255},
    {49, 148, 144, 255},  {86, 148, 29, 255},   {89, 22, 61, 255},    {27, 138, 47, 255},   {56, 22, 11, 255},    {4, 24, 4, 255},      {53, 93, 142, 255},   {46, 63, 91, 255},
    {86, 26, 40, 255},    {78, 14, 39, 255},    {112, 108, 103, 255}, {59, 62, 66, 255},    {46, 45, 51, 255},    {123, 126, 125, 255}, {74, 68, 66, 255},    {40, 52, 78, 255},
};
rw::Texture* CVehicleModelInfo::ms_pLightsTexture = NULL;
rw::Texture* CVehicleModelInfo::ms_pLightsOnTexture = NULL;
int16 CVehicleModelInfo::ms_numWheelUpgrades[NUM_WHEEL_UPGRADE_CLASSES];
int16 CVehicleModelInfo::ms_upgradeWheels[NUM_WHEEL_UPGRADE_CLASSES][MAX_WHEEL_UPGRADES];
int8 CVehicleModelInfo::ms_compsUsed[2];
uint8 CVehicleModelInfo::ms_currentCol[NUM_VEHICLE_COLOUR_SLOTS];
rw::Texture* CVehicleModelInfo::ms_pRemapTexture;
CVehicleModelInfo::CLinkedUpgradeList CVehicleModelInfo::ms_linkedUpgrades;

rw::Texture* gpWhiteTexture;

bool CVehicleModelInfo::ms_lightsOn[4];

static rw::Texture* (*gDefaultFindCB)(const char* name) = NULL;

static int32 wheelIds[4] = {CAR_WHEEL_LF, CAR_WHEEL_LR, CAR_WHEEL_RF, CAR_WHEEL_RR};

// saves a material value SetEditableMaterialsCB or RemoveWindowAlphaCB is about to change, for
// ResetEditableMaterials: its address, the value's size (a pointer's, or 4) and the old value
#define STORE_MATERIAL_VALUE(pp, pValue)                                                                                                                                           \
    (*(*(pp))++ = (uintptr_t)(pValue), *(*(pp))++ = sizeof(*(pValue)) == sizeof(uintptr_t) ? sizeof(uintptr_t) : 4,                                                                \
     *(*(pp))++ = sizeof(*(pValue)) == sizeof(uintptr_t) ? *(uintptr_t*)(pValue) : *(uint32*)(pValue))
#define MATERIAL_WORD uintptr_t

#define NUM_STORED_MATERIAL_WORDS 4096
static uintptr_t gStoredMaterials[NUM_STORED_MATERIAL_WORDS];
// a material stores at most 4 values (window alpha, colour, texture, surface props), 3 words each
#define MAX_STORED_WORDS_PER_MATERIAL 12

static rw::Frame* pMatFxIdentityFrame = NULL;
static const float fEnvMapCoefficient = 0.25f;
static bool initialised = false;

CVehicleModelInfo::CVehicleStructure::CVehicleStructure()
{
    int32 i;

    for (i = 0; i < VEHICLE_MAX_POSNS; i++)
        m_positions[i] = CVector(0.0f, 0.0f, 0.0f);

    for (i = 0; i < VEH_UPGRADE_MAX; i++)
        m_upgrades[i].parentCompId = -1;

    for (i = 0; i < NUM_VEHICLE_EXTRAS; i++)
        m_pXtraAtomic[i] = NULL;
    m_numXtraAtomics = 0;

    m_nFlagDamageModelsAvailable = 0;
}

CVehicleModelInfo::CVehicleStructure::~CVehicleStructure()
{
    for (int32 i = 0; i < m_numXtraAtomics; i++)
    {
        rw::Frame* pFrame = m_pXtraAtomic[i]->getFrame();
        m_pXtraAtomic[i]->destroy();
        pFrame->destroy();
    }
}

void CVehicleModelInfo::ClearVehicleUpgrades()
{
    ms_linkedUpgrades.m_number = 0;
    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(i);
        if (!pModelInfo || pModelInfo->GetModelType() != MI_TYPE_VEHICLE)
            continue;
        CVehicleModelInfo* pVehicleInfo = (CVehicleModelInfo*)pModelInfo;
        for (size_t upgrade = 0; upgrade < sizeof(pVehicleInfo->m_upgradeModels) / sizeof(pVehicleInfo->m_upgradeModels[0]); upgrade++)
            pVehicleInfo->m_upgradeModels[upgrade] = -1;
    }
}

void CVehicleModelInfo::LoadVehicleUpgrades()
{
    enum ModLoadingState
    {
        LOADING_NOTHING,
        LOADING_LINKS,
        LOADING_MODS,
        LOADING_WHEELS,
    };

    ModLoadingState loadingState = LOADING_NOTHING;
    char* pLine;
    const char whitespace[] = " \t,";
    FILE* fd;
    char* pToken;
    int32 i;

    fd = CFileMgr::OpenFile(CModData::GetPath("DATA\\CARMODS.DAT"), "r");

    for (i = 0; i < 4; i++)
        ms_numWheelUpgrades[i] = 0;

    for (pLine = CFileMgr::LoadLine(fd); pLine; pLine = CFileMgr::LoadLine(fd))
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (loadingState == LOADING_NOTHING)
        {
            if (!strncmp("link", pLine, 4))
                loadingState = LOADING_LINKS;
            else if (!strncmp("mods", pLine, 4))
                loadingState = LOADING_MODS;
            else if (!strncmp("wheel", pLine, 5))
                loadingState = LOADING_WHEELS;
        }
        else
        {
            if (!strncmp("end", pLine, 3))
                loadingState = LOADING_NOTHING;

            switch (loadingState)
            {
                case LOADING_MODS:
                    pToken = strtok(pLine, whitespace);
                    if (pToken)
                    {
                        int32 index = -1;
                        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pToken, &index);
                        // a modded list may name a vehicle or an upgrade that isn't loaded
                        if (!pModelInfo)
                            break;

                        i = 0;
                        for (pToken = strtok(NULL, whitespace); pToken; pToken = strtok(NULL, whitespace))
                        {
                            CAtomicModelInfo* pUpgradeInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(pToken, &index);
                            if (!pUpgradeInfo)
                                continue;
                            pUpgradeInfo->SetupVehicleUpgradeFlags(pToken);
                            ((CVehicleModelInfo*)pModelInfo)->SetVehicleUpgrade(i++, index);
                        }

                        // every vehicle in the list can also take the hydraulics and the stereo
                        static const char* const s_aCommonUpgrades[] = {"hydralics", "stereo"};
                        for (const char* pName : s_aCommonUpgrades)
                        {
                            CAtomicModelInfo* pUpgradeInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(pName, &index);
                            if (!pUpgradeInfo)
                                continue;
                            pUpgradeInfo->SetupVehicleUpgradeFlags(pName);
                            ((CVehicleModelInfo*)pModelInfo)->SetVehicleUpgrade(i++, index);
                        }
                    }
                    break;
                case LOADING_LINKS:
                {
                    int32 id1 = -1, id2 = -1;
                    pToken = strtok(pLine, whitespace);
                    if (pToken)
                    {
                        CAtomicModelInfo* pUpgradeInfo1 = (CAtomicModelInfo*)CModelInfo::GetModelInfo(pToken, &id1);
                        const char* pName1 = pToken;
                        pToken = strtok(NULL, whitespace);
                        CAtomicModelInfo* pUpgradeInfo2 = pToken ? (CAtomicModelInfo*)CModelInfo::GetModelInfo(pToken, &id2) : NULL;
                        if (pUpgradeInfo1 && pUpgradeInfo2)
                        {
                            pUpgradeInfo1->SetupVehicleUpgradeFlags(pName1);
                            pUpgradeInfo2->SetupVehicleUpgradeFlags(pToken);
                            ms_linkedUpgrades.AddUpgradeLink(id1, id2);
                        }
                    }
                    break;
                }
                case LOADING_WHEELS:
                {
                    int32 wheelClass;
                    int32 index = -1;
                    sscanf(pLine, "%d", &wheelClass);
                    strtok(pLine, whitespace);
                    for (pToken = strtok(NULL, whitespace); pToken; pToken = strtok(NULL, whitespace))
                    {
                        CAtomicModelInfo* pWheelInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(pToken, &index);
                        if (!pWheelInfo)
                            continue;
                        pWheelInfo->SetupVehicleUpgradeFlags(pToken);
                        AddWheelUpgrade(wheelClass, index);
                    }
                    break;
                }
            }
        }
    }

    CFileMgr::CloseFile(fd);
}

void CVehicleModelInfo::LoadVehicleColours()
{
    enum ColLoadingState
    {
        COLLOAD_NOTHING,
        COLLOAD_COLOURS,
        COLLOAD_CARS,
        COLLOAD_CARS4,
    };

    ColLoadingState status = COLLOAD_NOTHING;
    FILE* fd;
    char line[1024];
    int32 lineStart;
    int32 colNum = 0;
    int32 r, g, b;
    char carName[64];
    int32 index[8][4];
    CVehicleModelInfo* pModelInfo;
    int32 num;
    int32 i;

    fd = CFileMgr::OpenFile(CModData::GetPath("DATA\\CARCOLS.DAT"), "r");

    while (CFileMgr::ReadLine(fd, line, 1024))
    {
        for (lineStart = 0; line[lineStart] <= ' ' && line[lineStart] != '\0' && line[lineStart] != '\n'; lineStart++)
            ;

        for (i = lineStart; line[i] != '\n' && line[i] != '\0'; i++)
        {
            if (line[i] == ',' || line[i] == '\r')
                line[i] = ' ';
        }
        line[i] = '\0';

        if (line[lineStart] == '#' || line[lineStart] == '\0')
            continue;

        if (status == COLLOAD_NOTHING)
        {
            if (line[lineStart] == 'c' && line[lineStart + 1] == 'o' && line[lineStart + 2] == 'l')
                status = COLLOAD_COLOURS;
            else if (line[lineStart] == 'c' && line[lineStart + 1] == 'a' && line[lineStart + 2] == 'r' && line[lineStart + 3] == '4')
                status = COLLOAD_CARS4;
            else if (line[lineStart] == 'c' && line[lineStart + 1] == 'a' && line[lineStart + 2] == 'r')
                status = COLLOAD_CARS;
        }
        else if (line[lineStart] == 'e' && line[lineStart + 1] == 'n' && line[lineStart + 2] == 'd')
        {
            status = COLLOAD_NOTHING;
        }
        else if (status == COLLOAD_COLOURS)
        {
            if (colNum < NUM_VEHICLE_COLOURS && sscanf(line, "%d %d %d", &r, &g, &b) == 3)
            {
                ms_vehicleColourTable[colNum].red = r;
                ms_vehicleColourTable[colNum].green = g;
                ms_vehicleColourTable[colNum].blue = b;
                ms_vehicleColourTable[colNum].alpha = 255;
                colNum++;
            }
        }
        else if (status == COLLOAD_CARS)
        {
            num = sscanf(line, "%63s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", carName, &index[0][0], &index[0][1], &index[1][0], &index[1][1], &index[2][0], &index[2][1],
                         &index[3][0], &index[3][1], &index[4][0], &index[4][1], &index[5][0], &index[5][1], &index[6][0], &index[6][1], &index[7][0], &index[7][1]);

            pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(carName, NULL);
            if (!pModelInfo)
                continue;

            num = num - 1; // the values after the name, two colours per variation
            num = num > 0 ? num / 2 : 0;
            if (num > MAX_POSSIBLE_VEHICLE_COLOURS)
                num = MAX_POSSIBLE_VEHICLE_COLOURS;
            pModelInfo->m_numPossibleColours = num;

            for (i = 0; i < num; i++)
            {
                pModelInfo->m_possibleColours[0][i] = index[i][0];
                pModelInfo->m_possibleColours[1][i] = index[i][1];
                pModelInfo->m_possibleColours[2][i] = 0;
                pModelInfo->m_possibleColours[3][i] = 0;
            }
        }
        else if (status == COLLOAD_CARS4)
        {
            num = sscanf(line, "%63s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", carName, &index[0][0], &index[0][1],
                         &index[0][2], &index[0][3], &index[1][0], &index[1][1], &index[1][2], &index[1][3], &index[2][0], &index[2][1], &index[2][2], &index[2][3], &index[3][0],
                         &index[3][1], &index[3][2], &index[3][3], &index[4][0], &index[4][1], &index[4][2], &index[4][3], &index[5][0], &index[5][1], &index[5][2], &index[5][3],
                         &index[6][0], &index[6][1], &index[6][2], &index[6][3], &index[7][0], &index[7][1], &index[7][2], &index[7][3]);

            pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(carName, NULL);
            if (!pModelInfo)
                continue;

            num = num - 1; // the values after the name, four colours per variation
            pModelInfo->m_numPossibleColours = num > 0 ? num / 4 : 0;

            for (i = 0; i < pModelInfo->m_numPossibleColours; i++)
            {
                pModelInfo->m_possibleColours[0][i] = index[i][0];
                pModelInfo->m_possibleColours[1][i] = index[i][1];
                pModelInfo->m_possibleColours[2][i] = index[i][2];
                pModelInfo->m_possibleColours[3][i] = index[i][3];
            }
        }
    }

    CFileMgr::CloseFile(fd);
}

void CVehicleModelInfo::SetupCommonData()
{
    LoadVehicleColours();

    LoadVehicleUpgrades();

    LoadEnvironmentMaps();

    int32 txdSlot = CTxdStore::FindTxdSlot("vehicle");
    if (txdSlot == -1)
        txdSlot = CTxdStore::AddTxdSlot("vehicle");
    CTxdStore::LoadTxd(txdSlot, "MODELS\\GENERIC\\VEHICLE.TXD");
    CTxdStore::AddRef(txdSlot);

    if (txdSlot != -1)
        vehicleTxd = CTxdStore::GetTxd(txdSlot);
    ms_pLightsTexture = vehicleTxd->find("vehiclelights128");
    ms_pLightsOnTexture = vehicleTxd->find("vehiclelightson128");

    CVehicleStructure::m_pInfoPool = new CPool<CVehicleStructure, CVehicleStructure>(NUM_VEHICLE_STRUCTURES, "VehicleStruct");

    CCarFXRenderer::InitialiseDirtTexture();
}

void CVehicleModelInfo::ShutdownLightTexture()
{
    if (ms_pLightsTexture)
    {
        ms_pLightsTexture->destroy();
        ms_pLightsTexture = NULL;
    }

    if (ms_pLightsOnTexture)
    {
        ms_pLightsOnTexture->destroy();
        ms_pLightsOnTexture = NULL;
    }
}

void CVehicleModelInfo::CLinkedUpgradeList::AddUpgradeLink(int16 m1, int16 m2)
{
    if (m_number >= MAX_LINKED_UPGRADES)
        return;

    m_model1[m_number] = m1;
    m_model2[m_number] = m2;
    m_number++;
}

int16 CVehicleModelInfo::CLinkedUpgradeList::FindOtherUpgrade(int16 modelId) const
{
    int32 i = m_number;

    while (i--)
    {
        if (m_model1[i] == modelId)
            return m_model2[i];
        if (m_model2[i] == modelId)
            return m_model1[i];
    }

    return -1;
}

rw::Texture* CVehicleModelInfo::FindTextureCB(const char* pTexname)
{
    rw::Texture* pFound = vehicleTxd->find(pTexname);

    if (pFound == NULL)
    {
        rw::Texture* pTexture = rw::TexDictionary::getCurrent()->find(pTexname);

        if (!strncmp(pTexname, "remap", 5))
        {
            if (pTexture == NULL)
            {
                char name[32];

                snprintf(name, sizeof(name), "#%s", pTexname + 1);
                return rw::TexDictionary::getCurrent()->find(name);
            }

            pTexture->name[0] = '#';
        }

        return pTexture;
    }

    return pFound;
}

void CVehicleModelInfo::UseCommonVehicleTexDicationary()
{
    gDefaultFindCB = rw::Texture::findCB;
    rw::Texture::findCB = FindTextureCB;
}

void CVehicleModelInfo::StopUsingCommonVehicleTexDicationary()
{
    rw::Texture::findCB = gDefaultFindCB;
    gDefaultFindCB = NULL;
}

CVehicleModelInfo::CVehicleModelInfo()
{
    m_pStructure = NULL;
    m_numPossibleColours = 0;
    m_animFileIndex = (char*)-1;
    m_flags = 0;

    for (int32 i = 0; i < VEH_UPGRADE_MAX; i++)
        m_upgradeModels[i] = -1;

    for (int32 i = 0; i < NUM_VEHICLE_REMAPS; i++)
        m_remaps[i] = -1;
}

void CVehicleModelInfo::SetAnimFile(const char* pName)
{
    if (!StrICmp(pName, "null"))
    {
        m_animFileIndex = (char*)-1;
        return;
    }

    m_animFileIndex = new char[strlen(pName) + 1];
    strcpy(m_animFileIndex, pName);
}

void CVehicleModelInfo::ConvertAnimFileIndex()
{
    if (m_animFileIndex == (char*)-1)
        return;

    int32 index = CAnimManager::GetAnimationBlockIndex(m_animFileIndex);

    delete[] m_animFileIndex;
    m_animFileIndex = (char*)(intptr_t)index;
}

void CVehicleModelInfo::SetClump(rw::Clump* pClump)
{
    m_pStructure = new CVehicleStructure;

    CClumpModelInfo::SetClump(pClump);
    SetAtomicRenderCallbacks();
    SetFrameIds(ms_vehicleDescs[m_vehicleType].pAssocArray);
    SetRenderPipelines();

    PreprocessHierarchy();

    FindEditableMaterialList();

    SetCarCustomPlate();
}

rw::Object* CVehicleModelInfo::CreateInstance()
{
    rw::Clump* pClump = (rw::Clump*)CClumpModelInfo::CreateInstance();

    if (m_pStructure->m_numXtraAtomics)
    {
        rw::Frame* pParentFrame = NULL;

        if (m_vehicleType == VEHICLE_TYPE_BIKE || m_vehicleType == VEHICLE_TYPE_BMX)
            pParentFrame = CClumpModelInfo::GetFrameFromId(pClump, CAR_CHASSIS);
        else if (m_vehicleType < VEHICLE_TYPE_BOAT)
            pParentFrame = CClumpModelInfo::GetFrameFromId(pClump, CAR_CHASSIS);

        if (pParentFrame == NULL)
            pParentFrame = pClump->getFrame();

        int32 index = ChooseComponent();
        if (index != -1 && m_pStructure->m_pXtraAtomic[index])
        {
            rw::Atomic* pAtomic = m_pStructure->m_pXtraAtomic[index]->clone();
            rw::Frame* pFrame = rw::Frame::create();

            pFrame->transform((&m_pStructure->m_pXtraAtomic[index]->getFrame()->matrix), rw::COMBINEREPLACE);
            pAtomic->setFrame(pFrame);

            pClump->addAtomic(pAtomic);

            pParentFrame->addChild(pFrame);
        }
        ms_compsUsed[0] = index;

        index = ChooseSecondComponent();
        if (index != -1 && m_pStructure->m_pXtraAtomic[index])
        {
            rw::Atomic* pAtomic = m_pStructure->m_pXtraAtomic[index]->clone();
            rw::Frame* pFrame = rw::Frame::create();

            pFrame->transform((&m_pStructure->m_pXtraAtomic[index]->getFrame()->matrix), rw::COMBINEREPLACE);
            pAtomic->setFrame(pFrame);

            pClump->addAtomic(pAtomic);

            pParentFrame->addChild(pFrame);
        }
        ms_compsUsed[1] = index;
    }
    else
    {
        ms_compsUsed[0] = -1;
        ms_compsUsed[1] = -1;
        // silentpatch: the requested extras would carry over to the next vehicle that has some
        ms_compsToUse[0] = -2;
        ms_compsToUse[1] = -2;
    }

    FORLIST(lnk, pClump->atomics) if (!SetEnvironmentMapAtomicCB(rw::Atomic::fromClump(lnk), (void*)0)) break;

    return (rw::Object*)pClump;
}

void CVehicleModelInfo::SetEnvMapCoeff(float coeff)
{
    uint32 intCoeff = CMaths::Floor(coeff * ENVMAP_COEFF_SCALE);

    if (m_pRwObject)
        FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!SetEnvMapCoeffAtomicCB(rw::Atomic::fromClump(lnk), (void*)(uintptr_t)intCoeff)) break;
}

void CVehicleModelInfo::DeleteRwObject()
{
    m_dirtMaterials.clear();
    m_platebackMaterials.clear();

    if (m_pStructure)
    {
        delete m_pStructure;
        m_pStructure = NULL;
    }

    CClumpModelInfo::DeleteRwObject();
}

rw::Frame* CVehicleModelInfo::CollapseFramesCB(rw::Frame* pFrame, void* pData)
{
    pFrame->forAllChildren(CollapseFramesCB, pData);
    FORLIST(lnk, pFrame->objectList) if (!MoveObjectsCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), pData)) break;
    pFrame->destroy();

    return pFrame;
}

rw::Object* CVehicleModelInfo::MoveObjectsCB(rw::Object* pObj, void* pData)
{
    ((rw::Atomic*)pObj)->setFrame((rw::Frame*)pData);

    return pObj;
}

rw::Atomic* CVehicleModelInfo::HideDamagedAtomicCB(rw::Atomic* pAtomic, void* pData)
{
    rw::Frame* pFrame = pAtomic->getFrame();

    if (strstr(GetFrameNodeName(pFrame), "_dam"))
    {
        pAtomic->setFlags(0);
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    }
    else if (strstr(GetFrameNodeName(pFrame), "_ok"))
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_OK);

    return pAtomic;
}

rw::Atomic* CVehicleModelInfo::HideAllComponentsAtomicCB(rw::Atomic* pAtomic, void* pData)
{
    if (CVisibilityPlugins::GetAtomicId(pAtomic) & (uint32)(uintptr_t)pData)
        pAtomic->setFlags(0);
    else
        pAtomic->setFlags(rw::Atomic::RENDER);

    return pAtomic;
}

rw::Material* CVehicleModelInfo::HasAlphaMaterialCB(rw::Material* pMaterial, void* pData)
{
    const rw::RGBA* pColour = (&pMaterial->color);

    if (pColour->alpha != 255)
    {
        *(bool*)pData = true;
        return NULL;
    }

    return pMaterial;
}

rw::Atomic* CVehicleModelInfo::SetAtomicRendererCB(rw::Atomic* pAtomic, void* pData)
{
    rw::Frame* pFrame = pAtomic->getFrame();
    const char* pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleReallyLowDetailCB);
    else
    {
        bool hasAlpha = false;

        for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
            if (!HasAlphaMaterialCB(pAtomic->geometry->matList.materials[i_], &hasAlpha))
                break;

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else if (!strncmp(pName, "windscreen", 10))
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

rw::Atomic* CVehicleModelInfo::SetAtomicRendererCB_RealHeli(rw::Atomic* pAtomic, void* pData)
{
    rw::Frame* pFrame = pAtomic->getFrame();
    const char* pName = GetFrameNodeName(pFrame);

    // silentpatch: the static rotors fade out as the moving ones fade in, so they're sorted with them
    if (!strcmp(pName, "moving_rotor") || !strcmp(pName, "static_rotor"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliRotorAlphaCB);
    else if (!strcmp(pName, "moving_rotor2") || !strcmp(pName, "static_rotor2"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliTailRotorAlphaCB);
    else if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleReallyLowDetailCB);
    else
    {
        bool hasAlpha = false;

        for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
            if (!HasAlphaMaterialCB(pAtomic->geometry->matList.materials[i_], &hasAlpha))
                break;

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else if (!strncmp(pName, "windscreen", 10))
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

rw::Atomic* CVehicleModelInfo::SetAtomicRendererCB_BigVehicle(rw::Atomic* pAtomic, void* pData)
{
    rw::Frame* pFrame = pAtomic->getFrame();
    const char* pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle);
    // silentpatch: the props fade between their static and blurred atomics
    else if (strstr(pName, "_prop"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderPlanePropAlphaCB);
    else
    {
        bool hasAlpha = false;

        for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
            if (!HasAlphaMaterialCB(pAtomic->geometry->matList.materials[i_], &hasAlpha))
                break;

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_BigVehicle);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB_BigVehicle);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

rw::Atomic* CVehicleModelInfo::SetAtomicRendererCB_Boat(rw::Atomic* pAtomic, void* pData)
{
    rw::Frame* pFrame = pAtomic->getFrame();
    const char* pName = GetFrameNodeName(pFrame);
    bool hasAlpha = false;

    for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
        if (!HasAlphaMaterialCB(pAtomic->geometry->matList.materials[i_], &hasAlpha))
            break;

    if (!strcmp(pName, "boat_hi"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB_Boat);
    else if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleLoDetailCB_Boat);
    else
    {
        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_Boat);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB_Boat);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

rw::Atomic* CVehicleModelInfo::SetAtomicRendererCB_Train(rw::Atomic* pAtomic, void* pData)
{
    rw::Frame* pFrame = pAtomic->getFrame();
    const char* pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle);
    else
    {
        bool hasAlpha = false;

        for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
            if (!HasAlphaMaterialCB(pAtomic->geometry->matList.materials[i_], &hasAlpha))
                break;

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderTrainHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderTrainHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

void CVehicleModelInfo::SetAtomicRenderCallbacks()
{
    if (GetVehicleClass() == VEHICLE_TYPE_TRAIN)
    {
        FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!SetAtomicRendererCB_Train(rw::Atomic::fromClump(lnk), NULL)) break;
    }
    else if (GetVehicleClass() == VEHICLE_TYPE_FAKE_PLANE || GetVehicleClass() == VEHICLE_TYPE_PLANE)
    {
        FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!SetAtomicRendererCB_BigVehicle(rw::Atomic::fromClump(lnk), NULL)) break;
    }
    else if (GetVehicleClass() == VEHICLE_TYPE_BOAT)
    {
        FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!SetAtomicRendererCB_Boat(rw::Atomic::fromClump(lnk), m_pRwObject)) break;
    }
    else if (GetVehicleClass() == VEHICLE_TYPE_HELI)
    {
        FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!SetAtomicRendererCB_RealHeli(rw::Atomic::fromClump(lnk), m_pRwObject)) break;
    }
    else
    {
        FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!SetAtomicRendererCB(rw::Atomic::fromClump(lnk), m_pRwObject)) break;
    }
}

rw::Object* CVehicleModelInfo::SetAtomicFlagCB(rw::Object* pObj, void* pData)
{
    CVisibilityPlugins::SetAtomicFlag((rw::Atomic*)pObj, (uint32)(uintptr_t)pData);

    return pObj;
}

rw::Object* CVehicleModelInfo::ClearAtomicFlagCB(rw::Object* pObj, void* pData)
{
    CVisibilityPlugins::ClearAtomicFlag((rw::Atomic*)pObj, (uint32)(uintptr_t)pData);

    return pObj;
}

rw::Object* GetOkAndDamagedAtomicCB(rw::Object* pObj, void* pData)
{
    if (CVisibilityPlugins::GetAtomicId((rw::Atomic*)pObj) & VEHICLE_ATOMIC_OK)
        ((rw::Atomic**)pData)[0] = (rw::Atomic*)pObj;
    else if (CVisibilityPlugins::GetAtomicId((rw::Atomic*)pObj) & VEHICLE_ATOMIC_DAMAGED)
        ((rw::Atomic**)pData)[1] = (rw::Atomic*)pObj;

    return pObj;
}

void CVehicleModelInfo::SetVehicleComponentFlags(rw::Frame* pFrame, uint32 flags)
{
    tHandlingData* pHandling = mod_HandlingManager.GetPointer(m_handlingId);

    if (flags & VEHCOMP_FLAT)
        FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_FLAT)) break;

    if (flags & VEHCOMP_DONTCULL)
        FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_DONTCULL)) break;

    if (flags & VEHCOMP_FRONT)
    {
        FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_FRONT)) break;
    }
    else
    {
        if ((flags & VEHCOMP_REAR) && ((pHandling->mFlags & MF_IS_VAN) || !(flags & (VEHCOMP_LEFT | VEHCOMP_RIGHT))))
        {
            FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_REAR)) break;
        }
        else if (flags & VEHCOMP_LEFT)
        {
            FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_LEFT)) break;
        }
        else if (flags & VEHCOMP_RIGHT)
        {
            FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_RIGHT)) break;
        }
    }

    if ((flags & VEHCOMP_TOP) && ((pHandling->mFlags & MF_IS_HATCHBACK) || (flags & (VEHCOMP_REARDOOR | VEHCOMP_FRONTDOOR))))
        FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_TOP)) break;

    if (flags & VEHCOMP_REARDOOR)
    {
        FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_REARDOOR)) break;
    }
    else if (flags & VEHCOMP_FRONTDOOR)
    {
        FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_FRONTDOOR)) break;
    }

    if (flags & VEHCOMP_ALPHA)
        FORLIST(lnk, pFrame->objectList) if (!SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_ALPHA)) break;
}

void CVehicleModelInfo::PreprocessHierarchy()
{
    VehicleDesc* pVehicle = &ms_vehicleDescs[m_vehicleType];
    tHandlingData* pHandling = mod_HandlingManager.GetPointer(m_handlingId);
    int32 i;
    rw::Frame* pFrame;
    rw::Matrix* pMatrix;
    rw::Atomic* pAtomic;
    rw::Atomic* pParentWheelAtomic = NULL;
    rw::Atomic* pParentCloneAtomic = NULL;

    m_numDoors = 0;

    i = 0;
    while (pVehicle->pAssocArray[i].pName != NULL)
    {
        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_POSITION | VEHCOMP_EXTRA | VEHCOMP_UPGRADE_POSN))
        {
            RwObjectNameAssoc nameAssoc;

            nameAssoc.pObject = NULL;
            nameAssoc.pName = pVehicle->pAssocArray[i].pName;
            (((rw::Clump*)m_pRwObject)->getFrame())->forAllChildren(FindFrameFromNameWithoutIdCB, &nameAssoc);
            if (nameAssoc.pObject)
            {
                if (pVehicle->pAssocArray[i].flags & VEHCOMP_POSITION)
                {
                    pFrame = (rw::Frame*)nameAssoc.pObject;
                    pMatrix = (&pFrame->matrix);

                    CVector vecPos = pMatrix->pos;
                    m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId] = vecPos;

                    pFrame = pFrame->getParent();
                    if (pFrame)
                    {
                        while (pFrame->getParent())
                        {
                            pMatrix = (&pFrame->matrix);
                            rw::V3d::transformPoints(&m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId], &m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId], 1,
                                                     pMatrix);
                            pFrame = pFrame->getParent();
                        }
                    }

                    ((rw::Frame*)nameAssoc.pObject)->destroy();
                }
                else if (pVehicle->pAssocArray[i].flags & VEHCOMP_UPGRADE_POSN)
                {
                    pFrame = (rw::Frame*)nameAssoc.pObject;
                    const int32 id = pVehicle->pAssocArray[i].hierId;
                    rw::Matrix* pMatrix = (&pFrame->matrix);
                    rw::Frame* pParentFrame = pFrame->getParent();
                    const int32 parentId = (int32)CVisibilityPlugins::GetFrameHierarchyId(pParentFrame);

                    CVector vecPos = pMatrix->pos;
                    m_pStructure->m_upgrades[id].posn = vecPos;
                    m_pStructure->m_upgrades[id].quat.Set(*pMatrix);
                    m_pStructure->m_upgrades[id].parentCompId = parentId;
                }
                else if (m_pStructure->m_numXtraAtomics < NUM_VEHICLE_EXTRAS)
                {
                    pFrame = (rw::Frame*)nameAssoc.pObject;
                    pAtomic = (rw::Atomic*)GetFirstObject(pFrame);

                    ((rw::Clump*)m_pRwObject)->removeAtomic(pAtomic);
                    pFrame->removeChild();
                    SetVehicleComponentFlags(pFrame, pVehicle->pAssocArray[i].flags);

                    m_pStructure->m_pXtraAtomic[m_pStructure->m_numXtraAtomics++] = pAtomic;
                }
            }
        }

        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_PARENT_WHEEL | VEHCOMP_PARENT_CLONE))
        {
            RwObjectIdAssoc assoc;

            assoc.pObject = NULL;
            assoc.id = pVehicle->pAssocArray[i].hierId;
            (((rw::Clump*)m_pRwObject)->getFrame())->forAllChildren(FindFrameFromIdCB, &assoc);
            pFrame = (rw::Frame*)assoc.pObject;

            while (pFrame)
            {
                if (GetFirstObject(pFrame))
                {
                    if (pVehicle->pAssocArray[i].flags & VEHCOMP_PARENT_WHEEL)
                        pParentWheelAtomic = (rw::Atomic*)GetFirstObject(pFrame);
                    else
                        pParentCloneAtomic = (rw::Atomic*)GetFirstObject(pFrame);
                    break;
                }

                pFrame = GetFirstChild(pFrame);
            }
        }
        i++;
    }

    i = 0;
    while (pVehicle->pAssocArray[i].pName != NULL)
    {
        RwObjectIdAssoc assoc;

        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_POSITION | VEHCOMP_EXTRA | VEHCOMP_UPGRADE_POSN))
        {
            i++;
            continue;
        }

        assoc.pObject = NULL;
        assoc.id = pVehicle->pAssocArray[i].hierId;
        (((rw::Clump*)m_pRwObject)->getFrame())->forAllChildren(FindFrameFromIdCB, &assoc);

        if (assoc.pObject != NULL)
        {
            if (pVehicle->pAssocArray[i].flags & VEHCOMP_DOOR)
                m_numDoors++;

            if (pVehicle->pAssocArray[i].flags & VEHCOMP_DAMAGEABLE)
            {
                rw::Atomic* pAtomics[2] = {NULL, NULL};

                ((rw::Frame*)assoc.pObject)->forAllChildren(CollapseFramesCB, assoc.pObject);
                ((rw::Frame*)assoc.pObject)->updateObjects();

                FORLIST(lnk, ((rw::Frame*)assoc.pObject)->objectList) if (!GetOkAndDamagedAtomicCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), pAtomics)) break;
                if (pAtomics[0] && pAtomics[1])
                {
                    pAtomics[1]->setRenderCB(pAtomics[0]->renderCB);

                    m_pStructure->m_nFlagDamageModelsAvailable |= (1 << pVehicle->pAssocArray[i].hierId);
                }
            }

            SetVehicleComponentFlags((rw::Frame*)assoc.pObject, pVehicle->pAssocArray[i].flags);

            if (pVehicle->pAssocArray[i].flags & (VEHCOMP_WHEEL | VEHCOMP_PARENT_WHEEL))
            {
                if (pParentWheelAtomic)
                {
                    if (!(pVehicle->pAssocArray[i].flags & VEHCOMP_PARENT_WHEEL))
                    {
                        pAtomic = pParentWheelAtomic->clone();
                        pAtomic->setFrame((rw::Frame*)assoc.pObject);
                        ((rw::Clump*)m_pRwObject)->addAtomic(pAtomic);

                        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);

                        // silentpatch: a trailer's wheels are all rear ones
                        bool bRearWheel =
                            m_vehicleType == VEHICLE_TYPE_TRAILER || (pVehicle->pAssocArray[i].hierId != CAR_WHEEL_RF && pVehicle->pAssocArray[i].hierId != CAR_WHEEL_LF);
                        if (bRearWheel && (pHandling->mFlags & MF_DOUBLE_REAR_WHEELS))
                        {
                            pAtomic = pParentWheelAtomic->clone();
                            rw::Frame* pExtraFrame = rw::Frame::create();
                            pAtomic->setFrame(pExtraFrame);
                            ((rw::Frame*)assoc.pObject)->addChild(pExtraFrame);
                            rw::Matrix* pExtraMatrix = (&pExtraFrame->matrix);
                            pExtraMatrix->setIdentity();
                            static const float DOUBLE_WHEEL_POS_MULT = 1.15f;
                            pExtraMatrix->pos.x = -0.25f * DOUBLE_WHEEL_POS_MULT;

                            ((rw::Clump*)m_pRwObject)->addAtomic(pAtomic);

                            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);
                        }
                    }
                    else
                    {
                        ((rw::Frame*)assoc.pObject)->forAllChildren(CollapseFramesCB, assoc.pObject);
                        ((rw::Frame*)assoc.pObject)->updateObjects();
                        CVisibilityPlugins::SetAtomicRenderCallback(pParentWheelAtomic, CVisibilityPlugins::RenderWheelAtomicCB);
                    }
                }
            }
            else if ((pVehicle->pAssocArray[i].flags & VEHCOMP_CLONE) && pParentCloneAtomic)
            {
                pAtomic = pParentCloneAtomic->clone();
                pAtomic->setFrame((rw::Frame*)assoc.pObject);
                ((rw::Clump*)m_pRwObject)->addAtomic(pAtomic);
                CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);
            }
        }
        i++;
    }

    // silentpatch: the rustler animations' door opens upwards, culled as a left side the hunter's hid its inside
    if (GetAnimFileIndex() != -1 && GetAnimFileIndex() == CAnimManager::GetAnimationBlockIndex("rustler"))
    {
        FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics)
        {
            rw::Atomic* pDoorAtomic = rw::Atomic::fromClump(lnk);
            if (!strncmp(GetFrameNodeName(pDoorAtomic->getFrame()), "door_lf", 7))
                CVisibilityPlugins::ClearAtomicFlag(pDoorAtomic, VEHICLE_ATOMIC_LEFT);
        }
    }
}

// Takes a txd's name and slot: a txd named after a vehicle with digits on the end is one of its remaps. LoadCdDirectory calls it.
void AddVehicleRemapTxd(const char* pName, int32 txdIndex)
{
    char modelName[24];
    int32 length = (int32)strlen(pName);

    if (isdigit(pName[length - 1]))
    {
        int32 i = length - 2;

        while (isdigit(pName[i]))
            i--;

        i++;
        strncpy(modelName, pName, i);
        modelName[i] = 0;

        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(modelName, MODEL_LANDSTAL, VEHICLE_REMAP_SEARCH_LAST_MODEL);

        if (pModelInfo && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
            ((CVehicleModelInfo*)pModelInfo)->AddRemap(txdIndex);
    }
}

void CVehicleModelInfo::GetWheelPosn(int32 num, CVector& posn, bool bSkipTransforms)
{
    rw::Frame* pFrame;
    pFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, wheelIds[num]);

    if (m_vehicleType == VEHICLE_TYPE_PLANE && !bSkipTransforms)
    {
        rw::Matrix* pNodeLTM = rw::Matrix::create();
        *pNodeLTM = *(&pFrame->matrix);

        for (pFrame = pFrame->getParent(); pFrame; pFrame = pFrame->getParent())
            pNodeLTM->transform((&pFrame->matrix), rw::COMBINEPOSTCONCAT);

        posn = *(CVector*)&pNodeLTM->pos;

        pNodeLTM->destroy();
    }
    else
    {
        rw::Matrix* pMat = (&pFrame->matrix);
        posn.x = pMat->pos.x;
        posn.y = pMat->pos.y;
        posn.z = pMat->pos.z;
    }
}

bool CVehicleModelInfo::GetOriginalCompPosition(CVector& posn, int32 nId)
{
    rw::Frame* pFrame;
    pFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, nId);

    if (pFrame)
    {
        rw::Matrix* pMat = (&pFrame->matrix);
        posn.x = pMat->pos.x;
        posn.y = pMat->pos.y;
        posn.z = pMat->pos.z;

        return true;
    }

    return false;
}

bool IsValidCompRule(int32 rule)
{
    switch (rule)
    {
        case COMPRULE_ONE_OF_IF_RAIN:
            if (CWeather::OldWeatherType != WEATHER_RAINY_COUNTRYSIDE && CWeather::NewWeatherType != WEATHER_RAINY_COUNTRYSIDE && CWeather::OldWeatherType != WEATHER_RAINY_SF &&
                CWeather::NewWeatherType != WEATHER_RAINY_SF)
                return false;
    }

    return true;
}

int32 GetListOfComponentsNotUsedByRules(uint32 mask, int32 numComps, int32* pArray)
{
    int32 value;
    int32 array[NUM_VEHICLE_EXTRAS] = {0, 1, 2, 3, 4, 5};
    int32 i;
    int32 count = 0;

    // the first rule's extras (and any extra at all for rule 4, any of the first five) are taken
    if (((mask >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) && IsValidCompRule((mask >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK))
    {
        if (((mask >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) == COMPRULE_ANY)
            return 0;

        for (i = 0; i < COMPRULE_MAX_COMPS; i++)
        {
            value = (mask >> (COMPRULE_COMP_BITS * i)) & COMPRULE_COMP_MASK;
            if (value != COMPRULE_NO_COMP)
                array[value] = COMPRULE_NO_COMP;
        }
    }

    // and the second rule's
    if ((mask >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT)) && IsValidCompRule(mask >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT)))
    {
        for (i = 0; i < COMPRULE_MAX_COMPS; i++)
        {
            value = (mask >> (COMPRULE_COMP_BITS * i + COMPRULE_SECOND_SHIFT)) & COMPRULE_COMP_MASK;
            if (value != COMPRULE_NO_COMP)
                array[value] = COMPRULE_NO_COMP;
        }
    }

    for (i = 0; i < numComps; i++)
    {
        if (array[i] != COMPRULE_NO_COMP)
        {
            *pArray++ = i;
            count++;
        }
    }

    return count;
}

int32 CountCompsInRule(int32 comps)
{
    int32 count = 0;

    while (comps)
    {
        if ((comps & COMPRULE_COMP_MASK) != COMPRULE_NO_COMP)
            count++;
        comps >>= COMPRULE_COMP_BITS;
    }

    return count;
}

int32 ChooseComponent(int32 rule, int32 comps)
{
    int32 numComps;
    int32 rnd;

    switch (rule)
    {
        case COMPRULE_ONE_OF:
            numComps = CountCompsInRule(comps);
            rnd = CGeneral::GetRandomNumberInRange(0, numComps);
            return (comps >> (COMPRULE_COMP_BITS * rnd)) & COMPRULE_COMP_MASK;
        case COMPRULE_ONE_OF_IF_RAIN:
            numComps = CountCompsInRule(comps);
            rnd = CGeneral::GetRandomNumberInRange(0, numComps);
            return (comps >> (COMPRULE_COMP_BITS * rnd)) & COMPRULE_COMP_MASK;
        case COMPRULE_ONE_OF_OR_NONE:
            numComps = CountCompsInRule(comps);
            rnd = CGeneral::GetRandomNumberInRange(-1, numComps);
            if (rnd == -1)
                return -1;
            return (comps >> (COMPRULE_COMP_BITS * rnd)) & COMPRULE_COMP_MASK;
        case COMPRULE_ANY:
            return CGeneral::GetRandomNumberInRange(0, COMPRULE_ANY_NUM_EXTRAS);
    }

    return -1;
}

int32 CVehicleModelInfo::ChooseComponent()
{
    int32 compArray[NUM_VEHICLE_EXTRAS];
    int32 number;
    int32 index = -1;

    if (ms_compsToUse[0] != -2)
    {
        index = ms_compsToUse[0];
        ms_compsToUse[0] = -2;
        return index;
    }

    if (((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) && IsValidCompRule((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK))
        index = ::ChooseComponent((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK, m_compRules & COMPRULE_COMPS_MASK);
    else if (CGeneral::GetRandomNumberInRange(0, 3) < 2)
    {
        number = GetListOfComponentsNotUsedByRules(m_compRules, m_pStructure->m_numXtraAtomics, compArray);
        if (number)
            index = compArray[CGeneral::GetRandomNumberInRange(0, number)];
    }

    return index;
}

int32 CVehicleModelInfo::ChooseSecondComponent()
{
    int32 compArray[NUM_VEHICLE_EXTRAS];
    int32 number;
    int32 index = -1;

    if (ms_compsToUse[1] != -2)
    {
        index = ms_compsToUse[1];
        ms_compsToUse[1] = -2;
        return index;
    }

    if ((m_compRules >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT)) && IsValidCompRule(m_compRules >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT)))
        index = ::ChooseComponent(m_compRules >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT), (m_compRules >> COMPRULE_SECOND_SHIFT) & COMPRULE_COMPS_MASK);
    else if (((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) && IsValidCompRule((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) &&
             CGeneral::GetRandomNumberInRange(0, 3) < 2)
    {
        number = GetListOfComponentsNotUsedByRules(m_compRules, m_pStructure->m_numXtraAtomics, compArray);
        if (number)
            index = compArray[CGeneral::GetRandomNumberInRange(0, number)];
    }

    return index;
}

rw::Material* CVehicleModelInfo::SetEditableMaterialsCB(rw::Material* pMat, void* pData)
{
    MATERIAL_WORD** ppData = (MATERIAL_WORD**)pData;
    int32 index;
    uint32 matCol = *(uint32*)(&pMat->color) & VEHICLE_MATCOL_MASK;

    if (ms_pRemapTexture && pMat->texture && pMat->texture->name[0] == '#')
    {
        STORE_MATERIAL_VALUE(ppData, &pMat->texture);
        pMat->texture = ms_pRemapTexture;
    }

    if (pMat->texture == ms_pLightsTexture)
    {
        index = -1;

        if (matCol == VEHICLE_MATCOL_LIGHT_FRONT_LEFT)
            index = FRONT_LEFT_LIGHT;
        else if (matCol == VEHICLE_MATCOL_LIGHT_FRONT_RIGHT)
            index = FRONT_RIGHT_LIGHT;
        else if (matCol == VEHICLE_MATCOL_LIGHT_REAR_LEFT)
            index = REAR_LEFT_LIGHT;
        else if (matCol == VEHICLE_MATCOL_LIGHT_REAR_RIGHT)
            index = REAR_RIGHT_LIGHT;

        STORE_MATERIAL_VALUE(ppData, (&pMat->color));

        *(uint32*)(&pMat->color) |= VEHICLE_MATCOL_MASK;

        if (index != -1 && ms_lightsOn[index])
        {
            STORE_MATERIAL_VALUE(ppData, &pMat->texture);
            STORE_MATERIAL_VALUE(ppData, &pMat->surfaceProps);
            pMat->texture = ms_pLightsOnTexture;
            pMat->surfaceProps = gLightSurfProps;
        }
    }
    else
    {
        if (matCol == VEHICLE_MATCOL_PRIMARY)
            index = ms_currentCol[0];
        else if (matCol == VEHICLE_MATCOL_SECONDARY)
            index = ms_currentCol[1];
        else if (matCol == VEHICLE_MATCOL_TERTIARY)
            index = ms_currentCol[2];
        else if (matCol == VEHICLE_MATCOL_QUATERNARY)
            index = ms_currentCol[3];
        else
            return pMat;

        STORE_MATERIAL_VALUE(ppData, (&pMat->color));
        pMat->color.red = ms_vehicleColourTable[index].red;
        pMat->color.green = ms_vehicleColourTable[index].green;
        pMat->color.blue = ms_vehicleColourTable[index].blue;
    }

    return pMat;
}

rw::Material* RemoveWindowAlphaCB(rw::Material* pMat, void* pData)
{
    MATERIAL_WORD** ppData = (MATERIAL_WORD**)pData;

    if (pMat->color.alpha < 255)
    {
        STORE_MATERIAL_VALUE(ppData, (&pMat->color));
        *(uint32*)(&pMat->color) = 0;
    }

    return pMat;
}

rw::Atomic* CVehicleModelInfo::SetEditableMaterialsCB(rw::Atomic* pAtomic, void* pData)
{
    if (pAtomic->getFlags() & rw::Atomic::RENDER)
    {
        MATERIAL_WORD** ppData = (MATERIAL_WORD**)pData;
        const bool bWindows = (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_DONTRENDERALPHA) != 0;

        for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
        {
            // leave room for the terminator, materials past a full store keep their model colours
            if (*ppData + MAX_STORED_WORDS_PER_MATERIAL >= gStoredMaterials + NUM_STORED_MATERIAL_WORDS)
                break;

            rw::Material* pMat = pAtomic->geometry->matList.materials[i_];
            if (bWindows)
                RemoveWindowAlphaCB(pMat, pData);
            SetEditableMaterialsCB(pMat, pData);
        }
    }

    return pAtomic;
}

void CVehicleModelInfo::SetEditableMaterials(rw::Clump* pClump)
{
    MATERIAL_WORD* pData = gStoredMaterials;
    FORLIST(lnk, pClump->atomics) if (!SetEditableMaterialsCB(rw::Atomic::fromClump(lnk), &pData)) break;
    *pData = 0;
}

void CVehicleModelInfo::SetEditableMaterials(rw::Atomic* pAtomic)
{
    MATERIAL_WORD* pData = gStoredMaterials;
    SetEditableMaterialsCB(pAtomic, &pData);
    *pData = 0;
}

void CVehicleModelInfo::ResetEditableMaterials(rw::Clump* pClump)
{
    MATERIAL_WORD* pData = gStoredMaterials;

    while (*pData)
    {
        uintptr_t Address = *pData++;
        uintptr_t Size = *pData++;
        if (Size == sizeof(uintptr_t))
            *(uintptr_t*)Address = *pData++;
        else
            *(uint32*)Address = (uint32)*pData++;
    }
}

static void FindDirtMaterials(rw::Atomic* pAtomic, std::vector<rw::Material*>& materials)
{
    for (rw::int32 i = 0; i < pAtomic->geometry->matList.numMaterials; i++)
    {
        rw::Material* pMaterial = pAtomic->geometry->matList.materials[i];
        if (pMaterial->texture && !strcmp(pMaterial->texture->name, "vehiclegrunge256"))
            materials.push_back(pMaterial);
    }
}

void CVehicleModelInfo::FindEditableMaterialList()
{
    // silentpatch: nothing filled the dirt materials, every car stayed as clean as it loaded
    m_dirtMaterials.clear();
    FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) FindDirtMaterials(rw::Atomic::fromClump(lnk), m_dirtMaterials);
    for (int32 i = 0; i < m_pStructure->m_numXtraAtomics; i++)
        FindDirtMaterials(m_pStructure->m_pXtraAtomic[i], m_dirtMaterials);

    m_lastCol[0] = VEHICLE_COLOUR_NONE;
    m_lastCol[1] = VEHICLE_COLOUR_NONE;
    m_lastCol[2] = VEHICLE_COLOUR_NONE;
    m_lastCol[3] = VEHICLE_COLOUR_NONE;
}

void CVehicleModelInfo::SetVehicleColour(uint8 col1, uint8 col2, uint8 col3, uint8 col4)
{
    ms_currentCol[0] = col1;
    ms_currentCol[1] = col2;
    ms_currentCol[2] = col3;
    ms_currentCol[3] = col4;
    m_lastCol[0] = col1;
    m_lastCol[1] = col2;
    m_lastCol[2] = col3;
    m_lastCol[3] = col4;
}

void CVehicleModelInfo::ChooseVehicleColour(uint8& col1, uint8& col2, uint8& col3, uint8& col4, int32 inc)
{
    if (m_numPossibleColours == 0)
    {
        col1 = 0;
        col2 = 0;
        col3 = 0;
        col4 = 0;
        return;
    }

    m_lastColUsed = (m_lastColUsed + inc) % m_numPossibleColours;
    col1 = m_possibleColours[0][m_lastColUsed];
    col2 = m_possibleColours[1][m_lastColUsed];
    col3 = m_possibleColours[2][m_lastColUsed];
    col4 = m_possibleColours[3][m_lastColUsed];

    if (m_numPossibleColours > 1)
    {
        CVehicle* pPlayerVehicle = FindPlayerVehicle();
        if (pPlayerVehicle && CModelInfo::GetModelInfo(pPlayerVehicle->GetModelIndex()) == this)
        {
            if (pPlayerVehicle->m_colour1 == col1 && pPlayerVehicle->m_colour2 == col2 && pPlayerVehicle->m_colour3 == col3 && pPlayerVehicle->m_colour4 == col4)
            {
                m_lastColUsed = (m_lastColUsed + inc) % m_numPossibleColours;
                col1 = m_possibleColours[0][m_lastColUsed];
                col2 = m_possibleColours[1][m_lastColUsed];
                col3 = m_possibleColours[2][m_lastColUsed];
                col4 = m_possibleColours[3][m_lastColUsed];
            }
        }
    }
}

int32 CVehicleModelInfo::GetNumRemaps()
{
    int32 count = 0;

    while (count < NUM_VEHICLE_REMAPS && m_remaps[count] != -1)
        count++;

    return count;
}

void CVehicleModelInfo::AddRemap(int16 txdIndex)
{
    int32 index = GetNumRemaps();
    if (index < NUM_VEHICLE_REMAPS)
        m_remaps[index] = txdIndex;
}

void CVehicleModelInfo::AddWheelUpgrade(int32 wheelClass, int32 model)
{
    if (ms_numWheelUpgrades[wheelClass] >= MAX_WHEEL_UPGRADES)
        return;

    ms_upgradeWheels[wheelClass][ms_numWheelUpgrades[wheelClass]] = model;
    ms_numWheelUpgrades[wheelClass]++;
}

int32 CVehicleModelInfo::GetNumWheelUpgrades(int32 wheelClass)
{
    return ms_numWheelUpgrades[wheelClass];
}

int32 CVehicleModelInfo::GetWheelUpgrade(int32 wheelClass, int32 index)
{
    return ms_upgradeWheels[wheelClass][index];
}

void CVehicleModelInfo::LoadEnvironmentMaps()
{
    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    if (gpWhiteTexture == NULL)
    {
        gpWhiteTexture = rw::Texture::read("white", NULL);
        gpWhiteTexture->name[0] = '@';
        *(uint8*)&gpWhiteTexture->filterAddressing = rw::Texture::LINEAR;
    }

    CTxdStore::PopCurrentTxd();
}

void CVehicleModelInfo::ShutdownEnvironmentMaps()
{
    initialised = false;

    gpWhiteTexture->destroy();
    gpWhiteTexture = NULL;

    if (pMatFxIdentityFrame)
        pMatFxIdentityFrame->destroy();
    pMatFxIdentityFrame = NULL;
}

rw::Atomic* CVehicleModelInfo::SetEnvironmentMapAtomicCB(rw::Atomic* pAtomic, void* pData)
{
    for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
        if (!SetEnvironmentMapCB(pAtomic->geometry->matList.materials[i_], pData))
            break;

    return pAtomic;
}

rw::Material* CVehicleModelInfo::SetEnvironmentMapCB(rw::Material* pMaterial, void* pData)
{
    if ((uint32)(uintptr_t)pData == ENVMAP_DISABLED)
    {
        rw::MatFX::setEffects(pMaterial, rw::MatFX::NOTHING);
        return pMaterial;
    }

    if (rw::MatFX::getEffects(pMaterial) == rw::MatFX::ENVMAP)
    {
        rw::MatFX::get(pMaterial)->setEnvFrame(pMatFxIdentityFrame);

        if (pMaterial->texture == NULL)
            pMaterial->setTexture(gpWhiteTexture);

        rw::MatFX::get(pMaterial)->setEnvCoefficient(fEnvMapCoefficient);
    }

    return pMaterial;
}

rw::Atomic* CVehicleModelInfo::SetEnvMapCoeffAtomicCB(rw::Atomic* pAtomic, void* pData)
{
    for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
        if (!SetEnvMapCoeffCB(pAtomic->geometry->matList.materials[i_], pData))
            break;

    return pAtomic;
}

rw::Material* CVehicleModelInfo::SetEnvMapCoeffCB(rw::Material* pMaterial, void* pData)
{
    uint32 coeff = (uint32)(uintptr_t)pData;

    if (rw::MatFX::getEffects(pMaterial) == rw::MatFX::ENVMAP)
        rw::MatFX::get(pMaterial)->setEnvCoefficient((float)coeff / ENVMAP_COEFF_SCALE);

    return pMaterial;
}

rw::Atomic* CVehicleModelInfo::SetRenderPipelinesCB(rw::Atomic* pAtomic, void* pData)
{
    return pAtomic;
}

void CVehicleModelInfo::SetRenderPipelines()
{
    CCarFXRenderer::CustomCarPipeClumpSetup((rw::Clump*)m_pRwObject);

    if (pMatFxIdentityFrame == NULL)
    {
        rw::V3d axis = {1.0f, 0.0f, 0.0f};

        pMatFxIdentityFrame = rw::Frame::create();
        pMatFxIdentityFrame->matrix.rotate(&axis, 60.0f, rw::COMBINEREPLACE);

        pMatFxIdentityFrame->updateObjects();
        pMatFxIdentityFrame->getLTM();
    }
}

void CVehicleModelInfo::SetCarCustomPlate()
{
    pCustomPlateMaterial = NULL;
    SetCustomCarPlateText(NULL);
    SetCustomCarPlateDesign(CARPLATE_DESIGN_DEFAULT);

    char plateText[CARPLATE_NUM_CHARS + 1] = "DEFAULT";
    CCustomCarPlateMgr::GeneratePlateText(plateText, CARPLATE_NUM_CHARS);

    // found before SetupClump gives them the design's texture and its name
    m_platebackMaterials.clear();
    FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics)
    {
        rw::Geometry* pGeom = rw::Atomic::fromClump(lnk)->geometry;
        for (rw::int32 i = 0; i < pGeom->matList.numMaterials; i++)
        {
            rw::Material* pPlateback = pGeom->matList.materials[i];
            if (pPlateback->texture && !StrICmp(pPlateback->texture->name, "carpback"))
                m_platebackMaterials.push_back(pPlateback);
        }
    }

    rw::Material* pMaterial = CCustomCarPlateMgr::SetupClump((rw::Clump*)m_pRwObject, plateText, GetUsedCarPlateDesign());
    if (pMaterial)
        pCustomPlateMaterial = pMaterial;
}

uint8 CVehicleModelInfo::GetMapRegionPlateDesign()
{
    switch (CWeather::WeatherRegion)
    {
        case WEATHERREGION_LA:
            return CARPLATE_DESIGN_LA;
        case WEATHERREGION_VEGAS:
        case WEATHERREGION_DESERT:
            return CARPLATE_DESIGN_VEGAS;
    }

    return CARPLATE_DESIGN_SF;
}

char* CVehicleModelInfo::GetCustomCarPlateText()
{
    if (tabCustomPlateText[0] == 0)
        return NULL;

    return tabCustomPlateText;
}

void CVehicleModelInfo::SetCustomCarPlateText(char* pText)
{
    if (pText)
        strncpy(tabCustomPlateText, pText, CARPLATE_NUM_CHARS);
    else
        tabCustomPlateText[0] = 0;
}

int32 CVehicleModelInfo::GetMaximumNumberOfPassengersFromNumberOfDoors(int32 model_index)
{
    uint8 num_of_doors;
    if (model_index == -1)
        return 0;

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(model_index);

    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    tHandlingData* pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BOAT)
        return 0;
    else
    {
        if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_TRAILER)
            return 0;

        if (model_index == MODEL_FIRETRUK || model_index == MODEL_JOURNEY)
            num_of_doors = 2;
        else if (model_index == MODEL_HUNTER)
            num_of_doors = 1;
        else
            num_of_doors = pModelInfo->GetNumberOfDoors();

        if (num_of_doors == 0)
        {
            if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BIKE || pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BMX || pModelInfo->GetVehicleClass() == VEHICLE_TYPE_QUADBIKE ||
                (pHandling->mFlags & MF_TANDEM_SEATING))
            {
                CVector vecSeatPos = pModelInfo->GetBackSeatPosn();
                if (vecSeatPos.x != 0.0f || vecSeatPos.y != 0.0f || vecSeatPos.z != 0.0f)
                    return 1;
                return 0;
            }
            else if (model_index == MODEL_RCBANDIT || model_index == MODEL_RCTIGER)
                return 0;

            return 1;
        }

        if (pHandling->mFlags & MF_TANDEM_SEATING)
            return MAX(0, (num_of_doors - 2) / 2);

        if (model_index == MODEL_COACH || model_index == MODEL_BUS)
            return 8;

        return num_of_doors - 1;
    }
}

void CVehicleModelInfo::SetupLightFlags(CVehicle* pVehicle)
{
    ms_lightsOn[FRONT_RIGHT_LIGHT] = pVehicle->m_bLightOnFR;
    ms_lightsOn[FRONT_LEFT_LIGHT] = pVehicle->m_bLightOnFL;
    ms_lightsOn[REAR_RIGHT_LIGHT] = pVehicle->m_bLightOnRR;
    ms_lightsOn[REAR_LEFT_LIGHT] = pVehicle->m_bLightOnRL;
}
