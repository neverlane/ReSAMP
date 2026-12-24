#include "Label.h"

#include "../../Core/Maths/Vector.h"
#include "../../World/Camera/Camera.h"
#include "../../World/World.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"
#include "../WinTypes.h"

CLabel* pLabel;

void CLabel::Draw(const CVector* position, const char* text, uint32 color, bool shadow, bool testLOS)
{
    // optimisation: projected first, a label behind the camera skips the line of sight
    rw::V3d world = {position->x, position->y, position->z};
    float sx, sy;
    if (!GuiWorldToScreen(world, &sx, &sy))
        return;
    if (testLOS && !CWorld::GetIsLineOfSightClear(TheCamera.GetPosition(), *position, true, false, false, true, false, false, false))
        return;
    int x = (int)sx, y = (int)sy;
    RECT rect = {x, y, x + 1, y + 1};
    pDefaultFont->DrawLittleText(text, rect, DT_NOCLIP | DT_CENTER, color, shadow);
}
