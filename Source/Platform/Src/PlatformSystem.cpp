#include <MJQ/Platform/PlatformSystem.h>

#include <MJQ/Core/Assert.h>
#include <MJQ/Platform/PlatformError.h>

#include <GLFW/glfw3.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>

#include "PlatformInternal.h"

namespace MJQ::Platform
{
namespace
{
constexpr std::size_t kBridgeAlignment = 16U;

struct alignas(kBridgeAlignment) AllocationHeader
{
    std::size_t totalBytes = 0U;
    std::size_t payloadBytes = 0U;
};

static_assert(sizeof(AllocationHeader) == kBridgeAlignment, "AllocationHeader must remain 16-byte aligned.");

struct GlobalState
{
    static std::atomic<bool> s_isActive;
    static std::atomic<Core::Logger*> s_errorLogger;
    static std::atomic<Core::Allocator*> s_glfwAllocator;
};

std::atomic<bool> GlobalState::s_isActive{false};
std::atomic<Core::Logger*> GlobalState::s_errorLogger{nullptr};
std::atomic<Core::Allocator*> GlobalState::s_glfwAllocator{nullptr};

void GlfwErrorCallback(int errorCode, const char* description)
{
    Core::Logger* logger = GlobalState::s_errorLogger.load(std::memory_order_acquire);
    MJQ_LOG_WARNING(logger, "Platform", "GLFW error {}: {}", errorCode,
                    description != nullptr ? description : "(null)");
}

void* GlfwAllocateCallback(std::size_t size, void* /*user*/)
{
    Core::Allocator* allocator = GlobalState::s_glfwAllocator.load(std::memory_order_acquire);
    if (allocator == nullptr || size == 0U || size > std::numeric_limits<std::size_t>::max() - sizeof(AllocationHeader))
    {
        return nullptr;
    }
    const std::size_t totalBytes = sizeof(AllocationHeader) + size;
    void* raw = allocator->Allocate(totalBytes, kBridgeAlignment);
    if (raw == nullptr)
    {
        return nullptr;
    }
    auto* header = static_cast<AllocationHeader*>(raw);
    header->totalBytes = totalBytes;
    header->payloadBytes = size;
    return static_cast<std::byte*>(raw) + sizeof(AllocationHeader);
}

void GlfwDeallocateCallback(void* block, void* /*user*/)
{
    if (block == nullptr)
    {
        return;
    }
    Core::Allocator* allocator = GlobalState::s_glfwAllocator.load(std::memory_order_acquire);
    if (allocator == nullptr)
    {
        return;
    }
    auto* raw = static_cast<std::byte*>(block) - sizeof(AllocationHeader);
    const auto* header = reinterpret_cast<const AllocationHeader*>(raw);
    allocator->Deallocate(raw, header->totalBytes, kBridgeAlignment);
}

void* GlfwReallocateCallback(void* block, std::size_t size, void* user)
{
    if (block == nullptr)
    {
        return GlfwAllocateCallback(size, user);
    }
    if (size == 0U)
    {
        GlfwDeallocateCallback(block, user);
        return nullptr;
    }
    Core::Allocator* allocator = GlobalState::s_glfwAllocator.load(std::memory_order_acquire);
    if (allocator == nullptr || size > std::numeric_limits<std::size_t>::max() - sizeof(AllocationHeader))
    {
        return nullptr;
    }
    auto* oldRaw = static_cast<std::byte*>(block) - sizeof(AllocationHeader);
    const auto* oldHeader = reinterpret_cast<const AllocationHeader*>(oldRaw);
    const std::size_t oldTotalBytes = oldHeader->totalBytes;
    const std::size_t oldPayloadBytes = oldHeader->payloadBytes;

    const std::size_t newTotalBytes = sizeof(AllocationHeader) + size;
    void* newRaw = allocator->Allocate(newTotalBytes, kBridgeAlignment);
    if (newRaw == nullptr)
    {
        // Keep the original allocation intact when reallocation fails.
        return nullptr;
    }
    auto* newHeader = static_cast<AllocationHeader*>(newRaw);
    newHeader->totalBytes = newTotalBytes;
    newHeader->payloadBytes = size;
    auto* newPayload = static_cast<std::byte*>(newRaw) + sizeof(AllocationHeader);
    const std::size_t copyBytes = oldPayloadBytes < size ? oldPayloadBytes : size;
    if (copyBytes > 0U)
    {
        std::memcpy(newPayload, block, copyBytes);
    }
    allocator->Deallocate(oldRaw, oldTotalBytes, kBridgeAlignment);
    return newPayload;
}

[[nodiscard]] int ToGlfwPlatform(PlatformBackend backend) noexcept
{
    switch (backend)
    {
        case PlatformBackend::Auto:
            return GLFW_ANY_PLATFORM;
        case PlatformBackend::Win32:
            return GLFW_PLATFORM_WIN32;
        case PlatformBackend::Wayland:
            return GLFW_PLATFORM_WAYLAND;
        case PlatformBackend::X11:
            return GLFW_PLATFORM_X11;
        case PlatformBackend::Null:
            return GLFW_PLATFORM_NULL;
        default:
            return GLFW_ANY_PLATFORM;
    }
}

[[nodiscard]] PlatformBackend FromGlfwPlatform(int platform) noexcept
{
    switch (platform)
    {
        case GLFW_PLATFORM_WIN32:
            return PlatformBackend::Win32;
        case GLFW_PLATFORM_WAYLAND:
            return PlatformBackend::Wayland;
        case GLFW_PLATFORM_X11:
            return PlatformBackend::X11;
        case GLFW_PLATFORM_NULL:
        default:
            return PlatformBackend::Null;
    }
}

[[nodiscard]] bool IsAllowedOnCurrentBuild(PlatformBackend backend) noexcept
{
#if defined(_WIN32)
    return backend == PlatformBackend::Auto || backend == PlatformBackend::Win32 || backend == PlatformBackend::Null;
#else
    return backend == PlatformBackend::Auto || backend == PlatformBackend::Wayland || backend == PlatformBackend::X11 ||
           backend == PlatformBackend::Null;
#endif
}
} // namespace

bool PlatformSystem::IsBackendSupported(PlatformBackend backend) noexcept
{
    if (!IsAllowedOnCurrentBuild(backend))
    {
        return false;
    }
    if (backend == PlatformBackend::Auto)
    {
        return true;
    }
    return glfwPlatformSupported(ToGlfwPlatform(backend)) == GLFW_TRUE;
}

Core::Result<PlatformSystem> PlatformSystem::Create(const PlatformConfig& config) noexcept
{
    if (!IsBackendSupported(config.backend))
    {
        return MakePlatformError(PlatformError::BackendUnavailable);
    }

    bool expected = false;
    if (!GlobalState::s_isActive.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
    {
        return Core::MakeError(Core::ErrorCode::AlreadyInitialized);
    }

    auto* impl = new (std::nothrow) Impl();
    if (impl == nullptr)
    {
        GlobalState::s_isActive.store(false, std::memory_order_release);
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    impl->logger = config.logger;
    impl->allocator = config.allocator;

    // Fixed initialization order: error callback -> platform hint -> allocator -> glfwInit.
    GlobalState::s_errorLogger.store(config.logger, std::memory_order_release);
    glfwSetErrorCallback(GlfwErrorCallback);
    glfwInitHint(GLFW_PLATFORM, ToGlfwPlatform(config.backend));

    if (config.allocator != nullptr)
    {
        GlobalState::s_glfwAllocator.store(config.allocator, std::memory_order_release);
        GLFWallocator glfwAlloc{};
        glfwAlloc.allocate = GlfwAllocateCallback;
        glfwAlloc.reallocate = GlfwReallocateCallback;
        glfwAlloc.deallocate = GlfwDeallocateCallback;
        glfwAlloc.user = nullptr;
        glfwInitAllocator(&glfwAlloc);
    }
    else
    {
        GlobalState::s_glfwAllocator.store(nullptr, std::memory_order_release);
        glfwInitAllocator(nullptr);
    }

    if (glfwInit() != GLFW_TRUE)
    {
        // Reverse rollback on failure.
        glfwInitAllocator(nullptr);
        GlobalState::s_glfwAllocator.store(nullptr, std::memory_order_release);
        glfwSetErrorCallback(nullptr);
        GlobalState::s_errorLogger.store(nullptr, std::memory_order_release);
        delete impl;
        GlobalState::s_isActive.store(false, std::memory_order_release);
        return MakePlatformError(PlatformError::BackendUnavailable);
    }

    impl->activeBackend = FromGlfwPlatform(glfwGetPlatform());
    return PlatformSystem{impl};
}

PlatformSystem::~PlatformSystem() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    MJQ_ASSERT(m_impl->activeWindowCount == 0U, "All Window instances must be destroyed before PlatformSystem.");
    glfwTerminate();
    glfwInitAllocator(nullptr);
    GlobalState::s_glfwAllocator.store(nullptr, std::memory_order_release);
    glfwSetErrorCallback(nullptr);
    GlobalState::s_errorLogger.store(nullptr, std::memory_order_release);
    delete m_impl;
    m_impl = nullptr;
    GlobalState::s_isActive.store(false, std::memory_order_release);
}

PlatformSystem::PlatformSystem(PlatformSystem&& other) noexcept : m_impl(other.m_impl)
{
    other.m_impl = nullptr;
}

PlatformSystem& PlatformSystem::operator=(PlatformSystem&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    PlatformSystem previous{m_impl};
    m_impl = other.m_impl;
    other.m_impl = nullptr;
    return *this;
}

bool PlatformSystem::IsValid() const noexcept
{
    return m_impl != nullptr;
}

PlatformBackend PlatformSystem::GetActiveBackend() const noexcept
{
    return m_impl != nullptr ? m_impl->activeBackend : PlatformBackend::Null;
}

void PlatformSystem::PollEvents() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    for (Window::Impl* win = m_impl->windowListHead; win != nullptr; win = win->next)
    {
        win->framebufferResized = false;
        win->input.BeginFrame();
    }
    glfwPollEvents();
}
} // namespace MJQ::Platform
