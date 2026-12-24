#include "CarFXRenderer.h"

#include "../RwStuff/PipelinePlugin.h"
#include "../RwStuff/RwHelpers.h"
#include "../RwStuff/TxdStore.h"
#include "CustomCarEnvMapPipeline.h"

rw::Texture* CCarFXRenderer::ms_aDirtTextures[NUM_DIRT_TEXTURES];

rw::bool32 CCarFXRenderer::Initialise(bool (*pHasNoExtraPasses)(rw::Atomic*))
{
    if (!CCustomCarEnvMapPipeline::CreatePipe(pHasNoExtraPasses))
        return FALSE;

    return TRUE;
}

void CCarFXRenderer::Shutdown()
{
    for (int32 i = 0; i < NUM_DIRT_TEXTURES; i++)
    {
        if (ms_aDirtTextures[i])
        {
            ms_aDirtTextures[i]->destroy();
            ms_aDirtTextures[i] = NULL;
        }
    }

    CCustomCarEnvMapPipeline::DestroyPipe();
}

rw::bool32 CCarFXRenderer::RegisterPlugins()
{
    if (!CCustomCarEnvMapPipeline::RegisterPlugin())
        return FALSE;

    return TRUE;
}

rw::Atomic* CCarFXRenderer::CustomCarPipeAtomicSetup(rw::Atomic* pAtomic)
{
    return CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(pAtomic);
}

static rw::Atomic* customCarPipelineSetupAtomicCB(rw::Atomic* pAtomic, void* data)
{
    return CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
}

rw::Clump* CCarFXRenderer::CustomCarPipeClumpSetup(rw::Clump* pClump)
{
    FORLIST(lnk, pClump->atomics) if (!customCarPipelineSetupAtomicCB(rw::Atomic::fromClump(lnk), NULL)) break;

    return pClump;
}

rw::Atomic* CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(rw::Atomic* pAtomic, void* pData)
{
    CustomCarPipeAtomicSetup(pAtomic);

    return pAtomic;
}

rw::bool32 CCarFXRenderer::IsCCPCPipelineAttached(rw::Atomic* pAtomic)
{
    uint32 pipeID = GetPipelineID(pAtomic);
    if (pipeID == CUSTOM_CAR_ENVMAP_PIPE_ID)
        return TRUE;
    return FALSE;
}

void CCarFXRenderer::SetFxEnvMapLightMult(float m)
{
    CCustomCarEnvMapPipeline::SetEnvMapLightingMult(m);
}

rw::bool32 CCarFXRenderer::InitialiseDirtTexture()
{
    int32 vehicleTxdId = CTxdStore::FindTxdSlot("vehicle");
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(vehicleTxdId);

    rw::Texture* pDirtTex;
    pDirtTex = rw::Texture::read("vehiclegrunge256", NULL);
    pDirtTex->setFilter(rw::Texture::LINEAR);

    rw::Raster* pOldDirtRaster = pDirtTex->raster;

    const int32 drDepth = 4;
    const int32 drWidth = pOldDirtRaster->width;
    const int32 drHeight = pOldDirtRaster->height;

    for (int32 i = 0; i < NUM_DIRT_TEXTURES; i++)
    {
        ms_aDirtTextures[i] = TextureCopyAs8888(pDirtTex);
        strncpy(ms_aDirtTextures[i]->name, "vehiclegrunge256", sizeof(ms_aDirtTextures[i]->name));

        rw::Raster* pDirtRaster = ms_aDirtTextures[i]->raster;
        uint8* pPixelData = pDirtRaster->lock(0, (rw::Raster::LOCKREAD | rw::Raster::LOCKWRITE));

        uint32 pixelIndex = 0;

        // texture i fades the grunge from white (i = 0, clean) towards the full texture: each colour is i/16 of
        // the grunge's and (NUM_DIRT_TEXTURES - i)/16 of white (the alpha is left as it is)
        for (int j = 0; j < drHeight; j++)
        {
            for (int k = 0; k < drWidth; k++)
            {
                pixelIndex = (j * drWidth + k) * drDepth;

                pPixelData[pixelIndex] = pPixelData[pixelIndex] * i / NUM_DIRT_TEXTURES + (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                pPixelData[pixelIndex + 1] = pPixelData[pixelIndex + 1] * i / NUM_DIRT_TEXTURES + (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                pPixelData[pixelIndex + 2] = pPixelData[pixelIndex + 2] * i / NUM_DIRT_TEXTURES + (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                // a no-op: the alpha is left as it is
                pPixelData[pixelIndex + 3] = pPixelData[pixelIndex + 3];
            }
        }

        pDirtRaster->unlock(0);
    }

    CTxdStore::PopCurrentTxd();

    return TRUE;
}

void CCarFXRenderer::RemapDirt(const std::vector<rw::Material*>& materials, uint32 dirtLevel)
{
    for (rw::Material* pMaterial : materials)
        pMaterial->setTexture(ms_aDirtTextures[dirtLevel]);
}
