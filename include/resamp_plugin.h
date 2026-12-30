// ReSAMP's plugin api: a plugin is a .dll2 (.so2 on linux and macos) in the game's folder or its plugins folder with a class derived from IPlugin
// and RESAMP_PLUGIN(its name) in one of its files
#pragma once

#include <stdint.h>

// what crosses between the game and a plugin:
// - no stl types and no exceptions, strings are const char* and last until the call returns
// - what the game made is given back with its Release, never deleted
// - everything's called on the game's thread, and only there, but IConsole::Print and IFiles::ResolvePath
// - paths are in the system's charset, sa-mp's texts in the server's, the console's and the clipboard in utf-8
// - no overloaded virtuals, compilers lay them out differently; new ones go last in their class

#define RESAMP_API_VERSION 0            // 0 while the api's in the making: a plugin has to be built with the game's own header. From 1 on older plugins load too

#ifdef _WIN32
#define RESAMP_CALL __cdecl
#define RESAMP_EXPORT __declspec(dllexport)
#else
#define RESAMP_CALL
#define RESAMP_EXPORT __attribute__((visibility("default")))
#endif

enum eReSAMPArg : int32_t
{
    RESAMP_ARG_INT,
    RESAMP_ARG_FLOAT,
    RESAMP_ARG_LABEL,                // a short name, up to 15 characters
    RESAMP_ARG_STRING,               // over 255 characters it goes as an address in the scripts' memory
    RESAMP_ARG_GLOBAL,               // a global variable by its offset in bytes, 4 for each
    RESAMP_ARG_END,                  // ends the list of a command that takes any number of arguments
    RESAMP_ARG_OUT,                  // the command's result, 4 bytes
    RESAMP_ARG_OUT_LABEL,            // a short name, up to 8 characters
};

struct ReSAMPArg
{
    eReSAMPArg type;
    uint32_t size;            // the string's length or the out label's buffer
    union
    {
        int32_t i;
        float f;
        const char* s;
        void* out;
    };

    static ReSAMPArg Int(int32_t value)
    {
        ReSAMPArg arg = {RESAMP_ARG_INT, 0, {0}};
        arg.i = value;
        return arg;
    }
    static ReSAMPArg Float(float value)
    {
        ReSAMPArg arg = {RESAMP_ARG_FLOAT, 0, {0}};
        arg.f = value;
        return arg;
    }
    static ReSAMPArg Label(const char* text)
    {
        ReSAMPArg arg = {RESAMP_ARG_LABEL, Length(text), {0}};
        arg.s = text;
        return arg;
    }
    static ReSAMPArg String(const char* text)
    {
        ReSAMPArg arg = {RESAMP_ARG_STRING, Length(text), {0}};
        arg.s = text;
        return arg;
    }
    static ReSAMPArg Global(int32_t index)
    {
        ReSAMPArg arg = {RESAMP_ARG_GLOBAL, 0, {0}};
        arg.i = index * 4;
        return arg;
    }
    static ReSAMPArg End()
    {
        return {RESAMP_ARG_END, 0, {0}};
    }
    static ReSAMPArg Out(int32_t* value)
    {
        ReSAMPArg arg = {RESAMP_ARG_OUT, 4, {0}};
        arg.out = value;
        return arg;
    }
    static ReSAMPArg Out(float* value)
    {
        ReSAMPArg arg = {RESAMP_ARG_OUT, 4, {0}};
        arg.out = value;
        return arg;
    }
    static ReSAMPArg OutLabel(char* buffer, uint32_t size)
    {
        ReSAMPArg arg = {RESAMP_ARG_OUT_LABEL, size, {0}};
        arg.out = buffer;
        return arg;
    }

private:
    static uint32_t Length(const char* text)
    {
        uint32_t length = 0;
        while (text && text[length])
            length++;
        return length;
    }
};

enum eReSAMPCall : int32_t
{
    RESAMP_CALL_FAILED = -1,            // bad arguments, a crash inside the command or too early
    RESAMP_CALL_FALSE,                  // it ran, the condition's false (or it has none)
    RESAMP_CALL_TRUE,
};

// a script of the plugin's own that runs the game's, cleo's and sampfuncs' commands one at a time
class IScriptThread
{
public:
    // from the first OnFrame on. A command's event may call the same thread again
    virtual eReSAMPCall Call(uint16_t opcode, const ReSAMPArg* args, uint32_t count) = 0;
    virtual void Release() = 0;

protected:
    ~IScriptThread() {}
};

// a running script as its commands see it, the start of the game's own
struct ReSAMPScript
{
    ReSAMPScript* next;
    ReSAMPScript* previous;
    char name[8];            // no terminator if it's all taken
    uint8_t* base;
    uint8_t* pc;            // the next argument or command
    uint8_t* stack[8];
    uint16_t stackDepth;
    int32_t locals[34];            // the last two are the timers
    bool active;
    bool condition;
    bool mission;
    bool miniGame;
    uint32_t wakeTime;
    uint16_t andOr;            // what's left of an if's conditions: 1-8 and, 21-28 or
    bool negated;              // the command's condition is
    bool deathArrestCheck;
    bool deathArrestDone;
    int32_t cutsceneSkip;
    bool missionLocals;            // its locals are the mission's, see GetLocals
    bool custom;                   // CreateScript made it
};

// a command's handler: it reads all of its arguments and stores all of its results. 0 goes on with the script's next
// command, 1 waits for the next frame
typedef int8_t(RESAMP_CALL* ReSAMPScriptProc)(ReSAMPScript* script);

enum eReSAMPArgType : uint8_t
{
    RESAMP_TYPE_END,
    RESAMP_TYPE_INT32,
    RESAMP_TYPE_GLOBAL,
    RESAMP_TYPE_LOCAL,
    RESAMP_TYPE_INT8,
    RESAMP_TYPE_INT16,
    RESAMP_TYPE_FLOAT,
    RESAMP_TYPE_GLOBAL_ARRAY,
    RESAMP_TYPE_LOCAL_ARRAY,
    RESAMP_TYPE_LABEL,            // 8 characters
    RESAMP_TYPE_GLOBAL_LABEL,
    RESAMP_TYPE_LOCAL_LABEL,
    RESAMP_TYPE_GLOBAL_LABEL_ARRAY,
    RESAMP_TYPE_LOCAL_LABEL_ARRAY,
    RESAMP_TYPE_STRING,             // a length byte and its characters
    RESAMP_TYPE_LABEL16,            // 16 characters
    RESAMP_TYPE_GLOBAL_LABEL16,
    RESAMP_TYPE_LOCAL_LABEL16,
    RESAMP_TYPE_GLOBAL_LABEL16_ARRAY,
    RESAMP_TYPE_LOCAL_LABEL16_ARRAY,
};

class IScripts
{
public:
    virtual IScriptThread* CreateThread(const char* name) = 0;            // null before the first OnFrame
    virtual int32_t* GetGlobal(uint32_t index) = 0;                       // null past the last one

    // opcodes 0A8C to 7FFF, from OnLoad on. The last one to take an opcode has it. anyNumber: its arguments go on up to
    // a RESAMP_TYPE_END
    virtual bool RegisterCommand(uint16_t opcode, ReSAMPScriptProc proc, bool anyNumber) = 0;
    virtual uint16_t GetCommand() = 0;

    // the running command's arguments. What CollectParams read and StoreParams writes, 32 of them
    virtual int32_t* GetParams() = 0;
    virtual void CollectParams(ReSAMPScript* script, int32_t count) = 0;
    virtual void StoreParams(ReSAMPScript* script, int32_t count) = 0;
    virtual void ReadText(ReSAMPScript* script, char* buffer, uint8_t size) = 0;            // a text argument, 255 bytes are always enough
    // a variable's storage and the bytes from it to its array's end. The argument has to be a variable
    virtual void* GetVariable(ReSAMPScript* script, uint32_t* size) = 0;
    virtual void PassParams(ReSAMPScript* script, ReSAMPScript* to) = 0;             // the arguments left, up to the RESAMP_TYPE_END, into another script's locals
    virtual void SetCondition(ReSAMPScript* script, bool condition) = 0;             // the command's condition, put together with the if's others
    virtual void Jump(ReSAMPScript* script, int32_t label) = 0;                      // to a label: under 0 it's the script's own, 0 ends the script
    virtual void NotSupported(ReSAMPScript* script, uint16_t opcode) = 0;            // tells the console, once for each opcode

    virtual int32_t* GetLocals(ReSAMPScript* script) = 0;
    virtual ReSAMPScript* GetFirst() = 0;            // the active ones, by next
    // the code is copied and runs from start. The name's cut to 7 characters. Null for a second mission
    virtual ReSAMPScript* CreateScript(const char* name, const void* code, uint32_t size, uint32_t start, bool mission) = 0;
    virtual void EndScript(ReSAMPScript* script) = 0;            // one CreateScript made. It's freed after the frame's scripts ran, its own command has to return 1
    // the script from a label there and then, until one of its commands sets done. Its place, its condition and its wait
    // are put back after. False if it ended, waited, crashed or never came to it, the console's told
    virtual bool RunCallback(ReSAMPScript* script, int32_t label, const bool* done) = 0;

protected:
    ~IScripts() {}
};

// the memory scripts see: 32-bit addresses, as cleo and moonloader hand them out. A new game empties it, what was
// allocated before OnNewGame is gone
class IScriptMemory
{
public:
    // zeroed, 0 if there's no room
    virtual uint32_t Allocate(uint32_t size) = 0;
    virtual bool Free(uint32_t address) = 0;
    virtual void* GetPointer(uint32_t address, uint32_t size, bool write) = 0;            // the memory behind an address, null unless size bytes are there
    virtual uint32_t GetSize(uint32_t address) = 0;                                       // the bytes from an address to its block's end, 0 if nothing's there
    virtual bool IsHostPointer(uint64_t address) = 0;                                     // past the scripts' addresses: a pointer of the process itself (ffi's)
    virtual uint32_t GetAddress(const void* pointer) = 0;                                 // 0 if the pointer isn't in the scripts' memory
    // up to 4 bytes, 0 where there's nothing
    virtual uint32_t Read(uint32_t address, uint32_t size) = 0;
    virtual void Write(uint32_t address, uint32_t size, uint32_t value) = 0;

    // memory of the plugin's own under an address, 0 if there's no room. Unmap it before it's gone
    virtual uint32_t Map(void* pointer, uint32_t size, bool writable) = 0;
    virtual void Unmap(uint32_t address) = 0;
    // a script's struct, laid out as gta's. From then on its locals are mapped too
    virtual uint32_t GetScriptAddress(ReSAMPScript* script) = 0;
    virtual ReSAMPScript* GetScript(uint32_t address) = 0;

protected:
    ~IScriptMemory() {}
};

typedef void(RESAMP_CALL* ReSAMPCommandProc)(void* user, const char* name, const char* params);            // a command's handler, params is what follows its name

class IConsole
{
public:
    virtual void Print(const char* text) = 0;            // utf-8, to the console and its log, from any thread. "* " starts information and "! " an error
    virtual bool AddCommand(const char* name, const char* description, ReSAMPCommandProc proc, void* user) = 0;            // false if the name's taken
    // only those AddCommand added
    virtual bool RemoveCommand(const char* name) = 0;
    virtual bool HasCommand(const char* name) = 0;
    virtual void SetCommandDescription(const char* name, const char* description) = 0;
    virtual void Execute(const char* text) = 0;
    virtual bool IsOpen() = 0;

protected:
    ~IConsole() {}
};

enum eReSAMPPath : int32_t
{
    RESAMP_PATH_NONE,
    RESAMP_PATH_FILE,
    RESAMP_PATH_DIRECTORY,
};

enum eReSAMPFolder : int32_t
{
    RESAMP_FOLDER_HOME,
    RESAMP_FOLDER_DESKTOP,
    RESAMP_FOLDER_DOCUMENTS,
    RESAMP_FOLDER_MUSIC,
    RESAMP_FOLDER_PICTURES,
    RESAMP_FOLDER_VIDEOS,
};

// the game's paths: windows' separators and any case work on linux too
class IFiles
{
public:
    // the path to give fopen, false if it doesn't fit
    virtual bool ResolvePath(const char* path, char* buffer, uint32_t size) = 0;
    virtual eReSAMPPath GetPathType(const char* path) = 0;
    virtual bool MakeDirectory(const char* path) = 0;             // one level, true if it's there afterwards
    virtual void* OpenDirectory(const char* path) = 0;            // null if it can't be read
    // false when there are no more
    virtual bool ReadDirectory(void* directory, char* name, uint32_t size, bool* isDirectory) = 0;
    virtual void CloseDirectory(void* directory) = 0;
    virtual const char* GetUserFolder(eReSAMPFolder folder) = 0;            // the user's, utf-8, null if there's none. Until the next call
    virtual const char* GetUserDirectory() = 0;                             // the game's own in the documents

protected:
    ~IFiles() {}
};

class IText
{
public:
    // between the server's charset and utf-8, the length written. n characters take up to n * 4 + 1 bytes in utf-8
    virtual uint32_t ToUtf8(const char* text, char* buffer, uint32_t size) = 0;
    virtual uint32_t FromUtf8(const char* text, char* buffer, uint32_t size) = 0;
    // the game's texts by their key of up to 7 characters
    virtual const char* GetGameText(const char* key) = 0;
    virtual void SetGameText(const char* key, const char* text) = 0;
    virtual void RemoveGameText(const char* key) = 0;            // one SetGameText set

    virtual void ShowHelp(const char* text) = 0;                                               // the game's messages, copied up to 255 characters. Times are in milliseconds
    virtual void ShowBigMessage(const char* text, int32_t time, int32_t style) = 0;            // styles 0 to 6
    virtual void ShowMessage(const char* text, int32_t time, bool now) = 0;                    // a subtitle, now or after those that wait

protected:
    ~IText() {}
};

enum eReSAMPEntity : int32_t
{
    RESAMP_ENTITY_NONE,
    RESAMP_ENTITY_BUILDING,
    RESAMP_ENTITY_VEHICLE,
    RESAMP_ENTITY_PED,
    RESAMP_ENTITY_OBJECT,
    RESAMP_ENTITY_DUMMY,
    RESAMP_ENTITY_OTHER,
};

enum eReSAMPEntityFlags : uint32_t
{
    RESAMP_ENTITY_IN_WORLD = 1 << 0,
    RESAMP_ENTITY_FADING_OUT = 1 << 1,
    RESAMP_ENTITY_DEAD = 1 << 2,            // a dead ped, a wrecked or drowning vehicle
    RESAMP_ENTITY_ENGINE_ON = 1 << 3,
    RESAMP_ENTITY_SIREN_ON = 1 << 4,
    RESAMP_ENTITY_PLAYER = 1 << 5,
    RESAMP_ENTITY_WRECKED = 1 << 6,
    RESAMP_ENTITY_MISSION = 1 << 7,            // a ped or a vehicle that isn't the traffic's
};

// peds, vehicles and objects by the handles the script commands use
class IEntities
{
public:
    virtual int32_t GetPlayerPed() = 0;            // -1 if there's none
    // the pool's slots, and what's in one: -1 if it's free
    virtual int32_t GetNumSlots(eReSAMPEntity type) = 0;
    virtual int32_t GetHandle(eReSAMPEntity type, int32_t slot) = 0;
    virtual uint32_t GetFlags(eReSAMPEntity type, int32_t handle) = 0;            // eReSAMPEntityFlags, 0 for a bad handle
    // false for a bad handle. A position is x, y, z and a quaternion x, y, z, w
    virtual bool GetPosition(eReSAMPEntity type, int32_t handle, float* position) = 0;
    virtual bool GetQuaternion(eReSAMPEntity type, int32_t handle, float* quaternion) = 0;
    virtual bool SetQuaternion(eReSAMPEntity type, int32_t handle, const float* quaternion) = 0;
    // the closest ped or vehicle a ped knows of, -1 if none
    virtual int32_t GetClosest(int32_t ped, eReSAMPEntity type) = 0;
    virtual int32_t GetGear(int32_t vehicle) = 0;
    virtual int32_t GetNumGears(int32_t vehicle) = 0;
    virtual void SetEngineOn(int32_t vehicle, bool on) = 0;
    // the peds or vehicles a ped knows of, the closest first: slots 0 to 15, -1 for an empty one
    virtual int32_t GetNearby(int32_t ped, eReSAMPEntity type, int32_t slot) = 0;
    virtual int32_t GetTargetedPed(int32_t player) = 0;               // the ped a player aims at, -1 if there's none
    virtual const char* GetVehicleName(int32_t model) = 0;            // a vehicle model's key in the game's texts, null for another model
    // the address scripts get for an entity's struct. There's no memory behind it, it only leads back to the entity
    virtual uint32_t GetAddress(eReSAMPEntity type, int32_t handle) = 0;
    virtual int32_t GetHandleAt(eReSAMPEntity type, uint32_t address) = 0;
    // the middle of it is what a position is. Setting it stops a ped's tasks if it's a player's, and one in a vehicle takes it along
    virtual bool SetPosition(eReSAMPEntity type, int32_t handle, const float* position) = 0;
    // degrees, 0 to 360, 0 is north and it grows to the west. Setting it sets a vehicle or an object upright
    virtual float GetHeading(eReSAMPEntity type, int32_t handle) = 0;
    virtual bool SetHeading(eReSAMPEntity type, int32_t handle, float heading) = 0;
    // metres a second
    virtual bool GetVelocity(eReSAMPEntity type, int32_t handle, float* velocity) = 0;
    virtual bool SetVelocity(eReSAMPEntity type, int32_t handle, const float* velocity) = 0;
    // -1 for a bad handle
    virtual int32_t GetModel(eReSAMPEntity type, int32_t handle) = 0;
    virtual bool IsVisible(eReSAMPEntity type, int32_t handle) = 0;
    // the player's own ped only hides from a fixed camera, ICamera's LookAt
    virtual bool SetVisible(eReSAMPEntity type, int32_t handle, bool visible) = 0;
    virtual bool IsOnScreen(eReSAMPEntity type, int32_t handle) = 0;
    virtual bool HasCollision(eReSAMPEntity type, int32_t handle) = 0;
    virtual bool SetCollision(eReSAMPEntity type, int32_t handle, bool collision) = 0;
    // it's only there for those in the same interior, 0 is outside. -1 for a bad handle
    virtual int32_t GetInterior(eReSAMPEntity type, int32_t handle) = 0;
    virtual bool SetInterior(eReSAMPEntity type, int32_t handle, int32_t interior) = 0;
    // an object in the current interior, rotation in degrees. It waits for the model to load, -1 if there's no such model
    virtual int32_t CreateObject(int32_t model, const float* position, const float* rotation) = 0;
    // only what a plugin created here, in IPeds or in IVehicles, false for the rest. A new game destroys them all
    virtual bool Destroy(eReSAMPEntity type, int32_t handle) = 0;

protected:
    ~IEntities() {}
};

enum eReSAMPAnimFlags : uint32_t
{
    RESAMP_ANIM_LOOP = 1 << 0,
    RESAMP_ANIM_MOVE_X = 1 << 1,            // the ped stays where the animation took it
    RESAMP_ANIM_MOVE_Y = 1 << 2,
    RESAMP_ANIM_FREEZE = 1 << 3,            // on its last frame
};

struct ReSAMPWeapon
{
    int32_t weapon;            // sa-mp's weapon id, 0 for an empty slot
    int32_t ammo;              // the clip's included
    int32_t ammoInClip;
};

// a bad handle gives 0, false or -1. What the server knows of the player's ped it knows from its sync, other players' peds
// follow theirs: what's set for them lasts until the next one
class IPeds
{
public:
    // one that stands there, in the current interior. It waits for the skin to load, -1 if there's no such skin
    virtual int32_t Create(int32_t skin, const float* position, float heading) = 0;
    virtual bool SetSkin(int32_t ped, int32_t skin) = 0;
    virtual float GetHealth(int32_t ped) = 0;
    // 0 kills
    virtual bool SetHealth(int32_t ped, float health) = 0;
    virtual float GetArmour(int32_t ped) = 0;
    virtual bool SetArmour(int32_t ped, float armour) = 0;

    // the slot in hand, and what's in one: slots 0 to 12
    virtual int32_t GetWeaponSlot(int32_t ped) = 0;
    virtual bool GetWeapon(int32_t ped, int32_t slot, ReSAMPWeapon* weapon) = 0;
    virtual bool GiveWeapon(int32_t ped, int32_t weapon, int32_t ammo) = 0;            // and takes it in hand, the ammo adds to what's there
    // these take a weapon the ped has
    virtual bool ArmWeapon(int32_t ped, int32_t weapon) = 0;
    virtual bool SetAmmo(int32_t ped, int32_t weapon, int32_t ammo) = 0;
    virtual bool RemoveWeapon(int32_t ped, int32_t weapon) = 0;
    virtual bool RemoveWeapons(int32_t ped) = 0;

    // -1 on foot. Seat 0 is the driver's
    virtual int32_t GetVehicle(int32_t ped) = 0;
    virtual int32_t GetSeat(int32_t ped) = 0;
    // at once, false if the seat's taken or there's none
    virtual bool PutInVehicle(int32_t ped, int32_t vehicle, int32_t seat) = 0;
    virtual bool RemoveFromVehicle(int32_t ped) = 0;
    // walks up to it and gets in, or gets out
    virtual bool EnterVehicle(int32_t ped, int32_t vehicle, bool passenger) = 0;
    virtual bool LeaveVehicle(int32_t ped) = 0;

    // sa-mp's animations by their library and name, flags are eReSAMPAnimFlags'. time in ms, 0 for the animation's own
    virtual bool PlayAnimation(int32_t ped, const char* library, const char* name, float blend, uint32_t flags, int32_t time) = 0;
    virtual bool ClearTasks(int32_t ped) = 0;            // whatever it's doing, animations too
    // a bone's place in the world, false if the ped has no such bone. 5 is the head, 24 and 34 the right and the left hand
    virtual bool GetBonePosition(int32_t ped, int32_t bone, float* position) = 0;

protected:
    ~IPeds() {}
};

// a bad handle gives 0, false or -1
class IVehicles
{
public:
    // in the current interior. It waits for the model to load, -1 if there's no such vehicle or it's a train
    virtual int32_t Create(int32_t model, const float* position, float heading) = 0;
    // 1000 is a new one, it burns below 250
    virtual float GetHealth(int32_t vehicle) = 0;
    virtual bool SetHealth(int32_t vehicle, float health) = 0;
    virtual bool Repair(int32_t vehicle) = 0;
    virtual bool Explode(int32_t vehicle) = 0;
    // 4 of them, indices in the game's carcols.dat
    virtual bool GetColours(int32_t vehicle, int32_t* colours) = 0;
    virtual bool SetColours(int32_t vehicle, const int32_t* colours) = 0;
    virtual bool IsLocked(int32_t vehicle) = 0;
    virtual bool SetLocked(int32_t vehicle, bool locked) = 0;
    virtual bool SetSirenOn(int32_t vehicle, bool on) = 0;                         // false for a vehicle without one
    virtual bool SetNumberPlate(int32_t vehicle, const char* text) = 0;            // up to 8 characters, false for a vehicle without one
    // a tuning part by its model, 1000 to 1193, for cars. False if it doesn't get on
    virtual bool AddUpgrade(int32_t vehicle, int32_t model) = 0;
    virtual bool RemoveUpgrade(int32_t vehicle, int32_t model) = 0;
    // the driver's seat too, it's seat 0
    virtual int32_t GetNumSeats(int32_t vehicle) = 0;
    virtual int32_t GetOccupant(int32_t vehicle, int32_t seat) = 0;
    virtual int32_t GetTrailer(int32_t vehicle) = 0;            // what it tows, -1 if nothing

protected:
    ~IVehicles() {}
};

// what's set lasts until Restore, or until the server sets the camera itself
class ICamera
{
public:
    // of the last frame drawn. Front and up are 1 long
    virtual void GetPosition(float* position) = 0;
    virtual void GetFront(float* front) = 0;
    virtual void GetUp(float* up) = 0;
    virtual float GetFov() = 0;                    // in degrees, 70 on foot
    virtual void SetFov(float fov) = 0;            // 0 gives it back to the game

    // a fixed camera: it takes both, first where it stands and then what it looks at
    virtual void SetPosition(const float* position) = 0;
    virtual void LookAt(const float* point, bool smooth) = 0;
    virtual bool LookAtEntity(eReSAMPEntity type, int32_t handle, bool smooth) = 0;
    virtual bool Follow(eReSAMPEntity type, int32_t handle, bool smooth) = 0;            // the game's own camera behind another ped or vehicle
    // move the camera and what it looks at from one point to another in time ms, and leave them there
    virtual void Move(const float* from, const float* to, int32_t time, bool easing) = 0;
    virtual void Turn(const float* from, const float* to, int32_t time, bool easing) = 0;
    virtual bool IsMoving() = 0;
    virtual void Restore(bool smooth) = 0;             // back behind the player, the fov too
    virtual void Shake(float strength) = 0;            // 0.1 is a small one, 1 a strong one

protected:
    ~ICamera() {}
};

enum eReSAMPSight : uint32_t
{
    RESAMP_SIGHT_BUILDINGS = 1 << 0,
    RESAMP_SIGHT_VEHICLES = 1 << 1,
    RESAMP_SIGHT_PEDS = 1 << 2,
    RESAMP_SIGHT_OBJECTS = 1 << 3,
    RESAMP_SIGHT_DUMMIES = 1 << 4,
    RESAMP_SIGHT_SEE_THROUGH = 1 << 5,
    RESAMP_SIGHT_IGNORE_SOME_OBJECTS = 1 << 6,            // those the camera ignores
    RESAMP_SIGHT_SHOOT_THROUGH = 1 << 7,
};

struct ReSAMPHit
{
    float position[3];
    float normal[3];
    float depth;
    int32_t surface;
    int32_t piece;
    eReSAMPEntity entityType;
    uint32_t entityAddress;            // in the scripts' memory as cleo has it, 0 for a building
    int32_t light;
    // the line's own side
    int32_t lineSurface;
    int32_t linePiece;
    int32_t lineLight;
};

enum eReSAMPExplosion : int32_t
{
    RESAMP_EXPLOSION_GRENADE,
    RESAMP_EXPLOSION_MOLOTOV,
    RESAMP_EXPLOSION_ROCKET,
    RESAMP_EXPLOSION_WEAK_ROCKET,
    RESAMP_EXPLOSION_CAR,
    RESAMP_EXPLOSION_QUICK_CAR,
    RESAMP_EXPLOSION_BOAT,
    RESAMP_EXPLOSION_AIRCRAFT,
    RESAMP_EXPLOSION_MINE,
    RESAMP_EXPLOSION_OBJECT,
    RESAMP_EXPLOSION_TANK,
    RESAMP_EXPLOSION_SMALL,
    RESAMP_EXPLOSION_TINY,
};

class IWorld
{
public:
    // flags are eReSAMPSight's, false if nothing's in between
    virtual bool FindHit(const float* start, const float* end, uint32_t flags, ReSAMPHit* hit) = 0;
    virtual float GetGroundZ(float x, float y) = 0;
    // the map's waypoint, false if it isn't set
    virtual bool GetWaypoint(float* position) = 0;
    virtual bool MoveWaypoint(const float* position) = 0;
    virtual bool SetWaypoint(const float* position) = 0;
    virtual bool RemoveWaypoint() = 0;
    virtual bool MoveBlip(int32_t blip, const float* position) = 0;

    // what's set lasts until the server sets it
    virtual void GetTime(int32_t* hour, int32_t* minute) = 0;
    virtual void SetTime(int32_t hour, int32_t minute) = 0;
    // sa-mp's weather ids, 0 to 255. Not at once it blends as the hours go, a clock that stands still never gets there
    virtual int32_t GetWeather() = 0;
    virtual void SetWeather(int32_t weather, bool atOnce) = 0;
    // sa-mp's usual one is 0.008
    virtual float GetGravity() = 0;
    virtual void SetGravity(float gravity) = 0;
    // the game's speed, 1 is the usual one
    virtual float GetTimeScale() = 0;
    virtual void SetTimeScale(float scale) = 0;
    // the player's, 0 is outside
    virtual int32_t GetInterior() = 0;
    virtual void SetInterior(int32_t interior) = 0;
    // a shake below 0 is the explosion's own. Only on this side, the server doesn't know
    virtual bool AddExplosion(eReSAMPExplosion type, const float* position, bool sound, bool damage, float shake) = 0;

    // waits for it to load and keeps it, false if there's no such model
    virtual bool LoadModel(int32_t model) = 0;
    virtual bool IsModelLoaded(int32_t model) = 0;
    virtual void ReleaseModel(int32_t model) = 0;            // the game may unload it once nothing uses it

protected:
    ~IWorld() {}
};

// cleo's audio streams, by their handles. A bad one does nothing
class IAudio
{
public:
    virtual int32_t Load(const char* path, bool is3d) = 0;            // a file or a url, 0 if it can't be played
    // the data's copied
    virtual int32_t LoadMemory(const void* data, uint32_t size, bool is3d) = 0;
    virtual void Release(int32_t stream) = 0;
    virtual bool Exists(int32_t stream) = 0;
    virtual void SetAction(int32_t stream, int32_t action) = 0;            // 0 stops, 1 plays from the start, 2 pauses, 3 goes on
    virtual int32_t GetState(int32_t stream) = 0;                          // -1 stopped, 1 playing, 2 paused
    // in seconds, -1 for no stream
    virtual int32_t GetLength(int32_t stream) = 0;
    virtual float GetVolume(int32_t stream) = 0;
    virtual void SetVolume(int32_t stream, float volume) = 0;
    virtual void SetLooped(int32_t stream, bool looped) = 0;
    // a 3d one's place, or the entity it moves with
    virtual void SetPosition(int32_t stream, const float* position) = 0;
    virtual void SetEntity(int32_t stream, eReSAMPEntity type, int32_t handle) = 0;

protected:
    ~IAudio() {}
};

enum eReSAMPCursor : int32_t
{
    RESAMP_CURSOR_HIDDEN = 0,
    RESAMP_CURSOR_NONE_LOCKS_KEYS = 1,            // no cursor, the keyboard's off
    RESAMP_CURSOR_LOCKS_CONTROLS = 2,
    RESAMP_CURSOR_LOCKS_CAMERA = 3,
    RESAMP_CURSOR_NONE_LOCKS_CAMERA = 4,
};

enum eReSAMPModifiers : uint32_t
{
    RESAMP_MODIFIER_CTRL = 1 << 0,
    RESAMP_MODIFIER_SHIFT = 1 << 1,
    RESAMP_MODIFIER_ALT = 1 << 2,
};

// keys are windows' virtual ones, on linux too
class IInput
{
public:
    virtual void SendKey(int32_t key, bool down) = 0;            // a key or a mouse button as if it was pressed or let go
    // the key that types an ascii character, 0 if none does
    virtual int32_t GetCharKey(int32_t character) = 0;
    virtual uint32_t GetModifiers() = 0;
    virtual void SetPadField(int32_t field, int32_t value) = 0;            // the first pad's fields in their order: 0 the left stick's x to 23 the radio's track skip
    virtual void LockControls(bool lock) = 0;                              // the player's controls, call it each frame while they're locked: the game may let them go
    // sa-mp's cursor. Hidden, the controls come back now or a few frames later, when the click's over
    virtual void SetCursor(eReSAMPCursor mode, bool now = true) = 0;
    virtual bool IsCursorShown() = 0;
    // in the window's pixels
    virtual void GetCursorPos(int32_t* x, int32_t* y) = 0;
    virtual void SetCursorPos(int32_t x, int32_t y) = 0;
    // the system's cursor in dear imgui's shapes over sa-mp's, for this frame. False if there's no cursor
    virtual bool ClaimCursor() = 0;
    virtual void SetCursorShape(int32_t shape) = 0;
    // until the next call, null if it has no text
    virtual const char* GetClipboard() = 0;
    virtual bool SetClipboard(const char* text) = 0;
    virtual bool IsKeyDown(int32_t key) = 0;            // while the menu has the keyboard no key is down
    // a letter's or digit's key as the game's pads have it, gone down this frame
    virtual bool IsCharPressed(int32_t character) = 0;
    virtual eReSAMPCursor GetCursorMode() = 0;
    virtual void GetKeysDown(bool* down) = 0;                    // IsKeyDown of every key at once, 256 of them
    virtual void HoldKey(int32_t key, bool down) = 0;            // a key that stays down until it's let go

protected:
    ~IInput() {}
};

struct ReSAMPScreenPoint
{
    float x, y, z;
    float width, height;            // of a unit there
};

struct ReSAMPVertex
{
    float x, y, u, v;
    uint32_t argb;
};

enum eReSAMPPrimitive : int32_t
{
    RESAMP_POINTS = 1,
    RESAMP_LINES,
    RESAMP_LINE_STRIP,
    RESAMP_TRIANGLES,
    RESAMP_TRIANGLE_STRIP,
    RESAMP_TRIANGLE_FAN,
};

class IRender
{
public:
    virtual void GetScreenSize(int32_t* width, int32_t* height) = 0;
    // the window has the keyboard
    virtual bool IsFocused() = 0;
    virtual float GetDisplayScale() = 0;
    // false if it's past the near or far plane and that one's checked
    virtual bool WorldToScreen(const float* world, bool checkNear, bool checkFar, ReSAMPScreenPoint* point) = 0;
    virtual void ScreenToWorld(float x, float y, float depth, float* world) = 0;

    // textures of 0xAARRGGBB pixels or a png, bmp or jpeg file's data, null if it failed
    virtual void* CreateTexture(int32_t width, int32_t height, const uint32_t* pixels) = 0;
    virtual void* LoadTexture(const void* data, uint32_t size, int32_t* width = nullptr, int32_t* height = nullptr) = 0;
    virtual void ReleaseTexture(void* texture) = 0;

    // 2d drawing goes between the two, from OnPresent. End puts back the state Begin found
    virtual void Begin() = 0;
    virtual void End() = 0;
    virtual void ResetState() = 0;            // Begin's state again, should something have changed it
    // three indices each, or three vertices if indices is null. Without a texture it's the colours alone
    virtual void DrawTriangles(void* texture, const ReSAMPVertex* vertices, uint32_t numVertices, const uint16_t* indices, uint32_t numIndices) = 0;

    // a txd file under a name of its own, -1 if it failed. Its sprites have to go first
    virtual int32_t LoadDictionary(const char* name, const char* path) = 0;
    virtual void ReleaseDictionary(int32_t dictionary) = 0;
    // a texture of it as a sprite for the script commands, 0 if there's no room
    virtual int32_t LoadSprite(int32_t dictionary, const char* texture) = 0;
    virtual void ReleaseSprite(int32_t sprite) = 0;

    virtual void* LoadTextureFile(const char* path, int32_t* width, int32_t* height) = 0;            // LoadTexture's from a file, samp.saa's have it first
    // between Begin and End, as DrawTriangles
    virtual void DrawPrimitive(eReSAMPPrimitive type, void* texture, const ReSAMPVertex* vertices, uint32_t numVertices) = 0;
    virtual bool SetState(int32_t state, uint32_t value) = 0;            // a d3d9 render state by its number until End, false for one the game hasn't

protected:
    ~IRender() {}
};

enum eReSAMPNet : int32_t
{
    RESAMP_NET_SEND_RPC,
    RESAMP_NET_SEND_PACKET,
    RESAMP_NET_RECEIVE_RPC,
    RESAMP_NET_RECEIVE_PACKET,
};

struct ReSAMPNetMessage
{
    eReSAMPNet type;
    int32_t id;
    uint32_t bitStream;            // its handle, while the event lasts. Another one's may go instead
    // the sent ones', eReSAMPPriority and eReSAMPReliability
    int32_t priority;
    int32_t reliability;
    int32_t orderingChannel;
    bool shiftTimestamp;
};

enum eReSAMPPriority : int32_t
{
    RESAMP_PRIORITY_SYSTEM,
    RESAMP_PRIORITY_HIGH,
    RESAMP_PRIORITY_MEDIUM,
    RESAMP_PRIORITY_LOW,
};

enum eReSAMPReliability : int32_t
{
    RESAMP_UNRELIABLE = 6,
    RESAMP_UNRELIABLE_SEQUENCED,
    RESAMP_RELIABLE,
    RESAMP_RELIABLE_ORDERED,
    RESAMP_RELIABLE_SEQUENCED,
};

enum eReSAMPGameState : int32_t
{
    RESAMP_GAME_NONE,
    RESAMP_GAME_WAIT_CONNECT,
    RESAMP_GAME_AWAIT_JOIN,
    RESAMP_GAME_CONNECTED,
    RESAMP_GAME_RESTARTING,
    RESAMP_GAME_CONNECTING,
};

enum eReSAMPSync : int32_t
{
    RESAMP_SYNC_ONFOOT,
    RESAMP_SYNC_INCAR,
    RESAMP_SYNC_PASSENGER,
    RESAMP_SYNC_TRAILER,
    RESAMP_SYNC_AIM,
    RESAMP_SYNC_UNOCCUPIED,
    RESAMP_SYNC_STATS,
    RESAMP_SYNC_WEAPONS,
};

enum eReSAMPSendRate : int32_t
{
    RESAMP_RATE_ONFOOT = 1,
    RESAMP_RATE_INCAR,
    RESAMP_RATE_FIRING,
};

// sa-mp's client. Players, vehicles, objects and pickups go by the server's ids, a bad one gives 0, false, null or -1.
// Texts last until the next call that returns one
class ISamp
{
public:
    // a chat command, its name lowercase without the slash. False if it's taken. Each owner has its own, proc gets it
    virtual bool AddChatCommand(const char* name, void* owner, ReSAMPCommandProc proc) = 0;
    virtual bool RemoveChatCommand(const char* name, void* owner) = 0;
    virtual void RemoveChatCommands(void* owner) = 0;

    // sampfuncs' bit streams by their handles, false for a bad one
    virtual bool ReadBitStream(uint32_t bitStream, void* data, uint32_t size) = 0;
    virtual bool WriteBitStream(uint32_t bitStream, const void* data, uint32_t size) = 0;
    virtual bool ResetBitStream(uint32_t bitStream) = 0;
    virtual void* GetBitStreamData(uint32_t bitStream) = 0;

    virtual bool HasChatCommand(const char* name) = 0;            // any plugin's

    virtual uint32_t CreateBitStream() = 0;                           // a new one, 0 before OnScriptsStart. Those left are released after OnScriptsStop
    virtual bool ReleaseBitStream(uint32_t bitStream) = 0;            // false for an event's
    // ResetBitStream only goes back to the start, this one drops what's in it
    virtual bool ClearBitStream(uint32_t bitStream) = 0;
    virtual bool ReadBit(uint32_t bitStream, bool* value) = 0;
    virtual bool WriteBit(uint32_t bitStream, bool value) = 0;
    // in bits, -1 for a bad one
    virtual int32_t GetBitStreamSize(uint32_t bitStream) = 0;
    virtual int32_t GetReadOffset(uint32_t bitStream) = 0;
    virtual void SetReadOffset(uint32_t bitStream, int32_t offset) = 0;
    virtual void SetWriteOffset(uint32_t bitStream, int32_t offset) = 0;            // up to its size: what's after goes
    // raknet's compressed strings, size with the terminator
    virtual bool ReadCompressed(uint32_t bitStream, char* buffer, int32_t size) = 0;
    virtual bool WriteCompressed(uint32_t bitStream, const char* text, int32_t size) = 0;
    virtual bool AppendBitStream(uint32_t bitStream, uint32_t other) = 0;            // what other has left to read goes after bitStream's

    virtual bool SendRpc(int32_t id, uint32_t bitStream, eReSAMPPriority priority, eReSAMPReliability reliability, int32_t channel, bool shiftTimestamp) = 0;
    // its first byte is the packet's id
    virtual bool SendPacket(uint32_t bitStream, eReSAMPPriority priority, eReSAMPReliability reliability, int32_t channel) = 0;
    // as if the server sent it
    virtual bool ReceiveRpc(int32_t id, uint32_t bitStream) = 0;
    virtual bool ReceivePacket(uint32_t bitStream) = 0;

    // sa-mp's there with its local player
    virtual bool IsAvailable() = 0;
    virtual eReSAMPGameState GetGameState() = 0;
    virtual void SetGameState(eReSAMPGameState state) = 0;
    virtual void Connect(const char* host, int32_t port) = 0;
    // time is what raknet may take to tell the server. resetGame: the players, vehicles and the rest go too
    virtual void Disconnect(int32_t time, bool resetGame) = 0;
    virtual const char* GetServerAddress(int32_t* port) = 0;
    virtual const char* GetServerName() = 0;

    virtual int32_t GetLocalPlayer() = 0;
    virtual bool IsPlayerConnected(int32_t player) = 0;
    virtual bool IsPlayerStreamed(int32_t player) = 0;
    virtual bool IsPlayerPaused(int32_t player) = 0;
    virtual bool IsPlayerNpc(int32_t player) = 0;
    virtual const char* GetPlayerName(int32_t player) = 0;
    virtual uint32_t GetPlayerColor(int32_t player) = 0;            // 0xAARRGGBB, the alpha is the server's: 0 for a player it hides on the map
    // these two ask the server for new ones, as the scoreboard does
    virtual int32_t GetPlayerScore(int32_t player) = 0;
    virtual int32_t GetPlayerPing(int32_t player) = 0;
    // what a streamed one's last sync said
    virtual float GetPlayerHealth(int32_t player) = 0;
    virtual float GetPlayerArmour(int32_t player) = 0;
    virtual int32_t GetPlayerSpecialAction(int32_t player) = 0;
    virtual int32_t GetPlayerAnimation(int32_t player) = 0;                       // sa-mp's animation id
    virtual bool GetPlayerMarker(int32_t player, float* position) = 0;            // where the map's marker has a player, false if it isn't shown
    // a remote player's last sync as it came, null for the types that aren't kept
    virtual const void* GetPlayerSync(int32_t player, eReSAMPSync type, uint32_t* size) = 0;

    // the server's ids and the script commands' handles: a ped is its player's
    virtual int32_t GetHandle(eReSAMPEntity type, int32_t id) = 0;
    virtual int32_t GetId(eReSAMPEntity type, int32_t handle) = 0;
    virtual int32_t GetPickupHandle(int32_t pickup) = 0;
    virtual int32_t GetPickupId(int32_t handle) = 0;
    // "FILE:NAME"
    virtual const char* GetAnimationName(int32_t animation) = 0;
    virtual int32_t FindAnimation(const char* file, const char* name) = 0;

    // the local player's
    virtual bool IsSpawned() = 0;
    virtual void SetName(const char* name) = 0;
    virtual void Spawn() = 0;
    virtual void RequestClass(int32_t classId) = 0;
    virtual void RequestSpawn() = 0;
    virtual void SetSpecialAction(int32_t action) = 0;
    // to the chat, or a command
    virtual void Say(const char* text) = 0;
    virtual void SendEnterVehicle(int32_t vehicle, bool passenger) = 0;
    virtual void SendExitVehicle(int32_t vehicle) = 0;
    // given to a player or taken from one
    virtual void SendDamage(int32_t player, float amount, int32_t weapon, int32_t bodyPart, bool taken) = 0;
    virtual void SendInterior(int32_t interior) = 0;
    virtual void SendSync(eReSAMPSync type, int32_t id, int32_t seat) = 0;            // a sync now, id is the trailer's or the unoccupied vehicle's
    virtual void SetSendRate(eReSAMPSendRate type, int32_t time) = 0;                 // in milliseconds

protected:
    ~ISamp() {}
};

struct ReSAMPChatLine
{
    const char* text;
    const char* prefix;
    uint32_t argb;
    uint32_t prefixArgb;
};

struct ReSAMPLabel
{
    const char* text;
    uint32_t argb;
    float position[3];
    float distance;
    bool throughWalls;
    // what it hangs on, 0xFFFF for none
    uint16_t player;
    uint16_t vehicle;
};

struct ReSAMPTextDraw
{
    const char* text;            // the game's tags in it are the server's
    float x, y;
    uint32_t style;            // 0 to 3 a font, 4 a sprite, 5 a model
    float letterWidth, letterHeight;
    uint32_t argb;
    float lineWidth, lineHeight;            // the box's
    uint32_t boxArgb;
    uint32_t backgroundArgb;
    uint8_t align;            // 1 left, 2 centre, 3 right
    uint8_t box;
    uint8_t proportional;
    uint8_t shadow;
    uint8_t outline;
    uint8_t selectable;
    // style 5's
    int16_t model;
    float rotation[3];
    float zoom;
    int16_t vehicleColor1, vehicleColor2;
};

class ISampScreen
{
public:
    virtual bool IsChatInputOpen() = 0;
    virtual void OpenChatInput(bool open) = 0;
    // null while there's no chat
    virtual const char* GetChatInput() = 0;
    virtual void SetChatInput(const char* text) = 0;
    virtual void ProcessChatInput(const char* text) = 0;
    virtual void AddChatMessage(const char* text, uint32_t rgb) = 0;            // 0xRRGGBB
    // 0 the oldest to 99
    virtual bool GetChatLine(int32_t line, ReSAMPChatLine* data) = 0;
    virtual bool SetChatLine(int32_t line, const ReSAMPChatLine* data) = 0;
    // 0 off, 1 without shadows, 2 all
    virtual int32_t GetChatMode() = 0;
    virtual void SetChatMode(int32_t mode) = 0;
    virtual bool IsScoreboardOpen() = 0;
    virtual void OpenScoreboard(bool open) = 0;

    // sa-mp's dialog, false and -1 before it's made. A client side one's answer goes to OnDialogResponse
    virtual bool HasDialog() = 0;
    virtual void ShowDialog(int32_t id, int32_t style, const char* title, const char* text, const char* button1, const char* button2) = 0;
    virtual void CloseDialog(int32_t button) = 0;
    virtual bool IsDialogOpen() = 0;
    virtual int32_t GetDialogId() = 0;
    virtual int32_t GetDialogStyle() = 0;
    virtual const char* GetDialogTitle() = 0;
    virtual const char* GetDialogText() = 0;
    // null and false if it has no input
    virtual const char* GetDialogInput() = 0;
    virtual bool SetDialogInput(const char* text) = 0;
    // -1, null and false if it has no list
    virtual int32_t GetNumDialogItems() = 0;
    virtual const char* GetDialogItem(int32_t item) = 0;
    virtual int32_t GetDialogSelection() = 0;
    virtual bool SelectDialogItem(int32_t item) = 0;
    virtual bool IsDialogClientSide() = 0;
    virtual void SetDialogClientSide(bool clientSide) = 0;

    // 3d texts, 0 to 2047. SetLabel makes one too: with -1 on a free place from the end, away from the server's
    virtual bool GetLabel(int32_t id, ReSAMPLabel* label) = 0;
    virtual int32_t SetLabel(int32_t id, const ReSAMPLabel* label) = 0;
    virtual bool RemoveLabel(int32_t id) = 0;

    // textdraws, 0 to 2303, those from 2048 on are the player's own. SetTextDraw makes one too
    virtual bool GetTextDraw(int32_t id, ReSAMPTextDraw* textDraw) = 0;
    virtual bool SetTextDraw(int32_t id, const ReSAMPTextDraw* textDraw) = 0;
    virtual bool RemoveTextDraw(int32_t id) = 0;

protected:
    ~ISampScreen() {}
};

enum eReSAMPWindowFlag : int32_t
{
    RESAMP_WINDOW_VISIBLE,
    RESAMP_WINDOW_CAPTION,
    RESAMP_WINDOW_MINIMIZED,
};

enum eReSAMPControl : int32_t
{
    RESAMP_CONTROL_NONE,
    RESAMP_CONTROL_BUTTON,
    RESAMP_CONTROL_CHECKBOX,
    RESAMP_CONTROL_EDITBOX,
    RESAMP_CONTROL_STATIC,
    RESAMP_CONTROL_SLIDER,
    RESAMP_CONTROL_LISTBOX,
};

typedef void(RESAMP_CALL* ReSAMPWindowProc)(void* user, int32_t event, int32_t control);            // event is dxut's number, control the id

// windows and fonts as sa-mp's own have them. The game draws the windows and gives them the mouse and the keys. Texts
// are utf-8
class IGui
{
public:
    // an installed font or one of the game's folder, null if it failed. Weight 400 is normal, 700 bold
    virtual void* LoadFont(const char* face, int32_t height, int32_t weight) = 0;
    virtual void ReleaseFont(void* font) = 0;
    virtual void MeasureString(void* font, const char* text, int32_t* width, int32_t* height) = 0;            // without its {RRGGBB} tags
    // from OnGuiDraw or OnPresent. With tags they colour it, without they're left out
    virtual void DrawString(void* font, const char* text, int32_t x, int32_t y, uint32_t argb, bool tags) = 0;

    virtual void* NewWindow(const char* caption, ReSAMPWindowProc proc, void* user) = 0;
    virtual void ReleaseWindow(void* window) = 0;
    virtual void SetWindowRect(void* window, int32_t x, int32_t y, int32_t width, int32_t height) = 0;
    virtual void GetWindowRect(void* window, int32_t* x, int32_t* y, int32_t* width, int32_t* height) = 0;
    virtual void SetWindowFlag(void* window, eReSAMPWindowFlag flag, bool value) = 0;
    virtual bool GetWindowFlag(void* window, eReSAMPWindowFlag flag) = 0;
    virtual void SetWindowColor(void* window, uint32_t argb) = 0;

    // the controls by their ids, a bad one does nothing
    virtual void AddControl(void* window, eReSAMPControl type, int32_t id, const char* text, int32_t x, int32_t y, int32_t width, int32_t height) = 0;
    virtual void RemoveControl(void* window, int32_t id) = 0;
    virtual eReSAMPControl GetControlType(void* window, int32_t id) = 0;
    virtual void SetControlRect(void* window, int32_t id, int32_t x, int32_t y, int32_t width, int32_t height) = 0;
    virtual bool GetControlRect(void* window, int32_t id, int32_t* x, int32_t* y, int32_t* width, int32_t* height) = 0;
    virtual void ShowControl(void* window, int32_t id, bool show) = 0;
    virtual bool IsControlShown(void* window, int32_t id) = 0;
    virtual void FocusControl(void* window, int32_t id) = 0;
    // until the next call
    virtual const char* GetControlText(void* window, int32_t id) = 0;
    virtual void SetControlText(void* window, int32_t id, const char* text) = 0;
    // a check box's 0 or 1, a slider's place, a list's selected item
    virtual int32_t GetControlValue(void* window, int32_t id) = 0;
    virtual void SetControlValue(void* window, int32_t id, int32_t value) = 0;
    virtual void SetControlMax(void* window, int32_t id, int32_t value) = 0;            // a slider's, from 0
    // a check box's
    virtual void SetControlColor(void* window, int32_t id, uint32_t argb) = 0;
    virtual int32_t GetNumItems(void* window, int32_t id) = 0;
    virtual void InsertItem(void* window, int32_t id, int32_t index, const char* text, uintptr_t data) = 0;
    virtual void RemoveItem(void* window, int32_t id, int32_t index) = 0;
    virtual const char* GetItem(void* window, int32_t id, int32_t index, uintptr_t* data) = 0;            // null past the last one

protected:
    ~IGui() {}
};

class IReSAMP
{
public:
    virtual uint32_t GetApiVersion() = 0;                  // the game's RESAMP_API_VERSION
    virtual const char* GetGameDirectory() = 0;            // the game's folder, without a trailing separator
    // the menu's open or the game's stopped
    virtual bool IsPaused() = 0;
    virtual bool IsMenuOpen() = 0;
    virtual float GetTimeStep() = 0;            // the frame's length, 1 at 50 fps

    virtual IConsole* GetConsole() = 0;
    virtual IScripts* GetScripts() = 0;
    virtual IScriptMemory* GetScriptMemory() = 0;
    virtual IFiles* GetFiles() = 0;
    virtual IText* GetText() = 0;
    virtual IEntities* GetEntities() = 0;
    virtual IWorld* GetWorld() = 0;
    virtual IAudio* GetAudio() = 0;
    virtual IInput* GetInput() = 0;
    virtual IRender* GetRender() = 0;
    virtual ISamp* GetSamp() = 0;
    virtual ISampScreen* GetSampScreen() = 0;
    virtual IGui* GetGui() = 0;
    virtual IPeds* GetPeds() = 0;
    virtual IVehicles* GetVehicles() = 0;
    virtual ICamera* GetCamera() = 0;

protected:
    ~IReSAMP() {}
};

class IPlugin
{
public:
    virtual const char* GetName() = 0;
    virtual bool OnLoad(IReSAMP* resamp) = 0;            // once, before the game's loaded. False refuses to work, nothing else is called then
    // a game is about to load, the first one too
    virtual void OnNewGame() {}
    // each frame, the pads are read and the world isn't processed yet. In the menu too
    virtual void OnFrame() {}
    virtual void OnPresent() {}
    // a window message in windows' numbers, on linux too. True keeps it from the game
    virtual bool OnMessage(uint32_t message, uintptr_t wparam, intptr_t lparam)
    {
        (void)message;
        (void)wparam;
        (void)lparam;
        return false;
    }
    // an rpc or a packet, what's in it may be changed, its bit stream too. False drops it. Those sent from here don't come
    virtual bool OnNetMessage(ReSAMPNetMessage& message)
    {
        (void)message;
        return true;
    }
    virtual void OnShutdown() {}
    // a new game's scripts and their memory are ready: the time to create some
    virtual void OnScriptsStart() {}
    // the scripts ended and their memory goes: before a new game, and when the game quits, after OnShutdown
    virtual void OnScriptsStop() {}
    virtual void OnScriptsProcessed() {}
    // a script ended, its struct is still there
    virtual void OnScriptEnded(ReSAMPScript* script)
    {
        (void)script;
    }
    // sa-mp's screen is drawn, its cursor and the plugins' windows aren't yet. Not while the menu's open
    virtual void OnGuiDraw() {}
    // ShowDialog's was answered: button 1 or 0, the list's item and the input
    virtual void OnDialogResponse(int32_t id, int32_t button, int32_t item, const char* input)
    {
        (void)id;
        (void)button;
        (void)item;
        (void)input;
    }

protected:
    ~IPlugin() {}
};

// clang-format off
// the two functions the game looks for
#define RESAMP_PLUGIN(Class) \
    extern "C" RESAMP_EXPORT uint32_t RESAMP_CALL ReSAMPPluginGetApiVersion() \
    { \
        return RESAMP_API_VERSION; \
    } \
    extern "C" RESAMP_EXPORT IPlugin* RESAMP_CALL ReSAMPPluginCreate() \
    { \
        static Class s_plugin; \
        return &s_plugin; \
    }
// clang-format on

typedef uint32_t(RESAMP_CALL* ReSAMPPluginGetApiVersionProc)();
typedef IPlugin*(RESAMP_CALL* ReSAMPPluginCreateProc)();
