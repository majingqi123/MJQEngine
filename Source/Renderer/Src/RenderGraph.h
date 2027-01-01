#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Core/Result.h>
#include <MJQ/RHI/Barrier.h>
#include <MJQ/RHI/CommandList.h>
#include <MJQ/RHI/Resources.h>
#include <MJQ/RHI/RhiHandles.h>

#include <cstdint>
#include <span>

#include "RenderGraphTransientPool.h"

namespace MJQ::Renderer
{
inline constexpr std::uint32_t kMaxRenderGraphPasses = 64U;
inline constexpr std::uint16_t kInvalidRgResourceIndex = 0xFFFFU;
inline constexpr std::uint32_t kInvalidRgLogicalSlot = 0xFFFFFFFFU;

static_assert(kMaxRenderGraphPasses <= 64U, "RenderGraph bit-matrix requires maxPasses <= 64.");

struct RgResourceId
{
    std::uint16_t index = kInvalidRgResourceIndex;

    [[nodiscard]] bool IsValid() const noexcept
    {
        return index != kInvalidRgResourceIndex;
    }

    [[nodiscard]] bool operator==(const RgResourceId& other) const noexcept = default;
};

struct RgLimits
{
    std::uint32_t maxPasses = kMaxRenderGraphPasses;
    std::uint32_t maxResources = 128U;
    std::uint32_t maxAccesses = 512U;
    std::uint32_t maxBarriers = 256U;
};

struct RgAccess
{
    RgResourceId resource{};
    RHI::ResourceState state = RHI::ResourceState::Undefined;
    bool isWrite = false;
    bool readsPrevious = false;
};

struct RgLogicalBarrier
{
    bool isBuffer = false;
    std::uint16_t resourceIndex = kInvalidRgResourceIndex;
    std::uint32_t logicalSlot = kInvalidRgLogicalSlot;
    bool resolveBeforeFromPool = false;
    RHI::ResourceState beforeState = RHI::ResourceState::Undefined;
    RHI::ResourceState afterState = RHI::ResourceState::Undefined;
};

class RenderGraph;

class RgPassResources
{
public:
    explicit RgPassResources(const RenderGraph& graph) noexcept : m_graph(&graph) {}

    [[nodiscard]] RHI::TextureHandle GetTexture(RgResourceId resource) const noexcept;
    [[nodiscard]] RHI::BufferHandle GetBuffer(RgResourceId resource) const noexcept;
    [[nodiscard]] RHI::SwapChainHandle GetSwapChain(RgResourceId resource) const noexcept;

private:
    const RenderGraph* m_graph = nullptr;
};

using RgPassExecuteFn = Core::Result<void> (*)(void* userData, RHI::CommandList& commandList,
                                               const RgPassResources& resources) noexcept;

class RenderGraph
{
public:
    RenderGraph() noexcept = default;
    ~RenderGraph() noexcept;

    RenderGraph(const RenderGraph&) = delete;
    RenderGraph& operator=(const RenderGraph&) = delete;
    RenderGraph(RenderGraph&&) = delete;
    RenderGraph& operator=(RenderGraph&&) = delete;

    [[nodiscard]] Core::Result<void> Initialize(Core::Allocator& allocator, Core::Logger* logger,
                                                const RgLimits& limits = {}) noexcept;
    void Shutdown() noexcept;
    void Reset() noexcept;

    [[nodiscard]] Core::Result<RgResourceId> ImportSwapChain(RHI::SwapChainHandle swapChain) noexcept;
    [[nodiscard]] Core::Result<RgResourceId>
    ImportTexture(RHI::TextureHandle texture, const RHI::TextureDesc& desc, RHI::ResourceState initialState,
                  bool hasFinalState = false, RHI::ResourceState finalState = RHI::ResourceState::Undefined) noexcept;
    [[nodiscard]] Core::Result<RgResourceId>
    ImportBuffer(RHI::BufferHandle buffer, const RHI::BufferDesc& desc, RHI::ResourceState initialState,
                 bool hasFinalState = false, RHI::ResourceState finalState = RHI::ResourceState::Undefined) noexcept;
    [[nodiscard]] Core::Result<RgResourceId> CreateTransientTexture(const RHI::TextureDesc& desc) noexcept;

    // debugName pointer is stored without copying and must have static storage duration.
    [[nodiscard]] Core::Result<std::uint32_t> AddPass(const char* debugName, std::span<const RgAccess> accesses,
                                                      RgPassExecuteFn executeFn, void* userData,
                                                      bool hasSideEffect = false) noexcept;
    [[nodiscard]] Core::Result<void> AddPassDependency(std::uint32_t fromPass, std::uint32_t toPass) noexcept;

    [[nodiscard]] Core::Result<void> Compile() noexcept;
    [[nodiscard]] Core::Result<void> Realize(RenderGraphTransientPool& pool) noexcept;
    [[nodiscard]] Core::Result<void> Execute(RHI::CommandList& commandList, RenderGraphTransientPool& pool) noexcept;

    [[nodiscard]] bool IsInitialized() const noexcept;
    [[nodiscard]] std::span<const std::uint32_t> GetExecutionOrder() const noexcept;
    [[nodiscard]] bool IsPassAlive(std::uint32_t passIndex) const noexcept;
    [[nodiscard]] std::span<const RgLogicalBarrier> GetPassLogicalBarriers(std::uint32_t orderIndex) const noexcept;
    [[nodiscard]] std::span<const RgLogicalBarrier> GetEpilogueLogicalBarriers() const noexcept;
    [[nodiscard]] std::uint32_t GetTransientLogicalSlot(RgResourceId resource) const noexcept;
    [[nodiscard]] std::uint32_t GetLogicalSlotCount() const noexcept;

private:
    friend class RgPassResources;

    enum class ResourceKind : std::uint8_t
    {
        SwapChain = 0,
        ExternalTexture = 1,
        ExternalBuffer = 2,
        TransientTexture = 3
    };

    struct ResourceEntry
    {
        ResourceKind kind = ResourceKind::ExternalTexture;
        RHI::SwapChainHandle swapChain{};
        RHI::TextureHandle texture{};
        RHI::BufferHandle buffer{};
        RHI::TextureDesc textureDesc{};
        RHI::BufferDesc bufferDesc{};
        RHI::ResourceState initialState = RHI::ResourceState::Undefined;
        RHI::ResourceState finalState = RHI::ResourceState::Undefined;
        bool hasFinalState = false;
        bool hasBeenWritten = false;
        std::uint32_t lastWriterPass = 0U;
        std::uint64_t readersOfCurrentVersion = 0U;
        std::uint32_t firstAliveOrder = 0xFFFFFFFFU;
        std::uint32_t lastAliveOrder = 0U;
        std::uint32_t logicalSlot = kInvalidRgLogicalSlot;
        RHI::ResourceState currentState = RHI::ResourceState::Undefined;
        bool accessedByAlivePass = false;
    };

    struct PassEntry
    {
        const char* debugName = "UnnamedPass";
        std::uint32_t firstAccess = 0U;
        std::uint32_t accessCount = 0U;
        RgPassExecuteFn executeFn = nullptr;
        void* userData = nullptr;
        bool hasSideEffect = false;
        bool alive = false;
        std::uint32_t firstBarrier = 0U;
        std::uint32_t barrierCount = 0U;
    };

    struct LogicalSlotEntry
    {
        RgTransientTextureKey key{};
        RHI::TextureDesc desc{};
        std::uint32_t lastAliveOrder = 0U;
        std::uint32_t poolSlot = kInvalidRgPoolSlot;
        RHI::TextureHandle physicalHandle{};
        RHI::ResourceState currentState = RHI::ResourceState::Undefined;
        bool usedYet = false;
    };

    [[nodiscard]] Core::Result<void> ValidateCompileInputs() noexcept;
    void BuildDependencyMatrices() noexcept;
    void CullDeadPasses() noexcept;
    [[nodiscard]] Core::Result<void> TopologicalSortAlivePasses() noexcept;
    [[nodiscard]] Core::Result<void> BuildLogicalSlotsAndBarriers() noexcept;
    [[nodiscard]] Core::Result<void> AppendBarrier(RgLogicalBarrier barrier) noexcept;
    [[nodiscard]] RHI::TextureHandle ResolveTexture(RgResourceId resource) const noexcept;
    [[nodiscard]] RHI::BufferHandle ResolveBuffer(RgResourceId resource) const noexcept;
    [[nodiscard]] RHI::SwapChainHandle ResolveSwapChain(RgResourceId resource) const noexcept;
    void EmitPassBarriers(std::uint32_t firstBarrier, std::uint32_t barrierCount,
                          RHI::CommandList& commandList) noexcept;

    Core::Allocator* m_allocator = nullptr;
    Core::Logger* m_logger = nullptr;
    RgLimits m_limits{};

    ResourceEntry* m_resources = nullptr;
    PassEntry* m_passes = nullptr;
    RgAccess* m_accesses = nullptr;
    LogicalSlotEntry* m_logicalSlots = nullptr;
    RgLogicalBarrier* m_barriers = nullptr;
    std::uint32_t* m_executionOrder = nullptr;
    RHI::TextureBarrier* m_texBarrierScratch = nullptr;
    RHI::BufferBarrier* m_bufBarrierScratch = nullptr;

    std::uint32_t m_resourceCount = 0U;
    std::uint32_t m_passCount = 0U;
    std::uint32_t m_accessCount = 0U;
    std::uint32_t m_logicalSlotCount = 0U;
    std::uint32_t m_barrierCount = 0U;
    std::uint32_t m_executionOrderCount = 0U;
    std::uint32_t m_epilogueFirstBarrier = 0U;
    std::uint32_t m_epilogueBarrierCount = 0U;

    std::uint64_t m_dataDepAdj[kMaxRenderGraphPasses]{};
    std::uint64_t m_orderAdj[kMaxRenderGraphPasses]{};
    std::uint64_t m_explicitOrderAdj[kMaxRenderGraphPasses]{};
    std::uint64_t m_aliveMask = 0U;

    bool m_initialized = false;
    bool m_compiled = false;
    bool m_realized = false;
};
} // namespace MJQ::Renderer
