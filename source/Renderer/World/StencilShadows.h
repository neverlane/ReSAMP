// StencilShadows.cpp's functions that other units call
#pragma once

class CVector;

bool AreStencilShadowsEnabled();
bool InitUnknownRenderingSubsystem();
bool SetStencilShadowLightDirection(const CVector& vecDirection);
void ShutdownStencilShadows();
bool RenderStencilShadows();
bool CStencilShadows__Process(const CVector& vecCentre);
