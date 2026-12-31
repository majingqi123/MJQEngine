#pragma once

#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Renderer/RendererTypes.h>
#include <MJQ/Resource/ResourceData.h>
#include <MJQ/Resource/ResourceHandles.h>

#include <cstdint>

namespace MJQ::Renderer
{
/**
 * @brief Built-in standard material parameters and optional texture overrides.
 *
 * Missing textures use ImageHandle::Invalid(). RenderSystem does not AddRef texture handles.
 */
struct MaterialDesc
{
    ShadingModel shadingModel = ShadingModel::StandardPbr;
    Core::Math::Vec4 baseColorFactor{1.0F, 1.0F, 1.0F, 1.0F};
    float metallicFactor = 1.0F;
    float roughnessFactor = 1.0F;
    Core::Math::Vec3 emissiveFactor{0.0F, 0.0F, 0.0F};
    float normalScale = 1.0F;
    float occlusionStrength = 1.0F;
    float alphaCutoff = 0.5F;
    Resource::AlphaMode alphaMode = Resource::AlphaMode::Opaque;
    bool doubleSided = false;
    Resource::ImageHandle baseColorTexture{};
    Resource::ImageHandle metallicRoughnessTexture{};
    Resource::ImageHandle normalTexture{};
    Resource::ImageHandle occlusionTexture{};
    Resource::ImageHandle emissiveTexture{};
};

/**
 * @brief Procedural mesh creation parameters using Resource::ModelVertex and 32-bit indices.
 *
 * vertices, indices, and counts are borrowed only for the synchronous CreateMesh call.
 * indexCount must be greater than 0, a multiple of 3, and every index must be less than vertexCount.
 */
struct ProceduralMeshDesc
{
    const Resource::ModelVertex* vertices = nullptr;
    std::uint32_t vertexCount = 0U;
    const std::uint32_t* indices = nullptr;
    std::uint32_t indexCount = 0U;
    Core::Math::Aabb localBounds{};
};
} // namespace MJQ::Renderer
