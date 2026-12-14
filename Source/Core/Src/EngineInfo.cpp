#include <MJQ/Core/EngineInfo.hpp>

namespace mjq::core
{
    EngineBuildInfo GetEngineBuildInfo() noexcept
    {
        // Verify /Zc:__cplusplus and UTF-8 source compilation (中文注释编码验证).
        return EngineBuildInfo{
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
} // namespace mjq::core

