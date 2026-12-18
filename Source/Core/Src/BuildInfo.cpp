#include <MJQ/Core/BuildInfo.h>

namespace MJQ::Core
{
BuildInfo GetBuildInfo() noexcept
{
    return BuildInfo{
        .majorVersion = 0,
        .minorVersion = 1,
        .patchVersion = 0,
        .cppStandard = __cplusplus,
#if defined(MJQENGINE_STATIC_DEFINE)
        .isSharedBuild = false,
#else
        .isSharedBuild = true,
#endif
    };
}

const char* GetEngineName() noexcept
{
    return "MJQEngine";
}

const char* GetEngineVersionString() noexcept
{
    return "0.1.0";
}
} // namespace MJQ::Core
