#include "ClothesBuilder.h"

#include "../../Core/CdStream.h"
#include "../../Core/Directory.h"
#include "../../Core/KeyGen.h"
#include "../../ModLoader/ModStreaming.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Renderer/RwStuff/NodeNamePlugin.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../World/Streaming/Streaming.h"
#include "Clothes.h"

#include <string.h>

typedef struct
{
    uint8 b0;
    uint8 b1;
    uint8 b2;
    uint8 b3;
} BoneIndices;

const char* torsoDffName = "torso";
const char* headDffName = "head";
const char* handsDffName = "hands";
const char* legsDffName = "legs";
const char* feetDffName = "feet";
const char* torsoTxdName = "player_torso";
const char* legsTxdName = "player_legs";
const char* faceTxdName = "player_face";
const char* feetTxdName = "player_feet";
const char* torsoTex = "torso";
const char* legsTex = "legs";
const char* faceTex = "face";
const char* clothesTextureNames[CLOTHES_MAX_MODELS] = {"torso", "head", "torso", "legs", "feet", "necklace", "watch", "glasses", "hat", "extra1"};

static CDirectory gPlayerImageDir;
static char directoryBuffer[PLAYER_IMG_MAX_ENTRIES * sizeof(CDirectory::DirectoryInfo)];

int16 gBoneIndices[CLOTHES_MAX_MODELS][CLOTHES_MAX_BONES];

// streams a clothes txd into a special slot, or -1 for no key
static int32 LoadClothesTxd(uint32 key)
{
    int32 txd = CClothesBuilder::RequestTexture(key);
    if (txd == -1)
        return -1;
    // at init the request list is long and one pass can stop before this txd
    for (int32 i = 0; i < 16 && !CStreaming::HasModelLoaded(txd + RESOURCE_ID_TXD); i++)
        CStreaming::LoadAllRequestedModels(false);
    return CStreaming::HasModelLoaded(txd + RESOURCE_ID_TXD) ? txd : -1;
}

// a copy of the txd's named texture (or its first), the txd then dropped
static rw::Texture* CopyClothesTexture(int32 txd, const char* pName)
{
    if (txd == -1)
        return NULL;
    rw::TexDictionary* pTxd = CTxdStore::GetTxd(txd);
    rw::Texture* pSrc = pName ? pTxd->find(pName) : NULL;
    if (pSrc == NULL)
        pSrc = GetFirstTexture(pTxd);
    rw::Texture* pTexture = pSrc ? TextureCopyAs8888(pSrc) : NULL;
    CStreaming::RemoveModel(txd + RESOURCE_ID_TXD);
    return pTexture;
}

// the clothes txd's texture drawn over the body texture
static void PutOnClothes(rw::Texture* pDest, uint32 key)
{
    int32 txd = LoadClothesTxd(key);
    if (txd == -1)
        return;
    rw::Texture* pTexture = GetFirstTexture(CTxdStore::GetTxd(txd));
    if (pTexture)
        CClothesBuilder::PlaceTextureOnTopOfTexture(pDest, pTexture);
    CStreaming::RemoveModel(txd + RESOURCE_ID_TXD);
}

static void AddClothesTexture(rw::TexDictionary* pTargetTxd, rw::Texture* pTexture, int32 model)
{
    if (pTexture == NULL)
        return;
    strncpy(pTexture->name, clothesTextureNames[model], sizeof(pTexture->name));
    // rw's RwTexDictionaryAddTexture adds at the head (librw's add appends)
    pTargetTxd->addFront(pTexture);
}

// normal body textures only: no fat/muscle blending, no tattoos
void CClothesBuilder::ConstructTextures(rw::TexDictionary* pTargetTxd, uint32* pTextureKeys)
{
    rw::Texture* pTexture;

    pTexture = CopyClothesTexture(LoadClothesTxd(CKeyGen::GetUppercaseKey(torsoTxdName)), torsoTex);
    if (pTexture)
        PutOnClothes(pTexture, pTextureKeys[CLOTHES_TEX_SHIRT]);
    AddClothesTexture(pTargetTxd, pTexture, CLOTHES_SHIRT);

    pTexture = CopyClothesTexture(LoadClothesTxd(CKeyGen::GetUppercaseKey(legsTxdName)), legsTex);
    if (pTexture)
        PutOnClothes(pTexture, pTextureKeys[CLOTHES_TEX_TROUSERS]);
    AddClothesTexture(pTargetTxd, pTexture, CLOTHES_TROUSERS);

    uint32 key = pTextureKeys[CLOTHES_TEX_HEAD] ? pTextureKeys[CLOTHES_TEX_HEAD] : CKeyGen::GetUppercaseKey(faceTxdName);
    AddClothesTexture(pTargetTxd, CopyClothesTexture(LoadClothesTxd(key), faceTex), CLOTHES_HEAD);

    key = pTextureKeys[CLOTHES_TEX_SHOES] ? pTextureKeys[CLOTHES_TEX_SHOES] : CKeyGen::GetUppercaseKey(feetTxdName);
    AddClothesTexture(pTargetTxd, CopyClothesTexture(LoadClothesTxd(key), NULL), CLOTHES_SHOES);

    for (int32 model = CLOTHES_NECKLACE; model < CLOTHES_MAX_MODELS; model++)
    {
        key = pTextureKeys[CClothes::GetDependentTexture(model)];
        AddClothesTexture(pTargetTxd, CopyClothesTexture(LoadClothesTxd(key), NULL), model);
    }
}

uint32 CClothesBuilder::LoadCdDirectory()
{
    gPlayerImageDir.Init(PLAYER_IMG_MAX_ENTRIES, directoryBuffer);
    gPlayerImageDir.ReadDirFile("MODELS\\PLAYER.IMG");
    // mod loader: the mods' clothes, their entries naming the mods' image
    CModStreaming::AddClothes(gPlayerImageDir);
    return gPlayerImageDir.GetLargestItemSize();
}

// mod loader: an entry from the mods names its image in the position's top byte, player.img's own entries don't
static int32 GetClothesImage(uint32& posn, int32 clothesImage)
{
    int32 image = posn >> CDSTREAM_IMAGE_SHIFT;
    posn &= CDSTREAM_SECTOR_MASK;
    return image != 0 ? image : clothesImage;
}

// a part missing from player.img isn't requested, the original streamed its stack garbage
bool CClothesBuilder::RequestGeometry(int32 index, uint32 key)
{
    uint32 posn, size;
    CClumpModelInfo* pModelInfo = (CClumpModelInfo*)CModelInfo::GetModelInfo(index);

    pModelInfo->SetHasComplexHierarchy(true);
    key = CKeyGen::AppendStringToKey(key, ".DFF");
    if (!gPlayerImageDir.FindItem(key, posn, size))
        return false;
    int32 image = GetClothesImage(posn, CClothes::ms_clothesImageId);
    CStreaming::RequestFile(index, posn, size, image, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
    return true;
}

// requests a clothes texture into the next of the four special txd slots
int32 CClothesBuilder::RequestTexture(uint32 key)
{
    static int32 n;
    uint32 posn, size;
    int32 txd = CTxdStore::GetSpecialTxdSlot(n);

    // as RequestGeometry, a texture missing from player.img gives none
    uint32 fullKey = CKeyGen::AppendStringToKey(key, ".TXD");
    if (key == 0 || !gPlayerImageDir.FindItem(fullKey, posn, size))
        return -1;

    n++;
    if (n > 3)
        n = 0;

    int32 image = GetClothesImage(posn, CClothes::ms_clothesImageId);
    CStreaming::RequestFile(txd + RESOURCE_ID_TXD, posn, size, image, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
    return txd;
}

static rw::Texture* RemoveTexturesCB(rw::Texture* pTexture, void* data)
{
    pTexture->dict->remove(pTexture);
    pTexture->destroy();
    return pTexture;
}

void CClothesBuilder::PreprocessClothesDesc(CPedClothesDesc& clothesDesc)
{
    int32 i, k, j;
    uint32 ignoreList[CLOTHES_IGNORE_LIST_SIZE];
    bool ignoreListState[CLOTHES_IGNORE_LIST_SIZE];
    uint32 key;
    uint32 replace;
    uint32 tex;
    int32 comp;

    for (i = 0; i < CLOTHES_IGNORE_LIST_SIZE; i++)
        ignoreList[i] = CLOTHES_IGNORE_NONE;

    i = 0;
    while ((uint32)i < CClothes::ms_numRuleTags)
    {
        int32 rule = CClothes::ms_clothesRules[i++];
        comp = -1;

        switch (rule)
        {
            case IGNORE_ADD:
                for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
                {
                    if (ignoreList[j] == CLOTHES_IGNORE_NONE)
                    {
                        ignoreList[j] = CClothes::ms_clothesRules[i++];
                        ignoreListState[j] = true;
                        break;
                    }
                }
                break;

            case IGNORE_REMOVE:
                key = CClothes::ms_clothesRules[i++];
                for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
                {
                    if (ignoreList[j] == key)
                    {
                        ignoreList[j] = CLOTHES_IGNORE_NONE;
                        ignoreListState[j] = true;
                        break;
                    }
                }
                break;

            case EXCLUSIVE_ADD:
                for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
                {
                    if (ignoreList[j] == CLOTHES_IGNORE_NONE)
                    {
                        ignoreList[j] = CClothes::ms_clothesRules[i++];
                        ignoreListState[j] = false;
                        break;
                    }
                }
                break;

            case EXCLUSIVE_REMOVE:
                key = CClothes::ms_clothesRules[i++];
                for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
                {
                    if (ignoreList[j] == key)
                    {
                        ignoreList[j] = CLOTHES_IGNORE_NONE;
                        ignoreListState[j] = false;
                        break;
                    }
                }
                break;

            case CUTSCENE_REPLACE:
                // cutscene models only
                i += 2;
                continue;

            case CLOTHES_REPLACE:
                key = CClothes::ms_clothesRules[i++];
                comp = CClothes::ms_clothesRules[i++];
                replace = CClothes::ms_clothesRules[i++];
                tex = CClothes::ms_clothesRules[i++];
                break;

            case CLOTHES_TEXTURE:
                key = CClothes::ms_clothesRules[i++];
                tex = CClothes::ms_clothesRules[i++];
                break;

            case HIDE_CLOTHES:
                key = CClothes::ms_clothesRules[i++];
                comp = CClothes::ms_clothesRules[i++];
                break;
        }

        for (k = 0; k < CLOTHES_MAX_MODELS; k++)
        {
            int32 compToChange = k;
            if (comp != -1)
                compToChange = comp;

            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] != CLOTHES_IGNORE_NONE && (clothesDesc.GetModel(compToChange) == ignoreList[j]) == ignoreListState[j])
                {
                    break;
                }
            }
            if (j != CLOTHES_IGNORE_LIST_SIZE)
                continue;

            switch (rule)
            {
                case CLOTHES_REPLACE:
                    if (clothesDesc.GetModel(k) == key)
                    {
                        if (comp != CLOTHES_HANDS)
                        {
                            if (tex == 0)
                                tex = clothesDesc.GetTexture(CClothes::GetDependentTexture(comp));
                            if (replace == 0)
                                replace = clothesDesc.GetModel(comp);
                            clothesDesc.SetTextureAndModel(tex, replace, CClothes::GetDependentTexture(comp));
                        }
                        else
                            clothesDesc.SetModel(replace, CLOTHES_HANDS);
                    }
                    break;
                case CLOTHES_TEXTURE:
                    if (clothesDesc.GetModel(k) == key)
                        clothesDesc.SetTextureAndModel(tex, key, CClothes::GetDependentTexture(k));
                    break;
                case HIDE_CLOTHES:
                    if (clothesDesc.GetModel(k) == key)
                        clothesDesc.SetModel((uint32)0, comp);
                    break;
            }
        }
    }
}

rw::Clump* CClothesBuilder::CreateSkinnedClump(rw::Clump* pBones, rw::TexDictionary* pTxd, CPedClothesDesc& clothesDesc)
{
    rw::Material* materialArray[CLOTHES_MAX_MODELS];
    rw::Geometry* geomArray[CLOTHES_MAX_MODELS];
    CPedClothesDesc clothesDescCopy;

    LoadCdDirectory();

    if (clothesDesc.GetModel(CLOTHES_SHIRT) == 0)
        clothesDesc.SetModel(torsoDffName, CLOTHES_SHIRT);
    if (clothesDesc.GetModel(CLOTHES_HEAD) == 0)
        clothesDesc.SetModel(headDffName, CLOTHES_HEAD);
    if (clothesDesc.GetModel(CLOTHES_HANDS) == 0)
        clothesDesc.SetModel(handsDffName, CLOTHES_HANDS);
    if (clothesDesc.GetModel(CLOTHES_TROUSERS) == 0)
        clothesDesc.SetModel(legsDffName, CLOTHES_TROUSERS);
    if (clothesDesc.GetModel(CLOTHES_SHOES) == 0)
        clothesDesc.SetModel(feetDffName, CLOTHES_SHOES);

    clothesDescCopy = clothesDesc;
    PreprocessClothesDesc(clothesDescCopy);
    FORLIST(lnk, pTxd->textures) if (!RemoveTexturesCB(rw::Texture::fromDict(lnk), NULL)) break;
    ConstructTextures(pTxd, clothesDescCopy.GetTextureKeyArray());

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        rw::Texture* pTexture = pTxd->find(clothesTextureNames[i]);
        if (pTexture)
        {
            rw::RGBA white = {255, 255, 255, 255};
            materialArray[i] = rw::Material::create();
            materialArray[i]->color = white;
            materialArray[i]->setTexture(pTexture);
        }
        else
            materialArray[i] = NULL;
    }

    ConstructGeometryArray(geomArray, clothesDescCopy.GetModelKeyArray());

    rw::Atomic* pBoneAtomic = GETATOMICFROMCLUMP(pBones);
    rw::Geometry* pBoneGeometry = pBoneAtomic->geometry;
    rw::Skin* pBoneSkin = rw::Skin::get(pBoneGeometry);
    rw::HAnimHierarchy* pBoneHier = rw::Skin::getHierarchy(pBoneAtomic);

    rw::Geometry* pGeometry;
    float* pWeights;
    uint32* pIndices;
    ConstructGeometryAndSkinArrays(pBoneHier, &pGeometry, &pWeights, &pIndices, CLOTHES_MAX_MODELS, geomArray, materialArray);

    int32 numVerts = pGeometry->numVertices;
    int32 numBones = pBoneSkin->numBones;
    // RpSkinCreate's: librw's skin takes the arrays by copy
    rw::Skin* pSkin = rwNewT(rw::Skin, 1, rw::MEMDUR_EVENT | rw::ID_SKIN);
    pSkin->init(numBones, numBones, numVerts);
    memcpy(pSkin->weights, pWeights, numVerts * 4 * sizeof(float));
    memcpy(pSkin->indices, pIndices, numVerts * 4);
    memcpy(pSkin->inverseMatrices, pBoneSkin->inverseMatrices, numBones * 64);
    pSkin->findNumWeights(numVerts);
    pSkin->findUsedBones(numVerts);
    rw::Skin::set(pGeometry, pSkin);
    DestroySkinArrays(pWeights, pIndices);

    // RpHAnimHierarchyCreateFromHierarchy's: the bones' ids and flags
    int32 nodeFlags[CLOTHES_MAX_BONES];
    int32 nodeIds[CLOTHES_MAX_BONES];
    for (int32 i = 0; i < pBoneHier->numNodes; i++)
    {
        nodeFlags[i] = pBoneHier->nodeInfo[i].flags;
        nodeIds[i] = pBoneHier->nodeInfo[i].id;
    }
    rw::HAnimHierarchy* pHier = rw::HAnimHierarchy::create(pBoneHier->numNodes, nodeFlags, nodeIds, pBoneHier->flags, pBoneHier->interpolator->maxInterpKeyFrameSize);
    rw::Frame* pFrame = rw::Frame::create();
    rw::HAnimData::get(pFrame)->hierarchy = pHier;
    pHier->parentFrame = pFrame;

    rw::Atomic* pAtomic = rw::Atomic::create();
    pAtomic->setGeometry(pGeometry, 0);
    rw::Skin::setHierarchy(pAtomic, pHier);
    pAtomic->setFrame(pFrame);
    rw::Skin::setPipeline(pAtomic, 0);

    rw::Frame* pParentFrame = rw::Frame::create();
    pParentFrame->addChild(pFrame);

    rw::Clump* pClump = rw::Clump::create();
    pClump->setFrame(pParentFrame);
    pClump->addAtomic(pAtomic);
    pGeometry->destroy();

    uint32 geomFlags = pGeometry->flags;
    pGeometry->flags = geomFlags | rw::Geometry::POSITIONS;

    rw::TexDictionary::setCurrent(pTxd);

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        if (geomArray[i])
            geomArray[i]->destroy();
        if (materialArray[i])
            materialArray[i]->destroy();
    }
    return pClump;
}

static rw::Atomic* FindAtomicFromNameCB(rw::Atomic* pAtomic, void* pData)
{
    rw::Frame* pFrame = pAtomic->getFrame();
    if (!StrICmp(((RwObjectNameAssoc*)pData)->pName, GetFrameNodeName(pFrame)))
    {
        ((RwObjectNameAssoc*)pData)->pObject = (rw::Object*)pAtomic;
        return NULL;
    }
    return pAtomic;
}

static rw::Atomic* GetAtomicWithName(rw::Clump* pClump, const char* pName)
{
    RwObjectNameAssoc nameAssoc;
    nameAssoc.pObject = NULL;
    nameAssoc.pName = pName;
    FORLIST(lnk, pClump->atomics) if (!FindAtomicFromNameCB(rw::Atomic::fromClump(lnk), &nameAssoc)) break;
    return (rw::Atomic*)nameAssoc.pObject;
}

void CClothesBuilder::StoreBoneArray(rw::Clump* pClump, int32 num)
{
    rw::Atomic* pAtomic = GetAtomicWithName(pClump, "normal");
    rw::HAnimHierarchy* pHier = rw::Skin::getHierarchy(pAtomic);
    int32 i;

    for (i = 0; i < pHier->numNodes; i++)
    {
        uint32 boneId = pHier->nodeInfo[i].id;
        gBoneIndices[num][i] = boneId;
    }
    if (i < CLOTHES_MAX_BONES)
        gBoneIndices[num][i] = -1;
}

// the parts' "normal" geometry, kept past the part's model
void CClothesBuilder::ConstructGeometryArray(rw::Geometry** ppGeometry, uint32* pModelKeys)
{
    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        ppGeometry[i] = NULL;
        if (pModelKeys[i] == 0)
            continue;
        if (!RequestGeometry(i + MODEL_CLOTHES01, pModelKeys[i]))
            continue;
        for (int32 j = 0; j < 16 && !CStreaming::HasModelLoaded(i + MODEL_CLOTHES01); j++)
            CStreaming::LoadAllRequestedModels(false);
        CClumpModelInfo* pModelInfo = (CClumpModelInfo*)CModelInfo::GetModelInfo(i + MODEL_CLOTHES01);
        rw::Atomic* pAtomic = pModelInfo->GetClump() ? GetAtomicWithName(pModelInfo->GetClump(), "normal") : NULL;
        if (pAtomic)
        {
            ppGeometry[i] = pAtomic->geometry;
            ppGeometry[i]->addRef();
            StoreBoneArray(pModelInfo->GetClump(), i);
        }
        CStreaming::RemoveModel(i + MODEL_CLOTHES01);
    }
}

void CClothesBuilder::ConstructGeometryAndSkinArrays(rw::HAnimHierarchy* pBoneHier, rw::Geometry** ppGeometry, float** ppWeights, uint32** ppIndices, uint32 numModels,
                                                     rw::Geometry** pGeometrys, rw::Material** pMaterials)
{
    int32 vertOffset = 0;
    int32 numVerts = 0;
    int32 numTris = 0;
    int32 i, j;
    uint8 conversionTable[CLOTHES_MAX_BONES];

    for (i = 0; (uint32)i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        rw::Geometry* pSrcGeometry = pGeometrys[i];

        numVerts += pSrcGeometry->numVertices;
        numTris += pSrcGeometry->numTriangles;
    }

    *ppGeometry = rw::Geometry::create(numVerts, numTris, rw::Geometry::TRISTRIP | rw::Geometry::TEXTURED | rw::Geometry::NORMALS | rw::Geometry::LIGHT);
    rw::Geometry* pGeometry = *ppGeometry;
    rw::MorphTarget* pMorphTarget = (&pGeometry->morphTargets[0]);
    rw::V3d* pVerts = pMorphTarget->vertices;
    rw::V3d* pNormals = pMorphTarget->normals;
    rw::TexCoords* pTexCoords = pGeometry->texCoords[0];
    rw::Triangle* pTri = pGeometry->triangles;

    for (i = 0; (uint32)i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        rw::Geometry* pSrcGeometry = pGeometrys[i];
        int32 numSrcTris = pSrcGeometry->numTriangles;
        int32 numSrcVerts = pSrcGeometry->numVertices;
        rw::MorphTarget* pSrcMorphTarget = (&pSrcGeometry->morphTargets[0]);

        for (j = 0; j < numSrcVerts; j++)
        {
            *pVerts = pSrcMorphTarget->vertices[j];
            *pNormals = pSrcMorphTarget->normals[j];
            *pTexCoords = pSrcGeometry->texCoords[0][j];
            pVerts++;
            pNormals++;
            pTexCoords++;
        }

        rw::uint16 matId = GeometryMaterialIndex(pGeometry, pMaterials[i]);

        rw::Triangle* pSrcTri = pSrcGeometry->triangles;
        for (j = 0; j < numSrcTris; j++)
        {
            pTri->v[0] = pSrcTri->v[0] + vertOffset;
            pTri->v[1] = pSrcTri->v[1] + vertOffset;
            pTri->v[2] = pSrcTri->v[2] + vertOffset;
            pTri->matId = matId;
            pTri++;
            pSrcTri++;
        }
        vertOffset += numSrcVerts;
    }

    rw::Sphere boundingSphere;
    boundingSphere = pMorphTarget->calculateBoundingSphere();
    pMorphTarget->boundingSphere = boundingSphere;
    pGeometry->unlock();

    *ppWeights = new float[numVerts * 4];
    *ppIndices = new uint32[numVerts];

    BoneIndices* pIndices = (BoneIndices*)*ppIndices;
    float* pWeights = *ppWeights;
    for (i = 0; (uint32)i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        rw::Geometry* pSrcGeometry = pGeometrys[i];
        rw::Skin* pSrcSkin = rw::Skin::get(pSrcGeometry);
        int32 numSrcVerts = pSrcGeometry->numVertices;

        BuildBoneIndexConversionTable(conversionTable, pBoneHier, i);
        for (j = 0; j < numSrcVerts; j++)
        {
            BoneIndices* pSrc = (BoneIndices*)&((const uint32*)pSrcSkin->indices)[j];
            pIndices->b0 = conversionTable[pSrc->b0];
            pIndices->b1 = conversionTable[pSrc->b1];
            pIndices->b2 = conversionTable[pSrc->b2];
            pIndices->b3 = conversionTable[pSrc->b3];
            memcpy(pWeights, pSrcSkin->weights + j * 4, 4 * sizeof(float));
            pIndices++;
            pWeights += 4;
        }
    }
}

void CClothesBuilder::DestroySkinArrays(float* pWeights, uint32* pBones)
{
    delete[] pWeights;
    delete[] pBones;
}

void CClothesBuilder::BuildBoneIndexConversionTable(uint8* pTable, rw::HAnimHierarchy* pSkinHier, int32 index)
{
    for (int32 i = 0; i < CLOTHES_MAX_BONES; i++)
    {
        uint32 boneId = gBoneIndices[index][i];
        if (boneId == -1)
            break;
        uint8 index = pSkinHier->getIndex(boneId);
        if (index == 0xff)
            index = 0;
        pTable[i] = index;
    }
}

void CClothesBuilder::PlaceTextureOnTopOfTexture(rw::Texture* pDest, rw::Texture* pSrc)
{
    // the clothes txd's raster read through a 32-bit copy, the gl3 one may not have 4 bytes a pixel
    rw::Raster* pSrcRaster = RasterCopyAs8888(pSrc->raster);
    rw::Raster* pDestRaster = pDest->raster;
    int32 i;

    uint32* pSrcPixels = (uint32*)pSrcRaster->lock(0, rw::Raster::LOCKREAD);
    uint32* pDestPixels = (uint32*)pDestRaster->lock(0, (rw::Raster::LOCKREAD | rw::Raster::LOCKWRITE));

    for (i = 0; i < pSrcRaster->width * pSrcRaster->height; i++)
    {
        if (*pSrcPixels & 0xff000000)
            *pDestPixels = *pSrcPixels;
        pSrcPixels++;
        pDestPixels++;
    }

    pSrcRaster->unlock(0);
    pSrcRaster->destroy();
    pDestRaster->unlock(0);
}
