#include <MJQ/Renderer/RendererError.h>

namespace MJQ::Renderer
{
const char* RendererErrorToString(RendererError error) noexcept
{
    switch (error)
    {
        case RendererError::InvalidArgument:
            return "Renderer argument is invalid";
        case RendererError::NotInitialized:
            return "Renderer is not initialized";
        case RendererError::UnsupportedPipeline:
            return "Renderer pipeline is not supported";
        case RendererError::ShaderLoadFailed:
            return "Renderer built-in shader failed to load";
        case RendererError::ShaderCompileFailed:
            return "Renderer built-in shader failed to compile";
        case RendererError::PipelineCreationFailed:
            return "Renderer graphics pipeline creation failed";
        case RendererError::GpuResourceCreationFailed:
            return "Renderer GPU resource creation failed";
        case RendererError::InvalidHandle:
            return "Renderer handle is invalid";
        case RendererError::CapacityExceeded:
            return "Renderer capacity limit was exceeded";
        case RendererError::InvalidRenderTarget:
            return "Renderer render target is invalid";
        case RendererError::SubmitFailed:
            return "Renderer command submission failed";
        case RendererError::OutOfMemory:
            return "Renderer allocation failed";
        case RendererError::InternalFailure:
            return "Renderer internal failure";
        default:
            break;
    }
    return "Renderer error";
}

Core::Error MakeRendererError(RendererError error) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = RendererErrorToString(error)};
}
} // namespace MJQ::Renderer
