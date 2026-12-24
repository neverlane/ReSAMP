#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"

class CAESound;
class CEntity;
class CPed;

enum
{
    SPEECH_SLOT_FREE,
    SPEECH_SLOT_LOADING,
    SPEECH_SLOT_WAITING,
    SPEECH_SLOT_REQUESTED,
    SPEECH_SLOT_PLAYING,
};

class CAEPedSpeechAudioEntity;

// the speech ped types (CAEPedSpeechAudioEntity::m_PedType, indexing aAudioPedTypeNames)
enum
{
    PED_TYPE_GEN,
    PED_TYPE_EMG,
    PED_TYPE_PLAYER,
    PED_TYPE_GANG,
    PED_TYPE_GIRLFRIEND,
    PED_TYPE_SPECIAL,
    PED_TYPE_END,
};

// CONTEXT_GLOBAL_PAIN_COUGH to the last before CONTEXT_GLOBAL_PAIN_END
#define NUM_PAIN_CONTEXTS 19

class CAEPedSpeechSlot
{
    int16 m_InUse;
    CAEPedSpeechAudioEntity* m_pAudioEntity;
    CAESound* m_pSound;
    int16 m_SoundID;
    int16 m_BankID;
    uint32 m_StartPlaybackTime;
    int16 m_GlobalSpeechContext;
    bool m_bForceAudible;

public:
    CAEPedSpeechSlot() {}
    ~CAEPedSpeechSlot() {}
    void Initialise()
    {
        m_InUse = SPEECH_SLOT_FREE;
        m_pAudioEntity = NULL;
        m_pSound = NULL;
        m_SoundID = -1;
        m_BankID = -1;
        m_StartPlaybackTime = 0;
        m_GlobalSpeechContext = -1;
        m_bForceAudible = false;
    }
    int16 GetInUse()
    {
        return m_InUse;
    }
    void SetInUse(int16 iu)
    {
        m_InUse = iu;
    }
    CAEPedSpeechAudioEntity* GetAudioEntity()
    {
        return m_pAudioEntity;
    }
    void SetAudioEntity(CAEPedSpeechAudioEntity* ae)
    {
        m_pAudioEntity = ae;
    }
    void SetSound(CAESound* s)
    {
        m_pSound = s;
    }
    int16 GetSoundID()
    {
        return m_SoundID;
    }
    void SetSoundID(int16 sid)
    {
        m_SoundID = sid;
    }
    int16 GetBankID()
    {
        return m_BankID;
    }
    void SetBankID(int16 bid)
    {
        m_BankID = bid;
    }
    uint32 GetStartPlaybackTime()
    {
        return m_StartPlaybackTime;
    }
    void SetStartPlaybackTime(uint32 spt)
    {
        m_StartPlaybackTime = spt;
    }
    int16 GetGlobalSpeechContext()
    {
        return m_GlobalSpeechContext;
    }
    void SetGlobalSpeechContext(int16 sc)
    {
        m_GlobalSpeechContext = sc;
    }
    bool GetForceAudible()
    {
        return m_bForceAudible;
    }
    void SetForceAudible(bool fa)
    {
        m_bForceAudible = fa;
    }
};

// sa-mp: says pain sounds only
class CAEPedSpeechAudioEntity : public CAEAudioEntity
{
public:
    static bool s_bForceAudible;
    static int16 s_PhraseMemory[150][2];
    static CAEPedSpeechSlot s_PedSpeechSlots[6];
    static int16 s_NextSpeechSlot;
    static bool s_bAPlayerSpeaking;
    bool b_Initialised;
    int16 m_PedType;
    int16 m_bFemale;
    bool m_bPlayingSpeech;
    bool m_bFrontEnd;
    bool m_bForceAudible;
    CAESound* m_pSound;
    int16 m_SoundID;
    int16 m_BankID;
    int16 m_PedSpeechSlotID;
    float m_fEventVolume;
    int16 m_LastUsedGlobalSpeechContext;
    uint32 m_NextTimeCanSayPain[NUM_PAIN_CONTEXTS];
    CAEPedSpeechAudioEntity();
    ~CAEPedSpeechAudioEntity() {}
    int16 AddSayEvent(tAudioEvent AudioEvent, int16 GlobalSpeechContext, uint32 StartTimeDelay, float Probability, bool bForceAudible, bool bFrontEnd);
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    static void StaticInitialise();
    static void Service();
    static int16 GetAudioPedType(char* pString);
    void Initialise(CEntity* pPed);
    void Terminate();
    void PlayLoadedSound();
    void StopCurrentSpeech();
    bool GetVoiceAndTypeFromModel(int32 iModel);
    bool GetVoiceAndTypeForSpecialPed(uint32 HashKey);
    bool GetSexFromModel(int32 iModel);
    void LoadAndPlaySpeech(uint32 StartTimeDelay);
    int16 GetSoundAndBankIDs(int16 GlobalSpeechContext, int16* pSpecificSpeechContext);
    int16 GetSpecificSpeechContext(int16 GlobalSpeechContext, int16 m_PedType);
    bool IsGlobalContextPain(int16 GlobalSpeechContext);
    int16 CanWePlayGlobalSpeechContext(int16 GlobalSpeechContext);
    uint32 GetNextPlayTime(int16 GlobalSpeechContext);
    void SetNextPlayTime(int16 GlobalSpeechContext);
    float GetSpeechContextVolumeOffset(int16 GlobalSpeechContext);
};
