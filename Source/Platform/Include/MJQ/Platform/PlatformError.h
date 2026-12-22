#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Platform
{
/**
 * @brief Platform-layer error codes occupying the Core::ErrorCode::PlatformBase range (256..511).
 */
enum class PlatformError : std::uint32_t
{
    BackendUnavailable = 256,
    WindowCreationFailed = 257,
    InvalidUtf8Path = 258,
    AccessDenied = 259,
    IsDirectory = 260,
    NotADirectory = 261,
    FileTooLarge = 262,
    DirectoryCreationFailed = 263
};

/**
 * @brief Converts a PlatformError code into the unified Core::ErrorCode domain.
 * @param error Platform-specific error code.
 * @return Equivalent Core::ErrorCode value.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Core::ErrorCode ToErrorCode(PlatformError error) noexcept
{
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- PlatformBase reserves 256..511 for Platform.
    return static_cast<Core::ErrorCode>(static_cast<std::uint32_t>(error));
}

/**
 * @brief Maps a PlatformError to a static null-terminated ASCII description.
 * @param error Platform error code.
 * @return Static null-terminated string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* PlatformErrorToString(PlatformError error) noexcept;

/**
 * @brief Constructs a Core::Error from a PlatformError using its default static message.
 * @param error Platform error code.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Error MakePlatformError(PlatformError error) noexcept;

/**
 * @brief Constructs a Core::Error from a PlatformError and a compile-time string literal.
 * @tparam N String literal array length including null terminator.
 * @param error Platform error code.
 * @param literal Null-terminated string literal with static storage duration.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
template <std::uint32_t N>
[[nodiscard]] consteval Core::Error MakePlatformError(PlatformError error, const char (&literal)[N]) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = literal};
}
} // namespace MJQ::Platform
