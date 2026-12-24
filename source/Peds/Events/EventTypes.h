#pragma once

class CEventTypes
{
public:
    // the original's numbers, of the events that are left
    enum eEventType
    {
        EVENT_VEHICLE_COLLISION = 1,
        EVENT_OBJECT_COLLISION = 5,
        EVENT_BUILDING_COLLISION = 6,
        EVENT_KNOCK_OFF_BIKE = 8,
        EVENT_DAMAGE = 9,
        EVENT_DEATH = 10,
        EVENT_SCRIPT_COMMAND = 32,
        EVENT_IN_AIR = 33,
        EVENT_VEHICLE_DIED = 35,
        EVENT_CAR_UPSIDE_DOWN = 45,
        EVENT_ON_FIRE = 58,
        EVENT_HIT_BY_WATER_CANNON = 64,
        EVENT_IN_WATER = 66,
        EVENT_ON_ESCALATOR = 73,
        EVENT_STUCK_IN_AIR = 92,
    };
};
