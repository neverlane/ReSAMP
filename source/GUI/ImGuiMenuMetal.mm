#ifdef RW_METAL
#include <imgui.h>
#include <imgui_impl_metal.h>

namespace ImGuiMenuMetal
{
bool Init(void* device)
{
    return device && ImGui_ImplMetal_Init((__bridge id<MTLDevice>)device);
}

void Shutdown()
{
    ImGui_ImplMetal_Shutdown();
}

void Render(void* commandBuffer, void* encoder, void* pass)
{
    ImGui_ImplMetal_NewFrame((__bridge MTLRenderPassDescriptor*)pass);
    ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), (__bridge id<MTLCommandBuffer>)commandBuffer,
                                  (__bridge id<MTLRenderCommandEncoder>)encoder);
}
}
#endif
