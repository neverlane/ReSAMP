#pragma once

#include "../../Core/_types.h"

class CPedClothesDesc;

// the player's clothes archive (MODELS\PLAYER.IMG): the directory entries LoadCdDirectory makes room for
// mod loader: was 550, player.img's own items nearly fill that and mods add clothes
#define PLAYER_IMG_MAX_ENTRIES 1024
#define CLOTHES_MAX_BONES 64            // a clothes model's bones (gBoneIndices' rows, -1 after the last)
// PreprocessClothesDesc's ignore list, and its empty entry
#define CLOTHES_IGNORE_LIST_SIZE 8
#define CLOTHES_IGNORE_NONE 0xffffffff

// builds the player's skinned clump from player.img parts, once at startup
class CClothesBuilder
{
public:
    static uint32 LoadCdDirectory();            // the directory read again, its largest entry's size in sectors returned
    static bool RequestGeometry(int32 index, uint32 key);
    static int32 RequestTexture(uint32 key);            // a clothes texture into the next special txd slot
    static void PreprocessClothesDesc(CPedClothesDesc& clothesDesc);
    static void StoreBoneArray(rw::Clump* pClump, int32 num);
    static void ConstructGeometryArray(rw::Geometry** ppGeometry, uint32* pModelKeys);
    static void ConstructGeometryAndSkinArrays(rw::HAnimHierarchy* pBoneHier, rw::Geometry** ppGeometry, float** ppWeights, uint32** ppIndices, uint32 numModels,
                                               rw::Geometry** pGeometrys, rw::Material** pMaterials);
    static void DestroySkinArrays(float* pWeights, uint32* pBones);
    static void BuildBoneIndexConversionTable(uint8* pTable, rw::HAnimHierarchy* pSkinHier, int32 index);
    static void PlaceTextureOnTopOfTexture(rw::Texture* pDest, rw::Texture* pSrc);
    static void ConstructTextures(rw::TexDictionary* pTargetTxd, uint32* pTextureKeys);
    static rw::Clump* CreateSkinnedClump(rw::Clump* pBones, rw::TexDictionary* pTxd, CPedClothesDesc& clothesDesc);
};
