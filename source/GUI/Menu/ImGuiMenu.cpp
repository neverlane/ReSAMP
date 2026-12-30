#include "ImGuiMenu.h"

#include "../../App/Input/Binds.h"
#include "../../App/Input/Keyboard.h"
#include "../../Core/Console.h"
#include "../../FrontEnd/Frontend.h"
#include "../DXUT/FontFace.h"
#include "../DXUT/FontRender.h"
#include "../DXUT/GuiBase.h"
#include "../Windows/CmdWindow.h"
#include "../Windows/ConsoleWindow.h"
#include "../Windows/DebugOverlay.h"
#include "GraphicsMenu.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>
#include <tracy/Tracy.hpp>

// the key that opens and closes the menu: free in the game and in sa-mp (f6-f10 are sa-mp's)
static const SDL_Scancode IMGUI_MENU_KEY = SDL_SCANCODE_F11;
// the font's height in pixels imgui's default style is sized for: the style grows with sa-mp's font past it
static const float IMGUI_MENU_STYLE_FONT_SIZE = 13.0f;
// the menu's font against sa-mp's chat font: the chat's is too big for a settings window
static const float IMGUI_MENU_FONT_SCALE = 1.0f / 1.5f;

static bool s_bInitialised;
static bool s_bOpen;
static bool s_bDropText;
static SDL_Scancode s_consoleScancode;
static bool s_bFrameReady;
// the last frame's drawing is the overlay's alone, CImGuiMenu::Frame can show it again
static bool s_bOverlayDrawn;
// the debug overlay's crosshair and distance, built and drawn every frame over the rest
static ImDrawList* s_pCrosshairList;
static ImDrawData s_crosshairData;
// keys whose press the menu took, their release is the menu's too
static bool s_bKeyTaken[SDL_SCANCODE_COUNT];
// buttons whose press went to sa-mp's cursor, their release goes there too
static SDL_MouseButtonFlags s_passedButtons;
static float s_fScale;
static VkFormat s_colorFormat;

// optimisation: the overlay alone (without the menu) is drawn into its own image when it changes, every frame puts
// that image over itself. imgui's blending into the cleared image leaves its colour multiplied by its alpha
struct OverlayCache
{
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    VkDescriptorSet set;
    uint32 width, height;
    uint64 retired;            // the frame it was replaced in, frames in flight may still read it
};
// a size change replaces it, the old ones go some frames later
static const int32 OVERLAY_CACHE_RETIRED = 3;
static OverlayCache s_cache;
static OverlayCache s_retiredCaches[OVERLAY_CACHE_RETIRED];
static VkDescriptorSetLayout s_cacheSetLayout;
static VkDescriptorPool s_cachePool;
static VkPipelineLayout s_cacheLayout;
static VkPipeline s_cachePipeline;
// the frame built has to go into the image, the image has the last one
static bool s_bCacheDirty;
static bool s_bCacheValid;
static uint64 s_nOverlayFrame;

#include "../../Renderer/shaders/vk/spv/overlay_frag.spv.inc"
#include "../../Renderer/shaders/vk/spv/overlay_vert.spv.inc"

static void DestroyCache();

static bool InitRenderer()
{
    rw::vk::OverlayInfo info;
    rw::vk::getOverlayInfo(&info);

    s_colorFormat = (VkFormat)info.colorFormat;

    ImGui_ImplVulkan_InitInfo init = {};
    init.ApiVersion = info.apiVersion;
    init.Instance = info.instance;
    init.PhysicalDevice = info.physDevice;
    init.Device = info.device;
    init.QueueFamily = info.queueFamily;
    init.Queue = info.queue;
    // its own pool, for the font atlas
    init.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE;
    init.MinImageCount = 2;
    // its buffers go round as many draws, two a frame with the crosshair's: a frame's are free again once librw's frames
    // in flight are done with them
    init.ImageCount = SDL_max(SDL_max(info.numImages, info.numFrames), init.MinImageCount) * 2;
    init.UseDynamicRendering = true;
    init.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    init.PipelineInfoMain.PipelineRenderingCreateInfo = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    init.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    init.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats = &s_colorFormat;
    return ImGui_ImplVulkan_Init(&init);
}

static void ShutdownRenderer()
{
    // the last frames still draw it
    rw::vk::deviceWaitIdle();
    ImGui_ImplVulkan_Shutdown();
    DestroyCache();
}

// the font atlas's uploads submit to the queue librw's present thread uses, so they're done here with it held, ahead of
// the draw that would do them without
static void UpdateTextures(ImDrawData* pData)
{
    if (!pData->Textures)
        return;

    bool bLocked = false;
    for (ImTextureData* pTexture : *pData->Textures)
    {
        if (pTexture->Status == ImTextureStatus_OK)
            continue;
        if (!bLocked)
        {
            rw::vk::lockQueue();
            bLocked = true;
        }
        ImGui_ImplVulkan_UpdateTexture(pTexture);
    }
    if (bLocked)
        rw::vk::unlockQueue();
}

static void DestroyCacheImage(VkDevice device, OverlayCache* pCache)
{
    if (pCache->set)
        vkFreeDescriptorSets(device, s_cachePool, 1, &pCache->set);
    if (pCache->view)
        vkDestroyImageView(device, pCache->view, NULL);
    if (pCache->image)
        vkDestroyImage(device, pCache->image, NULL);
    if (pCache->memory)
        vkFreeMemory(device, pCache->memory, NULL);
    memset(pCache, 0, sizeof(*pCache));
}

static bool CreateCacheImage(const rw::vk::OverlayInfo& info)
{
    VkDevice device = info.device;
    s_cache.width = info.width;
    s_cache.height = info.height;

    VkImageCreateInfo iinfo = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    iinfo.imageType = VK_IMAGE_TYPE_2D;
    iinfo.format = s_colorFormat;
    iinfo.extent = {info.width, info.height, 1};
    iinfo.mipLevels = 1;
    iinfo.arrayLayers = 1;
    iinfo.samples = VK_SAMPLE_COUNT_1_BIT;
    iinfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    iinfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    iinfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(device, &iinfo, NULL, &s_cache.image) != VK_SUCCESS)
        return false;

    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, s_cache.image, &req);
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(info.physDevice, &props);
    uint32 type = UINT32_MAX;
    for (uint32 i = 0; i < props.memoryTypeCount && type == UINT32_MAX; i++)
    {
        if ((req.memoryTypeBits & (1u << i)) && (props.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
            type = i;
    }
    VkMemoryAllocateInfo ainfo = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ainfo.allocationSize = req.size;
    ainfo.memoryTypeIndex = type;
    if (type == UINT32_MAX || vkAllocateMemory(device, &ainfo, NULL, &s_cache.memory) != VK_SUCCESS || vkBindImageMemory(device, s_cache.image, s_cache.memory, 0) != VK_SUCCESS)
        return false;

    VkImageViewCreateInfo vinfo = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vinfo.image = s_cache.image;
    vinfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vinfo.format = s_colorFormat;
    vinfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    if (vkCreateImageView(device, &vinfo, NULL, &s_cache.view) != VK_SUCCESS)
        return false;

    VkDescriptorSetAllocateInfo sinfo = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    sinfo.descriptorPool = s_cachePool;
    sinfo.descriptorSetCount = 1;
    sinfo.pSetLayouts = &s_cacheSetLayout;
    if (vkAllocateDescriptorSets(device, &sinfo, &s_cache.set) != VK_SUCCESS)
    {
        s_cache.set = VK_NULL_HANDLE;
        return false;
    }
    VkDescriptorImageInfo img = {VK_NULL_HANDLE, s_cache.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = s_cache.set;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    write.pImageInfo = &img;
    vkUpdateDescriptorSets(device, 1, &write, 0, NULL);
    return true;
}

static bool CreateCachePipeline(VkDevice device)
{
    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo linfo = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    linfo.bindingCount = 1;
    linfo.pBindings = &binding;
    if (vkCreateDescriptorSetLayout(device, &linfo, NULL, &s_cacheSetLayout) != VK_SUCCESS)
        return false;

    VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1 + OVERLAY_CACHE_RETIRED};
    VkDescriptorPoolCreateInfo pinfo = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pinfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pinfo.maxSets = 1 + OVERLAY_CACHE_RETIRED;
    pinfo.poolSizeCount = 1;
    pinfo.pPoolSizes = &size;
    if (vkCreateDescriptorPool(device, &pinfo, NULL, &s_cachePool) != VK_SUCCESS)
        return false;

    VkPipelineLayoutCreateInfo plinfo = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    plinfo.setLayoutCount = 1;
    plinfo.pSetLayouts = &s_cacheSetLayout;
    if (vkCreatePipelineLayout(device, &plinfo, NULL, &s_cacheLayout) != VK_SUCCESS)
        return false;

    VkShaderModuleCreateInfo minfo = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    VkShaderModule vs = VK_NULL_HANDLE, fs = VK_NULL_HANDLE;
    minfo.codeSize = sizeof(overlay_vert_spv);
    minfo.pCode = overlay_vert_spv;
    vkCreateShaderModule(device, &minfo, NULL, &vs);
    minfo.codeSize = sizeof(overlay_frag_spv);
    minfo.pCode = overlay_frag_spv;
    vkCreateShaderModule(device, &minfo, NULL, &fs);

    VkPipelineShaderStageCreateInfo stages[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vs;
    stages[0].pName = "main";
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fs;
    stages[1].pName = "main";
    VkPipelineVertexInputStateCreateInfo vertexInput = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo inputAssembly = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depthStencil = {VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    VkPipelineColorBlendAttachmentState attach = {};
    attach.blendEnable = VK_TRUE;
    attach.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
    attach.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    attach.colorBlendOp = VK_BLEND_OP_ADD;
    attach.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    attach.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    attach.alphaBlendOp = VK_BLEND_OP_ADD;
    attach.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &attach;
    VkDynamicState dynStates[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = dynStates;
    VkPipelineRenderingCreateInfo rendering = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &s_colorFormat;

    VkGraphicsPipelineCreateInfo info = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.pNext = &rendering;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &inputAssembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depthStencil;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = s_cacheLayout;
    VkResult res = vs && fs ? vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, NULL, &s_cachePipeline) : VK_ERROR_INITIALIZATION_FAILED;
    if (vs)
        vkDestroyShaderModule(device, vs, NULL);
    if (fs)
        vkDestroyShaderModule(device, fs, NULL);
    if (res != VK_SUCCESS)
    {
        s_cachePipeline = VK_NULL_HANDLE;
        return false;
    }
    return true;
}

// with the device idle
static void DestroyCache()
{
    rw::vk::OverlayInfo info;
    rw::vk::getOverlayInfo(&info);
    VkDevice device = info.device;
    DestroyCacheImage(device, &s_cache);
    for (int32 i = 0; i < OVERLAY_CACHE_RETIRED; i++)
        DestroyCacheImage(device, &s_retiredCaches[i]);
    if (s_cachePipeline)
        vkDestroyPipeline(device, s_cachePipeline, NULL);
    if (s_cacheLayout)
        vkDestroyPipelineLayout(device, s_cacheLayout, NULL);
    if (s_cachePool)
        vkDestroyDescriptorPool(device, s_cachePool, NULL);
    if (s_cacheSetLayout)
        vkDestroyDescriptorSetLayout(device, s_cacheSetLayout, NULL);
    s_cachePipeline = VK_NULL_HANDLE;
    s_cacheLayout = VK_NULL_HANDLE;
    s_cachePool = VK_NULL_HANDLE;
    s_cacheSetLayout = VK_NULL_HANDLE;
    s_bCacheDirty = false;
    s_bCacheValid = false;
}

static void ImageBarrier(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                         VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess)
{
    VkImageMemoryBarrier2 barrier = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    barrier.srcStageMask = srcStage;
    barrier.srcAccessMask = srcAccess;
    barrier.dstStageMask = dstStage;
    barrier.dstAccessMask = dstAccess;
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo dep = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dep.imageMemoryBarrierCount = 1;
    dep.pImageMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(cmd, &dep);
}

// librw's overlay prepare: the overlay alone drawn into its image when it changed, before the swapchain's rendering
static void PrepareOverlay(VkCommandBuffer cmd)
{
    s_nOverlayFrame++;
    rw::vk::OverlayInfo info;
    rw::vk::getOverlayInfo(&info);
    for (int32 i = 0; i < OVERLAY_CACHE_RETIRED; i++)
    {
        if (s_retiredCaches[i].image && s_nOverlayFrame - s_retiredCaches[i].retired > info.numFrames + 1)
            DestroyCacheImage(info.device, &s_retiredCaches[i]);
    }
    if (!s_bFrameReady || !s_bCacheDirty)
        return;
    s_bCacheValid = false;
    if (!s_cachePipeline && (s_cacheSetLayout || !CreateCachePipeline(info.device)))
        return;
    if (s_cache.width != info.width || s_cache.height != info.height || !s_cache.set)
    {
        // the old one goes once the frames that may read it are done, none left drops the new one too
        int32 slot = -1;
        for (int32 i = 0; i < OVERLAY_CACHE_RETIRED && slot < 0; i++)
        {
            if (!s_retiredCaches[i].image)
                slot = i;
        }
        if (slot < 0)
            return;
        s_retiredCaches[slot] = s_cache;
        s_retiredCaches[slot].retired = s_nOverlayFrame;
        memset(&s_cache, 0, sizeof(s_cache));
        if (!CreateCacheImage(info))
        {
            DestroyCacheImage(info.device, &s_cache);
            return;
        }
    }

    ImDrawData* pData = ImGui::GetDrawData();
    UpdateTextures(pData);
    // the last frames' reads of it are before this in the queue
    ImageBarrier(cmd, s_cache.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                 VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    VkRenderingAttachmentInfo color = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    color.imageView = s_cache.view;
    color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo rinfo = {VK_STRUCTURE_TYPE_RENDERING_INFO};
    rinfo.renderArea.extent = {s_cache.width, s_cache.height};
    rinfo.layerCount = 1;
    rinfo.colorAttachmentCount = 1;
    rinfo.pColorAttachments = &color;
    vkCmdBeginRendering(cmd, &rinfo);
    ImGui_ImplVulkan_RenderDrawData(pData, cmd);
    vkCmdEndRendering(cmd);
    ImageBarrier(cmd, s_cache.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                 VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    s_bCacheDirty = false;
    s_bCacheValid = true;
}

// librw's overlay: in the frame's rendering of the swapchain image
static void DrawOverlay(VkCommandBuffer cmd)
{
    if (!s_bFrameReady)
        return;
    s_bFrameReady = false;

    ZoneScopedN("ImGuiMenu render");
    if (s_bOverlayDrawn && s_bCacheValid)
    {
        VkViewport viewport = {0.0f, 0.0f, (float)s_cache.width, (float)s_cache.height, 0.0f, 1.0f};
        VkRect2D scissor = {{0, 0}, {s_cache.width, s_cache.height}};
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s_cachePipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s_cacheLayout, 0, 1, &s_cache.set, 0, NULL);
        vkCmdSetViewport(cmd, 0, 1, &viewport);
        vkCmdSetScissor(cmd, 0, 1, &scissor);
        vkCmdDraw(cmd, 3, 1, 0, 0);
    }
    else
    {
        ImDrawData* pData = ImGui::GetDrawData();
        UpdateTextures(pData);
        ImGui_ImplVulkan_RenderDrawData(pData, cmd);
    }
    if (s_crosshairData.Valid)
        ImGui_ImplVulkan_RenderDrawData(&s_crosshairData, cmd);
}

// after the frame's ImGui::Render, or for the last one's shown again
static void BuildCrosshair()
{
    s_crosshairData.Clear();
    if (!s_pCrosshairList)
        s_pCrosshairList = IM_NEW(ImDrawList)(ImGui::GetDrawListSharedData());
    const ImDrawData* pData = ImGui::GetDrawData();
    s_pCrosshairList->_ResetForNewFrame();
    s_pCrosshairList->_SetPixelDensity(pData->FramebufferScale.x);
    s_pCrosshairList->PushClipRectFullScreen();
    s_pCrosshairList->PushTexture(ImGui::GetIO().Fonts->TexRef);
    if (!CDebugOverlay::DrawCrosshair(s_pCrosshairList, s_fScale))
        return;
    s_crosshairData.DisplayPos = pData->DisplayPos;
    s_crosshairData.DisplaySize = pData->DisplaySize;
    s_crosshairData.FramebufferScale = pData->FramebufferScale;
    s_crosshairData.OwnerViewport = pData->OwnerViewport;
    s_crosshairData.AddDrawList(s_pCrosshairList);
    s_crosshairData.Valid = true;
}

static void DestroyCrosshair()
{
    s_crosshairData.Clear();
    IM_DELETE(s_pCrosshairList);
    s_pCrosshairList = NULL;
}

ImFont* CImGuiMenu::AddFont(const char* faceName, int weight)
{
    std::string path;
    int index = 0;
    if (!FontFindFile(faceName, weight, path, index))
        return NULL;
    ImFontConfig config;
    config.FontNo = index;
    return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), 0.0f, &config);
}

void CImGuiMenu::Init(SDL_Window* pWindow)
{
    if (s_bInitialised || !pWindow)
        return;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    // the windows' places aren't kept in an imgui.ini in the game's folder
    io.IniFilename = NULL;
    io.Fonts->AddFontDefaultVector();
    CConsoleWindow::InitFonts();
    CDebugOverlay::InitFonts();

    bool bPlatform = ImGui_ImplSDL3_InitForVulkan(pWindow);
    if (!bPlatform)
    {
        ImGui::DestroyContext();
        return;
    }
    // sdl's text input stays on for sa-mp's gui, imgui mustn't stop it
    ImGui::GetPlatformIO().Platform_SetImeDataFn = NULL;

    if (!InitRenderer())
    {
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        return;
    }

    rw::vk::setOverlayCallback(DrawOverlay);
    rw::vk::setOverlayPrepareCallback(PrepareOverlay);
    s_fScale = 0.0f;
    s_bInitialised = true;
}

void CImGuiMenu::Shutdown()
{
    if (!s_bInitialised)
        return;

    rw::vk::setOverlayCallback(NULL);
    rw::vk::setOverlayPrepareCallback(NULL);
    ShutdownRenderer();
    DestroyCrosshair();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    s_bInitialised = false;
    s_bOpen = false;
    s_bFrameReady = false;
    CConsoleWindow::SetOpen(false);
}

bool CImGuiMenu::IsOpen()
{
    return s_bOpen || CConsoleWindow::IsOpen();
}

static void ResetInput()
{
    s_bFrameReady = false;
    ImGuiIO& io = ImGui::GetIO();
    io.ClearInputKeys();
    io.ClearInputMouse();
}

void CImGuiMenu::SetOpen(bool bOpen)
{
    if (!s_bInitialised || bOpen == s_bOpen)
        return;

    s_bOpen = bOpen;
    // it may close with a slider held
    if (!bOpen)
        CConsole::HoldSaving(false);
    ResetInput();
}

static void SetConsoleOpen(bool bOpen)
{
    if (bOpen == CConsoleWindow::IsOpen())
        return;
    CConsoleWindow::SetOpen(bOpen);
    ResetInput();
}

// sampfuncs': not over the pause menu or while sa-mp's chat input or a menu text field is
static bool CanOpenConsole()
{
    bool bMenuTyping = s_bOpen && ImGui::GetIO().WantTextInput;
    bool bChatTyping = pCmdWindow && pCmdWindow->IsActive();
    return !FrontEndMenuManager.IsMenuActive() && !bMenuTyping && !bChatTyping;
}

void CImGuiMenu::ToggleConsole()
{
    if (s_bInitialised && (CConsoleWindow::IsOpen() || CanOpenConsole()))
        SetConsoleOpen(!CConsoleWindow::IsOpen());
}

bool CImGuiMenu::WantsTextInput()
{
    // the console has the keyboard while it's open
    return CConsoleWindow::IsOpen() || (s_bOpen && ImGui::GetIO().WantTextInput);
}

// like sa-mp's scoreboard the keyboard stays the game's, the menu takes only its key, esc and a focused text field's.
// The console has all of it, as sampfuncs' did
static bool ProcessKey(const SDL_Event& event)
{
    const SDL_KeyboardEvent& key = event.key;
    SDL_Scancode scancode = key.scancode;

    if (!key.down)
    {
        if (scancode == s_consoleScancode)
            s_bDropText = false;
        if (s_bKeyTaken[scancode])
        {
            s_bKeyTaken[scancode] = false;
            if (CImGuiMenu::IsOpen())
                ImGui_ImplSDL3_ProcessEvent(&event);
            return true;
        }
        // the game had the press, it gets the release too so nothing stays held
        if (CImGuiMenu::IsOpen())
            ImGui_ImplSDL3_ProcessEvent(&event);
        return false;
    }

    if (scancode == IMGUI_MENU_KEY)
    {
        if (!key.repeat && !FrontEndMenuManager.IsMenuActive())
            CImGuiMenu::SetOpen(!s_bOpen);
        s_bKeyTaken[scancode] = true;
        return true;
    }
    const int32 bindKey = CBinds::GetKeyOf(key);
    if (CBinds::IsConsoleKey(bindKey) && (CConsoleWindow::IsOpen() || CanOpenConsole()))
    {
        s_bDropText = true;
        s_consoleScancode = scancode;
        // a key held from before keeps its release for the game
        if (!key.repeat)
        {
            s_bKeyTaken[scancode] = true;
            if (CConsoleWindow::IsOpen())
                SetConsoleOpen(false);
            else
                CBinds::RunConsoleKey(bindKey);
        }
        return true;
    }
    if (!CImGuiMenu::IsOpen())
    {
        s_bKeyTaken[scancode] = false;
        return false;
    }

    // esc closes the console first
    if (scancode == SDL_SCANCODE_ESCAPE && CConsoleWindow::IsOpen())
    {
        if (!key.repeat)
            SetConsoleOpen(false);
        s_bKeyTaken[scancode] = true;
        return true;
    }
    if (CImGuiMenu::WantsTextInput())
    {
        ImGui_ImplSDL3_ProcessEvent(&event);
        // a key held from before keeps its release for the game
        if (!key.repeat)
            s_bKeyTaken[scancode] = true;
        return true;
    }
    // esc only closes the menu, not the chat input, a dialog or the pause menu
    if (scancode == SDL_SCANCODE_ESCAPE)
    {
        if (!key.repeat)
            CImGuiMenu::SetOpen(false);
        s_bKeyTaken[scancode] = true;
        return true;
    }

    // imgui sees it too, for its modifiers (ctrl+click on a slider)
    ImGui_ImplSDL3_ProcessEvent(&event);
    s_bKeyTaken[scancode] = false;
    return false;
}

// the mouse is the menu's, the game never gets it. sa-mp's cursor gets what's off the menu's window
static bool ProcessMouse(const SDL_Event& event)
{
    if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
    {
        SDL_MouseButtonFlags button = SDL_BUTTON_MASK(event.button.button);
        if (s_passedButtons & button)
        {
            s_passedButtons &= ~button;
            if (CImGuiMenu::IsOpen())
                ImGui_ImplSDL3_ProcessEvent(&event);
            return false;
        }
    }
    if (!CImGuiMenu::IsOpen())
        return false;

    ImGui_ImplSDL3_ProcessEvent(&event);
    if (ImGui::GetIO().WantCaptureMouse || !GuiCursorVisible())
        return true;

    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        s_passedButtons |= SDL_BUTTON_MASK(event.button.button);
    return false;
}

bool CImGuiMenu::ProcessEvent(const SDL_Event& event)
{
    if (!s_bInitialised)
        return false;

    switch (event.type)
    {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            return ProcessKey(event);

        case SDL_EVENT_TEXT_INPUT:
            if (s_bDropText)
            {
                s_bDropText = false;
                return true;
            }
            [[fallthrough]];
        case SDL_EVENT_TEXT_EDITING:
            // typed text is sa-mp's chat input's unless a menu text field or the console has the focus
            if (!WantsTextInput())
                return false;
            ImGui_ImplSDL3_ProcessEvent(&event);
            return true;

        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        case SDL_EVENT_MOUSE_WHEEL:
            return ProcessMouse(event);

        default:
            if (IsOpen())
                ImGui_ImplSDL3_ProcessEvent(&event);
            return false;
    }
}

// the font follows sa-mp's chat font's height (by the screen's width and /fontsize), the style's sizes go with it
static void UpdateScale()
{
    float fFontSize = SDL_roundf((float)FontGetHeight() * IMGUI_MENU_FONT_SCALE);
    if (fFontSize == s_fScale)
        return;
    s_fScale = fFontSize;

    ImGuiStyle style;
    ImGui::StyleColorsDark(&style);
    style.ScaleAllSizes(fFontSize / IMGUI_MENU_STYLE_FONT_SIZE);
    style.FontSizeBase = fFontSize;
    // the scaling cuts a small font's caret to nothing
    style.InputTextCursorSize = SDL_max(1.0f, SDL_roundf(fFontSize / IMGUI_MENU_STYLE_FONT_SIZE));
    ImGui::GetStyle() = style;
}

void CImGuiMenu::Frame()
{
    if (!s_bInitialised || (!IsOpen() && !CDebugOverlay::IsVisible()))
        return;
    if (FrontEndMenuManager.IsMenuActive())
    {
        SetOpen(false);
        SetConsoleOpen(false);
        return;
    }

    ZoneScopedN("ImGuiMenu frame");

    rw::vk::OverlayInfo info;
    rw::vk::getOverlayInfo(&info);
    if ((VkFormat)info.colorFormat != s_colorFormat)
    {
        s_bOverlayDrawn = false;
        ShutdownRenderer();
        if (!InitRenderer())
        {
            rw::vk::setOverlayCallback(NULL);
            rw::vk::setOverlayPrepareCallback(NULL);
            DestroyCrosshair();
            ImGui_ImplSDL3_Shutdown();
            ImGui::DestroyContext();
            s_bInitialised = false;
            s_bOpen = false;
            s_bFrameReady = false;
            CConsoleWindow::SetOpen(false);
            return;
        }
    }
    // optimisation: the overlay alone is drawn again when it changes, else what the last frame drew is
    bool bOverlayChanged = CDebugOverlay::Update();
    if (!IsOpen() && !bOverlayChanged && s_bOverlayDrawn)
    {
        BuildCrosshair();
        s_bFrameReady = true;
        return;
    }
    s_bOverlayDrawn = !IsOpen();
    s_bCacheDirty = s_bOverlayDrawn;

    ImGui_ImplVulkan_NewFrame();
    // the fps counter alone leaves the cursor to the game
    ImGuiIO& io = ImGui::GetIO();
    if (IsOpen())
        io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
    else
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ImGui_ImplSDL3_NewFrame();
    UpdateScale();
    ImGui::NewFrame();

    bool bOpen = true;
    if (s_bOpen)
        CGraphicsMenu::Draw(&bOpen);
    CConsoleWindow::Draw(s_fScale);
    CDebugOverlay::Draw(s_fScale);

    ImGui::Render();
    BuildCrosshair();
    s_bFrameReady = true;

    if (!bOpen)
        SetOpen(false);
}
