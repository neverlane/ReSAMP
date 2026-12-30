#pragma once

#include "../../Core/_types.h"

// skygfx extended's texture database (models\texdb.txt): the textures drawn with stochastic sampling. Without the
// file the plugin isn't attached and no texture is
rw::bool32 TexDbPluginAttach();
void TexDbTextureFound(rw::Texture* pTexture, const char* pName);            // marks the texture by its entry, its affiliate's and the current dictionary's sibling's
bool IsTextureStochastic(rw::Texture* pTexture);
bool IsTexDbLoaded();
