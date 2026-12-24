#include <MJQ/Resource/ResourceError.h>

namespace MJQ::Resource
{
const char* ResourceErrorToString(ResourceError error) noexcept
{
    switch (error)
    {
        case ResourceError::InvalidArgument:
            return "Resource argument is invalid";
        case ResourceError::NotInitialized:
            return "Resource manager is not initialized";
        case ResourceError::InvalidPath:
            return "Resource path is invalid";
        case ResourceError::PathEscapeDenied:
            return "Resource path escapes the asset root or is otherwise denied";
        case ResourceError::FileNotFound:
            return "Resource file was not found";
        case ResourceError::IoFailure:
            return "Resource file I/O failed";
        case ResourceError::UnsupportedFormat:
            return "Resource format is not supported";
        case ResourceError::DecodeFailed:
            return "Resource decode failed";
        case ResourceError::AssetTooLarge:
            return "Resource asset exceeds a configured size limit";
        case ResourceError::InvalidHandle:
            return "Resource handle is invalid";
        case ResourceError::OutOfMemory:
            return "Resource allocation failed";
        case ResourceError::InternalFailure:
            return "Resource internal failure";
        default:
            break;
    }
    return "Resource error";
}

Core::Error MakeResourceError(ResourceError error) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = ResourceErrorToString(error)};
}
} // namespace MJQ::Resource
