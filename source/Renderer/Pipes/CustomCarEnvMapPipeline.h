#pragma once

#include "../../Core/Maths/CompressedFloat.h"
#include "../../Core/Templates/Pool.h"
#include "../../Core/_types.h"
#include "CustomPipelinesCommon.h"

#include <string.h>

// the pipeline's ID (GetPipelineID) and its plugins'
#define CUSTOM_CAR_ENVMAP_PIPE_ID 0x53F2009A
#define rwID_CUSTOMENVMAPMATPLUGIN 0x253F2FC
#define rwID_CUSTOMENVMAPATMPLUGIN 0x253F2F4
#define rwID_CUSTOMSPECMAPMATPLUGIN 0x253F2F6

struct CustomEnvMapPipeMaterialDiskData
{
    float fEnvScaleX;
    float fEnvScaleY;
    float fEnvTransSclX;
    float fEnvTransSclY;
    float fShininess;
    // the file's layout has a 32-bit pointer here, so the record stays 24 bytes on 64-bit
    uint32 pEnvTexture;
};
static_assert(sizeof(CustomEnvMapPipeMaterialDiskData) == 24, "env map plugin record as in the files");

struct CustomEnvMapPipeMaterialData
{
    CompressedFloat8 cfEnvScaleX;
    CompressedFloat8 cfEnvScaleY;
    CompressedFloat8 cfEnvTransSclX;
    CompressedFloat8 cfEnvTransSclY;
    uint8 cfShininess;
    uint8 __pad0;
    uint16 nCurrentRenderFrame;
    rw::Texture* pEnvTexture;
    float GetfEnvScaleX()
    {
        return DecompressTranslationFloat8(cfEnvScaleX);
    }
    float GetfEnvScaleY()
    {
        return DecompressTranslationFloat8(cfEnvScaleY);
    }
    void SetfEnvScaleX(float sx)
    {
        cfEnvScaleX = CompressTranslationFloat8(sx);
    }
    void SetfEnvScaleY(float sy)
    {
        cfEnvScaleY = CompressTranslationFloat8(sy);
    }

    float GetfEnvTransSclX()
    {
        return DecompressTranslationFloat8(cfEnvTransSclX);
    }
    float GetfEnvTransSclY()
    {
        return DecompressTranslationFloat8(cfEnvTransSclY);
    }
    void SetfEnvTransSclX(float tx)
    {
        cfEnvTransSclX = CompressTranslationFloat8(tx);
    }
    void SetfEnvTransSclY(float ty)
    {
        cfEnvTransSclY = CompressTranslationFloat8(ty);
    }

    float GetfShininess()
    {
        return (cfShininess * (1.0f / 255.0f));
    }
    void SetfShininess(float s)
    {
        cfShininess = s * 255.0f;
    }
};

struct CustomEnvMapPipeAtomicData
{
    float fOffsetU;
    float fPrevMapPosX;
    float fPrevMapPosY;
};

struct CustomSpecMapPipeMaterialDiskData
{
    float fSpecularity;
    char cName[24];
};

struct CustomSpecMapPipeMaterialData
{
    float fSpecularity;
    rw::Texture* pSpecularTexture;
};

// the pools' sizes
#define NUM_ENVMAP_PIPE_MATERIAL_DATA 4096
#define NUM_ENVMAP_PIPE_ATOMIC_DATA 1024
#define NUM_SPECMAP_PIPE_MATERIAL_DATA 4096

typedef class CPool<CustomEnvMapPipeMaterialData, CustomEnvMapPipeMaterialData> CustomEnvMapPipeMaterialDataPool;

typedef class CPool<CustomEnvMapPipeAtomicData, CustomEnvMapPipeAtomicData> CustomEnvMapPipeAtomicDataPool;

typedef class CPool<CustomSpecMapPipeMaterialData, CustomSpecMapPipeMaterialData> CustomSpecMapPipeMaterialDataPool;

class CCustomCarEnvMapPipeline
{
    static rwpipe::ObjPipeline* ObjPipeline;

public:
    static int32 ms_envMapPluginOffset;
    static CustomEnvMapPipeMaterialDataPool* m_gEnvMapPipeMatDataPool;
    static CustomEnvMapPipeMaterialData fakeEnvMapPipeMatData;
    static float m_EnvMapLightingMult;
    static int32 ms_envMapAtmPluginOffset;
    static CustomEnvMapPipeAtomicDataPool* m_gEnvMapPipeAtmDataPool;
    static int32 ms_specularMapPluginOffset;
    static CustomSpecMapPipeMaterialDataPool* m_gSpecMapPipeMatDataPool;

private:
    static void* pluginEnvMatDestructorCB(void* object, int32 offsetInObject, int32 sizeInObject);
    static void* pluginEnvMatConstructorCB(void* object, int32 offsetInObject, int32 sizeInObject);
    static void* pluginEnvMatCopyConstructorCB(void* dstObject, void* srcObject, int32 offsetInObject, int32 sizeInObject);
    static rw::Stream* pluginEnvMatStreamWriteCB(rw::Stream* stream, int32 binaryLength, void* object, int32 offsetInObject, int32 sizeInObject);
    static rw::Stream* pluginEnvMatStreamReadCB(rw::Stream* stream, int32 binaryLength, void* object, int32 offsetInObject, int32 sizeInObject);
    static int32 pluginEnvMatStreamGetSizeCB(void* object, int32 offsetInObject, int32 sizeInObject);
    static void* pluginEnvAtmDestructorCB(void* object, int32 offsetInObject, int32 sizeInObject);
    static void* pluginEnvAtmConstructorCB(void* object, int32 offsetInObject, int32 sizeInObject);
    static void* pluginEnvAtmCopyConstructorCB(void* dstObject, void* srcObject, int32 offsetInObject, int32 sizeInObject);
    static void* pluginSpecMatConstructorCB(void* object, int offsetInObject, int sizeInObject);
    static void* pluginSpecMatDestructorCB(void* object, int offsetInObject, int sizeInObject);
    static void* pluginSpecMatCopyConstructorCB(void* dstObject, void* srcObject, int offsetInObject, int sizeInObject);
    static rw::Stream* pluginSpecMatStreamWriteCB(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size);
    static rw::Stream* pluginSpecMatStreamReadCB(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size);
    static int32 pluginSpecMatStreamGetSizeCB(void* pData, int32 offset, int32 size);
    static rw::bool32 IsTextureUsingEnvMap2FX(rw::Texture* pTexture)
    {
        return pTexture->name[0] == 'x';
    }
    static rw::bool32 IsCustomEnvMapPipeMaterialDataDefault(CustomEnvMapPipeMaterialData* pData)
    {
        return memcmp(pData, &fakeEnvMapPipeMatData, sizeof(CustomEnvMapPipeMaterialData)) == 0;
    }
    static void SetCustomEnvMapPipeMaterialDataDefaults(CustomEnvMapPipeMaterialData* pData);
    static rw::Material* CustomPipeMaterialSetup(rw::Material* pMaterial, void* __unused__);
    static rwpipe::ObjPipeline* CreateCustomObjPipe();
#ifndef RW_METAL
    static void CustomPipeRenderCB(rw::Atomic* atomic, rwpipe::InstanceDataHeader* header);
#endif

public:
    CCustomCarEnvMapPipeline();
    ~CCustomCarEnvMapPipeline();
    static rw::bool32 CreatePipe(bool (*pHasNoExtraPasses)(rw::Atomic*));
    static void DestroyPipe();
    static rw::bool32 RegisterPlugin();
    static CustomEnvMapPipeAtomicData* AllocEnvMapPipeAtomicData(rw::Atomic* pAtomic);
    static void SetCustomEnvMapPipeAtomicDataDefaults(CustomEnvMapPipeAtomicData* pData);
    static void SetFxEnvTexture(rw::Material* pMaterial, rw::Texture* fxTexture);
    static rw::Texture* GetFxEnvTexture(rw::Material* pMaterial);
    static float GetFxEnvShininess(rw::Material* pMaterial);
    static void SetEnvMapLightingMult(float m)
    {
        m_EnvMapLightingMult = m;
    }
    static float GetEnvMapLightingMult()
    {
        return m_EnvMapLightingMult;
    }
    static CustomEnvMapPipeMaterialData* DuplicateCustomEnvMapPipeMaterialData(CustomEnvMapPipeMaterialData** ppData);
    static rw::Texture* GetFxSpecTexture(rw::Material* pMaterial);
    static float GetFxSpecSpecularity(rw::Material* pMaterial);
    static rw::Atomic* CustomPipeAtomicSetup(rw::Atomic* pAtomic);
    // the body dirt (0 to 15) of the vehicle drawn next, its reflections fade with it. 0 after it (CVehicle::Render and
    // CVehicle::ResetAfterRender)
    static void UpdateSpecularLight();
    static void SetDirtLevel(uint32 dirtLevel);
};

// the material's slot in the env map plugin
#define ENVMAPPIPEDATAPTRPTR(_material) ((CustomEnvMapPipeMaterialData**)((uint8*)(_material) + CCustomCarEnvMapPipeline::ms_envMapPluginOffset))
// the material's data itself
#define ENVMAPPIPEDATAPTR(_material) (*ENVMAPPIPEDATAPTRPTR(_material))
