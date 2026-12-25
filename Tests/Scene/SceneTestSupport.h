#pragma once

#include <MJQ/Core/Error.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Resource/Resource.h>
#include <MJQ/Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace MjqSceneTest
{
class CountingAllocator final : public MJQ::Core::Allocator
{
public:
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment) noexcept override
    {
        ++m_allocateCalls;
        if (m_failAtCall != 0U && m_allocateCalls == m_failAtCall)
        {
            return nullptr;
        }
        void* ptr = m_inner.Allocate(size, alignment);
        if (ptr != nullptr)
        {
            ++m_liveAllocations;
        }
        return ptr;
    }

    void Deallocate(void* ptr, std::size_t size, std::size_t alignment) noexcept override
    {
        if (ptr != nullptr)
        {
            ++m_deallocateCalls;
            --m_liveAllocations;
        }
        m_inner.Deallocate(ptr, size, alignment);
    }

    void SetFailAtCall(std::uint32_t failAtCall) noexcept
    {
        m_failAtCall = failAtCall;
    }

    [[nodiscard]] std::uint32_t AllocateCalls() const noexcept
    {
        return m_allocateCalls;
    }

    [[nodiscard]] std::int32_t LiveAllocations() const noexcept
    {
        return m_liveAllocations;
    }

private:
    MJQ::Core::SystemAllocator m_inner;
    std::uint32_t m_allocateCalls = 0U;
    std::uint32_t m_deallocateCalls = 0U;
    std::int32_t m_liveAllocations = 0;
    std::uint32_t m_failAtCall = 0U;
};

inline void RequireError(const MJQ::Core::Error& error, MJQ::Scene::SceneError expected)
{
    REQUIRE(error.code == MJQ::Scene::ToErrorCode(expected));
}

[[nodiscard]] inline MJQ::Scene::SceneWorld MakeWorld(MJQ::Scene::SceneConfig config = {})
{
    if (config.maxCameraCount > config.maxEntityCount)
    {
        config.maxCameraCount = config.maxEntityCount;
    }
    if (config.maxModelCount > config.maxEntityCount)
    {
        config.maxModelCount = config.maxEntityCount;
    }
    if (config.maxLightCount > config.maxEntityCount)
    {
        config.maxLightCount = config.maxEntityCount;
    }
    auto created = MJQ::Scene::SceneWorld::Create(config);
    REQUIRE(created.HasValue());
    return std::move(created.Value());
}

class TempAssetRoot
{
public:
    TempAssetRoot()
    {
        static std::uint32_t serial = 0U;
        ++serial;
        m_path = std::filesystem::temp_directory_path() / "mjq_scene_tests" /
                 ("case_" + std::to_string(serial) + "_" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::create_directories(m_path);
        const std::u8string utf8Path = m_path.u8string();
        m_utf8.assign(reinterpret_cast<const char*>(utf8Path.data()), utf8Path.size());
        for (char& ch : m_utf8)
        {
            if (ch == '\\')
            {
                ch = '/';
            }
        }
    }

    // NOLINTNEXTLINE(bugprone-exception-escape) -- Uses the error_code overload; MSVC STL internals still look throwing to the analyzer.
    ~TempAssetRoot() noexcept
    {
        std::error_code error;
        std::filesystem::remove_all(m_path, error);
    }

    TempAssetRoot(const TempAssetRoot&) = delete;
    TempAssetRoot& operator=(const TempAssetRoot&) = delete;
    TempAssetRoot(TempAssetRoot&&) = delete;
    TempAssetRoot& operator=(TempAssetRoot&&) = delete;

    [[nodiscard]] const char* CStr() const noexcept
    {
        return m_utf8.c_str();
    }

    void WriteBytes(std::string_view relative, const std::vector<std::uint8_t>& bytes) const
    {
        const std::filesystem::path file = m_path / std::filesystem::path(std::string(relative));
        std::filesystem::create_directories(file.parent_path());
        std::ofstream out(file, std::ios::binary);
        REQUIRE(out.good());
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        REQUIRE(out.good());
    }

    void WriteText(std::string_view relative, std::string_view text) const
    {
        WriteBytes(relative, std::vector<std::uint8_t>(text.begin(), text.end()));
    }

private:
    std::filesystem::path m_path;
    std::string m_utf8;
};

[[nodiscard]] inline MJQ::Resource::ResourceManager MakeManager(const TempAssetRoot& root)
{
    auto created = MJQ::Resource::ResourceManager::Create({.assetRoot = root.CStr()});
    REQUIRE(created.HasValue());
    return std::move(created.Value());
}

[[nodiscard]] inline std::vector<std::uint8_t> MakeTriangleBin()
{
    const float positions[] = {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F};
    std::vector<std::uint8_t> bytes(sizeof(positions));
    std::memcpy(bytes.data(), positions, sizeof(positions));
    return bytes;
}

[[nodiscard]] inline std::string MakeTriangleGltf(std::string_view bufferUri)
{
    std::string json =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":")";
    json += bufferUri;
    json += "\"}]}";
    return json;
}
} // namespace MjqSceneTest
