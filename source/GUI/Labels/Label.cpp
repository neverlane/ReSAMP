#include "Label.h"

#include "../../Core/Maths/Vector.h"
#include "../../Renderer/Draw.h"
#include "../../World/Camera/Camera.h"
#include "../../World/World.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"
#include "../WinTypes.h"

#include <string.h>
#include <vector>

CLabel* pLabel;

struct StoredLabel
{
    CVector position;
    uint32 color;
    bool shadow;
    int text;            // where it begins in s_storedText
};
static std::vector<StoredLabel> s_stored;
static std::vector<char> s_storedText;

static bool IsPointSeen(const CVector& position)
{
    return CWorld::GetIsLineOfSightClear(TheCamera.GetPosition(), position, true, false, false, true, false, false, false);
}

void CLabel::Draw(const CVector* position, const char* text, uint32 color, bool shadow, bool testLOS)
{
    // optimisation: projected first, a label behind the camera skips the line of sight
    rw::V3d world = {position->x, position->y, position->z};
    float sx, sy;
    if (!GuiWorldToScreen(world, &sx, &sy))
        return;
    if (testLOS && !IsPointSeen(*position))
        return;
    int x = (int)sx, y = (int)sy;
    RECT rect = {x, y, x + 1, y + 1};
    pDefaultFont->DrawLittleText(text, rect, DT_NOCLIP | DT_CENTER, color, shadow);
}

void CLabel::ClearStored()
{
    s_stored.clear();
    s_storedText.clear();
}

void CLabel::Store(const CVector& position, const char* text, uint32 color, bool shadow, bool testLOS)
{
    // optimisation: a label behind the camera skips the line of sight
    if ((TheCamera.GetInverseMatrix() * position).y <= CDraw::GetNearClipZ())
        return;
    if (testLOS && !IsPointSeen(position))
        return;
    s_stored.push_back({position, color, shadow, (int)s_storedText.size()});
    s_storedText.insert(s_storedText.end(), text, text + strlen(text) + 1);
}

void CLabel::DrawStored()
{
    for (const StoredLabel& label : s_stored)
        Draw(&label.position, &s_storedText[label.text], label.color, label.shadow, false);
}
