#pragma once

// SetObjectMaterial / SetObjectMaterialText applied through the engine: txd store textures, material colours and
// text drawn with the d3dx font emulation into a texture, swapped into the object's materials around its render

class CObject;
struct NetObject;
struct NetObjectMaterial;

// loads the texture / marks the text for rendering, after the material fields are written
void ObjectMaterialApply(NetObject* pNetObject, NetObjectMaterial* pMaterial);
// frees what the material holds, before it is overwritten or the object deleted
void ObjectMaterialRelease(NetObject* pNetObject, NetObjectMaterial* pMaterial);
// makes the text textures of streamed in objects, before the main camera update
void ObjectMaterialsPreRender();
void ObjectMaterialsShutdown();

// around CObject::Render: SetObjectMaterial overrides swapped in, true when End must be called
bool ObjectMaterialRenderBegin(CObject* pObject);
void ObjectMaterialRenderEnd(CObject* pObject);
// whether the server gave it materials
bool ObjectHasMaterials(CObject* pObject);
