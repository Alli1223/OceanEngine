#include "engine/app/Application.hpp"

#include "engine/core/FileSystem.hpp"
#include "engine/core/ImageWriter.hpp"
#include "engine/core/JobSystem.hpp"
#include "engine/core/Log.hpp"
#include "engine/core/Time.hpp"
#include "engine/rhi/Barriers.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/rhi/Device.hpp"
#include "engine/rhi/FrameResources.hpp"
#include "engine/rhi/GpuProfiler.hpp"
#include "engine/ui/CanvasRenderer.hpp"
#include "engine/ui/ImGuiLayer.hpp"
#include "engine/ui/Ui.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <vector>

namespace ocean {

class ScreenshotReadback {
public:
    rhi::Buffer buffer;
    VkExtent2D extent{};
    VkFormat format = VK_FORMAT_UNDEFINED;
    std::filesystem::path path;
};

Application::Application(const ApplicationDesc& desc)
    : m_presentMode(desc.presentMode), m_fixedTimestep(desc.fixedTimestep),
      m_maxFixedSteps(desc.maxFixedStepsPerFrame) {
    m_window = std::make_unique<Window>(desc.window);
    m_device = std::make_unique<rhi::Device>(rhi::DeviceDesc{desc.window.title, desc.enableValidation}, *m_window);
    m_swapchain = std::make_unique<rhi::Swapchain>(*m_device, m_window->framebufferExtent(), m_presentMode);
    m_profiler = std::make_unique<rhi::GpuProfiler>(*m_device);

    for (FrameResources& f : m_frames) {
        VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        poolInfo.queueFamilyIndex = m_device->queueFamily();
        VK_CHECK(vkCreateCommandPool(m_device->handle(), &poolInfo, nullptr, &f.pool));

        VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        alloc.commandPool = f.pool;
        alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        alloc.commandBufferCount = 1;
        VK_CHECK(vkAllocateCommandBuffers(m_device->handle(), &alloc, &f.cmd));

        VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VK_CHECK(vkCreateFence(m_device->handle(), &fenceInfo, nullptr, &f.inFlight));
        VkSemaphoreCreateInfo semInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK_CHECK(vkCreateSemaphore(m_device->handle(), &semInfo, nullptr, &f.imageAvailable));
    }

    m_imgui = std::make_unique<ImGuiLayer>(*m_device, *m_window, *m_swapchain);
    m_fonts = std::make_unique<ui::FontAtlas>(std::array{fs::assetPath("fonts/Overlock-Black.ttf"), fs::assetPath("fonts/BerkshireSwash-Regular.ttf")});
    m_ui = std::make_unique<ui::Ui>(*m_fonts);
    m_ui->readClipboard = [] {
        const char* text = glfwGetClipboardString(nullptr);
        return std::string(text ? text : "");
    };
    m_ui->writeClipboard = [](const std::string& text) { glfwSetClipboardString(nullptr, text.c_str()); };
    m_uiRenderer = std::make_unique<ui::CanvasRenderer>(*m_device, m_swapchain->format());
    m_deletionQueue = std::make_unique<rhi::DeletionQueue>();
    m_uploadQueue = std::make_unique<rhi::UploadQueue>(*m_device);
    m_jobs = std::make_unique<JobSystem>();
}

Application::~Application() {
    if (m_device) m_device->waitIdle();
    m_jobs.reset();
    m_uploadQueue.reset();
    m_deletionQueue.reset();
    m_uiRenderer.reset();
    m_imgui.reset();
    destroyFrames();
    m_profiler.reset();
    m_swapchain.reset();
    m_device.reset();
    m_window.reset();
}

void Application::destroyFrames() {
    for (FrameResources& f : m_frames) {
        if (f.pool) vkDestroyCommandPool(m_device->handle(), f.pool, nullptr);
        if (f.inFlight) vkDestroyFence(m_device->handle(), f.inFlight, nullptr);
        if (f.imageAvailable) vkDestroySemaphore(m_device->handle(), f.imageAvailable, nullptr);
        f = {};
    }
}

void Application::setPresentMode(rhi::PresentMode mode) {
    if (mode == m_presentMode) return;
    m_presentMode = mode;
    m_swapchainDirty = true;
}

void Application::requestQuit() { glfwSetWindowShouldClose(m_window->handle(), GLFW_TRUE); }

void Application::recordScreenshotCopy(VkCommandBuffer cmd, VkImage image) {
    const VkExtent2D extent = m_swapchain->extent();
    m_screenshot = std::make_unique<ScreenshotReadback>();
    m_screenshot->buffer = rhi::Buffer(*m_device, VkDeviceSize{extent.width} * extent.height * 4, 0,
                                       rhi::MemoryUsage::GpuToCpu, "screenshot");
    m_screenshot->extent = extent;
    m_screenshot->format = m_swapchain->format();
    m_screenshot->path = *m_screenshotPath;
    m_screenshotPath.reset();

    const rhi::ImageState transferSrc{VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                                      VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
    rhi::imageBarrier(cmd, image, VK_IMAGE_ASPECT_COLOR_BIT, rhi::states::ColorAttachment, transferSrc);
    VkBufferImageCopy region{};
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageExtent = {extent.width, extent.height, 1};
    vkCmdCopyImageToBuffer(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, m_screenshot->buffer.handle(), 1,
                           &region);
    rhi::imageBarrier(cmd, image, VK_IMAGE_ASPECT_COLOR_BIT, transferSrc, rhi::states::Present);
}

void Application::saveScreenshot() {
    VK_CHECK(vkQueueWaitIdle(m_device->queue()));
    const ScreenshotReadback& shot = *m_screenshot;
    const auto* src = static_cast<const uint8_t*>(shot.buffer.mapped());
    std::vector<uint8_t> rgba(src, src + shot.buffer.size());
    const bool bgr = shot.format == VK_FORMAT_B8G8R8A8_SRGB || shot.format == VK_FORMAT_B8G8R8A8_UNORM;
    for (size_t i = 0; i < rgba.size(); i += 4) {
        if (bgr) std::swap(rgba[i], rgba[i + 2]);
        rgba[i + 3] = 255;
    }
    if (writePng(shot.path, shot.extent.width, shot.extent.height, rgba))
        log::info("Saved screenshot {}", shot.path.string());
    else
        log::error("Failed to write screenshot {}", shot.path.string());
    m_screenshot.reset();
}

void Application::beginInterface(float dt) {
    const Input& in = m_window->input();
    const VkExtent2D extent = m_swapchain->extent();
    const glm::vec2 pixels{static_cast<float>(extent.width), static_cast<float>(extent.height)};
    ui::UiInput input;
    input.scale = std::max(std::min(pixels.y / 900.0f, pixels.x / 1280.0f), 0.7f) * m_uiSize;
    input.screen = pixels / input.scale;
    input.dt = dt;
    if (!in.cursorCaptured() && !m_imgui->wantsMouse()) {
        input.mouse = in.mousePosition() * m_window->pixelsPerPoint() / input.scale;
        input.wheel = in.scrollDelta();
    }
    input.down = in.rawMouseDown(GLFW_MOUSE_BUTTON_LEFT);
    input.rightDown = in.rawMouseDown(GLFW_MOUSE_BUTTON_RIGHT);
    if (!m_imgui->wantsKeyboard()) {
        for (const Input::KeyEvent& k : in.keyEvents()) input.keys.push_back({k.key, k.mods, k.repeat});
        input.typed = in.typed();
    }
    m_fonts->beginFrame();
    m_ui->beginFrame(input);
}

void Application::recreateSwapchain() {
    m_swapchain->recreate(m_window->framebufferExtent(), m_presentMode);
    m_imgui->onSwapchainRecreated(*m_swapchain);
    onResize(m_swapchain->extent());
    m_swapchainDirty = false;
}

void Application::run() {
    // Whatever happens, the GPU must be idle before derived-class resources are
    // destroyed (they are destroyed after run() returns or throws).
    struct IdleGuard {
        rhi::Device& device;
        ~IdleGuard() { vkDeviceWaitIdle(device.handle()); }
    } idleGuard{*m_device};

    onResize(m_swapchain->extent());

    Stopwatch clock;
    double previous = clock.seconds();
    uint32_t frameIndex = 0;
    float fpsTimer = 0.0f;
    int fpsFrames = 0;

    while (!m_window->shouldClose()) {
        m_window->pollEvents();
        if (m_window->isMinimized()) {
            m_window->waitEvents();
            continue;
        }
        if (m_window->consumeResized() || m_swapchainDirty) recreateSwapchain();

        const double now = clock.seconds();
        const float dt = static_cast<float>(std::min(now - previous, 0.25));
        previous = now;
        fpsTimer += dt;
        ++fpsFrames;
        if (fpsTimer >= 0.5f) {
            m_fps = static_cast<float>(fpsFrames) / fpsTimer;
            fpsTimer = 0.0f;
            fpsFrames = 0;
        }
        Stopwatch cpuTimer;
        double cpuWaitMs = 0.0;

        m_imgui->beginFrame();
        beginInterface(dt);
        m_window->input().setBlocked(m_imgui->wantsKeyboard() || m_ui->wantsKeyboard(), m_imgui->wantsMouse() || m_ui->wantsMouse());
        onUpdate(dt);
        onUI();
        m_ui->endFrame();
        m_uiRenderer->uploadFonts(*m_fonts, *m_uploadQueue);

        FrameResources& frame = m_frames[frameIndex];
        Stopwatch waitTimer;
        VK_CHECK(vkWaitForFences(m_device->handle(), 1, &frame.inFlight, VK_TRUE, UINT64_MAX));

        uint32_t imageIndex = 0;
        const bool acquired = m_swapchain->acquire(frame.imageAvailable, imageIndex);
        cpuWaitMs = waitTimer.milliseconds();
        if (!acquired) {
            m_imgui->endFrameWithoutRendering();
            recreateSwapchain();
            continue;
        }
        VK_CHECK(vkResetFences(m_device->handle(), 1, &frame.inFlight));
        VK_CHECK(vkResetCommandPool(m_device->handle(), frame.pool, 0));

        VkCommandBuffer cmd = frame.cmd;
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VK_CHECK(vkBeginCommandBuffer(cmd, &begin));
        m_profiler->beginFrame(cmd, frameIndex);

        m_deletionQueue->beginFrame(frameIndex);
        m_uploadQueue->flush(cmd, frameIndex);

        FrameContext ctx;
        ctx.cmd = cmd;
        ctx.frameIndex = frameIndex;
        ctx.imageIndex = imageIndex;
        ctx.swapchainImage = m_swapchain->image(imageIndex);
        ctx.swapchainView = m_swapchain->view(imageIndex);
        ctx.swapchainFormat = m_swapchain->format();
        ctx.extent = m_swapchain->extent();
        ctx.time = now;
        ctx.deltaTime = dt;

        // Fixed-rate simulation steps. If the GPU can't keep up, the backlog is
        // dropped (simulation slows down) rather than growing without bound.
        onFrameStart(ctx);
        m_accumulator += static_cast<double>(dt) * static_cast<double>(m_timeScale);
        int steps = 0;
        while (m_accumulator >= m_fixedTimestep && steps < m_maxFixedSteps) {
            onFixedUpdate(ctx, static_cast<float>(m_fixedTimestep));
            m_accumulator -= m_fixedTimestep;
            ++steps;
        }
        if (steps == m_maxFixedSteps) m_accumulator = std::min(m_accumulator, m_fixedTimestep);
        m_fixedStepsLastFrame = steps;

        onRender(ctx);

        {
            rhi::GpuScope scope(*m_profiler, *m_device, cmd, "UI");
            m_uiRenderer->render(cmd, frameIndex, ctx.swapchainView, ctx.extent, m_ui->canvas);
            // Between two passes that draw to the same image
            rhi::imageBarrier(cmd, ctx.swapchainImage, VK_IMAGE_ASPECT_COLOR_BIT, rhi::states::ColorAttachment, rhi::states::ColorAttachment);
            m_imgui->render(cmd, ctx.swapchainView, ctx.extent);
        }
        if (m_screenshotPath)
            recordScreenshotCopy(cmd, ctx.swapchainImage);
        else
            rhi::imageBarrier(cmd, ctx.swapchainImage, VK_IMAGE_ASPECT_COLOR_BIT, rhi::states::ColorAttachment,
                              rhi::states::Present);
        VK_CHECK(vkEndCommandBuffer(cmd));

        VkSemaphoreSubmitInfo wait{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
        wait.semaphore = frame.imageAvailable;
        wait.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSemaphoreSubmitInfo signal{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
        signal.semaphore = m_swapchain->renderFinished(imageIndex);
        signal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkCommandBufferSubmitInfo cmdInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
        cmdInfo.commandBuffer = cmd;
        VkSubmitInfo2 submit{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
        submit.waitSemaphoreInfoCount = 1;
        submit.pWaitSemaphoreInfos = &wait;
        submit.commandBufferInfoCount = 1;
        submit.pCommandBufferInfos = &cmdInfo;
        submit.signalSemaphoreInfoCount = 1;
        submit.pSignalSemaphoreInfos = &signal;
        VK_CHECK(vkQueueSubmit2(m_device->queue(), 1, &submit, frame.inFlight));

        m_cpuFrameMs = static_cast<float>(cpuTimer.milliseconds() - cpuWaitMs);
        if (!m_swapchain->present(imageIndex)) m_swapchainDirty = true;
        if (m_screenshot) saveScreenshot();
        frameIndex = (frameIndex + 1) % rhi::kFramesInFlight;
    }
}

} // namespace ocean
