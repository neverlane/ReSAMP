#include "PlayerTags.h"

#include "../../Animation/AnimManagerData.h"
#include "../../ModelInfo/ModelUtil.h"
#include "../../Network/NetGame.h"
#include "../../Network/Pools/PlayerPool.h"
#include "../../Network/RemotePlayer.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/Draw.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/Camera.h"
#include "../../World/World.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"
#include "../WinTypes.h"
#include "../Windows/CmdProcs.h"
#include "../Windows/DeathWindow.h"

#include <stdio.h>
#include <string>

CPlayerTags* pPlayerTags;

static const float s_distanceHeight = 0.0475f;
static const float s_heightLift = 0.2f;
static const float s_fillScale = 0.38461539f;

struct PlayerTagCache
{
    CRemotePlayer* remote;
    // the walk that last found the player in range and on screen, and its line of sight answer
    uint32 seenWalk;
    bool clear;
    // optimisation: the label laid out once, again only when the name, colour or font changes
    uint32 fontId;
    uint32 color;
    std::string name;
    FontSize size;
    std::vector<CGuiFont::GlyphQuad> shadow, text;
};
static PlayerTagCache s_tagCache[MAX_PLAYERS];
static uint32 s_tagWalk;

static bool ProjectTag(const CVector* position, float distance, float* x, float* y)
{
    rw::V3d point = {position->x, position->y, position->z + distance * s_distanceHeight + s_heightLift};
    float sx, sy;
    if (!GuiWorldToScreen(point, &sx, &sy))
        return false;
    *x = (float)(int)sx;
    *y = (float)(int)sy;
    return true;
}

int CPlayerTags::DrawHealthBar(const CVector* position, float health, float armour, float distance, GuiRect* rects)
{
    float x, y;
    if (!ProjectTag(position, distance, &x, &y))
        return 0;
    if (health > 100.0f)
        health = 100.0f;
    if (armour > 100.0f)
        armour = 100.0f;

    float healthY = armour > 0.0f ? y + 8.0f : y;
    rects[0] = {x - 20.0f, healthY + 18.0f, 41.0f, 6.0f, 0xff000000};
    rects[1] = {x - 19.0f, healthY + 19.0f, 38.0f, 4.0f, 0xff4b0b14};
    rects[2] = {x - 19.0f, healthY + 19.0f, health * s_fillScale, 4.0f, 0xffb92228};
    if (!(armour > 0.0f))
        return 3;
    rects[3] = {x - 20.0f, y + 18.0f, 41.0f, 6.0f, 0xff000000};
    rects[4] = {x - 19.0f, y + 19.0f, 38.0f, 4.0f, 0xff282828};
    rects[5] = {x - 19.0f, y + 19.0f, armour * s_fillScale, 4.0f, 0xffc8c8c8};
    return 6;
}

void CPlayerTags::DrawLabel(const CVector* position, const PlayerTagCache& label, float distance, uint8 drawStatus, int status)
{
    float x, y;
    if (!ProjectTag(position, distance, &x, &y))
        return;
    int ix = (int)x, iy = (int)y;
    // DrawLittleText's four black offsets then the text, at the rect's corner
    int left = ix - label.size.cx / 2, top = iy + 17 - label.size.cy;
    CGuiFont* font = pDefaultFont->m_pLittleFont;
    font->DrawQuads(label.shadow, left, top - 1);
    font->DrawQuads(label.shadow, left, top + 1);
    font->DrawQuads(label.shadow, left - 1, top);
    font->DrawQuads(label.shadow, left + 1, top);
    font->DrawQuads(label.text, left, top);
    if (!drawStatus || !pDeathWindow)
        return;
    // paused badge from the SAMPAUX3 glyphs the death window owns
    if (!pDeathWindow->m_bAuxiliaryFontsInitialized)
        pDeathWindow->CreateAuxiliaryFonts();
    CGuiFont *front = pDeathWindow->m_pAuxiliaryFont, *back = pDeathWindow->m_pAuxiliaryBackgroundFont;
    if (!front || !back || status != 2)
        return;
    // the labels before it go out first so it stays over them
    font->EndBatch();
    RECT bounds = {0, 0, 0, 0};
    back->DrawTextA(false, "C", 1, &bounds, DT_CALCRECT | DT_NOCLIP | DT_VCENTER | DT_CENTER, 0);
    int badgeLeft = ix - 22 - (bounds.right - bounds.left) / 2;
    int badgeTop = iy + 17 + (bounds.bottom - bounds.top) / 2;
    RECT badge = {badgeLeft, badgeTop, badgeLeft + 1, badgeTop + 2};
    back->DrawTextA(true, "C", 1, &badge, DT_NOCLIP | DT_VCENTER | DT_CENTER, 0xff000000);
    badge.top -= 2;
    badge.left -= 1;
    front->DrawTextA(true, "E", 1, &badge, DT_NOCLIP | DT_VCENTER | DT_CENTER, 0xffe3e1e3);
    font->BeginBatch();
}

struct TaggedPlayer
{
    int id;
    CVector position;
    float distance;
    float health;
    float armour;
    bool paused;
    uint32 color;
    std::string name;
};
static TaggedPlayer s_tagged[MAX_PLAYERS];
static int s_numTagged;
static uint8 s_drawStatus;

// optimisation: the bars and the labels share one walk, samp's two passes each did the bone and the line of sight
// test for every player in range, the same answer twice a frame
void PlayerTagsBeforeRender()
{
    s_numTagged = 0;
    if (!pNetGame || !pNetGame->GetSettings()->bShowNameTags || !pPlayerTags)
        return;
    CPlayerPool* players = pNetGame->GetPlayerPool();
    if (!players || !FindPlayerPed())
        return;
    s_drawStatus = pNetGame->ShowNameTagStatus();
    CVector camera = TheCamera.GetPosition();
    float drawDistance = pNetGame->GetSettings()->fNameTagDrawDistance;
    uint32 walk = ++s_tagWalk;
    for (int id = 0; id <= players->GetLastId() && id < MAX_PLAYERS; id++)
    {
        CRemotePlayer* remote = players->GetSlotState((uint16)id) ? players->GetAt((uint16)id) : nullptr;
        // sa-mp: ShowPlayerNameTagForPlayer hides the label and the bars, npcs never have them
        if (!remote || !remote->IsNameTagShown() || remote->IsNPC())
            continue;
        CPed* ped = (CPed*)remote->GetPlayerPed();
        if (!ped || !remote->GetState())
            continue;
        float distance = (ped->GetPosition() - camera).Magnitude();
        if (!(distance <= drawDistance))
            continue;
        // sa-mp: an rc vehicle's driver has the tag over the vehicle
        CVector position;
        CVehicle* vehicle = remote->GetState() == PLAYER_STATE_DRIVER ? remote->GetVehicle() : nullptr;
        if (vehicle && IsRCVehicleModel(vehicle->GetModelIndex()))
            position = vehicle->GetPosition();
        else
        {
            rw::V3d bone;
            ped->GetBonePosition(bone, BONETAG_JAW, false);
            position = CVector(bone.x, bone.y, bone.z);
        }
        // optimisation: a tag behind the camera isn't drawn, it skips the line of sight
        if ((TheCamera.GetInverseMatrix() * position).y <= CDraw::GetNearClipZ())
            continue;
        PlayerTagCache& cache = s_tagCache[id];
        // deviation: the line of sight is tested every third walk per player, spread over the walks by id, the
        // answer reused in between; a player that wasn't in range and on screen on the walk before (or is a new
        // one in the slot) is tested at once
        bool fresh = cache.remote == remote && cache.seenWalk + 1 == walk;
        if (!fresh || (walk + id) % 3 == 0)
        {
            cache.clear = CWorld::GetIsLineOfSightClear(camera, position, true, false, false, true, false, false, false);
        }
        cache.remote = remote;
        cache.seenWalk = walk;
        if (!cache.clear)
            continue;
        TaggedPlayer& tagged = s_tagged[s_numTagged++];
        tagged.id = id;
        tagged.position = position;
        tagged.distance = distance;
        tagged.health = remote->GetReportedHealth();
        tagged.armour = remote->GetReportedArmour();
        tagged.paused = remote->IsPaused();
        tagged.color = remote->GetPlayerColorAsARGB();
        tagged.name = players->GetPlayerName((uint16)id);
    }
}

void ClientDrawPlayerTags()
{
    if (!s_numTagged)
        return;

    // optimisation: every bar's rects in one draw, in the order they were drawn one by one
    static GuiRect rects[MAX_PLAYERS * 6];
    int rectCount = 0;
    for (int i = 0; i < s_numTagged; i++)
        rectCount += pPlayerTags->DrawHealthBar(&s_tagged[i].position, s_tagged[i].health, s_tagged[i].armour, s_tagged[i].distance, rects + rectCount);
    GuiDrawRects(rects, rectCount);

    CGuiFont* font = pDefaultFont->m_pLittleFont;
    // optimisation: every label's glyphs in one draw, kept in the order they were drawn one by one
    font->BeginBatch();
    for (int i = 0; i < s_numTagged; i++)
    {
        const TaggedPlayer& tagged = s_tagged[i];
        PlayerTagCache& label = s_tagCache[tagged.id];
        if (label.fontId != font->GetId() || label.color != tagged.color || label.name != tagged.name)
        {
            label.fontId = font->GetId();
            label.color = tagged.color;
            label.name = tagged.name;
            // a utf-8 name of up to 24 characters and the id
            char text[24 * 4 + 16];
            snprintf(text, sizeof(text), "%s (%d)", tagged.name.c_str(), tagged.id);
            label.size = pDefaultFont->GetLittleTextScreenSize(text, 0);
            // the shadow font is the little font made again with the same arguments, the same glyphs: laid out with
            // the little font the shadows share its pages and batch
            font->LayoutQuads(true, text, 0xff000000, label.shadow);
            font->LayoutQuads(false, text, tagged.color, label.text);
        }
        pPlayerTags->DrawLabel(&tagged.position, label, tagged.distance, s_drawStatus, tagged.paused ? 2 : 0);
    }
    font->EndBatch();
}
