#pragma once

#include "../Collision/ColModel.h"            // GetBoundingBox's body needs CColModel
#include "../Core/KeyGen.h"
#include "../Core/_types.h"
#include "../World/Camera/Camera.h"

class C2dEffect;
class CAtomicModelInfo;
class CBoundingBox;
class CColModel;
class CDamageAtomicModelInfo;
class CLodAtomicModelInfo;
class CTimeInfo;

enum ModelInfoType
{
    MI_TYPE_NONE,
    MI_TYPE_ATOMIC,
    MI_TYPE_MLO,
    MI_TYPE_TIME,
    MI_TYPE_WEAPON,
    MI_TYPE_CLUMP,
    MI_TYPE_VEHICLE,
    MI_TYPE_PED,
    MI_TYPE_LOD,
    MI_TYPE_XTRACOMPS,
};

// m_flags bits
#define MI_HAS_BEEN_PRERENDERED 0x1
#define MI_DRAW_LAST 0x2
#define MI_DRAW_ADDITIVE 0x4
#define MI_DONT_WRITE_ZBUFFER 0x8
#define MI_DONT_CAST_SHADOWS 0x10
#define MI_IS_LOD 0x20
#define MI_IS_BACKFACE_CULLED 0x40
#define MI_OWNS_COLMODEL 0x80
#define MI_BASE_FLAGS_MASK 0xff            // the bits above: CAtomicModelInfo's and CClumpModelInfo's own flags start at 0x100

#define MI_DEFAULT_LOD_DISTANCE 2000.0f            // Init's m_lodDistance
#define MI_ALPHA_OPAQUE 255                        // m_alpha's full value
#define MI_ALPHA_FADE_IN_STEP 16                   // IncreaseAlpha's step

class CBaseModelInfo
{
protected:
    uint32 m_hashKey;
    int16 m_numRefs;
    int16 m_txdIndex;
    uint8 m_alpha;
    uint8 m_num2dEffects;
    int16 m_n2dEffects;
    int16 m_dynamicIndex;
    uint16 m_flags;            // ClumpCollisionStreamRead sets 0x800 in it
    CColModel* m_pColModel;
    float m_lodDistance;
    rw::Object* m_pRwObject;
    // optimisation: the col model's bound sphere without going to it, while CEntity's bounds generation matches
    CVector m_vecBoundOffset;
    float m_fBoundRadius;
    uint32 m_nBoundsGen;
    void CacheBounds(uint32 gen);

public:
    CBaseModelInfo();
    virtual ~CBaseModelInfo() {}
    virtual CAtomicModelInfo* AsAtomicModelInfoPtr()
    {
        return NULL;
    }
    virtual CDamageAtomicModelInfo* AsDamageAtomicModelInfoPtr()
    {
        return NULL;
    }
    virtual CLodAtomicModelInfo* AsLodAtomicModelInfoPtr()
    {
        return NULL;
    }
    virtual uint8 GetModelType() = 0;
    uint32 GetHashKey()
    {
        return m_hashKey;
    }
    const char* GetModelName();            // the name the model was defined with, NULL for none
    // the 0x20 bytes as gta_sa.exe lays them out (32-bit pointers), for sa-mp's ClientCheck
    void GetOriginalImage(uint8 (&image)[0x20]) const;
    float GetLodDistance()
    {
        return m_lodDistance * TheCamera.LODDistMultiplier;
    }
    float GetLodDistanceUnscaled()
    {
        return m_lodDistance;
    }
    void SetLodDistance(float dist)
    {
        m_lodDistance = dist;
    }
    void SetAlpha(uint8 alpha)
    {
        m_alpha = alpha;
    }
    uint8 GetAlpha()
    {
        return m_alpha;
    }
    uint32 GetHasBeenPreRendered()
    {
        return m_flags & MI_HAS_BEEN_PRERENDERED;
    }
    void SetHasBeenPreRendered(uint32 preRender)
    {
        if (preRender)
            m_flags |= MI_HAS_BEEN_PRERENDERED;
        else
            m_flags &= ~MI_HAS_BEEN_PRERENDERED;
    }
    uint32 GetDrawLast()
    {
        return m_flags & MI_DRAW_LAST;
    }
    void SetDrawLast(uint32 drawLast)
    {
        if (drawLast)
            m_flags |= MI_DRAW_LAST;
        else
            m_flags &= ~MI_DRAW_LAST;
    }
    uint32 GetDrawAdditive()
    {
        return m_flags & MI_DRAW_ADDITIVE;
    }
    void SetDrawAdditive(uint32 additive)
    {
        if (additive)
            m_flags |= MI_DRAW_ADDITIVE;
        else
            m_flags &= ~MI_DRAW_ADDITIVE;
    }
    uint32 GetDontWriteZBuffer()
    {
        return m_flags & MI_DONT_WRITE_ZBUFFER;
    }
    // no model name is kept, only its key
    void SetDontWriteZBuffer(uint32 dontWrite)
    {
        if (dontWrite)
            m_flags |= MI_DONT_WRITE_ZBUFFER;
        else
            m_flags &= ~MI_DONT_WRITE_ZBUFFER;
    }
    uint32 GetDontCastShadowsOn()
    {
        return m_flags & MI_DONT_CAST_SHADOWS;
    }
    void SetDontCastShadowsOn(uint32 dontWrite)
    {
        if (dontWrite)
            m_flags |= MI_DONT_CAST_SHADOWS;
        else
            m_flags &= ~MI_DONT_CAST_SHADOWS;
    }
    uint32 GetIsLod()
    {
        return m_flags & MI_IS_LOD;
    }
    void SetIsLod(uint32 lod)
    {
        if (lod)
            m_flags |= MI_IS_LOD;
        else
            m_flags &= ~MI_IS_LOD;
    }
    uint32 GetIsBackFaceCulled()
    {
        return m_flags & MI_IS_BACKFACE_CULLED;
    }
    void SetIsBackFaceCulled(uint32 coll)
    {
        if (coll)
            m_flags |= MI_IS_BACKFACE_CULLED;
        else
            m_flags &= ~MI_IS_BACKFACE_CULLED;
    }
    uint32 GetOwnsColModel()
    {
        return m_flags & MI_OWNS_COLMODEL;
    }
    void SetOwnsColModel(uint32 coll)
    {
        if (coll)
            m_flags |= MI_OWNS_COLMODEL;
        else
            m_flags &= ~MI_OWNS_COLMODEL;
    }
    bool HasColModel()
    {
        return m_pColModel != NULL;
    }
    bool DoesItOwnTheColModel()
    {
        return (m_flags & MI_OWNS_COLMODEL) ? true : false;
    }
    CColModel& GetColModel()
    {
        return *m_pColModel;
    }
    CBoundingBox& GetBoundingBox()
    {
        return *m_pColModel;
    }
    // GetBoundingBox's, gen is CEntity::ms_nBoundsGeneration
    const CVector& GetBoundOffset(uint32 gen)
    {
        if (m_nBoundsGen != gen)
            CacheBounds(gen);
        return m_vecBoundOffset;
    }
    float GetBoundRadius(uint32 gen)
    {
        if (m_nBoundsGen != gen)
            CacheBounds(gen);
        return m_fBoundRadius;
    }
    void SetColModel(CColModel* pColModel, bool bOwnColModel);
    void DeleteCollisionModel();
    bool IsDynamic()
    {
        return m_dynamicIndex != -1;
    }
    int32 GetDynamicIndex()
    {
        return m_dynamicIndex;
    }
    void SetDynamicIndex(int32 index)
    {
        m_dynamicIndex = index;
    }
    int32 GetNum2dEffects()
    {
        return m_num2dEffects;
    }
    C2dEffect* Get2dEffect(int32 i);
    void Add2dEffect(C2dEffect* pEffect);
    void AddRef();
    void RemoveRef();
    int32 GetNumRefs()
    {
        return m_numRefs;
    }
    void SetTexDictionary(const char* pName);
    void SetTexDictionary(int32 index);
    int32 GetTexDictionary()
    {
        return m_txdIndex;
    }
    void ClearTexDictionary();
    void AddTexDictionaryRef();
    void RemoveTexDictionaryRef();
    virtual CTimeInfo* GetTimeInfo()
    {
        return NULL;
    }
    virtual void Init();
    virtual void Shutdown();
    virtual void InitCopy(const char* pName);            // a copy's own state: nothing's loaded or held, the collision stays the first one's
    virtual void DeleteRwObject() = 0;
    virtual int32 GetRwModelType() = 0;
    virtual rw::Object* CreateInstance() = 0;
    virtual rw::Object* CreateInstance(rw::Matrix* pMatrix) = 0;
    rw::Object* GetRwObject()
    {
        return m_pRwObject;
    }
    virtual void SetAnimFile(const char* pName) {}
    virtual void ConvertAnimFileIndex() {}
    virtual int32 GetAnimFileIndex()
    {
        return -1;
    }
    void SetModelName(const char* pName);
    void IncreaseAlpha()
    {
        if (m_alpha < MI_ALPHA_OPAQUE - MI_ALPHA_FADE_IN_STEP)
            m_alpha += MI_ALPHA_FADE_IN_STEP;
        else
            m_alpha = MI_ALPHA_OPAQUE;
    }
};
