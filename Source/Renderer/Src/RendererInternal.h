#pragma once

#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Debug/DebugDrawTypes.h>
#include <MJQ/RHI/CommandList.h>
#include <MJQ/RHI/Pipeline.h>
#include <MJQ/RHI/RhiHandles.h>
#include <MJQ/RHI/RhiTypes.h>
#include <MJQ/Renderer/Material.h>
#include <MJQ/Renderer/RenderSceneView.h>
#include <MJQ/Renderer/RenderSystem.h>
#include <MJQ/Renderer/RendererHandles.h>
#include <MJQ/Renderer/RendererTypes.h>
#include <MJQ/Resource/ResourceData.h>
#include <MJQ/Resource/ResourceHandles.h>
#include <MJQ/Resource/ResourceTypes.h>

#include <cstddef>
#include <cstdint>

#include "RenderGraph.h"
#include "RenderGraphTransientPool.h"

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
inline constexpr std::uint32_t kMaxShaderPathPrefixBytes = 128U;
inline constexpr std::uint32_t kBuiltinShaderCount = 6U;
inline constexpr std::uint32_t kMaxCachedCubemaps = 8U;
inline constexpr std::uint32_t kPerFrameUniformBytes = 2464U;
inline constexpr std::uint32_t kPerMaterialUniformBytes = 64U;
inline constexpr std::uint32_t kPerDrawUniformBytes = 160U;
inline constexpr std::uint32_t kMaxDrainEventsPerPass = 256U;

enum class TargetColorSpace : std::uint8_t
{
    HardwareSrgb = 0,
    ManualSrgb = 1,
    LinearHdr = 2
};

enum class PipelineProgram : std::uint8_t
{
    ForwardPbr = 0,
    Skybox = 1,
    DebugLine = 2
};

enum class BuiltinShaderIndex : std::uint8_t
{
    ForwardPbrVert = 0,
    ForwardPbrFrag = 1,
    SkyboxVert = 2,
    SkyboxFrag = 3,
    DebugLineVert = 4,
    DebugLineFrag = 5
};

struct DirectionalLightStd140
{
    float directionIntensity[4]{};
    float color[4]{};
};

struct PunctualLightStd140
{
    float positionType[4]{};
    float directionRange[4]{};
    float colorIntensity[4]{};
    float coneAngles[4]{};
};

struct PerFrameStd140
{
    float view[16]{};
    float projection[16]{};
    float viewProjection[16]{};
    float cameraPosition[4]{};
    float ambientColorIntensity[4]{};
    float exposureParams[4]{};
    std::uint32_t frameCounts[4]{};
    float frameFlags[4]{};
    float reserved0[4]{};
    DirectionalLightStd140 directionalLights[kMaxDirectionalLights]{};
    PunctualLightStd140 punctualLights[kMaxPunctualLights]{};
};

struct PerMaterialStd140
{
    float baseColorFactor[4]{};
    float metallicRoughnessNormalOcclusion[4]{};
    float emissiveAndCutoff[4]{};
    std::uint32_t materialModes[4]{};
};

struct PerDrawStd140
{
    float world[16]{};
    float normalMatrix[16]{};
    float tintColor[4]{};
    std::uint32_t drawFlags[4]{};
};

static_assert(sizeof(PerFrameStd140) == kPerFrameUniformBytes);
static_assert(sizeof(PerMaterialStd140) == kPerMaterialUniformBytes);
static_assert(sizeof(PerDrawStd140) == kPerDrawUniformBytes);
static_assert(offsetof(PerFrameStd140, directionalLights) == 288U);
static_assert(offsetof(PerFrameStd140, punctualLights) == 416U);

struct Texture2DSlot
{
    Resource::ImageHandle image{};
    RHI::TextureHandle srgbTexture{};
    RHI::TextureHandle linearTexture{};
    std::uint32_t contentVersion = 0U;
    std::uint64_t srgbBytes = 0U;
    std::uint64_t linearBytes = 0U;
    bool occupied = false;
};

struct CubemapSlot
{
    Resource::ImageHandle faces[6]{};
    RHI::TextureHandle texture{};
    RHI::BindGroupHandle bindGroup{};
    std::uint32_t lastUsedFrame = 0U;
    std::uint64_t gpuBytes = 0U;
    bool occupied = false;
};

struct GpuPrimitive
{
    std::uint32_t firstIndex = 0U;
    std::uint32_t indexCount = 0U;
    std::int32_t vertexOffset = 0;
    std::int32_t materialIndex = -1;
    Core::Math::Aabb localBounds{};
    bool useDerivativeTangents = false;
};

struct GpuNode
{
    std::int32_t parentIndex = -1;
    Core::Math::Mat4 localTransform = Core::Math::Mat4::Identity();
    Core::Math::Mat4 accumulatedTransform = Core::Math::Mat4::Identity();
    std::uint32_t firstPrimitive = 0U;
    std::uint32_t primitiveCount = 0U;
    bool accumulatedNegativeScale = false;
};

struct CachedModel
{
    Resource::ModelHandle handle{};
    RHI::BufferHandle vertexBuffer{};
    RHI::BufferHandle indexBuffer{};
    GpuPrimitive* primitives = nullptr;
    GpuNode* nodes = nullptr;
    MaterialDesc* materials = nullptr;
    RHI::BindGroupHandle* materialBindGroups = nullptr;
    PerMaterialStd140* materialUniforms = nullptr;
    RHI::BufferHandle* materialUniformBuffers = nullptr;
    std::uint32_t primitiveCount = 0U;
    std::uint32_t nodeCount = 0U;
    std::uint32_t materialCount = 0U;
    std::uint32_t contentVersion = 0U;
    std::uint64_t gpuBytes = 0U;
    bool occupied = false;
};

struct MeshSlot
{
    std::uint32_t generation = 1U;
    bool alive = false;
    bool retired = false;
    RHI::BufferHandle vertexBuffer{};
    RHI::BufferHandle indexBuffer{};
    std::uint32_t vertexCount = 0U;
    std::uint32_t indexCount = 0U;
    Core::Math::Aabb localBounds{};
    bool useDerivativeTangents = false;
    std::uint64_t gpuBytes = 0U;
};

struct MaterialSlot
{
    std::uint32_t generation = 1U;
    bool alive = false;
    bool retired = false;
    bool bindGroupDirty = true;
    MaterialDesc desc{};
    PerMaterialStd140 uniforms{};
    RHI::BufferHandle uniformBuffer{};
    RHI::BindGroupHandle bindGroup{};
};

struct PipelineKey
{
    PipelineProgram program = PipelineProgram::ForwardPbr;
    RHI::CullMode cullMode = RHI::CullMode::Back;
    RHI::FrontFace frontFace = RHI::FrontFace::Clockwise;
    bool blendEnable = false;
    bool depthTestEnable = true;
    bool depthWriteEnable = true;
    RHI::CompareOp depthCompareOp = RHI::CompareOp::LessEqual;
    Core::Math::ClipDepthMode clipDepthMode = Core::Math::ClipDepthMode::MinusOneToOne;
    RHI::Format colorFormat = RHI::Format::RGBA8Unorm;
    RHI::Format depthStencilFormat = RHI::Format::Depth24PlusStencil8;
    RHI::PrimitiveTopology topology = RHI::PrimitiveTopology::TriangleList;
};

struct CachedPipeline
{
    PipelineKey key{};
    RHI::GraphicsPipelineHandle handle{};
    bool occupied = false;
};

struct GpuResourceCache
{
    RHI::Device* device = nullptr;
    Resource::ResourceManager* resourceManager = nullptr;
    Core::Allocator* allocator = nullptr;
    Core::Logger* logger = nullptr;
    RendererConfig config{};
    Core::Math::ClipDepthMode clipDepthMode = Core::Math::ClipDepthMode::MinusOneToOne;
    char shaderPathPrefix[kMaxShaderPathPrefixBytes + 1U]{};

    Resource::ShaderHandle resourceShaders[kBuiltinShaderCount]{};
    RHI::ShaderHandle rhiShaders[kBuiltinShaderCount]{};
    RHI::TextureHandle whiteSrgb{};
    RHI::TextureHandle whiteLinear{};
    RHI::TextureHandle flatNormal{};
    RHI::SamplerHandle sampler{};
    RHI::BindGroupLayoutHandle group0Layout{};
    RHI::BindGroupLayoutHandle pbrGroup1Layout{};
    RHI::BindGroupLayoutHandle pbrGroup2Layout{};
    RHI::BindGroupLayoutHandle skyboxGroup1Layout{};
    RHI::BufferHandle perFrameBuffer{};
    RHI::BindGroupHandle group0BindGroup{};
    RHI::BufferHandle perDrawBuffer{};
    RHI::BindGroupHandle perDrawBindGroup{};
    RHI::BufferHandle debugLineBuffer{};
    std::uint32_t perDrawStride = kPerDrawUniformBytes;
    std::uint32_t frameCounter = 0U;

    Texture2DSlot* textureSlots = nullptr;
    std::uint32_t textureSlotCapacity = 0U;
    CubemapSlot cubemaps[kMaxCachedCubemaps]{};
    CachedModel* models = nullptr;
    std::uint32_t modelCapacity = 0U;
    MeshSlot* meshes = nullptr;
    std::uint32_t* meshFreeList = nullptr;
    std::uint32_t meshFreeCount = 0U;
    MaterialSlot* materials = nullptr;
    std::uint32_t* materialFreeList = nullptr;
    std::uint32_t materialFreeCount = 0U;
    CachedPipeline* pipelines = nullptr;
    std::uint32_t pipelineCount = 0U;
    MaterialDesc defaultMaterial{};
    MaterialSlot defaultMaterialSlot{};

    [[nodiscard]] Core::Result<void> Initialize(RHI::Device& device, Resource::ResourceManager& resourceManager,
                                                Core::Allocator& allocator, Core::Logger* logger,
                                                const RendererConfig& config, const char* shaderPathPrefix,
                                                Core::Math::ClipDepthMode clipDepthMode) noexcept;
    void Shutdown() noexcept;
    [[nodiscard]] Core::Result<void> ProcessResourceEvents(RendererStats& stats) noexcept;
    [[nodiscard]] Core::Result<MeshHandle> CreateMesh(const ProceduralMeshDesc& desc) noexcept;
    [[nodiscard]] Core::Result<void> DestroyMesh(MeshHandle mesh) noexcept;
    [[nodiscard]] bool IsMeshValid(MeshHandle mesh) const noexcept;
    [[nodiscard]] Core::Result<MaterialHandle> CreateMaterial(const MaterialDesc& desc) noexcept;
    [[nodiscard]] Core::Result<void> UpdateMaterial(MaterialHandle material, const MaterialDesc& desc) noexcept;
    [[nodiscard]] Core::Result<MaterialDesc> GetMaterial(MaterialHandle material) const noexcept;
    [[nodiscard]] Core::Result<void> DestroyMaterial(MaterialHandle material) noexcept;
    [[nodiscard]] bool IsMaterialValid(MaterialHandle material) const noexcept;
    [[nodiscard]] MeshSlot* TryGetMesh(MeshHandle mesh) noexcept;
    [[nodiscard]] MaterialSlot* TryGetMaterial(MaterialHandle material) noexcept;
    [[nodiscard]] Core::Result<CachedModel*> EnsureModel(Resource::ModelHandle handle) noexcept;
    [[nodiscard]] Core::Result<RHI::TextureHandle> EnsureTexture2D(Resource::ImageHandle image, bool srgb) noexcept;
    [[nodiscard]] Core::Result<CubemapSlot*> EnsureCubemap(const Resource::ImageHandle* faces) noexcept;
    [[nodiscard]] Core::Result<void> EnsureMaterialBindGroup(MaterialSlot& slot) noexcept;
    [[nodiscard]] Core::Result<void> EnsureModelMaterialBindGroup(CachedModel& model,
                                                                  std::uint32_t materialIndex) noexcept;
    [[nodiscard]] Core::Result<RHI::GraphicsPipelineHandle> GetOrCreatePipeline(const PipelineKey& key) noexcept;
    void FillCacheStats(RendererStats& stats) const noexcept;
    void ClearPipelines() noexcept;

private:
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment) noexcept;
    void Deallocate(void* ptr, std::size_t size, std::size_t alignment) noexcept;
    [[nodiscard]] Core::Result<void> LoadBuiltinShaders() noexcept;
    [[nodiscard]] Core::Result<void> CreateSharedGpuObjects() noexcept;
    [[nodiscard]] Core::Result<RHI::TextureHandle>
    CreateSolidTexture(RHI::Format format, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) noexcept;
    [[nodiscard]] Core::Result<void> UploadImageTexture(Resource::ImageHandle image, bool srgb,
                                                        RHI::TextureHandle& outTexture) noexcept;
    void DestroyTexture2DSlot(Texture2DSlot& slot) noexcept;
    void DestroyCubemapSlot(CubemapSlot& slot) noexcept;
    void DestroyCachedModel(CachedModel& model) noexcept;
    void DestroyMeshSlot(MeshSlot& slot) noexcept;
    void DestroyMaterialSlot(MaterialSlot& slot) noexcept;
    void InvalidateImage(Resource::ImageHandle image) noexcept;
    void InvalidateModel(Resource::ModelHandle model) noexcept;
    [[nodiscard]] Core::Result<void> ReloadBuiltinShader(Resource::ShaderHandle handle) noexcept;
    [[nodiscard]] Core::Result<void> EnsureTextureCapacity(std::uint32_t index) noexcept;
    [[nodiscard]] Core::Result<void> EnsureModelCapacity(std::uint32_t index) noexcept;
    [[nodiscard]] bool DetectDerivativeTangents(const Resource::ModelVertex* vertices, std::uint32_t firstVertex,
                                                std::uint32_t vertexCount) const noexcept;
    void FillMaterialUniforms(const MaterialDesc& desc, PerMaterialStd140& outUniforms) const noexcept;
    [[nodiscard]] Core::Result<RHI::BindGroupHandle>
    CreatePbrMaterialBindGroup(const MaterialDesc& desc, RHI::BufferHandle uniformBuffer) noexcept;
};

struct ExpandedDraw
{
    RHI::BufferHandle vertexBuffer{};
    RHI::BufferHandle indexBuffer{};
    RHI::BindGroupHandle materialBindGroup{};
    std::uint32_t firstIndex = 0U;
    std::uint32_t indexCount = 0U;
    std::int32_t vertexOffset = 0;
    std::uint32_t originalOrder = 0U;
    std::uint64_t sortKey = 0U;
    float sortDepth = 0.0F;
    bool doubleSided = false;
    bool geomNeg = false;
    bool useDerivativeTangents = false;
    Resource::AlphaMode alphaMode = Resource::AlphaMode::Opaque;
    Core::Math::Mat4 world = Core::Math::Mat4::Identity();
    Core::Math::Vec4 tintColor{1.0F, 1.0F, 1.0F, 1.0F};
};

struct RenderSystem::Impl
{
    RendererConfig config{};
    Core::Allocator* allocator = nullptr;
    Core::Logger* logger = nullptr;
    RHI::Device* device = nullptr;
    Resource::ResourceManager* resourceManager = nullptr;
    Debug::DebugContext* debugContext = nullptr;
    PipelineType pipeline = PipelineType::Forward;
    Core::Math::ClipDepthMode clipDepthMode = Core::Math::ClipDepthMode::MinusOneToOne;
    char shaderPathPrefix[kMaxShaderPathPrefixBytes + 1U]{};
    RendererStats stats{};
    GpuResourceCache cache{};
    RenderGraphTransientPool transientPool{};
    RenderGraph renderGraph{};
    RHI::CommandList commandList{};
    ExpandedDraw* expandedDraws = nullptr;
    std::uint32_t* sortIndices = nullptr;
    std::uint32_t* sortScratch = nullptr;
    std::byte* perDrawStaging = nullptr;
    Debug::DebugLineVertex* debugStaging = nullptr;
    std::size_t perDrawStagingBytes = 0U;
    std::size_t debugStagingBytes = 0U;

    [[nodiscard]] Core::Result<void> AllocateFrameScratch() noexcept;
    void ReleaseFrameScratch() noexcept;
    [[nodiscard]] Core::Result<void> RenderForwardFrame(const RenderSceneView& view) noexcept;
};

[[nodiscard]] Core::Math::Mat3 ExtractLinearMat3(const Core::Math::Mat4& matrix) noexcept;
[[nodiscard]] bool IsFiniteMat4(const Core::Math::Mat4& matrix) noexcept;
[[nodiscard]] bool IsFiniteVec3(const Core::Math::Vec3& value) noexcept;
[[nodiscard]] bool ValidateShaderPathPrefix(const char* prefix, char* outPrefix, std::uint32_t outCapacity) noexcept;
[[nodiscard]] std::uint32_t AlignUpU32(std::uint32_t value, std::uint32_t alignment) noexcept;
void StoreMat4(const Core::Math::Mat4& matrix, float* out16) noexcept;
[[nodiscard]] Core::Math::Mat4 MakeNormalMatrix(const Core::Math::Mat4& world) noexcept;
[[nodiscard]] TargetColorSpace ColorSpaceFromFormat(RHI::Format format) noexcept;
[[nodiscard]] bool IsSupportedColorFormat(RHI::Format format) noexcept;
[[nodiscard]] bool IsSupportedDepthFormat(RHI::Format format) noexcept;
[[nodiscard]] float LinearToSrgbChannel(float linear) noexcept;
} // namespace MJQ::Renderer
