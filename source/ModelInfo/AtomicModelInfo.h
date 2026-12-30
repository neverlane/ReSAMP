#pragma once

#include "BaseModelInfo.h"

#define MI_ATOMIC_SPECIAL_MASK 0x7800
#define MI_ATOMIC_SPECIAL_SHIFT 11
#define MI_IS_UPGRADE 0x8000
#define MI_REPLACEMENT_UPGRADE 0x100
#define MI_UPGRADE_ID_SHIFT 10
#define MI_ATOMIC_TREE 1
#define MI_ATOMIC_PALMTREE 2
#define MI_ATOMIC_CODEGLASS 4
#define MI_ATOMIC_ARTISTGLASS 5
#define MI_ATOMIC_TAG 6
#define MI_ATOMIC_GARAGEDOOR 7
#define MI_ATOMIC_CRANE 9
#define MI_ATOMIC_NO_COVER 11
#define MI_DONT_COLLIDE_WITH_FLYER 0x400
#define MI_PLANT_FRIENDLY 0x200
#define MI_ATOMIC_DISPLAY_WET_ONLY 10
#define MI_WET_ROAD_REFLECTION 0x100

#define MI_UPGRADE_ID_MASK 0x7c00            // the upgrade id's bits (VEH_UPGRADE_* or a CAR_* node), MI_UPGRADE_ID_SHIFT up
// SetupVehicleUpgradeFlags' name prefixes, each table ended by a NULL
#define NUM_UPGRADE_PREFIXES 13
#define NUM_REPLACEMENT_PREFIXES 8

class CAtomicModelInfo : public CBaseModelInfo
{
public:
    CAtomicModelInfo() {}
    virtual CAtomicModelInfo* AsAtomicModelInfoPtr()
    {
        return this;
    }
    virtual void Init();
    virtual rw::Object* CreateInstance();
    virtual rw::Object* CreateInstance(rw::Matrix* pMatrix);
    virtual void DeleteRwObject();
    virtual uint8 GetModelType()
    {
        return MI_TYPE_ATOMIC;
    }
    virtual int32 GetRwModelType()
    {
        return rw::Atomic::ID;
    }
    virtual void SetAtomic(rw::Atomic* pAtomic);
    rw::Atomic* GetAtomic()
    {
        return (rw::Atomic*)m_pRwObject;
    }
    uint32 GetWetRoadReflection() const
    {
        return m_flags & MI_WET_ROAD_REFLECTION;
    }
    void SetWetRoadReflection(uint32 useWetRoadReflection)
    {
        if (useWetRoadReflection)
            m_flags |= MI_WET_ROAD_REFLECTION;
        else
            m_flags &= ~MI_WET_ROAD_REFLECTION;
    }
    uint32 GetIsCodeGlass() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_CODEGLASS << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsCodeGlass(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_CODEGLASS << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsArtistGlass() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_ARTISTGLASS << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsArtistGlass(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_ARTISTGLASS << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsTag(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_TAG << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsGarageDoor() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_GARAGEDOOR << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsGarageDoor(uint32 isGarageDoor)
    {
        if (isGarageDoor)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_GARAGEDOOR << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsTree() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_TREE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsTree(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_TREE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsPalmTree() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_PALMTREE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsPalmTree(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_PALMTREE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetDontCollideWithFlyer() const
    {
        return m_flags & MI_DONT_COLLIDE_WITH_FLYER;
    }
    void SetDontCollideWithFlyer(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags |= MI_DONT_COLLIDE_WITH_FLYER;
        else
            m_flags &= ~MI_DONT_COLLIDE_WITH_FLYER;
    }
    uint32 GetIsPlantFriendly() const
    {
        return m_flags & MI_PLANT_FRIENDLY;
    }
    void SetIsPlantFriendly(uint32 isPFriendly)
    {
        if (isPFriendly)
            m_flags |= MI_PLANT_FRIENDLY;
        else
            m_flags &= ~MI_PLANT_FRIENDLY;
    }
    uint32 GetIsAnyTree() const
    {
        return GetIsTree() || GetIsPalmTree();
    }
    uint32 GetIsCrane() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_CRANE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsDisplayInWetOnly(uint32 isDisplayWet)
    {
        if (isDisplayWet)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_DISPLAY_WET_ONLY << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetDoesNotProvideCover(uint32 Arg)
    {
        if (Arg)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_NO_COVER << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsUpgrade() const
    {
        return m_flags & MI_IS_UPGRADE;
    }
    uint32 GetIsReplacementUpgrade() const
    {
        return m_flags & MI_REPLACEMENT_UPGRADE;
    }
    uint32 GetUpgradeId() const
    {
        return (m_flags & MI_UPGRADE_ID_MASK) >> MI_UPGRADE_ID_SHIFT;
    }
    void SetupVehicleUpgradeFlags(const char* pName);
};

class CDamageAtomicModelInfo : public CAtomicModelInfo
{
protected:
    rw::Atomic* m_pDamageAtomic;
    static bool m_bCreateDamagedVersion;

public:
    static void SetCreateDamagedVersion(bool bDamaged)
    {
        m_bCreateDamagedVersion = bDamaged;
    }
    CDamageAtomicModelInfo() {}
    virtual CDamageAtomicModelInfo* AsDamageAtomicModelInfoPtr()
    {
        return this;
    }
    virtual void Init();
    void SetDamagedAtomic(rw::Atomic* pAtomic);
    virtual rw::Object* CreateInstance();
    virtual rw::Object* CreateInstance(rw::Matrix* pMatrix);
    virtual void DeleteRwObject();
};
