#include "../AESoundManager.h"
// for MIN_HORIZONTAL_ACCEL
#include "../../Collision/SurfaceTable.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Network/NetGame.h"
#include "../../Network/Pools/VehiclePool.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Bmx.h"
#include "../../Vehicles/Boat.h"
#include "../../Vehicles/Planes.h"
#include "../../Vehicles/Train.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Physical.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../../World/ZoneCull.h"
#include "../AudioEngine.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../Radio/RadioStations.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"
#include "AEVehicleAudioEntity.h"
#include "AEWeatherAudioEntity.h"

#include <tracy/Tracy.hpp>

enum
{
    AE_DUMMY_CRZ,
    AE_DUMMY_ID
};

enum
{
    AE_STATE_CAR_OFF,
    AE_STATE_DUMMY_ID,
    AE_STATE_DUMMY_CRZ,
    AE_STATE_PLAYER_AC_FULL,
    AE_STATE_PLAYER_WHEEL_SPIN,
    AE_STATE_PLAYER_CRZ,
    AE_STATE_PLAYER_ID,
    AE_STATE_PLAYER_REVERSE,
    AE_STATE_PLAYER_REVERSE_OFF,
    AE_STATE_PLAYER_FAILING_TO_AC,
    AE_CAR_ENGINE_STATE_MAX
};

enum
{
    AE_SOUND_TRAIN_ENGINE = 1,
    AE_SOUND_TRAIN_TRACK,
    AE_SOUND_TRAIN_DISTANT
};

enum
{
    AE_TRAIN_ENGINE_SLOW,
    AE_TRAIN_HORN,
    AE_TRAIN_TRACK,
    AE_TRAIN_INDIV_TRACK
};

enum
{
    AE_SOUND_BOAT_IDLE = 1,
    AE_SOUND_BOAT_ENGINE,
    AE_SOUND_BOAT_DISTANT,
    AE_SOUND_BOAT_PADDING1,
    AE_SOUND_BOAT_PADDING2,
    AE_SOUND_BOAT_WATER_SKIM
};

enum
{
    AE_SOUND_AIRCRAFT_DISTANT = 1,
    AE_SOUND_AIRCRAFT_FRONT,
    AE_SOUND_AIRCRAFT_NEAR,
    AE_SOUND_AIRCRAFT_REAR,
    AE_SOUND_AIRCRAFT_THRUST,
    AE_SOUND_PLANE_WATER_SKIM,
    AE_SOUND_AIRCRAFT_JET_DISTANT
};

enum
{
    AE_SOUND_BICYCLE_TYRE = 1,
    AE_SOUND_BICYCLE_SPROCKET_1,
    AE_SOUND_BICYCLE_CHAIN_CLANG
};

enum
{
    AE_PLAYER_PROP_FRONT,
    AE_PLAYER_PROP_REAR
};

enum
{
    AE_PLAYER_HELI_FRONT,
    AE_PLAYER_HELI_REAR,
    AE_PLAYER_HELI_START,
    AE_PLAYER_HELI_TAIL
};

enum
{
    AE_PLAYER_AC,
    AE_PLAYER_CRZ,
    AE_PLAYER_OFF
};

// each vehicle model's audio settings, model 400 on (GetVehicleAudioSettings). The columns are
// tVehicleAudioSettings' members, and their values belong to these enums:
// - VehicleAudioType: AE_CAR..
// - PlayerBank and DummyBank: SND_BANK_* (-1 for none)
// - BassSetting: BASS_*
// - HornType: the SND_GENRL_HORN_* sound in the horn bank
// - DoorType: which door open/shut sounds AddAudioEvent plays (0 light, 1 old, 2 new, 3 truck, 4 van)
// - RadioStation: RS_*
// - RadioType: AE_RADIO..
// - VehicleAudioTypeForName: AE_VAT_*
static const tVehicleAudioSettings gVehicleAudioSettings[231] = {
    {0, 99, 98, 0, 0.78f, 1.0f, 7, 1.0f, 2, 0, 8, 0, 0, 0.0f},
    {0, 8, 7, 0, 0.7f, 1.0f, 2, AE_SEMITONES_UP_3, 2, 0, 5, 0, 1, 0.0f},
    {0, 38, 37, 1, 0.9f, 1.0f, 2, AE_SEMITONES_UP_1, 2, 0, 7, 0, 2, 0.0f},
    {0, 84, 83, 0, 0.0f, 1.0f, 9, AE_SEMITONES_DOWN_3, 3, 0, 2, 0, 3, 6.0f},
    {0, 95, 94, 0, 0.78f, 1.0f, 7, AE_SEMITONES_UP_2, 1, 0, 9, 0, 4, 0.0f},
    {0, 87, 86, 0, 0.85f, 1.0f, 3, AE_SEMITONES_DOWN_1, 2, 0, 4, 0, 45, 0.0f},
    {0, 84, 83, 0, 0.7f, AE_SEMITONES_DOWN_3, 4, AE_SEMITONES_DOWN_4, 3, 0, 2, 0, 6, 6.0f},
    {0, 84, 83, 0, 0.7f, 1.0f, 4, AE_SEMITONES_DOWN_2, 3, 0, 13, 3, 7, 5.0f},
    {0, 81, 80, 0, 0.7f, 1.0f, 5, AE_SEMITONES_DOWN_2, 3, 0, 3, 0, 8, 0.0f},
    {0, 87, 86, 0, 0.85f, 1.0f, 2, 1.0f, 2, 0, 10, 0, 9, 0.0f},
    {0, 95, 94, 0, 0.7f, 1.0f, 1, AE_SEMITONES_UP_1, 1, 0, 4, 0, 1, 0.0f},
    {0, 38, 37, 1, 0.9f, 1.0f, 8, AE_SEMITONES_UP_2, 2, 0, 6, 0, 2, 0.0f},
    {0, 46, 45, 0, 1.0f, 1.0f, 2, AE_SEMITONES_UP_2, 1, 0, 6, 0, 10, 0.0f},
    {0, 137, 136, 0, 0.78f, 1.0f, 2, AE_SEMITONES_UP_4, 4, 0, 1, 0, 11, 0.0f},
    {0, 137, 136, 0, 0.7f, AE_SEMITONES_UP_5, 7, AE_SEMITONES_DOWN_1, 4, 0, 2, 0, 11, 5.0f},
    {0, 103, 102, 1, 0.9f, 1.0f, 8, 1.0f, 2, 0, 5, 0, 2, 0.0f},
    {0, 137, 136, 0, 0.7f, 1.0f, 7, AE_SEMITONES_DOWN_1, 4, 0, 13, 3, 12, 0.0f},
    {4, 12, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 13, 0.0f},
    {0, 95, 94, 0, 0.7f, 1.0f, 1, AE_SEMITONES_DOWN_2, 4, 0, 11, 0, 11, 0.0f},
    {0, 93, 92, 0, 0.7f, 1.0f, 2, AE_SEMITONES_UP_1, 1, 0, 10, 0, 1, 0.0f},
    {0, 87, 86, 0, 0.85f, 1.0f, 5, AE_SEMITONES_UP_2, 2, 0, 8, 0, 14, 0.0f},
    {0, 95, 94, 0, 0.7f, 1.0f, 3, AE_SEMITONES_DOWN_2, 2, 0, 11, 0, 45, 0.0f},
    {0, 95, 94, 0, 0.78f, 1.0f, 7, 1.0f, 4, 0, 7, 0, 15, 0.0f},
    {0, 79, 141, 0, 0.7f, 1.0f, 5, AE_SEMITONES_DOWN_1, 4, 0, 13, 0, 16, 0.0f},
    {0, 76, 75, 0, 0.9f, 1.0f, 6, AE_SEMITONES_DOWN_2, -1, 0, 6, 0, 17, 0.0f},
    {4, 12, -1, 0, 0.85f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 13, 0.0f},
    {0, 87, 86, 0, 0.78f, 1.0f, 8, 1.0f, 2, 0, 8, 0, 45, 0.0f},
    {0, 81, 80, 0, 0.7f, AE_SEMITONES_UP_5, 9, AE_SEMITONES_UP_2, 3, 0, 13, 3, 18, 0.0f},
    {0, 137, 136, 0, 0.7f, 1.0f, 4, AE_SEMITONES_DOWN_2, 4, 0, 4, 0, 11, 0.0f},
    {0, 103, 102, 1, 1.0f, 1.0f, 3, AE_SEMITONES_UP_1, 2, 0, 7, 0, 2, 0.0f},
    {3, 22, 21, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 7, 0, 19, 0.0f},
    {0, 33, 32, 0, 0.7f, 1.0f, 5, AE_SEMITONES_DOWN_3, -1, 0, 10, 0, 20, 0.0f},
    {0, 84, 83, 0, 0.9f, 1.0f, 9, AE_SEMITONES_DOWN_2, 3, 0, 13, -1, 21, 6.0f},
    {0, 81, 80, 0, 0.7f, 1.0f, 9, AE_SEMITONES_DOWN_1, 3, 0, 13, -1, 6, 0.0f},
    {0, 76, 75, 0, 0.7f, 1.0f, 3, AE_SEMITONES_UP_2, 1, 0, 1, 0, 17, 0.0f},
    {9, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 1, -1, 0.0f},
    {0, 8, 7, 0, 0.78f, 1.0f, 1, AE_SEMITONES_DOWN_2, 2, 0, 8, 0, 1, 0.0f},
    {0, 33, 32, 0, 0.7f, 1.0f, 5, AE_SEMITONES_DOWN_2, -1, 0, 11, 0, 20, 0.0f},
    {0, 26, 25, 0, 0.78f, 1.0f, 4, AE_SEMITONES_UP_1, 1, 0, 4, 0, 14, 0.0f},
    {0, 46, 45, 0, 0.85f, 1.0f, 7, AE_SEMITONES_UP_2, 1, 0, 3, 0, 22, 0.0f},
    {0, 142, 141, 0, 0.78f, 1.0f, 1, AE_SEMITONES_DOWN_3, 4, 0, 1, 0, 11, 0.0f},
    {9, 36, 118, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 1, -1, 0.0f},
    {0, 95, 94, 0, 0.9f, 1.0f, 5, AE_SEMITONES_UP_2, 4, 0, 13, 0, 23, 0.0f},
    {0, 84, 83, 0, 0.78f, 1.0f, 9, 1.0f, 3, 0, 3, 0, 6, 6.0f},
    {0, 71, 70, 0, 0.9f, 1.0f, 9, AE_SEMITONES_UP_1, 2, 0, 7, 0, 24, 6.0f},
    {0, 87, 86, 0, 0.85f, 1.0f, 3, 1.0f, 2, 0, 8, 0, 45, 0.0f},
    {3, 22, 21, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 3, 0, 19, 0.0f},
    {4, 104, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 13, 0.0f},
    {1, 119, 118, 2, 1.0f, 1.0f, 1, AE_SEMITONES_UP_1, -1, 0, 9, 0, 25, 0.0f},
    {8, 132, 133, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, 26, 0.0f},
    {9, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 1, -1, 0.0f},
    {0, 103, 102, 1, 0.9f, 1.0f, 8, 1.0f, 2, 0, 5, 0, 2, 0.0f},
    {3, 22, 21, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 3, 0, 19, 0.0f},
    {3, 22, 21, 2, 0.85f, 1.0f, -1, 1.0f, -1, 0, 3, 0, 19, 0.0f},
    {3, 22, 21, 2, 0.85f, 1.0f, -1, 1.0f, -1, 0, 9, 0, 19, 0.0f},
    {0, 81, 80, 0, 0.7f, 1.0f, 9, AE_SEMITONES_DOWN_1, 3, 0, 3, 0, 6, 0.0f},
    {0, 142, 141, 0, 0.7f, 1.0f, 4, AE_SEMITONES_DOWN_1, 3, 0, 2, 0, 11, 0.0f},
    {9, 64, 63, 2, 0.9f, 1.0f, 1, AE_SEMITONES_UP_4, -1, 0, 2, 0, 27, 0.0f},
    {0, 8, 7, 0, 0.78f, 1.0f, 3, AE_SEMITONES_UP_2, 2, 0, 11, 0, 4, 0.0f},
    {0, 137, 136, 0, 0.85f, 1.0f, 2, AE_SEMITONES_UP_1, 4, 0, 1, 0, 11, 0.0f},
    {5, 120, 54, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 8, 0, 42, 0.0f},
    {1, 125, 124, 2, 0.7f, AE_SEMITONES_UP_3, 6, AE_SEMITONES_UP_2, -1, 0, 7, 0, 29, 0.0f},
    {1, 119, 118, 2, 1.0f, 1.0f, 1, AE_SEMITONES_UP_1, -1, 0, 10, 0, 25, 0.0f},
    {1, 140, 139, 2, 0.65f, 1.0f, 1, AE_SEMITONES_DOWN_3, -1, 0, 3, 0, 29, 0.0f},
    {9, 107, 106, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 1, -1, 0.0f},
    {9, 109, 108, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 1, -1, 0.0f},
    {0, 17, 16, 0, 0.85f, 1.0f, 5, AE_SEMITONES_DOWN_1, 1, 0, 6, 0, 45, 0.0f},
    {0, 17, 16, 0, 0.78f, 1.0f, 2, 1.0f, 1, 0, 4, 0, 45, 0.0f},
    {1, 48, 47, 2, 0.85f, 1.0f, 6, AE_SEMITONES_DOWN_2, -1, 0, 2, 0, 29, 0.0f},
    {4, 104, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 13, 0.0f},
    {0, 99, 98, 0, 0.9f, AE_SEMITONES_UP_3, 9, AE_SEMITONES_UP_4, 4, 0, 3, 0, 0, 0.0f},
    {0, 48, 47, 2, 0.3f, 1.0f, 1, 1.0f, -1, 0, 2, 0, 30, 0.0f},
    {3, 22, 21, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 3, 19, 0.0f},
    {3, 22, 21, 2, 0.9f, 1.0f, -1, 1.0f, -1, 0, 8, 0, 43, 0.0f},
    {0, 35, 34, 0, 1.0f, 1.0f, 4, AE_SEMITONES_UP_1, 1, 0, 6, 0, 1, 0.0f},
    {0, 46, 45, 0, 0.85f, 1.0f, 8, AE_SEMITONES_DOWN_1, 1, 0, 10, 0, 1, 0.0f},
    {5, 53, 54, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {0, 8, 7, 1, 0.9f, 1.0f, 3, AE_SEMITONES_UP_2, 2, 0, 5, 0, 31, 0.0f},
    {0, 89, 88, 0, 0.65f, 1.0f, 2, AE_SEMITONES_DOWN_1, 4, 0, 2, 0, 15, 0.0f},
    {0, 95, 94, 0, 0.65f, 1.0f, 7, AE_SEMITONES_UP_3, 2, 0, 9, 0, 4, 0.0f},
    {0, 103, 102, 1, 0.9f, 1.0f, 8, AE_SEMITONES_UP_2, 2, 0, 8, 0, 2, 0.0f},
    {2, 19, 18, 2, 0.7f, 1.0f, 0, 1.0f, -1, 0, 13, 1, 41, 0.0f},
    {0, 137, 136, 0, 0.78f, 1.0f, 7, AE_SEMITONES_UP_2, 4, 0, 6, 0, 11, 0.0f},
    {0, 142, 141, 0, 0.7f, 1.0f, 2, AE_SEMITONES_UP_2, 4, 0, 9, 0, 44, 0.0f},
    {3, 22, 21, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 3, 0, 19, 0.0f},
    {0, 11, 10, 2, 1.0f, 1.0f, 1, AE_SEMITONES_UP_2, -1, 0, 9, 0, 6, 0.0f},
    {0, 89, 88, 0, 0.7f, 1.0f, 9, 1.0f, -1, 0, 13, -1, 32, 0.0f},
    {4, 85, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 13, 0.0f},
    {4, 85, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 13, 0.0f},
    {0, 99, 98, 0, 0.85f, 1.0f, 5, AE_SEMITONES_DOWN_1, 2, 0, 3, 0, 0, 0.0f},
    {0, 99, 98, 0, 0.7f, 1.0f, 5, 1.0f, 2, 0, 13, 3, 0, 0.0f},
    {0, 95, 94, 0, 0.7f, 1.0f, 3, AE_SEMITONES_DOWN_1, 2, 0, 4, 0, 1, 0.0f},
    {0, 95, 94, 0, 0.85f, 1.0f, 7, AE_SEMITONES_UP_2, 2, 0, 6, 0, 45, 0.0f},
    {3, 22, 21, 1, 0.85f, 1.0f, -1, 1.0f, -1, 0, 3, 0, 19, 0.0f},
    {0, 38, 37, 0, 0.9f, 1.0f, 3, AE_SEMITONES_UP_2, 2, 0, 7, 0, 2, 0.0f},
    {0, 99, 98, 0, 0.7f, AE_SEMITONES_UP_3, 5, AE_SEMITONES_DOWN_1, 2, 0, 3, 0, 0, 0.0f},
    {0, 93, 92, 0, 0.78f, 1.0f, 8, AE_SEMITONES_UP_2, 2, 0, 5, 0, 31, 0.0f},
    {4, 85, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 13, 3, 13, 0.0f},
    {0, 142, 141, 0, 0.7f, 1.0f, 3, AE_SEMITONES_DOWN_3, 3, 0, 6, 0, 11, 0.0f},
    {0, 84, 83, 0, 0.65f, AE_SEMITONES_UP_5, 2, AE_SEMITONES_DOWN_1, 3, 0, 2, 0, 11, 3.0f},
    {0, 8, 7, 0, 0.85f, 1.0f, 6, 1.0f, 2, 0, 11, 0, 0, 0.0f},
    {9, 109, 108, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 1, -1, 0.0f},
    {0, 38, 37, 0, 0.9f, 1.0f, 3, AE_SEMITONES_DOWN_1, 2, 0, 3, 0, 2, 0.0f},
    {0, 101, 100, 0, 0.9f, 1.0f, 7, AE_SEMITONES_UP_2, 2, 0, 7, 0, 2, 0.0f},
    {0, 71, 70, 0, 0.7f, 1.0f, 2, AE_SEMITONES_DOWN_1, 1, 0, 2, 0, 1, 0.0f},
    {0, 99, 98, 0, 0.7f, 1.0f, 5, AE_SEMITONES_DOWN_1, 2, 0, 3, 0, 0, 0.0f},
    {0, 103, 102, 1, 0.9f, 1.0f, 4, 1.0f, 2, 0, 8, 0, 2, 0.0f},
    {0, 87, 86, 0, 0.7f, 1.0f, 7, AE_SEMITONES_UP_3, 2, 0, 11, 0, 45, 0.0f},
    {0, 137, 136, 0, 0.65f, 1.0f, 4, AE_SEMITONES_UP_3, 0, 0, 9, 0, 44, 0.0f},
    {2, 19, 18, 2, 0.7f, 1.0f, 0, 1.0f, -1, 0, 13, 1, 41, 0.0f},
    {2, 19, 18, 2, 0.7f, 1.0f, 0, 1.0f, -1, 0, 13, 1, 41, 0.0f},
    {5, 134, 135, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {5, 120, 54, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {5, 53, 54, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {0, 84, 83, 0, 0.85f, 1.0f, 9, AE_SEMITONES_DOWN_4, 3, 0, 3, 0, 3, 6.0f},
    {0, 84, 83, 0, 0.78f, 1.0f, 9, AE_SEMITONES_DOWN_3, 3, 0, 2, 0, 3, 6.0f},
    {0, 8, 7, 0, 0.7f, 1.0f, 4, AE_SEMITONES_UP_4, 2, 0, 10, 0, 45, 0.0f},
    {0, 93, 92, 0, 0.78f, 1.0f, 8, AE_SEMITONES_UP_2, 2, 0, 4, 0, 1, 0.0f},
    {0, 46, 45, 0, 0.7f, 1.0f, 3, 1.0f, 1, 0, 1, 0, 1, 0.0f},
    {5, -1, -1, 0, 0.85f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {5, -1, -1, 0, 0.78f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {1, 115, 114, 2, 0.78f, AE_SEMITONES_UP_1, 7, AE_SEMITONES_UP_4, -1, 0, 7, 0, 29, 0.0f},
    {1, 125, 124, 2, 0.65f, 1.0f, 6, AE_SEMITONES_UP_3, -1, 0, 5, 0, 29, 0.0f},
    {1, 41, 40, 2, 0.9f, 1.0f, 6, 1.0f, -1, 0, 13, 3, 29, 0.0f},
    {0, 84, 83, 0, 0.65f, 1.0f, 4, AE_SEMITONES_DOWN_1, 3, 0, 3, 0, 6, 0.0f},
    {0, 137, 136, 0, 0.7f, 1.0f, 4, 1.0f, 4, 0, 3, 0, 6, 0.0f},
    {0, 26, 25, 0, 0.78f, 1.0f, 3, AE_SEMITONES_DOWN_1, 2, 0, 8, 0, 1, 0.0f},
    {0, 8, 7, 0, 0.78f, 1.0f, 8, 1.0f, 2, 0, 4, 0, 1, 0.0f},
    {0, 81, 80, 0, 0.7f, AE_SEMITONES_UP_3, 5, AE_SEMITONES_DOWN_1, 4, 0, 13, 3, 18, 0.0f},
    {0, 26, 25, 0, 0.7f, 1.0f, 2, AE_SEMITONES_UP_3, 2, 0, 1, 0, 45, 0.0f},
    {0, 58, 57, 2, 1.0f, 1.0f, 1, AE_SEMITONES_UP_1, -1, 0, 13, 1, 33, 0.0f},
    {0, 89, 88, 2, 0.65f, 1.0f, 7, AE_SEMITONES_DOWN_2, -1, 0, 13, -1, 34, 0.0f},
    {0, 69, 68, 0, 0.7f, 1.0f, 4, AE_SEMITONES_DOWN_3, 0, 0, 2, 0, 35, 0.0f},
    {0, 93, 92, 0, 0.85f, 1.0f, 2, AE_SEMITONES_UP_3, 2, 0, 6, 0, 22, 0.0f},
    {0, 35, 34, 0, 0.9f, 1.0f, 3, AE_SEMITONES_UP_1, 1, 0, 6, 0, 10, 0.0f},
    {0, 76, 75, 0, 1.0f, 1.0f, 7, AE_SEMITONES_UP_2, 2, 0, 1, 0, 10, 0.0f},
    {0, 46, 45, 0, 0.9f, 1.0f, 2, AE_SEMITONES_UP_3, 1, 1, 6, 0, 10, 0.0f},
    {8, 132, 131, 0, 0.7f, 1.0f, -1, 1.0f, 3, 0, 13, -1, 39, 0.0f},
    {8, 132, 131, 0, 0.7f, 1.0f, -1, 1.0f, 3, 0, 13, -1, 39, 0.0f},
    {9, 78, 77, 0, 0.85f, 1.0f, -1, 1.0f, -1, 0, 7, 0, 40, 0.0f},
    {0, 26, 25, 0, 0.85f, 1.0f, 3, AE_SEMITONES_DOWN_1, 2, 0, 1, 0, 45, 0.0f},
    {0, 17, 16, 1, 1.0f, AE_SEMITONES_UP_3, 2, AE_SEMITONES_UP_4, 2, 0, 5, 0, 2, 0.0f},
    {0, 46, 45, 0, 0.65f, 1.0f, 7, AE_SEMITONES_UP_3, 1, 0, 9, 0, 1, 0.0f},
    {0, 95, 94, 0, 0.78f, 1.0f, 7, AE_SEMITONES_UP_1, 1, 0, 7, 0, 15, 0.0f},
    {0, 84, 83, 0, 0.7f, 1.0f, 9, AE_SEMITONES_DOWN_1, 3, 0, 13, 3, 7, 5.0f},
    {0, 76, 75, 0, 0.85f, 1.0f, 8, AE_SEMITONES_DOWN_1, 1, 0, 3, 0, 1, 0.0f},
    {0, 26, 25, 0, 0.78f, 1.0f, 3, AE_SEMITONES_DOWN_2, 2, 0, 8, 0, 45, 0.0f},
    {0, 8, 7, 0, 0.7f, 1.0f, 1, AE_SEMITONES_DOWN_1, 2, 0, 4, 0, 45, 0.0f},
    {4, 12, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 13, 0.0f},
    {0, 95, 94, 0, 0.65f, 1.0f, 2, AE_SEMITONES_DOWN_1, 1, 0, 9, 0, 1, 0.0f},
    {0, 26, 25, 0, 0.7f, 1.0f, 8, AE_SEMITONES_DOWN_1, 2, 0, 8, 0, 45, 0.0f},
    {0, 8, 7, 0, 0.78f, 1.0f, 6, AE_SEMITONES_DOWN_3, 2, 0, 11, 0, 45, 0.0f},
    {0, 137, 136, 0, 0.65f, 1.0f, 7, AE_SEMITONES_UP_2, 4, 0, 2, 0, 11, 0.0f},
    {5, 134, 135, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {0, 26, 25, 0, 0.85f, 1.0f, 7, AE_SEMITONES_UP_1, 2, 0, 3, 0, 15, 0.0f},
    {0, 101, 100, 0, 0.78f, 1.0f, 2, AE_SEMITONES_UP_4, 1, 0, 10, 0, 1, 0.0f},
    {0, 71, 70, 1, 0.9f, AE_SEMITONES_UP_3, 9, AE_SEMITONES_UP_1, 2, 0, 3, 0, 24, 6.0f},
    {0, 71, 70, 1, 0.9f, AE_SEMITONES_UP_3, 9, AE_SEMITONES_UP_2, 2, 0, 7, 0, 24, 6.0f},
    {0, 8, 7, 0, 0.85f, 1.0f, 8, AE_SEMITONES_UP_1, 2, 2, 3, 0, 31, 0.0f},
    {0, 93, 92, 1, 0.9f, 1.0f, 3, AE_SEMITONES_UP_2, 2, 2, 8, 0, 31, 0.0f},
    {0, 87, 86, 0, 1.0f, 1.0f, 7, AE_SEMITONES_UP_3, 2, 2, 6, 0, 45, 0.0f},
    {0, 87, 86, 0, 0.78f, 1.0f, 3, AE_SEMITONES_UP_1, 2, 2, 4, 0, 4, 0.0f},
    {0, 8, 7, 0, 0.85f, 1.0f, 3, AE_SEMITONES_UP_2, 2, 2, 8, 0, 1, 0.0f},
    {4, 12, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 13, 0.0f},
    {9, 113, 112, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 1, -1, 0.0f},
    {0, 93, 92, 0, 0.9f, 1.0f, 2, AE_SEMITONES_UP_4, 2, 2, 5, 0, 31, 0.0f},
    {0, 93, 92, 0, 0.85f, 1.0f, 3, AE_SEMITONES_DOWN_1, 2, 0, 1, 0, 45, 0.0f},
    {0, 46, 45, 0, 0.9f, 1.0f, 7, AE_SEMITONES_DOWN_1, 1, 1, 6, 0, 10, 0.0f},
    {0, 115, 114, 0, 0.7f, 1.0f, 7, AE_SEMITONES_UP_4, -1, 0, 13, -1, 17, 0.0f},
    {8, 132, 131, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {8, 132, 131, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {0, 62, 61, 2, 0.78f, 1.0f, 1, AE_SEMITONES_UP_2, -1, 0, 7, 0, 36, 0.0f},
    {0, 62, 61, 2, 0.9f, 1.0f, 1, AE_SEMITONES_DOWN_1, -1, 0, 2, 0, 37, 0.0f},
    {0, 81, 80, 0, 0.7f, AE_SEMITONES_UP_3, 4, AE_SEMITONES_DOWN_2, 3, 0, 9, 0, 0, 0.0f},
    {0, 127, 126, 2, 0.85f, 1.0f, 5, AE_SEMITONES_UP_3, 4, 0, 1, 0, 11, 0.0f},
    {0, 35, 34, 0, 0.9f, 1.0f, 3, AE_SEMITONES_DOWN_2, 1, 1, 10, 0, 10, 0.0f},
    {0, 17, 16, 0, 0.78f, 1.0f, 5, AE_SEMITONES_UP_2, 1, 1, 6, 0, 10, 0.0f},
    {5, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {0, 33, 32, 0, 0.78f, 1.0f, 4, AE_SEMITONES_DOWN_3, 3, 0, 1, 0, 6, 0.0f},
    {0, 99, 98, 0, 0.78f, 1.0f, 7, 1.0f, 2, 0, 11, 0, 0, 0.0f},
    {0, 87, 86, 1, 0.85f, 1.0f, 2, AE_SEMITONES_DOWN_2, 2, 0, 11, 0, 45, 0.0f},
    {1, 125, 124, 2, 0.78f, 1.0f, 6, AE_SEMITONES_DOWN_2, -1, 0, 1, 0, 29, 0.0f},
    {0, 137, 136, 0, 0.7f, 1.0f, 4, AE_SEMITONES_UP_1, 4, 0, 11, 0, 11, 0.0f},
    {0, 11, 10, 2, 0.65f, 1.0f, 1, AE_SEMITONES_DOWN_3, 4, 0, 3, 0, 11, 0.0f},
    {9, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, 3, 0, 13, 1, -1, 0.0f},
    {0, 87, 86, 0, 0.78f, 1.0f, 8, 1.0f, 2, 0, 8, 0, 45, 0.0f},
    {1, 41, 40, 2, 0.3f, AE_SEMITONES_DOWN_2, 7, AE_SEMITONES_UP_3, -1, 0, 2, 0, 29, 0.0f},
    {0, 8, 7, 0, 0.85f, 1.0f, 5, AE_SEMITONES_UP_4, 2, 0, 9, 0, 31, 0.0f},
    {0, 142, 141, 0, 0.65f, 1.0f, 4, AE_SEMITONES_DOWN_1, 4, 0, 3, 0, 11, 0.0f},
    {0, 93, 92, 0, 1.0f, 1.0f, 6, AE_SEMITONES_DOWN_1, 2, 0, 5, 0, 31, 0.0f},
    {8, 132, 131, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {9, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 1, -1, 0.0f},
    {5, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, -1, 0.0f},
    {5, 120, 54, 0, 0.7f, 1.0f, -1, 1.0f, 0, 0, 3, 0, 28, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {3, 22, 21, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, 3, 19, 0.0f},
    {0, 87, 86, 0, 0.7f, 1.0f, 2, AE_SEMITONES_UP_1, 2, 0, 13, 3, 38, 0.0f},
    {0, 87, 86, 0, 0.7f, 1.0f, 2, AE_SEMITONES_UP_1, 2, 0, 13, 3, 38, 0.0f},
    {0, 87, 86, 0, 0.7f, 1.0f, 7, AE_SEMITONES_UP_1, 2, 0, 13, 3, 38, 0.0f},
    {0, 99, 98, 0, 0.7f, 1.0f, 4, AE_SEMITONES_UP_1, 2, 0, 13, 3, 38, 0.0f},
    {0, 26, 25, 0, 0.7f, 1.0f, 7, AE_SEMITONES_UP_2, 2, 0, 6, 0, 15, 0.0f},
    {0, 81, 80, 0, 0.7f, 1.0f, 9, AE_SEMITONES_DOWN_1, 3, 0, 13, 3, 18, 0.0f},
    {0, 38, 37, 0, 0.85f, 1.0f, 3, 1.0f, 2, 0, 6, 0, 31, 0.0f},
    {0, 101, 100, 0, 0.9f, 1.0f, 8, AE_SEMITONES_UP_1, 1, 0, 1, 0, 2, 0.0f},
    {0, 17, 16, 0, 0.65f, 1.0f, 5, AE_SEMITONES_UP_1, 1, 0, 1, 0, 45, 0.0f},
    {0, 95, 94, 0, 0.65f, 1.0f, 7, AE_SEMITONES_UP_1, 1, 0, 3, 0, 15, 0.0f},
    {10, 130, 129, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, 130, 129, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, 130, 129, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {0, 137, 136, 0, 0.7f, 1.0f, 3, AE_SEMITONES_DOWN_3, -1, 0, 6, 0, -1, 0.0f},
    {10, 130, 129, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
    {10, -1, -1, 0, 0.7f, 1.0f, -1, 1.0f, -1, 0, 13, -1, -1, 0.0f},
};

// the file's tuning values; those worked out from others are set at startup
static const float AE_VOLUME_TWEAK = 0.0f;
static const float AE_FADE_OUT_IDLE_STEP = 0.05f;
static const float AE_FADE_IN_IDLE_STEP = 0.1f;
static const float AE_FADE_OUT_REV_STEP = 0.1f;
static const float AE_FADE_IN_REV_STEP = 0.05f;
static const float AE_ENGINE_UPPER_IDLE = 0.2f;
static const float AE_ENGINE_LOWER_REV = 0.15f;
static const float AE_DUMMY_IDLE_MIN_FREQ = 0.85f;
static const float AE_DUMMY_IDLE_MAX_FREQ = 1.2f;
static float AE_DUMMY_IDLE_FREQ_RANGE = AE_DUMMY_IDLE_MAX_FREQ - AE_DUMMY_IDLE_MIN_FREQ;
static const float AE_DUMMY_IDLE_MIN_VOL = -3.0f;
static const float AE_DUMMY_IDLE_MAX_VOL = 0.0f;
static float AE_DUMMY_IDLE_VOL_RANGE = AE_DUMMY_IDLE_MAX_VOL - AE_DUMMY_IDLE_MIN_VOL;
static const float AE_DUMMY_REV_MIN_FREQ = 0.9f;
static const float AE_DUMMY_REV_MAX_FREQ = 1.5f;
static float AE_DUMMY_REV_FREQ_RANGE = AE_DUMMY_REV_MAX_FREQ - AE_DUMMY_REV_MIN_FREQ;
static const float AE_DUMMY_REV_MIN_VOL = -4.5f;
static const float AE_DUMMY_REV_MAX_VOL = 0.0f;
static float AE_DUMMY_REV_VOL_RANGE = AE_DUMMY_REV_MAX_VOL - AE_DUMMY_REV_MIN_VOL;
// UpdateGasPedalAudio's steps
static const float AE_CAR_ENGINE_IN_AIR_STEP_UP = 0.09f;
static const float AE_CAR_ENGINE_IN_AIR_STEP_DOWN = 0.07f;
static const float AE_DUMMY_ID_ROLL_OFF = 2.0f;
static const float AE_DUMMY_CRZ_ROLL_OFF = 2.0f;
static const float AE_PLAYER_AC_ROLL_OFF = 2.0f;
static const float AE_PLAYER_CRZ_ROLL_OFF = 2.0f;
static const float AE_PLAYER_OFF_ROLL_OFF = 2.0f;
static const float AE_TOWING_VOLUME_INCREASE = 6.0f;
static const float AE_DROWNING_VOLUME_DECREASE = 6.0f;
static const float AE_DROWNING_FREQ_FACTOR = 0.7f;
static const float AE_NITRO_VOLUME_BOOST = 3.0f;
static const float AE_NITRO_FREQ_BOOST = 0.12f;
static const int16 AE_FULL_ACCEL_MIN_THRESHOLD = 150;
static const float AE_PLAYER_AC_BASE_FREQ = 1.0f;
static const float AE_PLAYER_AC_MAX_FREQ = 1.25f;
static const float AE_PLAYER_AC_BASE_VOL = -2.0f;
static const float AE_PLAYER_AC_MAX_VOL = 0.0f;
static float AE_PLAYER_AC_VOL_RANGE = AE_PLAYER_AC_MAX_VOL - AE_PLAYER_AC_BASE_VOL;
static float AE_PLAYER_AC_GEAR_VOL_OFFSET = AE_PLAYER_AC_VOL_RANGE * 0.2f;
static float AE_PLAYER_AC_SINGLE_GEAR_VOL = AE_PLAYER_AC_BASE_VOL;
static const float AE_PLAYER_AC_SINGLE_GEAR_FREQ = 1.0f;
static const float AE_PLAYER_ID_BASE_FREQ = 0.85f;
static const float AE_PLAYER_ID_MAX_FREQ = 1.5f;
static float AE_PLAYER_ID_FREQ_RANGE = AE_PLAYER_ID_MAX_FREQ - AE_PLAYER_ID_BASE_FREQ;
static const float AE_PLAYER_ID_BASE_VOL = -3.0f;
static const float AE_PLAYER_ID_MAX_VOL = -1.5f;
static float AE_PLAYER_ID_VOL_RANGE = AE_PLAYER_ID_MAX_VOL - AE_PLAYER_ID_BASE_VOL;
static const float AE_PLAYER_CRZ_BASE_FREQ = 0.925f;
static const float AE_PLAYER_CRZ_MAX_FREQ = 1.25f;
static float AE_PLAYER_CRZ_FREQ_RANGE = AE_PLAYER_CRZ_MAX_FREQ - AE_PLAYER_CRZ_BASE_FREQ;
static const float AE_PLAYER_CRZ_BASE_VOL = 0.0f;
static const float AE_PLAYER_CRZ_MAX_VOL = 2.0f;
static float AE_PLAYER_CRZ_VOL_RANGE = AE_PLAYER_CRZ_MAX_VOL - AE_PLAYER_CRZ_BASE_VOL;
static const int16 AE_CRZ_MODE_FRAMES_TO_MAX_OUT = 150;
static float AE_CRZ_MODE_FREQ_INCREMENT = AE_PLAYER_CRZ_FREQ_RANGE / AE_CRZ_MODE_FRAMES_TO_MAX_OUT;
static float AE_CRZ_MODE_VOL_INCREMENT = AE_PLAYER_CRZ_VOL_RANGE / AE_CRZ_MODE_FRAMES_TO_MAX_OUT;
static const float AE_ACC_FOR_CRZ_COUNT = 0.05f;
static float AE_PLAYER_CRZ_SINGLE_GEAR_FREQ = AE_PLAYER_AC_SINGLE_GEAR_FREQ;
static const float AE_PLAYER_OFF_BASE_FREQ = 0.75f;
static const float AE_PLAYER_OFF_MAX_FREQ = 1.25f;
static float AE_PLAYER_OFF_FREQ_RANGE = AE_PLAYER_OFF_MAX_FREQ - AE_PLAYER_OFF_BASE_FREQ;
static const float AE_PLAYER_OFF_BASE_VOL = -2.0f;
static const float AE_PLAYER_OFF_MAX_VOL = -1.0f;
static const float AE_PLAYER_REV_BASE_FREQ = 1.0f;
static const float AE_PLAYER_REV_BASE_VOL = -4.0f;
static const float AE_PLAYER_REV_MAX_VOL = 0.0f;
static float AE_PLAYER_REV_VOL_RANGE = AE_PLAYER_REV_MAX_VOL - AE_PLAYER_REV_BASE_VOL;
static const float AE_MAX_SLIDE_FREQ = 0.2f;
static const float AE_WHEELSPIN_MIN_FREQ = 0.2f;
static const float AE_WHEELSPIN_MAX_FREQ = 0.4f;
static float AE_WHEELSPIN_FREQ_RANGE = AE_WHEELSPIN_MAX_FREQ - AE_WHEELSPIN_MIN_FREQ;
static const float AE_MAX_ACC_SLIDE_FREQ = 0.25f;
static const int16 AE_TIME_BEFORE_END_TO_STOP_ACC = 120;
static const int16 AE_MIN_FRAMES_BETWEEN_AC_LOOPS = 10;
static const int16 AE_ACC_MAX_LOOP_RESTART_PERCENT = 80;
static const uint32 AE_AC_REMEMBER_TIME = 1000;
static const float AE_MIN_ACC_SPEED = 0.1f;
static const float AE_CAR_SKID_MAX_VOL = 0.0f;
static const float AE_CAR_SKID_GRAVEL_BASE_FREQ = 0.9f;
static const float AE_CAR_SKID_GRAVEL_FREQ_RANGE = 0.2f;
static const float AE_CAR_SKID_GRASS_BASE_FREQ = 0.9f;
static const float AE_CAR_SKID_GRASS_FREQ_RANGE = 0.2f;
static const float AE_CAR_SKID_BASE_FREQ = 0.8f;
static const float AE_CAR_SKID_FREQ_RANGE = 0.125f;
static const float AE_CAR_SKID_BIKE_BASE_FREQ = 0.9f;
static const float AE_CAR_SKID_BIKE_FREQ_RANGE = 0.25f;
static const float AE_AIRCRAFT_SKID_VOLUME_ADJUSTMENT = 12.0f;
static const float AE_BMX_SKID_VOLUME_ADJUSTMENT = -12.0f;
static const float AE_SKID_ROLL_OFF = 2.5f;
static const float AE_CAR_ROAD_NOISE_MAX_VOL = -12.0f;
static const float AE_CAR_ROAD_NOISE_GRASS_VOL_OFFSET = 0.0f;
static const float AE_CAR_ROAD_NOISE_GRASS_FREQ_FACTOR = 1.3f;
static const float AE_CAR_ROAD_NOISE_GRAVEL_VOL_OFFSET = 4.5f;
static const float AE_CAR_ROAD_NOISE_GRAVEL_FREQ_FACTOR = 1.0f;
static const float AE_CAR_ROAD_NOISE_RADIUS = 72.0f;
static const float AE_ROAD_NOISE_ROLL_OFF = 3.0f;
static const float AE_CAR_FLAT_TYRE_FREQ_RANGE = 0.4f;
static const float AE_FLAT_TYRE_NOISE_MAX_VOL = -9.0f;
static const float AE_FLAT_TYRE_ROLL_OFF = 2.0f;
static const float AE_PLAYER_ENGINE_BASE_REVERSE_FREQ = 0.75f;
static const float AE_PLAYER_ENGINE_REVERSE_FREQ_RANGE = 0.2f;
static const float AE_VEHICLE_REVERSE_MAX_VOL = -6.0f;
static const float AE_CRZ_TO_ACC_SPEED_CHANGE = 0.0015f;
static const float AE_ACC_TO_CRZ_SPEED_CHANGE = 0.001f;
static const float AE_STEEP_HILL = 0.2f;
static const float AE_Z_OVER_SPEED_FREQ_RANGE = 0.15f;
static const float AE_MAX_Z_OVER_SPEED = 0.2f;
static const float AE_MIN_Z_OVER_SPEED = -0.2f;
static const int16 TailRotorID = 14;
static const float AE_DUMMY_VEHICLE_VOLUME_REDUCTION = 1.5f;
static const float AE_BICYCLE_TYRE_MIN_FREQ = 0.95f;
static const float AE_BICYCLE_TYRE_MAX_FREQ = 1.05f;
static float AE_BICYCLE_TYRE_FREQ_RANGE = AE_BICYCLE_TYRE_MAX_FREQ - AE_BICYCLE_TYRE_MIN_FREQ;
static const float AE_BICYCLE_TYRE_MAX_FREQ_LEAN_INCREASE = 0.2f;
static const float AE_BICYCLE_SPROCKET_MIN_FREQ = 0.4f;
static const float AE_BICYCLE_SPROCKET_MAX_FREQ = 1.1f;
static float AE_BICYCLE_SPROCKET_FREQ_RANGE = AE_BICYCLE_SPROCKET_MAX_FREQ - AE_BICYCLE_SPROCKET_MIN_FREQ;
static const float AE_BIKE_ENGINE_MAX_FREQ_LEAN_INCREASE = 0.12f;
static const float AE_BIKE_ENGINE_FREQ_LEAN_FORWARD_INCREASE = 0.1f;
static const float AE_MIN_WAVE_STRENGTH = 450.0f;
static const float AE_MAX_WAVE_STRENGTH = 800.0f;
static const uint32 AE_SPLASH_REPEAT_TIME = 1500;
// GetVehicleDriveWheelSkidValue's factors, and a value nothing reads
static const bool bDriveSkidOn = true;
static const bool bNonDriveSkidOn = true;
static const float fSkiddingFactor = 1.0f;
static const float fSpinningFactor = 1.0f;
static const float fLockedFactor = 1.2f;
static const int16 AE_VEHICLE_RAIN_MAX_COUNT = 3;
static const float AE_AIRCRAFT_FRONT_TO_REAR_LEAKAGE = 0.67f;
static const float AE_DUMMY_APACHE_VOLUME = 6.0f;
static const int32 AE_MIN_STALL_SHORT_PLAYING_TIME = 25;
static const int32 AE_MAX_STALL_SHORT_PLAYING_TIME = 75;
static const int32 AE_MIN_STALL_LONG_PLAYING_TIME = 175;
static const int32 AE_MAX_STALL_LONG_PLAYING_TIME = 250;
static const int32 AE_MIN_STALL_SHORT_SILENT_TIME = 75;
static const int32 AE_MAX_STALL_SHORT_SILENT_TIME = 175;
static const int32 AE_MIN_STALL_LONG_SILENT_TIME = 400;
static const int32 AE_MAX_STALL_LONG_SILENT_TIME = 410;
static const int16 AE_MAX_STALL_COUNT = 15;
static const float AE_STALL_SHORT_ON_PROB = 0.85f;
static const float AE_STALL_SHORT_OFF_PROB = 0.95f;
static const float AE_STALLED_FREQ_FACTOR_STALLED = 0.8f;
static const float AE_STALLED_VOLUME_STALLED = -12.0f;
static const float AE_STALLED_FREQ_FACTOR_FIRE = 0.8f;
static const float AE_STALLED_VOLUME_FIRE = -18.0f;
static const float AE_STALLED_FREQ_FACTOR_PIPESBURST = 0.85f;
static const float AE_STALLED_VOLUME_PIPESBURST = -12.0f;
static const float AE_STALLED_FREQ_FACTOR_OVERHEAT = 0.9f;
static const float AE_STALLED_VOLUME_OVERHEAT = -9.0f;
static const float AE_STALLED_FREQ_FACTOR_RADBURST = 0.95f;
static const float AE_STALLED_VOLUME_RADBURST = -6.0f;
static const float AE_DAMAGED_HELI_FREQ = 0.75f;
static const float AE_DAMAGED_HELI_FREQ_VARIANCE = 0.1f;
static float fPlaneVol[3][2] = {{0.0f, 0.0f}, {0.15f, 0.3f}, {1.0001f, 1.0f}};
static float fHeliFreq[5][2] = {{0.0f, 0.0f}, {0.15f, 0.0f}, {0.38f, 0.6f}, {0.63f, 1.0f}, {1.0001f, 1.0f}};
static float fHeliVol[5][2] = {{0.0f, 0.0f}, {0.15f, 0.0f}, {0.38f, 0.4f}, {0.63f, 0.7f}, {1.0001f, 1.0f}};
static const float AE_RAIN_ON_CAR_OFFSET = 0.0f;
static const float AE_LEARJET_FRONT_MAX_VOL = 8.0f;
static const float AE_LEARJET_REAR_MAX_VOL = 8.0f;
static const float AE_LEARJET_THRUST_MAX_VOL = 0.0f;
static float AE_LEARJET_DISTANT_MAX_VOL = AE_VOLUME_SILENT;
static const float AE_HARRIER_FRONT_MAX_VOL = 8.0f;
static const float AE_HARRIER_REAR_MAX_VOL = 8.0f;
static const float AE_HARRIER_THRUST_MAX_VOL = 0.0f;
static float AE_HARRIER_DISTANT_MAX_VOL = AE_VOLUME_SILENT;
static const float AE_JUMBO_FRONT_MAX_VOL = 20.0f;
static const float AE_JUMBO_REAR_MAX_VOL = 20.0f;
static const float AE_JUMBO_THRUST_MAX_VOL = 6.0f;
static const float AE_JUMBO_DISTANT_MAX_VOL = -8.0f;
static const float AE_ANDROM_FRONT_MAX_VOL = 8.0f;
static const float AE_ANDROM_REAR_MAX_VOL = 8.0f;
static const float AE_ANDROM_THRUST_MAX_VOL = 0.0f;
static const float AE_ANDROM_DISTANT_MAX_VOL = -12.0f;
static const float AE_RELATIVE_BIKE_TYRE_VOL = -8.0f;
static const float AE_RELATIVE_BIKE_SPROCKET_VOL = -15.0f;
static const float AE_HORN_DOPPLER = 0.17f;
static const float AE_SIREN_DOPPLER = 0.25f;
static const float AE_BIKE_BELL_VOLUME_DEC = 1.5f;
static const float AE_MAX_BOAT_FREQ_OUT_OF_WATER = 1.3f;
static float AE_BOAT_FREQ_RANGE_OUT_OF_WATER = AE_MAX_BOAT_FREQ_OUT_OF_WATER - 0.6f;
static const float AE_BOAT_ANGLE_FREQ_FACTOR = 0.1f;
static const float AE_WATER_SKIM_VOLUME = 3.0f;
static const float AE_WATER_SKIM_VOLUME_SEAPLANE = 12.0f;
static const float AE_BOAT_ROLL_OFF = 3.5f;
static const float AE_BOAT_DISTANT_ROLL_OFF = 5.0f;
static const float AE_WATER_SKIM_ROLL_OFF = 2.5f;
static const float AE_UNDER_WATER_FREQ_SCALING = 0.185f;
static const float AE_UNDER_WATER_VOLUME_INCREASE = 6.0f;
static const float AE_TRAIN_DISTANT_ROLL_OFF = 4.5f;
static const float AE_TRAIN_BRAKE_ROLL_OFF = 3.5f;
static const float AE_TRAIN_ENGINE_ROLL_OFF = 4.5f;
static const float AE_TRAIN_TRACK_ROLL_OFF = 4.5f;
static const float AE_TRAIN_MAX_FREQ = 1.2f;
static const float AE_TRAIN_MIN_FREQ = 0.8f;
static float AE_TRAIN_FREQ_RANGE = AE_TRAIN_MAX_FREQ - AE_TRAIN_MIN_FREQ;
static const float AE_TRAIN_ENGINE_MIN_VOLUME = 0.0f;
static const float AE_RC_AIRCRAFT_MAX_VOL = 0.0f;
static const float AE_TRAIN_ENGINE_MAX_VOLUME = 9.0f;
static const float AE_TRAIN_ENGINE_PLAYER_VOLUME_BOOST = 3.0f;
static const float AE_TRAIN_TRACK_VOLUME = 6.0f;
static const float AE_TRAM_ENGINE_ROLL_OFF = 4.0f;
static const float AE_TRAM_TRACK_ROLL_OFF = 5.0f;
static const float AE_TRAM_MAX_FREQ = 1.1f;
static const float AE_TRAM_MIN_FREQ = 0.9f;
static float AE_TRAM_FREQ_RANGE = AE_TRAM_MAX_FREQ - AE_TRAM_MIN_FREQ;
static const float AE_TRAM_TRACK_MAX_FREQ = 1.2f;
static const float AE_TRAM_TRACK_MIN_FREQ = 0.8f;
static float AE_TRAM_TRACK_FREQ_RANGE = AE_TRAM_TRACK_MAX_FREQ - AE_TRAM_TRACK_MIN_FREQ;
static const float AE_TRAM_ENGINE_VOLUME = 11.0f;
static const float AE_TRAM_TRACK_VOLUME = 10.0f;
static const float AE_TRAIN_BRAKE_MAX_VOLUME = 9.0f;
static const float AE_TRAIN_BRAKE_MIN_FREQUENCY = 0.68f;
static const float AE_TRAIN_BRAKE_MAX_FREQUENCY = 1.0f;
static float AE_TRAIN_BRAKE_FREQUENCY_RANGE = AE_TRAIN_BRAKE_MAX_FREQUENCY - AE_TRAIN_BRAKE_MIN_FREQUENCY;
static const float AE_TRAIN_PITCH_ON_HILL = -0.6f;
static const float AE_TRAM_PITCH_ON_HILL = -0.35f;
float gfCarriageFrequencyVariations[5] = {1.08f, 0.96f, 1.04f, 0.92f, 1.0f};
static const float AE_RC_HELI_MAX_VOL = -6.0f;
static const float AE_MAX_RC_ANGLE = 0.07f;
static const float AE_RC_CAR_MIN_VOL = -8.0f;
static const float AE_RC_CAR_MAX_VOL = -5.0f;
static const float AE_COMBINE_LOOP_VOL = -12.0f;
static const float AE_COMBINE_MAX_ROTATE_SPEED = 0.2f;
static float fRCCarDummyVolume[4][2] = {{0.0f, AE_VOLUME_SILENT}, {0.05f, -24.0f}, {0.2f, AE_RC_CAR_MIN_VOL}, {1.0f, AE_RC_CAR_MAX_VOL}};
static float fRCCarDummyFrequency[4][2] = {{0.0f, 0.7f}, {0.05f, 0.7f}, {0.2f, 0.9f}, {1.0f, 1.15f}};
static const float AE_HOVERCRAFT_MIN_VOL = -12.0f;
static const float AE_HOVERCRAFT_MAX_VOL = -6.0f;
static float AE_HOVERCRAFT_VOL_RANGE = AE_HOVERCRAFT_MAX_VOL - AE_HOVERCRAFT_MIN_VOL;
static const float AE_HOVERCRAFT_MIN_FREQ = 0.8f;
static const float AE_HOVERCRAFT_MAX_FREQ = 1.15f;
static float AE_HOVERCRAFT_FREQ_RANGE = AE_HOVERCRAFT_MAX_FREQ - AE_HOVERCRAFT_MIN_FREQ;
static const float AE_HOVERCRAFT_ANGLE_FREQ_ADJUST = 0.15f;
static const float AE_GOLFCART_MIN_VOL = -9.0f;
static const float AE_GOLFCART_MAX_VOL = -3.0f;
static const float AE_GOLFCART_MIN_FREQ = 0.85f;
static const float AE_GOLFCART_MAX_FREQ = 1.2f;
static float AE_GOLFCART_FREQ_RANGE = AE_GOLFCART_MAX_FREQ - AE_GOLFCART_MIN_FREQ;
static float fGolfcartDummyVolume[4][2] = {{0.0f, 0.0f}, {0.05f, 0.0f}, {0.1f, 0.5f}, {1.0001f, 1.0f}};
static const float AE_MIN_STEAM_VOL = -24.0f;
static const float AE_MAX_STEAM_VOL = -21.0f;
static float AE_STEAM_VOL_RANGE = AE_MAX_STEAM_VOL - AE_MIN_STEAM_VOL;
static const float AE_MIN_STEAM_FREQ = 0.9f;
static const float AE_MAX_STEAM_FREQ = 1.1f;
static float AE_STEAM_FREQ_RANGE = AE_MAX_STEAM_FREQ - AE_MIN_STEAM_FREQ;
static const float AE_STEAM_ROLL_OFF = 1.0f;
static const float AE_MIN_FUCKED_VOL = -24.0f;
static const float AE_MAX_FUCKED_VOL = -18.0f;
static float AE_FUCKED_VOL_RANGE = AE_MAX_FUCKED_VOL - AE_MIN_FUCKED_VOL;
static const float AE_MIN_FUCKED_FREQ = 0.9f;
static const float AE_MAX_FUCKED_FREQ = 1.2f;
static float AE_FUCKED_FREQ_RANGE = AE_MAX_FUCKED_FREQ - AE_MIN_FUCKED_FREQ;
static const float AE_FUCKED_ROLL_OFF = 2.5f;
static const float AE_NITRO_GAS_MIN_VOLUME = -6.0f;
static const float AE_NITRO_GAS_MAX_VOLUME = 2.0f;
static float AE_NITRO_GAS_VOLUME_RANGE = AE_NITRO_GAS_MAX_VOLUME - AE_NITRO_GAS_MIN_VOLUME;
static const float AE_NITRO_GAS_MIN_FREQ = 0.75f;
static const float AE_NITRO_GAS_MAX_FREQ = 0.84f;
static float AE_NITRO_GAS_FREQ_RANGE = AE_NITRO_GAS_MAX_FREQ - AE_NITRO_GAS_MIN_FREQ;
static const float AE_NITRO_THRUST_MIN_VOLUME = -36.0f;
static const float AE_NITRO_THRUST_MAX_VOLUME = -9.0f;
static float AE_NITRO_THRUST_VOLUME_RANGE = AE_NITRO_THRUST_MAX_VOLUME - AE_NITRO_THRUST_MIN_VOLUME;
static const float AE_NITRO_THRUST_MIN_FREQ = 0.8f;
static const float AE_NITRO_THRUST_MAX_FREQ = 1.0f;
static float AE_NITRO_THRUST_FREQ_RANGE = AE_NITRO_THRUST_MAX_FREQ - AE_NITRO_THRUST_MIN_FREQ;
static const float AE_NITRO_RATIO_MAX_INC = 0.075f;
static const float AE_NITRO_RATIO_MAX_DEC = 0.085f;
static const float AE_MOVING_PART_INC = 0.2f;
static const float AE_MOVING_PART_DEC = 0.2f;
static const float AE_MAX_MOVING_PART_SPEED = 30.0f;
static const float AE_MOVING_PART_FORKLIFT_UP_VOLUME = -6.0f;
static const float AE_MOVING_PART_FORKLIFT_DOWN_VOLUME = -18.0f;
static const float AE_MOVING_PART_FORKLIFT_UP_FREQ = 1.0f;
static const float AE_MOVING_PART_FORKLIFT_DOWN_FREQ = 0.8f;
static const float AE_MOVING_PART_PACKER_UP_VOLUME = 9.0f;
static const float AE_MOVING_PART_PACKER_DOWN_VOLUME = 3.0f;
static const float AE_MOVING_PART_PACKER_UP_FREQ = 1.0f;
static const float AE_MOVING_PART_PACKER_DOWN_FREQ = 0.8f;
static const float AE_MOVING_PART_DOZER_UP_VOLUME = 6.0f;
static const float AE_MOVING_PART_DOZER_DOWN_VOLUME = 2.0f;
static const float AE_MOVING_PART_DOZER_UP_FREQ = 1.1f;
static const float AE_MOVING_PART_DOZER_DOWN_FREQ = 0.9f;
static const float AE_MOVING_PART_DUMPER_UP_VOLUME = 20.0f;
static const float AE_MOVING_PART_DUMPER_DOWN_VOLUME = 14.0f;
static const float AE_MOVING_PART_DUMPER_UP_FREQ = 1.1f;
static const float AE_MOVING_PART_DUMPER_DOWN_FREQ = 0.9f;
static const float AE_MOVING_PART_ANDROM_UP_VOLUME = 24.0f;
static const float AE_MOVING_PART_ANDROM_DOWN_VOLUME = 21.0f;
static const float AE_MOVING_PART_ANDROM_UP_FREQ = 1.0f;
static const float AE_MOVING_PART_ANDROM_DOWN_FREQ = 0.8f;

tDummyEngineSlot CAEVehicleAudioEntity::s_DummyEngineSlots[10];
tVehicleAudioSettings* CAEVehicleAudioEntity::s_pVehicleAudioSettingsForRadio;
int16 CAEVehicleAudioEntity::s_NextDummyEngineSlot;
bool CAEVehicleAudioEntity::s_HelicoptorsDisabled;
CPlayerPed* CAEVehicleAudioEntity::s_pPlayerDriver;
CVehicle* CAEVehicleAudioEntity::s_pPlayerAttachedForRadio;

void CAEVehicleAudioEntity::StaticInitialise()
{
    int16 i;

    for (i = 0; i < 10; i++)
    {
        s_DummyEngineSlots[i].BankId = -1;
        s_DummyEngineSlots[i].NumberOfUsers = 0;
    }

    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_APACHE_D, SND_BANK_SLOT_COP_HELI);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN);

    s_pVehicleAudioSettingsForRadio = NULL;
    s_pPlayerAttachedForRadio = NULL;
    s_pPlayerDriver = NULL;
    s_NextDummyEngineSlot = 0;
    s_HelicoptorsDisabled = false;
}

CAEVehicleAudioEntity::CAEVehicleAudioEntity()
{
    m_bInitialised = FALSE;
    m_pGameEntity = NULL;
}

void CAEVehicleAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, float fParam1)
{
    CAESound LocalSound;
    int16 SoundID;
    float fEventVolume;
    float fVolume;
    float fRatio;
    int16 nStartPercent = 0;
    float fFrequency;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;
    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        return;
    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS))
        return;

    static const float AE_BOUNCE_VOL = -3.0f;
    static const float AE_HYDRAULIC_VOL = -6.0f;
    static const float AE_TRIGGER_VOL = 0.0f;
    static const float AE_HYDRAULIC_ON_VOL = 0.0f;
    static const float AE_HYDRAULIC_OFF_VOL = -6.0f;

    switch (AudioEvent)
    {
        case AUDIO_EVENT_CAR_BONNET_OPEN:
        case AUDIO_EVENT_CAR_BOOT_OPEN:
        case AUDIO_EVENT_CAR_FRONT_LEFT_DOOR_OPEN:
        case AUDIO_EVENT_CAR_FRONT_RIGHT_DOOR_OPEN:
        case AUDIO_EVENT_CAR_REAR_LEFT_DOOR_OPEN:
        case AUDIO_EVENT_CAR_REAR_RIGHT_DOOR_OPEN:
            switch (m_VehicleAudioSetting.DoorType)
            {
                case 4:
                    SoundID = SND_GENRL_VEHICLE_GEN_OPVAN;
                    break;
                case 0:
                    SoundID = SND_GENRL_VEHICLE_GEN_OPLIGHT;
                    break;
                case 1:
                    SoundID = SND_GENRL_VEHICLE_GEN_OPOLD;
                    break;
                case 2:
                default:
                    SoundID = SND_GENRL_VEHICLE_GEN_OPNEW;
                    break;
                case 3:
                    SoundID = SND_GENRL_VEHICLE_GEN_OTRUCK;
                    break;
            }
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_CAR_BONNET_OPEN];
            LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SoundID, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetFrequencyVariance(0.02f);
            AESoundManager.RequestNewSound(&LocalSound);
            break;
        case AUDIO_EVENT_CAR_BONNET_CLOSE:
        case AUDIO_EVENT_CAR_BOOT_CLOSE:
        case AUDIO_EVENT_CAR_FRONT_LEFT_DOOR_CLOSE:
        case AUDIO_EVENT_CAR_FRONT_RIGHT_DOOR_CLOSE:
        case AUDIO_EVENT_CAR_REAR_LEFT_DOOR_CLOSE:
        case AUDIO_EVENT_CAR_REAR_RIGHT_DOOR_CLOSE:
            switch (m_VehicleAudioSetting.DoorType)
            {
                case 4:
                    SoundID = SND_GENRL_VEHICLE_GEN_CLVAN;
                    break;
                case 0:
                    SoundID = SND_GENRL_VEHICLE_GEN_CLLIGHT;
                    break;
                case 1:
                    SoundID = SND_GENRL_VEHICLE_GEN_CLOLD;
                    break;
                case 2:
                default:
                    SoundID = SND_GENRL_VEHICLE_GEN_CLNEW;
                    break;
                case 3:
                    SoundID = SND_GENRL_VEHICLE_GEN_CTRUCK;
                    break;
            }
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_CAR_BONNET_CLOSE];
            LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SoundID, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetFrequencyVariance(0.02f);
            AESoundManager.RequestNewSound(&LocalSound);
            break;
        case AUDIO_EVENT_TYRE_BURST:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_TYRE_BURST];
            LocalSound.Initialise(SND_BANK_SLOT_BULLET_HITS, SND_GENRL_BULLET_HITS_BLOWOUT, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            AESoundManager.RequestNewSound(&LocalSound);
            break;
        case AUDIO_EVENT_WINDSCREEN_SHATTER:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WINDSCREEN_SHATTER];
            LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WINDSCREEN, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            AESoundManager.RequestNewSound(&LocalSound);
            break;
        case AUDIO_EVENT_LIGHT_SMASH:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_LIGHT_SMASH];
            LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_HEADLIGHT, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            AESoundManager.RequestNewSound(&LocalSound);
            break;
        case AUDIO_EVENT_BONNET_FLUBBER_FLUBBER:
            break;
        case AUDIO_EVENT_BOAT_HIT_WAVE:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_BOAT_HIT_WAVE];
            if (CTimer::GetTimeInMilliseconds() < m_TimeSplashLastTriggered + AE_SPLASH_REPEAT_TIME)
                return;
            if (fParam1 < AE_MIN_WAVE_STRENGTH)
                return;
            fRatio = fParam1 / AE_MAX_WAVE_STRENGTH;
            fRatio = MAX(0.0f, MIN(fRatio, 1.0f));
            if (fRatio > 0.00001f && CWeather::UnderWaterness < 0.5f)
            {
                fVolume = 20.0f * CAEAudioUtility::AudioLog10(fRatio) + AE_VOLUME_TWEAK + fEventVolume;
                LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_SPLASH_END, this, m_pGameEntity->GetPosition(), fVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                AESoundManager.RequestNewSound(&LocalSound);
                m_TimeSplashLastTriggered = CTimer::GetTimeInMilliseconds();
            }
            break;
        case AUDIO_EVENT_TRAIN_CLACK:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_TRAIN_CLACK];
            if (m_DummySlot == -1)
                return;
            if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
                return;
            SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_TRAIN_D_TRACK_JOIN_3, SND_GENRL_TRAIN_D_TRACK_JOIN_5);
            LocalSound.Initialise(m_DummySlot, SoundID, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetRelativeFrequency(1.0f);
            LocalSound.SetFrequencyVariance(0.1f);
            LocalSound.SetRollOffFactor(2.0f);
            AESoundManager.RequestNewSound(&LocalSound);
            break;
        case AUDIO_EVENT_PED_CRUNCH:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_PED_CRUNCH];
            switch (m_VehicleAudioSetting.VehicleAudioType)
            {
                case AE_BIKE:
                    fEventVolume -= 3.0f;
                    break;
                case AE_BMX:
                    fEventVolume -= 6.0f;
                    break;
            }
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
            {
                if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_PED_CRUNCH, this))
                {
                    nStartPercent = 40;
                    fFrequency = 0.8f;
                }
                else
                {
                    nStartPercent = 0;
                    fFrequency = 0.94f;
                }
                LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_COLCARPED, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRelativeFrequency(fFrequency);
                LocalSound.SetFrequencyVariance(0.060000002f);
                LocalSound.SetRollOffFactor(1.5f);
                LocalSound.SetEnvironment(SOUND_START_PERCENTAGE);
                LocalSound.SetPlayTime(nStartPercent);
                LocalSound.SetAudioEvent(AUDIO_EVENT_PED_CRUNCH);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_PED_KNOCK_DOWN:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_PED_KNOCK_DOWN];
            switch (m_VehicleAudioSetting.VehicleAudioType)
            {
                case AE_BIKE:
                    fEventVolume -= 3.0f;
                    break;
                case AE_BMX:
                    fEventVolume -= 6.0f;
                    break;
            }
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
            {
                LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_COLSOLIDWOOD, this, m_pGameEntity->GetPosition(), (fEventVolume - 2.0f), 1.0f, 1.0f, 1.0f, 0,
                                      0, 0.0f, 0);
                LocalSound.SetRelativeFrequency(1.0f);
                LocalSound.SetFrequencyVariance(0.060000002f);
                LocalSound.SetRollOffFactor(1.5f);
                LocalSound.SetEnvironment(SOUND_START_PERCENTAGE);
                LocalSound.SetPlayTime(0);
                LocalSound.SetAudioEvent(AUDIO_EVENT_PED_KNOCK_DOWN);
                AESoundManager.RequestNewSound(&LocalSound);

                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COLCAR01, SND_GENRL_COLLISIONS_COLCAR12);
                LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SoundID, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRelativeFrequency(1.0f);
                LocalSound.SetFrequencyVariance(0.060000002f);
                LocalSound.SetRollOffFactor(1.5f);
                LocalSound.SetEnvironment(SOUND_START_PERCENTAGE);
                LocalSound.SetPlayTime(55);
                LocalSound.SetAudioEvent(AUDIO_EVENT_PED_KNOCK_DOWN);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_PED_DRIVE_OVER:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_PED_DRIVE_OVER];
            switch (m_VehicleAudioSetting.VehicleAudioType)
            {
                case AE_BIKE:
                    fEventVolume -= 3.0f;
                    break;
                case AE_BMX:
                    fEventVolume -= 6.0f;
                    break;
            }
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
            {
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_GORE_SPLAT1, SND_GENRL_COLLISIONS_GORE_SPLAT3);
                LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SoundID, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRelativeFrequency(1.0f);
                LocalSound.SetFrequencyVariance(0.060000002f);
                LocalSound.SetRollOffFactor(1.5f);
                LocalSound.SetEnvironment(SOUND_START_PERCENTAGE);
                LocalSound.SetPlayTime(nStartPercent);
                LocalSound.SetAudioEvent(AUDIO_EVENT_PED_KNOCK_DOWN);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_PED_BOUNCE:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_PED_BOUNCE];
            switch (m_VehicleAudioSetting.VehicleAudioType)
            {
                case AE_BIKE:
                    fEventVolume -= 3.0f;
                    break;
                case AE_BMX:
                    fEventVolume -= 6.0f;
                    break;
            }
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
            {
                LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_COLGRASS, this, m_pGameEntity->GetPosition(), (fEventVolume - 2.0f), 1.0f, 1.0f, 1.0f, 0, 0,
                                      0.0f, 0);
                LocalSound.SetRelativeFrequency(1.0f);
                LocalSound.SetFrequencyVariance(0.060000002f);
                LocalSound.SetRollOffFactor(1.5f);
                LocalSound.SetEnvironment(SOUND_START_PERCENTAGE);
                LocalSound.SetPlayTime(0);
                LocalSound.SetAudioEvent(AUDIO_EVENT_PED_BOUNCE);
                AESoundManager.RequestNewSound(&LocalSound);

                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COLCAR01, SND_GENRL_COLLISIONS_COLCAR12);
                LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SoundID, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRelativeFrequency(1.0f);
                LocalSound.SetFrequencyVariance(0.060000002f);
                LocalSound.SetRollOffFactor(1.5f);
                LocalSound.SetEnvironment(SOUND_START_PERCENTAGE);
                LocalSound.SetPlayTime(25);
                LocalSound.SetAudioEvent(AUDIO_EVENT_PED_BOUNCE);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_NITRO_IGNITION:
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
            {
                fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_NITRO_IGNITION];
                if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_NITRO_IGNITION, this))
                {
                    LocalSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_TRIGGER, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    LocalSound.SetRelativeFrequency(0.89f);
                    LocalSound.SetFrequencyVariance(0.03f);
                    LocalSound.SetRollOffFactor(2.0f);
                    LocalSound.SetEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
                    LocalSound.RegisterWithPhysicalEntity(m_pGameEntity);
                    LocalSound.SetAudioEvent(AUDIO_EVENT_NITRO_IGNITION);
                    AESoundManager.RequestNewSound(&LocalSound);
                }
            }
            break;
        case AUDIO_EVENT_START_ENGINE:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_START_ENGINE];
            LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_GENERIC_START, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f,
                                  0);
            LocalSound.SetFrequencyVariance(0.05f);
            LocalSound.SetRollOffFactor(2.0f);
            LocalSound.SetAudioEvent(AUDIO_EVENT_START_ENGINE);
            AESoundManager.RequestNewSound(&LocalSound);
            break;
        case AUDIO_EVENT_SUSPENSION_BOUNCE:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_SUSPENSION_BOUNCE];
            fEventVolume += AE_BOUNCE_VOL;
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_SUSPENSION_BOUNCE, this))
            {
                LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_BOUNCE_SUSPENSION, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0,
                                      0.0f, 0);
                LocalSound.SetFrequencyVariance(0.05f);
                LocalSound.SetRollOffFactor(2.0f);
                LocalSound.SetAudioEvent(AUDIO_EVENT_SUSPENSION_BOUNCE);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_SUSPENSION_TRIGGER:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_SUSPENSION_TRIGGER];
            fEventVolume += AE_TRIGGER_VOL;
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_SUSPENSION_TRIGGER, this))
            {
                LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_TRIGGER_SUSPENSION, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0,
                                      0.0f, 0);
                LocalSound.SetEnvironment(SOUND_START_PERCENTAGE);
                LocalSound.SetPlayTime(0);
                LocalSound.SetFrequencyVariance(0.05f);
                LocalSound.SetRollOffFactor(2.0f);
                LocalSound.SetAudioEvent(AUDIO_EVENT_SUSPENSION_TRIGGER);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_SUSPENSION_ON:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_SUSPENSION_ON];
            fEventVolume += AE_HYDRAULIC_ON_VOL;
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_SUSPENSION_ON, this))
            {
                LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_TRIGGER_SUSPENSION, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0,
                                      0.0f, 0);
                LocalSound.SetEnvironment(SOUND_START_PERCENTAGE);
                LocalSound.SetPlayTime(0);
                LocalSound.SetFrequencyVariance(0.05f);
                LocalSound.SetRollOffFactor(2.0f);
                LocalSound.SetAudioEvent(AUDIO_EVENT_SUSPENSION_ON);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_SUSPENSION_HYDRAULIC:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_SUSPENSION_HYDRAULIC];
            fEventVolume += AE_HYDRAULIC_VOL;
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_SUSPENSION_HYDRAULIC, this))
            {
                LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_HYDRAULIC_SUSPENSION, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0,
                                      0, 0.0f, 0);
                LocalSound.SetFrequencyVariance(0.05f);
                LocalSound.SetRollOffFactor(2.0f);
                LocalSound.SetAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_SUSPENSION_OFF:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_SUSPENSION_OFF];
            fEventVolume += AE_HYDRAULIC_OFF_VOL;
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_SUSPENSION_OFF, this))
            {
                LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_HYDRAULIC_SUSPENSION, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0,
                                      0, 0.0f, 0);
                LocalSound.SetFrequencyVariance(0.05f);
                LocalSound.SetRollOffFactor(2.0f);
                LocalSound.SetAudioEvent(AUDIO_EVENT_SUSPENSION_OFF);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            break;
        case AUDIO_EVENT_BODY_HARVEST:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_BODY_HARVEST];
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_BODY_HARVEST, this))
            {
                if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HARVESTER_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
                {
                    LocalSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_HARVESTER_P_ZZHARVEST_PED, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0,
                                          0, 0.0f, 0);
                    LocalSound.SetFrequencyVariance(0.05f);
                    LocalSound.SetRollOffFactor(2.0f);
                    LocalSound.SetEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
                    LocalSound.RegisterWithPhysicalEntity(m_pGameEntity);
                    LocalSound.SetAudioEvent(AUDIO_EVENT_BODY_HARVEST);
                    AESoundManager.RequestNewSound(&LocalSound);
                }
            }
            break;
        case AUDIO_EVENT_TRAILER_ATTACH:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_TRAILER_ATTACH];
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_TRAILER_ATTACH, this))
            {
                if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_TRAILER_DETACH, this))
                {
                    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
                    {
                        LocalSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_SAWNOFF_B, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f,
                                              0);
                        LocalSound.SetRelativeFrequency(0.56f);
                        LocalSound.SetFrequencyVariance(0.05f);
                        LocalSound.SetRollOffFactor(2.0f);
                        LocalSound.SetEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
                        LocalSound.RegisterWithPhysicalEntity(m_pGameEntity);
                        LocalSound.SetAudioEvent(AUDIO_EVENT_TRAILER_ATTACH);
                        AESoundManager.RequestNewSound(&LocalSound);
                    }
                }
            }
            break;
        case AUDIO_EVENT_TRAILER_DETACH:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_TRAILER_DETACH];
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_TRAILER_ATTACH, this))
            {
                if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_TRAILER_DETACH, this))
                {
                    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
                    {
                        LocalSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_SAWNOFF_B, this, m_pGameEntity->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f,
                                              0);
                        LocalSound.SetRelativeFrequency(0.5f);
                        LocalSound.SetFrequencyVariance(0.05f);
                        LocalSound.SetRollOffFactor(2.0f);
                        LocalSound.SetEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
                        LocalSound.RegisterWithPhysicalEntity(m_pGameEntity);
                        LocalSound.SetAudioEvent(AUDIO_EVENT_TRAILER_DETACH);
                        AESoundManager.RequestNewSound(&LocalSound);
                    }
                }
            }
            break;
    }
}

void CAEVehicleAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CEntity* pEntity)
{
    float fEventVolume;
    float fBonnetVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
    {
        return;
    }

    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS) && AudioEvent == AUDIO_EVENT_BONNET_FLUBBER_FLUBBER)
    {
        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_BONNET_FLUBBER_FLUBBER];
        if (pEntity)
        {
            fBonnetVolume = GetFlyingMetalVolume((CPhysical*)pEntity);
            ScratchSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_HOOD_FLY, this, pEntity->GetPosition(), (fEventVolume + fBonnetVolume), 1.0f, 1.0f, 1.0f, 0, 0,
                                    0.0f, 0);
            ScratchSound.SetRollOffFactor(0.85f);
            ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
            ScratchSound.RegisterWithPhysicalEntity(pEntity);
            ScratchSound.SetAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER);
            AESoundManager.RequestNewSound(&ScratchSound);
        }
    }
}

void CAEVehicleAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    float fEventVolume;
    float fBonnetVolume;

    if (!pSound)
    {
        return;
    }

    switch (pSound->GetAudioEvent())
    {
        case AUDIO_EVENT_BONNET_FLUBBER_FLUBBER:
            if (pSound->GetpPhysicalEntity())
            {
                fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_BONNET_FLUBBER_FLUBBER];
                fBonnetVolume = GetFlyingMetalVolume((CPhysical*)pSound->GetpPhysicalEntity()) + fEventVolume;
                pSound->SetEmittedVolume(fBonnetVolume);
            }
            return;
        case AUDIO_EVENT_BOAT_HIT_WAVE:
            if (PlayTime == -1)
            {
                return;
            }
            pSound->SetPosition(m_pGameEntity->GetPosition());
            if (CWeather::UnderWaterness >= 0.5f)
            {
                pSound->StopSound();
            }
            break;
    }

    if (PlayTime == -1)
    {
        int16 i;

        // The sound has finished: forget it
        if (pSound == m_SurfaceSoundPtr)
        {
            m_SurfaceSoundPtr = NULL;
        }
        else if (pSound == m_RoadNoiseSoundPtr)
        {
            m_RoadNoiseSoundPtr = NULL;
        }
        else if (pSound == m_FlatTyreSoundPtr)
        {
            m_FlatTyreSoundPtr = NULL;
        }
        else if (pSound == m_ReverseSoundPtr)
        {
            m_ReverseSoundPtr = NULL;
        }
        else if (pSound == m_HornSoundPtr)
        {
            m_HornSoundPtr = NULL;
        }
        else if (pSound == m_SirenSoundPtr)
        {
            m_SirenSoundPtr = NULL;
        }
        else if (pSound == m_FastSirenSoundPtr)
        {
            m_FastSirenSoundPtr = NULL;
        }
        else
        {
            for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            {
                if (pSound == m_EngineSounds[i].SoundPtr)
                {
                    m_EngineSounds[i].SoundPtr = NULL;
                    break;
                }
            }
        }
    }
    else
    {
        if ((m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_PLANE || m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_HELICOPTOR ||
             m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_SEAPLANE) &&
            pSound == m_EngineSounds[AE_SOUND_PLAYER_CRZ].SoundPtr)
        {
            pSound->SetPosition(GetAircraftNearPosition());
        }
        else
        {
            pSound->SetPosition(m_pGameEntity->GetPosition());
        }
    }

    if ((m_VehicleAudioSetting.VehicleAudioType == AE_CAR || m_VehicleAudioSetting.VehicleAudioType == AE_BIKE) && pSound == m_EngineSounds[AE_SOUND_PLAYER_AC].SoundPtr)
    {
        m_ACPlayPositionLastFrame = m_ACPlayPositionThisFrame;
        m_ACPlayPositionThisFrame = PlayTime;
    }
}

int16 CAEVehicleAudioEntity::RequestBankSlot(int16 BankId)
{
    int16 i;
    int16 FreeSlot;
    int16 Slot;

    // Is the bank already loaded in one of the dummy engine slots? If not, is there a slot nobody uses?
    FreeSlot = -1;
    for (i = 0; i < 10; i++)
    {
        if (s_DummyEngineSlots[i].BankId == BankId)
        {
            s_DummyEngineSlots[i].NumberOfUsers++;
            return i + SND_BANK_SLOT_DUMMY_ENGINE_0;
        }

        if (s_DummyEngineSlots[i].NumberOfUsers <= 0)
        {
            FreeSlot = i;
        }
    }

    if (FreeSlot == -1)
    {
        return -1;
    }

    // Take the unused slots in turn
    for (i = 0; i < 10; i++)
    {
        Slot = (s_NextDummyEngineSlot + i) % 10;
        if (s_DummyEngineSlots[Slot].NumberOfUsers <= 0)
        {
            s_DummyEngineSlots[Slot].NumberOfUsers++;
            s_NextDummyEngineSlot = (Slot + 1) % 10;
            FreeSlot = Slot;
            break;
        }
    }

    // a demanded slot's users still hold its sounds, the -1 callback makes them forget
    AESoundManager.CancelSoundsInBankSlot(FreeSlot + SND_BANK_SLOT_DUMMY_ENGINE_0, FALSE);
    AEAudioHardware.LoadSoundBank(BankId, FreeSlot + SND_BANK_SLOT_DUMMY_ENGINE_0);
    s_DummyEngineSlots[FreeSlot].NumberOfUsers = 1;
    s_DummyEngineSlots[FreeSlot].BankId = BankId;

    return FreeSlot + SND_BANK_SLOT_DUMMY_ENGINE_0;
}

void CAEVehicleAudioEntity::StoppedUsingBankSlot(int16 AbsoluteBankSlotId)
{
    int16 BankSlotId = AbsoluteBankSlotId - SND_BANK_SLOT_DUMMY_ENGINE_0;

    if (BankSlotId < 0 || BankSlotId >= 10)
    {
        return;
    }

    if (s_DummyEngineSlots[BankSlotId].NumberOfUsers > 0)
    {
        s_DummyEngineSlots[BankSlotId].NumberOfUsers--;
    }
    else
    {
        s_DummyEngineSlots[BankSlotId].NumberOfUsers = 0;
    }
}

bool CAEVehicleAudioEntity::DoesBankSlotContainThisBank(int16 AbsoluteBankSlotId, int16 DummyEngineBank)
{
    int16 BankSlotId = AbsoluteBankSlotId - SND_BANK_SLOT_DUMMY_ENGINE_0;

    if (BankSlotId < 0 || BankSlotId >= 10)
    {
        return FALSE;
    }

    return s_DummyEngineSlots[BankSlotId].BankId == DummyEngineBank;
}

int16 CAEVehicleAudioEntity::DemandBankSlot(int16 BankId)
{
    int16 i;
    int16 FreeSlot;
    int16 MinUsers;
    int16 MinUsersSlot;

    FreeSlot = RequestBankSlot(BankId);
    if (FreeSlot == -1)
    {
        // No free slot: take the one with the fewest users
        MinUsers = s_DummyEngineSlots[0].NumberOfUsers;
        MinUsersSlot = 0;
        for (i = 1; i < 10; i++)
        {
            if (s_DummyEngineSlots[i].NumberOfUsers < MinUsers)
            {
                MinUsers = s_DummyEngineSlots[i].NumberOfUsers;
                MinUsersSlot = i;
            }
        }

        s_DummyEngineSlots[MinUsersSlot].NumberOfUsers = 0;
        return RequestBankSlot(BankId);
    }

    return FreeSlot;
}

tVehicleAudioSettings* CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio()
{
    return s_pVehicleAudioSettingsForRadio;
}

void CAEVehicleAudioEntity::DisableHelicoptors()
{
    s_HelicoptorsDisabled = TRUE;
}

void CAEVehicleAudioEntity::EnableHelicoptors()
{
    s_HelicoptorsDisabled = FALSE;
}

void CAEVehicleAudioEntity::Initialise(CEntity* pVehicle)
{
    int16 i;

    m_pGameEntity = pVehicle;
    m_bPlayerDriven = FALSE;
    m_bPlayerOnlyAttached = FALSE;
    m_bPlayerDriverAboutToExit = FALSE;
    m_bWreckedVehicle = FALSE;
    m_State = AE_STATE_CAR_OFF;
    m_AudioGear = 0;
    m_CrzCount = 0.0f;
    m_fTickSpeed = 0.0f;
    m_DummySlot = -1;
    m_nRainHitCount = 0;
    m_nStallCounter = 0;
    m_nStalledCount = 0;
    m_nSwapStalledTime = 0;
    m_bSilentStalled = FALSE;
    m_TimeSplashLastTriggered = 0;
    m_TimeBeforeAllowAccelerate = 0;
    m_TimeBeforeAllowCruise = 0;
    m_bNitroOnLastFrame = FALSE;
    m_bHelicoptorDisabled = FALSE;
    m_bHornOn = FALSE;
    m_bFreeWheelLastFrame = FALSE;
    m_bSirenOn = FALSE;
    m_bFastSirenOn = FALSE;

    m_ACPlayPositionThisFrame = -1;
    m_ACPlayPositionLastFrame = -1;
    m_ACPlayPositionWhenStopped = 0;
    m_ACPlayPercentWhenStopped = 0;
    m_FramesAgoACLooped = 0;

    for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
    {
        m_EngineSounds[i].EngineSoundType = i;
        m_EngineSounds[i].SoundPtr = NULL;
    }

    m_SurfaceSoundID = -1;
    m_SurfaceSoundPtr = NULL;
    m_RoadNoiseSoundID = -1;
    m_RoadNoiseSoundPtr = NULL;
    m_FlatTyreSoundID = -1;
    m_FlatTyreSoundPtr = NULL;
    m_ReverseSoundID = -1;
    m_ReverseSoundPtr = NULL;
    m_HornSoundPtr = NULL;
    m_HornVolume = AE_VOLUME_SILENT;
    m_SirenSoundPtr = NULL;
    m_FastSirenSoundPtr = NULL;

    m_CurrentDummyEngineVolume = AE_VOLUME_SILENT;
    m_CurrentDummyEngineFrequency = -1.0f;
    m_CurrentRotorFrequency = -1.0f;
    m_CurrentNitroRatio = -1.0f;
    m_fMovingPartSmoothedSpeed = 0.0f;
    m_fFadeIn = 1.0f;
    m_fFadeOut = 0.0f;

    m_VehicleAudioSetting = GetVehicleAudioSettings(pVehicle->GetModelIndex());
    m_bUsesSiren = ((CVehicle*)pVehicle)->UsesSiren() || CNetVehiclePool::VehicleHasSiren((CVehicle*)pVehicle);

    switch (m_VehicleAudioSetting.RadioType)
    {
        case AE_RADIO_OFF:
            m_VehicleAudioSetting.RadioStation = RS_OFF;
            break;
    }

    m_fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_VEHICLE_SOUND];

    switch (pVehicle->GetModelIndex())
    {
        case MODEL_PIZZABOY:
        case MODEL_CADDY:
        case MODEL_FAGGIO:
        case MODEL_BAGGAGE:
        case MODEL_FORKLIFT:
        case MODEL_VORTEX:
        case MODEL_KART:
        case MODEL_MOWER:
        case MODEL_SWEEPER:
        case MODEL_TUG:
            m_bSingleGear = TRUE;
            break;
        default:
            m_bSingleGear = FALSE;
            break;
    }

    switch (m_VehicleAudioSetting.VehicleAudioType)
    {
        case AE_CAR:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            m_fEventVolume -= AE_DUMMY_VEHICLE_VOLUME_REDUCTION;
            if (!m_bInitialised && m_DummyEngineBank != -1 && m_DummyEngineBank != SND_BANK_GENRL_TEMP_D)
            {
                m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            }
            break;
        case AE_BIKE:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            m_fEventVolume -= AE_DUMMY_VEHICLE_VOLUME_REDUCTION;
            if (!m_bInitialised && m_DummyEngineBank != -1)
            {
                m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            }
            break;
        case AE_BMX:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            if (!m_bInitialised && m_DummyEngineBank != -1)
            {
                m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            }
            break;
        case AE_BOAT:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            if (!m_bInitialised && m_DummyEngineBank != -1 && m_DummyEngineBank != SND_BANK_GENRL_TEMP_D)
            {
                m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            }
            break;
        case AE_AIRCRAFT_HELICOPTOR:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            break;
        case AE_AIRCRAFT_PLANE:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            if (m_DummyEngineBank != -1 && !m_bInitialised)
            {
                m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            }
            break;
        case AE_AIRCRAFT_SEAPLANE:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            break;
        case AE_ONE_GEAR:
            return;
        case AE_TRAIN:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            if (!m_bInitialised && m_DummyEngineBank != -1 && m_DummyEngineBank != SND_BANK_GENRL_TEMP_D)
            {
                m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            }
            break;
        case AE_SPECIAL:
            m_DummyEngineBank = m_VehicleAudioSetting.DummyBank;
            m_PlayerEngineBank = m_VehicleAudioSetting.PlayerBank;
            m_fEventVolume -= AE_DUMMY_VEHICLE_VOLUME_REDUCTION;
            if (!m_bInitialised && m_DummyEngineBank != -1)
            {
                m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            }
            break;
        default:
            return;
    }

    m_bInitialised = TRUE;
}

void CAEVehicleAudioEntity::Terminate()
{
    int16 i;

    if (!m_bInitialised)
    {
        return;
    }

    for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
    {
        if (m_EngineSounds[i].SoundPtr)
        {
            m_EngineSounds[i].SoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
            m_EngineSounds[i].SoundPtr->StopSound();
            m_EngineSounds[i].SoundPtr = NULL;
        }
    }

    PlaySkidSound(-1, 1.0f, AE_VOLUME_SILENT);
    PlayTrainBrakeSound(-1, 1.0f, AE_VOLUME_SILENT);

    if (m_SurfaceSoundPtr)
    {
        m_SurfaceSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_SurfaceSoundPtr->StopSound();
        m_SurfaceSoundPtr = NULL;
        m_SurfaceSoundID = -1;
    }

    if (m_RoadNoiseSoundPtr)
    {
        m_RoadNoiseSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_RoadNoiseSoundPtr->StopSound();
        m_RoadNoiseSoundPtr = NULL;
        m_RoadNoiseSoundID = -1;
    }

    if (m_FlatTyreSoundPtr)
    {
        m_FlatTyreSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_FlatTyreSoundPtr->StopSound();
        m_FlatTyreSoundPtr = NULL;
        m_FlatTyreSoundID = -1;
    }

    if (m_ReverseSoundPtr)
    {
        m_ReverseSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_ReverseSoundPtr->StopSound();
        m_ReverseSoundPtr = NULL;
        m_ReverseSoundID = -1;
    }

    if (m_HornSoundPtr)
    {
        m_HornSoundPtr->StopSoundAndForget();
        m_HornSoundPtr = NULL;
    }

    if (m_SirenSoundPtr)
    {
        m_SirenSoundPtr->StopSoundAndForget();
        m_SirenSoundPtr = NULL;
    }

    if (m_FastSirenSoundPtr)
    {
        m_FastSirenSoundPtr->StopSoundAndForget();
        m_FastSirenSoundPtr = NULL;
    }

    if (m_bPlayerDriven && (!s_pVehicleAudioSettingsForRadio || s_pVehicleAudioSettingsForRadio == &m_VehicleAudioSetting))
    {
        switch (m_VehicleAudioSetting.RadioType)
        {
            case AE_RADIO_NONE:
                break;
            case AE_RADIO_ES:
                AudioEngine.StopRadio(&m_VehicleAudioSetting, FALSE);
                break;
            case AE_RADIO:
            case AE_RADIO_OFF:
                AudioEngine.StopRadio(&m_VehicleAudioSetting, FALSE);
                break;
        }
    }

    if (m_DummySlot != -1)
    {
        if (DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
        {
            StoppedUsingBankSlot(m_DummySlot);
        }
        m_DummySlot = -1;
    }

    m_pGameEntity = NULL;
    m_DummyEngineBank = -1;
    m_PlayerEngineBank = -1;
    m_State = AE_STATE_CAR_OFF;

    const bool bOwnsRadio = s_pVehicleAudioSettingsForRadio == &m_VehicleAudioSetting;
    if (m_bPlayerDriven)
    {
        m_bPlayerDriven = FALSE;
        if (!IsPlayerDriverInAnotherVehicle())
            s_pPlayerDriver = NULL;
    }
    else
        m_bPlayerOnlyAttached = FALSE;
    if (bOwnsRadio)
    {
        s_pPlayerAttachedForRadio = NULL;
        s_pVehicleAudioSettingsForRadio = NULL;
    }

    m_bPlayerDriverAboutToExit = FALSE;
    m_bInitialised = FALSE;
}

CVehicle* CAEVehicleAudioEntity::FindVehicleOfPlayer()
{
    CVehicle* pVehicle;
    CPed* pPlayerPed;

    pVehicle = FindPlayerVehicle(CWorld::PlayerInFocus);
    pPlayerPed = FindPlayerPed();

    if (!pVehicle && pPlayerPed && pPlayerPed->m_pAttachToEntity)
    {
        if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle())
            pVehicle = (CVehicle*)pPlayerPed->m_pAttachToEntity;
    }

    return pVehicle;
}

void CAEVehicleAudioEntity::Service()
{
    ZoneScopedN("CAEVehicleAudioEntity::Service");

    bool bNowPlayerDriven;
    bool bNowPlayerAttached;
    bool bNowPlayerOnlyAttached;
    bool bNowWrecked;
    CVehicle* pVehicle;

    if (!m_bInitialised)
    {
        return;
    }

    pVehicle = (CVehicle*)m_pGameEntity;

    // sa-mp: a remote player's vehicle sounds as an ai one, with a civilian driver and physics status
    CPed* pNetDriver = pNetGame && pVehicle->pDriver && pVehicle->pDriver->IsPlayer() && pVehicle->pDriver != FindPlayerPed() ? pVehicle->pDriver : NULL;
    int32 nSavedPedType = 0, nSavedStatus = 0;
    if (pNetDriver)
    {
        nSavedPedType = pNetDriver->GetPedType();
        nSavedStatus = pVehicle->GetStatus();
        pNetDriver->SetPedType(PEDTYPE_CIVMALE);
        if (nSavedStatus != STATUS_WRECKED)
            pVehicle->SetStatus(STATUS_PHYSICS);
    }

    if (m_bPlayerDriven && s_pPlayerDriver && !m_bPlayerDriverAboutToExit && !s_pPlayerDriver->IsAlive())
    {
        PlayerAboutToExitVehicleAsDriver();
    }

    bNowWrecked = m_pGameEntity->GetStatus() == STATUS_WRECKED;
    if (bNowWrecked && !m_bWreckedVehicle)
    {
        JustWreckedVehicle();
    }
    m_bWreckedVehicle = bNowWrecked;

    if (pVehicle->pDriver && pVehicle->pDriver->IsPlayer())
    {
        bNowPlayerDriven = TRUE;
    }
    else
    {
        bNowPlayerDriven = FALSE;
    }

    bNowPlayerAttached = FindVehicleOfPlayer() == (CVehicle*)m_pGameEntity;
    bNowPlayerOnlyAttached = bNowPlayerAttached && !bNowPlayerDriven;

    if (bNowPlayerDriven && !m_bPlayerDriven)
        JustGotInVehicleAsDriver();
    else if (!bNowPlayerDriven && m_bPlayerDriven)
        JustGotOutOfVehicleAsDriver();

    if ((bNowPlayerOnlyAttached && !m_bPlayerOnlyAttached && !m_bPlayerDriven) || (bNowPlayerDriven && !m_bPlayerDriven && !m_bPlayerOnlyAttached))
    {
        TurnOnRadioForVehicle();
    }

    if (!bNowPlayerDriven && !bNowPlayerAttached && (m_bPlayerDriven || m_bPlayerOnlyAttached))
    {
        TurnOffRadioForVehicle();
    }

    m_bPlayerDriven = bNowPlayerDriven;
    m_bPlayerOnlyAttached = bNowPlayerOnlyAttached;

    ProcessVehicle((CPhysical*)m_pGameEntity);

    if (pNetDriver)
    {
        pNetDriver->SetPedType(nSavedPedType);
        pVehicle->SetStatus(nSavedStatus);
    }
}

void CAEVehicleAudioEntity::ProcessVehicle(CPhysical* pObject)
{
    ZoneScopedN("CAEVehicleAudioEntity::ProcessVehicle");

    cVehicleParams VehicleParams;
    tHandlingData* pHandlingData;

    VehicleParams.pVehicle = (CVehicle*)pObject;
    pHandlingData = VehicleParams.pVehicle->pHandling;
    if (pHandlingData)
        VehicleParams.pTransmission = &pHandlingData->Transmission;
    else
        VehicleParams.pTransmission = NULL;

    VehicleParams.fSpeed = DotProduct(pObject->m_vecMoveSpeed, pObject->GetMatrix().GetForward());

    VehicleParams.nBaseVehicleType = VehicleParams.pVehicle->GetBaseVehicleType();

    // the engine compares speeds 30 hz tick to tick, as at 30 fps: a frame's change is too small at a high frame rate
    // and leaves it labouring as if up a hill
    if (CTimer::GetTicks30() && (m_VehicleAudioSetting.VehicleAudioType == AE_CAR || m_VehicleAudioSetting.VehicleAudioType == AE_BIKE))
    {
        if (VehicleParams.nBaseVehicleType == VEHICLE_TYPE_CAR)
            ((CAutomobile*)pObject)->fPrevSpeed = m_fTickSpeed;
        else if (VehicleParams.nBaseVehicleType == VEHICLE_TYPE_BIKE)
            ((CBike*)pObject)->fPrevSpeed = m_fTickSpeed;
        m_fTickSpeed = VehicleParams.fSpeed;
    }
    VehicleParams.fTickSpeed = m_fTickSpeed;

    switch (m_VehicleAudioSetting.VehicleAudioType)
    {
        case AE_SPECIAL:
            ProcessSpecialVehicle(VehicleParams);
            break;

        case AE_BOAT:
            ProcessBoatEngine(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            ProcessBoatMovingOverWater(VehicleParams);
            break;

        case AE_TRAIN:
            ProcessTrainTrackSound(VehicleParams);
            if (m_bPlayerDriven)
            {
                ProcessDummyTrainEngine(VehicleParams);
                ProcessPlayerTrainBrakes(VehicleParams);
            }
            else
            {
                ProcessDummyTrainEngine(VehicleParams);
            }
            break;

        case AE_BIKE:
            if (m_bWreckedVehicle == TRUE)
            {
                break;
            }
            UpdateGasPedalAudio(VehicleParams.pVehicle, VehicleParams.nBaseVehicleType);
            ProcessVehicleRoadNoise(VehicleParams);
            ProcessVehicleSkidding(VehicleParams);
            ProcessVehicleSirenAlarmHorn(VehicleParams);
            if (m_bPlayerDriven)
            {
                ProcessPlayerVehicleEngine(VehicleParams);
            }
            else
            {
                ProcessDummyVehicleEngine(VehicleParams);
            }
            ProcessEngineDamage(VehicleParams);
            ProcessVehicleFlatTyre(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            break;

        case AE_BMX:
            if (m_bWreckedVehicle == TRUE)
            {
                break;
            }
            UpdateGasPedalAudio(VehicleParams.pVehicle, VehicleParams.nBaseVehicleType);
            ProcessVehicleSkidding(VehicleParams);
            ProcessVehicleSirenAlarmHorn(VehicleParams);
            if (m_bPlayerDriven)
            {
                ProcessPlayerBicycle(VehicleParams);
            }
            else
            {
                ProcessDummyBicycle(VehicleParams);
            }
            ((CBike*)pObject)->fPrevSpeed = VehicleParams.fSpeed;
            break;

        case AE_AIRCRAFT_PLANE:
            UpdateGasPedalAudio(VehicleParams.pVehicle, VehicleParams.nBaseVehicleType);
            ProcessAircraft(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            ProcessMovingParts(VehicleParams);
            break;

        case AE_AIRCRAFT_HELICOPTOR:
            UpdateGasPedalAudio(VehicleParams.pVehicle, VehicleParams.nBaseVehicleType);
            ProcessAircraft(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            break;

        case AE_AIRCRAFT_SEAPLANE:
            ProcessAircraft(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            ProcessBoatMovingOverWater(VehicleParams);
            break;

        case AE_CAR:
            UpdateGasPedalAudio(VehicleParams.pVehicle, VehicleParams.nBaseVehicleType);
            if (m_bWreckedVehicle == TRUE)
            {
                break;
            }
            ProcessVehicleRoadNoise(VehicleParams);
            if (m_bPlayerDriven)
            {
                ProcessReverseGear(VehicleParams);
            }
            ProcessVehicleSkidding(VehicleParams);
            ProcessVehicleFlatTyre(VehicleParams);
            ProcessVehicleSirenAlarmHorn(VehicleParams);
            if (m_bPlayerDriven)
            {
                ProcessPlayerVehicleEngine(VehicleParams);
            }
            else
            {
                ProcessDummyVehicleEngine(VehicleParams);
            }
            ProcessEngineDamage(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            if (VehicleParams.pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                ProcessNitro(VehicleParams);
            }
            ProcessMovingParts(VehicleParams);
            if (VehicleParams.pVehicle->GetModelIndex() == MODEL_COMBINE)
            {
                ProcessPlayerCombine(VehicleParams);
            }
            break;
    }
}

void CAEVehicleAudioEntity::ProcessDummyVehicleEngine(cVehicleParams& VehicleParams)
{
    float fRatio;
    int16 NewState;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
        {
            return;
        }
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        // Still loading, or another vehicle has taken the slot over
        if (DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
        {
            return;
        }

        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        m_State = AE_STATE_CAR_OFF;
        return;
    }

    if (VehicleParams.pVehicle->m_nVehicleFlags.bEngineOn)
    {
        if (VehicleParams.pTransmission)
            fRatio = CLAMP(CMaths::Abs(VehicleParams.fSpeed / VehicleParams.pTransmission->m_fMaxVelocity), 0.0f, 1.0f);
        else
            fRatio = 0.0f;

        if (m_pGameEntity->GetStatus() == STATUS_ABANDONED)
        {
            fRatio = 0.0f;
        }

        switch (m_State)
        {
            case AE_STATE_CAR_OFF:
            case AE_STATE_DUMMY_ID:
            case AE_CAR_ENGINE_STATE_MAX:
                NewState = fRatio < AE_ENGINE_UPPER_IDLE ? AE_STATE_DUMMY_ID : AE_STATE_DUMMY_CRZ;
                break;
            case AE_STATE_DUMMY_CRZ:
                if (fRatio < AE_ENGINE_LOWER_REV)
                {
                    NewState = AE_STATE_DUMMY_ID;
                }
                else
                {
                    NewState = AE_STATE_DUMMY_CRZ;
                }
                break;
            default:
                NewState = AE_STATE_CAR_OFF;
                break;
        }
    }
    else
    {
        fRatio = 0.0f;
        NewState = AE_STATE_CAR_OFF;
    }

    ProcessDummyStateTransition(NewState, fRatio, VehicleParams);
}

bool CAEVehicleAudioEntity::IsAccInhibited(cVehicleParams& vp)
{
    if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
    {
        return TRUE;
    }

    return vp.ThisBrake > 0 || vp.bHandbrakeOn || vp.fWheelSpin > 5.0f || vp.NumDriveWheelsOnGround == 0;
}

bool CAEVehicleAudioEntity::IsAccInhibitedForLowSpeed(cVehicleParams& vp)
{
    if (m_bSingleGear)
        return false;
    return vp.fSpeed < AE_MIN_ACC_SPEED;
}

bool CAEVehicleAudioEntity::IsAccInhibitedForTime()
{
    return CTimer::GetTimeInMilliseconds() < m_TimeBeforeAllowAccelerate;
}

void CAEVehicleAudioEntity::InhibitAccForTime(uint32 Time)
{
    m_TimeBeforeAllowAccelerate = CTimer::GetTimeInMilliseconds() + Time;
}

bool CAEVehicleAudioEntity::IsCrzInhibitedForTime()
{
    return CTimer::GetTimeInMilliseconds() < m_TimeBeforeAllowCruise;
}

void CAEVehicleAudioEntity::InhibitCrzForTime(uint32 Time)
{
    m_TimeBeforeAllowCruise = CTimer::GetTimeInMilliseconds() + Time;
}

void CAEVehicleAudioEntity::GetAccelAndBrake(cVehicleParams& vp)
{
    if (!s_pPlayerDriver)
    {
        vp.ThisAccel = 0;
        vp.ThisBrake = 0;
        return;
    }

    if (m_bPlayerDriverAboutToExit || !s_pPlayerDriver->IsAlive())
    {
        vp.ThisAccel = 0;
        vp.ThisBrake = 0;
        return;
    }

    CPad* pPad = s_pPlayerDriver->GetPadFromPlayer();
    vp.ThisAccel = pPad->GetAccelerate();
    vp.ThisBrake = pPad->GetBrake();
}

// the full-throttle test is ThisAccel > 150, single-gear cars clamp RealGear to 1, and each state asks
// IsAccInhibitedForLowSpeed twice before the full-throttle test, as the original does
void CAEVehicleAudioEntity::ProcessPlayerVehicleEngine(cVehicleParams& vp)
{
    CVehicle* pVehicle = vp.pVehicle;
    int16 i;
    float fFreq = 1.0f;
    float fVol = AE_VOLUME_SILENT;
    bool bBackwards = FALSE;

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
        return;

    GetAccelAndBrake(vp);

    vp.fAbsSpeed = CMaths::Abs(vp.fSpeed);
    vp.fSpeedRatio = CLAMP(vp.fAbsSpeed / vp.pTransmission->m_fMaxVelocity, 0.0f, 1.0f);
    vp.RealGear = vp.pVehicle->GetCurrentGear();
    vp.bHandbrakeOn = vp.pVehicle->GetIsHandbrakeOn();
#define AE_REVS_RATIO                                                                                                                                                              \
    ((vp.fAbsSpeed - vp.pTransmission->GetGearChangeDownVel(vp.RealGear)) / (vp.pTransmission->GetGearMaxVel(vp.RealGear) - vp.pTransmission->GetGearChangeDownVel(vp.RealGear)))
    vp.fRealRevsRatio = CLAMP(AE_REVS_RATIO, 0.0, 1.0);
#undef AE_REVS_RATIO
    if (vp.RealGear == 0)
        vp.fRealRevsRatio = 0.0f;
    vp.fWheelSpin = pVehicle->m_fWheelSpinForAudio;
    vp.NumGears = vp.pTransmission->m_nNumberOfGears;
    bBackwards = vp.fSpeed < -0.001f;
    if (vp.fSpeed != 0.0f)
        vp.fZOverSpeed = vp.pVehicle->m_vecMoveSpeed.z / vp.fSpeed;
    else
        vp.fZOverSpeed = 0.0f;

    switch (vp.nBaseVehicleType)
    {
        case VEHICLE_TYPE_CAR:
            vp.NumDriveWheelsOnGround = ((CAutomobile*)vp.pVehicle)->m_nDriveWheelsOnGround;
            vp.NumDriveWheelsOnGroundLastFrame = ((CAutomobile*)vp.pVehicle)->m_nDriveWheelsOnGroundLastFrame;
            // the cast only because Automobile.h still declares m_aWheelState as uint32 (Planes.cpp stores 0 in it)
            vp.pWheelState = (tWheelState*)((CAutomobile*)vp.pVehicle)->m_aWheelState;
            vp.fPrevSpeed = ((CAutomobile*)vp.pVehicle)->fPrevSpeed;
            break;
        case VEHICLE_TYPE_BIKE:
            vp.NumDriveWheelsOnGround = ((CBike*)vp.pVehicle)->m_nDriveWheelsOnGround;
            vp.NumDriveWheelsOnGroundLastFrame = ((CBike*)vp.pVehicle)->m_nDriveWheelsOnGroundLastFrame;
            vp.pWheelState = ((CBike*)vp.pVehicle)->m_aWheelState;
            vp.fPrevSpeed = ((CBike*)vp.pVehicle)->fPrevSpeed;
            break;
        default:
            return;
    }

    if (m_bSingleGear)
    {
        vp.RealGear = MIN(vp.RealGear, 1);
        vp.NumGears = 1;
    }

    // The player's engine as a state machine. Each state checks the engine, the direction and the throttle, then
    // starts or updates its loop and picks the next state:
    // - idle (AE_STATE_PLAYER_ID): the idle loop, with no throttle or part throttle;
    // - full acceleration (AE_STATE_PLAYER_AC_FULL): the acceleration loop, which plays once per audio gear;
    //   m_AudioGear counts the gears up each time the loop ends;
    // - cruise (AE_STATE_PLAYER_CRZ): reached when the speed stops rising in a gear below the top one on a steep hill
    //   (or once the gears run out). Its loop builds up with m_CrzCount while the speed holds;
    // - revving (AE_STATE_PLAYER_WHEEL_SPIN): full throttle while acceleration is inhibited (braking, the handbrake,
    //   wheel spin, no drive wheel on the ground) or while going backwards.
    switch (m_State)
    {
        case AE_STATE_CAR_OFF:
            if (!vp.pVehicle->m_nVehicleFlags.bEngineOn)
            {
                for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
                {
                    if (i != AE_SOUND_STEAM)
                        CancelVehicleEngineSound(i);
                }
                m_State = AE_STATE_CAR_OFF;
                break;
            }

            AddAudioEvent(AUDIO_EVENT_START_ENGINE, 0.0f);

            if (bBackwards)
            {
                if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_OFF);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                }
                else
                {
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else if (vp.ThisAccel > 0)
            {
                if (IsAccInhibited(vp) || IsAccInhibitedForLowSpeed(vp))
                {
                    if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                    {
                        CancelVehicleEngineSound(AE_SOUND_PLAYER_OFF);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        RequestNewPlayerCarEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                    }
                    else
                    {
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_ID;
                    }
                }
                else if (IsAccInhibitedForLowSpeed(vp))
                {
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
                else if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    if (vp.RealGear < vp.NumGears && vp.fTickSpeed < vp.fPrevSpeed + AE_ACC_TO_CRZ_SPEED_CHANGE && vp.fZOverSpeed > AE_STEEP_HILL)
                    {
                        vp.pVehicle->m_nVehicleFlags.bAudioChangingGear = TRUE;
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_CRZ, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_CRZ;
                    }
                    else
                    {
                        CancelVehicleEngineSound(AE_SOUND_PLAYER_OFF);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_AC, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_AC_FULL;
                    }
                }
                else
                {
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, 1.0f, AE_VOLUME_SILENT);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else
            {
                RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, 1.0f, AE_VOLUME_SILENT);
                m_State = AE_STATE_PLAYER_ID;
            }
            break;

        case AE_STATE_PLAYER_CRZ:
            if (!vp.pVehicle->m_nVehicleFlags.bEngineOn)
            {
                for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
                    CancelVehicleEngineSound(i);
                m_State = AE_STATE_CAR_OFF;
                break;
            }

            if (bBackwards)
            {
                CancelVehicleEngineSound(AE_SOUND_PLAYER_CRZ);
                m_CrzCount = 0.0f;
                if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                }
                else
                {
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else if (vp.ThisAccel > 0)
            {
                if (IsAccInhibited(vp) || IsAccInhibitedForLowSpeed(vp))
                {
                    m_CrzCount = 0.0f;
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_CRZ);
                    if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                    {
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        RequestNewPlayerCarEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                    }
                    else
                    {
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_ID;
                    }
                }
                else if (IsAccInhibitedForLowSpeed(vp))
                {
                    m_CrzCount = 0.0f;
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_CRZ);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
                else if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    if (vp.fTickSpeed > vp.fPrevSpeed + AE_CRZ_TO_ACC_SPEED_CHANGE && vp.RealGear < vp.NumGears && !IsAccInhibitedForTime() &&
                        !CCullZones::DoExtraAirResistanceForPlayer())
                    {
                        m_CrzCount = 0.0f;
                        CancelVehicleEngineSound(AE_SOUND_PLAYER_CRZ);
                        if (m_bSingleGear)
                            m_AudioGear = 1;
                        else
                            m_AudioGear = MIN(MIN(MAX(vp.RealGear, 1), m_AudioGear), vp.pTransmission->m_nNumberOfGears - 1);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_AC, fFreq, fVol);
                        InhibitCrzForTime(2000);
                        m_State = AE_STATE_PLAYER_AC_FULL;
                    }
                    else
                    {
                        // per 30 hz tick, as the frames it counted at 30 fps
                        float fTicks = (float)CTimer::GetTicks30();
                        if (vp.fTickSpeed > vp.fPrevSpeed - AE_ACC_FOR_CRZ_COUNT)
                            m_CrzCount = MIN(m_CrzCount + fTicks, AE_CRZ_MODE_FRAMES_TO_MAX_OUT);
                        else
                            m_CrzCount = MAX(m_CrzCount - 0.25f * fTicks, 0.0f);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        UpdateVehicleEngineSound(AE_SOUND_PLAYER_CRZ, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_CRZ;
                    }
                }
                else
                {
                    m_CrzCount = 0.0f;
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_CRZ);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else
            {
                m_CrzCount = 0.0f;
                CancelVehicleEngineSound(AE_SOUND_PLAYER_CRZ);
                fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                m_State = AE_STATE_PLAYER_ID;
            }
            break;

        case AE_STATE_PLAYER_ID:
            if (!vp.pVehicle->m_nVehicleFlags.bEngineOn)
            {
                for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
                    CancelVehicleEngineSound(i);
                m_State = AE_STATE_CAR_OFF;
                break;
            }

            if (bBackwards)
            {
                if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    CancelVehicleEngineSound(AE_SOUND_CAR_ID);
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_OFF);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                }
                else
                {
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    UpdateVehicleEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else if (vp.ThisAccel > 0)
            {
                if (IsAccInhibited(vp) || IsAccInhibitedForLowSpeed(vp))
                {
                    if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                    {
                        CancelVehicleEngineSound(AE_SOUND_CAR_ID);
                        CancelVehicleEngineSound(AE_SOUND_PLAYER_OFF);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        RequestNewPlayerCarEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                    }
                    else
                    {
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        UpdateVehicleEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_ID;
                    }
                }
                else if (IsAccInhibitedForLowSpeed(vp))
                {
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    UpdateVehicleEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
                else if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    if (vp.RealGear < vp.NumGears && vp.fTickSpeed < vp.fPrevSpeed + AE_ACC_TO_CRZ_SPEED_CHANGE && vp.fZOverSpeed > AE_STEEP_HILL)
                    {
                        vp.pVehicle->m_nVehicleFlags.bAudioChangingGear = TRUE;
                        CancelVehicleEngineSound(AE_SOUND_PLAYER_OFF);
                        CancelVehicleEngineSound(AE_SOUND_CAR_ID);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_CRZ, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_CRZ;
                    }
                    else
                    {
                        CancelVehicleEngineSound(AE_SOUND_PLAYER_OFF);
                        CancelVehicleEngineSound(AE_SOUND_CAR_ID);
                        if (m_bSingleGear)
                            m_AudioGear = 1;
                        else
                            m_AudioGear = MIN(MIN(MAX(vp.RealGear, 1), m_AudioGear), vp.pTransmission->m_nNumberOfGears - 1);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_AC, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_AC_FULL;
                    }
                }
                else
                {
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    UpdateVehicleEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else
            {
                fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                UpdateVehicleEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                m_State = AE_STATE_PLAYER_ID;
            }
            break;

        case AE_STATE_PLAYER_AC_FULL:
            if (!vp.pVehicle->m_nVehicleFlags.bEngineOn)
            {
                for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
                    CancelVehicleEngineSound(i);
                m_State = AE_STATE_CAR_OFF;
                break;
            }

            if (bBackwards)
            {
                if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_AC);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                }
                else
                {
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_AC);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else if (vp.ThisAccel > 0)
            {
                if (IsAccInhibited(vp))
                {
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_AC);
                    if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                    {
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        RequestNewPlayerCarEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                    }
                    else
                    {
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_ID;
                    }
                }
                else if (IsAccInhibitedForLowSpeed(vp) || IsAccInhibitedForLowSpeed(vp))
                {
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_AC);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
                else if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    if (vp.RealGear < vp.NumGears && vp.fTickSpeed < vp.fPrevSpeed + AE_ACC_TO_CRZ_SPEED_CHANGE &&
                        (vp.fZOverSpeed > AE_STEEP_HILL || CCullZones::DoExtraAirResistanceForPlayer()) && !IsCrzInhibitedForTime())
                    {
                        vp.pVehicle->m_nVehicleFlags.bAudioChangingGear = TRUE;
                        CancelVehicleEngineSound(AE_SOUND_PLAYER_AC);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_CRZ, fFreq, fVol);
                        InhibitAccForTime(2000);
                        m_State = AE_STATE_PLAYER_CRZ;
                    }
                    else if (JustFinishedAccelerationLoop())
                    {
                        if (m_AudioGear + 2 > vp.NumGears && (vp.RealGear >= vp.NumGears || CCullZones::DoExtraAirResistanceForPlayer()))
                        {
                            m_AudioGear = MIN(m_AudioGear + 1, 5);
                            if (!m_bSingleGear)
                                vp.pVehicle->m_nVehicleFlags.bAudioChangingGear = TRUE;
                            CancelVehicleEngineSound(AE_SOUND_PLAYER_AC);
                            fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                            fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                            RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_CRZ, fFreq, fVol);
                            m_State = AE_STATE_PLAYER_CRZ;
                        }
                        else
                        {
                            m_AudioGear = MIN(m_AudioGear + 1, 5);
                            vp.pVehicle->m_nVehicleFlags.bAudioChangingGear = TRUE;
                            fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                            fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                            UpdateVehicleEngineSound(AE_SOUND_PLAYER_AC, fFreq, fVol);
                            m_State = AE_STATE_PLAYER_AC_FULL;
                        }
                    }
                    else
                    {
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        if (!m_EngineSounds[AE_SOUND_PLAYER_AC].SoundPtr)
                            RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_AC, fFreq, fVol);
                        else
                            UpdateVehicleEngineSound(AE_SOUND_PLAYER_AC, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_AC_FULL;
                    }
                }
                else
                {
                    CancelVehicleEngineSound(AE_SOUND_PLAYER_AC);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else
            {
                CancelVehicleEngineSound(AE_SOUND_PLAYER_AC);
                fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                m_State = AE_STATE_PLAYER_ID;
            }
            break;

        case AE_STATE_PLAYER_WHEEL_SPIN:
            if (!vp.pVehicle->m_nVehicleFlags.bEngineOn)
            {
                for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
                    CancelVehicleEngineSound(i);
                m_State = AE_STATE_CAR_OFF;
                break;
            }

            if (bBackwards)
            {
                if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                    UpdateVehicleEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                }
                else
                {
                    CancelVehicleEngineSound(AE_SOUND_CAR_REV);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else if (vp.ThisAccel > 0)
            {
                if (IsAccInhibited(vp) || IsAccInhibitedForLowSpeed(vp))
                {
                    if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                    {
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_REV);
                        UpdateVehicleEngineSound(AE_SOUND_CAR_REV, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_WHEEL_SPIN;
                    }
                    else
                    {
                        CancelVehicleEngineSound(AE_SOUND_CAR_REV);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                        RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_ID;
                    }
                }
                else if (IsAccInhibitedForLowSpeed(vp))
                {
                    CancelVehicleEngineSound(AE_SOUND_CAR_REV);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
                else if (vp.ThisAccel > AE_FULL_ACCEL_MIN_THRESHOLD)
                {
                    if (vp.RealGear < vp.NumGears && vp.fTickSpeed < vp.fPrevSpeed + AE_ACC_TO_CRZ_SPEED_CHANGE && vp.fZOverSpeed > AE_STEEP_HILL)
                    {
                        vp.pVehicle->m_nVehicleFlags.bAudioChangingGear = TRUE;
                        CancelVehicleEngineSound(AE_SOUND_CAR_REV);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_CRZ);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_CRZ, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_CRZ;
                    }
                    else
                    {
                        CancelVehicleEngineSound(AE_SOUND_CAR_REV);
                        if (m_bSingleGear)
                            m_AudioGear = 1;
                        else
                            m_AudioGear = MIN(MIN(MAX(vp.RealGear, 1), m_AudioGear), vp.pTransmission->m_nNumberOfGears - 1);
                        fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_AC);
                        RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_AC, fFreq, fVol);
                        m_State = AE_STATE_PLAYER_AC_FULL;
                    }
                }
                else
                {
                    CancelVehicleEngineSound(AE_SOUND_CAR_REV);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                    RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                    fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                    RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                    m_State = AE_STATE_PLAYER_ID;
                }
            }
            else
            {
                CancelVehicleEngineSound(AE_SOUND_CAR_REV);
                fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_PLAYER_OFF);
                RequestNewPlayerCarEngineSound(AE_SOUND_PLAYER_OFF, fFreq, fVol);
                fFreq = GetFreqForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                fVol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
                RequestNewPlayerCarEngineSound(AE_SOUND_CAR_ID, fFreq, fVol);
                m_State = AE_STATE_PLAYER_ID;
            }
            break;
    }
}

int16 CAEVehicleAudioEntity::RequestNewPlayerCarEngineSound(int16 SoundType, float Frequency, float VehicleRelativeVolume)
{
    CAESound LocalSound;
    float ACStartPercent;
    float Volume;
    float ACRestartRatio;

    if (m_DummySlot == -1)
    {
        return -1;
    }

    switch (SoundType)
    {
        case AE_SOUND_CAR_REV:
        case AE_SOUND_CAR_ID:
            if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
            {
                return -1;
            }
            break;
        case AE_SOUND_PLAYER_CRZ:
        case AE_SOUND_PLAYER_AC:
        case AE_SOUND_PLAYER_OFF:
            if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
            {
                return -1;
            }
            break;
    }

    Volume = VehicleRelativeVolume + m_fEventVolume;

    if (m_EngineSounds[SoundType].SoundPtr && SoundType != AE_SOUND_PLAYER_OFF)
    {
        CancelVehicleEngineSound(SoundType);
    }

    switch (SoundType)
    {
        case AE_SOUND_CAR_REV:
            LocalSound.Initialise(m_DummySlot, AE_DUMMY_CRZ, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetEmittedVolume(Volume);
            LocalSound.SetRelativeFrequency(Frequency);
            LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            LocalSound.SetRollOffFactor(AE_DUMMY_CRZ_ROLL_OFF);
            break;
        case AE_SOUND_CAR_ID:
            LocalSound.Initialise(m_DummySlot, AE_DUMMY_ID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetEmittedVolume(Volume);
            LocalSound.SetRelativeFrequency(Frequency);
            LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            LocalSound.SetRollOffFactor(AE_DUMMY_ID_ROLL_OFF);
            break;
        case AE_SOUND_PLAYER_CRZ:
            LocalSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_CRZ, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetEmittedVolume(Volume);
            LocalSound.SetRelativeFrequency(Frequency);
            LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            LocalSound.SetRollOffFactor(AE_PLAYER_CRZ_ROLL_OFF);
            break;
        case AE_SOUND_PLAYER_AC:
            LocalSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_AC, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetEmittedVolume(Volume);
            LocalSound.SetRelativeFrequency(Frequency);
            LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE);
            LocalSound.SetRollOffFactor(AE_PLAYER_AC_ROLL_OFF);

            m_FramesAgoACLooped = 0;

            if (GetTimeACStopped() + AE_AC_REMEMBER_TIME > CTimer::GetTimeInMilliseconds())
            {
                ACRestartRatio = (float)(CTimer::GetTimeInMilliseconds() - GetTimeACStopped());
                ACRestartRatio = MAX(0.0, MIN(ACRestartRatio, (float)AE_AC_REMEMBER_TIME));
                ACRestartRatio = ACRestartRatio / AE_AC_REMEMBER_TIME;
                ACStartPercent = MAX(0.0f, MIN((1.0f - ACRestartRatio) * GetACPlayPercentWhenStopped(), AE_ACC_MAX_LOOP_RESTART_PERCENT));
                LocalSound.SetPlayTime((int16)ACStartPercent);

                if (ACStartPercent > 10.0f)
                {
                    m_FramesAgoACLooped = AE_MIN_FRAMES_BETWEEN_AC_LOOPS + 1;
                }
            }
            break;
        case AE_SOUND_PLAYER_OFF:
            LocalSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_OFF, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetEmittedVolume(Volume);
            LocalSound.SetRelativeFrequency(Frequency);
            LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            LocalSound.SetRollOffFactor(AE_PLAYER_OFF_ROLL_OFF);
            break;
    }

    m_EngineSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&LocalSound);

    return 0;
}

void CAEVehicleAudioEntity::ProcessDummyStateTransition(int16 NewState, float fRatio, cVehicleParams& vp)
{
    float Volume = AE_VOLUME_SILENT;
    float Frequency = 1.0f;

    if (m_State == AE_STATE_DUMMY_ID)
    {
        if (NewState == 1)
        {
            m_State = AE_STATE_DUMMY_ID;
            m_fFadeIn = MIN(AE_FADE_IN_IDLE_STEP * CTimer::GetTimeStepRatio30() + m_fFadeIn, 1.0f);
            Volume = GetVolumeForDummyIdle(fRatio, m_fFadeIn);
            Frequency = GetFrequencyForDummyIdle(fRatio, m_fFadeIn);
            UpdateVehicleEngineSound(AE_SOUND_CAR_ID, Frequency, Volume);
            m_fFadeOut = MIN(AE_FADE_OUT_REV_STEP * CTimer::GetTimeStepRatio30() + m_fFadeOut, 1.0f);
            if (m_fFadeOut < 0.99)
            {
                Volume = GetVolumeForDummyRev(fRatio, m_fFadeOut);
                Frequency = GetFrequencyForDummyRev(fRatio, m_fFadeOut);
                UpdateVehicleEngineSound(AE_SOUND_CAR_REV, Frequency, Volume);
            }
            else
                CancelVehicleEngineSound(AE_SOUND_CAR_REV);
        }
        else if (NewState == 2)
        {
            m_State = AE_STATE_DUMMY_CRZ;
            m_fFadeOut = 0.0f;
            Volume = GetVolumeForDummyIdle(fRatio, m_fFadeOut);
            Frequency = GetFrequencyForDummyIdle(fRatio, m_fFadeOut);
            UpdateVehicleEngineSound(AE_SOUND_CAR_ID, Frequency, Volume);
            m_fFadeIn = 0.0f;
            Volume = GetVolumeForDummyRev(fRatio, m_fFadeIn);
            Frequency = GetFrequencyForDummyRev(fRatio, m_fFadeIn);
            StartVehicleEngineSound(AE_SOUND_CAR_REV, Frequency, Volume);
        }
        else
        {
            m_State = AE_SOUND_ENGINE_OFF;
            CancelVehicleEngineSound(AE_SOUND_CAR_ID);
            CancelVehicleEngineSound(AE_SOUND_CAR_REV);
        }
    }
    else if (m_State == AE_STATE_DUMMY_CRZ)
    {
        if (NewState == 1)
        {
            m_State = AE_STATE_DUMMY_ID;
            m_fFadeOut = 0.0f;
            Volume = GetVolumeForDummyRev(fRatio, m_fFadeOut);
            Frequency = GetFrequencyForDummyRev(fRatio, m_fFadeOut);
            UpdateVehicleEngineSound(AE_SOUND_CAR_REV, Frequency, Volume);
            m_fFadeIn = 0.0f;
            Volume = GetVolumeForDummyIdle(fRatio, m_fFadeIn);
            Frequency = GetFrequencyForDummyIdle(fRatio, m_fFadeIn);
            StartVehicleEngineSound(AE_SOUND_CAR_ID, Frequency, Volume);
        }
        else if (NewState == 2)
        {
            m_State = AE_STATE_DUMMY_CRZ;
            m_fFadeIn = MIN(AE_FADE_IN_REV_STEP * CTimer::GetTimeStepRatio30() + m_fFadeIn, 1.0f);
            Volume = GetVolumeForDummyRev(fRatio, m_fFadeIn);
            Frequency = GetFrequencyForDummyRev(fRatio, m_fFadeIn);
            UpdateVehicleEngineSound(AE_SOUND_CAR_REV, Frequency, Volume);
            m_fFadeOut = MIN(AE_FADE_OUT_IDLE_STEP * CTimer::GetTimeStepRatio30() + m_fFadeOut, 1.0f);
            if (m_fFadeOut < 0.99)
            {
                if (m_fFadeOut > 0.65 && m_fFadeOut < 0.75)
                    vp.pVehicle->m_nVehicleFlags.bAudioChangingGear = true;
                Volume = GetVolumeForDummyIdle(fRatio, m_fFadeOut);
                Frequency = GetFrequencyForDummyIdle(fRatio, m_fFadeOut);
                UpdateVehicleEngineSound(AE_SOUND_CAR_ID, Frequency, Volume);
            }
            else
                CancelVehicleEngineSound(AE_SOUND_CAR_ID);
        }
        else
        {
            m_State = AE_SOUND_ENGINE_OFF;
            CancelVehicleEngineSound(AE_SOUND_CAR_REV);
            CancelVehicleEngineSound(AE_SOUND_CAR_ID);
            return;
        }
    }
    else if (m_State == AE_SOUND_ENGINE_OFF || m_State == AE_SOUND_FUCKED)
    {
        if (NewState == 1)
        {
            if (m_State == AE_SOUND_ENGINE_OFF)
                AddAudioEvent(AUDIO_EVENT_START_ENGINE, 0.0f);
            m_State = AE_STATE_DUMMY_ID;
            m_fFadeOut = 1.0f;
            m_fFadeIn = 1.0f;
            Volume = GetVolumeForDummyIdle(fRatio, 1.0f);
            Frequency = GetFrequencyForDummyIdle(fRatio, 1.0f);
            StartVehicleEngineSound(AE_SOUND_CAR_ID, Frequency, Volume);
        }
        else if (NewState == 2)
        {
            if (m_State == AE_SOUND_ENGINE_OFF)
                AddAudioEvent(AUDIO_EVENT_START_ENGINE, 0.0f);
            m_State = AE_STATE_DUMMY_CRZ;
            m_fFadeOut = 1.0f;
            m_fFadeIn = 1.0f;
            Volume = GetVolumeForDummyRev(fRatio, 1.0f);
            Frequency = GetFrequencyForDummyRev(fRatio, 1.0f);
            StartVehicleEngineSound(AE_SOUND_CAR_REV, Frequency, Volume);
        }
        else
            m_State = AE_SOUND_ENGINE_OFF;
    }
    else
        m_State = AE_SOUND_ENGINE_OFF;
}

float CAEVehicleAudioEntity::GetVolumeForDummyIdle(float fRatio, float fFadeRatio)
{
    static float fIdleVolumeChangeUp[5][2] = {{0.0f, 1.0f}, {0.3f, 1.0f}, {0.5f, 1.0f}, {0.7f, 0.707f}, {1.0001f, 0.0f}};
    float fVolume;
    float fRatioRanged;
    float fFadeLinearVolume;
    float fFadeVolume;

    if (m_pGameEntity->GetModelIndex() == MODEL_CADDY)
    {
        return AE_DUMMY_IDLE_MIN_VOL - 30.0f;
    }

    fRatioRanged = MAX(0.0f, MIN(fRatio / AE_ENGINE_UPPER_IDLE, 1.0f));
    fVolume = AE_DUMMY_IDLE_MIN_VOL + fRatioRanged * AE_DUMMY_IDLE_VOL_RANGE;

    if (m_State == AE_STATE_DUMMY_CRZ)
    {
        fFadeLinearVolume = CAEAudioUtility::GetPiecewiseLinear(fFadeRatio, 5, fIdleVolumeChangeUp);
        fFadeVolume = 20.0f * CAEAudioUtility::AudioLog10(fFadeLinearVolume);
    }
    else if (fFadeRatio > 0.99f)
    {
        fFadeVolume = 0.0f;
    }
    else
    {
        fFadeVolume = 10.0f * CAEAudioUtility::AudioLog10(fFadeRatio);
    }

    if (((CVehicle*)m_pGameEntity)->m_nVehicleFlags.bIsDrowning)
    {
        fVolume -= AE_DROWNING_VOLUME_DECREASE;
    }

    if (((CVehicle*)m_pGameEntity)->m_pVehicleBeingTowed)
    {
        fVolume += AE_TOWING_VOLUME_INCREASE;
    }

    return fFadeVolume + m_VehicleAudioSetting.EngineVolumeOffset + fVolume;
}

float CAEVehicleAudioEntity::GetFrequencyForDummyIdle(float fRatio, float fFadeRatio)
{
    static float fIdleFrequencyChangeUp[5][2] = {{0.0f, 1.0f}, {0.3f, 1.0f}, {0.5f, 0.85f}, {0.7f, 0.85f}, {1.0001f, 0.85f}};
    float fFrequency;
    float fRatioRanged;
    float fFadeFreq;

    if (m_pGameEntity->GetModelIndex() == MODEL_CADDY)
    {
        return 1.0f;
    }

    fRatioRanged = MAX(0.0f, MIN(fRatio / AE_ENGINE_UPPER_IDLE, 1.0f));
    fFrequency = AE_DUMMY_IDLE_MIN_FREQ + fRatioRanged * AE_DUMMY_IDLE_FREQ_RANGE;

    if (m_State == AE_STATE_DUMMY_CRZ)
    {
        fFadeFreq = CAEAudioUtility::GetPiecewiseLinear(fFadeRatio, 5, fIdleFrequencyChangeUp);
    }
    else
    {
        fFadeFreq = 1.0f;
    }

    if (((CVehicle*)m_pGameEntity)->m_nVehicleFlags.bIsDrowning)
    {
        fFrequency *= AE_DROWNING_FREQ_FACTOR;
    }

    return fFadeFreq * fFrequency;
}

float CAEVehicleAudioEntity::GetVolumeForDummyRev(float fRatio, float fFadeRatio)
{
    static float fRevVolumeChangeUp[5][2] = {{0.0f, 0.0f}, {0.3f, 0.0f}, {0.5f, 0.707f}, {0.7f, 1.0f}, {1.0001f, 1.0f}};
    float fVolume;
    float fRatioRanged;
    float fFadeLinearVolume;
    float fFadeVolume;

    fRatioRanged = MAX(0.0f, MIN((fRatio - AE_ENGINE_LOWER_REV) / (1.0f - AE_ENGINE_LOWER_REV), 1.0f));
    fVolume = AE_DUMMY_REV_MIN_VOL + fRatioRanged * AE_DUMMY_REV_VOL_RANGE;

    if (m_State == AE_STATE_DUMMY_CRZ)
    {
        if (fFadeRatio > 0.99)
        {
            fFadeVolume = 0.0f;
        }
        else
        {
            fFadeLinearVolume = CAEAudioUtility::GetPiecewiseLinear(fFadeRatio, 5, fRevVolumeChangeUp);
            fFadeVolume = 20.0f * CAEAudioUtility::AudioLog10(fFadeLinearVolume);
        }
    }
    else
    {
        fFadeVolume = 10.0f * CAEAudioUtility::AudioLog10(1.0f - fFadeRatio);
    }

    if (((CVehicle*)m_pGameEntity)->m_nVehicleFlags.bIsDrowning)
    {
        fVolume -= AE_DROWNING_VOLUME_DECREASE;
    }

    if (((CVehicle*)m_pGameEntity)->m_pVehicleBeingTowed)
    {
        fVolume += AE_TOWING_VOLUME_INCREASE;
    }

    return fFadeVolume + m_VehicleAudioSetting.EngineVolumeOffset + fVolume;
}

float CAEVehicleAudioEntity::GetFrequencyForDummyRev(float fRatio, float fFadeRatio)
{
    static float fRevFrequencyChangeUp[5][2] = {{0.0f, 1.0f}, {0.5f, 1.0f}, {0.7f, 1.2f}, {0.85f, 1.0f}, {1.0001f, 1.0f}};
    float fFrequency;
    float fRatioRanged;
    float fFadeFreq;

    fRatioRanged = MAX(0.0f, MIN((fRatio - AE_ENGINE_LOWER_REV) / (1.0f - AE_ENGINE_LOWER_REV), 1.0f));
    fFrequency = AE_DUMMY_REV_MIN_FREQ + fRatioRanged * AE_DUMMY_REV_FREQ_RANGE;

    if (m_State != AE_STATE_DUMMY_CRZ || fFadeRatio > 0.99)
    {
        fFadeFreq = 1.0f;
    }
    else
    {
        fFadeFreq = CAEAudioUtility::GetPiecewiseLinear(fFadeRatio, 5, fRevFrequencyChangeUp);
    }

    if (((CVehicle*)m_pGameEntity)->m_nVehicleFlags.bIsDrowning)
    {
        fFrequency *= AE_DROWNING_FREQ_FACTOR;
    }

    fFrequency *= fFadeFreq;

    return fFrequency;
}

void CAEVehicleAudioEntity::StartVehicleEngineSound(int16 SoundType, float Frequency, float Volume)
{
    CAESound LocalSound;
    int16 SoundId;
    float fRollOff;

    if (m_EngineSounds[SoundType].SoundPtr)
    {
        UpdateVehicleEngineSound(SoundType, Frequency, Volume);
        return;
    }

    Volume = m_fEventVolume + Volume;

    switch (SoundType)
    {
        case AE_SOUND_CAR_ID:
            SoundId = AE_DUMMY_ID;
            fRollOff = AE_DUMMY_ID_ROLL_OFF;
            break;
        case AE_SOUND_CAR_REV:
            SoundId = AE_DUMMY_CRZ;
            fRollOff = AE_DUMMY_CRZ_ROLL_OFF;
            break;
        default:
            return;
    }

    LocalSound.Initialise(m_DummySlot, SoundId, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    LocalSound.SetEmittedVolume(Volume);
    LocalSound.SetRelativeFrequency(Frequency);
    LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    LocalSound.SetRollOffFactor(fRollOff);
    m_EngineSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&LocalSound);
}

void CAEVehicleAudioEntity::CancelVehicleEngineSound(int16 SoundType)
{
    int16 SoundLength = -1;
    float fPlayProportion;

    if (m_EngineSounds[SoundType].SoundPtr)
    {
        SoundLength = m_EngineSounds[SoundType].SoundPtr->GetLength();
    }

    if (SoundType < 0 || SoundType >= AE_SOUND_ENGINE_MAX)
    {
        return;
    }

    if (m_EngineSounds[SoundType].SoundPtr)
    {
        m_EngineSounds[SoundType].SoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, false);
        m_EngineSounds[SoundType].SoundPtr->StopSound();
        m_EngineSounds[SoundType].SoundPtr = NULL;
    }

    if (SoundType == AE_SOUND_PLAYER_AC)
    {
        m_ACPlayPositionWhenStopped = m_ACPlayPositionThisFrame;
        m_TimeACStopped = CTimer::GetTimeInMilliseconds();
        m_ACPlayPositionThisFrame = -1;
        m_ACPlayPositionLastFrame = -1;

        if (SoundLength > 0)
        {
            fPlayProportion = (float)m_ACPlayPositionWhenStopped / (float)SoundLength;
            fPlayProportion = MAX(0.0f, MIN(fPlayProportion, 1.0f));
            m_ACPlayPercentWhenStopped = fPlayProportion * 100.0f;
        }
        else
        {
            m_ACPlayPercentWhenStopped = 0;
        }
    }
}

void CAEVehicleAudioEntity::UpdateVehicleEngineSound(int16 SoundType, float Frequency, float VehicleRelativeVolume)
{
    CAESound* pS;
    float Volume;

    Volume = VehicleRelativeVolume + m_fEventVolume;

    if (m_EngineSounds[SoundType].SoundPtr)
    {
        pS = m_EngineSounds[SoundType].SoundPtr;
        pS->SetRelativeFrequency(Frequency);
        pS->SetEmittedVolume(Volume);
    }
}

void CAEVehicleAudioEntity::JustGotInVehicleAsDriver()
{
    int16 i;

    m_bPlayerDriverAboutToExit = FALSE;

    s_pPlayerDriver = (CPlayerPed*)((CVehicle*)m_pGameEntity)->pDriver;

    if (m_VehicleAudioSetting.VehicleAudioType == AE_CAR || m_VehicleAudioSetting.VehicleAudioType == AE_BIKE)
    {
        m_AudioGear = 0;
        m_CrzCount = 0.0f;

        m_ACPlayPositionThisFrame = -1;
        m_ACPlayPositionLastFrame = -1;

        m_fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_VEHICLE_SOUND];

        if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
            AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, FALSE);

        if (m_DummyEngineBank != -1 && m_PlayerEngineBank != -1)
        {
            if (m_DummySlot == -1)
            {
                m_DummySlot = DemandBankSlot(m_DummyEngineBank);
            }

            if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
                AEAudioHardware.LoadSoundBank(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P);

            if (m_State == AE_STATE_DUMMY_ID && m_DummySlot != -1)
            {
                for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
                {
                    if (i != AE_SOUND_CAR_ID)
                        CancelVehicleEngineSound(i);
                }
                m_State = AE_STATE_PLAYER_ID;
            }
            else
            {
                for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
                    CancelVehicleEngineSound(i);
                m_State = AE_STATE_CAR_OFF;
            }
        }
    }
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_PLANE || m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_HELICOPTOR ||
             m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_SEAPLANE)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);

        if (m_PlayerEngineBank != -1)
        {
            if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
            {
                if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
                    AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, FALSE);
                AEAudioHardware.LoadSoundBank(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P);
            }
        }

        if (m_DummyEngineBank != -1)
        {
            if (m_DummySlot == -1)
            {
                m_DummySlot = DemandBankSlot(m_DummyEngineBank);
            }
        }

        m_CurrentRotorFrequency = -1.0f;
        m_CurrentDummyEngineVolume = AE_VOLUME_SILENT;
    }
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_BMX)
    {
        m_fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_VEHICLE_SOUND];

        if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
            AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, FALSE);

        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);

        if (m_DummySlot == -1)
        {
            m_DummySlot = DemandBankSlot(m_DummyEngineBank);
        }

        if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
            AEAudioHardware.LoadSoundBank(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P);
    }
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_BOAT)
    {
        m_fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_VEHICLE_SOUND];

        if (m_DummySlot == -1)
        {
            m_DummySlot = DemandBankSlot(m_DummyEngineBank);
        }
    }
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_TRAIN)
    {
        m_fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_VEHICLE_SOUND];

        if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
            AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, FALSE);

        if (m_DummySlot == -1)
        {
            m_DummySlot = DemandBankSlot(m_DummyEngineBank);
        }

        if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
            AEAudioHardware.LoadSoundBank(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P);
    }
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_SPECIAL)
    {
        m_fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_VEHICLE_SOUND];

        if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
            AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, FALSE);

        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);

        if (m_DummySlot == -1 && m_DummyEngineBank != -1)
        {
            m_DummySlot = DemandBankSlot(m_DummyEngineBank);
        }

        if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
            AEAudioHardware.LoadSoundBank(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P);
    }
}

void CAEVehicleAudioEntity::JustGotOutOfVehicleAsDriver()
{
    int16 i;

    m_bPlayerDriverAboutToExit = false;

    if (m_VehicleAudioSetting.VehicleAudioType == AE_CAR || m_VehicleAudioSetting.VehicleAudioType == AE_BIKE)
    {
        m_fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_VEHICLE_SOUND] - AE_DUMMY_VEHICLE_VOLUME_REDUCTION;

        m_fFadeIn = 1.0f;
        m_fFadeOut = 1.0f;

        if (m_State == AE_STATE_PLAYER_ID)
        {
            for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            {
                if (i != AE_SOUND_CAR_ID)
                {
                    CancelVehicleEngineSound(i);
                }
            }
            m_State = AE_STATE_DUMMY_ID;
        }
        else
        {
            for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            {
                CancelVehicleEngineSound(i);
            }
            if (m_State != AE_STATE_CAR_OFF)
            {
                m_State = AE_CAR_ENGINE_STATE_MAX;
            }
        }

        PlayReverseSound(-1, 1.0f, AE_VOLUME_SILENT);
        m_AudioGear = 0;
    }
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_PLANE || m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_HELICOPTOR ||
             m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_SEAPLANE)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
        {
            CancelVehicleEngineSound(i);
        }
        m_CurrentRotorFrequency = -1.0f;
        m_CurrentDummyEngineVolume = AE_VOLUME_SILENT;
    }
    // the original tests AE_BMX here and does nothing
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_BMX)
    {
    }
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_TRAIN)
    {
        PlayTrainBrakeSound(-1, 1.0f, AE_VOLUME_SILENT);
    }
    else if (m_VehicleAudioSetting.VehicleAudioType == AE_SPECIAL)
    {
        m_fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_VEHICLE_SOUND] - AE_DUMMY_VEHICLE_VOLUME_REDUCTION;
    }

    if (!IsPlayerDriverInAnotherVehicle())
        s_pPlayerDriver = NULL;
}

// warped straight into another vehicle, which may have been serviced first and set the player statics
bool CAEVehicleAudioEntity::IsPlayerDriverInAnotherVehicle()
{
    return s_pPlayerDriver && s_pPlayerDriver->m_nPedFlags.bInVehicle && s_pPlayerDriver->m_pMyVehicle && s_pPlayerDriver->m_pMyVehicle != m_pGameEntity;
}

void CAEVehicleAudioEntity::TurnOnRadioForVehicle()
{
    s_pPlayerAttachedForRadio = (CVehicle*)((CVehicle*)m_pGameEntity)->pDriver;
    s_pVehicleAudioSettingsForRadio = &m_VehicleAudioSetting;

    switch (m_VehicleAudioSetting.RadioType)
    {
        case AE_RADIO_NONE:
            break;
        case AE_RADIO_ES:
            AudioEngine.StartRadio(&m_VehicleAudioSetting);
            break;
        case AE_RADIO:
        case AE_RADIO_OFF:
            AudioEngine.StartRadio(&m_VehicleAudioSetting);
            break;
    }
}

void CAEVehicleAudioEntity::TurnOffRadioForVehicle()
{
    if (s_pVehicleAudioSettingsForRadio && s_pVehicleAudioSettingsForRadio != &m_VehicleAudioSetting)
        return;

    switch (m_VehicleAudioSetting.RadioType)
    {
        case AE_RADIO_NONE:
            break;
        case AE_RADIO_ES:
            AudioEngine.StopRadio(&m_VehicleAudioSetting, false);
            break;
        case AE_RADIO:
        case AE_RADIO_OFF:
            AudioEngine.StopRadio(&m_VehicleAudioSetting, false);
            break;
    }

    s_pPlayerAttachedForRadio = NULL;
    s_pVehicleAudioSettingsForRadio = NULL;
}

void CAEVehicleAudioEntity::PlayerAboutToExitVehicleAsDriver()
{
    m_bPlayerDriverAboutToExit = true;

    if (m_bPlayerDriven)
    {
        TurnOffRadioForVehicle();
    }
}

void CAEVehicleAudioEntity::DisableHelicoptor()
{
    m_bHelicoptorDisabled = true;
}

void CAEVehicleAudioEntity::EnableHelicoptor()
{
    m_bHelicoptorDisabled = false;
}

void CAEVehicleAudioEntity::JustWreckedVehicle()
{
    int16 i;

    if (m_bPlayerDriven)
    {
        TurnOffRadioForVehicle();
    }

    switch (m_VehicleAudioSetting.VehicleAudioType)
    {
        case AE_CAR:
        case AE_BIKE:
        case AE_BMX:
            for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            {
                CancelVehicleEngineSound(i);
            }
            break;
        case AE_BOAT:
        case AE_AIRCRAFT_HELICOPTOR:
        case AE_AIRCRAFT_PLANE:
        case AE_AIRCRAFT_SEAPLANE:
        case AE_TRAIN:
        case AE_SPECIAL:
            for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            {
                CancelVehicleEngineSound(i);
            }
            break;
    }

    PlaySkidSound(-1, 1.0f, AE_VOLUME_SILENT);

    if (m_SurfaceSoundPtr)
    {
        m_SurfaceSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_SurfaceSoundPtr->StopSound();
        m_SurfaceSoundPtr = NULL;

        m_SurfaceSoundID = -1;
    }

    if (m_RoadNoiseSoundPtr)
    {
        m_RoadNoiseSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_RoadNoiseSoundPtr->StopSound();
        m_RoadNoiseSoundPtr = NULL;

        m_RoadNoiseSoundID = -1;
    }

    if (m_FlatTyreSoundPtr)
    {
        m_FlatTyreSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_FlatTyreSoundPtr->StopSound();
        m_FlatTyreSoundPtr = NULL;

        m_FlatTyreSoundID = -1;
    }

    if (m_ReverseSoundPtr)
    {
        m_ReverseSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_ReverseSoundPtr->StopSound();
        m_ReverseSoundPtr = NULL;

        m_ReverseSoundID = -1;
    }

    if (m_HornSoundPtr)
    {
        m_HornSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_HornSoundPtr->StopSound();
        m_HornSoundPtr = NULL;
    }

    if (m_SirenSoundPtr)
    {
        m_SirenSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_SirenSoundPtr->StopSound();
        m_SirenSoundPtr = NULL;
    }

    if (m_FastSirenSoundPtr)
    {
        m_FastSirenSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_FastSirenSoundPtr->StopSound();
        m_FastSirenSoundPtr = NULL;
    }
}

tVehicleAudioSettings CAEVehicleAudioEntity::GetVehicleAudioSettings(int16 ModelId)
{
    return gVehicleAudioSettings[ModelId - 400];
}

float CAEVehicleAudioEntity::GetFreqForPlayerEngineSound(cVehicleParams& vp, int16 SoundType)
{
    static float GearFreqAdj[6] = {0.4f, 0.22f, 0.13f, 0.075f, 0.0f, -0.075f};
    float Freq;
    float PitchWithHeightAdj = 0.0f;
    float BikePitchAdj = 0.0f;
    bool bBackwards;
    float LeanAngle;

    bBackwards = vp.fSpeed < -0.001f;

    if (vp.fZOverSpeed > 0.0f)
        PitchWithHeightAdj = -(AE_Z_OVER_SPEED_FREQ_RANGE * (MIN(vp.fZOverSpeed, AE_MAX_Z_OVER_SPEED) / AE_MAX_Z_OVER_SPEED));
    else
        PitchWithHeightAdj = AE_Z_OVER_SPEED_FREQ_RANGE * (MAX(vp.fZOverSpeed, AE_MIN_Z_OVER_SPEED) / AE_MIN_Z_OVER_SPEED);

    if (bBackwards)
        PitchWithHeightAdj = -PitchWithHeightAdj;

    PitchWithHeightAdj *= MIN(1.0, vp.fAbsSpeed / vp.pTransmission->GetGearChangeUpVel(1));

    if (m_VehicleAudioSetting.VehicleAudioType == AE_BIKE)
    {
        LeanAngle = ((CBike*)vp.pVehicle)->RideAnimData.m_fLeanAngle;
        BikePitchAdj = ABS(CMaths::Sin(LeanAngle)) * AE_BIKE_ENGINE_MAX_FREQ_LEAN_INCREASE;
        if (((CBike*)vp.pVehicle)->m_nBikeFlags.bPlayerBoost)
            BikePitchAdj += AE_BIKE_ENGINE_FREQ_LEAN_FORWARD_INCREASE;
        BikePitchAdj *= MIN(1.0, vp.fAbsSpeed / vp.pTransmission->GetGearChangeUpVel(1));
    }

    switch (SoundType)
    {
        case AE_SOUND_CAR_REV:
            if (vp.fWheelSpin > 5.0f)
                Freq = AE_PLAYER_REV_BASE_FREQ + (AE_WHEELSPIN_MIN_FREQ + AE_WHEELSPIN_FREQ_RANGE * ((vp.fWheelSpin - 5.0f) / 5.0f));
            else
                Freq = AE_MAX_SLIDE_FREQ * (vp.fWheelSpin / 5.0f) + AE_PLAYER_REV_BASE_FREQ;
            Freq *= 1.0f + PitchWithHeightAdj;
            Freq *= 1.0f + BikePitchAdj;
            break;
        case AE_SOUND_CAR_ID:
            Freq = AE_PLAYER_ID_BASE_FREQ + GetFreqForIdle(vp.fSpeedRatio) * AE_PLAYER_ID_FREQ_RANGE;
            Freq *= 1.0f + PitchWithHeightAdj;
            Freq *= 1.0f + BikePitchAdj;
            if (vp.pVehicle->GetModelIndex() == MODEL_CADDY)
                Freq = 1.0f;
            break;
        case AE_SOUND_PLAYER_CRZ:
            if (m_bSingleGear)
                Freq = AE_MAX_ACC_SLIDE_FREQ * (vp.fWheelSpin / 5.0f) + AE_CRZ_MODE_FREQ_INCREMENT * m_CrzCount + AE_PLAYER_CRZ_SINGLE_GEAR_FREQ;
            else
                Freq = AE_MAX_ACC_SLIDE_FREQ * (vp.fWheelSpin / 5.0f) + AE_CRZ_MODE_FREQ_INCREMENT * m_CrzCount + AE_PLAYER_CRZ_BASE_FREQ;
            Freq *= 1.0f + PitchWithHeightAdj;
            Freq *= 1.0f + BikePitchAdj;
            break;
        case AE_SOUND_PLAYER_AC:
            if (m_bSingleGear)
                Freq = AE_MAX_ACC_SLIDE_FREQ * (vp.fWheelSpin / 5.0f) + AE_PLAYER_AC_SINGLE_GEAR_FREQ;
            else
                Freq = AE_MAX_ACC_SLIDE_FREQ * (vp.fWheelSpin / 5.0f) + GearFreqAdj[m_AudioGear] + AE_PLAYER_AC_BASE_FREQ;
            Freq *= 1.0f + PitchWithHeightAdj;
            Freq *= 1.0f + BikePitchAdj;
            break;
        case AE_SOUND_PLAYER_OFF:
            Freq = AE_PLAYER_OFF_BASE_FREQ + (AE_PLAYER_OFF_FREQ_RANGE * vp.fSpeedRatio);
            Freq *= 1.0f + PitchWithHeightAdj;
            Freq *= 1.0f + BikePitchAdj;
            break;
    }

    if (((CVehicle*)m_pGameEntity)->m_nVehicleFlags.bIsDrowning)
        Freq *= AE_DROWNING_FREQ_FACTOR;

    if (m_bNitroOnLastFrame && m_CurrentNitroRatio <= 1.0f && m_CurrentNitroRatio >= 0.0f)
        Freq *= 1.0f + m_CurrentNitroRatio * AE_NITRO_FREQ_BOOST;

    return Freq;
}

float CAEVehicleAudioEntity::GetFreqForIdle(float fRatio)
{
    static float IdleFreqAdj[5][2] = {{0.0f, 0.0f}, {0.075f, 0.7f}, {0.15f, 1.1f}, {0.25f, 1.25f}, {1.0001f, 1.7f}};
    float fLinearRatio;
    float fFreqShift;
    int16 i;

    for (i = 0; i < 5; i++)
    {
        if (IdleFreqAdj[i][0] > fRatio)
        {
            break;
        }
    }

    if (fRatio > 1.0 || i == 5)
    {
        return IdleFreqAdj[4][1];
    }

    if (fRatio < 0.0f || i == 0)
    {
        return IdleFreqAdj[0][1];
    }

    fLinearRatio = (fRatio - IdleFreqAdj[i - 1][0]) / (IdleFreqAdj[i][0] - IdleFreqAdj[i - 1][0]);

    fFreqShift = IdleFreqAdj[i - 1][1] + fLinearRatio * (IdleFreqAdj[i][1] - IdleFreqAdj[i - 1][1]);

    return fFreqShift;
}

float CAEVehicleAudioEntity::GetVolForPlayerEngineSound(cVehicleParams& vp, int16 SoundType)
{
    float Vol;

    switch (SoundType)
    {
        case AE_SOUND_CAR_REV:
            Vol = AE_PLAYER_REV_BASE_VOL + vp.fRealRevsRatio * AE_PLAYER_REV_VOL_RANGE;
            break;
        case AE_SOUND_CAR_ID:
            if (vp.pVehicle->GetModelIndex() == MODEL_CADDY)
            {
                Vol = AE_PLAYER_ID_BASE_VOL - 30.0f;
            }
            else
            {
                Vol = AE_PLAYER_ID_BASE_VOL + vp.fSpeedRatio * AE_PLAYER_ID_VOL_RANGE;
            }
            break;
        case AE_SOUND_PLAYER_CRZ:
            if (m_bSingleGear)
            {
                Vol = AE_PLAYER_AC_SINGLE_GEAR_VOL;
            }
            else
            {
                Vol = AE_PLAYER_CRZ_BASE_VOL + m_CrzCount * AE_CRZ_MODE_VOL_INCREMENT;
            }
            break;
        case AE_SOUND_PLAYER_AC:
            if (m_bSingleGear)
            {
                Vol = AE_PLAYER_AC_SINGLE_GEAR_VOL;
            }
            else
            {
                Vol = AE_PLAYER_AC_BASE_VOL + AE_PLAYER_AC_GEAR_VOL_OFFSET * m_AudioGear;
            }
            break;
        case AE_SOUND_PLAYER_OFF:
            // the engine-off sound plays at the idle sound's volume
            Vol = GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);
            return Vol;
        default:
            break;
    }

    if (((CVehicle*)m_pGameEntity)->m_nVehicleFlags.bIsDrowning)
    {
        Vol -= AE_DROWNING_VOLUME_DECREASE;
    }

    Vol = m_VehicleAudioSetting.EngineVolumeOffset + Vol;

    if (((CVehicle*)m_pGameEntity)->m_pVehicleBeingTowed)
    {
        Vol += AE_TOWING_VOLUME_INCREASE;
    }

    if (m_bNitroOnLastFrame && m_CurrentNitroRatio <= 1.0f && m_CurrentNitroRatio >= 0.0f)
    {
        Vol += m_CurrentNitroRatio * AE_NITRO_VOLUME_BOOST;
    }

    return Vol;
}

bool CAEVehicleAudioEntity::JustFinishedAccelerationLoop()
{
    if (m_FramesAgoACLooped < AE_MIN_FRAMES_BETWEEN_AC_LOOPS)
    {
        // counts 30 fps frames (333 ms), not frames: at high fps the gear change and its kick on the car
        // came several times an upshift; as at 30 fps
        m_FramesAgoACLooped += (int16)MIN(CTimer::GetTicks30(), (uint32)AE_MIN_FRAMES_BETWEEN_AC_LOOPS);
        return false;
    }

    if (m_ACPlayPositionThisFrame < 0 || m_ACPlayPositionLastFrame < 0)
    {
        return false;
    }

    if (!m_EngineSounds[AE_SOUND_PLAYER_AC].SoundPtr)
    {
        return false;
    }

    if (m_ACPlayPositionThisFrame > m_EngineSounds[AE_SOUND_PLAYER_AC].SoundPtr->m_nLength - AE_TIME_BEFORE_END_TO_STOP_ACC)
    {
        m_FramesAgoACLooped = 0;
        return true;
    }

    return false;
}

void CAEVehicleAudioEntity::PlaySkidSound(int16 SurfaceSoundID, float Frequency, float VehicleRelativeVolume)
{
    CAESound LocalSound;
    float Volume;

    Volume = VehicleRelativeVolume + m_fEventVolume;

    if (m_SurfaceSoundID == SurfaceSoundID)
    {
        if (m_SurfaceSoundID == -1)
            return;
        m_SkidSound.UpdateTwinLoopSound(m_pGameEntity->GetPosition(), Volume, Frequency);
        return;
    }
    if (m_SkidSound.GetCurrentlyInUse())
        m_SkidSound.StopSoundAndForget();
    m_SurfaceSoundID = SurfaceSoundID;
    if (SurfaceSoundID != -1)
    {
        m_SkidSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SurfaceSoundID, SurfaceSoundID + 1, this, 200, 1000, -1, -1);
        m_SkidSound.PlayTwinLoopSound(m_pGameEntity->GetPosition(), Volume, Frequency, AE_SKID_ROLL_OFF, 1.0f, 0);
    }
}

void CAEVehicleAudioEntity::PlayRoadNoiseSound(int16 RoadNoiseSoundID, float Frequency, float VehicleRelativeVolume)
{
    CAESound LocalSound;
    float Volume;

    Volume = VehicleRelativeVolume + m_fEventVolume;

    if (m_RoadNoiseSoundID == RoadNoiseSoundID)
    {
        if (m_RoadNoiseSoundID == -1)
            return;
        if (!m_RoadNoiseSoundPtr)
            return;
        m_RoadNoiseSoundPtr->SetRelativeFrequency(Frequency);
        m_RoadNoiseSoundPtr->SetEmittedVolume(Volume);
        return;
    }

    if (m_RoadNoiseSoundPtr)
    {
        m_RoadNoiseSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_RoadNoiseSoundPtr->StopSound();
        m_RoadNoiseSoundPtr = NULL;
    }
    m_RoadNoiseSoundID = RoadNoiseSoundID;
    if (RoadNoiseSoundID == -1)
        return;

    LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, RoadNoiseSoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    LocalSound.SetEmittedVolume(Volume);
    LocalSound.SetRelativeFrequency(Frequency);
    LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    LocalSound.SetRollOffFactor(AE_ROAD_NOISE_ROLL_OFF);
    m_RoadNoiseSoundPtr = AESoundManager.RequestNewSound(&LocalSound);
}

void CAEVehicleAudioEntity::PlayFlatTyreSound(int16 FlatTyreSoundID, float Frequency, float VehicleRelativeVolume)
{
    CAESound LocalSound;
    float Volume;

    Volume = VehicleRelativeVolume + m_fEventVolume;

    if (m_FlatTyreSoundID == FlatTyreSoundID)
    {
        if (m_FlatTyreSoundID == -1)
            return;
        if (!m_FlatTyreSoundPtr)
            return;
        m_FlatTyreSoundPtr->SetRelativeFrequency(Frequency);
        m_FlatTyreSoundPtr->SetEmittedVolume(Volume);
        return;
    }

    if (m_FlatTyreSoundPtr)
    {
        m_FlatTyreSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_FlatTyreSoundPtr->StopSound();
        m_FlatTyreSoundPtr = NULL;
    }
    m_FlatTyreSoundID = FlatTyreSoundID;
    if (FlatTyreSoundID == -1)
        return;

    LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, FlatTyreSoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    LocalSound.SetEmittedVolume(Volume);
    LocalSound.SetRelativeFrequency(Frequency);
    LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    LocalSound.SetRollOffFactor(AE_FLAT_TYRE_ROLL_OFF);
    m_FlatTyreSoundPtr = AESoundManager.RequestNewSound(&LocalSound);
}

void CAEVehicleAudioEntity::PlayReverseSound(int16 ReverseSoundID, float Frequency, float VehicleRelativeVolume)
{
    CAESound LocalSound;
    float Volume;

    Volume = VehicleRelativeVolume + m_fEventVolume;

    if (m_ReverseSoundID == ReverseSoundID)
    {
        if (m_ReverseSoundID == -1)
            return;
        if (!m_ReverseSoundPtr)
            return;
        m_ReverseSoundPtr->SetRelativeFrequency(Frequency);
        m_ReverseSoundPtr->SetEmittedVolume(Volume);
        return;
    }

    if (m_ReverseSoundPtr)
    {
        m_ReverseSoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_ReverseSoundPtr->StopSound();
        m_ReverseSoundPtr = NULL;
    }
    m_ReverseSoundID = ReverseSoundID;
    if (ReverseSoundID == -1)
        return;

    LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, ReverseSoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    LocalSound.SetEmittedVolume(Volume);
    LocalSound.SetRelativeFrequency(Frequency);
    LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    m_ReverseSoundPtr = AESoundManager.RequestNewSound(&LocalSound);
}

void CAEVehicleAudioEntity::UpdateGasPedalAudio(CVehicle* pVehicle, int32 nVehicleType)
{
    float fAbsGas = CMaths::Abs(pVehicle->m_fGasPedal);

    float* p_fVehicleGasPedalAudioRevs;

    switch (nVehicleType)
    {
        case VEHICLE_TYPE_CAR:
            p_fVehicleGasPedalAudioRevs = &((CAutomobile*)pVehicle)->m_fGasPedalAudioRevs;
            break;
        case VEHICLE_TYPE_BIKE:
            p_fVehicleGasPedalAudioRevs = &((CBike*)pVehicle)->m_fGasPedalAudioRevs;
            break;
        default:
            return;
    }

    // the steps are per frame; per second as at 30 fps
    if (fAbsGas > *p_fVehicleGasPedalAudioRevs)
        *p_fVehicleGasPedalAudioRevs = MIN(*p_fVehicleGasPedalAudioRevs + AE_CAR_ENGINE_IN_AIR_STEP_UP * CTimer::GetTimeStepRatio30(), fAbsGas);
    else
        *p_fVehicleGasPedalAudioRevs = MAX(*p_fVehicleGasPedalAudioRevs - AE_CAR_ENGINE_IN_AIR_STEP_DOWN * CTimer::GetTimeStepRatio30(), fAbsGas);
}

void CAEVehicleAudioEntity::ProcessVehicleFlatTyre(cVehicleParams& VehicleParams)
{
    float fRatio;
    bool bFlatTyre = FALSE;
    uint8 i;

    // set here and again on the no-flat-tyre path below, as the original does
    float Volume = AE_VOLUME_SILENT;
    float Frequency = 1.0f;
    int16 RoadNoiseSoundID = -1;

    switch (m_VehicleAudioSetting.VehicleAudioType)
    {
        case AE_SPECIAL:
            // the golf cart (model 457) has car wheels
            if (VehicleParams.pVehicle->GetModelIndex() == MODEL_CADDY)
            {
                for (i = 0; i < MAX_WHEELS; i++)
                {
                    if (((CAutomobile*)VehicleParams.pVehicle)->Damage.GetWheelStatus(i) == DT_WHEEL_BURST && ((CAutomobile*)VehicleParams.pVehicle)->m_aWheelCounts[i] > 0.0f)
                    {
                        bFlatTyre = TRUE;
                        break;
                    }
                }
            }
            break;
        case AE_CAR:
            for (i = 0; i < MAX_WHEELS; i++)
            {
                if (((CAutomobile*)VehicleParams.pVehicle)->Damage.GetWheelStatus(i) == DT_WHEEL_BURST && ((CAutomobile*)VehicleParams.pVehicle)->m_aWheelCounts[i] > 0.0f)
                {
                    bFlatTyre = TRUE;
                    break;
                }
            }
            break;
        case AE_BIKE:
        case AE_BMX:
            for (i = 0; i < 2; i++)
            {
                if (((CBike*)VehicleParams.pVehicle)->m_nWheelStatus[i] == DT_WHEEL_BURST)
                {
                    if (((CBike*)VehicleParams.pVehicle)->m_aWheelCounts[i] > 0.0f)
                    {
                        bFlatTyre = TRUE;
                        break;
                    }
                }
            }
            break;
    }

    if (bFlatTyre)
    {
        fRatio = MIN(1.0f, CMaths::Abs(VehicleParams.fSpeed) / (VehicleParams.pTransmission->m_fMaxVelocity * 0.3f));
        RoadNoiseSoundID = SND_GENRL_VEHICLE_GEN_FLATTIRELP;
        // a double 1.0, as the original
        Frequency = 1.0 + fRatio * AE_CAR_FLAT_TYRE_FREQ_RANGE;
        if (fRatio > 0.0)
            Volume = 20.0f * CAEAudioUtility::AudioLog10(fRatio) + AE_FLAT_TYRE_NOISE_MAX_VOL;
    }
    else
    {
        Volume = AE_VOLUME_SILENT;
        Frequency = 1.0f;
        RoadNoiseSoundID = -1;
    }

    PlayFlatTyreSound(RoadNoiseSoundID, Frequency, Volume);
}

void CAEVehicleAudioEntity::ProcessVehicleRoadNoise(cVehicleParams& VehicleParams)
{
    float fLinearVolume = 0.0f;
    float fMaxVolume = AE_VOLUME_SILENT;
    float fAbsVel;
    uint8 NumContactWheels;
    float Volume = AE_VOLUME_SILENT;
    float Frequency = 1.0f;
    int16 RoadNoiseSoundID = -1;
    CVector PositionRelativeToCamera;
    float fDistanceFromCamera;
    float fMaxSpeed = 0.5f;
    bool bDoRoadNoise;

    switch (VehicleParams.nBaseVehicleType)
    {
        case VEHICLE_TYPE_CAR:
            NumContactWheels = ((CAutomobile*)VehicleParams.pVehicle)->nNoOfContactWheels;
            break;
        case VEHICLE_TYPE_BIKE:
            NumContactWheels = ((CBike*)VehicleParams.pVehicle)->nNoOfContactWheels;
            break;
        default:
            NumContactWheels = 4;
            break;
    }

    switch (VehicleParams.pVehicle->GetModelIndex())
    {
        // trailers (artict1, artict2, petrotr, artict3) have no transmission
        case MODEL_ARTICT1:
        case MODEL_ARTICT2:
        case MODEL_PETROTR:
        case MODEL_ARTICT3:
            bDoRoadNoise = TRUE;
            break;
        default:
            if (VehicleParams.pTransmission)
                bDoRoadNoise = TRUE;
            else
                bDoRoadNoise = FALSE;
            break;
    }

    if (bDoRoadNoise && NumContactWheels > 0)
    {
        fAbsVel = CMaths::Abs(VehicleParams.fSpeed);

        if (fAbsVel > 0.0f)
        {
            fLinearVolume = MIN(1.0f, fAbsVel / fMaxSpeed);

            PositionRelativeToCamera = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
            fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

            Frequency = MAX(1.0, fDistanceFromCamera / AE_CAR_ROAD_NOISE_RADIUS) * 0.5;
            Frequency += 0.75;

            if (g_surfaceInfos.IsAudioGrass(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn) ||
                g_surfaceInfos.IsAudioLongGrass(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn))
            {
                RoadNoiseSoundID = SND_GENRL_VEHICLE_GEN_ROAD;
                Frequency *= AE_CAR_ROAD_NOISE_GRASS_FREQ_FACTOR;
                fMaxVolume = AE_CAR_ROAD_NOISE_MAX_VOL + AE_CAR_ROAD_NOISE_GRASS_VOL_OFFSET;
            }
            else if (g_surfaceInfos.IsAudioGravel(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn) ||
                     g_surfaceInfos.IsAudioSand(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn) ||
                     g_surfaceInfos.IsAudioWater(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn))
            {
                RoadNoiseSoundID = SND_GENRL_VEHICLE_GEN_RUMBLE;
                Frequency *= AE_CAR_ROAD_NOISE_GRAVEL_FREQ_FACTOR;
                fMaxVolume = AE_CAR_ROAD_NOISE_GRAVEL_VOL_OFFSET + AE_CAR_ROAD_NOISE_MAX_VOL;
            }
            else
            {
                RoadNoiseSoundID = SND_GENRL_VEHICLE_GEN_ROAD;
                fMaxVolume = AE_CAR_ROAD_NOISE_MAX_VOL;
            }

            if (fLinearVolume > 0.00008f)
                Volume = 20.0f * CAEAudioUtility::AudioLog10(fLinearVolume) + fMaxVolume;
        }
    }

    PlayRoadNoiseSound(RoadNoiseSoundID, Frequency, Volume);
}

void CAEVehicleAudioEntity::ProcessReverseGear(cVehicleParams& VehicleParams)
{
    float fRatio;

    CAutomobile* pAutomobile;
    int16 ReverseSoundID;
    float Frequency;
    float Volume;

    Volume = AE_VOLUME_SILENT;
    Frequency = 1.0f;
    ReverseSoundID = -1;

    if (VehicleParams.pVehicle->m_nVehicleFlags.bEngineOn)
    {
        if (VehicleParams.pVehicle->m_fGasPedal < 0.0f || VehicleParams.pVehicle->GetCurrentGear() == 0)
        {
            pAutomobile = (CAutomobile*)VehicleParams.pVehicle;
            if (pAutomobile->m_nDriveWheelsOnGround > 0)
            {
                fRatio = VehicleParams.fSpeed / VehicleParams.pTransmission->m_fMaxReverseVelocity;
            }
            else
            {
                if (pAutomobile->m_nDriveWheelsOnGroundLastFrame > 0)
                    pAutomobile->m_fGasPedalAudioRevs *= 0.4f;
                fRatio = pAutomobile->m_fGasPedalAudioRevs;
            }

            fRatio = ABS(fRatio);

            if (VehicleParams.pVehicle->m_fGasPedal < 0.0f)
                ReverseSoundID = SND_GENRL_VEHICLE_GEN_REVERSE;
            else
                ReverseSoundID = SND_GENRL_VEHICLE_GEN_REVERSE2;

            Frequency = AE_PLAYER_ENGINE_BASE_REVERSE_FREQ + fRatio * AE_PLAYER_ENGINE_REVERSE_FREQ_RANGE;

            if (fRatio > 0.0)
                Volume = 20.0f * CAEAudioUtility::AudioLog10(fRatio) + AE_VEHICLE_REVERSE_MAX_VOL;
        }
    }

    PlayReverseSound(ReverseSoundID, Frequency, Volume);
}

void CAEVehicleAudioEntity::ProcessVehicleSkidding(cVehicleParams& VehicleParams)
{
    float fRatio = 0.0f;
    float fMaxRatio = 0.0f;
    uint8 i;
    uint8 NumContactWheels;
    tWheelState* pWheelState;
    uint8 TotalWheels;
    uint8 IgnoreFrontWheelSkid = TRUE;
    float fGasPedalAudioRevs;
    int16 SurfaceSoundID = -1;
    float Frequency = 1.0f;
    float Volume = AE_VOLUME_SILENT;
    float VolumeAdjustment = 0.0f;
    float* pWheelCounts;

    switch (VehicleParams.nBaseVehicleType)
    {
        case VEHICLE_TYPE_CAR:
            NumContactWheels = ((CAutomobile*)VehicleParams.pVehicle)->nNoOfContactWheels;
            // CAutomobile's wheel states are still declared as plain numbers
            pWheelState = (tWheelState*)((CAutomobile*)VehicleParams.pVehicle)->m_aWheelState;
            fGasPedalAudioRevs = ((CAutomobile*)VehicleParams.pVehicle)->m_fGasPedalAudioRevs;
            TotalWheels = 4;
            pWheelCounts = ((CAutomobile*)VehicleParams.pVehicle)->m_aWheelCounts;
            // the front wheels' skid is ignored unless a rear wheel skids
            if (pWheelState[1] == WS_SKIDDING || pWheelState[3] == WS_SKIDDING)
                IgnoreFrontWheelSkid = FALSE;
            break;
        case VEHICLE_TYPE_BIKE:
            NumContactWheels = ((CBike*)VehicleParams.pVehicle)->nNoOfContactWheels;
            pWheelState = ((CBike*)VehicleParams.pVehicle)->m_aWheelState;
            fGasPedalAudioRevs = ((CBike*)VehicleParams.pVehicle)->m_fGasPedalAudioRevs;
            TotalWheels = 2;
            pWheelCounts = ((CBike*)VehicleParams.pVehicle)->m_aWheelCounts;
            if (pWheelState[1] == WS_SKIDDING)
                IgnoreFrontWheelSkid = FALSE;
            break;
        default:
            return;
    }

    if (NumContactWheels > 0 && CTimer::GetTimeScale() != 0.0f)
    {
        for (i = 0; i < TotalWheels; i++)
        {
            if (pWheelState[i] == WS_ROLLING || pWheelCounts[i] <= 0.0f)
                continue;

            if (IgnoreFrontWheelSkid && (i == 0 || i == 2) && pWheelState[i] == WS_SKIDDING)
                continue;

            switch (VehicleParams.pTransmission->m_nDriveType)
            {
                case 'R':
                    if (i == 1 || i == 3)
                        fRatio = GetVehicleDriveWheelSkidValue(VehicleParams.pVehicle, pWheelState[i], fGasPedalAudioRevs, VehicleParams.pTransmission, VehicleParams.fSpeed);
                    else
                        fRatio = GetVehicleNonDriveWheelSkidValue(VehicleParams.pVehicle, pWheelState[i], VehicleParams.pTransmission, VehicleParams.fSpeed);
                    break;
                case 'F':
                    if (i == 0 || i == 2)
                        fRatio = GetVehicleDriveWheelSkidValue(VehicleParams.pVehicle, pWheelState[i], fGasPedalAudioRevs, VehicleParams.pTransmission, VehicleParams.fSpeed);
                    else
                        fRatio = GetVehicleNonDriveWheelSkidValue(VehicleParams.pVehicle, pWheelState[i], VehicleParams.pTransmission, VehicleParams.fSpeed);
                    break;
                case '4':
                    fRatio = GetVehicleDriveWheelSkidValue(VehicleParams.pVehicle, pWheelState[i], fGasPedalAudioRevs, VehicleParams.pTransmission, VehicleParams.fSpeed);
                    break;
            }

            fMaxRatio += fRatio;
        }

        if (fMaxRatio > 0.0f)
        {
            if (m_VehicleAudioSetting.VehicleAudioType == AE_BMX)
            {
                SurfaceSoundID = SND_GENRL_VEHICLE_GEN_BIKE_SKID_A;
                Frequency = AE_CAR_SKID_BIKE_BASE_FREQ + (fMaxRatio * AE_CAR_SKID_BIKE_FREQ_RANGE);
                VolumeAdjustment = AE_BMX_SKID_VOLUME_ADJUSTMENT;
            }
            else
            {
                if (g_surfaceInfos.IsAudioGrass(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn) ||
                    g_surfaceInfos.IsAudioLongGrass(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn))
                {
                    SurfaceSoundID = SND_GENRL_VEHICLE_GEN_GRASS_SKID_A;
                    Frequency = fMaxRatio * AE_CAR_SKID_GRASS_FREQ_RANGE + AE_CAR_SKID_GRASS_BASE_FREQ;
                    VolumeAdjustment = -12.0f;
                }
                else if (g_surfaceInfos.IsAudioGravel(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn) ||
                         g_surfaceInfos.IsAudioSand(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn) ||
                         g_surfaceInfos.IsAudioWater(VehicleParams.pVehicle->m_LastMaterialToHaveBeenStandingOn))
                {
                    SurfaceSoundID = SND_GENRL_VEHICLE_GEN_GRAVEL_SKID_A;
                    Frequency = fMaxRatio * AE_CAR_SKID_GRAVEL_FREQ_RANGE + AE_CAR_SKID_GRAVEL_BASE_FREQ;
                    VolumeAdjustment = -9.0f;
                }
                else
                {
                    SurfaceSoundID = SND_GENRL_VEHICLE_GEN_TARSKIDTWIN1;
                    Frequency = AE_CAR_SKID_BASE_FREQ + (fMaxRatio * AE_CAR_SKID_FREQ_RANGE);
                    if (m_VehicleAudioSetting.VehicleAudioType == AE_BIKE)
                        Frequency *= 1.2f;
                }

                if (m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_PLANE || m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_HELICOPTOR)
                    VolumeAdjustment += AE_AIRCRAFT_SKID_VOLUME_ADJUSTMENT;
            }
        }
    }

    fMaxRatio = fMaxRatio / TotalWheels;

    if (fMaxRatio > 0.00001f)
    {
        Volume = 20.0f * CAEAudioUtility::AudioLog10(fMaxRatio);
        VolumeAdjustment += AE_CAR_SKID_MAX_VOL;
        Volume = VolumeAdjustment + Volume;
        if (Volume < AE_VOLUME_SILENT)
        {
            SurfaceSoundID = -1;
            Volume = AE_VOLUME_SILENT;
        }
    }
    else
    {
        SurfaceSoundID = -1;
        Volume = AE_VOLUME_SILENT;
    }

    PlaySkidSound(SurfaceSoundID, Frequency, Volume);
}

float CAEVehicleAudioEntity::GetVehicleDriveWheelSkidValue(CVehicle* pVehicle, int32 WheelState, float fGasPedalAudioRevs, cTransmission* pTransmission, float fSpeed)
{
    float fRatio = 0.0f;
    CVector vecTurnSpeed;
    float fAbsVel;

    if (!bDriveSkidOn)
    {
        return 0.0f;
    }

    switch (WheelState)
    {
        case WS_SPINNING:
            if (fGasPedalAudioRevs > 0.4f)
            {
                fRatio = (fGasPedalAudioRevs - 0.4f) / 0.6f;
                fRatio *= 0.75f;
            }
            fRatio *= fSpinningFactor;
            break;
        case WS_LOCKED:
            fAbsVel = CMaths::Abs(fSpeed);
            if (fAbsVel > 0.04f)
            {
                fRatio = MIN(1.0f, fAbsVel * 5.0f);
            }
            fRatio *= fLockedFactor;
            break;
        case WS_SKIDDING:
            fRatio = MIN(1.0f, CMaths::Abs(fSpeed)) * 0.75f;
            fRatio *= fSkiddingFactor;
            break;
    }

    return fRatio;
}

float CAEVehicleAudioEntity::GetVehicleNonDriveWheelSkidValue(CVehicle* pVehicle, int32 WheelState, cTransmission* pTransmission, float fSpeed)
{
    float fRatio = 0.0f;
    CVector vecTurnSpeed;
    float fAbsVel;

    if (!bNonDriveSkidOn)
    {
        return 0.0f;
    }

    switch (WheelState)
    {
        case WS_SKIDDING:
            fRatio = MIN(1.0f, CMaths::Abs(fSpeed)) * 0.75f;
            fRatio *= fSkiddingFactor;
            if (m_VehicleAudioSetting.VehicleAudioType == AE_BMX)
                fRatio *= 0.2f;
            break;
        case WS_LOCKED:
            fAbsVel = CMaths::Abs(fSpeed);
            if (fAbsVel > 0.04f)
            {
                fRatio = MIN(1.0f, fAbsVel * 5.0f);
            }
            fRatio *= fLockedFactor;
            break;
    }

    return fRatio;
}

void CAEVehicleAudioEntity::ProcessRainOnVehicle(cVehicleParams& VehicleParams)
{
    float fVolume;
    int16 RandomRainSample;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
        return;

    fVolume = CAEWeatherAudioEntity::m_sfRainVolume;

    if (fVolume > AE_VOLUME_SILENT)
    {
        fVolume = AE_RAIN_ON_CAR_OFFSET + fVolume;

        m_nRainHitCount++;

        if (m_nRainHitCount >= AE_VEHICLE_RAIN_MAX_COUNT)
        {
            m_nRainHitCount = 0;

            RandomRainSample = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_RAIN_RAINCAR01, SND_GENRL_RAIN_RAINCAR04);

            ScratchSound.Initialise(SND_BANK_SLOT_WEATHER, RandomRainSample, this, m_pGameEntity->GetPosition(), fVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            ScratchSound.SetFrequencyVariance(0.1f);
            ScratchSound.SetRollOffFactor(1.0f);
            ScratchSound.SetAudioEvent(AUDIO_EVENT_RAIN_COLLISION);
            AESoundManager.RequestNewSound(&ScratchSound);
        }
    }
}

void CAEVehicleAudioEntity::ProcessAircraft(cVehicleParams& vp)
{
    bool bIsJet;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    switch (vp.pVehicle->GetModelIndex())
    {
        // shamal, hydra, at400, androm
        case MODEL_SHAMAL:
        case MODEL_HYDRA:
        case MODEL_AT400:
        case MODEL_ANDROM:
            bIsJet = TRUE;
            break;
        default:
            bIsJet = FALSE;
            break;
    }

    switch (m_VehicleAudioSetting.VehicleAudioType)
    {
        case AE_AIRCRAFT_PLANE:
            if (m_bWreckedVehicle)
                return;
            if (m_bPlayerDriven)
            {
                if (bIsJet)
                    ProcessPlayerJet(vp);
                else
                    ProcessPlayerProp(vp);
            }
            else
            {
                if (bIsJet)
                    ProcessDummyJet(vp);
                else if (vp.pVehicle->GetStatus() == STATUS_PHYSICS)
                    ProcessAIProp(vp);
                else
                    ProcessDummyProp(vp);
            }
            break;
        case AE_AIRCRAFT_HELICOPTOR:
            if (m_bWreckedVehicle)
                return;
            if (s_HelicoptorsDisabled || m_bHelicoptorDisabled)
                JustWreckedVehicle();
            else if (m_bPlayerDriven)
                ProcessPlayerHeli(vp);
            else if (vp.pVehicle->GetStatus() == STATUS_PHYSICS)
                ProcessAIHeli(vp);
            else
                ProcessDummyHeli(vp);
            break;
        case AE_AIRCRAFT_SEAPLANE:
            if (m_bWreckedVehicle)
                return;
            if (m_bPlayerDriven)
                ProcessPlayerSeaPlane(vp);
            else
                ProcessDummySeaPlane(vp);
            break;
    }
}

void CAEVehicleAudioEntity::ProcessPlayerJet(cVehicleParams& vp)
{
    CPlane* pPlane;
    float fSpinNorm;
    float fSpinNorm2;
    bool bEngineShagged = FALSE;
    float fStalledFreqFactor;
    float fStalledVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    pPlane = (CPlane*)vp.pVehicle;

    GetAccelAndBrake(vp);

    float fMaxDrive = MAX(vp.ThisAccel, vp.ThisBrake) / 255.0f;

    float fRatio = CLAMP(fMaxDrive, 0.0f, 1.0f);

    fRatio = ((CPlane*)vp.pVehicle)->m_fEngineSpeed / 0.34f;

    if (fRatio > 1.0f)
        fRatio = 1.0f;

    if (fRatio < 0.2f)
        fSpinNorm = 0.0f;
    else
        fSpinNorm = (fRatio - 0.2f) / 0.8f;

    fSpinNorm2 = MAX(fSpinNorm, 0.2);

    if (m_nStallCounter)
        m_nStalledCount = AE_MAX_STALL_COUNT;

    fStalledFreqFactor = 1.0f;
    fStalledVolume = 0.0f;
    if (vp.pVehicle->m_nHealth < 250.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_FIRE;
        fStalledVolume = AE_STALLED_VOLUME_FIRE;
    }
    else if (vp.pVehicle->m_nHealth < 390.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_PIPESBURST;
        fStalledVolume = AE_STALLED_VOLUME_PIPESBURST;
    }
    else if (vp.pVehicle->m_nHealth < 460.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_OVERHEAT;
        fStalledVolume = AE_STALLED_VOLUME_OVERHEAT;
    }
    else if (vp.pVehicle->m_nHealth < 650.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_RADBURST;
        fStalledVolume = AE_STALLED_VOLUME_RADBURST;
    }
    if (bEngineShagged)
    {
        if (CTimer::GetTimeInMilliseconds() > m_nSwapStalledTime)
        {
            if (m_bSilentStalled)
            {
                m_bSilentStalled = FALSE;
                if (CAEAudioUtility::ResolveProbability(AE_STALL_SHORT_ON_PROB))
                    m_nSwapStalledTime =
                        CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_SHORT_PLAYING_TIME, AE_MAX_STALL_SHORT_PLAYING_TIME);
                else
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_LONG_PLAYING_TIME, AE_MAX_STALL_LONG_PLAYING_TIME);
            }
            else
            {
                m_bSilentStalled = TRUE;
                if (CAEAudioUtility::ResolveProbability(AE_STALL_SHORT_OFF_PROB))
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_SHORT_SILENT_TIME, AE_MAX_STALL_SHORT_SILENT_TIME);
                else
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_LONG_SILENT_TIME, AE_MAX_STALL_LONG_SILENT_TIME);
            }
        }

        m_nStalledCount = MAX(0, m_nStalledCount - 1);
    }

    if (!bEngineShagged || !m_bSilentStalled)
        fStalledVolume = 0.0f;

    ProcessGenericJet(vp.pVehicle->m_nVehicleFlags.bEngineOn, vp, fSpinNorm2, ((float)vp.ThisAccel) / 255.0f, ((float)vp.ThisBrake) / 255.0f, fStalledVolume, fStalledFreqFactor);
}
void CAEVehicleAudioEntity::ProcessPlayerProp(cVehicleParams& vp)
{
    CAutomobile* pAutomobile;
    float xy_normalised;
    float fSpinNorm;
    float fSpinNormVol;

    float xy;
    float fRoll, fClimb;
    CMatrix mCamera;
    CVector CameraToVehicle;
    float FreqAdd = 0.0f;

    bool bEngineShagged = FALSE;

    int16 i;
    float Frequency;
    float fStalledFreqFactor;
    float fStalledVolume;

    float FrontVolume, RearVolume, NearVolume, FrontLinearVolume, RearLinearVolume;
    float DistantVolume, DistantLinearVolume;

    CVector PositionRelativeToCamera;
    float fDistanceFromCamera;

    if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    pAutomobile = (CAutomobile*)vp.pVehicle;

    if (!pAutomobile->m_nVehicleFlags.bEngineOn)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
        {
            CancelVehicleEngineSound(i);
        }
        return;
    }

    fSpinNorm = ((CPlane*)pAutomobile)->m_fEngineSpeed / 0.34f;
    fSpinNorm = CLAMP(fSpinNorm, 0.0f, 1.0f);

    fSpinNormVol = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 3, fPlaneVol);

    GetAccelAndBrake(vp);

    mCamera = TheCamera.GetMatrix();
    CameraToVehicle = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    CameraToVehicle.Normalise();

    xy = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CameraToVehicle);
    fClimb = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f)) * -1.0;
    fRoll = DotProduct(vp.pVehicle->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 1.0f));

    if (fRoll < 0.0f)
        fRoll *= -1.0;

    xy_normalised = (xy + 1.0f) * 0.5f;

    if (vp.ThisAccel > 0)
        FreqAdd = 0.1f;
    if (vp.ThisBrake > 0)
        FreqAdd -= 0.05f;

    FrontLinearVolume = (1.0f - xy_normalised * AE_AIRCRAFT_FRONT_TO_REAR_LEAKAGE) * fSpinNormVol;
    FrontVolume = 20.0f * CAEAudioUtility::AudioLog10(FrontLinearVolume) + 8.0f;

    RearLinearVolume = (0.5f + (0.5f * xy_normalised)) * fSpinNormVol;
    RearVolume = 20.0f * CAEAudioUtility::AudioLog10(RearLinearVolume) + 8.0f;

    NearVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;

    PositionRelativeToCamera = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

    if (fDistanceFromCamera < 128.0f)
    {
        if (fDistanceFromCamera < 48.0f)
        {
            DistantVolume = AE_VOLUME_SILENT;
        }
        else
        {
            DistantLinearVolume = (fDistanceFromCamera - 48.0f) / 80.0f;
            DistantVolume = (20.0f * CAEAudioUtility::AudioLog10(DistantLinearVolume)) + 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
        }
    }
    else
    {
        DistantVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
    }

    if (m_nStallCounter)
    {
        m_nStalledCount = AE_MAX_STALL_COUNT;
    }

    fStalledFreqFactor = 1.0f;
    fStalledVolume = 0.0f;
    if (m_nStalledCount > 0 && pAutomobile->nNoOfContactWheels == 0)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_STALLED;
        fStalledVolume = AE_STALLED_VOLUME_STALLED;
    }
    else if (vp.pVehicle->m_nHealth < 250.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_FIRE;
        fStalledVolume = AE_STALLED_VOLUME_FIRE;
    }
    else if (vp.pVehicle->m_nHealth < 390.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_PIPESBURST;
        fStalledVolume = AE_STALLED_VOLUME_PIPESBURST;
    }
    else if (vp.pVehicle->m_nHealth < 460.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_OVERHEAT;
        fStalledVolume = AE_STALLED_VOLUME_OVERHEAT;
    }
    else if (vp.pVehicle->m_nHealth < 650.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_RADBURST;
        fStalledVolume = AE_STALLED_VOLUME_RADBURST;
    }

    if (bEngineShagged)
    {
        if (CTimer::GetTimeInMilliseconds() > m_nSwapStalledTime)
        {
            if (m_bSilentStalled)
            {
                m_bSilentStalled = FALSE;
                if (CAEAudioUtility::ResolveProbability(AE_STALL_SHORT_ON_PROB))
                    m_nSwapStalledTime =
                        CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_SHORT_PLAYING_TIME, AE_MAX_STALL_SHORT_PLAYING_TIME);
                else
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_LONG_PLAYING_TIME, AE_MAX_STALL_LONG_PLAYING_TIME);
            }
            else
            {
                m_bSilentStalled = TRUE;
                if (CAEAudioUtility::ResolveProbability(AE_STALL_SHORT_OFF_PROB))
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_SHORT_SILENT_TIME, AE_MAX_STALL_SHORT_SILENT_TIME);
                else
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_LONG_SILENT_TIME, AE_MAX_STALL_LONG_SILENT_TIME);
            }
        }

        m_nStalledCount = MAX(0, m_nStalledCount - 1);
    }

    if (!bEngineShagged || !m_bSilentStalled)
        fStalledVolume = 0.0f;

    Frequency = (fRoll * 0.1f + fClimb * 0.15f + FreqAdd + 1.0f) * fStalledFreqFactor;

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = Frequency;

    if (Frequency >= m_CurrentRotorFrequency)
        Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = Frequency;

    PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_PROP_FRONT, FrontVolume + fStalledVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_REAR, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_PROP_REAR, RearVolume + fStalledVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_NEAR, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_PROP_NEAR, NearVolume + fStalledVolume, 1.0f);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_PROP_DIST, DistantVolume + fStalledVolume, 1.0f);
}

void CAEVehicleAudioEntity::ProcessDummyJet(cVehicleParams& vp)
{
    CPlane* pPlane;
    float fSpinNorm;
    int16 Accel;
    int16 Brake;

    pPlane = (CPlane*)vp.pVehicle;

    Accel = vp.pVehicle->GetGasPedal() * 255.0f;
    Brake = vp.pVehicle->GetBrakePedal() * 255.0f;

    float fMaxDrive = MAX(Accel, Brake) / 255.0f;

    float fRatio = CLAMP(fMaxDrive, 0.0f, 1.0f);

    fRatio = pPlane->m_fEngineSpeed / 0.34f;

    if (fRatio > 1.0f)
        fRatio = 1.0f;

    if (fRatio < 0.2f)
        fSpinNorm = 0.0f;
    else
        fSpinNorm = (fRatio - 0.2f) / 0.8f;

    ProcessGenericJet(pPlane->m_nVehicleFlags.bEngineOn, vp, fSpinNorm, ((float)Accel) / 255.0f, ((float)Brake) / 255.0f, 0.0f, 1.0f);
}

void CAEVehicleAudioEntity::ProcessDummyProp(cVehicleParams& vp)
{
    CPlane* pPlane;
    float xy_normalised;
    float fSpinNorm;
    float fSpinNormVol;

    float xy;
    float fRoll, fClimb;
    CMatrix mCamera;
    CVector CameraToVehicle;
    float FreqAdd = 0.0f;

    bool bEngineShagged = FALSE;

    int16 i;
    float Frequency;
    float fStalledFreqFactor;
    float fStalledVolume;

    float FrontVolume, RearVolume, NearVolume, FrontLinearVolume, RearLinearVolume;
    float DistantVolume, DistantLinearVolume;

    CVector PositionRelativeToCamera;
    float fDistanceFromCamera;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    // the rotors don't freeze at their last sound while the slot holds another bank
    if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
    {
        for (int16 j = 0; j < AE_SOUND_ENGINE_MAX; j++)
            CancelVehicleEngineSound(j);
        return;
    }

    pPlane = (CPlane*)vp.pVehicle;

    if (!pPlane->m_nVehicleFlags.bEngineOn)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
        {
            CancelVehicleEngineSound(i);
        }
        return;
    }

    vp.ThisAccel = pPlane->GetGasPedal() * 255.0f;
    vp.ThisBrake = pPlane->GetBrakePedal() * 255.0f;

    fSpinNorm = pPlane->m_fEngineSpeed / 0.34f;

    fSpinNorm = CLAMP(fSpinNorm, 0.0f, 1.0f);

    fSpinNormVol = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 3, fPlaneVol);

    mCamera = TheCamera.GetMatrix();
    CameraToVehicle = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    CameraToVehicle.Normalise();

    xy = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CameraToVehicle);
    fClimb = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f)) * -1.0;
    fRoll = DotProduct(vp.pVehicle->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 1.0f));

    if (fRoll < 0.0f)
        fRoll *= -1.0;

    xy_normalised = (xy + 1.0f) * 0.5f;

    if (vp.ThisAccel > 0)
        FreqAdd = 0.1f;
    if (vp.ThisBrake > 0)
        FreqAdd -= 0.05f;

    FrontLinearVolume = (1.0f - xy_normalised * AE_AIRCRAFT_FRONT_TO_REAR_LEAKAGE) * fSpinNormVol;
    FrontVolume = 20.0f * CAEAudioUtility::AudioLog10(FrontLinearVolume) + 8.0f;

    RearLinearVolume = (0.5f + (0.5f * xy_normalised)) * fSpinNormVol;
    RearVolume = 20.0f * CAEAudioUtility::AudioLog10(RearLinearVolume) + 8.0f;

    NearVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;

    PositionRelativeToCamera = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

    if (fDistanceFromCamera < 128.0f)
    {
        if (fDistanceFromCamera < 48.0f)
        {
            DistantVolume = AE_VOLUME_SILENT;
        }
        else
        {
            DistantLinearVolume = (fDistanceFromCamera - 48.0f) / 80.0f;
            DistantVolume = (20.0f * CAEAudioUtility::AudioLog10(DistantLinearVolume)) + 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
        }
    }
    else
    {
        DistantVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
    }

    if (m_nStallCounter)
    {
        m_nStalledCount = AE_MAX_STALL_COUNT;
    }

    fStalledFreqFactor = 1.0f;
    fStalledVolume = 0.0f;
    if (vp.pVehicle->m_nHealth < 250.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_FIRE;
        fStalledVolume = AE_STALLED_VOLUME_FIRE;
    }
    else if (vp.pVehicle->m_nHealth < 390.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_PIPESBURST;
        fStalledVolume = AE_STALLED_VOLUME_PIPESBURST;
    }
    else if (vp.pVehicle->m_nHealth < 460.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_OVERHEAT;
        fStalledVolume = AE_STALLED_VOLUME_OVERHEAT;
    }
    else if (vp.pVehicle->m_nHealth < 650.0f)
    {
        bEngineShagged = TRUE;
        fStalledFreqFactor = AE_STALLED_FREQ_FACTOR_RADBURST;
        fStalledVolume = AE_STALLED_VOLUME_RADBURST;
    }

    if (bEngineShagged)
    {
        if (CTimer::GetTimeInMilliseconds() > m_nSwapStalledTime)
        {
            if (m_bSilentStalled)
            {
                m_bSilentStalled = FALSE;
                if (CAEAudioUtility::ResolveProbability(AE_STALL_SHORT_ON_PROB))
                    m_nSwapStalledTime =
                        CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_SHORT_PLAYING_TIME, AE_MAX_STALL_SHORT_PLAYING_TIME);
                else
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_LONG_PLAYING_TIME, AE_MAX_STALL_LONG_PLAYING_TIME);
            }
            else
            {
                m_bSilentStalled = TRUE;
                if (CAEAudioUtility::ResolveProbability(AE_STALL_SHORT_OFF_PROB))
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_SHORT_SILENT_TIME, AE_MAX_STALL_SHORT_SILENT_TIME);
                else
                    m_nSwapStalledTime = CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(AE_MIN_STALL_LONG_SILENT_TIME, AE_MAX_STALL_LONG_SILENT_TIME);
            }
        }

        m_nStalledCount = MAX(0, m_nStalledCount - 1);
    }

    if (!bEngineShagged || !m_bSilentStalled)
        fStalledVolume = 0.0f;

    Frequency = (fRoll * 0.1f + fClimb * 0.15f + FreqAdd + 1.0f) * fStalledFreqFactor;

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = Frequency;

    if (Frequency >= m_CurrentRotorFrequency)
        Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = Frequency;

    PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_SINGLEPROP_SINGLEPROPFRONT, FrontVolume + fStalledVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_REAR, SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_SINGLEPROP_SINGLEPROPREAR, RearVolume + fStalledVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_NEAR, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_PROP_NEAR, NearVolume + fStalledVolume, 1.0f);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_PROP_DIST, DistantVolume + fStalledVolume, 1.0f);
}

void CAEVehicleAudioEntity::ProcessAIProp(cVehicleParams& vp)
{
    CPlane* pPlane;

    float fSpinNorm;
    float fSpinNormVol;
    int16 Accel;
    int16 Brake;

    float fRoll, fClimb;
    CMatrix mCamera;
    CVector CameraToVehicle;

    int16 i;
    float Frequency;

    float FrontVolume;
    float DistantVolume, DistantLinearVolume;

    CVector PositionRelativeToCamera;
    float fDistanceFromCamera;

    if (m_DummyEngineBank == -1)
        return;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
        {
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            m_State = AE_STATE_CAR_OFF;
        }
        return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    pPlane = (CPlane*)vp.pVehicle;

    if (!pPlane->m_nVehicleFlags.bEngineOn)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
        {
            CancelVehicleEngineSound(i);
        }
        return;
    }

    Accel = pPlane->GetGasPedal() * 255.0f;
    Brake = pPlane->GetBrakePedal() * 255.0f;

    fSpinNorm = pPlane->m_fEngineSpeed / 0.34f;

    fSpinNorm = CLAMP(fSpinNorm, 0.0f, 1.0f);

    fSpinNormVol = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 3, fPlaneVol);

    fClimb = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f)) * -1.0;
    fRoll = DotProduct(vp.pVehicle->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 1.0f));

    if (fRoll < 0.0f)
        fRoll *= -1.0;

    FrontVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;

    Frequency = fRoll * 0.1f + fClimb * 0.15f + 1.0f;

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = Frequency;

    if (Frequency >= m_CurrentRotorFrequency)
        Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = Frequency;

    PositionRelativeToCamera = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

    if (fDistanceFromCamera < 128.0f)
    {
        if (fDistanceFromCamera < 48.0f)
        {
            DistantVolume = AE_VOLUME_SILENT;
        }
        else
        {
            DistantLinearVolume = (fDistanceFromCamera - 48.0f) / 80.0f;
            DistantVolume = (20.0f * CAEAudioUtility::AudioLog10(DistantLinearVolume)) + 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
        }
    }
    else
    {
        DistantVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
    }

    PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, m_DummySlot, 1, FrontVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, m_DummySlot, 0, DistantVolume, 1.0f);
}

void CAEVehicleAudioEntity::ProcessPlayerHeli(cVehicleParams& vp)
{
    CAutomobile* pAutomobile;
    float xy_normalised;
    float fSpinNorm;
    float fSpinNormVol;
    float fSpinNormFreq;

    float xy;
    float fAngle;
    CMatrix mCamera;
    CVector CameraToVehicle;
    float FreqAdd = 0.0f;

    float Frequency;

    float FrontVolume, RearVolume, NearVolume, FrontLinearVolume, RearLinearVolume;
    float DistantVolume, DistantLinearVolume;

    CVector PositionRelativeToCamera;
    float fDistanceFromCamera;

    if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    pAutomobile = (CAutomobile*)vp.pVehicle;
    // the rotor speed lives in the second wheel's angular velocity
    fSpinNorm = pAutomobile->m_aWheelAngularVelocity[1] / 0.22f;

    fSpinNorm = CLAMP(fSpinNorm, 0.0f, 1.0f);

    fSpinNormVol = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 5, fHeliVol);
    fSpinNormFreq = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 5, fHeliFreq);

    GetAccelAndBrake(vp);

    mCamera = TheCamera.GetMatrix();
    CameraToVehicle = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    CameraToVehicle.Normalise();

    xy = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CameraToVehicle);

    fAngle = (1.0f - DotProduct(vp.pVehicle->GetMatrix().GetUp(), CVector(0.0f, 0.0f, 1.0f))) * 0.5f;

    xy_normalised = (xy + 1.0f) * 0.5f;

    // a second clamp, as the original
    if (fSpinNorm > 1.0f)
        fSpinNorm = 1.0f;

    if (vp.ThisAccel > 0)
        FreqAdd = 0.1f;
    if (vp.ThisBrake > 0)
        FreqAdd -= 0.05f;

    FrontLinearVolume = (1.0f - xy_normalised * AE_AIRCRAFT_FRONT_TO_REAR_LEAKAGE) * fSpinNormVol;
    FrontVolume = 20.0f * CAEAudioUtility::AudioLog10(FrontLinearVolume) + 8.0f;

    RearLinearVolume = (0.5f + (0.5f * xy_normalised)) * fSpinNormVol;
    RearVolume = 20.0f * CAEAudioUtility::AudioLog10(RearLinearVolume) + 8.0f;

    NearVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 2.0f;

    Frequency = (fAngle * 0.2f + 1.0f) * (FreqAdd + 1.0f) * fSpinNormFreq;

    if (vp.pVehicle->m_nHealth < 390.0f)
    {
        Frequency *= (AE_DAMAGED_HELI_FREQ + CAEAudioUtility::GetRandomNumberInRange(AE_DAMAGED_HELI_FREQ_VARIANCE * -1.0f, AE_DAMAGED_HELI_FREQ_VARIANCE));
    }

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = Frequency;

    if (Frequency >= m_CurrentRotorFrequency)
    {
        if (fSpinNorm < 0.63)
            Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.03);
        else
            Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    }
    else
    {
        if (fSpinNorm < 0.63)
            Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.03);
        else
            Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());
    }
    m_CurrentRotorFrequency = Frequency;

    PositionRelativeToCamera = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

    if (fDistanceFromCamera < 128.0f)
    {
        if (fDistanceFromCamera < 48.0f)
        {
            DistantVolume = AE_VOLUME_SILENT;
        }
        else
        {
            DistantLinearVolume = (fDistanceFromCamera - 48.0f) / 80.0f;
            DistantVolume = (20.0f * CAEAudioUtility::AudioLog10(DistantLinearVolume)) + 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
        }
    }
    else
    {
        DistantVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
    }

    PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_HELI_FRONT, FrontVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_REAR, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_HELI_REAR, RearVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_NEAR, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_HELI_TAIL, NearVolume, 1.0f);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_DISTANT, DistantVolume, 1.0f);
}

void CAEVehicleAudioEntity::ProcessDummyHeli(cVehicleParams& vp)
{
    CAutomobile* pAutomobile;
    float xy_normalised;
    float fSpinNorm;
    float fSpinNormVol;
    float fSpinNormFreq;

    float xy;
    float fAngle;
    CMatrix mCamera;
    CVector CameraToVehicle;

    float Frequency;

    float FrontVolume, RearVolume, NearVolume, FrontLinearVolume, RearLinearVolume;
    float DistantVolume, DistantLinearVolume;

    CVector PositionRelativeToCamera;
    float fDistanceFromCamera;

    // the rotors don't freeze at their last sound while the slot holds another bank
    if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
    {
        for (int16 j = 0; j < AE_SOUND_ENGINE_MAX; j++)
            CancelVehicleEngineSound(j);
        return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    pAutomobile = (CAutomobile*)vp.pVehicle;
    // the rotor speed lives in the second wheel's angular velocity
    fSpinNorm = pAutomobile->m_aWheelAngularVelocity[1] / 0.22f;

    fSpinNorm = CLAMP(fSpinNorm, 0.0f, 1.0f);

    fSpinNormVol = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 5, fHeliVol);
    fSpinNormFreq = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 5, fHeliFreq);

    mCamera = TheCamera.GetMatrix();
    CameraToVehicle = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    CameraToVehicle.Normalise();

    xy = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CameraToVehicle);

    fAngle = (1.0f - DotProduct(vp.pVehicle->GetMatrix().GetUp(), CVector(0.0f, 0.0f, 1.0f))) * 0.5f;

    xy_normalised = (xy + 1.0f) * 0.5f;

    // a second clamp, as the original
    if (fSpinNorm > 1.0f)
        fSpinNorm = 1.0f;

    FrontLinearVolume = (1.0f - xy_normalised * AE_AIRCRAFT_FRONT_TO_REAR_LEAKAGE) * fSpinNormVol;
    FrontVolume = 20.0f * CAEAudioUtility::AudioLog10(FrontLinearVolume) + 8.0f;

    RearLinearVolume = (0.5f + (0.5f * xy_normalised)) * fSpinNormVol;
    RearVolume = 20.0f * CAEAudioUtility::AudioLog10(RearLinearVolume) + 8.0f;

    NearVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 2.0f;

    Frequency = (fAngle * 0.2f + 1.0f) * fSpinNormFreq;

    if (vp.pVehicle->m_nHealth < 390.0f)
    {
        Frequency *= (AE_DAMAGED_HELI_FREQ + CAEAudioUtility::GetRandomNumberInRange(AE_DAMAGED_HELI_FREQ_VARIANCE * -1.0f, AE_DAMAGED_HELI_FREQ_VARIANCE));
    }

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = Frequency;

    if (Frequency >= m_CurrentRotorFrequency)
    {
        if (fSpinNorm < 0.63)
            Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.03);
        else
            Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    }
    else
    {
        if (fSpinNorm < 0.63)
            Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.03);
        else
            Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());
    }
    m_CurrentRotorFrequency = Frequency;

    PositionRelativeToCamera = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

    if (fDistanceFromCamera < 128.0f)
    {
        if (fDistanceFromCamera < 48.0f)
        {
            DistantVolume = AE_VOLUME_SILENT;
        }
        else
        {
            DistantLinearVolume = (fDistanceFromCamera - 48.0f) / 80.0f;
            DistantVolume = (20.0f * CAEAudioUtility::AudioLog10(DistantLinearVolume)) + 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
        }
    }
    else
    {
        DistantVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
    }

    PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_HELI_FRONT, FrontVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_REAR, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_HELI_REAR, RearVolume, Frequency);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_NEAR, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_HELI_TAIL, NearVolume, 1.0f);
    PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_DISTANT, DistantVolume, 1.0f);
}

void CAEVehicleAudioEntity::ProcessAIHeli(cVehicleParams& vp)
{
    CAutomobile* pAutomobile;
    float xy_normalised;
    float fSpinNorm;
    float fSpinNormVol;
    float fSpinNormFreq;

    float xy;
    float fAngle;
    CMatrix mCamera;
    CVector CameraToVehicle;

    int16 i;
    float Frequency;

    float FrontLinearVolume, RearLinearVolume, FrontVolume, RearVolume, NearVolume;
    float DistantLinearVolume, DistantVolume;

    CVector PositionRelativeToCamera;
    float fDistanceFromCamera;

    if (m_PlayerEngineBank == SND_BANK_GENRL_APACHE)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_APACHE_D, SND_BANK_SLOT_COP_HELI))
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    pAutomobile = (CAutomobile*)vp.pVehicle;
    fSpinNorm = pAutomobile->m_aWheelAngularVelocity[1] / 0.22f;

    fSpinNorm = CLAMP(fSpinNorm, 0.0f, 1.0f);

    fSpinNormVol = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 5, fHeliVol);
    fSpinNormFreq = CAEAudioUtility::GetPiecewiseLinear(fSpinNorm, 5, fHeliFreq);

    mCamera = TheCamera.GetMatrix();
    CameraToVehicle = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    CameraToVehicle.Normalise();
    xy = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CameraToVehicle);

    fAngle = ((1.0f - DotProduct(vp.pVehicle->GetMatrix().GetUp(), CVector(0.0f, 0.0f, 1.0f))) * 0.5f);

    xy_normalised = ((xy + 1.0f) * 0.5f);

    FrontLinearVolume = (1.0f - xy_normalised) * fSpinNormVol;
    FrontVolume = (20.0f * CAEAudioUtility::AudioLog10(FrontLinearVolume)) + 8.0f;

    RearLinearVolume = (0.5f + (0.5f * xy_normalised)) * fSpinNormVol;
    RearVolume = (20.0f * CAEAudioUtility::AudioLog10(RearLinearVolume)) + 8.0f;

    NearVolume = (20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol)) + 2.0f;

    Frequency = ((fAngle * 0.2f) + 1.0f) * fSpinNormFreq;

    if (vp.pVehicle->m_nHealth < 390.0f)
    {
        Frequency *= (AE_DAMAGED_HELI_FREQ + CAEAudioUtility::GetRandomNumberInRange(AE_DAMAGED_HELI_FREQ_VARIANCE * -1.0f, AE_DAMAGED_HELI_FREQ_VARIANCE));
    }

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = Frequency;

    if (Frequency >= m_CurrentRotorFrequency)
        Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = Frequency;

    PositionRelativeToCamera = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

    if (fDistanceFromCamera < 128.0f)
    {
        if (fDistanceFromCamera < 48.0f)
        {
            DistantVolume = AE_VOLUME_SILENT;
        }
        else
        {
            DistantLinearVolume = (fDistanceFromCamera - 48.0f) / 80.0f;
            DistantVolume = (20.0f * CAEAudioUtility::AudioLog10(DistantLinearVolume)) + 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
        }
    }
    else
    {
        DistantVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
    }

    if (CWeather::UnderWaterness >= 0.5f)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
        {
            if (i != AE_SOUND_AIRCRAFT_DISTANT)
                CancelVehicleEngineSound(i);
        }

        DistantVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol) + 8.0f;
        PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_DISTANT, DistantVolume, 1.0f);
    }
    else
    {
        if (m_PlayerEngineBank == SND_BANK_GENRL_APACHE)
        {
            FrontVolume = (20.0f * CAEAudioUtility::AudioLog10(fSpinNormVol)) + 8.0f;
            PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, SND_BANK_SLOT_COP_HELI, SND_GENRL_APACHE_D_APACHEDUMMY, FrontVolume + AE_DUMMY_APACHE_VOLUME, Frequency);
            PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, SND_BANK_SLOT_COP_HELI, SND_GENRL_APACHE_D_APACHEDISTANT, DistantVolume + AE_DUMMY_APACHE_VOLUME, 1.0f);
        }
        else
        {
            PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_FRONT_ROTOR, FrontVolume, Frequency);

            PlayAircraftSound(AE_SOUND_AIRCRAFT_REAR, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_REAR_ROTOR, RearVolume, Frequency);

            PlayAircraftSound(AE_SOUND_AIRCRAFT_NEAR, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_TAIL_ROTOR, NearVolume, 1.0f);

            PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_DISTANT, DistantVolume, 1.0f);
        }
    }
}

void CAEVehicleAudioEntity::ProcessPlayerSeaPlane(cVehicleParams& vp)
{
    CBoat* pSeaPlane;
    float xy_normalised;
    float fSpinNorm;
    float fSpinNorm2;

    float xy;
    float fRoll, fClimb;
    CMatrix mCamera;
    CVector CameraToVehicle;
    float FreqAdd = 0.0f;

    float Frequency;

    float FrontLinearVolume, RearLinearVolume, FrontVolume, RearVolume, NearVolume;
    float DistantLinearVolume, DistantVolume;

    CVector PositionRelativeToCamera;
    float fDistanceFromCamera;

    if (!AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    pSeaPlane = (CBoat*)vp.pVehicle;
    fSpinNorm = pSeaPlane->m_fEngineSpeed / 0.22f;

    GetAccelAndBrake(vp);

    mCamera = TheCamera.GetMatrix();
    CameraToVehicle = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    CameraToVehicle.Normalise();
    xy = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CameraToVehicle);

    fClimb = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f)) * -1.0;
    fRoll = DotProduct(vp.pVehicle->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 1.0f));

    if (fRoll < 0.0f)
        fRoll *= -1.0;

    xy_normalised = (xy + 1.0f) * 0.5f;

    if (fSpinNorm > 1.0f)
        fSpinNorm = 1.0f;

    if (fSpinNorm < 0.2f)
        fSpinNorm2 = 0.0f;
    else
        fSpinNorm2 = (fSpinNorm - 0.2f) / 0.8f;

    fSpinNorm = MAX(fSpinNorm, 0.2);
    fSpinNorm2 = MAX(fSpinNorm2, 0.2);

    if (vp.ThisAccel > 0)
        FreqAdd = 0.1f;

    if (vp.ThisBrake > 0)
        FreqAdd -= 0.05f;

    FrontLinearVolume = (1.0f - xy_normalised) * fSpinNorm2;
    FrontVolume = 20.0f * CAEAudioUtility::AudioLog10(FrontLinearVolume) + 8.0f;

    RearLinearVolume = (0.5f + (0.5f * xy_normalised)) * fSpinNorm2;
    RearVolume = 20.0f * CAEAudioUtility::AudioLog10(RearLinearVolume) + 8.0f;

    NearVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNorm2) + 8.0f;

    Frequency = fRoll * 0.1f + fClimb * 0.15f + FreqAdd + 1.0f;

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = Frequency;

    if (Frequency >= m_CurrentRotorFrequency)
        Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = Frequency;

    PositionRelativeToCamera = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

    if (fDistanceFromCamera < 128.0f)
    {
        if (fDistanceFromCamera < 48.0f)
        {
            DistantVolume = AE_VOLUME_SILENT;
        }
        else
        {
            DistantLinearVolume = (fDistanceFromCamera - 48.0f) / 80.0f;
            DistantVolume = (20.0f * CAEAudioUtility::AudioLog10(DistantLinearVolume)) + 20.0f * CAEAudioUtility::AudioLog10(fSpinNorm) + 8.0f;
        }
    }
    else
    {
        DistantVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNorm) + 8.0f;
    }

    PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_PROP_FRONT, FrontVolume, Frequency);

    PlayAircraftSound(AE_SOUND_AIRCRAFT_REAR, SND_BANK_SLOT_PLAYER_ENGINE_P, AE_PLAYER_PROP_REAR, RearVolume, Frequency);

    PlayAircraftSound(AE_SOUND_AIRCRAFT_NEAR, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_PROP_NEAR, NearVolume, 1.0f);

    PlayAircraftSound(AE_SOUND_AIRCRAFT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_PROP_DIST, DistantVolume, 1.0f);
}

void CAEVehicleAudioEntity::ProcessDummySeaPlane(cVehicleParams& vp)
{
    CBoat* pSeaPlane;

    float fSpinNorm;
    float fSpinNorm2;

    int16 i;

    CMatrix mCamera;
    CVector CameraToVehicle;

    float NearVolume;

    CVector PositionRelativeToCamera;

    if (!vp.pVehicle->m_nVehicleFlags.bEngineOn)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);

        return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    pSeaPlane = (CBoat*)vp.pVehicle;
    fSpinNorm = pSeaPlane->m_fEngineSpeed / 0.22f;
    if (fSpinNorm > 1.0f)
        fSpinNorm = 1.0f;

    if (fSpinNorm < 0.2f)
        fSpinNorm2 = 0.0f;
    else
        fSpinNorm2 = (fSpinNorm - 0.2f) / 0.8f;

    fSpinNorm2 = MAX(fSpinNorm2, 0.2);

    NearVolume = 20.0f * CAEAudioUtility::AudioLog10(fSpinNorm2) + 8.0f;

    PlayAircraftSound(AE_SOUND_AIRCRAFT_NEAR, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_PROP_NEAR, NearVolume, 1.0f);
}

void CAEVehicleAudioEntity::ProcessGenericJet(bool bEngineOn, cVehicleParams& vp, float fEngineSpeed, float fAccelRatio, float fBrakeRatio, float fStalledVolume,
                                              float fStalledFrequency)
{
    float fFrontMaxVol;
    float fRearMaxVol;
    float fThrustMaxVol;
    float fDistantMaxVol;

    float xy_normalised;

    float xy;
    float fRoll, fClimb;
    CMatrix mCamera;
    CVector CameraToVehicle;
    float FreqAdd = 0.0f;

    int16 i;
    float Frequency;

    float FrontLinearVolume, RearLinearVolume, FrontVolume, RearVolume, NearVolume;

    CVector PositionRelativeToCamera;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        return;

    switch (vp.pVehicle->GetModelIndex())
    {
        case MODEL_SHAMAL:
            fFrontMaxVol = AE_LEARJET_FRONT_MAX_VOL;
            fRearMaxVol = AE_LEARJET_REAR_MAX_VOL;
            fThrustMaxVol = AE_LEARJET_THRUST_MAX_VOL;
            fDistantMaxVol = AE_LEARJET_DISTANT_MAX_VOL;
            break;
        case MODEL_HYDRA:
            fFrontMaxVol = AE_HARRIER_FRONT_MAX_VOL;
            fRearMaxVol = AE_HARRIER_REAR_MAX_VOL;
            fThrustMaxVol = AE_HARRIER_THRUST_MAX_VOL;
            fDistantMaxVol = AE_HARRIER_DISTANT_MAX_VOL;
            break;
        case MODEL_AT400:
            fFrontMaxVol = AE_JUMBO_FRONT_MAX_VOL;
            fRearMaxVol = AE_JUMBO_REAR_MAX_VOL;
            fThrustMaxVol = AE_JUMBO_THRUST_MAX_VOL;
            fDistantMaxVol = AE_JUMBO_DISTANT_MAX_VOL;
            break;
        case MODEL_ANDROM:
            fFrontMaxVol = AE_ANDROM_FRONT_MAX_VOL;
            fRearMaxVol = AE_ANDROM_REAR_MAX_VOL;
            fThrustMaxVol = AE_ANDROM_THRUST_MAX_VOL;
            fDistantMaxVol = AE_ANDROM_DISTANT_MAX_VOL;
            break;
        default:
            bEngineOn = FALSE;
            break;
    }

    if (!bEngineOn)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);

        return;
    }

    mCamera = TheCamera.GetMatrix();
    CameraToVehicle = m_pGameEntity->GetPosition() - TheCamera.GetPosition();
    CameraToVehicle.Normalise();
    xy = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CameraToVehicle);

    fClimb = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f)) * -1.0;
    fRoll = DotProduct(vp.pVehicle->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 1.0f));

    if (fRoll < 0.0f)
        fRoll *= -1.0;

    xy_normalised = (xy + 1.0f) * 0.5f;

    if (fAccelRatio > 0.0f)
        FreqAdd = 0.1f;

    if (fBrakeRatio > 0.0f)
        FreqAdd -= 0.05f;

    FrontLinearVolume = (1.0f - xy_normalised * AE_AIRCRAFT_FRONT_TO_REAR_LEAKAGE) * fEngineSpeed;
    FrontVolume = 20.0f * CAEAudioUtility::AudioLog10(FrontLinearVolume) + fFrontMaxVol;

    RearLinearVolume = (0.5f + (0.5f * xy_normalised)) * fEngineSpeed;
    RearVolume = 20.0f * CAEAudioUtility::AudioLog10(RearLinearVolume) + fRearMaxVol;

    if (fAccelRatio > 0.0f)
        m_CurrentDummyEngineVolume = fThrustMaxVol;
    else
        m_CurrentDummyEngineVolume -= 1.0f * CTimer::GetTimeStepRatio30();

    NearVolume = m_CurrentDummyEngineVolume + 20.0f * CAEAudioUtility::AudioLog10(fEngineSpeed);

    Frequency = (fRoll * 0.1f + fClimb * 0.15f + FreqAdd + 1.0f) * fStalledFrequency;

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = Frequency;

    if (Frequency >= m_CurrentRotorFrequency)
        Frequency = MIN(Frequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        Frequency = MAX(Frequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = Frequency;

    PlayAircraftSound(AE_SOUND_AIRCRAFT_FRONT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_HARRIER_FRONT, FrontVolume, Frequency);

    PlayAircraftSound(AE_SOUND_AIRCRAFT_REAR, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_HARRIER_REAR, RearVolume, Frequency);

    PlayAircraftSound(AE_SOUND_AIRCRAFT_THRUST, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, NearVolume + fStalledVolume, 1.0f);

    PlayAircraftSound(AE_SOUND_AIRCRAFT_JET_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_JET_DIST, fDistantMaxVol, 1.0f);
}

void CAEVehicleAudioEntity::PlayAircraftSound(int16 SoundType, int16 SlotID, int16 SoundID, float Volume, float Frequency)
{
    CAESound LocalSound;
    CVector vFront = CVector(0.0f, 1.0f, 0.0f);

    if (m_EngineSounds[SoundType].SoundPtr == NULL)
    {
        switch (SoundType)
        {
            case AE_SOUND_AIRCRAFT_FRONT:
                LocalSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRollOffFactor(4.0f);
                break;
            case AE_SOUND_AIRCRAFT_REAR:
                LocalSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRollOffFactor(4.0f);
                break;
            case AE_SOUND_AIRCRAFT_NEAR:
                LocalSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRollOffFactor(1.0f);
                LocalSound.SetDoppler(0.4f);
                break;
            case AE_SOUND_AIRCRAFT_DISTANT:
                LocalSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRollOffFactor(6.0f);
                break;
            case AE_SOUND_AIRCRAFT_THRUST:
                LocalSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRollOffFactor(4.5f);
                break;
            case AE_SOUND_AIRCRAFT_JET_DISTANT:
                LocalSound.Initialise(SlotID, SoundID, this, vFront, 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                LocalSound.SetRollOffFactor(50.0f);
                break;
        }

        LocalSound.SetEmittedVolume(Volume);
        LocalSound.SetRelativeFrequency(Frequency);
        LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);

        m_EngineSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&LocalSound);
    }
    else
    {
        m_EngineSounds[SoundType].SoundPtr->SetEmittedVolume(Volume);
        m_EngineSounds[SoundType].SoundPtr->SetRelativeFrequency(Frequency);
    }
}

CVector CAEVehicleAudioEntity::GetAircraftNearPosition()
{
    CVector vTailRotorPos;

    if (m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_HELICOPTOR)
        ((CVehicle*)m_pGameEntity)->GetComponentWorldPosition(TailRotorID, vTailRotorPos);
    else
        vTailRotorPos = m_pGameEntity->GetPosition();

    return vTailRotorPos;
}

void CAEVehicleAudioEntity::ProcessDummyBicycle(cVehicleParams& vp)
{
    float LinearTyreVolume, TyreVolume;
    float fRatio;
    int16 NumContactWheels;
    float TyreFrequency;
    float SprocketFrequency;
    float LinearSprocketVolume, SprocketVolume;
    bool bFreeWheel;
    float FreqShift, LeanAngle;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
            return;

        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        m_State = AE_STATE_CAR_OFF;
        return;
    }

    NumContactWheels = ((CBike*)vp.pVehicle)->nNoOfContactWheels;
    fRatio = MIN(ABS(vp.fSpeed / vp.pTransmission->m_fMaxVelocity), 1.0);
    fRatio = MAX(fRatio, 0.0f);

    LinearTyreVolume = fRatio * (NumContactWheels * 0.25f);
    TyreVolume = 20.0f * CAEAudioUtility::AudioLog10(LinearTyreVolume) + m_fEventVolume + AE_RELATIVE_BIKE_TYRE_VOL;

    TyreFrequency = (NumContactWheels * AE_BICYCLE_TYRE_FREQ_RANGE) * 0.125f + AE_BICYCLE_TYRE_FREQ_RANGE * fRatio + AE_BICYCLE_TYRE_MAX_FREQ;

    LeanAngle = ((CBike*)vp.pVehicle)->RideAnimData.m_fLeanAngle;
    FreqShift = ABS(CMaths::Sin(LeanAngle)) * AE_BICYCLE_TYRE_MAX_FREQ_LEAN_INCREASE;
    TyreFrequency *= 1.0f + FreqShift;

    if (((CBmx*)vp.pVehicle)->m_bIsFreewheeling)
    {
        LinearSprocketVolume = GetBaseVolumeForBicycleTyre(fRatio);
        bFreeWheel = TRUE;
    }
    else
    {
        LinearSprocketVolume = 0.0f;
        bFreeWheel = FALSE;
    }

    SprocketVolume = (20.0f * CAEAudioUtility::AudioLog10(LinearSprocketVolume)) + m_fEventVolume + AE_RELATIVE_BIKE_SPROCKET_VOL;
    SprocketFrequency = AE_BICYCLE_SPROCKET_MIN_FREQ + (fRatio * AE_BICYCLE_SPROCKET_FREQ_RANGE);

    PlayBicycleSound(AE_SOUND_BICYCLE_TYRE, m_DummySlot, SND_GENRL_BICYCLE_D_BICYCLE_TYRE_LOOP, TyreVolume, TyreFrequency);

    PlayBicycleSound(AE_SOUND_BICYCLE_SPROCKET_1, m_DummySlot, SND_GENRL_BICYCLE_D_SPROCKET_LOOP_SLOW, SprocketVolume, SprocketFrequency);

    if (!bFreeWheel && m_bFreeWheelLastFrame)
    {
        PlayBicycleSound(AE_SOUND_BICYCLE_CHAIN_CLANG, m_DummySlot, SND_GENRL_BICYCLE_D_SPROCKET_LOOP_SLOW, TyreVolume, 1.0f);
    }

    m_bFreeWheelLastFrame = bFreeWheel;
}

void CAEVehicleAudioEntity::ProcessPlayerBicycle(cVehicleParams& vp)
{
    float LinearTyreVolume, TyreVolume;
    float fRatio;
    int16 NumContactWheels;
    float TyreFrequency;
    float SprocketFrequency;
    float LinearSprocketVolume, SprocketVolume;
    bool bFreeWheel;
    static float s_fPrevCrankAngle = 0.0f;
    static float s_VolumeSprintIncrease = 0.0f;
    float FreqShift, LeanAngle;

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
        return;

    if (((CBmx*)vp.pVehicle)->m_fControlPedaling > 5.0f)
    {
        if (s_fPrevCrankAngle * ((CBmx*)vp.pVehicle)->m_fCrankAngle < 0.0f && s_VolumeSprintIncrease == 0.0f)
        {
            s_VolumeSprintIncrease = 6.0f;
        }
    }

    s_VolumeSprintIncrease = MAX(0.0f, s_VolumeSprintIncrease - 0.7f * CTimer::GetTimeStepRatio30());

    NumContactWheels = ((CBike*)vp.pVehicle)->nNoOfContactWheels;
    fRatio = MIN(ABS(vp.fSpeed / vp.pTransmission->m_fMaxVelocity), 1.0);
    fRatio = MAX(fRatio, 0.0f);

    LinearTyreVolume = fRatio * (NumContactWheels * 0.25f);
    TyreVolume = 20.0f * CAEAudioUtility::AudioLog10(LinearTyreVolume) + m_fEventVolume + AE_RELATIVE_BIKE_TYRE_VOL;

    TyreFrequency = (NumContactWheels * AE_BICYCLE_TYRE_FREQ_RANGE) * 0.125f + AE_BICYCLE_TYRE_FREQ_RANGE * fRatio + AE_BICYCLE_TYRE_MAX_FREQ;

    LeanAngle = ((CBike*)vp.pVehicle)->RideAnimData.m_fLeanAngle;
    FreqShift = ABS(CMaths::Sin(LeanAngle)) * AE_BICYCLE_TYRE_MAX_FREQ_LEAN_INCREASE;
    TyreFrequency *= 1.0f + FreqShift;

    if (((CBmx*)vp.pVehicle)->m_bIsFreewheeling)
    {
        LinearSprocketVolume = GetBaseVolumeForBicycleTyre(fRatio);
        bFreeWheel = TRUE;
    }
    else
    {
        LinearSprocketVolume = 0.0f;
        bFreeWheel = FALSE;
    }

    SprocketVolume = (20.0f * CAEAudioUtility::AudioLog10(LinearSprocketVolume)) + m_fEventVolume + AE_RELATIVE_BIKE_SPROCKET_VOL;
    SprocketFrequency = AE_BICYCLE_SPROCKET_MIN_FREQ + (fRatio * AE_BICYCLE_SPROCKET_FREQ_RANGE);

    // each half turn of the cranks while pedalling hard pushes the tyre louder for a moment
    PlayBicycleSound(AE_SOUND_BICYCLE_TYRE, m_DummySlot, SND_GENRL_BICYCLE_D_BICYCLE_TYRE_LOOP, TyreVolume + s_VolumeSprintIncrease, TyreFrequency);

    PlayBicycleSound(AE_SOUND_BICYCLE_SPROCKET_1, m_DummySlot, SND_GENRL_BICYCLE_D_SPROCKET_LOOP_SLOW, SprocketVolume, SprocketFrequency);

    if (!bFreeWheel && m_bFreeWheelLastFrame)
    {
        PlayBicycleSound(AE_SOUND_BICYCLE_CHAIN_CLANG, m_DummySlot, SND_GENRL_BICYCLE_D_SPROCKET_LOOP_SLOW, TyreVolume, 1.0f);
    }

    s_fPrevCrankAngle = ((CBmx*)vp.pVehicle)->m_fCrankAngle;
    m_bFreeWheelLastFrame = bFreeWheel;
}

float CAEVehicleAudioEntity::GetBaseVolumeForBicycleTyre(float fRatio)
{
    static float BicycleTyreVol[5][2] = {{0.0f, 0.0f}, {0.1f, 0.3f}, {0.2f, 0.45f}, {0.5f, 0.85f}, {1.0001f, 1.0f}};
    float fLinearRatio;
    int16 i;

    for (i = 0; i < 5; i++)
    {
        if (BicycleTyreVol[i][0] > fRatio)
            break;
    }

    if (fRatio > 1.0 || i == 5)
        return BicycleTyreVol[4][1];

    if (fRatio < 0.0f || i == 0)
        return BicycleTyreVol[0][1];

    fLinearRatio = (fRatio - BicycleTyreVol[i - 1][0]) / (BicycleTyreVol[i][0] - BicycleTyreVol[i - 1][0]);

    return BicycleTyreVol[i - 1][1] + fLinearRatio * (BicycleTyreVol[i][1] - BicycleTyreVol[i - 1][1]);
}

void CAEVehicleAudioEntity::PlayBicycleSound(int16 SoundType, int16 SlotID, int16 SoundID, float Volume, float Frequency)
{
    CAESound LocalSound;
    int16 RandomClang;
    int16 ClangSoundId;
    int16 ClangSoundStartPercent;
    // the clang sounds, with the percentage they start at
    static int16 RandomClangValues[4][2] = {
        {SND_GENRL_COLLISIONS_BIKE_CRASH1, 38}, {SND_GENRL_COLLISIONS_BIKE_CRASH3, 25}, {SND_GENRL_COLLISIONS_BIKE_CRASH4, 25}, {SND_GENRL_COLLISIONS_BIKE_CRASH5, 50}};

    if (m_DummySlot == -1)
        return;

    switch (SoundType)
    {
        case AE_SOUND_BICYCLE_TYRE:
            if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
                return;
            break;
        case AE_SOUND_BICYCLE_SPROCKET_1:
            if (m_DummySlot == -1 || !AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
                return;
            break;
        case AE_SOUND_BICYCLE_CHAIN_CLANG:
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
                return;
            break;
    }

    if (SoundType == AE_SOUND_BICYCLE_CHAIN_CLANG)
    {
        if (m_EngineSounds[SoundType].SoundPtr == NULL)
        {
            RandomClang = CAEAudioUtility::GetRandomNumberInRange(0, 3);
            ClangSoundId = RandomClangValues[RandomClang][0];
            ClangSoundStartPercent = RandomClangValues[RandomClang][1];
            LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, ClangSoundId, this, m_pGameEntity->GetPosition(), Volume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            LocalSound.SetEmittedVolume(Volume);
            LocalSound.SetRelativeFrequency(Frequency);
            LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE);
            LocalSound.SetPlayTime(ClangSoundStartPercent);

            m_EngineSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&LocalSound);
        }
    }
    else
    {
        if (m_EngineSounds[SoundType].SoundPtr == NULL)
        {
            switch (SoundType)
            {
                case AE_SOUND_BICYCLE_TYRE:
                    LocalSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    LocalSound.SetRollOffFactor(2.5f);
                    break;
                case AE_SOUND_BICYCLE_SPROCKET_1:
                    LocalSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), 0.0f, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    LocalSound.SetRollOffFactor(1.5f);
                    break;
                default:
                    return;
            }

            LocalSound.SetEmittedVolume(Volume);
            LocalSound.SetRelativeFrequency(Frequency);
            LocalSound.SetEnvironment(SOUND_REQUEST_UPDATES);

            m_EngineSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&LocalSound);
        }
        else
        {
            m_EngineSounds[SoundType].SoundPtr->SetEmittedVolume(Volume);
            m_EngineSounds[SoundType].SoundPtr->SetRelativeFrequency(Frequency);
        }
    }
}

float CAEVehicleAudioEntity::GetFlyingMetalVolume(CPhysical* pPhysical)
{
    float fTurnSpeedSqr;
    float Volume;

    fTurnSpeedSqr = MIN(pPhysical->m_vecTurnSpeed.MagnitudeSqr(), 0.75f * 0.75f);
    fTurnSpeedSqr = fTurnSpeedSqr / (0.75f * 0.75f);

    if (fTurnSpeedSqr < 0.00001f * 0.00001f)
        return AE_VOLUME_SILENT;
    else
        Volume = 10.0f * CAEAudioUtility::AudioLog10(fTurnSpeedSqr);

    return Volume;
}

void CAEVehicleAudioEntity::ProcessVehicleSirenAlarmHorn(cVehicleParams& VehicleParams)
{
    bool bHornOn = FALSE;
    bool bSirenOn = FALSE;
    bool bFastSirenOn = FALSE;

    // sa-mp: horn and siren run as a player vehicle while a ped sits at the wheel, as a physics one otherwise
    CVehicle* pHornVehicle = VehicleParams.pVehicle;
    int32 nSavedStatus = pHornVehicle->GetStatus();
    if (pNetGame && nSavedStatus != STATUS_WRECKED)
        pHornVehicle->SetStatus(pHornVehicle->pDriver && pHornVehicle->pDriver->m_nPedFlags.bInVehicle ? STATUS_PLAYER : STATUS_PHYSICS);

    GetSirenState(&bSirenOn, &bFastSirenOn, VehicleParams);

    if (!bSirenOn)
    {
        if (VehicleParams.pVehicle->IsAlarmActivated())
        {
            uint32 nTimer = CTimer::GetTimeInMilliseconds();

            if (nTimer > VehicleParams.pVehicle->m_cHorn)
                VehicleParams.pVehicle->m_cHorn = nTimer + 750;

            bHornOn = VehicleParams.pVehicle->m_cHorn < nTimer + 375;
        }
        else
        {
            GetHornState(&bHornOn, VehicleParams);
        }
    }

    PlayHornOrSiren(bHornOn, bSirenOn, bFastSirenOn, VehicleParams);

    m_bHornOn = bHornOn;
    m_bSirenOn = bSirenOn;
    m_bFastSirenOn = bFastSirenOn;

    if (pNetGame)
        pHornVehicle->SetStatus(nSavedStatus);
}

void CAEVehicleAudioEntity::GetHornState(bool* pbHornOn, cVehicleParams& VehicleParams)
{
    if (m_bWreckedVehicle)
    {
        *pbHornOn = FALSE;
        return;
    }

    if (VehicleParams.pVehicle->IsAlarmActivated())
    {
        *pbHornOn = FALSE;
    }
    else if (VehicleParams.pVehicle->m_cHorn > 0)
    {
        *pbHornOn = TRUE;
    }
    else
    {
        *pbHornOn = FALSE;
    }
}

void CAEVehicleAudioEntity::GetSirenState(bool* pbSirenOn, bool* pbFastSirenOn, cVehicleParams& VehicleParams)
{
    if (!m_bWreckedVehicle && m_bUsesSiren)
    {
        if (VehicleParams.pVehicle->m_nVehicleFlags.bSirenOrAlarm)
        {
            *pbSirenOn = TRUE;

            if (VehicleParams.pVehicle->GetStatus() == STATUS_ABANDONED)
            {
                *pbSirenOn = FALSE;
                return;
            }

            if (VehicleParams.pVehicle->m_cHorn && VehicleParams.pVehicle->GetModelIndex() != MODEL_MRWHOOP)
            {
                *pbFastSirenOn = TRUE;
            }
            else
            {
                *pbFastSirenOn = FALSE;
            }
        }
        else
        {
            *pbSirenOn = FALSE;
        }
    }
    else
    {
        *pbSirenOn = FALSE;
    }
}

void CAEVehicleAudioEntity::PlayHornOrSiren(bool bHornOn, bool bSirenOn, bool bFastSirenOn, cVehicleParams& VehicleParams)
{
    bool bSlowSirenOnLastFrame = FALSE, bSlowSirenOn = FALSE;
    float fEventVolumeSiren, fEventVolumeBell, fEventVolumeHorn;

    fEventVolumeHorn = m_pAudioEventVolumes[AUDIO_EVENT_CAR_HORN];
    fEventVolumeBell = m_pAudioEventVolumes[AUDIO_EVENT_BIKE_BELL];
    fEventVolumeSiren = m_pAudioEventVolumes[AUDIO_EVENT_SIREN];

    // the horn type is the horn's sound in its bank; a bicycle bell (SND_GENRL_HORN_BIKEBELL) rings once and fades out
    if (m_VehicleAudioSetting.HornType == SND_GENRL_HORN_BIKEBELL)
    {
        if (bHornOn && !m_bHornOn)
        {
            if (m_HornSoundPtr)
            {
                m_HornSoundPtr->StopSoundAndForget();
                m_HornSoundPtr = NULL;
            }

            m_HornVolume = fEventVolumeBell;

            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN) &&
                !AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
                return;

            ScratchSound.Initialise(SND_BANK_SLOT_HORN_AND_SIREN, m_VehicleAudioSetting.HornType, this, m_pGameEntity->GetPosition(), m_HornVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f,
                                    0);
            ScratchSound.SetRelativeFrequency(1.0f);
            ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            ScratchSound.SetRollOffFactor(2.5f);
            ScratchSound.SetDoppler(AE_HORN_DOPPLER);
            m_HornSoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
        }
        else
        {
            m_HornVolume = MAX(m_HornVolume - AE_BIKE_BELL_VOLUME_DEC * CTimer::GetTimeStepRatio30(), AE_VOLUME_SILENT);
            if (m_HornSoundPtr)
            {
                if (m_HornVolume > AE_VOLUME_SILENT)
                {
                    m_HornSoundPtr->SetEmittedVolume(m_HornVolume);
                }
                else
                {
                    m_HornSoundPtr->StopSoundAndForget();
                    m_HornSoundPtr = NULL;
                }
            }
        }
    }
    else if (bHornOn)
    {
        if (!m_bHornOn)
        {
            if (m_VehicleAudioSetting.HornType <= 0)
                return;
            if (m_VehicleAudioSetting.HornType > 9)
                return;

            m_HornVolume = fEventVolumeHorn + m_VehicleAudioSetting.EngineVolumeOffset;

            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN) &&
                !AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
                return;

            if (m_HornSoundPtr)
                return;

            ScratchSound.Initialise(SND_BANK_SLOT_HORN_AND_SIREN, m_VehicleAudioSetting.HornType, this, m_pGameEntity->GetPosition(), m_HornVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f,
                                    0);
            ScratchSound.SetRelativeFrequency(m_VehicleAudioSetting.HornPitch);
            ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            ScratchSound.SetRollOffFactor(2.5f);
            ScratchSound.SetDoppler(AE_HORN_DOPPLER);
            m_HornSoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
        }
    }
    else if (m_bHornOn && m_HornSoundPtr)
    {
        m_HornSoundPtr->StopSoundAndForget();
        m_HornSoundPtr = NULL;
    }

    bSlowSirenOn = (bSirenOn && (!bFastSirenOn));
    bSlowSirenOnLastFrame = (m_bSirenOn && (!m_bFastSirenOn));

    if (bSlowSirenOn && !bSlowSirenOnLastFrame)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN))
            return;

        if (m_SirenSoundPtr)
            return;

        if (VehicleParams.pVehicle->GetModelIndex() == MODEL_MRWHOOP) // mrwhoop: the ice cream van's jingle
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_ICEVAN_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
                return;
            ScratchSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_ICEVAN_P_ZZICE_TUNE, this, m_pGameEntity->GetPosition(), fEventVolumeSiren, 1.0f, 1.0f, 1.0f, 0, 0,
                                    0.0f, 0);
        }
        else
        {
            ScratchSound.Initialise(SND_BANK_SLOT_HORN_AND_SIREN, SND_GENRL_HORN_SIREN_LONG, this, m_pGameEntity->GetPosition(), fEventVolumeSiren, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f,
                                    0);
        }
        ScratchSound.SetRelativeFrequency(1.0f);
        ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
        ScratchSound.SetRollOffFactor(3.0f);
        ScratchSound.SetDoppler(AE_SIREN_DOPPLER);
        m_SirenSoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
    }
    else if (!bSlowSirenOn && bSlowSirenOnLastFrame)
    {
        if (m_SirenSoundPtr)
        {
            m_SirenSoundPtr->StopSoundAndForget();
            m_SirenSoundPtr = NULL;
        }
    }

    if (bFastSirenOn && !m_bFastSirenOn)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN))
            return;

        if (!m_FastSirenSoundPtr)
        {
            ScratchSound.Initialise(SND_BANK_SLOT_HORN_AND_SIREN, SND_GENRL_HORN_SIREN_SHORT, this, m_pGameEntity->GetPosition(), fEventVolumeSiren, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f,
                                    0);
            ScratchSound.SetRelativeFrequency(1.0f);
            ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            ScratchSound.SetRollOffFactor(3.0f);
            ScratchSound.SetDoppler(AE_SIREN_DOPPLER);
            m_FastSirenSoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
        }
    }
    else if (!bFastSirenOn && m_bFastSirenOn)
    {
        if (m_FastSirenSoundPtr)
        {
            m_FastSirenSoundPtr->StopSoundAndForget();
            m_FastSirenSoundPtr = NULL;
        }
    }
}

void CAEVehicleAudioEntity::ProcessBoatEngine(cVehicleParams& VehicleParams)
{
    CBoat* pBoat;
    bool bPlayer;
    float TargetFreq, TargetVol;
    float fScaledEngineSpeed;
    float fAngle;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        return;
    }

    pBoat = (CBoat*)VehicleParams.pVehicle;

    if (!pBoat->m_nVehicleFlags.bEngineOn || m_bWreckedVehicle)
    {
        StopGenericEngineSound(AE_SOUND_BOAT_ENGINE);
        StopGenericEngineSound(AE_SOUND_BOAT_DISTANT);
        return;
    }

    bPlayer = s_pPlayerDriver && m_bPlayerDriven;
    if (bPlayer)
        GetAccelAndBrake(VehicleParams);

    fAngle = CMaths::Min(1.0f - DotProduct(VehicleParams.pVehicle->GetMatrix().GetUp(), CVector(0.0f, 0.0f, 1.0f)), 1.0f);

    fScaledEngineSpeed = CLAMP(pBoat->m_fEngineSpeed * 3.0f, 0.0f, 1.0f);

    if (pBoat->m_nBoatFlags.bBoatEngineInWater)
        TargetFreq = (1.0f - 0.6f) * fScaledEngineSpeed + 0.6f;
    else
        TargetFreq = AE_BOAT_FREQ_RANGE_OUT_OF_WATER * fScaledEngineSpeed + 0.6f;

    TargetFreq += fAngle * AE_BOAT_ANGLE_FREQ_FACTOR;

    TargetVol = -3.0f + (fScaledEngineSpeed * 3.0f);

    if (m_CurrentDummyEngineFrequency < 0.0f)
        m_CurrentDummyEngineFrequency = TargetFreq;
    if (m_CurrentDummyEngineVolume < 0.0f)
        m_CurrentDummyEngineVolume = TargetVol;

    if (TargetFreq > m_CurrentDummyEngineFrequency)
        TargetFreq = MIN(TargetFreq, m_CurrentDummyEngineFrequency + 0.02f * CTimer::GetTimeStepRatio30());
    else
        TargetFreq = MAX(TargetFreq, m_CurrentDummyEngineFrequency - 0.02f * CTimer::GetTimeStepRatio30());

    if (TargetVol > m_CurrentDummyEngineVolume)
        TargetVol = MIN(TargetVol, m_CurrentDummyEngineVolume + 3.0f * CTimer::GetTimeStepRatio30());
    else
        TargetVol = MAX(TargetVol, m_CurrentDummyEngineVolume - 3.0f * CTimer::GetTimeStepRatio30());

    if (CWeather::UnderWaterness >= 0.5f)
    {
        UpdateBoatSound(AE_SOUND_BOAT_ENGINE, m_DummySlot, 0, 1.0f, AE_VOLUME_SILENT);
        UpdateBoatSound(AE_SOUND_BOAT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_UNDERWATER_BOAT_LOOP, TargetFreq, TargetVol + 6.0f);
    }
    else
    {
        UpdateBoatSound(AE_SOUND_BOAT_ENGINE, m_DummySlot, 0, TargetFreq, TargetVol);
        UpdateBoatSound(AE_SOUND_BOAT_DISTANT, SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_UNDERWATER_BOAT_LOOP, 1.0f, AE_VOLUME_SILENT);
    }

    m_CurrentDummyEngineVolume = TargetVol;
    m_CurrentDummyEngineFrequency = TargetFreq;
}

void CAEVehicleAudioEntity::UpdateBoatSound(int16 SoundType, int16 SlotID, int16 SoundID, float Frequency, float Volume)
{
    if (m_VehicleAudioSetting.VehicleAudioType != AE_AIRCRAFT_SEAPLANE && SoundType != AE_SOUND_BOAT_WATER_SKIM)
    {
        if (m_DummySlot == -1)
            return;
    }

    Volume += m_fEventVolume;

    if (m_EngineSounds[SoundType].SoundPtr == NULL)
    {
        switch (SoundType)
        {
            case AE_SOUND_BOAT_ENGINE:
                if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
                    return;
                ScratchSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), Volume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                ScratchSound.SetRollOffFactor(AE_BOAT_ROLL_OFF);
                break;
            case AE_SOUND_BOAT_DISTANT:
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
                    return;
                ScratchSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), Volume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                ScratchSound.SetRollOffFactor(AE_BOAT_DISTANT_ROLL_OFF);
                break;
            case AE_SOUND_BOAT_WATER_SKIM:
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
                    return;
                ScratchSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), Volume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                ScratchSound.SetRollOffFactor(AE_WATER_SKIM_ROLL_OFF);
                break;
            default:
                return;
        }

        ScratchSound.SetEmittedVolume(Volume);
        ScratchSound.SetRelativeFrequency(Frequency);
        ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
        m_EngineSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
    }
    else
    {
        m_EngineSounds[SoundType].SoundPtr->SetEmittedVolume(Volume);
        m_EngineSounds[SoundType].SoundPtr->SetRelativeFrequency(Frequency);
    }
}

void CAEVehicleAudioEntity::StopGenericEngineSound(int16 SoundType)
{
    if (m_EngineSounds[SoundType].SoundPtr)
    {
        m_EngineSounds[SoundType].SoundPtr->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
        m_EngineSounds[SoundType].SoundPtr->StopSound();
        m_EngineSounds[SoundType].SoundPtr = NULL;
    }
}

void CAEVehicleAudioEntity::ProcessBoatMovingOverWater(cVehicleParams& VehicleParams)
{
    float fRatio;
    float fVolume;
    float fLinearVolume;
    float fFrequency;
    CBoat* pBoat;
    float fAbsSpeed;

    pBoat = (CBoat*)VehicleParams.pVehicle;
    fAbsSpeed = CMaths::Abs(VehicleParams.fSpeed);

    fRatio = MIN(fAbsSpeed, 0.75f) / 0.75f;

    if (pBoat->m_nBoatFlags.bBoatInWater)
        fLinearVolume = fRatio;
    else
        fLinearVolume = 0.0f;

    if (fLinearVolume < 0.00001f)
    {
        fVolume = AE_VOLUME_SILENT;
    }
    else
    {
        if (m_VehicleAudioSetting.VehicleAudioType == AE_AIRCRAFT_SEAPLANE)
            fVolume = 20.0f * CAEAudioUtility::AudioLog10(fLinearVolume) + AE_WATER_SKIM_VOLUME_SEAPLANE;
        else
            fVolume = CAEAudioUtility::AudioLog10(fLinearVolume) * 20.0f + AE_WATER_SKIM_VOLUME;
    }

    fFrequency = 0.8f + (fRatio * (1.0f - 0.8f));

    if (CWeather::UnderWaterness >= 0.5f)
    {
        fFrequency *= AE_UNDER_WATER_FREQ_SCALING;
        fVolume += AE_UNDER_WATER_VOLUME_INCREASE;
    }

    UpdateBoatSound(AE_SOUND_BOAT_WATER_SKIM, SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, fFrequency, fVolume);
}

void CAEVehicleAudioEntity::ProcessDummyTrainEngine(cVehicleParams& VehicleParams)
{
    CTrain* pTrain;
    float fRatio;
    float fVolume;
    float fFrequency;
    float fLinearSpeed;
    float Gas;
    float PitchWithHeightAdj;
    float fCosAngle;

    float fMinEngineVolume;
    float fMinEngineFrequency;
    float fEngineFrequencyRange;
    float fPitchOnHill;

    CVector vUp(0.0f, 0.0f, 1.0f);
    CPad* pPad = CPad::GetPad(0);

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        return;
    }

    if (m_DummyEngineBank == SND_BANK_GENRL_TRAM_D)
    {
        fMinEngineVolume = AE_TRAM_ENGINE_VOLUME;
        fMinEngineFrequency = AE_TRAM_MIN_FREQ;
        fEngineFrequencyRange = AE_TRAM_FREQ_RANGE;
        fPitchOnHill = AE_TRAM_PITCH_ON_HILL;
    }
    else
    {
        fMinEngineVolume = AE_TRAIN_ENGINE_MIN_VOLUME;
        fMinEngineFrequency = AE_TRAIN_MIN_FREQ;
        fEngineFrequencyRange = AE_TRAIN_FREQ_RANGE;
        fPitchOnHill = AE_TRAIN_PITCH_ON_HILL;
    }

    pTrain = (CTrain*)VehicleParams.pVehicle;

    if (!pTrain->m_nTrainFlags.bEngine)
    {
        StopGenericEngineSound(AE_SOUND_CAR_REV);
        return;
    }

    fCosAngle = DotProduct(pTrain->GetMatrix().GetForward(), vUp);
    PitchWithHeightAdj = fPitchOnHill * MIN(MAX(fCosAngle, -0.3), 0.3);

    if (!pTrain->m_nTrainFlags.bDerailed)
        fLinearSpeed = pTrain->LinearSpeed;
    else
        fLinearSpeed = 0.0f;

    if (pTrain->m_nTrainFlags.bDirection == 0)
        fLinearSpeed = -fLinearSpeed;

    if (!pTrain->m_nTrainFlags.bDerailed)
        fRatio = CLAMP(ABS(fLinearSpeed), 0.0f, 1.0f);
    else
        fRatio = 0.0f;

    if (m_DummyEngineBank == SND_BANK_GENRL_TRAM_D)
        fVolume = 20.0f * CAEAudioUtility::AudioLog10(fRatio) + fMinEngineVolume;
    else
        fVolume = fMinEngineVolume;

    if (pTrain->GetStatus() == STATUS_PLAYER)
    {
        if (ABS(fLinearSpeed) < 0.001f)
            Gas = pPad->GetAccelerate() - pPad->GetBrake();
        else if (fLinearSpeed > 0.0f)
            Gas = pPad->GetAccelerate();
        else
            Gas = -pPad->GetBrake();

        fVolume += (Gas / 255.0f) * AE_TRAIN_ENGINE_PLAYER_VOLUME_BOOST;
    }

    fFrequency = fMinEngineFrequency + (fRatio * fEngineFrequencyRange);
    fFrequency = fFrequency * (PitchWithHeightAdj + 1.0f);

    UpdateTrainSound(AE_SOUND_TRAIN_ENGINE, m_DummySlot, AE_TRAIN_ENGINE_SLOW, fFrequency, fVolume);
}

void CAEVehicleAudioEntity::UpdateTrainSound(int16 SoundType, int16 SlotID, int16 SoundID, float Frequency, float Volume)
{
    if (m_DummySlot == -1)
        return;

    Volume += m_fEventVolume;

    if (m_EngineSounds[SoundType].SoundPtr == NULL)
    {
        switch (SoundType)
        {
            case AE_SOUND_TRAIN_ENGINE:
                if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
                    return;
                ScratchSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), Volume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                if (m_DummyEngineBank == SND_BANK_GENRL_TRAM_D)
                    ScratchSound.SetRollOffFactor(AE_TRAM_ENGINE_ROLL_OFF);
                else
                    ScratchSound.SetRollOffFactor(AE_TRAIN_ENGINE_ROLL_OFF);
                break;
            case AE_SOUND_TRAIN_TRACK:
                if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
                    return;
                ScratchSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), Volume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                if (m_DummyEngineBank == SND_BANK_GENRL_TRAM_D)
                    ScratchSound.SetRollOffFactor(AE_TRAM_TRACK_ROLL_OFF);
                else
                    ScratchSound.SetRollOffFactor(AE_TRAIN_TRACK_ROLL_OFF);
                break;
            case AE_SOUND_TRAIN_DISTANT:
                ScratchSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), Volume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                ScratchSound.SetRollOffFactor(AE_TRAIN_DISTANT_ROLL_OFF);
                break;
            default:
                return;
        }

        ScratchSound.SetEmittedVolume(Volume);
        ScratchSound.SetRelativeFrequency(Frequency);
        ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
        m_EngineSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
    }
    else
    {
        m_EngineSounds[SoundType].SoundPtr->SetEmittedVolume(Volume);
        m_EngineSounds[SoundType].SoundPtr->SetRelativeFrequency(Frequency);
    }
}

void CAEVehicleAudioEntity::ProcessTrainTrackSound(cVehicleParams& VehicleParams)
{
    CTrain* pTrain;
    CTrain* pPreviousCarriage;
    float fRatio;
    float fLinearVolume, fVolume;
    float fFrequency;
    float fAntiPhasingFreq;
    int16 CurrentCarriageNumber;

    float fMaxTrackVolume;
    float fMinTrackFrequency;
    float fTrackFrequencyRange;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        return;
    }

    if (m_DummyEngineBank == SND_BANK_GENRL_TRAM_D)
    {
        fMaxTrackVolume = AE_TRAM_TRACK_VOLUME;
        fMinTrackFrequency = AE_TRAM_TRACK_MIN_FREQ;
        fTrackFrequencyRange = AE_TRAM_TRACK_FREQ_RANGE;
    }
    else
    {
        fMaxTrackVolume = AE_TRAIN_TRACK_VOLUME;
        fMinTrackFrequency = AE_TRAIN_MIN_FREQ;
        fTrackFrequencyRange = AE_TRAIN_FREQ_RANGE;
    }

    pTrain = (CTrain*)VehicleParams.pVehicle;

    if (!pTrain->m_nTrainFlags.bDerailed)
        fRatio = CLAMP(ABS(pTrain->LinearSpeed), 0.0f, 1.0f);
    else
        fRatio = 0.0f;

    fLinearVolume = fRatio;
    if (fLinearVolume < 0.00001f)
        fVolume = AE_VOLUME_SILENT;
    else
        fVolume = 20.0f * CAEAudioUtility::AudioLog10(fLinearVolume) + fMaxTrackVolume;

    CurrentCarriageNumber = 0;
    pPreviousCarriage = pTrain;
    while (pPreviousCarriage)
    {
        pPreviousCarriage = pPreviousCarriage->pLinkedToForward;
        CurrentCarriageNumber++;
    }

    fAntiPhasingFreq = gfCarriageFrequencyVariations[CurrentCarriageNumber % 5];
    fFrequency = fRatio * fTrackFrequencyRange;
    fFrequency += fMinTrackFrequency;
    fFrequency *= fAntiPhasingFreq;

    UpdateTrainSound(AE_SOUND_TRAIN_TRACK, m_DummySlot, AE_TRAIN_TRACK, fFrequency, fVolume);
}

void CAEVehicleAudioEntity::ProcessPlayerTrainBrakes(cVehicleParams& VehicleParams)
{
    static float fTrainBrakeVolume[4][2] = {{0.0f, 0.0f}, {0.001f, 0.0f}, {0.1f, 1.0f}, {1.0001f, 1.0f}};

    CPad* pPad = CPad::GetPad(0);

    CTrain* pTrain = (CTrain*)VehicleParams.pVehicle;

    float fLinearSpeed;

    if (!pTrain->m_nTrainFlags.bDerailed)
        fLinearSpeed = pTrain->LinearSpeed;
    else
        fLinearSpeed = 0.0f;

    // the speed is along the track; make it relative to the way the train faces
    if (!pTrain->m_nTrainFlags.bDirection)
        fLinearSpeed = -fLinearSpeed;

    float fRatio = CLAMP(ABS(fLinearSpeed), 0.0f, 1.0f);
    float Brake = 0.0f;
    float Gas = 0.0f;

    if (pTrain->GetStatus() == STATUS_PLAYER)
    {
        if (ABS(fLinearSpeed) < 0.001f)
        {
            Brake = 0.0f;
            Gas = pPad->GetAccelerate();
            Gas = pPad->GetBrake();
        }
        else if (fLinearSpeed > 0.0f)
        {
            Brake = pPad->GetBrake();
            Gas = pPad->GetAccelerate();
        }
        else
        {
            Gas = pPad->GetBrake();
            Brake = pPad->GetAccelerate();
        }
    }

    if (pTrain->m_nTrainFlags.bDerailed)
    {
        PlayTrainBrakeSound(-1, 1.0f, AE_VOLUME_SILENT);
        return;
    }

    if (!pTrain->m_nTrainFlags.bEngine)
    {
        PlayTrainBrakeSound(-1, 1.0f, AE_VOLUME_SILENT);
        return;
    }

    float fNormalisedBrake = Brake / 255.0f;
    float fFrequency = AE_TRAIN_BRAKE_MIN_FREQUENCY + (fRatio * AE_TRAIN_BRAKE_FREQUENCY_RANGE);
    float fLinearVolume = CAEAudioUtility::GetPiecewiseLinear(fRatio, 4, fTrainBrakeVolume);
    fLinearVolume = fNormalisedBrake * fLinearVolume;

    if (fLinearVolume < 0.00001f)
    {
        PlayTrainBrakeSound(-1, fFrequency, AE_VOLUME_SILENT);
    }
    else
    {
        float fVolume = 20.0f * CAEAudioUtility::AudioLog10(fLinearVolume) + AE_TRAIN_BRAKE_MAX_VOLUME;
        PlayTrainBrakeSound(SND_GENRL_TRAIN_P_TRAIN_BRAKES_A, fFrequency, fVolume);
    }
}

void CAEVehicleAudioEntity::PlayTrainBrakeSound(int16 SurfaceSoundID, float Frequency, float VehicleRelativeVolume)
{
    CAESound LocalSound;
    float Volume;

    if (m_PlayerEngineBank == -1 || !AEAudioHardware.IsSoundBankLoaded(m_PlayerEngineBank, SND_BANK_SLOT_PLAYER_ENGINE_P))
        return;

    Volume = VehicleRelativeVolume + m_fEventVolume;

    if (m_SurfaceSoundID == SurfaceSoundID)
    {
        if (m_SurfaceSoundID == -1)
            return;
        m_SkidSound.UpdateTwinLoopSound(m_pGameEntity->GetPosition(), Volume, Frequency);
        return;
    }

    if (m_SkidSound.GetCurrentlyInUse())
        m_SkidSound.StopSoundAndForget();
    m_SurfaceSoundID = SurfaceSoundID;
    if (SurfaceSoundID == -1)
        return;
    m_SkidSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SurfaceSoundID, SurfaceSoundID + 1, this, 200, 1000, -1, -1);
    m_SkidSound.PlayTwinLoopSound(m_pGameEntity->GetPosition(), Volume, Frequency, AE_TRAIN_BRAKE_ROLL_OFF, 1.0f, 0);
}

void CAEVehicleAudioEntity::ProcessSpecialVehicle(cVehicleParams& VehicleParams)
{
    switch (VehicleParams.pVehicle->GetModelIndex())
    {
        case MODEL_RCRAIDER:
        case MODEL_RCGOBLIN:
            ProcessDummyRCHeli(VehicleParams);
            break;
        case MODEL_RCBARON:
            ProcessDummyRCPlane(VehicleParams);
            break;
        case MODEL_RCBANDIT:
        case MODEL_RCTIGER:
            // both arms do the same, as in the original
            if (m_bPlayerDriven)
                ProcessDummyRCCar(VehicleParams);
            else
                ProcessDummyRCCar(VehicleParams);
            break;
        case MODEL_VORTEX:
            ProcessDummyHovercraft(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            ProcessVehicleSirenAlarmHorn(VehicleParams);
            break;
        case MODEL_CADDY:
            ProcessVehicleRoadNoise(VehicleParams);
            ProcessVehicleSkidding(VehicleParams);
            ProcessVehicleFlatTyre(VehicleParams);
            ProcessVehicleSirenAlarmHorn(VehicleParams);
            // as for the RC cars above
            if (m_bPlayerDriven)
                ProcessDummyGolfCart(VehicleParams);
            else
                ProcessDummyGolfCart(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            ProcessEngineDamage(VehicleParams);
            break;
        case MODEL_ARTICT1:
        case MODEL_ARTICT2:
        case MODEL_PETROTR:
        case MODEL_ARTICT3:
            ProcessVehicleRoadNoise(VehicleParams);
            ProcessRainOnVehicle(VehicleParams);
            break;
    }
}

void CAEVehicleAudioEntity::ProcessPlayerCombine(cVehicleParams& vp)
{
    float fRatio;
    float fVolume;

    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HARVESTER_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
    {
        if (vp.pVehicle->m_nVehicleFlags.bEngineOn)
        {
            fRatio = vp.fSpeed / AE_COMBINE_MAX_ROTATE_SPEED;
            fRatio = CLAMP(fRatio, 0.0f, 1.0f);
            fVolume = AE_COMBINE_LOOP_VOL + 20 * CAEAudioUtility::AudioLog10(fRatio);
            UpdateGenericVehicleSound(AE_SOUND_MOVING_PARTS, SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_HARVESTER_P, SND_GENRL_HARVESTER_P_ZZHARVEST_LOOP, 1.0f, fVolume, 2.0f);
        }
        else
        {
            StopGenericEngineSound(AE_SOUND_MOVING_PARTS);
        }
    }
}

void CAEVehicleAudioEntity::ProcessDummyRCPlane(cVehicleParams& vp)
{
    float fFrequency;
    float fVolume, fLinearVolume;
    float fClimb, fRoll;
    float FreqAdd = 0.0f;
    int16 i;
    float fSpinNorm;
    CAutomobile* pAutomobile;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
        {
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            m_State = AE_STATE_CAR_OFF;
        }
        return;
    }

    if (m_bWreckedVehicle)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);
        return;
    }

    pAutomobile = (CAutomobile*)vp.pVehicle;
    fSpinNorm = ((CPlane*)pAutomobile)->m_fEngineSpeed / 0.34f;

    if (s_pPlayerDriver && m_bPlayerDriven)
    {
        GetAccelAndBrake(vp);
    }
    else
    {
        vp.ThisAccel = 0;
        vp.ThisBrake = 0;
    }

    if (vp.ThisAccel > 0)
        FreqAdd = 0.1f;
    if (vp.ThisBrake > 0)
        FreqAdd = -0.05f;

    fClimb = DotProduct(vp.pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f)) * -1.0;
    fRoll = DotProduct(vp.pVehicle->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 1.0f));

    if (fRoll < 0.0f)
        fRoll *= -1.0;

    if (fSpinNorm > 1.0f)
        fSpinNorm = 1.0f;

    if (fSpinNorm < 0.2f)
        fLinearVolume = 0.0f;
    else
        fLinearVolume = (fSpinNorm - 0.2f) / 0.8f;

    fLinearVolume = MAX(fLinearVolume, 0.2);

    fVolume = CAEAudioUtility::AudioLog10(fLinearVolume) * 20.0f + AE_RC_AIRCRAFT_MAX_VOL;

    fFrequency = fRoll * 0.1f + fClimb * 0.15f + FreqAdd + 1.0f;

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = fFrequency;

    if (fFrequency >= m_CurrentRotorFrequency)
        fFrequency = MIN(fFrequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        fFrequency = MAX(fFrequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = fFrequency;

    PlayAircraftSound(AE_SOUND_CAR_ID, m_DummySlot, SND_GENRL_RC_PLANE_D_RC_PLANE_REV, fVolume, fFrequency);
}

void CAEVehicleAudioEntity::ProcessDummyRCHeli(cVehicleParams& vp)
{
    float fFrequency;
    float fVolume, fLinearVolume;
    float fAngle;
    float FreqAdd = 0.0f;
    int16 i;
    float fSpinNorm;
    CAutomobile* pAutomobile;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
        {
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            m_State = AE_STATE_CAR_OFF;
        }
        return;
    }

    if (m_bWreckedVehicle)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);
        return;
    }

    pAutomobile = (CAutomobile*)vp.pVehicle;
    fSpinNorm = pAutomobile->m_aWheelAngularVelocity[1] / 0.22f;

    if (s_pPlayerDriver && m_bPlayerDriven)
    {
        GetAccelAndBrake(vp);
    }
    else
    {
        vp.ThisAccel = 0;
        vp.ThisBrake = 0;
    }

    if (vp.ThisAccel > 0)
        FreqAdd = 0.1f;
    if (vp.ThisBrake > 0)
        FreqAdd = -0.05f;

    fAngle = (1.0f - DotProduct(vp.pVehicle->GetMatrix().GetUp(), CVector(0.0f, 0.0f, 1.0f))) * 0.5f;
    fAngle = MIN(fAngle / AE_MAX_RC_ANGLE, 1.0f);

    if (fSpinNorm > 1.0f)
        fSpinNorm = 1.0f;

    if (fSpinNorm < 0.2f)
        fLinearVolume = 0.0f;
    else
        fLinearVolume = (fSpinNorm - 0.2f) / 0.8f;

    fLinearVolume = MAX(fLinearVolume, 0.2);

    fVolume = 20.0f * CAEAudioUtility::AudioLog10(fLinearVolume) + AE_RC_HELI_MAX_VOL;

    fFrequency = fLinearVolume * (1.0f - 0.8f) + fAngle * 0.2f + FreqAdd + 0.8f;

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = fFrequency;

    if (fFrequency >= m_CurrentRotorFrequency)
        fFrequency = MIN(fFrequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        fFrequency = MAX(fFrequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = fFrequency;

    PlayAircraftSound(AE_SOUND_CAR_ID, m_DummySlot, SND_GENRL_RC_HELI_D_RC_HELI_REV, fVolume, fFrequency);
}

void CAEVehicleAudioEntity::ProcessDummyRCCar(cVehicleParams& vp)
{
    float fFrequency;

    float fVolume;
    int16 i;

    float fRatio;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
        {
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            m_State = AE_STATE_CAR_OFF;
        }
        return;
    }

    if (m_bWreckedVehicle)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);
        return;
    }

    fRatio = CLAMP(CMaths::Abs(vp.fSpeed / vp.pTransmission->m_fMaxVelocity), 0.0f, 1.0f);
    fVolume = CAEAudioUtility::GetPiecewiseLinear(fRatio, 4, fRCCarDummyVolume);
    fFrequency = CAEAudioUtility::GetPiecewiseLinear(fRatio, 4, fRCCarDummyFrequency);
    UpdateGenericVehicleSound(AE_SOUND_CAR_ID, m_DummySlot, m_DummyEngineBank, 0, fFrequency, fVolume, 1.0f);
}

void CAEVehicleAudioEntity::ProcessDummyHovercraft(cVehicleParams& vp)
{
    float fFrequency;
    float fVolume;
    float fAngle;
    float FreqAdd = 0.0f;
    int16 i;
    float fSpinNorm;

    CPlane* pPlane;
    int16 Gas = 0;
    int16 Brake = 0;
    CPad* pPad = CPad::GetPad(0);

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
        {
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            m_State = AE_STATE_CAR_OFF;
        }
        return;
    }

    pPlane = (CPlane*)vp.pVehicle;

    if (!pPlane->m_nVehicleFlags.bEngineOn || m_bWreckedVehicle)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);
        return;
    }

    fAngle = CLAMP(ABS(pPlane->m_fYawControl / 1.5f), 0.0f, 1.0f);

    if (pPlane->GetStatus() == STATUS_PLAYER)
    {
        if (vp.fSpeed < 0.001f)
        {
            Brake = 0;
            Gas = pPad->GetAccelerate() - pPad->GetBrake();
        }
        else
        {
            Brake = pPad->GetBrake();
            Gas = pPad->GetAccelerate();
        }
    }

    if (Gas > 0)
        FreqAdd = 0.1f;

    if (Brake > 0)
        FreqAdd = -0.05f;

    fSpinNorm = pPlane->m_fEngineSpeed / 0.34f;

    fSpinNorm = CLAMP(fSpinNorm, 0.0f, 1.0f);

    fVolume = AE_HOVERCRAFT_VOL_RANGE * fSpinNorm + AE_HOVERCRAFT_MIN_VOL;

    fFrequency = AE_HOVERCRAFT_FREQ_RANGE * fSpinNorm + AE_HOVERCRAFT_ANGLE_FREQ_ADJUST * fAngle + AE_HOVERCRAFT_MIN_FREQ + FreqAdd;

    if (m_CurrentRotorFrequency < 0.0f)
        m_CurrentRotorFrequency = fFrequency;

    if (fFrequency >= m_CurrentRotorFrequency)
        fFrequency = MIN(fFrequency, m_CurrentRotorFrequency + 0.0053333323f * CTimer::GetTimeStepRatio30());
    else
        fFrequency = MAX(fFrequency, m_CurrentRotorFrequency - 0.0053333323f * CTimer::GetTimeStepRatio30());

    m_CurrentRotorFrequency = fFrequency;

    UpdateGenericVehicleSound(AE_SOUND_CAR_REV, m_DummySlot, m_DummyEngineBank, SND_GENRL_HOVERCRAFT_D_HOV_CRZ, fFrequency, fVolume, 3.5f);
}

void CAEVehicleAudioEntity::ProcessDummyGolfCart(cVehicleParams& vp)
{
    float fFrequency;
    float fVolume, fVolumeLinear;
    int16 i;
    float fRatio;

    if (m_DummySlot == -1)
    {
        m_DummySlot = RequestBankSlot(m_DummyEngineBank);
        if (m_DummySlot == -1)
            return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(m_DummyEngineBank, m_DummySlot))
    {
        if (!DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank))
        {
            m_DummySlot = RequestBankSlot(m_DummyEngineBank);
            m_State = AE_STATE_CAR_OFF;
        }
        return;
    }

    if (!vp.pVehicle->m_nVehicleFlags.bEngineOn || m_bWreckedVehicle)
    {
        for (i = 0; i < AE_SOUND_ENGINE_MAX; i++)
            CancelVehicleEngineSound(i);
        return;
    }

    if (vp.pTransmission)
        fRatio = CLAMP(CMaths::Abs(vp.fSpeed / vp.pTransmission->m_fMaxVelocity), 0.0f, 1.0f);
    else
        fRatio = 0.0f;

    if (m_pGameEntity->GetStatus() == STATUS_ABANDONED)
        fRatio = 0.0f;

    if (fRatio < 0.05)
    {
        CancelVehicleEngineSound(AE_SOUND_CAR_REV);
        return;
    }

    fVolumeLinear = CAEAudioUtility::GetPiecewiseLinear(fRatio, 4, fGolfcartDummyVolume);
    fVolume = 20.0f * CAEAudioUtility::AudioLog10(fVolumeLinear) + AE_GOLFCART_MAX_VOL;
    fFrequency = AE_GOLFCART_MIN_FREQ + (fRatio * AE_GOLFCART_FREQ_RANGE);
    UpdateGenericVehicleSound(AE_SOUND_CAR_REV, m_DummySlot, m_DummyEngineBank, SND_GENRL_GOLF_D_GOL_CRZ, fFrequency, fVolume, 2.0f);
}

void CAEVehicleAudioEntity::UpdateGenericVehicleSound(int16 SoundType, int16 SlotID, int16 BankID, int16 SoundID, float fFrequency, float fVolume, float fRollOff)
{
    fVolume += m_fEventVolume;

    if (m_EngineSounds[SoundType].SoundPtr == NULL)
    {
        if (AEAudioHardware.IsSoundBankLoaded(BankID, SlotID))
        {
            ScratchSound.Initialise(SlotID, SoundID, this, m_pGameEntity->GetPosition(), fVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            ScratchSound.SetRollOffFactor(fRollOff);
            ScratchSound.SetEmittedVolume(fVolume);
            ScratchSound.SetRelativeFrequency(fFrequency);
            ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            m_EngineSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
        }
    }
    else
    {
        m_EngineSounds[SoundType].SoundPtr->SetEmittedVolume(fVolume);
        m_EngineSounds[SoundType].SoundPtr->SetRelativeFrequency(fFrequency);
    }
}

void CAEVehicleAudioEntity::ProcessEngineDamage(cVehicleParams& vp)
{
    float fVolume;
    float fFrequency;
    bool bEngineSteaming;
    bool bEngineFucked;
    float fRatio;

    if (vp.pVehicle->m_nHealth < 250.0f)
    {
        bEngineSteaming = TRUE;
        bEngineFucked = TRUE;
    }
    else if (vp.pVehicle->m_nHealth < 390.0f)
    {
        bEngineSteaming = TRUE;
        bEngineFucked = TRUE;
    }
    else if (vp.pVehicle->m_nHealth < 460.0f)
    {
        bEngineSteaming = TRUE;
        bEngineFucked = FALSE;
    }
    else if (vp.pVehicle->m_nHealth < 650.0f)
    {
        bEngineSteaming = TRUE;
        bEngineFucked = FALSE;
    }
    else
    {
        bEngineSteaming = FALSE;
        bEngineFucked = FALSE;
    }

    if (((CVehicle*)m_pGameEntity)->m_nVehicleFlags.bIsDrowning)
    {
        bEngineSteaming = FALSE;
        bEngineFucked = TRUE;
    }

    if (m_VehicleAudioSetting.VehicleAudioType != AE_CAR)
        bEngineFucked = FALSE;

    if (vp.pTransmission)
        fRatio = CLAMP(CMaths::Abs(vp.fSpeed / vp.pTransmission->m_fMaxVelocity), 0.0f, 1.0f);
    else
        fRatio = 0.0f;

    if (m_bWreckedVehicle)
    {
        bEngineSteaming = FALSE;
        bEngineFucked = FALSE;
    }

    if (bEngineSteaming)
    {
        fVolume = AE_MIN_STEAM_VOL + fRatio * AE_STEAM_VOL_RANGE;
        fFrequency = AE_MIN_STEAM_FREQ + fRatio * AE_STEAM_FREQ_RANGE;
        UpdateGenericVehicleSound(AE_SOUND_STEAM, SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_SPRAY_PAINT, fFrequency, fVolume, AE_STEAM_ROLL_OFF);
    }
    else
    {
        StopGenericEngineSound(AE_SOUND_STEAM);
    }

    if (bEngineFucked && vp.pVehicle->m_nVehicleFlags.bEngineOn)
    {
        fVolume = AE_MIN_FUCKED_VOL + fRatio * AE_FUCKED_VOL_RANGE;
        fFrequency = AE_MIN_FUCKED_FREQ + fRatio * AE_FUCKED_FREQ_RANGE;

        if (((CVehicle*)m_pGameEntity)->m_nVehicleFlags.bIsDrowning)
        {
            fVolume -= AE_DROWNING_VOLUME_DECREASE;
            fFrequency *= AE_DROWNING_FREQ_FACTOR;
        }

        UpdateGenericVehicleSound(AE_SOUND_FUCKED, SND_BANK_SLOT_VEHICLE_GEN, SND_BANK_GENRL_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_BROKEN_ENGINE, fFrequency, fVolume,
                                  AE_FUCKED_ROLL_OFF);
    }
    else
    {
        StopGenericEngineSound(AE_SOUND_FUCKED);
    }
}

void CAEVehicleAudioEntity::ProcessNitro(cVehicleParams& vp)
{
    float fGasFrequency;
    float fGasVolume;

    float fThrustFrequency;
    float fThrustVolume;

    float fRatio;

    if ((vp.pVehicle->hFlagsLocal & HF_NOS_INSTALLED) && ((CAutomobile*)vp.pVehicle)->m_fTyreTemp < 0.0f && vp.pVehicle->m_nVehicleFlags.bEngineOn &&
        !vp.pVehicle->m_nVehicleFlags.bIsDrowning)
    {
        if (!m_bNitroOnLastFrame)
        {
            AddAudioEvent(AUDIO_EVENT_NITRO_IGNITION, 0.0f);
        }

        // only the local driver's pad is read, the others' pedal is synced
        fRatio = m_bPlayerDriven ? vp.ThisAccel / 255.0f : MIN(ABS(vp.pVehicle->m_fGasPedal), 1.0f);

        if (m_CurrentNitroRatio < 0.0f)
            m_CurrentNitroRatio = fRatio;

        if (fRatio >= m_CurrentNitroRatio)
            fRatio = MIN(fRatio, AE_NITRO_RATIO_MAX_INC * CTimer::GetTimeStepRatio30() + m_CurrentNitroRatio);
        else
            fRatio = MAX(fRatio, m_CurrentNitroRatio - AE_NITRO_RATIO_MAX_DEC * CTimer::GetTimeStepRatio30());

        m_CurrentNitroRatio = fRatio;

        fGasFrequency = AE_NITRO_GAS_MIN_FREQ + AE_NITRO_GAS_FREQ_RANGE * fRatio;
        fGasVolume = AE_NITRO_GAS_MIN_VOLUME + AE_NITRO_GAS_VOLUME_RANGE * fRatio;
        fThrustFrequency = AE_NITRO_THRUST_MIN_FREQ + AE_NITRO_THRUST_FREQ_RANGE * fRatio;
        fThrustVolume = AE_NITRO_THRUST_MIN_VOLUME + AE_NITRO_THRUST_VOLUME_RANGE * fRatio;

        UpdateGenericVehicleSound(AE_SOUND_NITRO1, SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_GAS_LOOP, fGasFrequency, fGasVolume, 3.0f);
        UpdateGenericVehicleSound(AE_SOUND_NITRO2, SND_BANK_SLOT_VEHICLE_GEN, SND_BANK_GENRL_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, fThrustFrequency, fThrustVolume, 3.0f);

        m_bNitroOnLastFrame = TRUE;
    }
    else if (m_bNitroOnLastFrame)
    {
        StopGenericEngineSound(AE_SOUND_NITRO1);
        StopGenericEngineSound(AE_SOUND_NITRO2);
        m_bNitroOnLastFrame = FALSE;
        m_CurrentNitroRatio = -1.0f;
    }
    else
    {
        m_bNitroOnLastFrame = FALSE;
        m_CurrentNitroRatio = -1.0f;
    }
}

void CAEVehicleAudioEntity::ProcessMovingParts(cVehicleParams& vp)
{
    CAutomobile* pAutomobile;
    float fSpeed, fSpeedAbs;
    int16 nSlotID, nBankID, nSoundID;
    float fFrequency, fVolume;
    int16 nModelIndex;

    pAutomobile = (CAutomobile*)vp.pVehicle;

    // packer, dozer, dumper, cement truck, andromada and forklift
    nModelIndex = pAutomobile->GetModelIndex();
    if (nModelIndex != MODEL_PACKER && nModelIndex != MODEL_DOZER && nModelIndex != MODEL_DUMPER && nModelIndex != MODEL_CEMENT && nModelIndex != MODEL_ANDROM &&
        nModelIndex != MODEL_FORKLIFT)
        return;

    fSpeed = (pAutomobile->m_nSuspensionHydraulics - pAutomobile->m_nOldSuspensionHydraulics) / AE_MAX_MOVING_PART_SPEED;

    fSpeedAbs = CMaths::Abs(fSpeed);
    fSpeedAbs = CLAMP(fSpeedAbs, 0.0f, 1.0f);

    if (fSpeedAbs > m_fMovingPartSmoothedSpeed)
        m_fMovingPartSmoothedSpeed = MIN(fSpeedAbs, AE_MOVING_PART_INC + m_fMovingPartSmoothedSpeed);
    else
        m_fMovingPartSmoothedSpeed = MAX(fSpeedAbs, m_fMovingPartSmoothedSpeed - AE_MOVING_PART_DEC);

    nModelIndex = vp.pVehicle->GetModelIndex();
    switch (nModelIndex)
    {
        case MODEL_PACKER:
            nSlotID = SND_BANK_SLOT_VEHICLE_GEN;
            nBankID = SND_BANK_GENRL_VEHICLE_GEN;
            nSoundID = SND_GENRL_VEHICLE_GEN_LIFT_LOOP;
            if (fSpeed > 0.0)
            {
                fFrequency = AE_MOVING_PART_PACKER_UP_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_PACKER_UP_VOLUME;
            }
            else
            {
                fFrequency = AE_MOVING_PART_PACKER_DOWN_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_PACKER_DOWN_VOLUME;
            }
            break;
        case MODEL_DOZER:
            nSlotID = SND_BANK_SLOT_VEHICLE_GEN;
            nBankID = SND_BANK_GENRL_VEHICLE_GEN;
            nSoundID = SND_GENRL_VEHICLE_GEN_LIFT_LOOP;
            if (fSpeed > 0.0)
            {
                fFrequency = AE_MOVING_PART_DOZER_UP_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_DOZER_UP_VOLUME;
            }
            else
            {
                fFrequency = AE_MOVING_PART_DOZER_DOWN_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_DOZER_DOWN_VOLUME;
            }
            break;
        case MODEL_DUMPER:
            nSlotID = SND_BANK_SLOT_VEHICLE_GEN;
            nBankID = SND_BANK_GENRL_VEHICLE_GEN;
            nSoundID = SND_GENRL_VEHICLE_GEN_LIFT_LOOP;
            if (fSpeed > 0.0)
            {
                fFrequency = AE_MOVING_PART_DUMPER_UP_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_DUMPER_UP_VOLUME;
            }
            else
            {
                fFrequency = AE_MOVING_PART_DUMPER_DOWN_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_DUMPER_DOWN_VOLUME;
            }
            break;
        case MODEL_ANDROM: // andromada
            nSlotID = SND_BANK_SLOT_VEHICLE_GEN;
            nBankID = SND_BANK_GENRL_VEHICLE_GEN;
            nSoundID = SND_GENRL_VEHICLE_GEN_LIFT_LOOP;
            if (fSpeed > 0.0)
            {
                fFrequency = AE_MOVING_PART_ANDROM_UP_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_ANDROM_UP_VOLUME;
            }
            else
            {
                fFrequency = AE_MOVING_PART_ANDROM_DOWN_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_ANDROM_DOWN_VOLUME;
            }
            break;
        case MODEL_FORKLIFT:
            if (m_DummySlot == -1)
                return;
            nSlotID = m_DummySlot;
            nBankID = SND_BANK_GENRL_FORKLIFT_D;
            nSoundID = SND_GENRL_FORKLIFT_D_FOR_LIFT;
            if (fSpeed > 0.0)
            {
                fFrequency = AE_MOVING_PART_FORKLIFT_UP_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_FORKLIFT_UP_VOLUME;
            }
            else
            {
                fFrequency = AE_MOVING_PART_FORKLIFT_DOWN_FREQ;
                fVolume = CAEAudioUtility::AudioLog10(m_fMovingPartSmoothedSpeed) * 20.0f + AE_MOVING_PART_FORKLIFT_DOWN_VOLUME;
            }
            break;
        default:
            return;
    }

    // the volumes add an offset to the speed's log, never silent on their own
    if (m_fMovingPartSmoothedSpeed > 0.00001f && fVolume > AE_VOLUME_SILENT)
        UpdateGenericVehicleSound(AE_SOUND_MOVING_PARTS, nSlotID, nBankID, nSoundID, fFrequency, fVolume, 1.5f);
    else
        StopGenericEngineSound(AE_SOUND_MOVING_PARTS);
}
