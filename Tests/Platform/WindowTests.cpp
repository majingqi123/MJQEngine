#include <MJQ/Core/Memory.h>
#include <MJQ/Platform/Platform.h>

#include <catch2/catch_test_macros.hpp>

#if defined(_WIN32)
#include <windows.h>
#endif

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace
{
class CountingThreadSafeAllocator final : public MJQ::Core::Allocator
{
public:
    void* Allocate(std::size_t size, std::size_t alignment) noexcept override
    {
        void* ptr = m_inner.Allocate(size, alignment);
        if (ptr != nullptr)
        {
            m_allocCount.fetch_add(1U, std::memory_order_relaxed);
            m_liveBytes.fetch_add(size, std::memory_order_relaxed);
        }
        return ptr;
    }

    void Deallocate(void* ptr, std::size_t size, std::size_t alignment) noexcept override
    {
        if (ptr != nullptr)
        {
            m_freeCount.fetch_add(1U, std::memory_order_relaxed);
            m_liveBytes.fetch_sub(size, std::memory_order_relaxed);
        }
        m_inner.Deallocate(ptr, size, alignment);
    }

    [[nodiscard]] std::size_t GetAllocCount() const noexcept
    {
        return m_allocCount.load(std::memory_order_relaxed);
    }

    [[nodiscard]] std::size_t GetFreeCount() const noexcept
    {
        return m_freeCount.load(std::memory_order_relaxed);
    }

    [[nodiscard]] std::size_t GetLiveBytes() const noexcept
    {
        return m_liveBytes.load(std::memory_order_relaxed);
    }

private:
    MJQ::Core::SystemAllocator m_inner;
    std::atomic<std::size_t> m_allocCount{0U};
    std::atomic<std::size_t> m_freeCount{0U};
    std::atomic<std::size_t> m_liveBytes{0U};
};
} // namespace

TEST_CASE("PlatformSystem Null backend lifecycle, dual-init guard, and allocator pairing", "[Platform][Window]")
{
    using namespace MJQ::Platform;

    REQUIRE(PlatformSystem::IsBackendSupported(PlatformBackend::Null));
#if defined(_WIN32)
    REQUIRE_FALSE(PlatformSystem::IsBackendSupported(PlatformBackend::Wayland));
    REQUIRE_FALSE(PlatformSystem::IsBackendSupported(PlatformBackend::X11));
    auto reserved = PlatformSystem::Create({.backend = PlatformBackend::Wayland});
    REQUIRE(reserved.HasError());
    REQUIRE(reserved.GetError().code == ToErrorCode(PlatformError::BackendUnavailable));
#endif

    CountingThreadSafeAllocator allocator;
    {
        auto sysResult = PlatformSystem::Create({.backend = PlatformBackend::Null, .allocator = &allocator});
        REQUIRE(sysResult.HasValue());
        PlatformSystem system = std::move(sysResult.Value());
        REQUIRE(system.IsValid());
        REQUIRE(system.GetActiveBackend() == PlatformBackend::Null);

        // Concurrent dual PlatformSystem instance must be rejected.
        auto second = PlatformSystem::Create({.backend = PlatformBackend::Null});
        REQUIRE(second.HasError());
        REQUIRE(second.GetError().code == MJQ::Core::ErrorCode::AlreadyInitialized);

        // Validation checks.
        auto zeroWidth = Window::Create(system, {.width = 0U, .height = 240U, .visible = false});
        REQUIRE(zeroWidth.HasError());
        REQUIRE(zeroWidth.GetError().code == MJQ::Core::ErrorCode::InvalidArgument);

        auto badTitle = Window::Create(system, {.title = "\xFF\xFE", .width = 320U, .height = 240U, .visible = false});
        REQUIRE(badTitle.HasError());
        REQUIRE(badTitle.GetError().code == ToErrorCode(PlatformError::InvalidUtf8Path));

        auto winResult = Window::Create(system, {.title = "NullTest", .width = 320U, .height = 240U, .visible = false});
        REQUIRE(winResult.HasValue());
        Window window = std::move(winResult.Value());
        REQUIRE(window.IsValid());
        REQUIRE_FALSE(window.GetNativeHandle().IsValid());

        // Moving Window keeps its internal Impl and GetInput() reference stable.
        const InputState* inputPtrBeforeMove = &window.GetInput();
        Window movedWindow = std::move(window);
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move) -- Intentionally testing moved-from Window contract.
        REQUIRE_FALSE(window.IsValid());
        REQUIRE(movedWindow.IsValid());
        REQUIRE(&movedWindow.GetInput() == inputPtrBeforeMove);

        REQUIRE(movedWindow.SetTitle("Renamed").HasValue());
        REQUIRE(movedWindow.SetTitle("\xFF\xFE").HasError());
        REQUIRE(movedWindow.SetTitle(std::string_view{"a\0b", 3U}).HasError());

        // Move-assignment replaces destination cleanly without leaking.
        Window assignedWindow;
        assignedWindow = std::move(movedWindow);
        REQUIRE(assignedWindow.IsValid());
        movedWindow = std::move(assignedWindow);
        REQUIRE(movedWindow.IsValid());

        // Null title pointer is treated as empty string.
        auto nullTitleResult =
            Window::Create(system, {.title = nullptr, .width = 160U, .height = 120U, .visible = false});
        REQUIRE(nullTitleResult.HasValue());
        movedWindow.SetSize(640U, 480U);
        movedWindow.Show();
        movedWindow.Hide();
        movedWindow.SetCursorMode(CursorMode::Locked);
        movedWindow.SetCursorMode(CursorMode::Normal);
        REQUIRE_FALSE(movedWindow.ShouldClose());
        movedWindow.RequestClose();
        REQUIRE(movedWindow.ShouldClose());
        system.PollEvents();
    }

    REQUIRE(allocator.GetAllocCount() > 0U);
    REQUIRE(allocator.GetAllocCount() == allocator.GetFreeCount());
    REQUIRE(allocator.GetLiveBytes() == 0U);

    // After destruction, PlatformSystem can be created again cleanly.
    auto recreated = PlatformSystem::Create({.backend = PlatformBackend::Null});
    REQUIRE(recreated.HasValue());
}

#if defined(_WIN32)
TEST_CASE("Win32 hidden GLFW_NO_API window exposes matching GWLP_HINSTANCE handle", "[Platform][Window]")
{
    using namespace MJQ::Platform;
    auto sysResult = PlatformSystem::Create({.backend = PlatformBackend::Win32});
    if (sysResult.HasError())
    {
        // Headless CI without desktop session: verify explicit error code and skip desktop assertions.
        REQUIRE(sysResult.GetError().code == ToErrorCode(PlatformError::BackendUnavailable));
        return;
    }

    PlatformSystem system = std::move(sysResult.Value());
    auto winResult = Window::Create(
        system, {.title = "HiddenSmoke", .width = 320U, .height = 240U, .visible = false, .focused = false});
    REQUIRE(winResult.HasValue());
    Window window = std::move(winResult.Value());

    const MJQ::Core::NativeWindowHandle handle = window.GetNativeHandle();
    REQUIRE(handle.IsValid());
    REQUIRE(handle.system == MJQ::Core::NativeWindowSystem::Win32);

    auto* hwnd = static_cast<HWND>(handle.window);
    REQUIRE(IsWindow(hwnd) != FALSE);
    REQUIRE(handle.display != nullptr);
    const auto actualInstance = GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);
    REQUIRE(reinterpret_cast<LONG_PTR>(handle.display) == actualInstance);

    REQUIRE(window.GetWindowSize().x > 0U);
    REQUIRE(window.GetFramebufferSize().x > 0U);
    REQUIRE(window.GetContentScale().x > 0.0F);
    system.PollEvents();
}
#endif
