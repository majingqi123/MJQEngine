#include <MJQ/Core/Log.h>
#include <MJQ/Core/Types.h>
#include <MJQ/RHI/Device.h>
#include <MJQ/RHI/Resources.h>
#include <MJQ/Renderer/RendererError.h>
#include <MJQ/Resource/ResourceManager.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

#include "RendererInternal.h"

namespace MJQ::Renderer
{
using MJQ::Core::operator|;

namespace
{
constexpr const char* kBuiltinShaderNames[kBuiltinShaderCount] = {
    "ForwardPbr.vert", "ForwardPbr.frag", "Skybox.vert", "Skybox.frag", "DebugLine.vert", "DebugLine.frag"};

constexpr Resource::ShaderStageHint kBuiltinShaderStages[kBuiltinShaderCount] = {
    Resource::ShaderStageHint::Vertex,   Resource::ShaderStageHint::Fragment, Resource::ShaderStageHint::Vertex,
    Resource::ShaderStageHint::Fragment, Resource::ShaderStageHint::Vertex,   Resource::ShaderStageHint::Fragment};

[[nodiscard]] bool SameImage(Resource::ImageHandle a, Resource::ImageHandle b) noexcept
{
    return a.raw == b.raw;
}

[[nodiscard]] bool SameFaces(const Resource::ImageHandle* a, const Resource::ImageHandle* b) noexcept
{
    for (std::uint32_t i = 0U; i < 6U; ++i)
    {
        if (!SameImage(a[i], b[i]))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::uint32_t ImageBytesPerPixel(Resource::ImagePixelFormat format) noexcept
{
    switch (format)
    {
        case Resource::ImagePixelFormat::R8Unorm:
            return 1U;
        case Resource::ImagePixelFormat::RG8Unorm:
            return 2U;
        case Resource::ImagePixelFormat::RGBA8Unorm:
        case Resource::ImagePixelFormat::RGBA8Srgb:
            return 4U;
        default:
            return 0U;
    }
}

[[nodiscard]] std::uint64_t EstimateMipChainBytes(std::uint32_t width, std::uint32_t height,
                                                  std::uint32_t bytesPerPixel, std::uint32_t mipLevels) noexcept
{
    std::uint64_t total = 0U;
    std::uint32_t mipWidth = width;
    std::uint32_t mipHeight = height;
    for (std::uint32_t mip = 0U; mip < mipLevels; ++mip)
    {
        total += static_cast<std::uint64_t>(mipWidth) * static_cast<std::uint64_t>(mipHeight) *
                 static_cast<std::uint64_t>(bytesPerPixel);
        mipWidth = mipWidth > 1U ? mipWidth / 2U : 1U;
        mipHeight = mipHeight > 1U ? mipHeight / 2U : 1U;
    }
    return total;
}

[[nodiscard]] std::uint32_t NextSlotCapacity(std::uint32_t currentCapacity, std::uint32_t index) noexcept
{
    std::uint32_t newCapacity = currentCapacity == 0U ? 8U : currentCapacity;
    while (newCapacity <= index)
    {
        if (newCapacity > (0x7FFFFFFFU))
        {
            return index + 1U;
        }
        newCapacity *= 2U;
    }
    return newCapacity;
}

void CopyPath(char* dest, std::uint32_t destCapacity, const char* prefix, const char* name) noexcept
{
    dest[0] = '\0';
    if (destCapacity == 0U || prefix == nullptr || name == nullptr)
    {
        return;
    }
    std::uint32_t written = 0U;
    for (const char* p = prefix; *p != '\0' && written + 1U < destCapacity; ++p)
    {
        dest[written++] = *p;
    }
    if (written + 1U < destCapacity)
    {
        dest[written++] = '/';
    }
    for (const char* p = name; *p != '\0' && written + 1U < destCapacity; ++p)
    {
        dest[written++] = *p;
    }
    dest[written] = '\0';
}
} // namespace

std::uint32_t AlignUpU32(std::uint32_t value, std::uint32_t alignment) noexcept
{
    if (alignment == 0U)
    {
        return value;
    }
    const std::uint32_t remainder = value % alignment;
    return remainder == 0U ? value : (value + (alignment - remainder));
}

void StoreMat4(const Core::Math::Mat4& matrix, float* out16) noexcept
{
    for (std::uint32_t col = 0U; col < 4U; ++col)
    {
        out16[col * 4U + 0U] = matrix.columns[col].x;
        out16[col * 4U + 1U] = matrix.columns[col].y;
        out16[col * 4U + 2U] = matrix.columns[col].z;
        out16[col * 4U + 3U] = matrix.columns[col].w;
    }
}

Core::Math::Mat4 MakeNormalMatrix(const Core::Math::Mat4& world) noexcept
{
    Core::Math::Mat3 linear = ExtractLinearMat3(world);
    Core::Math::Mat3 inverse{};
    if (!linear.TryInverse(inverse))
    {
        return Core::Math::Mat4::Identity();
    }
    const Core::Math::Mat3 normal = inverse.Transpose();
    Core::Math::Mat4 out = Core::Math::Mat4::Identity();
    out.columns[0] = Core::Math::Vec4{normal.columns[0].x, normal.columns[0].y, normal.columns[0].z, 0.0F};
    out.columns[1] = Core::Math::Vec4{normal.columns[1].x, normal.columns[1].y, normal.columns[1].z, 0.0F};
    out.columns[2] = Core::Math::Vec4{normal.columns[2].x, normal.columns[2].y, normal.columns[2].z, 0.0F};
    return out;
}

bool IsFiniteVec3(const Core::Math::Vec3& value) noexcept
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

TargetColorSpace ColorSpaceFromFormat(RHI::Format format) noexcept
{
    if (format == RHI::Format::RGBA8Srgb)
    {
        return TargetColorSpace::HardwareSrgb;
    }
    if (format == RHI::Format::RGBA16Float || format == RHI::Format::RGBA32Float)
    {
        return TargetColorSpace::LinearHdr;
    }
    return TargetColorSpace::ManualSrgb;
}

bool IsSupportedColorFormat(RHI::Format format) noexcept
{
    return format == RHI::Format::RGBA8Srgb || format == RHI::Format::RGBA8Unorm || format == RHI::Format::BGRA8Unorm ||
           format == RHI::Format::RGBA16Float || format == RHI::Format::RGBA32Float;
}

bool IsSupportedDepthFormat(RHI::Format format) noexcept
{
    return format == RHI::Format::Undefined || format == RHI::Format::Depth16Unorm ||
           format == RHI::Format::Depth24Plus || format == RHI::Format::Depth24PlusStencil8 ||
           format == RHI::Format::Depth32Float;
}

float LinearToSrgbChannel(float linear) noexcept
{
    if (linear <= 0.0031308F)
    {
        return 12.92F * linear;
    }
    return 1.055F * std::pow(linear, 1.0F / 2.4F) - 0.055F;
}

void* GpuResourceCache::Allocate(std::size_t size, std::size_t alignment) noexcept
{
    if (allocator == nullptr || size == 0U)
    {
        return nullptr;
    }
    void* ptr = allocator->Allocate(size, alignment);
    if (ptr != nullptr)
    {
        std::memset(ptr, 0, size);
    }
    return ptr;
}

void GpuResourceCache::Deallocate(void* ptr, std::size_t size, std::size_t alignment) noexcept
{
    if (allocator != nullptr && ptr != nullptr)
    {
        allocator->Deallocate(ptr, size, alignment);
    }
}

Core::Result<RHI::TextureHandle> GpuResourceCache::CreateSolidTexture(RHI::Format format, std::uint8_t r,
                                                                      std::uint8_t g, std::uint8_t b,
                                                                      std::uint8_t a) noexcept
{
    using MJQ::Core::operator|;
    RHI::TextureDesc desc{};
    desc.width = 1U;
    desc.height = 1U;
    desc.mipLevels = 1U;
    desc.dimension = RHI::TextureDimension::Tex2D;
    desc.format = format;
    desc.usage = RHI::TextureUsage::Sampled | RHI::TextureUsage::CopyDst;
    auto created = device->CreateTexture(desc);
    if (!created)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    const std::uint8_t pixel[4] = {r, g, b, a};
    RHI::TextureDataRegion region{};
    region.data = pixel;
    region.sizeBytes = 4U;
    region.width = 1U;
    region.height = 1U;
    region.rowPitchBytes = 4U;
    if (!device->UpdateTexture(created.Value(), region))
    {
        device->DestroyTexture(created.Value());
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    return created.Value();
}

Core::Result<void> GpuResourceCache::LoadBuiltinShaders() noexcept
{
    for (std::uint32_t i = 0U; i < kBuiltinShaderCount; ++i)
    {
        char path[kMaxShaderPathPrefixBytes + 32U]{};
        CopyPath(path, static_cast<std::uint32_t>(sizeof(path)), shaderPathPrefix, kBuiltinShaderNames[i]);
        auto loaded = resourceManager->LoadShader(path, kBuiltinShaderStages[i]);
        if (!loaded)
        {
            return MakeRendererError(RendererError::ShaderLoadFailed);
        }
        resourceShaders[i] = loaded.Value();
        auto view = resourceManager->GetShader(resourceShaders[i]);
        if (!view)
        {
            return MakeRendererError(RendererError::ShaderLoadFailed);
        }
        RHI::ShaderDesc desc{};
        desc.stage = (i % 2U) == 0U ? RHI::ShaderStage::Vertex : RHI::ShaderStage::Fragment;
        desc.format = RHI::ShaderFormat::GlslSource;
        desc.code = view.Value().data;
        desc.codeSize = view.Value().sizeBytes;
        auto compiled = device->CreateShader(desc);
        if (!compiled)
        {
            return MakeRendererError(RendererError::ShaderCompileFailed);
        }
        rhiShaders[i] = compiled.Value();
    }
    return Core::Result<void>::Ok();
}

Core::Result<void> GpuResourceCache::CreateSharedGpuObjects() noexcept
{
    using MJQ::Core::operator|;
    const RHI::DeviceCapabilities& caps = device->GetCapabilities();
    const std::uint32_t alignment = caps.uniformBufferOffsetAlignment == 0U ? 256U : caps.uniformBufferOffsetAlignment;
    perDrawStride = AlignUpU32(kPerDrawUniformBytes, alignment);

    auto whiteSrgbResult = CreateSolidTexture(RHI::Format::RGBA8Srgb, 255U, 255U, 255U, 255U);
    auto whiteLinearResult = CreateSolidTexture(RHI::Format::RGBA8Unorm, 255U, 255U, 255U, 255U);
    auto flatNormalResult = CreateSolidTexture(RHI::Format::RGBA8Unorm, 128U, 128U, 255U, 255U);
    if (!whiteSrgbResult || !whiteLinearResult || !flatNormalResult)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    whiteSrgb = whiteSrgbResult.Value();
    whiteLinear = whiteLinearResult.Value();
    flatNormal = flatNormalResult.Value();

    RHI::SamplerDesc samplerDesc{};
    samplerDesc.maxAnisotropy = config.maxAnisotropy;
    if (caps.supportsAnisotropy)
    {
        if (samplerDesc.maxAnisotropy > caps.maxAnisotropy)
        {
            samplerDesc.maxAnisotropy = caps.maxAnisotropy;
        }
    }
    else
    {
        samplerDesc.maxAnisotropy = 1.0F;
    }
    auto samplerResult = device->CreateSampler(samplerDesc);
    if (!samplerResult)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    sampler = samplerResult.Value();

    const RHI::ShaderStage bothStages = RHI::ShaderStage::Vertex | RHI::ShaderStage::Fragment;
    RHI::BindGroupLayoutDesc group0Desc{};
    group0Desc.entries[0] =
        RHI::BindGroupLayoutEntry{.binding = 0U, .type = RHI::BindingType::UniformBuffer, .visibility = bothStages};
    group0Desc.entryCount = 1U;
    auto group0LayoutResult = device->CreateBindGroupLayout(group0Desc);
    if (!group0LayoutResult)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    group0Layout = group0LayoutResult.Value();

    RHI::BindGroupLayoutDesc pbrGroup1Desc{};
    pbrGroup1Desc.entries[0] =
        RHI::BindGroupLayoutEntry{.binding = 0U, .type = RHI::BindingType::UniformBuffer, .visibility = bothStages};
    for (std::uint32_t i = 1U; i <= 5U; ++i)
    {
        pbrGroup1Desc.entries[i] = RHI::BindGroupLayoutEntry{
            .binding = i, .type = RHI::BindingType::TextureSampler, .visibility = RHI::ShaderStage::Fragment};
    }
    pbrGroup1Desc.entryCount = 6U;
    auto pbrGroup1Result = device->CreateBindGroupLayout(pbrGroup1Desc);
    if (!pbrGroup1Result)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    pbrGroup1Layout = pbrGroup1Result.Value();

    RHI::BindGroupLayoutDesc pbrGroup2Desc{};
    pbrGroup2Desc.entries[0] = RHI::BindGroupLayoutEntry{
        .binding = 0U, .type = RHI::BindingType::DynamicUniformBuffer, .visibility = bothStages};
    pbrGroup2Desc.entryCount = 1U;
    auto pbrGroup2Result = device->CreateBindGroupLayout(pbrGroup2Desc);
    if (!pbrGroup2Result)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    pbrGroup2Layout = pbrGroup2Result.Value();

    RHI::BindGroupLayoutDesc skyboxGroup1Desc{};
    skyboxGroup1Desc.entries[0] = RHI::BindGroupLayoutEntry{
        .binding = 0U, .type = RHI::BindingType::TextureSampler, .visibility = RHI::ShaderStage::Fragment};
    skyboxGroup1Desc.entryCount = 1U;
    auto skyboxGroup1Result = device->CreateBindGroupLayout(skyboxGroup1Desc);
    if (!skyboxGroup1Result)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    skyboxGroup1Layout = skyboxGroup1Result.Value();

    RHI::BufferDesc perFrameDesc{};
    perFrameDesc.sizeBytes = kPerFrameUniformBytes;
    perFrameDesc.usage = RHI::BufferUsage::Uniform | RHI::BufferUsage::CopyDst;
    auto perFrameResult = device->CreateBuffer(perFrameDesc);
    if (!perFrameResult)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    perFrameBuffer = perFrameResult.Value();

    RHI::BindGroupDesc group0BindDesc{};
    group0BindDesc.layout = group0Layout;
    group0BindDesc.entries[0] = RHI::BindGroupEntry{
        .binding = 0U, .buffer = perFrameBuffer, .bufferOffset = 0U, .bufferSize = kPerFrameUniformBytes};
    group0BindDesc.entryCount = 1U;
    auto group0BindResult = device->CreateBindGroup(group0BindDesc);
    if (!group0BindResult)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    group0BindGroup = group0BindResult.Value();

    RHI::BufferDesc perDrawDesc{};
    perDrawDesc.sizeBytes = static_cast<std::uint64_t>(perDrawStride) * config.maxExpandedDrawsPerFrame;
    perDrawDesc.usage = RHI::BufferUsage::Uniform | RHI::BufferUsage::CopyDst;
    auto perDrawResult = device->CreateBuffer(perDrawDesc);
    if (!perDrawResult)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    perDrawBuffer = perDrawResult.Value();

    RHI::BindGroupDesc perDrawBindDesc{};
    perDrawBindDesc.layout = pbrGroup2Layout;
    perDrawBindDesc.entries[0] = RHI::BindGroupEntry{
        .binding = 0U, .buffer = perDrawBuffer, .bufferOffset = 0U, .bufferSize = kPerDrawUniformBytes};
    perDrawBindDesc.entryCount = 1U;
    auto perDrawBindResult = device->CreateBindGroup(perDrawBindDesc);
    if (!perDrawBindResult)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    perDrawBindGroup = perDrawBindResult.Value();

    RHI::BufferDesc debugDesc{};
    debugDesc.sizeBytes = static_cast<std::uint64_t>(config.maxDebugLineVerticesPerFrame) * 16ULL;
    debugDesc.usage = RHI::BufferUsage::Vertex | RHI::BufferUsage::CopyDst;
    auto debugResult = device->CreateBuffer(debugDesc);
    if (!debugResult)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    debugLineBuffer = debugResult.Value();
    return Core::Result<void>::Ok();
}

Core::Result<void> GpuResourceCache::Initialize(RHI::Device& deviceRef, Resource::ResourceManager& resourceManagerRef,
                                                Core::Allocator& allocatorRef, Core::Logger* loggerRef,
                                                const RendererConfig& configRef, const char* prefix,
                                                Core::Math::ClipDepthMode clipMode) noexcept
{
    device = &deviceRef;
    resourceManager = &resourceManagerRef;
    allocator = &allocatorRef;
    logger = loggerRef;
    config = configRef;
    clipDepthMode = clipMode;
    std::memcpy(shaderPathPrefix, prefix, kMaxShaderPathPrefixBytes + 1U);

    meshes = static_cast<MeshSlot*>(Allocate(sizeof(MeshSlot) * config.maxProceduralMeshes, alignof(MeshSlot)));
    meshFreeList = static_cast<std::uint32_t*>(
        Allocate(sizeof(std::uint32_t) * config.maxProceduralMeshes, alignof(std::uint32_t)));
    materials =
        static_cast<MaterialSlot*>(Allocate(sizeof(MaterialSlot) * config.maxCustomMaterials, alignof(MaterialSlot)));
    materialFreeList = static_cast<std::uint32_t*>(
        Allocate(sizeof(std::uint32_t) * config.maxCustomMaterials, alignof(std::uint32_t)));
    pipelines = static_cast<CachedPipeline*>(
        Allocate(sizeof(CachedPipeline) * config.maxCachedPipelines, alignof(CachedPipeline)));
    if (meshes == nullptr || meshFreeList == nullptr || materials == nullptr || materialFreeList == nullptr ||
        pipelines == nullptr)
    {
        Shutdown();
        return MakeRendererError(RendererError::OutOfMemory);
    }

    meshFreeCount = config.maxProceduralMeshes;
    for (std::uint32_t i = 0U; i < config.maxProceduralMeshes; ++i)
    {
        meshFreeList[i] = config.maxProceduralMeshes - 1U - i;
        meshes[i].generation = 1U;
    }
    materialFreeCount = config.maxCustomMaterials;
    for (std::uint32_t i = 0U; i < config.maxCustomMaterials; ++i)
    {
        materialFreeList[i] = config.maxCustomMaterials - 1U - i;
        materials[i].generation = 1U;
    }

    auto shaders = LoadBuiltinShaders();
    if (!shaders)
    {
        Shutdown();
        return shaders.GetError();
    }
    auto shared = CreateSharedGpuObjects();
    if (!shared)
    {
        Shutdown();
        return shared.GetError();
    }

    defaultMaterial = MaterialDesc{};
    defaultMaterialSlot.alive = true;
    defaultMaterialSlot.desc = defaultMaterial;
    FillMaterialUniforms(defaultMaterial, defaultMaterialSlot.uniforms);
    RHI::BufferDesc materialBufferDesc{};
    materialBufferDesc.sizeBytes = kPerMaterialUniformBytes;
    materialBufferDesc.usage = RHI::BufferUsage::Uniform | RHI::BufferUsage::CopyDst;
    auto materialBuffer = device->CreateBuffer(materialBufferDesc);
    if (!materialBuffer)
    {
        Shutdown();
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    defaultMaterialSlot.uniformBuffer = materialBuffer.Value();
    auto uploaded = device->UpdateBuffer(
        defaultMaterialSlot.uniformBuffer, 0U,
        std::span<const std::byte>(reinterpret_cast<const std::byte*>(&defaultMaterialSlot.uniforms),
                                   sizeof(PerMaterialStd140)));
    if (!uploaded)
    {
        Shutdown();
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    auto bind = EnsureMaterialBindGroup(defaultMaterialSlot);
    if (!bind)
    {
        Shutdown();
        return bind.GetError();
    }
    return Core::Result<void>::Ok();
}

void GpuResourceCache::DestroyTexture2DSlot(Texture2DSlot& slot) noexcept
{
    if (device != nullptr)
    {
        if (slot.srgbTexture.IsValid())
        {
            device->DestroyTexture(slot.srgbTexture);
        }
        if (slot.linearTexture.IsValid())
        {
            device->DestroyTexture(slot.linearTexture);
        }
    }
    slot = Texture2DSlot{};
}

void GpuResourceCache::DestroyCubemapSlot(CubemapSlot& slot) noexcept
{
    if (device != nullptr)
    {
        if (slot.bindGroup.IsValid())
        {
            device->DestroyBindGroup(slot.bindGroup);
        }
        if (slot.texture.IsValid())
        {
            device->DestroyTexture(slot.texture);
        }
    }
    slot = CubemapSlot{};
}

void GpuResourceCache::DestroyCachedModel(CachedModel& model) noexcept
{
    if (device != nullptr)
    {
        if (model.vertexBuffer.IsValid())
        {
            device->DestroyBuffer(model.vertexBuffer);
        }
        if (model.indexBuffer.IsValid())
        {
            device->DestroyBuffer(model.indexBuffer);
        }
        if (model.materialBindGroups != nullptr)
        {
            for (std::uint32_t i = 0U; i < model.materialCount; ++i)
            {
                if (model.materialBindGroups[i].IsValid())
                {
                    device->DestroyBindGroup(model.materialBindGroups[i]);
                }
            }
        }
        if (model.materialUniformBuffers != nullptr)
        {
            for (std::uint32_t i = 0U; i < model.materialCount; ++i)
            {
                if (model.materialUniformBuffers[i].IsValid())
                {
                    device->DestroyBuffer(model.materialUniformBuffers[i]);
                }
            }
        }
    }
    Deallocate(model.primitives, sizeof(GpuPrimitive) * model.primitiveCount, alignof(GpuPrimitive));
    Deallocate(model.nodes, sizeof(GpuNode) * model.nodeCount, alignof(GpuNode));
    Deallocate(model.materials, sizeof(MaterialDesc) * model.materialCount, alignof(MaterialDesc));
    Deallocate(model.materialBindGroups, sizeof(RHI::BindGroupHandle) * model.materialCount,
               alignof(RHI::BindGroupHandle));
    Deallocate(model.materialUniforms, sizeof(PerMaterialStd140) * model.materialCount, alignof(PerMaterialStd140));
    Deallocate(model.materialUniformBuffers, sizeof(RHI::BufferHandle) * model.materialCount,
               alignof(RHI::BufferHandle));
    model = CachedModel{};
}

void GpuResourceCache::DestroyMeshSlot(MeshSlot& slot) noexcept
{
    if (device != nullptr)
    {
        if (slot.vertexBuffer.IsValid())
        {
            device->DestroyBuffer(slot.vertexBuffer);
        }
        if (slot.indexBuffer.IsValid())
        {
            device->DestroyBuffer(slot.indexBuffer);
        }
    }
    const std::uint32_t generation = slot.generation;
    const bool retired = slot.retired;
    slot = MeshSlot{};
    slot.generation = generation;
    slot.retired = retired;
}

void GpuResourceCache::DestroyMaterialSlot(MaterialSlot& slot) noexcept
{
    if (device != nullptr)
    {
        if (slot.bindGroup.IsValid())
        {
            device->DestroyBindGroup(slot.bindGroup);
        }
        if (slot.uniformBuffer.IsValid())
        {
            device->DestroyBuffer(slot.uniformBuffer);
        }
    }
    const std::uint32_t generation = slot.generation;
    const bool retired = slot.retired;
    slot = MaterialSlot{};
    slot.generation = generation;
    slot.retired = retired;
}

void GpuResourceCache::ClearPipelines() noexcept
{
    if (pipelines == nullptr || device == nullptr)
    {
        pipelineCount = 0U;
        return;
    }
    for (std::uint32_t i = 0U; i < config.maxCachedPipelines; ++i)
    {
        if (pipelines[i].occupied && pipelines[i].handle.IsValid())
        {
            device->DestroyGraphicsPipeline(pipelines[i].handle);
        }
        pipelines[i] = CachedPipeline{};
    }
    pipelineCount = 0U;
}

void GpuResourceCache::Shutdown() noexcept
{
    if (device != nullptr)
    {
        ClearPipelines();
        if (meshes != nullptr)
        {
            for (std::uint32_t i = 0U; i < config.maxProceduralMeshes; ++i)
            {
                DestroyMeshSlot(meshes[i]);
            }
        }
        if (materials != nullptr)
        {
            for (std::uint32_t i = 0U; i < config.maxCustomMaterials; ++i)
            {
                DestroyMaterialSlot(materials[i]);
            }
        }
        DestroyMaterialSlot(defaultMaterialSlot);
        if (models != nullptr)
        {
            for (std::uint32_t i = 0U; i < modelCapacity; ++i)
            {
                if (models[i].occupied)
                {
                    DestroyCachedModel(models[i]);
                }
            }
        }
        if (textureSlots != nullptr)
        {
            for (std::uint32_t i = 0U; i < textureSlotCapacity; ++i)
            {
                DestroyTexture2DSlot(textureSlots[i]);
            }
        }
        for (std::uint32_t i = 0U; i < kMaxCachedCubemaps; ++i)
        {
            DestroyCubemapSlot(cubemaps[i]);
        }
        if (debugLineBuffer.IsValid())
        {
            device->DestroyBuffer(debugLineBuffer);
        }
        if (perDrawBindGroup.IsValid())
        {
            device->DestroyBindGroup(perDrawBindGroup);
        }
        if (perDrawBuffer.IsValid())
        {
            device->DestroyBuffer(perDrawBuffer);
        }
        if (group0BindGroup.IsValid())
        {
            device->DestroyBindGroup(group0BindGroup);
        }
        if (perFrameBuffer.IsValid())
        {
            device->DestroyBuffer(perFrameBuffer);
        }
        if (skyboxGroup1Layout.IsValid())
        {
            device->DestroyBindGroupLayout(skyboxGroup1Layout);
        }
        if (pbrGroup2Layout.IsValid())
        {
            device->DestroyBindGroupLayout(pbrGroup2Layout);
        }
        if (pbrGroup1Layout.IsValid())
        {
            device->DestroyBindGroupLayout(pbrGroup1Layout);
        }
        if (group0Layout.IsValid())
        {
            device->DestroyBindGroupLayout(group0Layout);
        }
        if (sampler.IsValid())
        {
            device->DestroySampler(sampler);
        }
        if (flatNormal.IsValid())
        {
            device->DestroyTexture(flatNormal);
        }
        if (whiteLinear.IsValid())
        {
            device->DestroyTexture(whiteLinear);
        }
        if (whiteSrgb.IsValid())
        {
            device->DestroyTexture(whiteSrgb);
        }
        for (std::uint32_t i = 0U; i < kBuiltinShaderCount; ++i)
        {
            if (rhiShaders[i].IsValid())
            {
                device->DestroyShader(rhiShaders[i]);
            }
        }
    }
    if (resourceManager != nullptr)
    {
        for (std::uint32_t i = 0U; i < kBuiltinShaderCount; ++i)
        {
            if (resourceShaders[i].IsValid())
            {
                static_cast<void>(resourceManager->UnloadShader(resourceShaders[i]));
            }
        }
    }

    Deallocate(meshes, sizeof(MeshSlot) * config.maxProceduralMeshes, alignof(MeshSlot));
    Deallocate(meshFreeList, sizeof(std::uint32_t) * config.maxProceduralMeshes, alignof(std::uint32_t));
    Deallocate(materials, sizeof(MaterialSlot) * config.maxCustomMaterials, alignof(MaterialSlot));
    Deallocate(materialFreeList, sizeof(std::uint32_t) * config.maxCustomMaterials, alignof(std::uint32_t));
    Deallocate(pipelines, sizeof(CachedPipeline) * config.maxCachedPipelines, alignof(CachedPipeline));
    Deallocate(models, sizeof(CachedModel) * modelCapacity, alignof(CachedModel));
    Deallocate(textureSlots, sizeof(Texture2DSlot) * textureSlotCapacity, alignof(Texture2DSlot));

    *this = GpuResourceCache{};
}

bool GpuResourceCache::DetectDerivativeTangents(const Resource::ModelVertex* vertices, std::uint32_t firstVertex,
                                                std::uint32_t vertexCount) const noexcept
{
    if (vertices == nullptr || vertexCount == 0U)
    {
        return true;
    }
    for (std::uint32_t i = 0U; i < vertexCount; ++i)
    {
        const Core::Math::Vec4& tangent = vertices[firstVertex + i].tangent;
        if (tangent.x != 1.0F || tangent.y != 0.0F || tangent.z != 0.0F || tangent.w != 1.0F)
        {
            return false;
        }
    }
    return true;
}

void GpuResourceCache::FillMaterialUniforms(const MaterialDesc& desc, PerMaterialStd140& outUniforms) const noexcept
{
    outUniforms.baseColorFactor[0] = desc.baseColorFactor.x;
    outUniforms.baseColorFactor[1] = desc.baseColorFactor.y;
    outUniforms.baseColorFactor[2] = desc.baseColorFactor.z;
    outUniforms.baseColorFactor[3] = desc.baseColorFactor.w;
    outUniforms.metallicRoughnessNormalOcclusion[0] = desc.metallicFactor;
    outUniforms.metallicRoughnessNormalOcclusion[1] = desc.roughnessFactor;
    outUniforms.metallicRoughnessNormalOcclusion[2] = desc.normalScale;
    outUniforms.metallicRoughnessNormalOcclusion[3] = desc.occlusionStrength;
    outUniforms.emissiveAndCutoff[0] = desc.emissiveFactor.x;
    outUniforms.emissiveAndCutoff[1] = desc.emissiveFactor.y;
    outUniforms.emissiveAndCutoff[2] = desc.emissiveFactor.z;
    outUniforms.emissiveAndCutoff[3] = desc.alphaCutoff;
    outUniforms.materialModes[0] = static_cast<std::uint32_t>(desc.shadingModel);
    outUniforms.materialModes[1] = static_cast<std::uint32_t>(desc.alphaMode);
    outUniforms.materialModes[2] = desc.doubleSided ? 1U : 0U;
    outUniforms.materialModes[3] = 0U;
}

Core::Result<RHI::BindGroupHandle>
GpuResourceCache::CreatePbrMaterialBindGroup(const MaterialDesc& desc, RHI::BufferHandle uniformBuffer) noexcept
{
    auto baseColor = desc.baseColorTexture.IsValid() ? EnsureTexture2D(desc.baseColorTexture, true)
                                                     : Core::Result<RHI::TextureHandle>(whiteSrgb);
    auto metallicRoughness = desc.metallicRoughnessTexture.IsValid()
                                 ? EnsureTexture2D(desc.metallicRoughnessTexture, false)
                                 : Core::Result<RHI::TextureHandle>(whiteLinear);
    auto normal = desc.normalTexture.IsValid() ? EnsureTexture2D(desc.normalTexture, false)
                                               : Core::Result<RHI::TextureHandle>(flatNormal);
    auto occlusion = desc.occlusionTexture.IsValid() ? EnsureTexture2D(desc.occlusionTexture, false)
                                                     : Core::Result<RHI::TextureHandle>(whiteLinear);
    auto emissive = desc.emissiveTexture.IsValid() ? EnsureTexture2D(desc.emissiveTexture, true)
                                                   : Core::Result<RHI::TextureHandle>(whiteSrgb);
    if (!baseColor)
    {
        baseColor = whiteSrgb;
    }
    if (!metallicRoughness)
    {
        metallicRoughness = whiteLinear;
    }
    if (!normal)
    {
        normal = flatNormal;
    }
    if (!occlusion)
    {
        occlusion = whiteLinear;
    }
    if (!emissive)
    {
        emissive = whiteSrgb;
    }

    RHI::BindGroupDesc bindDesc{};
    bindDesc.layout = pbrGroup1Layout;
    bindDesc.entries[0] = RHI::BindGroupEntry{
        .binding = 0U, .buffer = uniformBuffer, .bufferOffset = 0U, .bufferSize = kPerMaterialUniformBytes};
    bindDesc.entries[1] = RHI::BindGroupEntry{.binding = 1U, .texture = baseColor.Value(), .sampler = sampler};
    bindDesc.entries[2] = RHI::BindGroupEntry{.binding = 2U, .texture = metallicRoughness.Value(), .sampler = sampler};
    bindDesc.entries[3] = RHI::BindGroupEntry{.binding = 3U, .texture = normal.Value(), .sampler = sampler};
    bindDesc.entries[4] = RHI::BindGroupEntry{.binding = 4U, .texture = occlusion.Value(), .sampler = sampler};
    bindDesc.entries[5] = RHI::BindGroupEntry{.binding = 5U, .texture = emissive.Value(), .sampler = sampler};
    bindDesc.entryCount = 6U;
    auto created = device->CreateBindGroup(bindDesc);
    if (!created)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    return created.Value();
}

Core::Result<void> GpuResourceCache::EnsureMaterialBindGroup(MaterialSlot& slot) noexcept
{
    if (!slot.bindGroupDirty && slot.bindGroup.IsValid())
    {
        return Core::Result<void>::Ok();
    }
    if (slot.bindGroup.IsValid())
    {
        device->DestroyBindGroup(slot.bindGroup);
        slot.bindGroup = {};
    }
    FillMaterialUniforms(slot.desc, slot.uniforms);
    auto uploaded = device->UpdateBuffer(
        slot.uniformBuffer, 0U,
        std::span<const std::byte>(reinterpret_cast<const std::byte*>(&slot.uniforms), sizeof(PerMaterialStd140)));
    if (!uploaded)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    auto bind = CreatePbrMaterialBindGroup(slot.desc, slot.uniformBuffer);
    if (!bind)
    {
        return bind.GetError();
    }
    slot.bindGroup = bind.Value();
    slot.bindGroupDirty = false;
    return Core::Result<void>::Ok();
}

Core::Result<void> GpuResourceCache::EnsureModelMaterialBindGroup(CachedModel& model,
                                                                  std::uint32_t materialIndex) noexcept
{
    if (materialIndex >= model.materialCount)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    if (model.materialBindGroups[materialIndex].IsValid())
    {
        return Core::Result<void>::Ok();
    }
    auto bind = CreatePbrMaterialBindGroup(model.materials[materialIndex], model.materialUniformBuffers[materialIndex]);
    if (!bind)
    {
        return bind.GetError();
    }
    model.materialBindGroups[materialIndex] = bind.Value();
    return Core::Result<void>::Ok();
}

Core::Result<void> GpuResourceCache::EnsureTextureCapacity(std::uint32_t index) noexcept
{
    if (index < textureSlotCapacity)
    {
        return Core::Result<void>::Ok();
    }
    const std::uint32_t newCapacity = NextSlotCapacity(textureSlotCapacity, index);
    auto* grown = static_cast<Texture2DSlot*>(Allocate(sizeof(Texture2DSlot) * newCapacity, alignof(Texture2DSlot)));
    if (grown == nullptr)
    {
        return MakeRendererError(RendererError::OutOfMemory);
    }
    if (textureSlots != nullptr)
    {
        std::memcpy(grown, textureSlots, sizeof(Texture2DSlot) * textureSlotCapacity);
        Deallocate(textureSlots, sizeof(Texture2DSlot) * textureSlotCapacity, alignof(Texture2DSlot));
    }
    for (std::uint32_t i = textureSlotCapacity; i < newCapacity; ++i)
    {
        grown[i] = Texture2DSlot{};
    }
    textureSlots = grown;
    textureSlotCapacity = newCapacity;
    return Core::Result<void>::Ok();
}

Core::Result<void> GpuResourceCache::EnsureModelCapacity(std::uint32_t index) noexcept
{
    if (index < modelCapacity)
    {
        return Core::Result<void>::Ok();
    }
    const std::uint32_t newCapacity = NextSlotCapacity(modelCapacity, index);
    auto* grown = static_cast<CachedModel*>(Allocate(sizeof(CachedModel) * newCapacity, alignof(CachedModel)));
    if (grown == nullptr)
    {
        return MakeRendererError(RendererError::OutOfMemory);
    }
    if (models != nullptr)
    {
        std::memcpy(grown, models, sizeof(CachedModel) * modelCapacity);
        Deallocate(models, sizeof(CachedModel) * modelCapacity, alignof(CachedModel));
    }
    for (std::uint32_t i = modelCapacity; i < newCapacity; ++i)
    {
        grown[i] = CachedModel{};
    }
    models = grown;
    modelCapacity = newCapacity;
    return Core::Result<void>::Ok();
}

Core::Result<void> GpuResourceCache::UploadImageTexture(Resource::ImageHandle image, bool srgb,
                                                        RHI::TextureHandle& outTexture) noexcept
{
    using MJQ::Core::operator|;
    auto viewResult = resourceManager->GetImage(image);
    if (!viewResult)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    const Resource::ImageView& view = viewResult.Value();
    RHI::Format format = RHI::Format::RGBA8Unorm;
    std::uint32_t bytesPerPixel = 4U;
    if (view.format == Resource::ImagePixelFormat::R8Unorm)
    {
        format = RHI::Format::R8Unorm;
        bytesPerPixel = 1U;
    }
    else if (view.format == Resource::ImagePixelFormat::RG8Unorm)
    {
        format = RHI::Format::RG8Unorm;
        bytesPerPixel = 2U;
    }
    else if (srgb)
    {
        format = RHI::Format::RGBA8Srgb;
    }

    std::uint32_t mipLevels = 1U;
    std::uint32_t dim = view.width > view.height ? view.width : view.height;
    while (dim > 1U)
    {
        dim /= 2U;
        ++mipLevels;
    }

    RHI::TextureDesc desc{};
    desc.width = view.width;
    desc.height = view.height;
    desc.mipLevels = mipLevels;
    desc.format = format;
    desc.usage = RHI::TextureUsage::Sampled | RHI::TextureUsage::CopyDst;
    auto created = device->CreateTexture(desc);
    if (!created)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }

    RHI::TextureDataRegion region{};
    region.data = view.pixels;
    region.sizeBytes = view.sizeBytes;
    region.width = view.width;
    region.height = view.height;
    region.rowPitchBytes = view.rowPitchBytes == 0U ? view.width * bytesPerPixel : view.rowPitchBytes;
    if (!device->UpdateTexture(created.Value(), region))
    {
        device->DestroyTexture(created.Value());
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    if (mipLevels > 1U)
    {
        if (!device->GenerateMipmaps(created.Value()))
        {
            device->DestroyTexture(created.Value());
            return MakeRendererError(RendererError::GpuResourceCreationFailed);
        }
    }
    outTexture = created.Value();
    return Core::Result<void>::Ok();
}

Core::Result<RHI::TextureHandle> GpuResourceCache::EnsureTexture2D(Resource::ImageHandle image, bool srgb) noexcept
{
    if (!image.IsValid())
    {
        return srgb ? whiteSrgb : whiteLinear;
    }
    auto capacity = EnsureTextureCapacity(image.Index());
    if (!capacity)
    {
        return capacity.GetError();
    }
    Texture2DSlot& slot = textureSlots[image.Index()];
    if (slot.occupied && slot.image.raw != image.raw)
    {
        DestroyTexture2DSlot(slot);
    }
    slot.occupied = true;
    slot.image = image;
    RHI::TextureHandle& target = srgb ? slot.srgbTexture : slot.linearTexture;
    if (!target.IsValid())
    {
        auto uploaded = UploadImageTexture(image, srgb, target);
        if (!uploaded)
        {
            return uploaded.GetError();
        }
        auto viewResult = resourceManager->GetImage(image);
        if (viewResult)
        {
            const Resource::ImageView& view = viewResult.Value();
            std::uint32_t mipLevels = 1U;
            std::uint32_t dim = view.width > view.height ? view.width : view.height;
            while (dim > 1U)
            {
                dim /= 2U;
                ++mipLevels;
            }
            const std::uint32_t bpp = ImageBytesPerPixel(view.format);
            const std::uint64_t bytes = EstimateMipChainBytes(view.width, view.height, bpp == 0U ? 4U : bpp, mipLevels);
            if (srgb)
            {
                slot.srgbBytes = bytes;
            }
            else
            {
                slot.linearBytes = bytes;
            }
        }
    }
    return target;
}

Core::Result<CubemapSlot*> GpuResourceCache::EnsureCubemap(const Resource::ImageHandle* faces) noexcept
{
    using MJQ::Core::operator|;
    if (faces == nullptr)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    for (std::uint32_t i = 0U; i < kMaxCachedCubemaps; ++i)
    {
        if (cubemaps[i].occupied && SameFaces(cubemaps[i].faces, faces))
        {
            cubemaps[i].lastUsedFrame = frameCounter;
            return &cubemaps[i];
        }
    }

    std::uint32_t slotIndex = kMaxCachedCubemaps;
    std::uint32_t oldestFrame = 0xFFFFFFFFU;
    for (std::uint32_t i = 0U; i < kMaxCachedCubemaps; ++i)
    {
        if (!cubemaps[i].occupied)
        {
            slotIndex = i;
            break;
        }
        if (cubemaps[i].lastUsedFrame < oldestFrame)
        {
            oldestFrame = cubemaps[i].lastUsedFrame;
            slotIndex = i;
        }
    }
    if (slotIndex >= kMaxCachedCubemaps)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }
    if (cubemaps[slotIndex].occupied)
    {
        DestroyCubemapSlot(cubemaps[slotIndex]);
    }

    auto firstView = resourceManager->GetImage(faces[0]);
    if (!firstView)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    const std::uint32_t size = firstView.Value().width;
    if (size == 0U || firstView.Value().height != size)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    RHI::TextureDesc desc{};
    desc.width = size;
    desc.height = size;
    desc.mipLevels = 1U;
    desc.dimension = RHI::TextureDimension::TexCube;
    desc.format = RHI::Format::RGBA8Srgb;
    desc.usage = RHI::TextureUsage::Sampled | RHI::TextureUsage::CopyDst;
    auto created = device->CreateTexture(desc);
    if (!created)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }

    const bool flipRows = device->GetCapabilities().uvOriginBottomLeft;
    const std::size_t faceBytes = static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4U;
    auto* scratch = static_cast<std::uint8_t*>(Allocate(faceBytes, 16U));
    if (scratch == nullptr)
    {
        device->DestroyTexture(created.Value());
        return MakeRendererError(RendererError::OutOfMemory);
    }

    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        auto viewResult = resourceManager->GetImage(faces[face]);
        if (!viewResult || viewResult.Value().width != size || viewResult.Value().height != size)
        {
            Deallocate(scratch, faceBytes, 16U);
            device->DestroyTexture(created.Value());
            return MakeRendererError(RendererError::InvalidHandle);
        }
        const Resource::ImageView& view = viewResult.Value();
        const std::uint32_t bpp = ImageBytesPerPixel(view.format);
        const std::uint32_t rowPitch = view.rowPitchBytes == 0U ? (size * bpp) : view.rowPitchBytes;
        if (view.pixels == nullptr || bpp != 4U || view.channels != 4U || rowPitch < (size * 4U) ||
            view.sizeBytes < (static_cast<std::size_t>(rowPitch) * static_cast<std::size_t>(size - 1U) +
                              static_cast<std::size_t>(size) * 4U))
        {
            Deallocate(scratch, faceBytes, 16U);
            device->DestroyTexture(created.Value());
            return MakeRendererError(RendererError::InvalidArgument);
        }
        const auto* src = reinterpret_cast<const std::uint8_t*>(view.pixels);
        for (std::uint32_t y = 0U; y < size; ++y)
        {
            const std::uint32_t srcY = flipRows ? (size - 1U - y) : y;
            std::memcpy(scratch + (static_cast<std::size_t>(y) * size * 4U),
                        src + (static_cast<std::size_t>(srcY) * rowPitch), static_cast<std::size_t>(size) * 4U);
        }
        RHI::TextureDataRegion region{};
        region.data = scratch;
        region.sizeBytes = faceBytes;
        region.arrayLayer = face;
        region.width = size;
        region.height = size;
        region.rowPitchBytes = size * 4U;
        if (!device->UpdateTexture(created.Value(), region))
        {
            Deallocate(scratch, faceBytes, 16U);
            device->DestroyTexture(created.Value());
            return MakeRendererError(RendererError::GpuResourceCreationFailed);
        }
    }
    Deallocate(scratch, faceBytes, 16U);

    RHI::BindGroupDesc bindDesc{};
    bindDesc.layout = skyboxGroup1Layout;
    bindDesc.entries[0] = RHI::BindGroupEntry{.binding = 0U, .texture = created.Value(), .sampler = sampler};
    bindDesc.entryCount = 1U;
    auto bind = device->CreateBindGroup(bindDesc);
    if (!bind)
    {
        device->DestroyTexture(created.Value());
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }

    CubemapSlot& slot = cubemaps[slotIndex];
    slot.occupied = true;
    slot.texture = created.Value();
    slot.bindGroup = bind.Value();
    slot.lastUsedFrame = frameCounter;
    slot.gpuBytes = faceBytes * 6U;
    for (std::uint32_t i = 0U; i < 6U; ++i)
    {
        slot.faces[i] = faces[i];
    }
    return &slot;
}

Core::Result<CachedModel*> GpuResourceCache::EnsureModel(Resource::ModelHandle handle) noexcept
{
    using MJQ::Core::operator|;
    if (!handle.IsValid())
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    auto capacity = EnsureModelCapacity(handle.Index());
    if (!capacity)
    {
        return capacity.GetError();
    }
    CachedModel& model = models[handle.Index()];
    if (model.occupied && model.handle.raw == handle.raw)
    {
        return &model;
    }
    if (model.occupied)
    {
        DestroyCachedModel(model);
    }

    auto viewResult = resourceManager->GetModel(handle);
    if (!viewResult)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    const Resource::ModelView& view = viewResult.Value();
    if (view.vertexCount == 0U || view.indexCount == 0U || view.vertices == nullptr || view.indices == nullptr)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }

    RHI::BufferDesc vbDesc{};
    vbDesc.sizeBytes = static_cast<std::uint64_t>(view.vertexCount) * sizeof(Resource::ModelVertex);
    vbDesc.usage = RHI::BufferUsage::Vertex | RHI::BufferUsage::CopyDst;
    vbDesc.initialData = view.vertices;
    auto vb = device->CreateBuffer(vbDesc);
    RHI::BufferDesc ibDesc{};
    ibDesc.sizeBytes = static_cast<std::uint64_t>(view.indexCount) * sizeof(std::uint32_t);
    ibDesc.usage = RHI::BufferUsage::Index | RHI::BufferUsage::CopyDst;
    ibDesc.initialData = view.indices;
    auto ib = device->CreateBuffer(ibDesc);
    if (!vb || !ib)
    {
        if (vb)
        {
            device->DestroyBuffer(vb.Value());
        }
        if (ib)
        {
            device->DestroyBuffer(ib.Value());
        }
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }

    model.occupied = true;
    model.handle = handle;
    model.vertexBuffer = vb.Value();
    model.indexBuffer = ib.Value();
    model.primitiveCount = view.primitiveCount;
    model.nodeCount = view.nodeCount;
    model.materialCount = view.materialCount;
    model.contentVersion = view.contentVersion;
    model.gpuBytes = vbDesc.sizeBytes + ibDesc.sizeBytes;
    model.primitives = static_cast<GpuPrimitive*>(
        Allocate(sizeof(GpuPrimitive) * (view.primitiveCount == 0U ? 1U : view.primitiveCount), alignof(GpuPrimitive)));
    model.nodes = static_cast<GpuNode*>(
        Allocate(sizeof(GpuNode) * (view.nodeCount == 0U ? 1U : view.nodeCount), alignof(GpuNode)));
    const std::uint32_t materialAlloc = view.materialCount == 0U ? 1U : view.materialCount;
    model.materials = static_cast<MaterialDesc*>(Allocate(sizeof(MaterialDesc) * materialAlloc, alignof(MaterialDesc)));
    model.materialBindGroups = static_cast<RHI::BindGroupHandle*>(
        Allocate(sizeof(RHI::BindGroupHandle) * materialAlloc, alignof(RHI::BindGroupHandle)));
    model.materialUniforms = static_cast<PerMaterialStd140*>(
        Allocate(sizeof(PerMaterialStd140) * materialAlloc, alignof(PerMaterialStd140)));
    model.materialUniformBuffers = static_cast<RHI::BufferHandle*>(
        Allocate(sizeof(RHI::BufferHandle) * materialAlloc, alignof(RHI::BufferHandle)));
    if (model.primitives == nullptr || model.nodes == nullptr || model.materials == nullptr ||
        model.materialBindGroups == nullptr || model.materialUniforms == nullptr ||
        model.materialUniformBuffers == nullptr)
    {
        DestroyCachedModel(model);
        return MakeRendererError(RendererError::OutOfMemory);
    }

    for (std::uint32_t i = 0U; i < view.primitiveCount; ++i)
    {
        const Resource::MeshPrimitiveView& primitive = view.primitives[i];
        model.primitives[i].firstIndex = primitive.firstIndex;
        model.primitives[i].indexCount = primitive.indexCount;
        model.primitives[i].vertexOffset = static_cast<std::int32_t>(primitive.firstVertex);
        model.primitives[i].materialIndex = primitive.materialIndex;
        model.primitives[i].localBounds = primitive.localBounds;
        model.primitives[i].useDerivativeTangents =
            DetectDerivativeTangents(view.vertices, primitive.firstVertex, primitive.vertexCount);
    }
    for (std::uint32_t i = 0U; i < view.nodeCount; ++i)
    {
        const Resource::ModelNodeView& node = view.nodes[i];
        model.nodes[i].parentIndex = node.parentIndex;
        model.nodes[i].localTransform = node.localTransform;
        model.nodes[i].firstPrimitive = node.firstPrimitive;
        model.nodes[i].primitiveCount = node.primitiveCount;
        const bool parentNeg = node.parentIndex >= 0
                                   ? model.nodes[static_cast<std::uint32_t>(node.parentIndex)].accumulatedNegativeScale
                                   : false;
        model.nodes[i].accumulatedNegativeScale = parentNeg != node.hasNegativeScale;
        if (node.parentIndex >= 0)
        {
            model.nodes[i].accumulatedTransform =
                model.nodes[static_cast<std::uint32_t>(node.parentIndex)].accumulatedTransform * node.localTransform;
        }
        else
        {
            model.nodes[i].accumulatedTransform = node.localTransform;
        }
    }

    if (view.materialCount == 0U)
    {
        model.materialCount = 1U;
        model.materials[0] = defaultMaterial;
    }
    for (std::uint32_t i = 0U; i < view.materialCount; ++i)
    {
        const Resource::MaterialDataView& src = view.materials[i];
        MaterialDesc& dst = model.materials[i];
        dst = MaterialDesc{};
        dst.baseColorFactor = src.baseColorFactor;
        dst.metallicFactor = src.metallicFactor;
        dst.roughnessFactor = src.roughnessFactor;
        dst.emissiveFactor = src.emissiveFactor;
        dst.alphaCutoff = src.alphaCutoff;
        dst.alphaMode = src.alphaMode;
        dst.doubleSided = src.doubleSided;
        dst.baseColorTexture = src.baseColorTexture;
        dst.metallicRoughnessTexture = src.metallicRoughnessTexture;
        dst.normalTexture = src.normalTexture;
        dst.occlusionTexture = src.occlusionTexture;
        dst.emissiveTexture = src.emissiveTexture;
    }
    for (std::uint32_t i = 0U; i < model.materialCount; ++i)
    {
        FillMaterialUniforms(model.materials[i], model.materialUniforms[i]);
        RHI::BufferDesc materialBufferDesc{};
        materialBufferDesc.sizeBytes = kPerMaterialUniformBytes;
        materialBufferDesc.usage = RHI::BufferUsage::Uniform | RHI::BufferUsage::CopyDst;
        auto materialBuffer = device->CreateBuffer(materialBufferDesc);
        if (!materialBuffer)
        {
            DestroyCachedModel(model);
            return MakeRendererError(RendererError::GpuResourceCreationFailed);
        }
        model.materialUniformBuffers[i] = materialBuffer.Value();
        auto uploaded = device->UpdateBuffer(
            model.materialUniformBuffers[i], 0U,
            std::span<const std::byte>(reinterpret_cast<const std::byte*>(&model.materialUniforms[i]),
                                       sizeof(PerMaterialStd140)));
        if (!uploaded)
        {
            DestroyCachedModel(model);
            return MakeRendererError(RendererError::GpuResourceCreationFailed);
        }
    }
    return &model;
}

MeshSlot* GpuResourceCache::TryGetMesh(MeshHandle mesh) noexcept
{
    if (!mesh.IsValid() || meshes == nullptr || mesh.Index() >= config.maxProceduralMeshes)
    {
        return nullptr;
    }
    MeshSlot& slot = meshes[mesh.Index()];
    if (!slot.alive || slot.generation != mesh.Generation())
    {
        return nullptr;
    }
    return &slot;
}

MaterialSlot* GpuResourceCache::TryGetMaterial(MaterialHandle material) noexcept
{
    if (!material.IsValid() || materials == nullptr || material.Index() >= config.maxCustomMaterials)
    {
        return nullptr;
    }
    MaterialSlot& slot = materials[material.Index()];
    if (!slot.alive || slot.generation != material.Generation())
    {
        return nullptr;
    }
    return &slot;
}

Core::Result<MeshHandle> GpuResourceCache::CreateMesh(const ProceduralMeshDesc& desc) noexcept
{
    using MJQ::Core::operator|;
    if (desc.vertices == nullptr || desc.indices == nullptr || desc.vertexCount == 0U || desc.indexCount == 0U ||
        (desc.indexCount % 3U) != 0U)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    for (std::uint32_t i = 0U; i < desc.indexCount; ++i)
    {
        if (desc.indices[i] >= desc.vertexCount)
        {
            return MakeRendererError(RendererError::InvalidArgument);
        }
    }
    if (meshFreeCount == 0U)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }

    RHI::BufferDesc vbDesc{};
    vbDesc.sizeBytes = static_cast<std::uint64_t>(desc.vertexCount) * sizeof(Resource::ModelVertex);
    vbDesc.usage = RHI::BufferUsage::Vertex | RHI::BufferUsage::CopyDst;
    vbDesc.initialData = desc.vertices;
    auto vb = device->CreateBuffer(vbDesc);
    RHI::BufferDesc ibDesc{};
    ibDesc.sizeBytes = static_cast<std::uint64_t>(desc.indexCount) * sizeof(std::uint32_t);
    ibDesc.usage = RHI::BufferUsage::Index | RHI::BufferUsage::CopyDst;
    ibDesc.initialData = desc.indices;
    auto ib = device->CreateBuffer(ibDesc);
    if (!vb || !ib)
    {
        if (vb)
        {
            device->DestroyBuffer(vb.Value());
        }
        if (ib)
        {
            device->DestroyBuffer(ib.Value());
        }
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }

    --meshFreeCount;
    const std::uint32_t index = meshFreeList[meshFreeCount];
    MeshSlot& slot = meshes[index];
    slot.alive = true;
    slot.vertexBuffer = vb.Value();
    slot.indexBuffer = ib.Value();
    slot.vertexCount = desc.vertexCount;
    slot.indexCount = desc.indexCount;
    slot.localBounds = desc.localBounds;
    slot.useDerivativeTangents = DetectDerivativeTangents(desc.vertices, 0U, desc.vertexCount);
    slot.gpuBytes = vbDesc.sizeBytes + ibDesc.sizeBytes;
    return MeshHandle::Pack(index, slot.generation);
}

Core::Result<void> GpuResourceCache::DestroyMesh(MeshHandle mesh) noexcept
{
    MeshSlot* slot = TryGetMesh(mesh);
    if (slot == nullptr)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    DestroyMeshSlot(*slot);
    if (slot->generation == MeshHandle::kMaxGeneration)
    {
        slot->retired = true;
    }
    else
    {
        slot->generation = MeshHandle::NextGeneration(slot->generation);
        meshFreeList[meshFreeCount++] = mesh.Index();
    }
    return Core::Result<void>::Ok();
}

bool GpuResourceCache::IsMeshValid(MeshHandle mesh) const noexcept
{
    return const_cast<GpuResourceCache*>(this)->TryGetMesh(mesh) != nullptr;
}

Core::Result<MaterialHandle> GpuResourceCache::CreateMaterial(const MaterialDesc& desc) noexcept
{
    using MJQ::Core::operator|;
    if (materialFreeCount == 0U)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }
    --materialFreeCount;
    const std::uint32_t index = materialFreeList[materialFreeCount];
    MaterialSlot& slot = materials[index];
    slot.alive = true;
    slot.desc = desc;
    slot.bindGroupDirty = true;
    FillMaterialUniforms(desc, slot.uniforms);
    RHI::BufferDesc bufferDesc{};
    bufferDesc.sizeBytes = kPerMaterialUniformBytes;
    bufferDesc.usage = RHI::BufferUsage::Uniform | RHI::BufferUsage::CopyDst;
    auto buffer = device->CreateBuffer(bufferDesc);
    if (!buffer)
    {
        slot.alive = false;
        materialFreeList[materialFreeCount++] = index;
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    slot.uniformBuffer = buffer.Value();
    auto bind = EnsureMaterialBindGroup(slot);
    if (!bind)
    {
        DestroyMaterialSlot(slot);
        materialFreeList[materialFreeCount++] = index;
        return bind.GetError();
    }
    return MaterialHandle::Pack(index, slot.generation);
}

Core::Result<void> GpuResourceCache::UpdateMaterial(MaterialHandle material, const MaterialDesc& desc) noexcept
{
    MaterialSlot* slot = TryGetMaterial(material);
    if (slot == nullptr)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    slot->desc = desc;
    slot->bindGroupDirty = true;
    return EnsureMaterialBindGroup(*slot);
}

Core::Result<MaterialDesc> GpuResourceCache::GetMaterial(MaterialHandle material) const noexcept
{
    MaterialSlot* slot = const_cast<GpuResourceCache*>(this)->TryGetMaterial(material);
    if (slot == nullptr)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    return slot->desc;
}

Core::Result<void> GpuResourceCache::DestroyMaterial(MaterialHandle material) noexcept
{
    MaterialSlot* slot = TryGetMaterial(material);
    if (slot == nullptr)
    {
        return MakeRendererError(RendererError::InvalidHandle);
    }
    DestroyMaterialSlot(*slot);
    if (slot->generation == MaterialHandle::kMaxGeneration)
    {
        slot->retired = true;
    }
    else
    {
        slot->generation = MaterialHandle::NextGeneration(slot->generation);
        materialFreeList[materialFreeCount++] = material.Index();
    }
    return Core::Result<void>::Ok();
}

bool GpuResourceCache::IsMaterialValid(MaterialHandle material) const noexcept
{
    return const_cast<GpuResourceCache*>(this)->TryGetMaterial(material) != nullptr;
}

void GpuResourceCache::InvalidateImage(Resource::ImageHandle image) noexcept
{
    if (!image.IsValid())
    {
        return;
    }
    if (image.Index() < textureSlotCapacity && textureSlots[image.Index()].occupied &&
        textureSlots[image.Index()].image.Index() == image.Index())
    {
        DestroyTexture2DSlot(textureSlots[image.Index()]);
    }
    for (std::uint32_t i = 0U; i < kMaxCachedCubemaps; ++i)
    {
        if (!cubemaps[i].occupied)
        {
            continue;
        }
        for (std::uint32_t face = 0U; face < 6U; ++face)
        {
            if (cubemaps[i].faces[face].Index() == image.Index())
            {
                DestroyCubemapSlot(cubemaps[i]);
                break;
            }
        }
    }
    if (materials != nullptr)
    {
        for (std::uint32_t i = 0U; i < config.maxCustomMaterials; ++i)
        {
            if (materials[i].alive)
            {
                materials[i].bindGroupDirty = true;
            }
        }
    }
    defaultMaterialSlot.bindGroupDirty = true;
    if (models != nullptr)
    {
        for (std::uint32_t i = 0U; i < modelCapacity; ++i)
        {
            if (!models[i].occupied || models[i].materialBindGroups == nullptr)
            {
                continue;
            }
            for (std::uint32_t m = 0U; m < models[i].materialCount; ++m)
            {
                if (models[i].materialBindGroups[m].IsValid())
                {
                    device->DestroyBindGroup(models[i].materialBindGroups[m]);
                    models[i].materialBindGroups[m] = {};
                }
            }
        }
    }
}

void GpuResourceCache::InvalidateModel(Resource::ModelHandle model) noexcept
{
    if (!model.IsValid() || models == nullptr || model.Index() >= modelCapacity)
    {
        return;
    }
    if (models[model.Index()].occupied)
    {
        DestroyCachedModel(models[model.Index()]);
    }
}

Core::Result<void> GpuResourceCache::ReloadBuiltinShader(Resource::ShaderHandle handle) noexcept
{
    std::uint32_t found = kBuiltinShaderCount;
    for (std::uint32_t i = 0U; i < kBuiltinShaderCount; ++i)
    {
        if (resourceShaders[i].raw == handle.raw)
        {
            found = i;
            break;
        }
    }
    if (found == kBuiltinShaderCount)
    {
        return Core::Result<void>::Ok();
    }
    auto view = resourceManager->GetShader(handle);
    if (!view)
    {
        MJQ_LOG_CRITICAL(logger, "Renderer", "Built-in shader reload failed to fetch source");
        return Core::Result<void>::Ok();
    }
    RHI::ShaderDesc desc{};
    desc.stage = (found % 2U) == 0U ? RHI::ShaderStage::Vertex : RHI::ShaderStage::Fragment;
    desc.format = RHI::ShaderFormat::GlslSource;
    desc.code = view.Value().data;
    desc.codeSize = view.Value().sizeBytes;
    auto compiled = device->CreateShader(desc);
    if (!compiled)
    {
        MJQ_LOG_CRITICAL(logger, "Renderer", "Built-in shader reload compile failed; keeping previous pipeline");
        return Core::Result<void>::Ok();
    }
    if (rhiShaders[found].IsValid())
    {
        device->DestroyShader(rhiShaders[found]);
    }
    rhiShaders[found] = compiled.Value();
    ClearPipelines();
    return Core::Result<void>::Ok();
}

Core::Result<void> GpuResourceCache::ProcessResourceEvents(RendererStats& stats) noexcept
{
    Resource::ResourceEvent events[kMaxDrainEventsPerPass]{};
    for (;;)
    {
        const std::size_t drained = resourceManager->DrainEvents(events, kMaxDrainEventsPerPass);
        if (drained == 0U)
        {
            break;
        }
        stats.drainedResourceEventCount += static_cast<std::uint32_t>(drained);
        for (std::size_t i = 0U; i < drained; ++i)
        {
            const Resource::ResourceEvent& event = events[i];
            if (event.handle.kind == Resource::ResourceKind::Image)
            {
                Resource::ImageHandle image{event.handle.raw};
                if (event.type == Resource::ResourceEventType::Unloaded ||
                    event.type == Resource::ResourceEventType::Reloaded)
                {
                    InvalidateImage(image);
                }
            }
            else if (event.handle.kind == Resource::ResourceKind::Model)
            {
                Resource::ModelHandle model{event.handle.raw};
                if (event.type == Resource::ResourceEventType::Unloaded ||
                    event.type == Resource::ResourceEventType::Reloaded)
                {
                    InvalidateModel(model);
                }
            }
            else if (event.handle.kind == Resource::ResourceKind::Shader &&
                     event.type == Resource::ResourceEventType::Reloaded)
            {
                Resource::ShaderHandle shader{event.handle.raw};
                static_cast<void>(ReloadBuiltinShader(shader));
            }
        }
        if (drained < kMaxDrainEventsPerPass)
        {
            break;
        }
    }
    return Core::Result<void>::Ok();
}

Core::Result<RHI::GraphicsPipelineHandle> GpuResourceCache::GetOrCreatePipeline(const PipelineKey& key) noexcept
{
    auto keysEqual = [](const PipelineKey& a, const PipelineKey& b) noexcept
    {
        return a.program == b.program && a.cullMode == b.cullMode && a.frontFace == b.frontFace &&
               a.blendEnable == b.blendEnable && a.depthTestEnable == b.depthTestEnable &&
               a.depthWriteEnable == b.depthWriteEnable && a.depthCompareOp == b.depthCompareOp &&
               a.clipDepthMode == b.clipDepthMode && a.colorFormat == b.colorFormat &&
               a.depthStencilFormat == b.depthStencilFormat && a.topology == b.topology;
    };

    for (std::uint32_t i = 0U; i < config.maxCachedPipelines; ++i)
    {
        if (pipelines[i].occupied && keysEqual(pipelines[i].key, key))
        {
            return pipelines[i].handle;
        }
    }
    if (pipelineCount >= config.maxCachedPipelines)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }

    RHI::GraphicsPipelineDesc desc{};
    desc.clipDepthMode = key.clipDepthMode;
    desc.colorFormats[0] = key.colorFormat;
    desc.colorFormatCount = 1U;
    desc.depthStencilFormat = key.depthStencilFormat;
    desc.topology = key.topology;
    desc.rasterizer.cullMode = key.cullMode;
    desc.rasterizer.frontFace = key.frontFace;
    desc.depthStencil.depthTestEnable = key.depthTestEnable;
    desc.depthStencil.depthWriteEnable = key.depthWriteEnable;
    desc.depthStencil.depthCompareOp = key.depthCompareOp;
    desc.blend.blendEnable = key.blendEnable;
    if (key.blendEnable)
    {
        desc.blend.srcColor = RHI::BlendFactor::SrcAlpha;
        desc.blend.dstColor = RHI::BlendFactor::OneMinusSrcAlpha;
        desc.blend.srcAlpha = RHI::BlendFactor::One;
        desc.blend.dstAlpha = RHI::BlendFactor::OneMinusSrcAlpha;
    }
    desc.bindGroupLayouts[0] = group0Layout;
    desc.bindGroupLayoutCount = 1U;

    if (key.program == PipelineProgram::ForwardPbr)
    {
        desc.vertexShader = rhiShaders[static_cast<std::uint32_t>(BuiltinShaderIndex::ForwardPbrVert)];
        desc.fragmentShader = rhiShaders[static_cast<std::uint32_t>(BuiltinShaderIndex::ForwardPbrFrag)];
        desc.bindGroupLayouts[1] = pbrGroup1Layout;
        desc.bindGroupLayouts[2] = pbrGroup2Layout;
        desc.bindGroupLayoutCount = 3U;
        desc.vertexBuffers[0] = RHI::VertexBufferLayout{.stride = 48U, .stepMode = RHI::VertexStepMode::Vertex};
        desc.vertexBufferCount = 1U;
        desc.vertexAttributes[0] =
            RHI::VertexAttribute{.location = 0U, .bufferSlot = 0U, .format = RHI::VertexFormat::Float3, .offset = 0U};
        desc.vertexAttributes[1] =
            RHI::VertexAttribute{.location = 1U, .bufferSlot = 0U, .format = RHI::VertexFormat::Float3, .offset = 12U};
        desc.vertexAttributes[2] =
            RHI::VertexAttribute{.location = 2U, .bufferSlot = 0U, .format = RHI::VertexFormat::Float4, .offset = 24U};
        desc.vertexAttributes[3] =
            RHI::VertexAttribute{.location = 3U, .bufferSlot = 0U, .format = RHI::VertexFormat::Float2, .offset = 40U};
        desc.vertexAttributeCount = 4U;
    }
    else if (key.program == PipelineProgram::Skybox)
    {
        desc.vertexShader = rhiShaders[static_cast<std::uint32_t>(BuiltinShaderIndex::SkyboxVert)];
        desc.fragmentShader = rhiShaders[static_cast<std::uint32_t>(BuiltinShaderIndex::SkyboxFrag)];
        desc.bindGroupLayouts[1] = skyboxGroup1Layout;
        desc.bindGroupLayoutCount = 2U;
        desc.vertexBufferCount = 0U;
        desc.vertexAttributeCount = 0U;
    }
    else
    {
        desc.vertexShader = rhiShaders[static_cast<std::uint32_t>(BuiltinShaderIndex::DebugLineVert)];
        desc.fragmentShader = rhiShaders[static_cast<std::uint32_t>(BuiltinShaderIndex::DebugLineFrag)];
        desc.vertexBuffers[0] = RHI::VertexBufferLayout{.stride = 16U, .stepMode = RHI::VertexStepMode::Vertex};
        desc.vertexBufferCount = 1U;
        desc.vertexAttributes[0] =
            RHI::VertexAttribute{.location = 0U, .bufferSlot = 0U, .format = RHI::VertexFormat::Float3, .offset = 0U};
        desc.vertexAttributes[1] = RHI::VertexAttribute{
            .location = 1U, .bufferSlot = 0U, .format = RHI::VertexFormat::UByte4Norm, .offset = 12U};
        desc.vertexAttributeCount = 2U;
    }

    auto created = device->CreateGraphicsPipeline(desc);
    if (!created)
    {
        return MakeRendererError(RendererError::PipelineCreationFailed);
    }
    for (std::uint32_t i = 0U; i < config.maxCachedPipelines; ++i)
    {
        if (!pipelines[i].occupied)
        {
            pipelines[i].occupied = true;
            pipelines[i].key = key;
            pipelines[i].handle = created.Value();
            ++pipelineCount;
            return created.Value();
        }
    }
    device->DestroyGraphicsPipeline(created.Value());
    return MakeRendererError(RendererError::CapacityExceeded);
}

void GpuResourceCache::FillCacheStats(RendererStats& stats) const noexcept
{
    stats.cachedModelCount = 0U;
    stats.cachedTexture2DCount = 0U;
    stats.cachedCubemapCount = 0U;
    stats.proceduralMeshCount = 0U;
    stats.customMaterialCount = 0U;
    stats.cachedPipelineCount = pipelineCount;
    stats.estimatedGpuBufferBytes = 0U;
    stats.estimatedGpuTextureBytes = 0U;
    if (whiteSrgb.IsValid())
    {
        stats.estimatedGpuTextureBytes += 4U;
    }
    if (whiteLinear.IsValid())
    {
        stats.estimatedGpuTextureBytes += 4U;
    }
    if (flatNormal.IsValid())
    {
        stats.estimatedGpuTextureBytes += 4U;
    }
    if (models != nullptr)
    {
        for (std::uint32_t i = 0U; i < modelCapacity; ++i)
        {
            if (models[i].occupied)
            {
                ++stats.cachedModelCount;
                stats.estimatedGpuBufferBytes += models[i].gpuBytes;
            }
        }
    }
    if (textureSlots != nullptr)
    {
        for (std::uint32_t i = 0U; i < textureSlotCapacity; ++i)
        {
            if (textureSlots[i].occupied)
            {
                if (textureSlots[i].srgbTexture.IsValid())
                {
                    ++stats.cachedTexture2DCount;
                    stats.estimatedGpuTextureBytes += textureSlots[i].srgbBytes;
                }
                if (textureSlots[i].linearTexture.IsValid())
                {
                    ++stats.cachedTexture2DCount;
                    stats.estimatedGpuTextureBytes += textureSlots[i].linearBytes;
                }
            }
        }
    }
    for (std::uint32_t i = 0U; i < kMaxCachedCubemaps; ++i)
    {
        if (cubemaps[i].occupied)
        {
            ++stats.cachedCubemapCount;
            stats.estimatedGpuTextureBytes += cubemaps[i].gpuBytes;
        }
    }
    if (meshes != nullptr)
    {
        for (std::uint32_t i = 0U; i < config.maxProceduralMeshes; ++i)
        {
            if (meshes[i].alive)
            {
                ++stats.proceduralMeshCount;
                stats.estimatedGpuBufferBytes += meshes[i].gpuBytes;
            }
        }
    }
    if (materials != nullptr)
    {
        for (std::uint32_t i = 0U; i < config.maxCustomMaterials; ++i)
        {
            if (materials[i].alive)
            {
                ++stats.customMaterialCount;
            }
        }
    }
}
} // namespace MJQ::Renderer
