#include <MJQ/Runtime/EngineContext.h>

#include "RuntimeInternal.h"

namespace MJQ::Runtime
{
Core::Logger& EngineContext::GetLogger() noexcept
{
    return m_impl->logger;
}

const Core::Logger& EngineContext::GetLogger() const noexcept
{
    return m_impl->logger;
}

Debug::DebugContext& EngineContext::GetDebugContext() noexcept
{
    return m_impl->debug;
}

const Debug::DebugContext& EngineContext::GetDebugContext() const noexcept
{
    return m_impl->debug;
}

Platform::PlatformSystem& EngineContext::GetPlatformSystem() noexcept
{
    return m_impl->platform;
}

const Platform::PlatformSystem& EngineContext::GetPlatformSystem() const noexcept
{
    return m_impl->platform;
}

Platform::Window& EngineContext::GetWindow() noexcept
{
    return m_impl->window;
}

const Platform::Window& EngineContext::GetWindow() const noexcept
{
    return m_impl->window;
}

Platform::InputState& EngineContext::GetInput() noexcept
{
    return m_impl->window.GetInput();
}

const Platform::InputState& EngineContext::GetInput() const noexcept
{
    return m_impl->window.GetInput();
}

RHI::Device& EngineContext::GetDevice() noexcept
{
    return m_impl->device;
}

const RHI::Device& EngineContext::GetDevice() const noexcept
{
    return m_impl->device;
}

RHI::SwapChainHandle EngineContext::GetSwapChain() const noexcept
{
    return m_impl != nullptr ? m_impl->swapChain : RHI::SwapChainHandle::Invalid();
}

RHI::TextureHandle EngineContext::GetOffscreenColorTexture() const noexcept
{
    return m_impl != nullptr ? m_impl->offscreenColorTexture : RHI::TextureHandle::Invalid();
}

Resource::ResourceManager& EngineContext::GetResourceManager() noexcept
{
    return m_impl->resourceManager;
}

const Resource::ResourceManager& EngineContext::GetResourceManager() const noexcept
{
    return m_impl->resourceManager;
}

Scene::SceneWorld& EngineContext::GetScene() noexcept
{
    return m_impl->scene;
}

const Scene::SceneWorld& EngineContext::GetScene() const noexcept
{
    return m_impl->scene;
}

Renderer::RenderSystem& EngineContext::GetRenderer() noexcept
{
    return m_impl->renderer;
}

const Renderer::RenderSystem& EngineContext::GetRenderer() const noexcept
{
    return m_impl->renderer;
}

RuntimeStats EngineContext::GetStats() const noexcept
{
    return m_impl != nullptr ? m_impl->stats : RuntimeStats{};
}

std::uint64_t EngineContext::GetFrameIndex() const noexcept
{
    return m_impl != nullptr ? m_impl->stats.frameCount : 0U;
}

double EngineContext::GetElapsedSeconds() const noexcept
{
    return m_impl != nullptr ? m_impl->frameTimer.GetElapsedSeconds() : 0.0;
}

float EngineContext::GetDeltaSeconds() const noexcept
{
    return m_impl != nullptr ? m_impl->frameTimer.GetDeltaSeconds() : 0.0F;
}

Core::Math::UInt2 EngineContext::GetFramebufferSize() const noexcept
{
    return m_impl != nullptr ? m_impl->framebufferSize : Core::Math::UInt2{};
}

bool EngineContext::IsHeadless() const noexcept
{
    return m_impl != nullptr && m_impl->headless;
}

void EngineContext::RequestExit(int exitCode) noexcept
{
    if (m_impl != nullptr)
    {
        m_impl->exitRequested = true;
        m_impl->exitCode = exitCode;
        m_impl->stats.exitCode = exitCode;
    }
}

bool EngineContext::IsExitRequested() const noexcept
{
    return m_impl != nullptr && m_impl->exitRequested;
}

int EngineContext::GetExitCode() const noexcept
{
    return m_impl != nullptr ? m_impl->exitCode : 0;
}
} // namespace MJQ::Runtime
