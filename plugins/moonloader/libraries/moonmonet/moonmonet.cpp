// moonmonet: northn's moonmonet_rs (monet-rs, kdrag0n's monet) in c++, the same math step by step so the shades
// come out as its did. A table where the dll gave an ffi struct
#include "../Libraries.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

namespace
{
struct SRgb
{
    double r, g, b;
};

struct SLab
{
    double l, a, b;
};

struct SLch
{
    double l, c, h;
};

// pi as rust's to_degrees and to_radians have it
const double PI_F64 = 3.14159265358979323846;

double CoerceIn(double value, double min, double max)
{
    if (max >= value && min <= value)
        return value;
    return value < min ? min : max;
}

double SrgbF(double x)
{
    return x >= 0.0031308 ? 1.055 * pow(x, 1.0 / 2.4) - 0.055 : 12.92 * x;
}

double SrgbFInv(double x)
{
    return x >= 0.04045 ? pow((x + 0.055) / 1.055, 2.4) : x / 12.92;
}

SRgb ToLinear(const SRgb& srgb)
{
    return {SrgbFInv(srgb.r), SrgbFInv(srgb.g), SrgbFInv(srgb.b)};
}

SRgb ToSrgb(const SRgb& linear)
{
    return {SrgbF(linear.r), SrgbF(linear.g), SrgbF(linear.b)};
}

SLab LinearToOklab(const SRgb& c)
{
    double l = cbrt(0.4122214708 * c.r + 0.5363325363 * c.g + 0.0514459929 * c.b);
    double m = cbrt(0.2119034982 * c.r + 0.6806995451 * c.g + 0.1073969566 * c.b);
    double s = cbrt(0.0883024619 * c.r + 0.2817188376 * c.g + 0.6299787005 * c.b);
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

SRgb OklabToLinear(const SLab& lab)
{
    double l = pow(lab.l + 0.3963377774 * lab.a + 0.2158037573 * lab.b, 3.0);
    double m = pow(lab.l - 0.1055613458 * lab.a - 0.0638541728 * lab.b, 3.0);
    double s = pow(lab.l - 0.0894841775 * lab.a - 1.2914855480 * lab.b, 3.0);
    return {4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s, -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s};
}

SLch OklabToOklch(const SLab& lab)
{
    double h = atan2(lab.b, lab.a) * (180.0 / PI_F64);
    return {lab.l, sqrt(lab.a * lab.a + lab.b * lab.b), h < 0.0 ? h + 360.0 : h};
}

SLab OklchToOklab(const SLch& lch)
{
    double h = lch.h * (PI_F64 / 180.0);
    return {lch.l, lch.c * cos(h), lch.c * sin(h)};
}

SLch SrgbToOklch(const SRgb& srgb)
{
    return OklabToOklch(LinearToOklab(ToLinear(srgb)));
}

SRgb OklchToSrgb(const SLch& lch)
{
    return ToSrgb(OklabToLinear(OklchToOklab(lch)));
}

double CieLabF(double x)
{
    return x > 216.0 / 24389.0 ? cbrt(x) : x / (108.0 / 841.0) + 4.0 / 29.0;
}

// cielab's l* of a colour, d65
double LStar(const SRgb& srgb)
{
    SRgb c = ToLinear(srgb);
    double y = 0.2126729 * c.r + 0.7151522 * c.g + 0.0721750 * c.b;
    return 116.0 * CieLabF(y / 1.0) - 16.0;
}

uint32_t Quantize8(const SRgb& srgb)
{
    auto channel = [](double n) { return (uint32_t)CoerceIn(round(n * 255.0), 0.0, 255.0); };
    return 0xFF000000u | channel(srgb.r) << 16 | channel(srgb.g) << 8 | channel(srgb.b);
}

const int NUM_SHADES = 13;
const int s_aShades[NUM_SHADES] = {0, 10, 50, 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000};
const double s_aTargetL[NUM_SHADES] = {1.0, 0.9880873963836093, 0.9551400440214246, 0.9127904082618294, 0.8265622041716898,
                                       0.7412252673769428, 0.653350946076347, 0.5624050605208273, 0.48193149058901036,
                                       0.39417829080418526, 0.3091856317280812, 0.22212874192541768, 0.0};
const double s_aTargetLStar[NUM_SHADES] = {100.0, 99.0, 95.0, 90.0, 80.0, 70.0, 60.0, 49.6, 40.0, 30.0, 20.0, 10.0, 0.0};

const double ACCENT1_CHROMA = 0.1328123146401862;
const double ACCENT2_CHROMA = ACCENT1_CHROMA / 3.0;
const double ACCENT3_CHROMA = ACCENT2_CHROMA * 2.0;
const double NEUTRAL1_CHROMA = ACCENT1_CHROMA / 12.0;
const double NEUTRAL2_CHROMA = NEUTRAL1_CHROMA * 2.0;
const double ACCENT3_HUE_SHIFT_DEGREES = 60.0;
const double TARGET_LSTAR_THRESHOLD = 0.01;
const double TARGET_L_EPSILON = 0.001;

double SearchLStar(double targetLStar, double c, double h)
{
    double min = -0.5, max = 1.5;
    double bestL = DBL_MAX, bestDelta = INFINITY;
    // it ends in a dozen steps, the cap only guards against a lightness that never compares
    for (int i = 0; i < 100; i++)
    {
        double mid = (min + max) / 2.0;
        double lstar = LStar(OklchToSrgb({mid, c, h}));
        double delta = fabs(lstar - targetLStar);
        if (delta < bestDelta)
        {
            bestL = mid;
            bestDelta = delta;
        }
        if (delta <= TARGET_LSTAR_THRESHOLD)
            return mid;
        if (fabs(min - max) <= TARGET_L_EPSILON)
            return bestL;
        if (lstar < targetLStar)
            min = mid;
        else if (lstar > targetLStar)
            max = mid;
    }
    return bestL;
}

// a swatch's shades: its targets (oklch at the chroma, through srgb and back as monet-rs goes) moved to the seed
void PushSwatch(lua_State* L, double chroma, const SLch& seed, bool bAccurate)
{
    lua_createtable(L, 0, NUM_SHADES);
    for (int i = 0; i < NUM_SHADES; i++)
    {
        SLch target = SrgbToOklch(OklchToSrgb({s_aTargetL[i], chroma, 0.0}));
        double c = CoerceIn(seed.c, 0.0, target.c);
        double l = bAccurate ? SearchLStar(s_aTargetLStar[i], c, seed.h) : target.l;
        char name[16];
        snprintf(name, sizeof(name), "color_%d", s_aShades[i]);
        lua_pushnumber(L, Quantize8(OklchToSrgb({l, c, seed.h})));
        lua_setfield(L, -2, name);
    }
}
}

// buildColors(rgb, chroma multiplier = 1, accurate shades = true)
static int moonmonetBuildColors(lua_State* L)
{
    uint32_t color = (uint32_t)(int64_t)luaL_checknumber(L, 1);
    // the dll took it as a float
    double chroma = (float)(lua_type(L, 2) == LUA_TNUMBER ? lua_tonumber(L, 2) : 1.0);
    bool bAccurate = lua_type(L, 3) == LUA_TBOOLEAN ? lua_toboolean(L, 3) != 0 : true;
    SRgb seedRgb = {(double)(uint8_t)(color >> 16) / 255.0, (double)(uint8_t)(color >> 8) / 255.0, (double)(uint8_t)color / 255.0};
    SLch seed = SrgbToOklch(seedRgb);
    seed.c *= chroma;
    SLch seedAccent3 = seed;
    seedAccent3.h += ACCENT3_HUE_SHIFT_DEGREES;

    lua_createtable(L, 0, 5);
    PushSwatch(L, ACCENT1_CHROMA * chroma, seed, bAccurate);
    lua_setfield(L, -2, "accent1");
    PushSwatch(L, ACCENT2_CHROMA * chroma, seed, bAccurate);
    lua_setfield(L, -2, "accent2");
    PushSwatch(L, ACCENT3_CHROMA * chroma, seedAccent3, bAccurate);
    lua_setfield(L, -2, "accent3");
    PushSwatch(L, NEUTRAL1_CHROMA * chroma, seed, bAccurate);
    lua_setfield(L, -2, "neutral1");
    PushSwatch(L, NEUTRAL2_CHROMA * chroma, seed, bAccurate);
    lua_setfield(L, -2, "neutral2");
    return 1;
}

int luaopen_moonmonet(lua_State* L)
{
    lua_newtable(L);
    lua_pushnumber(L, 1.0);
    lua_setfield(L, -2, "_VERSION");
    lua_pushcfunction(L, moonmonetBuildColors);
    lua_setfield(L, -2, "buildColors");
    return 1;
}
