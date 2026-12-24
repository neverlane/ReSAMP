#pragma once

class CVector;

// style 5 textdraws: the model rendered into a 256x256 camera texture
class CModelPreview
{
public:
    rw::Camera* camera;
    rw::Frame* frame;
    rw::Light* light;
    rw::Texture* texture;
    rw::Raster *colorRaster, *depthRaster;
    uint32 unknown18;

    CModelPreview();

    bool Reset();
    rw::Texture* RenderPed(int model, uint32 background, const CVector* rotation, float zoom);
    rw::Texture* RenderVehicle(int model, uint32 background, const CVector* rotation, float zoom, int primary, int secondary);
    rw::Texture* RenderObject(int model, uint32 background, const CVector* rotation, float zoom);
};

extern CModelPreview* g_modelPreview;
