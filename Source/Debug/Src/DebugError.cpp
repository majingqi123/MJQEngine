#include <MJQ/Debug/DebugError.h>

namespace MJQ::Debug
{
const char* DebugErrorToString(DebugError error) noexcept
{
    switch (error)
    {
        case DebugError::InvalidConfig:
            return "Debug configuration is invalid";
        case DebugError::InvalidArgument:
            return "Debug argument is invalid";
        case DebugError::InvalidState:
            return "Debug context is in an invalid state";
        case DebugError::OutOfMemory:
            return "Debug context allocation failed";
        case DebugError::NotInitialized:
            return "Debug context is not initialized";
        default:
            break;
    }
    return "Debug error";
}

Core::Error MakeDebugError(DebugError error) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = DebugErrorToString(error)};
}
} // namespace MJQ::Debug
