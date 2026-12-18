#pragma once

#include <MJQ/EngineExport.h>

#include <cstdint>

namespace MJQ::Core
{
/**
 * @brief Build metadata exposed by the linked MJQEngine runtime target.
 */
struct BuildInfo
{
    std::uint32_t majorVersion = 0;
    std::uint32_t minorVersion = 0;
    std::uint32_t patchVersion = 0;
    long cppStandard = 0;
    bool isSharedBuild = false;
};

/**
 * @brief Returns build metadata for the linked MJQEngine target.
 * @return Populated BuildInfo value.
 * @note Thread safety: Thread-safe; reads only compile-time constants.
 * @note Errors: Never fails; noexcept.
 */
MJQ_ENGINE_API BuildInfo GetBuildInfo() noexcept;

/**
 * @brief Returns a static ASCII identification string for the engine build.
 * @return Null-terminated static string literal ("MJQEngine").
 * @note Thread safety: Thread-safe; returned pointer remains valid for the process lifetime.
 * @note Errors: Never fails; noexcept.
 */
MJQ_ENGINE_API const char* GetEngineName() noexcept;

/**
 * @brief Returns a static ASCII semantic version string for the engine build.
 * @return Null-terminated static string literal (for example, "0.1.0").
 * @note Thread safety: Thread-safe; returned pointer remains valid for the process lifetime.
 * @note Errors: Never fails; noexcept.
 */
MJQ_ENGINE_API const char* GetEngineVersionString() noexcept;
} // namespace MJQ::Core
