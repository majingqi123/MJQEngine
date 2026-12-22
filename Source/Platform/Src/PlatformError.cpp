#include <MJQ/Platform/PlatformError.h>

namespace MJQ::Platform
{
const char* PlatformErrorToString(PlatformError error) noexcept
{
    switch (error)
    {
        case PlatformError::BackendUnavailable:
            return "Platform backend is unavailable";
        case PlatformError::WindowCreationFailed:
            return "Failed to create platform window";
        case PlatformError::InvalidUtf8Path:
            return "Invalid UTF-8 path or text";
        case PlatformError::AccessDenied:
            return "File system access denied";
        case PlatformError::IsDirectory:
            return "Target path is a directory";
        case PlatformError::NotADirectory:
            return "Target path is not a directory";
        case PlatformError::FileTooLarge:
            return "File exceeds addressable size limit";
        case PlatformError::DirectoryCreationFailed:
            return "Failed to create directory";
        default:
            break;
    }
    return "Platform error";
}

Core::Error MakePlatformError(PlatformError error) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = PlatformErrorToString(error)};
}
} // namespace MJQ::Platform
