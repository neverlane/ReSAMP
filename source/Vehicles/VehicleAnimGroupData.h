#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

#include <string.h>

// CVehicleAnimGroup::m_specialFlags' bits, named from the accessors that test them (whose polarity is unconfirmed)
#define VAG_SPECIAL_NO_CLOSE_DOOR_AFTER_GETTING_OUT 0x1
#define VAG_SPECIAL_NO_CLOSE_DOOR_AFTER_GETTING_IN 0x2
#define VAG_SPECIAL_KART_DRIVE_ANIMS 0x4
#define VAG_SPECIAL_TRUCK_DRIVE_ANIMS 0x8
#define VAG_SPECIAL_LOCKED_DOOR 0x20
#define VAG_SPECIAL_NO_OPEN_DOOR_BEFORE_GETTING_IN 0x40

// CVehicleAnimGroupData::m_vehicleAnimGroups' size
#define NUM_VEHICLE_ANIM_GROUPS 30

class CVehicleAnimGroup
{
public:
    // m_criticalBlendTimes' indices
    enum
    {
        GET_IN,
        JUMP_OUT,
        GET_OUT,
        JACKED_OUT,
        FALL_OUT,
        MAX_INOUT,
    };

    // the door offsets' indices
    enum
    {
        ANIM_OFFSET_GET_IN_FRONT_DOOR,
        ANIM_OFFSET_GET_IN_REAR_DOOR,
        ANIM_OFFSET_GET_IN_WINDOW,
        ANIM_OFFSET_GET_OUT_FRONT_DOOR,
        ANIM_OFFSET_GET_OUT_REAR_DOOR,
        ANIM_OFFSET_JACKED_LHS,
        ANIM_OFFSET_JACKED_RHS,
        MAX_ANIM_OFFSETS,
    };

    // the door times' indices
    enum
    {
        DOOR_TIME_OPEN_OUTSIDE,
        DOOR_TIME_CLOSE_INSIDE,
        DOOR_TIME_OPEN_INSIDE,
        DOOR_TIME_CLOSE_OUTSIDE,
        MAX_DOOR_TIMES,
    };

private:
    int8 m_firstGroup;
    int8 m_secondGroup;
    int m_flags;
    int m_specialFlags;
    float m_criticalBlendTimes[MAX_INOUT];
    float m_processDoorStartTimes[MAX_DOOR_TIMES];
    float m_processDoorStopTimes[MAX_DOOR_TIMES];
    CVector m_offsets[MAX_ANIM_OFFSETS];

public:
    // only the first five door offsets are zeroed (the loop runs to MAX_INOUT), the last two are left alone
    CVehicleAnimGroup()
    {
        int i;
        m_firstGroup = 0;
        m_secondGroup = 0;
        m_flags = 0;
        m_specialFlags = 0;
        for (i = 0; i < MAX_INOUT; i++)
        {
            m_criticalBlendTimes[i] = 0.0f;
            m_offsets[i] = CVector(0.0f, 0.0f, 0.0f);
        }
        for (i = 0; i < MAX_DOOR_TIMES; i++)
        {
            m_processDoorStartTimes[i] = 0.0f;
            m_processDoorStopTimes[i] = 0.0f;
        }
    }
    ~CVehicleAnimGroup() {}
    CVehicleAnimGroup& operator=(const CVehicleAnimGroup& src)
    {
        From(src);
        return *this;
    }
    void From(const CVehicleAnimGroup& src)
    {
        int i;
        m_firstGroup = src.m_firstGroup;
        m_secondGroup = src.m_secondGroup;
        m_flags = src.m_flags;
        m_specialFlags = src.m_specialFlags;
        for (i = 0; i < MAX_INOUT; i++)
            m_criticalBlendTimes[i] = src.m_criticalBlendTimes[i];
        for (i = 0; i < MAX_DOOR_TIMES; i++)
        {
            m_processDoorStartTimes[i] = src.m_processDoorStartTimes[i];
            m_processDoorStopTimes[i] = src.m_processDoorStopTimes[i];
        }
    }
    int GetGroup(const int index);
    void Set(const int8 firstGroup, const int8 secondGroup, const int flags, const int specialFlags, const float* pCriticalBlendTimes, const float* pProcessDoorStartTimes,
             const float* pProcessDoorStopTimes)
    {
        int i;
        m_firstGroup = firstGroup;
        m_secondGroup = secondGroup;
        m_flags = flags;
        m_specialFlags = specialFlags;
        for (i = 0; i < MAX_INOUT; i++)
            m_criticalBlendTimes[i] = pCriticalBlendTimes[i];
        for (i = 0; i < MAX_DOOR_TIMES; i++)
        {
            m_processDoorStartTimes[i] = pProcessDoorStartTimes[i];
            m_processDoorStopTimes[i] = pProcessDoorStopTimes[i];
        }
    }
    float ComputeCriticalBlendTime(const int index);
    CVector ComputeAnimDoorOffsets(const int offsetType);
    void ComputeProcessDoorTimes(const int iProcessType, float& fStart, float& fStop)
    {
        fStart = m_processDoorStartTimes[iProcessType];
        fStop = m_processDoorStopTimes[iProcessType];
    }
    // the polarity of these flags is unconfirmed
    bool DoCloseDoorAfterGettingOut() const
    {
        return (m_specialFlags & VAG_SPECIAL_NO_CLOSE_DOOR_AFTER_GETTING_OUT) == 0;
    }
    bool DoCloseDoorAfterGettingIn() const
    {
        return (m_specialFlags & VAG_SPECIAL_NO_CLOSE_DOOR_AFTER_GETTING_IN) == 0;
    }
    bool DoOpenDoorBeforeGettingIn() const
    {
        return (m_specialFlags & VAG_SPECIAL_NO_OPEN_DOOR_BEFORE_GETTING_IN) == 0;
    }
    bool RunSpecialLockedDoor() const
    {
        return (m_specialFlags & VAG_SPECIAL_LOCKED_DOOR) ? true : false;
    }
    bool UseKartDriveAnims() const
    {
        return (m_specialFlags & VAG_SPECIAL_KART_DRIVE_ANIMS) ? true : false;
    }
    bool UseTruckDriveAnims() const
    {
        return (m_specialFlags & VAG_SPECIAL_TRUCK_DRIVE_ANIMS) ? true : false;
    }
};

class CVehicleAnimGroupData
{
public:
    // declared but never defined
    CVehicleAnimGroupData();
    static CVehicleAnimGroup m_vehicleAnimGroups[NUM_VEHICLE_ANIM_GROUPS];
    static void Set(const int groupIndex, const CVehicleAnimGroup& a)
    {
        m_vehicleAnimGroups[groupIndex] = a;
    }
    static int GetAnimGroup(const int groupIndex, const int animIndex)
    {
        return m_vehicleAnimGroups[groupIndex].GetGroup(animIndex);
    }
    static float ComputeCriticalBlendTime(const int groupIndex, const int animIndex)
    {
        return m_vehicleAnimGroups[groupIndex].ComputeCriticalBlendTime(animIndex);
    }
    static CVector ComputeAnimDoorOffsets(const int groupIndex, const int offsetType)
    {
        return m_vehicleAnimGroups[groupIndex].ComputeAnimDoorOffsets(offsetType);
    }
    static void ComputeProcessDoorTimes(const int groupIndex, const int iProcessType, float& fStart, float& fStop)
    {
        m_vehicleAnimGroups[groupIndex].ComputeProcessDoorTimes(iProcessType, fStart, fStop);
    }
    static bool DoCloseDoorAfterGettingOut(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoCloseDoorAfterGettingOut();
    }
    static bool DoCloseDoorAfterGettingIn(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoCloseDoorAfterGettingIn();
    }
    static bool DoOpenDoorBeforeGettingIn(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoOpenDoorBeforeGettingIn();
    }
    static bool RunSpecialLockedDoor(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].RunSpecialLockedDoor();
    }
    static bool UseKartDriveAnims(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].UseKartDriveAnims();
    }
    static bool UseTruckDriveAnims(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].UseTruckDriveAnims();
    }
};
