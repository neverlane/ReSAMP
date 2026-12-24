#include "LoadingScreen.h"

#include "../App/Skeleton.h"
#include "../Core/Maths/Rect.h"
#include "../Renderer/Color.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/Setup.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/Sprite2d.h"

void LoadingScreen()
{
    CSprite2d title;

    int32 txdId = CTxdStore::AddTxdSlot("loadscs");
    CTxdStore::LoadTxd(txdId, "MODELS\\TXD\\LOADSCS.TXD");
    CTxdStore::AddRef(txdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(txdId);
    title.SetTexture("title");
    CTxdStore::PopCurrentTxd();

    // black if there's no title
    rw::RGBA black = {0, 0, 0, 255};
    Scene.camera->clear(&black, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ);
    Scene.camera->beginUpdate();
    DefinedState2d();
    CSprite2d::InitPerFrame();
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
    if (title.mpTexture)
        title.Draw(CRect(-5.0f, -5.0f, RsGlobal.screenWidth + 5, RsGlobal.screenHeight + 5), CRGBA(255, 255, 255, 255));
    Scene.camera->endUpdate();
    RsCameraShowRaster(Scene.camera);

    title.Delete();
    CTxdStore::RemoveTxd(txdId);
    CTxdStore::RemoveTxdSlot(txdId);
}
