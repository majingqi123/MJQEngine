#include <MJQ/Scene/SceneError.h>

namespace MJQ::Scene
{
const char* SceneErrorToString(SceneError error) noexcept
{
    switch (error)
    {
        case SceneError::InvalidArgument:
            return "Scene argument is invalid";
        case SceneError::NotInitialized:
            return "Scene world is not initialized";
        case SceneError::InvalidEntity:
            return "Scene entity handle is invalid";
        case SceneError::ComponentNotFound:
            return "Scene component was not found";
        case SceneError::ComponentAlreadyExists:
            return "Scene component already exists";
        case SceneError::HierarchyCycle:
            return "Scene hierarchy would form a cycle";
        case SceneError::HierarchyTooDeep:
            return "Scene hierarchy exceeds the configured depth limit";
        case SceneError::CapacityExceeded:
            return "Scene capacity limit was exceeded";
        case SceneError::InvalidResource:
            return "Scene resource handle is invalid";
        case SceneError::OutOfMemory:
            return "Scene allocation failed";
        case SceneError::InternalFailure:
            return "Scene internal failure";
        case SceneError::SingularTransform:
            return "Scene transform is singular";
        default:
            break;
    }
    return "Scene error";
}

Core::Error MakeSceneError(SceneError error) noexcept
{
    return Core::Error{.code = ToErrorCode(error), .message = SceneErrorToString(error)};
}
} // namespace MJQ::Scene
