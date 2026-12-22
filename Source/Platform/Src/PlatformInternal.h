#pragma once

#include <MJQ/Platform/InputState.h>
#include <MJQ/Platform/PlatformSystem.h>
#include <MJQ/Platform/Window.h>

#include <cstddef>
#include <cstdint>

struct GLFWwindow;

namespace MJQ::Platform
{
struct PlatformSystem::Impl
{
    PlatformBackend activeBackend = PlatformBackend::Null;
    Core::Logger* logger = nullptr;
    Core::Allocator* allocator = nullptr;
    std::size_t activeWindowCount = 0U;
    Window::Impl* windowListHead = nullptr;
};

struct Window::Impl
{
    PlatformSystem::Impl* system = nullptr;
    GLFWwindow* glfwWindow = nullptr;
    Window::Impl* prev = nullptr;
    Window::Impl* next = nullptr;
    InputState input;
    Core::Math::UInt2 windowSize{};
    Core::Math::UInt2 framebufferSize{};
    Core::Math::Vec2 contentScale{1.0F, 1.0F};
    bool framebufferResized = false;
    bool iconified = false;
    CursorMode cursorMode = CursorMode::Normal;
};
} // namespace MJQ::Platform
