#pragma once

// car frame ids
enum
{
    CAR_NULL,
    CAR_CHASSIS,
    CAR_WHEEL_RF,
    CAR_WHEEL_RM,
    CAR_WHEEL_RR,
    CAR_WHEEL_LF,
    CAR_WHEEL_LM,
    CAR_WHEEL_LR,
    CAR_DOOR_RF,
    CAR_DOOR_RR,
    CAR_DOOR_LF,
    CAR_DOOR_LR,
    CAR_BUMPFRONT,
    CAR_BUMPREAR,
    CAR_WING_RF,
    CAR_WING_LF,
    CAR_BONNET,
    CAR_BOOT,
    CAR_WINDSCREEN,
    CAR_EXHAUST,
    CAR_MISC_A,
    CAR_MISC_B,
    CAR_MISC_C,
    CAR_MISC_D,
    CAR_MISC_E,
    MAX_CAR_NODES,
};

// the helicopters' frames, after the car's first 11
#define HELI_NULL 11
#define HELI_STATIC_ROTOR 12
#define HELI_MOVING_ROTOR 13
#define HELI_STATIC_ROTOR2 14
#define HELI_MOVING_ROTOR2 15
#define HELI_RUDDER 16
#define HELI_ELEVATORS 17
#define HELI_MISC_A 18
#define HELI_MISC_B 19
#define HELI_MISC_C 20
#define HELI_MISC_D 21
#define MAX_HELI_NODES 22
// the trucks' extra frames, after the car's first 18
#define TRUCK_NULL 18
#define TRUCK_TRANSMISSION_F 19
#define TRUCK_TRANSMISSION_R 20
#define TRUCK_LOADBAY 21
#define TRUCK_MISC_A 22
#define MAX_TRUCK_NODES 23
// the boats' frames
#define BOAT_NULL 0
#define BOAT_MOVING 1
#define BOAT_WINDSCREEN 2
#define BOAT_RUDDER 3
#define BOAT_FLAP_LEFT 4
#define BOAT_FLAP_RIGHT 5
#define BOAT_REARFLAP_LEFT 6
#define BOAT_REARFLAP_RIGHT 7
#define BOAT_STATIC_PROP 8
#define BOAT_MOVING_PROP 9
#define BOAT_STATIC_PROP2 10
#define BOAT_MOVING_PROP2 11
#define MAX_BOAT_NODES 12

// the planes' frames, after the car's first 11
enum
{
    PLANE_NULL = 11,
    PLANE_STATIC_PROP,
    PLANE_MOVING_PROP,
    PLANE_STATIC_PROP2,
    PLANE_MOVING_PROP2,
    PLANE_RUDDER,
    PLANE_ELEVATOR_L,
    PLANE_ELEVATOR_R,
    PLANE_AILERON_L,
    PLANE_AILERON_R,
    PLANE_GEAR_L,
    PLANE_GEAR_R,
    PLANE_MISC_A,
    PLANE_MISC_B,
    MAX_PLANE_NODES,
};

// the peds' frames (CPed::m_aPedFrames' indices)
enum
{
    PED_NULL = 0,
    PED_TORSO,
    PED_HEAD,
    PED_UPPERARML,
    PED_UPPERARMR,
    PED_HANDL,
    PED_HANDR,
    PED_UPPERLEGL,
    PED_UPPERLEGR,
    PED_FOOTL,
    PED_FOOTR,
    PED_KNEER,
    PED_KNEEL,
    PED_LOWERARML,
    PED_LOWERARMR,
    PED_UPPERCLAVICLEL,
    PED_UPPERCLAVICLER,
    PED_NECK,
    PED_JAW,
    MAX_PED_NODES,
};

// the trains' frames (CTrain::m_aTrainNodes' indices)
enum
{
    TRAIN_NULL = 0,
    TRAIN_DOORLHS,
    TRAIN_DOORRHS,
    TRAIN_WHEEL_RF1,
    TRAIN_WHEEL_RF2,
    TRAIN_WHEEL_RF3,
    TRAIN_WHEEL_RR1,
    TRAIN_WHEEL_RR2,
    TRAIN_WHEEL_RR3,
    TRAIN_WHEEL_LF1,
    TRAIN_WHEEL_LF2,
    TRAIN_WHEEL_LF3,
    TRAIN_WHEEL_LR1,
    TRAIN_WHEEL_LR2,
    TRAIN_WHEEL_LR3,
    TRAIN_BOGIE_FRONT,
    TRAIN_BOGIE_REAR,
    MAX_TRAIN_NODES,
};

// the bikes' frames (CBike::m_aBikeNodes' indices)
enum
{
    BIKE_NULL = 0,
    BIKE_CHASSIS,
    BIKE_FORKS,
    BIKE_SWINGARM,
    BIKE_WHEEL_F,
    BIKE_WHEEL_R,
    BIKE_MUDGUARD_F,
    BIKE_HANDLEBARS,
    BIKE_MISC_A,
    BIKE_MISC_B,
    MAX_BIKE_NODES,
};

// the quad bikes' frames, after the car's first 11, and the BMXs'
#define QUAD_NULL 11
#define QUAD_BODY_F 12
#define QUAD_BODY_R 13
#define QUAD_SUSPENSION_RF 14
#define QUAD_SUSPENSION_LF 15
#define QUAD_REAR_AXLE 16
#define QUAD_HANDLEBARS 17
#define QUAD_MISC_A 18
#define QUAD_MISC_B 19
#define QUAD_MISC_C 20
#define MAX_QUAD_NODES 21
#define BMX_NULL 0
#define BMX_CHASSIS 1
#define BMX_FORKS 2
#define BMX_SWINGARM 3
#define BMX_WHEEL_F 4
#define BMX_WHEEL_R 5
#define BMX_HANDLEBARS 6
#define BMX_CHAINSET 7
#define BMX_PEDAL_L 8
#define BMX_PEDAL_R 9
#define MAX_BMX_NODES 10

// the fake helicopters' and fake planes' frames (fakeHeliIds' and fakePlaneIds' ids)
#define FAKE_HELI_NULL 0
#define FAKE_HELI_CHASSIS 1
#define FAKE_HELI_TOPROTOR 2
#define FAKE_HELI_REARROTOR 3
#define FAKE_HELI_TAIL 4
#define FAKE_HELI_TOPKNOT 5
#define FAKE_HELI_SKID_LEFT 6
#define FAKE_HELI_SKID_RIGHT 7
#define MAX_FAKE_HELI_NODES 8
#define FAKE_PLANE_NULL 0
#define FAKE_PLANE_CHASSIS 1
#define FAKE_PLANE_FRONTWHEELS 2
#define FAKE_PLANE_REARWHEELS 3
#define FAKE_PLANE_PROPELLER 4
#define MAX_FAKE_PLANE_NODES 5
