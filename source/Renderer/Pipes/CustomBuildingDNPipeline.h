#pragma once

#include "../../Core/_types.h"
#include "CustomPipelinesCommon.h"

#define CUSTOM_BUILDING_DN_PIPE_ID 0x53F20098
#define rwID_EXTRAVERTCOLOURPLUGIN 0x253F2F9

struct CDNGeomExtension
{
    rw::RGBA* m_pNightColTable;
    rw::RGBA* m_pDayColTable;
    float m_fCurrentDNValue;
};

class CCustomBuildingDNPipeline
{
    static rwpipe::ObjPipeline* ObjPipeline;
    static float m_fDNBalanceParam;
    static uint32 m_AtmDNWorkingIndex;
    static rw::bool32 m_bCameraChange;
    friend void UpdateDNWorkingIndex(uint32 index);
    friend void nvc(rw::Atomic* pAtomic, rw::bool32 bForce);

public:
    static int32 ms_extraVertColourPluginOffset;

private:
    static rw::Material* CustomPipeMaterialSetup(rw::Material* pMaterial, void* __unused__);
    static void* pluginExtraVertColourConstructorCB(void* object, int32 offset, int32 size);
    static void* pluginExtraVertColourDestructorCB(void* object, int32 offset, int32 size);
    static rw::Stream* pluginExtraVertColourStreamReadCB(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size);
    static rw::Stream* pluginExtraVertColourStreamWriteCB(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size);
    static int32 pluginExtraVertColourStreamGetSizeCB(void* pData, int32 offset, int32 size);
    static void CustomPipeRenderCB(const rwpipe::DrawItem* pItem, rwpipe::InstanceDataHeader* header);
    static rwpipe::ObjPipeline* CreateCustomObjPipe();

public:
    CCustomBuildingDNPipeline();
    ~CCustomBuildingDNPipeline();
    static rw::bool32 CreatePipe();
    static void DestroyPipe();
    static rw::Atomic* CustomPipeAtomicSetup(rw::Atomic* pAtomic);
    static rw::bool32 ExtraVertColourPluginAttach();
    static uint8* GetExtraVertColourPtr(rw::Geometry* pGeom);
    static void SetDNBalanceParam(float b)
    {
        m_fDNBalanceParam = b;
    }
    static float GetDNBalanceParam()
    {
        return m_fDNBalanceParam;
    }
    static void SetFxEnvTexture(rw::Material* pMaterial, rw::Texture* fxTexture);
    static rw::Texture* GetFxEnvTexture(rw::Material* pMaterial);
    static float GetFxEnvShininess(rw::Material* pMaterial);
};

void UpdateDNWorkingIndex(uint32 index);            // steps m_bCameraChange (& 0xF) and sets m_AtmDNWorkingIndex to its argument

void nvc(rw::Atomic* pAtomic, rw::bool32 bForce);            // the night vertex colour switch for an atomic and for a clump's atomics
void nvcClump(rw::Clump* pClump, rw::bool32 bForce);
