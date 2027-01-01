#include <MJQ/RHI/RhiError.h>

namespace MJQ::RHI
{
const char* RhiErrorToString(RhiError error) noexcept
{
    switch (error)
    {
        case RhiError::BackendUnavailable:
            return "RHI backend is unavailable";
        case RhiError::ContextCreationFailed:
            return "Failed to create graphics context";
        case RhiError::UnsupportedVersion:
            return "Requested graphics API version is not supported";
        case RhiError::UnsupportedFormat:
            return "Requested format is not supported";
        case RhiError::InvalidHandle:
            return "RHI handle is invalid";
        case RhiError::ShaderCompileFailed:
            return "Shader compilation failed";
        case RhiError::PipelineCreationFailed:
            return "Graphics pipeline creation failed";
        case RhiError::SwapChainCreationFailed:
            return "Swap chain creation failed";
        case RhiError::SwapChainResizeFailed:
            return "Swap chain resize failed";
        case RhiError::CommandListInvalidState:
            return "Command list is in an invalid state";
        case RhiError::ResourceLimitExceeded:
            return "RHI resource limit exceeded";
        case RhiError::DeviceLost:
            return "Graphics device was lost";
        case RhiError::UnsupportedClipDepthMode:
            return "Clip depth mode is not supported";
        case RhiError::IncompatiblePipeline:
            return "Graphics pipeline is incompatible with the current pass";
        case RhiError::InvalidBarrier:
            return "Resource barrier is invalid";
        default:
            break;
    }
    return "RHI error";
}

Core::Error MakeRhiError(RhiError error) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = RhiErrorToString(error)};
}
} // namespace MJQ::RHI
