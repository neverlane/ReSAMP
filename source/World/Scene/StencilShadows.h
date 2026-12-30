#pragma once

class CEntity;
class CVector;

bool AreStencilShadowsEnabled();
bool InitStencilShadows();
bool SetStencilShadowLightDirection(const CVector& vecDirection);
void ShutdownStencilShadows();
bool HasStencilShadow(CEntity* pEntity);                   // one is drawn for it: not for a model without a shadow mesh or with too big a one, nor past the 64 there's room for
float GetStencilShadowBottom(CEntity* pEntity);            // the height its volume ends at, for one that HasStencilShadow
void RemoveStencilShadow(CEntity* pEntity);                // the entity is out of the world, but not deleted
void StencilShadowsBeforeRender();
bool RenderStencilShadows();
bool CStencilShadows__Process(const CVector& vecCentre);
