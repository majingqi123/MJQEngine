#include <MJQ/Core/Error.h>

namespace MJQ::Core
{
const char* Error::GetMessage() const noexcept
{
    if (message != nullptr)
    {
        return message;
    }
    return ErrorCodeToString(code);
}

const char* ErrorCodeToString(ErrorCode code) noexcept
{
    switch (code)
    {
        case ErrorCode::Ok:
            return "Ok";
        case ErrorCode::Unknown:
            return "Unknown error";
        case ErrorCode::InvalidArgument:
            return "Invalid argument";
        case ErrorCode::InvalidState:
            return "Invalid state";
        case ErrorCode::OutOfMemory:
            return "Out of memory";
        case ErrorCode::NotFound:
            return "Not found";
        case ErrorCode::NotInitialized:
            return "Not initialized";
        case ErrorCode::AlreadyInitialized:
            return "Already initialized";
        case ErrorCode::Unsupported:
            return "Unsupported operation";
        case ErrorCode::IoFailure:
            return "I/O failure";
        case ErrorCode::InternalFailure:
            return "Internal failure";
        default:
            break;
    }

    const auto raw = static_cast<std::uint32_t>(code);
    if (raw >= static_cast<std::uint32_t>(ErrorCode::ApplicationBase))
    {
        return "Application error";
    }
    if (raw >= static_cast<std::uint32_t>(ErrorCode::RuntimeBase))
    {
        return "Runtime error";
    }
    if (raw >= static_cast<std::uint32_t>(ErrorCode::RendererBase))
    {
        return "Renderer error";
    }
    if (raw >= static_cast<std::uint32_t>(ErrorCode::SceneBase))
    {
        return "Scene error";
    }
    if (raw >= static_cast<std::uint32_t>(ErrorCode::DebugBase))
    {
        return "Debug error";
    }
    if (raw >= static_cast<std::uint32_t>(ErrorCode::ResourceBase))
    {
        return "Resource error";
    }
    if (raw >= static_cast<std::uint32_t>(ErrorCode::RhiBase))
    {
        return "RHI error";
    }
    if (raw >= static_cast<std::uint32_t>(ErrorCode::PlatformBase))
    {
        return "Platform error";
    }
    return "Core error";
}
} // namespace MJQ::Core
