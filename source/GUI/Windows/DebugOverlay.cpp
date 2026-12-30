#include "DebugOverlay.h"

#include "../../App/Frame.h"
#include "../../Audio/AEAudioEnvironment.h"
#include "../../Audio/AESoundManager.h"
#include "../../Audio/Hardware/AEAudioMixer.h"
#include "../../Collision/ColPoint.h"
#include "../../Collision/ColStore.h"
#include "../../Core/Charset.h"
#include "../../Core/Console.h"
#include "../../Core/Log.h"
#include "../../Core/MemoryMgr.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Text.h"
#include "../../ModelInfo/CustomModelSlots.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Network/NetGame.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Buildings/Building.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Objects/Dummy.h"
#include "../../World/Objects/Object.h"
#include "../../World/Pools.h"
#include "../../World/Scene/Occlusion.h"
#include "../../World/Scene/Renderer.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../../World/Zones.h"
#include "../DXUT/DXUTGui.h"
#include "../Menu/ImGuiMenu.h"
#include "ChatWindow.h"
#include "CmdWindow.h"
#include "ConsoleWindow.h"
#include "NetStats.h"

#include <SDL3/SDL.h>
#include <deque>
#include <imgui.h>

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>

static const ImU32 COLOUR_DEBUG = IM_COL32(0xdd, 0xdd, 0xdd, 0xff);
static const ImU32 COLOUR_FPS = IM_COL32(0xff, 0xd2, 0x3f, 0xc8);

// the fps counter's lucida console 9, an em of 12 pixels, its line as high, half as big again
static const float OVERLAY_FONT_SIZE = 18.0f;
// the debug lines and the distance under the crosshair
static const float DEBUG_FONT_SIZE = OVERLAY_FONT_SIZE * 0.85f;

static void OnDebugChanged(CConVarBase&);
static CConVar s_fps("cl_showfps", false, "Show fps counter", CVAR_SAVE | CVAR_OPTION);
static CConVar s_overlay("dbg_overlay", false, "Debug overlay: frame times, memory, pools, culling", CVAR_SAVE | CVAR_OPTION, OnDebugChanged);

static ImFont* s_pFont;

static void OnDebugChanged(CConVarBase&)
{
    CLog::SetDebug(s_overlay.Get());
}

// the fps over the last second's frames, steadier than the timer's
static const uint64 FPS_WINDOW_NS = SDL_NS_PER_SECOND;
static std::deque<uint64> s_frameTimes;
// the counter's number is taken this often, one a frame flickers past reading at high frame rates
static const uint64 FPS_SHOW_NS = SDL_NS_PER_SECOND / 4;
static int s_nShownFps = -1;
static uint64 s_nFpsShownTime;
static uint64 s_nDebugShownTime;

static void SampleFps()
{
    uint64 now = SDL_GetTicksNS();
    s_frameTimes.push_back(now);
    while (now - s_frameTimes.front() > FPS_WINDOW_NS)
        s_frameTimes.pop_front();
}

static int GetFps()
{
    if (s_frameTimes.size() < 2)
        return (int)CTimer::game_FPS;
    uint64 elapsed = s_frameTimes.back() - s_frameTimes.front();
    return (int)SDL_roundf((float)(s_frameTimes.size() - 1) * SDL_NS_PER_SECOND / (float)elapsed);
}

// a frame's milliseconds over the same frames
static float GetFrameTime()
{
    if (s_frameTimes.size() < 2)
        return CTimer::game_FPS > 0.0f ? 1000.0f / CTimer::game_FPS : 0.0f;
    uint64 elapsed = s_frameTimes.back() - s_frameTimes.front();
    return (float)elapsed / SDL_NS_PER_MS / (float)(s_frameTimes.size() - 1);
}

// sampfuncs' name for dbg_overlay
static void CmdDebug(const char* params)
{
    CConsole::Execute((std::string("dbg_overlay ") + params).c_str());
}

static void CmdGetFps(const char* params)
{
    CLog::Print("* fps: %d", GetFps());
}

// sampfuncs' font has its glyphs outlined, and a shadow of them
static void DrawOutlinedText(ImDrawList* drawList, ImVec2 pos, ImU32 colour, const char* text, float size, float k)
{
    float offset = SDL_max(1.0f, SDL_roundf(k));
    ImU32 black = colour & IM_COL32_A_MASK;
    // the shadow first, a step down and right, then the outline
    for (int pass = 1; pass >= 0; pass--)
    {
        ImVec2 at(pos.x + pass * offset, pos.y + pass * offset);
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++)
                if (x || y || pass == 1)
                    drawList->AddText(s_pFont, size, ImVec2(at.x + x * offset, at.y + y * offset), black, text);
    }
    drawList->AddText(s_pFont, size, pos, colour, text);
}

static void DrawFps(float k)
{
    char text[16];
    snprintf(text, sizeof(text), "%d", s_nShownFps);
    ImVec2 size = ImGui::CalcTextSize(text);
    DrawOutlinedText(ImGui::GetForegroundDrawList(), ImVec2(SDL_roundf(ImGui::GetIO().DisplaySize.x - size.x - 4.0f * k), SDL_roundf(2.0f * k)), COLOUR_FPS, text,
                     ImGui::GetFontSize(), k);
}

static int Percent(int32 part, int32 total)
{
    return total ? (int)((int64)part * 100 / total) : 0;
}

struct DebugTimes
{
    float update, build, draw, net, present, wait, gpu;
};

struct DebugRates
{
    uint64 time;
    CStreaming::DebugStats last;
    uint32 rwObjectsAdded;
    uint64 bytesLoaded;
    uint64 lastAllocated;
    float allocsPerFrame;
    DebugTimes sum;
    int numFrames;
    DebugTimes times;
};
static DebugRates s_debugRates;

static void UpdateDebugRates()
{
    const float NS_PER_MS = 1000000.0f;
    const FrameTimings& timings = GetFrameTimings();
    DebugTimes& sum = s_debugRates.sum;
    sum.update += timings.update / NS_PER_MS;
    sum.build += timings.build / NS_PER_MS;
    sum.draw += timings.draw / NS_PER_MS;
    sum.net += timings.net / NS_PER_MS;
    sum.present += timings.present / NS_PER_MS;
    rw::vk::FrameStats frameStats;
    rw::vk::getFrameStats(&frameStats);
    sum.wait += frameStats.waitTime;
    sum.gpu += frameStats.gpuTime;
    s_debugRates.numFrames++;

    const CStreaming::DebugStats& stats = CStreaming::GetDebugStats();
    uint64 now = SDL_GetTicksNS();
    if (now - s_debugRates.time < SDL_NS_PER_SECOND)
        return;
    const float n = (float)s_debugRates.numFrames;
    s_debugRates.times = {sum.update / n, sum.build / n, sum.draw / n, sum.net / n, sum.present / n, sum.wait / n, sum.gpu / n};
    sum = {};
    uint64 allocated = CMemoryMgr::GetStats().allocated;
    // the first second after the mode's switched on has nothing to compare with
    s_debugRates.allocsPerFrame = now - s_debugRates.time < 2 * SDL_NS_PER_SECOND ? (allocated - s_debugRates.lastAllocated) / n : 0.0f;
    s_debugRates.lastAllocated = allocated;
    s_debugRates.numFrames = 0;
    s_debugRates.rwObjectsAdded = stats.numRwObjectsAdded - s_debugRates.last.numRwObjectsAdded;
    s_debugRates.bytesLoaded = stats.numBytesLoaded - s_debugRates.last.numBytesLoaded;
    s_debugRates.last = stats;
    s_debugRates.time = now;
}

// m/s in a speed of units per frame at 50 frames a second
static const float MS_PER_SPEED_UNIT = 50.0f;
static const float DEBUG_AIM_RANGE = 300.0f;

// up to two decimals, without the trailing zeros
static const char* FormatFloat(char* text, size_t size, float value)
{
    snprintf(text, size, "%.2f", value);
    char* pEnd = text + strlen(text);
    while (pEnd[-1] == '0')
        *--pEnd = 0;
    if (pEnd[-1] == '.')
        pEnd[-1] = 0;
    return text;
}

static CEntity* GetAimEntity(float* pDistance)
{
    // the world comes with the pools
    if (!CPools::ms_pPedPool)
        return NULL;
    CEntity* pIgnore = FindPlayerVehicle();
    if (!pIgnore)
        pIgnore = FindPlayerPed();
    const CVector camPos = TheCamera.GetPosition();
    CColPoint colPoint;
    CEntity* pEntity = NULL;
    CEntity* pOldIgnore = CWorld::pIgnoreEntity;
    CWorld::pIgnoreEntity = pIgnore;
    bool bHit = CWorld::ProcessLineOfSight(camPos, camPos + TheCamera.GetForward() * DEBUG_AIM_RANGE, colPoint, pEntity, true, true, true, true, true, false, false, false);
    CWorld::pIgnoreEntity = pOldIgnore;
    if (!bHit || !pEntity)
        return NULL;
    *pDistance = (colPoint.GetPosition() - camPos).Magnitude();
    return pEntity;
}

// the script handle of a ped, vehicle or object, -1 for the rest
static int32 GetEntityHandle(CEntity* pEntity)
{
    if (pEntity->GetIsTypePed())
        return CPools::GetPedPool().GetIndex((CPed*)pEntity);
    if (pEntity->GetIsTypeVehicle())
        return CPools::GetVehiclePool().GetIndex((CVehicle*)pEntity);
    if (pEntity->GetIsTypeObject())
        return CPools::GetObjectPool().GetIndex((CObject*)pEntity);
    return -1;
}

static const char* GetPlayerState(CPlayerPed* pPlayer, CVehicle* pVehicle)
{
    if (!pPlayer->IsAlive())
        return "dead";
    if (pVehicle)
        return pVehicle->pDriver == pPlayer ? "incar" : "passenger";
    if (pPlayer->GetPedIntelligence()->GetTaskJetPack())
        return "jetpack";
    if (pPlayer->GetPedIntelligence()->GetTaskSwim())
        return "swimming";
    return pPlayer->GetIsStanding() ? "onfoot" : "inair";
}

// where sampfuncs' debug mode put its lines
static void DrawDebug(float k)
{
    const int MB = 1024 * 1024;
    char lines[24][192];
    int numLines = 0;
    char a[16], b[16];

    snprintf(lines[numLines++], sizeof(lines[0]), "fps: %d, %s ms", GetFps(), FormatFloat(a, sizeof(a), GetFrameTime()));
    const DebugTimes& times = s_debugRates.times;
    // the longer of the two threads. the waits for the gpu aren't the cpu's work
    float cpu = CMaths::Max(times.update + times.net + times.build, times.draw + times.present - times.wait);
    snprintf(lines[numLines++], sizeof(lines[0]), "cpu: %s ms, gpu: %s ms", FormatFloat(a, sizeof(a), cpu), FormatFloat(b, sizeof(b), times.gpu));
    uint64_t committed, resident;
    int ram = GetProcessMemory(&committed, &resident) ? (int)(resident / MB) : 0;
    rw::uint64 vramUsed, vramBudget;
    rw::vk::getVideoMemory(&vramUsed, &vramBudget);
    snprintf(lines[numLines++], sizeof(lines[0]), "ram: %d/%d mb, vram: %d/%d mb", ram, SDL_GetSystemRAM(), (int)(vramUsed / MB), (int)(vramBudget / MB));
    rw::vk::FrameStats frameStats;
    rw::vk::getFrameStats(&frameStats);
    snprintf(lines[numLines++], sizeof(lines[0]), "draws: %u, pipeline: %u", frameStats.numDraws, frameStats.numPipelineBinds);

    CMemoryMgr::Stats memory = CMemoryMgr::GetStats();
    snprintf(lines[numLines++], sizeof(lines[0]), "heap: %d mb in %d blocks, %d allocs a frame", (int)(memory.used / MB), (int)memory.blocks, (int)s_debugRates.allocsPerFrame);
    snprintf(lines[numLines++], sizeof(lines[0]), "streaming: %d/%d mb, %s mb/s", CStreaming::GetMemoryUsed() / MB, (int)(CStreaming::ms_memoryAvailable / MB),
             FormatFloat(a, sizeof(a), (float)s_debugRates.bytesLoaded / MB));
    snprintf(lines[numLines++], sizeof(lines[0]), "rw objects: %d/%d, %u/s", CStreaming::GetDebugStats().numRwObjects, MAX_RW_OBJECT_INSTANCES, s_debugRates.rwObjectsAdded);

    // the console draws before the pools exist
    if (CPools::ms_pPedPool)
    {
        int32 numColSlots, numColsLoaded;
        CColStore::GetNumLoaded(&numColSlots, &numColsLoaded);
        snprintf(lines[numLines++], sizeof(lines[0]), "txds: %d/%d, cols: %d/%d", CTxdStore::GetNumLoaded(), TXDSTORE_SIZE, numColsLoaded, NUM_COL_SLOTS);
        snprintf(lines[numLines++], sizeof(lines[0]), "peds: %d/%d, vehicles: %d/%d", CPools::GetPedPool().GetNoOfUsedSpaces(), CPools::GetPedPool().GetSize(),
                 CPools::GetVehiclePool().GetNoOfUsedSpaces(), CPools::GetVehiclePool().GetSize());
        snprintf(lines[numLines++], sizeof(lines[0]), "builds: %d/%d, objs: %d/%d, dummies: %d/%d", CPools::GetBuildingPool().GetNoOfUsedSpaces(),
                 CPools::GetBuildingPool().GetSize(), CPools::GetObjectPool().GetNoOfUsedSpaces(), CPools::GetObjectPool().GetSize(), CPools::GetDummyPool().GetNoOfUsedSpaces(),
                 CPools::GetDummyPool().GetSize());
    }

    const CRenderer::CullStats& cull = CRenderer::GetCullStats();
    int32 numCulled = cull.numFrustum + cull.numBehindDepth;
    snprintf(lines[numLines++], sizeof(lines[0]), "culling: %d of %d tested (%d%%), frustum %d (%d%%)", numCulled, cull.numTested, Percent(numCulled, cull.numTested),
             cull.numFrustum, Percent(cull.numFrustum, cull.numTested));
    snprintf(lines[numLines++], sizeof(lines[0]), "hi-z %d (%d%%), gpu %d", cull.numBehindDepth, Percent(cull.numBehindDepth, cull.numTested), cull.numGpu);
    int32 depthAge = COcclusion::GetDepthAge();
    if (depthAge == -2)
        snprintf(lines[numLines++], sizeof(lines[0]), "hi-z: no depth");
    else if (depthAge >= 0)
        snprintf(lines[numLines++], sizeof(lines[0]), "hi-z: depth %d ms old", depthAge);

    CVector camPos = TheCamera.GetPosition();
    if (CPlayerPed* pPlayer = FindPlayerPed())
    {
        const CVector& playerPos = pPlayer->GetPosition();
        CVehicle* pVehicle = FindPlayerVehicle();
        CVector speed = pVehicle ? pVehicle->GetMoveSpeed() : pPlayer->GetMoveSpeed();
        snprintf(lines[numLines++], sizeof(lines[0]), "player: %.2f %.2f %.2f, rotating %.1f, %s m/s", playerPos.x, playerPos.y, playerPos.z, RADTODEG(pPlayer->GetHeading()),
                 FormatFloat(a, sizeof(a), speed.Magnitude() * MS_PER_SPEED_UNIT));
        snprintf(lines[numLines++], sizeof(lines[0]), "interior: %d, state: %s", pPlayer->GetAreaCode(), GetPlayerState(pPlayer, pVehicle));
    }
    snprintf(lines[numLines++], sizeof(lines[0]), "camera: %.2f, %.2f, %.2f", camPos.x, camPos.y, camPos.z);
    float aimDistance;
    CEntity* pAim = GetAimEntity(&aimDistance);
    if (pAim)
    {
        static const char* const aEntityTypes[] = {"nothing", "building", "vehicle", "ped", "object", "dummy", "not in pools"};
        static const char* const aModelTypes[] = {"none", "atomic", "mlo", "timed", "weapon", "clump", "vehicle", "ped", "lod", "extra comps"};
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pAim->GetModelIndex());
        const char* pName = pModelInfo ? pModelInfo->GetModelName() : NULL;
        int32 entityType = pAim->GetType();
        int32 modelType = pModelInfo ? pModelInfo->GetModelType() : MI_TYPE_NONE;
        char handle[16] = "-";
        if (GetEntityHandle(pAim) != -1)
            snprintf(handle, sizeof(handle), "%d", GetEntityHandle(pAim));
        snprintf(lines[numLines++], sizeof(lines[0]), "obj: %s (%d), %s, handle: %s, type: %s", pName && *pName ? pName : "-",
                 CCustomModelSlots::GetServerId(pAim->GetModelIndex()), entityType < (int32)SDL_arraysize(aEntityTypes) ? aEntityTypes[entityType] : "?", handle,
                 modelType < (int32)SDL_arraysize(aModelTypes) ? aModelTypes[modelType] : "?");
    }
    else
        snprintf(lines[numLines++], sizeof(lines[0]), "obj: -");

    // the zones load with the map
    if (CPools::ms_pPedPool)
    {
        static const char* const aZoneTypes[] = {"navigation", "local navigation", "information", "map"};
        static const char* const aLevels[] = {"countryside", "los santos", "san fierro", "las venturas"};
        CZone* pZone = CTheZones::FindSmallestZoneForPosition(&camPos, false);
        if (pZone)
            snprintf(lines[numLines++], sizeof(lines[0]), "zone: %s, %s, %s", GxtCharToAscii((char*)pZone->GetTranslatedName()),
                     pZone->ZoneType < SDL_arraysize(aZoneTypes) ? aZoneTypes[pZone->ZoneType] : "?", pZone->Level < SDL_arraysize(aLevels) ? aLevels[pZone->Level] : "?");
        else
            snprintf(lines[numLines++], sizeof(lines[0]), "zone: -");
        int32 numSounds, numPlaying, numChannels;
        AESoundManager.GetDebugStats(&numSounds, &numPlaying, &numChannels);
        snprintf(lines[numLines++], sizeof(lines[0]), "audio: sounds %d/%d, playing %d on %d channels", numSounds, MAX_VIRTUAL_SOUNDS, numPlaying, numChannels);
        const tAEReverb& reverb = CAEAudioEnvironment::ms_Reverb;
        if (CWeather::UnderWaterness >= 0.5f)
            snprintf(lines[numLines++], sizeof(lines[0]), "reverb: underwater");
        else if (reverb.fGain < 0.001f)
            snprintf(lines[numLines++], sizeof(lines[0]), "reverb: none");
        else
            snprintf(lines[numLines++], sizeof(lines[0]), "reverb: %.0f db, %.2f s, echo: %.0f db, %.0f ms", 20.0f * log10f(reverb.fGain), reverb.fDecayTime,
                     20.0f * log10f(SDL_max(reverb.fEchoGain, 0.001f)), reverb.fEchoDelay * 1000.0f);
    }

    // the crosshair's distance is drawn outside of imgui's frame, where new glyphs can't be added
    for (const char* pChar = "0123456789."; *pChar; pChar++)
        ImGui::GetFontBaked()->FindGlyph(*pChar);

    // under where the chat's input box opens (CChatWindow::Render's bottom, CCmdWindow::ResetLayout's height), and
    // the f5 stats then: a title and up to 27 lines in its font from 10 down
    float top = 0.0f;
    DXUTFontNode* pInputFont = pCmdWindow && pCmdWindow->m_pGameUi ? pCmdWindow->m_pGameUi->GetFont(0) : nullptr;
    if (pChatWindow && pInputFont)
        top = 10.0f + (pChatWindow->m_nPageSize + 1) * (pChatWindow->m_nCharHeight + 1.0f) + 14.0f + pInputFont->nHeight * 1.5f;
    if (pNetStats && pNetStats->m_bVisible && pChatWindow)
        top = SDL_max(top, 10.0f + 28.0f * pChatWindow->m_nCharHeight);
    ImVec2 pos(SDL_roundf(10.0f * k), SDL_roundf(top + 10.0f * k));
    for (int i = 0; i < numLines; i++)
    {
        DrawOutlinedText(ImGui::GetForegroundDrawList(), pos, COLOUR_DEBUG, lines[i], ImGui::GetFontSize(), k);
        pos.y += ImGui::GetFontSize();
    }
}

// the swapchain's only changes on its recreation, it's printed then
static void PrintSwapchain()
{
    static const char* s_pPresentMode;
    static const char* s_pFormat;
    static rw::uint32 s_numImages;
    rw::vk::FrameStats frameStats;
    rw::vk::getFrameStats(&frameStats);
    if (frameStats.numImages == 0)
        return;

    const char* format = rw::vk::getSwapchainFormatName();
    if (frameStats.numImages == s_numImages && s_pPresentMode && strcmp(frameStats.presentMode, s_pPresentMode) == 0 && s_pFormat && strcmp(format, s_pFormat) == 0)
        return;

    s_pPresentMode = frameStats.presentMode;
    s_pFormat = format;
    s_numImages = frameStats.numImages;
    CLog::Print("* swapchain: %s, %u images, %s", frameStats.presentMode, frameStats.numImages, format);
}

void CDebugOverlay::Init()
{
    CLog::SetDebug(s_overlay.Get());
    CConsole::AddCommand("getfps", "print current fps to console output", CmdGetFps, true);
    CConsole::AddCommand("debug", "toggle debug overlay", CmdDebug, true);
}

void CDebugOverlay::InitFonts()
{
    s_pFont = CImGuiMenu::AddFont("Lucida Console", 400);
    if (!s_pFont)
        s_pFont = ImGui::GetIO().Fonts->Fonts[0];
}

bool CDebugOverlay::IsVisible()
{
    return s_fps.Get() || s_overlay.Get();
}

bool CDebugOverlay::Update()
{
    if (!CConsoleWindow::IsOpen() && !IsVisible())
    {
        s_frameTimes.clear();
        return false;
    }
    SampleFps();
    PrintSwapchain();

    bool bChanged = false;
    uint64 now = SDL_GetTicksNS();
    // optimisation: the debug lines are drawn again 4 times a second, an imgui frame each frame cost 0.2 ms
    if (s_overlay.Get())
    {
        UpdateDebugRates();
        if (now - s_nDebugShownTime >= FPS_SHOW_NS)
        {
            bChanged = true;
            s_nDebugShownTime = now;
        }
    }
    if (s_nShownFps < 0 || now - s_nFpsShownTime >= FPS_SHOW_NS)
    {
        int fps = GetFps();
        bChanged |= fps != s_nShownFps;
        s_nShownFps = fps;
        s_nFpsShownTime = now;
    }
    return bChanged;
}

void CDebugOverlay::Draw(float fFontSize)
{
    if (!IsVisible())
        return;

    float k = fFontSize / CONSOLE_BASE_FONT_SIZE;
    if (s_fps.Get())
    {
        ImGui::PushFont(s_pFont, SDL_roundf(OVERLAY_FONT_SIZE * k));
        DrawFps(k);
        ImGui::PopFont();
    }
    if (s_overlay.Get())
    {
        ImGui::PushFont(s_pFont, SDL_roundf(DEBUG_FONT_SIZE * k));
        DrawDebug(k);
        ImGui::PopFont();
    }
}

// minecraft's f3 crosshair at half its length: the world's axes from the screen's centre in the camera's orientation,
// 5 of its gui pixels long at its automatic gui scale, 4 pixels wide black lines under 2 pixels wide coloured ones. its x, y and z
// are east, up and south, those directions keep its colours here
bool CDebugOverlay::DrawCrosshair(ImDrawList* pDrawList, float fFontSize)
{
    if (!s_overlay.Get())
        return false;

    const ImVec2& displaySize = ImGui::GetIO().DisplaySize;
    ImVec2 centre(SDL_roundf(displaySize.x * 0.5f), SDL_roundf(displaySize.y * 0.5f));
    float guiScale = SDL_max(SDL_min(SDL_floorf(displaySize.x / 320.0f), SDL_floorf(displaySize.y / 240.0f)), 1.0f);
    CVector camFront = TheCamera.GetForward();
    CVector camUp = TheCamera.GetUp();
    CVector camRight = CrossProduct(camFront, camUp);
    struct
    {
        CVector dir;
        ImU32 colour;
        float depth;
    } axes[] = {{CVector(1.0f, 0.0f, 0.0f), IM_COL32(0xff, 0x00, 0x00, 0xff)},
                {CVector(0.0f, 0.0f, 1.0f), IM_COL32(0x00, 0xff, 0x00, 0xff)},
                {CVector(0.0f, -1.0f, 0.0f), IM_COL32(0x7f, 0x7f, 0xff, 0xff)}};
    for (auto& axis : axes)
        axis.depth = DotProduct(axis.dir, camFront);
    // the farthest first, the nearer ones cover it
    std::sort(std::begin(axes), std::end(axes), [](const auto& a, const auto& b) { return a.depth > b.depth; });
    for (const auto& axis : axes)
    {
        ImVec2 end(centre.x + DotProduct(axis.dir, camRight) * 5.0f * guiScale, centre.y - DotProduct(axis.dir, camUp) * 5.0f * guiScale);
        pDrawList->AddLine(centre, end, IM_COL32_BLACK, 4.0f);
        pDrawList->AddLine(centre, end, axis.colour, 2.0f);
    }

    float distance;
    if (GetAimEntity(&distance))
    {
        float k = fFontSize / CONSOLE_BASE_FONT_SIZE;
        char text[16];
        snprintf(text, sizeof(text), "%.2f", distance);
        float fontSize = SDL_roundf(DEBUG_FONT_SIZE * k);
        ImVec2 size = s_pFont->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text);
        DrawOutlinedText(pDrawList, ImVec2(SDL_roundf(centre.x - size.x * 0.5f), SDL_roundf(centre.y + 5.0f * guiScale + 4.0f * k)), COLOUR_DEBUG, text, fontSize, k);
    }
    return true;
}
