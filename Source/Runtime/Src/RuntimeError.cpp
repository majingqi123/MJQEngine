#include <MJQ/Runtime/RuntimeError.h>

namespace MJQ::Runtime
{
const char* RuntimeErrorToString(RuntimeError error) noexcept
{
    switch (error)
    {
        case RuntimeError::InvalidConfig:
            return "Runtime configuration is invalid";
        case RuntimeError::NotInitialized:
            return "Runtime context is not initialized";
        case RuntimeError::AlreadyRunning:
            return "Runtime::Run is already active in this process";
        case RuntimeError::OffscreenTargetFailed:
            return "Failed to create headless offscreen render target";
        case RuntimeError::OutOfMemory:
            return "Runtime allocation failed";
        case RuntimeError::InternalFailure:
            return "Runtime internal failure";
        default:
            break;
    }
    return "Runtime error";
}

Core::Error MakeRuntimeError(RuntimeError error) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = RuntimeErrorToString(error)};
}
} // namespace MJQ::Runtime
