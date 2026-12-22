#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Core/Result.h>
#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Platform
{
/**
 * @brief Windowing backend selection for PlatformSystem.
 *
 * Version 1.0 on Windows guarantees Auto, Win32, and Null. Wayland and X11 are reserved enum values.
 */
enum class PlatformBackend : std::uint8_t
{
    Auto = 0,
    Win32 = 1,
    Wayland = 2,
    X11 = 3,
    Null = 4
};

/**
 * @brief Non-owning configuration passed to PlatformSystem::Create.
 *
 * @pre If logger is non-null, it must outlive PlatformSystem (covering glfwTerminate()).
 * @pre If allocator is non-null, it must be a thread-safe general-purpose variable-size allocator (such as
 *      Core::SystemAllocator) and must outlive PlatformSystem (covering glfwTerminate()). Do not pass LinearAllocator
 *      or PoolAllocator.
 */
struct PlatformConfig
{
    PlatformBackend backend = PlatformBackend::Auto;
    Core::Logger* logger = nullptr;
    Core::Allocator* allocator = nullptr;
};

/**
 * @brief Explicit RAII owner of the process-wide GLFW initialization lifecycle.
 *
 * Rejects concurrent dual instances via atomic CAS (returning Core::ErrorCode::AlreadyInitialized).
 * All Window instances created from this PlatformSystem must be destroyed before PlatformSystem is destroyed.
 *
 * @note Thread safety: Main thread only.
 */
class MJQ_ENGINE_API PlatformSystem
{
public:
    /**
     * @brief Initializes GLFW with the requested backend, optional logger, and optional allocator.
     * @param config Platform initialization configuration.
     * @return Active PlatformSystem, or Core::Error on unsupported backend, dual init, or GLFW failure.
     * @note Thread safety: Main thread only.
     * @note Errors: Returns BackendUnavailable, AlreadyInitialized, or OutOfMemory; noexcept.
     */
    static Core::Result<PlatformSystem> Create(const PlatformConfig& config = {}) noexcept;

    /**
     * @brief Queries whether the specified backend is supported on the current build and OS.
     * @param backend Backend identifier to query.
     * @return True if supported; false for reserved/unavailable backends.
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static bool IsBackendSupported(PlatformBackend backend) noexcept;

    /**
     * @brief Constructs an empty, inactive PlatformSystem.
     * @note Errors: Never fails; noexcept.
     */
    PlatformSystem() noexcept = default;

    /**
     * @brief Terminates GLFW after asserting all owned Window instances have been destroyed.
     * @note Errors: Never fails; noexcept.
     */
    ~PlatformSystem() noexcept;

    PlatformSystem(const PlatformSystem&) = delete;
    PlatformSystem& operator=(const PlatformSystem&) = delete;

    /**
     * @brief Move-constructs from another PlatformSystem, transferring lifecycle ownership.
     * @param other Source PlatformSystem.
     * @note Errors: Never fails; noexcept.
     */
    PlatformSystem(PlatformSystem&& other) noexcept;

    /**
     * @brief Move-assigns from another PlatformSystem, destroying any previously held instance first.
     * @param other Source PlatformSystem.
     * @return Reference to *this.
     * @note Errors: Never fails; noexcept.
     */
    PlatformSystem& operator=(PlatformSystem&& other) noexcept;

    /**
     * @brief Checks whether this instance holds an active initialized platform backend.
     * @return True if initialized and valid.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsValid() const noexcept;

    /**
     * @brief Returns the active backend chosen during initialization.
     * @return Active PlatformBackend (Null when inactive).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] PlatformBackend GetActiveBackend() const noexcept;

    /**
     * @brief Resets per-frame edge/resize flags on all active windows and polls OS events once.
     *
     * Must be invoked at most once per frame in the main loop before reading window/input states.
     *
     * @note Thread safety: Main thread only.
     * @note Errors: Never fails; noexcept.
     */
    void PollEvents() noexcept;

    /**
     * @brief Internal implementation handle (opaque across the public ABI).
     */
    struct Impl;

private:
    friend class Window;

    explicit PlatformSystem(Impl* impl) noexcept : m_impl(impl) {}

    Impl* m_impl = nullptr;
};
} // namespace MJQ::Platform
