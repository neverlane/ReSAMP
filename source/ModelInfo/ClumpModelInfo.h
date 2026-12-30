#pragma once

#include "../Collision/ColModel.h"
#include "BaseModelInfo.h"

typedef struct
{
    const char* pName;
    int32 hierId;
    uint32 flags;
} RwObjectNameIdAssocation;

// RwObjectNameIdAssocation::flags, for the vehicles' frames
#define VEHCOMP_NO_FRAME_ID 0x1                  // SetFrameIds gives the frame no hierarchy id
#define VEHCOMP_DAMAGEABLE 0x2                   // has an _ok and a _dam atomic
#define VEHCOMP_WHEEL 0x4                        // gets a copy of the VEHCOMP_PARENT_WHEEL frame's atomic
#define VEHCOMP_POSITION 0x8                     // a dummy: its position is kept (CVehicleStructure::m_positions) and the frame destroyed
#define VEHCOMP_DOOR 0x10                        // counted in m_numDoors
#define VEHCOMP_LEFT 0x20                        // VEHICLE_ATOMIC_LEFT
#define VEHCOMP_RIGHT 0x40                       // VEHICLE_ATOMIC_RIGHT
#define VEHCOMP_FRONT 0x80                       // VEHICLE_ATOMIC_FRONT
#define VEHCOMP_REAR 0x100                       // VEHICLE_ATOMIC_REAR
#define VEHCOMP_EXTRA 0x200                      // an extra (CVehicleStructure::m_pXtraAtomic)
#define VEHCOMP_ALPHA 0x400                      // VEHICLE_ATOMIC_ALPHA
#define VEHCOMP_WINDSCREEN 0x800                 // only on windscreens; nothing here reads it
#define VEHCOMP_FLAT 0x1000                      // VEHICLE_ATOMIC_FLAT
#define VEHCOMP_REARDOOR 0x2000                  // VEHICLE_ATOMIC_REARDOOR
#define VEHCOMP_FRONTDOOR 0x4000                 // VEHICLE_ATOMIC_FRONTDOOR
#define VEHCOMP_TOP 0x8000                       // VEHICLE_ATOMIC_TOP
#define VEHCOMP_PARENT_WHEEL 0x10000             // the wheel whose atomic the VEHCOMP_WHEEL frames copy
#define VEHCOMP_UPGRADE_POSN 0x20000             // an upgrade's position (CVehicleStructure::m_upgrades)
#define VEHCOMP_PARENT_CLONE 0x100000            // the frame whose atomic the VEHCOMP_CLONE frames copy
#define VEHCOMP_CLONE 0x200000                   // gets a copy of the VEHCOMP_PARENT_CLONE frame's atomic
#define VEHCOMP_DONTCULL 0x400000                // VEHICLE_ATOMIC_DONTCULL

typedef struct
{
    const char* pName;
    rw::Object* pObject;
} RwObjectNameAssoc;

typedef struct
{
    int32 id;
    rw::Object* pObject;
} RwObjectIdAssoc;

// CBaseModelInfo::m_flags above the base bits, for clumps
#define MI_CLUMP_IS_ANIMATED 0x100
#define MI_CLUMP_HAS_COMPLEX_HIERARCHY 0x200
#define MI_CLUMP_IS_DOOR 0x400
#define MI_CLUMP_COLLISION_STREAMED_WITH_MODEL 0x800

#define MI_SKINNED_BOUND_SPHERE_SCALE 1.2f            // SetClump's growth of a skinned clump's bounding sphere

class CClumpModelInfo : public CBaseModelInfo
{
protected:
    intptr_t m_animFileIndex;            // the name of the animation file, until ConvertAnimFileIndex swaps it for the animation block's index

public:
    CClumpModelInfo() {}
    virtual void Init();
    virtual void Shutdown();
    virtual CBoundingBox& GetBoundingBox()
    {
        return GetColModel();
    }
    virtual uint8 GetModelType()
    {
        return MI_TYPE_CLUMP;
    }
    virtual int32 GetRwModelType()
    {
        return rw::Clump::ID;
    }
    virtual rw::Object* CreateInstance();
    virtual rw::Object* CreateInstance(rw::Matrix* pMatrix);
    virtual void DeleteRwObject();
    virtual void SetClump(rw::Clump* pClump);
    rw::Clump* GetClump()
    {
        return (rw::Clump*)m_pRwObject;
    }
    virtual void SetAnimFile(const char* pName);
    virtual void ConvertAnimFileIndex();
    // an index again once ConvertAnimFileIndex has run
    virtual int32 GetAnimFileIndex()
    {
        return (int32)m_animFileIndex;
    }
    uint32 GetIsAnimated() const
    {
        return m_flags & MI_CLUMP_IS_ANIMATED;
    }
    void SetIsAnimated(uint32 bIsAnimated)
    {
        if (bIsAnimated)
            m_flags |= MI_CLUMP_IS_ANIMATED;
        else
            m_flags &= ~MI_CLUMP_IS_ANIMATED;
    }
    uint32 GetHasComplexHierarchy() const
    {
        return m_flags & MI_CLUMP_HAS_COMPLEX_HIERARCHY;
    }
    void SetHasComplexHierarchy(uint32 bIsComplex)
    {
        if (bIsComplex)
            m_flags |= MI_CLUMP_HAS_COMPLEX_HIERARCHY;
        else
            m_flags &= ~MI_CLUMP_HAS_COMPLEX_HIERARCHY;
    }
    void SetIsDoor(uint32 isDoor)
    {
        if (isDoor)
            m_flags |= MI_CLUMP_IS_DOOR;
        else
            m_flags &= ~MI_CLUMP_IS_DOOR;
    }
    uint32 GetWasCollisionStreamedWithModel()
    {
        return m_flags & MI_CLUMP_COLLISION_STREAMED_WITH_MODEL;
    }
    void SetCollisionWasStreamedWithModel(uint32 coll)
    {
        if (coll)
            m_flags |= MI_CLUMP_COLLISION_STREAMED_WITH_MODEL;
        else
            m_flags &= ~MI_CLUMP_COLLISION_STREAMED_WITH_MODEL;
    }
    static rw::Frame* GetFrameFromId(rw::Clump* pClump, int32 id);
    static rw::Frame* GetFrameFromName(rw::Clump* pClump, const char* pName);
    static void FillFrameArray(rw::Clump* pClump, rw::Frame** ppFrame);
    static rw::Atomic* SetAtomicRendererCB(rw::Atomic* pAtomic, void* pData);

protected:
    void SetFrameIds(RwObjectNameIdAssocation* pAssocArray);
    static rw::Frame* FindFrameFromNameCB(rw::Frame* pFrame, void* pData);
    static rw::Frame* FindFrameFromNameWithoutIdCB(rw::Frame* pFrame, void* pData);
    static rw::Frame* FindFrameFromIdCB(rw::Frame* pFrame, void* pData);
    static rw::Frame* FillFrameArrayCB(rw::Frame* pFrame, void* pData);
};
