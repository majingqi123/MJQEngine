#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Core/Result.h>
#include <MJQ/Debug/DebugContext.h>
#include <MJQ/EngineExport.h>
#include <MJQ/Platform/InputState.h>
#include <MJQ/Platform/PlatformSystem.h>
#include <MJQ/Platform/Window.h>
#include <MJQ/RHI/Device.h>
#include <MJQ/RHI/RhiHandles.h>
#include <MJQ/Renderer/RenderSystem.h>
#include <MJQ/Resource/ResourceManager.h>
#include <MJQ/Runtime/RuntimeTypes.h>
#include <MJQ/Scene/SceneWorld.h>

#include <cstdint>

namespace MJQ::Runtime
{
class Application;

/**
 * @brief Opaque explicit runtime context owned by Runtime::Run for the duration of an application run.
 *
 * All returned references and handles remain valid only while the owning Runtime::Run callbacks are executing.
 *
 * @note Thread safety: Main thread only.
 */
class MJQ_ENGINE_API EngineContext final
{
public:
    EngineContext(const EngineContext&) = delete;
    EngineContext& operator=(const EngineContext&) = delete;
    EngineContext(EngineContext&&) = delete;
    EngineContext& operator=(EngineContext&&) = delete;

    /**
     * @brief Returns mutable access to the engine Logger.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Core::Logger& GetLogger() noexcept;

    /**
     * @brief Returns immutable access to the engine Logger.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Core::Logger& GetLogger() const noexcept;

    /**
     * @brief Returns mutable access to the engine DebugContext.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Debug::DebugContext& GetDebugContext() noexcept;

    /**
     * @brief Returns immutable access to the engine DebugContext.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Debug::DebugContext& GetDebugContext() const noexcept;

    /**
     * @brief Returns mutable access to the engine PlatformSystem.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Platform::PlatformSystem& GetPlatformSystem() noexcept;

    /**
     * @brief Returns immutable access to the engine PlatformSystem.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Platform::PlatformSystem& GetPlatformSystem() const noexcept;

    /**
     * @brief Returns mutable access to the primary platform Window.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Platform::Window& GetWindow() noexcept;

    /**
     * @brief Returns immutable access to the primary platform Window.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Platform::Window& GetWindow() const noexcept;

    /**
     * @brief Returns mutable access to the primary window InputState.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Platform::InputState& GetInput() noexcept;

    /**
     * @brief Returns immutable access to the primary window InputState.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Platform::InputState& GetInput() const noexcept;

    /**
     * @brief Returns mutable access to the RHI Device.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] RHI::Device& GetDevice() noexcept;

    /**
     * @brief Returns immutable access to the RHI Device.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const RHI::Device& GetDevice() const noexcept;

    /**
     * @brief Returns the active swap chain handle in window mode, or Invalid() in headless mode.
     * @return SwapChainHandle valid only for the lifetime of the owning Runtime::Run call.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] RHI::SwapChainHandle GetSwapChain() const noexcept;

    /**
     * @brief Returns the internal offscreen color texture handle in headless mode, or Invalid() in window mode.
     * @return TextureHandle valid only for the lifetime of the owning Runtime::Run call.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] RHI::TextureHandle GetOffscreenColorTexture() const noexcept;

    /**
     * @brief Returns mutable access to the engine ResourceManager.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Resource::ResourceManager& GetResourceManager() noexcept;

    /**
     * @brief Returns immutable access to the engine ResourceManager.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Resource::ResourceManager& GetResourceManager() const noexcept;

    /**
     * @brief Returns mutable access to the engine SceneWorld.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Scene::SceneWorld& GetScene() noexcept;

    /**
     * @brief Returns immutable access to the engine SceneWorld.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Scene::SceneWorld& GetScene() const noexcept;

    /**
     * @brief Returns mutable access to the engine RenderSystem.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Renderer::RenderSystem& GetRenderer() noexcept;

    /**
     * @brief Returns immutable access to the engine RenderSystem.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Renderer::RenderSystem& GetRenderer() const noexcept;

    /**
     * @brief Returns a snapshot of the latest runtime frame statistics.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] RuntimeStats GetStats() const noexcept;

    /**
     * @brief Returns the current 0-based frame index (incremented at the end of each frame).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::uint64_t GetFrameIndex() const noexcept;

    /**
     * @brief Returns accumulated clamped elapsed time in seconds.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] double GetElapsedSeconds() const noexcept;

    /**
     * @brief Returns the latest clamped frame delta time in seconds.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] float GetDeltaSeconds() const noexcept;

    /**
     * @brief Returns the current render target framebuffer dimensions in pixels.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] Core::Math::UInt2 GetFramebufferSize() const noexcept;

    /**
     * @brief Returns whether the runtime was started in headless offscreen mode.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsHeadless() const noexcept;

    /**
     * @brief Requests graceful exit at the end of the current frame.
     * @param exitCode Process/run exit code returned by Runtime::Run upon graceful shutdown.
     * @note Errors: Never fails; noexcept.
     */
    void RequestExit(int exitCode = 0) noexcept;

    /**
     * @brief Reports whether an exit has been requested by the application.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsExitRequested() const noexcept;

    /**
     * @brief Returns the exit code recorded by RequestExit (defaults to 0).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] int GetExitCode() const noexcept;

private:
    struct Impl;

    explicit EngineContext(Impl* impl) noexcept : m_impl(impl) {}
    ~EngineContext() noexcept = default;

    Impl* m_impl = nullptr;

    friend MJQ_ENGINE_API Core::Result<int> Run(const EngineConfig& config, Application& application) noexcept;
};
} // namespace MJQ::Runtime
