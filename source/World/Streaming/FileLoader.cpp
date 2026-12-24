#include "FileLoader.h"

#include "../../Animation/AnimManager.h"
#include "../../Audio/AudioZones.h"
#include "../../Audio/Entities/AEPedSpeechAudioEntity.h"
#include "../../Collision/ColLoader.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColStore.h"
#include "../../Collision/CollisionPlugin.h"
#include "../../Collision/TempColModels.h"
#include "../../Core/FileMgr.h"
#include "../../Core/Maths/Quaternion.h"
#include "../../Core/MemoryMgr.h"
#include "../../ModLoader/DataMerge.h"
#include "../../ModLoader/ModStreaming.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/TimeModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../ModelInfo/WeaponModelInfo.h"
#include "../../Renderer/RwStuff/NodeNamePlugin.h"
#include "../../Renderer/RwStuff/TxdLoad.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Renderer/World/Occlusion.h"
#include "../../Renderer/World/VisibilityPlugins.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../Vehicles/Train.h"
#include "../2dEffect.h"
#include "../Buildings/Building.h"
#include "../Buildings/IplStore.h"
#include "../Entity/Entity.h"
#include "../EntryExits.h"
#include "../Game.h"
#include "../Garages.h"
#include "../Glass.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Weather/TimeCycle.h"
#include "../World.h"
#include "../ZoneCull.h"
#include "../Zones.h"
#include "Streaming.h"

#include <new>
#include <stdio.h>
#include <string.h>

static int32 gpRelatedModelInfoIndex;

void GetNameAndDamage(const char* pName, char* pObjName, size_t objNameSize, bool& bIsDamageModel)
{
    // short names were read before their start, long ones overran the caller's buffer
    size_t len = strlen(pName);

    bIsDamageModel = false;
    if (len >= 4 && pName[len - 4] == '_' && pName[len - 3] == 'd' && pName[len - 2] == 'a' && pName[len - 1] == 'm')
    {
        bIsDamageModel = true;
        len -= 4;
    }
    else if (len >= 3 && pName[len - 3] == '_' && (pName[len - 2] == 'L' || pName[len - 2] == 'l') && pName[len - 1] == '0')
    {
        len -= 3;
    }
    StrCopyN(pObjName, objNameSize, pName, len);
}

rw::Atomic* CFileLoader::SetRelatedModelInfoCB(rw::Atomic* pAtomic, void* data)
{
    CAtomicModelInfo* pModelInfo = CModelInfo::GetModelInfo(gpRelatedModelInfoIndex)->AsAtomicModelInfoPtr();
    rw::Clump* pClump = (rw::Clump*)data;
    rw::Frame* pFrame = pAtomic->getFrame();
    rw::Frame* pNewFrame;
    char objName[24];
    bool bDamage;

    GetNameAndDamage(GetFrameNodeName(pFrame), objName, sizeof(objName), bDamage);

    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);

    if (bDamage)
    {
        CDamageAtomicModelInfo* pDamageInfo = pModelInfo->AsDamageAtomicModelInfoPtr();
        pDamageInfo->SetDamagedAtomic(pAtomic);
    }
    else
    {
        pModelInfo->SetAtomic(pAtomic);
    }

    pClump->removeAtomic(pAtomic);
    pNewFrame = rw::Frame::create();
    pAtomic->setFrame(pNewFrame);

    CVisibilityPlugins::SetModelInfoIndex(pAtomic, gpRelatedModelInfoIndex);

    return pAtomic;
}

bool CFileLoader::LoadAtomicFile(rw::Stream* pStream, uint32 index)
{
    rw::Clump* pClump;
    CAtomicModelInfo* pModelInfo = CModelInfo::GetModelInfo(index)->AsAtomicModelInfoPtr();
    bool bIsUpgrade = false;

    if (pModelInfo && pModelInfo->GetIsUpgrade())
    {
        bIsUpgrade = true;
        CVehicleModelInfo::UseCommonVehicleTexDicationary();
    }

    if (rw::findChunk(pStream, rw::ID_CLUMP, NULL, NULL))
    {
        pClump = rw::Clump::streamRead(pStream);

        if (pClump)
        {
            gpRelatedModelInfoIndex = index;
            FORLIST(lnk, pClump->atomics) if (!SetRelatedModelInfoCB(rw::Atomic::fromClump(lnk), pClump)) break;
            pClump->destroy();
        }
        else
        {
            if (bIsUpgrade)
                CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
            return false;
        }
    }

    // fix: the common vehicle dictionary's find callback goes back on every return, the original left it on for a
    // file with no atomic and every model after it lost its parent dictionaries' textures
    if (bIsUpgrade)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    return pModelInfo->GetRwObject() != NULL;
}

static rw::Atomic* ClumpAtomicCloneAndAttach(rw::Atomic* atomic, void* pData)
{
    rw::Clump* pClump = (rw::Clump*)pData;
    rw::Atomic* newAtomic = atomic->clone();
    rw::Frame* frame = atomic->getFrame();

    newAtomic->setFrame(frame->root);

    pClump->addAtomic(newAtomic);

    return atomic;
}

bool CFileLoader::LoadClumpFile(rw::Stream* pStream, uint32 index)
{
    CClumpModelInfo* pModelInfo = (CClumpModelInfo*)CModelInfo::GetModelInfo(index);
    rw::Clump* pClump;
    bool bIsVehicle = pModelInfo->GetModelType() == MI_TYPE_VEHICLE;

    if (pModelInfo->GetHasComplexHierarchy())
    {
        rw::Clump* pRootClump = rw::Clump::create();
        rw::Frame* pRootFrame = rw::Frame::create();

        pRootClump->setFrame(pRootFrame);

        while (rw::findChunk(pStream, rw::ID_CLUMP, NULL, NULL))
        {
            pClump = rw::Clump::streamRead(pStream);

            if (pClump == NULL)
                return false;

            rw::Frame* pNewFrame = pClump->getFrame()->cloneAndLink();
            pRootFrame->addChild(pNewFrame);
            FORLIST(lnk, pClump->atomics) if (!ClumpAtomicCloneAndAttach(rw::Atomic::fromClump(lnk), pRootClump)) break;

            pClump->destroy();
        }

        pModelInfo->SetClump(pRootClump);
    }
    else
    {
        if (!rw::findChunk(pStream, rw::ID_CLUMP, NULL, NULL))
            return false;

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(pModelInfo);
            CVehicleModelInfo::UseCommonVehicleTexDicationary();
        }

        pClump = rw::Clump::streamRead(pStream);

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(NULL);
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
        }

        if (pClump)
        {
            pModelInfo->SetClump(pClump);

            // model 508, the Journey in vehicles.ide (model ids stay numbers for now)
            if (index == 508)
                ((CVehicleModelInfo*)pModelInfo)->SetNumberOfDoors(2);
        }
        else
            return false;
    }

    return true;
}

CEntity* CFileLoader::LoadObjectInstance(const char* pLine)
{
    char name[24];
    CFileObjectInstance objectInstance;

    sscanf(pLine, "%d %23s %d %f %f %f %f %f %f %f %d", &objectInstance.instanceIndex, name, &objectInstance.areaCodeAndFlags, &objectInstance.posx, &objectInstance.posy,
           &objectInstance.posz, &objectInstance.quatx, &objectInstance.quaty, &objectInstance.quatz, &objectInstance.quatw, &objectInstance.lodIndex);

    return LoadObjectInstance(&objectInstance, name);
}

CEntity* CFileLoader::LoadObjectInstance(CFileObjectInstance* pObject, const char* pName)
{
    CBaseModelInfo* pModel = CModelInfo::GetModelInfo(pObject->instanceIndex);

    if (pModel == NULL)
    {
        CFileMgr::LogError("map object isn't added: there's no model %d", pObject->instanceIndex);
        return NULL;
    }

    CEntity* pEntity;

    if (pModel->IsDynamic())
    {
        pEntity = new CDummyObject;
        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);
        if (CGlass::IsObjectGlass(pEntity) && !CGlass::GlassObjectKeepsOwnModel(pEntity))
            pEntity->m_nFlags.bIsVisible = false;
    }
    else
    {
        if (pModel->GetModelType() == MI_TYPE_CLUMP && ((CClumpModelInfo*)pModel)->GetIsAnimated())
            pEntity = new CAnimatedBuilding;
        else
            pEntity = new CBuilding;

        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);

        if (pModel->GetDontCastShadowsOn())
            pEntity->m_nFlags.bDontCastShadowsOn = true;
        if (pModel->GetLodDistanceUnscaled() < 2.0f)
            pEntity->m_nFlags.bIsVisible = false;
    }

    if (CMaths::Abs(pObject->quatx) > 0.05f || CMaths::Abs(pObject->quaty) > 0.05f ||
        ((pObject->aaf.flags & CFileObjectInstance::FLAG_FULLMATRIX) && pObject->quatx != 0.0f && pObject->quaty != 0.0f))
    {
        pObject->quatx = -pObject->quatx;
        pObject->quaty = -pObject->quaty;
        pObject->quatz = -pObject->quatz;
        pEntity->AllocateStaticMatrix();
        pEntity->GetMatrix().SetRotate(CQuaternion(pObject->quatx, pObject->quaty, pObject->quatz, pObject->quatw));
    }
    else
    {
        if (pObject->quatz < 0.0f)
            pEntity->SetHeading(2.0f * CMaths::ACos(pObject->quatw));
        else
            pEntity->SetHeading(-2.0f * CMaths::ACos(pObject->quatw));
    }

    pEntity->SetPosition(pObject->posx, pObject->posy, pObject->posz);

    if (pObject->aaf.flags & CFileObjectInstance::FLAG_UNDERWATER)
        pEntity->m_nFlags.bUnderwater = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNEL)
        pEntity->m_nFlags.bTunnel = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNELTRANSITION)
        pEntity->m_nFlags.bTunnelTransition = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_LOWPRIORITY)
        pEntity->SetIsUnimportantStream(true);

    pEntity->SetAreaCode(pObject->aaf.areacode);
    pEntity->SetLodIndex(pObject->lodIndex);

    if (pObject->instanceIndex == MODEL_TRAINCROSS2)
    {
        pEntity->GetMatrix();
        pEntity->AllocateStaticMatrix();
        CObject::SetMatrixForTrainCrossing(&pEntity->GetMatrix(), PI * 0.43f);
    }

    if (CModelInfo::GetModelInfo(pEntity->GetModelIndex())->HasColModel())
    {
        CColModel& colModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel();
        if (!colModel.m_hasCollisionVolumes)
            pEntity->SetUsesCollision(false);
        else if (colModel.GetLevel() != 0)
            CColStore::GetBoundingBox(colModel.GetLevel()) += pEntity->GetBoundRect();

        if (pEntity->GetPosition().z + pModel->GetBoundingBox().GetBoundBoxMin().z < 0.0f)
            pEntity->m_nFlags.bUnderwater = true;
    }

    return pEntity;
}

const char* GetFilename(const char* pPath)
{
    const char* pLastSlash = strrchr(pPath, '\\');
    if (pLastSlash)
        return pLastSlash + 1;
    else
        return pPath;
}

rw::TexDictionary* CFileLoader::LoadTexDictionary(const char* pFilename)
{
    rw::TexDictionary* pTxd = NULL;
    // mod loader: a mod's file of that name
    rw::Stream* pStream = StreamOpenFileRead(CModStreaming::FindLevelFile(pFilename));

    if (pStream)
    {
        if (rw::findChunk(pStream, rw::ID_TEXDICTIONARY, NULL, NULL))
            pTxd = RwTexDictionaryGtaStreamRead(pStream);
        StreamClose(pStream);
        if (pTxd == NULL)
            CFileMgr::LogError("txd couldn't be read: %s", pFilename);
    }

    if (pTxd == NULL)
        pTxd = rw::TexDictionary::create();
    return pTxd;
}

static rw::Texture* MoveTexturesCB(rw::Texture* pTexture, void* pData)
{
    rw::TexDictionary* pTxd = (rw::TexDictionary*)pData;
    // rw's RwTexDictionaryAddTexture adds at the head (librw's add appends)
    pTxd->addFront(pTexture);
    return pTexture;
}

void CFileLoader::AddTexDictionaries(rw::TexDictionary* pMasterTxd, rw::TexDictionary* pTxd)
{
    FORLIST(lnk, pTxd->textures) if (!MoveTexturesCB(rw::Texture::fromDict(lnk), pMasterTxd)) break;
}

rw::Atomic* CFileLoader::FindRelatedModelInfoCB(rw::Atomic* pAtomic, void* data)
{
    rw::Clump* pClump = (rw::Clump*)data;
    rw::Frame* pFrame;
    rw::Frame* pNewFrame;
    char objName[24];
    int32 index;
    CBaseModelInfo* pModel;
    bool bDamage;

    pFrame = pAtomic->getFrame();
    GetNameAndDamage(GetFrameNodeName(pFrame), objName, sizeof(objName), bDamage);
    pModel = CModelInfo::GetModelInfo(objName, &index);
    if (pModel)
    {
        CAtomicModelInfo* pAtomicModel = pModel->AsAtomicModelInfoPtr();
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);
        if (bDamage)
        {
            CDamageAtomicModelInfo* pDamageModel = pAtomicModel->AsDamageAtomicModelInfoPtr();
            pDamageModel->SetDamagedAtomic(pAtomic);
        }
        else
            pAtomicModel->SetAtomic(pAtomic);

        pClump->removeAtomic(pAtomic);
        pNewFrame = rw::Frame::create();
        pAtomic->setFrame(pNewFrame);
        CVisibilityPlugins::SetModelInfoIndex(pAtomic, index);
    }
    return pAtomic;
}

void CFileLoader::LoadAtomicFile(const char* pFilename)
{
    rw::Stream* pStream;
    rw::Clump* pClump;

    // mod loader: a mod's file of that name
    pStream = StreamOpenFileRead(CModStreaming::FindLevelFile(pFilename));
    if (pStream == NULL)
        return;

    bool bRead = false;
    if (rw::findChunk(pStream, rw::ID_CLUMP, NULL, NULL))
    {
        pClump = rw::Clump::streamRead(pStream);
        if (pClump)
        {
            bRead = true;
            FORLIST(lnk, pClump->atomics) if (!FindRelatedModelInfoCB(rw::Atomic::fromClump(lnk), pClump)) break;
            pClump->destroy();
        }
    }
    if (!bRead)
        CFileMgr::LogError("dff couldn't be read: %s", pFilename);
    StreamClose(pStream);
}

void CFileLoader::LoadClumpFile(const char* pFilename)
{
    rw::Stream* pStream;
    rw::Clump* pClump;

    // mod loader: a mod's file of that name
    pStream = StreamOpenFileRead(CModStreaming::FindLevelFile(pFilename));
    if (pStream == NULL)
        return;
    bool bRead = false;
    while (rw::findChunk(pStream, rw::ID_CLUMP, NULL, NULL))
    {
        pClump = rw::Clump::streamRead(pStream);
        if (pClump)
        {
            bRead = true;
            rw::Frame* pFrame = pClump->getFrame();
            CClumpModelInfo* pModel = (CClumpModelInfo*)CModelInfo::GetModelInfo(GetFrameNodeName(pFrame), NULL);
            if (pModel)
                pModel->SetClump(pClump);
            else
                pClump->destroy();
        }
    }
    if (!bRead)
        CFileMgr::LogError("dff couldn't be read: %s", pFilename);
    StreamClose(pStream);
}

void CFileLoader::LoadObjectTypes(const char* pFilename)
{
    enum IDELoadingStatus
    {
        LOADING_NOTHING,
        LOADING_OBJECTS,
        LOADING_MLO,
        LOADING_TIMEOBJS,
        LOADING_WEAPONS,
        LOADING_CLUMP,
        LOADING_ANIMATED_CLUMP,
        LOADING_VEHICLES,
        LOADING_PEDS,
        LOADING_PATHS,
        LOADING_2DEFFECTS,
        LOADING_TXDPARENTS,
    };

    char* pLine;
    IDELoadingStatus status = LOADING_NOTHING;
    int32 maxIndex = -1;
    int32 minIndex = 0x7ffffff;
    int32 index;

    FILE* id;
    id = CFileMgr::OpenFile(CModData::GetPath(pFilename), "rb");

    char strFilename[255];
    StrCopy(strFilename, pFilename);

    while ((pLine = CFileMgr::LoadLine(id)) != NULL)
    {
        if (LINE_IS_EMPTY_OR_COMMENT(pLine))
            continue;

        if (status == LOADING_NOTHING)
        {
            if (pLine[0] == 'o' && pLine[1] == 'b' && pLine[2] == 'j' && pLine[3] == 's')
                status = LOADING_OBJECTS;
            else if (pLine[0] == 't' && pLine[1] == 'o' && pLine[2] == 'b' && pLine[3] == 'j')
                status = LOADING_TIMEOBJS;
            else if (pLine[0] == 'w' && pLine[1] == 'e' && pLine[2] == 'a' && pLine[3] == 'p')
                status = LOADING_WEAPONS;
            else if (pLine[0] == 'h' && pLine[1] == 'i' && pLine[2] == 'e' && pLine[3] == 'r')
                status = LOADING_CLUMP;
            else if (pLine[0] == 'a' && pLine[1] == 'n' && pLine[2] == 'i' && pLine[3] == 'm')
                status = LOADING_ANIMATED_CLUMP;
            else if (pLine[0] == 'c' && pLine[1] == 'a' && pLine[2] == 'r' && pLine[3] == 's')
                status = LOADING_VEHICLES;
            else if (pLine[0] == 'p' && pLine[1] == 'e' && pLine[2] == 'd' && pLine[3] == 's')
                status = LOADING_PEDS;
            else if (pLine[0] == 'p' && pLine[1] == 'a' && pLine[2] == 't' && pLine[3] == 'h')
                status = LOADING_PATHS;
            else if (pLine[0] == '2' && pLine[1] == 'd' && pLine[2] == 'f' && pLine[3] == 'x')
                status = LOADING_2DEFFECTS;
            else if (pLine[0] == 't' && pLine[1] == 'x' && pLine[2] == 'd' && pLine[3] == 'p')
                status = LOADING_TXDPARENTS;
        }
        else if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
        {
            status = LOADING_NOTHING;
        }
        else
        {
            // nothing reads maxIndex or minIndex
            index = -1;
            switch (status)
            {
                case LOADING_OBJECTS:
                    index = LoadObject(pLine);
                    break;
                case LOADING_TIMEOBJS:
                    index = LoadTimeObject(pLine);
                    break;
                case LOADING_WEAPONS:
                    index = LoadWeaponObject(pLine);
                    break;
                case LOADING_CLUMP:
                    index = LoadClumpObject(pLine);
                    break;
                case LOADING_ANIMATED_CLUMP:
                    index = LoadAnimatedClumpObject(pLine);
                    break;
                case LOADING_VEHICLES:
                    index = LoadVehicleObject(pLine);
                    break;
                case LOADING_PEDS:
                    index = LoadPedObject(pLine);
                    break;
                case LOADING_PATHS:
                    // the path sections are skipped, nodes*.dat has the nodes
                    break;
                case LOADING_2DEFFECTS:
                    Load2dEffect(pLine);
                    break;
                case LOADING_TXDPARENTS:
                    LoadTXDParent(pLine);
                    break;
            }
            if (index != -1)
            {
                if (index > maxIndex)
                    maxIndex = index;
                if (index < minIndex)
                    minIndex = index;
            }
        }
    }

    CFileMgr::CloseFile(id);
}

void SetBaseModelInfoFlags(CBaseModelInfo* pModelInfo, uint32 flags)
{
    pModelInfo->SetDrawLast(flags & 0xc); // 4 draws last; 8, additive, draws last too
    pModelInfo->SetDrawAdditive(flags & 8);
    pModelInfo->SetDontWriteZBuffer(flags & 0x40);
    pModelInfo->SetDontCastShadowsOn(flags & 0x80);
    pModelInfo->SetIsBackFaceCulled(!(flags & 0x200000));
}

void SetAtomicModelInfoFlags(CAtomicModelInfo* pModelInfo, uint32 flags)
{
    SetBaseModelInfoFlags(pModelInfo, flags);
    pModelInfo->SetWetRoadReflection(flags & 1);
    pModelInfo->SetIsCodeGlass(flags & 0x200);
    pModelInfo->SetIsArtistGlass(flags & 0x400);
    pModelInfo->SetIsGarageDoor(flags & 0x800);
    pModelInfo->SetIsTree(flags & 0x2000);
    pModelInfo->SetIsPalmTree(flags & 0x4000);
    pModelInfo->SetDontCollideWithFlyer(flags & 0x8000);
    pModelInfo->SetIsTag(flags & 0x100000);
    pModelInfo->SetDoesNotProvideCover(flags & 0x400000);
    pModelInfo->SetIsDisplayInWetOnly(flags & 0x80000);
}

void SetClumpModelInfoFlags(CClumpModelInfo* pModelInfo, uint32 flags)
{
    SetBaseModelInfoFlags(pModelInfo, flags);
    pModelInfo->SetIsDoor(flags & 0x20);
}

int32 CFileLoader::LoadObject(const char* pLine)
{
    int32 modelIndex;
    char name[24];
    char txdName[24];
    float lodDist;
    uint32 flags;

    if (sscanf(pLine, "%d %23s %23s %f %d", &modelIndex, name, txdName, &lodDist, &flags) != 5 || lodDist < 4.0f)
    {
        int32 numberLod;
        float lodDists[2];

        if (sscanf(pLine, "%d %23s %23s %d", &modelIndex, name, txdName, &numberLod) != 4)
            return -1;

        switch (numberLod)
        {
            case 1:
                sscanf(pLine, "%d %23s %23s %d %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &flags);
                break;
            case 2:
                sscanf(pLine, "%d %23s %23s %d %f %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0], &flags);
                break;
            case 3:
                sscanf(pLine, "%d %23s %23s %d %f %f %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0], &lodDists[1], &flags);
                break;
        }
    }

    CAtomicModelInfo* pModelInfo;
    if (flags & 0x1000) // a damageable object: a second atomic for its damaged state
        pModelInfo = CModelInfo::AddDamageAtomicModel(modelIndex);
    else
        pModelInfo = CModelInfo::AddAtomicModel(modelIndex);
    if (!pModelInfo)
        return -1;

    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetModelName(name);
    pModelInfo->SetTexDictionary(txdName);
    SetAtomicModelInfoFlags(pModelInfo, flags);

    return modelIndex;
}

int32 CFileLoader::LoadTimeObject(const char* pLine)
{
    int32 modelIndex;
    char name[24];
    char txdName[24];
    float lodDist;
    uint32 flags;
    int32 timeOn, timeOff;

    if (sscanf(pLine, "%d %23s %23s %f %d %d %d", &modelIndex, name, txdName, &lodDist, &flags, &timeOn, &timeOff) != 7 || lodDist < 4.0f)
    {
        int32 numberLod;
        float lodDists[2];

        if (sscanf(pLine, "%d %23s %23s %d", &modelIndex, name, txdName, &numberLod) != 4)
            return -1;

        switch (numberLod)
        {
            case 1:
                sscanf(pLine, "%d %23s %23s %d %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist, &flags, &timeOn, &timeOff);
                break;
            case 2:
                sscanf(pLine, "%d %23s %23s %d %f %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0], &flags, &timeOn, &timeOff);
                break;
            case 3:
                sscanf(pLine, "%d %23s %23s %d %f %f %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0], &lodDists[1], &flags, &timeOn, &timeOff);
                break;
        }
    }

    CAtomicModelInfo* pModelInfo = CModelInfo::AddTimeModel(modelIndex);
    if (!pModelInfo)
        return -1;
    CTimeInfo* pTimeInfo = pModelInfo->GetTimeInfo();

    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetModelName(name);
    pModelInfo->SetTexDictionary(txdName);

    pTimeInfo->SetTimes(timeOn, timeOff);

    SetAtomicModelInfoFlags(pModelInfo, flags);

    CTimeInfo* pOtherTimeInfo = pTimeInfo->FindOtherTimeModel(name);
    if (pOtherTimeInfo)
        pOtherTimeInfo->SetOtherTimeModel(modelIndex);

    return modelIndex;
}

int32 CFileLoader::LoadWeaponObject(const char* pLine)
{
    int32 index;
    char name[24];
    char txdName[24];
    char animFileName[16];
    int32 numLods;
    float lodDist;

    sscanf(pLine, "%d %23s %23s %15s %d %f", &index, name, txdName, animFileName, &numLods, &lodDist);

    CWeaponModelInfo* pModelInfo = CModelInfo::AddWeaponModel(index);
    if (!pModelInfo)
        return -1;
    pModelInfo->SetModelName(name);
    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetTexDictionary(txdName);
    pModelInfo->SetAnimFile(animFileName);
    pModelInfo->SetColModel(&CTempColModels::ms_colModelWeapon, false);

    return index;
}

int32 CFileLoader::LoadClumpObject(const char* pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    CClumpModelInfo* pModel;

    if (sscanf(pLine, "%d %23s %23s", &id, name, txdname) != 3)
        return -1;

    pModel = CModelInfo::AddClumpModel(id);
    if (!pModel)
        return -1;
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdname);
    pModel->SetColModel(&CTempColModels::ms_colModelBBox, false);
    return id;
}

int32 CFileLoader::LoadAnimatedClumpObject(const char* pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    char animFileName[16] = "null";
    CClumpModelInfo* pModel;
    float lodDistance = 2000.0f;
    int flags;

    if (sscanf(pLine, "%d %23s %23s %15s %f %d", &id, name, txdname, animFileName, &lodDistance, &flags) != 6)
        return -1;

    pModel = CModelInfo::AddClumpModel(id);
    if (!pModel)
        return -1;
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdname);
    pModel->SetLodDistance(lodDistance);
    pModel->SetAnimFile(animFileName);

    SetClumpModelInfoFlags(pModel, flags);

    if (strcmp(animFileName, "null"))
        pModel->SetIsAnimated(true);
    return id;
}

void CFileLoader::LoadGarage(const char* pLine)
{
    float x1, y1, z1;
    float x2, y2;
    float x3, y3;
    float ztop;
    int32 flag;
    int32 type;
    char cBuffer[8];

    if (sscanf(pLine, "%f %f %f %f %f %f %f %f %d %d %7s", &x1, &y1, &z1, &x2, &y2, &x3, &y3, &ztop, &flag, &type, cBuffer) == 11)
        CGarages::AddOne(x1, y1, z1, x2, y2, x3, y3, ztop, type, 0, cBuffer, flag);
}

void CFileLoader::LoadZone(const char* pLine)
{
    char name[24];
    char text_label[10];
    rw::V3d min, max;
    int32 type;
    int32 level;

    if (sscanf(pLine, "%23s %d %f %f %f %f %f %f %d %9s", name, &type, &min.x, &min.y, &min.z, &max.x, &max.y, &max.z, &level, text_label) == 10)
        CTheZones::CreateZone(name, (eZoneType)type, min.x, min.y, min.z, max.x, max.y, max.z, (eLevelName)level, text_label);
}

void CFileLoader::LoadCullZone(const char* pLine)
{
    CVector posn;
    float Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ;
    int32 Flags;
    int32 wantedLevelDrop = 0;
    float MirrorNormalX, MirrorNormalY, MirrorNormalZ, MirrorV;

    if (sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d %f %f %f %f", &posn.x, &posn.y, &posn.z, &Vec1X, &Vec1Y, &MinZ, &Vec2X, &Vec2Y, &MaxZ, &Flags, &MirrorNormalX, &MirrorNormalY,
               &MirrorNormalZ, &MirrorV) == 14)
    {
        CCullZones::AddMirrorAttributeZone(posn, Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ, Flags, MirrorV, MirrorNormalX, MirrorNormalY, MirrorNormalZ);
    }
    else
    {
        sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d %d", &posn.x, &posn.y, &posn.z, &Vec1X, &Vec1Y, &MinZ, &Vec2X, &Vec2Y, &MaxZ, &Flags, &wantedLevelDrop);
        CCullZones::AddCullZone(posn, Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ, Flags, wantedLevelDrop);
    }
}

void CFileLoader::LoadOcclusionVolume(const char* pLine, const char* pFilename)
{
    CVector posn;
    float width, length, height;
    float zRot, yRot = 0.0f, xRot = 0.0f;
    int32 flags = 0;

    sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d ", &posn.x, &posn.y, &posn.z, &width, &length, &height, &zRot, &yRot, &xRot, &flags);

    posn.z += height * 0.5f;

    bool bInterior = false;

    int32 StrLength = (int32)strlen(pFilename);
    if (pFilename[StrLength - 7] == 'i' && pFilename[StrLength - 6] == 'n' && pFilename[StrLength - 5] == 't')
        bInterior = true;

    COcclusion::AddOne(posn.x, posn.y, posn.z, width, length, height, zRot, yRot, xRot, flags, bInterior);
}

void CFileLoader::LoadAudioZone(const char* pLine)
{
    char Name[16];
    int32 Sound, Active;
    float MinCoorsX, MinCoorsY, MinCoorsZ;
    float MaxCoorsX, MaxCoorsY, MaxCoorsZ;
    float Range;

    if (sscanf(pLine, "%15s %d %d %f %f %f %f %f %f", Name, &Sound, &Active, &MinCoorsX, &MinCoorsY, &MinCoorsZ, &MaxCoorsX, &MaxCoorsY, &MaxCoorsZ) == 9)
    {
        CAudioZones::RegisterAudioBox(Name, Sound, Active != 0, MinCoorsX, MinCoorsY, MinCoorsZ, MaxCoorsX, MaxCoorsY, MaxCoorsZ);
    }
    else
    {
        sscanf(pLine, "%15s %d %d %f %f %f %f", Name, &Sound, &Active, &MinCoorsX, &MinCoorsY, &MinCoorsZ, &Range);
        CAudioZones::RegisterAudioSphere(Name, Sound, Active != 0, MinCoorsX, MinCoorsY, MinCoorsZ, Range);
    }
}

static CEntity* gpLoadedBuildings[4096];
static int32 gNumLoadedBuildings;

static void AddBuildingInstancesToWorld(uint32 extra)
{
    CEntity* pEntity;
    CEntity* pLod;
    int32 i;

    // an instance's LOD index counts this file's instances
    for (i = 0; i < gNumLoadedBuildings; i++)
    {
        pEntity = gpLoadedBuildings[i];
        // one whose model isn't there keeps its place, the LOD indices count it
        if (!pEntity)
            continue;
        pLod = pEntity->GetLodIndex() != -1 ? gpLoadedBuildings[pEntity->GetLodIndex()] : NULL;
        pEntity->SetLod(pLod);
        if (pLod)
            pLod->AddLodChild();
    }

    // extra: the related IPLs' instances SetupRelatedIpls put after this file's
    for (i = 0; (uint32)i < gNumLoadedBuildings + extra; i++)
    {
        pEntity = gpLoadedBuildings[i];
        if (!pEntity)
            continue;

        if (pEntity->GetNumLodChildren() > 0 || CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetLodDistance() > 300.0f)
            pEntity->SetupBigBuilding();

        pLod = pEntity->GetLod();
        if (pLod)
        {
            CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            CBaseModelInfo* pLodModelInfo = CModelInfo::GetModelInfo(pLod->GetModelIndex());

            // a LOD standing for one building takes on its water flag and its collision
            if (pLod->GetNumLodChildren() == 1)
            {
                if (pEntity->m_nFlags.bUnderwater)
                    pLod->m_nFlags.bUnderwater = true;

                if (&pLodModelInfo->GetColModel() != &pModelInfo->GetColModel() && pModelInfo->HasColModel())
                {
                    pLodModelInfo->DeleteCollisionModel();
                    pLodModelInfo->SetColModel(&pModelInfo->GetColModel(), false);
                }
            }
            else if (pModelInfo->GetIsLod())
                pModelInfo->SetLodDistance(400.0f);
            else
            {
                pLod->RemoveLodChild();
                pEntity->SetLod(NULL);
            }
        }
    }

    for (i = 0; i < gNumLoadedBuildings; i++)
    {
        pEntity = gpLoadedBuildings[i];
        if (pEntity)
            CWorld::Add(pEntity);
    }
}

int32 CFileLoader::LoadVehicleObject(const char* pLine)
{
    int32 vehicleId = -1;
    char name[24];
    char txdName[24];
    char typeString[8];
    char handlingString[16];
    char animFileName[16];
    char gameName[32];
    CVehicleModelInfo* pModel;
    int32 wheelId;
    float wheelScale, wheelScaleRear;
    int32 wheelClass = -1;
    char* pChar;
    int32 flags;
    uint32 rules;
    int32 vehicleTxdSlot = CTxdStore::FindTxdSlot("vehicle");

    if (vehicleTxdSlot == -1)
        vehicleTxdSlot = CTxdStore::AddTxdSlot("vehicle");

    // the spawn class and frequency are skipped
    sscanf(pLine, "%d %23s %23s %7s %15s %31s %15s %*s %*d %d %x %d %f %f %d", &vehicleId, name, txdName, typeString, handlingString, gameName, animFileName, &flags, &rules,
           &wheelId, &wheelScale, &wheelScaleRear, &wheelClass);

    pModel = CModelInfo::AddVehicleModel(vehicleId);
    if (!pModel)
        return -1;
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdName);
    CTxdStore::SetParentTxdSlot(pModel->GetTexDictionary(), vehicleTxdSlot);
    pModel->SetAnimFile(animFileName);

    // underscores in the game name become spaces; the pointer moves before the test, so the first character is never
    // checked (harmless with the game's names)
    pChar = gameName;
    while (*pChar++)
    {
        if (*pChar == '_')
            *pChar = ' ';
    }
    pModel->SetGameName(gameName);
    pModel->SetFlags(flags);
    pModel->SetComponentRulesMask(rules);

    if (!strcmp(typeString, "car"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_CAR);
    }
    else if (!strcmp(typeString, "mtruck"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_MONSTERTRUCK);
    }
    else if (!strcmp(typeString, "quad"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_QUADBIKE);
    }
    else if (!strcmp(typeString, "heli"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_HELI);
    }
    else if (!strcmp(typeString, "plane"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_PLANE);
    }
    else if (!strcmp(typeString, "boat"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_BOAT);
    }
    else if (!strcmp(typeString, "train"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_TRAIN);
    }
    else if (!strcmp(typeString, "f_heli"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_HELI);
    }
    else if (!strcmp(typeString, "f_plane"))
    {
        pModel->SetWheels(wheelId, 1.0f, 1.0f);
        pModel->SetVehicleClass(VEHICLE_TYPE_FAKE_PLANE);
    }
    else if (!strcmp(typeString, "bike"))
    {
        pModel->SetBikeVars(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_BIKE);
    }
    else if (!strcmp(typeString, "bmx"))
    {
        pModel->SetBikeVars(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_BMX);
    }
    else if (!strcmp(typeString, "trailer"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_TRAILER);
    }

    pModel->SetHandlingId(mod_HandlingManager.GetHandlingId(handlingString));
    pModel->SetWheelUpgradeClass(wheelClass);

    return vehicleId;
}

int32 CFileLoader::LoadPedObject(const char* pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    char animtype[24];
    char animFileName[16];
    char pedtype[24];
    char pedstats[24];
    CPedModelInfo* pModel;
    AssocGroupId animGrp = (AssocGroupId)CAnimManager::GetNumAnimAssocDefinitions();
    uint32 bDrivesCars, Flags;
    int32 radio1, radio2;
    char audioPedType[20];
    int16 audioPedTypeNum;
    char firstVoice[60];
    char lastVoice[60];

    sscanf(pLine, "%d %23s %23s %23s %23s %23s %x %x %15s %d %d %19s %59s %59s", &id, name, txdname, pedtype, pedstats, animtype, &bDrivesCars, &Flags, animFileName, &radio1,
           &radio2, audioPedType, firstVoice, lastVoice);

    pModel = CModelInfo::AddPedModel(id);
    if (!pModel)
        return -1;
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdname);
    pModel->SetAnimFile(animFileName);
    pModel->SetColModel(&CTempColModels::ms_colModelPed1, false);

    pModel->SetDefaultPedType(CPedModelInfo::FindPedType(pedtype));
    pModel->SetDefaultPedStats(CPedStats::GetPedStatType(pedstats));

    for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
    {
        if (!strcmp(animtype, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
        {
            animGrp = (AssocGroupId)i;
            break;
        }
    }

    pModel->SetMotionAnimGroup(animGrp);
    pModel->SetCanDriveCars(bDrivesCars);
    pModel->SetFlags(Flags);
    pModel->SetRadioStations(radio1 + 1, radio2 + 1);

    audioPedTypeNum = CAEPedSpeechAudioEntity::GetAudioPedType(audioPedType);
    pModel->SetAudioPedType(audioPedTypeNum);

    return id;
}

void CFileLoader::LoadTXDParent(const char* pLine)
{
    char txdName[32];
    char txdParentName[32];

    sscanf(pLine, "%31s %31s", txdName, txdParentName);

    int32 txdSlot = CTxdStore::FindTxdSlot(txdName);
    if (txdSlot == -1)
        txdSlot = CTxdStore::AddTxdSlot(txdName);

    int32 txdParentSlot = CTxdStore::FindTxdSlot(txdParentName);
    if (txdParentSlot == -1)
        txdParentSlot = CTxdStore::AddTxdSlot(txdParentName);

    CTxdStore::SetParentTxdSlot(txdSlot, txdParentSlot);
}

// the next "quoted" text of a line, *ppLine goes past it. false and empty without one
template <size_t N>
static bool ReadQuoted(const char** ppLine, char (&text)[N])
{
    text[0] = '\0';
    const char* pStart = strchr(*ppLine, '"');
    const char* pEnd = pStart ? strchr(pStart + 1, '"') : NULL;
    if (!pEnd)
        return false;
    StrCopyN(text, pStart + 1, pEnd - pStart - 1);
    *ppLine = pEnd + 1;
    return true;
}

void CFileLoader::Load2dEffect(const char* pLine)
{
    int32 id;
    int32 type;
    float x, y, z;

    sscanf(pLine, "%d %f %f %f %d", &id, &x, &y, &z, &type);

    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(id);
    if (!pModelInfo)
    {
        CFileMgr::LogError("2d effect isn't added: there's no model %d", id);
        return;
    }

    C2dEffect* pEffect = CModelInfo::Get2dEffectStore().GetNextItem();
    if (!pEffect)
    {
        CFileMgr::LogError("2d effect of model %d isn't added: there's room for %d of them", id, NUM_2DEFFECTS);
        return;
    }

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    pModelInfo->Add2dEffect(pEffect);
    pEffect->m_posn.x = x;
    pEffect->m_posn.y = y;
    pEffect->m_posn.z = z;
    pEffect->m_type = type;

    switch (type)
    {
        case ET_ROADSIGN:
        {
            float rsWidth, rsHeight, rsRotX, rsRotY, rsRotZ;
            uint32 flags32;
            char text1[33] = {' '};
            char text2[33] = {' '};
            char text3[33] = {' '};
            char text4[33] = {' '};

            sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %d %32s %32s %32s %32s", &id, &x, &y, &z, &type, &rsWidth, &rsHeight, &rsRotX, &rsRotY, &rsRotZ, &flags32, text1, text2,
                   text3, text4);

            pEffect->attr.rs.width = rsWidth;
            pEffect->attr.rs.height = rsHeight;
            pEffect->attr.rs.rotX = rsRotX;
            pEffect->attr.rs.rotY = rsRotY;
            pEffect->attr.rs.rotZ = rsRotZ;
            pEffect->attr.rs.flags = flags32;

            // the sign's four lines, 16 characters each, in one table
            char* textTabPtr = (char*)CMemoryMgr::Malloc(64, 0);
            pEffect->attr.rs.textTabPtr = textTabPtr;
            char* dstText1 = textTabPtr;
            char* dstText2 = textTabPtr + 16;
            char* dstText3 = textTabPtr + 32;
            char* dstText4 = textTabPtr + 48;
            memcpy(dstText1, text1, 16);
            memcpy(dstText2, text2, 16);
            memcpy(dstText3, text3, 16);
            memcpy(dstText4, text4, 16);

            pEffect->attr.rs.m_rsAtomic = NULL;
            break;
        }
        case ET_LIGHT:
        {
            char coronaName[32];
            char shadowName[32] = "";
            int32 shadowAlpha = 0, flashiness = 0, reflectionType = 0, lensFlareType = 0, flags = 0;
            int32 colR = 0, colG = 0, colB = 0, colA = 0, shadowDepth = 0, lightDirX = 0, lightDirY = 0, lightDirZ = 0;

            sscanf(pLine, "%d %f %f %f %d %d %d %d %d", &id, &x, &y, &z, &type, &colR, &colG, &colB, &colA);

            // fix: a line without its quotes ran past its end
            if (!ReadQuoted(&pLine, coronaName) || !ReadQuoted(&pLine, shadowName))
                CFileMgr::LogError("2d effect of model %d has no texture names", id);

            sscanf(pLine, "%f %f %f %f %d %d %d %d %d %d %d %d %d", &pEffect->attr.l.m_lodDistance, &pEffect->attr.l.m_size, &pEffect->attr.l.m_coronaSize,
                   &pEffect->attr.l.m_shadowSize, &shadowAlpha, &flashiness, &reflectionType, &lensFlareType, &flags, &shadowDepth, &lightDirX, &lightDirY, &lightDirZ);

            pEffect->attr.l.m_colour.red = colR;
            pEffect->attr.l.m_colour.green = colG;
            pEffect->attr.l.m_colour.blue = colB;
            pEffect->attr.l.m_colour.alpha = colA;
            pEffect->attr.l.m_shadowAlpha = shadowAlpha;
            pEffect->attr.l.m_flashiness = flashiness;
            pEffect->attr.l.m_reflectionType = reflectionType;
            pEffect->attr.l.m_lensFlareType = lensFlareType;
            pEffect->attr.l.m_flags = flags;
            pEffect->attr.l.m_shadowDepth = shadowDepth;
            pEffect->attr.l.m_lightDirX = lightDirX;
            pEffect->attr.l.m_lightDirY = lightDirY;
            pEffect->attr.l.m_lightDirZ = lightDirZ;

            pEffect->attr.l.m_pCoronaTex = rw::Texture::read(coronaName, NULL);
            pEffect->attr.l.m_pShadowTex = rw::Texture::read(shadowName, NULL);

            if (flags & LIGHT_FLAG_FOG_ALWAYS)
                pEffect->attr.l.m_flags &= ~LIGHT_FLAG_FOG_ON;
            break;
        }
        case ET_PARTICLE:
            sscanf(pLine, "%d %f %f %f %d %23s", &id, &x, &y, &z, &type, pEffect->attr.p.m_name);
            break;
        case ET_PEDQUEUE:
        {
            int32 lookatType;
            int32 interest, lookAt;
            char scriptName[128];

            sscanf(pLine, "%d %f %f %f %d %d %f %f %f %f %f %f %f %f %f %d %d %127s", &id, &x, &y, &z, &type, &lookatType, &pEffect->attr.q.m_queueDir.x,
                   &pEffect->attr.q.m_queueDir.y, &pEffect->attr.q.m_queueDir.z, &pEffect->attr.q.m_useDir.x, &pEffect->attr.q.m_useDir.y, &pEffect->attr.q.m_useDir.z,
                   &pEffect->attr.q.m_forwardDir.x, &pEffect->attr.q.m_forwardDir.y, &pEffect->attr.q.m_forwardDir.z, &interest, &lookAt, scriptName);

            pEffect->attr.q.m_type = lookatType;

            StrCopy(pEffect->attr.q.m_scriptName, scriptName);
            break;
        }
        case ET_INTERIOR:
        {
            float width, depth, height;
            int32 seed, door;
            int32 group = -1;
            int32 status = 50;
            int32 lDoorStart = -1;
            int32 lDoorEnd = -1;
            int32 tDoorStart = -1;
            int32 tDoorEnd = -1;
            int32 rDoorStart = -1;
            int32 rDoorEnd = -1;
            int32 lWindowStart = -1;
            int32 lWindowEnd = -1;
            int32 tWindowStart = -1;
            int32 tWindowEnd = -1;
            int32 rWindowStart = -1;
            int32 rWindowEnd = -1;

            int32 noGoLeft[3] = {-1, -1, -1};
            int32 noGoBottom[3] = {-1, -1, -1};
            int32 noGoWidth[3] = {-1, -1, -1};
            int32 noGoDepth[3] = {-1, -1, -1};

            int32 interiorType;
            sscanf(pLine,
                   "%d %f %f %f %d %d %f %f %f %f %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d  %d %d %d %d  %d %d %d %d "
                   " %d %d %d %d",
                   &id, &x, &y, &z, &type, &interiorType, &width, &depth, &height, &pEffect->attr.i.m_rot, &door, &seed, &group, &status, &lDoorStart, &lDoorEnd, &tDoorStart,
                   &tDoorEnd, &rDoorStart, &rDoorEnd, &lWindowStart, &lWindowEnd, &tWindowStart, &tWindowEnd, &rWindowStart, &rWindowEnd, &noGoLeft[0], &noGoBottom[0],
                   &noGoWidth[0], &noGoDepth[0], &noGoLeft[1], &noGoBottom[1], &noGoWidth[1], &noGoDepth[1], &noGoLeft[2], &noGoBottom[2], &noGoWidth[2], &noGoDepth[2]);

            pEffect->attr.i.m_type = interiorType;
            pEffect->attr.i.m_width = width;
            pEffect->attr.i.m_depth = depth;
            pEffect->attr.i.m_height = height;
            pEffect->attr.i.m_door = door;
            pEffect->attr.i.m_seed = seed;

            pEffect->attr.i.m_group = group;
            pEffect->attr.i.m_status = status;
            pEffect->attr.i.m_lDoorStart = lDoorStart;
            pEffect->attr.i.m_lDoorEnd = lDoorEnd;
            pEffect->attr.i.m_tDoorStart = tDoorStart;
            pEffect->attr.i.m_tDoorEnd = tDoorEnd;
            pEffect->attr.i.m_rDoorStart = rDoorStart;
            pEffect->attr.i.m_rDoorEnd = rDoorEnd;
            pEffect->attr.i.m_lWindowStart = lWindowStart;
            pEffect->attr.i.m_lWindowEnd = lWindowEnd;
            pEffect->attr.i.m_tWindowStart = tWindowStart;
            pEffect->attr.i.m_tWindowEnd = tWindowEnd;
            pEffect->attr.i.m_rWindowStart = rWindowStart;
            pEffect->attr.i.m_rWindowEnd = rWindowEnd;

            pEffect->attr.i.m_noGoLeft[0] = noGoLeft[0];
            pEffect->attr.i.m_noGoBottom[0] = noGoBottom[0];
            pEffect->attr.i.m_noGoWidth[0] = noGoWidth[0];
            pEffect->attr.i.m_noGoDepth[0] = noGoDepth[0];

            pEffect->attr.i.m_noGoLeft[1] = noGoLeft[1];
            pEffect->attr.i.m_noGoBottom[1] = noGoBottom[1];
            pEffect->attr.i.m_noGoWidth[1] = noGoWidth[1];
            pEffect->attr.i.m_noGoDepth[1] = noGoDepth[1];

            pEffect->attr.i.m_noGoLeft[2] = noGoLeft[2];
            pEffect->attr.i.m_noGoBottom[2] = noGoBottom[2];
            pEffect->attr.i.m_noGoWidth[2] = noGoWidth[2];
            pEffect->attr.i.m_noGoDepth[2] = noGoDepth[2];
            break;
        }
        case ET_ENTRYEXIT:
        {
            int32 areacode;
            int32 flags;
            int32 extracol;
            char name[16];

            sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %f %f %d %d %15s %d", &id, &x, &y, &z, &type, &pEffect->attr.e.prot, &pEffect->attr.e.wx, &pEffect->attr.e.wy,
                   &pEffect->attr.e.spawnx, &pEffect->attr.e.spawny, &pEffect->attr.e.spawnz, &pEffect->attr.e.spawnrot, &areacode, &flags, name, &extracol);

            pEffect->attr.e.areacode = areacode;
            pEffect->attr.e.flags = flags;
            pEffect->attr.e.extracol = extracol;
            strncpy(pEffect->attr.e.cTitle, name, 8);
            break;
        }
        case ET_SUNGLARE:
            break;
        case ET_TRIGGERPOINT:
            int32 ArgIndex;
            sscanf(pLine, "%d %f %f %f %d %d", &id, &x, &y, &z, &type, &ArgIndex);
            pEffect->attr.t.Index = ArgIndex;
            break;
        case ET_COVERPOINT:
            int32 Usage;
            float DirX, DirY;
            sscanf(pLine, "%d %f %f %f %d %f %f %d", &id, &x, &y, &z, &type, &DirX, &DirY, &Usage);
            pEffect->attr.c.DirOfCoverX = DirX;
            pEffect->attr.c.DirOfCoverY = DirY;
            pEffect->attr.c.Usage = Usage;
            break;
        case ET_ESCALATOR:
            float Crs1X, Crs1Y, Crs1Z, Crs2X, Crs2Y, Crs2Z, Crs3X, Crs3Y, Crs3Z;
            int32 GoingUp;
            sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %f %f %f %f %d", &id, &x, &y, &z, &type, &Crs1X, &Crs1Y, &Crs1Z, &Crs2X, &Crs2Y, &Crs2Z, &Crs3X, &Crs3Y, &Crs3Z, &GoingUp);
            pEffect->attr.es.Coors1X = Crs1X;
            pEffect->attr.es.Coors1Y = Crs1Y;
            pEffect->attr.es.Coors1Z = Crs1Z;
            pEffect->attr.es.Coors2X = Crs2X;
            pEffect->attr.es.Coors2Y = Crs2Y;
            pEffect->attr.es.Coors2Z = Crs2Z;
            pEffect->attr.es.Coors3X = Crs3X;
            pEffect->attr.es.Coors3Y = Crs3Y;
            pEffect->attr.es.Coors3Z = Crs3Z;
            pEffect->attr.es.bGoingUp = GoingUp != 0;
            break;
        default:
            break;
    }

    CTxdStore::PopCurrentTxd();
}

void CFileLoader::LoadScene(const char* pFilename)
{
    enum IPLLoadingStatus
    {
        LOADING_NOTHING,
        LOADING_IGNORE,
        LOADING_INSTANCES,
        LOADING_MULTIBUILDINGS,
        LOADING_ZONES,
        LOADING_CULLZONES,
        LOADING_OCCLUSION,
        LOADING_GARAGE,
        LOADING_ENTRYEXIT,
        LOADING_PICKUPS,
        LOADING_CARGENERATORS,
        LOADING_STUNTJUMPS,
        LOADING_TIMECYCLEMODS,
        LOADING_AUDIOZONES,
    };

    char* pLine;
    IPLLoadingStatus status = LOADING_NOTHING;
    CEntity* pEntity;
    FILE* id;

    gNumLoadedBuildings = 0;

    id = CFileMgr::OpenFile(CModData::GetPath(pFilename), "rb");

    while ((pLine = CFileMgr::LoadLine(id)) != NULL)
    {
        if (LINE_IS_EMPTY_OR_COMMENT(pLine))
            continue;

        if (status == LOADING_NOTHING)
        {
            if (*pLine == 'i' && *(pLine + 1) == 'n' && *(pLine + 2) == 's' && *(pLine + 3) == 't')
                status = LOADING_INSTANCES;

            if (*pLine == 'm' && *(pLine + 1) == 'u' && *(pLine + 2) == 'l' && *(pLine + 3) == 't')
                status = LOADING_MULTIBUILDINGS;
            else if (*pLine == 'z' && *(pLine + 1) == 'o' && *(pLine + 2) == 'n' && *(pLine + 3) == 'e')
                status = LOADING_ZONES;
            else if (*pLine == 'c' && *(pLine + 1) == 'u' && *(pLine + 2) == 'l' && *(pLine + 3) == 'l')
                status = LOADING_CULLZONES;
            else if (*pLine == 'p' && *(pLine + 1) == 'a' && *(pLine + 2) == 't' && *(pLine + 3) == 'h')
                status = LOADING_IGNORE;
            else if (*pLine == 'o' && *(pLine + 1) == 'c' && *(pLine + 2) == 'c' && *(pLine + 3) == 'l')
                status = LOADING_OCCLUSION;
            else if (*pLine == 'g' && *(pLine + 1) == 'r' && *(pLine + 2) == 'g' && *(pLine + 3) == 'e')
                status = LOADING_GARAGE;
            else if (*pLine == 'e' && *(pLine + 1) == 'n' && *(pLine + 2) == 'e' && *(pLine + 3) == 'x')
                status = LOADING_ENTRYEXIT;
            else if (*pLine == 'p' && *(pLine + 1) == 'i' && *(pLine + 2) == 'c' && *(pLine + 3) == 'k')
                status = LOADING_PICKUPS;
            else if (*pLine == 'c' && *(pLine + 1) == 'a' && *(pLine + 2) == 'r' && *(pLine + 3) == 's')
                status = LOADING_CARGENERATORS;
            else if (*pLine == 'j' && *(pLine + 1) == 'u' && *(pLine + 2) == 'm' && *(pLine + 3) == 'p')
                status = LOADING_STUNTJUMPS;
            else if (*pLine == 't' && *(pLine + 1) == 'c' && *(pLine + 2) == 'y' && *(pLine + 3) == 'c')
                status = LOADING_TIMECYCLEMODS;
            else if (*pLine == 'a' && *(pLine + 1) == 'u' && *(pLine + 2) == 'z' && *(pLine + 3) == 'o')
                status = LOADING_AUDIOZONES;
        }
        else
        {
            if (*pLine == 'e' && *(pLine + 1) == 'n' && *(pLine + 2) == 'd')
                status = LOADING_NOTHING;
            else
            {
                switch (status)
                {
                    case LOADING_INSTANCES:
                        pEntity = LoadObjectInstance(pLine);
                        gpLoadedBuildings[gNumLoadedBuildings++] = pEntity;
                        break;
                    case LOADING_MULTIBUILDINGS:
                        break;
                    case LOADING_ZONES:
                        LoadZone(pLine);
                        break;
                    case LOADING_CULLZONES:
                        LoadCullZone(pLine);
                        break;
                    case LOADING_OCCLUSION:
                        LoadOcclusionVolume(pLine, pFilename);
                        break;
                    case LOADING_AUDIOZONES:
                        LoadAudioZone(pLine);
                        break;
                    case LOADING_ENTRYEXIT:
                        LoadEntryExit(pLine);
                        break;
                    case LOADING_GARAGE:
                        LoadGarage(pLine);
                        break;
                    case LOADING_PICKUPS:
                        // consume the section, sa-mp places its own pickups
                        break;
                    case LOADING_CARGENERATORS:
                        // Consume the section without creating ambient cars.
                        break;
                    case LOADING_STUNTJUMPS:
                        // consume the section, no unique stunt jumps
                        break;
                    case LOADING_TIMECYCLEMODS:
                        LoadTimeCyclesModifier(pLine);
                        break;
                }

                // "path" sections aren't read here: the first line of one ends the file
                if (status == LOADING_IGNORE)
                    break;
            }
        }
    }

    CFileMgr::CloseFile(id);

    {
        int32 iplIndex = -1;
        if (gNumLoadedBuildings > 0)
        {
            iplIndex = CIplStore::GetNewIplEntityIndexArray(gNumLoadedBuildings);
            {
                CEntity** pEntityArray = CIplStore::GetIplEntityIndexArray(iplIndex);
                for (int32 i = 0; i < gNumLoadedBuildings; i++)
                    pEntityArray[i] = gpLoadedBuildings[i];
            }
        }

        int32 num = CIplStore::SetupRelatedIpls(pFilename, iplIndex, &gpLoadedBuildings[gNumLoadedBuildings]);
        AddBuildingInstancesToWorld(num);
        CIplStore::RemoveRelatedIpls(iplIndex);
    }
}

void CFileLoader::LoadEntryExit(const char* pLine)
{
    float px, py, pz, prot;
    float wx, wy, wz;
    float spawnx, spawny, spawnz, spawnrot;
    int32 areacode, flags, extracol;
    char cTemp[32] = "";
    char* p_cIndex;
    float posX, posY, posZ;
    float normX, normY, normZ;
    int32 numRandomPeds = 2;
    int32 openTime = 0;
    int32 shutTime = ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME;
    // dead stores
    posX = posY = posZ = normX = normY = normZ = 0.0f;

    sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %d %d %31s %d %d %d %d", &px, &py, &pz, &prot, &wx, &wy, &wz, &spawnx, &spawny, &spawnz, &spawnrot, &areacode, &flags, cTemp,
           &extracol, &numRandomPeds, &openTime, &shutTime);

    p_cIndex = strrchr(cTemp, '"');
    if (p_cIndex)
    {
        *p_cIndex = '\0';
        p_cIndex = &cTemp[1];
    }

    int32 index = CEntryExitManager::AddOne(px, py, pz, prot, wx, wy, wz, spawnx, spawny, spawnz, spawnrot, areacode, flags, extracol, openTime, shutTime, numRandomPeds, p_cIndex);

    CEntryExit* pEE = CEntryExitManager::GetEntryExit(index);

    // AddOne has stored the flags already: setting the low byte's bits again changes nothing

    if (flags & EEFLAG_RUBBISH_VISIBLE)
        pEE->SetFlag(EEFLAG_RUBBISH_VISIBLE);
    if (flags & EEFLAG_SKIP_WALK_IN)
        pEE->SetFlag(EEFLAG_SKIP_WALK_IN);
    if (flags & EEFLAG_LINK_TO_PAIR)
        pEE->SetFlag(EEFLAG_LINK_TO_PAIR);
    if (flags & EEFLAG_SHOP)
        pEE->SetFlag(EEFLAG_SHOP);
    if (flags & EEFLAG_LEAVE_SHOP)
        pEE->SetFlag(EEFLAG_LEAVE_SHOP);
    if (flags & EEFLAG_CARS_ALLOWED)
        pEE->SetFlag(EEFLAG_CARS_ALLOWED);
    if (flags & EEFLAG_BIKES_ALLOWED)
        pEE->SetFlag(EEFLAG_BIKES_ALLOWED);
    if (flags & 0x80) // a bit nothing else tests
        pEE->SetFlag(0x80);
}

void CFileLoader::LoadTimeCyclesModifier(const char* pLine)
{
    CBox bBox;
    int32 farClip;
    int32 index;
    float fPercentage;
    float fRange = 100.0f, fDirLightMult = 1.0f, fLODMult = 1.0f;
    float fMinX, fMinY, fMinZ, fMaxX, fMaxY, fMaxZ;

    int32 NumArgs =
        sscanf(pLine, "%f %f %f %f %f %f %d %d %f %f %f %f", &fMinX, &fMinY, &fMinZ, &fMaxX, &fMaxY, &fMaxZ, &farClip, &index, &fPercentage, &fRange, &fDirLightMult, &fLODMult);

    if (NumArgs < 12)
        fLODMult = fDirLightMult;

    bBox.Set(CVector(fMinX, fMinY, fMinZ), CVector(fMaxX, fMaxY, fMaxZ));

    CTimeCycle::AddOne(bBox, farClip, index, fPercentage, fRange, fLODMult);
}

void CFileLoader::LoadLevel(const char* pDatFilename)
{
    FILE* fd;
    char* pLine;
    char filename[64];
    char* pFilename;
    rw::TexDictionary* pCurrentTxd = rw::TexDictionary::getCurrent();
    rw::TexDictionary* pTxd;
    bool startedLoadingIPLs = false;

    if (pCurrentTxd == NULL)
    {
        pCurrentTxd = rw::TexDictionary::create();
        rw::TexDictionary::setCurrent(pCurrentTxd);
    }

    fd = CFileMgr::OpenFile(CModData::GetPath(pDatFilename), "r");

    while ((pLine = CFileMgr::LoadLine(fd)) != NULL)
    {
        if (*pLine == '#')
            continue;

        if (!strncmp("EXIT", pLine, 4))
            break;

        if (!strncmp("TEXDICTION", pLine, 10))
        {
            StrCopy(filename, pLine + 11);
            pTxd = LoadTexDictionary(filename);
            AddTexDictionaries(pCurrentTxd, pTxd);
            pTxd->destroy();
        }
        else if (!strncmp("IMG", pLine, 3))
        {
            pFilename = pLine + 4;
            if (strcmp(pFilename, "MODELS\\GTA_INT.IMG"))
                CStreaming::AddImageToList(pFilename, true);
        }
        else if (!strncmp("COLFILE", pLine, 7))
        {
            pFilename = pLine + 10;
            CColLoader::LoadFile(pFilename, LEVEL_GENERIC);
        }
        else if (!strncmp("MODELFILE", pLine, 9))
        {
            pFilename = pLine + 10;
            LoadAtomicFile(pFilename);
        }
        else if (!strncmp("HIERFILE", pLine, 8))
        {
            pFilename = pLine + 9;
            LoadClumpFile(pFilename);
        }
        else if (!strncmp("IDE", pLine, 3))
        {
            pFilename = pLine + 4;
            LoadObjectTypes(pFilename);
        }
        else if (!strncmp("IPL", pLine, 3))
        {
            StrCopy(filename, pLine + 4);

            if (!startedLoadingIPLs)
            {
                CObjectData::Initialise("DATA\\OBJECT.DAT", false);
                CVehicleModelInfo::SetupCommonData();
                CStreaming::Init();
                CColStore::LoadAllBoundingBoxes();

                for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
                {
                    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(i);
                    if (pModelInfo)
                        pModelInfo->ConvertAnimFileIndex();
                }

                startedLoadingIPLs = true;
            }

            LoadScene(filename);
        }
        else if (!strncmp("SPLASH", pLine, 6))
        {
            // the PC version shows no splash screen here
        }
    }

    CFileMgr::CloseFile(fd);

    rw::TexDictionary::setCurrent(pCurrentTxd);

    if (startedLoadingIPLs)
    {
        CIplStore::LoadAllRemainingIpls();
        CColStore::BoundingBoxesPostProcess();
        CTrain::InitTrains();
        CColStore::RemoveAllCollision();
    }
}
