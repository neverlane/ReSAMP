#include "AEPoliceScannerAudioEntity.h"

#include "../../Core/Timer.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/Zones.h"
#include "../AESoundManager.h"
#include "../AudioEngine.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"
#include "AEVehicleAudioEntity.h"

#include <tracy/Tracy.hpp>

static const int AE_PS_GAP_BETWEEN_SCANNER_DIALOGUE = 10000;
static const int AE_PS_WAIT_A_WEE_WHILE_GAP = 2000;
static const int AE_PS_CALL_IT_QUITS_GAP = 5000;
static const int16 AE_PS_OVERLAP = 40;
static const float AE_PS_VOL_FADE_STEP = 6.0f;
static const int AE_PS_GAP_AFTER_ON_CLICK_START = 300;
static const float AE_PS_NOISE_VOL = -6.0f;
static const float AE_PS_ON_FOOT_VOLUME = -8.0f;
float AE_PS_CLICK_VOL;

enum ePoliceScannerPlaybackState
{
    AE_PS_IDLE,
    AE_PS_INITIALISED,
    AE_PS_LOADING,
    AE_PS_LOADED,
    AE_PS_WAITING_TO_PLAY,
    AE_PS_WAITING_TO_PLAY_SPEECH,
    AE_PS_REQUESTED,
    AE_PS_PLAYING,
    AE_PS_FINISHED_PLAYING,
};

enum ePoliceScannerSlotState
{
    AE_PS_SLOT_EMPTY,
    AE_PS_SLOT_UNUSED,
    AE_PS_SLOT_LOADING,
    AE_PS_SLOT_LOADED,
    AE_PS_SLOT_REQUESTED,
    AE_PS_SLOT_PLAYING,
    AE_PS_SLOT_PLAYED,
};

enum ePoliceScannerCrimeSlots
{
    AE_PS_INSTRUCTION_SLOT,
    AE_PS_NUMBER_SLOT,
    AE_PS_DIRECTION_SLOT1,
    AE_PS_DIRECTION_SLOT2,
    AE_PS_AREA_SLOT,
};

uint32 CAEPoliceScannerAudioEntity::s_NextNewScannerDialogueTime;
int16 CAEPoliceScannerAudioEntity::s_nScannerPlaybackState;
CAEPoliceScannerAudioEntity* CAEPoliceScannerAudioEntity::s_pPSControlling;
tScannerSlot CAEPoliceScannerAudioEntity::s_ScannerSlotFirst[5];
tScannerSlot CAEPoliceScannerAudioEntity::s_ScannerSlotSecond[5];
int16 CAEPoliceScannerAudioEntity::s_SlotState[5];
tScannerSlot* CAEPoliceScannerAudioEntity::s_pCurrentSlots;
uint32 CAEPoliceScannerAudioEntity::s_nPlaybackStartTime;
uint32 CAEPoliceScannerAudioEntity::s_nAbortPlaybackTime;
int16 CAEPoliceScannerAudioEntity::s_nSectionPlaying;
CAESound* CAEPoliceScannerAudioEntity::s_pSound;
bool CAEPoliceScannerAudioEntity::s_bStoppingScanner;
float CAEPoliceScannerAudioEntity::s_fVolumeOffset;

void CAEPoliceScannerAudioEntity::StaticInitialise()
{
    s_NextNewScannerDialogueTime = 0;
    s_nScannerPlaybackState = 0;
    s_pPSControlling = NULL;
    s_pCurrentSlots = NULL;
    s_fVolumeOffset = 0.0f;
}

CAEPoliceScannerAudioEntity::~CAEPoliceScannerAudioEntity()
{
    if (s_pPSControlling == this)
        StopScanner(true);
}

void CAEPoliceScannerAudioEntity::Reset()
{
    StopScanner(true);
    FinishedPlayingScannerDialogue();
}

void CAEPoliceScannerAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    if (PlayTime == -1)
    {
        s_pSound = NULL;

        if (s_bStoppingScanner)
            StopScanner(true);
        else
            PlayLoadedDialogue();
    }
    else if (s_bStoppingScanner)
        pSound->SetEmittedVolume(pSound->GetEmittedVolume() - AE_PS_VOL_FADE_STEP * CTimer::GetTimeStepRatio30());
    else if (pSound->GetLength() > 0 && PlayTime > pSound->GetLength() - AE_PS_OVERLAP && pSound->GetBankSlotID() != SND_BANK_SLOT_SCANNER_AREA)
    {
        pSound->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, false);
        s_pSound = NULL;
        PlayLoadedDialogue();
    }
}

void CAEPoliceScannerAudioEntity::Service()
{
    ZoneScopedN("CAEPoliceScannerAudioEntity::Service");

    if (TheCamera.m_WideScreenOn)
        StopScanner(false);

    switch (s_nScannerPlaybackState)
    {
        case AE_PS_IDLE:
        case AE_PS_INITIALISED:
        case AE_PS_LOADED:
        case AE_PS_REQUESTED:
        case AE_PS_PLAYING:
            return;
        case AE_PS_LOADING:
            if (CTimer::GetTimeInMilliseconds() > s_nAbortPlaybackTime || s_bStoppingScanner)
                FinishedPlayingScannerDialogue();
            else
                LoadSlots();
            break;
        case AE_PS_WAITING_TO_PLAY:
            if (s_bStoppingScanner)
            {
                FinishedPlayingScannerDialogue();
                break;
            }
            if (CTimer::GetTimeInMilliseconds() >= s_nPlaybackStartTime)
            {
                if (CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
                    s_fVolumeOffset = 0.0f;
                else
                    s_fVolumeOffset = AE_PS_ON_FOOT_VOLUME;
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_CLICK, s_fVolumeOffset + AE_PS_CLICK_VOL, 1.0f);
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_START, s_fVolumeOffset + AE_PS_NOISE_VOL, 1.0f);
                s_nPlaybackStartTime = CTimer::GetTimeInMilliseconds() + AE_PS_GAP_AFTER_ON_CLICK_START;
                s_nScannerPlaybackState = AE_PS_WAITING_TO_PLAY_SPEECH;
            }
            break;
        case AE_PS_WAITING_TO_PLAY_SPEECH:
            if (s_bStoppingScanner)
            {
                FinishedPlayingScannerDialogue();
                break;
            }
            if (CTimer::GetTimeInMilliseconds() >= s_nPlaybackStartTime)
            {
                if (s_pPSControlling)
                {
                    s_nScannerPlaybackState = AE_PS_PLAYING;
                    s_pPSControlling->PlayLoadedDialogue();
                }
            }
            break;
    }
}

void CAEPoliceScannerAudioEntity::PlayPoliceScannerDialogue(tScannerSlot* pCrimeSlots, tScannerSlot* pLastSeenSlots)
{
    if (CanWePlayNewScannerDialogue())
    {
        PopulateScannerDialogueLists(pCrimeSlots, pLastSeenSlots);
        s_pPSControlling = this;
        s_nSectionPlaying = 0;
        s_pCurrentSlots = s_ScannerSlotFirst;
        PrepSlots();
        s_nScannerPlaybackState = AE_PS_LOADING;
        s_nPlaybackStartTime = CTimer::GetTimeInMilliseconds() + AE_PS_WAIT_A_WEE_WHILE_GAP;
        s_nAbortPlaybackTime = CTimer::GetTimeInMilliseconds() + AE_PS_CALL_IT_QUITS_GAP;
    }
}

void CAEPoliceScannerAudioEntity::PopulateScannerDialogueLists(tScannerSlot* pScannerSlotFirst, tScannerSlot* pScannerSlotSecond)
{
    int16 i;
    if (s_nScannerPlaybackState == AE_PS_IDLE)
    {
        for (i = 0; i < 5; i++)
        {
            s_ScannerSlotFirst[i] = pScannerSlotFirst[i];
            s_ScannerSlotSecond[i] = pScannerSlotSecond[i];
        }
    }
}

void CAEPoliceScannerAudioEntity::PrepSlots()
{
    int16 i;
    if (s_pCurrentSlots)
    {
        for (i = 0; i < 5; i++)
        {
            if (s_pCurrentSlots[i].BankID < 0 || s_pCurrentSlots[i].SoundID < 0)
                s_SlotState[i] = AE_PS_SLOT_UNUSED;
            else
                s_SlotState[i] = AE_PS_SLOT_EMPTY;
        }
    }
}

bool CAEPoliceScannerAudioEntity::CanWePlayNewScannerDialogue()
{
    if (s_nScannerPlaybackState != AE_PS_IDLE)
        return false;

    if (CTimer::GetTimeInMilliseconds() < s_NextNewScannerDialogueTime)
        return false;

    if (TheCamera.m_WideScreenOn)
        return false;

    return true;
}

void CAEPoliceScannerAudioEntity::PlayLoadedDialogue()
{
    int16 i;
    CAESound newSound;
    CVector vFront(0.0f, 1.0f, 0.0f);

    for (i = 0; i < 5; i++)
    {
        if (s_SlotState[i] == AE_PS_SLOT_PLAYING)
            break;
    }

    if (i == 5)
        i = 0;

    for (; i < 5; i++)
    {
        if (s_SlotState[i] == AE_PS_SLOT_LOADED)
            break;
    }

    if (i < 5)
    {
        float fEventVolume = s_fVolumeOffset + m_pAudioEventVolumes[AUDIO_EVENT_CRIME_COMMITTED];

        newSound.Initialise(i + SND_BANK_SLOT_SCANNER_INSTRUCTION, s_pCurrentSlots[i].SoundID, this, vFront, fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_UNDUCKABLE);
        newSound.SetAudioEvent(AUDIO_EVENT_CRIME_COMMITTED);
        newSound.SetClientVariable(i);

        s_pSound = AESoundManager.RequestNewSound(&newSound);
        if (s_pSound)
        {
            s_SlotState[i] = AE_PS_SLOT_PLAYING;
            s_nScannerPlaybackState = AE_PS_PLAYING;
        }
        // no free sound, nothing would ever call back
        else
            FinishedPlayingScannerDialogue();
    }
    else
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_CLICK, s_fVolumeOffset + AE_PS_CLICK_VOL, 1.0f);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_STOP, 0.0f, 1.0f);

        if (s_nSectionPlaying == 0)
        {
            s_pCurrentSlots = s_ScannerSlotSecond;
            s_nSectionPlaying = 1;
            PrepSlots();
            s_nPlaybackStartTime = 0;
            s_nAbortPlaybackTime = AE_PS_CALL_IT_QUITS_GAP + CTimer::GetTimeInMilliseconds();
            s_nScannerPlaybackState = AE_PS_LOADING;
        }
        else
            FinishedPlayingScannerDialogue();
    }
}

void CAEPoliceScannerAudioEntity::FinishedPlayingScannerDialogue()
{
    int16 i;

    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_STOP, 0.0f, 1.0f);

    s_NextNewScannerDialogueTime = CTimer::GetTimeInMilliseconds() + AE_PS_GAP_BETWEEN_SCANNER_DIALOGUE;
    s_nScannerPlaybackState = AE_PS_IDLE;
    s_pPSControlling = NULL;
    s_pCurrentSlots = NULL;
    s_bStoppingScanner = false;
    s_fVolumeOffset = 0.0f;

    for (i = 0; i < 5; i++)
    {
        s_ScannerSlotFirst[i].BankID = s_ScannerSlotFirst[i].SoundID = -1;
        s_ScannerSlotSecond[i].BankID = s_ScannerSlotSecond[i].SoundID = -1;
        s_SlotState[i] = AE_PS_SLOT_UNUSED;
    }
}

void CAEPoliceScannerAudioEntity::LoadSlots()
{
    int16 i;
    bool bAllLoaded = true;

    if (!s_pCurrentSlots)
        return;

    for (i = 0; i < 5; i++)
    {
        switch (s_SlotState[i])
        {
            case AE_PS_SLOT_EMPTY:
                if (s_pCurrentSlots[i].BankID >= 0 && s_pCurrentSlots[i].SoundID >= 0)
                {
                    if (!CStreaming::IsVeryBusy())
                    {
                        AEAudioHardware.LoadSound(s_pCurrentSlots[i].BankID, s_pCurrentSlots[i].SoundID, i + SND_BANK_SLOT_SCANNER_INSTRUCTION);
                        s_SlotState[i] = AE_PS_SLOT_LOADING;
                    }
                    bAllLoaded = false;
                }
                else
                    s_SlotState[i] = AE_PS_SLOT_UNUSED;
                break;
            case AE_PS_SLOT_LOADING:
                if (AEAudioHardware.IsSoundLoaded(s_pCurrentSlots[i].BankID, s_pCurrentSlots[i].SoundID, i + SND_BANK_SLOT_SCANNER_INSTRUCTION))
                    s_SlotState[i] = AE_PS_SLOT_LOADED;
                else
                    bAllLoaded = false;
                break;
        }
    }

    if (bAllLoaded)
        s_nScannerPlaybackState = AE_PS_WAITING_TO_PLAY;
}

void CAEPoliceScannerAudioEntity::StopScanner(bool bInstantStop)
{
    if (s_nScannerPlaybackState != AE_PS_IDLE)
    {
        s_bStoppingScanner = true;

        if (bInstantStop)
        {
            if (s_pSound)
            {
                s_pSound->StopSoundAndForget();
                s_pSound = NULL;
            }

            FinishedPlayingScannerDialogue();
        }
    }
}

// the opening line of a report (SCRIPT_SCANNER_INSTRUCTIONS), one picked at random
static short gnCrimeInstructions[3] = {SND_SCRIPT_SCANNER_INSTRUCTIONS_HEAD_TO_A_10, SND_SCRIPT_SCANNER_INSTRUCTIONS_RESPOND_TO_A_10,
                                       SND_SCRIPT_SCANNER_INSTRUCTIONS_WEVE_GOT_A_10_};
// each crime's sound in SND_BANK_SCRIPT_SCANNER_NUMBERS (the police code), by eCrimeType
static short gnCrimeNumberLookup[23] = {
    -1, -1, 0, 7, 5, 8, 2, 1, 1, 1, 0, 8, 10, 3, 8, 3, 10, 4, 5, 8, 9, 6, 6,
};
// the zones the scanner can name, by their text label; per zone, its sound in SND_BANK_SCRIPT_SCANNER_AREAS (-1: none)
// and whether a direction (north, east...) is said with it
static char gszCrimeAreaNameLookup[194][8] = {
    "ALDEA",  "ANGPI",  "ARCO",   "CUNTC",  "BACKO", "BATTP", "SUNNN",  "SUNMA",  "BYTUN", "BEACO",  "BFLD",   "BFC",     "BINT",   "BLUAC",  "BLUEB",  "BONE",   "CALI",
    "CALT",   "CALT",   "CITYS",  "LOT",    "COM",   "CONF",  "CRANB",  "DILLI",  "DOH",   "SFDWT",  "LDT",    "ELS",     "EBE",    "EASB",   "SFAIR",  "EBAY",   "ETUNN",
    "ELCA",   "ELCO",   "ELQUE",  "ESPE",   "ESPN",  "HAUL",  "FALLO",  "FERN",   "FINA",  "FISH",   "FLINTC", "FLINTI",  "FLINTR", "FLINW",  "CARSO",  "SILLY",  "FRED",
    "GAN",    "GANTB",  "GARC",   "GARV",   "GLN",   "GGC",   "PALMS",  "HBARNS", "HANKY", "HGP",    "HASH",   "TOPFA",   "QUARY",  "IWD",    "JTE",    "JTN",    "JTS",
    "JTW",    "JUNIHI", "JUNIHO", "KACC",   "KINC",  "THEA",  "BARRA",  "BRUJA",  "PAYAS", "LDM",    "LEAFY",  "PROBE",   "LDS",    "LINDEN", "LMEX",   "CHC",    "LFL",
    "LSINL",  "LAIR",   "???",    "VAIR",   "LVA",   "MAR",   "MKT",    "MARKST", "MART",  "HILLP",  "MONT",   "MONINT",  "MTCHI",  "MUL",    "MULINT", "NROCK",  "LDOC",
    "OCEAF",  "OCTAN",  "OVS",    "OPEN",   "BAYV",  "PALO",  "PARA",   "PILG",   "PINT",  "PLS",    "PRP",    "????",    "RIE",    "RED",    "REDE",   "REDW",   "TOM",
    "RIH",    "ROCE",   "RSE",    "RSW",    "ROD",   "ROY",   "SASO",   "SANB",   "CIVI",  "SMB",    "CREEK",  "SHERR",   "SRY",    "SPIN",   "STAR",   "SUN",    "SUN",
    "BIGE",   "CAM",    "RING",   "ISLE",   "FARM",  "DRAG",  "HIGH",   "MAKO",   "PANOP", "PINK",   "PIRA",   "DAM",     "VISA",   "ROBAD",  "UNITY",  "VALLE",  "BLUF",
    "MEAD",   "VERO",   "VIN",    "WHET",   "WWE",   "LIND",  "YBELL",  "YELLOW", "VE",    "LA",     "SF",     "SAN_AND", "JEF",    "PER1",   "YBELL1", "YBELL2", "STRIP",
    "WESTP",  "CUNTC1", "CUNTC2", "CUNTC3", "KINC1", "KINC2", "GARV1",  "GARV2",  "MONT1", "MTCHI1", "MTCHI2", "MTCHI3",  "MTCHI4", "SHACA",  "REST",   "SANB2",  "SFBAG1",
    "SFBAG2", "SFBAG3", "LVBAG",  "LBAG1",  "LBAG2", "LBAG3", "CONST1",
};
static short gnCrimeAreaSoundLookup[194] = {
    0,   1,   2,   3,   4,   5,   6,   7,   8,   9,   10,  11,  12,  13,  14,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,  32,
    33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,  65,
    66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  79,  80,  81,  82,  83,  84,  85,  87,  88,  89,  90,  91,  92,  93,  94,  95,  96,  97,  98,  99,  100,
    101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 129, 130, 131, 132, 133, 134,
    135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 78,  86,  128, -1,
    -1,  86,  162, 162, 78,  -1,  3,   3,   3,   72,  72,  54,  54,  97,  99,  99,  99,  99,  -1,  -1,  129, 31,  31,  31,  90,  88,  88,  88,  78,
};
static bool gbCrimeAreaWithDirectionsLookup[194] = {
    1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 0, 0, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 0, 1, 0, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1,
    1, 1, 1, 1, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
// per vehicle audio type for names (AE_VAT_*), its sound in SND_BANK_SCRIPT_SCANNER_VEHICLES (-1: none)
static short gnPlayerVehicleTypeLookup[AE_VAT_END] = {
    34, 0, 47, 44, 49, -1, 56, 17, 20, 30, 31, 57, 2, 25, 52, 36, 27, 7, 39, 6, 11, 51, 14, 24, 56, 32, 55, 22, 37, 33, 40, 15, 8, 18, 53, 12, 23, 29, 38, 54, 26, 5, 43, 41, 10, 1,
};
static bool gbColouredVehicleTypeLookup[AE_VAT_END] = {
    1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 1, 1,
};
// per car colour, its sound in SND_BANK_SCRIPT_SCANNER_COLOURS (SND_SCRIPT_SCANNER_COLOURS_*; -1: none)
static short gnPlayerVehicleColourLookup[127] = {
    0,  14, 1,  12, 1,  6,  -1, 1,  1, 10, 1,  9, 1, 9,  10, 9,  8,  12, 12, 10, 1, 12, 12, 9, 9, 6,  9,  9,  1, 9,  6,  12, 1,  9, 10, 9,  6, 8,  10, 1,  6,  6, 12,
    12, 12, 12, 10, 8,  10, 9,  9,  8, 8,  1,  1, 6, 1,  10, 12, 1,  10, 10, 12, 9, 9,  10, 6, 1, 10, 10, 12, 1, 9,  10, 12, 6,  9, 10, 12, 1, 12, 10, 12, 8,  6, 12,
    10, 1,  12, 10, 13, 1,  9,  10, 1, 1,  13, 1, 1, 10, 1,  6,  10, 1,  10, 9,  1, 10, 10, 9, 6, 9,  1,  6,  8, 12, 1,  12, 10, 6, 10, 12, 9, 6,  12, 1,  11,
};

// the original AddAudioEvent with the suspect's description passed in, as sa-mp's crime report patches it: no wanted
// lookup of the player, a vehicle model and colour of the caller's choice, otherwise always on foot
void CAEPoliceScannerAudioEntity::ReportCrime(int CrimeType, const CVector& vPosition, int16 VehicleModel, int16 VehicleColour)
{
    bool bNorthOrSouthUsed = false;
    int i, PlayerVehicleType;
    float fNorthSouthSize, fEastWestSize, fNorthSouthSegmentSize, fCentreY, fEastWestSegmentSize, fCentreX;
    CZone* pZone;

    tScannerSlot CrimeSlots[5] = {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}};
    tScannerSlot LastSeenSlots[5] = {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}};

    if (CrimeType <= AE_PS_CRIME_POSSESSION_GUN || CrimeType >= AE_PS_MAX_CRIMES)
        return;

    CrimeSlots[AE_PS_INSTRUCTION_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
    CrimeSlots[AE_PS_INSTRUCTION_SLOT].SoundID = gnCrimeInstructions[CAEAudioUtility::GetRandomNumberInRange(0, 2)];
    CrimeSlots[AE_PS_NUMBER_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_NUMBERS;
    CrimeSlots[AE_PS_NUMBER_SLOT].SoundID = gnCrimeNumberLookup[CrimeType];

    pZone = CTheZones::FindSmallestZoneForPosition(&vPosition, true);
    if (!pZone)
        return;

    for (i = 0; i < 194; i++)
    {
        if (pZone->TextLabel == *(uint64*)gszCrimeAreaNameLookup[i] && gnCrimeAreaSoundLookup[i] >= 0)
        {
            if (gbCrimeAreaWithDirectionsLookup[i])
            {
                fEastWestSize = pZone->x2 - pZone->x1;
                fNorthSouthSize = pZone->y2 - pZone->y1;
                fCentreX = pZone->x1 + fEastWestSize * 0.5f;
                fCentreY = pZone->y1 + fNorthSouthSize * 0.5f;
                fEastWestSegmentSize = fEastWestSize * 0.25f;
                fNorthSouthSegmentSize = fNorthSouthSize * 0.25f;

                if (vPosition.y > fCentreY + fNorthSouthSegmentSize)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT1].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT1].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_NORTH;
                    bNorthOrSouthUsed = true;
                }
                else if (vPosition.y < fCentreY - fNorthSouthSegmentSize)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT1].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT1].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_SOUTH;
                    bNorthOrSouthUsed = true;
                }

                if (vPosition.x > fCentreX + fEastWestSegmentSize)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_EAST;
                }
                else if (vPosition.x < fCentreX - fEastWestSegmentSize)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_WEST;
                }
                else if (!bNorthOrSouthUsed)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_CENTRAL;
                }
            }

            CrimeSlots[AE_PS_AREA_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_AREAS;
            CrimeSlots[AE_PS_AREA_SLOT].SoundID = gnCrimeAreaSoundLookup[i];

            if (VehicleModel >= 400 && VehicleModel < 612)
            {
                PlayerVehicleType = CAEVehicleAudioEntity::GetVehicleAudioSettings(VehicleModel).VehicleAudioTypeForName;

                if (PlayerVehicleType >= 0 && PlayerVehicleType < AE_VAT_END && gnPlayerVehicleTypeLookup[PlayerVehicleType] >= 0)
                {
                    LastSeenSlots[0].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
                    LastSeenSlots[0].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_SUSPECT_LAST_SEEN;
                    LastSeenSlots[1].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;

                    if (PlayerVehicleType == AE_VAT_MOPED || PlayerVehicleType == AE_VAT_BIKE || PlayerVehicleType == AE_VAT_QUADBIKE || PlayerVehicleType == AE_VAT_MOWER ||
                        PlayerVehicleType == AE_VAT_BICYCLE || PlayerVehicleType == AE_VAT_TRACTOR)
                        LastSeenSlots[1].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_ON_A;
                    else
                        LastSeenSlots[1].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_IN_A_;

                    if (gbColouredVehicleTypeLookup[PlayerVehicleType] && VehicleColour >= 0 && VehicleColour < 127 && gnPlayerVehicleColourLookup[VehicleColour] >= 0)
                    {
                        LastSeenSlots[3].BankID = SND_BANK_SCRIPT_SCANNER_COLOURS;
                        LastSeenSlots[3].SoundID = gnPlayerVehicleColourLookup[VehicleColour];
                    }

                    LastSeenSlots[4].BankID = SND_BANK_SCRIPT_SCANNER_VEHICLES;
                    LastSeenSlots[4].SoundID = gnPlayerVehicleTypeLookup[PlayerVehicleType];
                }
            }
            else
            {
                LastSeenSlots[0].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
                LastSeenSlots[0].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_SUSPECT_LAST_SEEN;
                LastSeenSlots[4].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
                LastSeenSlots[4].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_ON_FOOT;
            }

            PlayPoliceScannerDialogue(CrimeSlots, LastSeenSlots);
            break;
        }
    }
}
