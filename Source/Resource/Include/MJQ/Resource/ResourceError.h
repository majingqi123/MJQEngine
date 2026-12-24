#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Resource
{
/**
 * @brief Resource-layer error codes occupying the Core::ErrorCode::ResourceBase range (768..779).
 */
enum class ResourceError : std::uint32_t
{
    InvalidArgument = 768,
    NotInitialized = 769,
    InvalidPath = 770,
    PathEscapeDenied = 771,
    FileNotFound = 772,
    IoFailure = 773,
    UnsupportedFormat = 774,
    DecodeFailed = 775,
    AssetTooLarge = 776,
    InvalidHandle = 777,
    OutOfMemory = 778,
    InternalFailure = 779
};

/**
 * @brief Converts a ResourceError code into the unified Core::ErrorCode domain.
 * @param error Resource-specific error code.
 * @return Equivalent Core::ErrorCode value.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Core::ErrorCode ToErrorCode(ResourceError error) noexcept
{
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- ResourceBase reserves 768..1023 for Resource.
    return static_cast<Core::ErrorCode>(static_cast<std::uint32_t>(error));
}

/**
 * @brief Maps a ResourceError to a static null-terminated ASCII description.
 * @param error Resource error code.
 * @return Static null-terminated string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* ResourceErrorToString(ResourceError error) noexcept;

/**
 * @brief Constructs a Core::Error from a ResourceError using its default static message.
 * @param error Resource error code.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Error MakeResourceError(ResourceError error) noexcept;

/**
 * @brief Constructs a Core::Error from a ResourceError and a compile-time string literal.
 * @tparam N String literal array length including null terminator.
 * @param error Resource error code.
 * @param literal Null-terminated string literal with static storage duration.
 * @return Populated Core::Error value.
 * @note Thread safety: Thread-safe.
 * @note Errors: Never fails; noexcept.
 */
template <std::uint32_t N>
[[nodiscard]] consteval Core::Error MakeResourceError(ResourceError error, const char (&literal)[N]) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = literal};
}
} // namespace MJQ::Resource
