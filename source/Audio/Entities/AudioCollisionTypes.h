#pragma once

// the audio engine's own surface types, from 188 on.
// CAECollisionAudioEntity also uses AE_SURFACE_TYPE_LAST for an empty collision sound's surfaces
enum eAudioEngineSurfaceTypes
{
    AE_SURFACE_TYPE_BMX = 188,
    AE_SURFACE_TYPE_MOLOTOV,
    AE_SURFACE_TYPE_SATCHEL_CHARGE,
    AE_SURFACE_TYPE_GRENADE,
    AE_SURFACE_TYPE_POOL_BALL,
    AE_SURFACE_TYPE_BASKETBALL,
    AE_SURFACE_TYPE_PUNCHBAG,
    AE_SURFACE_TYPE_LAST,
};
