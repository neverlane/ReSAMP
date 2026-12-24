// the voices' tables, from the original's data. Only AEPedSpeechAudioEntity.cpp includes it.

static const char gSpecialPedVoiceNameLookup[45][20] = {
    // clang-format off
    "GANGRL1",
    "GANGRL2",
    "GANGRL3",
    "MECGRL1",
    "MECGRL2",
    "MECGRL3",
    "GUNGRL1",
    "GUNGRL2",
    "GUNGRL3",
    "COPGRL1",
    "COPGRL2",
    "COPGRL3",
    "NURGRL1",
    "NURGRL2",
    "NURGRL3",
    "CROGRL1",
    "CROGRL2",
    "CROGRL3",
    "maddogg",
    "janitor",
    "paul",
    "macca",
    "claude",
    "pulaski",
    "sindaco",
    "smoke",
    "ogloc",
    "ryder",
    "ryder2",
    "cesar",
    "truth",
    "tbone",
    "tenpen",
    "smokev",
    "rose",
    "hern",
    "dwayne",
    "jethro",
    "sweet",
    "cat",
    "bb",
    "bbthin",
    "jizzy",
    "torino",
    "wuzimu",
    // clang-format on
};

static const int16 gSpecialPedVoiceLookup[45][3] = {
    // clang-format off
    5, 4, 1,
    5, 4, 1,
    5, 4, 1,
    8, 4, 1,
    8, 4, 1,
    8, 4, 1,
    6, 4, 1,
    6, 4, 1,
    6, 4, 1,
    0, 4, 1,
    0, 4, 1,
    0, 4, 1,
    7, 4, 1,
    7, 4, 1,
    7, 4, 1,
    9, 4, 1,
    9, 4, 1,
    9, 4, 1,
    -1, -1, 0,
    -1, -1, 0,
    -1, -1, 0,
    23, 3, 0,
    -1, -1, 0,
    32, 1, 0,
    -1, -1, 0,
    32, 3, 0,
    25, 3, 0,
    26, 3, 0,
    26, 3, 0,
    6, 3, 0,
    40, 3, 0,
    38, 3, 0,
    -1, -1, 0,
    32, 3, 0,
    -1, -1, 0,
    -1, -1, 0,
    11, 3, 0,
    -1, -1, 0,
    37, 3, 0,
    4, 4, 1,
    5, 3, 0,
    5, 3, 0,
    17, 3, 0,
    39, 3, 0,
    51, 3, 0,
    // clang-format on
};

// the pain contexts' rows of gPainLookup by the ped's audio type (PED_TYPE_SPECIAL's peds take another's), and the ms before
// the next one
struct tPainContext
{
    int16 PainOfPedType[PED_TYPE_SPECIAL];
    int16 TimeGap;
};

static const tPainContext gPainContexts[NUM_PAIN_CONTEXTS] = {
    // clang-format off
    {{15, 15, 1, 15, 15}, 3000}, // CONTEXT_GLOBAL_PAIN_COUGH
    {{-1, -1, -1, -1, -1}, 7000}, // CONTEXT_GLOBAL_PAIN_DEATH_DROWN
    {{16, 16, 2, 16, 16}, 2000}, // CONTEXT_GLOBAL_PAIN_DEATH_HIGH
    {{17, 17, 2, 17, 17}, 2000}, // CONTEXT_GLOBAL_PAIN_DEATH_LOW
    {{18, 18, 7, 18, 18}, 2000}, // CONTEXT_GLOBAL_PAIN_HIGH
    {{18, 18, 8, 18, 18}, 2000}, // CONTEXT_GLOBAL_PAIN_LOW
    {{19, 19, 6, 19, 19}, 100}, // CONTEXT_GLOBAL_PAIN_ON_FIRE
    {{20, 20, -1, 20, 20}, 8000}, // CONTEXT_GLOBAL_PAIN_PANIC
    {{21, 21, -1, 21, 21}, 2000}, // CONTEXT_GLOBAL_PAIN_SPRAYED
    {{-1, -1, 0, -1, -1}, 3000}, // CONTEXT_GLOBAL_PAIN_CJ_BOXING
    {{-1, -1, 4, -1, -1}, 7000}, // CONTEXT_GLOBAL_PAIN_CJ_GRUNT
    {{-1, -1, 9, -1, -1}, 1000}, // CONTEXT_GLOBAL_PAIN_CJ_PANT_IN
    {{-1, -1, 10, -1, -1}, 1000}, // CONTEXT_GLOBAL_PAIN_CJ_PANT_OUT
    {{-1, -1, 11, -1, -1}, 3000}, // CONTEXT_GLOBAL_PAIN_CJ_PUKE
    {{-1, -1, 12, -1, -1}, 3000}, // CONTEXT_GLOBAL_PAIN_CJ_STRAIN
    {{-1, -1, 13, -1, -1}, 3000}, // CONTEXT_GLOBAL_PAIN_CJ_STRAIN_EXHALE
    {{-1, -1, 14, -1, -1}, 10000}, // CONTEXT_GLOBAL_PAIN_CJ_SWIM_GASP
    {{-1, -1, 3, -1, -1}, 2000}, // CONTEXT_GLOBAL_PAIN_CJ_DROWNING
    {{-1, -1, 5, -1, -1}, 3000}, // CONTEXT_GLOBAL_PAIN_CJ_HIGH_FALL
    // clang-format on
};

enum PainVoices
{
    VOICE_PAIN_CARL,
    VOICE_PAIN_FEMALE,
    VOICE_PAIN_MALE,
    VOICE_PAIN_END,
};

static const short gPainVoiceToBankLookup[3] = {
    144,
    145,
    146,
};

static const short gPainLookup[22][3][2] = {
    0,   13,  -1, -1, -1, -1, 14,  24,  -1, -1, -1,  -1, 25,  33,  -1, -1,  -1,  -1, 34,  39,  -1, -1,  -1,  -1,  40,  63, -1, -1,  -1,  -1,  64,  78, -1,
    -1,  -1,  -1, 79, 86, -1, -1,  -1,  -1, 87, 100, -1, -1,  -1,  -1, 101, 121, -1, -1,  -1,  -1, 122, 127, -1,  -1,  -1, -1, 128, 133, -1,  -1,  -1, -1,
    134, 143, -1, -1, -1, -1, 144, 155, -1, -1, -1,  -1, 156, 162, -1, -1,  -1,  -1, 163, 168, -1, -1,  -1,  -1,  -1,  -1, 0,  24,  0,   6,   -1,  -1, 25,
    35,  7,   18, -1, -1, 36, 45,  19,  35, -1, -1,  46, 87,  36,  68, -1,  -1,  88, 102, 69,  83, -1,  -1,  103, 119, 84, 94, -1,  -1,  120, 130, 95, 100,
};
