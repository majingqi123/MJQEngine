#include <MJQ/Core/Memory.h>
#include <MJQ/RHI/CommandList.h>
#include <MJQ/Renderer/RendererError.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

#include "RenderGraph.h"
#include "RenderGraphTransientPool.h"

namespace
{
class RgCountingAllocator final : public MJQ::Core::Allocator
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
    std::int32_t m_liveAllocations = 0;
};

struct FakePoolState
{
    std::uint64_t nextHandle = 1U;
    std::uint32_t createCalls = 0U;
    std::uint32_t destroyCalls = 0U;
    std::uint32_t failOnCreateIndex = 0xFFFFFFFFU;
    std::uint64_t destroyedHandles[64]{};
    std::uint32_t destroyedCount = 0U;
};

template <typename HandleT> [[nodiscard]] constexpr HandleT MakeFakeHandle(std::uint32_t index) noexcept
{
    HandleT h{};
    h.raw = (1ULL << 32U) | static_cast<std::uint64_t>(index);
    return h;
}

MJQ::Core::Result<MJQ::RHI::TextureHandle> FakeCreateTexture(void* userData, const MJQ::RHI::TextureDesc&) noexcept
{
    auto& state = *static_cast<FakePoolState*>(userData);
    if (state.createCalls == state.failOnCreateIndex)
    {
        ++state.createCalls;
        return MJQ::Renderer::MakeRendererError(MJQ::Renderer::RendererError::GpuResourceCreationFailed);
    }
    ++state.createCalls;
    return MakeFakeHandle<MJQ::RHI::TextureHandle>(static_cast<std::uint32_t>(state.nextHandle++));
}

void FakeDestroyTexture(void* userData, MJQ::RHI::TextureHandle texture) noexcept
{
    auto& state = *static_cast<FakePoolState*>(userData);
    ++state.destroyCalls;
    if (state.destroyedCount < 64U)
    {
        state.destroyedHandles[state.destroyedCount++] = texture.raw;
    }
}

MJQ::Renderer::RgPoolBackend MakeFakeBackend(FakePoolState& state) noexcept
{
    return MJQ::Renderer::RgPoolBackend{
        .createTexture = &FakeCreateTexture, .destroyTexture = &FakeDestroyTexture, .userData = &state};
}

using MJQ::Core::operator|;

constexpr MJQ::RHI::TextureUsage kRtSampled =
    MJQ::RHI::TextureUsage::RenderAttachment | MJQ::RHI::TextureUsage::Sampled;

MJQ::RHI::TextureDesc MakeColorDesc(std::uint32_t width = 64U, std::uint32_t height = 64U,
                                    MJQ::RHI::Format format = MJQ::RHI::Format::RGBA8Unorm,
                                    MJQ::RHI::TextureUsage usage = kRtSampled) noexcept
{
    MJQ::RHI::TextureDesc desc{};
    desc.width = width;
    desc.height = height;
    desc.mipLevels = 1U;
    desc.dimension = MJQ::RHI::TextureDimension::Tex2D;
    desc.format = format;
    desc.usage = usage;
    return desc;
}

MJQ::Core::Result<void> NoopPass(void*, MJQ::RHI::CommandList&, const MJQ::Renderer::RgPassResources&) noexcept
{
    return MJQ::Core::Result<void>::Ok();
}

MJQ::Core::Result<void> FailingPass(void*, MJQ::RHI::CommandList&, const MJQ::Renderer::RgPassResources&) noexcept
{
    return MJQ::Renderer::MakeRendererError(MJQ::Renderer::RendererError::InternalFailure);
}
} // namespace

TEST_CASE("RenderGraph C01 initialize validation and capacity limits", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;

    MJQ::Renderer::RgLimits badLimits{};
    badLimits.maxPasses = 0U;
    REQUIRE(graph.Initialize(allocator, nullptr, badLimits).GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::InvalidArgument));

    badLimits.maxPasses = 65U;
    REQUIRE(graph.Initialize(allocator, nullptr, badLimits).GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::InvalidArgument));

    MJQ::Renderer::RgLimits smallLimits{};
    smallLimits.maxPasses = 2U;
    smallLimits.maxResources = 2U;
    smallLimits.maxAccesses = 4U;
    smallLimits.maxBarriers = 4U;
    REQUIRE(graph.Initialize(allocator, nullptr, smallLimits).HasValue());

    REQUIRE(graph.CreateTransientTexture(MakeColorDesc()).HasValue());
    REQUIRE(graph.CreateTransientTexture(MakeColorDesc()).HasValue());
    REQUIRE(graph.CreateTransientTexture(MakeColorDesc()).GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::CapacityExceeded));

    REQUIRE(graph.AddPass("P0", {}, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.AddPass("P1", {}, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.AddPass("P2", {}, &NoopPass, nullptr, true).GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::CapacityExceeded));

    graph.Shutdown();
    REQUIRE(allocator.LiveAllocations() == 0);
}

TEST_CASE("RenderGraph C02 empty graph and single SwapChain pass", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(graph.GetExecutionOrder().empty());
    REQUIRE(graph.GetEpilogueLogicalBarriers().empty());

    graph.Reset();
    MJQ::RHI::SwapChainHandle swapChain = MakeFakeHandle<MJQ::RHI::SwapChainHandle>(1U);
    auto scId = graph.ImportSwapChain(swapChain);
    REQUIRE(scId.HasValue());
    const MJQ::Renderer::RgAccess writeSc{.resource = scId.Value(),
                                          .state = MJQ::RHI::ResourceState::ColorAttachment,
                                          .isWrite = true,
                                          .readsPrevious = false};
    REQUIRE(graph.AddPass("ForwardMainPass", {&writeSc, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(graph.GetExecutionOrder().size() == 1U);
    REQUIRE(graph.GetPassLogicalBarriers(0U).empty());
    REQUIRE(graph.GetEpilogueLogicalBarriers().empty());

    // Steady-state reset/build/compile should not allocate.
    const std::uint32_t allocsBefore = allocator.AllocateCalls();
    graph.Reset();
    REQUIRE(graph.ImportSwapChain(swapChain).HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(allocator.AllocateCalls() == allocsBefore);

    graph.Shutdown();
    REQUIRE(allocator.LiveAllocations() == 0);
}

TEST_CASE("RenderGraph C03-C04 diamond DAG and deterministic tie-break", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    auto t0 = graph.CreateTransientTexture(MakeColorDesc());
    auto t1 = graph.CreateTransientTexture(MakeColorDesc());
    auto t2 = graph.CreateTransientTexture(MakeColorDesc());
    REQUIRE(t0.HasValue());
    REQUIRE(t1.HasValue());
    REQUIRE(t2.HasValue());
    MJQ::RHI::SwapChainHandle sc = MakeFakeHandle<MJQ::RHI::SwapChainHandle>(1U);
    auto scId = graph.ImportSwapChain(sc);
    REQUIRE(scId.HasValue());

    const MJQ::Renderer::RgAccess aOut{
        .resource = t0.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true};
    const MJQ::Renderer::RgAccess bAccess[2] = {
        {.resource = t0.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = t1.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
    const MJQ::Renderer::RgAccess cAccess[2] = {
        {.resource = t0.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = t2.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
    const MJQ::Renderer::RgAccess dAccess[3] = {
        {.resource = t1.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = t2.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = scId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};

    REQUIRE(graph.AddPass("A", {&aOut, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("B", bAccess, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("C", cAccess, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("D", dAccess, &NoopPass, nullptr).HasValue());

    REQUIRE(graph.Compile().HasValue());
    const auto order = graph.GetExecutionOrder();
    REQUIRE(order.size() == 4U);
    REQUIRE(order[0] == 0U);
    REQUIRE(order[1] == 1U);
    REQUIRE(order[2] == 2U);
    REQUIRE(order[3] == 3U);

    graph.Shutdown();
    REQUIRE(allocator.LiveAllocations() == 0);
}

TEST_CASE("RenderGraph C05 fan-out WAR and WAW ordering", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    MJQ::RHI::TextureHandle ext = MakeFakeHandle<MJQ::RHI::TextureHandle>(10U);
    auto extId = graph.ImportTexture(ext, MakeColorDesc(), MJQ::RHI::ResourceState::Undefined);
    REQUIRE(extId.HasValue());

    const MJQ::Renderer::RgAccess writeExt{
        .resource = extId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true};
    const MJQ::Renderer::RgAccess readExt{
        .resource = extId.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false};
    const MJQ::Renderer::RgAccess writeExtAgain{
        .resource = extId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true};

    REQUIRE(graph.AddPass("A", {&writeExt, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("B", {&readExt, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("C", {&readExt, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("D", {&writeExtAgain, 1U}, &NoopPass, nullptr).HasValue());
    // Force D to be a root; B and C read A so let B/C also have side effects to verify WAR.
    graph.Reset();
    extId = graph.ImportTexture(ext, MakeColorDesc(), MJQ::RHI::ResourceState::Undefined);
    REQUIRE(graph.AddPass("A", {&writeExt, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("B", {&readExt, 1U}, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.AddPass("C", {&readExt, 1U}, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.AddPass("D", {&writeExtAgain, 1U}, &NoopPass, nullptr).HasValue());

    REQUIRE(graph.Compile().HasValue());
    const auto order = graph.GetExecutionOrder();
    REQUIRE(order.size() == 4U);
    REQUIRE(order[0] == 0U);
    REQUIRE(order[1] == 1U);
    REQUIRE(order[2] == 2U);
    REQUIRE(order[3] == 3U);

    const auto dBarriers = graph.GetPassLogicalBarriers(3U);
    REQUIRE(dBarriers.size() == 1U);
    REQUIRE(dBarriers[0].beforeState == MJQ::RHI::ResourceState::ShaderRead);
    REQUIRE(dBarriers[0].afterState == MJQ::RHI::ResourceState::ColorAttachment);

    graph.Shutdown();
}

TEST_CASE("RenderGraph C06 cycle detection", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    auto p0 = graph.AddPass("PassA", {}, &NoopPass, nullptr, true);
    auto p1 = graph.AddPass("PassB", {}, &NoopPass, nullptr, true);
    REQUIRE(p0.HasValue());
    REQUIRE(p1.HasValue());
    REQUIRE(graph.AddPassDependency(p0.Value(), p1.Value()).HasValue());
    REQUIRE(graph.AddPassDependency(p1.Value(), p0.Value()).HasValue());

    REQUIRE(graph.Compile().GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::InvalidArgument));
    graph.Shutdown();
}

TEST_CASE("RenderGraph C07-C08 state validation and unwritten transient rejection", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    // Duplicate resource access in same pass.
    auto t0 = graph.CreateTransientTexture(MakeColorDesc());
    const MJQ::Renderer::RgAccess dup[2] = {
        {.resource = t0.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true},
        {.resource = t0.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false}};
    REQUIRE(graph.AddPass("Dup", dup, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.Compile().GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::InvalidArgument));

    // Read of unwritten transient texture.
    graph.Reset();
    t0 = graph.CreateTransientTexture(MakeColorDesc());
    const MJQ::Renderer::RgAccess readOnly{
        .resource = t0.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false};
    REQUIRE(graph.AddPass("ReadUnwritten", {&readOnly, 1U}, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.Compile().GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::InvalidArgument));

    // Buffer ShaderRead prohibited in 1.1.
    graph.Reset();
    MJQ::RHI::BufferHandle buf = MakeFakeHandle<MJQ::RHI::BufferHandle>(5U);
    MJQ::RHI::BufferDesc bufDesc{};
    bufDesc.sizeBytes = 64U;
    bufDesc.usage = MJQ::RHI::BufferUsage::Uniform;
    auto bId = graph.ImportBuffer(buf, bufDesc, MJQ::RHI::ResourceState::UniformBuffer);
    const MJQ::Renderer::RgAccess badBuf{
        .resource = bId.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false};
    REQUIRE(graph.AddPass("BadBuf", {&badBuf, 1U}, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.Compile().GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::InvalidArgument));

    // Present prohibited for Texture.
    graph.Reset();
    MJQ::RHI::TextureHandle tex = MakeFakeHandle<MJQ::RHI::TextureHandle>(7U);
    auto extTex = graph.ImportTexture(tex, MakeColorDesc(), MJQ::RHI::ResourceState::Undefined, true,
                                      MJQ::RHI::ResourceState::Present);
    REQUIRE(extTex.HasValue());
    REQUIRE(graph.Compile().GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::InvalidArgument));

    // Depth format mismatch.
    graph.Reset();
    auto colorOnly = graph.CreateTransientTexture(
        MakeColorDesc(32U, 32U, MJQ::RHI::Format::RGBA8Unorm, MJQ::RHI::TextureUsage::RenderAttachment));
    const MJQ::Renderer::RgAccess badDepth{
        .resource = colorOnly.Value(), .state = MJQ::RHI::ResourceState::DepthStencilWrite, .isWrite = true};
    REQUIRE(graph.AddPass("BadDepth", {&badDepth, 1U}, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.Compile().GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::InvalidArgument));

    graph.Shutdown();
}

TEST_CASE("RenderGraph C09-C11 dead-pass culling and readsPrevious", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    auto t = graph.CreateTransientTexture(MakeColorDesc());
    MJQ::RHI::SwapChainHandle sc = MakeFakeHandle<MJQ::RHI::SwapChainHandle>(1U);
    auto scId = graph.ImportSwapChain(sc);

    // Overwritten dead write A -> B(overwrite) -> C(read B -> sc)
    const MJQ::Renderer::RgAccess writeT{.resource = t.Value(),
                                         .state = MJQ::RHI::ResourceState::ColorAttachment,
                                         .isWrite = true,
                                         .readsPrevious = false};
    const MJQ::Renderer::RgAccess readTWriteSc[2] = {
        {.resource = t.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = scId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
    REQUIRE(graph.AddPass("DeadWriteA", {&writeT, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("OverwriteB", {&writeT, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("PresentC", readTWriteSc, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(!graph.IsPassAlive(0U));
    REQUIRE(graph.IsPassAlive(1U));
    REQUIRE(graph.IsPassAlive(2U));

    // readsPrevious = true keeps A alive.
    graph.Reset();
    t = graph.CreateTransientTexture(MakeColorDesc());
    scId = graph.ImportSwapChain(sc);
    const MJQ::Renderer::RgAccess writeTLoad{.resource = t.Value(),
                                             .state = MJQ::RHI::ResourceState::ColorAttachment,
                                             .isWrite = true,
                                             .readsPrevious = true};
    const MJQ::Renderer::RgAccess readTWriteSc2[2] = {
        {.resource = t.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = scId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
    REQUIRE(graph.AddPass("BaseWriteA", {&writeT, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("LoadModifyB", {&writeTLoad, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("PresentC", readTWriteSc2, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(graph.IsPassAlive(0U));
    REQUIRE(graph.IsPassAlive(1U));
    REQUIRE(graph.IsPassAlive(2U));

    // WAW same-state barrier is preserved on LoadModifyB.
    const auto bBarriers = graph.GetPassLogicalBarriers(1U);
    REQUIRE(bBarriers.size() == 1U);
    REQUIRE(bBarriers[0].beforeState == MJQ::RHI::ResourceState::ColorAttachment);
    REQUIRE(bBarriers[0].afterState == MJQ::RHI::ResourceState::ColorAttachment);

    graph.Shutdown();
}

TEST_CASE("RenderGraph C12 SwapChain filtering and WAW barrier preservation", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    MJQ::RHI::SwapChainHandle sc = MakeFakeHandle<MJQ::RHI::SwapChainHandle>(1U);
    MJQ::RHI::TextureHandle ext = MakeFakeHandle<MJQ::RHI::TextureHandle>(12U);
    auto scId = graph.ImportSwapChain(sc);
    auto extId = graph.ImportTexture(ext, MakeColorDesc(), MJQ::RHI::ResourceState::ColorAttachment);
    REQUIRE(scId.HasValue());
    REQUIRE(extId.HasValue());

    const MJQ::Renderer::RgAccess p0Access[2] = {
        {.resource = scId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true},
        {.resource = extId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
    const MJQ::Renderer::RgAccess p1Access{.resource = extId.Value(),
                                           .state = MJQ::RHI::ResourceState::ColorAttachment,
                                           .isWrite = true,
                                           .readsPrevious = true};
    REQUIRE(graph.AddPass("WriteScAndExt", p0Access, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("WawExt", {&p1Access, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.Compile().HasValue());

    // SwapChain emits zero texture barriers; external WAW same-state barrier is preserved.
    const auto p0Barriers = graph.GetPassLogicalBarriers(0U);
    REQUIRE(p0Barriers.size() == 1U);
    REQUIRE(p0Barriers[0].resourceIndex == extId.Value().index);
    REQUIRE(p0Barriers[0].beforeState == MJQ::RHI::ResourceState::ColorAttachment);
    REQUIRE(p0Barriers[0].afterState == MJQ::RHI::ResourceState::ColorAttachment);

    const auto p1Barriers = graph.GetPassLogicalBarriers(1U);
    REQUIRE(p1Barriers.size() == 1U);
    REQUIRE(p1Barriers[0].resourceIndex == extId.Value().index);
    REQUIRE(p1Barriers[0].beforeState == MJQ::RHI::ResourceState::ColorAttachment);
    REQUIRE(p1Barriers[0].afterState == MJQ::RHI::ResourceState::ColorAttachment);

    graph.Shutdown();
    REQUIRE(allocator.LiveAllocations() == 0);
}

TEST_CASE("RenderGraph C13-C14 external finalState epilogue and ImportBuffer", "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    // All passes culled, epilogue still transitions initial -> final.
    MJQ::RHI::TextureHandle ext = MakeFakeHandle<MJQ::RHI::TextureHandle>(20U);
    auto extId = graph.ImportTexture(ext, MakeColorDesc(), MJQ::RHI::ResourceState::ColorAttachment, true,
                                     MJQ::RHI::ResourceState::ShaderRead);
    REQUIRE(extId.HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(graph.GetExecutionOrder().empty());
    const auto epilogue = graph.GetEpilogueLogicalBarriers();
    REQUIRE(epilogue.size() == 1U);
    REQUIRE(epilogue[0].beforeState == MJQ::RHI::ResourceState::ColorAttachment);
    REQUIRE(epilogue[0].afterState == MJQ::RHI::ResourceState::ShaderRead);

    // ImportBuffer barrier derivation.
    graph.Reset();
    MJQ::RHI::BufferHandle buf = MakeFakeHandle<MJQ::RHI::BufferHandle>(30U);
    MJQ::RHI::BufferDesc bufDesc{};
    bufDesc.sizeBytes = 128U;
    bufDesc.usage = MJQ::RHI::BufferUsage::CopyDst | MJQ::RHI::BufferUsage::Uniform;
    auto bufId = graph.ImportBuffer(buf, bufDesc, MJQ::RHI::ResourceState::CopyDst, true,
                                    MJQ::RHI::ResourceState::UniformBuffer);
    REQUIRE(bufId.HasValue());
    const MJQ::Renderer::RgAccess useUbo{
        .resource = bufId.Value(), .state = MJQ::RHI::ResourceState::UniformBuffer, .isWrite = false};
    REQUIRE(graph.AddPass("UseUbo", {&useUbo, 1U}, &NoopPass, nullptr, true).HasValue());
    REQUIRE(graph.Compile().HasValue());
    const auto p0Barriers = graph.GetPassLogicalBarriers(0U);
    REQUIRE(p0Barriers.size() == 1U);
    REQUIRE(p0Barriers[0].isBuffer);
    REQUIRE(p0Barriers[0].beforeState == MJQ::RHI::ResourceState::CopyDst);
    REQUIRE(p0Barriers[0].afterState == MJQ::RHI::ResourceState::UniformBuffer);
    REQUIRE(graph.GetEpilogueLogicalBarriers().empty());

    graph.Shutdown();
}

TEST_CASE("RenderGraph C15-C18 transient slot reuse, fake pool eviction, rollback and failure reset",
          "[Renderer][RenderGraph][CPU]")
{
    RgCountingAllocator allocator;
    FakePoolState fakeState{};
    MJQ::Renderer::RenderGraphTransientPool pool;
    MJQ::Renderer::RgTransientPoolConfig poolConfig{.maxPooledTextures = 2U, .maxIdleFrames = 4U};
    REQUIRE(pool.Initialize(allocator, MakeFakeBackend(fakeState), poolConfig).HasValue());

    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    // Intra-frame reuse: T0 written in P0 and read in P1; T1 written in P2 and read in P3.
    auto t0 = graph.CreateTransientTexture(MakeColorDesc(64U, 64U));
    auto t1 = graph.CreateTransientTexture(MakeColorDesc(64U, 64U));
    MJQ::RHI::SwapChainHandle sc = MakeFakeHandle<MJQ::RHI::SwapChainHandle>(1U);
    auto scId = graph.ImportSwapChain(sc);

    const MJQ::Renderer::RgAccess p0A{
        .resource = t0.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true};
    const MJQ::Renderer::RgAccess p1A[2] = {
        {.resource = t0.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = scId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
    const MJQ::Renderer::RgAccess p2A{
        .resource = t1.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true};
    const MJQ::Renderer::RgAccess p3A[2] = {
        {.resource = t1.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = scId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};

    REQUIRE(graph.AddPass("P0", {&p0A, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("P1", p1A, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("P2", {&p2A, 1U}, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.AddPass("P3", p3A, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(graph.GetLogicalSlotCount() == 1U);
    REQUIRE(graph.GetTransientLogicalSlot(t0.Value()) == graph.GetTransientLogicalSlot(t1.Value()));
    const auto p2Barriers = graph.GetPassLogicalBarriers(2U);
    REQUIRE(p2Barriers.size() == 1U);
    REQUIRE(p2Barriers[0].beforeState == MJQ::RHI::ResourceState::ShaderRead);
    REQUIRE(p2Barriers[0].afterState == MJQ::RHI::ResourceState::ColorAttachment);

    REQUIRE(graph.Realize(pool).HasValue());
    {
        auto cmdRes = MJQ::RHI::CommandList::Create(&allocator);
        REQUIRE(cmdRes.HasValue());
        MJQ::RHI::CommandList cmd = static_cast<MJQ::RHI::CommandList&&>(cmdRes.Value());
        REQUIRE(cmd.Begin().HasValue());
        REQUIRE(graph.Execute(cmd, pool).HasValue());
        REQUIRE(cmd.End().HasValue());
        REQUIRE(pool.GetOccupiedSlotCount() == 1U);
        REQUIRE(pool.GetSlotLastState(0U) == MJQ::RHI::ResourceState::ShaderRead);

        // Simulate post-Execute End()/Submit() failure rollback.
        pool.ResetTouchedSlotsToUndefined();
        REQUIRE(pool.GetSlotLastState(0U) == MJQ::RHI::ResourceState::Undefined);

        // Restore lastState for the subsequent cross-frame resolution check.
        pool.SetSlotLastState(0U, MJQ::RHI::ResourceState::ShaderRead);
        pool.AdvanceFrame();

        // Cross-frame reuse does not create a second texture and resolves beforeState from pool.
        REQUIRE(graph.Realize(pool).HasValue());
        REQUIRE(fakeState.createCalls == 1U);
        const auto p0Barriers = graph.GetPassLogicalBarriers(0U);
        REQUIRE(p0Barriers.size() == 1U);
        REQUIRE(p0Barriers[0].beforeState == MJQ::RHI::ResourceState::ShaderRead);

        // Execute failure resets touched pool slots to Undefined.
        graph.Reset();
        t0 = graph.CreateTransientTexture(MakeColorDesc(64U, 64U));
        scId = graph.ImportSwapChain(sc);
        const MJQ::Renderer::RgAccess failA[2] = {
            {.resource = t0.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true},
            {.resource = scId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
        REQUIRE(graph.AddPass("FailPass", failA, &FailingPass, nullptr).HasValue());
        REQUIRE(graph.Compile().HasValue());
        REQUIRE(graph.Realize(pool).HasValue());
        cmd.Reset();
        REQUIRE(cmd.Begin().HasValue());
        REQUIRE(!graph.Execute(cmd, pool));
        REQUIRE(pool.GetSlotLastState(0U) == MJQ::RHI::ResourceState::Undefined);
    }

    // Capacity eviction and all-in-use CapacityExceeded.
    pool.AdvanceFrame();
    auto a1 = pool.AcquireTexture(MakeColorDesc(32U, 32U));
    auto a2 = pool.AcquireTexture(MakeColorDesc(128U, 128U));
    REQUIRE(a1.HasValue());
    REQUIRE(a2.HasValue());
    REQUIRE(pool.AcquireTexture(MakeColorDesc(256U, 256U)).GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::CapacityExceeded));
    pool.ReleaseFrameLeases();
    pool.AdvanceFrame();
    // Idle eviction after maxIdleFrames = 4.
    for (int i = 0; i < 4; ++i)
    {
        pool.AdvanceFrame();
    }
    REQUIRE(pool.GetOccupiedSlotCount() == 0U);

    // Realize rollback when second acquire fails.
    fakeState.failOnCreateIndex = fakeState.createCalls + 1U;
    graph.Reset();
    auto r0 = graph.CreateTransientTexture(MakeColorDesc(16U, 16U));
    auto r1 = graph.CreateTransientTexture(MakeColorDesc(48U, 48U));
    scId = graph.ImportSwapChain(sc);
    const MJQ::Renderer::RgAccess rbA[3] = {
        {.resource = r0.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true},
        {.resource = r1.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true},
        {.resource = scId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
    REQUIRE(graph.AddPass("RollbackPass", rbA, &NoopPass, nullptr).HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(graph.Realize(pool).GetError().code ==
            MJQ::Renderer::ToErrorCode(MJQ::Renderer::RendererError::GpuResourceCreationFailed));
    REQUIRE(pool.GetInUseSlotCount() == 0U);

    graph.Shutdown();
    pool.Shutdown();
    REQUIRE(allocator.LiveAllocations() == 0);
}
