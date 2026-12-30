#include "ChatBubble.h"

#include "../../Animation/AnimManagerData.h"
#include "../../Core/Charset.h"
#include "../../Core/Platform/platform.h"
#include "../../Core/Timer.h"
#include "../../Network/LocalPlayer.h"
#include "../../Network/NetGame.h"
#include "../../Network/Pools/PlayerPool.h"
#include "../../Network/RemotePlayer.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../World/Camera/Camera.h"
#include "Label.h"

#include <string.h>

CChatBubble* pChatBubble;

// wraps at width chars on a space, hard break when the word is too long
// deviation: wraps wide characters (utf-16 units on windows, code points elsewhere), samp wrapped the ansi bytes
static int FormatChatBubbleText(wchar_t* text, int width, int tolerance)
{
    int length = (int)wcslen(text);
    int remaining = length, base = 0, cursor = width, rows = 1;
    while (remaining > width)
    {
        int boundary = width;
        while (boundary && text[base + boundary] != L' ')
            --boundary;
        if (cursor - base - boundary > tolerance)
        {
            if (length + 1 >= 256)
                return rows;
            memmove(text + cursor + 1, text + cursor, (length - cursor + 1) * sizeof(wchar_t));
            text[cursor] = L'\n';
            ++length;
            remaining -= width;
            base = cursor + 1;
            cursor = base + width;
        }
        else
        {
            base += boundary;
            text[base] = L'\n';
            remaining -= boundary;
            cursor = base + width;
        }
        ++rows;
    }
    return rows;
}

CChatBubble::CChatBubble()
{
    memset(m_entries, 0, sizeof(m_entries));
    m_nActive = 0;
}

void CChatBubble::Add(uint16 player, const char* text, uint32 color, float drawDistance, int lifespan)
{
    if (player >= MAX_CHAT_BUBBLES)
        return;
    ChatBubbleEntry* entry = &m_entries[player];
    if (entry->active)
        m_nActive--;
    memset(entry, 0, sizeof(*entry));
    if (Utf8Length(text) > 144)
        return;
    wchar_t wide[320] = {0};
    Utf8ToWide(text, wide, 319);
    entry->rows = FormatChatBubbleText(wide, 36, 12);
    WideToUtf8(wide, entry->text, sizeof(entry->text));
    entry->color = (color >> 8) | 0xff000000;
    entry->drawDistance = drawDistance;
    entry->lifespan = (uint32)lifespan;
    entry->created = TickCount();
    entry->active = TRUE;
    m_nActive++;
}

void CChatBubble::BeforeRender()
{
    CPlayerPool* players = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!FindPlayerPed() || !players || !pLabel || m_nActive == 0)
        return;
    CVector view = players->GetLocalPlayer()->GetViewPosition();
    uint32 now = TickCount();
    for (int player = 0; player < MAX_CHAT_BUBBLES; player++)
    {
        ChatBubbleEntry* entry = &m_entries[player];
        if (!entry->active)
            continue;
        if (now > entry->created + entry->lifespan)
        {
            entry->active = FALSE;
            m_nActive--;
            continue;
        }
        CRemotePlayer* remote = players->GetSlotState((uint16)player) ? players->GetAt((uint16)player) : nullptr;
        CPed* ped = remote ? (CPed*)remote->GetPlayerPed() : nullptr;
        if (!ped)
            continue;
        if ((ped->GetPosition() - view).Magnitude() > entry->drawDistance)
            continue;
        rw::V3d bone;
        ped->GetBonePosition(bone, BONETAG_JAW, false);
        float camDist = (ped->GetPosition() - TheCamera.GetPosition()).Magnitude();
        int extra = entry->rows - 1;
        CVector position(bone.x, bone.y, bone.z + camDist * (extra * 0.0125f + 0.065f) + extra * 0.02f + 0.2f);
        pLabel->Store(position, entry->text, entry->color, true, false);
    }
}
