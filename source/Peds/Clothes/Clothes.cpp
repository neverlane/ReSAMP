#include "Clothes.h"

#include "../../Animation/AnimManager.h"
#include "../../Core/FileMgr.h"
#include "../../Core/KeyGen.h"
#include "../../Core/Timer.h"
#include "../../ModLoader/DataMerge.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../World/Streaming/Streaming.h"
#include "../Stats.h"
#include "ClothesBuilder.h"

#include <string.h>

#define STAT_FAT 21
#define STAT_MUSCLE 23

uint32 CClothes::ms_clothesRules[MAX_CLOTHES_RULES];
uint32 CClothes::ms_numRuleTags;
int32 CClothes::ms_clothesImageId;

void CPedClothesDesc::Initialise()
{
    int32 i;

    for (i = 0; i < CLOTHES_MAX_MODELS; i++)
        modelsKeyArray[i] = 0;
    for (i = 0; i < CLOTHES_MAX_TEXTURES; i++)
        texturesKeyArray[i] = 0;
}

void CPedClothesDesc::SetModel(uint32 model, int32 modelType)
{
    modelsKeyArray[modelType] = model;
}

void CPedClothesDesc::SetModel(const char* pModel, int32 modelType)
{
    uint32 model = 0;

    if (pModel)
        model = CKeyGen::GetUppercaseKey(pModel);
    SetModel(model, modelType);
}

bool CPedClothesDesc::GetIsWearingBalaclava()
{
    if (GetModel(CLOTHES_EXTRA1) == CKeyGen::GetUppercaseKey("balaclava"))
        return true;
    return false;
}

bool CPedClothesDesc::HasVisibleNewHairCut(int nType)
{
    if (GetIsWearingBalaclava())
        return false;
    if (GetModel(CLOTHES_HEAD) == CKeyGen::GetUppercaseKey("head"))
        return false;
    if (GetModel(CLOTHES_HAT) != 0)
        return false;
    if (nType == 1 && GetModel(CLOTHES_HEAD) != CKeyGen::GetUppercaseKey("afro"))
        return false;
    return true;
}

int32 GetClothesModelFromName(const char* pName)
{
    if (!strcmp(pName, "torso"))
        return CLOTHES_SHIRT;
    if (!strcmp(pName, "head"))
        return CLOTHES_HEAD;
    if (!strcmp(pName, "hands"))
        return CLOTHES_HANDS;
    if (!strcmp(pName, "legs"))
        return CLOTHES_TROUSERS;
    if (!strcmp(pName, "feet"))
        return CLOTHES_SHOES;
    if (!strcmp(pName, "necklace"))
        return CLOTHES_NECKLACE;
    if (!strcmp(pName, "watch"))
        return CLOTHES_WATCH;
    if (!strcmp(pName, "glasses"))
        return CLOTHES_GLASSES;
    if (!strcmp(pName, "hat"))
        return CLOTHES_HAT;
    if (!strcmp(pName, "extra1"))
        return CLOTHES_EXTRA1;
    return CLOTHES_SHIRT;
}

void CClothes::LoadClothesFile()
{
    enum ClothesLoadingState
    {
        LOADING_NOTHING,
        LOADING_RULES,
    };
    ClothesLoadingState loadingState = LOADING_NOTHING;
    char* pLine;
    const char whitespace[] = " \t,";
    FILE* fd;
    char* pToken1;
    char* pToken2;
    char* pToken3;
    char* pToken4;
    int32 rule;

    ms_numRuleTags = 0;
    fd = CFileMgr::OpenFile(CModData::GetPath("DATA\\CLOTHES.DAT"), "r");

    while ((pLine = CFileMgr::LoadLine(fd)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (loadingState == LOADING_NOTHING)
        {
            if (!strncmp("rule", pLine, 4))
                loadingState = LOADING_RULES;
        }
        else if (!strncmp("end", pLine, 3))
        {
            loadingState = LOADING_NOTHING;
        }
        else
        {
            pToken1 = strtok(pLine, whitespace);
            if (pToken1)
            {
                if (!StrICmp(pToken1, "cuts"))
                    rule = CUTSCENE_REPLACE;
                else if (!StrICmp(pToken1, "setc"))
                    rule = CLOTHES_REPLACE;
                else if (!StrICmp(pToken1, "tex"))
                    rule = CLOTHES_TEXTURE;
                else if (!StrICmp(pToken1, "hide"))
                    rule = HIDE_CLOTHES;
                else if (!StrICmp(pToken1, "ignore"))
                    rule = IGNORE_ADD;
                else if (!StrICmp(pToken1, "endignore"))
                    rule = IGNORE_REMOVE;
                else if (!StrICmp(pToken1, "exclusive"))
                    rule = EXCLUSIVE_ADD;
                else if (!StrICmp(pToken1, "endexclusive"))
                    rule = EXCLUSIVE_REMOVE;
                else
                    continue;

                ms_clothesRules[ms_numRuleTags++] = rule;

                pToken1 = strtok(NULL, whitespace);
                pToken2 = strtok(NULL, whitespace);

                switch (rule)
                {
                    case CUTSCENE_REPLACE:
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken1);
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken2);
                        break;
                    case CLOTHES_REPLACE:
                        pToken3 = strtok(NULL, whitespace);
                        pToken4 = strtok(NULL, whitespace);
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken1);
                        ms_clothesRules[ms_numRuleTags++] = GetClothesModelFromName(pToken2);
                        if (strcmp("-", pToken3))
                            ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken3);
                        else
                            ms_clothesRules[ms_numRuleTags++] = 0;
                        if (strcmp("-", pToken4))
                            ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken4);
                        else
                            ms_clothesRules[ms_numRuleTags++] = 0;
                        break;
                    case HIDE_CLOTHES:
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken1);
                        ms_clothesRules[ms_numRuleTags++] = GetClothesModelFromName(pToken2);
                        break;
                    case CLOTHES_TEXTURE:
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken1);
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken2);
                        break;
                    case IGNORE_REMOVE:
                    case IGNORE_ADD:
                    case EXCLUSIVE_REMOVE:
                    case EXCLUSIVE_ADD:
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken1);
                        break;
                }
            }
        }
    }

    CFileMgr::CloseFile(fd);
}

ePlayerClothesModels CClothes::GetTextureDependency(int32 tex)
{
    switch (tex)
    {
        case CLOTHES_TEX_SHIRT:
            return CLOTHES_SHIRT;
        case CLOTHES_TEX_HEAD:
            return CLOTHES_HEAD;
        case CLOTHES_TEX_EXTRA1:
            return CLOTHES_EXTRA1;
        case CLOTHES_TEX_TROUSERS:
            return CLOTHES_TROUSERS;
        case CLOTHES_TEX_SHOES:
            return CLOTHES_SHOES;
        case CLOTHES_TEX_NECKLACE:
            return CLOTHES_NECKLACE;
        case CLOTHES_TEX_WATCH:
            return CLOTHES_WATCH;
        case CLOTHES_TEX_GLASSES:
            return CLOTHES_GLASSES;
        case CLOTHES_TEX_HAT:
            return CLOTHES_HAT;
        case CLOTHES_TEX_TATTOOS1:
        case CLOTHES_TEX_TATTOOS2:
        case CLOTHES_TEX_TATTOOS3:
        case CLOTHES_TEX_TATTOOS4:
        case CLOTHES_TEX_TATTOOS5:
        case CLOTHES_TEX_TATTOOS6:
        case CLOTHES_TEX_TATTOOS7:
        case CLOTHES_TEX_TATTOOS8:
        case CLOTHES_TEX_TATTOOS9:
            return CLOTHES_MAX_MODELS;
        default:
            return CLOTHES_MAX_MODELS;
    }
}

ePlayerClothesTextures CClothes::GetDependentTexture(int32 model)
{
    switch (model)
    {
        case CLOTHES_SHIRT:
            return CLOTHES_TEX_SHIRT;
        case CLOTHES_HEAD:
            return CLOTHES_TEX_HEAD;
        case CLOTHES_TROUSERS:
            return CLOTHES_TEX_TROUSERS;
        case CLOTHES_SHOES:
            return CLOTHES_TEX_SHOES;
        case CLOTHES_NECKLACE:
            return CLOTHES_TEX_NECKLACE;
        case CLOTHES_WATCH:
            return CLOTHES_TEX_WATCH;
        case CLOTHES_GLASSES:
            return CLOTHES_TEX_GLASSES;
        case CLOTHES_HAT:
            return CLOTHES_TEX_HAT;
        case CLOTHES_EXTRA1:
            return CLOTHES_TEX_EXTRA1;
        default:
            return CLOTHES_MAX_TEXTURES;
    }
}

AssocGroupId CClothes::GetPlayerMotionGroupToLoad()
{
    if (CStats::GetStatValue(STAT_FAT) > CLOTHES_MOTION_STAT_THRESHOLD && CStats::GetStatValue(STAT_MUSCLE) < CStats::GetStatValue(STAT_FAT))
        return ANIM_PLAYER_FAT_PED;
    if (CStats::GetStatValue(STAT_MUSCLE) > CLOTHES_MOTION_STAT_THRESHOLD)
        return ANIM_PLAYER_MUSCLE_PED;
    return ANIM_PLAYER_PED;
}

CPedClothesDesc::CPedClothesDesc()
{
    Initialise();
}

void CPedClothesDesc::SetTextureAndModel(uint32 tex, uint32 model, int32 texType)
{
    int32 modelType = CClothes::GetTextureDependency(texType);
    texturesKeyArray[texType] = tex;
    if (modelType != CLOTHES_MAX_MODELS)
        modelsKeyArray[modelType] = model;
}

void CPedClothesDesc::SetTextureAndModel(const char* pTex, const char* pModel, int32 texType)
{
    uint32 tex = 0;
    uint32 model = 0;

    if (pTex)
        tex = CKeyGen::GetUppercaseKey(pTex);
    if (pModel)
        model = CKeyGen::GetUppercaseKey(pModel);
    SetTextureAndModel(tex, model, texType);
}

void CClothes::Init()
{
    ms_numRuleTags = 0;
    ms_clothesImageId = CStreaming::AddImageToList("MODELS\\PLAYER.IMG", false);
    LoadClothesFile();
}

void CClothes::RequestMotionGroupAnims()
{
    AssocGroupId grpId = GetPlayerMotionGroupToLoad();
    int32 fatAnimBlockId = CAnimManager::GetAnimationBlockIndex("fat");
    int32 muscleAnimBlockId = CAnimManager::GetAnimationBlockIndex("muscular");

    if (grpId == ANIM_PLAYER_FAT_PED)
    {
        CStreaming::RequestAnimations(fatAnimBlockId, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
        CStreaming::SetAnimationsAreDeletable(muscleAnimBlockId);
    }
    else if (grpId == ANIM_PLAYER_MUSCLE_PED)
    {
        CStreaming::RequestAnimations(muscleAnimBlockId, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
        CStreaming::SetAnimationsAreDeletable(fatAnimBlockId);
    }
    else
    {
        CStreaming::SetAnimationsAreDeletable(muscleAnimBlockId);
        CStreaming::SetAnimationsAreDeletable(fatAnimBlockId);
    }
}

AssocGroupId CClothes::GetDefaultPlayerMotionGroup()
{
    AssocGroupId groupId = GetPlayerMotionGroupToLoad();
    if (groupId == ANIM_PLAYER_PED || CAnimManager::GetAnimBlendAssoc(groupId)->GetAnimBlock() == NULL || !CAnimManager::GetAnimBlendAssoc(groupId)->GetAnimBlock()->m_loaded)
        groupId = ANIM_PLAYER_PED;
    return groupId;
}

void CClothes::ConstructPedModel(uint32 modelId, CPedClothesDesc& clothesDesc)
{
    CTimer::Suspend();

    CPedModelInfo* pPedModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(modelId);
    CClumpModelInfo* pBonesModelInfo = pPedModelInfo;
    rw::Clump* pBonesClump = pBonesModelInfo->GetClump();
    rw::TexDictionary* pTxd = CTxdStore::GetTxd(pBonesModelInfo->GetTexDictionary());

    rw::Clump* pPedClump = CClothesBuilder::CreateSkinnedClump(pBonesClump, pTxd, clothesDesc);
    if (pPedClump)
    {
        RequestMotionGroupAnims();
        pPedModelInfo->AddTexDictionaryRef();
        pPedModelInfo->DeleteRwObject();
        pPedModelInfo->SetClump(pPedClump);
        pPedModelInfo->RemoveTexDictionaryRef();
        CStreaming::LoadAllRequestedModels(true);
    }

    CTimer::Resume();
}

void CClothes::BuildDefaultPlayer(CPedClothesDesc& clothesDesc)
{
    clothesDesc.Initialise();
    clothesDesc.SetTextureAndModel("VEST", "VEST", CLOTHES_TEX_SHIRT);
    clothesDesc.SetTextureAndModel("JEANSDENIM", "JEANS", CLOTHES_TEX_TROUSERS);
    clothesDesc.SetTextureAndModel("SNEAKERBINCBLK", "SNEAKER", CLOTHES_TEX_SHOES);
    clothesDesc.SetTextureAndModel("PLAYER_FACE", "HEAD", CLOTHES_TEX_HEAD);
    ConstructPedModel(0, clothesDesc);
}
