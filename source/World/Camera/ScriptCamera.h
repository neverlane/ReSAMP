#pragma once

class CVector;

// scripted camera: interpolation and AttachCameraToObject
void ScriptCameraStop();
void ScriptCameraRestore();
void ScriptCameraRestoreFull();
void ScriptCameraMoveVector(const CVector& vecFrom, const CVector& vecTo, int iTime, int iMode);
void ScriptCameraTrackVector(const CVector& vecFrom, const CVector& vecTo, int iTime, int iMode);
void ScriptCameraAttachToObject(uint16 wObjectID);
// sa-mp: a deleted object takes the camera off itself
void ScriptCameraDetachFromObject(uint16 wObjectID);
void ProcessScriptCamera();
