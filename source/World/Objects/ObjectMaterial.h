#pragma once

class CObject;
struct NetObject;
struct NetObjectMaterial;

// loads the texture / marks the text for rendering, after the material fields are written
void ObjectMaterialApply(NetObject* pNetObject, NetObjectMaterial* pMaterial);
// it has a text, which stays until the next one is made: many at once take a few frames, and would blink in between
bool ObjectMaterialKeepsText(const NetObjectMaterial* pMaterial);
// frees what the material holds, before it is overwritten or the object deleted
void ObjectMaterialRelease(NetObject* pNetObject, NetObjectMaterial* pMaterial);
void ObjectMaterialsPreRender();            // before the main camera update
void ObjectMaterialsShutdown();

bool ObjectMaterialRenderBegin(CObject* pObject);            // true when End must be called
void ObjectMaterialRenderEnd(CObject* pObject);
bool ObjectHasMaterials(CObject* pObject);
