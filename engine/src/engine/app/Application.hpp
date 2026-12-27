#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/platform/Window.hpp"
#include "engine/rhi/Swapchain.hpp"
#include "engine/rhi/Vk.hpp"

#include <array>
#include <filesystem>
#include <memory>
#include <optional>

namespace ocean {

namespace rhi {
class Device;
class GpuProfiler;
} // namespace rhi
class ImGuiLayer;
namespace ui {
class CanvasRenderer;
class FontAtlas;
class Ui;
} // namespace ui
class ScreenshotReadback;
class JobSystem;
namespace rhi {
class DeletionQueue;
class UploadQueue;
} // namespace rhi

struct ApplicationDesc {
    WindowDesc window;
    bool enableValidation = false;
    rhi::PresentMode presentMode = rhi::PresentMode::Fifo;
    double fixedTimestep = 1.0 / 120.0; // simulation step, independent of frame rate
    int maxFixedStepsPerFrame = 4;      // beyond this the simulation slows down instead of spiralling
};

// Everything a system needs to record GPU work for the current frame.
struct FrameContext {
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    uint32_t frameIndex = 0; // 0..kFramesInFlight-1, for per-frame CPU-written resources
    uint32_t imageIndex = 0;
    VkImage swapchainImage = VK_NULL_HANDLE;
    VkImageView swapchainView = VK_NULL_HANDLE;
    VkFormat swapchainFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D extent{};
    double time = 0.0;
    float deltaTime = 0.0f;
};

// Owns the platform + GPU core and drives the frame loop:
//   poll input -> onUpdate(dt) -> onUI() -> wait frame fence -> acquire
//   -> upload queue flush -> onFrameStart() -> onFixedUpdate(step) x N
//   -> onRender() -> UI overlay -> submit -> present
// Fixed updates record into the frame's command buffer, so GPU simulation
// runs at a fixed rate regardless of the display refresh rate.
class Application : NonMovable {
public:
    explicit Application(const ApplicationDesc& desc);
    virtual ~Application();

    void run();

protected:
    virtual void onUpdate(float /*dt*/) {}
    virtual void onUI() {}
    // First GPU work of the frame (after pending uploads). GPU resources used by
    // earlier frames of this slot are free to be modified or released here.
    virtual void onFrameStart(const FrameContext& /*frame*/) {}
    virtual void onFixedUpdate(const FrameContext& /*frame*/, float /*dt*/) {}
    // Must render into frame.swapchainImage and leave it in COLOR_ATTACHMENT_OPTIMAL.
    virtual void onRender(const FrameContext& frame) = 0;
    virtual void onResize(VkExtent2D /*extent*/) {}

    Window& window() { return *m_window; }
    Input& input() { return m_window->input(); }
    rhi::Device& device() { return *m_device; }
    rhi::Swapchain& swapchain() { return *m_swapchain; }
    rhi::GpuProfiler& profiler() { return *m_profiler; }
    rhi::DeletionQueue& deletionQueue() { return *m_deletionQueue; }
    rhi::UploadQueue& uploadQueue() { return *m_uploadQueue; }
    JobSystem& jobs() { return *m_jobs; }
    ui::Ui& ui() { return *m_ui; } // the game's own interface, for onUpdate() and onUI(). ImGui is for tools, and lies on top.
    float& uiSize() { return m_uiSize; } // 1 = 900 units from top to bottom

    // Saves the next presented frame (including UI) as a PNG.
    void requestScreenshot(std::filesystem::path path) { m_screenshotPath = std::move(path); }
    void requestQuit();

    void setPresentMode(rhi::PresentMode mode);
    rhi::PresentMode presentMode() const { return m_presentMode; }
    float fps() const { return m_fps; }
    float cpuFrameMs() const { return m_cpuFrameMs; }
    int fixedStepsLastFrame() const { return m_fixedStepsLastFrame; }
    double fixedTimestep() const { return m_fixedTimestep; }
    void setTimeScale(float s) { m_timeScale = s; }
    float timeScale() const { return m_timeScale; }

private:
    struct FrameResources {
        VkCommandPool pool = VK_NULL_HANDLE;
        VkCommandBuffer cmd = VK_NULL_HANDLE;
        VkFence inFlight = VK_NULL_HANDLE;
        VkSemaphore imageAvailable = VK_NULL_HANDLE;
    };

    void beginInterface(float dt);
    void recreateSwapchain();
    void destroyFrames();
    void recordScreenshotCopy(VkCommandBuffer cmd, VkImage image);
    void saveScreenshot();

    std::unique_ptr<Window> m_window;
    std::unique_ptr<rhi::Device> m_device;
    std::unique_ptr<rhi::Swapchain> m_swapchain;
    std::unique_ptr<rhi::GpuProfiler> m_profiler;
    std::unique_ptr<ImGuiLayer> m_imgui;
    std::unique_ptr<ui::FontAtlas> m_fonts;
    std::unique_ptr<ui::Ui> m_ui;
    std::unique_ptr<ui::CanvasRenderer> m_uiRenderer;
    float m_uiSize = 1.0f;
    std::unique_ptr<rhi::DeletionQueue> m_deletionQueue;
    std::unique_ptr<rhi::UploadQueue> m_uploadQueue;
    std::unique_ptr<JobSystem> m_jobs;
    std::array<FrameResources, rhi::kFramesInFlight> m_frames{};
    std::optional<std::filesystem::path> m_screenshotPath;
    std::unique_ptr<ScreenshotReadback> m_screenshot;

    rhi::PresentMode m_presentMode;
    bool m_swapchainDirty = false;
    double m_fixedTimestep;
    int m_maxFixedSteps;
    double m_accumulator = 0.0;
    float m_timeScale = 1.0f;
    float m_fps = 0.0f;
    float m_cpuFrameMs = 0.0f;
    int m_fixedStepsLastFrame = 0;
};

} // namespace ocean
