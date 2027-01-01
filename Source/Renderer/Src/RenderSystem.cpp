#include <MJQ/Renderer/RenderSystem.h>

#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/RHI/CommandList.h>
#include <MJQ/RHI/Device.h>
#include <MJQ/Renderer/RendererError.h>
#include <MJQ/Resource/ResourceManager.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

#include "RendererInternal.h"

namespace MJQ::Renderer
{
namespace
{
struct DefaultAllocatorHolder
{
    static Core::SystemAllocator s_instance;
};

Core::SystemAllocator DefaultAllocatorHolder::s_instance;

Core::Allocator* ResolveAllocator(Core::Allocator* allocator) noexcept
{
    return allocator != nullptr ? allocator : &DefaultAllocatorHolder::s_instance;
}

[[nodiscard]] bool IsFiniteFloat(float value) noexcept
{
    return std::isfinite(value);
}
} // namespace

Core::Math::Mat3 ExtractLinearMat3(const Core::Math::Mat4& matrix) noexcept
{
    return Core::Math::Mat3{{Core::Math::Vec3{matrix.columns[0].x, matrix.columns[0].y, matrix.columns[0].z},
                             Core::Math::Vec3{matrix.columns[1].x, matrix.columns[1].y, matrix.columns[1].z},
                             Core::Math::Vec3{matrix.columns[2].x, matrix.columns[2].y, matrix.columns[2].z}}};
}

bool IsFiniteMat4(const Core::Math::Mat4& matrix) noexcept
{
    for (std::uint32_t col = 0U; col < 4U; ++col)
    {
        if (!IsFiniteFloat(matrix.columns[col].x) || !IsFiniteFloat(matrix.columns[col].y) ||
            !IsFiniteFloat(matrix.columns[col].z) || !IsFiniteFloat(matrix.columns[col].w))
        {
            return false;
        }
    }
    return true;
}

bool ValidateShaderPathPrefix(const char* prefix, char* outPrefix, std::uint32_t outCapacity) noexcept
{
    if (prefix == nullptr || outPrefix == nullptr || outCapacity == 0U)
    {
        return false;
    }

    const std::size_t length = std::strlen(prefix);
    if (length == 0U || length > kMaxShaderPathPrefixBytes || length >= static_cast<std::size_t>(outCapacity))
    {
        return false;
    }
    if (prefix[0] == '/' || prefix[0] == '\\')
    {
        return false;
    }

    std::uint32_t segmentStart = 0U;
    for (std::size_t i = 0U; i <= length; ++i)
    {
        const char ch = prefix[i];
        if (ch == '\\' || ch == ':')
        {
            return false;
        }
        if (ch == '/' || ch == '\0')
        {
            const std::uint32_t segmentLength = static_cast<std::uint32_t>(i) - segmentStart;
            if (segmentLength == 0U)
            {
                return false;
            }
            if ((segmentLength == 1U && prefix[segmentStart] == '.') ||
                (segmentLength == 2U && prefix[segmentStart] == '.' && prefix[segmentStart + 1U] == '.'))
            {
                return false;
            }
            segmentStart = static_cast<std::uint32_t>(i) + 1U;
        }
    }

    std::memcpy(outPrefix, prefix, length + 1U);
    return true;
}

Core::Result<Core::Math::Mat4> MakeViewMatrixFromWorld(const Core::Math::Mat4& cameraWorldMatrix) noexcept
{
    if (!IsFiniteMat4(cameraWorldMatrix))
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    Core::Math::Mat4 view = Core::Math::Mat4::Identity();
    if (!cameraWorldMatrix.TryInverse(view))
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (!IsFiniteMat4(view))
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    const float det3 = ExtractLinearMat3(view).Determinant();
    if (!IsFiniteFloat(det3) || Core::Math::Abs(det3) <= Core::Math::kEpsilon)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    return view;
}

Core::Result<RenderSystem> RenderSystem::Create(const RendererConfig& config) noexcept
{
    if (config.device == nullptr || config.resourceManager == nullptr)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (config.pipeline == PipelineType::Deferred)
    {
        return MakeRendererError(RendererError::UnsupportedPipeline);
    }
    if (config.pipeline != PipelineType::Forward)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (config.maxProceduralMeshes < 1U || config.maxCustomMaterials < 1U || config.maxExpandedDrawsPerFrame < 1U ||
        config.maxDebugLineVerticesPerFrame < 2U || (config.maxDebugLineVerticesPerFrame % 2U) != 0U ||
        config.maxCachedPipelines < 16U || !IsFiniteFloat(config.maxAnisotropy) || config.maxAnisotropy < 1.0F)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    char shaderPathPrefix[kMaxShaderPathPrefixBytes + 1U]{};
    if (!ValidateShaderPathPrefix(config.shaderPathPrefix, shaderPathPrefix, kMaxShaderPathPrefixBytes + 1U))
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    Core::Allocator* allocator = ResolveAllocator(config.allocator);
    void* memory = allocator->Allocate(sizeof(Impl), alignof(Impl));
    if (memory == nullptr)
    {
        return MakeRendererError(RendererError::OutOfMemory);
    }

    auto* impl = new (memory) Impl();
    impl->config = config;
    impl->allocator = allocator;
    impl->logger = config.logger;
    impl->device = config.device;
    impl->resourceManager = config.resourceManager;
    impl->debugContext = config.debugContext;
    impl->pipeline = config.pipeline;
    impl->config.shaderPathPrefix = impl->shaderPathPrefix;
    std::memcpy(impl->shaderPathPrefix, shaderPathPrefix, kMaxShaderPathPrefixBytes + 1U);

    const RHI::DeviceCapabilities& caps = config.device->GetCapabilities();
    switch (config.clipDepthPolicy)
    {
        case ClipDepthPolicy::Auto:
            impl->clipDepthMode = caps.supportsZeroToOneClipDepth ? Core::Math::ClipDepthMode::ReversedZeroToOne
                                                                  : Core::Math::ClipDepthMode::MinusOneToOne;
            break;
        case ClipDepthPolicy::MinusOneToOne:
            impl->clipDepthMode = Core::Math::ClipDepthMode::MinusOneToOne;
            break;
        case ClipDepthPolicy::ZeroToOne:
            if (!caps.supportsZeroToOneClipDepth)
            {
                impl->~Impl();
                allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
                return MakeRendererError(RendererError::InvalidArgument);
            }
            impl->clipDepthMode = Core::Math::ClipDepthMode::ZeroToOne;
            break;
        case ClipDepthPolicy::ReversedZeroToOne:
            if (!caps.supportsZeroToOneClipDepth)
            {
                impl->~Impl();
                allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
                return MakeRendererError(RendererError::InvalidArgument);
            }
            impl->clipDepthMode = Core::Math::ClipDepthMode::ReversedZeroToOne;
            break;
        default:
            impl->~Impl();
            allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
            return MakeRendererError(RendererError::InvalidArgument);
    }

    auto cacheInit = impl->cache.Initialize(*config.device, *config.resourceManager, *allocator, config.logger, config,
                                            impl->shaderPathPrefix, impl->clipDepthMode);
    if (!cacheInit)
    {
        impl->cache.Shutdown();
        impl->~Impl();
        allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
        return cacheInit.GetError();
    }

    auto commands = RHI::CommandList::Create(allocator);
    if (!commands)
    {
        impl->cache.Shutdown();
        impl->~Impl();
        allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
        return MakeRendererError(RendererError::OutOfMemory);
    }
    impl->commandList = static_cast<RHI::CommandList&&>(commands.Value());

    auto scratch = impl->AllocateFrameScratch();
    if (!scratch)
    {
        impl->ReleaseFrameScratch();
        impl->cache.Shutdown();
        impl->~Impl();
        allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
        return scratch.GetError();
    }

    auto poolInit = impl->transientPool.Initialize(*allocator, MakeDevicePoolBackend(*config.device));
    if (!poolInit)
    {
        impl->ReleaseFrameScratch();
        impl->cache.Shutdown();
        impl->~Impl();
        allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
        return poolInit.GetError();
    }

    auto graphInit = impl->renderGraph.Initialize(*allocator, config.logger);
    if (!graphInit)
    {
        impl->transientPool.Shutdown();
        impl->ReleaseFrameScratch();
        impl->cache.Shutdown();
        impl->~Impl();
        allocator->Deallocate(memory, sizeof(Impl), alignof(Impl));
        return graphInit.GetError();
    }

    RenderSystem system;
    system.m_impl = impl;
    return system;
}

Core::Result<void> RenderSystem::Impl::AllocateFrameScratch() noexcept
{
    const std::uint32_t drawCapacity = config.maxExpandedDrawsPerFrame;
    expandedDraws =
        static_cast<ExpandedDraw*>(allocator->Allocate(sizeof(ExpandedDraw) * drawCapacity, alignof(ExpandedDraw)));
    sortIndices =
        static_cast<std::uint32_t*>(allocator->Allocate(sizeof(std::uint32_t) * drawCapacity, alignof(std::uint32_t)));
    sortScratch =
        static_cast<std::uint32_t*>(allocator->Allocate(sizeof(std::uint32_t) * drawCapacity, alignof(std::uint32_t)));
    perDrawStagingBytes = static_cast<std::size_t>(cache.perDrawStride) * static_cast<std::size_t>(drawCapacity);
    perDrawStaging = static_cast<std::byte*>(allocator->Allocate(perDrawStagingBytes, 16U));
    debugStagingBytes = static_cast<std::size_t>(config.maxDebugLineVerticesPerFrame) * sizeof(Debug::DebugLineVertex);
    debugStaging =
        static_cast<Debug::DebugLineVertex*>(allocator->Allocate(debugStagingBytes, alignof(Debug::DebugLineVertex)));
    if (expandedDraws == nullptr || sortIndices == nullptr || sortScratch == nullptr || perDrawStaging == nullptr ||
        debugStaging == nullptr)
    {
        return MakeRendererError(RendererError::OutOfMemory);
    }
    std::memset(expandedDraws, 0, sizeof(ExpandedDraw) * drawCapacity);
    std::memset(perDrawStaging, 0, perDrawStagingBytes);
    std::memset(debugStaging, 0, debugStagingBytes);
    return Core::Result<void>::Ok();
}

void RenderSystem::Impl::ReleaseFrameScratch() noexcept
{
    if (allocator == nullptr)
    {
        return;
    }
    const std::uint32_t drawCapacity = config.maxExpandedDrawsPerFrame;
    if (expandedDraws != nullptr)
    {
        allocator->Deallocate(expandedDraws, sizeof(ExpandedDraw) * drawCapacity, alignof(ExpandedDraw));
        expandedDraws = nullptr;
    }
    if (sortIndices != nullptr)
    {
        allocator->Deallocate(sortIndices, sizeof(std::uint32_t) * drawCapacity, alignof(std::uint32_t));
        sortIndices = nullptr;
    }
    if (sortScratch != nullptr)
    {
        allocator->Deallocate(sortScratch, sizeof(std::uint32_t) * drawCapacity, alignof(std::uint32_t));
        sortScratch = nullptr;
    }
    if (perDrawStaging != nullptr)
    {
        allocator->Deallocate(perDrawStaging, perDrawStagingBytes, 16U);
        perDrawStaging = nullptr;
    }
    if (debugStaging != nullptr)
    {
        allocator->Deallocate(debugStaging, debugStagingBytes, alignof(Debug::DebugLineVertex));
        debugStaging = nullptr;
    }
}

RenderSystem::~RenderSystem() noexcept
{
    Shutdown();
}

RenderSystem::RenderSystem(RenderSystem&& other) noexcept : m_impl(other.m_impl)
{
    other.m_impl = nullptr;
}

RenderSystem& RenderSystem::operator=(RenderSystem&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    RenderSystem dying(std::move(*this));
    m_impl = other.m_impl;
    other.m_impl = nullptr;
    return *this;
}

void RenderSystem::Shutdown() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    Core::Allocator* allocator = m_impl->allocator;
    m_impl->renderGraph.Shutdown();
    m_impl->transientPool.Shutdown();
    m_impl->ReleaseFrameScratch();
    m_impl->cache.Shutdown();
    m_impl->~Impl();
    if (allocator != nullptr)
    {
        allocator->Deallocate(m_impl, sizeof(Impl), alignof(Impl));
    }
    m_impl = nullptr;
}

bool RenderSystem::IsInitialized() const noexcept
{
    return m_impl != nullptr;
}

PipelineType RenderSystem::GetPipelineType() const noexcept
{
    return m_impl != nullptr ? m_impl->pipeline : PipelineType::Forward;
}

Core::Math::ClipDepthMode RenderSystem::GetActiveClipDepthMode() const noexcept
{
    return m_impl != nullptr ? m_impl->clipDepthMode : Core::Math::ClipDepthMode::MinusOneToOne;
}

Core::Result<MeshHandle> RenderSystem::CreateMesh(const ProceduralMeshDesc& desc) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    return m_impl->cache.CreateMesh(desc);
}

Core::Result<void> RenderSystem::DestroyMesh(MeshHandle mesh) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    return m_impl->cache.DestroyMesh(mesh);
}

bool RenderSystem::IsMeshValid(MeshHandle mesh) const noexcept
{
    return m_impl != nullptr && m_impl->cache.IsMeshValid(mesh);
}

Core::Result<MaterialHandle> RenderSystem::CreateMaterial(const MaterialDesc& desc) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    return m_impl->cache.CreateMaterial(desc);
}

Core::Result<void> RenderSystem::UpdateMaterial(MaterialHandle material, const MaterialDesc& desc) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    return m_impl->cache.UpdateMaterial(material, desc);
}

Core::Result<MaterialDesc> RenderSystem::GetMaterial(MaterialHandle material) const noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    return m_impl->cache.GetMaterial(material);
}

Core::Result<void> RenderSystem::DestroyMaterial(MaterialHandle material) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    return m_impl->cache.DestroyMaterial(material);
}

bool RenderSystem::IsMaterialValid(MaterialHandle material) const noexcept
{
    return m_impl != nullptr && m_impl->cache.IsMaterialValid(material);
}

void RenderSystem::ProcessResourceEvents() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    static_cast<void>(m_impl->cache.ProcessResourceEvents(m_impl->stats));
}

Core::Result<void> RenderSystem::RenderFrame(const RenderSceneView& view) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    return m_impl->RenderForwardFrame(view);
}

RendererStats RenderSystem::GetStats() const noexcept
{
    if (m_impl == nullptr)
    {
        return RendererStats{};
    }
    RendererStats stats = m_impl->stats;
    m_impl->cache.FillCacheStats(stats);
    return stats;
}
} // namespace MJQ::Renderer
