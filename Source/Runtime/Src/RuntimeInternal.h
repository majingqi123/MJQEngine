#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Core/Result.h>
#include <MJQ/Debug/DebugContext.h>
#include <MJQ/Platform/PlatformSystem.h>
#include <MJQ/Platform/Time.h>
#include <MJQ/Platform/Window.h>
#include <MJQ/RHI/Device.h>
#include <MJQ/RHI/RhiHandles.h>
#include <MJQ/Renderer/RenderSceneView.h>
#include <MJQ/Renderer/RenderSystem.h>
#include <MJQ/Resource/ResourceManager.h>
#include <MJQ/Runtime/EngineContext.h>
#include <MJQ/Runtime/RuntimeTypes.h>
#include <MJQ/Scene/SceneWorld.h>

#include <cstdint>

namespace MJQ::Runtime
{
/**
 * @brief Stateless adapter matching Debug::DebugClockFn signature to Platform::Clock::GetMonotonicNanoseconds.
 */
std::uint64_t PlatformClockThunk(void* userData) noexcept;

/**
 * @brief Validates EngineConfig invariants owned by the Runtime layer.
 */
Core::Result<void> ValidateEngineConfig(const EngineConfig& config) noexcept;

/**
 * @brief Preallocated Scene -> RenderSceneView frame snapshot extractor.
 */
class SceneFrameExtractor final
{
public:
    SceneFrameExtractor() noexcept = default;
    ~SceneFrameExtractor() noexcept;

    SceneFrameExtractor(const SceneFrameExtractor&) = delete;
    SceneFrameExtractor& operator=(const SceneFrameExtractor&) = delete;
    SceneFrameExtractor(SceneFrameExtractor&&) = delete;
    SceneFrameExtractor& operator=(SceneFrameExtractor&&) = delete;

    [[nodiscard]] Core::Result<void> Initialize(Core::Allocator* allocator, std::uint32_t maxDrawItems) noexcept;
    void Release() noexcept;

    void Extract(const Scene::SceneWorld& scene, Debug::DebugContext& debug, const Renderer::RenderTargetDesc& target,
                 float exposure, Renderer::ToneMapMode toneMapMode, Core::Logger* logger,
                 Renderer::RenderSceneView& outView, RuntimeStats& inOutStats) noexcept;

    [[nodiscard]] std::uint32_t GetDrawItemCapacity() const noexcept
    {
        return m_drawItemCapacity;
    }

private:
    Core::Allocator* m_allocator = nullptr;
    Renderer::RenderDrawItem* m_drawItems = nullptr;
    Renderer::RenderDirectionalLight* m_directionalLights = nullptr;
    Renderer::RenderPunctualLight* m_punctualLights = nullptr;
    std::uint32_t m_drawItemCapacity = 0U;
    bool m_warnedNoMainCamera = false;
};

struct EngineContext::Impl final
{
    Core::Allocator* allocator = nullptr;
    Core::Logger logger{};
    Core::ConsoleLogSink consoleSink{};
    bool consoleSinkAttached = false;

    Debug::DebugContext debug{};
    Platform::PlatformSystem platform{};
    Platform::Window window{};
    Platform::FrameTimer frameTimer{};
    RHI::Device device{};
    RHI::SwapChainHandle swapChain = RHI::SwapChainHandle::Invalid();
    RHI::TextureHandle offscreenColorTexture = RHI::TextureHandle::Invalid();
    RHI::TextureHandle offscreenDepthTexture = RHI::TextureHandle::Invalid();
    Resource::ResourceManager resourceManager{};
    Scene::SceneWorld scene{};
    Renderer::RenderSystem renderer{};
    SceneFrameExtractor extractor{};

    RuntimeStats stats{};
    Core::Math::UInt2 framebufferSize{};
    bool headless = false;
    bool exitRequested = false;
    int exitCode = 0;

    void Shutdown(bool logDebugSummaryOnExit) noexcept;
};
} // namespace MJQ::Runtime
