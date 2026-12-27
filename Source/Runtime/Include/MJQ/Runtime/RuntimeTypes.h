#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Debug/DebugTypes.h>
#include <MJQ/Platform/PlatformSystem.h>
#include <MJQ/Platform/Window.h>
#include <MJQ/RHI/RhiTypes.h>
#include <MJQ/Renderer/RendererTypes.h>
#include <MJQ/Resource/ResourceTypes.h>
#include <MJQ/Scene/SceneTypes.h>

#include <cstdint>

namespace MJQ::Runtime
{
/**
 * @brief Configuration passed to Runtime::Run to initialize and drive all engine subsystems.
 *
 * Borrowed pointers inside nested subsystem configs (logger, allocator, debugContext, device, resourceManager),
 * debug.clockFn/clockUserData, and debug.maxDeltaSeconds are overwritten by Runtime during assembly.
 * Startup PipelineType is carried by renderer.pipeline (default PipelineType::Forward).
 * When resource.assetRoot is nullptr, Runtime defaults it to ".". An explicit empty string "" fails with InvalidConfig.
 */
struct EngineConfig
{
    // Core / Logging / Memory
    Core::Allocator* allocator = nullptr;
    Core::LogLevel logLevel = Core::LogLevel::Info;
    bool enableConsoleLog = true;

    // Window / Loop
    Platform::WindowDesc window{};
    Platform::PlatformBackend platformBackend = Platform::PlatformBackend::Auto;
    bool headless = false;
    bool vsync = true;
    std::uint32_t maxFrames = 0U;
    double maxDeltaSeconds = 0.25;

    // RHI
    RHI::OpenGLVersion openGLVersion = RHI::OpenGLVersion::GL43;
    bool enableValidation = false;

    // Environment / Post defaults used during Scene -> RenderSceneView extraction
    float exposure = 1.0F;
    Renderer::ToneMapMode toneMapMode = Renderer::ToneMapMode::AcesApprox;

    // Subsystem configs
    Debug::DebugConfig debug{};
    Resource::ResourceConfig resource{};
    Scene::SceneConfig scene{};
    Renderer::RendererConfig renderer{};

    // Frame extraction / Debug draw
    bool submitSceneDebugDraw = false;
    Scene::SceneDebugDrawOptions sceneDebugDraw{};
    bool logDebugSummaryOnExit = false;
};

/**
 * @brief Read-only per-frame runtime telemetry snapshot.
 */
struct RuntimeStats
{
    std::uint64_t frameCount = 0U;
    float deltaSeconds = 0.0F;
    double elapsedSeconds = 0.0;
    std::uint32_t framebufferWidth = 0U;
    std::uint32_t framebufferHeight = 0U;
    std::uint32_t extractedDrawItemCount = 0U;
    std::uint32_t extractedDirectionalLightCount = 0U;
    std::uint32_t extractedPunctualLightCount = 0U;
    std::uint32_t clippedDrawItemCount = 0U;
    std::uint32_t clippedLightCount = 0U;
    bool usedFallbackCamera = false;
    bool isMinimized = false;
    int exitCode = 0;
};
} // namespace MJQ::Runtime
