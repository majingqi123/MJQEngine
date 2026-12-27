#pragma once

#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/RHI/RHI.h>
#include <MJQ/Renderer/Renderer.h>
#include <MJQ/Resource/Resource.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#ifndef MJQ_RENDERER_TEST_REPO_ROOT
#define MJQ_RENDERER_TEST_REPO_ROOT "."
#endif

namespace MjqRendererTest
{
inline constexpr std::uint32_t kTargetSize = 32U;

class CountingAllocator final : public MJQ::Core::Allocator
{
public:
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment) noexcept override
    {
        ++m_allocateCalls;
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
};

class TempAssetRoot
{
public:
    TempAssetRoot()
    {
        m_path = std::filesystem::temp_directory_path() /
                 ("mjq-renderer-" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::create_directories(m_path / "Shaders");
        CopyBuiltinShaders();
        m_utf8 = m_path.string();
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

    [[nodiscard]] const std::filesystem::path& Path() const noexcept
    {
        return m_path;
    }

    void WriteBytes(const std::string& relative, const std::vector<std::uint8_t>& bytes) const
    {
        const std::filesystem::path dest = m_path / relative;
        std::filesystem::create_directories(dest.parent_path());
        std::ofstream out(dest, std::ios::binary);
        REQUIRE(out.good());
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        REQUIRE(out.good());
    }

    void WriteText(const std::string& relative, const std::string& text) const
    {
        const std::filesystem::path dest = m_path / relative;
        std::filesystem::create_directories(dest.parent_path());
        std::ofstream out(dest, std::ios::binary);
        REQUIRE(out.good());
        out << text;
        REQUIRE(out.good());
    }

private:
    void CopyBuiltinShaders() const
    {
        const std::filesystem::path sourceRoot = std::filesystem::path(MJQ_RENDERER_TEST_REPO_ROOT) / "Shaders";
        constexpr const char* kNames[] = {"ForwardPbr.vert", "ForwardPbr.frag", "Skybox.vert",
                                          "Skybox.frag",     "DebugLine.vert",  "DebugLine.frag"};
        for (const char* name : kNames)
        {
            std::filesystem::copy_file(sourceRoot / name, m_path / "Shaders" / name,
                                       std::filesystem::copy_options::overwrite_existing);
        }
    }

    std::filesystem::path m_path;
    std::string m_utf8;
};

inline std::vector<std::uint8_t> MakeTga32(std::uint32_t width, std::uint32_t height,
                                           const std::vector<std::uint8_t>& rgbaTopDown)
{
    std::vector<std::uint8_t> tga(18U, 0U);
    tga[2] = 2U;
    tga[12] = static_cast<std::uint8_t>(width & 0xFFU);
    tga[13] = static_cast<std::uint8_t>((width >> 8U) & 0xFFU);
    tga[14] = static_cast<std::uint8_t>(height & 0xFFU);
    tga[15] = static_cast<std::uint8_t>((height >> 8U) & 0xFFU);
    tga[16] = 32U;
    tga[17] = 0x28U;
    tga.reserve(18U + rgbaTopDown.size());
    for (std::size_t i = 0U; i + 3U < rgbaTopDown.size(); i += 4U)
    {
        tga.push_back(rgbaTopDown[i + 2U]);
        tga.push_back(rgbaTopDown[i + 1U]);
        tga.push_back(rgbaTopDown[i]);
        tga.push_back(rgbaTopDown[i + 3U]);
    }
    return tga;
}

inline std::vector<std::uint8_t> MakeTga8(std::uint32_t width, std::uint32_t height, std::uint8_t gray)
{
    std::vector<std::uint8_t> tga(18U, 0U);
    tga[2] = 3U;
    tga[12] = static_cast<std::uint8_t>(width & 0xFFU);
    tga[13] = static_cast<std::uint8_t>((width >> 8U) & 0xFFU);
    tga[14] = static_cast<std::uint8_t>(height & 0xFFU);
    tga[15] = static_cast<std::uint8_t>((height >> 8U) & 0xFFU);
    tga[16] = 8U;
    tga.insert(tga.end(), static_cast<std::size_t>(width) * height, gray);
    return tga;
}

inline std::vector<std::uint8_t> DualColorRgba(std::uint32_t width, std::uint32_t height, std::uint8_t topR,
                                               std::uint8_t topG, std::uint8_t topB, std::uint8_t botR,
                                               std::uint8_t botG, std::uint8_t botB)
{
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * height * 4U);
    for (std::uint32_t y = 0U; y < height; ++y)
    {
        const bool top = y < (height / 2U);
        for (std::uint32_t x = 0U; x < width; ++x)
        {
            const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * 4U;
            pixels[offset] = top ? topR : botR;
            pixels[offset + 1U] = top ? topG : botG;
            pixels[offset + 2U] = top ? topB : botB;
            pixels[offset + 3U] = 255U;
        }
    }
    return pixels;
}

inline void AppendF32(std::vector<std::uint8_t>& out, float value)
{
    std::uint8_t bytes[4]{};
    std::memcpy(bytes, &value, 4U);
    out.insert(out.end(), bytes, bytes + 4U);
}

inline void AppendU32(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
}

inline std::vector<std::uint8_t> MakeQuadBin(bool withTangent)
{
    std::vector<std::uint8_t> bin;
    const float positions[] = {-0.8F, -0.8F, 0.0F, 0.8F, -0.8F, 0.0F, 0.8F, 0.8F, 0.0F, -0.8F, 0.8F, 0.0F};
    const float normals[] = {0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    const float uvs[] = {0.0F, 1.0F, 1.0F, 1.0F, 1.0F, 0.0F, 0.0F, 0.0F};
    const float tangents[] = {1.0F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, 0.0F, 1.0F,
                              1.0F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    for (float value : positions)
    {
        AppendF32(bin, value);
    }
    for (float value : normals)
    {
        AppendF32(bin, value);
    }
    for (float value : uvs)
    {
        AppendF32(bin, value);
    }
    if (withTangent)
    {
        for (float value : tangents)
        {
            AppendF32(bin, value);
        }
    }
    const std::uint32_t indices[] = {0U, 1U, 3U, 1U, 2U, 3U};
    for (std::uint32_t index : indices)
    {
        AppendU32(bin, index);
    }
    return bin;
}

inline std::string MakeQuadGltf(const char* binUri, bool withMaterial, bool withTangent, const char* baseColor)
{
    const std::uint32_t tangentBytes = withTangent ? 64U : 0U;
    const std::uint32_t indexOffset = 48U + 48U + 32U + tangentBytes;
    std::string json = std::string("{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],") +
                       "\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,"
                       "\"NORMAL\":1,\"TEXCOORD_0\":2";
    if (withTangent)
    {
        json += ",\"TANGENT\":3";
    }
    json += '}';
    if (withMaterial)
    {
        json += ",\"material\":0";
    }
    json += withTangent ? ",\"indices\":4}]}]," : ",\"indices\":3}]}],";
    if (withMaterial)
    {
        json += "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":";
        json += baseColor;
        json += ",\"metallicFactor\":0,\"roughnessFactor\":1}}],";
    }
    json += "\"accessors\":["
            "{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\",\"max\":[0.8,0.8,0],"
            "\"min\":[-0.8,-0.8,0]},"
            "{\"bufferView\":1,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},"
            "{\"bufferView\":2,\"componentType\":5126,\"count\":4,\"type\":\"VEC2\"}";
    if (withTangent)
    {
        json += ",{\"bufferView\":3,\"componentType\":5126,\"count\":4,\"type\":\"VEC4\"},"
                "{\"bufferView\":4,\"componentType\":5125,\"count\":6,\"type\":\"SCALAR\"}";
    }
    else
    {
        json += ",{\"bufferView\":3,\"componentType\":5125,\"count\":6,\"type\":\"SCALAR\"}";
    }
    json += "],\"bufferViews\":["
            "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":48},"
            "{\"buffer\":0,\"byteOffset\":48,\"byteLength\":48},"
            "{\"buffer\":0,\"byteOffset\":96,\"byteLength\":32}";
    if (withTangent)
    {
        json +=
            ",{\"buffer\":0,\"byteOffset\":128,\"byteLength\":64},{\"buffer\":0,\"byteOffset\":192,\"byteLength\":24}";
    }
    else
    {
        json += ",{\"buffer\":0,\"byteOffset\":128,\"byteLength\":24}";
    }
    json += "],\"buffers\":[{\"byteLength\":";
    json += std::to_string(indexOffset + 24U);
    json += ",\"uri\":\"";
    json += binUri;
    json += "\"}]}";
    return json;
}

inline std::vector<std::uint8_t> SolidRgba(std::uint32_t width, std::uint32_t height, std::uint8_t r, std::uint8_t g,
                                           std::uint8_t b, std::uint8_t a = 255U)
{
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * height * 4U);
    for (std::size_t i = 0U; i < pixels.size(); i += 4U)
    {
        pixels[i] = r;
        pixels[i + 1U] = g;
        pixels[i + 2U] = b;
        pixels[i + 3U] = a;
    }
    return pixels;
}

[[nodiscard]] inline MJQ::RHI::Device CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion version)
{
    MJQ::RHI::DeviceDesc desc{};
    desc.openGLVersion = version;
    desc.headless = true;
    auto created = MJQ::RHI::Device::Create(desc);
    if (!created)
    {
        const MJQ::Core::ErrorCode code = created.GetError().code;
        if (code == MJQ::RHI::ToErrorCode(MJQ::RHI::RhiError::ContextCreationFailed) ||
            code == MJQ::RHI::ToErrorCode(MJQ::RHI::RhiError::UnsupportedVersion))
        {
            SKIP("OpenGL device creation is unavailable on this host");
        }
        FAIL("Device::Create failed with unexpected error");
    }
    return static_cast<MJQ::RHI::Device&&>(created.Value());
}

[[nodiscard]] inline MJQ::Resource::ResourceManager MakeManager(const TempAssetRoot& root)
{
    auto created = MJQ::Resource::ResourceManager::Create({.assetRoot = root.CStr()});
    REQUIRE(created.HasValue());
    return static_cast<MJQ::Resource::ResourceManager&&>(created.Value());
}

[[nodiscard]] inline MJQ::Renderer::RenderSystem MakeRenderer(MJQ::RHI::Device& device,
                                                              MJQ::Resource::ResourceManager& resources,
                                                              MJQ::Renderer::RendererConfig config = {})
{
    config.device = &device;
    config.resourceManager = &resources;
    auto created = MJQ::Renderer::RenderSystem::Create(config);
    REQUIRE(created.HasValue());
    return static_cast<MJQ::Renderer::RenderSystem&&>(created.Value());
}

struct OffscreenTarget
{
    MJQ::RHI::TextureHandle color{};
    MJQ::RHI::TextureHandle depth{};
    MJQ::RHI::Format colorFormat = MJQ::RHI::Format::RGBA8Unorm;
    MJQ::RHI::Format depthFormat = MJQ::RHI::Format::Depth24PlusStencil8;
    std::uint32_t width = kTargetSize;
    std::uint32_t height = kTargetSize;
};

[[nodiscard]] inline OffscreenTarget CreateTarget(MJQ::RHI::Device& device, MJQ::RHI::Format colorFormat,
                                                  MJQ::RHI::Format depthFormat = MJQ::RHI::Format::Depth24PlusStencil8)
{
    using MJQ::Core::operator|;
    OffscreenTarget target{};
    target.colorFormat = colorFormat;
    target.depthFormat = depthFormat;
    MJQ::RHI::TextureDesc colorDesc{};
    colorDesc.width = target.width;
    colorDesc.height = target.height;
    colorDesc.format = colorFormat;
    colorDesc.usage =
        MJQ::RHI::TextureUsage::RenderAttachment | MJQ::RHI::TextureUsage::CopySrc | MJQ::RHI::TextureUsage::Sampled;
    auto color = device.CreateTexture(colorDesc);
    REQUIRE(color.HasValue());
    target.color = color.Value();

    if (depthFormat != MJQ::RHI::Format::Undefined)
    {
        MJQ::RHI::TextureDesc depthDesc{};
        depthDesc.width = target.width;
        depthDesc.height = target.height;
        depthDesc.format = depthFormat;
        depthDesc.usage = MJQ::RHI::TextureUsage::RenderAttachment;
        auto depth = device.CreateTexture(depthDesc);
        REQUIRE(depth.HasValue());
        target.depth = depth.Value();
    }
    return target;
}

inline void DestroyTarget(MJQ::RHI::Device& device, OffscreenTarget& target)
{
    if (target.depth.IsValid())
    {
        device.DestroyTexture(target.depth);
    }
    device.DestroyTexture(target.color);
    target = OffscreenTarget{};
}

[[nodiscard]] inline MJQ::Renderer::RenderTargetDesc MakeTargetDesc(const OffscreenTarget& target)
{
    MJQ::Renderer::RenderTargetDesc desc{};
    desc.colorTexture = target.color;
    desc.depthStencilTexture = target.depth;
    desc.width = target.width;
    desc.height = target.height;
    desc.colorFormat = target.colorFormat;
    desc.depthStencilFormat = target.depthFormat;
    return desc;
}

[[nodiscard]] inline MJQ::Renderer::RenderCameraView MakeLookCamera(const MJQ::Core::Math::Mat4& cameraWorld)
{
    MJQ::Renderer::RenderCameraView camera{};
    auto view = MJQ::Renderer::MakeViewMatrixFromWorld(cameraWorld);
    REQUIRE(view.HasValue());
    camera.viewMatrix = view.Value();
    camera.position = cameraWorld.TransformPoint(MJQ::Core::Math::Vec3::Zero());
    camera.projection = MJQ::Renderer::RenderCameraProjection::Perspective;
    camera.verticalFovRadians = MJQ::Core::Math::Radians(90.0F);
    camera.aspectRatio = 1.0F;
    camera.nearPlane = 0.1F;
    camera.farPlane = 10.0F;
    camera.clearColor = MJQ::Core::Math::Vec4{0.0F, 0.0F, 0.0F, 1.0F};
    return camera;
}

[[nodiscard]] inline float HalfToFloat(std::uint16_t bits) noexcept
{
    const std::uint32_t bits32 = bits;
    const std::uint32_t sign = (bits32 >> 15U) << 31U;
    std::uint32_t exponent = (bits32 >> 10U) & 0x1FU;
    std::uint32_t mantissa = bits32 & 0x3FFU;
    std::uint32_t out = 0U;
    if (exponent == 0U)
    {
        if (mantissa == 0U)
        {
            out = sign;
        }
        else
        {
            exponent = 127U - 15U + 1U;
            while ((mantissa & 0x400U) == 0U)
            {
                mantissa <<= 1U;
                --exponent;
            }
            mantissa &= 0x3FFU;
            out = sign | (exponent << 23U) | (mantissa << 13U);
        }
    }
    else if (exponent == 31U)
    {
        out = sign | 0x7F800000U | (mantissa << 13U);
    }
    else
    {
        out = sign | ((exponent + (127U - 15U)) << 23U) | (mantissa << 13U);
    }
    float value = 0.0F;
    std::memcpy(&value, &out, sizeof(float));
    return value;
}

[[nodiscard]] inline MJQ::Renderer::RenderCameraView MakeOrthoCamera()
{
    MJQ::Renderer::RenderCameraView camera{};
    camera.viewMatrix = MJQ::Core::Math::Mat4::Identity();
    camera.position = MJQ::Core::Math::Vec3::Zero();
    camera.projection = MJQ::Renderer::RenderCameraProjection::Orthographic;
    camera.orthoHalfHeight = 1.0F;
    camera.aspectRatio = 1.0F;
    camera.nearPlane = 0.1F;
    camera.farPlane = 10.0F;
    camera.clearColor = MJQ::Core::Math::Vec4{0.0F, 0.0F, 0.0F, 1.0F};
    return camera;
}

inline void FillQuad(MJQ::Resource::ModelVertex* vertices, std::uint32_t* indices, float z, float extent,
                     const MJQ::Core::Math::Vec4& tangent)
{
    const MJQ::Core::Math::Vec3 normal{0.0F, 0.0F, -1.0F};
    vertices[0] = {MJQ::Core::Math::Vec3{-extent, -extent, z}, normal, tangent, MJQ::Core::Math::Vec2{0.0F, 1.0F}};
    vertices[1] = {MJQ::Core::Math::Vec3{extent, -extent, z}, normal, tangent, MJQ::Core::Math::Vec2{1.0F, 1.0F}};
    vertices[2] = {MJQ::Core::Math::Vec3{extent, extent, z}, normal, tangent, MJQ::Core::Math::Vec2{1.0F, 0.0F}};
    vertices[3] = {MJQ::Core::Math::Vec3{-extent, extent, z}, normal, tangent, MJQ::Core::Math::Vec2{0.0F, 0.0F}};
    indices[0] = 0U;
    indices[1] = 3U;
    indices[2] = 1U;
    indices[3] = 1U;
    indices[4] = 3U;
    indices[5] = 2U;
}

inline void WriteCubeFace(MJQ::Resource::ModelVertex* vertices, std::uint32_t* indices, std::uint32_t face,
                          const MJQ::Core::Math::Vec3& a, const MJQ::Core::Math::Vec3& b,
                          const MJQ::Core::Math::Vec3& c, const MJQ::Core::Math::Vec3& d,
                          const MJQ::Core::Math::Vec3& normal, const MJQ::Core::Math::Vec4& tangent)
{
    const std::uint32_t base = face * 4U;
    vertices[base + 0U] = {a, normal, tangent, MJQ::Core::Math::Vec2{0.0F, 1.0F}};
    vertices[base + 1U] = {b, normal, tangent, MJQ::Core::Math::Vec2{1.0F, 1.0F}};
    vertices[base + 2U] = {c, normal, tangent, MJQ::Core::Math::Vec2{1.0F, 0.0F}};
    vertices[base + 3U] = {d, normal, tangent, MJQ::Core::Math::Vec2{0.0F, 0.0F}};
    const std::uint32_t indexBase = face * 6U;
    indices[indexBase + 0U] = base + 0U;
    indices[indexBase + 1U] = base + 3U;
    indices[indexBase + 2U] = base + 1U;
    indices[indexBase + 3U] = base + 1U;
    indices[indexBase + 4U] = base + 3U;
    indices[indexBase + 5U] = base + 2U;
}

inline void FillCube(MJQ::Resource::ModelVertex* vertices, std::uint32_t* indices, const MJQ::Core::Math::Vec3& center,
                     float halfExtent, bool authoredTangents)
{
    const MJQ::Core::Math::Vec4 sentinel{1.0F, 0.0F, 0.0F, 1.0F};
    const auto tangentOrSentinel = [authoredTangents, sentinel](float x, float y, float z, float w)
    { return authoredTangents ? MJQ::Core::Math::Vec4{x, y, z, w} : sentinel; };
    const float x0 = center.x - halfExtent;
    const float x1 = center.x + halfExtent;
    const float y0 = center.y - halfExtent;
    const float y1 = center.y + halfExtent;
    const float z0 = center.z - halfExtent;
    const float z1 = center.z + halfExtent;
    WriteCubeFace(vertices, indices, 0U, {x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}, {0.0F, 0.0F, -1.0F},
                  tangentOrSentinel(1.0F, 0.0F, 0.0F, 1.0F));
    WriteCubeFace(vertices, indices, 1U, {x1, y0, z1}, {x0, y0, z1}, {x0, y1, z1}, {x1, y1, z1}, {0.0F, 0.0F, 1.0F},
                  tangentOrSentinel(-1.0F, 0.0F, 0.0F, 1.0F));
    WriteCubeFace(vertices, indices, 2U, {x1, y0, z0}, {x1, y0, z1}, {x1, y1, z1}, {x1, y1, z0}, {1.0F, 0.0F, 0.0F},
                  tangentOrSentinel(0.0F, 0.0F, 1.0F, 1.0F));
    WriteCubeFace(vertices, indices, 3U, {x0, y0, z1}, {x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1}, {-1.0F, 0.0F, 0.0F},
                  tangentOrSentinel(0.0F, 0.0F, -1.0F, 1.0F));
    WriteCubeFace(vertices, indices, 4U, {x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}, {0.0F, 1.0F, 0.0F},
                  tangentOrSentinel(1.0F, 0.0F, 0.0F, 1.0F));
    WriteCubeFace(vertices, indices, 5U, {x0, y0, z1}, {x1, y0, z1}, {x1, y0, z0}, {x0, y0, z0}, {0.0F, -1.0F, 0.0F},
                  tangentOrSentinel(1.0F, 0.0F, 0.0F, 1.0F));
}

[[nodiscard]] inline std::vector<std::byte> ReadbackRgba8(MJQ::RHI::Device& device, MJQ::RHI::TextureHandle texture,
                                                          std::uint32_t width, std::uint32_t height)
{
    std::vector<std::byte> bytes(static_cast<std::size_t>(width) * height * 4U);
    REQUIRE(device.ReadbackTexture(texture, 0U, 0U, bytes).HasValue());
    return bytes;
}

struct PixelCoord
{
    std::uint32_t x = 0U;
    std::uint32_t y = 0U;
    bool found = false;
};

[[nodiscard]] inline std::uint8_t PixelChannel(const std::vector<std::byte>& pixels, std::uint32_t width,
                                               std::uint32_t x, std::uint32_t y, std::uint32_t channel)
{
    const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * 4U + channel;
    REQUIRE(offset < pixels.size());
    return static_cast<std::uint8_t>(pixels[offset]);
}

[[nodiscard]] inline int PixelLuma(const std::vector<std::byte>& pixels, std::uint32_t width, std::uint32_t x,
                                   std::uint32_t y)
{
    return static_cast<int>(PixelChannel(pixels, width, x, y, 0U)) +
           static_cast<int>(PixelChannel(pixels, width, x, y, 1U)) +
           static_cast<int>(PixelChannel(pixels, width, x, y, 2U));
}

inline void ConvertBgraToRgba(std::vector<std::byte>& pixels)
{
    for (std::size_t i = 0U; i + 3U < pixels.size(); i += 4U)
    {
        const std::byte blue = pixels[i];
        pixels[i] = pixels[i + 2U];
        pixels[i + 2U] = blue;
    }
}

inline void RequireBuffersNear(const std::vector<std::byte>& left, const std::vector<std::byte>& right,
                               int tolerance = 1)
{
    REQUIRE(left.size() == right.size());
    for (std::size_t i = 0U; i < left.size(); ++i)
    {
        const int delta = static_cast<int>(static_cast<std::uint8_t>(left[i])) -
                          static_cast<int>(static_cast<std::uint8_t>(right[i]));
        REQUIRE(delta <= tolerance);
        REQUIRE(delta >= -tolerance);
    }
}

[[nodiscard]] inline bool PixelNear(const std::vector<std::byte>& pixels, std::uint32_t width, std::uint32_t x,
                                    std::uint32_t y, std::uint8_t r, std::uint8_t g, std::uint8_t b,
                                    std::uint8_t tolerance)
{
    const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * 4U;
    if (offset + 2U >= pixels.size())
    {
        return false;
    }
    const auto pr = static_cast<std::uint8_t>(pixels[offset]);
    const auto pg = static_cast<std::uint8_t>(pixels[offset + 1U]);
    const auto pb = static_cast<std::uint8_t>(pixels[offset + 2U]);
    const auto within = [tolerance](std::uint8_t actual, std::uint8_t expected)
    { return actual + tolerance >= expected && actual <= expected + tolerance; };
    return within(pr, r) && within(pg, g) && within(pb, b);
}

[[nodiscard]] inline PixelCoord FindPixelNear(const std::vector<std::byte>& pixels, std::uint32_t width,
                                              std::uint32_t height, std::uint32_t x0, std::uint32_t y0,
                                              std::uint32_t x1, std::uint32_t y1, std::uint8_t r, std::uint8_t g,
                                              std::uint8_t b, std::uint8_t tolerance)
{
    PixelCoord best{};
    std::uint32_t bestDistance = 0xFFFFFFFFU;
    const std::uint32_t centerX = (x0 + x1) / 2U;
    const std::uint32_t centerY = (y0 + y1) / 2U;
    const std::uint32_t maxX = x1 < width ? x1 : (width == 0U ? 0U : width - 1U);
    const std::uint32_t maxY = y1 < height ? y1 : (height == 0U ? 0U : height - 1U);
    for (std::uint32_t y = y0; y <= maxY; ++y)
    {
        for (std::uint32_t x = x0; x <= maxX; ++x)
        {
            if (!PixelNear(pixels, width, x, y, r, g, b, tolerance))
            {
                continue;
            }
            const std::uint32_t dx = x > centerX ? x - centerX : centerX - x;
            const std::uint32_t dy = y > centerY ? y - centerY : centerY - y;
            const std::uint32_t distance = dx + dy;
            if (!best.found || distance < bestDistance)
            {
                best.x = x;
                best.y = y;
                best.found = true;
                bestDistance = distance;
            }
        }
    }
    return best;
}

inline void RequirePixelNear(const std::vector<std::byte>& pixels, std::uint32_t width, std::uint32_t x,
                             std::uint32_t y, std::uint8_t r, std::uint8_t g, std::uint8_t b,
                             std::uint8_t tolerance = 8U)
{
    const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * 4U;
    REQUIRE(offset + 2U < pixels.size());
    const auto pr = static_cast<std::uint8_t>(pixels[offset]);
    const auto pg = static_cast<std::uint8_t>(pixels[offset + 1U]);
    const auto pb = static_cast<std::uint8_t>(pixels[offset + 2U]);
    REQUIRE(pr + tolerance >= r);
    REQUIRE(pr <= r + tolerance);
    REQUIRE(pg + tolerance >= g);
    REQUIRE(pg <= g + tolerance);
    REQUIRE(pb + tolerance >= b);
    REQUIRE(pb <= b + tolerance);
}

inline void RequireError(const MJQ::Core::Error& error, MJQ::Renderer::RendererError expected)
{
    REQUIRE(error.code == MJQ::Renderer::ToErrorCode(expected));
}

inline void RequireHalfNear(const std::vector<std::byte>& pixels, std::uint32_t width, std::uint32_t x, std::uint32_t y,
                            float r, float g, float b, float tolerance = 0.05F)
{
    const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * 8U;
    REQUIRE(offset + 5U < pixels.size());
    std::uint16_t hr = 0U;
    std::uint16_t hg = 0U;
    std::uint16_t hb = 0U;
    std::memcpy(&hr, pixels.data() + offset, 2U);
    std::memcpy(&hg, pixels.data() + offset + 2U, 2U);
    std::memcpy(&hb, pixels.data() + offset + 4U, 2U);
    REQUIRE(std::fabs(HalfToFloat(hr) - r) <= tolerance);
    REQUIRE(std::fabs(HalfToFloat(hg) - g) <= tolerance);
    REQUIRE(std::fabs(HalfToFloat(hb) - b) <= tolerance);
}
} // namespace MjqRendererTest
