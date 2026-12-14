#pragma once

#include <MJQ/EngineExport.hpp>

#include <cstdint>

namespace mjq::core
{
    /**
     * @brief Minimal build-verification metadata exposed by MJQEngine.
     *
     * This placeholder structure only exists to verify C++20 compilation,
     * static/shared symbol export macros, and SDK installation linkage.
     */
    struct EngineBuildInfo
    {
        std::uint32_t majorVersion;
        std::uint32_t minorVersion;
        std::uint32_t patchVersion;
        long cppStandard;
        bool isSharedBuild;
    };

    /**
     * @brief Returns basic build-verification metadata for the linked MJQEngine target.
     * @return Populated EngineBuildInfo value.
     * @note Thread-safe; reads only compile-time constants.
     */
    MJQ_ENGINE_API EngineBuildInfo GetEngineBuildInfo() noexcept;

    /**
     * @brief Returns a static ASCII identification string for the engine build.
     * @return Null-terminated static string literal ("MJQEngine").
     * @note Thread-safe; returned pointer remains valid for the process lifetime.
     */
    MJQ_ENGINE_API const char* GetEngineName() noexcept;
} // namespace mjq::core

