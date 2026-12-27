#include "engine/ui/ImGuiLayer.hpp"

#include "engine/core/Assert.hpp"
#include "engine/platform/Window.hpp"
#include "engine/rhi/Device.hpp"
#include "engine/rhi/Swapchain.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>

namespace ocean {

ImGuiLayer::ImGuiLayer(const rhi::Device& device, const Window& window, const rhi::Swapchain& swapchain) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // don't litter the working directory

    io.Fonts->AddFontDefault();       // tool windows
    io.Fonts->AddFontDefaultVector(); // the last one: scalable, for big text

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.Colors[ImGuiCol_WindowBg].w = 0.85f;

    // Window installs its own GLFW callbacks first; ImGui chains to them.
    ImGui_ImplGlfw_InitForVulkan(window.handle(), true);

    static VkFormat colorFormat;
    colorFormat = swapchain.format();

    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_3;
    info.Instance = device.instance();
    info.PhysicalDevice = device.physicalDevice();
    info.Device = device.handle();
    info.QueueFamily = device.queueFamily();
    info.Queue = device.queue();
    info.DescriptorPoolSize = 64;
    info.MinImageCount = std::max(2u, swapchain.minImageCount());
    info.ImageCount = swapchain.imageCount();
    info.UseDynamicRendering = true;
    info.PipelineInfoMain.PipelineRenderingCreateInfo = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    info.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    info.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats = &colorFormat;
    info.CheckVkResultFn = [](VkResult r) {
        if (r != VK_SUCCESS) rhi::throwVkError(r, "ImGui Vulkan backend");
    };
    if (!ImGui_ImplVulkan_Init(&info)) fatal("Failed to initialise the ImGui Vulkan backend");
}

ImGuiLayer::~ImGuiLayer() {
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void ImGuiLayer::beginFrame() {
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void ImGuiLayer::endFrameWithoutRendering() { ImGui::EndFrame(); }

void ImGuiLayer::render(VkCommandBuffer cmd, VkImageView target, VkExtent2D extent) {
    ImGui::Render();
    VkRenderingAttachmentInfo color{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    color.imageView = target;
    color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    rendering.renderArea = {{0, 0}, extent};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &color;
    vkCmdBeginRendering(cmd, &rendering);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);
    vkCmdEndRendering(cmd);
}

bool ImGuiLayer::wantsMouse() const { return ImGui::GetIO().WantCaptureMouse; }
bool ImGuiLayer::wantsKeyboard() const { return ImGui::GetIO().WantCaptureKeyboard; }

void ImGuiLayer::onSwapchainRecreated(const rhi::Swapchain& swapchain) {
    ImGui_ImplVulkan_SetMinImageCount(std::max(2u, swapchain.minImageCount()));
}

} // namespace ocean
