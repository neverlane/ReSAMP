#include "RwPlugins.h"

#include "../Animation/RpAnimBlend.h"
#include "../Collision/CollisionPlugin.h"
#include "../Renderer/Pipes/CarFXRenderer.h"
#include "../Renderer/Pipes/CustomBuildingRenderer.h"
#include "../Renderer/RwStuff/NodeNamePlugin.h"
#include "../Renderer/RwStuff/PipelinePlugin.h"
#include "../Renderer/RwStuff/TexDb.h"
#include "../Renderer/RwStuff/TxdLoad.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/RwStuff/WindPlugin.h"
#include "../World/2dEffect.h"
#include "../World/Objects/BreakObject.h"
#include "../World/Scene/VisibilityPlugins.h"

rw::bool32 PluginAttach()
{
    rw::registerMeshPlugin();
    rw::registerNativeDataPlugin();
    rw::registerAtomicRightsPlugin();
    rw::registerMaterialRightsPlugin();

    rw::registerSkinPlugin();
    rw::registerHAnimPlugin();

    if (!NodeNamePluginAttach())
        return FALSE;

    if (!CVisibilityPlugins::PluginAttach())
        return FALSE;

    if (!RpAnimBlendPluginAttach())
        return FALSE;

    if (!SharedRasterPluginAttach())
        return FALSE;

    if (!CTxdStore::PluginAttach())
        return FALSE;

    rw::registerMatFXPlugin();
    rw::registerUVAnimPlugin();

    if (!CCustomBuildingRenderer::PluginAttach())
        return FALSE;

    if (!CCarFXRenderer::RegisterPlugins())
        return FALSE;

    rw::registerAnisotropyPlugin();

    if (!BreakablePluginAttach())
        return FALSE;

    if (!CCollisionPlugin::PluginAttach())
        return FALSE;

    if (!C2dEffect::PluginAttach())
        return FALSE;

    if (!PipelinePluginAttach())
        return FALSE;

    if (!TexDbPluginAttach())
        return FALSE;

    if (!WindPluginAttach())
        return FALSE;

    return TRUE;
}
