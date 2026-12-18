#pragma once

#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Core
{
/**
 * @brief Engine-wide error codes partitioned into fixed 256-code module ranges.
 *
 * Ranges:
 * - 0: Ok
 * - 1..255: Core
 * - 256..511: Platform
 * - 512..767: RHI
 * - 768..1023: Resource
 * - 1024..1279: Debug
 * - 1280..1535: Scene
 * - 1536..1791: Renderer
 * - 1792..2047: Runtime
 * - >= 4096: Application
 */
enum class ErrorCode : std::uint32_t
{
    Ok = 0,

    // Core (1..255)
    Unknown = 1,
    InvalidArgument = 2,
    InvalidState = 3,
    OutOfMemory = 4,
    NotFound = 5,
    NotInitialized = 6,
    AlreadyInitialized = 7,
    Unsupported = 8,
    IoFailure = 9,
    InternalFailure = 10,

    // Module base offsets for upper layers
    PlatformBase = 256,
    RhiBase = 512,
    ResourceBase = 768,
    DebugBase = 1024,
    SceneBase = 1280,
    RendererBase = 1536,
    RuntimeBase = 1792,
    ApplicationBase = 4096
};

/**
 * @brief Pure POD error descriptor safe for zero-allocation value passing across DLL boundaries.
 *
 * @pre message, when non-null, must point to a null-terminated string with static storage duration.
 */
struct Error
{
    ErrorCode code = ErrorCode::Ok;
    const char* message = nullptr;

    /**
     * @brief Checks whether this Error represents a non-Ok error condition.
     * @return True if code != ErrorCode::Ok.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool IsError() const noexcept
    {
        return code != ErrorCode::Ok;
    }

    /**
     * @brief Returns a non-null static diagnostic message for this error.
     * @return Explicit message if non-null; otherwise ErrorCodeToString(code).
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] MJQ_ENGINE_API const char* GetMessage() const noexcept;
};

/**
 * @brief Maps an ErrorCode to a static null-terminated ASCII description.
 * @param code Error code value.
 * @return Static null-terminated string literal.
 * @note Thread safety: Thread-safe; reads only static literals.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API const char* ErrorCodeToString(ErrorCode code) noexcept;

/**
 * @brief Constructs an Error from an ErrorCode and a compile-time string literal.
 * @tparam N String literal array length including null terminator.
 * @param code Non-Ok error code.
 * @param literal Null-terminated string literal with static storage duration.
 * @return Populated Error value.
 * @note Errors: Never fails; noexcept.
 */
template <std::uint32_t N> [[nodiscard]] consteval Error MakeError(ErrorCode code, const char (&literal)[N]) noexcept
{
    return Error{.code = code, .message = literal};
}

/**
 * @brief Constructs an Error using the default static message for the given ErrorCode.
 * @param code Error code value.
 * @return Populated Error value with message == nullptr (falls back to ErrorCodeToString).
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Error MakeError(ErrorCode code) noexcept
{
    return Error{.code = code, .message = nullptr};
}

/**
 * @brief Constructs an Error from a pointer known to have static storage duration.
 * @param code Error code value.
 * @param staticMessage Null-terminated string pointer with static storage duration (or nullptr).
 * @return Populated Error value.
 * @pre staticMessage must remain valid for the entire process lifetime.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr Error MakeStaticError(ErrorCode code, const char* staticMessage) noexcept
{
    return Error{.code = code, .message = staticMessage};
}
} // namespace MJQ::Core
