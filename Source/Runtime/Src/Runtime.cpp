#include <MJQ/Core/Memory.h>
#include <MJQ/RHI/Resources.h>
#include <MJQ/RHI/SwapChain.h>
#include <MJQ/Runtime/Application.h>
#include <MJQ/Runtime/RuntimeError.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <new>
#include <utility>

#include "RuntimeInternal.h"

namespace MJQ::Runtime
{
using MJQ::Core::operator|;

namespace
{
std::atomic_flag g_isRunning = ATOMIC_FLAG_INIT;

class RunGuard final
{
public:
    RunGuard() noexcept : m_acquired(!g_isRunning.test_and_set(std::memory_order_acquire)) {}
    ~RunGuard() noexcept
    {
        if (m_acquired)
        {
            g_isRunning.clear(std::memory_order_release);
        }
    }

    RunGuard(const RunGuard&) = delete;
    RunGuard& operator=(const RunGuard&) = delete;
    RunGuard(RunGuard&&) = delete;
    RunGuard& operator=(RunGuard&&) = delete;

    [[nodiscard]] bool Acquired() const noexcept
    {
        return m_acquired;
    }

private:
    bool m_acquired = false;
};

[[nodiscard]] bool IsValidToneMapMode(Renderer::ToneMapMode mode) noexcept
{
    return mode == Renderer::ToneMapMode::Disabled || mode == Renderer::ToneMapMode::Reinhard ||
           mode == Renderer::ToneMapMode::AcesApprox;
}

void RecordSubsystemStats(Debug::DebugContext& debug, const Resource::ResourceManager& resourceManager,
                          const Scene::SceneWorld& scene, const Renderer::RenderSystem& renderer,
                          const RuntimeStats& runtimeStats) noexcept
{
    const Resource::ResourceStats resStats = resourceManager.GetStats();
    const Scene::SceneStats sceneStats = scene.GetStats();
    const Renderer::RendererStats renStats = renderer.GetStats();

    debug.RecordGauge("Resource", "LoadedCount", static_cast<double>(resStats.loadedCount));
    debug.RecordGauge("Resource", "TotalCpuBytes", static_cast<double>(resStats.totalCpuBytes));
    debug.RecordGauge("Scene", "AliveEntities", static_cast<double>(sceneStats.aliveEntityCount));
    debug.RecordCounter("Scene", "UpdatedTransforms", static_cast<std::int64_t>(sceneStats.lastUpdatedTransformCount));
    debug.RecordCounter("Renderer", "DrawCalls", static_cast<std::int64_t>(renStats.drawCallCount));
    debug.RecordCounter("Renderer", "Triangles", static_cast<std::int64_t>(renStats.triangleCount));
    debug.RecordCounter("Renderer", "SkippedDraws", static_cast<std::int64_t>(renStats.skippedDrawItemCount));
    debug.RecordCounter("Runtime", "ExtractedDraws", static_cast<std::int64_t>(runtimeStats.extractedDrawItemCount));
    debug.RecordCounter("Runtime", "ClippedDraws", static_cast<std::int64_t>(runtimeStats.clippedDrawItemCount));
    debug.RecordCounter("Runtime", "ClippedLights", static_cast<std::int64_t>(runtimeStats.clippedLightCount));
}
} // namespace

std::uint64_t PlatformClockThunk(void* /*userData*/) noexcept
{
    return Platform::Clock::GetMonotonicNanoseconds();
}

Core::Result<void> ValidateEngineConfig(const EngineConfig& config) noexcept
{
    if (!std::isfinite(config.maxDeltaSeconds) || config.maxDeltaSeconds <= 0.0)
    {
        return MakeRuntimeError(RuntimeError::InvalidConfig, "maxDeltaSeconds must be finite and greater than 0");
    }
    if (!std::isfinite(config.exposure) || config.exposure <= 0.0F)
    {
        return MakeRuntimeError(RuntimeError::InvalidConfig, "exposure must be finite and greater than 0");
    }
    if (!IsValidToneMapMode(config.toneMapMode))
    {
        return MakeRuntimeError(RuntimeError::InvalidConfig, "toneMapMode must be a valid enum value");
    }
    if (config.window.width == 0U || config.window.height == 0U)
    {
        return MakeRuntimeError(RuntimeError::InvalidConfig, "window width and height must be greater than 0");
    }
    if (!config.headless && config.platformBackend == Platform::PlatformBackend::Null)
    {
        return MakeRuntimeError(RuntimeError::InvalidConfig, "Null platform backend requires headless mode");
    }
    if (config.resource.assetRoot != nullptr && config.resource.assetRoot[0] == '\0')
    {
        return MakeRuntimeError(RuntimeError::InvalidConfig, "resource.assetRoot must not be an empty string");
    }
    if (config.renderer.shaderPathPrefix == nullptr || config.renderer.shaderPathPrefix[0] == '\0')
    {
        return MakeRuntimeError(RuntimeError::InvalidConfig, "renderer.shaderPathPrefix must not be null or empty");
    }
    return Core::Result<void>::Ok();
}

void EngineContext::Impl::Shutdown(bool logDebugSummaryOnExit) noexcept
{
    // Wait for GPU idle before releasing renderer GPU caches and device resources.
    device.WaitIdle();

    renderer.Shutdown();
    scene.Shutdown();

    if (resourceManager.IsInitialized())
    {
        resourceManager.FlushRetired();
        // 1.0 has no background worker threads; ResourceManager::Shutdown is the reserved join point.
        resourceManager.Shutdown();
    }

    if (swapChain.IsValid())
    {
        device.DestroySwapChain(swapChain);
        swapChain = RHI::SwapChainHandle::Invalid();
    }
    if (offscreenColorTexture.IsValid())
    {
        device.DestroyTexture(offscreenColorTexture);
        offscreenColorTexture = RHI::TextureHandle::Invalid();
    }
    if (offscreenDepthTexture.IsValid())
    {
        device.DestroyTexture(offscreenDepthTexture);
        offscreenDepthTexture = RHI::TextureHandle::Invalid();
    }
    device = RHI::Device{};

    window = Platform::Window{};
    platform = Platform::PlatformSystem{};

    if (logDebugSummaryOnExit && debug.IsValid())
    {
        debug.LogSummary(Core::LogLevel::Info, "Runtime");
    }
    debug = Debug::DebugContext{};

    if (consoleSinkAttached)
    {
        logger.RemoveSink(&consoleSink);
        consoleSinkAttached = false;
    }

    extractor.Release();
}

Core::Result<int> Run(const EngineConfig& config, Application& application) noexcept
{
    RunGuard runGuard;
    if (!runGuard.Acquired())
    {
        return MakeRuntimeError(RuntimeError::AlreadyRunning);
    }

    const Core::Result<void> validation = ValidateEngineConfig(config);
    if (validation.HasError())
    {
        return validation.GetError();
    }

    Core::SystemAllocator defaultAllocator;
    Core::Allocator* allocator = config.allocator != nullptr ? config.allocator : &defaultAllocator;
    void* implMemory = allocator->Allocate(sizeof(EngineContext::Impl), alignof(EngineContext::Impl));
    if (implMemory == nullptr)
    {
        return MakeRuntimeError(RuntimeError::OutOfMemory);
    }

    EngineContext::Impl* impl = ::new (implMemory) EngineContext::Impl();
    impl->allocator = allocator;
    impl->headless = config.headless;

    auto cleanupAndDestroy = [&](bool logSummary) noexcept
    {
        impl->Shutdown(logSummary);
        impl->~Impl();
        allocator->Deallocate(impl, sizeof(EngineContext::Impl), alignof(EngineContext::Impl));
    };

    // 1. Core (Logger + optional console sink)
    impl->logger.SetLevel(config.logLevel);
    if (config.enableConsoleLog)
    {
        if (impl->logger.AddSink(&impl->consoleSink))
        {
            impl->consoleSinkAttached = true;
        }
    }

    // 2. Debug
    Debug::DebugConfig debugConfig = config.debug;
    debugConfig.allocator = allocator;
    debugConfig.logger = &impl->logger;
    debugConfig.clockFn = &PlatformClockThunk;
    debugConfig.clockUserData = nullptr;
    debugConfig.maxDeltaSeconds = config.maxDeltaSeconds;

    auto debugResult = Debug::DebugContext::Create(debugConfig);
    if (debugResult.HasError())
    {
        const Core::Error err = debugResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }
    impl->debug = std::move(debugResult.Value());

    // 3. Platform (PlatformSystem + Window)
    Platform::PlatformConfig platformConfig{};
    platformConfig.backend = config.headless ? Platform::PlatformBackend::Null : config.platformBackend;
    platformConfig.logger = &impl->logger;
    platformConfig.allocator = allocator;

    auto platformResult = Platform::PlatformSystem::Create(platformConfig);
    if (platformResult.HasError())
    {
        const Core::Error err = platformResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }
    impl->platform = std::move(platformResult.Value());

    Platform::WindowDesc windowDesc = config.window;
    if (config.headless)
    {
        windowDesc.visible = false;
    }

    auto windowResult = Platform::Window::Create(impl->platform, windowDesc);
    if (windowResult.HasError())
    {
        const Core::Error err = windowResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }
    impl->window = std::move(windowResult.Value());

    if (!config.headless && !impl->window.GetNativeHandle().IsValid())
    {
        cleanupAndDestroy(false);
        return MakeRuntimeError(RuntimeError::InvalidConfig, "Window did not provide a valid native handle");
    }

    // 4. RHI (Device + SwapChain or headless offscreen textures)
    RHI::DeviceDesc deviceDesc{};
    deviceDesc.backend = RHI::BackendType::OpenGL;
    deviceDesc.openGLVersion = config.openGLVersion;
    deviceDesc.headless = config.headless;
    deviceDesc.enableValidation = config.enableValidation;
    deviceDesc.logger = &impl->logger;
    deviceDesc.allocator = allocator;

    auto deviceResult = RHI::Device::Create(deviceDesc);
    if (deviceResult.HasError())
    {
        const Core::Error err = deviceResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }
    impl->device = std::move(deviceResult.Value());

    if (config.headless)
    {
        impl->framebufferSize = Core::Math::UInt2{config.window.width, config.window.height};

        RHI::TextureDesc colorDesc{};
        colorDesc.width = config.window.width;
        colorDesc.height = config.window.height;
        colorDesc.mipLevels = 1U;
        colorDesc.dimension = RHI::TextureDimension::Tex2D;
        colorDesc.format = RHI::Format::RGBA8Unorm;
        colorDesc.usage = RHI::TextureUsage::RenderAttachment | RHI::TextureUsage::CopySrc | RHI::TextureUsage::Sampled;

        auto colorResult = impl->device.CreateTexture(colorDesc);
        if (colorResult.HasError())
        {
            cleanupAndDestroy(false);
            return MakeRuntimeError(RuntimeError::OffscreenTargetFailed, "Failed to create headless color texture");
        }
        impl->offscreenColorTexture = colorResult.Value();

        RHI::TextureDesc depthDesc{};
        depthDesc.width = config.window.width;
        depthDesc.height = config.window.height;
        depthDesc.mipLevels = 1U;
        depthDesc.dimension = RHI::TextureDimension::Tex2D;
        depthDesc.format = RHI::Format::Depth24PlusStencil8;
        depthDesc.usage = RHI::TextureUsage::RenderAttachment;

        auto depthResult = impl->device.CreateTexture(depthDesc);
        if (depthResult.HasError())
        {
            cleanupAndDestroy(false);
            return MakeRuntimeError(RuntimeError::OffscreenTargetFailed, "Failed to create headless depth texture");
        }
        impl->offscreenDepthTexture = depthResult.Value();
    }
    else
    {
        impl->framebufferSize = impl->window.GetFramebufferSize();

        RHI::SwapChainDesc swapChainDesc{};
        swapChainDesc.window = impl->window.GetNativeHandle();
        swapChainDesc.width = impl->framebufferSize.x;
        swapChainDesc.height = impl->framebufferSize.y;
        swapChainDesc.colorFormat = RHI::Format::RGBA8Unorm;
        swapChainDesc.depthStencilFormat = RHI::Format::Depth24PlusStencil8;
        swapChainDesc.vsync = config.vsync;

        auto swapChainResult = impl->device.CreateSwapChain(swapChainDesc);
        if (swapChainResult.HasError())
        {
            const Core::Error err = swapChainResult.GetError();
            cleanupAndDestroy(false);
            return err;
        }
        impl->swapChain = swapChainResult.Value();
    }

    // 5. Resource
    Resource::ResourceConfig resourceConfig = config.resource;
    resourceConfig.allocator = allocator;
    resourceConfig.logger = &impl->logger;
    if (resourceConfig.assetRoot == nullptr)
    {
        resourceConfig.assetRoot = ".";
    }

    auto resourceResult = Resource::ResourceManager::Create(resourceConfig);
    if (resourceResult.HasError())
    {
        const Core::Error err = resourceResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }
    impl->resourceManager = std::move(resourceResult.Value());

    // 6. Scene
    Scene::SceneConfig sceneConfig = config.scene;
    sceneConfig.allocator = allocator;
    sceneConfig.logger = &impl->logger;
    sceneConfig.debugContext = &impl->debug;

    auto sceneResult = Scene::SceneWorld::Create(sceneConfig);
    if (sceneResult.HasError())
    {
        const Core::Error err = sceneResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }
    impl->scene = std::move(sceneResult.Value());

    // 7. Renderer + preallocated SceneFrameExtractor
    Renderer::RendererConfig rendererConfig = config.renderer;
    rendererConfig.device = &impl->device;
    rendererConfig.resourceManager = &impl->resourceManager;
    rendererConfig.debugContext = &impl->debug;
    rendererConfig.logger = &impl->logger;
    rendererConfig.allocator = allocator;

    auto rendererResult = Renderer::RenderSystem::Create(rendererConfig);
    if (rendererResult.HasError())
    {
        const Core::Error err = rendererResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }
    impl->renderer = std::move(rendererResult.Value());

    auto extractorResult = impl->extractor.Initialize(allocator, sceneConfig.maxModelCount);
    if (extractorResult.HasError())
    {
        const Core::Error err = extractorResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }

    // 8. Reset frame timer and invoke application.OnInitialize
    impl->frameTimer.SetMaxDeltaSeconds(config.maxDeltaSeconds);
    impl->frameTimer.Reset();

    EngineContext context(impl);
    const Core::Result<void> initResult = application.OnInitialize(context);
    if (initResult.HasError())
    {
        const Core::Error err = initResult.GetError();
        cleanupAndDestroy(false);
        return err;
    }

    // 5-stage main loop
    Core::Result<int> runResult(0);
    bool loopHasError = false;
    Core::Error loopError{};

    while (true)
    {
        // Stage 1: Platform events, timing, and resize synchronization
        impl->platform.PollEvents();
        const float deltaSeconds = impl->frameTimer.Tick();
        impl->debug.BeginFrame(static_cast<double>(deltaSeconds));

        bool isMinimized = false;
        if (!impl->headless)
        {
            Core::Math::UInt2 resizedSize{};
            if (impl->window.ConsumeFramebufferResize(resizedSize))
            {
                if (resizedSize.x == 0U || resizedSize.y == 0U)
                {
                    resizedSize = Core::Math::UInt2{0U, 0U};
                }
                const Core::Result<void> resizeResult =
                    impl->device.ResizeSwapChain(impl->swapChain, resizedSize.x, resizedSize.y);
                if (resizeResult.HasError())
                {
                    loopHasError = true;
                    loopError = resizeResult.GetError();
                    MJQ_LOG_CRITICAL(&impl->logger, "Runtime", "ResizeSwapChain failed: {}", loopError.GetMessage());
                }
            }
            impl->framebufferSize = impl->window.GetFramebufferSize();
            isMinimized = impl->window.IsMinimized() || impl->framebufferSize.x == 0U || impl->framebufferSize.y == 0U;
        }

        impl->stats.deltaSeconds = deltaSeconds;
        impl->stats.elapsedSeconds = impl->frameTimer.GetElapsedSeconds();
        impl->stats.framebufferWidth = impl->framebufferSize.x;
        impl->stats.framebufferHeight = impl->framebufferSize.y;
        impl->stats.isMinimized = isMinimized;

        // Stage 2: Application logic update (RequestExit / ShouldClose only latch; finish stages 3-5)
        impl->debug.BeginScope("Runtime.Update");
        application.OnUpdate(context, deltaSeconds);
        impl->debug.EndScope();

        // Stage 3: Transform update and Scene -> RenderSceneView extraction
        impl->debug.BeginScope("Runtime.Extract");
        impl->scene.UpdateTransforms();
        if (config.submitSceneDebugDraw)
        {
            impl->scene.SubmitDebugDraw(config.sceneDebugDraw, &impl->resourceManager);
        }

        Renderer::RenderTargetDesc target{};
        if (impl->headless)
        {
            target.swapChain = RHI::SwapChainHandle::Invalid();
            target.colorTexture = impl->offscreenColorTexture;
            target.depthStencilTexture = impl->offscreenDepthTexture;
            target.width = impl->framebufferSize.x;
            target.height = impl->framebufferSize.y;
        }
        else
        {
            target.swapChain = impl->swapChain;
            target.colorTexture = RHI::TextureHandle::Invalid();
            target.depthStencilTexture = RHI::TextureHandle::Invalid();
            if (isMinimized)
            {
                target.width = 0U;
                target.height = 0U;
            }
            else
            {
                target.width = impl->framebufferSize.x;
                target.height = impl->framebufferSize.y;
            }
        }
        target.colorFormat = RHI::Format::RGBA8Unorm;
        target.depthStencilFormat = RHI::Format::Depth24PlusStencil8;

        Renderer::RenderSceneView sceneView{};
        impl->extractor.Extract(impl->scene, impl->debug, target, config.exposure, config.toneMapMode, &impl->logger,
                                sceneView, impl->stats);
        impl->debug.EndScope();

        // Stage 4: Render frame (always invoked, even when minimized, so DrainEvents runs before early return)
        impl->debug.BeginScope("Runtime.Render");
        const Core::Result<void> renderResult = impl->renderer.RenderFrame(sceneView);
        // Always flush retired resources after RenderFrame has been called, whether it succeeded or failed.
        impl->resourceManager.FlushRetired();
        if (renderResult.HasError() && !loopHasError)
        {
            loopHasError = true;
            loopError = renderResult.GetError();
            MJQ_LOG_CRITICAL(&impl->logger, "Runtime", "RenderFrame failed: {}", loopError.GetMessage());
        }
        impl->debug.EndScope();

        // Stage 5: Present and record subsystem statistics
        if (!impl->headless && !isMinimized && !loopHasError)
        {
            const Core::Result<void> presentResult = impl->device.Present(impl->swapChain);
            if (presentResult.HasError())
            {
                loopHasError = true;
                loopError = presentResult.GetError();
                MJQ_LOG_CRITICAL(&impl->logger, "Runtime", "Present failed: {}", loopError.GetMessage());
            }
        }

        RecordSubsystemStats(impl->debug, impl->resourceManager, impl->scene, impl->renderer, impl->stats);
        impl->debug.EndFrame();

        ++impl->stats.frameCount;

        if (loopHasError)
        {
            runResult = loopError;
            break;
        }
        if (impl->exitRequested || impl->window.ShouldClose())
        {
            runResult = Core::Result<int>(impl->exitCode);
            break;
        }
        if (config.maxFrames > 0U && impl->stats.frameCount >= static_cast<std::uint64_t>(config.maxFrames))
        {
            runResult = Core::Result<int>(impl->exitCode);
            break;
        }
    }

    // Normal teardown: OnShutdown -> WaitIdle -> reverse module teardown
    application.OnShutdown(context);
    cleanupAndDestroy(config.logDebugSummaryOnExit);
    return runResult;
}
} // namespace MJQ::Runtime
