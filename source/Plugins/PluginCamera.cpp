// the plugins' camera
#include "../World/Camera/Camera.h"
#include "../World/Camera/ScriptCamera.h"
#include "../World/Entity/Entity.h"
#include "PluginApi.h"

#define PLUGIN_CAMERA_SCRIPT_CONTROL 1

static void StoreVector(const CVector& vector, float* values)
{
    values[0] = vector.x;
    values[1] = vector.y;
    values[2] = vector.z;
}

static int16 GetSwitchStyle(bool bSmooth)
{
    return bSmooth ? CCamera::TRANS_INTERPOLATION : CCamera::TRANS_JUMP_CUT;
}

// what moves the camera stops, the fov that was set stays
static void StopMoves()
{
    bool bKeepFOV = TheCamera.m_bPersistFOV;
    ScriptCameraStop();
    TheCamera.PersistFOV(bKeepFOV);
}

class CPluginCamera final : public ICamera
{
public:
    void GetPosition(float* position) override
    {
        StoreVector(TheCamera.Cams[TheCamera.ActiveCam].Source, position);
    }

    void GetFront(float* front) override
    {
        StoreVector(TheCamera.Cams[TheCamera.ActiveCam].Front, front);
    }

    void GetUp(float* up) override
    {
        StoreVector(TheCamera.Cams[TheCamera.ActiveCam].Up, up);
    }

    float GetFov() override
    {
        return TheCamera.Cams[TheCamera.ActiveCam].FOV;
    }

    void SetFov(float fov) override
    {
        // no lerp runs, the last value's kept each frame
        TheCamera.m_FOVLerpEndTime = -1.0f;
        TheCamera.m_MyFOV = fov;
        TheCamera.PersistFOV(fov > 0.0f);
    }

    void SetPosition(const float* position) override
    {
        StopMoves();
        TheCamera.SetCamPositionForFixedMode(CVector(position[0], position[1], position[2]), CVector(0.0f, 0.0f, 0.0f));
    }

    void LookAt(const float* point, bool smooth) override
    {
        StopMoves();
        TheCamera.TakeControlNoEntity(CVector(point[0], point[1], point[2]), GetSwitchStyle(smooth), PLUGIN_CAMERA_SCRIPT_CONTROL);
    }

    bool LookAtEntity(eReSAMPEntity type, int32_t handle, bool smooth) override
    {
        return TakeControl(PluginApiGetEntity(type, handle), CCam::MODE_FIXED, smooth);
    }

    bool Follow(eReSAMPEntity type, int32_t handle, bool smooth) override
    {
        if (type != RESAMP_ENTITY_PED && type != RESAMP_ENTITY_VEHICLE)
            return false;
        return TakeControl(PluginApiGetEntity(type, handle), type == RESAMP_ENTITY_PED ? CCam::MODE_FOLLOWPED : CCam::MODE_CAM_ON_A_STRING, smooth);
    }

    void Move(const float* from, const float* to, int32_t time, bool easing) override
    {
        CVector vecFrom(from[0], from[1], from[2]), vecTo(to[0], to[1], to[2]);
        TheCamera.PersistPosition(true);
        TheCamera.VectorMoveLinear(&vecTo, &vecFrom, (float)MAX(time, 1), easing);
    }

    void Turn(const float* from, const float* to, int32_t time, bool easing) override
    {
        CVector vecFrom(from[0], from[1], from[2]), vecTo(to[0], to[1], to[2]);
        TheCamera.PersistLookAt(true);
        TheCamera.VectorTrackLinear(&vecTo, &vecFrom, (float)MAX(time, 1), easing);
    }

    bool IsMoving() override
    {
        return TheCamera.IsCamMoveScriptRunning() || TheCamera.IsCamTrackScriptRunning();
    }

    void Restore(bool smooth) override
    {
        ScriptCameraRestore();
        if (!PluginApiIsGameLoaded())
            return;
        if (smooth)
        {
            TheCamera.Restore();
            return;
        }
        TheCamera.RestoreWithJumpCut();
        TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    }

    void Shake(float strength) override
    {
        CamShakeNoPos(&TheCamera, strength);
    }

private:
    static bool TakeControl(CEntity* pEntity, int16 mode, bool bSmooth)
    {
        if (!pEntity)
            return false;
        StopMoves();
        TheCamera.TakeControl(pEntity, mode, GetSwitchStyle(bSmooth), PLUGIN_CAMERA_SCRIPT_CONTROL);
        return true;
    }
};

ICamera* PluginApiGetCamera()
{
    static CPluginCamera s_camera;
    return &s_camera;
}
