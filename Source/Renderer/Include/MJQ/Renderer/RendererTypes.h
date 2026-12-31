#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Memory.h>

#include <cstdint>

namespace MJQ::RHI
{
class Device;
}

namespace MJQ::Resource
{
class ResourceManager;
}

namespace MJQ::Debug
{
class DebugContext;
}

namespace MJQ::Renderer
{
/**
 * @brief Sentinel nodeIndex selecting whole-model expansion instead of a single ModelView node.
 */
inline constexpr std::uint32_t kAllModelNodes = 0xFFFFFFFFU;

/**
 * @brief Maximum directional lights accepted in a single RenderSceneView.
 */
inline constexpr std::uint32_t kMaxDirectionalLights = 4U;

/**
 * @brief Maximum punctual (point or spot) lights accepted in a single RenderSceneView.
 */
inline constexpr std::uint32_t kMaxPunctualLights = 32U;

/**
 * @brief Startup pipeline selection. 1.0 implements Forward only.
 */
enum class PipelineType : std::uint8_t
{
    Forward = 0,
    Deferred = 1
};

/**
 * @brief Clip-depth policy used when creating a RenderSystem.
 *
 * Auto selects ReversedZeroToOne when the Device reports supportsZeroToOneClipDepth, otherwise MinusOneToOne.
 */
enum class ClipDepthPolicy : std::uint8_t
{
    Auto = 0,
    MinusOneToOne = 1,
    ZeroToOne = 2,
    ReversedZeroToOne = 3
};

/**
 * @brief Optional tone-mapping operator applied to lit and skybox radiance.
 */
enum class ToneMapMode : std::uint8_t
{
    Disabled = 0,
    Reinhard = 1,
    AcesApprox = 2
};

/**
 * @brief Built-in material shading models supported by 1.0.
 */
enum class ShadingModel : std::uint8_t
{
    StandardPbr = 0,
    Unlit = 1
};

/**
 * @brief Creation parameters and capacity limits for a RenderSystem.
 *
 * device and resourceManager are required and must outlive the RenderSystem. debugContext, logger, and
 * allocator are optional non-owning pointers. shaderPathPrefix is copied during Create.
 */
struct RendererConfig
{
    RHI::Device* device = nullptr;
    Resource::ResourceManager* resourceManager = nullptr;
    Debug::DebugContext* debugContext = nullptr;
    Core::Logger* logger = nullptr;
    Core::Allocator* allocator = nullptr;
    PipelineType pipeline = PipelineType::Forward;
    ClipDepthPolicy clipDepthPolicy = ClipDepthPolicy::Auto;
    const char* shaderPathPrefix = "Shaders";
    std::uint32_t maxProceduralMeshes = 1024U;
    std::uint32_t maxCustomMaterials = 2048U;
    std::uint32_t maxExpandedDrawsPerFrame = 16384U;
    std::uint32_t maxDebugLineVerticesPerFrame = 262144U;
    std::uint32_t maxCachedPipelines = 128U;
    float maxAnisotropy = 4.0F;
};

/**
 * @brief Read-only per-frame and cache statistics snapshot.
 *
 * skippedDrawItemCount includes soft-skipped invalid draw items, draws truncated by
 * maxExpandedDrawsPerFrame, and draws skipped after pipeline-cache overflow.
 */
struct RendererStats
{
    std::uint32_t drawCallCount = 0U;
    std::uint32_t triangleCount = 0U;
    std::uint32_t debugLineCount = 0U;
    /**
     * @brief Soft-skipped invalid draws, expansion truncations, and pipeline-cache overflow skips.
     */
    std::uint32_t skippedDrawItemCount = 0U;
    std::uint32_t skippedLightCount = 0U;
    std::uint32_t clippedLightCount = 0U;
    std::uint32_t clippedDebugVertexCount = 0U;
    std::uint32_t drainedResourceEventCount = 0U;
    std::uint32_t pipelineSwitchCount = 0U;
    std::uint32_t materialBindCount = 0U;
    std::uint32_t cachedModelCount = 0U;
    std::uint32_t cachedTexture2DCount = 0U;
    std::uint32_t cachedCubemapCount = 0U;
    std::uint32_t proceduralMeshCount = 0U;
    std::uint32_t customMaterialCount = 0U;
    std::uint32_t cachedPipelineCount = 0U;
    std::uint64_t estimatedGpuBufferBytes = 0U;
    std::uint64_t estimatedGpuTextureBytes = 0U;
};
} // namespace MJQ::Renderer
