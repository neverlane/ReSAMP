#include "AEPedSpeechAudioEntity.h"

#include "../../Core/KeyGen.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/Stats.h"
#include "../../Peds/Tasks/TaskSecondary.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/Weather/Weather.h"
#include "../AESoundManager.h"
#include "../GameAudioEvents.h"
#include "../GlobalSpeechContexts.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "AEPedSpeechAudioEntityData.inl"
#include "AEVehicleAudioEntity.h"

#include <tracy/Tracy.hpp>

#include <string.h>

// the CJ strains' loud ends, which nothing writes, so they're 0
float PAIN_CJ_STRAIN_EXHALE_VOLUME_OFFSET_FAT;
float PAIN_CJ_STRAIN_VOLUME_OFFSET_FAT;

int32 tempTimeOffset;

int16 CAEPedSpeechAudioEntity::s_PhraseMemory[150][2];
CAEPedSpeechSlot CAEPedSpeechAudioEntity::s_PedSpeechSlots[6];
int16 CAEPedSpeechAudioEntity::s_NextSpeechSlot;
bool CAEPedSpeechAudioEntity::s_bAPlayerSpeaking;
bool CAEPedSpeechAudioEntity::s_bForceAudible;

// the event volume added for a front end or forced-audible say (3)
static const float AE_PLAYER_SPEECH_VOLUME = 3.0f;
// the speech volumes and roll-offs: the front end and forced-audible volume (3), and the roll-off with and without
// the player in a vehicle (3, 2)
static const float AE_FORCE_AUDIBLE_SPEECH_VOLUME = 3.0f;
static const float AE_SPEECH_ROLL_OFF_IN_VEHICLE = 3.0f;
static const float AE_SPEECH_ROLL_OFF_ON_FOOT = 2.0f;

const char* aAudioPedTypeNames[PED_TYPE_END] = {"PED_TYPE_GEN", "PED_TYPE_EMG", "PED_TYPE_PLAYER", "PED_TYPE_GANG", "PED_TYPE_GFD", "PED_TYPE_SPC"};

// the volumes GetSpeechContextVolumeOffset reads: the CJ strains' quiet ends, then the stomach rumble, drowning
// and breathing
float aSpeechContextVolumeOffsets[5] = {-18.0f, -21.0f, -6.0f, 3.0f, -12.0f};

void CAEPedSpeechAudioEntity::StaticInitialise()
{
    int16 i;

    for (i = 0; i < 6; i++)
        s_PedSpeechSlots[i].Initialise();

    for (i = 0; i < 150; i++)
    {
        s_PhraseMemory[i][0] = -1;
        s_PhraseMemory[i][1] = -1;
    }

    s_NextSpeechSlot = 0;
    s_bAPlayerSpeaking = false;
    s_bForceAudible = false;
}

// sa-mp: pain sounds only, so no other context gets past the first test, and nothing here deals with the rest
int16 CAEPedSpeechAudioEntity::AddSayEvent(tAudioEvent AudioEvent, int16 GlobalSpeechContext, uint32 StartTimeDelay, float Probability, bool bForceAudible, bool bFrontEnd)
{
    int16 FreeSlot;
    int16 PedTypeSpecificSpeechContext;
    int16 SoundVariation;

    StartTimeDelay += tempTimeOffset;

    if (!IsGlobalContextPain(GlobalSpeechContext))
        return -1;

    if (!b_Initialised)
        return -1;

    if (TheCamera.m_WideScreenOn && m_PedType != PED_TYPE_GIRLFRIEND && m_PedType != PED_TYPE_PLAYER)
        return -1;

    if (GlobalSpeechContext == CONTEXT_GLOBAL_PAIN_CJ_DROWNING && CWeather::UnderWaterness < 0.5f)
        return -1;

    if (!CAEAudioUtility::ResolveProbability(Probability))
        return -1;

    if (AudioEvent != AUDIO_EVENT_SPEECH_PED)
        return -1;

    // only a high fall's scream can be cut short by another
    if (m_bPlayingSpeech)
    {
        if (s_PedSpeechSlots[m_PedSpeechSlotID].GetGlobalSpeechContext() != CONTEXT_GLOBAL_PAIN_CJ_HIGH_FALL)
            return -1;

        StopCurrentSpeech();
    }

    if (m_PedType == PED_TYPE_GIRLFRIEND || m_PedType == PED_TYPE_PLAYER || bForceAudible || bFrontEnd)
    {
        if (CStreaming::GetNumberModelsRequested() > 15 && CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
            return -1;
    }
    else
    {
        if (CStreaming::IsVeryBusy())
            return -1;
    }

    if (m_PedType == PED_TYPE_PLAYER)
    {
        if (s_bAPlayerSpeaking && !m_bPlayingSpeech && m_pGameEntity == FindPlayerPed(0))
            return -1;

        if (m_pGameEntity != FindPlayerPed(0))
            return -1;
    }

    CVector RelativePosition;
    RelativePosition = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    if (RelativePosition.MagnitudeSqr() > 1600.0f)
        return -1;

    if (m_PedType == PED_TYPE_PLAYER)
    {
        if (CTimer::GetTimeInMilliseconds() < GetNextPlayTime(GlobalSpeechContext))
            return -1;

        FreeSlot = 5;            // the player's own slot, after the peds' five
    }
    else
    {
        FreeSlot = CanWePlayGlobalSpeechContext(GlobalSpeechContext);
        if (FreeSlot < 0 || FreeSlot >= 5)
            return -1;
    }

    SoundVariation = GetSoundAndBankIDs(GlobalSpeechContext, &PedTypeSpecificSpeechContext);
    if (SoundVariation < 0)
        return -1;

    SetNextPlayTime(GlobalSpeechContext);

    m_fEventVolume = m_pAudioEventVolumes[AudioEvent];
    m_bFrontEnd = bFrontEnd;
    m_bForceAudible = bForceAudible;

    if (((CPed*)m_pGameEntity)->m_pMyVehicle && ((CPed*)m_pGameEntity)->m_nPedFlags.bInVehicle)
    {
        if (((CPed*)m_pGameEntity)->m_pMyVehicle == CAEVehicleAudioEntity::FindVehicleOfPlayer())
            m_bFrontEnd = true;
    }

    if (m_PedType == PED_TYPE_PLAYER)
        m_fEventVolume += AE_PLAYER_SPEECH_VOLUME;

    m_PedSpeechSlotID = FreeSlot;
    m_bPlayingSpeech = true;

    if (m_PedType == PED_TYPE_PLAYER)
        s_bAPlayerSpeaking = true;

    m_LastUsedGlobalSpeechContext = GlobalSpeechContext;

    m_fEventVolume += GetSpeechContextVolumeOffset(GlobalSpeechContext);

    LoadAndPlaySpeech(StartTimeDelay);

    return SoundVariation;
}

void CAEPedSpeechAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    CVector RelativePositionNoOrientation;
    CMatrix CameraMatrix;

    if (PlayTime == -1)
    {
        m_bPlayingSpeech = false;
        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = false;
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();

        m_pSound = NULL;
        m_SoundID = -1;
        m_BankID = -1;
        m_PedSpeechSlotID = -1;
        m_bForceAudible = false;

        if (((CPed*)m_pGameEntity)->GetPedIntelligence() && ((CPed*)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
            ((CTaskComplexFacial*)((CPed*)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())->StopAll();
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);

        if (((CPed*)m_pGameEntity)->m_nPedFlags.bRemoveHead && ((CPed*)m_pGameEntity)->m_nLimbRemoveIndex == PED_HEAD)
        {
            pSound->StopSound();
        }
        else if (!m_bFrontEnd && m_pGameEntity)
        {
            pSound->SetPosition(m_pGameEntity->GetPosition());
        }
    }
}

void CAEPedSpeechAudioEntity::Service()
{
    ZoneScopedN("CAEPedSpeechAudioEntity::Service");

    int16 i;
    bool bForceAudible = false;

    for (i = 0; i < 6; i++)
    {
        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_LOADING)
        {
            if (AEAudioHardware.IsSoundLoaded(s_PedSpeechSlots[i].GetBankID(), s_PedSpeechSlots[i].GetSoundID(), i + SND_BANK_SLOT_SPEECH1))
                s_PedSpeechSlots[i].SetInUse(SPEECH_SLOT_WAITING);
        }

        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_WAITING)
        {
            if (s_PedSpeechSlots[i].GetStartPlaybackTime() <= CTimer::GetTimeInMilliseconds())
            {
                if (s_PedSpeechSlots[i].GetAudioEntity())
                    s_PedSpeechSlots[i].GetAudioEntity()->PlayLoadedSound();
                else
                    s_PedSpeechSlots[i].SetInUse(SPEECH_SLOT_FREE);
            }
        }

        if (s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_PLAYING || s_PedSpeechSlots[i].GetInUse() == SPEECH_SLOT_REQUESTED)
        {
            if (s_PedSpeechSlots[i].GetForceAudible())
                bForceAudible = true;
        }
    }

    if (bForceAudible)
        s_bForceAudible = true;
    else
        s_bForceAudible = false;
}

int16 CAEPedSpeechAudioEntity::GetAudioPedType(char* pString)
{
    for (int i = 0; i < PED_TYPE_END; i++)
    {
        if (!strcmp(pString, aAudioPedTypeNames[i]))
            return i;
    }

    return -1;
}

void CAEPedSpeechAudioEntity::Initialise(CEntity* pPed)
{
    int32 iModel;
    int16 i;

    m_pGameEntity = pPed;
    m_pSound = NULL;
    m_fEventVolume = AE_VOLUME_SILENT;
    m_LastUsedGlobalSpeechContext = -1;
    m_bFemale = false;

    for (i = 0; i < NUM_PAIN_CONTEXTS; i++)
        m_NextTimeCanSayPain[i] = 0;

    m_bPlayingSpeech = false;
    m_bFrontEnd = false;
    m_bForceAudible = false;

    iModel = m_pGameEntity->GetModelIndex();
    if (iModel < 0)
        return;

    if (!GetVoiceAndTypeFromModel(iModel))
        return;

    if (!GetSexFromModel(iModel))
        return;

    b_Initialised = true;
}

void CAEPedSpeechAudioEntity::StopCurrentSpeech()
{
    if (!b_Initialised)
        return;

    if (!m_bPlayingSpeech)
        return;

    if (((CPed*)m_pGameEntity)->GetPedIntelligence() && ((CPed*)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
        ((CTaskComplexFacial*)((CPed*)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())->StopAll();

    switch (CAEPedSpeechAudioEntity::s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse())
    {
        case SPEECH_SLOT_PLAYING:
            if (m_pSound)
                m_pSound->StopSoundAndForget();
            m_pSound = NULL;
            break;
    }

    s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();

    m_bPlayingSpeech = false;
    if (m_PedType == PED_TYPE_PLAYER)
        s_bAPlayerSpeaking = false;
    m_PedSpeechSlotID = -1;
}

bool CAEPedSpeechAudioEntity::GetVoiceAndTypeForSpecialPed(uint32 HashKey)
{
    int16 i;

    for (i = 0; i < 45; i++)
    {
        if (CKeyGen::GetUppercaseKey(gSpecialPedVoiceNameLookup[i]) == HashKey)
            break;
    }

    if (i == 45)
        return false;

    int16 nVoice = gSpecialPedVoiceLookup[i][0];
    int16 nPedType = gSpecialPedVoiceLookup[i][1];
    bool bFemale = gSpecialPedVoiceLookup[i][2];

    if (nVoice == -1 || nPedType == -1)
        return false;

    m_PedType = nPedType;
    m_bFemale = bFemale;
    return true;
}

bool CAEPedSpeechAudioEntity::GetSexFromModel(int32 iModel)
{
    CPedModelInfo* pModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(iModel);

    if (pModelInfo->GetAudioPedType() < 0 || pModelInfo->GetAudioPedType() >= PED_TYPE_END)
        return false;

    if (pModelInfo->GetAudioPedType() == PED_TYPE_SPECIAL)
        return true;
    else
    {
        switch (pModelInfo->GetDefaultPedType())
        {
            case PEDTYPE_CIVFEMALE:
            case PEDTYPE_PROSTITUTE:
                m_bFemale = true;
                break;
            default:
                m_bFemale = false;
                break;
        }
    }

    return true;
}

int16 CAEPedSpeechAudioEntity::GetSpecificSpeechContext(int16 GlobalSpeechContext, int16 PedType)
{
    if (!IsGlobalContextPain(GlobalSpeechContext))
        return -1;

    if (PedType < 0 || PedType >= PED_TYPE_SPECIAL)
        return -1;

    return gPainContexts[GlobalSpeechContext - CONTEXT_GLOBAL_PAIN_COUGH].PainOfPedType[PedType];
}

bool CAEPedSpeechAudioEntity::IsGlobalContextPain(int16 GlobalSpeechContext)
{
    if (GlobalSpeechContext > CONTEXT_GLOBAL_PAIN_START && GlobalSpeechContext < CONTEXT_GLOBAL_PAIN_END)
        return true;

    return false;
}

void CAEPedSpeechAudioEntity::LoadAndPlaySpeech(uint32 StartTimeDelay)
{
    if (s_PedSpeechSlots[m_PedSpeechSlotID].GetInUse() == SPEECH_SLOT_FREE)
    {
        AEAudioHardware.LoadSound(m_BankID, m_SoundID, m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_LOADING);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetBankID(m_BankID);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetSoundID(m_SoundID);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetAudioEntity(this);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetStartPlaybackTime(CTimer::GetTimeInMilliseconds() + StartTimeDelay);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetGlobalSpeechContext(m_LastUsedGlobalSpeechContext);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetForceAudible(m_bForceAudible);
    }
}

uint32 CAEPedSpeechAudioEntity::GetNextPlayTime(int16 GlobalSpeechContext)
{
    return m_NextTimeCanSayPain[GlobalSpeechContext - CONTEXT_GLOBAL_PAIN_COUGH];
}

void CAEPedSpeechAudioEntity::SetNextPlayTime(int16 GlobalSpeechContext)
{
    const int16 i = GlobalSpeechContext - CONTEXT_GLOBAL_PAIN_COUGH;
    m_NextTimeCanSayPain[i] = CTimer::GetTimeInMilliseconds() + gPainContexts[i].TimeGap + CAEAudioUtility::GetRandomNumberInRange(1, 1000);
}

float CAEPedSpeechAudioEntity::GetSpeechContextVolumeOffset(int16 GlobalSpeechContext)
{
    float fRatio;

    switch (GlobalSpeechContext)
    {
        // CJ's strain is louder the fatter he is than muscular
        case CONTEXT_GLOBAL_PAIN_CJ_STRAIN:
            fRatio = CLAMP((CStats::GetStatValue(FAT) - CStats::GetStatValue(BODY_MUSCLE)) / 1000.0f, -1.0f, 1.0f);
            return aSpeechContextVolumeOffsets[0] + (PAIN_CJ_STRAIN_VOLUME_OFFSET_FAT - aSpeechContextVolumeOffsets[0]) * ((fRatio + 1.0) * 0.5);
        case CONTEXT_GLOBAL_PAIN_CJ_STRAIN_EXHALE:
            fRatio = CLAMP((CStats::GetStatValue(FAT) - CStats::GetStatValue(BODY_MUSCLE)) / 1000.0f, -1.0f, 1.0f);
            return aSpeechContextVolumeOffsets[1] + (PAIN_CJ_STRAIN_EXHALE_VOLUME_OFFSET_FAT - aSpeechContextVolumeOffsets[1]) * ((fRatio + 1.0) * 0.5);
        case CONTEXT_GLOBAL_PAIN_CJ_DROWNING:
            return aSpeechContextVolumeOffsets[3];
        default:
            return 0.0f;
    }
}

CAEPedSpeechAudioEntity::CAEPedSpeechAudioEntity()
{
    b_Initialised = false;
    m_PedType = PED_TYPE_GEN;
    m_bPlayingSpeech = false;
    m_pGameEntity = NULL;

    m_pSound = NULL;
    m_SoundID = -1;
    m_BankID = -1;
    m_PedSpeechSlotID = -1;
    m_fEventVolume = AE_VOLUME_SILENT;
    m_LastUsedGlobalSpeechContext = -1;
}

void CAEPedSpeechAudioEntity::Terminate()
{
    StopCurrentSpeech();

    m_pGameEntity = NULL;

    b_Initialised = false;
    m_PedType = -1;

    m_bPlayingSpeech = false;

    m_pSound = NULL;
    m_SoundID = -1;
    m_BankID = -1;
    m_PedSpeechSlotID = -1;
    m_fEventVolume = AE_VOLUME_SILENT;
}

bool CAEPedSpeechAudioEntity::GetVoiceAndTypeFromModel(int32 iModel)
{
    CPedModelInfo* pModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(iModel);

    m_PedType = pModelInfo->GetAudioPedType();
    if (m_PedType < 0 || m_PedType >= PED_TYPE_END)
        return false;

    if (m_PedType == PED_TYPE_SPECIAL)
        return GetVoiceAndTypeForSpecialPed(pModelInfo->GetHashKey());

    // pain needs no voice, so a model without one says it too
    return true;
}

int16 CAEPedSpeechAudioEntity::GetSoundAndBankIDs(int16 GlobalSpeechContext, int16* pSpecificSpeechContext)
{
    int16 FirstID, LastID;
    int16 RepeatedPhrase;
    int16 Try;
    int16 PedTypeSpecificSpeechContext;
    int16 PainVoice;

    PedTypeSpecificSpeechContext = GetSpecificSpeechContext(GlobalSpeechContext, m_PedType);
    if (PedTypeSpecificSpeechContext < 0)
        return -1;

    *pSpecificSpeechContext = PedTypeSpecificSpeechContext;

    if (m_PedType == PED_TYPE_PLAYER)
        PainVoice = VOICE_PAIN_CARL;
    else if (m_bFemale)
        PainVoice = VOICE_PAIN_FEMALE;
    else
        PainVoice = VOICE_PAIN_MALE;

    m_BankID = gPainVoiceToBankLookup[PainVoice];
    FirstID = gPainLookup[PedTypeSpecificSpeechContext][PainVoice][0];
    LastID = gPainLookup[PedTypeSpecificSpeechContext][PainVoice][1];
    if (FirstID == -1)
        return -1;

    int16 RandomSoundID[20][2];
    int16 nFirstTry = CAEAudioUtility::GetRandomNumberInRange(0, LastID - FirstID);
    int16 nMaxTries = MIN(LastID + 1 - FirstID, 20);
    int16 nOldestPhraseAge;
    int16 nOldestPhrase;

    // Try up to 20 variations, from a random one on, and take the first that isn't among the last 150 phrases said
    // (s_PhraseMemory, newest first); if every one tried is, take the one said longest ago.
    RepeatedPhrase = 0;
    Try = 0;
    while (Try < nMaxTries && RepeatedPhrase != 150)
    {
        m_SoundID = FirstID + (Try + nFirstTry) % (LastID + 1 - FirstID);
        RandomSoundID[Try][0] = m_SoundID;
        for (RepeatedPhrase = 0; RepeatedPhrase < 150; RepeatedPhrase++)
        {
            if (m_SoundID == s_PhraseMemory[RepeatedPhrase][0] && m_BankID == s_PhraseMemory[RepeatedPhrase][1])

            {
                RandomSoundID[Try][1] = RepeatedPhrase;
                break;
            }
        }
        Try++;
    }

    if (Try == nMaxTries && RepeatedPhrase != 150)
    {
        nOldestPhrase = RandomSoundID[0][0];
        nOldestPhraseAge = 0;
        for (int16 i = 0; i < nMaxTries; i++)
        {
            if (RandomSoundID[i][1] > nOldestPhraseAge)
            {
                nOldestPhrase = RandomSoundID[i][0];
                nOldestPhraseAge = RandomSoundID[i][1];
            }
        }
        m_SoundID = nOldestPhrase;
    }

    for (int16 i = 149; i > 0; i--)
    {
        s_PhraseMemory[i][0] = s_PhraseMemory[i - 1][0];
        s_PhraseMemory[i][1] = s_PhraseMemory[i - 1][1];
    }

    s_PhraseMemory[0][0] = m_SoundID;
    s_PhraseMemory[0][1] = m_BankID;

    return m_SoundID - FirstID;
}

void CAEPedSpeechAudioEntity::PlayLoadedSound()
{
    CVector vFront(0.0f, 1.0f, 0.0f);
    CVector Position;
    CAESound newSound;

    if (m_pGameEntity)
    {
        Position = m_pGameEntity->GetPosition();
    }
    else
    {
        return;
    }

    if (m_bFrontEnd)
    {
        newSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, vFront, AE_FORCE_AUDIBLE_SPEECH_VOLUME, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_UNDUCKABLE | SOUND_UNCOMPRESSABLE);
    }
    else
    {
        newSound.Initialise(m_PedSpeechSlotID + SND_BANK_SLOT_SPEECH1, m_SoundID, this, Position, m_fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
        if (CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
            newSound.SetRollOffFactor(AE_SPEECH_ROLL_OFF_IN_VEHICLE);
        else
            newSound.SetRollOffFactor(AE_SPEECH_ROLL_OFF_ON_FOOT);
    }

    if (m_bForceAudible)
        newSound.SetEmittedVolume(AE_FORCE_AUDIBLE_SPEECH_VOLUME);

    m_pSound = AESoundManager.RequestNewSound(&newSound);

    if (m_pSound)
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].SetSound(m_pSound);
        s_PedSpeechSlots[m_PedSpeechSlotID].SetInUse(SPEECH_SLOT_PLAYING);
    }
    else
    {
        s_PedSpeechSlots[m_PedSpeechSlotID].Initialise();
        m_bPlayingSpeech = false;
        if (m_PedType == PED_TYPE_PLAYER)
            s_bAPlayerSpeaking = false;
        m_PedSpeechSlotID = -1;
        return;
    }

    ((CTaskComplexFacial*)((CPed*)m_pGameEntity)->GetPedIntelligence()->GetTaskSecondaryFacialComplex())->SetRequest(CTaskSimpleFacial::FACIAL_TALKING, 2800, -1, 0);
}

int16 CAEPedSpeechAudioEntity::CanWePlayGlobalSpeechContext(int16 GlobalSpeechContext)
{
    int16 FreeSlot = -1;
    int16 i;

    for (i = 0; i < 5; i++)
    {
        FreeSlot = (s_NextSpeechSlot + i) % 5;
        if (s_PedSpeechSlots[FreeSlot].GetInUse() == SPEECH_SLOT_FREE)
            break;
    }

    if (i == 5)
        return -1;

    s_NextSpeechSlot = (FreeSlot + 1) % 5;

    if (CTimer::GetTimeInMilliseconds() < GetNextPlayTime(GlobalSpeechContext))
        return -1;

    return FreeSlot;
}
