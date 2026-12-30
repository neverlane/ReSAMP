#include "TextDraw.h"

#include "../../App/Skeleton.h"
#include "../../Core/Platform/platform.h"
#include "../../FrontEnd/Messages.h"
#include "../../ModLoader/ModFiles.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/CustomModelSlots.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/ModelUtil.h"
#include "../../Renderer/Font.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Renderer/ScreenScale.h"
#include "../../Renderer/Sprite2d.h"
#include "ModelPreview.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

rw::Texture* g_textDrawTextures[MAX_TEXT_DRAW_TEXTURES];
uint32 g_textDrawTextureUsed[MAX_TEXT_DRAW_TEXTURES];

static const float g_textDrawHalf = 0.5f;
static const float g_textDrawVirtualWidth = 640.0f;
static const float g_textDrawVirtualHeight = 448.0f;
static const char g_textDrawUnmatchedTilde[23] = "Error: unmatched tilde";
static const char g_textDrawLongKeyString[40] = "Error: can't use k-codes in long string";

static CRGBA TextDrawColor(uint32 color)
{
    // the dword is passed on as the CRGBA it was sent as
    CRGBA rgba;
    memcpy(&rgba, &color, sizeof(rgba));
    return rgba;
}

static bool GameFileExists(const char* path)
{
    // mod loader: a mod's script texture dictionary too, CTxdStore::LoadTxd opens it in the game's
    return PathExists(path) || CModFiles::ResolveOpen(path, "rb");
}

static bool GameLoadTextureDictionary(const char* name, const char* filename, uint8 fromSamp)
{
    char directory[65], path[129];
    if (fromSamp)
        StrCopy(directory, "SAMP\\");
    else
        StrCopy(directory, "models\\txd");
    int index = CTxdStore::FindTxdSlot(name);
    if (index != -1)
        return TRUE;
    index = CTxdStore::AddTxdSlot(name);
    snprintf(path, sizeof(path), "%s\\%s.txd", directory, filename);
    if (GameFileExists(path))
    {
        CTxdStore::LoadTxd(index, path);
        CTxdStore::AddRef(index);
        return TRUE;
    }
    return FALSE;
}

static rw::Texture* GameLoadDictionaryTexture(const char* dictionary, const char* name)
{
    int index = CTxdStore::FindTxdSlot(dictionary);
    if (index == -1)
        return nullptr;
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(index);
    CSprite2d sprite;
    sprite.SetTexture(name);
    rw::Texture* texture = sprite.mpTexture;
    sprite.mpTexture = nullptr;
    CTxdStore::PopCurrentTxd();
    return texture;
}

static rw::Texture* LoadCustomModelTexture(int serverModel, const char* name)
{
    const int model = LoadObjectModel(serverModel);
    if (!CCustomModelSlots::IsCustomModel(model))
        return nullptr;
    rw::TexDictionary* dictionary = CTxdStore::GetTxd(CModelInfo::GetModelInfo(model)->GetTexDictionary());
    rw::Texture* texture = dictionary ? dictionary->find(name) : nullptr;
    if (texture)
        texture->addRef();
    return texture;
}

int GameAllocateTextDrawTexture()
{
    for (int i = 0; i != MAX_TEXT_DRAW_TEXTURES; i++)
        if (!g_textDrawTextureUsed[i])
        {
            g_textDrawTextureUsed[i] = 1;
            return i;
        }
    return -1;
}

void GameReleaseTextDrawTexture(int slot)
{
    if (slot >= 0 && slot < MAX_TEXT_DRAW_TEXTURES)
    {
        g_textDrawTextureUsed[slot] = 0;
        if (g_textDrawTextures[slot])
            GameDestroyTextDrawTexture(g_textDrawTextures[slot]);
        g_textDrawTextures[slot] = nullptr;
    }
}

void GameDestroyTextDrawTexture(rw::Texture* texture)
{
    CSprite2d sprite;
    sprite.mpTexture = texture;
    sprite.Delete();
}

static void GameDrawTextDrawTexture(rw::Texture* texture, const CRect& rect, uint32 color)
{
    if (texture)
    {
        rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
        CSprite2d sprite;
        sprite.mpTexture = texture;
        sprite.Draw(rect, TextDrawColor(color));
        sprite.mpTexture = nullptr;
    }
}

// usage flags first, then the textures, without releasing them
bool GameInitializeTextDrawTextures()
{
    memset(g_textDrawTextureUsed, 0, sizeof(g_textDrawTextureUsed));
    memset(g_textDrawTextures, 0, sizeof(g_textDrawTextures));
    return TRUE;
}

CTextDraw::CTextDraw(const TextDrawTransmit* info, const char* text)
{
    memset(&data.format, 0, sizeof(data.format));
    data.format.letterWidth = info->letterWidth;
    data.format.letterHeight = info->letterHeight;
    data.format.letterColor = info->letterColor;
    data.format.centered = (info->flags >> 3) & 1;
    data.format.box = info->flags & 1;
    data.format.lineWidth = info->lineWidth;
    data.format.lineHeight = info->lineHeight;
    data.format.boxColor = info->boxColor;
    data.format.proportional = (info->flags >> 4) & 1;
    data.format.backgroundColor = info->backgroundColor;
    data.format.shadow = info->shadow;
    data.format.outline = info->outline;
    data.format.alignLeft = (info->flags >> 1) & 1;
    data.format.alignRight = (info->flags >> 2) & 1;
    data.format.style = info->style;
    data.format.x = info->x;
    data.format.y = info->y;
    data.format.parameter1 = 0xffffffff;
    data.format.parameter2 = 0xffffffff;
    data.format.selectable = info->selectable;
    data.format.model = info->model;
    data.format.rotation[0] = info->rotation[0];
    data.format.rotation[1] = info->rotation[1];
    data.format.rotation[2] = info->rotation[2];
    data.format.zoom = info->zoom;
    data.format.vehicleColor1 = info->vehicleColor1;
    data.format.vehicleColor2 = info->vehicleColor2;
    data.hasKeyCodes = 0;
    data.format.textureSlot = -1;
    SetText(text);
    if (data.format.style == 4)
    {
        data.format.textureSlot = GameAllocateTextDrawTexture();
        LoadTexture();
    }
    data.hasSelectableRect = 0;
    data.selectableRect.left = 0;
    data.selectableRect.right = 0;
    data.selectableRect.top = 0;
    data.selectableRect.bottom = 0;
    data.hovered = 0;
    data.hoverColor = 0;
}

CTextDraw::~CTextDraw()
{
    GameReleaseTextDrawTexture(data.format.textureSlot);
}

void CTextDraw::SetText(const char* text)
{
    char* state = data.text;
    // cleared before the input length is read
    memset(state, 0, 800);
    if (strlen(text) >= 800)
        return;
    StrCopyN(state, 801, text, 800);
    state[800] = 0;
    data.hasKeyCodes = 0;
    char* p = state;
    bool inside = false, valid = true;
    int length = 0;
    for (; *p; ++p)
    {
        if (*p == '~')
        {
            if (!inside)
            {
                inside = true;
                if (p[1] == 'k' || p[1] == 'K')
                    data.hasKeyCodes = 1;
            }
            else
            {
                length = 0;
                inside = false;
                continue;
            }
        }
        if (inside && ++length > 24)
            valid = false;
    }
    if (!valid || inside)
    {
        memcpy(state, g_textDrawUnmatchedTilde, sizeof(g_textDrawUnmatchedTilde));
        data.hasKeyCodes = 0;
    }
    if (data.hasKeyCodes && strlen(state) > 255)
    {
        memcpy(state, g_textDrawLongKeyString, sizeof(g_textDrawLongKeyString));
        data.hasKeyCodes = 0;
    }
    if (data.format.style == 4 && data.format.textureSlot != -1)
    {
        GameReleaseTextDrawTexture(data.format.textureSlot);
        data.format.textureSlot = GameAllocateTextDrawTexture();
        LoadTexture();
    }
}

void CTextDraw::LoadTexture()
{
    char dictionary[65] = {0}, texture[65] = {0}, selected[65] = {0};
    const char* text = data.text;
    const char* colon = strchr(text, ':');
    if (!colon || strlen(text) >= 64 || strchr(text, '\\') || strchr(text, '/'))
        return;
    if (colon - text >= (int)sizeof(dictionary))
        return;
    memcpy(dictionary, text, colon - text);
    StrCopy(texture, colon + 1);
    if (data.format.textureSlot == -1)
        return;
    if (!memcmp(dictionary, "hud", 4))
        StrCopy(selected, "hud");
    else if (!memcmp(dictionary, "samaps", 7))
    {
        StrCopy(selected, "samaps");
        if (!GameLoadTextureDictionary(selected, "samaps", 1))
            return;
    }
    else if (!memcmp(dictionary, "vehicleprev", 12))
    {
        StrCopy(selected, "vehicleprev");
        if (!GameLoadTextureDictionary(selected, "vehicles128", 1))
            return;
    }
    else if (!memcmp(dictionary, "mdl", 3) && strlen(dictionary) < 10 && CCustomModelSlots::Find(atoi(dictionary + 3)) >= 0)
    {
        // a custom object's own textures
        g_textDrawTextures[data.format.textureSlot] = LoadCustomModelTexture(atoi(dictionary + 3), texture);
        return;
    }
    else
    {
        StrCopyN(selected, dictionary, 10);
        if (!GameLoadTextureDictionary(selected, dictionary, 0))
            return;
    }
    g_textDrawTextures[data.format.textureSlot] = GameLoadDictionaryTexture(selected, texture);
}

void CTextDraw::RefreshCustomModel()
{
    const bool isPreview = data.format.style == 5 && (data.format.model < 0 || data.format.model > NUM_STOCK_MODEL_INFOS);
    const bool isSprite = data.format.style == 4 && !strncmp(data.text, "mdl", 3);
    if ((!isPreview && !isSprite) || data.format.textureSlot == -1)
        return;
    GameReleaseTextDrawTexture(data.format.textureSlot);
    // PrepareModelPreview makes a preview again
    data.format.textureSlot = -1;
    if (isSprite)
    {
        data.format.textureSlot = GameAllocateTextDrawTexture();
        LoadTexture();
    }
}

void CTextDraw::Draw()
{
    if (data.format.textureSlot != -1)
        DrawTexture();
    else
        DrawText();
}

void CTextDraw::OnLostDevice()
{
    if (data.format.style == 5 && data.format.textureSlot != -1)
    {
        GameReleaseTextDrawTexture(data.format.textureSlot);
        data.format.textureSlot = -1;
    }
}

void CTextDraw::DrawTexture()
{
    ZoneScopedN("CTextDraw::DrawTexture");
    const uint8 highlighted = data.hovered;
    const float scaleX = (float)((double)RsGlobal.screenWidth * gfHudScaleX);
    const float scaleY = (float)((double)RsGlobal.screenHeight * gfHudScaleY);
    const float left = data.format.x * scaleX;
    const float top = data.format.y * scaleY;
    const float right = (float)(((double)data.format.x + data.format.lineWidth) * scaleX);
    const float bottom = (float)(((double)data.format.y + data.format.lineHeight) * scaleY);
    const uint32 color = highlighted ? data.hoverColor : data.format.letterColor;
    GameDrawTextDrawTexture(g_textDrawTextures[data.format.textureSlot], CRect(left, top, right, bottom), color);
    RECT& selection = data.selectableRect;
    const LONG selectionLeft = (LONG)(int64)left;
    selection.left = selectionLeft;
    selection.right = (LONG)(int64)((double)scaleX * data.format.lineWidth + selectionLeft);
    const LONG selectionTop = (LONG)(int64)top;
    selection.top = selectionTop;
    selection.bottom = (LONG)(int64)((double)scaleY * data.format.lineHeight + selectionTop);
    data.hasSelectableRect = 1;
}

void CTextDraw::DrawText()
{
    ZoneScopedN("CTextDraw::DrawText");
    char* text = data.text;
    if (!text[0])
        return;
    char* buffer = data.processedText;
    StrCopy(buffer, sizeof(data.processedText), text);
    const float screenW = (float)RsGlobal.screenWidth, screenH = (float)RsGlobal.screenHeight;
    const float hudX = gfHudScaleX, hudY = gfHudScaleY;
    const float scaleY = (float)((double)screenH * data.format.letterHeight * hudY * g_textDrawHalf);
    const float scaleX = (float)((double)screenW * data.format.letterWidth * hudX);
    CFont::SetScale(scaleX, scaleY);
    CFont::SetColor(TextDrawColor(data.hovered ? data.hoverColor : data.format.letterColor));
    CFont::SetJustify(false);
    CFont::SetOrientation(data.format.alignRight ? FO_RIGHT : (data.format.centered ? FO_CENTRE : FO_LEFT));
    const float wrapX = (float)((double)screenW * data.format.lineWidth * hudX);
    CFont::SetWrapx(wrapX);
    const float wrapY = (float)((double)screenW * data.format.lineHeight * hudX);
    CFont::SetCentreSize(wrapY);
    CFont::SetBackground(data.format.box, false);
    CFont::SetBackgroundColor(TextDrawColor(data.format.boxColor));
    CFont::SetProportional(data.format.proportional);
    CFont::SetDropColor(TextDrawColor(data.format.backgroundColor));
    if (data.format.outline)
        CFont::SetEdge((int8)data.format.outline);
    else
        CFont::SetDropShadowPosition((int8)data.format.shadow);
    CFont::SetFontStyle((uint8)data.format.style);
    CMessages::InsertNumberInString(buffer, -1, -1, -1, -1, -1, -1, buffer);
    if (data.hasKeyCodes)
        CMessages::InsertPlayerControlKeysInString(buffer);
    const float posY = (float)(screenH - ((double)g_textDrawVirtualHeight - data.format.y) * ((double)screenH * hudY));
    const float posX = (float)(screenW - ((double)g_textDrawVirtualWidth - data.format.x) * ((double)screenW * hudX));
    CFont::PrintString(posX, posY, buffer);
    CFont::SetEdge(0);

    RECT& selection = data.selectableRect;
    if (data.format.alignRight)
    {
        selection.left = (LONG)(int64)(posX - ((double)wrapX - posX));
        selection.right = (LONG)(int64)posX;
    }
    else if (data.format.centered)
    {
        const LONG left = (LONG)(int64)(posX - (double)wrapY * g_textDrawHalf);
        selection.left = left;
        selection.right = (LONG)((uint32)left + (uint32)(int64)wrapY);
    }
    else
    {
        selection.left = (LONG)(int64)posX;
        selection.right = (LONG)(int64)(((double)wrapX - posX) + posX);
    }
    selection.top = (LONG)(int64)posY;
    const float height = !data.format.alignRight && data.format.centered ? wrapX : wrapY;
    selection.bottom = (LONG)(int64)((double)posY + height);
    data.hasSelectableRect = 1;
}

static bool IsPedModel(int model)
{
    if (model < 0 || model > 30000 || model >= NUM_STOCK_MODEL_INFOS)
        return false;
    CBaseModelInfo* info = CModelInfo::GetModelInfo(model);
    return info && info->GetModelType() == MI_TYPE_PED;
}

static bool HasModelInfo(int model)
{
    return model >= 0 && model < NUM_STOCK_MODEL_INFOS && CModelInfo::GetModelInfo(model) != nullptr;
}

void CTextDraw::PrepareModelPreview()
{
    if (data.format.style != 5 || data.format.textureSlot != -1)
        return;
    short* model = &data.format.model;
    rw::Texture* created;
    if (*model < 0 || *model > NUM_STOCK_MODEL_INFOS)
    {
        // the server's ids of its custom models, the record keeps them
        const bool skin = *model > 0;
        const int custom = skin ? LoadSkinModel(0, *model) : LoadObjectModel(*model);
        if (custom < 0)
            return;
        created = skin ? g_modelPreview->RenderPed(custom, data.format.backgroundColor, (CVector*)data.format.rotation, data.format.zoom)
                       : g_modelPreview->RenderObject(custom, data.format.backgroundColor, (CVector*)data.format.rotation, data.format.zoom);
    }
    else if (IsPedModel(*model))
    {
        if (!HasModelInfo(*model))
            *model = 0;
        created = g_modelPreview->RenderPed(*model, data.format.backgroundColor, (CVector*)data.format.rotation, data.format.zoom);
    }
    else if (*model >= 400 && *model <= 611)
    {
        created = g_modelPreview->RenderVehicle(*model, data.format.backgroundColor, (CVector*)data.format.rotation, data.format.zoom, data.format.vehicleColor1,
                                                data.format.vehicleColor2);
    }
    else if ((*model > 320 && *model <= 373) || *model >= 615)
    {
        if (!HasModelInfo(*model))
            *model = 18631;
        created = g_modelPreview->RenderObject(*model, data.format.backgroundColor, (CVector*)data.format.rotation, data.format.zoom);
    }
    else
        return;
    if (created)
    {
        int slot = GameAllocateTextDrawTexture();
        data.format.textureSlot = slot;
        // samp publishes the texture even into slot -1
        if (slot != -1)
            g_textDrawTextures[slot] = created;
        else
            GameDestroyTextDrawTexture(created);
    }
}
