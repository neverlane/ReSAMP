#include "RwPlugins.h"

#include "../../Animation/RpAnimBlend.h"
#include "../../Collision/CollisionPlugin.h"
#include "../../World/2dEffect.h"
#include "../../World/Objects/BreakObject.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../World/VisibilityPlugins.h"
#include "NodeNamePlugin.h"
#include "PipelinePlugin.h"
#include "TexDb.h"
#include "TxdStore.h"
#include "WindPlugin.h"

rw::bool32 PluginAttach()
{
    // librw's core plugins, which rw 3.x has built in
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
