#pragma once

#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Resource/ResourceHandles.h>

#include <cstddef>
#include <cstdint>

namespace MJQ::Resource
{
/**
 * @brief Immutable CPU view of a raw byte-block asset.
 *
 * Pointers remain valid until the matching Unload/Reload is retired by FlushRetired or Shutdown.
 */
struct BlobView
{
    const std::byte* data = nullptr;
    std::size_t sizeBytes = 0U;
    std::uint32_t contentVersion = 0U;
    const char* virtualPath = nullptr;
};

/**
 * @brief Shader source encoding. Values match RHI::ShaderFormat without creating a Resource-to-RHI dependency.
 */
enum class ShaderSourceFormat : std::uint8_t
{
    GlslSource = 0,
    Spirv = 1,
    Dxil = 2
};

/**
 * @brief Optional shader stage hint inferred from the file extension or supplied by the caller.
 */
enum class ShaderStageHint : std::uint8_t
{
    Unknown = 0,
    Vertex = 1,
    Fragment = 2,
    Compute = 3,
    Geometry = 4,
    TessControl = 5,
    TessEvaluation = 6
};

/**
 * @brief Immutable CPU view of a shader byte-block plus format tag.
 */
struct ShaderView
{
    ShaderSourceFormat format = ShaderSourceFormat::GlslSource;
    ShaderStageHint stage = ShaderStageHint::Unknown;
    const std::byte* data = nullptr;
    std::size_t sizeBytes = 0U;
    std::uint32_t contentVersion = 0U;
    const char* virtualPath = nullptr;
};

/**
 * @brief CPU pixel formats produced by Resource image decoding.
 *
 * Future HDR formats append at the end of this enumeration.
 */
enum class ImagePixelFormat : std::uint16_t
{
    R8Unorm = 0,
    RG8Unorm = 1,
    RGBA8Unorm = 2,
    RGBA8Srgb = 3
};

/**
 * @brief Image decode options that participate in the image cache key.
 */
struct ImageLoadOptions
{
    bool forceRgba = true;
    bool srgb = false;
};

/**
 * @brief Immutable CPU view of a decoded top-down image.
 *
 * pixels is tightly packed: rowPitchBytes == width * channels. Row 0 is the top of the image.
 */
struct ImageView
{
    ImagePixelFormat format = ImagePixelFormat::RGBA8Unorm;
    std::uint32_t width = 0U;
    std::uint32_t height = 0U;
    std::uint32_t channels = 0U;
    std::uint32_t rowPitchBytes = 0U;
    bool isSrgb = false;
    bool isEmbedded = false;
    const std::byte* pixels = nullptr;
    std::size_t sizeBytes = 0U;
    std::uint32_t contentVersion = 0U;
    const char* virtualPath = nullptr;
};

/**
 * @brief glTF alpha coverage mode copied into MaterialDataView.
 */
enum class AlphaMode : std::uint8_t
{
    Opaque = 0,
    Mask = 1,
    Blend = 2
};

/**
 * @brief Compact model vertex in left-handed engine space.
 */
struct ModelVertex
{
    Core::Math::Vec3 position{};
    Core::Math::Vec3 normal{};
    Core::Math::Vec4 tangent{};
    Core::Math::Vec2 uv0{};
};

static_assert(sizeof(ModelVertex) == 48U, "ModelVertex must stay 48 bytes for the Resource ABI.");

/**
 * @brief Sub-range of the global ModelView vertex and index arrays.
 *
 * Indices are 32-bit local indices relative to firstVertex. materialIndex == -1 selects the default material.
 */
struct MeshPrimitiveView
{
    std::uint32_t firstVertex = 0U;
    std::uint32_t vertexCount = 0U;
    std::uint32_t firstIndex = 0U;
    std::uint32_t indexCount = 0U;
    std::int32_t materialIndex = -1;
    Core::Math::Aabb localBounds{};
};

/**
 * @brief PBR metallic-roughness material factors and optional texture handles.
 *
 * Missing textures are ImageHandle::Invalid(). Callers that retain these handles must AddRef them.
 */
struct MaterialDataView
{
    Core::Math::Vec4 baseColorFactor{1.0F, 1.0F, 1.0F, 1.0F};
    float metallicFactor = 1.0F;
    float roughnessFactor = 1.0F;
    Core::Math::Vec3 emissiveFactor{};
    float alphaCutoff = 0.5F;
    AlphaMode alphaMode = AlphaMode::Opaque;
    bool doubleSided = false;
    ImageHandle baseColorTexture = ImageHandle::Invalid();
    ImageHandle metallicRoughnessTexture = ImageHandle::Invalid();
    ImageHandle normalTexture = ImageHandle::Invalid();
    ImageHandle occlusionTexture = ImageHandle::Invalid();
    ImageHandle emissiveTexture = ImageHandle::Invalid();
};

/**
 * @brief Model node stored in parent-before-child topological order.
 *
 * hasNegativeScale is true when the converted local matrix determinant is negative. Renderer must flip
 * winding when drawing instances of such nodes.
 */
struct ModelNodeView
{
    const char* name = nullptr;
    std::int32_t parentIndex = -1;
    Core::Math::Mat4 localTransform{};
    std::uint32_t firstPrimitive = 0U;
    std::uint32_t primitiveCount = 0U;
    bool hasNegativeScale = false;
};

/**
 * @brief Immutable CPU view of a decoded glTF 2.0 model after left-handed conversion.
 */
struct ModelView
{
    const ModelVertex* vertices = nullptr;
    std::uint32_t vertexCount = 0U;
    const std::uint32_t* indices = nullptr;
    std::uint32_t indexCount = 0U;
    const MeshPrimitiveView* primitives = nullptr;
    std::uint32_t primitiveCount = 0U;
    const MaterialDataView* materials = nullptr;
    std::uint32_t materialCount = 0U;
    const ModelNodeView* nodes = nullptr;
    std::uint32_t nodeCount = 0U;
    const ImageHandle* textureDependencies = nullptr;
    std::uint32_t textureDependencyCount = 0U;
    Core::Math::Aabb bounds{};
    std::uint32_t contentVersion = 0U;
    const char* virtualPath = nullptr;
};
} // namespace MJQ::Resource
