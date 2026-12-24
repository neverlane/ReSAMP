#include "Draw.h"

uint8 CDraw::FadeValue;
uint8 CDraw::FadeBlue;
uint8 CDraw::FadeGreen;
uint8 CDraw::FadeRed;
float CDraw::ms_fAspectRatio;
int32 CDraw::ms_nScreenWidth;
int32 CDraw::ms_nScreenHeight;
float CDraw::ms_fNearClipZ;
float CDraw::ms_fFarClipZ;
float CDraw::ms_fLODDistance;
float CDraw::ms_fFOV = 45.0f;

void CDraw::SetFOV(float fFOV)
{
    ms_fFOV = fFOV;
}

struct tAspectRatioSetting
{
    uint8 setting;
    float fAspectRatio;
    const char* pName;
};

// in the menu's order
static const tAspectRatioSetting aAspectRatioSettings[NUM_ASPECT_RATIO_SETTINGS] = {
    {ASPECT_RATIO_DEFAULT, 0.0f, "DEFAULT"},   {ASPECT_RATIO_4_3, 4.0f / 3.0f, "4:3"},    {ASPECT_RATIO_5_4, 5.0f / 4.0f, "5:4"},    {ASPECT_RATIO_16_10, 16.0f / 10.0f, "16:10"},
    {ASPECT_RATIO_16_9, 16.0f / 9.0f, "16:9"}, {ASPECT_RATIO_21_9, 21.0f / 9.0f, "21:9"}, {ASPECT_RATIO_32_9, 32.0f / 9.0f, "32:9"},
};

static int32 FindAspectRatioSetting(uint8 setting)
{
    for (int32 i = 0; i < NUM_ASPECT_RATIO_SETTINGS; i++)
    {
        if (aAspectRatioSettings[i].setting == setting)
            return i;
    }
    return 0;
}

// an unknown value from the settings file is the default
uint8 CDraw::ValidateAspectRatioSetting(uint8 setting)
{
    return setting < NUM_ASPECT_RATIO_SETTINGS ? setting : ASPECT_RATIO_DEFAULT;
}

uint8 CDraw::CycleAspectRatioSetting(uint8 setting, int8 direction)
{
    const int32 count = NUM_ASPECT_RATIO_SETTINGS;
    int32 i = FindAspectRatioSetting(setting) + (direction < 0 ? count - 1 : 1);
    return aAspectRatioSettings[i % count].setting;
}

const char* CDraw::GetAspectRatioSettingName(uint8 setting)
{
    return aAspectRatioSettings[FindAspectRatioSetting(setting)].pName;
}

float CDraw::CalculateAspectRatio(uint8 setting, bool bCameraWideScreen)
{
    // the menu's widescreen picks one of several aspect ratios, where the original's was on (16:9) or off
    const tAspectRatioSetting& ratio = aAspectRatioSettings[FindAspectRatioSetting(setting)];
    if (ratio.fAspectRatio > 0.0f)
        ms_fAspectRatio = ratio.fAspectRatio;
    // as the original: 4:3, 5:4 with the camera's widescreen
    else if (bCameraWideScreen)
        ms_fAspectRatio = 5.0f / 4.0f;
    else
        ms_fAspectRatio = 4.0f / 3.0f;

    return ms_fAspectRatio;
}
