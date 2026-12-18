#pragma once

#include <cstdint>

namespace MJQ::Core
{
/**
 * @brief Identifies the underlying native windowing system.
 */
enum class NativeWindowSystem : std::uint8_t
{
    Unknown = 0,
    Win32 = 1,
    Cocoa = 2,
    Xlib = 3,
    Wayland = 4
};

/**
 * @brief Pure POD native window handle used to decouple Platform and RHI across ABI boundaries.
 */
struct NativeWindowHandle
{
    NativeWindowSystem system = NativeWindowSystem::Unknown;
    void* window = nullptr;
    void* display = nullptr;
    std::uintptr_t extra = 0;

    /**
     * @brief Checks whether the handle carries a non-null window pointer and known system.
     * @return True if valid; otherwise false.
     * @note Thread safety: Thread-safe; reads only POD fields.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool IsValid() const noexcept
    {
        return system != NativeWindowSystem::Unknown && window != nullptr;
    }

    /**
     * @brief Compares two NativeWindowHandle values for equality.
     * @param other Handle to compare against.
     * @return True if all fields match.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool operator==(const NativeWindowHandle& other) const noexcept = default;
};
} // namespace MJQ::Core
