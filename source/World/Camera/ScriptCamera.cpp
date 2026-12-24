#include "ScriptCamera.h"

#include "../../Network/NetGame.h"
#include "../../Network/Pools/ObjectPool.h"
#include "../Objects/Object.h"
#include "Camera.h"

// ---- scripted camera (sa-mp's CCamera wrapper) ----
static uint16 s_wCameraObject = 0xFFFF; // AttachCameraToObject target

// sa-mp's g_cameraStop (opcode 0x925): drop any running vector move/track
void ScriptCameraStop()
{
    TheCamera.InitialiseScriptableComponents();
    s_wCameraObject = 0xFFFF;
}

// as sa-mp's CCamera::Restore before a jump cut restore
void ScriptCameraRestore()
{
    TheCamera.PersistPosition(false);
    ScriptCameraStop();
}

// sa-mp's CCamera::Restore: 0930(0), 0925, detach, 0373 and 02eb
void ScriptCameraRestoreFull()
{
    ScriptCameraRestore();
    TheCamera.RestoreWithJumpCut();
    TheCamera.Restore();
}

// InterpolateCameraPos: opcodes 0x925, 0x930 and 0x936; the mode goes in as the smooth-ends flag
void ScriptCameraMoveVector(const CVector& vecFrom, const CVector& vecTo, int iTime, int iMode)
{
    TheCamera.InitialiseScriptableComponents();
    TheCamera.PersistPosition(true);
    CVector from = vecFrom, to = vecTo;
    TheCamera.VectorMoveLinear(&to, &from, (float)iTime, iMode != 0);
}

// InterpolateCameraLookAt: opcodes 0x92f and 0x920
void ScriptCameraTrackVector(const CVector& vecFrom, const CVector& vecTo, int iTime, int iMode)
{
    TheCamera.PersistLookAt(true);
    CVector from = vecFrom, to = vecTo;
    TheCamera.VectorTrackLinear(&to, &from, (float)iTime, iMode != 0);
}

static bool IsCameraPointValid(const CVector& v)
{
    return v.x < 20000.0f && v.x > -20000.0f && v.y < 20000.0f && v.y > -20000.0f && v.z < 100000.0f && v.z > -10000.0f;
}

void ScriptCameraAttachToObject(uint16 wObjectID)
{
    s_wCameraObject = wObjectID;
    ProcessScriptCamera();
}

void ScriptCameraDetachFromObject(uint16 wObjectID)
{
    if (s_wCameraObject == wObjectID)
        s_wCameraObject = 0xFFFF;
}

// as sa-mp's CCamera::SetToOwner, every frame: the camera sits on the attached object
void ProcessScriptCamera()
{
    if (s_wCameraObject == 0xFFFF)
        return;
    CObject* pObject = pNetGame && pNetGame->GetObjectPool() ? pNetGame->GetObjectPool()->GetAt(s_wCameraObject) : nullptr;
    if (!pObject)
    {
        s_wCameraObject = 0xFFFF;
        return;
    }
    CVector vecPos = pObject->GetPosition();
    if (IsCameraPointValid(vecPos))
    {
        uint16 wObject = s_wCameraObject;
        ScriptCameraMoveVector(vecPos, vecPos, 100, 1);
        s_wCameraObject = wObject;
    }
}
