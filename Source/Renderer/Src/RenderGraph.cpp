#include <MJQ/Renderer/RendererError.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

#include "RenderGraph.h"

namespace MJQ::Renderer
{
namespace
{
[[nodiscard]] bool HasTextureUsage(RHI::TextureUsage usage, RHI::TextureUsage flag) noexcept
{
    return (static_cast<std::uint32_t>(usage) & static_cast<std::uint32_t>(flag)) != 0U;
}

[[nodiscard]] bool HasBufferUsage(RHI::BufferUsage usage, RHI::BufferUsage flag) noexcept
{
    return (static_cast<std::uint32_t>(usage) & static_cast<std::uint32_t>(flag)) != 0U;
}

[[nodiscard]] bool IsDepthFormat(RHI::Format format) noexcept
{
    return format == RHI::Format::Depth16Unorm || format == RHI::Format::Depth24Plus ||
           format == RHI::Format::Depth24PlusStencil8 || format == RHI::Format::Depth32Float;
}

[[nodiscard]] bool IsWriteState(RHI::ResourceState state) noexcept
{
    switch (state)
    {
        case RHI::ResourceState::ColorAttachment:
        case RHI::ResourceState::DepthStencilWrite:
        case RHI::ResourceState::CopyDst:
            return true;
        default:
            return false;
    }
}

[[nodiscard]] bool IsValidTextureState(RHI::ResourceState state, const RHI::TextureDesc& desc,
                                       bool allowUndefined) noexcept
{
    switch (state)
    {
        case RHI::ResourceState::Undefined:
            return allowUndefined;
        case RHI::ResourceState::ColorAttachment:
            return !IsDepthFormat(desc.format) && HasTextureUsage(desc.usage, RHI::TextureUsage::RenderAttachment);
        case RHI::ResourceState::DepthStencilWrite:
        case RHI::ResourceState::DepthStencilRead:
            return IsDepthFormat(desc.format) && HasTextureUsage(desc.usage, RHI::TextureUsage::RenderAttachment);
        case RHI::ResourceState::ShaderRead:
            return HasTextureUsage(desc.usage, RHI::TextureUsage::Sampled);
        case RHI::ResourceState::CopySrc:
            return HasTextureUsage(desc.usage, RHI::TextureUsage::CopySrc);
        case RHI::ResourceState::CopyDst:
            return HasTextureUsage(desc.usage, RHI::TextureUsage::CopyDst);
        case RHI::ResourceState::Present:
        case RHI::ResourceState::VertexBuffer:
        case RHI::ResourceState::IndexBuffer:
        case RHI::ResourceState::UniformBuffer:
        default:
            return false;
    }
}

[[nodiscard]] bool IsValidBufferState(RHI::ResourceState state, const RHI::BufferDesc& desc,
                                      bool allowUndefined) noexcept
{
    switch (state)
    {
        case RHI::ResourceState::Undefined:
            return allowUndefined;
        case RHI::ResourceState::VertexBuffer:
            return HasBufferUsage(desc.usage, RHI::BufferUsage::Vertex);
        case RHI::ResourceState::IndexBuffer:
            return HasBufferUsage(desc.usage, RHI::BufferUsage::Index);
        case RHI::ResourceState::UniformBuffer:
            return HasBufferUsage(desc.usage, RHI::BufferUsage::Uniform);
        case RHI::ResourceState::CopySrc:
            return HasBufferUsage(desc.usage, RHI::BufferUsage::CopySrc);
        case RHI::ResourceState::CopyDst:
            return HasBufferUsage(desc.usage, RHI::BufferUsage::CopyDst);
        case RHI::ResourceState::ShaderRead:
        case RHI::ResourceState::ColorAttachment:
        case RHI::ResourceState::DepthStencilWrite:
        case RHI::ResourceState::DepthStencilRead:
        case RHI::ResourceState::Present:
        default:
            return false;
    }
}

[[nodiscard]] bool IsValidSwapChainState(RHI::ResourceState state, bool isWrite) noexcept
{
    if (!isWrite)
    {
        return false;
    }
    return state == RHI::ResourceState::ColorAttachment || state == RHI::ResourceState::DepthStencilWrite;
}

template <typename T> [[nodiscard]] T* AllocArray(Core::Allocator& allocator, std::uint32_t count) noexcept
{
    const std::size_t bytes = sizeof(T) * static_cast<std::size_t>(count);
    void* raw = allocator.Allocate(bytes, alignof(T));
    if (raw == nullptr)
    {
        return nullptr;
    }
    std::memset(raw, 0, bytes);
    return static_cast<T*>(raw);
}

template <typename T> void FreeArray(Core::Allocator& allocator, T*& ptr, std::uint32_t count) noexcept
{
    if (ptr != nullptr)
    {
        const std::size_t bytes = sizeof(T) * static_cast<std::size_t>(count);
        allocator.Deallocate(ptr, bytes, alignof(T));
        ptr = nullptr;
    }
}
} // namespace

RHI::TextureHandle RgPassResources::GetTexture(RgResourceId resource) const noexcept
{
    return m_graph != nullptr ? m_graph->ResolveTexture(resource) : RHI::TextureHandle{};
}

RHI::BufferHandle RgPassResources::GetBuffer(RgResourceId resource) const noexcept
{
    return m_graph != nullptr ? m_graph->ResolveBuffer(resource) : RHI::BufferHandle{};
}

RHI::SwapChainHandle RgPassResources::GetSwapChain(RgResourceId resource) const noexcept
{
    return m_graph != nullptr ? m_graph->ResolveSwapChain(resource) : RHI::SwapChainHandle{};
}

RenderGraph::~RenderGraph() noexcept
{
    Shutdown();
}

Core::Result<void> RenderGraph::Initialize(Core::Allocator& allocator, Core::Logger* logger,
                                           const RgLimits& limits) noexcept
{
    if (limits.maxPasses == 0U || limits.maxPasses > kMaxRenderGraphPasses || limits.maxResources == 0U ||
        limits.maxAccesses == 0U || limits.maxBarriers == 0U)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    if (m_initialized)
    {
        Shutdown();
    }

    m_allocator = &allocator;
    m_logger = logger;
    m_limits = limits;

    m_resources = AllocArray<ResourceEntry>(allocator, limits.maxResources);
    m_passes = AllocArray<PassEntry>(allocator, limits.maxPasses);
    m_accesses = AllocArray<RgAccess>(allocator, limits.maxAccesses);
    m_logicalSlots = AllocArray<LogicalSlotEntry>(allocator, limits.maxResources);
    m_barriers = AllocArray<RgLogicalBarrier>(allocator, limits.maxBarriers);
    m_executionOrder = AllocArray<std::uint32_t>(allocator, limits.maxPasses);
    m_texBarrierScratch = AllocArray<RHI::TextureBarrier>(allocator, limits.maxBarriers);
    m_bufBarrierScratch = AllocArray<RHI::BufferBarrier>(allocator, limits.maxBarriers);

    if (m_resources == nullptr || m_passes == nullptr || m_accesses == nullptr || m_logicalSlots == nullptr ||
        m_barriers == nullptr || m_executionOrder == nullptr || m_texBarrierScratch == nullptr ||
        m_bufBarrierScratch == nullptr)
    {
        Shutdown();
        return MakeRendererError(RendererError::OutOfMemory);
    }

    m_initialized = true;
    Reset();
    return Core::Result<void>::Ok();
}

void RenderGraph::Shutdown() noexcept
{
    if (m_allocator != nullptr)
    {
        FreeArray(*m_allocator, m_resources, m_limits.maxResources);
        FreeArray(*m_allocator, m_passes, m_limits.maxPasses);
        FreeArray(*m_allocator, m_accesses, m_limits.maxAccesses);
        FreeArray(*m_allocator, m_logicalSlots, m_limits.maxResources);
        FreeArray(*m_allocator, m_barriers, m_limits.maxBarriers);
        FreeArray(*m_allocator, m_executionOrder, m_limits.maxPasses);
        FreeArray(*m_allocator, m_texBarrierScratch, m_limits.maxBarriers);
        FreeArray(*m_allocator, m_bufBarrierScratch, m_limits.maxBarriers);
    }

    m_allocator = nullptr;
    m_logger = nullptr;
    m_limits = RgLimits{};
    m_resourceCount = 0U;
    m_passCount = 0U;
    m_accessCount = 0U;
    m_logicalSlotCount = 0U;
    m_barrierCount = 0U;
    m_executionOrderCount = 0U;
    m_epilogueFirstBarrier = 0U;
    m_epilogueBarrierCount = 0U;
    m_aliveMask = 0U;
    m_initialized = false;
    m_compiled = false;
    m_realized = false;
}

void RenderGraph::Reset() noexcept
{
    m_resourceCount = 0U;
    m_passCount = 0U;
    m_accessCount = 0U;
    m_logicalSlotCount = 0U;
    m_barrierCount = 0U;
    m_executionOrderCount = 0U;
    m_epilogueFirstBarrier = 0U;
    m_epilogueBarrierCount = 0U;
    std::memset(m_dataDepAdj, 0, sizeof(m_dataDepAdj));
    std::memset(m_orderAdj, 0, sizeof(m_orderAdj));
    std::memset(m_explicitOrderAdj, 0, sizeof(m_explicitOrderAdj));
    m_aliveMask = 0U;
    m_compiled = false;
    m_realized = false;
}

Core::Result<RgResourceId> RenderGraph::ImportSwapChain(RHI::SwapChainHandle swapChain) noexcept
{
    if (!m_initialized)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    if (!swapChain.IsValid())
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (m_resourceCount >= m_limits.maxResources)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }

    const std::uint32_t idx = m_resourceCount++;
    ResourceEntry& entry = m_resources[idx];
    entry = ResourceEntry{};
    entry.kind = ResourceKind::SwapChain;
    entry.swapChain = swapChain;
    return RgResourceId{.index = static_cast<std::uint16_t>(idx)};
}

Core::Result<RgResourceId> RenderGraph::ImportTexture(RHI::TextureHandle texture, const RHI::TextureDesc& desc,
                                                      RHI::ResourceState initialState, bool hasFinalState,
                                                      RHI::ResourceState finalState) noexcept
{
    if (!m_initialized)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    if (!texture.IsValid() || desc.width == 0U || desc.height == 0U || desc.mipLevels == 0U ||
        desc.format == RHI::Format::Undefined)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (m_resourceCount >= m_limits.maxResources)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }

    const std::uint32_t idx = m_resourceCount++;
    ResourceEntry& entry = m_resources[idx];
    entry = ResourceEntry{};
    entry.kind = ResourceKind::ExternalTexture;
    entry.texture = texture;
    entry.textureDesc = desc;
    entry.initialState = initialState;
    entry.hasFinalState = hasFinalState;
    entry.finalState = finalState;
    return RgResourceId{.index = static_cast<std::uint16_t>(idx)};
}

Core::Result<RgResourceId> RenderGraph::ImportBuffer(RHI::BufferHandle buffer, const RHI::BufferDesc& desc,
                                                     RHI::ResourceState initialState, bool hasFinalState,
                                                     RHI::ResourceState finalState) noexcept
{
    if (!m_initialized)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    if (!buffer.IsValid() || desc.sizeBytes == 0U)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (m_resourceCount >= m_limits.maxResources)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }

    const std::uint32_t idx = m_resourceCount++;
    ResourceEntry& entry = m_resources[idx];
    entry = ResourceEntry{};
    entry.kind = ResourceKind::ExternalBuffer;
    entry.buffer = buffer;
    entry.bufferDesc = desc;
    entry.initialState = initialState;
    entry.hasFinalState = hasFinalState;
    entry.finalState = finalState;
    return RgResourceId{.index = static_cast<std::uint16_t>(idx)};
}

Core::Result<RgResourceId> RenderGraph::CreateTransientTexture(const RHI::TextureDesc& desc) noexcept
{
    if (!m_initialized)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    if (desc.width == 0U || desc.height == 0U || desc.mipLevels == 0U || desc.format == RHI::Format::Undefined)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (m_resourceCount >= m_limits.maxResources)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }

    const std::uint32_t idx = m_resourceCount++;
    ResourceEntry& entry = m_resources[idx];
    entry = ResourceEntry{};
    entry.kind = ResourceKind::TransientTexture;
    entry.textureDesc = desc;
    return RgResourceId{.index = static_cast<std::uint16_t>(idx)};
}

Core::Result<std::uint32_t> RenderGraph::AddPass(const char* debugName, std::span<const RgAccess> accesses,
                                                 RgPassExecuteFn executeFn, void* userData, bool hasSideEffect) noexcept
{
    if (!m_initialized)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    if (executeFn == nullptr)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (m_passCount >= m_limits.maxPasses ||
        accesses.size() > static_cast<std::size_t>(m_limits.maxAccesses - m_accessCount))
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }

    const std::uint32_t passIndex = m_passCount++;
    PassEntry& pass = m_passes[passIndex];
    pass = PassEntry{};
    pass.debugName = debugName != nullptr ? debugName : "UnnamedPass";
    pass.firstAccess = m_accessCount;
    pass.accessCount = static_cast<std::uint32_t>(accesses.size());
    pass.executeFn = executeFn;
    pass.userData = userData;
    pass.hasSideEffect = hasSideEffect;

    for (std::size_t i = 0U; i < accesses.size(); ++i)
    {
        m_accesses[m_accessCount++] = accesses[i];
    }

    m_compiled = false;
    m_realized = false;
    return passIndex;
}

Core::Result<void> RenderGraph::AddPassDependency(std::uint32_t fromPass, std::uint32_t toPass) noexcept
{
    if (!m_initialized)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    if (fromPass >= m_passCount || toPass >= m_passCount || fromPass == toPass)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    m_explicitOrderAdj[fromPass] |= (1ULL << toPass);
    m_compiled = false;
    m_realized = false;
    return Core::Result<void>::Ok();
}

Core::Result<void> RenderGraph::ValidateCompileInputs() noexcept
{
    for (std::uint32_t r = 0U; r < m_resourceCount; ++r)
    {
        const ResourceEntry& entry = m_resources[r];
        if (entry.kind == ResourceKind::ExternalTexture)
        {
            if (!IsValidTextureState(entry.initialState, entry.textureDesc, true))
            {
                MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: invalid external texture initialState");
                return MakeRendererError(RendererError::InvalidArgument);
            }
            if (entry.hasFinalState && !IsValidTextureState(entry.finalState, entry.textureDesc, false))
            {
                MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: invalid external texture finalState");
                return MakeRendererError(RendererError::InvalidArgument);
            }
        }
        else if (entry.kind == ResourceKind::ExternalBuffer)
        {
            if (!IsValidBufferState(entry.initialState, entry.bufferDesc, true))
            {
                MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: invalid external buffer initialState");
                return MakeRendererError(RendererError::InvalidArgument);
            }
            if (entry.hasFinalState && !IsValidBufferState(entry.finalState, entry.bufferDesc, false))
            {
                MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: invalid external buffer finalState");
                return MakeRendererError(RendererError::InvalidArgument);
            }
        }
    }

    for (std::uint32_t p = 0U; p < m_passCount; ++p)
    {
        const PassEntry& pass = m_passes[p];
        for (std::uint32_t i = 0U; i < pass.accessCount; ++i)
        {
            const RgAccess& access = m_accesses[pass.firstAccess + i];
            if (!access.resource.IsValid() || access.resource.index >= m_resourceCount)
            {
                MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: out-of-bounds resource handle in pass '{}'",
                                 pass.debugName);
                return MakeRendererError(RendererError::InvalidArgument);
            }
            if (access.readsPrevious && !access.isWrite)
            {
                MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: readsPrevious requires isWrite=true in pass '{}'",
                                 pass.debugName);
                return MakeRendererError(RendererError::InvalidArgument);
            }
            for (std::uint32_t j = 0U; j < i; ++j)
            {
                if (m_accesses[pass.firstAccess + j].resource == access.resource)
                {
                    MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: duplicate resource access in pass '{}'",
                                     pass.debugName);
                    return MakeRendererError(RendererError::InvalidArgument);
                }
            }

            const ResourceEntry& entry = m_resources[access.resource.index];
            bool validState = false;
            if (entry.kind == ResourceKind::SwapChain)
            {
                validState = IsValidSwapChainState(access.state, access.isWrite);
            }
            else if (entry.kind == ResourceKind::ExternalTexture || entry.kind == ResourceKind::TransientTexture)
            {
                validState = IsValidTextureState(access.state, entry.textureDesc, false) &&
                             (IsWriteState(access.state) == access.isWrite);
            }
            else if (entry.kind == ResourceKind::ExternalBuffer)
            {
                validState = IsValidBufferState(access.state, entry.bufferDesc, false) &&
                             (IsWriteState(access.state) == access.isWrite);
            }
            if (!validState)
            {
                MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: incompatible resource state in pass '{}'",
                                 pass.debugName);
                return MakeRendererError(RendererError::InvalidArgument);
            }
        }
    }

    return Core::Result<void>::Ok();
}

void RenderGraph::BuildDependencyMatrices() noexcept
{
    std::memset(m_dataDepAdj, 0, sizeof(m_dataDepAdj));
    std::memset(m_orderAdj, 0, sizeof(m_orderAdj));
    for (std::uint32_t p = 0U; p < m_passCount; ++p)
    {
        m_orderAdj[p] = m_explicitOrderAdj[p];
    }

    for (std::uint32_t r = 0U; r < m_resourceCount; ++r)
    {
        ResourceEntry& entry = m_resources[r];
        entry.hasBeenWritten = false;
        entry.lastWriterPass = 0U;
        entry.readersOfCurrentVersion = 0U;
    }

    for (std::uint32_t p = 0U; p < m_passCount; ++p)
    {
        const PassEntry& pass = m_passes[p];
        for (std::uint32_t i = 0U; i < pass.accessCount; ++i)
        {
            const RgAccess& access = m_accesses[pass.firstAccess + i];
            ResourceEntry& entry = m_resources[access.resource.index];
            const std::uint64_t passBit = 1ULL << p;

            if (access.isWrite)
            {
                std::uint64_t oldReaders = entry.readersOfCurrentVersion & (~passBit);
                while (oldReaders != 0U)
                {
                    const auto reader = static_cast<std::uint32_t>(std::countr_zero(oldReaders));
                    m_orderAdj[reader] |= passBit;
                    oldReaders &= (oldReaders - 1U);
                }
                if (entry.hasBeenWritten && entry.lastWriterPass != p)
                {
                    m_orderAdj[entry.lastWriterPass] |= passBit;
                    if (access.readsPrevious)
                    {
                        m_dataDepAdj[entry.lastWriterPass] |= passBit;
                    }
                }
                entry.hasBeenWritten = true;
                entry.lastWriterPass = p;
                entry.readersOfCurrentVersion = 0U;
            }
            else
            {
                if (entry.hasBeenWritten && entry.lastWriterPass != p)
                {
                    m_dataDepAdj[entry.lastWriterPass] |= passBit;
                    m_orderAdj[entry.lastWriterPass] |= passBit;
                }
                entry.readersOfCurrentVersion |= passBit;
            }
        }
    }
}

void RenderGraph::CullDeadPasses() noexcept
{
    m_aliveMask = 0U;
    std::uint64_t worklist = 0U;

    for (std::uint32_t p = 0U; p < m_passCount; ++p)
    {
        PassEntry& pass = m_passes[p];
        pass.alive = false;
        bool isRoot = pass.hasSideEffect;
        if (!isRoot)
        {
            for (std::uint32_t i = 0U; i < pass.accessCount; ++i)
            {
                const RgAccess& access = m_accesses[pass.firstAccess + i];
                const ResourceKind kind = m_resources[access.resource.index].kind;
                if (access.isWrite && kind != ResourceKind::TransientTexture)
                {
                    isRoot = true;
                    break;
                }
            }
        }
        if (isRoot)
        {
            const std::uint64_t bit = 1ULL << p;
            m_aliveMask |= bit;
            worklist |= bit;
        }
    }

    while (worklist != 0U)
    {
        const auto p = static_cast<std::uint32_t>(std::countr_zero(worklist));
        worklist &= (worklist - 1U);
        const std::uint64_t pBit = 1ULL << p;

        for (std::uint32_t src = 0U; src < m_passCount; ++src)
        {
            const std::uint64_t srcBit = 1ULL << src;
            if ((m_aliveMask & srcBit) == 0U && (m_dataDepAdj[src] & pBit) != 0U)
            {
                m_aliveMask |= srcBit;
                worklist |= srcBit;
            }
        }
    }

    for (std::uint32_t p = 0U; p < m_passCount; ++p)
    {
        m_passes[p].alive = (m_aliveMask & (1ULL << p)) != 0U;
    }
}

Core::Result<void> RenderGraph::TopologicalSortAlivePasses() noexcept
{
    m_executionOrderCount = 0U;
    const auto aliveCount = static_cast<std::uint32_t>(std::popcount(m_aliveMask));
    if (aliveCount == 0U)
    {
        return Core::Result<void>::Ok();
    }

    std::uint32_t indegree[kMaxRenderGraphPasses]{};
    std::uint64_t remaining = m_aliveMask;
    while (remaining != 0U)
    {
        const auto src = static_cast<std::uint32_t>(std::countr_zero(remaining));
        remaining &= (remaining - 1U);
        // Kept to satisfy clang-analyzer-security.ArrayBound on std::countr_zero return range.
        if (src >= kMaxRenderGraphPasses)
        {
            break;
        }
        std::uint64_t targets = m_orderAdj[src] & m_aliveMask;
        while (targets != 0U)
        {
            const auto dst = static_cast<std::uint32_t>(std::countr_zero(targets));
            targets &= (targets - 1U);
            // Kept to satisfy clang-analyzer-security.ArrayBound on std::countr_zero return range.
            if (dst >= kMaxRenderGraphPasses)
            {
                break;
            }
            ++indegree[dst];
        }
    }

    std::uint64_t readyMask = 0U;
    remaining = m_aliveMask;
    while (remaining != 0U)
    {
        const auto p = static_cast<std::uint32_t>(std::countr_zero(remaining));
        remaining &= (remaining - 1U);
        if (p < kMaxRenderGraphPasses && indegree[p] == 0U)
        {
            readyMask |= (1ULL << p);
        }
    }

    std::uint64_t visited = 0U;
    while (readyMask != 0U)
    {
        const auto p = static_cast<std::uint32_t>(std::countr_zero(readyMask));
        if (p >= kMaxRenderGraphPasses)
        {
            break;
        }
        const std::uint64_t pBit = 1ULL << p;
        readyMask &= ~pBit;
        visited |= pBit;
        m_executionOrder[m_executionOrderCount++] = p;

        std::uint64_t targets = m_orderAdj[p] & m_aliveMask;
        while (targets != 0U)
        {
            const auto dst = static_cast<std::uint32_t>(std::countr_zero(targets));
            targets &= (targets - 1U);
            if (dst >= kMaxRenderGraphPasses)
            {
                break;
            }
            --indegree[dst];
            if (indegree[dst] == 0U)
            {
                readyMask |= (1ULL << dst);
            }
        }
    }

    if (m_executionOrderCount != aliveCount)
    {
        std::uint64_t cycleMask = m_aliveMask & ~visited;
        while (cycleMask != 0U)
        {
            const auto p = static_cast<std::uint32_t>(std::countr_zero(cycleMask));
            cycleMask &= (cycleMask - 1U);
            MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: cycle involves pass '{}'", m_passes[p].debugName);
        }
        MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: cycle detected among alive passes");
        return MakeRendererError(RendererError::InvalidArgument);
    }

    return Core::Result<void>::Ok();
}

Core::Result<void> RenderGraph::AppendBarrier(RgLogicalBarrier barrier) noexcept
{
    if (m_barrierCount >= m_limits.maxBarriers)
    {
        return MakeRendererError(RendererError::CapacityExceeded);
    }
    m_barriers[m_barrierCount++] = barrier;
    return Core::Result<void>::Ok();
}

Core::Result<void> RenderGraph::BuildLogicalSlotsAndBarriers() noexcept
{
    m_logicalSlotCount = 0U;
    m_barrierCount = 0U;
    m_epilogueFirstBarrier = 0U;
    m_epilogueBarrierCount = 0U;

    for (std::uint32_t r = 0U; r < m_resourceCount; ++r)
    {
        ResourceEntry& entry = m_resources[r];
        entry.firstAliveOrder = 0xFFFFFFFFU;
        entry.lastAliveOrder = 0U;
        entry.logicalSlot = kInvalidRgLogicalSlot;
        entry.currentState = entry.initialState;
        entry.accessedByAlivePass = false;
    }

    for (std::uint32_t order = 0U; order < m_executionOrderCount; ++order)
    {
        const PassEntry& pass = m_passes[m_executionOrder[order]];
        for (std::uint32_t i = 0U; i < pass.accessCount; ++i)
        {
            const RgAccess& access = m_accesses[pass.firstAccess + i];
            ResourceEntry& entry = m_resources[access.resource.index];
            if (!entry.accessedByAlivePass)
            {
                entry.accessedByAlivePass = true;
                entry.firstAliveOrder = order;
            }
            entry.lastAliveOrder = order;
        }
    }

    for (std::uint32_t order = 0U; order < m_executionOrderCount; ++order)
    {
        PassEntry& pass = m_passes[m_executionOrder[order]];
        pass.firstBarrier = m_barrierCount;
        pass.barrierCount = 0U;

        for (std::uint32_t i = 0U; i < pass.accessCount; ++i)
        {
            const RgAccess& access = m_accesses[pass.firstAccess + i];
            ResourceEntry& entry = m_resources[access.resource.index];
            if (entry.kind == ResourceKind::SwapChain)
            {
                continue;
            }

            if (entry.kind == ResourceKind::TransientTexture)
            {
                if (entry.logicalSlot == kInvalidRgLogicalSlot)
                {
                    if (!access.isWrite)
                    {
                        MJQ_LOG_CRITICAL(m_logger, "Renderer",
                                         "RenderGraph: first access to transient texture must be a write in pass '{}'",
                                         pass.debugName);
                        return MakeRendererError(RendererError::InvalidArgument);
                    }
                    const RgTransientTextureKey key = MakeTransientTextureKey(entry.textureDesc);
                    std::uint32_t chosenSlot = kInvalidRgLogicalSlot;
                    for (std::uint32_t s = 0U; s < m_logicalSlotCount; ++s)
                    {
                        if (m_logicalSlots[s].key == key && m_logicalSlots[s].lastAliveOrder < entry.firstAliveOrder)
                        {
                            chosenSlot = s;
                            break;
                        }
                    }
                    if (chosenSlot == kInvalidRgLogicalSlot)
                    {
                        chosenSlot = m_logicalSlotCount++;
                        LogicalSlotEntry& slot = m_logicalSlots[chosenSlot];
                        slot = LogicalSlotEntry{};
                        slot.key = key;
                        slot.desc = entry.textureDesc;
                        slot.lastAliveOrder = entry.lastAliveOrder;
                    }
                    else
                    {
                        m_logicalSlots[chosenSlot].lastAliveOrder = entry.lastAliveOrder;
                    }
                    entry.logicalSlot = chosenSlot;
                }

                LogicalSlotEntry& slot = m_logicalSlots[entry.logicalSlot];
                const bool resolveFromPool = !slot.usedYet;
                if (resolveFromPool || slot.currentState != access.state ||
                    (IsWriteState(slot.currentState) && IsWriteState(access.state)))
                {
                    RgLogicalBarrier barrier{};
                    barrier.isBuffer = false;
                    barrier.resourceIndex = access.resource.index;
                    barrier.logicalSlot = entry.logicalSlot;
                    barrier.resolveBeforeFromPool = resolveFromPool;
                    barrier.beforeState = slot.currentState;
                    barrier.afterState = access.state;
                    auto appended = AppendBarrier(barrier);
                    if (!appended)
                    {
                        return appended.GetError();
                    }
                }
                slot.usedYet = true;
                slot.currentState = access.state;
            }
            else
            {
                const bool isBuffer = (entry.kind == ResourceKind::ExternalBuffer);
                if (entry.currentState != access.state ||
                    (IsWriteState(entry.currentState) && IsWriteState(access.state)))
                {
                    RgLogicalBarrier barrier{};
                    barrier.isBuffer = isBuffer;
                    barrier.resourceIndex = access.resource.index;
                    barrier.logicalSlot = kInvalidRgLogicalSlot;
                    barrier.resolveBeforeFromPool = false;
                    barrier.beforeState = entry.currentState;
                    barrier.afterState = access.state;
                    auto appended = AppendBarrier(barrier);
                    if (!appended)
                    {
                        return appended.GetError();
                    }
                }
                entry.currentState = access.state;
            }
        }

        pass.barrierCount = m_barrierCount - pass.firstBarrier;
    }

    m_epilogueFirstBarrier = m_barrierCount;
    for (std::uint32_t r = 0U; r < m_resourceCount; ++r)
    {
        const ResourceEntry& entry = m_resources[r];
        if ((entry.kind == ResourceKind::ExternalTexture || entry.kind == ResourceKind::ExternalBuffer) &&
            entry.hasFinalState && entry.currentState != entry.finalState)
        {
            RgLogicalBarrier barrier{};
            barrier.isBuffer = (entry.kind == ResourceKind::ExternalBuffer);
            barrier.resourceIndex = static_cast<std::uint16_t>(r);
            barrier.logicalSlot = kInvalidRgLogicalSlot;
            barrier.resolveBeforeFromPool = false;
            barrier.beforeState = entry.currentState;
            barrier.afterState = entry.finalState;
            auto appended = AppendBarrier(barrier);
            if (!appended)
            {
                return appended.GetError();
            }
        }
    }
    m_epilogueBarrierCount = m_barrierCount - m_epilogueFirstBarrier;

    return Core::Result<void>::Ok();
}

Core::Result<void> RenderGraph::Compile() noexcept
{
    if (!m_initialized)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }

    m_compiled = false;
    m_realized = false;

    auto validated = ValidateCompileInputs();
    if (!validated)
    {
        return validated.GetError();
    }

    BuildDependencyMatrices();

    // Reject reads from transient textures that were never written by any pass.
    for (std::uint32_t p = 0U; p < m_passCount; ++p)
    {
        const PassEntry& pass = m_passes[p];
        for (std::uint32_t i = 0U; i < pass.accessCount; ++i)
        {
            const RgAccess& access = m_accesses[pass.firstAccess + i];
            const ResourceEntry& entry = m_resources[access.resource.index];
            if (entry.kind == ResourceKind::TransientTexture && !access.isWrite && !entry.hasBeenWritten)
            {
                MJQ_LOG_CRITICAL(m_logger, "Renderer", "RenderGraph: read of unwritten transient texture in pass '{}'",
                                 pass.debugName);
                return MakeRendererError(RendererError::InvalidArgument);
            }
        }
    }

    CullDeadPasses();

    auto sorted = TopologicalSortAlivePasses();
    if (!sorted)
    {
        return sorted.GetError();
    }

    auto built = BuildLogicalSlotsAndBarriers();
    if (!built)
    {
        return built.GetError();
    }

    m_compiled = true;
    return Core::Result<void>::Ok();
}

Core::Result<void> RenderGraph::Realize(RenderGraphTransientPool& pool) noexcept
{
    if (!m_initialized || !m_compiled)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    m_realized = false;

    for (std::uint32_t s = 0U; s < m_logicalSlotCount; ++s)
    {
        auto acquired = pool.AcquireTexture(m_logicalSlots[s].desc);
        if (!acquired)
        {
            pool.ReleaseFrameLeases();
            return acquired.GetError();
        }
        m_logicalSlots[s].poolSlot = acquired.Value().poolSlot;
        m_logicalSlots[s].physicalHandle = acquired.Value().handle;
    }

    for (std::uint32_t b = 0U; b < m_barrierCount; ++b)
    {
        RgLogicalBarrier& barrier = m_barriers[b];
        if (barrier.resolveBeforeFromPool && barrier.logicalSlot != kInvalidRgLogicalSlot)
        {
            const std::uint32_t poolSlot = m_logicalSlots[barrier.logicalSlot].poolSlot;
            barrier.beforeState = pool.GetSlotLastState(poolSlot);
        }
    }

    m_realized = true;
    return Core::Result<void>::Ok();
}

void RenderGraph::EmitPassBarriers(std::uint32_t firstBarrier, std::uint32_t barrierCount,
                                   RHI::CommandList& commandList) noexcept
{
    if (barrierCount == 0U)
    {
        return;
    }

    std::uint32_t texCount = 0U;
    std::uint32_t bufCount = 0U;

    for (std::uint32_t i = 0U; i < barrierCount; ++i)
    {
        const RgLogicalBarrier& b = m_barriers[firstBarrier + i];
        if (b.beforeState == b.afterState && !IsWriteState(b.afterState))
        {
            continue;
        }
        if (b.isBuffer)
        {
            RHI::BufferBarrier bb{};
            bb.buffer = m_resources[b.resourceIndex].buffer;
            bb.beforeState = b.beforeState;
            bb.afterState = b.afterState;
            bb.offset = 0U;
            bb.sizeBytes = RHI::kWholeBufferSize;
            m_bufBarrierScratch[bufCount++] = bb;
        }
        else
        {
            RHI::TextureBarrier tb{};
            tb.texture = (b.logicalSlot != kInvalidRgLogicalSlot) ? m_logicalSlots[b.logicalSlot].physicalHandle
                                                                  : m_resources[b.resourceIndex].texture;
            tb.beforeState = b.beforeState;
            tb.afterState = b.afterState;
            tb.subresourceRange = RHI::TextureSubresourceRange{};
            m_texBarrierScratch[texCount++] = tb;
        }
    }

    if (texCount > 0U || bufCount > 0U)
    {
        commandList.ResourceBarrier(std::span<const RHI::TextureBarrier>(m_texBarrierScratch, texCount),
                                    std::span<const RHI::BufferBarrier>(m_bufBarrierScratch, bufCount));
    }
}

Core::Result<void> RenderGraph::Execute(RHI::CommandList& commandList, RenderGraphTransientPool& pool) noexcept
{
    if (!m_initialized || !m_compiled || !m_realized)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    RgPassResources passResources(*this);

    for (std::uint32_t order = 0U; order < m_executionOrderCount; ++order)
    {
        const PassEntry& pass = m_passes[m_executionOrder[order]];
        EmitPassBarriers(pass.firstBarrier, pass.barrierCount, commandList);
        auto res = pass.executeFn(pass.userData, commandList, passResources);
        if (!res)
        {
            pool.ResetTouchedSlotsToUndefined();
            m_realized = false;
            return res.GetError();
        }
    }

    EmitPassBarriers(m_epilogueFirstBarrier, m_epilogueBarrierCount, commandList);

    for (std::uint32_t s = 0U; s < m_logicalSlotCount; ++s)
    {
        pool.SetSlotLastState(m_logicalSlots[s].poolSlot, m_logicalSlots[s].currentState);
    }
    pool.ReleaseFrameLeases();
    m_realized = false;
    return Core::Result<void>::Ok();
}

RHI::TextureHandle RenderGraph::ResolveTexture(RgResourceId resource) const noexcept
{
    if (!resource.IsValid() || resource.index >= m_resourceCount)
    {
        return RHI::TextureHandle{};
    }
    const ResourceEntry& entry = m_resources[resource.index];
    if (entry.kind == ResourceKind::ExternalTexture)
    {
        return entry.texture;
    }
    if (entry.kind == ResourceKind::TransientTexture && entry.logicalSlot != kInvalidRgLogicalSlot)
    {
        return m_logicalSlots[entry.logicalSlot].physicalHandle;
    }
    return RHI::TextureHandle{};
}

RHI::BufferHandle RenderGraph::ResolveBuffer(RgResourceId resource) const noexcept
{
    if (!resource.IsValid() || resource.index >= m_resourceCount)
    {
        return RHI::BufferHandle{};
    }
    const ResourceEntry& entry = m_resources[resource.index];
    return entry.kind == ResourceKind::ExternalBuffer ? entry.buffer : RHI::BufferHandle{};
}

RHI::SwapChainHandle RenderGraph::ResolveSwapChain(RgResourceId resource) const noexcept
{
    if (!resource.IsValid() || resource.index >= m_resourceCount)
    {
        return RHI::SwapChainHandle{};
    }
    const ResourceEntry& entry = m_resources[resource.index];
    return entry.kind == ResourceKind::SwapChain ? entry.swapChain : RHI::SwapChainHandle{};
}

bool RenderGraph::IsInitialized() const noexcept
{
    return m_initialized;
}

std::span<const std::uint32_t> RenderGraph::GetExecutionOrder() const noexcept
{
    return {m_executionOrder, m_executionOrderCount};
}

bool RenderGraph::IsPassAlive(std::uint32_t passIndex) const noexcept
{
    return passIndex < m_passCount && m_passes[passIndex].alive;
}

std::span<const RgLogicalBarrier> RenderGraph::GetPassLogicalBarriers(std::uint32_t orderIndex) const noexcept
{
    if (orderIndex >= m_executionOrderCount)
    {
        return {};
    }
    const PassEntry& pass = m_passes[m_executionOrder[orderIndex]];
    return {m_barriers + pass.firstBarrier, pass.barrierCount};
}

std::span<const RgLogicalBarrier> RenderGraph::GetEpilogueLogicalBarriers() const noexcept
{
    return {m_barriers + m_epilogueFirstBarrier, m_epilogueBarrierCount};
}

std::uint32_t RenderGraph::GetTransientLogicalSlot(RgResourceId resource) const noexcept
{
    if (!resource.IsValid() || resource.index >= m_resourceCount)
    {
        return kInvalidRgLogicalSlot;
    }
    const ResourceEntry& entry = m_resources[resource.index];
    return entry.kind == ResourceKind::TransientTexture ? entry.logicalSlot : kInvalidRgLogicalSlot;
}

std::uint32_t RenderGraph::GetLogicalSlotCount() const noexcept
{
    return m_logicalSlotCount;
}
} // namespace MJQ::Renderer
